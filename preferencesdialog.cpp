//-----------------------------------------------------------------------------
// This file is part of AEO-Light
//
// Copyright (c) 2016-2025 University of South Carolina
//
// This program is free software; you can redistribute it and/or modify it
// under the terms of the GNU General Public License as published by the
// Free Software Foundation; either version 2 of the License, or (at your
// option) any later version.
//
// AEO-Light is distributed in the hope that it will be useful, but
// WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY
// or FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License
// for more details.
//
// You should have received a copy of the GNU General Public License along
// with this program; if not, write to the Free Software Foundation, Inc.,
// 59 Temple Place, Suite 330, Boston, MA 02111-1307 USA
//
// Funding for AEO-Light development was provided through a grant from the
// National Endowment for the Humanities
//-----------------------------------------------------------------------------
#include "applanguage.h"
#include "appfont.h"
#include "appshortcuts.h"
#include "preferencesdialog.h"
#include "ui_preferencesdialog.h"

#include <QEvent>
#include <QSignalBlocker>

#include <algorithm>
#include <QFileDialog>
#include <QStandardPaths>
#include <QSettings>
#include <QDebug>
#include <QMessageBox>
#include <QGuiApplication>
#include <QScreen>
#include <QComboBox>
#include <QFontComboBox>
#include <QFormLayout>
#include <QKeySequenceEdit>
#include <QLabel>
#include <QGridLayout>
#include <QPushButton>
#include <QScrollArea>
#include <QFrame>
#include <QTabWidget>
#include <QVBoxLayout>

static bool ReadShowHelpTextPreference(QSettings &settings, bool defaultValue = true)
{
	settings.beginGroup("ui");
	const bool hasUiSetting = settings.contains("show-help-text");
	bool showHelpText = settings.value("show-help-text", defaultValue).toBool();
	settings.endGroup();

	if(!hasUiSetting)
	{
		settings.beginGroup("extraction");
		if(settings.contains("show-audio-help-text"))
			showHelpText = settings.value("show-audio-help-text", defaultValue).toBool();
		settings.endGroup();
	}

	return showHelpText;
}

