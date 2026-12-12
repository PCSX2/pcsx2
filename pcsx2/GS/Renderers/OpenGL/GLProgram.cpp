// SPDX-FileCopyrightText: 2002-2026 PCSX2 Dev Team
// SPDX-License-Identifier: GPL-3.0+

#include "Config.h"
#include "GS/Renderers/OpenGL/GLProgram.h"

#include "common/Assertions.h"
#include "common/Console.h"
#include "common/Path.h"
#include "common/StringUtil.h"

#include "fmt/format.h"

#include <array>
#include <fstream>
#include <unordered_set>

static u32 s_last_program_id = 0;
static GLuint s_next_bad_shader_id = 1;

GLProgram::GLProgram() = default;

GLProgram::GLProgram(GLProgram&& prog)
{
	m_program_id = prog.m_program_id;
	prog.m_program_id = 0;
	m_vertex_shader_id = prog.m_vertex_shader_id;
	prog.m_vertex_shader_id = 0;
	m_fragment_shader_id = prog.m_fragment_shader_id;
	prog.m_fragment_shader_id = 0;
	m_uniform_locations = std::move(prog.m_uniform_locations);
}

GLProgram::~GLProgram()
{
	Destroy();
}

// TEMP/AI GENERATED: Write the shader source and current stage to the logs folder before
// handing it to the driver, so the input is on disk if the driver crashes. Needs proper testing.
void GLProgram::DebugDumpStage(const char* stage)
{
	std::ofstream ofs(Path::Combine(EmuFolders::Logs, "pcsx2_last_shader_stage.txt"),
		std::ofstream::out | std::ofstream::binary | std::ofstream::trunc);
	if (ofs.is_open())
		ofs << stage << "\n";
}

static void DebugDumpShaderSource(GLenum type, const std::string_view source)
{
	const char* name = (type == GL_VERTEX_SHADER) ? "pcsx2_last_vertex_shader.txt" : "pcsx2_last_fragment_shader.txt";
	{
		std::ofstream ofs(Path::Combine(EmuFolders::Logs, name),
			std::ofstream::out | std::ofstream::binary | std::ofstream::trunc);
		if (ofs.is_open())
			ofs.write(source.data(), source.size());
	}
	GLProgram::DebugDumpStage((type == GL_VERTEX_SHADER) ? "compiling vertex shader" : "compiling fragment shader");
}

GLuint GLProgram::CompileShader(GLenum type, const std::string_view source)
{
	DebugDumpShaderSource(type, source);

	GLuint id = glCreateShader(type);

	std::array<const GLchar*, 1> sources = {{source.data()}};
	std::array<GLint, 1> source_lengths = {{static_cast<GLint>(source.size())}};
	glShaderSource(id, static_cast<GLsizei>(sources.size()), sources.data(), source_lengths.data());
	glCompileShader(id);

	GLint status = GL_FALSE;
	glGetShaderiv(id, GL_COMPILE_STATUS, &status);

	GLint info_log_length = 0;
	glGetShaderiv(id, GL_INFO_LOG_LENGTH, &info_log_length);

	// Log will create a new line when there are no warnings so let's set a minimum log length of 1.
	constexpr int info_log_min_length = 1;

	if (status == GL_FALSE || info_log_length > info_log_min_length)
	{
		std::string info_log;
		info_log.resize(info_log_length + 1);
		glGetShaderInfoLog(id, info_log_length, &info_log_length, &info_log[0]);

		if (status == GL_TRUE)
		{
			Console.Warning("Shader compiled with warnings:\n%s", info_log.c_str());
		}
		else
		{
			Console.Error("Shader failed to compile:\n%s", info_log.c_str());

			std::ofstream ofs(
				Path::Combine(EmuFolders::Logs, fmt::format("pcsx2_bad_shader_{}.txt", s_next_bad_shader_id++)),
				std::ofstream::out | std::ofstream::binary);
			if (ofs.is_open())
			{
				ofs.write(sources[0], source_lengths[0]);
				ofs << "\n\nCompile failed, info log:\n";
				ofs << info_log;
				ofs.close();
			}

			glDeleteShader(id);
			return 0;
		}
	}

	return id;
}

