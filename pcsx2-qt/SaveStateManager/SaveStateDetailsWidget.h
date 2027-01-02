// SPDX-FileCopyrightText: 2002-2026 PCSX2 Dev Team
// SPDX-License-Identifier: GPL-3.0+

#pragma once

#include "SaveStateManager/SaveStateModel.h"

#include <QtWidgets/QWidget>
#include <QtWidgets/QHBoxLayout>

#include <ctime>
 
class SaveStateDetailsWidget : public QWidget
{
	Q_OBJECT

public:
	SaveStateDetailsWidget(QWidget* parent, Game game, SaveState save_state);
	~SaveStateDetailsWidget();

private:
	Game m_game;
	SaveState m_save_state;
	bool m_compatible = false;

	QHBoxLayout* m_layout = nullptr;

	void loadSaveState();
	void deleteSaveState();
	std::string timeToString(std::time_t time);

};