preferencesdialog::preferencesdialog(QWidget *parent) :
	QDialog(parent),
	ui(new Ui::preferencesdialog),
	settingsSearchEdit(NULL),
	frameCropProjectText(NULL),
	compactModeCheckBox(NULL),
	skipLicenseAgreementCheckBox(NULL),
	embeddedPreviewCheckBox(NULL),
	embeddedPreviewStrictAspectCheckBox(NULL),
	embeddedPreviewBadgeColorComboBox(NULL),
	layoutResolutionProfileComboBox(NULL),
	layoutProfileBadgeCheckBox(NULL),
	fontScaleComboBox(NULL),
	fontFamilyComboBox(NULL)
{
	ui->setupUi(this);

	settings = new QSettings;
	const QRect baseTabRect = ui->tabWidget ? ui->tabWidget->geometry() : QRect();
	const QRect baseButtonsRect = ui->horizontalLayoutWidget ?
			ui->horizontalLayoutWidget->geometry() : QRect();
	const int baseDialogHeight = height();
	int tabTop = baseTabRect.y();
	auto applyDialogHeight = [&](int targetHeight)
	{
		const int safeTargetHeight = std::max(360, targetHeight);
		if(safeTargetHeight != height())
			resize(width(), safeTargetHeight);
		const int delta = height() - baseDialogHeight;
		if(ui->horizontalLayoutWidget && baseButtonsRect.isValid())
		{
			QRect buttonRect = baseButtonsRect;
			buttonRect.moveTop(baseButtonsRect.top() + delta);
			ui->horizontalLayoutWidget->setGeometry(buttonRect);
		}
		if(ui->tabWidget && baseTabRect.isValid())
		{
			QRect tabRectGrow = baseTabRect;
			tabRectGrow.moveTop(tabTop);
			const int bottom = ui->horizontalLayoutWidget ?
					ui->horizontalLayoutWidget->geometry().top() - 8 :
					height() - 50;
			tabRectGrow.setHeight(std::max(120, bottom - tabTop));
			ui->tabWidget->setGeometry(tabRectGrow);
		}
	};

	settings->beginGroup("ui");
	if(settings->contains("preferences-dialog-geometry"))
	{
		restoreGeometry(
				settings->value("preferences-dialog-geometry").toByteArray());
	}
	settings->endGroup();
	// Keep a comfortable minimum height so the General tab does not look clipped.
	// If a previously saved geometry is smaller than this, we lift it safely.
	const int preferredDialogHeight = 640;
	int targetHeight = preferredDialogHeight;
	QScreen *screenForSize = this->screen();
	if(!screenForSize) screenForSize = QGuiApplication::primaryScreen();
	if(screenForSize)
	{
		const int maxSafeHeight = std::max(320,
				screenForSize->availableGeometry().height() - 60);
		targetHeight = std::min(targetHeight, maxSafeHeight);
	}
	applyDialogHeight(targetHeight);

	// Add a simple searchable filter so users can quickly jump to options.
	QLabel *searchLabel = new QLabel(tr("Search:"), this);
	searchLabel->setObjectName("searchLabel");
	searchLabel->setGeometry(16, 44, 64, 24);
	settingsSearchEdit = new QLineEdit(this);
	settingsSearchEdit->setGeometry(80, 42, 250, 28);
	settingsSearchEdit->setPlaceholderText(tr("Filter by option name..."));
	settingsSearchEdit->setClearButtonEnabled(true);
	QLabel *languageLabel = new QLabel(tr("Language"), this);
	languageLabel->setObjectName("languageLabel");
	languageLabel->setGeometry(340, 44, 70, 24);
	QComboBox *languageChoice = new QComboBox(this);
	languageChoice->setObjectName("languageChoice");
	languageChoice->setGeometry(412, 42, 150, 28);
	languageChoice->addItem(QString("English"), QString("en"));
	languageChoice->addItem(QString("Nederlands"), QString("nl"));
	const int languageIndex = languageChoice->findData(AppLanguage::code());
	languageChoice->setCurrentIndex(languageIndex < 0 ? 0 : languageIndex);
	connect(languageChoice, static_cast<void (QComboBox::*)(int)>(&QComboBox::currentIndexChanged),
			this, [languageChoice](int row) {
		if(row >= 0)
			AppLanguage::setCode(languageChoice->itemData(row).toString());
	});
	QRect tabRect = ui->tabWidget->geometry();
	tabTop = tabRect.y() + 32;
	applyDialogHeight(height());

	// Make the General tab scrollable so added preference options never
	// get clipped behind the tab panel frame on smaller windows/scales.
	QScrollArea *generalScrollArea = NULL;
	if(ui->verticalLayoutWidget && ui->generalTab)
	{
		QWidget *generalContent = ui->verticalLayoutWidget;
		const QRect contentRect = generalContent->geometry();
		generalScrollArea = new QScrollArea(ui->generalTab);
		generalScrollArea->setObjectName("generalScrollArea");
		generalScrollArea->setWidgetResizable(true);
		generalScrollArea->setFrameShape(QFrame::NoFrame);
		generalScrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
		generalContent->setParent(generalScrollArea);
		generalScrollArea->setWidget(generalContent);
		QVBoxLayout *generalLayout = new QVBoxLayout(ui->generalTab);
		generalLayout->setContentsMargins(6, 6, 6, 6);
		generalLayout->addWidget(generalScrollArea);
		Q_UNUSED(contentRect);
	}

	QStringList l;

	l = QStandardPaths::standardLocations(QStandardPaths::DocumentsLocation);

	if(l.size()) sysRead = l.at(0);
	else sysRead = "/";

	sysWrite = QStandardPaths::writableLocation(
			QStandardPaths::DocumentsLocation);

	settings->beginGroup("default-folder");
	ui->sourceText->setText(settings->value("source", sysRead).toString());
	ui->projectText->setText(settings->value("project", sysWrite).toString());
    ui->exportText->setText(settings->value("export", sysWrite).toString());
    ui->importText->setText(settings->value("import", sysRead).toString());
	QString frameCropProjects = settings->value("frame-crop-project").toString().trimmed();
	if(frameCropProjects.isEmpty())
		frameCropProjects = ui->projectText->text();
    settings->endGroup();

	if(ui->gridLayout && ui->gridLayoutWidget)
	{
		if(ui->verticalSpacer)
			ui->gridLayout->removeItem(ui->verticalSpacer);
		QLabel *frameCropProjectLabel = new QLabel(tr("Frame crop-projecten"), ui->gridLayoutWidget);
		frameCropProjectLabel->setAlignment(Qt::AlignRight | Qt::AlignTrailing | Qt::AlignVCenter);
		frameCropProjectText = new QLineEdit(ui->gridLayoutWidget);
		frameCropProjectText->setText(frameCropProjects);
		QPushButton *browseFrameCropProject = new QPushButton(tr("Browse"), ui->gridLayoutWidget);
		browseFrameCropProject->setAutoDefault(false);
		ui->gridLayout->addWidget(frameCropProjectLabel, 4, 0);
		ui->gridLayout->addWidget(frameCropProjectText, 4, 1);
		ui->gridLayout->addWidget(browseFrameCropProject, 4, 2);
		if(ui->verticalSpacer)
			ui->gridLayout->addItem(ui->verticalSpacer, 5, 1);
		QRect gridRect = ui->gridLayoutWidget->geometry();
		const int rowHeight = std::max(32, frameCropProjectText->sizeHint().height() + 10);
		gridRect.setHeight(std::max(gridRect.height(), rowHeight * 5 + 12));
		ui->gridLayoutWidget->setGeometry(gridRect);
		connect(browseFrameCropProject, &QPushButton::clicked, this, [this]() {
			BrowseForFolder(
					frameCropProjectText,
					"Default Frame crop project folder",
					sysWrite);
		});
		connect(frameCropProjectText, &QLineEdit::editingFinished, this, [this]() {
			ValidateFolder(sysWrite);
		});
	}

	const bool showHelpText = ReadShowHelpTextPreference(*settings, true);
	settings->beginGroup("ui");
	ui->skipCloseConfirmCheckBox->setChecked(
			settings->value("skip-close-confirmation", false).toBool());
	ui->showHelpTextCheckBox->setChecked(showHelpText);
	const bool compactModeEnabled =
			settings->value("compact-mode", false).toBool();
	const bool skipLicenseAgreement =
			settings->value("skip-license-agreement", false).toBool();
	const bool embeddedPreviewEnabled =
			settings->value("embed-preview-beta", false).toBool();
	const bool embeddedPreviewStrictAspect =
			settings->value("embed-preview-lock-aspect", true).toBool();
	const QString embeddedPreviewBadgeColor =
			settings->value("embed-preview-badge-color", "purple")
					.toString().toLower().trimmed();
	const QString layoutResolutionProfile = settings->value(
			"layout-resolution-profile", "auto")
			.toString().toLower().trimmed();
	const bool showLayoutProfileBadge =
			settings->value("show-layout-profile-badge", true).toBool();
	QString theme = settings->value("theme", "light").toString().toLower();
	ui->themeComboBox->setCurrentIndex(theme == "dark" ? 1 : 0);
	QString mode = settings->value("window-layout-mode", "").toString().toLower();
	if(mode.isEmpty())
	{
		bool legacyDual = settings->value("window-layout-dual-screen", false).toBool();
		bool legacySingle = settings->value("window-layout-single-fill", false).toBool();
		if(legacyDual)
			mode = "dual";
		else if(legacySingle)
			mode = "single";
		else
			mode = "standard";
	}
	if(mode == "single")
		ui->windowLayoutModeComboBox->setCurrentIndex(1);
	else if(mode == "dual")
		ui->windowLayoutModeComboBox->setCurrentIndex(2);
	else if(mode == "dual-full")
		ui->windowLayoutModeComboBox->setCurrentIndex(3);
	else if(mode == "split-programs")
		ui->windowLayoutModeComboBox->setCurrentIndex(4);
	else
		ui->windowLayoutModeComboBox->setCurrentIndex(0);
	ui->windowLayoutSwapCheckBox->setChecked(
			settings->value("window-layout-dual-swap", false).toBool());
	settings->endGroup();

	compactModeCheckBox = new QCheckBox(
			"Compact mode (minder tekst, compactere weergave)",
			ui->verticalLayoutWidget);
	compactModeCheckBox->setChecked(compactModeEnabled);
	ui->verticalLayout->insertWidget(3, compactModeCheckBox);
	skipLicenseAgreementCheckBox = new QCheckBox(
			"License agreement na eerste acceptatie niet meer tonen",
			ui->verticalLayoutWidget);
	skipLicenseAgreementCheckBox->setChecked(skipLicenseAgreement);
	ui->verticalLayout->insertWidget(6, skipLicenseAgreementCheckBox);
	embeddedPreviewCheckBox = new QCheckBox(
			"Preview insluiten in hoofdpaneel (beta, herstart aanbevolen)",
			ui->verticalLayoutWidget);
	embeddedPreviewCheckBox->setChecked(embeddedPreviewEnabled);
	ui->verticalLayout->insertWidget(7, embeddedPreviewCheckBox);
	embeddedPreviewStrictAspectCheckBox = new QCheckBox(
			"Lock preview aspect strictly (embedded preview)",
			ui->verticalLayoutWidget);
	embeddedPreviewStrictAspectCheckBox->setChecked(
			embeddedPreviewStrictAspect);
	embeddedPreviewStrictAspectCheckBox->setEnabled(embeddedPreviewEnabled);
	ui->verticalLayout->insertWidget(8, embeddedPreviewStrictAspectCheckBox);
	QLabel *embeddedPreviewBadgeColorLabel = new QLabel(
			"Kleur BETA-badge (ingesloten preview):", ui->verticalLayoutWidget);
	embeddedPreviewBadgeColorComboBox = new QComboBox(ui->verticalLayoutWidget);
	embeddedPreviewBadgeColorComboBox->addItem(
			"Automatisch op basis van thema", "auto");
	embeddedPreviewBadgeColorComboBox->addItem("Paars (standaard)", "purple");
	embeddedPreviewBadgeColorComboBox->addItem("Blauw", "blue");
	embeddedPreviewBadgeColorComboBox->addItem("Groen", "green");
	embeddedPreviewBadgeColorComboBox->addItem("Oranje", "orange");
	embeddedPreviewBadgeColorComboBox->addItem("Rood", "red");
	embeddedPreviewBadgeColorComboBox->addItem("Grijs", "gray");
	int badgeColorIndex = embeddedPreviewBadgeColorComboBox->findData(
			embeddedPreviewBadgeColor);
	if(badgeColorIndex < 0) badgeColorIndex = 0;
	embeddedPreviewBadgeColorComboBox->setCurrentIndex(badgeColorIndex);
	embeddedPreviewBadgeColorLabel->setEnabled(embeddedPreviewEnabled);
	embeddedPreviewBadgeColorComboBox->setEnabled(embeddedPreviewEnabled);
	ui->verticalLayout->insertWidget(9, embeddedPreviewBadgeColorLabel);
	ui->verticalLayout->insertWidget(10, embeddedPreviewBadgeColorComboBox);
	QLabel *layoutResolutionProfileLabel = new QLabel(
			"UI-layout resolutieprofiel:",
			ui->verticalLayoutWidget);
	layoutResolutionProfileComboBox = new QComboBox(ui->verticalLayoutWidget);
	layoutResolutionProfileComboBox->addItem("Auto (aanbevolen)", "auto");
	layoutResolutionProfileComboBox->addItem("HD (compact)", "hd");
	layoutResolutionProfileComboBox->addItem("FHD (standaard)", "fhd");
	layoutResolutionProfileComboBox->addItem("4K/UHD (ruimer)", "4k");
	int layoutProfileIndex = layoutResolutionProfileComboBox->findData(
			layoutResolutionProfile);
	if(layoutProfileIndex < 0 && layoutResolutionProfile == "uhd")
		layoutProfileIndex = layoutResolutionProfileComboBox->findData("4k");
	if(layoutProfileIndex < 0)
		layoutProfileIndex = 0;
	layoutResolutionProfileComboBox->setCurrentIndex(layoutProfileIndex);

	QLabel *layoutResolutionProfileHelpLabel = new QLabel(
			"Auto kiest op basis van monitorresolutie. "
			"Kies HD/FHD/4K om het paneelgedrag handmatig te forceren.",
			ui->verticalLayoutWidget);
	layoutResolutionProfileHelpLabel->setObjectName(
			"layoutResolutionProfileHelpLabel");
	layoutResolutionProfileHelpLabel->setWordWrap(true);
	const int spacerIndex = std::max(0, ui->verticalLayout->count() - 1);
	ui->verticalLayout->insertWidget(spacerIndex, layoutResolutionProfileLabel);
	ui->verticalLayout->insertWidget(spacerIndex + 1, layoutResolutionProfileComboBox);
	ui->verticalLayout->insertWidget(spacerIndex + 2, layoutResolutionProfileHelpLabel);
	layoutProfileBadgeCheckBox = new QCheckBox(
			"Toon layoutprofiel-badge in statusbalk",
			ui->verticalLayoutWidget);
	layoutProfileBadgeCheckBox->setChecked(showLayoutProfileBadge);
	ui->verticalLayout->insertWidget(spacerIndex + 3, layoutProfileBadgeCheckBox);
	QLabel *fontFamilyLabel = new QLabel(tr("Lettertypekeuze"), ui->verticalLayoutWidget);
	fontFamilyComboBox = new QFontComboBox(ui->verticalLayoutWidget);
	const QString chosenFamily = AppFont::family();
	if(!chosenFamily.isEmpty())
		fontFamilyComboBox->setCurrentFont(QFont(chosenFamily));
	ui->verticalLayout->insertWidget(spacerIndex + 4, fontFamilyLabel);
	ui->verticalLayout->insertWidget(spacerIndex + 5, fontFamilyComboBox);
	QLabel *fontScaleLabel = new QLabel(tr("Lettergrootte"), ui->verticalLayoutWidget);
	fontScaleComboBox = new QComboBox(ui->verticalLayoutWidget);
	fontScaleComboBox->addItem(tr("Standaard"), 100);
	fontScaleComboBox->addItem(tr("Groot"), 130);
	fontScaleComboBox->addItem(tr("Extra groot"), 160);
	const int fontIndex = fontScaleComboBox->findData(AppFont::percent());
	fontScaleComboBox->setCurrentIndex(fontIndex < 0 ? 0 : fontIndex);
	QLabel *fontScaleHelpLabel = new QLabel(
			tr("Voor 4K-schermen kun je een groter lettertype kiezen. Dat geldt voor alle teksten."),
			ui->verticalLayoutWidget);
	fontScaleHelpLabel->setWordWrap(true);
	ui->verticalLayout->insertWidget(spacerIndex + 6, fontScaleLabel);
	ui->verticalLayout->insertWidget(spacerIndex + 7, fontScaleComboBox);
	ui->verticalLayout->insertWidget(spacerIndex + 8, fontScaleHelpLabel);
	QWidget *shortcutPage = new QWidget(ui->tabWidget);
	QFormLayout *shortcutForm = new QFormLayout(shortcutPage);
	const QVector<AppShortcut> shortcuts = AppShortcuts::all();
	for(int i = 0; i < shortcuts.size(); ++i)
	{
		QKeySequenceEdit *edit = new QKeySequenceEdit(AppShortcuts::sequence(shortcuts.at(i).id), shortcutPage);
		edit->setObjectName(shortcuts.at(i).id);
		shortcutForm->addRow(tr(shortcuts.at(i).label.toUtf8().constData()), edit);
		shortcutEdits.append(edit);
	}
	ui->tabWidget->addTab(shortcutPage, tr("Sneltoetsen"));
	applyDialogHeight(height());
	if(ui->generalTab)
	{
		const int generalIndex = ui->tabWidget->indexOf(ui->generalTab);
		if(generalIndex >= 0)
			ui->tabWidget->setCurrentIndex(generalIndex);
	}

	PopulateMonitorChoices();
	settings->beginGroup("ui");
	int targetMonitor = settings->value("window-layout-target-monitor", 0).toInt();
	settings->endGroup();
	int monitorComboIndex = ui->windowLayoutMonitorComboBox->findData(targetMonitor);
	if(monitorComboIndex < 0) monitorComboIndex = 0;
	ui->windowLayoutMonitorComboBox->setCurrentIndex(monitorComboIndex);
	UpdateWindowLayoutControls();
	InstallInlineHelpIcons();
	ApplyHelpTextVisibility(showHelpText);

	ui->sourceText->setPlaceholderText(sysRead);
	ui->projectText->setPlaceholderText(sysWrite);
    ui->exportText->setPlaceholderText(sysWrite);
    ui->importText->setPlaceholderText(sysRead);

    connect(
        ui->browseForSourceButton, &QPushButton::clicked,
        this, [this](){
            BrowseForFolder(
                ui->sourceText,
                "Default Source Scan Folder",
                sysRead);
            }
        );
    connect(
        ui->browseForProjectButton, &QPushButton::clicked,
        this, [this](){
            BrowseForFolder(
                ui->projectText,
                "Default AEO Project File Folder",
                sysWrite);
        }
        );
    connect(
        ui->browseForExportButton, &QPushButton::clicked,
        this, [this](){
            BrowseForFolder(
                ui->exportText,
                "Default Export Folder",
                sysWrite);
        }
        );
    connect(
        ui->browseForImportButton, &QPushButton::clicked,
        this, [this](){
            BrowseForFolder(
                ui->importText,
                "Default Import Folder",
                sysRead);
        }
        );

    connect(
        ui->sourceText, &QLineEdit::editingFinished,
        this, [this](){ ValidateFolder(sysRead); } );
    connect(
        ui->projectText, &QLineEdit::editingFinished,
        this, [this](){ ValidateFolder(sysWrite); } );
    connect(
        ui->exportText, &QLineEdit::editingFinished,
        this, [this](){ ValidateFolder(sysWrite); } );
    connect(
        ui->importText, &QLineEdit::editingFinished,
        this, [this](){ ValidateFolder(sysRead); } );


    connect(
        ui->discardButton, &QPushButton::clicked,
        this, &preferencesdialog::reject);
    connect(
        ui->saveButton, &QPushButton::clicked,
        this, &preferencesdialog::Save);
	connect(
		ui->windowLayoutModeComboBox,
		static_cast<void(QComboBox::*)(int)>(&QComboBox::currentIndexChanged),
		this, &preferencesdialog::UpdateWindowLayoutControls);
	connect(ui->showHelpTextCheckBox, &QCheckBox::toggled,
			this, &preferencesdialog::ApplyHelpTextVisibility);
	connect(settingsSearchEdit, &QLineEdit::textChanged,
			this, &preferencesdialog::ApplySettingsSearchFilter);
	connect(embeddedPreviewCheckBox, &QCheckBox::toggled,
			embeddedPreviewStrictAspectCheckBox, &QWidget::setEnabled);
	connect(embeddedPreviewCheckBox, &QCheckBox::toggled,
			embeddedPreviewBadgeColorLabel, &QWidget::setEnabled);
	connect(embeddedPreviewCheckBox, &QCheckBox::toggled,
			embeddedPreviewBadgeColorComboBox, &QWidget::setEnabled);
	connect(this, &QDialog::finished, this,
			[this](int)
	{
		if(!settings) return;
		settings->beginGroup("ui");
		settings->setValue("preferences-dialog-geometry", saveGeometry());
		settings->endGroup();
	});
}

