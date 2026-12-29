// SPDX-FileCopyrightText: 2002-2026 PCSX2 Dev Team
// SPDX-License-Identifier: GPL-3.0+

#include "PostProcessingSettingsWidget.h"
#include "QtHost.h"
#include "QtUtils.h"
#include "SettingWidgetBinder.h"
#include "SettingsWindow.h"

#include "pcsx2/Config.h"

#include "common/FileSystem.h"
#include "common/Path.h"
#include "common/StringUtil.h"

#include <QtConcurrent/QtConcurrent>
#include <QtCore/QDir>
#include <QtCore/QTimer>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QScrollBar>
#include <QtWidgets/QSlider>
#include <QtWidgets/QStyle>
#include <QtWidgets/QStyledItemDelegate>

#include <algorithm>

static constexpr int DEFAULT_TV_SHADER_MODE = 0;
static constexpr int DEFAULT_CAS_SHARPNESS = 50;

#ifdef ENABLE_LIBRASHADER
class PostProcessingSettingsWidget::ParameterDelegate final : public QStyledItemDelegate
{
public:
	explicit ParameterDelegate(PostProcessingSettingsWidget* parent)
		: QStyledItemDelegate(parent)
		, m_parent(parent)
	{
	}

	QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override
	{
		QSize size = QStyledItemDelegate::sizeHint(option, index);
		size.rheight() += index.data(SLIDER_ROLE).toBool() ? sliderHeight(option) : 8;
		return size;
	}

	QWidget* createEditor(QWidget* parent, const QStyleOptionViewItem&, const QModelIndex& index) const override
	{
		const LibrashaderParam& param = m_parent->m_params[index.data(PARAMETER_ROLE).toInt()];

		QWidget* editor = new QWidget(parent);
		QHBoxLayout* layout = new QHBoxLayout(editor);
		layout->setContentsMargins(2, 0, 4, 0);
		QSlider* slider = new QSlider(Qt::Horizontal, editor);
		slider->setAccessibleName(index.data().toString());
		slider->setRange(0, LIBRASHADER_SLIDER_STEPS);
		slider->setSingleStep(LIBRASHADER_SLIDER_STEPS / 100);
		slider->setPageStep(LIBRASHADER_SLIDER_STEPS / 10);
		slider->setTracking(false);
		slider->setValue(param.ToSlider(param.value));
		layout->addWidget(slider, 1);

		QLabel* value = new QLabel(QString::fromStdString(param.FormatValue(param.value)), editor);
		value->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
		value->setMinimumWidth(62);
		layout->addWidget(value);
		QtUtils::InstallSettingsWheelFilter(editor);

		const auto update_value = [this, index = QPersistentModelIndex(index), slider, value](int position) {
			if (!index.isValid())
				return;

			LibrashaderParam& param = m_parent->m_params[index.data(PARAMETER_ROLE).toInt()];
			const float new_value = param.FromSlider(position);
			value->setText(QString::fromStdString(param.FormatValue(new_value)));
			if (!slider->isSliderDown() && new_value != param.value)
			{
				param.value = new_value;
				m_parent->saveParameters();
			}
		};
		connect(slider, &QSlider::sliderMoved, editor, update_value);
		connect(slider, &QSlider::valueChanged, editor, update_value);
		return editor;
	}

	void updateEditorGeometry(QWidget* editor, const QStyleOptionViewItem& option, const QModelIndex&) const override
	{
		QRect rect = option.rect;
		rect.setTop(rect.bottom() - sliderHeight(option) + 1);
		editor->setGeometry(rect);
	}

private:
	static int sliderHeight(const QStyleOptionViewItem& option)
	{
		return std::max(option.fontMetrics.height(), option.widget->style()->pixelMetric(QStyle::PM_SliderThickness)) + 6;
	}

	PostProcessingSettingsWidget* m_parent;
};
#endif

