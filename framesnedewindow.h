//-----------------------------------------------------------------------------
// This file is part of AEO-Light
//
// Copyright (c) 2016-2026 University of South Carolina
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
#ifndef FRAMESNEDEWINDOW_H
#define FRAMESNEDEWINDOW_H

#include <functional>

#include <QByteArray>
#include <QDialog>
#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QList>
#include <QRect>
#include <QString>
#include <QStringList>

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QFormLayout;
class QLabel;
class QLineEdit;
class QListWidget;
class QNetworkAccessManager;
class QProcess;
class QPushButton;
class QSlider;
class QSpinBox;
class QWidget;
class QSplitter;
class QTabWidget;
class QScrollArea;
class QShowEvent;
class QTimer;
class FrameSnedeView;

// Native FrameSnede window. It starts the existing Python server without a
// browser and drives the crop, fault list and rescan over HTTP.
class FrameSnedeWindow : public QDialog
{
public:
	explicit FrameSnedeWindow(const QString &folder, QWidget *parent = 0, bool asPage = false);
	QString linkedProjectName() const;
	bool hasOpenFolder() const;
	bool saveLinkedProject();
	void openNamedProject(const QString &name);
	void setLinkedAeoProject(const QString &path);
	void setSuppressAeoLink(bool on);
	void setOpenAeoHandler(const std::function<void(const QString &)> &handler);
	void setRememberLinkHandler(const std::function<void(const QString &)> &handler);
	void closeLinkedProject();
	void showProjectPage();
	void reject() override;

private:
	enum ConfirmKind {
		ConfirmNone = 0,
		ConfirmScan,
		ConfirmRescan,
		ConfirmFolder,
		ConfirmWipe,
		ConfirmMove,
		ConfirmDuplicates,
		ConfirmExtract,
		ConfirmRange,
		ConfirmTween,
		ConfirmDeleteFormat
	};