void GLProgram::ResetLastProgram()
{
	s_last_program_id = 0;
}

bool GLProgram::Compile(const std::string_view vertex_shader, const std::string_view fragment_shader)
{
	if (!vertex_shader.empty())
	{
		m_vertex_shader_id = CompileShader(GL_VERTEX_SHADER, vertex_shader);
		if (m_vertex_shader_id == 0)
			return false;
	}

	if (!fragment_shader.empty())
	{
		m_fragment_shader_id = CompileShader(GL_FRAGMENT_SHADER, fragment_shader);
		if (m_fragment_shader_id == 0)
			return false;
	}

	m_program_id = glCreateProgram();
	if (m_vertex_shader_id != 0)
		glAttachShader(m_program_id, m_vertex_shader_id);
	if (m_fragment_shader_id != 0)
		glAttachShader(m_program_id, m_fragment_shader_id);
	return true;
}

bool GLProgram::CompileCompute(const std::string_view glsl)
{
	GLuint id = CompileShader(GL_COMPUTE_SHADER, glsl);
	if (id == 0)
		return false;

	m_program_id = glCreateProgram();
	glAttachShader(m_program_id, id);
	return true;
}

bool GLProgram::CreateFromBinary(const void* data, u32 data_length, u32 data_format)
{
	GLuint prog = glCreateProgram();
	DebugDumpStage("loading program binary (glProgramBinary)");
	glProgramBinary(prog, static_cast<GLenum>(data_format), data, data_length);
	DebugDumpStage("glProgramBinary returned");

	GLint link_status;
	glGetProgramiv(prog, GL_LINK_STATUS, &link_status);
	if (link_status != GL_TRUE)
	{
		Console.Error("Failed to create GL program from binary: status %d", link_status);
		glDeleteProgram(prog);
		return false;
	}

	m_program_id = prog;
	return true;
}

bool GLProgram::GetBinary(std::vector<u8>* out_data, u32* out_data_format)
{
	GLint binary_size = 0;
	DebugDumpStage("getting program binary length (glGetProgramiv GL_PROGRAM_BINARY_LENGTH)");
	glGetProgramiv(m_program_id, GL_PROGRAM_BINARY_LENGTH, &binary_size);
	DebugDumpStage("glGetProgramiv GL_PROGRAM_BINARY_LENGTH returned");
	if (binary_size == 0)
	{
		Console.Warning("glGetProgramiv(GL_PROGRAM_BINARY_LENGTH) returned 0");
		return false;
	}

	GLenum format = 0;
	out_data->resize(static_cast<size_t>(binary_size));
	DebugDumpStage("getting program binary (glGetProgramBinary)");
	glGetProgramBinary(m_program_id, binary_size, &binary_size, &format, out_data->data());
	DebugDumpStage("glGetProgramBinary returned");
	if (binary_size == 0)
	{
		Console.Warning("glGetProgramBinary() failed");
		return false;
	}
	else if (static_cast<size_t>(binary_size) != out_data->size())
	{
		Console.Warning("Size changed from %zu to %d after glGetProgramBinary()", out_data->size(), binary_size);
		out_data->resize(static_cast<size_t>(binary_size));
	}

	*out_data_format = static_cast<u32>(format);
	DevCon.WriteLn("Program binary retrieved, %zu bytes, format %u", out_data->size(), *out_data_format);
	return true;
}

void GLProgram::SetBinaryRetrievableHint()
{
	glProgramParameteri(m_program_id, GL_PROGRAM_BINARY_RETRIEVABLE_HINT, GL_TRUE);
}

void GLProgram::BindAttribute(GLuint index, const char* name)
{
	glBindAttribLocation(m_program_id, index, name);
}

void GLProgram::BindDefaultAttributes()
{
	BindAttribute(0, "a_position");
	BindAttribute(1, "a_texcoord");
	BindAttribute(2, "a_color");
}

void GLProgram::BindFragData(GLuint index /*= 0*/, const char* name /*= "o_col0"*/)
{
	glBindFragDataLocation(m_program_id, index, name);
}

