// SPDX-FileCopyrightText: 2002-2026 PCSX2 Dev Team
// SPDX-License-Identifier: GPL-3.0+

#pragma once

#include "GameDatabase.h"

#include "common/Pcsx2Defs.h"

#include <ctime>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

class ProgressCallback;

struct VMBootParameters;

namespace GameList
{
	enum class EntryType
	{
		PS2Disc,
		PS1Disc,
		ELF,
		Invalid,
		Count
	};

	enum class Region
	{
		NTSC_B,
		NTSC_C,
		NTSC_HK,
		NTSC_J,
		NTSC_K,
		NTSC_T,
		NTSC_U,
		Other,
		PAL_A,
		PAL_AU,
		PAL_AF,
		PAL_BE,
		PAL_E,
		PAL_F,
		PAL_FI,
		PAL_G,
		PAL_GR,
		PAL_I,
		PAL_IN,
		PAL_M,
		PAL_NL,
		PAL_NO,
		PAL_P,
		PAL_PL,
		PAL_R,
		PAL_S,
		PAL_SC,
		PAL_SW,
		PAL_SWI,
		PAL_UK,
		Count
	};

	using CompatibilityRating = GameDatabaseSchema::Compatibility;
	static constexpr u32 CompatibilityRatingCount = static_cast<u32>(GameDatabaseSchema::Compatibility::Perfect) + 1u;

	struct Entry
	{
		EntryType type = EntryType::PS2Disc;
		Region region = Region::Other;
		bool is_favorite = false;
		bool has_custom_settings = false;

		std::string path;
		std::string serial;
		std::string title;
		std::string title_sort;
		std::string title_en;
		u64 total_size = 0;
		std::time_t last_modified_time = 0;
		std::time_t last_played_time = 0;
		std::time_t total_played_time = 0;

		const std::string& GetTitle(bool force_en = false) const
		{
			return title_en.empty() || !force_en ? title : title_en;
		}
		const std::string& GetTitleSort(bool force_en = false) const
		{
			// If there's a separate EN title, then title_sort is in the wrong language and we can't use it
			if (force_en && !title_en.empty())
				return title_en;
			return title_sort.empty() ? title : title_sort;
		}

		u32 crc = 0;

		CompatibilityRating compatibility_rating = CompatibilityRating::Unknown;

		__fi bool IsDisc() const { return (type == EntryType::PS1Disc || type == EntryType::PS2Disc); }
	};

	struct DiscSetEntry
	{
		std::string serial;
		std::string path; // empty if the disc isn't in the game list
		u32 disc_number = 0;
		bool is_current = false;
	};

	const char* EntryTypeToString(EntryType type, bool translate);
	const char* RegionToString(Region region, bool translate);
	const char* RegionToFlagFilename(Region region);
	const char* EntryCompatibilityRatingToString(CompatibilityRating rating, bool translate);

	/// Fills in boot parameters (iso or elf) based on the game list entry.
	void FillBootParametersForEntry(VMBootParameters* params, const Entry* entry);

	/// Populates a game list entry struct with information from the iso/elf.
	/// Do *not* call while the system is running, it will mess with CDVD state.
	bool PopulateEntryFromPath(const std::string& path, GameList::Entry* entry);

	// Game list access. It's the caller's responsibility to hold the lock while manipulating the entry in any way.
	std::unique_lock<std::recursive_mutex> GetLock();
	const Entry* GetEntryByIndex(u32 index);
	const Entry* GetEntryForPath(const char* path);
	const Entry* GetEntryByCRC(u32 crc);
	const Entry* GetEntryBySerialAndCRC(const std::string_view serial, u32 crc);
	u32 GetEntryCount();

	/// Returns the current disc's GameDB disc set in disc order, or an empty list if none exists.
	/// Uses current_path for the current disc and looks up the remaining discs by serial.
	std::vector<DiscSetEntry> GetDiscSetEntries(const std::string_view current_serial, const std::string_view current_path);

	/// Populates the game list with files in the configured directories.
	/// If invalidate_cache is set, all files will be re-scanned.
	/// If only_cache is set, no new files will be scanned, only those present in the cache.
	void Refresh(bool invalidate_cache, bool only_cache = false, ProgressCallback* progress = nullptr);

	/// Re-scans a single entry in the game list.
	bool RescanPath(const std::string& path);

	/// Looks up the serial and CRC for a game in the most efficient manner possible (i.e. cache or scan).
	bool GetSerialAndCRCForFilename(const char* filename, std::string* serial, u32* crc);

	/// Add played time for the specified serial.
	void AddPlayedTimeForSerial(const std::string& serial, std::time_t last_time, std::time_t add_time);
	void ClearPlayedTimeForSerial(const std::string& serial);

	/// Returns the total time played for a game. Requires the game to be scanned in the list.
	std::time_t GetCachedPlayedTimeForSerial(const std::string& serial);

	/// Formats a timestamp to something human readable (e.g. Today, Yesterday, 10/11/12).
	std::string FormatTimestamp(std::time_t timestamp);

	/// Formats a timespan to something human readable (e.g. 1h2m3s or 1 hour).
	std::string FormatTimespan(const std::time_t timespan, const bool long_format = false);

	std::string GetCoverImagePathForEntry(const Entry* entry);
	std::string GetNewCoverImagePathForEntry(const Entry* entry, const char* new_filename, bool use_serial = false);

	/// Downloads covers using the specified URL templates. By default, covers are saved by title, but this can be changed with
	/// the use_serial parameter. save_callback optionall takes the entry and the path the new cover is saved to.
	bool DownloadCovers(const std::vector<std::string>& url_templates, bool use_serial = false, ProgressCallback* progress = nullptr,
		std::function<void(const Entry*, std::string)> save_callback = {});

	// Custom properties support
	void CheckCustomAttributesForPath(const std::string& path, bool& has_custom_title, bool& has_custom_region);
	void SaveCustomTitleForPath(const std::string& path, const std::string& custom_title);
	void SaveCustomRegionForPath(const std::string& path, int custom_region);
	void SaveFavoriteForPath(const std::string& path, bool favorite);
	std::string GetCustomTitleForPath(const std::string& path);

	void SetCustomSettingsForPath(const std::string& path, bool custom_settings);
} // namespace GameList