	void buildUi();
	void retranslate();
	void changeEvent(QEvent *event) override;
	void applyFieldTheme();
	void showEvent(QShowEvent *event) override;
	void fitSidePanel();
	void setHintsOpen(bool open);
	void exportMp4();
	void startEngine();
	void checkPython();
	void checkLibraries();
	void installRequirements();
	void startServer();
	void readEngineOutput();
	void pingEngine(int attempt);
	void setStatus(const QString &text, bool error);
	void paintButtons();
	void syncView();
	bool applyOffsets(int left, int right, int top, int bottom, bool fromUser);
	void applyInfo(const QJsonObject &info);
	void loadFrame(int nextIndex);
	void loadPreview(const QString &path, int token);
	void updateTransport();
	void stepFrame(int direction);
	void setBrowseChecked(bool on);
	void applyBrowse(bool checked);
	QList<int> faultIndexes() const;
	int firstFaultIndex() const;
	void selectFaultRow();
	void rebuildFaults();
	void rememberFaults();
	bool readyForJob() const;
	QString jobSide() const;
	void ensureCropReady();
	QString edgeName() const;
	QJsonObject jobBody(bool subset) const;
	void arm(ConfirmKind kind);
	void startScanJob(bool subset, bool fullFolder, const QStringList &onlyNames = QStringList());
	void armRange(int from, int to);
	void armTween();
	void startTween();
	void refreshFormats();
	void saveFormat();
	void useFormat();
	void deleteFormat();
	void refreshImprintList();
	void loadImprintRow(int row);
	void writeImprintRow();
	void pushStamps();
	void rememberEdit();
	void rememberCombo(const QString &key, const QString &previous);
	void noteEdit();
	void undoEdit();
	void redoEdit();
	void clearHistory();
	void paintHistoryButtons();
	QJsonObject editSnapshot() const;
	void applyEditSnapshot(const QJsonObject &snap);
	QJsonObject watermarkObject() const;
	void loadWatermark(const QJsonObject &mark);
	void writeWatermark();
	void chooseWatermarkLogo();
	void clearWatermarkLogo();
	void pushWatermark();
	void readMp4Progress();
	void toggleRepair();
	void toggleSpot();
	void clearSpots();
	void setSpotRect(int x0, int y0, int x1, int y1);
	void toggleDrawFrame();
	void setFrameRect(int x0, int y0, int x1, int y1);
	void placeHole(int x, int y, int w, int h);
	void placeSecondHole(int x, int y, int w, int h);
	void applyHolePad();
	void tieCropToHole();
	void setPairEnabled(bool on);
	bool capturePair();
	void clearPair(bool reload);
	QRect partnerRect() const;
	void rememberPartner(const QJsonObject &partner);
	void partnerAnchor(const QRect &hole, const QString &side, int &ax, int &ay) const;
	void refreshPairVector();
	QString pairQuery() const;
	QString secondQuery() const;
	QString holeQuery() const;
	QString nearestSide(const QRect &hole) const;
	QJsonObject pairObject() const;
	void clearRepair();
	void setRepairRect(int x0, int y0, int x1, int y1);
	void toggleFillDraw();
	void setFillSource(int x0, int y0, int x1, int y1);
	void confirmFill();
	void backFill();
	QString activeFillCorner() const;
	void adjustFillSource(const QString &corner, int x0, int y0, int x1, int y1);
	void adjustSpot(int spotIndex, int x0, int y0, int x1, int y1);
	void toggleClone(const QString &which);
	void addClonePatch(int x0, int y0, int x1, int y1);
	void adjustClone(int patchIndex, int x0, int y0, int x1, int y1);
	void saveClone();
	void restoreFixedFrames();
	void restoreDamagedFrames();
	void showCloneRects();
	void takeFrameOrder(const QJsonObject &result);
	QString neighborName(const QString &name, int direction) const;
	int remainingIndex(const QString &name, int direction) const;
	void clearFillSource();
	void rebuildFillHoles();
	void slideFrame(int value);
	QJsonObject repairObject() const;
	void showRepairs();
	QString filterLabel(const QString &id) const;
	QJsonObject defaultFilter(const QString &id) const;
	void refreshFilterLists();
	void showFilterParams();
	void writeFilterParams();
	void startProcess();
	void pauseRunningJob();
	void continuePaused(const QString &task);
	void cancelJob();
	void resetInputs();
	QJsonObject visibleReference() const;
	QStringList referenceNames() const;
	bool applyVisibleReference(QJsonObject &body, bool cropping);
	void refreshSelectionList();
	void addCropSelection(int from, int to);
	bool applySelectionBatch(QJsonObject &body);
	QJsonArray selectionPayload() const;
	void loadSelections(const QJsonArray &items);
	void markSelectionsProcessed();
	QJsonObject selectionJob() const;
	QString filterCodes(const QJsonArray &filters) const;
	void restoreSelection(int row);
	void applySelectionReference();
	void beginJob();
	void pollOnce();
	void onJob(const QJsonObject &job);
	void showProgress(const QJsonObject &job);
	void finishScan(const QJsonObject &job);
	void finishProcess(const QJsonObject &job);
	void finishDuplicates(const QJsonObject &job);
	void startDuplicates();
	void extractDuplicates();
	void armDuplicates();
	void armExtract();
	void paintCounts();
	void refreshOutputCount();
	void collectSkipped();
	void resetEta();
	void rebuildDuplicates();
	QString remainingTime(int current, int total) const;
	void restoreFaults();
	void chooseSource();
	void chooseOutput();
	void openSource(const QString &path);
	void applyRestore(const QJsonObject &project);
	void refreshProjects();
	void goToFrame();
	void armMove(ConfirmKind kind);
	void moveToFaultFolder(const QStringList &names);
	void applyMoved(const QJsonObject &result);
	bool waitForJson(const QString &method, const QString &path, const QByteArray &body,
			QJsonObject *out, QString *error);
	void resetLines();
	void changeOffset(int edge, int value);
	void changeCropSize();
	void send(const QString &method, const QString &path, const QByteArray &body,
			const std::function<void(const QJsonObject &)> &ok,
			const std::function<void(const QString &)> &fail);
	QStringList pythonCommand(const QStringList &tail) const;
	void hideConsole(QProcess *process) const;
	void collectPythonChoices();
	bool usePythonChoice(int choice);