preferencesdialog::~preferencesdialog()
{
	settings->sync();
	delete settings;

	delete ui;
}

void preferencesdialog::changeEvent(QEvent *event)
{
	if(event->type() == QEvent::LanguageChange && ui)
	{
		ui->retranslateUi(this);
		setWindowTitle(tr("Preferences"));
		if(QLabel *search = findChild<QLabel*>("searchLabel"))
			search->setText(tr("Search:"));
		if(QLabel *language = findChild<QLabel*>("languageLabel"))
			language->setText(tr("Language"));
		if(settingsSearchEdit)
			settingsSearchEdit->setPlaceholderText(tr("Filter by option name..."));
		if(QComboBox *choice = findChild<QComboBox*>("languageChoice"))
		{
			const QSignalBlocker block(choice);
			const int index = choice->findData(AppLanguage::code());
			if(index >= 0)
				choice->setCurrentIndex(index);
		}
	}
	QDialog::changeEvent(event);
}

void preferencesdialog::BrowseForFolder(
    QLineEdit *lineEdit, QString title, QString dflt)
{
    QString curdir = lineEdit->text();
    if(curdir.isEmpty()) curdir = dflt;

    QString dir = QFileDialog::getExistingDirectory(this, title, curdir);
    if(dir.isEmpty()) return;

    lineEdit->setText(dir);
}