PostProcessingSettingsWidget::PostProcessingSettingsWidget(SettingsWindow* settings_dialog, QWidget* parent)
	: SettingsWidget(settings_dialog, parent)
{
	SettingsInterface* sif = dialog()->getSettingsInterface();

	setupTab(m_ui);

	SettingWidgetBinder::BindWidgetToBoolSetting(sif, m_ui.fxaa, "EmuCore/GS", "fxaa", false);
	SettingWidgetBinder::BindWidgetToBoolSetting(sif, m_ui.shadeBoost, "EmuCore/GS", "ShadeBoost", false);
	SettingWidgetBinder::BindWidgetToIntSetting(sif, m_ui.shadeBoostBrightness, m_ui.resetShadeBoostBrightness, "EmuCore/GS", "ShadeBoost_Brightness", Pcsx2Config::GSOptions::DEFAULT_SHADEBOOST_BRIGHTNESS);
	SettingWidgetBinder::BindWidgetToIntSetting(sif, m_ui.shadeBoostContrast, m_ui.resetShadeBoostContrast, "EmuCore/GS", "ShadeBoost_Contrast", Pcsx2Config::GSOptions::DEFAULT_SHADEBOOST_CONTRAST);
	SettingWidgetBinder::BindWidgetToIntSetting(sif, m_ui.shadeBoostGamma, m_ui.resetShadeBoostGamma, "EmuCore/GS", "ShadeBoost_Gamma", Pcsx2Config::GSOptions::DEFAULT_SHADEBOOST_GAMMA);
	SettingWidgetBinder::BindWidgetToIntSetting(sif, m_ui.shadeBoostSaturation, m_ui.resetShadeBoostSaturation, "EmuCore/GS", "ShadeBoost_Saturation", Pcsx2Config::GSOptions::DEFAULT_SHADEBOOST_SATURATION);
	SettingWidgetBinder::BindWidgetToIntSetting(sif, m_ui.tvShader, "EmuCore/GS", "TVShader", DEFAULT_TV_SHADER_MODE);
	SettingWidgetBinder::BindWidgetToIntSetting(sif, m_ui.casMode, "EmuCore/GS", "CASMode", static_cast<int>(Pcsx2Config::GSOptions::DEFAULT_CAS_MODE));
	SettingWidgetBinder::BindWidgetToIntSetting(sif, m_ui.casSharpness, m_ui.resetCasSharpness, "EmuCore/GS", "CASSharpness", DEFAULT_CAS_SHARPNESS);

	connect(m_ui.shadeBoost, &QCheckBox::checkStateChanged, this, &PostProcessingSettingsWidget::onShadeBoostChanged);
	onShadeBoostChanged();

	//: You might find an official translation for this on AMD's website (Spanish version linked): https://www.amd.com/es/technologies/radeon-software-fidelityfx
	dialog()->registerWidgetHelp(m_ui.casMode, tr("Contrast Adaptive Sharpening"), tr("None (Default)"), tr("Enables FidelityFX Contrast Adaptive Sharpening."));

	dialog()->registerWidgetHelp(m_ui.casSharpness, tr("Sharpness"), tr("50%"), tr("Adjusts the strength of Contrast Adaptive Sharpening."));

	dialog()->registerWidgetHelp(m_ui.shadeBoost, tr("Shade Boost"), tr("Unchecked"),
		tr("Allows you to adjust the brightness, contrast, gamma, and saturation of the image."));

	dialog()->registerWidgetHelp(
		m_ui.fxaa, tr("FXAA"), tr("Unchecked"), tr("Applies the FXAA anti-aliasing algorithm to improve the visual quality of games."));

	dialog()->registerWidgetHelp(m_ui.shadeBoostBrightness, tr("Brightness"), tr("50"), tr("Adjusts brightness. 50 is normal."));

	dialog()->registerWidgetHelp(m_ui.shadeBoostContrast, tr("Contrast"), tr("50"), tr("Adjusts contrast. 50 is normal."));

	dialog()->registerWidgetHelp(m_ui.shadeBoostGamma, tr("Gamma"), tr("50"), tr("Adjusts gamma. 50 is normal."));

	dialog()->registerWidgetHelp(m_ui.shadeBoostSaturation, tr("Saturation"), tr("50"), tr("Adjusts saturation. 50 is normal."));

	dialog()->registerWidgetHelp(m_ui.tvShader, tr("TV Shader"), tr("None (Default)"),
		tr("Applies a shader which replicates the visual effects of different styles of television sets."));

#ifdef ENABLE_LIBRASHADER
	SettingWidgetBinder::BindWidgetToBoolSetting(sif, m_ui.librashaderGroup, "EmuCore/GS", "LibrashaderEnabled", false);
	m_ui.librashaderPreset->setText(QString::fromStdString(
		dialog()->getStringValue("EmuCore/GS", "LibrashaderPreset", std::nullopt).value_or(std::string())));
	if (dialog()->isPerGameSettings())
	{
		const std::string global_preset = Host::GetBaseStringSettingValue("EmuCore/GS", "LibrashaderPreset", "");
		if (!global_preset.empty())
			m_ui.librashaderPreset->setPlaceholderText(QString::fromStdString(global_preset));
	}

	m_ui.librashaderUseGlobalParams->setVisible(dialog()->isPerGameSettings());

	m_param_model = new QStandardItemModel(this);
	m_param_filter = new QSortFilterProxyModel(this);
	m_param_filter->setSourceModel(m_param_model);
	m_param_filter->setFilterRole(SEARCH_ROLE);
	m_param_filter->setFilterCaseSensitivity(Qt::CaseInsensitive);

	m_ui.librashaderParams->setModel(m_param_filter);
	m_ui.librashaderParams->setItemDelegate(new ParameterDelegate(this));
	QScrollBar* scrollbar = m_ui.librashaderParams->verticalScrollBar();
	connect(scrollbar, &QScrollBar::valueChanged, this, &PostProcessingSettingsWidget::updateParameterEditors);
	connect(scrollbar, &QScrollBar::rangeChanged, this, &PostProcessingSettingsWidget::updateParameterEditors, Qt::QueuedConnection);
	connect(m_param_model, &QStandardItemModel::itemChanged, this, &PostProcessingSettingsWidget::onParameterChanged);

	m_preset_timer = new QTimer(this);
	m_preset_timer->setSingleShot(true);
	m_preset_timer->setInterval(200);
	connect(m_preset_timer, &QTimer::timeout, this, &PostProcessingSettingsWidget::reloadPreset);
	connect(m_ui.librashaderPreset, &QLineEdit::textChanged, this, &PostProcessingSettingsWidget::onPresetPathChanged);
	connect(m_ui.librashaderParamSearch, &QLineEdit::textChanged, this, &PostProcessingSettingsWidget::onParameterSearchChanged);
	connect(m_ui.librashaderBrowse, &QPushButton::clicked, this, &PostProcessingSettingsWidget::onBrowsePresetClicked);
	connect(m_ui.librashaderClear, &QPushButton::clicked, m_ui.librashaderPreset, &QLineEdit::clear);
	connect(m_ui.librashaderRestoreDefaults, &QPushButton::clicked, this, &PostProcessingSettingsWidget::onResetParametersClicked);
	connect(m_ui.librashaderUseGlobalParams, &QPushButton::clicked, this, &PostProcessingSettingsWidget::onUseGlobalParamsClicked);
	connect(m_ui.librashaderGroup, &QGroupBox::toggled, this, &PostProcessingSettingsWidget::reloadPreset);
	reloadPreset();

	dialog()->registerWidgetHelp(m_ui.librashaderGroup, tr("Shader Preset"), tr("Unchecked"),
		tr("Applies the selected shader preset using librashader. Some shaders may reduce performance."));

	dialog()->registerWidgetHelp(m_ui.librashaderPreset, tr("Preset Path"), tr("None"),
		tr("Specifies the path to the shader preset (.slangp)."));

	dialog()->registerWidgetHelp(m_ui.librashaderRestoreDefaults, tr("Reset Parameters"), tr("N/A"),
		tr("Resets all parameters for the selected preset to their default values."));
	dialog()->registerWidgetHelp(m_ui.librashaderUseGlobalParams, tr("Use Global Values"), tr("N/A"),
		tr("Discards the changes made for this game and restores the global values for this preset."));
	dialog()->registerWidgetHelp(m_ui.librashaderPassList, tr("Shader Passes"), tr("N/A"),
		tr("Shows the order in which the shaders are applied."));
	dialog()->registerWidgetHelp(m_ui.librashaderParamSearch, tr("Search"), tr("N/A"),
		tr("Searches for parameters by name or description."));
	dialog()->registerWidgetHelp(m_ui.librashaderParametersSectionLabel, tr("Parameters"), tr("N/A"),
		dialog()->isPerGameSettings() ? tr("Changes made here only apply to this game.") :
										tr("Saves your settings separately for each preset."));
#else
	m_ui.librashaderGroup->setVisible(false);
#endif
}