	QString appFolder;
	QString projectName;
	QString linkedAeoProject;
	std::function<void(const QString &)> openAeoHandler;
	std::function<void(const QString &)> rememberLinkHandler;
	bool suppressAeoLink = false;
	QString queuedProject;
	QJsonObject pendingRestore;
	QString pythonProgram;
	QStringList pythonPrefix;
	QStringList pythonPrograms;
	QList<QStringList> pythonPrefixes;
	int pythonChoice = 0;
	QString baseUrl;
	QString inputDir;
	QString outputDir;
	QString perfSide;
	QString manualSide;
	QStringList frames;
	QStringList sequenceNames;
	QString shownFrame;
	QStringList duplicateNames;
	QStringList duplicateMessages;
	QJsonArray imprints;
	QHash<QString, QString> faults;
	QHash<QString, QString> kept;
	QJsonObject lastSuggestion;
	QRect perfRect;
	QRect rawOpposite;
	QRect rawSecond;
	QRect secondRect;
	QRect rawPerf;
	QRect rawManual;
	QRect manualRect;
	QByteArray engineOut;

	QNetworkAccessManager *net = 0;
	QProcess *engine = 0;
	QTimer *pollTimer = 0;
	QTimer *armTimer = 0;
	FrameSnedeView *view = 0;
	QTabWidget *tabs = 0;
	QWidget *sidePanel = 0;
	QSplitter *split = 0;
	QScrollArea *toolScroll = 0;