void preferencesdialog::ValidateFolder(QString dflt)
{
    QLineEdit *w = qobject_cast<QLineEdit *>(sender());
    if(!w) return;

    if(w->text().isEmpty())
    {
        w->setText(dflt);
        return;
    }

	// turn off signals while we handle the message dialogs. This is a
	// workaround for the known QT bug wherein editingFinished is called
	// twice when a messagebox is shown:
	// https://bugreports.qt.io/browse/QTBUG-40
	w->blockSignals(true);

	QString txt = w->text();

	// for preference-file specs, treat all entries as absolute paths
	if(QDir(txt).isRelativePath(txt))
	{
		txt = QDir().rootPath() + txt;
		w->setText(txt);
	}

	if(!QDir(w->text()).exists())
	{
		QMessageBox msgBox;
		msgBox.setWindowTitle("Folder doesn't exist");
		msgBox.setText(QString("The folder '%1' doesn't exist.").arg(txt));
		msgBox.addButton("Create Folder", QMessageBox::AcceptRole);
		msgBox.addButton(QMessageBox::Cancel);
		int ret = msgBox.exec();
		if(ret != QMessageBox::Cancel)
		{
			if(!QDir().mkpath(w->text()))
			{
				QMessageBox::warning(NULL, "Could not create",
						"Could not create directory");
				ret = QMessageBox::Cancel;
			}
		}

		if(ret == QMessageBox::Cancel)
		{
			w->setFocus();
			w->selectAll();
		}
	}

	w->blockSignals(false);
}


