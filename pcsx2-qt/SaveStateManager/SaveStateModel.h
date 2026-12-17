// SPDX-FileCopyrightText: 2002-2026 PCSX2 Dev Team
// SPDX-License-Identifier: GPL-3.0+

#pragma once

#include "common/Pcsx2Defs.h"

#include <ctime>
#include <map>
#include <string>

struct SaveState
{
	s32 slot;
	bool is_backup = false;
	std::string path;
	std::time_t modified;
};

struct Game
{
	std::string title;
	std::string title_sort;
	std::string serial;
	std::string crc;

	bool is_in_game_list = false;

	std::map<std::string, SaveState> save_states;
};