	QLineEdit *sourceEdit = 0;
	QLineEdit *outputEdit = 0;
	QLabel *countLabel = 0;
	QLabel *processSummary = 0;
	QLabel *perfLabel = 0;
	QLabel *cropSize = 0;
	QLabel *lineHint = 0;
	QLabel *scanSummary = 0;
	QLabel *inputCountDisplay = 0;
	QLabel *outputCountDisplay = 0;
	QLabel *faultCountDisplay = 0;
	QLabel *dupCountDisplay = 0;
	QLabel *processEta = 0;
	QLabel *scanEta = 0;
	QLabel *dupEta = 0;
	QLabel *statusEta = 0;
	QLabel *dupSummary = 0;
	QLabel *frameLabel = 0;
	QLabel *statusLabel = 0;
	QLabel *sensitivityLabel = 0;
	QLabel *bandLabel = 0;
	QPushButton *chooseSourceButton = 0;
	QPushButton *chooseOutputButton = 0;
	QPushButton *processButton = 0;
	QPushButton *stopButton = 0;
	QPushButton *sectionStopButton = 0;
	QPushButton *resetInputsButton = 0;
	QCheckBox *referenceBox = 0;
	QComboBox *referenceScope = 0;
	QSpinBox *referenceFrom = 0;
	QSpinBox *referenceTo = 0;
	QCheckBox *selectionBox = 0;
	QSpinBox *selectionFrom = 0;
	QSpinBox *selectionTo = 0;
	QPushButton *selectionAddButton = 0;
	QPushButton *selectionFrameButton = 0;
	QPushButton *selectionRemoveButton = 0;
	QListWidget *selectionList = 0;
	QJsonArray cropSelections;
	QJsonObject pendingSelectionReference;
	QStringList selectionRunNames;
	bool selectionRun = false;
	bool selectionGuard = false;
	QPushButton *scanButton = 0;
	QPushButton *rescanButton = 0;
	QPushButton *folderButton = 0;
	QPushButton *restoreButton = 0;
	QPushButton *resetButton = 0;
	QPushButton *prevButton = 0;
	QPushButton *nextButton = 0;
	QComboBox *sideBox = 0;
	QComboBox *edgeBox = 0;
	QSlider *sensitivitySlider = 0;
	QSlider *pairSlider = 0;
	QLabel *pairLabel = 0;
	QCheckBox *pairBox = 0;
	QCheckBox *secondBox = 0;
	QComboBox *secondSideBox = 0;
	QSlider *bandSlider = 0;
	QSpinBox *spinLeft = 0;
	QSpinBox *spinRight = 0;
	QSpinBox *spinTop = 0;
	QSpinBox *spinBottom = 0;
	QSpinBox *spinCropW = 0;
	QSpinBox *spinCropH = 0;
	QCheckBox *lockBox = 0;
	QCheckBox *maskBox = 0;
	QCheckBox *skippedBox = 0;
	QCheckBox *faultBrowseBox = 0;
	QListWidget *faultList = 0;
	QLineEdit *projectNameEdit = 0;
	QComboBox *projectList = 0;
	QPushButton *saveProjectButton = 0;
	QPushButton *openProjectButton = 0;
	QPushButton *closeProjectButton = 0;
	QSpinBox *gotoSpin = 0;
	QPushButton *gotoButton = 0;
	QPushButton *wipeButton = 0;
	QPushButton *moveButton = 0;
	QPushButton *findDupButton = 0;
	QPushButton *extractDupButton = 0;
	QSpinBox *shiftSpin = 0;
	QListWidget *dupList = 0;
	QLineEdit *formatNameEdit = 0;
	QListWidget *formatList = 0;
	QPushButton *saveFormatButton = 0;
	QPushButton *useFormatButton = 0;
	QPushButton *deleteFormatButton = 0;
	QSpinBox *rangeFromSpin = 0;
	QSpinBox *rangeToSpin = 0;
	QPushButton *rangeButton = 0;
	QPushButton *processPauseButton = 0;
	QPushButton *processResumeButton = 0;
	QPushButton *sourceScanButton = 0;
	QPushButton *sourceScanPauseButton = 0;
	QPushButton *sourceScanResumeButton = 0;
	QPushButton *sourceRescanButton = 0;
	QPushButton *sourceRescanPauseButton = 0;
	QPushButton *sourceRescanResumeButton = 0;
	QSpinBox *sourceRangeFrom = 0;
	QSpinBox *sourceRangeTo = 0;
	QPushButton *sourceRangeButton = 0;
	QPushButton *sourceRangePauseButton = 0;
	QPushButton *sourceRangeResumeButton = 0;
	QPushButton *dupPauseButton = 0;
	QPushButton *dupResumeButton = 0;
	QSpinBox *tweenSpanSpin = 0;
	QSpinBox *tweenCountSpin = 0;
	QPushButton *tweenButton = 0;
	QListWidget *imprintList = 0;
	QLineEdit *imprintText = 0;
	QComboBox *imprintPlace = 0;
	QSlider *imprintPlaceSlider = 0;
	QPushButton *imprintColorButton = 0;
	QSpinBox *imprintTransparency = 0;
	QSlider *imprintTransparencySlider = 0;
	QSpinBox *imprintSize = 0;
	QSlider *imprintSizeSlider = 0;
	QSpinBox *imprintShift = 0;
	QSlider *imprintShiftSlider = 0;
	QSpinBox *imprintStart = 0;
	QSlider *imprintStartSlider = 0;
	QSpinBox *imprintEnd = 0;
	QSlider *imprintEndSlider = 0;
	QPushButton *addImprintButton = 0;
	QPushButton *removeImprintButton = 0;
	QCheckBox *fillBox = 0;
	QComboBox *fillSideBox = 0;
	QLabel *fillCornerLabel = 0;
	QPushButton *fillDrawButton = 0;
	QPushButton *fillClearButton = 0;
	QPushButton *clonePrevButton = 0;
	QPushButton *cloneNextButton = 0;
	QPushButton *restoreFixedButton = 0;
	QPushButton *restoreDamagedButton = 0;
	QLabel *fixSummary = 0;
	QString cloneFrom;
	QString cloneNeighbor;
	QString cloneTarget;
	bool holdingFix = false;
	QJsonArray clonePatches;
	QPushButton *repairButton = 0;
	QPushButton *spotButton = 0;
	QPushButton *clearSpotButton = 0;
	QPushButton *drawFrameButton = 0;
	QSpinBox *padLeftSpin = 0;
	QSpinBox *padRightSpin = 0;
	QSpinBox *padTopSpin = 0;
	QSpinBox *padBottomSpin = 0;
	QPushButton *clearRepairButton = 0;
	QSpinBox *repairFeatherSpin = 0;
	QSpinBox *spotFeatherSpin = 0;
	QSpinBox *spotFromSpin = 0;
	QSpinBox *spotToSpin = 0;
	QSlider *frameSlider = 0;
	QListWidget *filterAvailable = 0;
	QListWidget *filterActive = 0;
	QPushButton *filterAddButton = 0;
	QPushButton *filterRemoveButton = 0;
	QPushButton *filterUpButton = 0;
	QPushButton *filterDownButton = 0;
	QCheckBox *filterPreviewBox = 0;
	QLabel *filterValueLabel = 0;
	QSpinBox *filterValueSpin = 0;
	QSlider *filterValueSlider = 0;
	QWidget *filterValueRow = 0;
	QDoubleSpinBox *filterGammaSpin = 0;
	QSlider *filterGammaSlider = 0;
	QWidget *filterGammaRow = 0;
	QComboBox *filterRotateBox = 0;
	QSpinBox *filterCropLeft = 0;
	QSpinBox *filterCropRight = 0;
	QSpinBox *filterCropTop = 0;
	QSpinBox *filterCropBottom = 0;
	QSlider *filterCropLeftSlider = 0;
	QSlider *filterCropRightSlider = 0;
	QSlider *filterCropTopSlider = 0;
	QSlider *filterCropBottomSlider = 0;
	QWidget *filterCropLeftRow = 0;
	QWidget *filterCropRightRow = 0;
	QWidget *filterCropTopRow = 0;
	QWidget *filterCropBottomRow = 0;
	QSpinBox *filterResizeW = 0;
	QSpinBox *filterResizeH = 0;
	QSlider *filterResizeWSlider = 0;
	QSlider *filterResizeHSlider = 0;
	QWidget *filterResizeWRow = 0;
	QWidget *filterResizeHRow = 0;
	QCheckBox *filterAutoBox = 0;
	QCheckBox *filterYBox = 0;
	QCheckBox *filterUBox = 0;
	QCheckBox *filterVBox = 0;
	QCheckBox *filterWhiteBox = 0;
	QCheckBox *filterGainBox = 0;
	QCheckBox *filterClipBox = 0;
	QComboBox *filterLevelsBox = 0;
	QFormLayout *filterForm = 0;
	QLabel *repairHint = 0;
	QLabel *spotHint = 0;
	QPushButton *hintToggle = 0;
	QSpinBox *mp4FpsSpin = 0;
	QPushButton *mp4Button = 0;
	QLabel *mp4Eta = 0;
	QProcess *mp4Process = 0;
	QString mp4ListPath;
	QString mp4OutputPath;
	QByteArray mp4Progress;
	int mp4Total = 0;
	int mp4Done = 0;
	qint64 mp4StartedMs = 0;
	bool mp4Canceled = false;
	QPushButton *undoButton = 0;
	QPushButton *redoButton = 0;
	QLineEdit *watermarkText = 0;
	QLineEdit *watermarkLogo = 0;
	QPushButton *watermarkLogoButton = 0;
	QPushButton *watermarkClearButton = 0;
	QComboBox *watermarkPlace = 0;
	QSlider *watermarkPlaceSlider = 0;
	QPushButton *watermarkColorButton = 0;
	QSpinBox *watermarkTransparency = 0;
	QSlider *watermarkTransparencySlider = 0;
	QSpinBox *watermarkSize = 0;
	QSlider *watermarkSizeSlider = 0;
	QSpinBox *watermarkLogoSize = 0;
	QSlider *watermarkLogoSizeSlider = 0;
	QSpinBox *watermarkShift = 0;
	QSlider *watermarkShiftSlider = 0;
	QList<QByteArray> undoStack;
	QList<QByteArray> redoStack;
	QTimer *editBurstTimer = 0;
	bool restoringHistory = false;
	bool historyNoted = false;
	bool editGesture = false;
	bool editBurst = false;
	bool watermarkGuard = false;
	QString heldEdge;
	QString heldSide;
	QString heldSecondSide;
	QJsonObject heldWatermark;
	int heldShift = 0;