void GLProgram::BindFragDataIndexed(GLuint color_number /*= 0*/, const char* name /*= "o_col0"*/)
{
	if (GLAD_GL_VERSION_3_3 || GLAD_GL_ARB_blend_func_extended)
	{
		glBindFragDataLocationIndexed(m_program_id, color_number, 0, name);
		return;
	}
	else if (GLAD_GL_EXT_blend_func_extended)
	{
		glBindFragDataLocationIndexedEXT(m_program_id, color_number, 0, name);
		return;
	}

	Console.Error("BindFragDataIndexed() called without ARB or EXT extension, we'll probably crash.");
	glBindFragDataLocationIndexed(m_program_id, color_number, 0, name);
}

bool GLProgram::Link()
{
	DebugDumpStage("linking program");
	glLinkProgram(m_program_id);
	DebugDumpStage("link returned");

	if (m_vertex_shader_id != 0)
		glDeleteShader(m_vertex_shader_id);
	m_vertex_shader_id = 0;
	if (m_fragment_shader_id != 0)
		glDeleteShader(m_fragment_shader_id);
	m_fragment_shader_id = 0;

	GLint status = GL_FALSE;
	glGetProgramiv(m_program_id, GL_LINK_STATUS, &status);

	GLint info_log_length = 0;

	// Log will create a new line when there are no warnings so let's set a minimum log length of 1.
	constexpr int info_log_min_length = 1;

	glGetProgramiv(m_program_id, GL_INFO_LOG_LENGTH, &info_log_length);

	if (status == GL_FALSE || info_log_length > info_log_min_length)
	{
		std::string info_log;
		info_log.resize(info_log_length + 1);
		glGetProgramInfoLog(m_program_id, info_log_length, &info_log_length, &info_log[0]);

		if (status == GL_TRUE)
		{
			Console.Error("Program linked with warnings:\n%s", info_log.c_str());
		}
		else
		{
			Console.Error("Program failed to link:\n%s", info_log.c_str());
			glDeleteProgram(m_program_id);
			m_program_id = 0;
			return false;
		}
	}

	return true;
}

// TEMP/AI GENERATED: Track programs that have not been bound/drawn with yet, so only the
// first bind and first draw with each program are recorded (writing a file every draw would be too slow).
static std::unordered_set<GLuint> s_debug_bound_programs;
static GLuint s_debug_first_draw_program = 0;

void GLProgram::Bind() const
{
	if (s_last_program_id == m_program_id)
		return;

	const bool first_bind = s_debug_bound_programs.insert(m_program_id).second;
	if (first_bind)
		DebugDumpStage(fmt::format("first bind of program {} (glUseProgram)", m_program_id).c_str());

	glUseProgram(m_program_id);
	s_last_program_id = m_program_id;

	if (first_bind)
	{
		DebugDumpStage(fmt::format("first bind of program {} returned", m_program_id).c_str());
		s_debug_first_draw_program = m_program_id;
	}
}

void GLProgram::DebugBeforeDraw()
{
	if (s_debug_first_draw_program != 0 && s_debug_first_draw_program == s_last_program_id)
		DebugDumpStage(fmt::format("first draw with program {}", s_debug_first_draw_program).c_str());
}

void GLProgram::DebugAfterDraw()
{
	if (s_debug_first_draw_program != 0 && s_debug_first_draw_program == s_last_program_id)
	{
		// Draws are asynchronous; glFinish() makes the driver do the work now so a crash
		// shows up here rather than later.
		glFinish();
		DebugDumpStage(fmt::format("first draw with program {} returned (after glFinish)", s_debug_first_draw_program).c_str());
		s_debug_first_draw_program = 0;
	}
}

void GLProgram::Destroy()
{
	if (m_vertex_shader_id != 0)
	{
		glDeleteShader(m_vertex_shader_id);
		m_vertex_shader_id = 0;
	}
	if (m_fragment_shader_id != 0)
	{
		glDeleteShader(m_fragment_shader_id);
		m_fragment_shader_id = 0;
	}
	if (m_program_id != 0)
	{
		glDeleteProgram(m_program_id);
		m_program_id = 0;
	}

	m_uniform_locations.clear();
}

