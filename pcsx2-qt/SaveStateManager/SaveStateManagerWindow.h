// SPDX-FileCopyrightText: 2002-2026 PCSX2 Dev Team
// SPDX-License-Identifier: GPL-3.0+

#pragma once

#include "ui_SaveStateManagerWindow.h"
#include "SaveStateManager/SaveStateModel.h"
#include "SaveStateManager/SaveStatesWidget.h"

#include "common/Pcsx2Defs.h"

#include <QtWidgets/QWidget>

#include <chrono>
#include <map>
#include <string>

class SaveStateManagerWindow final : public QWidget
{
	Q_OBJECT

public:
	SaveStateManagerWindow();
	~SaveStateManagerWindow();

protected:
	bool event(QEvent *e) override;

private Q_SLOTS:
	void onCategoryCurrentRowChanged(int row);

private:
	bool m_prefer_english = false;
	bool m_skip_next_reload_content = false;

	Ui::SaveStateManagerWindow m_ui;
	std::map<std::string, SaveStatesWidget*> m_save_states;

	void reloadWindowContent();
	void reloadGameList();
	void filterGameList(const QString &text);
	void openSaveStatesFolder();

};