PostProcessingSettingsWidget::~PostProcessingSettingsWidget() = default;

void PostProcessingSettingsWidget::onShadeBoostChanged()
{
	const bool enabled = dialog()->getEffectiveBoolValue("EmuCore/GS", "ShadeBoost", false);
	m_ui.shadeBoostBrightness->setEnabled(enabled);
	m_ui.resetShadeBoostBrightness->setEnabled(enabled);
	m_ui.shadeBoostContrast->setEnabled(enabled);
	m_ui.resetShadeBoostContrast->setEnabled(enabled);
	m_ui.shadeBoostGamma->setEnabled(enabled);
	m_ui.resetShadeBoostGamma->setEnabled(enabled);
	m_ui.shadeBoostSaturation->setEnabled(enabled);
	m_ui.resetShadeBoostSaturation->setEnabled(enabled);
}

#ifdef ENABLE_LIBRASHADER
void PostProcessingSettingsWidget::showParameterMessage(const QString& text)
{
	m_ui.librashaderMessage->setText(text);
	m_ui.librashaderMessage->setVisible(!text.isEmpty());
	m_ui.librashaderParams->setVisible(text.isEmpty());
}

void PostProcessingSettingsWidget::reloadPreset()
{
	const bool enabled = m_ui.librashaderGroup->isChecked();
	m_preset_path = Path::ToNativePath(
		StringUtil::StripWhitespace(dialog()->getEffectiveStringValue("EmuCore/GS", "LibrashaderPreset", "")));

	m_preset_timer->stop();
	const u32 counter = ++m_load_counter;
	m_param_editors.clear();
	m_param_model->clear();
	m_params.clear();

	m_ui.librashaderPassList->clear();
	m_ui.librashaderContent->setVisible(enabled);
	m_ui.librashaderParamSearch->setEnabled(false);
	m_ui.librashaderRestoreDefaults->setEnabled(false);
	m_ui.librashaderUseGlobalParams->setEnabled(false);
	if (!enabled)
		return;

	if (m_preset_path.empty())
	{
		showParameterMessage(tr("Select a preset to adjust its parameters."));
		return;
	}

	if (!FileSystem::FileExists(m_preset_path.c_str()))
	{
		showParameterMessage(tr("The selected shader preset could not be found."));
		return;
	}

	showParameterMessage(tr("Loading shader parameters..."));
	QFuture<LibrashaderPresetInfo> future = QtConcurrent::run(LoadLibrashaderPreset, m_preset_path, getParameterContext());
	future.then(this, [this, counter](LibrashaderPresetInfo result) {
		if (counter != m_load_counter)
			return;

		for (const std::string& name : result.pass_names)
			m_ui.librashaderPassList->addItem(QString::fromStdString(name));

		if (result.error != LibrashaderLoadError::None)
		{
			showParameterMessage(result.error == LibrashaderLoadError::ParamsFailed ?
									 tr("Failed to load shader parameters.") :
									 tr("Failed to load the shader preset."));
			return;
		}

		m_params = std::move(result.parameters);
		populateParameters();
		m_ui.librashaderParams->setEnabled(true);
		const bool has_params = m_param_model->rowCount() > 0;
		m_ui.librashaderRestoreDefaults->setEnabled(has_params);
		m_ui.librashaderParamSearch->setEnabled(has_params);
		updateUseGlobalParamsButton();
		onParameterSearchChanged(m_ui.librashaderParamSearch->text());
	});
}

