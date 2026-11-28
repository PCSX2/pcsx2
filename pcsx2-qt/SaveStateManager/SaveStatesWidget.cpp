// SPDX-FileCopyrightText: 2002-2026 PCSX2 Dev Team
// SPDX-License-Identifier: GPL-3.0+

#include "SaveStateManager/SaveStatesWidget.h"
#include "SaveStateManager/SaveStateDetailsWidget.h"

#include <QtWidgets/QGridLayout>
#include <QtWidgets/QScrollArea>
#include <QtWidgets/QVBoxLayout>

SaveStatesWidget::SaveStatesWidget(QWidget* parent, Game game)
	: QWidget(parent)
	, m_game(game)
{
	m_game_list_entry = GameList::GetEntryBySerialAndCRC(m_game.serial, std::stoul(m_game.crc, nullptr, 16));

	QGridLayout* layout = new QGridLayout(this);
	layout->setContentsMargins(0, 0, 0, 0);

	m_scroll_area = new QScrollArea(this);
	m_container = new QWidget(m_scroll_area);
	m_layout = new QVBoxLayout(m_container);
	m_scroll_area->setWidget(m_container);
	m_scroll_area->setWidgetResizable(true);
	m_scroll_area->setBackgroundRole(QPalette::Base);

	layout->addWidget(m_scroll_area, 0, 0, 1, 1);

	setLayout(layout);
}

SaveStatesWidget::~SaveStatesWidget() = default;

void SaveStatesWidget::showEvent(QShowEvent* event)
{
	QWidget::showEvent(event);
	// Lazy initialization, we create save state list after widget
	// is first time displayed because SaveStateDetailsWidget may
	// load a lot of information from many save states.
	if (!m_initialized)
	{
		m_initialized = true;
		createSaveStatesList();
	}
}

void SaveStatesWidget::createSaveStatesList()
{
	for (const auto& [slot, save_state] : m_game.save_states)
	{
		SaveStateDetailsWidget* save_state_details = new SaveStateDetailsWidget(this, m_game_list_entry, save_state);
		save_state_details->setMinimumWidth(300);
		m_layout->addWidget(save_state_details);
	}

	// Fill remaining space.
	m_layout->addStretch(1);
}

#include "moc_SaveStatesWidget.cpp"
