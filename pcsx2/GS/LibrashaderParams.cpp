// SPDX-FileCopyrightText: 2002-2026 PCSX2 Dev Team
// SPDX-License-Identifier: GPL-3.0+

#include "GS/LibrashaderParams.h"
#include "Config.h"
#include "INISettingsInterface.h"
#include "VMManager.h"

#include "common/FileSystem.h"
#include "common/Path.h"
#include "common/StringUtil.h"

#include "fmt/format.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <map>
#include <unordered_set>

#ifdef ENABLE_LIBRASHADER
#include <librashader/librashader.h>
#endif

static bool ContainsNoCase(std::string_view str, std::string_view search)
{
	return std::search(str.begin(), str.end(), search.begin(), search.end(), [](unsigned char a, unsigned char b) {
		return std::tolower(a) == std::tolower(b);
	}) != str.end();
}

// #pragma parameter is float only, some packs fake headings/spacers with weird names.
static bool IsLayoutParam(std::string_view name)
{
	// grade.slang (0..1 but not a toggle)
	if (name == "g_analog" || name == "g_digital" || name == "g_sfixes")
		return true;

	// bogus*, dummy*
	if (name.starts_with("bogus") || name.starts_with("dummy"))
		return true;

	// mega bezel / uborder *_SETTINGS, *_nonono
	if (name.ends_with("_SETTINGS") || name.ends_with("_nonono"))
		return true;

	return false;
}

std::vector<size_t> FilterLibrashaderParams(
	const std::vector<LibrashaderParam>& parameters, const std::string& search)
{
	std::vector<size_t> visible;
	visible.reserve(parameters.size());

	for (size_t index = 0; index < parameters.size(); index++)
	{
		const LibrashaderParam& param = parameters[index];
		if (param.GetControl() == LibrashaderParam::Control::Spacer)
			continue;

		if (search.empty() || ContainsNoCase(param.name, search) || ContainsNoCase(param.description, search))
			visible.push_back(index);
	}

	return visible;
}

LibrashaderParam::Control LibrashaderParam::GetControl() const
{
	if (IsSpacer())
		return Control::Spacer;
	if (IsLabel())
		return Control::Label;
	if (IsBool())
		return Control::Bool;
	return Control::Float;
}

std::string LibrashaderParam::GetLabel() const
{
	return !description.empty() ? description : name;
}

bool LibrashaderParam::IsBool() const
{
	return !IsLabel() && minimum == 0.0f && maximum == 1.0f && step >= 1.0f - 1e-5f;
}

bool LibrashaderParam::GetBoolValue() const
{
	return value >= 0.5f;
}

void LibrashaderParam::SetBoolValue(bool on)
{
	value = on ? 1.0f : 0.0f;
}

bool LibrashaderParam::IsLabel() const
{
	if (std::abs(maximum - minimum) < 1e-5f)
		return true;

	if (step > 1e-5f)
	{
		const float step_count = (maximum - minimum) / step;
		// fake 0 0 0.0001 0.0001 spacers (hcrt_space*)
		if (step_count <= 1.0f + 1e-5f && maximum < 1.0f - 1e-5f)
			return true;
	}

	// params (0..1 step 1) that are section headers, not toggles
	if (minimum == 0.0f && maximum == 1.0f && step >= 1.0f - 1e-5f)
		return IsLayoutParam(name);

	return false;
}

bool LibrashaderParam::IsSpacer() const
{
	if (name.ends_with("_EMPTY_LINE"))
		return true;

	if (name.starts_with("hcrt_space"))
		return true;

	// non_nonono " " and similar
	const bool empty_desc = StringUtil::StripWhitespace(description).empty();
	if (empty_desc && (name.ends_with("_nonono") || name.ends_with("_LINE") || name.starts_with("dummy") || name.starts_with("bogus")))
		return true;

	return false;
}

float LibrashaderParam::SnapValue(float v) const
{
	if (step > 0.0f)
		v = minimum + std::round((v - minimum) / step) * step;
	return std::clamp(v, minimum, maximum);
}

const char* LibrashaderParam::SliderFormat() const
{
	// 0.25 needs two digits even though it's bigger than 0.1
	const auto fits = [this](float scale) {
		const float scaled_step = step * scale;
		const float scaled_min = minimum * scale;
		return scaled_step > 0.5f && std::abs(scaled_step - std::round(scaled_step)) < 1e-3f &&
		       std::abs(scaled_min - std::round(scaled_min)) < 1e-3f;
	};

	if (fits(1.0f))
		return "%.0f";
	if (fits(10.0f))
		return "%.1f";
	if (fits(100.0f))
		return "%.2f";
	return "%.3f";
}

std::string LibrashaderParam::FormatValue(float v) const
{
	return StringUtil::StdStringFromFormat(SliderFormat(), SnapValue(v));
}