int GLProgram::RegisterUniform(const char* name)
{
	int id = static_cast<int>(m_uniform_locations.size());
	m_uniform_locations.push_back(glGetUniformLocation(m_program_id, name));
	return id;
}

void GLProgram::Uniform1ui(int index, u32 x) const
{
	pxAssert(static_cast<size_t>(index) < m_uniform_locations.size());
	const GLint location = m_uniform_locations[index];
	if (location >= 0)
		glUniform1ui(location, x);
}

void GLProgram::Uniform2ui(int index, u32 x, u32 y) const
{
	pxAssert(static_cast<size_t>(index) < m_uniform_locations.size());
	const GLint location = m_uniform_locations[index];
	if (location >= 0)
		glUniform2ui(location, x, y);
}

void GLProgram::Uniform3ui(int index, u32 x, u32 y, u32 z) const
{
	pxAssert(static_cast<size_t>(index) < m_uniform_locations.size());
	const GLint location = m_uniform_locations[index];
	if (location >= 0)
		glUniform3ui(location, x, y, z);
}

void GLProgram::Uniform4ui(int index, u32 x, u32 y, u32 z, u32 w) const
{
	pxAssert(static_cast<size_t>(index) < m_uniform_locations.size());
	const GLint location = m_uniform_locations[index];
	if (location >= 0)
		glUniform4ui(location, x, y, z, w);
}

void GLProgram::Uniform1i(int index, s32 x) const
{
	pxAssert(static_cast<size_t>(index) < m_uniform_locations.size());
	const GLint location = m_uniform_locations[index];
	if (location >= 0)
		glUniform1i(location, x);
}

void GLProgram::Uniform2i(int index, s32 x, s32 y) const
{
	pxAssert(static_cast<size_t>(index) < m_uniform_locations.size());
	const GLint location = m_uniform_locations[index];
	if (location >= 0)
		glUniform2i(location, x, y);
}

void GLProgram::Uniform3i(int index, s32 x, s32 y, s32 z) const
{
	pxAssert(static_cast<size_t>(index) < m_uniform_locations.size());
	const GLint location = m_uniform_locations[index];
	if (location >= 0)
		glUniform3i(location, x, y, z);
}

void GLProgram::Uniform4i(int index, s32 x, s32 y, s32 z, s32 w) const
{
	pxAssert(static_cast<size_t>(index) < m_uniform_locations.size());
	const GLint location = m_uniform_locations[index];
	if (location >= 0)
		glUniform4i(location, x, y, z, w);
}

void GLProgram::Uniform1f(int index, float x) const
{
	pxAssert(static_cast<size_t>(index) < m_uniform_locations.size());
	const GLint location = m_uniform_locations[index];
	if (location >= 0)
		glUniform1f(location, x);
}

void GLProgram::Uniform2f(int index, float x, float y) const
{
	pxAssert(static_cast<size_t>(index) < m_uniform_locations.size());
	const GLint location = m_uniform_locations[index];
	if (location >= 0)
		glUniform2f(location, x, y);
}

void GLProgram::Uniform3f(int index, float x, float y, float z) const
{
	pxAssert(static_cast<size_t>(index) < m_uniform_locations.size());
	const GLint location = m_uniform_locations[index];
	if (location >= 0)
		glUniform3f(location, x, y, z);
}

void GLProgram::Uniform4f(int index, float x, float y, float z, float w) const
{
	pxAssert(static_cast<size_t>(index) < m_uniform_locations.size());
	const GLint location = m_uniform_locations[index];
	if (location >= 0)
		glUniform4f(location, x, y, z, w);
}

void GLProgram::Uniform2uiv(int index, const u32* v) const
{
	pxAssert(static_cast<size_t>(index) < m_uniform_locations.size());
	const GLint location = m_uniform_locations[index];
	if (location >= 0)
		glUniform2uiv(location, 1, v);
}

void GLProgram::Uniform3uiv(int index, const u32* v) const
{
	pxAssert(static_cast<size_t>(index) < m_uniform_locations.size());
	const GLint location = m_uniform_locations[index];
	if (location >= 0)
		glUniform3uiv(location, 1, v);
}

