// SPDX-FileCopyrightText: 2002-2026 PCSX2 Dev Team
// SPDX-License-Identifier: GPL-3.0+

#pragma once

#include "SaveStateManager/SaveStateModel.h"

#include "GameList.h"

#include <QtWidgets/QWidget>

#include <map>

class QScrollArea;
class QGridLayout;
class QVBoxLayout;

class SaveStateManagerWindow;

class SaveStatesWidget : public QWidget
{
	Q_OBJECT

public:
	SaveStatesWidget(QWidget* parent, Game game);
	~SaveStatesWidget();

protected:
	void showEvent(QShowEvent* event) override;

private:
	bool m_initialized = false;
	Game m_game;
	const GameList::Entry* m_game_list_entry;

	QScrollArea* m_scroll_area = nullptr;
	QWidget* m_container = nullptr;
	QVBoxLayout* m_layout = nullptr;

	void createSaveStatesList();

};