float LibrashaderParam::FromSlider(int slider) const
{
	const float t = static_cast<float>(slider) / static_cast<float>(LIBRASHADER_SLIDER_STEPS);
	return SnapValue(minimum + (maximum - minimum) * t);
}

int LibrashaderParam::ToSlider(float v) const
{
	if (std::abs(maximum - minimum) < 1e-8f)
		return 0;

	v = SnapValue(v);
	const float t = (v - minimum) / (maximum - minimum);
	return std::clamp(static_cast<int>(std::lround(t * static_cast<float>(LIBRASHADER_SLIDER_STEPS))), 0, LIBRASHADER_SLIDER_STEPS);
}

#ifdef ENABLE_LIBRASHADER
static std::string_view TrimQuotes(std::string_view value)
{
	value = StringUtil::StripWhitespace(value);
	if (value.size() >= 2 && (value.front() == '"' || value.front() == '\'') && value.front() == value.back())
		return value.substr(1, value.size() - 2);

	return value;
}

static void CollectPasses(const std::string& path, std::map<int, std::string>& passes, std::unordered_set<std::string>& visited)
{
	const std::string native_path = Path::ToNativePath(path);
	if (!visited.insert(native_path).second)
		return;

	const std::optional<std::string> contents = FileSystem::ReadFileToString(native_path.c_str());
	if (!contents.has_value())
		return;

	std::vector<std::string_view> references;
	std::map<int, std::string_view> shaders;
	for (const std::string_view line : StringUtil::SplitString(*contents, '\n'))
	{
		// these don't have an =
		if (line.starts_with("#reference"))
		{
			references.push_back(TrimQuotes(line.substr(10)));
			continue;
		}

		std::string_view key, value;
		if (!StringUtil::ParseAssignmentString(line, &key, &value))
			continue;

		value = TrimQuotes(value);
		if (key == "reference")
		{
			references.push_back(value);
		}
		else if (key.starts_with("shader") && !value.empty() && !value.starts_with('#'))
		{
			// "shaders" is just the pass count
			const std::optional<int> index = StringUtil::FromChars<int>(key.substr(6));
			if (index.has_value())
				shaders[index.value()] = value;
		}
	}

	// our own passes go on top of the referenced ones
	for (const std::string_view reference : references)
	{
		if (reference.empty())
			continue;

		CollectPasses(Path::IsAbsolute(reference) ? std::string(reference) : Path::Combine(Path::GetDirectory(native_path), reference),
			passes, visited);
	}

	for (const auto& [index, shader] : shaders)
		passes[index] = shader;
}

static std::vector<std::string> GetPassNames(const std::string& preset_path)
{
	std::map<int, std::string> passes;
	std::unordered_set<std::string> visited;
	CollectPasses(preset_path, passes, visited);

	std::vector<std::string> names;
	for (const auto& [index, path] : passes)
		names.emplace_back(Path::GetFileName(path));

	if (names.empty())
		names.emplace_back(Path::GetFileName(preset_path));

	return names;
}

static std::string GetParamsFilePath()
{
	return Path::Combine(EmuFolders::Settings, "librashader_params.ini");
}

static std::string GetGameParamsFilePath(std::string_view game_serial, u32 game_crc)
{
	return fmt::format("{}_librashader_params.ini", Path::StripExtension(VMManager::GetGameSettingsPath(game_serial, game_crc)));
}

static std::string GetParamsSectionName(const std::string& preset_path)
{
	// brackets break section names, replace them like GameList does
	std::string section = Path::ToNativePath(preset_path);
	StringUtil::ReplaceAll(&section, "[", "{{");
	StringUtil::ReplaceAll(&section, "]", "}}");
	return section;
}

static std::unordered_map<std::string, float> LoadParamSection(const std::string& file_path, const std::string& section)
{
	std::unordered_map<std::string, float> values;
	INISettingsInterface si(file_path);
	if (!si.Load())
		return values;

	for (const auto& [name, str] : si.GetKeyValueList(section.c_str()))
	{
		const std::optional<float> value = StringUtil::FromChars<float>(str);
		if (value.has_value())
			values.emplace(name, value.value());
	}

	return values;
}

std::unordered_map<std::string, float> LoadLibrashaderSavedParams(
	const std::string& preset_path, std::string_view game_serial, u32 game_crc)
{
	std::unordered_map<std::string, float> saved_values;
	if (preset_path.empty())
		return saved_values;

	const std::string section = GetParamsSectionName(preset_path);
	saved_values = LoadParamSection(GetParamsFilePath(), section);

	if (game_crc != 0)
	{
		const std::unordered_map<std::string, float> game_values =
			LoadParamSection(GetGameParamsFilePath(game_serial, game_crc), section);
		for (const auto& [key, value] : game_values)
			saved_values[key] = value;
	}

	return saved_values;
}