void preferencesdialog::Save()
{
	settings->beginGroup("default-folder");
	settings->setValue("source",ui->sourceText->text());
	settings->setValue("project",ui->projectText->text());
    settings->setValue("export",ui->exportText->text());
    settings->setValue("import",ui->importText->text());
	if(frameCropProjectText)
		settings->setValue("frame-crop-project", frameCropProjectText->text());
    settings->endGroup();

	settings->beginGroup("audio-metadata");
	settings->setValue("originator", ui->originatorText->text());
	settings->setValue("archive-location", ui->archiveLocationText->text());
	settings->setValue("copyright", ui->copyrightText->text());
	settings->endGroup();

	settings->beginGroup("ui");
	settings->setValue(
			"skip-close-confirmation",
			ui->skipCloseConfirmCheckBox->isChecked());
	settings->setValue(
			"show-help-text",
			ui->showHelpTextCheckBox->isChecked());
	settings->setValue(
			"compact-mode",
			compactModeCheckBox ? compactModeCheckBox->isChecked() : false);
	settings->setValue(
			"skip-license-agreement",
			skipLicenseAgreementCheckBox ?
					skipLicenseAgreementCheckBox->isChecked() : false);
	settings->setValue(
			"embed-preview-beta",
			embeddedPreviewCheckBox ?
					embeddedPreviewCheckBox->isChecked() : false);
	settings->setValue(
			"embed-preview-lock-aspect",
			embeddedPreviewStrictAspectCheckBox ?
					embeddedPreviewStrictAspectCheckBox->isChecked() : true);
	settings->setValue(
			"embed-preview-badge-color",
			embeddedPreviewBadgeColorComboBox ?
					embeddedPreviewBadgeColorComboBox->currentData().toString() :
					QString("purple"));
	settings->setValue(
			"theme",
			ui->themeComboBox->currentIndex() == 1 ? "dark" : "light");
	const QString layoutMode = CurrentWindowLayoutModeKey();
	settings->setValue("window-layout-mode", layoutMode);
	settings->setValue(
			"window-layout-dual-swap",
			ui->windowLayoutSwapCheckBox->isChecked());
	settings->setValue(
			"window-layout-target-monitor",
			ui->windowLayoutMonitorComboBox->currentData().toInt());
	settings->setValue(
			"layout-resolution-profile",
			layoutResolutionProfileComboBox ?
					layoutResolutionProfileComboBox->currentData().toString() :
					QString("auto"));
	settings->setValue(
			"show-layout-profile-badge",
			layoutProfileBadgeCheckBox ?
					layoutProfileBadgeCheckBox->isChecked() : true);
	settings->setValue(
			"font-scale",
			fontScaleComboBox ? fontScaleComboBox->currentData().toInt() : 100);
	settings->setValue(
			"font-family",
			fontFamilyComboBox ? fontFamilyComboBox->currentFont().family() : QString());
	settings->endGroup();
	const QVector<AppShortcut> shortcuts = AppShortcuts::all();
	for(int i = 0; i < shortcuts.size() && i < shortcutEdits.size(); ++i)
		AppShortcuts::setSequence(shortcuts.at(i).id, shortcutEdits.at(i)->keySequence());
	settings->beginGroup("ui");

	// Keep legacy keys aligned for backwards compatibility.
	settings->setValue(
			"window-layout-dual-screen",
			layoutMode == "dual" || layoutMode == "dual-full");
	settings->setValue(
			"window-layout-single-fill",
			layoutMode == "single");
	settings->endGroup();

	accept();
	//done(Accepted);
}

