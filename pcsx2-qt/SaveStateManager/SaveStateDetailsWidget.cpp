// SPDX-FileCopyrightText: 2002-2026 PCSX2 Dev Team
// SPDX-License-Identifier: GPL-3.0+

#include "SaveStateManager/SaveStateDetailsWidget.h"

#include "common/Error.h"
#include "common/Path.h"
#include "common/Pcsx2Defs.h"
#include "pcsx2/SaveState.h"
#include "GameList.h"
#include "QtHost.h"
#include "QtUtils.h"

#include <QtWidgets/QLabel>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QHBoxLayout>
#include <QFile>
#include <QMessageBox>

#include <filesystem>
#include <iomanip>
#include <locale>
#include <sstream>
#include <string>

SaveStateDetailsWidget::SaveStateDetailsWidget(QWidget* parent, Game game, SaveState save_state)
	: QWidget(parent)
	, m_game(game)
	, m_save_state(save_state)
{
	QHBoxLayout* layout = new QHBoxLayout(this);

	// Screenshot
	{
		QLabel *screenshot = new QLabel(this);
		screenshot->setFixedSize(240, 180);
		screenshot->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
		screenshot->setStyleSheet("background-color: black;");

		u32 width, height;
		std::vector<u32> pixels;
		if (SaveState_ReadScreenshot(m_save_state.path, &width, &height, &pixels))
		{
			QImage image(reinterpret_cast<const uchar*>(pixels.data()),
						width, height, width * sizeof(u32), QImage::Format_RGBA8888);
			QPixmap pixmap = QPixmap::fromImage(image.copy())
						.scaled(screenshot->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation);
			screenshot->setPixmap(pixmap);
		}

		layout->addWidget(screenshot);
	}

	QVBoxLayout* details = new QVBoxLayout();
	details->setContentsMargins(0, 0, 0, 0);

	// Title
	{
		QString title;
		if (m_save_state.is_backup)
			title = tr("Backup Slot %1").arg(std::to_string(m_save_state.slot));
		else
			title = tr("Slot %1").arg(std::to_string(m_save_state.slot));
		QLabel* label = new QLabel(title, this);
		QFont label_font(label->font());
		label_font.setPointSizeF(14.0f);
		label->setFont(label_font);
		details->addWidget(label);
	}

	// Modified
	{
		const QString modified = tr("Saved %1").arg(timeToString(m_save_state.modified));
		QLabel* label = new QLabel(modified, this);
		details->addWidget(label);
	}

	// Filename
	{
		const QString filename = tr("Filename: %1").arg(m_save_state.path);
		QLabel* label = new QLabel(filename, this);
		details->addWidget(label);
	}

	Error compatibility_error;
	// Compatible
	{
		m_compatible = SaveState_CheckVersion(m_save_state.path, &compatibility_error);
		const QString compatible_text = tr("Compatible: %1").arg(m_compatible ? tr("Yes") : tr("No") + "❗");
		QLabel* label = new QLabel(compatible_text, this);
		if (!m_compatible)
			label->setToolTip(QString::fromStdString(compatibility_error.GetDescription()));
		details->addWidget(label);
	}

	// Fill remaining space.
	details->addStretch(1);

	QHBoxLayout* buttons_layout = new QHBoxLayout();
	buttons_layout->setAlignment(Qt::AlignRight);

	// Load save state button
	{
		QPushButton *button = new QPushButton(tr("Load"), this);
		if (!m_game.is_in_game_list)
		{
			button->setEnabled(false);
			button->setToolTip(tr("This game is not in the game list."));
		}
		else if (!m_compatible)
		{
			button->setEnabled(false);
			button->setToolTip(QString::fromStdString(compatibility_error.GetDescription()));
		}
		buttons_layout->addWidget(button, 0, Qt::AlignRight);
		connect(button, &QPushButton::clicked, this, &SaveStateDetailsWidget::loadSaveState);
	}

	// Delete button
	{
		QPushButton *button = new QPushButton(tr("Delete"), this);
		buttons_layout->addWidget(button, 0, Qt::AlignRight);
		connect(button, &QPushButton::clicked, this, &SaveStateDetailsWidget::deleteSaveState);
	}

	details->addLayout(buttons_layout);
	layout->addLayout(details);
}

SaveStateDetailsWidget::~SaveStateDetailsWidget() = default;

void SaveStateDetailsWidget::loadSaveState()
{
	auto lock = GameList::GetLock();
	const GameList::Entry* game_list_entry = GameList::GetEntryBySerialAndCRC(m_game.serial, std::stoul(m_game.crc, nullptr, 16));

	if (game_list_entry == nullptr)
	{
		QMessageBox::critical(this, tr("Error"), tr("Failed to load save state. This game is not in the game list."));
		return;
	}

	std::shared_ptr<VMBootParameters> params = std::make_shared<VMBootParameters>();
	GameList::FillBootParametersForEntry(params.get(), game_list_entry);
	params->save_state = m_save_state.path;
	g_emu_thread->startVM(std::move(params));

	window()->close();
}

void SaveStateDetailsWidget::deleteSaveState()
{
	if (QMessageBox::question(this,
		tr("Delete File"), tr("Are you sure you want to delete this save state?"),
		QMessageBox::Yes | QMessageBox::No) == QMessageBox::No)
	{
		return;
	}

	if (!QFile::remove(QString::fromStdString(m_save_state.path)))
	{
		QMessageBox::critical(this, tr("Error"), tr("Failed to delete save state file."));
		return;
	}
	this->deleteLater();
}

std::string SaveStateDetailsWidget::timeToString(std::time_t time)
{
	std::tm lt{};

#ifdef _MSC_VER
	localtime_s(&lt, &time);
#else
	localtime_r(&time, &lt);
#endif

	std::ostringstream out;
	out.imbue(std::locale(""));
	out << std::put_time(&lt, "%c");
	return out.str();
}

#include "moc_SaveStateDetailsWidget.cpp"