LibrashaderPresetInfo LoadLibrashaderPreset(const std::string& preset_path, const LibrashaderParamsContext& context)
{
	LibrashaderPresetInfo result;
	const std::string native_path = Path::ToNativePath(StringUtil::StripWhitespace(preset_path));
	result.pass_names = GetPassNames(native_path);

	libra_shader_preset_t preset = nullptr;
	libra_error_t err = libra_preset_create(native_path.c_str(), &preset);
	if (err)
	{
		libra_error_free(&err);
		result.error = LibrashaderLoadError::PresetFailed;
		return result;
	}

	libra_preset_param_list_t list = {};
	err = libra_preset_get_runtime_params(&preset, &list);
	if (err)
	{
		libra_error_free(&err);
		libra_preset_free(&preset);
		result.error = LibrashaderLoadError::ParamsFailed;
		return result;
	}

	const std::unordered_map<std::string, float> saved_values = LoadLibrashaderSavedParams(
		native_path, context.game_serial, context.IsPerGame() ? context.game_crc : 0);

	result.parameters.reserve(static_cast<size_t>(list.length));
	for (u64 i = 0; i < list.length; i++)
	{
		const libra_preset_param_t& p = list.parameters[i];
		const std::string name = p.name ? std::string(StringUtil::StripWhitespace(p.name)) : std::string();
		if (name.empty())
			continue;

		LibrashaderParam param;
		param.name = name;
		param.description = p.description ? p.description : "";
		param.minimum = p.minimum;
		param.maximum = p.maximum;
		param.step = p.step;
		param.default_value = p.initial;

		const auto saved_it = saved_values.find(name);
		param.value = (saved_it != saved_values.end()) ? saved_it->second : param.default_value;
		result.parameters.push_back(std::move(param));
	}

	libra_preset_free_runtime_params(list);
	libra_preset_free(&preset);
	return result;
}

bool SaveLibrashaderParams(const std::string& preset_path, std::span<const LibrashaderParam> parameters,
	const LibrashaderParamsContext& context)
{
	if (preset_path.empty())
		return false;

	const std::string section = GetParamsSectionName(preset_path);
	INISettingsInterface si(context.IsPerGame() ? GetGameParamsFilePath(context.game_serial, context.game_crc) : GetParamsFilePath());
	si.Load();
	si.ClearSection(section.c_str());

	std::unordered_map<std::string, float> global_values;
	if (context.IsPerGame())
		global_values = LoadParamSection(GetParamsFilePath(), section);

	for (const LibrashaderParam& param : parameters)
	{
		const LibrashaderParam::Control control = param.GetControl();
		if (control != LibrashaderParam::Control::Bool && control != LibrashaderParam::Control::Float)
			continue;

		if (context.IsPerGame())
		{
			const auto it = global_values.find(param.name);
			const float global_value = (it != global_values.end()) ? it->second : param.default_value;
			// same as global, no need to save it
			if (std::abs(param.value - global_value) < 1e-5f)
				continue;
		}

		si.SetFloatValue(section.c_str(), param.name.c_str(), param.value);
	}

	return si.Save();
}

bool ResetLibrashaderParams(const std::string& preset_path, std::span<LibrashaderParam> parameters,
	const LibrashaderParamsContext& context)
{
	if (preset_path.empty())
		return false;

	for (LibrashaderParam& param : parameters)
		param.value = param.default_value;

	return SaveLibrashaderParams(preset_path, parameters, context);
}

bool HasLibrashaderGameOverrides(const std::string& preset_path, const LibrashaderParamsContext& context)
{
	if (!context.IsPerGame() || preset_path.empty())
		return false;

	const std::string section = GetParamsSectionName(preset_path);
	INISettingsInterface si(GetGameParamsFilePath(context.game_serial, context.game_crc));
	if (!si.Load())
		return false;

	return !si.GetKeyValueList(section.c_str()).empty();
}

bool ClearLibrashaderGameOverrides(const std::string& preset_path, const LibrashaderParamsContext& context)
{
	if (!context.IsPerGame() || preset_path.empty())
		return false;

	const std::string section = GetParamsSectionName(preset_path);
	INISettingsInterface si(GetGameParamsFilePath(context.game_serial, context.game_crc));
	if (!si.Load())
		return true;

	si.ClearSection(section.c_str());
	return si.Save();
}

std::string GetLibrashaderError(libra_error_t err)
{
	if (!err)
		return {};

	char* error_message = nullptr;
	const LIBRA_ERRNO error_code = libra_error_errno(err);
	std::string result;
	if (libra_error_write(err, &error_message) == 0 && error_message)
	{
		result = fmt::format("{} (errno={})", error_message, static_cast<int>(error_code));
		libra_error_free_string(&error_message);
	}
	else
	{
		result = fmt::format("unknown error (errno={})", static_cast<int>(error_code));
	}
	libra_error_free(&err);
	return result;
}
#endif