void preferencesdialog::PopulateMonitorChoices()
{
	ui->windowLayoutMonitorComboBox->clear();
	const QList<QScreen*> screens = QGuiApplication::screens();
	for(int i = 0; i < screens.size(); ++i)
	{
		QScreen *screen = screens.at(i);
		QString label = QString("Monitor %1").arg(i + 1);
		QString screenName = screen ? screen->name().trimmed() : QString();
		if(!screenName.isEmpty())
			label += QString(" - %1").arg(screenName);
		ui->windowLayoutMonitorComboBox->addItem(label, i);
	}
	if(ui->windowLayoutMonitorComboBox->count() == 0)
		ui->windowLayoutMonitorComboBox->addItem("Monitor 1", 0);
}

QString preferencesdialog::CurrentWindowLayoutModeKey() const
{
	switch(ui->windowLayoutModeComboBox->currentIndex())
	{
	case 1: return "single";
	case 2: return "dual";
	case 3: return "dual-full";
	case 4: return "split-programs";
	default: return "standard";
	}
}

void preferencesdialog::UpdateWindowLayoutControls()
{
	const QString mode = CurrentWindowLayoutModeKey();
	ui->windowLayoutMonitorLabel->setEnabled(mode == "single");
	ui->windowLayoutMonitorComboBox->setEnabled(mode == "single");
	ui->windowLayoutSwapCheckBox->setEnabled(
			mode == "dual" || mode == "dual-full" || mode == "split-programs");
}

