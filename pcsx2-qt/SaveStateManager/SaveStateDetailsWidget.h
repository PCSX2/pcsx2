// SPDX-FileCopyrightText: 2002-2026 PCSX2 Dev Team
// SPDX-License-Identifier: GPL-3.0+

#pragma once

#include "SaveStateManager/SaveStateModel.h"

#include "GameList.h"

#include <QtWidgets/QWidget>
#include <QtWidgets/QHBoxLayout>

#include <ctime>
 
class SaveStateDetailsWidget : public QWidget
{
	Q_OBJECT

public:
	SaveStateDetailsWidget(QWidget* parent, const GameList::Entry* game_list_entry, SaveState save_state);
	~SaveStateDetailsWidget();

private:
	const GameList::Entry* m_game_list_entry;
	SaveState m_save_state;
	bool m_compatible;

	QHBoxLayout* m_layout = nullptr;

	void loadSaveState();
	void deleteSaveState();
	std::string timeToString(std::time_t time);

};
