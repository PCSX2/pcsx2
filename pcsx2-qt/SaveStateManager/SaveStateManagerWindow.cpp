// SPDX-FileCopyrightText: 2002-2026 PCSX2 Dev Team
// SPDX-License-Identifier: GPL-3.0+

#include "SaveStateManager/SaveStateManagerWindow.h"

#include "common/FileSystem.h"
#include "common/Path.h"
#include "pcsx2/GameDatabase.h"
#include "GameList.h"
#include "Host.h"
#include "QtUtils.h"

#include <QtWidgets/QVBoxLayout>
#include <QLabel>
#include <QUrl>

#include <filesystem>
#include <regex>

SaveStateManagerWindow::SaveStateManagerWindow()
	: QWidget(nullptr)
{
	m_ui.setupUi(this);
	m_ui.gameList->setSizePolicy(QSizePolicy::Minimum, QSizePolicy::Minimum);

	connect(m_ui.gameList, &QListWidget::currentRowChanged, this, &SaveStateManagerWindow::onCategoryCurrentRowChanged);
	connect(m_ui.searchText, &QLineEdit::textChanged, this, &SaveStateManagerWindow::filterGameList);
	connect(m_ui.reload, &QPushButton::clicked, m_ui.searchText, &QLineEdit::clear);
	connect(m_ui.reload, &QPushButton::clicked, this, &SaveStateManagerWindow::reloadGameList);
	connect(m_ui.openSaveStatesFolder, &QPushButton::clicked, this, &SaveStateManagerWindow::openSaveStatesFolder);
	connect(m_ui.close, &QDialogButtonBox::rejected, this, &SaveStateManagerWindow::close);

	reloadWindowContent();
}

SaveStateManagerWindow::~SaveStateManagerWindow() = default;

bool SaveStateManagerWindow::event(QEvent *e)
{
	switch (e->type()) {
	case QEvent::WindowActivate: // Window was activated.
		reloadWindowContent();
		break;
	case QEvent::Move: // Widget's position changed.
	case QEvent::Resize: // Widget's size changed.
	case QEvent::WindowBlocked: // The window is blocked by a modal dialog.
		m_skip_next_reload_content = true;
		break;
	default:
		break;
	}

	return QWidget::event(e);
}

void SaveStateManagerWindow::onCategoryCurrentRowChanged(int row)
{
	m_ui.saveStatesContainer->setCurrentIndex(row);
}

void SaveStateManagerWindow::reloadWindowContent()
{
	if (m_skip_next_reload_content)
	{
		m_skip_next_reload_content = false;
		return;
	}

	m_prefer_english = Host::GetBaseBoolSettingValue("UI", "PreferEnglishGameList", false);
	reloadGameList();
}