void preferencesdialog::ApplyHelpTextVisibility(bool visible)
{
	const QList<QLabel*> labels = findChildren<QLabel*>();
	for(QLabel *label : labels)
	{
		if(!label) continue;
		if(label->objectName().contains("HelpLabel"))
			label->setVisible(visible);
	}
}

void preferencesdialog::ApplySettingsSearchFilter(const QString &term)
{
	const QString needle = term.trimmed().toLower();
	if(needle.isEmpty())
	{
		for(int i = 0; i < ui->tabWidget->count(); ++i)
			ui->tabWidget->setTabEnabled(i, true);
		if(settingsSearchEdit)
			settingsSearchEdit->setStyleSheet(QString());
		return;
	}

	auto tabMatches = [&](QWidget *tab) -> bool
	{
		if(!tab) return false;
		const QList<QWidget*> widgets = tab->findChildren<QWidget*>();
		for(QWidget *widget : widgets)
		{
			if(!widget) continue;
			QStringList haystacks;
			haystacks << widget->toolTip() << widget->whatsThis() <<
					widget->objectName();
			if(QLabel *label = qobject_cast<QLabel*>(widget))
				haystacks << label->text();
			if(QAbstractButton *button = qobject_cast<QAbstractButton*>(widget))
				haystacks << button->text();
			if(QLineEdit *lineEdit = qobject_cast<QLineEdit*>(widget))
			{
				haystacks << lineEdit->placeholderText()
						<< lineEdit->text();
			}
			if(QComboBox *combo = qobject_cast<QComboBox*>(widget))
			{
				for(int i = 0; i < combo->count(); ++i)
					haystacks << combo->itemText(i);
			}
			for(const QString &candidate : haystacks)
			{
				if(candidate.toLower().contains(needle))
					return true;
			}
		}
		return false;
	};

	int firstMatchingTab = -1;
	bool anyMatch = false;
	for(int i = 0; i < ui->tabWidget->count(); ++i)
	{
		QWidget *tab = ui->tabWidget->widget(i);
		const bool match = tabMatches(tab);
		ui->tabWidget->setTabEnabled(i, match);
		if(match)
		{
			anyMatch = true;
			if(firstMatchingTab < 0)
				firstMatchingTab = i;
		}
	}

	if(anyMatch && firstMatchingTab >= 0)
	{
		ui->tabWidget->setCurrentIndex(firstMatchingTab);
		if(settingsSearchEdit)
			settingsSearchEdit->setStyleSheet(QString());
		return;
	}

	// Keep tabs accessible when no result is found.
	for(int i = 0; i < ui->tabWidget->count(); ++i)
		ui->tabWidget->setTabEnabled(i, true);
	if(settingsSearchEdit)
		settingsSearchEdit->setStyleSheet(
				"QLineEdit { border: 1px solid #c85c5c; }");
}

void preferencesdialog::InstallInlineHelpIcons()
{
	const QList<QLabel*> labels = findChildren<QLabel*>();
	for(QLabel *label : labels)
	{
		if(!label) continue;
		if(!label->objectName().contains("HelpLabel"))
			continue;
		const QString helpText = label->text().trimmed();
		if(helpText.isEmpty())
			continue;
		label->setToolTip(helpText);
		label->setWhatsThis(helpText);
		label->setText("i");
		label->setWordWrap(false);
		label->setMinimumWidth(16);
		label->setMaximumWidth(16);
		label->setAlignment(Qt::AlignCenter);
		label->setStyleSheet(
				"QLabel {"
				" color: #6f7f93;"
				" border: 1px solid #9fb0c5;"
				" border-radius: 8px;"
				" font-weight: 700;"
				" padding: 0px;"
				"}");
	}
}
