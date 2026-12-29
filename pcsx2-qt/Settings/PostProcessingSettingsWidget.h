// SPDX-FileCopyrightText: 2002-2026 PCSX2 Dev Team
// SPDX-License-Identifier: GPL-3.0+

#pragma once

#include <QtCore/QSortFilterProxyModel>
#include <QtGui/QStandardItemModel>
#include <QtWidgets/QWidget>

#include "ui_PostProcessingSettingsWidget.h"

#include "SettingsWidget.h"

#include "pcsx2/GS/LibrashaderParams.h"

class QTimer;

class PostProcessingSettingsWidget final : public SettingsWidget
{
	Q_OBJECT

public:
	PostProcessingSettingsWidget(SettingsWindow* settings_dialog, QWidget* parent);
	~PostProcessingSettingsWidget();

private Q_SLOTS:
	void onShadeBoostChanged();
#ifdef ENABLE_LIBRASHADER
	void reloadPreset();
	void onBrowsePresetClicked();
	void onPresetPathChanged(const QString& path);
	void onParameterSearchChanged(const QString& text);
	void onParameterChanged(QStandardItem* item);
	void onResetParametersClicked();
	void onUseGlobalParamsClicked();
#endif

private:
	Ui::PostProcessingSettingsWidget m_ui;

#ifdef ENABLE_LIBRASHADER
	class ParameterDelegate;

	enum Roles
	{
		PARAMETER_ROLE = Qt::UserRole,
		SEARCH_ROLE,
		SLIDER_ROLE,
	};

	LibrashaderParamsContext getParameterContext() const;
	void showParameterMessage(const QString& text);
	void populateParameters();
	void updateParameterEditors();
	void updateUseGlobalParamsButton();
	void saveParameters();
	void applyParameterChanges();

	std::string m_preset_path;
	QTimer* m_preset_timer = nullptr;
	u32 m_load_counter = 0;
	std::vector<LibrashaderParam> m_params;
	QStandardItemModel* m_param_model = nullptr;
	QSortFilterProxyModel* m_param_filter = nullptr;
	QList<QPersistentModelIndex> m_param_editors;
#endif
};