void SaveStateManagerWindow::reloadGameList()
{
	QSignalBlocker sb1(m_ui.gameList);
	QSignalBlocker sb2(m_ui.saveStatesContainer);

	// Clear previous state
	while (m_ui.saveStatesContainer->count() > 0)
	{
		QWidget* widget = m_ui.saveStatesContainer->widget(m_ui.saveStatesContainer->count() - 1);
		m_ui.saveStatesContainer->removeWidget(widget);
		widget->deleteLater();
	}

	m_ui.gameList->clear();
	m_save_states.clear();

	// Load list of all saves states with basic info.
	static const std::regex pattern(R"(^([A-Za-z0-9-]+) \(([A-Za-z0-9]{8})\)\.([0-9]{2})\.p2s(?:\.backup)?$)");

	std::map<std::string, Game> games;

	FileSystem::FindResultsArray files;
	FileSystem::FindFiles(EmuFolders::Savestates.c_str(), "*", FILESYSTEM_FIND_FILES, &files);

	for (const auto& file : files)
	{
		std::smatch match;
		const std::string full_path = Path::Canonicalize(file.FileName);
		const std::string filename = std::string(Path::GetFileName(full_path));
		const std::string_view extension = Path::GetExtension(full_path);

		if (std::regex_match(filename, match, pattern))
		{
			const std::string serial = match[1].str();
			const std::string crc_string = match[2].str();
			const u32 crc = std::stoul(crc_string, nullptr, 16);
			const std::string slot = match[3].str();
			const bool is_backup = (extension == "backup");

			const std::string key = serial + "_" + crc_string;
			auto it = games.find(key);
			if (it == games.end())
			{
				Game new_game;
				if (const GameDatabaseSchema::GameEntry* db_entry = GameDatabase::findGame(serial))
				{
					new_game.title = (m_prefer_english && !db_entry->name_en.empty()) ? db_entry->name_en : db_entry->name;
				}
				if (new_game.title.empty())
				{
					new_game.title = tr("Unknown Game").toStdString();
					new_game.title_sort = key;
				}
				else
				{
					new_game.title_sort = new_game.title;
				}
				new_game.serial = serial;
				new_game.crc = crc;

				auto lock = GameList::GetLock();
				const GameList::Entry* game_list_entry = GameList::GetEntryBySerialAndCRC(serial, crc);
				new_game.is_in_game_list = game_list_entry ? true : false;

				it = games.emplace(key, std::move(new_game)).first;
			}

			SaveState save_state;
			save_state.slot = std::stoi(slot);
			save_state.is_backup = is_backup;
			save_state.path = full_path;

			save_state.modified = file.ModificationTime;

			Game& game = it->second;
			game.save_states.emplace(is_backup ? slot + "_backup" : slot, save_state);
		}
	}

	// Original map uses 'serial+crc' as key but we want map to be
	// sorted by value of 'title_sort' so we create new map with
	// 'title_sort' as key.
	std::map<std::string, Game> games_sorted;

	for (const auto& [key, game] : games)
	{
		games_sorted.emplace(game.title_sort, game);
	}

	// We add empty intro screen as first entry in the game list.
	// This will prevent issues if save states of first game can't
	// be diplayed for any reason.
	{
		QWidget* intro = new QWidget(m_ui.saveStatesContainer);
		QVBoxLayout* layout = new QVBoxLayout(intro);
		layout->setAlignment(Qt::AlignCenter);

		const QString title = tr("Warning");
		QLabel* title_label = new QLabel(title, intro);
		QFont font = title_label->font();
		font.setBold(true);
		font.setPointSizeF(14.0f);
		title_label->setFont(font);
		layout->addWidget(title_label);

		const QString text = tr(
			"Save states allow you to temporarily save your progress in a game so that you can jump back "
			"to an exact point in the future. They are NOT a suitable replacement for memory cards as they "
			"are not guaranteed to be compatible across different versions of PCSX2, so when you update "
			"PCSX2 you risk losing all of your save states."
		);
		QLabel* text_label = new QLabel(text, intro);
		text_label->setWordWrap(true);
		layout->addWidget(text_label);

		m_ui.saveStatesContainer->addWidget(intro);

		QListWidgetItem* item = new QListWidgetItem();
		m_ui.gameList->addItem(item);
		item->setHidden(true);
	}

	// Create save state widgets
	for (const auto& [key, game] : games_sorted)
	{
		m_save_states[key] = new SaveStatesWidget(m_ui.saveStatesContainer, game);
		m_ui.saveStatesContainer->addWidget(m_save_states[key]);

		QListWidgetItem* item = new QListWidgetItem();
		QString text = tr("%1\n%2 (%3)\nSave States: %4")
				.arg(game.title)
				.arg(game.serial)
				.arg(fmt::format("{:08X}", game.crc))
				.arg(game.save_states.size());
		item->setText(text);
		item->setIcon(QIcon::fromTheme("save-3-line"));
		m_ui.gameList->addItem(item);
	}

	m_ui.gameList->clearSelection();
	m_ui.gameList->setCurrentRow(0);
	m_ui.saveStatesContainer->setCurrentIndex(0);
}

void SaveStateManagerWindow::filterGameList(const QString &text)
{
	// We skip the first entry because it belongs to the intro screen and
	// is always hidden in the list. See code in reloadGameList function.
	for (int i = 1; i < m_ui.gameList->count(); i++) {
		auto *item = m_ui.gameList->item(i);
		item->setHidden(!item->text().contains(text, Qt::CaseInsensitive));
	}
}

void SaveStateManagerWindow::openSaveStatesFolder()
{
	QString path = QString::fromStdString(EmuFolders::Savestates);
	if (!path.isEmpty())
		QtUtils::OpenURL(QtUtils::GetRootWidget(this), QUrl::fromLocalFile(path));
}

#include "moc_SaveStateManagerWindow.cpp"