void PostProcessingSettingsWidget::onBrowsePresetClicked()
{
	const QString path = QDir::toNativeSeparators(QFileDialog::getOpenFileName(this, tr("Select Shader Preset"), QString(),
		tr("Shader Presets (*.slangp);;All Files (*.*)")));
	if (!path.isEmpty())
	{
		m_ui.librashaderPreset->setText(path);
		reloadPreset();
	}
}

void PostProcessingSettingsWidget::onPresetPathChanged(const QString& path)
{
	const QString trimmed_path = path.trimmed();
	if (trimmed_path.isEmpty())
	{
		dialog()->removeSettingValue("EmuCore/GS", "LibrashaderPreset");
		reloadPreset();
		return;
	}

	dialog()->setStringSettingValue("EmuCore/GS", "LibrashaderPreset", trimmed_path.toUtf8().constData());

	// don't save to the old preset while the path is being typed
	++m_load_counter;
	m_ui.librashaderParams->setEnabled(false);
	m_ui.librashaderRestoreDefaults->setEnabled(false);
	m_ui.librashaderUseGlobalParams->setEnabled(false);
	m_preset_timer->start();
}

LibrashaderParamsContext PostProcessingSettingsWidget::getParameterContext() const
{
	if (dialog()->isPerGameSettings())
		return LibrashaderParamsContext{dialog()->getSerial(), dialog()->getDiscCRC(), true};

	return {};
}