	double band = 0.36;
	int sensitivity = 50;
	int index = 0;
	int loadGeneration = 0;
	int offLeft = 0;
	int offRight = 0;
	int offTop = 0;
	int offBottom = 0;
	int anchorX = 0;
	int anchorY = 0;
	int leftInner = -1;
	int rightInner = -1;
	int fullW = 0;
	int fullH = 0;
	int refW = 0;
	int refH = 0;
	int pollErrors = 0;
	int outputImages = -1;
	int outputBase = 0;
	int outputCountToken = 0;
	int pendingRangeFrom = 1;
	int pendingRangeTo = 1;
	int imprintRow = -1;
	int repairLeft = 0;
	int repairRight = 0;
	int repairTop = 0;
	int repairBottom = 0;
	int repairFeather = 20;
	int spotFeather = 20;
	int padLeft = 0;
	int padTop = 0;
	int padRight = 0;
	int padBottom = 0;
	int secondPadLeft = 0;
	int secondPadTop = 0;
	int secondPadRight = 0;
	int secondPadBottom = 0;
	qint64 jobStartedMs = 0;
	bool haveOffsets = false;
	bool fallback = true;
	bool anchorModeHole = false;
	bool realPerf = false;
	bool haveManual = false;
	bool cropLocked = false;
	bool hideMasks = false;
	bool pairOn = false;
	bool pairPending = false;
	QRect pendingManual;
	bool secondOn = false;
	bool haveDetect = false;
	bool havePartner = false;
	int pairSens = 40;
	int pairDx = 0;
	int pairDy = 0;
	int pairPw = 0;
	int pairPh = 0;
	int detectAx = 0;
	int detectAy = 0;
	int detectW = 0;
	int detectH = 0;
	int partnerAx = 0;
	int partnerAy = 0;
	QRect partnerHole;
	double pairPx = 0;
	double pairPy = 0;
	QString pairSide;
	QString detectSide;
	QString secondFoundSide;
	bool skippedOnly = false;
	bool jobActive = false;
	bool pausing = false;
	bool scanMerge = false;
	bool resuming = false;
	bool fullRescan = false;
	bool partialRange = false;
	QString activeTask;
	QString pausedTask;
	bool imprintGuard = false;
	bool repairMode = false;
	bool haveRepair = false;
	bool fillOn = true;
	bool fillDrawMode = false;
	int fillStep = 0;
	QString fillCorner;
	bool fillLeftTopSet = false;
	bool fillLeftBottomSet = false;
	bool fillRightTopSet = false;
	bool fillRightBottomSet = false;
	QRect fillLeftTop;
	QRect fillLeftBottom;
	QRect fillRightTop;
	QRect fillRightBottom;
	QList<QRect> fillHoleRects;
	QStringList fillHoleSides;
	bool spotMode = false;
	int repairStep = 0;
	int pendingCorner = 0;
	int pendingLeft = 0;
	int pendingRight = 0;
	int pendingTop = 0;
	int pendingBottom = 0;
	QJsonArray repairPatches;
	QJsonArray fillExtraHoles;
	QJsonArray spotPatches;
	QJsonArray frameFilters;
	bool drawFrameMode = false;
	bool manualWindow = false;
	bool haveScanned = false;
	bool engineReady = false;
	bool embedded = false;
	bool applying = false;
	bool fieldThemeBusy = false;
	bool pipTried = false;
	bool outputExists = false;
	QString jobKind;
	QString pendingFormatName;
	bool projectSaved = false;
	ConfirmKind confirmKind = ConfirmNone;
};

#endif