void GLProgram::Uniform4uiv(int index, const u32* v) const
{
	pxAssert(static_cast<size_t>(index) < m_uniform_locations.size());
	const GLint location = m_uniform_locations[index];
	if (location >= 0)
		glUniform4uiv(location, 1, v);
}

void GLProgram::Uniform2iv(int index, const s32* v) const
{
	pxAssert(static_cast<size_t>(index) < m_uniform_locations.size());
	const GLint location = m_uniform_locations[index];
	if (location >= 0)
		glUniform2iv(location, 1, v);
}

void GLProgram::Uniform3iv(int index, const s32* v) const
{
	pxAssert(static_cast<size_t>(index) < m_uniform_locations.size());
	const GLint location = m_uniform_locations[index];
	if (location >= 0)
		glUniform3iv(location, 1, v);
}

void GLProgram::Uniform4iv(int index, const s32* v) const
{
	pxAssert(static_cast<size_t>(index) < m_uniform_locations.size());
	const GLint location = m_uniform_locations[index];
	if (location >= 0)
		glUniform4iv(location, 1, v);
}

void GLProgram::Uniform2fv(int index, const float* v) const
{
	pxAssert(static_cast<size_t>(index) < m_uniform_locations.size());
	const GLint location = m_uniform_locations[index];
	if (location >= 0)
		glUniform2fv(location, 1, v);
}

void GLProgram::Uniform3fv(int index, const float* v) const
{
	pxAssert(static_cast<size_t>(index) < m_uniform_locations.size());
	const GLint location = m_uniform_locations[index];
	if (location >= 0)
		glUniform3fv(location, 1, v);
}

void GLProgram::Uniform4fv(int index, const float* v) const
{
	pxAssert(static_cast<size_t>(index) < m_uniform_locations.size());
	const GLint location = m_uniform_locations[index];
	if (location >= 0)
		glUniform4fv(location, 1, v);
}

void GLProgram::UniformMatrix2fv(int index, const float* v)
{
	pxAssert(static_cast<size_t>(index) < m_uniform_locations.size());
	const GLint location = m_uniform_locations[index];
	if (location >= 0)
		glUniformMatrix2fv(location, 1, GL_FALSE, v);
}

void GLProgram::UniformMatrix3fv(int index, const float* v)
{
	pxAssert(static_cast<size_t>(index) < m_uniform_locations.size());
	const GLint location = m_uniform_locations[index];
	if (location >= 0)
		glUniformMatrix3fv(location, 1, GL_FALSE, v);
}

void GLProgram::UniformMatrix4fv(int index, const float* v)
{
	pxAssert(static_cast<size_t>(index) < m_uniform_locations.size());
	const GLint location = m_uniform_locations[index];
	if (location >= 0)
		glUniformMatrix4fv(location, 1, GL_FALSE, v);
}

void GLProgram::BindUniformBlock(const char* name, u32 index)
{
	const GLint location = glGetUniformBlockIndex(m_program_id, name);
	if (location >= 0)
		glUniformBlockBinding(m_program_id, location, index);
}

void GLProgram::SetName(const std::string_view name)
{
	if (name.empty())
		return;

#ifdef _DEBUG
	glObjectLabel(GL_PROGRAM, m_program_id, name.length(), name.data());
#endif
}

void GLProgram::SetFormattedName(const char* format, ...)
{
	va_list ap;
	va_start(ap, format);
	std::string n = StringUtil::StdStringFromFormatV(format, ap);
	va_end(ap);
	SetName(n);
}

GLProgram& GLProgram::operator=(GLProgram&& prog)
{
	Destroy();
	m_program_id = prog.m_program_id;
	prog.m_program_id = 0;
	m_vertex_shader_id = prog.m_vertex_shader_id;
	prog.m_vertex_shader_id = 0;
	m_fragment_shader_id = prog.m_fragment_shader_id;
	prog.m_fragment_shader_id = 0;
	m_uniform_locations = std::move(prog.m_uniform_locations);
	return *this;
}