void PostProcessingSettingsWidget::onUseGlobalParamsClicked()
{
	if (!ClearLibrashaderGameOverrides(m_preset_path, getParameterContext()))
		return;

	reloadPreset();
	g_emu_thread->applySettings();
}

void PostProcessingSettingsWidget::updateUseGlobalParamsButton()
{
	m_ui.librashaderUseGlobalParams->setEnabled(HasLibrashaderGameOverrides(m_preset_path, getParameterContext()));
}

void PostProcessingSettingsWidget::onResetParametersClicked()
{
	if (!ResetLibrashaderParams(m_preset_path, m_params, getParameterContext()))
	{
		QMessageBox::critical(this, tr("Error"), tr("Failed to reset shader parameters."));
		return;
	}

	populateParameters();
	updateParameterEditors();
	applyParameterChanges();
}

void PostProcessingSettingsWidget::saveParameters()
{
	if (!SaveLibrashaderParams(m_preset_path, m_params, getParameterContext()))
	{
		QMessageBox::critical(this, tr("Error"), tr("Failed to save shader parameters."));
		return;
	}

	applyParameterChanges();
}

void PostProcessingSettingsWidget::applyParameterChanges()
{
	// reloadGameSettings won't apply anything if the game has no ini
	g_emu_thread->applySettings();
	updateUseGlobalParamsButton();
}

void PostProcessingSettingsWidget::onParameterSearchChanged(const QString& text)
{
	m_param_filter->setFilterFixedString(text.trimmed());
	m_ui.librashaderParams->scrollToTop();
	if (m_param_model->rowCount() == 0)
	{
		showParameterMessage(tr("This preset has no adjustable parameters."));
	}
	else if (m_param_filter->rowCount() == 0)
	{
		showParameterMessage(tr("No matching parameters."));
	}
	else
	{
		showParameterMessage(QString());
		updateParameterEditors();
	}
}

void PostProcessingSettingsWidget::populateParameters()
{
	m_param_editors.clear();
	m_param_model->clear();
	for (size_t i = 0; i < m_params.size(); i++)
	{
		const LibrashaderParam& param = m_params[i];
		const LibrashaderParam::Control control = param.GetControl();
		if (control == LibrashaderParam::Control::Spacer)
			continue;

		const QString name = QString::fromStdString(param.name);
		QStandardItem* item = new QStandardItem(QString::fromStdString(param.GetLabel()));
		item->setEditable(false);
		item->setData(static_cast<int>(i), PARAMETER_ROLE);
		item->setData(name + QChar('\n') + item->text(), SEARCH_ROLE);
		if (name != item->text())
			item->setToolTip(name);

		if (control == LibrashaderParam::Control::Bool)
		{
			item->setCheckable(true);
			item->setCheckState(param.GetBoolValue() ? Qt::Checked : Qt::Unchecked);
		}
		else if (control == LibrashaderParam::Control::Float)
		{
			item->setTextAlignment(Qt::AlignLeft | Qt::AlignTop);
			item->setData(true, SLIDER_ROLE);
		}

		m_param_model->appendRow(item);
	}
}

void PostProcessingSettingsWidget::onParameterChanged(QStandardItem* item)
{
	if (!item->isCheckable())
		return;

	LibrashaderParam& param = m_params[item->data(PARAMETER_ROLE).toInt()];
	param.SetBoolValue(item->checkState() == Qt::Checked);
	saveParameters();
}

void PostProcessingSettingsWidget::updateParameterEditors()
{
	// only make sliders for what's on screen, it's really slow on big presets otherwise
	QListView* view = m_ui.librashaderParams;
	const QRect viewport = view->viewport()->rect();
	m_param_editors.removeIf([view, &viewport](const QPersistentModelIndex& index) {
		if (!index.isValid())
			return true;
		if (viewport.intersects(view->visualRect(index)))
			return false;

		view->closePersistentEditor(index);
		return true;
	});

	const QModelIndex first = view->indexAt(viewport.topLeft());
	if (!first.isValid())
		return;

	for (int row = first.row(); row < m_param_filter->rowCount(); row++)
	{
		const QModelIndex index = m_param_filter->index(row, 0);
		if (view->visualRect(index).top() > viewport.bottom())
			break;
		if (!index.data(SLIDER_ROLE).toBool() || view->isPersistentEditorOpen(index))
			continue;

		view->openPersistentEditor(index);
		m_param_editors.push_back(index);
	}
}
#endif

#include "moc_PostProcessingSettingsWidget.cpp"
