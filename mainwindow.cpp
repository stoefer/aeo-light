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

#include <algorithm>
#include <array>

#include <QApplication>
#include <QCoreApplication>
#include <QUrl>
#include <QClipboard>
#include <QByteArray>
#include <QProcess>
#include <QDebug>
#include <QDialog>
#include <QDialogButtonBox>
#include <QSettings>
#include <QVersionNumber>
#include <QFileDialog>
#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QDirIterator>
#include <QDomDocument>
#include <QTimer>
#include <QElapsedTimer>
#include <QMessageBox>
#include <QDesktopServices>
#include <QInputDialog>
#include <QLineEdit>
#include <QPair>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QSlider>
#include <QComboBox>
#include <QCheckBox>
#include <QPushButton>
#include <QFormLayout>
#include <QSoundEffect>
#include <QImage>
#include <QFile>
#include <QLabel>
#include <QMouseEvent>
#include <QEvent>
#include <QDateTime>
#include <QTemporaryFile>
#include <QTemporaryDir>
#include <QTextEdit>
#include <QTransform>
#include <QScrollArea>
#include <QProgressDialog>
#include <QStandardPaths>
#include <QSignalBlocker>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSysInfo>
#include <QStorageInfo>
#include <QScreen>
#include <QSpinBox>
#include <QCheckBox>
#include <QShortcut>
#include <QTabBar>
#include <QTabWidget>
#include <QSplitter>
#include <QStatusBar>
#include <QRegularExpression>
#include <QHBoxLayout>
#include <QPushButton>
#include <QMap>
#include <QVBoxLayout>
#include <QSlider>
#include <QAbstractButton>
#include <QSizePolicy>
#include <QVariantMap>
#include <QFontMetrics>
#include <QGroupBox>
#include <QMargins>
#include <QThread>
#include <QEventLoop>
#include <QPrinter>
#include <QPrintDialog>
#include <QTextDocument>

#include <cstdio>
#include <exception>
#include <memory>
#include <cmath>
#include <stdexcept>
#include <cstdint>
#include <limits>
#include <vector>

#include <fcntl.h>
#include <stdlib.h>

#include <csetjmp>
#include <csignal>

#include "mainwindow.h"
#include "ui_mainwindow.h"
#include "wav.h"
#include "writexml.h"
#include "project.h"
#include "aeoexception.h"

#include "mainwindow.h"
#include "savesampledialog.h"
#include "preferencesdialog.h"
#include "extractdialog.h"
#include "applanguage.h"
#include "appfont.h"
#include "appshortcuts.h"
#include "buttonhelp.h"
#include "framesnedewindow.h"

#include <QPointer>

static QPointer<FrameSnedeWindow> framesnedeWindow;

#ifdef USE_MUX_HACK
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
extern "C"
{
#include <libavutil/avassert.h>
#include <libavutil/channel_layout.h>
#include <libavutil/opt.h>
#include <libavutil/mathematics.h>
#include <libavformat/avformat.h>
#include <libswscale/swscale.h>
#include <libswresample/swresample.h>
}

// The av_err2str(n) macro uses the C99 compound literal construct, which
// MSVC does not understand.
// Ref: https://ffmpeg.zeranoe.com/forum/viewtopic.php?t=4220
// Ref: https://stackoverflow.com/questions/3869963/compound-literals-in-msvc
#ifdef Q_CC_MSVC
#define aeo_av_err2str(n) "MSVC Cannot Show This Error"
#else
//#define aeo_av_err2str(n) av_err2str(n)
#define aeo_av_err2str(errnum) \
	av_make_error_string((char*)__builtin_alloca(AV_ERROR_MAX_STRING_SIZE), \
	AV_ERROR_MAX_STRING_SIZE, errnum)
#endif


#endif // ifdef USE_MUX_HACK

#ifndef USELIBAV
#define AV_LOG_INFO 0
#define av_log(...) do {} while(0)
#endif

static QString FormatEtaSeconds(double seconds)
{
	if(seconds < 0) seconds = 0;
	int total = static_cast<int>(seconds + 0.5);
	int hrs = total / 3600;
	int mins = (total % 3600) / 60;
	int secs = total % 60;

	if(hrs > 0)
	{
		return QString("%1:%2:%3")
				.arg(hrs, 2, 10, QChar('0'))
				.arg(mins, 2, 10, QChar('0'))
				.arg(secs, 2, 10, QChar('0'));
	}
	return QString("%1:%2")
			.arg(mins, 2, 10, QChar('0'))
			.arg(secs, 2, 10, QChar('0'));
}

static QString AeoRemainingText(bool known, double remainingSec)
{
	if(!known)
		return QObject::tr("Resterende tijd: berekenen...");
	if(remainingSec < 1.0)
		return QObject::tr("Resterende tijd: minder dan een seconde");
	return QObject::tr("Resterende tijd: nog %1").arg(FormatEtaSeconds(remainingSec));
}

static void EnlargeProgress(QProgressDialog &progress)
{
	progress.setMinimumWidth(560);
	const QList<QLabel *> labels = progress.findChildren<QLabel *>();
	for(QLabel *label : labels)
	{
		QFont font = label->font();
		font.setPointSize(18);
		font.setBold(true);
		label->setFont(font);
	}
}

struct AeoEtaReset
{
	MainWindow *window;
	explicit AeoEtaReset(MainWindow *owner) : window(owner) {}
	~AeoEtaReset()
	{
		if(window)
			window->clearAeoEta();
	}
};

static QString FormatBytesHumanReadable(qint64 bytes)
{
	double value = std::max<qint64>(0, bytes);
	const char *units[] = {"B", "KB", "MB", "GB", "TB"};
	int unitIndex = 0;
	while(value >= 1024.0 && unitIndex < 4)
	{
		value /= 1024.0;
		++unitIndex;
	}
	if(unitIndex == 0)
		return QString("%1 %2").arg(static_cast<qint64>(value)).arg(units[unitIndex]);
	return QString("%1 %2").arg(value, 0, 'f', 1).arg(units[unitIndex]);
}

static double ReadFpsFromUiIndex(int fpsIndex)
{
	switch(fpsIndex)
	{
	case 0: return 23.976;
	case 1: return 24.0;
	case 2: return 25.0;
	default: return 24.0;
	}
}

static QString BuildNumberedPath(const QString &requestedPath, int suffix)
{
	QFileInfo info(requestedPath);
	QString path = info.path();
	QString base = info.completeBaseName();
	QString ext = info.completeSuffix();
	QString numbered = QString("%1-%2").arg(base).arg(suffix);

	if(ext.isEmpty())
		return QDir(path).filePath(numbered);
	return QDir(path).filePath(numbered + "." + ext);
}

static QString VideoContainerExtensionForMode(int mode)
{
	switch(mode)
	{
	case VIDEO_CONTAINER_MOV: return ".mov";
	case VIDEO_CONTAINER_MKV: return ".mkv";
	case VIDEO_CONTAINER_MP4:
	default: return ".mp4";
	}
}

enum VideoResolutionMode
{
	VIDEO_RESOLUTION_SOURCE = 0,
	VIDEO_RESOLUTION_640X480 = 1,
	VIDEO_RESOLUTION_1280X720 = 2,
	VIDEO_RESOLUTION_1920X1080 = 3,
	VIDEO_RESOLUTION_2560X1440 = 4,
	VIDEO_RESOLUTION_3840X2160 = 5
};

enum VideoAspectRatioMode
{
	VIDEO_ASPECT_RATIO_SOURCE = 0,
	VIDEO_ASPECT_RATIO_1_1 = 1,
	VIDEO_ASPECT_RATIO_4_3 = 2,
	VIDEO_ASPECT_RATIO_16_9 = 3,
	VIDEO_ASPECT_RATIO_16_10 = 4,
	VIDEO_ASPECT_RATIO_5_4 = 5,
	VIDEO_ASPECT_RATIO_1_37 = 6,
	VIDEO_ASPECT_RATIO_1_66 = 7,
	VIDEO_ASPECT_RATIO_1_85 = 8,
	VIDEO_ASPECT_RATIO_2_00 = 9,
	VIDEO_ASPECT_RATIO_2_20 = 10,
	VIDEO_ASPECT_RATIO_2_35 = 11,
	VIDEO_ASPECT_RATIO_2_39 = 12,
	VIDEO_ASPECT_RATIO_2_40 = 13,
	VIDEO_ASPECT_RATIO_2_55 = 14,
	VIDEO_ASPECT_RATIO_2_66 = 15,
	VIDEO_ASPECT_RATIO_2_76 = 16
};

static QSize VideoResolutionSizeForMode(int mode)
{
	switch(mode)
	{
	case VIDEO_RESOLUTION_640X480: return QSize(640, 480);
	case VIDEO_RESOLUTION_1280X720: return QSize(1280, 720);
	case VIDEO_RESOLUTION_1920X1080: return QSize(1920, 1080);
	case VIDEO_RESOLUTION_2560X1440: return QSize(2560, 1440);
	case VIDEO_RESOLUTION_3840X2160: return QSize(3840, 2160);
	case VIDEO_RESOLUTION_SOURCE:
	default:
		return QSize();
	}
}

static QString VideoResolutionLabelForMode(int mode)
{
	switch(mode)
	{
	case VIDEO_RESOLUTION_640X480: return "640x480 (SD)";
	case VIDEO_RESOLUTION_1280X720: return "1280x720 (HD)";
	case VIDEO_RESOLUTION_1920X1080: return "1920x1080 (Full HD)";
	case VIDEO_RESOLUTION_2560X1440: return "2560x1440 (QHD)";
	case VIDEO_RESOLUTION_3840X2160: return "3840x2160 (4K UHD)";
	case VIDEO_RESOLUTION_SOURCE:
	default:
		return QObject::tr("Bronresolutie (crop)");
	}
}

static QString VideoAspectRatioLabelForMode(int mode)
{
	switch(mode)
	{
	case VIDEO_ASPECT_RATIO_1_1: return "1:1 (Square)";
	case VIDEO_ASPECT_RATIO_4_3: return "4:3 (Classic)";
	case VIDEO_ASPECT_RATIO_16_9: return "16:9 (Widescreen)";
	case VIDEO_ASPECT_RATIO_16_10: return "16:10";
	case VIDEO_ASPECT_RATIO_5_4: return "5:4";
	case VIDEO_ASPECT_RATIO_1_37: return "1.37:1 (Academy)";
	case VIDEO_ASPECT_RATIO_1_66: return "1.66:1";
	case VIDEO_ASPECT_RATIO_1_85: return "1.85:1";
	case VIDEO_ASPECT_RATIO_2_00: return "2.00:1";
	case VIDEO_ASPECT_RATIO_2_20: return "2.20:1 (70mm)";
	case VIDEO_ASPECT_RATIO_2_35: return "2.35:1 (Scope)";
	case VIDEO_ASPECT_RATIO_2_39: return "2.39:1 (Anamorphic Scope)";
	case VIDEO_ASPECT_RATIO_2_40: return "2.40:1";
	case VIDEO_ASPECT_RATIO_2_55: return "2.55:1 (CinemaScope)";
	case VIDEO_ASPECT_RATIO_2_66: return "2.66:1 (Anamorphic 2x)";
	case VIDEO_ASPECT_RATIO_2_76: return "2.76:1 (Ultra Panavision)";
	case VIDEO_ASPECT_RATIO_SOURCE:
	default:
		return QObject::tr("Bron (geen override)");
	}
}

static QString VideoAspectRatioDarExprForMode(int mode)
{
	switch(mode)
	{
	case VIDEO_ASPECT_RATIO_1_1: return "1/1";
	case VIDEO_ASPECT_RATIO_4_3: return "4/3";
	case VIDEO_ASPECT_RATIO_16_9: return "16/9";
	case VIDEO_ASPECT_RATIO_16_10: return "16/10";
	case VIDEO_ASPECT_RATIO_5_4: return "5/4";
	case VIDEO_ASPECT_RATIO_1_37: return "11/8";
	case VIDEO_ASPECT_RATIO_1_66: return "166/100";
	case VIDEO_ASPECT_RATIO_1_85: return "185/100";
	case VIDEO_ASPECT_RATIO_2_00: return "2/1";
	case VIDEO_ASPECT_RATIO_2_20: return "11/5";
	case VIDEO_ASPECT_RATIO_2_35: return "235/100";
	case VIDEO_ASPECT_RATIO_2_39: return "239/100";
	case VIDEO_ASPECT_RATIO_2_40: return "12/5";
	case VIDEO_ASPECT_RATIO_2_55: return "255/100";
	case VIDEO_ASPECT_RATIO_2_66: return "8/3";
	case VIDEO_ASPECT_RATIO_2_76: return "69/25";
	case VIDEO_ASPECT_RATIO_SOURCE:
	default:
		return QString();
	}
}

enum AudioQualityPresetMode
{
	AUDIO_QUALITY_PRESET_COMPACT = 0,
	AUDIO_QUALITY_PRESET_STANDARD = 1,
	AUDIO_QUALITY_PRESET_HIGH = 2,
	AUDIO_QUALITY_PRESET_CUSTOM = 3
};

enum QueueBatchReportMode
{
	QUEUE_BATCH_REPORT_OFF = 0,
	QUEUE_BATCH_REPORT_TXT = 1,
	QUEUE_BATCH_REPORT_JSON = 2,
	QUEUE_BATCH_REPORT_BOTH = 3
};

enum ExportReportMode
{
	EXPORT_REPORT_OFF = 0,
	EXPORT_REPORT_TXT = 1,
	EXPORT_REPORT_JSON = 2,
	EXPORT_REPORT_BOTH = 3
};

enum VideoTargetProfileMode
{
	VIDEO_TARGET_PROFILE_CUSTOM = 0,
	VIDEO_TARGET_PROFILE_QUICK_REVIEW = 1,
	VIDEO_TARGET_PROFILE_WEB_SHARE = 2,
	VIDEO_TARGET_PROFILE_ARCHIVE = 3
};

enum PerforationPolarityMode
{
	PERFORATION_POLARITY_AUTO = 0,
	PERFORATION_POLARITY_WHITE_ON_BLACK = 1,
	PERFORATION_POLARITY_BLACK_ON_WHITE = 2
};

static QString ReadLastExportDirMain(const QString &key, const QString &fallback)
{
	QSettings settings;
	settings.beginGroup("default-folder");
	QString dir = settings.value(key, fallback).toString();
	settings.endGroup();
	if(dir.isEmpty()) dir = fallback;
	return dir;
}

static void WriteLastExportDirMain(const QString &key, const QString &dir)
{
	if(dir.isEmpty()) return;
	QSettings settings;
	settings.beginGroup("default-folder");
	settings.setValue(key, dir);
	if(key == "last-audio-export")
		settings.setValue("export", dir);
	settings.endGroup();
}

static bool ReadShowHelpTextSetting(bool *usedLegacyKey = nullptr)
{
	bool legacyUsed = false;
	QSettings settings;
	settings.beginGroup("ui");
	const bool hasUiSetting = settings.contains("show-help-text");
	bool showHelpText = settings.value("show-help-text", true).toBool();
	settings.endGroup();

	if(!hasUiSetting)
	{
		settings.beginGroup("extraction");
		if(settings.contains("show-audio-help-text"))
		{
			showHelpText = settings.value("show-audio-help-text", true).toBool();
			legacyUsed = true;
		}
		settings.endGroup();
	}

	if(usedLegacyKey)
		*usedLegacyKey = legacyUsed;
	return showHelpText;
}

static bool ReadCompactModeSetting()
{
	QSettings settings;
	settings.beginGroup("ui");
	const bool compactMode = settings.value("compact-mode", false).toBool();
	settings.endGroup();
	return compactMode;
}

static QVariantMap SerializeExtractedSoundParams(const ExtractedSound &params)
{
	QVariantMap map;
	map.insert("frameIn", static_cast<uint>(params.frameIn));
	map.insert("frameOut", static_cast<uint>(params.frameOut));
	map.insert("bounds0", static_cast<uint>(params.bounds[0]));
	map.insert("bounds1", static_cast<uint>(params.bounds[1]));
	map.insert("pixBounds0", static_cast<uint>(params.pixBounds[0]));
	map.insert("pixBounds1", static_cast<uint>(params.pixBounds[1]));
	map.insert("leftPixSearchSize", static_cast<uint>(params.leftPixSearchSize));
	map.insert("framePitch0", static_cast<uint>(params.framePitch[0]));
	map.insert("framePitch1", static_cast<uint>(params.framePitch[1]));
	map.insert("videoFrameCrop0", static_cast<uint>(params.videoFrameCrop[0]));
	map.insert("videoFrameCrop1", static_cast<uint>(params.videoFrameCrop[1]));
	map.insert("videoStableCrop", params.videoStableCrop);
	map.insert("videoDriftSensitivity", static_cast<uint>(params.videoDriftSensitivity));
	map.insert("horizontalPictureStabilize", params.horizontalPictureStabilize);
	map.insert("horizontalPictureStabilizeStrength",
			static_cast<uint>(params.horizontalPictureStabilizeStrength));
	map.insert("horizontalPictureStabilizeMaxShift",
			static_cast<uint>(params.horizontalPictureStabilizeMaxShift));
	map.insert("perforationAwareStabilize", params.perforationAwareStabilize);
	map.insert("perforationPolarityMode",
			static_cast<uint>(params.perforationPolarityMode));
	map.insert("verticalPerforationLock", params.verticalPerforationLock);
	map.insert("verticalPerforationMaxShift",
			static_cast<uint>(params.verticalPerforationMaxShift));
	map.insert("gamma", static_cast<uint>(params.gamma));
	map.insert("gain", static_cast<uint>(params.gain));
	map.insert("redBalance", static_cast<uint>(params.redBalance));
	map.insert("greenBalance", static_cast<uint>(params.greenBalance));
	map.insert("blueBalance", static_cast<uint>(params.blueBalance));
	map.insert("sCurve", static_cast<uint>(params.sCurve));
	map.insert("overlap", static_cast<uint>(params.overlap));
	map.insert("lift", static_cast<int>(params.lift));
	map.insert("blur", static_cast<int>(params.blur));
	map.insert("fpsType", static_cast<int>(params.fpsType));
	map.insert("rot_angle", params.rot_angle);
	map.insert("useBounds", params.useBounds);
	map.insert("usePixBounds", params.usePixBounds);
	map.insert("useSCurve", params.useSCurve);
	map.insert("makeNegative", params.makeNegative);
	map.insert("makeGray", params.makeGray);
	map.insert("applyRotation", params.applyRotation);
	return map;
}

static ExtractedSound DeserializeExtractedSoundParams(const QVariantMap &map)
{
	ExtractedSound params;
	params.frameIn = map.value("frameIn", 0).toUInt();
	params.frameOut = map.value("frameOut", 0).toUInt();
	params.bounds[0] = static_cast<uint16_t>(map.value("bounds0", 0).toUInt());
	params.bounds[1] = static_cast<uint16_t>(map.value("bounds1", 0).toUInt());
	params.pixBounds[0] = static_cast<uint16_t>(map.value("pixBounds0", 0).toUInt());
	params.pixBounds[1] = static_cast<uint16_t>(map.value("pixBounds1", 0).toUInt());
	params.leftPixSearchSize = static_cast<uint16_t>(
			map.value("leftPixSearchSize", 60).toUInt());
	params.framePitch[0] = static_cast<uint16_t>(map.value("framePitch0", 0).toUInt());
	params.framePitch[1] = static_cast<uint16_t>(map.value("framePitch1", 0).toUInt());
	params.videoFrameCrop[0] = static_cast<uint16_t>(map.value("videoFrameCrop0", 100).toUInt());
	params.videoFrameCrop[1] = static_cast<uint16_t>(map.value("videoFrameCrop1", 100).toUInt());
	params.videoStableCrop = map.value("videoStableCrop", true).toBool();
	params.videoDriftSensitivity = static_cast<uint16_t>(
			map.value("videoDriftSensitivity", 100).toUInt());
	params.horizontalPictureStabilize = map.value(
			"horizontalPictureStabilize", false).toBool();
	params.horizontalPictureStabilizeStrength = static_cast<uint16_t>(
			map.value("horizontalPictureStabilizeStrength", 100).toUInt());
	params.horizontalPictureStabilizeMaxShift = static_cast<uint16_t>(
			map.value("horizontalPictureStabilizeMaxShift", 80).toUInt());
	params.perforationAwareStabilize = map.value(
			"perforationAwareStabilize", false).toBool();
	params.perforationPolarityMode = static_cast<uint8_t>(
			map.value("perforationPolarityMode",
					PERFORATION_POLARITY_AUTO).toUInt());
	params.verticalPerforationLock = map.value(
			"verticalPerforationLock", false).toBool();
	params.verticalPerforationMaxShift = static_cast<uint16_t>(
			map.value("verticalPerforationMaxShift", 80).toUInt());
	params.gamma = static_cast<uint16_t>(map.value("gamma", 100).toUInt());
	params.gain = static_cast<uint16_t>(map.value("gain", 100).toUInt());
	params.redBalance = static_cast<uint16_t>(
			map.value("redBalance", 100).toUInt());
	params.greenBalance = static_cast<uint16_t>(
			map.value("greenBalance", 100).toUInt());
	params.blueBalance = static_cast<uint16_t>(
			map.value("blueBalance", 100).toUInt());
	params.sCurve = static_cast<uint16_t>(map.value("sCurve", 0).toUInt());
	params.overlap = static_cast<uint8_t>(map.value("overlap", 20).toUInt());
	params.lift = static_cast<int8_t>(map.value("lift", 0).toInt());
	params.blur = static_cast<int8_t>(map.value("blur", 0).toInt());
	params.fpsType = static_cast<uint8_t>(map.value("fpsType", FPS_FILM).toUInt());
	params.rot_angle = map.value("rot_angle", 0.0).toDouble();
	params.useBounds = map.value("useBounds", true).toBool();
	params.usePixBounds = map.value("usePixBounds", false).toBool();
	params.useSCurve = map.value("useSCurve", false).toBool();
	params.makeNegative = map.value("makeNegative", false).toBool();
	params.makeGray = map.value("makeGray", false).toBool();
	params.applyRotation = map.value("applyRotation", false).toBool();
	return params;
}

static QVariantMap SerializeExtractTaskMap(const ExtractTask &task)
{
	QVariantMap map;
	map.insert("source", task.source);
	map.insert("srcFormat", static_cast<int>(task.srcFormat));
	map.insert("output", task.output);
	map.insert("params", SerializeExtractedSoundParams(task.params));
	return map;
}

static bool DeserializeExtractTaskMap(const QVariantMap &map, ExtractTask &task)
{
	task.source = map.value("source").toString().trimmed();
	task.srcFormat = static_cast<SourceFormat>(
			map.value("srcFormat", static_cast<int>(SOURCE_UNKNOWN)).toInt());
	task.output = map.value("output").toString().trimmed();
	task.params = DeserializeExtractedSoundParams(map.value("params").toMap());
	return !task.source.isEmpty() && !task.output.isEmpty();
}

static bool EnsureOutputParentDirectory(const QString &filePath, QString *errorOut)
{
	if(errorOut) errorOut->clear();
	const QString trimmed = filePath.trimmed();
	if(trimmed.isEmpty())
	{
		if(errorOut) *errorOut = QObject::tr("Er is geen uitvoerbestand gekozen.");
		return false;
	}

	const QString directory = QFileInfo(trimmed).absolutePath();
	if(directory.isEmpty())
	{
		if(errorOut)
			*errorOut = QObject::tr("De uitvoermap van %1 is ongeldig.")
					.arg(QDir::toNativeSeparators(trimmed));
		return false;
	}

	QDir dir(directory);
	if(!dir.exists() && !QDir().mkpath(directory))
	{
		if(errorOut)
			*errorOut = QObject::tr("De uitvoermap kon niet worden gemaakt:\n%1")
					.arg(QDir::toNativeSeparators(directory));
		return false;
	}

	const QFileInfo info(directory);
	if(!info.exists() || !info.isDir() || !info.isWritable())
	{
		if(errorOut)
			*errorOut = QObject::tr("De uitvoermap is niet schrijfbaar:\n%1")
					.arg(QDir::toNativeSeparators(directory));
		return false;
	}
	return true;
}

static QString EnsureNonOverwritingPath(const QString &requestedPath)
{
	if(requestedPath.isEmpty()) return requestedPath;
	if(!QFileInfo::exists(requestedPath)) return requestedPath;

	int suffix = 1;
	QString candidate = BuildNumberedPath(requestedPath, suffix);
	while(QFileInfo::exists(candidate))
	{
		suffix++;
		candidate = BuildNumberedPath(requestedPath, suffix);
	}
	return candidate;
}

static QString SanitizeFilenamePart(QString value)
{
	value = value.trimmed();
	value.replace(QRegularExpression("[\\\\/:*?\"<>|]"), "_");
	value.replace(QRegularExpression("\\s+"), "_");
	while(value.contains("__"))
		value.replace("__", "_");
	value = value.trimmed();
	if(value.isEmpty())
		value = "output";
	return value;
}

struct AutoFrameStats
{
	double meanLuma = 0.0;
	double lumaLow = 0.0;
	double lumaHigh = 1.0;
	double channelSpread = 0.0;
	double meanR = 0.0;
	double meanG = 0.0;
	double meanB = 0.0;
	bool valid = false;
};

static double AutoProfileStrength(int profileMode)
{
	switch(profileMode)
	{
	case 0: return 0.60; // Conservatief
	case 2: return 1.15; // Sterk
	default: return 0.85; // Standaard
	}
}

static bool ComputeAutoFrameStats(const FrameTexture *frame, AutoFrameStats &stats)
{
	if(!frame || !frame->buf || frame->width <= 0 || frame->height <= 0)
		return false;

	const int64_t totalPixels = int64_t(frame->width) * int64_t(frame->height);
	if(totalPixels <= 0)
		return false;

	const int targetSamples = 200000;
	const int step = std::max(1, int(std::sqrt(
			double(totalPixels) / std::max(1, targetSamples))));

	double sumLuma = 0.0;
	double sumR = 0.0;
	double sumG = 0.0;
	double sumB = 0.0;
	int64_t samples = 0;
	std::array<int, 256> hist{};

	auto clamp01 = [](double v) { return std::max(0.0, std::min(1.0, v)); };
	auto addSample = [&](double r, double g, double b)
	{
		r = clamp01(r);
		g = clamp01(g);
		b = clamp01(b);
		const double luma = 0.2126 * r + 0.7152 * g + 0.0722 * b;
		const int bin = std::max(0, std::min(255, int(std::round(luma * 255.0))));
		hist[size_t(bin)]++;
		sumLuma += luma;
		sumR += r;
		sumG += g;
		sumB += b;
		samples++;
	};

	if(frame->format == GL_UNSIGNED_BYTE)
	{
		const int comps = std::max(1, frame->nComponents);
		const uint8_t *src = reinterpret_cast<const uint8_t*>(frame->buf);
		for(int y = 0; y < frame->height; y += step)
		{
			for(int x = 0; x < frame->width; x += step)
			{
				const int idx = (y * frame->width + x) * comps;
				double r = 0.0, g = 0.0, b = 0.0;
				if(comps >= 3)
				{
					r = src[idx + 0] / 255.0;
					g = src[idx + 1] / 255.0;
					b = src[idx + 2] / 255.0;
				}
				else
				{
					r = g = b = src[idx] / 255.0;
				}
				addSample(r, g, b);
			}
		}
	}
	else if(frame->format == GL_UNSIGNED_SHORT)
	{
		const int comps = std::max(1, frame->nComponents);
		const uint16_t *src = reinterpret_cast<const uint16_t*>(frame->buf);
		for(int y = 0; y < frame->height; y += step)
		{
			for(int x = 0; x < frame->width; x += step)
			{
				const int idx = (y * frame->width + x) * comps;
				double r = 0.0, g = 0.0, b = 0.0;
				if(comps >= 3)
				{
					r = src[idx + 0] / 65535.0;
					g = src[idx + 1] / 65535.0;
					b = src[idx + 2] / 65535.0;
				}
				else
				{
					r = g = b = src[idx] / 65535.0;
				}
				addSample(r, g, b);
			}
		}
	}
	else if(frame->format == GL_UNSIGNED_INT_10_10_10_2)
	{
		const uint32_t *src = reinterpret_cast<const uint32_t*>(frame->buf);
		for(int y = 0; y < frame->height; y += step)
		{
			for(int x = 0; x < frame->width; x += step)
			{
				const uint32_t px = src[y * frame->width + x];
				// For luma/spread estimation channel order is not critical.
				double r = double(px & 0x3FFu) / 1023.0;
				double g = double((px >> 10) & 0x3FFu) / 1023.0;
				double b = double((px >> 20) & 0x3FFu) / 1023.0;
				addSample(r, g, b);
			}
		}
	}
	else
	{
		return false;
	}

	if(samples <= 0)
		return false;

	const int lowTarget = int(std::round(samples * 0.02));
	const int highTarget = int(std::round(samples * 0.98));
	int cumulative = 0;
	int lowBin = 0;
	int highBin = 255;
	for(int i = 0; i < 256; ++i)
	{
		cumulative += hist[size_t(i)];
		if(cumulative >= lowTarget)
		{
			lowBin = i;
			break;
		}
	}
	cumulative = 0;
	for(int i = 0; i < 256; ++i)
	{
		cumulative += hist[size_t(i)];
		if(cumulative >= highTarget)
		{
			highBin = i;
			break;
		}
	}

	const double rMean = sumR / samples;
	const double gMean = sumG / samples;
	const double bMean = sumB / samples;

	stats.meanLuma = sumLuma / samples;
	stats.lumaLow = lowBin / 255.0;
	stats.lumaHigh = std::max(stats.lumaLow + 0.01, highBin / 255.0);
	stats.channelSpread =
			(std::abs(rMean - gMean) +
			 std::abs(gMean - bMean) +
			 std::abs(bMean - rMean)) / 3.0;
	stats.meanR = rMean;
	stats.meanG = gMean;
	stats.meanB = bMean;
	stats.valid = true;
	return true;
}

static QString BuildDarkThemeStyleSheet()
{
	return QString(
			"QWidget { background-color: #2b2b2b; color: #e8e8e8; }"
			"QMainWindow, QDialog { background-color: #2b2b2b; }"
			"QMenuBar { background-color: #323232; color: #e8e8e8; }"
			"QMenuBar::item:selected { background-color: #454545; }"
			"QMenu { background-color: #323232; color: #e8e8e8; border: 1px solid #555555; }"
			"QMenu::item:selected { background-color: #4a4a4a; }"
			"QPushButton { background-color: #3a3a3a; border: 1px solid #555555; "
				"padding: 4px; border-radius: 3px; }"
			"QPushButton:hover { background-color: #464646; }"
			"QPushButton:disabled { color: #888888; background-color: #2f2f2f; border-color: #3b3b3b; }"
			"QLineEdit, QSpinBox, QDoubleSpinBox, QComboBox, QTextEdit, QPlainTextEdit { "
				"background-color: #1f1f1f; color: #f0f0f0; border: 1px solid #555555; "
				"selection-background-color: #2d6ea3; }"
			"QTabWidget::pane { border: 1px solid #555555; }"
			"QTabBar::tab { background-color: #363636; color: #e8e8e8; "
				"padding: 6px; border: 1px solid #555555; border-bottom: none; }"
			"QTabBar::tab:selected { background-color: #4f8cc9; color: #ffffff; "
				"font-weight: 700; border-color: #74a6d8; }"
			"QStatusBar { background-color: #323232; color: #e8e8e8; }"
			"QToolTip { color: #ffffff; background-color: #444444; border: 1px solid #777777; }"
			"QProgressBar { border: 1px solid #555555; text-align: center; "
				"background-color: #1f1f1f; color: #e8e8e8; }"
			"QProgressBar::chunk { background-color: #4f8cc9; }"
			"QGroupBox { margin-top: 22px; padding-top: 8px; }"
			"QGroupBox::title { subcontrol-origin: margin; "
				"subcontrol-position: top left; left: 10px; padding: 0 4px; "
				"font-weight: 700; }");
}

static QString BuildLightThemeStyleSheet()
{
	return QString(
			"QTabBar::tab { background-color: #e6e6e6; color: #202020; "
				"padding: 6px; border: 1px solid #b8b8b8; border-bottom: none; }"
			"QTabBar::tab:selected { background-color: #2f5f9f; color: #ffffff; "
				"font-weight: 700; border-color: #4f78b4; }"
			"QGroupBox { margin-top: 22px; padding-top: 8px; }"
			"QGroupBox::title { subcontrol-origin: margin; "
				"subcontrol-position: top left; left: 10px; padding: 0 4px; "
				"font-weight: 700; }");
}

static int ClampRangeInt(int value, int minValue, int maxValue)
{
	if(value < minValue) return minValue;
	if(value > maxValue) return maxValue;
	return value;
}

static bool ConfirmExtractionCancel(QProgressDialog &progress,
		int currentValue, const QString &currentLabel)
{
	if(!progress.wasCanceled()) return false;

	int answer = QMessageBox::question(
			&progress,
			QObject::tr("Extractie onderbreken"),
			QObject::tr("Wil je de lopende extractie echt onderbreken?"),
			QMessageBox::Yes | QMessageBox::No,
			QMessageBox::No);
	if(answer == QMessageBox::Yes) return true;

	int minVal = progress.minimum();
	int maxVal = progress.maximum();
	progress.reset();
	progress.setRange(minVal, maxVal);
	progress.setValue(currentValue);
	progress.setLabelText(currentLabel);
	progress.show();
	qApp->processEvents();
	return false;
}

#ifndef USELIBAV
static QString FindExternalFfmpeg()
{
#ifdef Q_OS_WIN
	const QString bundled = QDir(qApp->applicationDirPath()).filePath("ffmpeg.exe");
	if(QFileInfo::exists(bundled))
		return bundled;
#endif
	return QStandardPaths::findExecutable("ffmpeg");
}

static void SaveTextureAsPngFrame(const FrameTexture *frame,
		const QString &frameDir, int frameIndex, const QRect &cropRect,
		bool flipHorizontal, bool flipVertical, int rotationDegrees)
{
	if(!frame || !frame->buf || frame->width <= 0 || frame->height <= 0)
		throw std::runtime_error("Video frame buffer is not initialized");

	QImage raw(reinterpret_cast<const uchar*>(frame->buf),
			frame->width, frame->height, QImage::Format_ARGB32);
	QImage out = raw;
	if(cropRect.width() > 0 && cropRect.height() > 0)
		out = out.copy(cropRect);
	if(flipHorizontal || flipVertical)
		out = out.mirrored(flipHorizontal, flipVertical);
	if(rotationDegrees != 0)
	{
		QTransform t;
		t.rotate(rotationDegrees);
		out = out.transformed(t, Qt::SmoothTransformation);
	}
	QString path = QDir(frameDir).filePath(
			QString("frame_%1.png").arg(frameIndex, 6, 10, QChar('0')));
	if(!out.save(path, "PNG"))
		throw std::runtime_error("Could not write temporary video frame image");
}

static QRect ComputeAlignedVideoCropRect(const FrameTexture *frame,
		const Frame_Window *frameWindow,
		float uiLeftNorm, float uiRightNorm,
		float uiTopNorm, float uiBottomNorm,
		bool useStableFrameCrop,
		float overlapDriftNorm)
{
	if(!frame || frame->width <= 1 || frame->height <= 1)
		return QRect();

	float leftNorm = std::min(uiLeftNorm, uiRightNorm);
	float rightNorm = std::max(uiLeftNorm, uiRightNorm);
	float staticTopNorm = uiTopNorm;
	float staticBottomNorm = 1.0f - uiBottomNorm;
	float topNorm = staticTopNorm;
	float bottomNorm = staticBottomNorm;

	auto clamp01 = [](float v) { return std::max(0.0f, std::min(1.0f, v)); };
	leftNorm = clamp01(leftNorm);
	rightNorm = clamp01(rightNorm);
	staticTopNorm = clamp01(staticTopNorm);
	staticBottomNorm = clamp01(staticBottomNorm);
	topNorm = staticTopNorm;
	bottomNorm = staticBottomNorm;

	if(frameWindow)
	{
		float fwLeft = std::min(frameWindow->pixbounds[0], frameWindow->pixbounds[1]);
		float fwRight = std::max(frameWindow->pixbounds[0], frameWindow->pixbounds[1]);
		if(std::abs(fwRight - fwLeft) > 0.01f)
		{
			leftNorm = clamp01(fwLeft);
			rightNorm = clamp01(fwRight);
		}

		if(!useStableFrameCrop)
		{
			// In adaptive mode, keep the user-defined crop height but shift
			// both lines together by the overlap drift derived from Search Size.
			float shiftedTop = clamp01(staticTopNorm + overlapDriftNorm);
			float shiftedBottom = clamp01(staticBottomNorm + overlapDriftNorm);
			topNorm = std::min(shiftedTop, shiftedBottom);
			bottomNorm = std::max(shiftedTop, shiftedBottom);
		}
	}

	if(bottomNorm < topNorm)
		std::swap(bottomNorm, topNorm);

	// Fallback to stable slider-based crop if dynamic values collapse.
	if((bottomNorm - topNorm) < 0.02f)
	{
		topNorm = std::min(staticTopNorm, staticBottomNorm);
		bottomNorm = std::max(staticTopNorm, staticBottomNorm);
	}

	int x1 = static_cast<int>(leftNorm * frame->width + 0.5f);
	int x2 = static_cast<int>(rightNorm * frame->width + 0.5f);
	int y1 = static_cast<int>(topNorm * frame->height + 0.5f);
	int y2 = static_cast<int>(bottomNorm * frame->height + 0.5f);

	x1 = std::max(0, std::min(frame->width - 1, x1));
	x2 = std::max(0, std::min(frame->width, x2));
	y1 = std::max(0, std::min(frame->height - 1, y1));
	y2 = std::max(0, std::min(frame->height, y2));

	int w = x2 - x1;
	int h = y2 - y1;
	if(w < 2)
	{
		x1 = std::max(0, std::min(frame->width - 2, x1));
		w = 2;
	}
	if(h < 2)
	{
		y1 = std::max(0, std::min(frame->height - 2, y1));
		h = 2;
	}

	if(w % 2) --w;
	if(h % 2) --h;
	if(w < 2) w = 2;
	if(h < 2) h = 2;

	return QRect(x1, y1, w, h);
}

static void EncodeVideoWithExternalFfmpeg(const QString &frameDir,
		const QString &audioWav, const QString &videoOut, double fps,
		int exportMode,
		int containerMode,
		int codecMode,
		int resolutionMode,
		int aspectRatioMode,
		int qualityPercent,
		int audioBitrateKbps,
		int presetMode,
		bool useAutoEq,
		double autoBrightness,
		double autoContrast,
		double autoSaturation,
		int totalFrames,
		QProgressDialog *progress, bool *wasCanceled,
		bool allowCancel, MainWindow *window)
{
	if(wasCanceled) *wasCanceled = false;
	AeoEtaReset etaReset(window);

	QString ffmpegBin = FindExternalFfmpeg();
	if(ffmpegBin.isEmpty())
		throw std::runtime_error(
				"FFmpeg executable not found for video export. "
				"Install FFmpeg or place ffmpeg.exe next to AEO-Light.");

	int effectiveQuality = std::max(1, std::min(100, qualityPercent));
	int effectiveAudioBitrate = std::max(96, std::min(512, audioBitrateKbps));
	switch(exportMode)
	{
	case SIMPLE_EXPORT_FAST:
		effectiveQuality = std::min(effectiveQuality, 65);
		effectiveAudioBitrate = std::min(effectiveAudioBitrate, 128);
		break;
	case SIMPLE_EXPORT_QUALITY:
		effectiveQuality = std::max(effectiveQuality, 90);
		effectiveAudioBitrate = std::max(effectiveAudioBitrate, 192);
		break;
	case SIMPLE_EXPORT_ULTRA:
		effectiveQuality = std::max(effectiveQuality, 96);
		effectiveAudioBitrate = std::max(effectiveAudioBitrate, 256);
		break;
	default:
		break;
	}

	int crf = 34 - (effectiveQuality * 20 / 100); // 100% -> 14, 1% -> 34
	crf = std::max(14, std::min(34, crf));
	int mpeg4Q = 11 - (effectiveQuality / 10);    // 100% -> 1, ~50% -> 6
	mpeg4Q = std::max(2, std::min(10, mpeg4Q));

	QString containerArg = "mp4";
	switch(containerMode)
	{
	case VIDEO_CONTAINER_MOV: containerArg = "mov"; break;
	case VIDEO_CONTAINER_MKV: containerArg = "matroska"; break;
	default: break;
	}

	QString codecArg = "libx264";
	switch(codecMode)
	{
	case VIDEO_CODEC_HEVC: codecArg = "libx265"; break;
	case VIDEO_CODEC_MPEG4: codecArg = "mpeg4"; break;
	default: break;
	}

	QString presetArg = "medium";
	switch(presetMode)
	{
	case 0: presetArg = "veryfast"; break;
	case 2: presetArg = "slow"; break;
	default: break;
	}
	if(exportMode == SIMPLE_EXPORT_ULTRA && presetArg != "slow")
		presetArg = "slow";

	QString fpsArg = QString::number(fps, 'f', 3);
	QString pattern = QDir(frameDir).filePath("frame_%06d.png");
	QStringList args;
	// pipe:1 keeps the frame count coming while ffmpeg writes the file.
	// Without it, a piped ffmpeg can hold the usual status line until the end,
	// and the remaining time then stays on "berekenen..." for the whole encode.
	args << "-y"
	     << "-hide_banner"
	     << "-nostats"
	     << "-progress" << "pipe:1"
	     << "-framerate" << fpsArg
	     << "-i" << pattern
	     << "-i" << audioWav
	     << "-f" << containerArg;

	QStringList vfParts;
	QSize targetSize = VideoResolutionSizeForMode(resolutionMode);
	if(targetSize.width() > 0 && targetSize.height() > 0)
	{
		vfParts << QString(
				"scale=w=%1:h=%2:force_original_aspect_ratio=decrease:flags=lanczos,"
				"pad=%1:%2:(ow-iw)/2:(oh-ih)/2:black")
				.arg(targetSize.width())
				.arg(targetSize.height());
	}
	if(useAutoEq)
	{
		QString eq = QString("eq=contrast=%1:brightness=%2")
				.arg(autoContrast, 0, 'f', 3)
				.arg(autoBrightness, 0, 'f', 3);
		if(std::abs(autoSaturation - 1.0) > 0.01)
			eq += QString(":saturation=%1").arg(autoSaturation, 0, 'f', 3);
		vfParts << eq;
	}
	const QString darExpr = VideoAspectRatioDarExprForMode(aspectRatioMode);
	if(!darExpr.isEmpty())
		vfParts << QString("setdar=%1").arg(darExpr);
	if(!vfParts.isEmpty())
	{
		args << "-vf" << vfParts.join(",");
	}

	if(codecArg == "mpeg4")
	{
		args << "-c:v" << "mpeg4"
			 << "-q:v" << QString::number(mpeg4Q)
			 << "-pix_fmt" << "yuv420p";
	}
	else
	{
		args << "-c:v" << codecArg
			 << "-preset" << presetArg
			 << "-crf" << QString::number(crf)
			 << "-pix_fmt" << "yuv420p";
	}

	args << "-c:a" << "aac"
		 << "-b:a" << QString("%1k").arg(effectiveAudioBitrate)
		 << "-shortest"
	     << videoOut;

	QProcess ffmpeg;
	ffmpeg.setProcessChannelMode(QProcess::MergedChannels);
	ffmpeg.start(ffmpegBin, args);
	if(!ffmpeg.waitForStarted())
		throw std::runtime_error("Could not start ffmpeg process");

	QString ffmpegOutput;
	QRegularExpression frameRegex("frame=\\s*(\\d+)");
	int encodedFrames = 0;
	int rateStartFrames = -1;
	qint64 rateStartMs = -1;
	QElapsedTimer ffmpegTimer;
	ffmpegTimer.start();

	auto updateFfmpegProgress = [&]()
	{
		if(!progress) return;
		if(totalFrames > 0)
		{
			progress->setRange(0, totalFrames);
			progress->setValue(std::max(0, std::min(totalFrames, encodedFrames)));
		}

		// The encoder can sit on the first frames while it starts. Measure the
		// remaining time from the frames that follow, so the first countdown is
		// not stretched by that start-up.
		if(encodedFrames > 0 && rateStartFrames < 0)
		{
			rateStartFrames = encodedFrames;
			rateStartMs = ffmpegTimer.elapsed();
		}
		const double elapsedSec = ffmpegTimer.elapsed() / 1000.0;
		const int framesSinceStart = rateStartFrames >= 0
				? std::max(0, encodedFrames - rateStartFrames) : 0;
		const double rateSec = rateStartMs >= 0
				? (ffmpegTimer.elapsed() - rateStartMs) / 1000.0 : 0.0;
		const bool known = totalFrames > 0 && framesSinceStart > 0 && rateSec >= 0.2;
		const double fpsNow = framesSinceStart / std::max(0.001, rateSec);
		const double remainingSec = known
				? (totalFrames - encodedFrames) / std::max(0.001, fpsNow)
				: 0.0;

		QString status = QString("Video coderen... (%1/%2 frames)")
				.arg(std::max(0, encodedFrames))
				.arg(std::max(0, totalFrames));
		status += QString("\nVerstreken: %1")
				.arg(FormatEtaSeconds(elapsedSec));

		if(known)
		{
			const double expectedTotalSec = elapsedSec + remainingSec;
			status += QString(" | Verwacht totaal: %1 | Resterend: %2")
					.arg(FormatEtaSeconds(expectedTotalSec))
					.arg(FormatEtaSeconds(remainingSec));
		}
		else
		{
			status += " | Verwacht totaal: --:-- | Resterend: --:--";
		}
		status += "\n(klik op Cancel om te onderbreken)";
		progress->setLabelText(status);
		if(window)
			window->setAeoEta(AeoRemainingText(known, remainingSec));
	};

	updateFfmpegProgress();

	while(ffmpeg.state() != QProcess::NotRunning)
	{
		ffmpeg.waitForFinished(100);
		ffmpegOutput += QString::fromLocal8Bit(ffmpeg.readAll());
		if(ffmpegOutput.size() > 32768)
			ffmpegOutput = ffmpegOutput.right(32768);
		auto matchIt = frameRegex.globalMatch(ffmpegOutput);
		while(matchIt.hasNext())
		{
			const QRegularExpressionMatch m = matchIt.next();
			encodedFrames = std::max(encodedFrames, m.captured(1).toInt());
		}
		updateFfmpegProgress();
		qApp->processEvents();
		if(window)
			window->WaitWhileExtractPaused(progress);
		if(window && window->ExtractStopRequested())
		{
			ffmpeg.terminate();
			if(!ffmpeg.waitForFinished(2000))
			{
				ffmpeg.kill();
				ffmpeg.waitForFinished(2000);
			}
			if(wasCanceled) *wasCanceled = true;
			window->RequestExtractCancel();
			return;
		}
		if(allowCancel && progress && progress->wasCanceled())
		{
			if(!ConfirmExtractionCancel(
						*progress, progress->value(), progress->labelText()))
			{
				continue;
			}
			ffmpeg.terminate();
			if(!ffmpeg.waitForFinished(2000))
			{
				ffmpeg.kill();
				ffmpeg.waitForFinished(2000);
			}
			if(wasCanceled) *wasCanceled = true;
			return;
		}
	}

	ffmpegOutput += QString::fromLocal8Bit(ffmpeg.readAll());

	if(ffmpeg.exitStatus() != QProcess::NormalExit || ffmpeg.exitCode() != 0)
	{
		throw std::runtime_error(
				QString("ffmpeg failed while creating video: %1").arg(ffmpegOutput).toStdString());
	}
}
#endif

extern "C" void SegvHandler(int param);
static jmp_buf segvJumpEnv;
static long lastFrameLoad = 0;
static const char *traceCurrentOperation = NULL;
static const char *traceSubroutineOperation = NULL;

#ifndef UMAX
	#define UMAX(b) ((1ull<<(b))-1)
#endif
#ifndef SMAX
	#define SMAX(b) (UMAX((b)-1))
#endif

//----------------------------------------------------------------------------
ExtractedSound::ExtractedSound() :
	frameIn(0),
	frameOut(0),
	videoStableCrop(true),
	videoDriftSensitivity(100),
	horizontalPictureStabilize(false),
	horizontalPictureStabilizeStrength(100),
	horizontalPictureStabilizeMaxShift(80),
	perforationAwareStabilize(false),
	perforationPolarityMode(PERFORATION_POLARITY_AUTO),
	verticalPerforationLock(false),
	verticalPerforationMaxShift(80),
	gamma(100),
	gain (100),
	redBalance(100),
	greenBalance(100),
	blueBalance(100),
	sCurve(0),
	overlap(20),
	lift(0),
	blur(0),
    fpsType(FPS_24),
    rot_angle(0),
    useBounds(true),
    usePixBounds(false),
    useSCurve(false),
    makeNegative(false),
    makeGray(false),
    applyRotation(false),
	sound(NULL),
	err(0)
{
	bounds[0] = bounds[1] = 0;
	pixBounds[0] = pixBounds[1] = 0;
	leftPixSearchSize = 60;
	framePitch[0] = framePitch[1] = 0;
	videoFrameCrop[0] = videoFrameCrop[1] = 100;
}

ExtractedSound::~ExtractedSound()
{
	//let the deque handle this: too many copies being made to
	// handle here. We'd need to switch to a smart pointer
#if 0
	if(sound != NULL)
	{
		sound->stop();
		QFile::remove(sound->fileName());
	}
#endif
}

bool ExtractedSound::operator ==(const ExtractedSound &ref) const
{
	if(frameIn != ref.frameIn) return false;
	if(frameOut != ref.frameOut) return false;
	if(framePitch[0] != ref.framePitch[0]) return false;
	if(framePitch[1] != ref.framePitch[1]) return false;
	if(videoFrameCrop[0] != ref.videoFrameCrop[0]) return false;
	if(videoFrameCrop[1] != ref.videoFrameCrop[1]) return false;
	if(videoStableCrop != ref.videoStableCrop) return false;
	if(videoDriftSensitivity != ref.videoDriftSensitivity) return false;
	if(horizontalPictureStabilize != ref.horizontalPictureStabilize) return false;
	if(horizontalPictureStabilizeStrength != ref.horizontalPictureStabilizeStrength) return false;
	if(horizontalPictureStabilizeMaxShift != ref.horizontalPictureStabilizeMaxShift) return false;
	if(perforationAwareStabilize != ref.perforationAwareStabilize) return false;
	if(perforationPolarityMode != ref.perforationPolarityMode) return false;
	if(verticalPerforationLock != ref.verticalPerforationLock) return false;
	if(verticalPerforationMaxShift != ref.verticalPerforationMaxShift) return false;
	if(overlap != ref.overlap) return false;

	if(useBounds != ref.useBounds) return false;
	if(usePixBounds != ref.usePixBounds) return false;
	if(useBounds &&
			((bounds[0] != ref.bounds[0]) || (bounds[1] != ref.bounds[1])))
		return false;
	if(usePixBounds &&
			((pixBounds[0] != ref.pixBounds[0]) ||
			(pixBounds[1] != ref.pixBounds[1])))
		return false;
	if(leftPixSearchSize != ref.leftPixSearchSize) return false;

	if(gamma != ref.gamma) return false;
	if(gain != ref.gain) return false;
	if(redBalance != ref.redBalance) return false;
	if(greenBalance != ref.greenBalance) return false;
	if(blueBalance != ref.blueBalance) return false;
	if(lift != ref.lift) return false;
	if(blur != ref.blur) return false;

	if(useSCurve != ref.useSCurve) return false;
	if(useSCurve && (sCurve != ref.sCurve)) return false;

	if(fpsType != ref.fpsType) return false;

	if(makeNegative != ref.makeNegative) return false;
	if(makeGray != ref.makeGray) return false;

	return true;
}

//----------------------------------------------------------------------------

#define TRANSSLIDER_VALUE 200


QString MainWindow::Version()
{
	// Version number is set in the .pro file
	return QCoreApplication::applicationName() + QString(" v") +
			QCoreApplication::applicationVersion() /* + " (" __DATE__ ")"*/;
}

void RecursivelyEnable(QLayout *l, bool enable=true)
{
	int i;
	QLayoutItem *item;

	for(i=0; i<l->count(); ++i)
	{
		item = l->itemAt(i);
		if(item)
		{
			if(item->widget()) item->widget()->setEnabled(enable);
			else if(item->layout()) RecursivelyEnable(item->layout(), enable);
		}
	}
}

// -------------------------------------------------------------------
// Constructor
// -------------------------------------------------------------------

MainWindow::MainWindow(QWidget *parent) :
	QMainWindow(parent),
	ui(new Ui::MainWindow)
{
	ui->setupUi(this);
	setWindowTitle(tr("Film restoration"));
	InstallFrameSnedeProjectMenu();
	ApplyThemeFromSettings();
	AppFont::applyAll();

    #ifdef Q_OS_WIN
	QString fontsize = "18pt";
	#else
	QString fontsize = "24pt";
	#endif

	ui->actionAbout->setMenuRole(QAction::AboutRole);
	ui->actionQuit->setMenuRole(QAction::QuitRole);
	ui->actionPreferences->setMenuRole(QAction::PreferencesRole);

	#ifdef AVAILABLE_MAC_OS_X_VERSION_10_11_AND_LATER
	// As of 10.11 (El Capitan), OSX automagically adds "Enter Full Screen"
	// to any menu named "View", so we have to name it something else in
	// order to avoid this undesired behavior.
	// Here we append a zero-width space character.
	ui->menuView->setTitle("View\u200C");
	#endif

	ui->appNameLabel->setText(
			QString("<html><head/><body><p><span style=\" font-size:"
			+ fontsize + ";\">")
            + Version() + QString("</span></p></body></html>"));

	ui->FramePitchendSlider->setValue(this->scan.overlapThreshold);

	ui->maxFrequencyFrame->setVisible(false);
	ui->tabWidget->setCurrentIndex(0);
	if(ui->tabWidget && ui->tabWidget->tabBar())
	{
		QTabBar *tabs = ui->tabWidget->tabBar();
		tabs->setExpanding(true);
		tabs->setUsesScrollButtons(false);
		tabs->setElideMode(Qt::ElideNone);
	}
	applyInnerTabLabels();
	if(ui->statusBar && !layoutProfileStatusLabel)
	{
		layoutProfileStatusLabel = new QLabel(ui->statusBar);
		layoutProfileStatusLabel->setObjectName("layoutProfileStatusLabel");
		layoutProfileStatusLabel->setMargin(2);
		ui->statusBar->addPermanentWidget(layoutProfileStatusLabel, 0);
	}
	if(ui->soundtrackResetButton && ui->tab)
	{
		const QRect resetRect = ui->soundtrackResetButton->geometry();
		QPushButton *factoryResetButton = new QPushButton(tr("Factory Reset"), ui->tab);
		factoryResetButton->setGeometry(
				resetRect.x() + resetRect.width() + 6,
				resetRect.y(),
				resetRect.width(),
				resetRect.height());
		factoryResetButton->setToolTip(
				tr("Herstel deze sectie naar fabriekswaarden (niet je opgeslagen defaults)."));
		connect(factoryResetButton, &QPushButton::clicked, this, [this]()
		{
			ResetSoundtrackSectionToFactoryDefaults();
		});
	}
	if(ui->imageResetButton && ui->tab_2)
	{
		const QRect resetRect = ui->imageResetButton->geometry();
		QPushButton *factoryResetButton = new QPushButton(tr("Factory Reset"), ui->tab_2);
		factoryResetButton->setObjectName("imageFactoryResetButton");
		factoryResetButton->setGeometry(
				resetRect.x() + resetRect.width() + 6,
				resetRect.y(),
				resetRect.width(),
				resetRect.height());
		factoryResetButton->setToolTip(
				tr("Herstel deze sectie naar fabriekswaarden (niet je opgeslagen defaults)."));
		connect(factoryResetButton, &QPushButton::clicked, this, [this]()
		{
			ResetImageSectionToFactoryDefaults();
		});
	}
	if(ui->tab_2 && ui->horizontalLayoutWidget_2)
	{
		// Scan Frame, the transport slider, Set In/Out and Rotate belong
		// on Image Proc, under that tab's own controls.
		ui->horizontalLayoutWidget_2->setParent(ui->tab_2);
	}
	if(ui->horizontalLayout_6)
	{
		QPushButton *factoryResetButton = new QPushButton(tr("Factory Reset"), this);
		factoryResetButton->setToolTip(
				tr("Herstel export/extraheer-instellingen naar fabriekswaarden."));
		ui->horizontalLayout_6->insertWidget(1, factoryResetButton);
		connect(factoryResetButton, &QPushButton::clicked, this, [this]()
		{
			ResetExtractSectionToFactoryDefaults();
		});
	}
	InstallExtractRunControls();
	if(ui->tab_3 && ui->horizontalLayout_3 && ui->viewOptionsLayout)
	{
		// Move View options from the global bottom strip into Extract A/V.
		// takeAt() returns the nested layout itself; deleting that item
		// destroys the layout and crashes on the next use.
		QLayoutItem *viewItem = ui->horizontalLayout_3->takeAt(0);
		QLayout *movedViewLayout = (viewItem && viewItem->layout()) ?
				viewItem->layout() : nullptr;
		if(viewItem && !movedViewLayout)
			delete viewItem;
		QLayoutItem *leadingSpacer = ui->horizontalLayout_3->itemAt(0);
		if(leadingSpacer && leadingSpacer->spacerItem())
			delete ui->horizontalLayout_3->takeAt(0);

		if(movedViewLayout)
		{
			movedViewLayout->setParent(nullptr);
			// The designer spacer only existed to fill the old bottom strip.
			// Inside the Extract group it stretches the box over the slider.
			for(int i = movedViewLayout->count() - 1; i >= 0; --i)
			{
				QLayoutItem *item = movedViewLayout->itemAt(i);
				if(item && item->spacerItem())
					delete movedViewLayout->takeAt(i);
			}
			extractViewOptionsGroupBox = new QGroupBox(tr("View options"), ui->tab_3);
			extractViewOptionsGroupBox->setObjectName("extractViewOptionsGroupBox");
			QVBoxLayout *extractViewOptionsLayout = new QVBoxLayout(extractViewOptionsGroupBox);
			extractViewOptionsLayout->setContentsMargins(8, 16, 8, 8);
			extractViewOptionsLayout->setSpacing(4);
			extractViewOptionsLayout->addLayout(movedViewLayout);
			if(ui->label_3)
				ui->label_3->setVisible(false);
		}
	}
	if(ui->tab_3 && ui->gridLayoutWidget_3)
	{
		// Move sample buttons + Auto Load Settings into Extract A/V tab.
		ui->gridLayoutWidget_3->setParent(ui->tab_3);
	}
	PositionExtractTabAuxSections();
	//ui->soundtrackSettingGrid->setRowStretch(0,1);
	frame_window = NULL;
	paramCopyLock = false;
	samplesPlayed.resize(4);
	currentMeta = NULL;
	currentFrameTexture = NULL;
	outputFrameTexture = NULL;

	// turn off stuff that can't be used until a project is loaded
	ui->saveprojectButton->setEnabled(false);
	ui->actionSave_Settings->setEnabled(false);
	ui->actionShow_Overlap->setEnabled(false);
	ui->actionShow_Soundtrack_Only->setEnabled(false);
	ui->actionWaveform_Zoom->setEnabled(false);
	ui->loadSettingsButton->setEnabled(false);
	ui->loadLastSettingsButton->setEnabled(false);
	ui->tabWidget->setEnabled(false);
	RecursivelyEnable(ui->viewOptionsLayout, false);
	RecursivelyEnable(ui->frameNumberLayout, false);
	SetImageBalanceControlsEnabled(false);
	RecursivelyEnable(ui->sampleLayout, false);
    UpdateQueueWidgets();

    // turn of fthe XML sidecard stuff
    ui->xmlSidecarComboBox->setVisible(false);
    ui->xmlSidecarLabel->setVisible(false);

    ui->filmrate_PD->setCurrentIndex(1); // default to 24fps
    ui->degreeSpinBox->setSingleStep(0.01);
	// skip license agreement if disabled by preference, otherwise keep
	// the existing per-version acceptance behavior.
	QSettings settings;
	settings.beginGroup("ui");
	const bool skipLicenseAgreement =
			settings.value("skip-license-agreement", false).toBool();
	const bool previousSessionClean =
			settings.value("last-session-clean-exit", true).toBool();
	const bool hasLastSessionSnapshot =
			!settings.value("last-used-settings", "").toString().trimmed().isEmpty();
	settings.endGroup();
	sessionRecoveryPending = (!previousSessionClean && hasLastSessionSnapshot);
	SetSessionCleanExitFlag(false);
	QString ag = settings.value("license","0.1").toString();
	QVersionNumber agv = QVersionNumber::fromString(ag);
	QVersionNumber thisv = QVersionNumber::fromString(APP_VERSION);


	Log() << "Starting project: " << startingProjectFilename << "\n";

	if(!skipLicenseAgreement && QVersionNumber::compare(agv, thisv) < 0)
		QTimer::singleShot(0, this, SLOT(LicenseAgreement()));
	else
		QTimer::singleShot(0, this, SLOT(OpenStartingProject()));

	prevProjectDir = "";

	// start log with timestamp
	Log() << QDateTime::currentDateTime().toString() << "\n";

	isVideoMuxingRisky = false;
	videoExportMode = SIMPLE_EXPORT_STANDARD;
	videoTargetProfileMode = VIDEO_TARGET_PROFILE_CUSTOM;
	videoContainerMode = VIDEO_CONTAINER_MP4;
	videoCodecMode = VIDEO_CODEC_H264;
	videoResolutionMode = VIDEO_RESOLUTION_SOURCE;
	videoAspectRatioMode = VIDEO_ASPECT_RATIO_SOURCE;
	videoQualityPercent = 85;
	videoAudioBitrateKbps = 192;
	videoPresetMode = 1;
	outputConflictMode = 0;
	outputOpenFolderAfterExport = false;
	autoCleanupTempFilesEnabled = true;
	exportReportMode = EXPORT_REPORT_OFF;
	queueBatchReportMode = QUEUE_BATCH_REPORT_OFF;
	videoAudioOffsetCorrectionEnabled = false;
	videoUseStableFrameCrop = true;
	videoDriftSensitivityFactor = 1.0f;
	horizontalPictureStabilizationEnabled = false;
	horizontalPictureStabilizationStrengthFactor = 1.0f;
	horizontalPictureStabilizationMaxShiftPixels = 80;
	horizontalPictureStabilizationSmoothFactor = 0.75f;
	horizontalPictureStabilizationCurrentShiftPixels = 0.0f;
	horizontalPictureStabilizationReferenceCenterX = 0.0f;
	horizontalPictureStabilizationReferenceReady = false;
	perforationAwareStabilizationEnabled = false;
	perforationPolarityMode = PERFORATION_POLARITY_AUTO;
	verticalPerforationLockEnabled = false;
	verticalPerforationMaxShiftPixels = 80;
	verticalPerforationSmoothFactor = 0.75f;
	verticalPerforationCurrentShiftPixels = 0.0f;
	verticalPerforationReferenceCenterY = 0.0f;
	verticalPerforationReferenceReady = false;
	horizontalPictureStabilizationFrameBuffer = NULL;
	videoFlipHorizontal = false;
	videoFlipVertical = false;
	videoRotationDegrees = 0;
	pitchControlSyncLock = false;
	videoCropControlSyncLock = false;
	skipCloseConfirmation = false;
	applyingWindowLayout = false;
	audioQualityPresetSyncLock = false;
	audioOnlyQualityPresetSyncLock = false;
	queueBatchRunning = false;
	queueBatchPaused = false;
	queueBatchSkipRequested = false;
	lastExtractFailureReason.clear();
	autoOptimizeFramesEnabled = false;
	autoOptimizeVideoEnabled = false;
	autoOptimizeColorEnabled = true;
	autoOptimizeContrastEnabled = true;
	autoOptimizeProfileMode = 1;
	autoContrastLevel = 100;
	autoColorLevel = 100;
	compactModeEnabled = false;
	autoOptimizeFrameApplyLock = false;
	suppressFrameAutoOptimizeDuringExtraction = false;
	uiScalePercent = -1;
	uiScaleGeometryCaptured = false;
	uiScaleLayoutActive = false;
	uiScaleBaseSize = QSize();
	LoadVideoExportSettings();
	LoadExtractOutputSettings();
	SetupImageProcExtras();
	InstallInlineHelpIcons();
	bool usedLegacyShowHelpKey = false;
	const bool showHelpText = ReadShowHelpTextSetting(&usedLegacyShowHelpKey);
	UpdateHelpTextVisibility(showHelpText, usedLegacyShowHelpKey);
	ApplyCompactModePreference();
	{
		// Safer default than hard-embedding the OpenGL preview in the main UI:
		// use single-monitor split mode for first-time users so preview and
		// controls open side-by-side as one workflow.
		QSettings uiDefaults;
		uiDefaults.beginGroup("ui");
		const bool hasLayoutMode = uiDefaults.contains("window-layout-mode");
		const bool hasLegacyDual = uiDefaults.contains("window-layout-dual-screen");
		const bool hasLegacySingle = uiDefaults.contains("window-layout-single-fill");
		if(!hasLayoutMode && !hasLegacyDual && !hasLegacySingle)
		{
			uiDefaults.setValue("window-layout-mode", "single");
			uiDefaults.setValue("window-layout-target-monitor", 0);
			uiDefaults.setValue("window-layout-dual-swap", false);
			// Keep legacy mirrors aligned for older preference readers.
			uiDefaults.setValue("window-layout-dual-screen", false);
			uiDefaults.setValue("window-layout-single-fill", true);
		}
		uiDefaults.endGroup();
	}

	CaptureUiScaleBaseGeometry();
	RestoreUiWindowSettings();
	UpdateAdaptiveUiScale();
	InstallAppTabs();
	InstallExtractFrameKeyboardEntry();
	AppFont::applyAll();
	aeoTabKey = new QShortcut(AppShortcuts::sequence("aeo-tab"), this);
	aeoTabKey->setContext(Qt::WindowShortcut);
	connect(aeoTabKey, &QShortcut::activated, this, [this]() {
		if(appTabs)
			appTabs->setCurrentIndex(0);
	});
	cropTabKey = new QShortcut(AppShortcuts::sequence("crop-tab"), this);
	cropTabKey->setContext(Qt::WindowShortcut);
	connect(cropTabKey, &QShortcut::activated, this, [this]() { EnsureFrameSnede(); });

	sessionAutosaveTimer = new QTimer(this);
	sessionAutosaveTimer->setInterval(20000);
	connect(sessionAutosaveTimer, &QTimer::timeout, this, [this]()
	{
		if(this->scan.inFile.IsReady())
			SaveLastUsedSettingsSnapshot();
	});
	sessionAutosaveTimer->start();

	#ifdef USE_MUX_HACK
	encStartFrame = 0;
	encNumFrames = 0;
	encCurFrame = 0;

	encVideoBufSize = 0;

	encRGBFrame = NULL;
	encS16Frame = NULL;

	encAudioLen = 0;
	encAudioNextPts = 0;
	#endif

    connect(ui->queueLoad1Button, &QPushButton::clicked,
            this, [this](){ this->QueueLoadSettings(0); });
    connect(ui->queueLoad2Button, &QPushButton::clicked,
            this, [this](){ this->QueueLoadSettings(1); });
    connect(ui->queueLoad3Button, &QPushButton::clicked,
            this, [this](){ this->QueueLoadSettings(2); });
    connect(ui->queueLoad4Button, &QPushButton::clicked,
            this, [this](){ this->QueueLoadSettings(3); });
    connect(ui->queueLoad5Button, &QPushButton::clicked,
            this, [this](){ this->QueueLoadSettings(4); });

    connect(ui->queueUpdate1Button, &QPushButton::clicked,
            this, [this](){ this->QueueUpdateSettings(0); });
    connect(ui->queueUpdate2Button, &QPushButton::clicked,
            this, [this](){ this->QueueUpdateSettings(1); });
    connect(ui->queueUpdate3Button, &QPushButton::clicked,
            this, [this](){ this->QueueUpdateSettings(2); });
    connect(ui->queueUpdate4Button, &QPushButton::clicked,
            this, [this](){ this->QueueUpdateSettings(3); });
    connect(ui->queueUpdate5Button, &QPushButton::clicked,
            this, [this](){ this->QueueUpdateSettings(4); });

	connect(ui->queueDuplicate1Button, &QPushButton::clicked,
			this, [this](){ this->QueueDuplicateSettings(0); });
	connect(ui->queueDuplicate2Button, &QPushButton::clicked,
			this, [this](){ this->QueueDuplicateSettings(1); });
	connect(ui->queueDuplicate3Button, &QPushButton::clicked,
			this, [this](){ this->QueueDuplicateSettings(2); });
	connect(ui->queueDuplicate4Button, &QPushButton::clicked,
			this, [this](){ this->QueueDuplicateSettings(3); });
	connect(ui->queueDuplicate5Button, &QPushButton::clicked,
			this, [this](){ this->QueueDuplicateSettings(4); });

	connect(ui->queueUp1Button, &QPushButton::clicked,
			this, [this](){ this->QueueMoveSettingsUp(0); });
	connect(ui->queueUp2Button, &QPushButton::clicked,
			this, [this](){ this->QueueMoveSettingsUp(1); });
	connect(ui->queueUp3Button, &QPushButton::clicked,
			this, [this](){ this->QueueMoveSettingsUp(2); });
	connect(ui->queueUp4Button, &QPushButton::clicked,
			this, [this](){ this->QueueMoveSettingsUp(3); });
	connect(ui->queueUp5Button, &QPushButton::clicked,
			this, [this](){ this->QueueMoveSettingsUp(4); });

	connect(ui->queueDown1Button, &QPushButton::clicked,
			this, [this](){ this->QueueMoveSettingsDown(0); });
	connect(ui->queueDown2Button, &QPushButton::clicked,
			this, [this](){ this->QueueMoveSettingsDown(1); });
	connect(ui->queueDown3Button, &QPushButton::clicked,
			this, [this](){ this->QueueMoveSettingsDown(2); });
	connect(ui->queueDown4Button, &QPushButton::clicked,
			this, [this](){ this->QueueMoveSettingsDown(3); });
	connect(ui->queueDown5Button, &QPushButton::clicked,
			this, [this](){ this->QueueMoveSettingsDown(4); });

    connect(ui->queueImportVFBClipsButton, &QPushButton::clicked,
            this, &MainWindow::QueueImportVFB);
	connect(ui->queueRetryFailedButton, &QPushButton::clicked,
			this, [this]() { this->RetryFailedQueueItems(); });

	// Quick-access shortcuts for the most-used extraction actions.
	extractShortcut = new QShortcut(AppShortcuts::sequence("extract"), this);
	connect(extractShortcut, &QShortcut::activated, this, [this]()
	{
		if(ui->extractGLButton->isEnabled())
			ui->extractGLButton->click();
	});
	testRunShortcut = new QShortcut(AppShortcuts::sequence("test-run"), this);
	connect(testRunShortcut, &QShortcut::activated, this, [this]()
	{
		if(ui->testRunExportButton->isEnabled())
			ui->testRunExportButton->click();
	});
	enqueueShortcut = new QShortcut(AppShortcuts::sequence("enqueue"), this);
	connect(enqueueShortcut, &QShortcut::activated, this, [this]()
	{
		if(ui->enqueueButton->isEnabled())
			ui->enqueueButton->click();
	});
	lastSettingsShortcut = new QShortcut(AppShortcuts::sequence("last-settings"), this);
	connect(lastSettingsShortcut, &QShortcut::activated, this, [this]()
	{
		if(ui->loadLastSettingsButton->isEnabled())
			ui->loadLastSettingsButton->click();
	});

	applyShortcuts();

	ui->extractGLButton->setText(tr("Exporteren"));
	ui->extractGLButton->setToolTip(
			tr("Start extractie (Ctrl+E)"));
	ui->testRunExportButton->setToolTip(
			tr("Korte test-export (Ctrl+T)"));
	ui->enqueueButton->setToolTip(
			tr("Voeg huidige instellingen toe aan queue (Ctrl+Shift+A)"));
	ui->loadLastSettingsButton->setToolTip(
			tr("Laad laatst gebruikte instellingen (Ctrl+L)"));
	if(ui->menuFile)
	{
		ui->menuFile->addSeparator();
		QAction *healthCheckAction = new QAction(
				tr("Project Health Check"), this);
		connect(healthCheckAction, &QAction::triggered, this, [this]()
		{
			RunProjectHealthCheck();
		});
		ui->menuFile->addAction(healthCheckAction);

		QAction *resetLayoutAction = new QAction(
				tr("Herstel standaard vensterlayout"), this);
		connect(resetLayoutAction, &QAction::triggered, this, [this]()
		{
			ResetWindowLayoutToStandard();
		});
		ui->menuFile->addAction(resetLayoutAction);
	}
	UpdateVideoStabilizationControls();
	SetupStabilizationMethodChoice();
	UpdateHorizontalPictureStabilizationControls();
	if(ui->menuHelp)
	{
		QAction *manualAction = new QAction(tr("Handleiding"), this);
		manualAction->setObjectName("manualAction");
		connect(manualAction, &QAction::triggered, this, [this]() {
			const QString name = AppLanguage::isDutch()
					? QString("Film-restauratie-handleiding.pdf")
					: QString("Film-restoration-manual.pdf");
			const QString path = QDir(QCoreApplication::applicationDirPath()).filePath(name);
			if(!QFileInfo::exists(path) || !QDesktopServices::openUrl(QUrl::fromLocalFile(path)))
				QMessageBox::information(this, tr("Handleiding"),
						tr("De handleiding staat niet naast het programma."));
		});
		ui->menuHelp->insertAction(ui->actionAcknowledgements, manualAction);
	}
	ButtonHelp::apply(this);
}

MainWindow::~MainWindow()
{
	DeleteTempSoundFile();
	if(horizontalPictureStabilizationFrameBuffer)
	{
		delete [] horizontalPictureStabilizationFrameBuffer;
		horizontalPictureStabilizationFrameBuffer = NULL;
	}
	delete ui;
}

void MainWindow::closeEvent(QCloseEvent *event)
{
	auto closePreviewWindow = [this]() {
		if(previewDockWidget)
			previewDockWidget->close();
		else if(frame_window)
			frame_window->close();
	};
	auto finalizeGracefulExit = [this, &closePreviewWindow]() {
		if(this->scan.inFile.IsReady())
			SaveLastUsedSettingsSnapshot();
		SaveImageProcTargets();
		SetSessionCleanExitFlag(true);
		SaveUiWindowSettings();
		closePreviewWindow();
	};

	if(skipCloseConfirmation)
	{
		finalizeGracefulExit();
		event->accept();
		return;
	}

	QSettings settings;
	settings.beginGroup("ui");
	bool skipConfirmByPreference =
			settings.value("skip-close-confirmation", false).toBool();
	settings.endGroup();
	if(skipConfirmByPreference)
	{
		finalizeGracefulExit();
		event->accept();
		return;
	}

	int answer = QMessageBox::question(
			this,
			tr("Film restauratie afsluiten"),
			tr("Wil je Film restauratie echt afsluiten?"),
			QMessageBox::Yes | QMessageBox::No,
			QMessageBox::No);
	if(answer == QMessageBox::Yes)
	{
		finalizeGracefulExit();
		event->accept();
	}
	else
		event->ignore();
}

void MainWindow::moveEvent(QMoveEvent *event)
{
	QMainWindow::moveEvent(event);
	PositionPreviewWindowBesideMainWindow();
}

void MainWindow::resizeEvent(QResizeEvent *event)
{
	QMainWindow::resizeEvent(event);
	UpdateAdaptiveUiScale();
	if(previewDockWidget)
		ApplyEmbeddedPreviewDockSizing(false);
	ApplyAeoSplitSizes();
	PositionPreviewWindowBesideMainWindow();
	paintAeoEta();
}

void MainWindow::CaptureUiScaleBaseGeometry()
{
	QWidget *cw = (ui && ui->centralWidget) ? ui->centralWidget : this->centralWidget();
	if(!cw) return;

	uiScaleBaseSize = cw->size();
	if(uiScaleBaseSize.width() <= 0 || uiScaleBaseSize.height() <= 0)
		uiScaleBaseSize = QSize(760, 640);

	uiScaleBaseGeometry.clear();
	uiScaleBaseFontPt.clear();

	// The positioned panels live on the scroll contents, not on the
	// QScrollArea itself. Capturing the scroll area missed the tab and
	// the transport bar, so the bar stayed on top of Extract A/V.
	QWidget *layoutRoot = (ui && ui->scrollAreaWidgetContents) ?
			ui->scrollAreaWidgetContents : cw;
	uiScaleBaseGeometry.insert(layoutRoot, layoutRoot->geometry());

	const QList<QWidget*> topChildren = layoutRoot->findChildren<QWidget*>(
			QString(), Qt::FindDirectChildrenOnly);
	for(QWidget *w : topChildren)
	{
		if(!w) continue;
		uiScaleBaseGeometry.insert(w, w->geometry());
	}

	QList<QWidget*> allChildren = cw->findChildren<QWidget*>();
	allChildren.prepend(cw);
	for(QWidget *w : allChildren)
	{
		if(!w) continue;
		int pt = w->font().pointSize();
		if(pt > 0)
			uiScaleBaseFontPt.insert(w, pt);
	}

	uiScaleGeometryCaptured = true;
}

bool MainWindow::AudioOutputEnabled() const
{
	return !ui || !ui->outputAudioCheckBox || ui->outputAudioCheckBox->isChecked();
}

void MainWindow::InstallExtractRunControls()
{
	if(!ui || !ui->tab_3 || !ui->horizontalLayout_6 || extractPauseButton)
		return;

	extractPauseButton = new QPushButton(tr("Pauze"), ui->horizontalLayoutWidget_3);
	extractStopButton = new QPushButton(tr("Stop"), ui->horizontalLayoutWidget_3);
	extractContinueButton = new QPushButton(tr("Ga verder"), ui->horizontalLayoutWidget_3);
	extractPauseButton->setStyleSheet(
			"QPushButton { background-color: #c9a227; border: 1px solid #e0bc45; color: #1a1a1a; font-weight: 600; }"
			"QPushButton:disabled { background-color: #2f2f2f; border: 1px solid #444444; color: #888888; }");
	extractStopButton->setStyleSheet(
			"QPushButton { background-color: #a33b3b; border: 1px solid #c45a5a; color: #ffffff; font-weight: 600; }"
			"QPushButton:disabled { background-color: #2f2f2f; border: 1px solid #444444; color: #888888; }");
	extractContinueButton->setStyleSheet(
			"QPushButton { background-color: #2f5f9f; border: 1px solid #4f78b4; color: #ffffff; font-weight: 600; }"
			"QPushButton:disabled { background-color: #2f2f2f; border: 1px solid #444444; color: #888888; }");
	extractPauseButton->setToolTip(tr("Pauzeer de lopende export."));
	extractStopButton->setToolTip(tr("Stop de lopende export."));
	extractContinueButton->setToolTip(tr("Hervat de gepauzeerde export."));
	ui->horizontalLayout_6->addWidget(extractPauseButton);
	ui->horizontalLayout_6->addWidget(extractStopButton);
	ui->horizontalLayout_6->addWidget(extractContinueButton);
	connect(extractPauseButton, &QPushButton::clicked, this, [this]() {
		if(!extractRunning)
			return;
		extractPaused = true;
		UpdateExtractRunButtons();
	});
	connect(extractContinueButton, &QPushButton::clicked, this, [this]() {
		extractPaused = false;
		UpdateExtractRunButtons();
	});
	connect(extractStopButton, &QPushButton::clicked, this, [this]() {
		if(!extractRunning)
			return;
		extractStopRequested = true;
		extractPaused = false;
		requestCancel = true;
		UpdateExtractRunButtons();
	});

	extractSettingsGroupBox = new QGroupBox(tr("Instellingen"), ui->tab_3);
	extractSettingsGroupBox->setObjectName("extractSettingsGroupBox");
	QVBoxLayout *summaryLayout = new QVBoxLayout(extractSettingsGroupBox);
	summaryLayout->setContentsMargins(8, 16, 8, 8);
	summaryLayout->setSpacing(6);
	extractSettingsSummary = new QTextEdit(extractSettingsGroupBox);
	extractSettingsSummary->setReadOnly(true);
	extractSettingsPrintButton = new QPushButton(tr("Afdrukken"), extractSettingsGroupBox);
	extractSettingsPrintButton->setToolTip(tr("Druk de huidige extractie-instellingen af."));
	summaryLayout->addWidget(extractSettingsSummary, 1);
	summaryLayout->addWidget(extractSettingsPrintButton, 0, Qt::AlignRight);
	connect(extractSettingsPrintButton, &QPushButton::clicked, this, [this]() {
		PrintExtractSettingsSummary();
	});
	if(ui->outputAudioCheckBox)
		ui->outputAudioCheckBox->setToolTip(
				tr("Schrijf het WAV-bestand. Uit laat de video toch met geluid starten."));
	UpdateExtractRunButtons();
	UpdateExtractOutputControls();
}

void MainWindow::UpdateExtractRunButtons()
{
	if(ui && ui->extractGLButton)
		ui->extractGLButton->setEnabled(!extractRunning);
	if(extractPauseButton)
		extractPauseButton->setEnabled(extractRunning && !extractPaused);
	if(extractStopButton)
		extractStopButton->setEnabled(extractRunning);
	if(extractContinueButton)
		extractContinueButton->setEnabled(extractRunning && extractPaused);
}

bool MainWindow::ExtractStopRequested() const
{
	return extractStopRequested || requestCancel;
}

void MainWindow::RequestExtractCancel()
{
	requestCancel = true;
}

void MainWindow::WaitWhileExtractPaused(QProgressDialog *progress)
{
	while(extractPaused && !extractStopRequested && !requestCancel)
	{
		if(progress)
			progress->setLabelText(tr("Extractie gepauzeerd. Kies Ga verder of Stop."));
		UpdateExtractRunButtons();
		qApp->processEvents(QEventLoop::AllEvents, 50);
		QThread::msleep(40);
	}
}

void MainWindow::RefreshExtractSettingsSummary()
{
	if(!extractSettingsSummary || !ui)
		return;

	QStringList lines;
	lines << tr("Frame In") + QString(": %1").arg(ui->frameInSpinBox->value());
	lines << tr("Frame Out") + QString(": %1").arg(ui->frameOutSpinBox->value());
	lines << tr("Sampling Rate") + QString(": %1").arg(ui->filerate_PD->currentText());
	lines << tr("Bit Depth") + QString(": %1").arg(ui->bitDepthComboBox->currentText());
	lines << tr("Voorloop van de") + QString(": %1").arg(ui->advance_CB->currentText());
	lines << tr("Audio kwaliteit") + QString(": %1").arg(ui->audioQualityPresetComboBox->currentText());
	lines << tr("Audio only kwaliteit") + QString(": %1").arg(ui->audioOnlyQualityPresetComboBox->currentText());
	lines << tr("Audio-output WAV") + QString(": %1").arg(
			AudioOutputEnabled() ? tr("Aan") : tr("Uit"));
	lines << tr("Audio output") + QString(": %1").arg(ui->audioOutputFilenameEdit->text());
	lines << tr("Output video") + QString(": %1").arg(
			ui->outputVideoCheckBox->isChecked() ? tr("Aan") : tr("Uit"));
	lines << tr("Video output") + QString(": %1").arg(ui->videoOutputFilenameEdit->text());
	lines << tr("Video size") + QString(": %1").arg(ui->outputVideoSizeComboBox->currentText());
	lines << tr("Naam-template") + QString(": %1").arg(ui->outputFilenameTemplateEdit->text());
	lines << tr("Bestaand bestand") + QString(": %1").arg(ui->outputConflictModeComboBox->currentText());
	lines << tr("Export rapport") + QString(": %1").arg(ui->outputExportReportModeComboBox->currentText());
	if(ui->videoFrameTopSlider)
		lines << tr("Video Top/Bottom") + QString(": %1 / %2").arg(
				ui->videoFrameTopSlider->value()).arg(ui->videoFrameBottomSlider->value());
	if(stabilizationMethodCombo)
		lines << tr("Stabilisatiemethode") + QString(": %1").arg(stabilizationMethodCombo->currentText());
	lines << QString("Lift / Gamma / Gain: %1 / %2 / %3").arg(
			ui->liftSlider->value()).arg(
			ui->gammaSlider->value()).arg(
			ui->gainSlider->value());
	if(imageBrightnessSlider && imageContrastSlider)
		lines << tr("Helderheid") + QString(" / ") + tr("Contrast") + QString(": %1 / %2").arg(
				imageBrightnessSlider->value()).arg(imageContrastSlider->value());
	extractSettingsSummary->setPlainText(lines.join("\n"));
}

void MainWindow::PrintExtractSettingsSummary()
{
	RefreshExtractSettingsSummary();
	if(!extractSettingsSummary)
		return;
	QPrinter printer(QPrinter::HighResolution);
	QPrintDialog dialog(&printer, this);
	dialog.setWindowTitle(tr("Afdrukken"));
	if(dialog.exec() != QDialog::Accepted)
		return;
	QTextDocument document;
	document.setPlainText(extractSettingsSummary->toPlainText());
	document.print(&printer);
}

void MainWindow::PositionExtractTabAuxSections()
{
	if(!ui || !ui->tab_3) return;
	const int margin = 10;
	const int gap = 10;
	const int tabWidth = std::max(
			280,
			std::max(ui->tab_3->width(), ui->tabWidget ? ui->tabWidget->width() - 8 : 0) -
					(2 * margin));
	int nextY = margin;
	if(ui->layoutWidget1)
	{
		QRect formRect = ui->layoutWidget1->geometry();
		formRect.setX(margin);
		formRect.setWidth(tabWidth);
		formRect.setHeight(std::max(formRect.height(), ui->layoutWidget1->sizeHint().height()));
		ui->layoutWidget1->setGeometry(formRect);
		nextY = formRect.bottom() + gap;
	}
	if(ui->horizontalLayoutWidget_3)
	{
		const int buttonHeight = 68;
		ui->horizontalLayoutWidget_3->setGeometry(margin, nextY, tabWidth, buttonHeight);
		nextY += buttonHeight + gap;
	}
	if(ui->extractOutputGroupBox)
	{
		QGroupBox *output = ui->extractOutputGroupBox;
		int hinted = output->minimumSizeHint().height();
		if(hinted < 180 || hinted > 480)
			hinted = std::max(226, output->sizeHint().height());
		output->setGeometry(margin, nextY, tabWidth, hinted);
		nextY = output->geometry().bottom() + gap + 1;
	}

	if(extractViewOptionsGroupBox)
	{
		const int viewHeight = std::min(
				260,
				std::max(188, extractViewOptionsGroupBox->sizeHint().height() + 6));
		extractViewOptionsGroupBox->setGeometry(
				margin,
				nextY,
				tabWidth,
				viewHeight);
		nextY += viewHeight + gap;
	}

	if(ui->gridLayoutWidget_3)
	{
		// Four sample rows plus Auto Load Settings. Do not pull this
		// block upward: that hid the lower rows under the tab edge.
		const int sampleHeight = std::min(
				220,
				std::max(168, ui->gridLayoutWidget_3->sizeHint().height() + 8));
		ui->gridLayoutWidget_3->setMinimumHeight(sampleHeight);
		ui->gridLayoutWidget_3->setGeometry(
				margin,
				nextY,
				tabWidth,
				sampleHeight);
		nextY += sampleHeight + margin;
	}

	if(extractSettingsGroupBox)
	{
		RefreshExtractSettingsSummary();
		int pageHeight = ui->tab_3->height();
		if(ui->tabWidget)
		{
			const int tabBarHeight = ui->tabWidget->tabBar() ?
					std::max(28, ui->tabWidget->tabBar()->height()) : 34;
			pageHeight = std::max(pageHeight, ui->tabWidget->height() - tabBarHeight - 8);
		}
		const int summaryHeight = std::max(168, pageHeight - nextY - margin);
		extractSettingsGroupBox->setGeometry(margin, nextY, tabWidth, summaryHeight);
		nextY += summaryHeight + margin;
	}

	if(ui->tabWidget)
	{
		const int tabBarHeight = ui->tabWidget->tabBar() ?
				std::max(28, ui->tabWidget->tabBar()->height()) : 34;
		const int neededTabHeight = tabBarHeight + nextY + 12;
		ui->tab_3->setMinimumHeight(nextY + 4);
		if(ui->tabWidget->height() < neededTabHeight)
		{
			QRect tabRect = ui->tabWidget->geometry();
			tabRect.setHeight(neededTabHeight);
			ui->tabWidget->setGeometry(tabRect);
		}
	}
}

namespace {

const int kImagePresetLeave = -10000;

struct FixedImagePreset
{
	const char *name;
	int lift;
	int gamma;
	int gain;
	int red;
	int green;
	int blue;
	int brightness;
	int contrast;
};

const FixedImagePreset kFixedImagePresets[] = {
	{ "Neutraal", 0, 100, 100, 100, 100, 100, 0, 100 },
	{ "Rode zweem minder", kImagePresetLeave, kImagePresetLeave, kImagePresetLeave, 82, 104, 110, kImagePresetLeave, kImagePresetLeave },
	{ "Gele zweem minder", kImagePresetLeave, kImagePresetLeave, kImagePresetLeave, 90, 96, 112, kImagePresetLeave, kImagePresetLeave },
	{ "Groene zweem minder", kImagePresetLeave, kImagePresetLeave, kImagePresetLeave, 108, 86, 104, kImagePresetLeave, kImagePresetLeave },
	{ "Blauwe zweem minder", kImagePresetLeave, kImagePresetLeave, kImagePresetLeave, 110, 104, 84, kImagePresetLeave, kImagePresetLeave },
	{ "Meer contrast", kImagePresetLeave, 92, 125, kImagePresetLeave, kImagePresetLeave, kImagePresetLeave, kImagePresetLeave, 125 },
	{ "Minder contrast", kImagePresetLeave, 108, 90, kImagePresetLeave, kImagePresetLeave, kImagePresetLeave, kImagePresetLeave, 85 },
	{ "Helderder", 8, kImagePresetLeave, 112, kImagePresetLeave, kImagePresetLeave, kImagePresetLeave, 12, kImagePresetLeave },
	{ "Donkerder", -8, kImagePresetLeave, 90, kImagePresetLeave, kImagePresetLeave, kImagePresetLeave, -12, kImagePresetLeave }
};

int FixedImagePresetCount()
{
	return int(sizeof(kFixedImagePresets) / sizeof(kFixedImagePresets[0]));
}

void PutFixedPresetValue(QVariantMap &values, const char *key, int value)
{
	if(value != kImagePresetLeave)
		values.insert(QString::fromLatin1(key), value);
}

QVariantMap FixedImagePresetValues(int index)
{
	QVariantMap values;
	if(index < 0 || index >= FixedImagePresetCount())
		return values;
	const FixedImagePreset &preset = kFixedImagePresets[index];
	PutFixedPresetValue(values, "lift", preset.lift);
	PutFixedPresetValue(values, "gamma", preset.gamma);
	PutFixedPresetValue(values, "gain", preset.gain);
	PutFixedPresetValue(values, "red", preset.red);
	PutFixedPresetValue(values, "green", preset.green);
	PutFixedPresetValue(values, "blue", preset.blue);
	PutFixedPresetValue(values, "brightness", preset.brightness);
	PutFixedPresetValue(values, "contrast", preset.contrast);
	if(index == 0)
	{
		values.insert("shadow-red", 100);
		values.insert("shadow-green", 100);
		values.insert("shadow-blue", 100);
	}
	return values;
}

} // namespace

MainWindow::ImageProcTargetValues MainWindow::FactoryImageProcTarget()
{
	return ImageProcTargetValues();
}

MainWindow::ImageProcTargetValues &MainWindow::ActiveImageProcTarget()
{
	return imageProcTargetMode == 0 ? imageProcOptical : imageProcPicture;
}

void MainWindow::CaptureImageProcTargetFromControls(ImageProcTargetValues &values) const
{
	if(!ui) return;
	values.lift = ui->liftSlider->value();
	values.gamma = ui->gammaSlider->value();
	values.gain = ui->gainSlider->value();
	values.threshold = ui->thresholdSlider->value();
	values.blur = ui->blurSlider->value();
	values.red = ui->redBalanceSlider->value();
	values.green = ui->greenBalanceSlider->value();
	values.blue = ui->blueBalanceSlider->value();
	values.negative = ui->negBox->isChecked();
	values.desaturate = ui->desatBox->isChecked();
	values.thresholdOn = ui->threshBox->isChecked();
	if(imageBrightnessSlider)
		values.brightness = imageBrightnessSlider->value();
	if(imageContrastSlider)
		values.contrast = imageContrastSlider->value();
}

void MainWindow::ApplyImageProcTargetToControls(const ImageProcTargetValues &values)
{
	if(!ui) return;
	auto setSlider = [](QSlider *slider, QLabel *label, int number)
	{
		if(!slider) return;
		QSignalBlocker blocker(slider);
		slider->setValue(number);
		if(label)
			label->setText(QString::number(number / 100.f, 'f', 2));
	};
	setSlider(ui->liftSlider, ui->liftLabel, values.lift);
	setSlider(ui->gammaSlider, ui->gammaLabel, values.gamma);
	setSlider(ui->gainSlider, ui->gainLabel, values.gain);
	setSlider(ui->thresholdSlider, ui->threshLabel, values.threshold);
	setSlider(ui->blurSlider, ui->blurLabel, values.blur);
	setSlider(ui->redBalanceSlider, ui->redBalanceLabel, values.red);
	setSlider(ui->greenBalanceSlider, ui->greenBalanceLabel, values.green);
	setSlider(ui->blueBalanceSlider, ui->blueBalanceLabel, values.blue);
	setSlider(imageBrightnessSlider, imageBrightnessValueLabel, values.brightness);
	setSlider(imageContrastSlider, imageContrastValueLabel, values.contrast);
	{
		QSignalBlocker blocker(ui->negBox);
		ui->negBox->setChecked(values.negative);
	}
	{
		QSignalBlocker blocker(ui->desatBox);
		ui->desatBox->setChecked(values.desaturate);
	}
	{
		QSignalBlocker blocker(ui->threshBox);
		ui->threshBox->setChecked(values.thresholdOn);
	}
}

void MainWindow::WriteImageProcTargetGroup(
		QSettings &settings,
		const QString &group,
		const ImageProcTargetValues &values)
{
	settings.beginGroup(group);
	settings.setValue("lift", values.lift);
	settings.setValue("gamma", values.gamma);
	settings.setValue("gain", values.gain);
	settings.setValue("threshold", values.threshold);
	settings.setValue("blur", values.blur);
	settings.setValue("red", values.red);
	settings.setValue("green", values.green);
	settings.setValue("blue", values.blue);
	settings.setValue("brightness", values.brightness);
	settings.setValue("contrast", values.contrast);
	settings.setValue("shadow-red", values.shadowRed);
	settings.setValue("shadow-green", values.shadowGreen);
	settings.setValue("shadow-blue", values.shadowBlue);
	settings.setValue("negative", values.negative);
	settings.setValue("desaturate", values.desaturate);
	settings.setValue("threshold-on", values.thresholdOn);
	settings.endGroup();
}

bool MainWindow::ReadImageProcTargetGroup(
		QSettings &settings,
		const QString &group,
		ImageProcTargetValues &values)
{
	settings.beginGroup(group);
	const bool present = settings.contains("lift");
	if(present)
	{
		values.lift = settings.value("lift", values.lift).toInt();
		values.gamma = settings.value("gamma", values.gamma).toInt();
		values.gain = settings.value("gain", values.gain).toInt();
		values.threshold = settings.value("threshold", values.threshold).toInt();
		values.blur = settings.value("blur", values.blur).toInt();
		values.red = settings.value("red", values.red).toInt();
		values.green = settings.value("green", values.green).toInt();
		values.blue = settings.value("blue", values.blue).toInt();
		values.brightness = settings.value("brightness", values.brightness).toInt();
		values.contrast = settings.value("contrast", values.contrast).toInt();
		values.shadowRed = settings.value("shadow-red", values.shadowRed).toInt();
		values.shadowGreen = settings.value("shadow-green", values.shadowGreen).toInt();
		values.shadowBlue = settings.value("shadow-blue", values.shadowBlue).toInt();
		values.negative = settings.value("negative", values.negative).toBool();
		values.desaturate = settings.value("desaturate", values.desaturate).toBool();
		values.thresholdOn = settings.value("threshold-on", values.thresholdOn).toBool();
	}
	settings.endGroup();
	return present;
}

void MainWindow::SaveImageProcTargets() const
{
	QSettings settings;
	settings.beginGroup("image-proc-target");
	settings.setValue("active", imageProcTargetMode);
	WriteImageProcTargetGroup(settings, "optical", imageProcOptical);
	WriteImageProcTargetGroup(settings, "picture", imageProcPicture);
	settings.endGroup();
}

void MainWindow::LoadImageProcTargets(bool captureCurrentIfMissing)
{
	if(imageProcTargetsLoaded)
	{
		ApplyImageProcTargetToControls(ActiveImageProcTarget());
		if(imageProcTargetCombo)
		{
			imageProcTargetSwitchLock = true;
			imageProcTargetCombo->setCurrentIndex(imageProcTargetMode);
			imageProcTargetSwitchLock = false;
		}
		return;
	}

	QSettings settings;
	settings.beginGroup("image-proc-target");
	const bool hasOptical = settings.contains("optical/lift");
	const bool hasPicture = settings.contains("picture/lift");
	const int active = ClampRangeInt(settings.value("active", 0).toInt(), 0, 1);
	if(!hasOptical && !hasPicture && !captureCurrentIfMissing)
	{
		settings.endGroup();
		return;
	}
	if(hasOptical)
		ReadImageProcTargetGroup(settings, "optical", imageProcOptical);
	else
		CaptureImageProcTargetFromControls(imageProcOptical);
	if(hasPicture)
		ReadImageProcTargetGroup(settings, "picture", imageProcPicture);
	else
		imageProcPicture = FactoryImageProcTarget();
	settings.endGroup();
	imageProcTargetMode = active;
	imageProcTargetsLoaded = true;
	imageProcTargetSwitchLock = true;
	ApplyImageProcTargetToControls(ActiveImageProcTarget());
	if(imageProcTargetCombo)
		imageProcTargetCombo->setCurrentIndex(imageProcTargetMode);
	imageProcTargetSwitchLock = false;
}

static double ColorPickSmoothStep(double edge0, double edge1, double x)
{
	if(edge1 <= edge0)
		return x < edge0 ? 0.0 : 1.0;
	const double t = std::max(0.0, std::min(1.0, (x - edge0) / (edge1 - edge0)));
	return t * t * (3.0 - 2.0 * t);
}

static bool ReadFramePixelRgb(const FrameTexture *frame, int x, int y,
		double &r, double &g, double &b)
{
	if(!frame || !frame->buf || frame->width <= 0 || frame->height <= 0)
		return false;
	if(x < 0 || y < 0 || x >= frame->width || y >= frame->height)
		return false;
	const int comps = std::max(1, frame->nComponents);
	if(frame->format == GL_UNSIGNED_BYTE)
	{
		const uint8_t *src = reinterpret_cast<const uint8_t *>(frame->buf);
		const int idx = (y * frame->width + x) * comps;
		if(comps >= 3)
		{
			r = src[idx] / 255.0;
			g = src[idx + 1] / 255.0;
			b = src[idx + 2] / 255.0;
		}
		else
		{
			r = g = b = src[idx] / 255.0;
		}
		return true;
	}
	if(frame->format == GL_UNSIGNED_SHORT)
	{
		const uint16_t *src = reinterpret_cast<const uint16_t *>(frame->buf);
		const int idx = (y * frame->width + x) * comps;
		auto norm = [&](uint16_t value) -> double
		{
			if(frame->isNonNativeEndianess)
				value = uint16_t((value >> 8) | (value << 8));
			return double(value) / 65535.0;
		};
		if(comps >= 3)
		{
			r = norm(src[idx]);
			g = norm(src[idx + 1]);
			b = norm(src[idx + 2]);
		}
		else
		{
			r = g = b = norm(src[idx]);
		}
		return true;
	}
	if(frame->format == GL_UNSIGNED_INT_10_10_10_2)
	{
		const uint32_t *src = reinterpret_cast<const uint32_t *>(frame->buf);
		uint32_t px = src[y * frame->width + x];
		if(frame->isNonNativeEndianess)
		{
			px = ((px & 0x000000FFu) << 24) | ((px & 0x0000FF00u) << 8) |
					((px & 0x00FF0000u) >> 8) | ((px & 0xFF000000u) >> 24);
		}
		r = double(px & 0x3FFu) / 1023.0;
		g = double((px >> 10) & 0x3FFu) / 1023.0;
		b = double((px >> 20) & 0x3FFu) / 1023.0;
		return true;
	}
	return false;
}

void MainWindow::SetColorPickMode(int mode)
{
	mode = ClampRangeInt(mode, 0, 2);
	if(frame_window)
	{
		frame_window->colorPickMode = mode;
		frame_window->setCursor(mode == 0 ? Qt::ArrowCursor : Qt::CrossCursor);
	}
	if(!imageColorPickStatusLabel)
		return;
	if(mode == 1)
	{
		imageColorPickStatusLabel->setText(
				tr("Klik in het voorbeeld op een lichte plek die wit of grijs hoort te zijn."));
	}
	else if(mode == 2)
	{
		imageColorPickStatusLabel->setText(
				tr("Klik in het voorbeeld op een donkere plek die grijs of zwart hoort te zijn."));
	}
	else
	{
		imageColorPickStatusLabel->setText(
				tr("Wit voor de lichte delen, schaduw voor het paars in het donker."));
	}
}

void MainWindow::ApplyColorPick(int mode, float xNorm, float yFromTop)
{
	auto setStatus = [this](const QString &text)
	{
		if(imageColorPickStatusLabel)
			imageColorPickStatusLabel->setText(text);
	};
	if(!ui || !frame_window || !currentFrameTexture)
	{
		setStatus(tr("Open eerst een frame."));
		return;
	}
	const FrameTexture *frame = currentFrameTexture;
	float regionLeft = imageProcTargetMode == 0 ?
			frame_window->bounds[0] : frame_window->pixbounds[0];
	float regionRight = imageProcTargetMode == 0 ?
			frame_window->bounds[1] : frame_window->pixbounds[1];
	if(regionRight < regionLeft)
		std::swap(regionLeft, regionRight);
	if((regionRight - regionLeft) > 0.002f &&
			(xNorm < regionLeft || xNorm > regionRight))
	{
		setStatus(imageProcTargetMode == 0 ?
				tr("Klik binnen het optische geluidsspoor.") :
				tr("Klik binnen de gele Picture Strip-lijnen."));
		return;
	}

	const double angle = double(frame_window->rot_angle) * 3.14159265358979323846 / 180.0;
	const double c = std::cos(angle);
	const double s = std::sin(angle);
	const double dx = double(xNorm) - 0.5;
	const double dy = double(yFromTop) - 0.5;
	const double sourceX = std::max(0.0, std::min(1.0,
			c * dx - s * dy + 0.5 + double(frame_window->horizontal_stabilize_shift)));
	const double sourceY = std::max(0.0, std::min(1.0,
			s * dx + c * dy + 0.5 + double(frame_window->vertical_stabilize_shift)));
	const int centerX = ClampRangeInt(
			int(std::lround(sourceX * (frame->width - 1))), 0, frame->width - 1);
	const int centerY = ClampRangeInt(
			int(std::lround(sourceY * (frame->height - 1))), 0, frame->height - 1);

	double sumR = 0.0;
	double sumG = 0.0;
	double sumB = 0.0;
	int samples = 0;
	for(int y = centerY - 2; y <= centerY + 2; ++y)
	{
		for(int x = centerX - 2; x <= centerX + 2; ++x)
		{
			double r = 0.0;
			double g = 0.0;
			double b = 0.0;
			if(!ReadFramePixelRgb(frame, x, y, r, g, b))
				continue;
			sumR += r;
			sumG += g;
			sumB += b;
			++samples;
		}
	}
	if(samples < 4)
	{
		setStatus(tr("Die plek kan niet worden gelezen."));
		return;
	}
	double r = sumR / samples;
	double g = sumG / samples;
	double b = sumB / samples;

	const bool negative = ui->negBox->isChecked();
	const double lift = ui->liftSlider->value() / 100.0;
	const double gamma = std::max(0.05, ui->gammaSlider->value() / 100.0);
	const double gain = ui->gainSlider->value() / 100.0;
	auto graded = [&](double channel) -> double
	{
		double value = negative ? 1.0 - channel : channel;
		value = std::max(0.0, std::min(1.0, value + lift));
		value = std::pow(value, gamma);
		value *= std::max(0.0, gain);
		return value;
	};
	double pr = std::max(1e-4, graded(r));
	double pg = std::max(1e-4, graded(g));
	double pb = std::max(1e-4, graded(b));
	const double luma = 0.2126 * pr + 0.7152 * pg + 0.0722 * pb;

	auto toSlider = [](double factor) -> int
	{
		return ClampRangeInt(int(std::lround(factor * 100.0)), 25, 400);
	};
	auto limited = [](double factor) -> bool
	{
		return factor < 0.25 || factor > 4.0;
	};

	QString status;
	bool hitLimit = false;
	if(mode == 2)
	{
		pr *= ui->redBalanceSlider->value() / 100.0;
		pg *= ui->greenBalanceSlider->value() / 100.0;
		pb *= ui->blueBalanceSlider->value() / 100.0;
		const double shownLuma = 0.2126 * pr + 0.7152 * pg + 0.0722 * pb;
		const double shadowWeight = 1.0 - ColorPickSmoothStep(0.05, 0.50, shownLuma);
		if(shadowWeight < 0.35)
		{
			setStatus(tr("Die plek is te licht. Kies een donkere plek voor de schaduw."));
			return;
		}
		const double peak = std::max(pr, std::max(pg, pb));
		auto shadowFactor = [&](double shown) -> double
		{
			shown = std::max(1e-4, shown);
			return (peak / shown - (1.0 - shadowWeight)) / shadowWeight;
		};
		const double wantR = shadowFactor(pr);
		const double wantG = shadowFactor(pg);
		const double wantB = shadowFactor(pb);
		hitLimit = limited(wantR) || limited(wantG) || limited(wantB);
		ImageProcTargetValues &active = ActiveImageProcTarget();
		active.shadowRed = toSlider(wantR);
		active.shadowGreen = toSlider(wantG);
		active.shadowBlue = toSlider(wantB);
		status = tr("Schaduw: R %1  G %2  B %3.")
				.arg(active.shadowRed / 100.0, 0, 'f', 2)
				.arg(active.shadowGreen / 100.0, 0, 'f', 2)
				.arg(active.shadowBlue / 100.0, 0, 'f', 2);
	}
	else
	{
		if(luma < 0.20)
		{
			setStatus(tr("Die plek is te donker. Kies een lichte plek voor de witbalans."));
			return;
		}
		const double peak = std::max(pr, std::max(pg, pb));
		const double wantR = peak / pr;
		const double wantG = peak / pg;
		const double wantB = peak / pb;
		hitLimit = limited(wantR) || limited(wantG) || limited(wantB);
		const int red = toSlider(wantR);
		const int green = toSlider(wantG);
		const int blue = toSlider(wantB);
		{
			QSignalBlocker lockRed(ui->redBalanceSlider);
			QSignalBlocker lockGreen(ui->greenBalanceSlider);
			QSignalBlocker lockBlue(ui->blueBalanceSlider);
			ui->redBalanceSlider->setValue(red);
			ui->greenBalanceSlider->setValue(green);
			ui->blueBalanceSlider->setValue(blue);
		}
		ui->redBalanceLabel->setText(QString::number(red / 100.f, 'f', 2));
		ui->greenBalanceLabel->setText(QString::number(green / 100.f, 'f', 2));
		ui->blueBalanceLabel->setText(QString::number(blue / 100.f, 'f', 2));
		status = tr("Witbalans: R %1  G %2  B %3.")
				.arg(red / 100.0, 0, 'f', 2)
				.arg(green / 100.0, 0, 'f', 2)
				.arg(blue / 100.0, 0, 'f', 2);
		const ImageProcTargetValues &active = ActiveImageProcTarget();
		if(std::abs(active.shadowRed - 100) > 3 ||
				std::abs(active.shadowGreen - 100) > 3 ||
				std::abs(active.shadowBlue - 100) > 3)
		{
			status += tr(" Wijs de schaduw opnieuw aan.");
		}
	}
	if(hitLimit)
		status += tr(" De zweem is zo sterk dat een slider op de grens staat.");
	{
		QSignalBlocker lockWhite(imageWhitePickButton.data());
		QSignalBlocker lockShadow(imageShadowPickButton.data());
		if(imageWhitePickButton)
			imageWhitePickButton->setChecked(false);
		if(imageShadowPickButton)
			imageShadowPickButton->setChecked(false);
	}
	if(frame_window)
	{
		frame_window->colorPickMode = 0;
		frame_window->setCursor(Qt::ArrowCursor);
	}
	GPU_Params_Update(1);
	SaveImageProcTargets();
	setStatus(status);
}

void MainWindow::SetupImageProcExtras()
{
	if(!ui || !ui->tab_2 || imageBrightnessSlider)
		return;

	QWidget *sliderParent = ui->gridLayoutWidget_2 ? ui->gridLayoutWidget_2 : ui->tab_2;
	auto alignValue = [](QLabel *label)
	{
		label->setAlignment(Qt::AlignRight | Qt::AlignTrailing | Qt::AlignVCenter);
		label->setMinimumWidth(42);
	};
	QLabel *brightnessCaption = new QLabel(tr("Helderheid"), sliderParent);
	brightnessCaption->setAlignment(Qt::AlignRight | Qt::AlignTrailing | Qt::AlignVCenter);
	imageBrightnessSlider = new QSlider(Qt::Horizontal, sliderParent);
	imageBrightnessSlider->setRange(-100, 100);
	imageBrightnessSlider->setValue(0);
	imageBrightnessSlider->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
	imageBrightnessSlider->setToolTip(
			tr("Verschuift het beeld lichter of donkerder. 0 is neutraal."));
	imageBrightnessValueLabel = new QLabel(tr("0.00"), sliderParent);
	alignValue(imageBrightnessValueLabel);
	QLabel *contrastCaption = new QLabel(tr("Contrast"), sliderParent);
	contrastCaption->setAlignment(Qt::AlignRight | Qt::AlignTrailing | Qt::AlignVCenter);
	imageContrastSlider = new QSlider(Qt::Horizontal, sliderParent);
	imageContrastSlider->setRange(25, 200);
	imageContrastSlider->setValue(100);
	imageContrastSlider->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
	imageContrastSlider->setToolTip(
			tr("1.00 is neutraal. Lager maakt het vlakker, hoger maakt het harder."));
	imageContrastValueLabel = new QLabel(tr("1.00"), sliderParent);
	alignValue(imageContrastValueLabel);
	if(ui->gridLayout)
	{
		if(ui->colorBalanceTipLabel)
			ui->gridLayout->removeWidget(ui->colorBalanceTipLabel);
		ui->gridLayout->addWidget(brightnessCaption, 9, 1);
		ui->gridLayout->addWidget(imageBrightnessValueLabel, 9, 2);
		ui->gridLayout->addWidget(imageBrightnessSlider, 9, 3);
		ui->gridLayout->addWidget(contrastCaption, 10, 1);
		ui->gridLayout->addWidget(imageContrastValueLabel, 10, 2);
		ui->gridLayout->addWidget(imageContrastSlider, 10, 3);
		if(ui->colorBalanceTipLabel)
			ui->gridLayout->addWidget(ui->colorBalanceTipLabel, 11, 0, 1, 5);
		QLabel *targetLabel = new QLabel(tr("Regeling voor"), sliderParent);
		targetLabel->setAlignment(Qt::AlignRight | Qt::AlignTrailing | Qt::AlignVCenter);
		imageProcTargetCombo = new QComboBox(sliderParent);
		imageProcTargetCombo->addItem(tr("Optisch geluid"));
		imageProcTargetCombo->addItem(tr("Beeld"));
		imageProcTargetCombo->setToolTip(
				tr("Optisch geluid regelt alleen het geluidsspoor. Beeld regelt het afgebakende picture-strip gebied. De huidige sliders worden bewaard voordat de andere stand wordt geladen."));
		ui->gridLayout->addWidget(targetLabel, 0, 1);
		ui->gridLayout->addWidget(imageProcTargetCombo, 0, 2, 1, 2);
		connect(imageProcTargetCombo.data(),
				static_cast<void (QComboBox::*)(int)>(&QComboBox::currentIndexChanged),
				this,
				[this](int index)
		{
			if(imageProcTargetSwitchLock || index == imageProcTargetMode)
				return;
			CaptureImageProcTargetFromControls(ActiveImageProcTarget());
			imageProcTargetMode = ClampRangeInt(index, 0, 1);
			imageProcTargetSwitchLock = true;
			ApplyImageProcTargetToControls(ActiveImageProcTarget());
			imageProcTargetSwitchLock = false;
			SaveImageProcTargets();
			GPU_Params_Update(1);
		});
		ui->redBalanceSlider->setRange(25, 400);
		ui->greenBalanceSlider->setRange(25, 400);
		ui->blueBalanceSlider->setRange(25, 400);
		if(ui->colorBalanceTipLabel)
		{
			ui->colorBalanceTipLabel->setText(
					tr("Paars in de donkere delen haal je weg met Schaduw aanwijzen. Cyaan of groen in de lichte delen met Wit aanwijzen. Klik op een plek die grijs hoort te zijn, niet op gekleurde letters."));
		}
		imageColorPickRow = new QWidget(sliderParent);
		QHBoxLayout *pickLayout = new QHBoxLayout(imageColorPickRow);
		pickLayout->setContentsMargins(0, 0, 0, 0);
		pickLayout->setSpacing(6);
		QLabel *pickCaption = new QLabel(tr("Witbalans"), imageColorPickRow);
		pickCaption->setAlignment(Qt::AlignRight | Qt::AlignTrailing | Qt::AlignVCenter);
		imageWhitePickButton = new QPushButton(tr("Wit aanwijzen"), imageColorPickRow);
		imageShadowPickButton = new QPushButton(tr("Schaduw aanwijzen"), imageColorPickRow);
		imageWhitePickButton->setCheckable(true);
		imageShadowPickButton->setCheckable(true);
		imageWhitePickButton->setToolTip(
				tr("Klik daarna in het voorbeeld op een lichte plek die wit of grijs hoort te zijn. De kleurbalans maakt die plek neutraal."));
		imageShadowPickButton->setToolTip(
				tr("Klik daarna op een donkere plek die grijs of zwart hoort te zijn. Dat haalt paars uit de schaduwen en laat de lichte delen met rust."));
		pickLayout->addWidget(pickCaption);
		pickLayout->addWidget(imageWhitePickButton);
		pickLayout->addWidget(imageShadowPickButton);
		pickLayout->addStretch(1);
		ui->gridLayout->addWidget(imageColorPickRow, 12, 0, 1, 5);
		imageColorPickStatusLabel = new QLabel(
				tr("Wit voor de lichte delen, schaduw voor het paars in het donker."),
				sliderParent);
		imageColorPickStatusLabel->setWordWrap(true);
		ui->gridLayout->addWidget(imageColorPickStatusLabel, 13, 0, 1, 5);
		connect(imageWhitePickButton.data(), &QPushButton::toggled, this, [this](bool checked)
		{
			if(checked && imageShadowPickButton)
				imageShadowPickButton->setChecked(false);
			SetColorPickMode(checked ? 1 : (imageShadowPickButton && imageShadowPickButton->isChecked() ? 2 : 0));
		});
		connect(imageShadowPickButton.data(), &QPushButton::toggled, this, [this](bool checked)
		{
			if(checked && imageWhitePickButton)
				imageWhitePickButton->setChecked(false);
			SetColorPickMode(checked ? 2 : (imageWhitePickButton && imageWhitePickButton->isChecked() ? 1 : 0));
		});
	}
	LoadImageProcTargets(false);
	connect(imageBrightnessSlider.data(), &QSlider::valueChanged, this, [this](int value)
	{
		if(imageBrightnessValueLabel)
			imageBrightnessValueLabel->setText(QString::number(value / 100.f, 'f', 2));
		GPU_Params_Update(1);
	});
	connect(imageContrastSlider.data(), &QSlider::valueChanged, this, [this](int value)
	{
		if(imageContrastValueLabel)
			imageContrastValueLabel->setText(QString::number(value / 100.f, 'f', 2));
		GPU_Params_Update(1);
	});

	imagePresetGroupBox = new QGroupBox(tr("Image Proc presets"), ui->tab_2);
	QVBoxLayout *presetLayout = new QVBoxLayout(imagePresetGroupBox);
	presetLayout->setContentsMargins(10, 16, 10, 10);
	presetLayout->setSpacing(8);
	imagePresetComboBox = new QComboBox(imagePresetGroupBox);
	imagePresetComboBox->setToolTip(
			tr("Kies een vaste correctie of een opgeslagen eigen preset."));
	QWidget *presetButtons = new QWidget(imagePresetGroupBox);
	QHBoxLayout *presetButtonLayout = new QHBoxLayout(presetButtons);
	presetButtonLayout->setContentsMargins(0, 0, 0, 0);
	QPushButton *savePresetButton = new QPushButton(tr("Opslaan"), presetButtons);
	QPushButton *deletePresetButton = new QPushButton(tr("Verwijderen"), presetButtons);
	savePresetButton->setToolTip(
			tr("Sla de huidige Image Proc-waarden op onder een eigen naam."));
	deletePresetButton->setToolTip(
			tr("Verwijder de gekozen persoonlijke preset. Vaste presets blijven staan."));
	presetButtonLayout->addWidget(savePresetButton);
	presetButtonLayout->addWidget(deletePresetButton);
	presetButtonLayout->addStretch(1);
	QLabel *presetHelp = new QLabel(
			tr("Vaste presets zetten de meest voorkomende kleurzwemen, helderheid en contrast. Opslaan bewaart lift, gamma, gain, kleurbalans, helderheid en contrast."),
			imagePresetGroupBox);
	presetHelp->setWordWrap(true);
	presetLayout->addWidget(imagePresetComboBox);
	presetLayout->addWidget(presetButtons);
	presetLayout->addWidget(presetHelp);
	RefreshImagePresetCombo();
	connect(imagePresetComboBox.data(),
			static_cast<void (QComboBox::*)(int)>(&QComboBox::activated),
			this,
			[this](int index)
	{
		if(imagePresetRefreshLock || !imagePresetComboBox)
			return;
		ApplyNamedImagePreset(imagePresetComboBox->itemData(index).toString());
	});
	connect(savePresetButton, &QPushButton::clicked, this, [this]()
	{
		SavePersonalImagePreset();
	});
	connect(deletePresetButton, &QPushButton::clicked, this, [this]()
	{
		DeletePersonalImagePreset();
	});

	if(ui->autoOptimizeGroupBox)
	{
		ui->autoOptimizeGroupBox->setParent(ui->tab_2);
		ui->autoOptimizeColorCheckBox->setText(tr("Auto kleur"));
		if(ui->autoOptimizeProfileComboBox)
			ui->autoOptimizeProfileComboBox->setMinimumWidth(140);
		if(ui->autoOptimizeGridLayout)
		{
			ui->autoOptimizeGridLayout->setHorizontalSpacing(12);
			ui->autoOptimizeGridLayout->setVerticalSpacing(8);
			ui->autoOptimizeGridLayout->setContentsMargins(10, 16, 10, 10);
		}
		ui->autoOptimizeColorCheckBox->setToolTip(
				tr("Corrigeert de kleurbalans van het frame en de saturatie van de video-export."));
		autoOptimizeContrastCheckBox = new QCheckBox(
				tr("Auto contrast"), ui->autoOptimizeGroupBox);
		autoOptimizeContrastCheckBox->setChecked(autoOptimizeContrastEnabled);
		autoOptimizeContrastCheckBox->setToolTip(
				tr("Past lift, gamma en gain aan, en helderheid/contrast van de video-export."));
		if(ui->autoOptimizeProfileLayout)
			ui->autoOptimizeProfileLayout->addWidget(autoOptimizeContrastCheckBox);

		auto makeLevelRow = [](QWidget *parent, const QString &caption, int value) -> QPair<QWidget*, QSlider*>
		{
			QWidget *row = new QWidget(parent);
			QHBoxLayout *rowLayout = new QHBoxLayout(row);
			rowLayout->setContentsMargins(0, 0, 0, 0);
			QLabel *captionLabel = new QLabel(caption, row);
			captionLabel->setMinimumWidth(110);
			QSlider *slider = new QSlider(Qt::Horizontal, row);
			slider->setRange(0, 100);
			slider->setValue(value);
			QLabel *valueLabel = new QLabel(row);
			valueLabel->setMinimumWidth(42);
			valueLabel->setText(QString::number(slider->value()) + "%");
			rowLayout->addWidget(captionLabel);
			rowLayout->addWidget(slider, 1);
			rowLayout->addWidget(valueLabel);
			QObject::connect(slider, &QSlider::valueChanged, valueLabel, [valueLabel](int newValue)
			{
				valueLabel->setText(QString::number(newValue) + "%");
			});
			return qMakePair(row, slider);
		};
		if(ui->autoOptimizeGridLayout)
		{
			const QPair<QWidget*, QSlider*> contrastRow = makeLevelRow(
					ui->autoOptimizeGroupBox,
					tr("Contrastniveau"),
					ClampRangeInt(autoContrastLevel, 0, 100));
			const QPair<QWidget*, QSlider*> colorRow = makeLevelRow(
					ui->autoOptimizeGroupBox,
					tr("Kleurniveau"),
					ClampRangeInt(autoColorLevel, 0, 100));
			autoContrastLevelSlider = contrastRow.second;
			autoColorLevelSlider = colorRow.second;
			ui->autoOptimizeGridLayout->addWidget(contrastRow.first, 5, 0, 1, 2);
			ui->autoOptimizeGridLayout->addWidget(colorRow.first, 6, 0, 1, 2);
		}
		ui->autoOptimizeHelpLabel->setText(
				tr("Kleur en contrast schakel je apart. Het niveau (0-100%) bepaalt hoe sterk het gekozen profiel ingrijpt. 100% is de volle sterkte van Conservatief, Standaard of Sterk."));
		if(autoOptimizeContrastCheckBox)
		{
			connect(autoOptimizeContrastCheckBox.data(), &QCheckBox::toggled, this, [this](bool checked)
			{
				autoOptimizeContrastEnabled = checked;
				SaveVideoExportSettings();
				if(autoOptimizeFramesEnabled)
					ApplyAutoOptimizationToFrameControls(true);
				else
					UpdateAutoOptimizationControls();
			});
		}
		if(autoContrastLevelSlider)
		{
			connect(autoContrastLevelSlider.data(), &QSlider::valueChanged, this, [this](int value)
			{
				autoContrastLevel = ClampRangeInt(value, 0, 100);
				SaveVideoExportSettings();
				if(autoOptimizeFramesEnabled)
					ApplyAutoOptimizationToFrameControls(true);
				else
					UpdateAutoOptimizationControls();
			});
		}
		if(autoColorLevelSlider)
		{
			connect(autoColorLevelSlider.data(), &QSlider::valueChanged, this, [this](int value)
			{
				autoColorLevel = ClampRangeInt(value, 0, 100);
				SaveVideoExportSettings();
				if(autoOptimizeFramesEnabled)
					ApplyAutoOptimizationToFrameControls(true);
				else
					UpdateAutoOptimizationControls();
			});
		}
	}
	UpdateAutoOptimizationControls();
	InstallImageBalancePanel();
	FitImageProcActionButtons();
}

void MainWindow::InstallImageBalancePanel()
{
	if(!ui || !ui->tab_2 || imageBalanceGroupBox)
		return;

	imageBalanceGroupBox = new QGroupBox(tr("Witbalans && Rotatie"), ui->tab_2);
	imageBalanceGroupBox->setObjectName("imageBalanceGroupBox");
	QVBoxLayout *panelLayout = new QVBoxLayout(imageBalanceGroupBox);
	panelLayout->setContentsMargins(10, 16, 10, 10);
	panelLayout->setSpacing(6);

	if(ui->gridLayout && imageColorPickRow)
		ui->gridLayout->removeWidget(imageColorPickRow);
	if(ui->gridLayout && imageColorPickStatusLabel)
		ui->gridLayout->removeWidget(imageColorPickStatusLabel);
	if(imageColorPickRow)
		panelLayout->addWidget(imageColorPickRow);
	if(imageColorPickStatusLabel)
		panelLayout->addWidget(imageColorPickStatusLabel);

	if(ui->horizontalLayoutWidget)
	{
		ui->horizontalLayoutWidget->setParent(imageBalanceGroupBox);
		ui->horizontalLayoutWidget->setMinimumHeight(28);
		ui->horizontalLayoutWidget->setMaximumHeight(QWIDGETSIZE_MAX);
		panelLayout->addWidget(ui->horizontalLayoutWidget);
	}

	QHBoxLayout *scanRow = new QHBoxLayout();
	scanRow->setContentsMargins(0, 0, 0, 0);
	scanRow->setSpacing(6);
	if(ui->label_5)
		scanRow->addWidget(ui->label_5);
	if(ui->frame_numberSpinBox)
		scanRow->addWidget(ui->frame_numberSpinBox);
	if(ui->frameNumberTimeCodeLabel)
		scanRow->addWidget(ui->frameNumberTimeCodeLabel);
	scanRow->addStretch(1);
	panelLayout->addLayout(scanRow);

	QHBoxLayout *rotateRow = new QHBoxLayout();
	rotateRow->setContentsMargins(0, 0, 0, 0);
	rotateRow->setSpacing(6);
	if(ui->rotateCheckbox)
		rotateRow->addWidget(ui->rotateCheckbox);
	if(ui->degreeSpinBox)
		rotateRow->addWidget(ui->degreeSpinBox);
	rotateRow->addStretch(1);
	panelLayout->addLayout(rotateRow);

	if(ui->playSlider)
	{
		ui->playSlider->setMinimumWidth(180);
		ui->playSlider->setMaximumWidth(QWIDGETSIZE_MAX);
		ui->playSlider->setFixedHeight(22);
		panelLayout->addWidget(ui->playSlider);
	}

	QHBoxLayout *markRow = new QHBoxLayout();
	markRow->setContentsMargins(0, 0, 0, 0);
	markRow->setSpacing(6);
	if(ui->markinButton)
		markRow->addWidget(ui->markinButton);
	if(ui->markoutButton)
		markRow->addWidget(ui->markoutButton);
	markRow->addStretch(1);
	panelLayout->addLayout(markRow);

	if(ui->horizontalLayoutWidget_2)
		ui->horizontalLayoutWidget_2->hide();
	SetImageBalanceControlsEnabled(ui->tabWidget && ui->tabWidget->isEnabled());
}

void MainWindow::SetImageBalanceControlsEnabled(bool enabled)
{
	if(!ui)
		return;
	if(ui->label_5)
		ui->label_5->setEnabled(enabled);
	if(ui->frame_numberSpinBox)
		ui->frame_numberSpinBox->setEnabled(enabled);
	if(ui->frameNumberTimeCodeLabel)
		ui->frameNumberTimeCodeLabel->setEnabled(enabled);
	if(ui->playSlider)
		ui->playSlider->setEnabled(enabled);
	if(ui->markinButton)
		ui->markinButton->setEnabled(enabled);
	if(ui->markoutButton)
		ui->markoutButton->setEnabled(enabled);
	if(ui->rotateCheckbox)
		ui->rotateCheckbox->setEnabled(enabled);
	if(ui->degreeSpinBox)
		ui->degreeSpinBox->setEnabled(enabled);
}

void MainWindow::FitImageProcActionButtons()
{
	auto fitButton = [](QPushButton *button, const char *style)
	{
		if(!button)
			return;
		const int textWidth = button->fontMetrics().horizontalAdvance(button->text()) + 28;
		button->setMinimumWidth(textWidth);
		button->setMaximumWidth(textWidth);
		button->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
		button->setStyleSheet(QString::fromUtf8(style));
	};
	if(ui && ui->autoOptimizeAnalyzeButton)
	{
		fitButton(
				ui->autoOptimizeAnalyzeButton,
				"QPushButton { background-color: #2e7d32; color: #ffffff; border: 1px solid #1b5e20; padding: 4px 10px; }"
				"QPushButton:disabled { background-color: #6d8f70; color: #eeeeee; }");
	}
	if(ui && ui->tab_2)
	{
		QPushButton *factoryResetButton = ui->tab_2->findChild<QPushButton *>(
				"imageFactoryResetButton", Qt::FindDirectChildrenOnly);
		fitButton(
				factoryResetButton,
				"QPushButton { background-color: #b71c1c; color: #ffffff; border: 1px solid #7f0000; padding: 4px 10px; }"
				"QPushButton:disabled { background-color: #8d6e6e; color: #eeeeee; }");
	}
}

void MainWindow::RefreshImagePresetCombo()
{
	if(!imagePresetComboBox)
		return;
	imagePresetRefreshLock = true;
	const QString selected = imagePresetComboBox->currentData().toString();
	imagePresetComboBox->blockSignals(true);
	imagePresetComboBox->clear();
	imagePresetComboBox->addItem(tr("Kies een preset…"), QString());
	for(int i = 0; i < FixedImagePresetCount(); ++i)
	{
		imagePresetComboBox->addItem(
				tr(kFixedImagePresets[i].name),
				QString("fixed:%1").arg(i));
	}
	QSettings settings;
	settings.beginGroup("image-proc-presets");
	QStringList names = settings.childKeys();
	settings.endGroup();
	names.sort(Qt::CaseInsensitive);
	if(!names.isEmpty())
		imagePresetComboBox->insertSeparator(imagePresetComboBox->count());
	for(const QString &name : names)
		imagePresetComboBox->addItem(name, QString("user:%1").arg(name));
	const int restoreIndex = imagePresetComboBox->findData(selected);
	imagePresetComboBox->setCurrentIndex(restoreIndex >= 0 ? restoreIndex : 0);
	imagePresetComboBox->blockSignals(false);
	imagePresetRefreshLock = false;
}

void MainWindow::ApplyNamedImagePreset(const QString &presetKey)
{
	if(presetKey.isEmpty())
		return;
	QVariantMap values;
	if(presetKey.startsWith("fixed:"))
	{
		bool ok = false;
		const int index = presetKey.mid(QString("fixed:").size()).toInt(&ok);
		if(!ok)
			return;
		values = FixedImagePresetValues(index);
	}
	else if(presetKey.startsWith("user:"))
	{
		const QString name = presetKey.mid(QString("user:").size());
		QSettings settings;
		settings.beginGroup("image-proc-presets");
		values = settings.value(name).toMap();
		settings.endGroup();
	}
	if(values.isEmpty())
		return;

	auto assignSlider = [](QSlider *slider, const QVariantMap &source, const char *key)
	{
		const QString name = QString::fromLatin1(key);
		if(!slider || !source.contains(name))
			return;
		slider->setValue(source.value(name).toInt());
	};
	assignSlider(ui->liftSlider, values, "lift");
	assignSlider(ui->gammaSlider, values, "gamma");
	assignSlider(ui->gainSlider, values, "gain");
	assignSlider(ui->redBalanceSlider, values, "red");
	assignSlider(ui->greenBalanceSlider, values, "green");
	assignSlider(ui->blueBalanceSlider, values, "blue");
	assignSlider(ui->blurSlider, values, "blur");
	assignSlider(ui->thresholdSlider, values, "threshold");
	assignSlider(imageBrightnessSlider, values, "brightness");
	assignSlider(imageContrastSlider, values, "contrast");
	if(values.contains("negative"))
		ui->negBox->setChecked(values.value("negative").toBool());
	if(values.contains("desaturate"))
		ui->desatBox->setChecked(values.value("desaturate").toBool());
	if(values.contains("threshold-on"))
		ui->threshBox->setChecked(values.value("threshold-on").toBool());
	if(values.contains("shadow-red") || values.contains("shadow-green") || values.contains("shadow-blue"))
	{
		ImageProcTargetValues &active = ActiveImageProcTarget();
		if(values.contains("shadow-red"))
			active.shadowRed = values.value("shadow-red").toInt();
		if(values.contains("shadow-green"))
			active.shadowGreen = values.value("shadow-green").toInt();
		if(values.contains("shadow-blue"))
			active.shadowBlue = values.value("shadow-blue").toInt();
	}
	GPU_Params_Update(1);
}

void MainWindow::SavePersonalImagePreset()
{
	bool accepted = false;
	const QString name = QInputDialog::getText(
			this,
			tr("Preset opslaan"),
			tr("Naam van deze Image Proc-preset"),
			QLineEdit::Normal,
			QString(),
			&accepted).trimmed();
	if(!accepted || name.isEmpty())
		return;
	if(name.size() > 60)
	{
		QMessageBox::information(
				this,
				tr("Preset opslaan"),
				tr("Gebruik een naam van hoogstens 60 tekens."));
		return;
	}
	QSettings settings;
	settings.beginGroup("image-proc-presets");
	if(settings.contains(name))
	{
		const QMessageBox::StandardButton answer = QMessageBox::question(
				this,
				tr("Preset opslaan"),
				tr("\"%1\" bestaat al. Overschrijven?").arg(name));
		if(answer != QMessageBox::Yes)
		{
			settings.endGroup();
			return;
		}
	}
	QVariantMap values;
	values.insert("lift", ui->liftSlider->value());
	values.insert("gamma", ui->gammaSlider->value());
	values.insert("gain", ui->gainSlider->value());
	values.insert("red", ui->redBalanceSlider->value());
	values.insert("green", ui->greenBalanceSlider->value());
	values.insert("blue", ui->blueBalanceSlider->value());
	values.insert("blur", ui->blurSlider->value());
	values.insert("threshold", ui->thresholdSlider->value());
	values.insert("negative", ui->negBox->isChecked());
	values.insert("desaturate", ui->desatBox->isChecked());
	values.insert("threshold-on", ui->threshBox->isChecked());
	if(imageBrightnessSlider)
		values.insert("brightness", imageBrightnessSlider->value());
	if(imageContrastSlider)
		values.insert("contrast", imageContrastSlider->value());
	CaptureImageProcTargetFromControls(ActiveImageProcTarget());
	values.insert("shadow-red", ActiveImageProcTarget().shadowRed);
	values.insert("shadow-green", ActiveImageProcTarget().shadowGreen);
	values.insert("shadow-blue", ActiveImageProcTarget().shadowBlue);
	settings.setValue(name, values);
	settings.endGroup();
	settings.sync();
	RefreshImagePresetCombo();
	if(imagePresetComboBox)
	{
		const int index = imagePresetComboBox->findData(QString("user:%1").arg(name));
		if(index >= 0)
		{
			imagePresetRefreshLock = true;
			imagePresetComboBox->setCurrentIndex(index);
			imagePresetRefreshLock = false;
		}
	}
	if(ui->statusBar)
		ui->statusBar->showMessage(tr("Preset \"%1\" opgeslagen.").arg(name), 3500);
}

void MainWindow::DeletePersonalImagePreset()
{
	if(!imagePresetComboBox)
		return;
	const QString key = imagePresetComboBox->currentData().toString();
	if(!key.startsWith("user:"))
	{
		QMessageBox::information(
				this,
				tr("Preset verwijderen"),
				tr("Kies eerst een persoonlijke preset. Vaste presets blijven beschikbaar."));
		return;
	}
	const QString name = key.mid(QString("user:").size());
	const QMessageBox::StandardButton answer = QMessageBox::question(
			this,
			tr("Preset verwijderen"),
			tr("\"%1\" verwijderen?").arg(name));
	if(answer != QMessageBox::Yes)
		return;
	QSettings settings;
	settings.beginGroup("image-proc-presets");
	settings.remove(name);
	settings.endGroup();
	settings.sync();
	RefreshImagePresetCombo();
	if(ui->statusBar)
		ui->statusBar->showMessage(tr("Preset \"%1\" verwijderd.").arg(name), 3500);
}

void MainWindow::PositionTransportBarBelowTabs()
{
	if(!ui || !ui->horizontalLayoutWidget_2 || !ui->tab_2) return;

	QWidget *bar = ui->horizontalLayoutWidget_2;
	if(bar->parentWidget() != ui->tab_2)
		bar->setParent(ui->tab_2);

	int barHeight = 114;
	if(uiScaleBaseGeometry.contains(bar) &&
			uiScaleBaseGeometry.value(bar).height() >= 90)
		barHeight = uiScaleBaseGeometry.value(bar).height();
	else if(bar->height() >= 90)
		barHeight = bar->height();
	if(AppFont::percent() > 100)
		barHeight = std::max(barHeight, qRound(barHeight * (AppFont::percent() / 100.0)));

	const int margin = 10;
	const int gap = 8;
	const int tabWidth = std::max(
			280,
			std::max(ui->tab_2->width(), ui->tabWidget ? ui->tabWidget->width() - 8 : 0) -
					(2 * margin));

	if(ui->gridLayoutWidget_2 && ui->gridLayout)
	{
		ui->gridLayout->activate();
		int gridHeight = std::max(
				ui->gridLayout->sizeHint().height(),
				ui->gridLayoutWidget_2->minimumSizeHint().height());
		if(imageBrightnessSlider)
			gridHeight = std::max(gridHeight, 420);
		if(ui->colorBalanceTipLabel)
			gridHeight = std::max(gridHeight, ui->colorBalanceTipLabel->geometry().bottom() + 8);
		if(gridHeight > 0)
		{
			QRect gridRect = ui->gridLayoutWidget_2->geometry();
			gridRect.setX(margin);
			gridRect.setWidth(tabWidth);
			gridRect.setHeight(gridHeight);
			ui->gridLayoutWidget_2->setMinimumHeight(gridHeight);
			ui->gridLayoutWidget_2->setGeometry(gridRect);
		}
	}
	QPushButton *imageFactoryResetButton = nullptr;
	const QList<QPushButton*> imageButtons = ui->tab_2->findChildren<QPushButton*>(
			QString(), Qt::FindDirectChildrenOnly);
	for(QPushButton *button : imageButtons)
	{
		if(!button || button == ui->imageDefaultsButton || button == ui->imageResetButton)
			continue;
		if(button->text().contains("Factory", Qt::CaseInsensitive))
			imageFactoryResetButton = button;
	}

	int contentBottom = 0;
	const QList<QWidget*> siblings = ui->tab_2->findChildren<QWidget*>(
			QString(), Qt::FindDirectChildrenOnly);
	for(QWidget *sibling : siblings)
	{
		if(!sibling || sibling == bar || sibling->isHidden()) continue;
		if(sibling == imageToneGroupBox || sibling == imagePresetGroupBox ||
				sibling == imageBalanceGroupBox ||
				sibling == ui->autoOptimizeGroupBox ||
				sibling == ui->imageDefaultsButton ||
				sibling == ui->imageResetButton ||
				sibling == imageFactoryResetButton ||
				sibling == ui->horizontalLayoutWidget ||
				sibling == ui->horizontalLayoutWidget_2)
			continue;
		contentBottom = std::max(contentBottom, sibling->geometry().bottom());
	}

	int footerY = contentBottom + gap;
	if(imageBalanceGroupBox)
	{
		imageBalanceGroupBox->setGeometry(
				margin,
				footerY,
				tabWidth,
				std::max(160, imageBalanceGroupBox->sizeHint().height()));
		if(QLayout *layout = imageBalanceGroupBox->layout())
		{
			layout->activate();
			const int fitted = std::max(
					imageBalanceGroupBox->sizeHint().height(),
					layout->sizeHint().height() + 28);
			imageBalanceGroupBox->setGeometry(margin, footerY, tabWidth, fitted);
		}
		imageBalanceGroupBox->show();
		footerY = imageBalanceGroupBox->geometry().bottom() + gap;
	}
	if(bar && !imageBalanceGroupBox)
	{
		const int barY = footerY;
		bar->setGeometry(margin, barY, tabWidth, barHeight);
		footerY = barY + barHeight + gap;
	}
	auto sectionHeight = [](QWidget *widget, int width, int minimumHeight) -> int
	{
		if(!widget)
			return 0;
		int hinted = widget->sizeHint().height();
		if(QLayout *layout = widget->layout())
		{
			const int contentWidth = std::max(200, width - 24);
			if(layout->hasHeightForWidth())
				hinted = std::max(hinted, layout->heightForWidth(contentWidth) + 30);
			else
				hinted = std::max(hinted, layout->sizeHint().height() + 30);
		}
		return std::max(minimumHeight, hinted + 16);
	};
	auto placeFooter = [&](QWidget *widget, int height)
	{
		if(!widget || height < 1) return;
		if(widget->parentWidget() != ui->tab_2)
			widget->setParent(ui->tab_2);
		widget->setMinimumWidth(0);
		widget->setMaximumWidth(QWIDGETSIZE_MAX);
		widget->setGeometry(margin, footerY, tabWidth, height);
		if(QLayout *layout = widget->layout())
		{
			layout->activate();
			const int fitted = sectionHeight(widget, tabWidth, height);
			if(fitted > height)
			{
				height = fitted;
				widget->setGeometry(margin, footerY, tabWidth, height);
			}
		}
		widget->show();
		widget->raise();
		footerY += height + gap;
	};
	placeFooter(imagePresetGroupBox, sectionHeight(imagePresetGroupBox, tabWidth, 180));
	placeFooter(
			ui->autoOptimizeGroupBox,
			sectionHeight(ui->autoOptimizeGroupBox, tabWidth, 320));

	const int buttonTop = footerY;
	auto placeImageButton = [&](QWidget *button)
	{
		if(!button) return;
		QRect rect = button->geometry();
		if(rect.width() < 40)
			rect.setWidth(127);
		if(QPushButton *push = qobject_cast<QPushButton *>(button))
		{
			const int textWidth = push->fontMetrics().horizontalAdvance(push->text()) + 28;
			rect.setWidth(std::max(rect.width(), textWidth));
		}
		if(rect.height() < 24)
			rect.setHeight(32);
		rect.moveTop(buttonTop);
		button->setGeometry(rect);
		button->show();
		button->raise();
	};
	placeImageButton(ui->imageDefaultsButton);
	placeImageButton(ui->imageResetButton);
	FitImageProcActionButtons();
	if(imageFactoryResetButton)
	{
		QRect factoryRect = imageFactoryResetButton->geometry();
		const int textWidth = imageFactoryResetButton->fontMetrics().horizontalAdvance(
				imageFactoryResetButton->text()) + 28;
		factoryRect.setWidth(textWidth);
		factoryRect.setHeight(32);
		factoryRect.moveTop(buttonTop);
		int factoryX = margin;
		if(ui->imageResetButton)
			factoryX = ui->imageResetButton->geometry().right() + 6;
		else if(ui->imageDefaultsButton)
			factoryX = ui->imageDefaultsButton->geometry().right() + 6;
		factoryRect.moveLeft(factoryX);
		imageFactoryResetButton->setGeometry(factoryRect);
		imageFactoryResetButton->show();
	}
	int buttonBottom = buttonTop;
	if(ui->imageDefaultsButton)
		buttonBottom = std::max(buttonBottom, ui->imageDefaultsButton->geometry().bottom());
	if(ui->imageResetButton)
		buttonBottom = std::max(buttonBottom, ui->imageResetButton->geometry().bottom());
	if(imageFactoryResetButton)
		buttonBottom = std::max(buttonBottom, imageFactoryResetButton->geometry().bottom());
	footerY = buttonBottom + gap;

	if(ui->playSlider && !imageBalanceGroupBox)
	{
		ui->playSlider->setMinimumWidth(280);
		ui->playSlider->setMaximumWidth(420);
		ui->playSlider->setFixedHeight(22);
		ui->playSlider->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
	}
	if(ui->horizontalLayout_4)
	{
		for(int i = 0; i < ui->horizontalLayout_4->count(); ++i)
		{
			QLayoutItem *item = ui->horizontalLayout_4->itemAt(i);
			if(item && item->spacerItem())
			{
				item->spacerItem()->changeSize(
						24, 20, QSizePolicy::Fixed, QSizePolicy::Minimum);
			}
		}
		ui->horizontalLayout_4->invalidate();
	}
	if(ui->horizontalLayout_3 &&
			!bar->property("transportBarSpacerAdded").toBool())
	{
		ui->horizontalLayout_3->addStretch(1);
		bar->setProperty("transportBarSpacerAdded", true);
	}
	if(ui->horizontalLayout_3 && ui->horizontalLayout_3->count() > 1)
	{
		ui->horizontalLayout_3->setStretch(0, 0);
		ui->horizontalLayout_3->setStretch(ui->horizontalLayout_3->count() - 1, 1);
	}

	const int neededPageHeight = footerY + margin;
	ui->tab_2->setMinimumHeight(neededPageHeight);
	if(ui->tabWidget)
	{
		const int tabBarHeight = ui->tabWidget->tabBar() ?
				std::max(28, ui->tabWidget->tabBar()->height()) : 34;
		const int neededTabHeight = tabBarHeight + neededPageHeight;
		if(ui->tabWidget->height() < neededTabHeight)
		{
			QRect tabRect = ui->tabWidget->geometry();
			tabRect.setHeight(neededTabHeight);
			ui->tabWidget->setGeometry(tabRect);
		}
	}
}

void MainWindow::ArrangeQueueActionBar()
{
	if(!ui || !ui->horizontalLayoutWidget_4 || !ui->horizontalLayout_7)
		return;

	QWidget *bar = ui->horizontalLayoutWidget_4;
	if(!bar->property("queueActionBarArranged").toBool())
	{
		auto detach = [this](QWidget *widget)
		{
			if(!widget || !ui->horizontalLayout_7) return;
			for(int i = 0; i < ui->horizontalLayout_7->count(); ++i)
			{
				QLayoutItem *item = ui->horizontalLayout_7->itemAt(i);
				if(item && item->widget() == widget)
				{
					ui->horizontalLayout_7->takeAt(i);
					delete item;
					return;
				}
			}
		};

		const QList<QWidget*> row0 = {
			ui->queueImportVFBClipsButton,
			ui->queueStopAfterCurrentCheckBox,
			ui->queueSavePresetButton,
			ui->queueLoadPresetButton,
			ui->queueDeletePresetButton
		};
		const QList<QWidget*> row1 = {
			ui->queuePauseResumeButton,
			ui->queueSkipCurrentButton,
			ui->queueRetryFailedButton,
			ui->queueExtractButton
		};
		for(QWidget *widget : row0)
			detach(widget);
		for(QWidget *widget : row1)
			detach(widget);
		while(ui->horizontalLayout_7->count() > 0)
		{
			QLayoutItem *item = ui->horizontalLayout_7->takeAt(0);
			delete item;
		}

		QGridLayout *grid = new QGridLayout();
		grid->setContentsMargins(0, 2, 0, 2);
		grid->setHorizontalSpacing(6);
		grid->setVerticalSpacing(6);
		auto place = [&](const QList<QWidget*> &row, int rowIndex)
		{
			int column = 0;
			for(QWidget *widget : row)
			{
				if(!widget) continue;
				grid->addWidget(widget, rowIndex, column);
				grid->setColumnStretch(column, 1);
				++column;
			}
		};
		place(row0, 0);
		place(row1, 1);
		ui->horizontalLayout_7->setContentsMargins(0, 0, 0, 0);
		ui->horizontalLayout_7->addLayout(grid);

		auto twoLine = [](QAbstractButton *button, const QString &text, const QString &tip)
		{
			if(!button) return;
			button->setText(text);
			button->setToolTip(tip);
			button->setMinimumHeight(40);
		};
		twoLine(ui->queueImportVFBClipsButton,
				tr("Import\nfrom VFB"), tr("Import from VFB"));
		twoLine(ui->queueStopAfterCurrentCheckBox,
				tr("Stop na\nhuidig item"), tr("Stop na huidig item"));
		twoLine(ui->queueSavePresetButton,
				tr("Save\nQueue Preset"), tr("Save Queue Preset"));
		twoLine(ui->queueLoadPresetButton,
				tr("Load\nQueue Preset"), tr("Load Queue Preset"));
		twoLine(ui->queueDeletePresetButton,
				tr("Delete\nQueue Preset"), tr("Delete Queue Preset"));
		bar->setProperty("queueActionBarArranged", true);
	}

	auto compactFont = [](QWidget *widget)
	{
		if(!widget) return;
		QFont font = widget->font();
		font.setPointSize(8);
		widget->setFont(font);
	};
	const QList<QWidget*> queueButtons = {
		ui->queueImportVFBClipsButton,
		ui->queueStopAfterCurrentCheckBox,
		ui->queueSavePresetButton,
		ui->queueLoadPresetButton,
		ui->queueDeletePresetButton,
		ui->queuePauseResumeButton,
		ui->queueSkipCurrentButton,
		ui->queueRetryFailedButton,
		ui->queueExtractButton
	};
	for(QWidget *widget : queueButtons)
		compactFont(widget);

	const int barX = 10;
	const int barY = 220;
	const int barW = 631;
	const int barH = 98;
	bar->setGeometry(barX, barY, barW, barH);
	if(ui->queueBatchStatusLabel)
		ui->queueBatchStatusLabel->setGeometry(barX, barY + barH + 8, barW, 36);
	if(ui->horizontalLayoutWidget_8)
		ui->horizontalLayoutWidget_8->setGeometry(barX, barY + barH + 50, barW, 28);
}

void MainWindow::UpdateAdaptiveUiScale()
{
	QWidget *cw = (ui && ui->centralWidget) ? ui->centralWidget : this->centralWidget();
	if(!cw) return;
	if(!uiScaleGeometryCaptured)
		CaptureUiScaleBaseGeometry();
	if(!uiScaleGeometryCaptured)
		return;

	// Requested fallback: keep the legacy fixed "standard" UI layout.
	// We reset geometry/fonts/styles to the baseline captured from .ui.
	for(auto it = uiScaleBaseGeometry.constBegin(); it != uiScaleBaseGeometry.constEnd(); ++it)
	{
		QWidget *w = it.key();
		if(!w) continue;
		w->setGeometry(it.value());
	}

	for(auto it = uiScaleBaseFontPt.constBegin(); it != uiScaleBaseFontPt.constEnd(); ++it)
	{
		QWidget *w = it.key();
		if(!w) continue;
		QFont f = w->font();
		f.setPointSize(it.value());
		w->setFont(f);
	}

	const QList<QSlider*> sliders = cw->findChildren<QSlider*>();
	for(QSlider *slider : sliders)
	{
		if(!slider) continue;
		slider->setStyleSheet(QString());
	}

	QScreen *screen = this->screen();
	if(!screen) screen = QGuiApplication::primaryScreen();
	const QRect available = screen ? screen->availableGeometry() : QRect();
	const int screenW = available.width();
	const int screenH = available.height();

	enum ResolutionProfile
	{
		RES_PROFILE_HD,
		RES_PROFILE_FHD,
		RES_PROFILE_UHD
	};
	QString layoutProfileOverride = "auto";
	{
		QSettings settings;
		settings.beginGroup("ui");
		layoutProfileOverride = settings.value(
				"layout-resolution-profile", "auto")
				.toString().toLower().trimmed();
		settings.endGroup();
	}

	ResolutionProfile profile = RES_PROFILE_FHD;
	if(layoutProfileOverride == "hd")
		profile = RES_PROFILE_HD;
	else if(layoutProfileOverride == "fhd")
		profile = RES_PROFILE_FHD;
	else if(layoutProfileOverride == "4k" || layoutProfileOverride == "uhd")
		profile = RES_PROFILE_UHD;
	else
	{
		if(screenW >= 2560 || screenH >= 1440)
			profile = RES_PROFILE_UHD;
		else if(screenW <= 1440 || screenH <= 900)
			profile = RES_PROFILE_HD;
	}

	struct LayoutProfileTuning
	{
		int tabHeightDelta;
		int contentHeightDelta;
		int minTabHeight;
		int tabFontDeltaPt;
		int tabMinHeight;
		int tabMinWidth;
		int tabPaddingV;
		int tabPaddingH;
		int opticalGroupMinHeight;
		int videoGroupMinHeight;
		int opticalRowStretch;
		int videoRowStretch;
		int rowSpacing;
		int opticalOuterSpacing;
		int audioTrackGridSpacing;
		int pairedControlSpacing;
		int framePitchGridSpacing;
		int videoGridSpacing;
		int tabControlsOffsetY;
		int contentMinHeight;
		int panelGap;
	};

	const LayoutProfileTuning tuning =
			(profile == RES_PROFILE_HD) ? LayoutProfileTuning{
					116, 220, 900, -1, 30, 68, 4, 2, 320, 390, 3, 4, 16, 12, 11, 10, 11, 10, 96, 1240, 18
			} :
			(profile == RES_PROFILE_UHD) ? LayoutProfileTuning{
					96, 172, 940, 1, 38, 90, 5, 8, 300, 350, 2, 3, 14, 10, 10, 9, 10, 10, 74, 1160, 18
			} : LayoutProfileTuning{
					78, 128, 880, 0, 34, 80, 4, 6, 270, 320, 2, 3, 13, 9, 9, 8, 9, 9, 64, 1100, 16
			};

	if(ui->tabWidget && uiScaleBaseGeometry.contains(ui->tabWidget))
	{
		const QRect baseTabRect = uiScaleBaseGeometry.value(ui->tabWidget);
		int targetTabHeight = std::max(
				tuning.minTabHeight,
				baseTabRect.height() + tuning.tabHeightDelta);
		QRect targetTabRect = baseTabRect;
		targetTabRect.setHeight(targetTabHeight);
		ui->tabWidget->setGeometry(targetTabRect);
	}

	if(ui->tabWidget && ui->tabWidget->tabBar())
	{
		QTabBar *tabs = ui->tabWidget->tabBar();
		tabs->setExpanding(true);
		tabs->setUsesScrollButtons(false);
		tabs->setElideMode(Qt::ElideNone);

		QFont tabFont = tabs->font();
		const int basePt = (tabFont.pointSize() > 0) ? tabFont.pointSize() : 9;
		const int targetPt = std::max(7, basePt + tuning.tabFontDeltaPt);
		tabFont.setPointSize(targetPt);
		tabFont.setBold(true);

		const int tabCount = std::max(1, tabs->count());
		const int availableTabWidth = std::max(
				360,
				(ui->tabWidget ? ui->tabWidget->width() : tabs->width()) - 12);

		auto requiredTabWidthForFont = [&](const QFont &font) -> int
		{
			QFontMetrics metrics(font);
			int widestLabel = 0;
			for(int i = 0; i < tabs->count(); ++i)
				widestLabel = std::max(
						widestLabel,
						metrics.horizontalAdvance(tabs->tabText(i)));
			return widestLabel + (2 * tuning.tabPaddingH) + 18;
		};

		int requiredTabWidth = requiredTabWidthForFont(tabFont);
		while(requiredTabWidth > (availableTabWidth / tabCount) - 2 &&
				tabFont.pointSize() > 7)
		{
			tabFont.setPointSize(tabFont.pointSize() - 1);
			requiredTabWidth = requiredTabWidthForFont(tabFont);
		}
		tabs->setFont(tabFont);

		const int forcedTabWidth = std::max(
				tuning.tabMinWidth,
				(availableTabWidth / tabCount) - 2);
		tabs->setStyleSheet(QString(
				"QTabBar::tab { min-height: %1px; min-width: %2px; "
				"max-width: %2px; padding: %3px %4px; }")
				.arg(tuning.tabMinHeight)
				.arg(forcedTabWidth)
				.arg(tuning.tabPaddingV)
				.arg(tuning.tabPaddingH));
	}

	if(ui->opticalAudioGroupBox)
		ui->opticalAudioGroupBox->setMinimumHeight(tuning.opticalGroupMinHeight);
	if(ui->videoGroupBox)
		ui->videoGroupBox->setMinimumHeight(tuning.videoGroupMinHeight);
	if(ui->soundtrackSettingGrid)
	{
		ui->soundtrackSettingGrid->setRowStretch(0, tuning.opticalRowStretch);
		ui->soundtrackSettingGrid->setRowStretch(1, tuning.videoRowStretch);
		ui->soundtrackSettingGrid->setVerticalSpacing(tuning.rowSpacing);
	}
	if(ui->opticalAudioOuterLayout)
		ui->opticalAudioOuterLayout->setSpacing(tuning.opticalOuterSpacing);
	const int textHeight = std::max(16, fontMetrics().height());
	const int titleRoom = textHeight + 10;
	const int pairRowHeight = textHeight * 2 + 20;
	auto giveGroupTitleRoom = [&](QGroupBox *box)
	{
		if(!box || !box->layout())
			return;
		QMargins margins = box->layout()->contentsMargins();
		box->layout()->setContentsMargins(
				std::max(8, margins.left()),
				std::max(margins.top(), titleRoom),
				std::max(8, margins.right()),
				std::max(8, margins.bottom()));
	};
	giveGroupTitleRoom(ui->opticalAudioGroupBox);
	giveGroupTitleRoom(ui->audioTrackGroupBox);
	giveGroupTitleRoom(ui->framePitchGroupBox);
	giveGroupTitleRoom(ui->videoGroupBox);
	giveGroupTitleRoom(imagePresetGroupBox);
	giveGroupTitleRoom(ui->autoOptimizeGroupBox);
	if(ui->audioTrackGridLayout)
	{
		ui->audioTrackGridLayout->setVerticalSpacing(
				tuning.audioTrackGridSpacing + textHeight / 4);
		ui->audioTrackGridLayout->setContentsMargins(8, titleRoom, 8, 10);
		// Rows 1 and 2 each stack two spinboxes and two sliders.
		ui->audioTrackGridLayout->setRowMinimumHeight(0, textHeight + 8);
		ui->audioTrackGridLayout->setRowMinimumHeight(1, pairRowHeight);
		ui->audioTrackGridLayout->setRowMinimumHeight(2, pairRowHeight);
		ui->audioTrackGridLayout->setRowMinimumHeight(3, textHeight + 12);
	}
	if(ui->verticalLayout_2)
		ui->verticalLayout_2->setSpacing(tuning.pairedControlSpacing);
	if(ui->verticalLayout_3)
		ui->verticalLayout_3->setSpacing(tuning.pairedControlSpacing);
	if(ui->verticalLayout_5)
		ui->verticalLayout_5->setSpacing(tuning.pairedControlSpacing);
	if(ui->verticalLayout_6)
		ui->verticalLayout_6->setSpacing(tuning.pairedControlSpacing);
	if(ui->framePitchGridLayout)
	{
		ui->framePitchGridLayout->setVerticalSpacing(
				tuning.framePitchGridSpacing + textHeight / 4);
		ui->framePitchGridLayout->setContentsMargins(8, titleRoom, 8, 10);
		ui->framePitchGridLayout->setRowMinimumHeight(0, pairRowHeight);
		ui->framePitchGridLayout->setRowMinimumHeight(1, textHeight + 12);
		ui->framePitchGridLayout->setRowMinimumHeight(2, textHeight + 14);
	}
	if(ui->videoGridLayout)
	{
		ui->videoGridLayout->setVerticalSpacing(
				tuning.videoGridSpacing + textHeight / 4);
		ui->videoGridLayout->setContentsMargins(8, titleRoom, 8, 10);
		ui->videoGridLayout->setRowMinimumHeight(0, pairRowHeight);
		for(int row = 1; row <= 5; ++row)
			ui->videoGridLayout->setRowMinimumHeight(row, textHeight + 10);
		ui->videoGridLayout->setRowMinimumHeight(6, textHeight + 18);
	}

	const int audioTrackMinHeight =
			(textHeight + 8) + pairRowHeight + pairRowHeight + (textHeight + 12) + titleRoom + 16;
	const int framePitchMinHeight =
			pairRowHeight + (textHeight + 12) + (textHeight + 14) + titleRoom + 16;
	const int opticalNeeded = std::max(
			tuning.opticalGroupMinHeight,
			audioTrackMinHeight + framePitchMinHeight +
					tuning.opticalOuterSpacing + 30);
	const int videoNeeded = std::max(tuning.videoGroupMinHeight, 360);
	if(ui->audioTrackGroupBox)
		ui->audioTrackGroupBox->setMinimumHeight(audioTrackMinHeight);
	if(ui->framePitchGroupBox)
		ui->framePitchGroupBox->setMinimumHeight(framePitchMinHeight);
	if(ui->opticalAudioGroupBox)
		ui->opticalAudioGroupBox->setMinimumHeight(opticalNeeded);
	if(ui->videoGroupBox)
		ui->videoGroupBox->setMinimumHeight(videoNeeded);
	const int gridNeededHeight =
			opticalNeeded + videoNeeded + tuning.rowSpacing + 24;

	const int tabControlsShift = std::max(0, tuning.tabControlsOffsetY);

	auto baseRectForWidget = [](QWidget *w) -> QRect
	{
		if(!w) return QRect();
		const QVariant existing = w->property("uiScaleBaseRect");
		if(existing.isValid() && existing.canConvert<QRect>())
			return existing.toRect();
		const QRect initial = w->geometry();
		w->setProperty("uiScaleBaseRect", initial);
		return initial;
	};

	if(ui->tab && ui->tabWidget)
	{
		const int tabBarHeight = ui->tabWidget->tabBar() ?
				ui->tabWidget->tabBar()->height() : 34;
		const int neededTabHeight = tabBarHeight + 10 + gridNeededHeight + 54;
		if(ui->tabWidget->height() < neededTabHeight)
		{
			QRect tabRect = ui->tabWidget->geometry();
			tabRect.setHeight(neededTabHeight);
			ui->tabWidget->setGeometry(tabRect);
		}
	}
	if(ui->gridLayoutWidget)
	{
		const QRect baseRect = baseRectForWidget(ui->gridLayoutWidget);
		QRect expandedRect = baseRect;
		expandedRect.setHeight(std::max(
				gridNeededHeight,
				baseRect.height() + tabControlsShift));
		ui->gridLayoutWidget->setGeometry(expandedRect);
	}
	const int soundtrackButtonTop = ui->gridLayoutWidget ?
			(ui->gridLayoutWidget->geometry().bottom() + 10) :
			0;
	if(ui->soundtrackDefaultsButton)
	{
		const QRect baseRect = baseRectForWidget(ui->soundtrackDefaultsButton);
		QRect adjustedRect = baseRect;
		adjustedRect.moveTop(std::max(
				baseRect.top() + tabControlsShift,
				soundtrackButtonTop));
		ui->soundtrackDefaultsButton->setGeometry(adjustedRect);
	}
	if(ui->soundtrackResetButton)
	{
		const QRect baseRect = baseRectForWidget(ui->soundtrackResetButton);
		QRect adjustedRect = baseRect;
		adjustedRect.moveTop(std::max(
				baseRect.top() + tabControlsShift,
				soundtrackButtonTop));
		ui->soundtrackResetButton->setGeometry(adjustedRect);
		if(ui->tab)
		{
			const QRect resetRect = ui->soundtrackResetButton->geometry();
			const QList<QPushButton*> tabButtons = ui->tab->findChildren<QPushButton*>(
					QString(), Qt::FindDirectChildrenOnly);
			for(QPushButton *button : tabButtons)
			{
				if(!button || button == ui->soundtrackDefaultsButton ||
						button == ui->soundtrackResetButton)
					continue;
				if(!button->text().contains("Factory", Qt::CaseInsensitive))
					continue;
				QRect factoryRect = button->geometry();
				factoryRect.moveTop(resetRect.y());
				factoryRect.setSize(resetRect.size());
				factoryRect.moveLeft(resetRect.x() + resetRect.width() + 6);
				button->setGeometry(factoryRect);
			}
		}
	}

	FillControlPanelToWindow();
	PositionExtractTabAuxSections();
	PositionTransportBarBelowTabs();
	ArrangeQueueActionBar();

	if(ui->scrollAreaWidgetContents &&
			uiScaleBaseGeometry.contains(ui->scrollAreaWidgetContents))
	{
		QRect contentRect = uiScaleBaseGeometry.value(ui->scrollAreaWidgetContents);
		int targetContentHeight = contentRect.height() + tuning.contentHeightDelta;
		if(ui->tabWidget)
			targetContentHeight = std::max(
					targetContentHeight,
					ui->tabWidget->geometry().bottom() + 28);
		targetContentHeight = std::max(tuning.contentMinHeight, targetContentHeight);
		contentRect.setHeight(targetContentHeight);
		contentRect.setWidth(std::max(
				contentRect.width(),
				ui->scrollAreaWidgetContents->width()));
		ui->scrollAreaWidgetContents->setGeometry(contentRect);
		ui->scrollAreaWidgetContents->setMinimumHeight(targetContentHeight);
	}

	const QString resolvedProfileKey =
			(profile == RES_PROFILE_HD) ? "hd" :
			(profile == RES_PROFILE_UHD) ? "4k" : "fhd";
	UpdateLayoutProfileStatusBadge(layoutProfileOverride, resolvedProfileKey);

	uiScalePercent =
			(profile == RES_PROFILE_HD) ? 95 :
			(profile == RES_PROFILE_UHD) ? 108 : 100;
	uiScaleLayoutActive = (profile != RES_PROFILE_FHD);
	ApplyGuideLineSliderColors();
	AppFont::applyAll();
	FitControlsToFont();
	FillControlPanelToWindow();
	SpreadAvTrackControls();
	ApplyGuideLineSliderColors();
	PositionExtractTabAuxSections();
	PositionTransportBarBelowTabs();
}

void MainWindow::applyInnerTabLabels()
{
	if(!ui || !ui->tabWidget)
		return;
	ui->tabWidget->setTabText(0, tr("A/V-track"));
	ui->tabWidget->setTabText(1, tr("Image Processing"));
	ui->tabWidget->setTabText(2, tr("Video"));
	ui->tabWidget->setTabText(3, tr("Extract A/V"));
	if(ui->tabWidget->count() > 4)
		ui->tabWidget->setTabText(4, tr("Queue"));
}

void MainWindow::fitProjectButtonGrid()
{
	if(!ui || !ui->gridLayoutWidget_4)
		return;
	QWidget *grid = ui->gridLayoutWidget_4;
	QGridLayout *layout = qobject_cast<QGridLayout *>(grid->layout());
	if(!layout)
		return;

	int columnNeed[3] = {0, 0, 0};
	for(int i = 0; i < layout->count(); ++i)
	{
		QLayoutItem *item = layout->itemAt(i);
		QWidget *child = item ? item->widget() : 0;
		if(!child)
			continue;
		int row = 0;
		int column = 0;
		int rowSpan = 0;
		int columnSpan = 0;
		layout->getItemPosition(i, &row, &column, &rowSpan, &columnSpan);
		if(column < 0 || column > 2)
			continue;
		int textWidth = child->sizeHint().width();
		if(QPushButton *button = qobject_cast<QPushButton *>(child))
			textWidth = button->fontMetrics().horizontalAdvance(button->text()) + 28;
		else if(QComboBox *combo = qobject_cast<QComboBox *>(child))
			textWidth = combo->fontMetrics().horizontalAdvance(combo->currentText()) + 36;
		columnNeed[column] = std::max(columnNeed[column], textWidth);
		child->setMinimumWidth(textWidth);
	}
	const int spacing = std::max(6, layout->horizontalSpacing());
	const int margins = layout->contentsMargins().left() + layout->contentsMargins().right();
	const int need = columnNeed[0] + columnNeed[1] + columnNeed[2] + (2 * spacing) + margins + 8;
	QRect rect = grid->geometry();
	rect.setWidth(std::max(rect.width(), need));
	grid->setMinimumWidth(need);
	grid->setGeometry(rect);
	if(ui->logosLabel)
	{
		QRect logo = ui->logosLabel->geometry();
		const int logoLeft = rect.right() + 12;
		if(logo.left() < logoLeft)
		{
			logo.moveLeft(logoLeft);
			ui->logosLabel->setGeometry(logo);
		}
	}
}

int MainWindow::panelContentWidth() const
{
	int width = 760;
	if(ui && ui->scrollAreaWidgetContents &&
			uiScaleBaseGeometry.contains(ui->scrollAreaWidgetContents))
	{
		width = std::max(
				width,
				uiScaleBaseGeometry.value(ui->scrollAreaWidgetContents).width() + 48);
	}
	if(ui && ui->gridLayoutWidget_4)
	{
		const int logoWidth = ui->logosLabel ? std::max(275, ui->logosLabel->width()) : 275;
		width = std::max(width, ui->gridLayoutWidget_4->minimumWidth() + logoWidth + 36);
	}
	if(ui && ui->tabWidget && ui->tabWidget->tabBar())
	{
		QTabBar *tabs = ui->tabWidget->tabBar();
		QFont tabFont = tabs->font();
		tabFont.setBold(true);
		QFontMetrics metrics(tabFont);
		int widest = 0;
		for(int i = 0; i < tabs->count(); ++i)
			widest = std::max(widest, metrics.horizontalAdvance(tabs->tabText(i)));
		width = std::max(width, tabs->count() * (widest + 36) + 28);
	}
	if(AppFont::percent() > 100)
		width = std::max(width, qRound(width * (AppFont::percent() / 100.0)));
	if(appTabs)
		width = std::max(width, appTabs->minimumSizeHint().width() + 24);
	return width;
}

void MainWindow::FitControlsToFont()
{
	if(!ui)
		return;

	const QList<QPushButton *> buttons = findChildren<QPushButton *>();
	for(int i = 0; i < buttons.size(); ++i)
	{
		QPushButton *button = buttons.at(i);
		if(!button || button->text().trimmed().isEmpty())
			continue;
		const int textWidth = button->fontMetrics().horizontalAdvance(button->text()) + 28;
		button->setMinimumWidth(std::max(button->minimumWidth(), textWidth));
		QWidget *parent = button->parentWidget();
		const bool layoutManaged = parent && parent->layout() &&
				parent->layout()->indexOf(button) >= 0;
		if(!layoutManaged && button->width() < textWidth)
			button->resize(textWidth, std::max(button->height(), button->sizeHint().height()));
	}

	const QList<QCheckBox *> checks = findChildren<QCheckBox *>();
	for(int i = 0; i < checks.size(); ++i)
	{
		QCheckBox *check = checks.at(i);
		if(!check || check->text().trimmed().isEmpty())
			continue;
		const int textWidth = check->fontMetrics().horizontalAdvance(check->text()) + 28;
		check->setMinimumWidth(std::max(check->minimumWidth(), textWidth));
	}

	const QList<QLabel *> labels = findChildren<QLabel *>();
	for(int i = 0; i < labels.size(); ++i)
	{
		QLabel *label = labels.at(i);
		if(!label || label->wordWrap() || label->text().trimmed().isEmpty())
			continue;
		if(label->text().contains('<'))
			continue;
		QWidget *parent = label->parentWidget();
		const bool layoutManaged = parent && parent->layout() &&
				parent->layout()->indexOf(label) >= 0;
		if(layoutManaged)
			continue;
		const int textWidth = label->fontMetrics().horizontalAdvance(label->text()) + 8;
		if(label->width() < textWidth)
			label->resize(textWidth, std::max(label->height(), label->sizeHint().height()));
	}

	fitProjectButtonGrid();

	int minimumPanelWidth = panelContentWidth();
	QScreen *screen = this->screen();
	if(!screen)
		screen = QGuiApplication::primaryScreen();
	if(screen)
	{
		minimumPanelWidth = std::min(
				minimumPanelWidth,
				std::max(560, screen->availableGeometry().width() / 2));
	}
	if(maximumWidth() < QWIDGETSIZE_MAX)
		minimumPanelWidth = std::min(minimumPanelWidth, maximumWidth());
	setMinimumWidth(minimumPanelWidth);
	if(ui->tabWidget && ui->tabWidget->tabBar())
	{
		QTabBar *tabs = ui->tabWidget->tabBar();
		tabs->setElideMode(Qt::ElideNone);
		QFont tabFont = tabs->font();
		tabFont.setBold(true);
		QFontMetrics metrics(tabFont);
		int widest = 0;
		for(int i = 0; i < tabs->count(); ++i)
			widest = std::max(widest, metrics.horizontalAdvance(tabs->tabText(i)));
		const int tabWidth = std::max(tabs->width() / std::max(1, tabs->count()), widest + 28);
		tabs->setStyleSheet(QString(
				"QTabBar::tab { min-height: %1px; min-width: %2px; padding: 4px 10px; }")
				.arg(std::max(30, tabs->height()))
				.arg(tabWidth));
	}
}

void MainWindow::FillControlPanelToWindow()
{
	if(!ui || !ui->scrollAreaWidgetContents || !ui->tabWidget)
		return;

	QScrollArea *scroll = qobject_cast<QScrollArea *>(ui->centralWidget);
	const int viewportWidth = scroll && scroll->viewport() ?
			scroll->viewport()->width() : ui->scrollAreaWidgetContents->width();
	const int viewportHeight = scroll && scroll->viewport() ?
			scroll->viewport()->height() : ui->scrollAreaWidgetContents->height();
	if(viewportWidth < 200 || viewportHeight < 200)
		return;

	const int margin = 10;
	const int contentWidth = std::max(viewportWidth, 280);
	int contentHeight = std::max(viewportHeight, ui->scrollAreaWidgetContents->height());

	ui->scrollAreaWidgetContents->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
	ui->scrollAreaWidgetContents->setMinimumWidth(0);
	ui->scrollAreaWidgetContents->setMaximumWidth(QWIDGETSIZE_MAX);
	ui->scrollAreaWidgetContents->setMinimumWidth(contentWidth);
	ui->scrollAreaWidgetContents->resize(contentWidth, contentHeight);

	if(ui->appNameLabel)
	{
		QRect nameRect = ui->appNameLabel->geometry();
		nameRect.setWidth(std::max(nameRect.width(), contentWidth - nameRect.x() - margin));
		ui->appNameLabel->setGeometry(nameRect);
	}
	if(ui->logosLabel)
	{
		QRect logoRect = ui->logosLabel->geometry();
		logoRect.moveLeft(std::max(margin, contentWidth - logoRect.width() - margin));
		ui->logosLabel->setGeometry(logoRect);
	}

	QRect tabRect = ui->tabWidget->geometry();
	tabRect.setWidth(std::max(200, contentWidth - tabRect.x() - margin));
	const int tabBarHeight = ui->tabWidget->tabBar() ?
			std::max(28, ui->tabWidget->tabBar()->height()) : 34;
	const int roomBelow = contentHeight - tabRect.y() - margin;
	if(roomBelow > tabRect.height())
		tabRect.setHeight(roomBelow);
	ui->tabWidget->setGeometry(tabRect);

	const int pageWidth = std::max(280, tabRect.width() - 8);
	const int pageHeight = std::max(200, tabRect.height() - tabBarHeight - 6);
	for(int pageIndex = 0; pageIndex < ui->tabWidget->count(); ++pageIndex)
	{
		QWidget *page = ui->tabWidget->widget(pageIndex);
		if(!page)
			continue;
		page->resize(pageWidth, std::max(page->height(), pageHeight));
		const QList<QWidget *> children = page->findChildren<QWidget *>(
				QString(), Qt::FindDirectChildrenOnly);
		for(int childIndex = 0; childIndex < children.size(); ++childIndex)
		{
			QWidget *child = children.at(childIndex);
			if(!child || child->isHidden())
				continue;
			QRect childRect = child->geometry();
			const bool widePanel = childRect.width() >= 200 ||
					childRect.right() >= 360;
			if(!widePanel || qobject_cast<QPushButton *>(child))
				continue;
			childRect.setX(std::min(childRect.x(), margin));
			childRect.setWidth(std::max(160, pageWidth - childRect.x() - margin));
			child->setGeometry(childRect);
		}
	}

	contentHeight = std::max(
			contentHeight,
			ui->tabWidget->geometry().bottom() + margin);
	ui->scrollAreaWidgetContents->setMinimumHeight(contentHeight);
	ui->scrollAreaWidgetContents->resize(contentWidth, contentHeight);
}

void MainWindow::ClearMainWindowWidthLimit()
{
	setMaximumWidth(QWIDGETSIZE_MAX);
}

void MainWindow::PlaceMainWindowInArea(const QRect &area)
{
	if(area.width() < 200 || area.height() < 200)
		return;
	if(isMaximized() || isFullScreen())
		showNormal();
	setMaximumWidth(QWIDGETSIZE_MAX);
	if(ui && ui->scrollAreaWidgetContents)
		ui->scrollAreaWidgetContents->setMinimumWidth(0);
	if(minimumWidth() > area.width())
		setMinimumWidth(std::max(360, area.width()));
	if(geometry() != area)
		setGeometry(area);
	const QRect frame = frameGeometry();
	int clientWidth = width();
	int clientX = x();
	if(frame.left() < area.left())
		clientX += area.left() - frame.left();
	if(frame.right() > area.right())
		clientWidth -= frame.right() - area.right();
	clientWidth = std::max(360, clientWidth);
	if(clientX != x() || clientWidth != width())
		setGeometry(clientX, y(), clientWidth, height());
	setMaximumWidth(width());
	FillControlPanelToWindow();
}

void MainWindow::ApplyGuideLineSliderColors()
{
	if(!ui)
		return;
	QSettings settings;
	settings.beginGroup("ui");
	const bool darkTheme = settings.value("theme", "light")
			.toString().toLower().trimmed() == "dark";
	settings.endGroup();
	const char *groove = darkTheme ? "#6a6a6a" : "#8d8d8d";
	const bool roomy = this->height() >= 900;
	const int handleW = roomy ? 14 : 11;
	const int handleH = roomy ? 20 : 16;
	const int handleMargin = -(handleH / 2) + 1;
	auto paint = [&](QSlider *slider, const char *handle, const char *edge,
			const QString &tip)
	{
		if(!slider)
			return;
		slider->setStyleSheet(QString(
				"QSlider::groove:horizontal {"
				" background: %1; height: 3px; margin: 0;"
				" border: none; }"
				"QSlider::sub-page:horizontal {"
				" background: %1; height: 3px; margin: 0; border: none; }"
				"QSlider::add-page:horizontal {"
				" background: %1; height: 3px; margin: 0; border: none; }"
				"QSlider::handle:horizontal {"
				" background: %2; border: 1px solid %3;"
				" width: %4px; height: %5px; margin: %6px 0; border-radius: 2px; }")
				.arg(QString::fromLatin1(groove),
						QString::fromLatin1(handle),
						QString::fromLatin1(edge))
				.arg(handleW)
				.arg(handleH)
				.arg(handleMargin));
		if(!tip.isEmpty())
			slider->setToolTip(tip);
	};
	paint(ui->leftSlider, "#FF00FF", "#B000B0",
			tr("Magenta knop: linkerkant van het optische geluidsspoor."));
	paint(ui->rightSlider, "#FF0000", "#B00000",
			tr("Rode knop: rechterkant van het optische geluidsspoor."));
	paint(ui->leftPixSlider, "#FFFF00", "#A8A800",
			tr("Gele knop: linkerkant van de Picture Strip."));
	paint(ui->rightPixSlider, "#FFFF00", "#A8A800",
			tr("Gele knop: rechterkant van de Picture Strip."));
	paint(ui->leftPixSearchSlider, "#33B8FF", "#1A7AAA",
			tr("Lichtblauwe knop: zoekgebied rond de linker Picture Strip-lijn."));
	paint(ui->framepitchstartSlider, "#F4F4F4", "#7A7A7A",
			tr("Witte knop: Frame Pitch Start."));
	paint(ui->FramePitchendSlider, "#FF00FF", "#B000B0",
			tr("Paarse knop: Frame Pitch End."));
	paint(ui->overlapSlider, "#C46AD6", "#8A3A9A",
			tr("Paarse knop: breedte van de Frame Pitch-band."));
	paint(ui->videoFrameTopSlider, "#00E5E5", "#008888",
			tr("Cyaan knop: bovenkant van het videokader."));
	paint(ui->videoFrameBottomSlider, "#FF9900", "#B86A00",
			tr("Oranje knop: onderkant van het videokader."));
	const char *plainHandle = darkTheme ? "#d8d8d8" : "#f4f4f4";
	const char *plainEdge = darkTheme ? "#8a8a8a" : "#6a6a6a";
	paint(ui->videoDriftSensitivitySlider, plainHandle, plainEdge,
			tr("Sterkte van de videostabilisatie."));
	paint(ui->horizontalPictureStabilizationStrengthSlider, plainHandle, plainEdge,
			tr("Sterkte van de horizontale stabilisatie."));
}

void MainWindow::SpreadAvTrackControls()
{
	if(!ui || !ui->tab || !ui->gridLayoutWidget || !ui->soundtrackSettingGrid)
		return;

	const int pageWidth = ui->tab->width();
	int pageHeight = ui->tab->height();
	QScrollArea *scroll = qobject_cast<QScrollArea *>(ui->centralWidget);
	if(scroll && scroll->viewport() && ui->tabWidget)
	{
		const int tabBarHeight = ui->tabWidget->tabBar() ?
				ui->tabWidget->tabBar()->height() : 34;
		const int visibleTabBottom = scroll->viewport()->height() -
				ui->tabWidget->mapTo(scroll->viewport(), QPoint(0, 0)).y() -
				tabBarHeight - 8;
		if(visibleTabBottom > 200)
			pageHeight = visibleTabBottom;
	}
	if(pageHeight < 240 || pageWidth < 240)
		return;

	const int textHeight = std::max(16, fontMetrics().height());
	const int spinHeight = ui->leftSpinBox ?
			std::max(18, ui->leftSpinBox->sizeHint().height()) : textHeight + 8;
	const int sliderHeight = std::max(16, textHeight);
	const int pairFloor = spinHeight * 2 + 4;
	const int singleFloor = std::max(spinHeight, sliderHeight) + 2;
	const bool roomy = pageHeight >= 820;
	int marginTop = roomy ? 8 : 4;
	int marginBottom = roomy ? 8 : 4;
	int gridGap = roomy ? 14 : 6;
	int outerGap = roomy ? 12 : 4;
	int audioGap = roomy ? 8 : 3;
	int pairGap = roomy ? 6 : 2;
	int pitchGap = roomy ? 8 : 3;
	int videoGap = roomy ? 8 : 3;
	int pairRow = std::max(pairFloor, spinHeight * 2 + (roomy ? 10 : 4));
	int singleRow = std::max(singleFloor, textHeight + (roomy ? 10 : 4));

	const QList<QSlider *> trackSliders = {
		ui->leftSlider, ui->rightSlider, ui->leftPixSlider, ui->rightPixSlider,
		ui->leftPixSearchSlider, ui->framepitchstartSlider, ui->FramePitchendSlider,
		ui->overlapSlider, ui->videoFrameTopSlider, ui->videoFrameBottomSlider,
		ui->videoDriftSensitivitySlider, ui->horizontalPictureStabilizationStrengthSlider
	};
	for(QSlider *slider : trackSliders)
	{
		if(slider)
			slider->setMinimumHeight(sliderHeight);
	}

	auto setGroupMargins = [&](QGroupBox *box)
	{
		if(!box || !box->layout())
			return;
		box->layout()->setContentsMargins(6, marginTop, 6, marginBottom);
	};
	auto applySpacing = [&]()
	{
		setGroupMargins(ui->opticalAudioGroupBox);
		setGroupMargins(ui->audioTrackGroupBox);
		setGroupMargins(ui->framePitchGroupBox);
		setGroupMargins(ui->videoGroupBox);
		ui->soundtrackSettingGrid->setContentsMargins(0, 0, 0, 0);
		ui->soundtrackSettingGrid->setVerticalSpacing(gridGap);
		if(ui->opticalAudioOuterLayout)
		{
			ui->opticalAudioOuterLayout->setContentsMargins(6, marginTop, 6, marginBottom);
			ui->opticalAudioOuterLayout->setSpacing(outerGap);
		}
		if(ui->audioTrackGridLayout)
		{
			ui->audioTrackGridLayout->setVerticalSpacing(audioGap);
			ui->audioTrackGridLayout->setRowMinimumHeight(0, textHeight + 4);
			ui->audioTrackGridLayout->setRowMinimumHeight(1, pairRow);
			ui->audioTrackGridLayout->setRowMinimumHeight(2, pairRow);
			ui->audioTrackGridLayout->setRowMinimumHeight(3, singleRow);
		}
		if(ui->framePitchGridLayout)
		{
			ui->framePitchGridLayout->setVerticalSpacing(pitchGap);
			ui->framePitchGridLayout->setRowMinimumHeight(0, pairRow);
			ui->framePitchGridLayout->setRowMinimumHeight(1, singleRow);
			ui->framePitchGridLayout->setRowMinimumHeight(2, singleRow);
		}
		if(ui->videoGridLayout)
		{
			ui->videoGridLayout->setVerticalSpacing(videoGap);
			ui->videoGridLayout->setRowMinimumHeight(0, pairRow);
			for(int row = 1; row <= 7; ++row)
				ui->videoGridLayout->setRowMinimumHeight(row, singleRow);
		}
		const QList<QVBoxLayout *> pairs = {
			ui->verticalLayout_2,
			ui->verticalLayout_3,
			ui->verticalLayout_5,
			ui->verticalLayout_6,
			ui->verticalLayout_11,
			ui->videoFrameCropSliderLayout
		};
		for(QVBoxLayout *pair : pairs)
		{
			if(pair)
				pair->setSpacing(pairGap);
		}
	};
	auto clearGroupMinimums = [&]()
	{
		if(ui->opticalAudioGroupBox)
			ui->opticalAudioGroupBox->setMinimumHeight(0);
		if(ui->videoGroupBox)
			ui->videoGroupBox->setMinimumHeight(0);
		if(ui->audioTrackGroupBox)
			ui->audioTrackGroupBox->setMinimumHeight(0);
		if(ui->framePitchGroupBox)
			ui->framePitchGroupBox->setMinimumHeight(0);
	};
	auto contentHeight = [&]() -> int
	{
		clearGroupMinimums();
		applySpacing();
		ui->soundtrackSettingGrid->invalidate();
		ui->soundtrackSettingGrid->activate();
		if(ui->opticalAudioOuterLayout)
			ui->opticalAudioOuterLayout->activate();
		if(ui->audioTrackGridLayout)
			ui->audioTrackGridLayout->activate();
		if(ui->framePitchGridLayout)
			ui->framePitchGridLayout->activate();
		if(ui->videoGridLayout)
			ui->videoGridLayout->activate();
		return ui->soundtrackSettingGrid->minimumSize().height();
	};
	auto lockGroupMinimums = [&]()
	{
		if(ui->audioTrackGroupBox)
			ui->audioTrackGroupBox->setMinimumHeight(
					ui->audioTrackGroupBox->minimumSizeHint().height());
		if(ui->framePitchGroupBox)
			ui->framePitchGroupBox->setMinimumHeight(
					ui->framePitchGroupBox->minimumSizeHint().height());
		if(ui->opticalAudioGroupBox)
			ui->opticalAudioGroupBox->setMinimumHeight(
					ui->opticalAudioGroupBox->minimumSizeHint().height());
		if(ui->videoGroupBox)
			ui->videoGroupBox->setMinimumHeight(
					ui->videoGroupBox->minimumSizeHint().height());
	};

	int buttonHeight = 30;
	if(ui->soundtrackDefaultsButton)
		buttonHeight = std::max(buttonHeight, ui->soundtrackDefaultsButton->sizeHint().height());
	const int margin = 8;
	const int gridBudget = std::max(180, pageHeight - buttonHeight - margin * 3);
	QRect gridRect(margin, margin, std::max(200, pageWidth - 2 * margin), gridBudget);
	ui->gridLayoutWidget->setGeometry(gridRect);

	int neededHeight = contentHeight();
	int guard = 0;
	while(neededHeight > gridBudget && guard < 16)
	{
		marginTop = std::max(2, marginTop - 1);
		marginBottom = std::max(2, marginBottom - 1);
		gridGap = std::max(3, gridGap - 1);
		outerGap = std::max(2, outerGap - 1);
		audioGap = std::max(1, audioGap - 1);
		pairGap = std::max(1, pairGap - 1);
		pitchGap = std::max(1, pitchGap - 1);
		videoGap = std::max(1, videoGap - 1);
		pairRow = std::max(pairFloor, pairRow - 2);
		singleRow = std::max(singleFloor, singleRow - 1);
		neededHeight = contentHeight();
		++guard;
	}

	const int gapCap = roomy ? std::max(18, std::min(56, pageHeight / 28)) : 8;
	const int pairCap = pairFloor + (roomy ? 12 : 4);
	const int rowCap = singleFloor + (roomy ? std::max(8, pageHeight / 70) : 4);
	const int pairGapCap = roomy ? 4 : 2;
	const QList<QVBoxLayout *> pairLayouts = {
		ui->verticalLayout_2,
		ui->verticalLayout_3,
		ui->verticalLayout_5,
		ui->verticalLayout_6,
		ui->verticalLayout_11,
		ui->videoFrameCropSliderLayout,
		ui->verticalLayout,
		ui->verticalLayout_4,
		ui->verticalLayout_8,
		ui->verticalLayout_9,
		ui->verticalLayout_10,
		ui->verticalLayout_13,
		ui->videoFrameCropLabelLayout,
		ui->videoFrameCropValueLayout
	};
	for(QVBoxLayout *pair : pairLayouts)
	{
		if(pair)
			pair->setAlignment(Qt::AlignVCenter);
	}
	guard = 0;
	while(neededHeight + 10 < gridBudget && guard < 120)
	{
		const int before = neededHeight;
		const int oldGridGap = gridGap;
		const int oldOuterGap = outerGap;
		const int oldAudioGap = audioGap;
		const int oldPairGap = pairGap;
		const int oldPitchGap = pitchGap;
		const int oldVideoGap = videoGap;
		const int oldPairRow = pairRow;
		const int oldSingleRow = singleRow;
		const int oldMarginTop = marginTop;
		const int oldMarginBottom = marginBottom;
		if(gridGap < gapCap) ++gridGap;
		if(outerGap < gapCap) ++outerGap;
		if(audioGap < gapCap) ++audioGap;
		if(pairGap < pairGapCap) ++pairGap;
		if(pitchGap < gapCap) ++pitchGap;
		if(videoGap < gapCap) ++videoGap;
		if(pairRow < pairCap) pairRow += 1;
		if(singleRow < rowCap) ++singleRow;
		if(roomy && marginTop < 14) ++marginTop;
		if(roomy && marginBottom < 12) ++marginBottom;
		neededHeight = contentHeight();
		++guard;
		if(neededHeight > gridBudget)
		{
			gridGap = oldGridGap;
			outerGap = oldOuterGap;
			audioGap = oldAudioGap;
			pairGap = oldPairGap;
			pitchGap = oldPitchGap;
			videoGap = oldVideoGap;
			pairRow = oldPairRow;
			singleRow = oldSingleRow;
			marginTop = oldMarginTop;
			marginBottom = oldMarginBottom;
			neededHeight = contentHeight();
			break;
		}
		if(neededHeight <= before &&
				gridGap >= gapCap && outerGap >= gapCap &&
				audioGap >= gapCap && pitchGap >= gapCap &&
				videoGap >= gapCap && pairRow >= pairCap &&
				singleRow >= rowCap && pairGap >= pairGapCap)
			break;
	}

	neededHeight = contentHeight();
	const bool fitsVisible = neededHeight <= gridBudget;
	gridRect.setHeight(fitsVisible ? gridBudget : neededHeight);
	ui->gridLayoutWidget->setGeometry(gridRect);
	lockGroupMinimums();
	ui->soundtrackSettingGrid->activate();

	const int usedPageHeight = fitsVisible ?
			pageHeight :
			(gridRect.bottom() + buttonHeight + margin * 2);
	ui->tab->resize(ui->tab->width(), usedPageHeight);
	if(scroll && scroll->widget() && ui->tabWidget &&
			ui->tabWidget->currentWidget() == ui->tab)
	{
		const int viewportHeight = scroll->viewport() ?
				scroll->viewport()->height() : pageHeight;
		const int contentBottom = ui->tabWidget->geometry().bottom() + margin;
		const int contentHeightWanted = std::max(viewportHeight, contentBottom);
		scroll->widget()->setMinimumHeight(contentHeightWanted);
		scroll->widget()->resize(scroll->widget()->width(), contentHeightWanted);
	}

	const int placedBottom = ui->gridLayoutWidget->geometry().bottom();
	auto placeButton = [&](QPushButton *button, int x)
	{
		if(!button)
			return;
		const int textWidth = button->fontMetrics().horizontalAdvance(button->text()) + 28;
		const int buttonWidth = std::max(button->sizeHint().width(), textWidth);
		const int buttonTall = std::max(28, button->sizeHint().height());
		QRect rect(x, 0, buttonWidth, buttonTall);
		const int preferredTop = fitsVisible ?
				(pageHeight - buttonTall - 6) :
				(placedBottom + 8);
		rect.moveTop(preferredTop);
		button->setGeometry(rect);
	};
	int buttonX = margin;
	if(ui->soundtrackDefaultsButton)
	{
		placeButton(ui->soundtrackDefaultsButton, buttonX);
		buttonX = ui->soundtrackDefaultsButton->geometry().right() + 6;
	}
	if(ui->soundtrackResetButton)
	{
		placeButton(ui->soundtrackResetButton, buttonX);
		buttonX = ui->soundtrackResetButton->geometry().right() + 6;
	}
	const QList<QPushButton *> tabButtons = ui->tab->findChildren<QPushButton *>(
			QString(), Qt::FindDirectChildrenOnly);
	for(QPushButton *button : tabButtons)
	{
		if(!button || button == ui->soundtrackDefaultsButton ||
				button == ui->soundtrackResetButton)
			continue;
		if(!button->text().contains("Factory", Qt::CaseInsensitive))
			continue;
		placeButton(button, buttonX);
	}
}

void MainWindow::UpdateLayoutProfileStatusBadge(
		const QString &overrideProfileKey,
		const QString &resolvedProfileKey)
{
	if(!ui || !ui->statusBar) return;
	if(!layoutProfileStatusLabel)
	{
		layoutProfileStatusLabel = new QLabel(ui->statusBar);
		layoutProfileStatusLabel->setObjectName("layoutProfileStatusLabel");
		layoutProfileStatusLabel->setMargin(2);
		ui->statusBar->addPermanentWidget(layoutProfileStatusLabel, 0);
	}
	if(!layoutProfileStatusLabel) return;

	auto profileLabel = [](const QString &key) -> QString
	{
		const QString normalized = key.toLower().trimmed();
		if(normalized == "hd") return "HD";
		if(normalized == "4k" || normalized == "uhd") return "4K";
		return "FHD";
	};

	const QString normalizedOverride = overrideProfileKey.toLower().trimmed();
	const bool autoMode = (normalizedOverride.isEmpty() ||
			normalizedOverride == "auto");
	QString badgeText;
	if(autoMode)
		badgeText = tr("Layout: Auto->%1").arg(profileLabel(resolvedProfileKey));
	else
		badgeText = tr("Layout: %1 (forced)").arg(profileLabel(normalizedOverride));

	QSettings settings;
	settings.beginGroup("ui");
	const bool showLayoutProfileBadge = settings.value(
			"show-layout-profile-badge", true).toBool();
	const QString themeKey = settings.value("theme", "light")
			.toString().toLower().trimmed();
	settings.endGroup();
	if(!showLayoutProfileBadge)
	{
		layoutProfileStatusLabel->clear();
		layoutProfileStatusLabel->setVisible(false);
		return;
	}
	layoutProfileStatusLabel->setVisible(true);
	const bool darkTheme = (themeKey == "dark");

	layoutProfileStatusLabel->setText(badgeText);
	layoutProfileStatusLabel->setToolTip(tr(
			"Actief layoutprofiel voor tab/paneel-verhoudingen. "
			"Aanpassen via Preferences > General > UI-layout resolutieprofiel."));
	layoutProfileStatusLabel->setStyleSheet(QString(
			"QLabel#layoutProfileStatusLabel { "
			"border: 1px solid %1; border-radius: 9px; "
			"padding: 1px 7px; font-weight: 600; "
			"background: %2; color: %3; }")
			.arg(darkTheme ? "#5f7084" : "#90a6cb")
			.arg(darkTheme ? "#2c3b52" : "#ecf3ff")
			.arg(darkTheme ? "#e8f1ff" : "#2f4f79"));
}

void MainWindow::RestoreUiWindowSettings()
{
	QSettings settings;
	settings.beginGroup("ui");
	const QByteArray geometry = settings.value("main-window-geometry").toByteArray();
	const bool wasMaximized = settings.value("main-window-maximized", false).toBool();
	const bool wasFullscreen = settings.value("main-window-fullscreen", false).toBool();
	settings.endGroup();

	if(!geometry.isEmpty())
		restoreGeometry(geometry);
	else
	{
		// HD-friendly default start size for first launch / clean settings.
		// Keep height bounded by available screen while preserving the UI's
		// minimum height requirements.
		QScreen *screen = this->screen();
		if(!screen) screen = QGuiApplication::primaryScreen();
		if(screen)
		{
			const QRect available = screen->availableGeometry();
			const int targetW = std::max(
					minimumWidth(),
					std::min(available.width(), 1280));
			const int targetH = std::max(
					minimumHeight(),
					std::min(available.height(), 1040));
			const int x = available.left() + std::max(0, (available.width() - targetW) / 2);
			const int y = available.top() + std::max(0, (available.height() - targetH) / 2);
			setGeometry(x, y, targetW, targetH);
		}
	}

	if(wasFullscreen)
		setWindowState(windowState() | Qt::WindowFullScreen);
	else if(wasMaximized)
		setWindowState(windowState() | Qt::WindowMaximized);
}

void MainWindow::SaveUiWindowSettings() const
{
	QSettings settings;
	settings.beginGroup("ui");
	settings.setValue("main-window-geometry", saveGeometry());
	settings.setValue("main-window-maximized", isMaximized());
	settings.setValue("main-window-fullscreen", isFullScreen());
	settings.endGroup();
}

bool MainWindow::IsEmbeddedPreviewEnabled() const
{
	QSettings settings;
	settings.beginGroup("ui");
	const bool enabled = settings.value("embed-preview-beta", false).toBool();
	settings.endGroup();
	return enabled;
}

bool MainWindow::IsEmbeddedPreviewStrictAspectLockEnabled() const
{
	QSettings settings;
	settings.beginGroup("ui");
	const bool enabled = settings.value("embed-preview-lock-aspect", true).toBool();
	settings.endGroup();
	return enabled;
}

QString MainWindow::ResolveEmbeddedPreviewBadgeColorHex() const
{
	QSettings settings;
	settings.beginGroup("ui");
	QString badgeColorKey = settings.value(
			"embed-preview-badge-color", "purple")
			.toString().toLower().trimmed();
	const QString themeKey = settings.value("theme", "light")
			.toString().toLower().trimmed();
	settings.endGroup();

	if(badgeColorKey == "auto")
		badgeColorKey = (themeKey == "dark") ? "blue" : "purple";

	if(badgeColorKey == "blue")
		return "#2563eb";
	if(badgeColorKey == "green")
		return "#16a34a";
	if(badgeColorKey == "orange")
		return "#ea580c";
	if(badgeColorKey == "red")
		return "#dc2626";
	if(badgeColorKey == "gray")
		return "#4b5563";
	return "#7c3aed";
}

void MainWindow::UpdateEmbeddedPreviewBadgeAppearance()
{
	if(!previewBetaBadgeLabel) return;

	previewBetaBadgeLabel->setStyleSheet(QString(
			"QLabel { "
			"background: %1; color: #ffffff; "
			"font-weight: 700; font-size: 10px; "
			"padding: 1px 6px; border-radius: 6px; "
			"}").arg(ResolveEmbeddedPreviewBadgeColorHex()));
}

int MainWindow::EmbeddedPreviewDockTargetWidth() const
{
	if(!frame_window)
		return 360;

	const double sourceAspect = (frame_window->input_w > 0 && frame_window->input_h > 0) ?
			(static_cast<double>(frame_window->input_w) /
			 static_cast<double>(frame_window->input_h)) :
			1.0;
	// In the GL preview, the picture uses the top 75% of total preview height.
	const double frameBandRatio = 0.75;
	int previewHeight = 0;
	if(previewDockWidget && previewDockWidget->widget())
		previewHeight = previewDockWidget->widget()->height();
	if(previewHeight <= 0)
		previewHeight = this->height() - 80;
	previewHeight = std::max(240, previewHeight);

	const int desiredWidth = std::max(
			280,
			static_cast<int>(std::lround(sourceAspect * frameBandRatio * previewHeight)) + 24);
	const int maxReasonableWidth = std::max(320, this->width() - 340);
	return std::min(desiredWidth, maxReasonableWidth);
}

void MainWindow::ApplyEmbeddedPreviewDockSizing(bool enforceCurrentWidth)
{
	if(!previewDockWidget || !previewContainerWidget || !frame_window)
		return;

	const int targetWidth = EmbeddedPreviewDockTargetWidth();
	const bool strictAspectLock = IsEmbeddedPreviewStrictAspectLockEnabled();
	if(strictAspectLock)
	{
		const int fixedContainerWidth = std::max(220, targetWidth - 16);
		const int fixedDockWidth = std::max(240, targetWidth);
		previewContainerWidget->setMinimumWidth(fixedContainerWidth);
		previewContainerWidget->setMaximumWidth(fixedContainerWidth);
		previewDockWidget->setMinimumWidth(fixedDockWidth);
		previewDockWidget->setMaximumWidth(fixedDockWidth);
	}
	else
	{
		const int recommendedMinDockWidth = std::max(
				240, std::min(targetWidth, 420));
		previewContainerWidget->setMinimumWidth(
				std::max(220, recommendedMinDockWidth - 16));
		previewContainerWidget->setMaximumWidth(QWIDGETSIZE_MAX);
		previewDockWidget->setMinimumWidth(recommendedMinDockWidth);
		previewDockWidget->setMaximumWidth(QWIDGETSIZE_MAX);
	}

	if(strictAspectLock || enforceCurrentWidth ||
			previewDockWidget->width() < targetWidth)
	{
		QList<QDockWidget*> docks;
		docks << previewDockWidget;
		QList<int> sizes;
		sizes << targetWidth;
		resizeDocks(docks, sizes, Qt::Horizontal);
	}
}

void MainWindow::DestroyPreviewWindow()
{
	if(previewDockWidget)
	{
		previewDockWidget->hide();
		delete previewDockWidget;
		previewDockWidget = NULL;
		previewContainerWidget = NULL;
		previewBetaBadgeLabel = NULL;
		frame_window = NULL;
		previewHostedInPanel = false;
		return;
	}

	if(previewHostedInPanel && previewContainerWidget)
	{
		delete previewContainerWidget;
		previewContainerWidget = NULL;
		frame_window = NULL;
		previewHostedInPanel = false;
		return;
	}

	if(frame_window)
	{
		frame_window->close();
		delete frame_window;
		frame_window = NULL;
	}
	previewHostedInPanel = false;
}

void MainWindow::SetupEmbeddedPreviewDock(const QString &sourceTitle)
{
	if(!frame_window) return;
	if(previewDockWidget) return;

	QString previewTitle = tr("Preview");
	const QString sourceName = QFileInfo(sourceTitle).fileName().trimmed();
	if(!sourceName.isEmpty())
		previewTitle = tr("Preview - %1").arg(sourceName);
	const QString betaTooltip = tr(
			"Experimentele functie: deze ingesloten preview is nog in beta. "
			"Schakel uit via Preferences als je liever het aparte previewvenster gebruikt.");

	previewDockWidget = new QDockWidget(previewTitle, this);
	previewDockWidget->setObjectName("previewDockWidgetBeta");
	previewDockWidget->setAllowedAreas(
			Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);
	previewDockWidget->setFeatures(
			QDockWidget::DockWidgetMovable |
			QDockWidget::DockWidgetFloatable);
	previewDockWidget->setToolTip(betaTooltip);
	previewContainerWidget = QWidget::createWindowContainer(
			frame_window, previewDockWidget);
	previewContainerWidget->setFocusPolicy(Qt::StrongFocus);
	previewContainerWidget->setToolTip(betaTooltip);

	QWidget *dockContent = new QWidget(previewDockWidget);
	QVBoxLayout *dockLayout = new QVBoxLayout(dockContent);
	dockLayout->setContentsMargins(6, 6, 6, 6);
	dockLayout->setSpacing(4);

	QWidget *betaHeader = new QWidget(dockContent);
	QHBoxLayout *betaHeaderLayout = new QHBoxLayout(betaHeader);
	betaHeaderLayout->setContentsMargins(0, 0, 0, 0);
	betaHeaderLayout->setSpacing(6);
	QLabel *betaLabel = new QLabel(tr("Embedded preview"), betaHeader);
	previewBetaBadgeLabel = new QLabel("BETA", betaHeader);
	betaLabel->setToolTip(betaTooltip);
	previewBetaBadgeLabel->setToolTip(betaTooltip);
	betaHeader->setToolTip(betaTooltip);
	betaHeaderLayout->addWidget(betaLabel);
	betaHeaderLayout->addStretch(1);
	betaHeaderLayout->addWidget(previewBetaBadgeLabel);

	dockLayout->addWidget(betaHeader);
	dockLayout->addWidget(previewContainerWidget, 1);
	previewDockWidget->setWidget(dockContent);
	addDockWidget(Qt::RightDockWidgetArea, previewDockWidget);
	ApplyEmbeddedPreviewDockSizing(true);
	UpdateEmbeddedPreviewBadgeAppearance();
	frame_window->show();
	previewDockWidget->show();
	ApplyEmbeddedPreviewDockSizing(false);
	SyncProgramPreviews();
}

void MainWindow::PositionPreviewWindowBesideMainWindow()
{
	if(!frame_window) return;
	if(previewDockWidget) return;
	if(previewHostedInPanel)
	{
		ApplyAeoSplitSizes();
		return;
	}
	if(!cropOnOtherScreen() && appTabs && framesnedePage
			&& appTabs->currentWidget() == framesnedePage)
	{
		SyncProgramPreviews();
		return;
	}
	const bool aeoVisible = !appTabs || !framesnedePage ||
			appTabs->currentWidget() != framesnedePage || cropOnOtherScreen();
	if(!frame_window->isVisible() && aeoVisible && !previewDockWidget)
		frame_window->show();
	if(!frame_window->isVisible()) return;
	if(applyingWindowLayout) return;

	applyingWindowLayout = true;
	ClearMainWindowWidthLimit();

	const QMargins previewMargins = frame_window->frameMargins();
	QSize previewContentSize = frame_window->size();
	if(previewContentSize.width() <= 0 || previewContentSize.height() <= 0)
		previewContentSize = QSize(640, 640);
	const double aspectRatio = std::max(0.1,
			static_cast<double>(previewContentSize.width()) /
			static_cast<double>(previewContentSize.height()));
	const int frameMarginsW = previewMargins.left() + previewMargins.right();
	const int frameMarginsH = previewMargins.top() + previewMargins.bottom();

	auto placePreviewInArea = [&](const QRect &area, bool alignLeft)
	{
		if(area.width() < 160 || area.height() < 160)
			return;

		int maxContentW = std::max(120, area.width() - frameMarginsW);
		int maxContentH = std::max(120, area.height() - frameMarginsH);
		int targetContentW = maxContentW;
		int targetContentH = std::max(120,
				static_cast<int>(std::lround(targetContentW / aspectRatio)));
		if(targetContentH > maxContentH)
		{
			targetContentH = maxContentH;
			targetContentW = std::max(120,
					static_cast<int>(std::lround(targetContentH * aspectRatio)));
		}
		targetContentW = std::min(targetContentW, maxContentW);
		targetContentH = std::min(targetContentH, maxContentH);

		if(frame_window->size() != QSize(targetContentW, targetContentH))
			frame_window->resize(targetContentW, targetContentH);

		const int targetFrameW = targetContentW + frameMarginsW;
		const int targetFrameH = targetContentH + frameMarginsH;
		int frameX = alignLeft ?
				area.left() :
				area.left() + (area.width() - targetFrameW) / 2;
		int frameY = area.top() + (area.height() - targetFrameH) / 2;

		const int contentX = frameX + previewMargins.left();
		const int contentY = frameY + previewMargins.top();
		frame_window->setPosition(contentX, contentY);
	};

	QSettings settings;
	settings.beginGroup("ui");
	QString layoutMode =
			settings.value("window-layout-mode", "").toString().toLower().trimmed();
	if(layoutMode.isEmpty())
	{
		const bool legacyDual =
				settings.value("window-layout-dual-screen", false).toBool();
		const bool legacySingle =
				settings.value("window-layout-single-fill", false).toBool();
		if(legacyDual)
			layoutMode = "dual";
		else if(legacySingle)
			layoutMode = "single";
		else
			layoutMode = "single";
	}
	const bool dualSwap =
			settings.value("window-layout-dual-swap", false).toBool();
	const int targetMonitorIndex =
			settings.value("window-layout-target-monitor", 0).toInt();
	settings.endGroup();

	const QList<QScreen*> screens = QGuiApplication::screens();
	if((layoutMode == "dual" || layoutMode == "dual-full") && screens.size() >= 2)
	{
		int mainScreenIndex = dualSwap ? 1 : 0;
		int previewScreenIndex = dualSwap ? 0 : 1;
		mainScreenIndex = std::max(0, std::min(mainScreenIndex, screens.size() - 1));
		previewScreenIndex = std::max(0, std::min(previewScreenIndex, screens.size() - 1));
		if(mainScreenIndex == previewScreenIndex)
			previewScreenIndex = (mainScreenIndex + 1) % screens.size();

		const QRect mainArea = screens.at(mainScreenIndex)->availableGeometry();
		const QRect previewArea = screens.at(previewScreenIndex)->availableGeometry();
		ClearMainWindowWidthLimit();
		if(this->geometry() != mainArea)
			this->setGeometry(mainArea);
		if(layoutMode == "dual-full")
		{
			frame_window->setScreen(screens.at(previewScreenIndex));
			frame_window->showFullScreen();
		}
		else
		{
			if(frame_window->visibility() == QWindow::FullScreen)
				frame_window->showNormal();
			placePreviewInArea(previewArea, false);
		}
		applyingWindowLayout = false;
		return;
	}
	if(frame_window->visibility() == QWindow::FullScreen)
		frame_window->showNormal();

	if(layoutMode == "split-programs" && screens.size() >= 2)
	{
		int mainScreenIndex = dualSwap ? 1 : 0;
		mainScreenIndex = std::max(0, std::min(mainScreenIndex, screens.size() - 1));
		const QRect available = screens.at(mainScreenIndex)->availableGeometry();
		const int splitGap = 10;
		const int minMainWidth = std::max(560, available.width() / 3);
		int previewFrameWidth = std::max(240, available.width() / 3);
		int mainWidth = available.width() - splitGap - previewFrameWidth;
		if(mainWidth < minMainWidth)
			mainWidth = minMainWidth;
		const QRect mainArea(available.left(), available.top(), mainWidth, available.height());
		const QRect previewArea(
				mainArea.right() + 1 + splitGap,
				available.top(),
				std::max(160, available.right() - (mainArea.right() + splitGap) + 1),
				available.height());
		PlaceMainWindowInArea(mainArea);
		const QRect placed = frameGeometry();
		const QRect fittedPreview(
				placed.right() + 1 + splitGap,
				available.top(),
				std::max(160, available.right() - (placed.right() + splitGap) + 1),
				available.height());
		placePreviewInArea(fittedPreview, false);
		applyingWindowLayout = false;
		return;
	}

	auto placeHalfScreen = [&](const QRect &available)
	{
		const int splitGap = 8;
		int mainWidth = std::max(480, (available.width() - splitGap) / 2);
		if(mainWidth + splitGap + 200 > available.width())
			mainWidth = std::max(360, available.width() - splitGap - 200);
		const QRect mainArea(
				available.left(), available.top(), mainWidth, available.height());
		const QRect previewArea(
				mainArea.right() + 1 + splitGap,
				available.top(),
				std::max(160, available.right() - (mainArea.right() + splitGap) + 1),
				available.height());
		PlaceMainWindowInArea(mainArea);
		if(frame_window->visibility() == QWindow::FullScreen)
			frame_window->showNormal();
		frame_window->show();
		const QRect placed = frameGeometry();
		const QRect fittedPreview(
				placed.right() + 1 + splitGap,
				available.top(),
				std::max(160, available.right() - (placed.right() + splitGap) + 1),
				available.height());
		placePreviewInArea(fittedPreview, false);
	};

	if((layoutMode == "single" || layoutMode == "standard") && !screens.isEmpty())
	{
		const int monitorIndex = std::max(
				0, std::min(targetMonitorIndex, screens.size() - 1));
		QScreen *targetScreen = screens.at(monitorIndex);
		if(layoutMode == "standard" && this->screen())
			targetScreen = this->screen();
		placeHalfScreen(targetScreen->availableGeometry());
		applyingWindowLayout = false;
		return;
	}

	const int gap = 12;
	const QRect mainRect = this->frameGeometry();

	QScreen *screen = this->screen();
	if(!screen) screen = QGuiApplication::primaryScreen();
	if(!screen)
	{
		applyingWindowLayout = false;
		return;
	}
	const QRect available = screen->availableGeometry();

	const int topAlignedFrameY = std::max(available.top(),
			std::min(mainRect.top(), available.bottom()));
	const int maxFrameHeightFromTop = std::max(240,
			available.bottom() - topAlignedFrameY + 1);
	int targetFrameHeight = std::min(mainRect.height(), maxFrameHeightFromTop);
	targetFrameHeight = std::max(targetFrameHeight, 240);
	int targetContentHeight = std::max(120, targetFrameHeight - frameMarginsH);
	int targetContentWidth = std::max(120,
			static_cast<int>(std::lround(targetContentHeight * aspectRatio)));
	int targetFrameWidth = targetContentWidth + frameMarginsW;

	const int rightSpace = std::max(120, available.right() - (mainRect.right() + gap) + 1);
	const int leftSpace = std::max(120, (mainRect.left() - gap) - available.left() + 1);
	bool placeRight = (rightSpace >= leftSpace);

	int availableSideWidth = placeRight ? rightSpace : leftSpace;
	if(targetFrameWidth > availableSideWidth)
	{
		targetFrameWidth = availableSideWidth;
		targetContentWidth = std::max(120, targetFrameWidth - frameMarginsW);
		targetContentHeight = std::max(120, static_cast<int>(
				std::lround(targetContentWidth / aspectRatio)));
		targetFrameHeight = targetContentHeight + frameMarginsH;
	}
	if(targetFrameHeight > maxFrameHeightFromTop)
	{
		targetFrameHeight = maxFrameHeightFromTop;
		targetContentHeight = std::max(120, targetFrameHeight - frameMarginsH);
		targetContentWidth = std::max(120, static_cast<int>(
				std::lround(targetContentHeight * aspectRatio)));
		targetFrameWidth = targetContentWidth + frameMarginsW;
	}

	if(frame_window->size() != QSize(targetContentWidth, targetContentHeight))
		frame_window->resize(targetContentWidth, targetContentHeight);

	int frameX = placeRight ? (mainRect.right() + gap) :
			(mainRect.left() - gap - targetFrameWidth);
	int frameY = topAlignedFrameY;

	if(frameX < available.left())
		frameX = available.left();
	if(frameX + targetFrameWidth > available.right())
		frameX = available.right() - targetFrameWidth + 1;

	if(frameY + targetFrameHeight > available.bottom())
		frameY = available.bottom() - targetFrameHeight + 1;
	if(frameY < available.top())
		frameY = available.top();

	// setPosition() is content-based for QWindow: compensate frame margins
	// so outer window frames end up aligned at equal height.
	const int contentX = frameX + previewMargins.left();
	const int contentY = frameY + previewMargins.top();
	frame_window->setPosition(contentX, contentY);
	applyingWindowLayout = false;
}

void MainWindow::ShowDefaultsSavedFeedback(
		QPushButton *button,
		const QString &savedText,
		const QString &statusMessage)
{
	if(ui && ui->statusBar && !statusMessage.trimmed().isEmpty())
		ui->statusBar->showMessage(statusMessage, 3500);
	if(!button) return;

	const QString originalText = button->text();
	const QString originalStyle = button->styleSheet();
	button->setText(savedText);
	button->setStyleSheet(
			"QPushButton {"
			" background-color: #dff5df;"
			" border: 1px solid #7fbd7f;"
			" font-weight: 600;"
			"}");
	QTimer::singleShot(1400, button, [button, originalText, originalStyle]()
	{
		if(!button) return;
		button->setText(originalText);
		button->setStyleSheet(originalStyle);
	});
}

void MainWindow::SaveDefaultsSoundtrack()
{
	QSettings settings;

	if(!scan.inFile.IsReady()) return;

	double w = scan.inFile.Width();
	double h = scan.inFile.Height();

	settings.beginGroup("soundtrack");
	settings.setValue("bounds/left", ui->leftSpinBox->value()/w);
	settings.setValue("bounds/right", ui->rightSpinBox->value()/w);
	settings.setValue("bounds/use", ui->OverlapSoundtrackCheckBox->isChecked());
	settings.setValue("pixbounds/left", ui->leftPixSpinBox->value()/w);
	settings.setValue("pixbounds/right", ui->rightPixSpinBox->value()/w);
	settings.setValue("pixbounds/use", ui->OverlapPixCheckBox->isChecked());
	settings.setValue("pixbounds/left-search", ui->leftPixSearchSlider->value());
	settings.setValue("framepitch/start", ui->framepitchstartSlider->value()/h);
	settings.setValue("framepitch/end", ui->FramePitchendSlider->value()/h);
	settings.setValue("videoframe/top", ui->videoFrameTopSlider->value()/1000.0);
	settings.setValue("videoframe/bottom", ui->videoFrameBottomSlider->value()/1000.0);
	settings.setValue("video/stable-crop", ui->videoStableCropCheckBox->isChecked());
	settings.setValue("video/drift-sensitivity", ui->videoDriftSensitivitySlider->value());
	settings.setValue("video/stabilization-method", stabilizationMethod);
	settings.setValue("video/horizontal-picture-stabilize",
			ui->horizontalPictureStabilizationCheckBox->isChecked());
	settings.setValue("video/horizontal-picture-stabilize-strength",
			ui->horizontalPictureStabilizationStrengthSlider->value());
	settings.setValue("video/horizontal-picture-stabilize-max-shift",
			ui->horizontalPictureStabilizationMaxShiftSpinBox->value());
	settings.setValue("video/perforation-aware-stabilize",
			ui->perforationAwareStabilizationCheckBox->isChecked());
	settings.setValue("video/perforation-polarity",
			ui->perforationPolarityComboBox->currentIndex());
	settings.setValue("video/vertical-perforation-lock",
			ui->verticalPerforationLockCheckBox->isChecked());
	settings.setValue("video/vertical-perforation-max-shift",
			ui->verticalPerforationMaxShiftSpinBox->value());
	settings.setValue("overlap/radius", ui->overlapSlider->value());
	settings.setValue("overlap/lock", ui->HeightCalculateBtn->isChecked());
	settings.setValue("isstereo", ui->monostereo_PD->currentIndex());
	settings.endGroup();
	settings.sync();
}

void MainWindow::SaveDefaultsImage()
{
	CaptureImageProcTargetFromControls(ActiveImageProcTarget());
	const ImageProcTargetValues &values = ActiveImageProcTarget();
	QSettings settings;
	settings.beginGroup(imageProcTargetMode == 0 ? "image" : "image-picture");
	settings.setValue("lift", values.lift);
	settings.setValue("gamma", values.gamma);
	settings.setValue("gain", values.gain);
	settings.setValue("red-balance", values.red);
	settings.setValue("green-balance", values.green);
	settings.setValue("blue-balance", values.blue);
	settings.setValue("s-curve", values.threshold);
	settings.setValue("s-curve-on", values.thresholdOn);
	settings.setValue("blur-sharp", values.blur);
	settings.setValue("negative", values.negative);
	settings.setValue("desaturate", values.desaturate);
	settings.setValue("brightness", values.brightness);
	settings.setValue("contrast", values.contrast);
	settings.setValue("shadow-red", values.shadowRed);
	settings.setValue("shadow-green", values.shadowGreen);
	settings.setValue("shadow-blue", values.shadowBlue);
	settings.endGroup();
	SaveImageProcTargets();
	settings.sync();
}

void MainWindow::SaveDefaultsAudio()
{
	QSettings settings;

	settings.beginGroup("extraction");
	settings.setValue("audio-quality-preset",
			ui->audioQualityPresetComboBox->currentIndex());
	settings.setValue("audio-only-quality-preset",
			ui->audioOnlyQualityPresetComboBox->currentIndex());
	settings.setValue("sampling-rate", ui->filerate_PD->currentText());
	settings.setValue("bit-depth", ui->bitDepthComboBox->currentText());
	settings.setValue("time-code-advance", ui->advance_CB->currentText());
	settings.setValue("sidecar", ui->xmlSidecarComboBox->currentText());
	settings.setValue("output-audio-file", ui->audioOutputFilenameEdit->text());
	settings.setValue("output-audio-enabled", AudioOutputEnabled());
	settings.setValue("output-video-enabled", ui->outputVideoCheckBox->isChecked());
	settings.setValue("output-video-file", ui->videoOutputFilenameEdit->text());
	settings.setValue("output-name-template", ui->outputFilenameTemplateEdit->text());
	settings.setValue("output-conflict-mode", ui->outputConflictModeComboBox->currentIndex());
	settings.setValue("output-open-folder", ui->outputOpenFolderCheckBox->isChecked());
	settings.setValue("video-av-offset", ui->videoAvOffsetCheckBox->isChecked());
	settings.setValue("video-flip-h", ui->outputFlipHorizontalCheckBox->isChecked());
	settings.setValue("video-flip-v", ui->outputFlipVerticalCheckBox->isChecked());
	settings.setValue("video-rotation-index", ui->outputRotationComboBox->currentIndex());
	settings.endGroup();
	settings.sync();
}

void MainWindow::LoadDefaults()
{
	QSettings settings;
	int intv;
	double doublev;

	if(!scan.inFile.IsReady()) return;

	int w = scan.inFile.Width();
	int h = scan.inFile.Height();

	// Soundtrack Settings
	settings.beginGroup("soundtrack");

	intv = int(settings.value("bounds/left",0).toDouble() * w + 0.5);
	ui->leftSpinBox->setValue(intv);
	ui->leftSlider->setValue(intv);
	intv = int(settings.value("bounds/right",0).toDouble() * w + 0.5);
	ui->rightSpinBox->setValue(intv);
	ui->rightSlider->setValue(intv);
	ui->OverlapSoundtrackCheckBox->setChecked(
			settings.value("bounds/use",true).toBool());

	intv = int(settings.value("pixbounds/left",0.475).toDouble() * w + 0.5);
	ui->leftPixSpinBox->setValue(intv);
	ui->leftPixSlider->setValue(intv);
	intv = int(settings.value("pixbounds/right",0.525).toDouble() * w + 0.5);
	ui->rightPixSpinBox->setValue(intv);
	ui->rightPixSlider->setValue(intv);
	ui->OverlapPixCheckBox->setChecked(
			settings.value("pixbounds/use", false).toBool());
	ui->leftPixSearchSlider->setValue(
			settings.value("pixbounds/left-search", 60).toInt());
	on_OverlapPixCheckBox_clicked(ui->OverlapPixCheckBox->isChecked());

	intv = int(settings.value("framepitch/start", 0.1).toDouble() * h + 0.5);
	ui->framepitchstartSlider->setValue(intv);
	ui->framepitchstartLabel->setText(QString::number(intv/1000.f,'f',3));
	intv = int(settings.value("framepitch/end", 0.1).toDouble() * h + 0.5);
	ui->FramePitchendSlider->setValue(intv);
	ui->framePitchLabel->setText(QString::number(intv/1000.f,'f',3));

	intv = int(settings.value("videoframe/top", 0.1).toDouble() * 1000 + 0.5);
	ui->videoFrameTopSlider->setValue(intv);
	intv = int(settings.value("videoframe/bottom", 0.1).toDouble() * 1000 + 0.5);
	ui->videoFrameBottomSlider->setValue(intv);
	NormalizeVideoCropControls(true);
	UpdateVideoCropLabels();
	ui->videoStableCropCheckBox->setChecked(
			settings.value("video/stable-crop", true).toBool());
	intv = settings.value("video/drift-sensitivity", 100).toInt();
	ui->videoDriftSensitivitySlider->setValue(intv);
	stabilizationMethod = ClampRangeInt(
			settings.value("video/stabilization-method", 0).toInt(), 0, 1);
	if(stabilizationMethodCombo)
		stabilizationMethodCombo->setCurrentIndex(stabilizationMethod);
	ui->horizontalPictureStabilizationCheckBox->setChecked(
			settings.value("video/horizontal-picture-stabilize", false).toBool());
	ui->horizontalPictureStabilizationStrengthSlider->setValue(
			settings.value("video/horizontal-picture-stabilize-strength", 100).toInt());
	ui->horizontalPictureStabilizationMaxShiftSpinBox->setValue(
			settings.value("video/horizontal-picture-stabilize-max-shift", 80).toInt());
	ui->perforationAwareStabilizationCheckBox->setChecked(
			settings.value("video/perforation-aware-stabilize", false).toBool());
	ui->perforationPolarityComboBox->setCurrentIndex(ClampRangeInt(
			settings.value("video/perforation-polarity",
					PERFORATION_POLARITY_AUTO).toInt(),
			PERFORATION_POLARITY_AUTO,
			PERFORATION_POLARITY_BLACK_ON_WHITE));
	ui->verticalPerforationLockCheckBox->setChecked(
			settings.value("video/vertical-perforation-lock", false).toBool());
	ui->verticalPerforationMaxShiftSpinBox->setValue(
			settings.value("video/vertical-perforation-max-shift", 80).toInt());
	UpdateVideoStabilizationControls();
	UpdateHorizontalPictureStabilizationControls();

	intv = settings.value("overlap/radius",5).toInt();
	ui->overlapSlider->setValue(intv);
	ui->overlap_label->setText(QString::number(intv/100.f,'f',2));

	ui->HeightCalculateBtn->setChecked(settings.value("overlap/lock").toBool());
	ui->monostereo_PD->setCurrentIndex(settings.value("isstereo",0).toInt());

	settings.endGroup();

	// image processing settings
	// Slider changes must not copy the soundtrack defaults into the picture look.
	imageProcTargetSwitchLock = true;
	settings.beginGroup("image");

	intv = settings.value("lift",0).toInt();
	ui->liftSlider->setValue(intv);
	ui->liftLabel->setText(QString::number(intv/100.f,'f',2));

	intv = settings.value("gamma",100).toInt();
	ui->gammaSlider->setValue(intv);
	ui->gammaLabel->setText(QString::number(intv/100.f,'f',2));

	intv = settings.value("gain", 100).toInt();
	ui->gainSlider->setValue(intv);
	ui->gainLabel->setText(QString::number(intv/100.f,'f',2));

	intv = settings.value("red-balance", 100).toInt();
	ui->redBalanceSlider->setValue(intv);
	ui->redBalanceLabel->setText(QString::number(intv/100.f,'f',2));

	intv = settings.value("green-balance", 100).toInt();
	ui->greenBalanceSlider->setValue(intv);
	ui->greenBalanceLabel->setText(QString::number(intv/100.f,'f',2));

	intv = settings.value("blue-balance", 100).toInt();
	ui->blueBalanceSlider->setValue(intv);
	ui->blueBalanceLabel->setText(QString::number(intv/100.f,'f',2));

	intv = settings.value("s-curve",300).toInt();
	ui->thresholdSlider->setValue(intv);
	ui->threshLabel->setText(QString::number(intv/100.f,'f',2));

	ui->threshBox->setChecked(settings.value("s-curve-on",false).toBool());

	intv = settings.value("blur-sharp", 0).toInt();
	ui->blurSlider->setValue(intv);
	ui->blurLabel->setText(QString::number(intv/100.f,'f',2));

	ui->negBox->setChecked(settings.value("negative",false).toBool());
	ui->desatBox->setChecked(settings.value("desaturate",false).toBool());
	if(imageBrightnessSlider)
	{
		imageBrightnessSlider->setValue(
				settings.value("brightness", 0).toInt());
	}
	if(imageContrastSlider)
	{
		imageContrastSlider->setValue(
				settings.value("contrast", 100).toInt());
	}
	settings.endGroup();
	LoadImageProcTargets(true);
	imageProcTargetSwitchLock = false;
	ApplyImageProcTargetToControls(ActiveImageProcTarget());

	// extraction/export parameters

	settings.beginGroup("extraction");
	QString txt;

	txt = settings.value("sampling-rate").toString();
	intv = ui->filerate_PD->findText(txt, Qt::MatchFixedString);
	if(intv != -1) ui->filerate_PD->setCurrentIndex(intv);

	txt = settings.value("bit-depth").toString();
	intv = ui->bitDepthComboBox->findText(txt, Qt::MatchFixedString);
	if(intv != -1) ui->bitDepthComboBox->setCurrentIndex(intv);

	txt = settings.value("time-code-advance").toString();
	intv = ui->advance_CB->findText(txt, Qt::MatchFixedString);
	if(intv != -1) ui->advance_CB->setCurrentIndex(intv);

	txt = settings.value("sidecar").toString();
	intv = ui->xmlSidecarComboBox->findText(txt, Qt::MatchFixedString);
	if(intv != -1) ui->xmlSidecarComboBox->setCurrentIndex(intv);

	ui->audioOutputFilenameEdit->setText(
			settings.value("output-audio-file", "").toString());
	if(ui->outputAudioCheckBox)
		ui->outputAudioCheckBox->setChecked(
				settings.value("output-audio-enabled", true).toBool());
	ui->outputVideoCheckBox->setChecked(
			settings.value("output-video-enabled", false).toBool());
	ui->videoOutputFilenameEdit->setText(
			settings.value("output-video-file", "").toString());
	ui->outputFilenameTemplateEdit->setText(
			settings.value("output-name-template", "{source}_{datetime}").toString());
	outputConflictMode = ClampRangeInt(
			settings.value("output-conflict-mode", 0).toInt(), 0, 1);
	ui->outputConflictModeComboBox->setCurrentIndex(outputConflictMode);
	outputOpenFolderAfterExport = settings.value("output-open-folder", false).toBool();
	ui->outputOpenFolderCheckBox->setChecked(outputOpenFolderAfterExport);
	autoCleanupTempFilesEnabled =
			settings.value("output-auto-cleanup-temp", true).toBool();
	ui->outputAutoCleanupTempCheckBox->setChecked(autoCleanupTempFilesEnabled);
	exportReportMode = ClampRangeInt(
			settings.value("output-export-report-mode", EXPORT_REPORT_OFF).toInt(),
			EXPORT_REPORT_OFF, EXPORT_REPORT_BOTH);
	ui->outputExportReportModeComboBox->setCurrentIndex(exportReportMode);
	queueBatchReportMode = ClampRangeInt(
			settings.value("queue-batch-report-mode", QUEUE_BATCH_REPORT_OFF).toInt(),
			QUEUE_BATCH_REPORT_OFF, QUEUE_BATCH_REPORT_BOTH);
	ui->queueBatchReportModeComboBox->setCurrentIndex(queueBatchReportMode);
	ui->videoAvOffsetCheckBox->setChecked(
			settings.value("video-av-offset", true).toBool());
	ui->outputFlipHorizontalCheckBox->setChecked(
			settings.value("video-flip-h", false).toBool());
	ui->outputFlipVerticalCheckBox->setChecked(
			settings.value("video-flip-v", false).toBool());
	ui->outputRotationComboBox->setCurrentIndex(ClampRangeInt(
			settings.value("video-rotation-index", 0).toInt(), 0, 3));

	const bool hasAudioOnlyPreset = settings.contains("audio-only-quality-preset");
	const bool hasAudioPreset = settings.contains("audio-quality-preset");

	audioOnlyQualityPresetSyncLock = true;
	audioQualityPresetSyncLock = true;

	if(hasAudioOnlyPreset)
	{
		intv = ClampRangeInt(
				settings.value("audio-only-quality-preset",
						AUDIO_QUALITY_PRESET_CUSTOM).toInt(),
				AUDIO_QUALITY_PRESET_COMPACT,
				AUDIO_QUALITY_PRESET_CUSTOM);
		ui->audioOnlyQualityPresetComboBox->setCurrentIndex(intv);
	}

	if(hasAudioPreset)
	{
		intv = ClampRangeInt(
				settings.value("audio-quality-preset",
						AUDIO_QUALITY_PRESET_CUSTOM).toInt(),
				AUDIO_QUALITY_PRESET_COMPACT,
				AUDIO_QUALITY_PRESET_CUSTOM);
		ui->audioQualityPresetComboBox->setCurrentIndex(intv);
	}

	audioQualityPresetSyncLock = false;
	audioOnlyQualityPresetSyncLock = false;

	if(!hasAudioOnlyPreset)
		UpdateAudioOnlyQualityPresetFromControls();
	if(!hasAudioPreset)
		UpdateAudioQualityPresetFromControls();

	settings.endGroup();
	UpdateExtractOutputControls();
	ApplyVideoContainerExtensionToOutputFilename();

}

void MainWindow::LicenseAgreement()
{
	QFile licFile(":/LICENSE.txt");

	if(!licFile.open(QIODevice::ReadOnly))
	{
		exit(1);
	}
	QTextStream licStream(&licFile);
    QString lic = licStream.readAll();
	licFile.close();

    QDialog msg(this);
    QLabel *label;
    msg.setWindowTitle(tr("License Agreement"));
    msg.setStyleSheet(
            "QDialog { background-color: #d0d0d0; color: #1f1f1f; }"
            "QTextEdit { background-color: #ececec; color: #1f1f1f; "
                    "border: 1px solid #8a8a8a; selection-background-color: #b9d6ff; }"
            "QLabel { background: transparent; color: #1f1f1f; }"
            "QPushButton { background-color: #e0e0e0; color: #1f1f1f; "
                    "border: 1px solid #8a8a8a; padding: 4px 10px; }"
            "QPushButton:hover { background-color: #ebebeb; }"
            "QDialogButtonBox { background: transparent; }");
    QVBoxLayout vbox(&msg);
    label = new QLabel("<b>License Agreement</b>");
    vbox.addWidget(label,0,Qt::AlignCenter);
    label = new QLabel("Copyright (c) 2024 South Carolina Research Foundation");
    vbox.addWidget(label,0,Qt::AlignLeft);
    label = new QLabel("All Rights Reserved");
    vbox.addWidget(label,0,Qt::AlignLeft);

    QTextEdit *text = new QTextEdit();
    text->setText(lic);
    text->setReadOnly(true);
    QFontMetrics fm = text->fontMetrics();
    int w = fm.averageCharWidth();
    text->setMinimumWidth(w*80);
    vbox.addWidget(text,1);

    QDialogButtonBox *buttonBox =
        new QDialogButtonBox(QDialogButtonBox::Cancel);
    QPushButton *acceptButton = new QPushButton("Accept License");
    buttonBox->addButton(acceptButton, QDialogButtonBox::AcceptRole);
    QObject::connect(buttonBox, SIGNAL(accepted()), &msg, SLOT(accept()));
    QObject::connect(buttonBox, SIGNAL(rejected()), &msg, SLOT(reject()));

    vbox.addWidget(buttonBox);

    int ret = msg.exec();

    if(ret != QMessageBox::Accepted) exit(0);

	QSettings settings;
	settings.setValue("license",APP_VERSION);

	return;
}

void MainWindow::Render_Frame()
{
	if (frame_window!=NULL)
	{
		frame_window->renderNow();
	}
}

ExtractedSound MainWindow::ExtractionParamsFromGUI()
{
	ExtractedSound params;

	params.useBounds = ui->OverlapSoundtrackCheckBox->isChecked();
	params.usePixBounds = ui->OverlapPixCheckBox->isChecked();
	if(!params.usePixBounds) params.useBounds = true;

	if(params.useBounds)
	{
		params.bounds[0] = ui->leftSpinBox->value();
		params.bounds[1] = ui->rightSpinBox->value();
	}
	if(params.usePixBounds)
	{
		params.pixBounds[0] = ui->leftPixSpinBox->value();
		params.pixBounds[1] = ui->rightPixSpinBox->value();
	}
	params.leftPixSearchSize = ui->leftPixSearchSlider->value();

	params.framePitch[0] = ui->framepitchstartSlider->value();
	params.framePitch[1] = ui->FramePitchendSlider->value();
	params.videoFrameCrop[0] = ui->videoFrameTopSlider->value();
	params.videoFrameCrop[1] = ui->videoFrameBottomSlider->value();
	params.videoStableCrop = ui->videoStableCropCheckBox->isChecked();
	params.videoDriftSensitivity = ui->videoDriftSensitivitySlider->value();
	params.horizontalPictureStabilize =
			ui->horizontalPictureStabilizationCheckBox->isChecked();
	params.horizontalPictureStabilizeStrength =
			ui->horizontalPictureStabilizationStrengthSlider->value();
	params.horizontalPictureStabilizeMaxShift =
			ui->horizontalPictureStabilizationMaxShiftSpinBox->value();
	params.perforationAwareStabilize =
			ui->perforationAwareStabilizationCheckBox->isChecked();
	params.perforationPolarityMode = ClampRangeInt(
			ui->perforationPolarityComboBox->currentIndex(),
			PERFORATION_POLARITY_AUTO,
			PERFORATION_POLARITY_BLACK_ON_WHITE);
	params.verticalPerforationLock =
			ui->verticalPerforationLockCheckBox->isChecked();
	params.verticalPerforationMaxShift =
			ui->verticalPerforationMaxShiftSpinBox->value();

	params.frameIn = ui->frameInSpinBox->value();
	params.frameOut = ui->frameOutSpinBox->value();

	params.gamma = ui->gammaSlider->value();
	params.gain = ui->gainSlider->value();
	params.redBalance = ui->redBalanceSlider->value();
	params.greenBalance = ui->greenBalanceSlider->value();
	params.blueBalance = ui->blueBalanceSlider->value();

	params.useSCurve = ui->threshBox->isChecked();
	if(params.useSCurve) params.sCurve = ui->thresholdSlider->value();

	params.overlap = ui->overlapSlider->value();
	params.lift = ui->liftSlider->value();
	params.blur = ui->blurSlider->value();

	switch(ui->filmrate_PD->currentIndex())
	{
	case 0: params.fpsType = FPS_NTSC; break;
	case 1: params.fpsType = FPS_24; break;
	case 2: params.fpsType = FPS_25; break;
	}

	params.makeNegative = ui->negBox->isChecked();
	params.makeGray = ui->desatBox->isChecked();

    params.rot_angle=ui->degreeSpinBox->value();
    params.applyRotation=ui->rotateCheckbox->isChecked();
	return params;
}

//-----------------------------------------------------------------------------
// ExtractionParametersToGUI
// Copy values from the ExtractedSound params to the GUI controls
void MainWindow::ExtractionParametersToGUI(const ExtractedSound &params)
{
	ui->OverlapSoundtrackCheckBox->setChecked(params.useBounds);
	ui->OverlapPixCheckBox->setChecked(params.usePixBounds);
	on_OverlapPixCheckBox_clicked(ui->OverlapPixCheckBox->isChecked());

	if(params.useBounds)
	{
		ui->leftSpinBox->setValue(params.bounds[0]);
		ui->leftSlider->setValue(params.bounds[0]);
		ui->rightSpinBox->setValue(params.bounds[1]);
		ui->rightSlider->setValue(params.bounds[1]);
	}

	if(params.usePixBounds)
	{
		ui->leftPixSpinBox->setValue(params.pixBounds[0]);
		ui->leftPixSlider->setValue(params.pixBounds[0]);
		ui->rightPixSpinBox->setValue(params.pixBounds[1]);
		ui->rightPixSlider->setValue(params.pixBounds[1]);
	}
	ui->leftPixSearchSlider->setValue(params.leftPixSearchSize);

	ui->FramePitchendSlider->setValue(params.framePitch[1]);
	ui->framePitchLabel->setText(
				QString::number(params.framePitch[1]/1e3,'f',3));
	ui->framepitchstartSlider->setValue(params.framePitch[0]);
	ui->framepitchstartLabel->setText(
				QString::number(params.framePitch[0]/1e3,'f',3));
	ui->videoFrameTopSlider->setValue(params.videoFrameCrop[0]);
	ui->videoFrameBottomSlider->setValue(params.videoFrameCrop[1]);
	NormalizeVideoCropControls(true);
	UpdateVideoCropLabels();
	ui->videoStableCropCheckBox->setChecked(params.videoStableCrop);
	ui->videoDriftSensitivitySlider->setValue(params.videoDriftSensitivity);
	UpdateVideoStabilizationControls();
	ui->horizontalPictureStabilizationCheckBox->setChecked(
			params.horizontalPictureStabilize);
	ui->horizontalPictureStabilizationStrengthSlider->setValue(
			params.horizontalPictureStabilizeStrength);
	ui->horizontalPictureStabilizationMaxShiftSpinBox->setValue(
			params.horizontalPictureStabilizeMaxShift);
	ui->perforationAwareStabilizationCheckBox->setChecked(
			params.perforationAwareStabilize);
	ui->perforationPolarityComboBox->setCurrentIndex(ClampRangeInt(
			params.perforationPolarityMode,
			PERFORATION_POLARITY_AUTO,
			PERFORATION_POLARITY_BLACK_ON_WHITE));
	ui->verticalPerforationLockCheckBox->setChecked(
			params.verticalPerforationLock);
	ui->verticalPerforationMaxShiftSpinBox->setValue(
			params.verticalPerforationMaxShift);
	UpdateHorizontalPictureStabilizationControls();

	ui->maxFrequencyLabel->setText(
				QString("%1").arg(float(this->MaxFrequency())/1000.0));

	ui->frameInSpinBox->setValue(params.frameIn);
	ui->frameOutSpinBox->setValue(params.frameOut);

	ui->gammaSlider->setValue(params.gamma);
	ui->gainSlider->setValue(params.gain);
	ui->redBalanceSlider->setValue(params.redBalance);
	ui->greenBalanceSlider->setValue(params.greenBalance);
	ui->blueBalanceSlider->setValue(params.blueBalance);

	ui->threshBox->setChecked(params.useSCurve);
	if(params.useSCurve)
		ui->thresholdSlider->setValue(params.sCurve);

	ui->overlapSlider->setValue(params.overlap);
	ui->liftSlider->setValue(params.lift);
	ui->blurSlider->setValue(params.blur);

	switch(params.fpsType)
	{
	case FPS_NTSC: ui->filmrate_PD->setCurrentIndex(0); break;
	case FPS_24: ui->filmrate_PD->setCurrentIndex(1); break;
	case FPS_25: ui->filmrate_PD->setCurrentIndex(2); break;
	}

	ui->negBox->setChecked(params.makeNegative);
	ui->desatBox->setChecked(params.makeGray);

    ui->degreeSpinBox->setValue(params.rot_angle);
     ui->rotateCheckbox->setChecked(params.applyRotation);
	GPU_Params_Update(1);
}

//-----------------------------------------------------------------------------
// GUI_Params_Update
// Copy values from the GPU settings in frame_window to the GUI controls
void MainWindow::GUI_Params_Update()
{
	// prevent a loop-back from GPU_Params_Update
	if(paramCopyLock) return;
	paramCopyLock = true;

	// If the OpenGL window isn't ready with a scan, skip the update
	if (frame_window!=NULL && this->scan.inFile.IsReady())
	{
		ui->leftSpinBox->setValue(
				frame_window->bounds[0] * this->scan.inFile.Width());
		ui->leftSlider->setValue(
				frame_window->bounds[0] * this->scan.inFile.Width());
		ui->rightSpinBox->setValue(
				frame_window->bounds[1] * this->scan.inFile.Width());
		ui->rightSlider->setValue(
				frame_window->bounds[1] * this->scan.inFile.Width());

		ui->leftPixSpinBox->setValue(
				frame_window->pixbounds[0] * this->scan.inFile.Width());
		ui->leftPixSlider->setValue(
				frame_window->pixbounds[0] * this->scan.inFile.Width());
		ui->rightPixSpinBox->setValue(
				frame_window->pixbounds[1] * this->scan.inFile.Width());
		ui->rightPixSlider->setValue(
				frame_window->pixbounds[1] * this->scan.inFile.Width());

		ui->FramePitchendSlider->setValue(
				frame_window->overlap[2] * 1000.0f);
		ui->framePitchLabel->setText(
				QString::number(frame_window->overlap[2],'f',3));
		ui->framepitchstartSlider->setValue(frame_window->overlap[3]*1000.0f);
		ui->framepitchstartLabel->setText(
				QString::number(frame_window->overlap[3],'f',3));
		ui->maxFrequencyLabel->setText(
				QString("%1").arg(float(this->MaxFrequency())/1000.0));
	}

	// release the lock
	paramCopyLock = false;
}

//-----------------------------------------------------------------------------
// GPU_Params_Update
// Copy values from the GUI controls to the GPU settings in frame_window
void MainWindow::GPU_Params_Update(bool renderyes)
{
	// prevent a loop-back from GUI_Params_Update
	if(paramCopyLock) return;
	paramCopyLock = true;

	// If the OpenGL window isn't ready with a scan, skip the update
	if (frame_window!=NULL && this->scan.inFile.IsReady())
	{
		frame_window->bounds[0] =
				ui->leftSpinBox->value()/float(this->scan.inFile.Width());
		frame_window->bounds[1] =
				ui->rightSpinBox->value()/float(this->scan.inFile.Width());

		frame_window->pixbounds[0] =
				ui->leftPixSpinBox->value()/float(this->scan.inFile.Width());
		frame_window->pixbounds[1] =
				ui->rightPixSpinBox->value()/float(this->scan.inFile.Width());
		{
			const int imageW = std::max(
					1, static_cast<int>(this->scan.inFile.Width()));
			int left = std::max(
					0, std::min(imageW - 1, ui->leftPixSpinBox->value()));
			int right = std::max(
					0, std::min(imageW - 1, ui->rightPixSpinBox->value()));
			if(right < left) std::swap(left, right);
			const int configuredRadius = std::max(
					4, ui->leftPixSearchSlider->value());
			const int leftSearchRadius = std::min(
					std::max(4, configuredRadius),
					std::max(4, right - left - 2));
			const int searchStart = std::max(left + 1, left - leftSearchRadius);
			const int searchEnd = std::min(right - 1, left + leftSearchRadius);
			frame_window->left_pix_search_bounds[0] =
					searchStart / float(imageW);
			frame_window->left_pix_search_bounds[1] =
					searchEnd / float(imageW);
		}

		frame_window->overlap[0] = TRANSSLIDER_VALUE/10000.0f;
		frame_window->overlap[1] = ui->overlapSlider->value()/100.0f;
		frame_window->overlap[2] = ui->FramePitchendSlider->value()/1000.0f;
		frame_window->overlap[3] = ui->framepitchstartSlider->value()/1000.0f;
		frame_window->video_crop[0] =
				ui->videoFrameTopSlider->value()/1000.0f;
		frame_window->video_crop[1] =
				ui->videoFrameBottomSlider->value()/1000.0f;
		ui->maxFrequencyLabel->setText(
				QString("%1").arg(float(this->MaxFrequency())/1000.0));

		if(!imageProcTargetsLoaded)
			CaptureImageProcTargetFromControls(imageProcOptical);
		else if(!imageProcTargetSwitchLock)
			CaptureImageProcTargetFromControls(ActiveImageProcTarget());
		auto pushLook = [](const ImageProcTargetValues &values,
				float &lift, float &gamma, float &gain,
				float &toneBrightness, float &toneContrast,
				float &red, float &green, float &blue,
				float &shadowRed, float &shadowGreen, float &shadowBlue,
				float &blur, float &threshold,
				bool &threshOn, bool &negativeOn, bool &desaturateOn)
		{
			lift = values.lift / 100.0f;
			gamma = values.gamma / 100.0f;
			gain = values.gain / 100.0f;
			toneBrightness = values.brightness / 200.0f;
			toneContrast = std::max(0.25f, values.contrast / 100.0f);
			red = values.red / 100.0f;
			green = values.green / 100.0f;
			blue = values.blue / 100.0f;
			shadowRed = values.shadowRed / 100.0f;
			shadowGreen = values.shadowGreen / 100.0f;
			shadowBlue = values.shadowBlue / 100.0f;
			blur = values.blur / 100.0f;
			threshold = values.threshold / 100.0f;
			threshOn = values.thresholdOn;
			negativeOn = values.negative;
			desaturateOn = values.desaturate;
		};
		pushLook(imageProcOptical,
				frame_window->lift, frame_window->gamma, frame_window->gain,
				frame_window->tone_brightness, frame_window->tone_contrast,
				frame_window->red_balance, frame_window->green_balance,
				frame_window->blue_balance,
				frame_window->shadow_red, frame_window->shadow_green,
				frame_window->shadow_blue,
				frame_window->blur, frame_window->threshold,
				frame_window->thresh, frame_window->negative,
				frame_window->desaturate);
		pushLook(imageProcPicture,
				frame_window->picture_lift, frame_window->picture_gamma,
				frame_window->picture_gain,
				frame_window->picture_tone_brightness,
				frame_window->picture_tone_contrast,
				frame_window->picture_red_balance,
				frame_window->picture_green_balance,
				frame_window->picture_blue_balance,
				frame_window->picture_shadow_red,
				frame_window->picture_shadow_green,
				frame_window->picture_shadow_blue,
				frame_window->picture_blur, frame_window->picture_threshold,
				frame_window->picture_thresh, frame_window->picture_negative,
				frame_window->picture_desaturate);
		frame_window->trackonly = ui->actionShow_Soundtrack_Only->isChecked();
		frame_window->overlapshow = ui->actionShow_Overlap->isChecked();
		frame_window->showAutoDetectLine =
				ui->showAutoDetectLineCheckBox->isChecked();

        if(ui->rotateCheckbox->isChecked())
            frame_window->rot_angle = ui->degreeSpinBox->value();
        else
            frame_window->rot_angle = 0.0f;

		// Note: if none are checked, we still use the soundtrack (target=1)
		if(ui->OverlapPixCheckBox->isChecked())
		{
			if(ui->OverlapSoundtrackCheckBox->isChecked())
				frame_window->overlap_target = 2.0;
			else
				frame_window->overlap_target = 1.0;
		}
		else
			frame_window->overlap_target = 0.0;

		if (ui->actionWaveform_Zoom->isChecked())
			frame_window->WFMzoom=10.0f;
		else
			frame_window->WFMzoom=1.0f;

		if (renderyes)
			frame_window->renderNow();
	}

	// release the lock
	paramCopyLock = false;
}

//-----------------------------------------------------------------------------
bool MainWindow::PreviewHiddenForCrop() const
{
	if(previewHiddenForCrop)
		return true;
	return !cropOnOtherScreen() && appTabs && framesnedePage
			&& appTabs->currentWidget() == framesnedePage;
}

bool MainWindow::Load_Frame_Texture(int frame_num)
{
	if (frame_window==NULL) return false;

	if(!frame_window->isExposed())
	{
		if(PreviewHiddenForCrop())
		{
			Log() << "Frame window hidden for Frame crop. Loading without raising it.\n";
			if(!frame_window->ensureContext())
			{
				pendingHiddenFrameLoad = frame_num;
				Log() << "Frame window context is not ready while Frame crop is open.\n";
				return false;
			}
		}
		else
		{
			Log() << "Frame window not exposed. Attempting to raise.\n";

			frame_window->raise();
			frame_window->showNormal();
			frame_window->setWindowState(Qt::WindowActive);
			//qApp->setActiveWindow(frame_window);

			qApp->processEvents();

			while (!frame_window->isExposed())
			{
				Log() << "Frame window still not exposed. Asking for user help.\n";
				int raise = QMessageBox::question(this, "Select image Window",
						"The image window is obscured. Please move it to the front.",
						QMessageBox::Ok | QMessageBox::Cancel,
						QMessageBox::Ok);

				if(raise == QMessageBox::Cancel)
				{
					Log() << "User cancelled (could not raise window?)\n";
					LogClose();
					return false;
				}
			}
		}
	}

	try
	{
		traceCurrentOperation = "Retrieving scan image";
		currentFrameTexture = this->scan.inFile.GetFrameImage(
				this->scan.inFile.FirstFrame()+frame_num, currentFrameTexture);
		traceCurrentOperation = "Applying horizontal picture-strip stabilization";
		ApplyHorizontalPictureStabilizationForFrame(frame_num);
	}
	catch(std::exception &e)
	{
		traceCurrentOperation = "";
		if(ui && ui->statusBar)
			ui->statusBar->showMessage(
					tr("Frame %1 kon niet worden gelezen: %2")
						.arg(this->scan.inFile.FirstFrame()+frame_num)
						.arg(e.what()),
					6000);
		return false;
	}
	traceCurrentOperation = "Loading scan into texture";
	if(!frame_window->isExposed() && !frame_window->ensureContext())
	{
		pendingHiddenFrameLoad = frame_num;
		return false;
	}
	frame_window->load_frame_texture(currentFrameTexture);

	/*
	traceCurrentOperation = "Freeing texture buffer";
	if (frameTex)
		delete frameTex;
	*/

	traceCurrentOperation = "GL render";
	if(frame_window->isExposed())
		frame_window->renderNow();
	else
		pendingHiddenFrameLoad = frame_num;
	traceCurrentOperation = "";

	// record frame in static variable for debugging/restarting from error:
	lastFrameLoad = frame_num;
	if(!frame_window->is_rendering && !suppressFrameAutoOptimizeDuringExtraction)
		ApplyAutoOptimizationToFrameControls(false);
	else
		UpdateAutoOptimizationControls();

	return true;
}

int MainWindow::MaxFrequency() const
{
	if(!this->frame_window) return -1;
	if(!this->scan.inFile.IsReady()) return -1;

	float fps;
	switch(this->ui->filmrate_PD->currentIndex())
	{
	case 0: fps = 23.976; break;
	case 1: fps = 24.000; break;
	case 2: fps = 25.000; break;
	}

	int nPitchLines = this->scan.inFile.Height() *
			(1 - frame_window->overlap[3] - frame_window->overlap[2]);

	return int(nPitchLines * fps / 2);
}

void MainWindow::on_sourceButton_clicked()
{
	if(!StartSharedProject())
		return;

	// Ask for input source

	static QString prevDir = "";
	QString srcDir;

	const struct {
		SourceFormat fileType;
		const char *filter;
	} fileFilterArr[] = {
        { SOURCE_LIBAV,     "Video files (*.mp4 *.mov *.avi)" },
        { SOURCE_OTHER_IMG, "Image frames (*.dpx *.tif *.tiff *.jpg *.jpeg *.JPG *.JPEG *.png *.PNG)" },
        { SOURCE_DPX,       "DPX frames (*.dpx)" },
        { SOURCE_TIFF,      "TIFF frames (*.tif *.tiff)" },
        { SOURCE_JPEG,      "JPEG frames (*.jpg *.jpeg *.JPG *.JPEG)" },
        { SOURCE_PNG,       "PNG frames (*.png *.PNG)" },
        { SOURCE_WAV,       "Synthetic (*.wav)" },
        { SOURCE_UNKNOWN,   "" }
	};

	int ft;

	QStringList fileTypeFilters;
	for(ft = 0; fileFilterArr[ft].fileType != SOURCE_UNKNOWN; ++ft)
		fileTypeFilters += tr(fileFilterArr[ft].filter);

	{
		QSettings settings;
		settings.beginGroup("default-folder");
		srcDir = settings.value("source").toString().trimmed();
		settings.endGroup();
	}
	if(srcDir.isEmpty() || !QDir(srcDir).exists())
		srcDir = prevDir;
	if(srcDir.isEmpty())
	{
		QStringList l;
		l = QStandardPaths::standardLocations(
					QStandardPaths::DocumentsLocation);
		if(l.size()) srcDir = l.at(0);
		else srcDir = "/";
	}

	QString selectedType = "";
	QString filename = QFileDialog::getOpenFileName(this,
			tr("Film Source"), srcDir,
			fileTypeFilters.join(";;"),
			&selectedType /* , QFileDialog::DontUseNativeDialog */ );

	if(filename.isEmpty()) return;

	prevDir = QFileInfo(filename).absolutePath();

	ft = fileTypeFilters.indexOf(selectedType);
	if(ft < 0) return;

	this->NewSource(filename, fileFilterArr[ft].fileType);
}

bool MainWindow::NewSource(QString filename, SourceFormat ft)
{
	//Set up longjmp to catch SIGSEGV and report what was going on at the
	// time of the segment violation.
	traceCurrentOperation = "";
	traceSubroutineOperation = "";
	int jmp = setjmp(segvJumpEnv);
	if(jmp!=0)
	{
		QMessageBox::critical(NULL,"Critical Failure",
				QString("Critical failure opening new source.\n%1\n%2").
						arg(traceCurrentOperation).
						arg(traceSubroutineOperation));

		std::exit(1);
	}

	void (*prevSegvHandler)(int);
	prevSegvHandler = std::signal(SIGSEGV, SegvHandler);

	try
	{
		traceCurrentOperation = "Opening Source";
		const QByteArray filenameUtf8 = filename.toUtf8();
		const bool sourceOpened = this->scan.SourceScan(
				std::string(filenameUtf8.constData()), ft);
		if(!sourceOpened || !this->scan.inFile.IsReady())
		{
			QMessageBox::warning(
					this,
					tr("Bronbestand niet gevonden"),
					tr("De bron uit dit project kon niet worden geopend:\n%1\n\n"
					   "Waarschijnlijk zijn bestanden verplaatst of ontbreken ze.")
							.arg(filename));
			// restore the previous SEGV handler before leaving
			if(prevSegvHandler != SIG_ERR)
				std::signal(SIGSEGV, prevSegvHandler);
			traceCurrentOperation = "";
			traceSubroutineOperation = "";
			return false;
		}
		traceCurrentOperation = "Verifying scan is ready";
		if(this->scan.inFile.IsReady())
		{
			if(frame_window)
			{
				traceCurrentOperation="Closing previous frame window";
				frame_window->currentOperation = &traceSubroutineOperation;
				traceCurrentOperation="Deleting previous frame window";
				DestroyPreviewWindow();
			}

			traceCurrentOperation = "Creating new frame window";
			frame_window = new Frame_Window(
						this->scan.inFile.Width(),this->scan.inFile.Height());

			frame_window->currentOperation = &traceSubroutineOperation;
			frame_window->setTitle(filename);
			frame_window->ParamUpdateCallback(&(this->GUI_Params_Update_Static),this);
			frame_window->colorPickCB = &MainWindow::ColorPickCallback;
			frame_window->colorPickUserData = this;
			frame_window->colorPickMode = 0;
			if(imageWhitePickButton)
				imageWhitePickButton->setChecked(false);
			if(imageShadowPickButton)
				imageShadowPickButton->setChecked(false);

			Log() << "New frame window\n";
			frame_window->logger = &Log();

			traceCurrentOperation = "Resizing window to 640x640";
			frame_window->resize(640, 640);

			if(PreviewSharesMainWindow())
			{
				traceCurrentOperation = "Embedding frame window in the preview panel";
				SetupPreviewInPanel(filename);
			}
			else if(IsEmbeddedPreviewEnabled())
			{
				traceCurrentOperation = "Embedding frame window in main panel";
				SetupEmbeddedPreviewDock(filename);
			}
			else
			{
				traceCurrentOperation = "Showing frame window";
				const bool crop = appTabs && framesnedePage
						&& appTabs->currentWidget() == framesnedePage
						&& !cropOnOtherScreen();
				if(!crop)
				{
					frame_window->show();
					PositionPreviewWindowBesideMainWindow();
				}
				else
					frame_window->hide();
			}
			SyncProgramPreviews();
			qApp->processEvents();
			SyncProgramPreviews();

			traceCurrentOperation = "Updating GUI controls for new source";
			ui->frameInSpinBox->setMinimum(int(this->scan.inFile.FirstFrame()));
			ui->frameInSpinBox->setMaximum(int(this->scan.inFile.LastFrame()));
			ui->frameOutSpinBox->setMinimum(int(this->scan.inFile.FirstFrame()));
			ui->frameOutSpinBox->setMaximum(int(this->scan.inFile.LastFrame()));
			ui->frameInSpinBox->setValue(this->scan.inFile.FirstFrame());
			ui->frameInTimeCodeLabel->setText(Compute_Timecode_String(0));
			ui->frameOutSpinBox->setValue(this->scan.inFile.LastFrame());
			ui->frameOutTimeCodeLabel->setText(
						Compute_Timecode_String(this->scan.inFile.NumFrames()-1));
			ui->frameNumberTimeCodeLabel->setText(Compute_Timecode_String(0));

			ui->rightSpinBox->setMaximum(this->scan.inFile.Width()-1);
			ui->leftSpinBox->setMaximum(this->scan.inFile.Width()-1);
			ui->rightSlider->setMaximum(this->scan.inFile.Width()-1);
			ui->leftSlider->setMaximum(this->scan.inFile.Width()-1);

			ui->rightPixSpinBox->setMaximum(this->scan.inFile.Width()-1);
			ui->leftPixSpinBox->setMaximum(this->scan.inFile.Width()-1);
			ui->rightPixSlider->setMaximum(this->scan.inFile.Width()-1);
			ui->leftPixSlider->setMaximum(this->scan.inFile.Width()-1);

			ui->leftPixSlider->setValue(int(this->scan.inFile.Width() * 0.475));
			ui->leftPixSpinBox->setValue(int(this->scan.inFile.Width() * 0.475));
			ui->rightPixSlider->setValue(int(this->scan.inFile.Width() * 0.525));
			ui->rightPixSpinBox->setValue(int(this->scan.inFile.Width() * 0.525));

			ui->playSlider->setMaximum(this->scan.inFile.NumFrames()-1);
			SyncPreviewFrameControls();

			// finalize UI with user preferences
			LoadDefaults();

			// enable the rest of the UI that was waiting until a project loaded
			ui->actionSave_Settings->setEnabled(true);
			ui->actionShow_Overlap->setEnabled(true);
			ui->actionShow_Soundtrack_Only->setEnabled(true);
			ui->actionWaveform_Zoom->setEnabled(true);
			ui->menuView->setEnabled(true);
			ui->saveprojectButton->setEnabled(true);
			ui->loadSettingsButton->setEnabled(true);
			ui->loadLastSettingsButton->setEnabled(true);
			ui->tabWidget->setEnabled(true);
			RecursivelyEnable(ui->viewOptionsLayout, true);
			RecursivelyEnable(ui->frameNumberLayout, true);
			SetImageBalanceControlsEnabled(true);
			//RecursivelyEnable(ui->sampleLayout, false);
			ui->playSampleButton->setEnabled(true);
			ui->autoLoadSettingsCheckBox->setEnabled(true);

			traceCurrentOperation = "Updating GPU params";
			GPU_Params_Update(0);
			traceCurrentOperation = "Displaying first frame";

			Load_Frame_Texture(0);
		}

	}
	catch(std::exception &e)
	{
		QMessageBox w;
		QString msg("Error opening source: \n");
		int answer;

		msg += QString(e.what());

		w.setText(msg);
		w.setStandardButtons(QMessageBox::Abort | QMessageBox::Ok);
		w.setDefaultButton(QMessageBox::Ok);
		answer = w.exec();

		if(answer == QMessageBox::Abort) exit(1);
		if(prevSegvHandler != SIG_ERR)
			std::signal(SIGSEGV, prevSegvHandler);
		traceCurrentOperation = "";
		traceSubroutineOperation = "";
		return false;
	}

	traceCurrentOperation = "";
	traceSubroutineOperation = "";
	if(this->frame_window)
	{
		this->frame_window->logger = NULL;
		this->frame_window->currentOperation = NULL;
	}

	// restore the previous SEGV handler
	if(prevSegvHandler != SIG_ERR)
		std::signal(SIGSEGV, prevSegvHandler);

	if(this->scan.inFile.IsReady())
		SaveLastUsedSettingsSnapshot();

	return this->scan.inFile.IsReady();
}

//********************* Project Load and Save *********************************
bool MainWindow::saveproject(QString fn)
{
	currentProjectFile = QFileInfo(fn).absoluteFilePath();
	if(!framesnedeWindow.isNull())
		framesnedeWindow->setLinkedAeoProject(currentProjectFile);
	if(!framesnedeWindow.isNull() && framesnedeWindow->hasOpenFolder())
		framesnedeWindow->saveLinkedProject();
	else if(!framesnedeWindow.isNull())
		framesnedeWindow->saveOpenProject();

	QFile file(fn);
	if(!file.open(QIODevice::WriteOnly))
	{
		(void)QMessageBox::warning(this, tr("AEO-Light"),
				tr("Could not write project file:\n%1").arg(fn));
		return false;
	}
	QTextStream out(&file);   // we will serialize the data into the file

	saveproject(out);

	file.close();

	return true;
}

bool MainWindow::saveproject(QTextStream &out)
{
	out<<"AEO-Light Project Settings\n";

	// Source Data
	out<<"Source Scan = "<<this->scan.inFile.GetFileName().c_str()<<"\n";
	{
		QString sourceFormat = QString::fromLatin1(this->scan.inFile.GetFormatStr());
		const QString sourceSuffix = QFileInfo(
				QString::fromUtf8(this->scan.inFile.GetFileName().c_str()))
				.suffix().toLower();
		const QStringList videoSuffixes = QStringList()
				<< "mp4" << "mov" << "avi" << "mkv" << "mxf" << "mpg" << "mpeg";
		if(videoSuffixes.contains(sourceSuffix))
			sourceFormat = QStringLiteral("LibAV Video");
		out<<"Source Format = "<<sourceFormat<<"\n";
	}
	out<<"Frame Rate = "<<ui->filmrate_PD->currentText()<<"\n";

	// Sondtrack Settings
	out<<"Use Soundtrack = "<<ui->OverlapSoundtrackCheckBox->isChecked()<<"\n";
	out<<"Left Boundary = "<<ui->leftSpinBox->value()<<"\n";
	out<<"Right Boundary = "<<ui->rightSpinBox->value()<<"\n";
	out<<"Soundtrack Type = "<<ui->monostereo_PD->currentText()<<"\n";
	out<<"Use Pix Track = "<<ui->OverlapPixCheckBox->isChecked()<<"\n";
	out<<"Left Pix Boundary = "<<ui->leftPixSpinBox->value()<<"\n";
	out<<"Right Pix Boundary = "<<ui->rightPixSpinBox->value()<<"\n";
	out<<"Left Pix Search Size = "<<ui->leftPixSearchSlider->value()<<"\n";
	out<<"Frame Pitch Start = "<<ui->framepitchstartSlider->value()<<"\n";
	out<<"Frame Pitch End = "<<ui->FramePitchendSlider->value()<<"\n";
	out<<"Video Frame Top = "<<ui->videoFrameTopSlider->value()<<"\n";
	out<<"Video Frame Bottom = "<<ui->videoFrameBottomSlider->value()<<"\n";
	out<<"Video Stable Crop = "<<ui->videoStableCropCheckBox->isChecked()<<"\n";
	out<<"Video Drift Sensitivity = "<<ui->videoDriftSensitivitySlider->value()<<"\n";
	out<<"Stabilization Method = "<<stabilizationMethod<<"\n";
	out<<"Horizontal Picture Stabilization = "
			<<ui->horizontalPictureStabilizationCheckBox->isChecked()<<"\n";
	out<<"Horizontal Picture Stabilization Strength = "
			<<ui->horizontalPictureStabilizationStrengthSlider->value()<<"\n";
	out<<"Horizontal Picture Stabilization Max Shift = "
			<<ui->horizontalPictureStabilizationMaxShiftSpinBox->value()<<"\n";
	out<<"Perforation Aware Stabilization = "
			<<ui->perforationAwareStabilizationCheckBox->isChecked()<<"\n";
	out<<"Perforation Polarity = "
			<<ui->perforationPolarityComboBox->currentIndex()<<"\n";
	out<<"Vertical Perforation Lock = "
			<<ui->verticalPerforationLockCheckBox->isChecked()<<"\n";
	out<<"Vertical Perforation Max Shift = "
			<<ui->verticalPerforationMaxShiftSpinBox->value()<<"\n";
	out<<"Overlap Search Size = "<<ui->overlapSlider->value()<<"\n";
	out<<"Frame Translation = "<< TRANSSLIDER_VALUE <<"\n";

	// Image Processing Settings. The unprefixed lines stay for older builds.
	// Both Regeling-voor banks are stored in full, including contrast.
	CaptureImageProcTargetFromControls(ActiveImageProcTarget());
	out<<"Lift = "<<ui->liftSlider->value()<<"\n";
	out<<"Gamma = "<<ui->gammaSlider->value()<<"\n";
	out<<"Gain = "<<ui->gainSlider->value()<<"\n";
	out<<"Red Balance = "<<ui->redBalanceSlider->value()<<"\n";
	out<<"Green Balance = "<<ui->greenBalanceSlider->value()<<"\n";
	out<<"Blue Balance = "<<ui->blueBalanceSlider->value()<<"\n";
	out<<"S-Curve Value = "<<ui->thresholdSlider->value()<<"\n";
	out<<"S-Curve On = "<<ui->threshBox->checkState()<<"\n";
	out<<"Blur = "<<ui->blurSlider->value()<<"\n";
	out<<"Negative = "<<ui->negBox->checkState()<<"\n";
	out<<"Desaturate = "<<ui->desatBox->checkState()<<"\n";
	out<<"Calibrate = "<<ui->CalEnableCB->checkState()<<"\n";
	out<<"Image Proc Target = "<<imageProcTargetMode<<"\n";
	auto writeImageBank = [&](const QString &name, const ImageProcTargetValues &values)
	{
		const QString prefix = QString("Image Proc %1 ").arg(name);
		out<<prefix<<"Exposure = "<<values.lift<<"\n";
		out<<prefix<<"Midtone = "<<values.gamma<<"\n";
		out<<prefix<<"WhiteLevel = "<<values.gain<<"\n";
		out<<prefix<<"RedScale = "<<values.red<<"\n";
		out<<prefix<<"GreenScale = "<<values.green<<"\n";
		out<<prefix<<"BlueScale = "<<values.blue<<"\n";
		out<<prefix<<"ShadowR = "<<values.shadowRed<<"\n";
		out<<prefix<<"ShadowG = "<<values.shadowGreen<<"\n";
		out<<prefix<<"ShadowB = "<<values.shadowBlue<<"\n";
		out<<prefix<<"Brightness = "<<values.brightness<<"\n";
		out<<prefix<<"Contrast = "<<values.contrast<<"\n";
		out<<prefix<<"Curve = "<<values.threshold<<"\n";
		out<<prefix<<"CurveOn = "<<int(values.thresholdOn)<<"\n";
		out<<prefix<<"Soften = "<<values.blur<<"\n";
		out<<prefix<<"Invert = "<<int(values.negative)<<"\n";
		out<<prefix<<"Gray = "<<int(values.desaturate)<<"\n";
	};
	writeImageBank("Optical", imageProcOptical);
	writeImageBank("Picture", imageProcPicture);

	#ifdef SAVE_CALIBRATION_MASK_IN_PROJECT
	int numFloats = frame_window->cal_points;
	float *mask = frame_window->GetCalibrationMask();
	uchar *cmask = reinterpret_cast<uchar *>(mask);
	QByteArray bytes = qCompress(cmask, numFloats*sizeof(float), 9);
	out<<"Calibration Mask = "<<(bytes.toBase64())<<"\n";

	cmask=NULL;
	delete [] mask;
	mask = NULL;
	#endif

	// Extraction Settings
	out<<"Export Frame In = "<<ui->frameInSpinBox->value()<<"\n";
	out<<"Export Frame Out = "<<ui->frameOutSpinBox->value()<<"\n";
	out<<"Export Sampling Rate = "<<ui->filerate_PD->currentText()<<"\n";
	out<<"Export Bit Depth = "<<ui->bitDepthComboBox->currentText()<<"\n";
	// This is probably more of a source setting than an export setting:
	out<<"Timecode Advance = "<<ui->advance_CB->currentIndex()<<"\n";
	out<<"Export XML Sidecar = "<<ui->xmlSidecarComboBox->currentText()<<"\n";
	out<<"Output Filename Template = "
			<<ui->outputFilenameTemplateEdit->text()<<"\n";
	out<<"Output Conflict Mode = "
			<<ui->outputConflictModeComboBox->currentIndex()<<"\n";
	out<<"Output Open Folder = "
			<<ui->outputOpenFolderCheckBox->isChecked()<<"\n";
	out<<"Output Auto Cleanup Temp = "
			<<ui->outputAutoCleanupTempCheckBox->isChecked()<<"\n";
	out<<"Output Export Report Mode = "
			<<ui->outputExportReportModeComboBox->currentIndex()<<"\n";
	out<<"Queue Batch Report Mode = "
			<<ui->queueBatchReportModeComboBox->currentIndex()<<"\n";
	out<<"Overlap Lock = "<<int(ui->HeightCalculateBtn->isChecked())<<"\n";
	out<<"Audio Output = "<<ui->audioOutputFilenameEdit->text()<<"\n";
	out<<"Output Audio = "<<int(AudioOutputEnabled())<<"\n";
	out<<"Output Video = "<<int(ui->outputVideoCheckBox->isChecked())<<"\n";
	out<<"Video Output = "<<ui->videoOutputFilenameEdit->text()<<"\n";
	out<<"Audio Quality Preset = "
			<<ui->audioQualityPresetComboBox->currentIndex()<<"\n";
	out<<"Audio Only Quality Preset = "
			<<ui->audioOnlyQualityPresetComboBox->currentIndex()<<"\n";
	out<<"Video Export Mode = "<<videoExportMode<<"\n";
	out<<"Video Container = "<<videoContainerMode<<"\n";
	out<<"Video Codec = "<<videoCodecMode<<"\n";
	out<<"Video Resolution = "<<videoResolutionMode<<"\n";
	out<<"Video Aspect = "<<videoAspectRatioMode<<"\n";
	out<<"Video Quality = "<<videoQualityPercent<<"\n";
	out<<"Video Audio Bitrate = "<<videoAudioBitrateKbps<<"\n";
	out<<"Video Preset = "<<videoPresetMode<<"\n";
	out<<"Video AV Offset = "<<int(ui->videoAvOffsetCheckBox->isChecked())<<"\n";
	out<<"Video Flip Horizontal = "
			<<int(ui->outputFlipHorizontalCheckBox->isChecked())<<"\n";
	out<<"Video Flip Vertical = "
			<<int(ui->outputFlipVerticalCheckBox->isChecked())<<"\n";
	out<<"Output Rotation = "<<ui->outputRotationComboBox->currentIndex()<<"\n";
	out<<"Auto Optimize Frames = "<<int(autoOptimizeFramesEnabled)<<"\n";
	out<<"Auto Optimize Video = "<<int(autoOptimizeVideoEnabled)<<"\n";
	out<<"Auto Optimize Color = "<<int(autoOptimizeColorEnabled)<<"\n";
	out<<"Auto Optimize Contrast = "<<int(autoOptimizeContrastEnabled)<<"\n";
	out<<"Auto Optimize Profile = "<<autoOptimizeProfileMode<<"\n";
	out<<"Auto Contrast Level = "<<autoContrastLevel<<"\n";
	out<<"Auto Color Level = "<<autoColorLevel<<"\n";
	out<<"Scan Rotation On = "<<int(ui->rotateCheckbox->isChecked())<<"\n";
	out<<"Scan Rotation Degrees = "
			<<QString::number(ui->degreeSpinBox->value(), 'f', 4)<<"\n";

	// View Settings
	out<<"View Zoom = "<<ui->waveformZoomCheckBox->isChecked()<<"\n";
	out<<"View Overlap = "<<ui->showOverlapCheckBox->isChecked()<<"\n";
	out<<"View Soundtrack Only = "<<
			ui->showSoundtrackOnlyCheckBox->isChecked()<<"\n";
	out<<"View Auto Detect Line = "
			<<int(ui->showAutoDetectLineCheckBox->isChecked())<<"\n";
	out<<"View Frame = "<<ui->frame_numberSpinBox->value()<<"\n";

	if(!framesnedeWindow.isNull() && !framesnedeWindow->linkedProjectName().isEmpty())
		out<<"FrameSnede Project = "<<framesnedeWindow->linkedProjectName()<<"\n";

	return true;
}

QString MainWindow::SerializeCurrentSettings()
{
	QString serialized;
	QTextStream stream(&serialized);
	saveproject(stream);
	return serialized;
}

bool MainWindow::LoadProjectFromSerializedText(const QString &serialized)
{
	if(serialized.trimmed().isEmpty())
		return false;

	QTemporaryFile temp;
	temp.setAutoRemove(true);
	if(!temp.open())
		return false;

	QTextStream out(&temp);
	out << serialized;
	out.flush();
	temp.flush();

	return OpenProject(temp.fileName());
}

bool MainWindow::LoadSettingsFromSerializedText(const QString &serialized)
{
	if(serialized.trimmed().isEmpty())
		return false;

	QTemporaryFile temp;
	temp.setAutoRemove(true);
	if(!temp.open())
		return false;

	QTextStream out(&temp);
	out << serialized;
	out.flush();
	temp.flush();

	return LoadProjectSettings(temp.fileName());
}

void MainWindow::SetSessionCleanExitFlag(bool cleanExit) const
{
	QSettings settings;
	settings.beginGroup("ui");
	settings.setValue("last-session-clean-exit", cleanExit);
	if(!cleanExit)
	{
		settings.setValue(
				"last-session-start-ts",
				QDateTime::currentDateTimeUtc().toString(Qt::ISODate));
	}
	settings.endGroup();
}

void MainWindow::PromptRestoreInterruptedSession()
{
	if(!sessionRecoveryPending)
		return;
	sessionRecoveryPending = false;

	QSettings settings;
	settings.beginGroup("ui");
	const QString serialized = settings.value("last-used-settings", "").toString();
	const QString snapTs = settings.value("last-used-settings-ts", "").toString();
	settings.endGroup();
	if(serialized.trimmed().isEmpty())
		return;

	QString msg = tr(
			"AEO-Light lijkt vorige keer onverwacht te zijn afgesloten.\n"
			"Wil je de vorige sessie herstellen?");
	if(!snapTs.trimmed().isEmpty())
	{
		const QDateTime tsUtc = QDateTime::fromString(snapTs, Qt::ISODate);
		if(tsUtc.isValid())
		{
			const QString localTs = tsUtc.toLocalTime().toString("yyyy-MM-dd HH:mm:ss");
			msg += tr("\n\nLaatst opgeslagen snapshot: %1").arg(localTs);
		}
	}

	const int answer = QMessageBox::question(
			this,
			tr("Vorige sessie herstellen"),
			msg,
			QMessageBox::Yes | QMessageBox::No,
			QMessageBox::Yes);
	if(answer != QMessageBox::Yes)
		return;

	if(!LoadProjectFromSerializedText(serialized))
	{
		QMessageBox::warning(
				this,
				tr("Herstel mislukt"),
				tr("De vorige sessie kon niet automatisch worden hersteld."));
	}
}

void MainWindow::SaveLastUsedSettingsSnapshot()
{
	QSettings settings;
	settings.beginGroup("ui");
	settings.setValue("last-used-settings", SerializeCurrentSettings());
	settings.setValue("last-used-settings-ts", QDateTime::currentDateTimeUtc().toString(Qt::ISODate));
	settings.endGroup();
}

bool MainWindow::LoadLastUsedSettingsSnapshot()
{
	if(!this->scan.inFile.IsReady())
	{
		QMessageBox::information(
				this,
				tr("Load Last Settings"),
				tr("Open eerst een project/bron voordat je instellingen laadt."));
		return false;
	}

	QSettings settings;
	settings.beginGroup("ui");
	const QString serialized = settings.value("last-used-settings", "").toString();
	settings.endGroup();
	if(serialized.trimmed().isEmpty())
	{
		QMessageBox::information(
				this,
				tr("Load Last Settings"),
				tr("Er zijn nog geen laatst gebruikte instellingen opgeslagen."));
		return false;
	}
	return LoadSettingsFromSerializedText(serialized);
}

QStringList MainWindow::SavedPresetNames() const
{
	QSettings settings;
	settings.beginGroup("settings-presets");
	QStringList names = settings.childKeys();
	settings.endGroup();
	names.sort(Qt::CaseInsensitive);
	return names;
}

void MainWindow::SaveCurrentSettingsPreset()
{
	if(!this->scan.inFile.IsReady())
	{
		QMessageBox::information(
				this,
				tr("Save Settings Preset"),
				tr("Open eerst een project/bron voordat je een preset bewaart."));
		return;
	}

	QString presetName = QInputDialog::getText(
			this,
			tr("Save Settings Preset"),
			tr("Presetnaam:"));
	presetName = presetName.trimmed();
	if(presetName.isEmpty())
		return;

	QSettings settings;
	settings.beginGroup("settings-presets");
	const bool exists = settings.contains(presetName);
	settings.endGroup();
	if(exists)
	{
		const int answer = QMessageBox::question(
				this,
				tr("Preset overschrijven"),
				tr("Preset '%1' bestaat al. Overschrijven?").arg(presetName),
				QMessageBox::Yes | QMessageBox::No,
				QMessageBox::No);
		if(answer != QMessageBox::Yes)
			return;
	}

	settings.beginGroup("settings-presets");
	settings.setValue(presetName, SerializeCurrentSettings());
	settings.endGroup();
}

void MainWindow::LoadSettingsPreset()
{
	if(!this->scan.inFile.IsReady())
	{
		QMessageBox::information(
				this,
				tr("Load Settings Preset"),
				tr("Open eerst een project/bron voordat je een preset laadt."));
		return;
	}

	const QStringList names = SavedPresetNames();
	if(names.isEmpty())
	{
		QMessageBox::information(
				this,
				tr("Load Settings Preset"),
				tr("Er zijn nog geen opgeslagen presets."));
		return;
	}

	bool ok = false;
	const QString selected = QInputDialog::getItem(
			this,
			tr("Load Settings Preset"),
			tr("Kies preset:"),
			names,
			0,
			false,
			&ok);
	if(!ok || selected.isEmpty())
		return;

	QSettings settings;
	settings.beginGroup("settings-presets");
	const QString serialized = settings.value(selected, "").toString();
	settings.endGroup();
	LoadSettingsFromSerializedText(serialized);
}

void MainWindow::DeleteSettingsPreset()
{
	const QStringList names = SavedPresetNames();
	if(names.isEmpty())
	{
		QMessageBox::information(
				this,
				tr("Delete Settings Preset"),
				tr("Er zijn geen presets om te verwijderen."));
		return;
	}

	bool ok = false;
	const QString selected = QInputDialog::getItem(
			this,
			tr("Delete Settings Preset"),
			tr("Kies preset:"),
			names,
			0,
			false,
			&ok);
	if(!ok || selected.isEmpty())
		return;

	const int answer = QMessageBox::question(
			this,
			tr("Preset verwijderen"),
			tr("Preset '%1' verwijderen?").arg(selected),
			QMessageBox::Yes | QMessageBox::No,
			QMessageBox::No);
	if(answer != QMessageBox::Yes)
		return;

	QSettings settings;
	settings.beginGroup("settings-presets");
	settings.remove(selected);
	settings.endGroup();
}

QStringList MainWindow::SavedQueuePresetNames() const
{
	QSettings settings;
	settings.beginGroup("queue-presets");
	QStringList names = settings.childKeys();
	settings.endGroup();
	names.sort(Qt::CaseInsensitive);
	return names;
}

void MainWindow::SaveQueuePreset()
{
	if(this->extractQueue.empty())
	{
		QMessageBox::information(
				this,
				tr("Save Queue Preset"),
				tr("De queue is leeg; er is niets om op te slaan."));
		return;
	}

	QString presetName = QInputDialog::getText(
			this,
			tr("Save Queue Preset"),
			tr("Presetnaam:"));
	presetName = presetName.trimmed();
	if(presetName.isEmpty())
		return;

	QSettings settings;
	settings.beginGroup("queue-presets");
	const bool exists = settings.contains(presetName);
	settings.endGroup();
	if(exists)
	{
		const int answer = QMessageBox::question(
				this,
				tr("Preset overschrijven"),
				tr("Queue preset '%1' bestaat al. Overschrijven?").arg(presetName),
				QMessageBox::Yes | QMessageBox::No,
				QMessageBox::No);
		if(answer != QMessageBox::Yes)
			return;
	}

	QVariantList serializedTasks;
	for(const ExtractTask &task : this->extractQueue)
		serializedTasks.push_back(SerializeExtractTaskMap(task));

	settings.beginGroup("queue-presets");
	settings.setValue(presetName, serializedTasks);
	settings.endGroup();
}

void MainWindow::LoadQueuePreset()
{
	const QStringList names = SavedQueuePresetNames();
	if(names.isEmpty())
	{
		QMessageBox::information(
				this,
				tr("Load Queue Preset"),
				tr("Er zijn nog geen opgeslagen queue presets."));
		return;
	}

	bool ok = false;
	const QString selected = QInputDialog::getItem(
			this,
			tr("Load Queue Preset"),
			tr("Kies queue preset:"),
			names,
			0,
			false,
			&ok);
	if(!ok || selected.isEmpty())
		return;

	QSettings settings;
	settings.beginGroup("queue-presets");
	const QVariantList serializedTasks = settings.value(selected).toList();
	settings.endGroup();
	if(serializedTasks.isEmpty())
	{
		QMessageBox::warning(
				this,
				tr("Load Queue Preset"),
				tr("De gekozen queue preset bevat geen bruikbare items."));
		return;
	}

	std::vector<ExtractTask> loadedTasks;
	for(const QVariant &entry : serializedTasks)
	{
		ExtractTask task;
		if(DeserializeExtractTaskMap(entry.toMap(), task))
			loadedTasks.push_back(task);
	}
	if(loadedTasks.empty())
	{
		QMessageBox::warning(
				this,
				tr("Load Queue Preset"),
				tr("De gekozen queue preset kon niet worden gelezen."));
		return;
	}

	if(!this->extractQueue.empty())
	{
		const int answer = QMessageBox::question(
				this,
				tr("Queue preset laden"),
				tr("Huidige queue vervangen? (Nee = toevoegen)"),
				QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel,
				QMessageBox::Yes);
		if(answer == QMessageBox::Cancel)
			return;
		if(answer == QMessageBox::Yes)
			this->extractQueue.clear();
	}

	for(const ExtractTask &task : loadedTasks)
	{
		if(this->extractQueue.size() >= 5)
			break;
		this->extractQueue.push_back(task);
	}

	UpdateQueueWidgets();
}

void MainWindow::DeleteQueuePreset()
{
	const QStringList names = SavedQueuePresetNames();
	if(names.isEmpty())
	{
		QMessageBox::information(
				this,
				tr("Delete Queue Preset"),
				tr("Er zijn geen queue presets om te verwijderen."));
		return;
	}

	bool ok = false;
	const QString selected = QInputDialog::getItem(
			this,
			tr("Delete Queue Preset"),
			tr("Kies queue preset:"),
			names,
			0,
			false,
			&ok);
	if(!ok || selected.isEmpty())
		return;

	const int answer = QMessageBox::question(
			this,
			tr("Preset verwijderen"),
			tr("Queue preset '%1' verwijderen?").arg(selected),
			QMessageBox::Yes | QMessageBox::No,
			QMessageBox::No);
	if(answer != QMessageBox::Yes)
		return;

	QSettings settings;
	settings.beginGroup("queue-presets");
	settings.remove(selected);
	settings.endGroup();
}

void MainWindow::RetryFailedQueueItems()
{
	if(queueBatchRunning)
	{
		QMessageBox::information(
				this,
				tr("Batch bezig"),
				tr("Wacht tot de huidige batch klaar is voor je Retry uitvoert."));
		return;
	}

	if(failedQueueItems.empty())
	{
		QMessageBox::information(
				this,
				tr("Geen gefaalde items"),
				tr("Er zijn geen gefaalde queue-items om opnieuw te proberen."));
		return;
	}

	std::vector<ExtractTask> merged = failedQueueItems;
	merged.insert(merged.end(), extractQueue.begin(), extractQueue.end());
	const size_t requestedCount = merged.size();
	size_t droppedCount = 0;
	if(merged.size() > 5)
	{
		droppedCount = merged.size() - 5;
		merged.resize(5);
		QMessageBox::information(
				this,
				tr("Queue limiet"),
				tr("Retry toegevoegd: %1 item(s). %2 item(s) niet toegevoegd door queue-limiet.")
						.arg(merged.size())
						.arg(droppedCount));
	}
	extractQueue = merged;
	failedQueueItems.clear();
	UpdateQueueWidgets();
	QString retryStatus = tr("Batch status: retry van gefaalde items gestart (%1/%2 in queue).")
			.arg(extractQueue.size())
			.arg(requestedCount);
	if(droppedCount > 0)
	{
		retryStatus += tr(" %1 item(s) over limiet.").arg(droppedCount);
	}
	ui->queueBatchStatusLabel->setText(retryStatus);
	on_queueExtractButton_clicked();
}

QStringList MainWindow::WriteQueueBatchReport(
		size_t totalCount,
		size_t successCount,
		size_t failedCount,
		size_t skippedCount,
		size_t pendingCount,
		double elapsedSec,
		const QMap<QString, int> &failureReasonCounts,
		const QList<double> &itemDurationsSec,
		const QStringList &skippedItemLines,
		const QStringList &itemLines)
{
	double minItemSec = 0.0;
	double maxItemSec = 0.0;
	double avgItemSec = 0.0;
	if(!itemDurationsSec.isEmpty())
	{
		double sum = 0.0;
		minItemSec = std::numeric_limits<double>::max();
		maxItemSec = 0.0;
		for(double seconds : itemDurationsSec)
		{
			const double safeSeconds = std::max(0.0, seconds);
			sum += safeSeconds;
			minItemSec = std::min(minItemSec, safeSeconds);
			maxItemSec = std::max(maxItemSec, safeSeconds);
		}
		avgItemSec = sum / std::max(1, itemDurationsSec.size());
	}

	QList<QPair<QString, int>> sortedFailureReasons;
	for(auto it = failureReasonCounts.constBegin();
			it != failureReasonCounts.constEnd(); ++it)
	{
		sortedFailureReasons.append(qMakePair(it.key(), it.value()));
	}
	std::sort(
			sortedFailureReasons.begin(),
			sortedFailureReasons.end(),
			[](const QPair<QString, int> &a, const QPair<QString, int> &b)
	{
		if(a.second != b.second)
			return a.second > b.second;
		return a.first.toLower() < b.first.toLower();
	});

	const int mode = ClampRangeInt(
			queueBatchReportMode,
			QUEUE_BATCH_REPORT_OFF,
			QUEUE_BATCH_REPORT_BOTH);
	if(mode == QUEUE_BATCH_REPORT_OFF)
		return QStringList();

	QString baseDir = prevExportDir;
	if(baseDir.isEmpty())
	{
		baseDir = ReadLastExportDirMain(
				"last-audio-export",
				QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation));
	}
	if(baseDir.isEmpty())
		baseDir = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);

	const QString stamp = QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss");
	const QString basePath = QDir(baseDir).filePath(QString("aeo-batch-report-%1").arg(stamp));
	QStringList generatedFiles;

	if(mode == QUEUE_BATCH_REPORT_TXT || mode == QUEUE_BATCH_REPORT_BOTH)
	{
		const QString txtPath = basePath + ".txt";
		QFile txtFile(txtPath);
		if(txtFile.open(QIODevice::WriteOnly | QIODevice::Text))
		{
			QTextStream out(&txtFile);
			out << "AEO-Light batch report\n";
			out << "Timestamp = " << QDateTime::currentDateTime().toString(Qt::ISODate) << "\n";
			out << "Total = " << totalCount << "\n";
			out << "Success = " << successCount << "\n";
			out << "Failed = " << failedCount << "\n";
			out << "Skipped = " << skippedCount << "\n";
			out << "Pending = " << pendingCount << "\n";
			out << "Processed = " << itemDurationsSec.size() << "\n";
			out << "Elapsed seconds = " << QString::number(elapsedSec, 'f', 3) << "\n";
			out << "Average seconds per item = " <<
					QString::number(
							elapsedSec / std::max<double>(1.0, double(totalCount)),
							'f',
							3) << "\n";
			if(!itemDurationsSec.isEmpty())
			{
				out << "Min seconds per processed item = "
					<< QString::number(minItemSec, 'f', 3) << "\n";
				out << "Max seconds per processed item = "
					<< QString::number(maxItemSec, 'f', 3) << "\n";
				out << "Avg seconds per processed item = "
					<< QString::number(avgItemSec, 'f', 3) << "\n";
			}
			if(!sortedFailureReasons.isEmpty())
			{
				out << "Failure reason counts:\n";
				for(const QPair<QString, int> &entry : sortedFailureReasons)
				{
					out << " - " << entry.first << " = " << entry.second << "\n";
				}
				out << "Top failure reason = "
					<< sortedFailureReasons.first().first
					<< " ("
					<< sortedFailureReasons.first().second
					<< "x)\n";
			}
			if(!skippedItemLines.isEmpty())
			{
				out << "\nSkipped items:\n";
				for(const QString &line : skippedItemLines)
					out << " - " << line << "\n";
			}
			out << "\nItems:\n";
			for(const QString &line : itemLines)
				out << " - " << line << "\n";
			txtFile.close();
			generatedFiles << txtPath;
		}
	}

	if(mode == QUEUE_BATCH_REPORT_JSON || mode == QUEUE_BATCH_REPORT_BOTH)
	{
		const QString jsonPath = basePath + ".json";
		QFile jsonFile(jsonPath);
		if(jsonFile.open(QIODevice::WriteOnly | QIODevice::Text))
		{
			QJsonObject root;
			root.insert("timestamp", QDateTime::currentDateTime().toString(Qt::ISODate));
			root.insert("total", static_cast<int>(totalCount));
			root.insert("success", static_cast<int>(successCount));
			root.insert("failed", static_cast<int>(failedCount));
			root.insert("skipped", static_cast<int>(skippedCount));
			root.insert("pending", static_cast<int>(pendingCount));
			root.insert("processed", itemDurationsSec.size());
			root.insert("elapsedSeconds", elapsedSec);
			root.insert(
					"avgSecondsPerItem",
					elapsedSec / std::max<double>(1.0, double(totalCount)));
			if(!itemDurationsSec.isEmpty())
			{
				root.insert("minSecondsPerProcessedItem", minItemSec);
				root.insert("maxSecondsPerProcessedItem", maxItemSec);
				root.insert("avgSecondsPerProcessedItem", avgItemSec);
			}
			QJsonObject reasonCountsObj;
			QJsonArray reasonCountsOrdered;
			for(const QPair<QString, int> &entry : sortedFailureReasons)
			{
				reasonCountsObj.insert(entry.first, entry.second);
				QJsonObject orderedEntry;
				orderedEntry.insert("reason", entry.first);
				orderedEntry.insert("count", entry.second);
				reasonCountsOrdered.append(orderedEntry);
			}
			root.insert("failureReasonCounts", reasonCountsObj);
			root.insert("failureReasonCountsOrdered", reasonCountsOrdered);
			if(!sortedFailureReasons.isEmpty())
			{
				QJsonObject topFailure;
				topFailure.insert("reason", sortedFailureReasons.first().first);
				topFailure.insert("count", sortedFailureReasons.first().second);
				root.insert("topFailureReason", topFailure);
			}
			QJsonArray skippedItems;
			for(const QString &line : skippedItemLines)
				skippedItems.append(line);
			root.insert("skippedItems", skippedItems);
			QJsonArray items;
			for(const QString &line : itemLines)
				items.append(line);
			root.insert("items", items);

			jsonFile.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
			jsonFile.close();
			generatedFiles << jsonPath;
		}
	}

	if(generatedFiles.isEmpty())
		return generatedFiles;

	Log() << "Batch report saved: "
		  << generatedFiles.join(", ") << "\n";
	return generatedFiles;
}

void MainWindow::WriteSingleExportReport(
		const QString &audioPath,
		const QString &videoPath,
		bool success,
		bool canceled,
		long firstFrame,
		long numFrames,
		double elapsedSec,
		const QString &timingMsg,
		const QString &processMsg)
{
	const int mode = ClampRangeInt(
			exportReportMode,
			EXPORT_REPORT_OFF,
			EXPORT_REPORT_BOTH);
	if(mode == EXPORT_REPORT_OFF)
		return;

	QString baseDir = QFileInfo(audioPath).absolutePath();
	if(baseDir.isEmpty() && !videoPath.isEmpty())
		baseDir = QFileInfo(videoPath).absolutePath();
	if(baseDir.isEmpty())
		baseDir = prevExportDir;
	if(baseDir.isEmpty())
	{
		baseDir = ReadLastExportDirMain(
				"last-audio-export",
				QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation));
	}
	if(baseDir.isEmpty())
		baseDir = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);

	const QString stamp = QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss");
	const QString basePath = QDir(baseDir).filePath(
			QString("aeo-export-report-%1").arg(stamp));
	QStringList generatedFiles;
	const QString statusText = success ?
			tr("Gelukt") :
			(canceled ? tr("Geannuleerd") : tr("Mislukt"));
	const QString frameOutText = QString::number(firstFrame + std::max<long>(0, numFrames - 1));

	if(mode == EXPORT_REPORT_TXT || mode == EXPORT_REPORT_BOTH)
	{
		const QString txtPath = basePath + ".txt";
		QFile txtFile(txtPath);
		if(txtFile.open(QIODevice::WriteOnly | QIODevice::Text))
		{
			QTextStream out(&txtFile);
			out << "AEO-Light export report\n";
			out << "Timestamp = " << QDateTime::currentDateTime().toString(Qt::ISODate) << "\n";
			out << "Status = " << statusText << "\n";
			out << "Elapsed seconds = " << QString::number(elapsedSec, 'f', 3) << "\n";
			out << "Audio output = " << QDir::toNativeSeparators(audioPath) << "\n";
			out << "Video output = "
				<< (videoPath.isEmpty() ? "-" : QDir::toNativeSeparators(videoPath)) << "\n";
			out << "Frame in/out = " << firstFrame << " / " << frameOutText << "\n";
			out << "Frame count = " << numFrames << "\n";
			out << "Sampling rate = " << ui->filerate_PD->currentText() << "\n";
			out << "Bit depth = " << ui->bitDepthComboBox->currentText() << "\n";
			out << "Export profile = " << ui->videoExportTargetProfileComboBox->currentText() << "\n";
			out << "Video mode = " << ui->videoExportModeComboBox->currentText() << "\n";
			out << "Video size = " << ui->videoExportResolutionComboBox->currentText() << "\n";
			out << "Display aspect ratio = " << ui->videoExportAspectRatioComboBox->currentText() << "\n";
			out << "Video container = " << ui->videoExportContainerComboBox->currentText() << "\n";
			out << "Video codec = " << ui->videoExportCodecComboBox->currentText() << "\n";
			out << "Encoder preset = " << ui->videoExportPresetComboBox->currentText() << "\n";
			out << "Video quality (%) = " << ui->videoExportQualitySlider->value() << "\n";
			out << "Audio bitrate (kbps) = " << ui->videoExportAudioBitrateSpinBox->value() << "\n";
			out << "Name template = " << ui->outputFilenameTemplateEdit->text() << "\n";
			out << "Output conflict mode = " << ui->outputConflictModeComboBox->currentText() << "\n";
			out << "Open folder after export = " << ui->outputOpenFolderCheckBox->isChecked() << "\n";
			out << "Auto cleanup temp = " << ui->outputAutoCleanupTempCheckBox->isChecked() << "\n";
			out << "Timing message = " << timingMsg << "\n";
			out << "Process message = " << processMsg << "\n";
			txtFile.close();
			generatedFiles << txtPath;
		}
	}

	if(mode == EXPORT_REPORT_JSON || mode == EXPORT_REPORT_BOTH)
	{
		const QString jsonPath = basePath + ".json";
		QFile jsonFile(jsonPath);
		if(jsonFile.open(QIODevice::WriteOnly | QIODevice::Text))
		{
			QJsonObject root;
			root.insert("timestamp", QDateTime::currentDateTime().toString(Qt::ISODate));
			root.insert("status", statusText);
			root.insert("success", success);
			root.insert("canceled", canceled);
			root.insert("elapsedSeconds", elapsedSec);
			root.insert("audioOutput", QDir::toNativeSeparators(audioPath));
			root.insert("videoOutput", videoPath.isEmpty() ? QString("-") :
					QDir::toNativeSeparators(videoPath));
			root.insert("frameIn", static_cast<int>(firstFrame));
			root.insert("frameOut", static_cast<int>(firstFrame + std::max<long>(0, numFrames - 1)));
			root.insert("frameCount", static_cast<int>(numFrames));
			root.insert("samplingRate", ui->filerate_PD->currentText());
			root.insert("bitDepth", ui->bitDepthComboBox->currentText());
			root.insert("exportProfile", ui->videoExportTargetProfileComboBox->currentText());
			root.insert("videoMode", ui->videoExportModeComboBox->currentText());
			root.insert("videoSize", ui->videoExportResolutionComboBox->currentText());
			root.insert("displayAspectRatio", ui->videoExportAspectRatioComboBox->currentText());
			root.insert("videoContainer", ui->videoExportContainerComboBox->currentText());
			root.insert("videoCodec", ui->videoExportCodecComboBox->currentText());
			root.insert("encoderPreset", ui->videoExportPresetComboBox->currentText());
			root.insert("videoQualityPercent", ui->videoExportQualitySlider->value());
			root.insert("audioBitrateKbps", ui->videoExportAudioBitrateSpinBox->value());
			root.insert("nameTemplate", ui->outputFilenameTemplateEdit->text());
			root.insert("outputConflictMode", ui->outputConflictModeComboBox->currentText());
			root.insert("openFolderAfterExport", ui->outputOpenFolderCheckBox->isChecked());
			root.insert("autoCleanupTemp", ui->outputAutoCleanupTempCheckBox->isChecked());
			root.insert("timingMessage", timingMsg);
			root.insert("processMessage", processMsg);

			jsonFile.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
			jsonFile.close();
			generatedFiles << jsonPath;
		}
	}

	if(generatedFiles.isEmpty())
		return;

	Log() << "Export report saved: "
		  << generatedFiles.join(", ") << "\n";
}

QString MainWindow::BuildSourceDialogFilterForFormat(SourceFormat format) const
{
	switch(format)
	{
	case SOURCE_LIBAV:
		return tr("Video files (*.mp4 *.mov *.avi *.mkv *.mxf *.mpg *.mpeg);;All files (*)");
	case SOURCE_DPX:
		return tr("DPX frames (*.dpx);;All files (*)");
	case SOURCE_TIFF:
		return tr("TIFF frames (*.tif *.tiff);;All files (*)");
	case SOURCE_JPEG:
		return tr("JPEG frames (*.jpg *.jpeg *.JPG *.JPEG);;All files (*)");
	case SOURCE_PNG:
		return tr("PNG frames (*.png *.PNG);;All files (*)");
	case SOURCE_WAV:
		return tr("Synthetic (*.wav);;All files (*)");
	case SOURCE_OTHER_IMG:
		return tr("Image frames (*.dpx *.tif *.tiff *.jpg *.jpeg *.JPG *.JPEG *.png *.PNG);;All files (*)");
	case SOURCE_UNKNOWN:
	default:
		return tr("All files (*)");
	}
}

QString MainWindow::TryRelinkSourceInDirectory(
		const QString &missingSource,
		const QString &directory) const
{
	if(directory.trimmed().isEmpty())
		return QString();

	QFileInfo missingInfo(missingSource);
	const QString expectedFileName = missingInfo.fileName().trimmed();
	const QString expectedBaseName = missingInfo.completeBaseName().trimmed();
	const QString expectedSuffix = missingInfo.suffix().trimmed();

	QDir baseDir(directory);
	if(!baseDir.exists())
		return QString();

	if(!expectedFileName.isEmpty())
	{
		const QString directMatch = baseDir.filePath(expectedFileName);
		if(QFileInfo(directMatch).exists())
			return QFileInfo(directMatch).absoluteFilePath();
	}

	QDirIterator it(
			directory,
			QDir::Files | QDir::Readable | QDir::NoSymLinks,
			QDirIterator::Subdirectories);
	while(it.hasNext())
	{
		const QString candidatePath = it.next();
		QFileInfo candidateInfo(candidatePath);
		if(!expectedFileName.isEmpty() &&
				candidateInfo.fileName().compare(expectedFileName, Qt::CaseInsensitive) == 0)
			return candidateInfo.absoluteFilePath();
		if(!expectedBaseName.isEmpty() &&
				candidateInfo.completeBaseName().compare(expectedBaseName, Qt::CaseInsensitive) == 0 &&
				(expectedSuffix.isEmpty() ||
				 candidateInfo.suffix().compare(expectedSuffix, Qt::CaseInsensitive) == 0))
			return candidateInfo.absoluteFilePath();
	}

	return QString();
}

QString MainWindow::PromptRelinkProjectSource(
		const QString &projectFile,
		const QString &missingSource,
		SourceFormat format) const
{
	QString startDir = QFileInfo(missingSource).absolutePath();
	if(startDir.isEmpty())
		startDir = QFileInfo(projectFile).absolutePath();
	if(startDir.isEmpty())
		startDir = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
	const QString fileFilter = BuildSourceDialogFilterForFormat(format);

	while(true)
	{
		QMessageBox chooser(const_cast<MainWindow*>(this));
		chooser.setIcon(QMessageBox::Warning);
		chooser.setWindowTitle(tr("Bronbestand ontbreekt"));
		chooser.setText(tr("De bron uit dit project kon niet worden gevonden:\n%1")
				.arg(QDir::toNativeSeparators(missingSource)));
		chooser.setInformativeText(tr(
				"Kies een vervangend bronbestand of selecteer een map waarin "
				"AEO-Light automatisch naar een match zoekt."));
		QPushButton *chooseFileButton = chooser.addButton(
				tr("Zoek bestand..."), QMessageBox::ActionRole);
		QPushButton *chooseFolderButton = chooser.addButton(
				tr("Zoek map..."), QMessageBox::ActionRole);
		chooser.addButton(QMessageBox::Cancel);
		chooser.exec();

		if(chooser.clickedButton() == chooseFileButton)
		{
			const QString selectedFile = QFileDialog::getOpenFileName(
					const_cast<MainWindow*>(this),
					tr("Kies bronbestand"),
					startDir,
					fileFilter);
			if(!selectedFile.isEmpty())
				return selectedFile;
			continue;
		}

		if(chooser.clickedButton() == chooseFolderButton)
		{
			const QString selectedFolder = QFileDialog::getExistingDirectory(
					const_cast<MainWindow*>(this),
					tr("Kies map met bronbestanden"),
					startDir);
			if(selectedFolder.isEmpty())
				continue;

			const QString matchedSource =
					TryRelinkSourceInDirectory(missingSource, selectedFolder);
			if(!matchedSource.isEmpty())
				return matchedSource;

			QMessageBox::information(
					const_cast<MainWindow*>(this),
					tr("Geen match gevonden"),
					tr("Er is geen passend bronbestand gevonden in:\n%1")
							.arg(QDir::toNativeSeparators(selectedFolder)));
			startDir = selectedFolder;
			continue;
		}

		return QString();
	}
}

bool MainWindow::OpenProject(QString fn)
{
	pendingFrameSnedeProject.clear();
	if(LoadProjectSource(fn))
	{
		const bool ok = LoadProjectSettings(fn);
		if(ok)
		{
			currentProjectFile = QFileInfo(fn).absoluteFilePath();
			if(!framesnedeWindow.isNull())
				framesnedeWindow->setLinkedAeoProject(currentProjectFile);
			if(!suppressFrameSnedeLink)
				OpenLinkedFrameSnede();
		}
		return ok;
	}
	return false;
}

QString MainWindow::FrameCropProjectsFolder() const
{
	if(!framesnedeWindow.isNull() && !framesnedeWindow->projectFolder().isEmpty())
		return framesnedeWindow->projectFolder();
	QSettings settings;
	settings.beginGroup("default-folder");
	QString folder = settings.value("frame-crop-project").toString().trimmed();
	if(folder.isEmpty())
		folder = settings.value("project").toString().trimmed();
	settings.endGroup();
	return folder;
}

bool MainWindow::SameProjectPath(const QString &left, const QString &right) const
{
	if(left.trimmed().isEmpty() || right.trimmed().isEmpty())
		return false;
	const QFileInfo leftInfo(left);
	const QFileInfo rightInfo(right);
	const QString leftCanon = leftInfo.canonicalFilePath();
	const QString rightCanon = rightInfo.canonicalFilePath();
	if(!leftCanon.isEmpty() && !rightCanon.isEmpty())
		return leftCanon.compare(rightCanon, Qt::CaseInsensitive) == 0;
	return leftInfo.absoluteFilePath().compare(
			rightInfo.absoluteFilePath(), Qt::CaseInsensitive) == 0;
}

bool MainWindow::AeoProjectAlreadyOpen(const QString &path) const
{
	if(currentProjectFile.isEmpty() || !scan.inFile.IsReady())
		return false;
	if(SameProjectPath(currentProjectFile, path))
		return true;
	const QString cropName = framesnedeWindow.isNull()
			? QString() : framesnedeWindow->linkedProjectName();
	const QString openBase = QFileInfo(currentProjectFile).completeBaseName();
	const QString wantBase = QFileInfo(path).completeBaseName();
	if(!cropName.isEmpty() && cropName.compare(openBase, Qt::CaseInsensitive) == 0)
		return true;
	if(!wantBase.isEmpty() && wantBase.compare(openBase, Qt::CaseInsensitive) == 0
			&& (cropName.isEmpty() || cropName.compare(wantBase, Qt::CaseInsensitive) == 0))
		return true;
	return false;
}

QString MainWindow::FindLinkedCropProject() const
{
	if(!pendingFrameSnedeProject.isEmpty())
		return pendingFrameSnedeProject;
	const QString folder = FrameCropProjectsFolder();
	if(folder.isEmpty() || currentProjectFile.isEmpty())
		return QString();
	const QString wantBase = QFileInfo(currentProjectFile).completeBaseName();
	const QDir dir(folder);
	const QStringList files = dir.entryList(QStringList() << "*.json", QDir::Files);
	QString nameMatch;
	for(int i = 0; i < files.size(); ++i)
	{
		QFile file(dir.filePath(files.at(i)));
		if(!file.open(QIODevice::ReadOnly))
			continue;
		const QJsonObject project = QJsonDocument::fromJson(file.readAll()).object();
		file.close();
		QString name = project.value("name").toString().trimmed();
		if(name.isEmpty())
			name = QFileInfo(files.at(i)).completeBaseName();
		const QString aeo = project.value("aeo_project").toString().trimmed();
		if(!aeo.isEmpty() && SameProjectPath(aeo, currentProjectFile))
			return name;
		if(nameMatch.isEmpty() && name.compare(wantBase, Qt::CaseInsensitive) == 0)
			nameMatch = name;
	}
	return nameMatch;
}

void MainWindow::OpenStartingProject()
{
	Log() << "Opening starting project\n";
	bool openedStartingProject = false;
	if(!this->startingProjectFilename.isEmpty())
		openedStartingProject = this->OpenProject(this->startingProjectFilename);
	if(!openedStartingProject)
		PromptRestoreInterruptedSession();
}

bool MainWindow::LoadProjectSource(QString fn)
{
	QFile file(fn);
	if(!file.open(QIODevice::ReadOnly))
	{
		(void)QMessageBox::warning(this, tr("AEO-Light"),
				tr("Could not read project file:\n%1").arg(fn));
		return false;
	}
	QTextStream in(&file);   // we will serialize the data into the file
	bool foundSource = false;
	bool foundFormat = false;
	SourceFormat f = SOURCE_UNKNOWN;
	QString srcfn;

	while(!in.atEnd() && !(foundSource && foundFormat)) {
		QString line = in.readLine();
		QStringList fields = line.split(QRegularExpression("\\s*=\\s*"));
		if(fields.size() < 2) continue;
		QString key = fields[0];
		QString value = fields.mid(1).join("=");

		if(key.contains("Source Scan"))
		{
			foundSource = true;
			srcfn = value;
		}
		if(key.contains("Source Format"))
		{
			f = FilmScan::StrToSourceFormat(value.toStdString().c_str());
			foundFormat = true;
		}
	}
	file.close();

	if(!foundSource)
	{
		(void)QMessageBox::warning(this, tr("AEO-Light"),
				tr("This .aeo file doesn't contain the name of a source scan.\n"
				"(It was created by the former [save settings] action)."));
		return false;
	}
	QString sourcePath = srcfn;
	if(!QFileInfo(sourcePath).exists())
	{
		const QString relinked = PromptRelinkProjectSource(fn, sourcePath, f);
		if(relinked.isEmpty())
			return false;
		sourcePath = relinked;
	}

	if(!this->NewSource(sourcePath, f))
	{
		const QString relinked = PromptRelinkProjectSource(fn, sourcePath, f);
		if(relinked.isEmpty())
			return false;
		sourcePath = relinked;
		if(!this->NewSource(sourcePath, f))
			return false;
	}

	if(sourcePath != srcfn)
	{
		QMessageBox::information(
				this,
				tr("Bron tijdelijk herlinkt"),
				tr("De projectbron werd herlinkt naar:\n%1\n\n"
				   "Tip: sla het project opnieuw op om dit pad te bewaren.")
						.arg(QDir::toNativeSeparators(sourcePath)));
	}

	return true;
}

bool MainWindow::LoadProjectSettings(QString fn)
{
	QFile file(fn);
	if(!file.open(QIODevice::ReadOnly))
	{
		(void)QMessageBox::warning(this, tr("AEO-Light"),
				tr("Could not read project file:\n%1").arg(fn));
		return false;
	}
	QTextStream in(&file);   // we will serialize the data into the file

	bool deleteMe = false;
	bool needMask = false;
	bool gotMask = false;
	bool sawImageBanks = false;
	bool sawPictureBank = false;
	bool sawVideoExport = false;
	ImageProcTargetValues loadedOptical = imageProcOptical;
	ImageProcTargetValues loadedPicture = imageProcPicture;
	int loadedImageTarget = imageProcTargetMode;
	applyingProjectSettings = true;
	imageProcTargetSwitchLock = true;

	auto assignImageField = [](ImageProcTargetValues &values,
			const QString &field, const QString &fieldValue) -> bool
	{
		if(field == "Exposure") values.lift = fieldValue.toInt();
		else if(field == "Midtone") values.gamma = fieldValue.toInt();
		else if(field == "WhiteLevel") values.gain = fieldValue.toInt();
		else if(field == "RedScale") values.red = fieldValue.toInt();
		else if(field == "GreenScale") values.green = fieldValue.toInt();
		else if(field == "BlueScale") values.blue = fieldValue.toInt();
		else if(field == "ShadowR") values.shadowRed = fieldValue.toInt();
		else if(field == "ShadowG") values.shadowGreen = fieldValue.toInt();
		else if(field == "ShadowB") values.shadowBlue = fieldValue.toInt();
		else if(field == "Brightness") values.brightness = fieldValue.toInt();
		else if(field == "Contrast") values.contrast = fieldValue.toInt();
		else if(field == "CurveOn") values.thresholdOn = fieldValue.toInt() != 0;
		else if(field == "Curve") values.threshold = fieldValue.toInt();
		else if(field == "Soften") values.blur = fieldValue.toInt();
		else if(field == "Invert") values.negative = fieldValue.toInt() != 0;
		else if(field == "Gray") values.desaturate = fieldValue.toInt() != 0;
		else return false;
		return true;
	};

	while(!in.atEnd()) {
		QString line = in.readLine();
		QStringList fields = line.split(QRegularExpression("\\s*=\\s*"));
		if(fields.size() < 2) continue;
		QString key = fields[0];
		QString value = fields.mid(1).join("=");

		if(key.startsWith("Image Proc "))
		{
			const QString rest = key.mid(QString("Image Proc ").size());
			if(rest == "Target")
			{
				loadedImageTarget = ClampRangeInt(value.toInt(), 0, 1);
				sawImageBanks = true;
			}
			else if(rest.startsWith("Optical "))
			{
				if(assignImageField(loadedOptical, rest.mid(8), value))
					sawImageBanks = true;
			}
			else if(rest.startsWith("Picture "))
			{
				if(assignImageField(loadedPicture, rest.mid(8), value))
				{
					sawImageBanks = true;
					sawPictureBank = true;
				}
			}
			continue;
		}

		if (key == "Frame Rate")
		{
			int idx = ui->filmrate_PD->findText(value,Qt::MatchExactly);
			if(idx != -1) ui->filmrate_PD->setCurrentIndex(idx);
		}
		if (key == "Use Soundtrack")
			ui->OverlapSoundtrackCheckBox->setChecked(value.toInt());
		if (key == "Left Boundary" || key == "Left Bound")
			ui->leftSpinBox->setValue(value.toInt());
		if (key == "Right Boundary" || key == "Right Bound")
			ui->rightSpinBox->setValue(value.toInt());
		if (key == "Soundtrack Type")
		{
			int idx = ui->monostereo_PD->findText(value,Qt::MatchExactly);
			if(idx != -1) ui->monostereo_PD->setCurrentIndex(idx);
		}
		if (key == "Use Pix Track")
			ui->OverlapPixCheckBox->setChecked(value.toInt());
		if (key == "Left Pix Boundary" || key == "Left Pix Bound")
			ui->leftPixSpinBox->setValue(value.toInt());
		if (key == "Right Pix Boundary" || key == "Right Pix Bound")
			ui->rightPixSpinBox->setValue(value.toInt());
		if (key == "Left Pix Search Size")
			ui->leftPixSearchSlider->setValue(value.toInt());
		if (key == "Frame Pitch Start")
		{
			ui->framepitchstartSlider->setValue(value.toInt());
			ui->framepitchstartLabel->setText(
					QString::number(value.toInt()/1000.f,'f',3));
		}
		if (key == "Frame Pitch End")
			ui->FramePitchendSlider->setValue(value.toInt());
		if (key == "Video Frame Top")
			ui->videoFrameTopSlider->setValue(value.toInt());
		if (key == "Video Frame Bottom")
			ui->videoFrameBottomSlider->setValue(value.toInt());
		if (key == "Video Stable Crop")
			ui->videoStableCropCheckBox->setChecked(value.toInt());
		if (key == "Video Drift Sensitivity")
			ui->videoDriftSensitivitySlider->setValue(value.toInt());
		if (key == "Stabilization Method")
		{
			stabilizationMethod = ClampRangeInt(value.toInt(), 0, 1);
			if(stabilizationMethodCombo)
				stabilizationMethodCombo->setCurrentIndex(stabilizationMethod);
		}
		if (key == "Horizontal Picture Stabilization Max Shift")
			ui->horizontalPictureStabilizationMaxShiftSpinBox->setValue(value.toInt());
		if (key == "Horizontal Picture Stabilization Strength")
			ui->horizontalPictureStabilizationStrengthSlider->setValue(value.toInt());
		if (key == "Horizontal Picture Stabilization")
			ui->horizontalPictureStabilizationCheckBox->setChecked(value.toInt());
		if (key == "Vertical Perforation Max Shift")
			ui->verticalPerforationMaxShiftSpinBox->setValue(value.toInt());
		if (key == "Vertical Perforation Lock")
			ui->verticalPerforationLockCheckBox->setChecked(value.toInt());
		if (key == "Perforation Polarity")
			ui->perforationPolarityComboBox->setCurrentIndex(ClampRangeInt(
					value.toInt(),
					PERFORATION_POLARITY_AUTO,
					PERFORATION_POLARITY_BLACK_ON_WHITE));
		if (key == "Perforation Aware Stabilization")
			ui->perforationAwareStabilizationCheckBox->setChecked(value.toInt());
		if (key == "Overlap Search Size")
			ui->overlapSlider->setValue(value.toInt());
		if (key == "Overlap Lock")
			ui->HeightCalculateBtn->setChecked(value.toInt());
		if (key == "Lift")
			ui->liftSlider->setValue(value.toInt());
		if (key == "Gamma")
			ui->gammaSlider->setValue(value.toInt());
		if (key == "Gain")
			ui->gainSlider->setValue(value.toInt());
		if (key == "Red Balance")
			ui->redBalanceSlider->setValue(value.toInt());
		if (key == "Green Balance")
			ui->greenBalanceSlider->setValue(value.toInt());
		if (key == "Blue Balance")
			ui->blueBalanceSlider->setValue(value.toInt());
		if (key == "S-Curve Value")
			ui->thresholdSlider->setValue(value.toInt());
		if (key == "S-Curve On")
			ui->threshBox->setChecked(value.toInt());
		if (key == "Blur")
			ui->blurSlider->setValue(value.toInt());
		if (key == "Negative")
			ui->negBox->setChecked(value.toInt());
		if (key == "Desaturate")
			ui->desatBox->setChecked(value.toInt());

		if (key == "Calibrate")
		{
			ui->CalEnableCB->setChecked(value.toInt());
			needMask = true;
		}

		#ifdef SAVE_CALIBRATION_MASK_IN_PROJECT
		if(key == "Calibration Mask")
		{
			QByteArray bytes = qUncompress(value.toUtf8());
			const char *cmask = bytes.constData();
			const float *mask = reinterpret_cast<const float *>(cmask);
			frame_window->SetCalibrationMask(mask);
			gotMask = true;
		}
		#endif

		// Extraction Settings
		if (key == "Export Frame In")
			ui->frameInSpinBox->setValue(value.toInt());
		if (key == "Export Frame Out")
			ui->frameOutSpinBox->setValue(value.toInt());
		if (key == "Export Sampling Rate")
		{
			int idx = ui->filerate_PD->findText(value,Qt::MatchExactly);
			if(idx != -1) ui->filerate_PD->setCurrentIndex(idx);
		}
		if (key == "Export Bit Depth")
		{
			int idx = ui->bitDepthComboBox->
					findText(value,Qt::MatchExactly);
			if(idx != -1) ui->bitDepthComboBox->setCurrentIndex(idx);
		}
		// This is probably more of a source setting than an export setting:
		if (key == "Timecode Advance")
			ui->advance_CB->setCurrentIndex(value.toInt());

		if (key == "Export XML Sidecar")
		{
			int idx = ui->xmlSidecarComboBox->
					findText(value,Qt::MatchExactly);
			if(idx != -1) ui->xmlSidecarComboBox->setCurrentIndex(idx);
		}
		if (key == "Output Filename Template")
			ui->outputFilenameTemplateEdit->setText(value);
		if (key == "Output Conflict Mode")
			ui->outputConflictModeComboBox->setCurrentIndex(
					ClampRangeInt(value.toInt(), 0, 1));
		if (key == "Output Open Folder")
			ui->outputOpenFolderCheckBox->setChecked(value.toInt());
		if (key == "Output Auto Cleanup Temp")
			ui->outputAutoCleanupTempCheckBox->setChecked(value.toInt());
		if (key == "Output Export Report Mode")
			ui->outputExportReportModeComboBox->setCurrentIndex(
					ClampRangeInt(value.toInt(),
							EXPORT_REPORT_OFF,
							EXPORT_REPORT_BOTH));
		if (key == "Queue Batch Report Mode")
			ui->queueBatchReportModeComboBox->setCurrentIndex(
					ClampRangeInt(value.toInt(),
							QUEUE_BATCH_REPORT_OFF,
							QUEUE_BATCH_REPORT_BOTH));

		if (key == "Audio Output")
			ui->audioOutputFilenameEdit->setText(value);
		if (key == "Output Audio" && ui->outputAudioCheckBox)
			ui->outputAudioCheckBox->setChecked(value.toInt());
		if (key == "Output Video")
			ui->outputVideoCheckBox->setChecked(value.toInt());
		if (key == "Video Output")
			ui->videoOutputFilenameEdit->setText(value);
		if (key == "Audio Quality Preset")
		{
			audioQualityPresetSyncLock = true;
			ui->audioQualityPresetComboBox->setCurrentIndex(ClampRangeInt(
					value.toInt(),
					AUDIO_QUALITY_PRESET_COMPACT,
					AUDIO_QUALITY_PRESET_CUSTOM));
			audioQualityPresetSyncLock = false;
		}
		if (key == "Audio Only Quality Preset")
		{
			audioOnlyQualityPresetSyncLock = true;
			ui->audioOnlyQualityPresetComboBox->setCurrentIndex(ClampRangeInt(
					value.toInt(),
					AUDIO_QUALITY_PRESET_COMPACT,
					AUDIO_QUALITY_PRESET_CUSTOM));
			audioOnlyQualityPresetSyncLock = false;
		}
		if (key == "Video Export Mode")
		{
			videoExportMode = ClampRangeInt(
					value.toInt(), SIMPLE_EXPORT_FAST, SIMPLE_EXPORT_ULTRA);
			sawVideoExport = true;
		}
		if (key == "Video Container")
		{
			videoContainerMode = ClampRangeInt(
					value.toInt(), VIDEO_CONTAINER_MP4, VIDEO_CONTAINER_MKV);
			sawVideoExport = true;
		}
		if (key == "Video Codec")
		{
			videoCodecMode = ClampRangeInt(
					value.toInt(), VIDEO_CODEC_H264, VIDEO_CODEC_MPEG4);
			sawVideoExport = true;
		}
		if (key == "Video Resolution")
		{
			videoResolutionMode = ClampRangeInt(
					value.toInt(),
					VIDEO_RESOLUTION_SOURCE,
					VIDEO_RESOLUTION_3840X2160);
			sawVideoExport = true;
		}
		if (key == "Video Aspect")
		{
			videoAspectRatioMode = ClampRangeInt(
					value.toInt(),
					VIDEO_ASPECT_RATIO_SOURCE,
					VIDEO_ASPECT_RATIO_2_76);
			sawVideoExport = true;
		}
		if (key == "Video Quality")
		{
			videoQualityPercent = ClampRangeInt(value.toInt(), 1, 100);
			sawVideoExport = true;
		}
		if (key == "Video Audio Bitrate")
		{
			videoAudioBitrateKbps = ClampRangeInt(value.toInt(), 96, 512);
			sawVideoExport = true;
		}
		if (key == "Video Preset")
		{
			videoPresetMode = ClampRangeInt(value.toInt(), 0, 2);
			sawVideoExport = true;
		}
		if (key == "Video AV Offset")
			ui->videoAvOffsetCheckBox->setChecked(value.toInt());
		if (key == "Video Flip Horizontal")
			ui->outputFlipHorizontalCheckBox->setChecked(value.toInt());
		if (key == "Video Flip Vertical")
			ui->outputFlipVerticalCheckBox->setChecked(value.toInt());
		if (key == "Output Rotation")
			ui->outputRotationComboBox->setCurrentIndex(
					ClampRangeInt(value.toInt(), 0, 3));
		if (key == "Auto Optimize Frames")
		{
			autoOptimizeFramesEnabled = value.toInt() != 0;
			sawVideoExport = true;
		}
		if (key == "Auto Optimize Video")
		{
			autoOptimizeVideoEnabled = value.toInt() != 0;
			sawVideoExport = true;
		}
		if (key == "Auto Optimize Color")
		{
			autoOptimizeColorEnabled = value.toInt() != 0;
			sawVideoExport = true;
		}
		if (key == "Auto Optimize Contrast")
		{
			autoOptimizeContrastEnabled = value.toInt() != 0;
			sawVideoExport = true;
		}
		if (key == "Auto Optimize Profile")
		{
			autoOptimizeProfileMode = ClampRangeInt(value.toInt(), 0, 2);
			sawVideoExport = true;
		}
		if (key == "Auto Contrast Level")
		{
			autoContrastLevel = ClampRangeInt(value.toInt(), 0, 100);
			sawVideoExport = true;
		}
		if (key == "Auto Color Level")
		{
			autoColorLevel = ClampRangeInt(value.toInt(), 0, 100);
			sawVideoExport = true;
		}
		if (key == "Scan Rotation On")
			ui->rotateCheckbox->setChecked(value.toInt());
		if (key == "Scan Rotation Degrees")
			ui->degreeSpinBox->setValue(value.toDouble());

		// View Settings
		if (key == "View Zoom")
			ui->waveformZoomCheckBox->setChecked(value.toInt());
		if (key == "View Overlap")
			ui->showOverlapCheckBox->setChecked(value.toInt());
		if (key == "View Soundtrack Only")
			ui->showSoundtrackOnlyCheckBox->setChecked(value.toInt());
		if (key == "View Auto Detect Line")
			ui->showAutoDetectLineCheckBox->setChecked(value.toInt());
		if (key == "View Frame")
			ui->frame_numberSpinBox->setValue(value.toInt());
		if (key == "FrameSnede Project")
			pendingFrameSnedeProject = value.trimmed();

		if(key.contains("DeleteMe"))
			deleteMe = (value.contains("true"));
	}

	file.close();
	if(deleteMe) file.remove();

	if(gotMask)
		ui->CalEnableCB->setEnabled(true);
	else if(needMask)
		QTimer::singleShot(20, this, SLOT(on_CalBtn_clicked()));

	on_OverlapPixCheckBox_clicked(ui->OverlapPixCheckBox->isChecked());
	NormalizeVideoCropControls(true);
	UpdateVideoCropLabels();
	UpdateVideoStabilizationControls();
	UpdateHorizontalPictureStabilizationControls();
	outputConflictMode = ClampRangeInt(
			ui->outputConflictModeComboBox->currentIndex(), 0, 1);
	outputOpenFolderAfterExport = ui->outputOpenFolderCheckBox->isChecked();
	autoCleanupTempFilesEnabled = ui->outputAutoCleanupTempCheckBox->isChecked();
	exportReportMode = ClampRangeInt(
			ui->outputExportReportModeComboBox->currentIndex(),
			EXPORT_REPORT_OFF,
			EXPORT_REPORT_BOTH);
	queueBatchReportMode = ClampRangeInt(
			ui->queueBatchReportModeComboBox->currentIndex(),
			QUEUE_BATCH_REPORT_OFF,
			QUEUE_BATCH_REPORT_BOTH);

	if(sawImageBanks)
	{
		imageProcOptical = loadedOptical;
		// A project without a picture look starts neutral. Keeping the previous
		// picture look made the scan too bright until Neutral was chosen.
		imageProcPicture = sawPictureBank ? loadedPicture : FactoryImageProcTarget();
		imageProcTargetMode = loadedImageTarget;
		imageProcTargetsLoaded = true;
		imageProcTargetSwitchLock = true;
		if(imageProcTargetCombo)
			imageProcTargetCombo->setCurrentIndex(imageProcTargetMode);
		ApplyImageProcTargetToControls(ActiveImageProcTarget());
		imageProcTargetSwitchLock = false;
	}
	else
	{
		CaptureImageProcTargetFromControls(imageProcOptical);
		imageProcPicture = FactoryImageProcTarget();
		imageProcTargetsLoaded = true;
		ApplyImageProcTargetToControls(ActiveImageProcTarget());
	}
	if(sawVideoExport)
		UpdateVideoExportControls();
	UpdateExtractOutputControls();
	GPU_Params_Update(1);
	horizontalPictureStabilizationReferenceReady = false;
	verticalPerforationReferenceReady = false;
	if(scan.inFile.IsReady())
	{
		const int firstLoaded = int(scan.inFile.FirstFrame());
		const int lastLoaded = int(scan.inFile.LastFrame());
		ui->frameInSpinBox->setMinimum(firstLoaded);
		ui->frameInSpinBox->setMaximum(lastLoaded);
		ui->frameOutSpinBox->setMinimum(firstLoaded);
		ui->frameOutSpinBox->setMaximum(lastLoaded);
		const int frameIn = std::max(firstLoaded,
				std::min(lastLoaded, ui->frameInSpinBox->value()));
		const int frameOut = std::max(frameIn,
				std::min(lastLoaded, ui->frameOutSpinBox->value()));
		ui->frameInSpinBox->setValue(frameIn);
		ui->frameOutSpinBox->setValue(frameOut);
	}
	if(ui->frame_numberSpinBox && scan.inFile.IsReady())
		Load_Frame_Texture(ui->frame_numberSpinBox->value());
	imageProcTargetSwitchLock = false;
	applyingProjectSettings = false;

	return true;
}


void MainWindow::on_saveprojectButton_clicked()
{
	QString savDir;

	if(this->prevProjectDir.isEmpty())
	{
		QSettings settings;
		settings.beginGroup("default-folder");
		savDir = settings.value("project").toString();
		if(savDir.isEmpty())
		{
			savDir = QStandardPaths::writableLocation(
						QStandardPaths::DocumentsLocation);
		}
		settings.endGroup();
	}
	else
	{
		savDir = this->prevProjectDir;
	}

	if(!framesnedeWindow.isNull() && !framesnedeWindow->projectFolder().isEmpty())
		savDir = framesnedeWindow->projectFolder();
	if(!sharedProjectName.isEmpty())
		savDir = QDir(savDir).filePath(sharedProjectName + ".aeo");

	QString fileName = QFileDialog::getSaveFileName(this,
			tr("Save AEO Light Project"), savDir,
			tr("AEO Settings Files (*.aeo)"));

	if(fileName.isEmpty()) return;

	saveproject(fileName);
	this->prevProjectDir = QFileInfo(fileName).absolutePath();
}

void MainWindow::on_loadprojectButton_clicked()
{
	QString prjDir;

	if(this->prevProjectDir.isEmpty())
	{
		QSettings settings;
		settings.beginGroup("default-folder");
		prjDir = settings.value("project").toString();
		if(prjDir.isEmpty())
		{
			prjDir = QStandardPaths::writableLocation(
						QStandardPaths::DocumentsLocation);
		}
		settings.endGroup();
	}
	else
	{
		prjDir = this->prevProjectDir;
	}

	QString fileName = QFileDialog::getOpenFileName(this,
			tr("Open AEO Light Project"), prjDir,
			tr("AEO Settings Files (*.aeo)"));

	if(fileName.isEmpty()) return;

	this->OpenProject(fileName);
	this->prevProjectDir = QFileInfo(fileName).absolutePath();
}

void MainWindow::on_loadSettingsButton_clicked()
{
	QString prjDir;

	if(this->prevProjectDir.isEmpty())
	{
		QSettings settings;
		settings.beginGroup("default-folder");
		prjDir = settings.value("project").toString();
		if(prjDir.isEmpty())
		{
			prjDir = QStandardPaths::writableLocation(
						QStandardPaths::DocumentsLocation);
		}
		settings.endGroup();
	}
	else
	{
		prjDir = this->prevProjectDir;
	}

	QString fileName = QFileDialog::getOpenFileName(this,
			tr("Open AEO Light Project"), prjDir,
			tr("AEO Settings Files (*.aeo)"));

	if(fileName.isEmpty()) return;

	this->LoadProjectSettings(fileName);
	this->prevProjectDir = QFileInfo(fileName).absolutePath();
}

void MainWindow::on_loadLastSettingsButton_clicked()
{
	LoadLastUsedSettingsSnapshot();
}

void MainWindow::on_queueSavePresetButton_clicked()
{
	SaveQueuePreset();
}

void MainWindow::on_queueLoadPresetButton_clicked()
{
	LoadQueuePreset();
}

void MainWindow::on_queueDeletePresetButton_clicked()
{
	DeleteQueuePreset();
}


//*********************Sequence & Track Selection UI **************************
void MainWindow::on_leftPixSlider_sliderMoved(int position)
{
	ui->leftPixSpinBox->setValue(position);
	RefreshLeftPixSearchLabel();
	horizontalPictureStabilizationReferenceReady = false;
	horizontalPictureStabilizationCurrentShiftPixels = 0.0f;
	verticalPerforationReferenceReady = false;
	verticalPerforationCurrentShiftPixels = 0.0f;
}

void MainWindow::on_rightPixSlider_sliderMoved(int position)
{
	ui->rightPixSpinBox->setValue(position);
	RefreshLeftPixSearchLabel();
	horizontalPictureStabilizationReferenceReady = false;
	horizontalPictureStabilizationCurrentShiftPixels = 0.0f;
	verticalPerforationReferenceReady = false;
	verticalPerforationCurrentShiftPixels = 0.0f;
}

void MainWindow::on_leftPixSpinBox_valueChanged(int arg1)
{
	ui->leftPixSlider->setValue(arg1);
	RefreshLeftPixSearchLabel();
	horizontalPictureStabilizationReferenceReady = false;
	horizontalPictureStabilizationCurrentShiftPixels = 0.0f;
	verticalPerforationReferenceReady = false;
	verticalPerforationCurrentShiftPixels = 0.0f;
	GPU_Params_Update(1);
	PushSharedPictureSizeToCrop();
}

void MainWindow::on_rightPixSpinBox_valueChanged(int arg1)
{
	ui->rightPixSlider->setValue(arg1);
	RefreshLeftPixSearchLabel();
	horizontalPictureStabilizationReferenceReady = false;
	horizontalPictureStabilizationCurrentShiftPixels = 0.0f;
	verticalPerforationReferenceReady = false;
	verticalPerforationCurrentShiftPixels = 0.0f;
	GPU_Params_Update(1);
	PushSharedPictureSizeToCrop();
}

void MainWindow::on_leftSpinBox_valueChanged(int arg1)
{
	ui->leftSlider->setValue(arg1);
	GPU_Params_Update(1);
}

void MainWindow::on_rightSpinBox_valueChanged(int arg1)
{
	ui->rightSlider->setValue(arg1);
	GPU_Params_Update(1);
}
void MainWindow::on_leftSlider_sliderMoved(int position)
{
	ui->leftSpinBox->setValue(position);
}
void MainWindow::on_rightSlider_sliderMoved(int position)
{
	ui->rightSpinBox->setValue(position);
}
void MainWindow::on_playSlider_sliderMoved(int position)
{
	FrameTexture *ft;

	if(position > ui->frame_numberSpinBox->minimum())
	{
		Load_Frame_Texture(position-1);
	}
	Load_Frame_Texture(position);
	ui->frame_numberSpinBox->setValue(position);
	ui->frameNumberTimeCodeLabel->setText( Compute_Timecode_String(position));
	SyncPreviewFrameControls();

}
void MainWindow::on_markinButton_clicked()
{
	ui->frameInSpinBox->setValue(
			this->scan.inFile.FirstFrame()+ui->playSlider->value());
}

void MainWindow::on_markoutButton_clicked()
{
	ui->frameOutSpinBox->setValue(
			this->scan.inFile.FirstFrame()+ui->playSlider->value());

}

void MainWindow::on_framepitchstartSlider_valueChanged(int value)
{
	NormalizePitchControls(true);
	ui->framepitchstartLabel->setText(
			QString::number(ui->framepitchstartSlider->value()/1000.f,'f',3));
	ui->framePitchLabel->setText(
			QString::number(ui->FramePitchendSlider->value()/1000.f,'f',3));
	GPU_Params_Update(1);
}

void MainWindow::on_videoFrameTopSlider_valueChanged(int value)
{
	NormalizeVideoCropControls(true);
	UpdateVideoCropLabels();
	GPU_Params_Update(1);
	PushSharedPictureSizeToCrop();
}

void MainWindow::on_videoFrameBottomSlider_valueChanged(int value)
{
	NormalizeVideoCropControls(false);
	UpdateVideoCropLabels();
	GPU_Params_Update(1);
	PushSharedPictureSizeToCrop();
}

void MainWindow::on_videoStableCropCheckBox_clicked(bool checked)
{
	videoUseStableFrameCrop = checked;
	UpdateVideoStabilizationControls();
}

void MainWindow::on_videoDriftSensitivitySlider_valueChanged(int value)
{
	videoDriftSensitivityFactor = std::max(0.1f, value / 100.0f);
	UpdateVideoStabilizationControls();
}

void MainWindow::on_horizontalPictureStabilizationCheckBox_clicked(bool checked)
{
	Q_UNUSED(checked);
	horizontalPictureStabilizationReferenceReady = false;
	horizontalPictureStabilizationCurrentShiftPixels = 0.0f;
	verticalPerforationReferenceReady = false;
	verticalPerforationCurrentShiftPixels = 0.0f;
	UpdateHorizontalPictureStabilizationControls();
	GPU_Params_Update(1);
}

void MainWindow::on_horizontalPictureStabilizationStrengthSlider_valueChanged(int value)
{
	Q_UNUSED(value);
	UpdateHorizontalPictureStabilizationControls();
	GPU_Params_Update(1);
}

void MainWindow::on_horizontalPictureStabilizationMaxShiftSpinBox_valueChanged(int arg1)
{
	Q_UNUSED(arg1);
	UpdateHorizontalPictureStabilizationControls();
	GPU_Params_Update(1);
}

void MainWindow::on_perforationAwareStabilizationCheckBox_clicked(bool checked)
{
	Q_UNUSED(checked);
	horizontalPictureStabilizationReferenceReady = false;
	horizontalPictureStabilizationCurrentShiftPixels = 0.0f;
	verticalPerforationReferenceReady = false;
	verticalPerforationCurrentShiftPixels = 0.0f;
	UpdateHorizontalPictureStabilizationControls();
	GPU_Params_Update(1);
}

void MainWindow::on_perforationPolarityComboBox_currentIndexChanged(int index)
{
	Q_UNUSED(index);
	horizontalPictureStabilizationReferenceReady = false;
	verticalPerforationReferenceReady = false;
	UpdateHorizontalPictureStabilizationControls();
	GPU_Params_Update(1);
}

void MainWindow::on_verticalPerforationLockCheckBox_clicked(bool checked)
{
	Q_UNUSED(checked);
	verticalPerforationReferenceReady = false;
	verticalPerforationCurrentShiftPixels = 0.0f;
	UpdateHorizontalPictureStabilizationControls();
	GPU_Params_Update(1);
}

void MainWindow::on_verticalPerforationMaxShiftSpinBox_valueChanged(int value)
{
	Q_UNUSED(value);
	UpdateHorizontalPictureStabilizationControls();
	GPU_Params_Update(1);
}

void MainWindow::on_overlapSlider_valueChanged(int value)
{
	ui->overlap_label->setText(QString::number(value/100.f,'f',2));
	GPU_Params_Update(1);
}

void MainWindow::NormalizePitchControls(bool startChanged)
{
	if(pitchControlSyncLock) return;
	pitchControlSyncLock = true;

	const int minTick = ui->framepitchstartSlider->minimum();
	const int maxTick = ui->framepitchstartSlider->maximum();
	const int minPitchWindowTicks = 20; // keep at least 2% pitch window
	// Pitch sliders are stored in thousandths of frame height.
	// Clamp against full-frame span (1.0 = 1000), not slider max (0.35).
	const int maxCombinedTicks = 1000 - minPitchWindowTicks;

	int start = ui->framepitchstartSlider->value();
	int end = ui->FramePitchendSlider->value();

	start = std::max(minTick, std::min(maxTick, start));
	end = std::max(minTick, std::min(maxTick, end));

	if(start + end > maxCombinedTicks)
	{
		// Keep the opposite control stable while fine-tuning.
		if(startChanged)
			start = maxCombinedTicks - end;
		else
			end = maxCombinedTicks - start;
	}

	start = std::max(minTick, std::min(maxTick, start));
	end = std::max(minTick, std::min(maxTick, end));

	{
		QSignalBlocker lockStart(ui->framepitchstartSlider);
		QSignalBlocker lockEnd(ui->FramePitchendSlider);
		ui->framepitchstartSlider->setValue(start);
		ui->FramePitchendSlider->setValue(end);
	}

	pitchControlSyncLock = false;
}

void MainWindow::NormalizeVideoCropControls(bool topChanged)
{
	if(videoCropControlSyncLock) return;
	videoCropControlSyncLock = true;

	const int minTick = ui->videoFrameTopSlider->minimum();
	const int maxTick = ui->videoFrameTopSlider->maximum();
	const int minCropWindowTicks = 20; // keep at least 2% visible frame
	const int maxCombinedTicks = maxTick - minCropWindowTicks;

	int top = ui->videoFrameTopSlider->value();
	int bottom = ui->videoFrameBottomSlider->value();

	top = std::max(minTick, std::min(maxTick, top));
	bottom = std::max(minTick, std::min(maxTick, bottom));

	if(top + bottom > maxCombinedTicks)
	{
		// Clamp only the slider being dragged so the opposite control
		// stays stable for fine framing adjustments.
		if(topChanged)
			top = maxCombinedTicks - bottom;
		else
			bottom = maxCombinedTicks - top;
	}

	top = std::max(minTick, std::min(maxTick, top));
	bottom = std::max(minTick, std::min(maxTick, bottom));

	{
		QSignalBlocker lockTop(ui->videoFrameTopSlider);
		QSignalBlocker lockBottom(ui->videoFrameBottomSlider);
		ui->videoFrameTopSlider->setValue(top);
		ui->videoFrameBottomSlider->setValue(bottom);
	}

	videoCropControlSyncLock = false;
}

void MainWindow::UpdateVideoCropLabels()
{
	ui->videoFrameTopLabel->setText(
			QString::number(ui->videoFrameTopSlider->value()/1000.f,'f',2));
	ui->videoFrameBottomLabel->setText(
			QString::number(ui->videoFrameBottomSlider->value()/1000.f,'f',2));
}

void MainWindow::UpdateVideoStabilizationControls()
{
	int sliderValue = ui->videoDriftSensitivitySlider->value();
	sliderValue = std::max(ui->videoDriftSensitivitySlider->minimum(),
			std::min(ui->videoDriftSensitivitySlider->maximum(), sliderValue));

	videoDriftSensitivityFactor = std::max(0.1f, sliderValue / 100.0f);
	videoUseStableFrameCrop = ui->videoStableCropCheckBox->isChecked();

	ui->videoDriftSensitivityLabel->setText(
			QString("%1x").arg(videoDriftSensitivityFactor, 0, 'f', 2));

	const bool adaptiveMode = !videoUseStableFrameCrop;
	ui->videoDriftSensitivitySlider->setEnabled(adaptiveMode);
	ui->videoDriftSensitivityLabel->setEnabled(adaptiveMode);
}

QString MainWindow::BuildLeftPixSearchLabelText() const
{
	const int configuredRadius = std::max(4, ui->leftPixSearchSlider->value());
	if(!scan.inFile.IsReady())
		return QString("%1 px (%2w)")
				.arg(configuredRadius)
				.arg(configuredRadius * 2 + 1);

	const int width = std::max(1, static_cast<int>(scan.inFile.Width()));
	int left = std::max(0, std::min(width - 1, ui->leftPixSpinBox->value()));
	int right = std::max(0, std::min(width - 1, ui->rightPixSpinBox->value()));
	if(right < left) std::swap(left, right);
	const int maxRadius = std::max(4, right - left - 2);
	const int activeRadius = std::min(std::max(4, configuredRadius), maxRadius);
	const int searchStart = std::max(left + 1, left - activeRadius);
	const int searchEnd = std::min(right - 1, left + activeRadius);
	const int zoneWidth = std::max(0, searchEnd - searchStart + 1);
	return QString("%1 px (%2w)")
			.arg(activeRadius)
			.arg(zoneWidth);
}

void MainWindow::RefreshLeftPixSearchLabel()
{
	ui->leftPixSearchValueLabel->setText(BuildLeftPixSearchLabelText());
	ui->leftPixSearchValueLabel->setToolTip(
			tr("Linker lijn zoekradius in px; w = effectieve zoekbreedte in px."));
}

void MainWindow::SetupStabilizationMethodChoice()
{
	if(stabilizationMethodCombo || !ui || !ui->horizontalPictureStabilizationCheckBox)
		return;
	QWidget *parent = ui->horizontalPictureStabilizationCheckBox->parentWidget();
	if(!parent)
		return;
	stabilizationMethodCombo = new QComboBox(parent);
	stabilizationMethodCombo->addItem(tr("Perforatie Frame crop"), 0);
	stabilizationMethodCombo->addItem(tr("Picture-strip"), 1);
	stabilizationMethodCombo->setToolTip(tr(
			"Perforatie Frame crop volgt de perforatie-instellingen van Frame crop. Picture-strip is de vorige stabilisatie."));
	stabilizationMethodCombo->setCurrentIndex(stabilizationMethod);
	if(QGridLayout *grid = qobject_cast<QGridLayout *>(parent->layout()))
	{
		QLabel *label = new QLabel(tr("Stabilisatiemethode"), parent);
		label->setAlignment(Qt::AlignRight | Qt::AlignTrailing | Qt::AlignVCenter);
		grid->addWidget(label, 7, 0);
		grid->addWidget(stabilizationMethodCombo, 7, 1, 1, 3);
	}
	connect(stabilizationMethodCombo.data(),
			static_cast<void (QComboBox::*)(int)>(&QComboBox::currentIndexChanged),
			this,
			[this](int index)
	{
		stabilizationMethod = ClampRangeInt(index, 0, 1);
		horizontalPictureStabilizationReferenceReady = false;
		verticalPerforationReferenceReady = false;
		UpdateHorizontalPictureStabilizationControls();
		if(ui->frame_numberSpinBox && scan.inFile.IsReady())
			Load_Frame_Texture(ui->frame_numberSpinBox->value());
	});
}

void MainWindow::ReadFrameCropPerforationSettings(
		QString &side, QString &edge, int &sensitivity, int &bandPercent) const
{
	side = QString("auto");
	edge = QString("dark");
	sensitivity = 50;
	bandPercent = 36;
	if(!framesnedeWindow.isNull())
	{
		framesnedeWindow->currentPerforationSettings(side, edge, sensitivity, bandPercent);
		if(side.isEmpty())
			side = QString("auto");
		if(edge.isEmpty())
			edge = QString("dark");
		return;
	}
	QString projectName = pendingFrameSnedeProject;
	if(projectName.isEmpty() && !framesnedeWindow.isNull())
		projectName = framesnedeWindow->linkedProjectName();
	if(projectName.isEmpty())
		return;
	QString folder;
	if(!framesnedeWindow.isNull())
		folder = framesnedeWindow->projectFolder();
	if(folder.isEmpty())
	{
		QSettings settings;
		settings.beginGroup("default-folder");
		folder = settings.value("frame-crop-project").toString().trimmed();
		if(folder.isEmpty())
			folder = settings.value("project").toString().trimmed();
		settings.endGroup();
	}
	QFile file(QDir(folder).filePath(projectName + ".json"));
	if(!file.open(QIODevice::ReadOnly))
		return;
	const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
	file.close();
	if(!doc.isObject())
		return;
	const QJsonObject obj = doc.object();
	const QString savedSide = obj.value("side").toString();
	if(!savedSide.isEmpty())
		side = savedSide;
	const QString savedEdge = obj.value("edge").toString();
	if(!savedEdge.isEmpty())
		edge = savedEdge;
	if(obj.contains("sensitivity"))
		sensitivity = ClampRangeInt(int(obj.value("sensitivity").toDouble() + 0.5), 0, 100);
	if(obj.contains("band"))
	{
		const double band = obj.value("band").toDouble(0.36);
		bandPercent = ClampRangeInt(int((band <= 1.0 ? band * 100.0 : band) + 0.5), 8, 50);
	}
}

bool MainWindow::EstimateFrameCropPerforationAnchor(
		long absoluteFrameNumber, float &centerX, float &centerY)
{
	if(!scan.inFile.IsReady())
		return false;
	const int width = static_cast<int>(scan.inFile.Width());
	const int height = static_cast<int>(scan.inFile.Height());
	if(width < 16 || height < 16)
		return false;
	horizontalPictureStabilizationFrameBuffer = scan.inFile.GetFrame(
			absoluteFrameNumber, horizontalPictureStabilizationFrameBuffer);
	if(!horizontalPictureStabilizationFrameBuffer)
		return false;

	QString side;
	QString edge;
	int sensitivity = 50;
	int bandPercent = 36;
	ReadFrameCropPerforationSettings(side, edge, sensitivity, bandPercent);
	sensitivity = ClampRangeInt(sensitivity, 0, 100);
	bandPercent = ClampRangeInt(bandPercent, 8, 50);

	auto sample = [&](int x, int y) -> double
	{
		return horizontalPictureStabilizationFrameBuffer[long(y) * width + x] * 255.0;
	};

	auto findOnSide = [&](const QString &which, const QString &edgeMode,
			float &xOut, float &yOut, double &scoreOut) -> bool
	{
		int x0 = 0;
		int y0 = 0;
		int bandW = width;
		int bandH = height;
		if(which == "left")
			bandW = std::max(8, std::min(width, width * bandPercent / 100));
		else if(which == "right")
		{
			bandW = std::max(8, std::min(width, width * bandPercent / 100));
			x0 = width - bandW;
		}
		else if(which == "top")
			bandH = std::max(8, std::min(height, height * bandPercent / 100));
		else if(which == "bottom")
		{
			bandH = std::max(8, std::min(height, height * bandPercent / 100));
			y0 = height - bandH;
		}
		else
			return false;

		int hist[256];
		std::fill(hist, hist + 256, 0);
		int samples = 0;
		for(int y = y0; y < y0 + bandH; y += 2)
		{
			for(int x = x0; x < x0 + bandW; x += 2)
			{
				const int level = ClampRangeInt(int(sample(x, y) + 0.5), 0, 255);
				++hist[level];
				++samples;
			}
		}
		if(samples < 16)
			return false;
		const int rank = std::max(1, samples * 30 / 100);
		int seen = 0;
		int background = 0;
		for(int level = 0; level < 256; ++level)
		{
			seen += hist[level];
			if(seen >= rank)
			{
				background = level;
				break;
			}
		}

		const double shift = double(sensitivity) - 50.0;
		const double bandLimit = 58.0 + shift * 0.8;
		double threshold = 0.0;
		if(edgeMode == "clear")
		{
			if(background < 70.0)
				return false;
			threshold = std::min(245.0, double(background) + std::max(8.0, 20.0 - shift * 0.10));
		}
		else
		{
			if(double(background) > bandLimit)
				return false;
			threshold = std::max(96.0, std::min(210.0, double(background) + 70.0));
		}

		const int bandArea = bandW * bandH;
		const int minArea = std::max(36, int(bandArea * 0.0015));
		const int maxArea = std::max(minArea + 1, int(bandArea * 0.28));
		std::vector<unsigned char> mask(size_t(bandArea), 0);
		for(int y = 0; y < bandH; ++y)
		{
			for(int x = 0; x < bandW; ++x)
			{
				if(sample(x0 + x, y0 + y) >= threshold)
					mask[size_t(y) * bandW + x] = 1;
			}
		}

		std::vector<int> stack;
		stack.reserve(256);
		double bestScore = -1.0;
		float bestX = 0.0f;
		float bestY = 0.0f;
		for(int y = 0; y < bandH; ++y)
		{
			for(int x = 0; x < bandW; ++x)
			{
				const size_t start = size_t(y) * bandW + x;
				if(mask[start] != 1)
					continue;
				int minX = x;
				int maxX = x;
				int minY = y;
				int maxY = y;
				int area = 0;
				double sumX = 0.0;
				double sumY = 0.0;
				double sumLevel = 0.0;
				stack.clear();
				stack.push_back(int(start));
				mask[start] = 2;
				while(!stack.empty())
				{
					const int index = stack.back();
					stack.pop_back();
					const int cx = index % bandW;
					const int cy = index / bandW;
					++area;
					sumX += cx;
					sumY += cy;
					sumLevel += sample(x0 + cx, y0 + cy);
					minX = std::min(minX, cx);
					maxX = std::max(maxX, cx);
					minY = std::min(minY, cy);
					maxY = std::max(maxY, cy);
					const int nx[4] = { cx - 1, cx + 1, cx, cx };
					const int ny[4] = { cy, cy, cy - 1, cy + 1 };
					for(int n = 0; n < 4; ++n)
					{
						if(nx[n] < 0 || ny[n] < 0 || nx[n] >= bandW || ny[n] >= bandH)
							continue;
						const size_t next = size_t(ny[n]) * bandW + nx[n];
						if(mask[next] != 1)
							continue;
						mask[next] = 2;
						stack.push_back(int(next));
					}
				}
				const int holeW = maxX - minX + 1;
				const int holeH = maxY - minY + 1;
				if(area < minArea || area > maxArea || holeW < 4 || holeH < 4)
					continue;
				const double fill = double(area) / double(holeW * holeH);
				if(fill < 0.55)
					continue;
				const double aspect = double(std::max(holeW, holeH)) /
						double(std::max(1, std::min(holeW, holeH)));
				if(aspect > 3.2)
					continue;
				const bool verticalSide = which == "left" || which == "right";
				const int outer = verticalSide
						? (which == "left" ? minX : bandW - 1 - maxX)
						: (which == "top" ? minY : bandH - 1 - maxY);
				const int innerGap = verticalSide
						? (which == "left" ? bandW - 1 - maxX : minX)
						: (which == "top" ? bandH - 1 - maxY : minY);
				if(innerGap < 2)
					continue;
				const double contrast = (sumLevel / double(area) - double(background)) / 255.0;
				if(contrast < 0.18)
					continue;
				const double along = verticalSide
						? (double(y0 + minY) + holeH * 0.5) / double(height)
						: (double(x0 + minX) + holeW * 0.5) / double(width);
				const double centerScore = 1.0 - std::min(std::fabs(along - 0.5) * 2.0, 1.0);
				const double thickness = verticalSide ? double(bandW) : double(bandH);
				const double outerScore = 1.0 - std::min(double(outer) / std::max(1.0, thickness), 1.0);
				const double score = 0.45 * centerScore + 0.35 * outerScore + 0.20 * fill;
				if(score > bestScore)
				{
					bestScore = score;
					bestX = float(x0) + float(sumX / double(area));
					bestY = float(y0) + float(sumY / double(area));
				}
			}
		}
		if(bestScore < 0.0)
			return false;
		xOut = bestX;
		yOut = bestY;
		scoreOut = bestScore;
		return true;
	};

	auto findWithEdge = [&](const QString &edgeMode, float &xOut, float &yOut) -> bool
	{
		if(side == "left" || side == "right" || side == "top" || side == "bottom")
		{
			double score = 0.0;
			return findOnSide(side, edgeMode, xOut, yOut, score);
		}
		float bestX = 0.0f;
		float bestY = 0.0f;
		double bestScore = -1.0;
		const char *sides[] = { "left", "right", "top", "bottom" };
		for(int i = 0; i < 4; ++i)
		{
			float x = 0.0f;
			float y = 0.0f;
			double score = 0.0;
			if(!findOnSide(QString::fromLatin1(sides[i]), edgeMode, x, y, score))
				continue;
			if(score > bestScore)
			{
				bestScore = score;
				bestX = x;
				bestY = y;
			}
		}
		if(bestScore < 0.0)
			return false;
		xOut = bestX;
		yOut = bestY;
		return true;
	};

	if(edge == "clear")
		return findWithEdge(QString("clear"), centerX, centerY);
	if(edge == "auto")
	{
		if(findWithEdge(QString("dark"), centerX, centerY))
			return true;
		return findWithEdge(QString("clear"), centerX, centerY);
	}
	return findWithEdge(QString("dark"), centerX, centerY);
}

void MainWindow::UpdateHorizontalPictureStabilizationControls()
{
	int strengthValue = ui->horizontalPictureStabilizationStrengthSlider->value();
	strengthValue = std::max(
			ui->horizontalPictureStabilizationStrengthSlider->minimum(),
			std::min(ui->horizontalPictureStabilizationStrengthSlider->maximum(),
					strengthValue));
	horizontalPictureStabilizationStrengthFactor =
			std::max(0.0f, strengthValue / 100.0f);
	horizontalPictureStabilizationMaxShiftPixels = std::max(
			0, ui->horizontalPictureStabilizationMaxShiftSpinBox->value());
	horizontalPictureStabilizationEnabled =
			ui->horizontalPictureStabilizationCheckBox->isChecked();
	perforationAwareStabilizationEnabled =
			ui->perforationAwareStabilizationCheckBox->isChecked();
	perforationPolarityMode = ClampRangeInt(
			ui->perforationPolarityComboBox->currentIndex(),
			PERFORATION_POLARITY_AUTO,
			PERFORATION_POLARITY_BLACK_ON_WHITE);
	verticalPerforationLockEnabled =
			ui->verticalPerforationLockCheckBox->isChecked();
	verticalPerforationMaxShiftPixels = std::max(
			0, ui->verticalPerforationMaxShiftSpinBox->value());
	const bool pixTrackEnabled = ui->OverlapPixCheckBox->isChecked();
	const bool frameCropMethod = stabilizationMethod == 0;
	const bool stabilizationActive = frameCropMethod ||
			(horizontalPictureStabilizationEnabled && pixTrackEnabled);
	const bool perforationControlsActive =
			!frameCropMethod && perforationAwareStabilizationEnabled && pixTrackEnabled;
	const bool verticalActive =
			perforationControlsActive && verticalPerforationLockEnabled;
	RefreshLeftPixSearchLabel();

	ui->horizontalPictureStabilizationStrengthLabel->setText(
			QString("%1x").arg(
					horizontalPictureStabilizationStrengthFactor, 0, 'f', 2));

	ui->horizontalPictureStabilizationCheckBox->setEnabled(!frameCropMethod && pixTrackEnabled);
	ui->horizontalPictureStabilizationStrengthSlider->setEnabled(
			stabilizationActive);
	ui->horizontalPictureStabilizationStrengthLabel->setEnabled(
			stabilizationActive);
	ui->horizontalPictureStabilizationMaxShiftSpinBox->setEnabled(
			stabilizationActive);
	ui->perforationAwareStabilizationCheckBox->setEnabled(!frameCropMethod && pixTrackEnabled);
	ui->perforationPolarityComboBox->setEnabled(perforationControlsActive);
	ui->verticalPerforationLockCheckBox->setEnabled(perforationControlsActive);
	ui->verticalPerforationMaxShiftSpinBox->setEnabled(verticalActive);
	ui->verticalPerforationMaxShiftTextLabel->setEnabled(verticalActive);

	if(!stabilizationActive)
	{
		horizontalPictureStabilizationReferenceReady = false;
		horizontalPictureStabilizationCurrentShiftPixels = 0.0f;
		if(frame_window)
			frame_window->horizontal_stabilize_shift = 0.0f;
	}
	if(!verticalActive)
	{
		verticalPerforationReferenceReady = false;
		verticalPerforationCurrentShiftPixels = 0.0f;
		if(frame_window)
			frame_window->vertical_stabilize_shift = 0.0f;
	}
}

bool MainWindow::EstimatePictureStripAnchor(
		long absoluteFrameNumber, float &centerX, float *centerY)
{
	if(!scan.inFile.IsReady()) return false;
	if(!ui->OverlapPixCheckBox->isChecked()) return false;

	const int width = static_cast<int>(scan.inFile.Width());
	const int height = static_cast<int>(scan.inFile.Height());
	if(width <= 4 || height <= 4) return false;

	int left = std::max(0, std::min(width - 1, ui->leftPixSpinBox->value()));
	int right = std::max(0, std::min(width - 1, ui->rightPixSpinBox->value()));
	if(right < left) std::swap(left, right);
	if(right - left < 8) return false;

	int top = int((ui->videoFrameTopSlider->value() / 1000.0) * height);
	int bottom = int((1.0 - ui->videoFrameBottomSlider->value() / 1000.0) * height) - 1;
	top = std::max(0, std::min(height - 1, top));
	bottom = std::max(0, std::min(height - 1, bottom));
	if(bottom - top < 16)
	{
		top = std::max(0, height / 6);
		bottom = std::min(height - 1, height * 5 / 6);
	}
	if(bottom <= top) return false;

	horizontalPictureStabilizationFrameBuffer = scan.inFile.GetFrame(
			absoluteFrameNumber, horizontalPictureStabilizationFrameBuffer);
	if(!horizontalPictureStabilizationFrameBuffer)
		return false;

	if(perforationAwareStabilizationEnabled)
	{
		const int configuredLeftRadius = std::max(4, ui->leftPixSearchSlider->value());
		const int leftSearchRadius = std::min(
				std::max(4, configuredLeftRadius),
				std::max(4, right - left - 2));
		const int xStart = std::max(0, left - leftSearchRadius);
		const int xEnd = std::min(width - 1, left + leftSearchRadius);
		if(xEnd <= xStart) return false;

		double minValue = std::numeric_limits<double>::max();
		double maxValue = std::numeric_limits<double>::lowest();
		double sumValue = 0.0;
		long sampleCount = 0;
		for(int y = top; y <= bottom; ++y)
		{
			const long row = long(y) * width;
			for(int x = xStart; x <= xEnd; ++x)
			{
				const double value = horizontalPictureStabilizationFrameBuffer[row + x];
				minValue = std::min(minValue, value);
				maxValue = std::max(maxValue, value);
				sumValue += value;
				++sampleCount;
			}
		}
		if(sampleCount <= 0) return false;
		const double range = maxValue - minValue;
		if(range <= 1e-9) return false;

		bool whiteOnBlack = false;
		switch(perforationPolarityMode)
		{
		case PERFORATION_POLARITY_WHITE_ON_BLACK:
			whiteOnBlack = true;
			break;
		case PERFORATION_POLARITY_BLACK_ON_WHITE:
			whiteOnBlack = false;
			break;
		case PERFORATION_POLARITY_AUTO:
		default:
		{
			const double avg = sumValue / double(sampleCount);
			whiteOnBlack = (avg <= (minValue + maxValue) * 0.5);
			break;
		}
		}

		const double threshold = whiteOnBlack ?
				(minValue + range * 0.70) :
				(minValue + range * 0.30);
		double sumX = 0.0;
		double sumY = 0.0;
		long hitCount = 0;
		for(int y = top; y <= bottom; ++y)
		{
			const long row = long(y) * width;
			for(int x = xStart; x <= xEnd; ++x)
			{
				const double value = horizontalPictureStabilizationFrameBuffer[row + x];
				const bool hit = whiteOnBlack ? (value >= threshold) : (value <= threshold);
				if(!hit) continue;
				sumX += x;
				sumY += y;
				++hitCount;
			}
		}
		if(hitCount < std::max(32, (xEnd - xStart + 1)))
			return false;

		centerX = float(sumX / double(hitCount));
		if(centerY)
			*centerY = float(sumY / double(hitCount));
		return true;
	}

	const int defaultSearchRadius = std::max(8, std::min(120, (right - left) / 3));
	const int configuredLeftRadius = std::max(4, ui->leftPixSearchSlider->value());
	const int leftSearchRadius = std::min(
			std::max(4, configuredLeftRadius),
			std::max(4, right - left - 2));
	auto detectEdge = [&](int anchor, int searchRadius) -> int
	{
		int start = std::max(left + 1, anchor - searchRadius);
		int end = std::min(right - 1, anchor + searchRadius);
		if(end <= start) return anchor;

		double bestScore = -1.0;
		int bestX = anchor;
		for(int x = start; x <= end; ++x)
		{
			double score = 0.0;
			for(int y = top; y <= bottom; y += 2)
			{
				const long idx = long(y) * width + x;
				const long idxPrev = idx - 1;
				score += std::fabs(
						horizontalPictureStabilizationFrameBuffer[idx] -
						horizontalPictureStabilizationFrameBuffer[idxPrev]);
			}
			if(score > bestScore)
			{
				bestScore = score;
				bestX = x;
			}
		}
		return bestX;
	};

	const int leftEdge = detectEdge(left, leftSearchRadius);
	const int rightEdge = detectEdge(right, defaultSearchRadius);
	if(rightEdge <= leftEdge)
		return false;

	centerX = 0.5f * (leftEdge + rightEdge);
	if(centerY)
		*centerY = 0.5f * (top + bottom);
	return true;
}

void MainWindow::ApplyHorizontalPictureStabilizationForFrame(int frameNum)
{
	if(!frame_window) return;
	const bool frameCropMethod = stabilizationMethod == 0;
	const bool horizontalActive = frameCropMethod || horizontalPictureStabilizationEnabled;
	const bool verticalActive = frameCropMethod ||
			(perforationAwareStabilizationEnabled &&
			verticalPerforationLockEnabled &&
			ui->OverlapPixCheckBox->isChecked());
	if(!horizontalActive && !verticalActive)
	{
		frame_window->horizontal_stabilize_shift = 0.0f;
		frame_window->vertical_stabilize_shift = 0.0f;
		return;
	}
	if(!frameCropMethod && !ui->OverlapPixCheckBox->isChecked())
	{
		frame_window->horizontal_stabilize_shift = 0.0f;
		frame_window->vertical_stabilize_shift = 0.0f;
		return;
	}

	const long absoluteFrameNumber = scan.inFile.FirstFrame() + frameNum;
	float centerX = 0.0f;
	float centerY = 0.0f;
	const bool found = frameCropMethod
			? EstimateFrameCropPerforationAnchor(absoluteFrameNumber, centerX, centerY)
			: EstimatePictureStripAnchor(absoluteFrameNumber, centerX, &centerY);
	if(!found)
	{
		frame_window->horizontal_stabilize_shift = 0.0f;
		frame_window->vertical_stabilize_shift = 0.0f;
		return;
	}

	if(horizontalActive && !horizontalPictureStabilizationReferenceReady)
	{
		horizontalPictureStabilizationReferenceCenterX = centerX;
		horizontalPictureStabilizationCurrentShiftPixels = 0.0f;
		horizontalPictureStabilizationReferenceReady = true;
	}
	if(verticalActive && !verticalPerforationReferenceReady)
	{
		verticalPerforationReferenceCenterY = centerY;
		verticalPerforationCurrentShiftPixels = 0.0f;
		verticalPerforationReferenceReady = true;
	}

	if(horizontalActive)
	{
		float targetShiftPixels =
				(horizontalPictureStabilizationReferenceCenterX - centerX) *
				horizontalPictureStabilizationStrengthFactor;
		const float maxShift = std::max(0, horizontalPictureStabilizationMaxShiftPixels);
		targetShiftPixels = std::max(-maxShift, std::min(maxShift, targetShiftPixels));

		horizontalPictureStabilizationCurrentShiftPixels =
				horizontalPictureStabilizationCurrentShiftPixels *
				horizontalPictureStabilizationSmoothFactor +
				targetShiftPixels * (1.0f - horizontalPictureStabilizationSmoothFactor);
	}
	else
	{
		horizontalPictureStabilizationReferenceReady = false;
		horizontalPictureStabilizationCurrentShiftPixels = 0.0f;
	}

	if(verticalActive)
	{
		float targetShiftPixels =
				(verticalPerforationReferenceCenterY - centerY);
		const float maxShift = std::max(0, verticalPerforationMaxShiftPixels);
		targetShiftPixels = std::max(-maxShift, std::min(maxShift, targetShiftPixels));

		verticalPerforationCurrentShiftPixels =
				verticalPerforationCurrentShiftPixels *
				verticalPerforationSmoothFactor +
				targetShiftPixels * (1.0f - verticalPerforationSmoothFactor);
	}
	else
	{
		verticalPerforationReferenceReady = false;
		verticalPerforationCurrentShiftPixels = 0.0f;
	}

	const float width = std::max(1.0f, float(scan.inFile.Width()));
	const float height = std::max(1.0f, float(scan.inFile.Height()));
	frame_window->horizontal_stabilize_shift =
			horizontalPictureStabilizationCurrentShiftPixels / width;
	frame_window->vertical_stabilize_shift =
			verticalPerforationCurrentShiftPixels / height;
}

void MainWindow::UpdateExtractOutputControls()
{
	const bool outputAudio = AudioOutputEnabled();
	ui->audioOutputFilenameEdit->setEnabled(outputAudio);
	ui->audioOutputBrowseButton->setEnabled(outputAudio);
	const bool outputVideo = ui->outputVideoCheckBox->isChecked();
	ui->videoOutputFilenameEdit->setEnabled(outputVideo);
	ui->videoOutputBrowseButton->setEnabled(outputVideo);
	ui->outputVideoSizeLabel->setEnabled(outputVideo);
	ui->outputVideoSizeComboBox->setEnabled(outputVideo);
	ui->videoAvOffsetCheckBox->setEnabled(outputVideo);
	ui->outputFlipHorizontalCheckBox->setEnabled(outputVideo);
	ui->outputFlipVerticalCheckBox->setEnabled(outputVideo);
	ui->outputRotationComboBox->setEnabled(outputVideo);
	ui->outputVideoOrientationPresetButton->setEnabled(outputVideo);
}

void MainWindow::InstallInlineHelpIcons()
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

void MainWindow::UpdateHelpTextVisibility(bool visible, bool persistSetting)
{
	const QList<QLabel*> labels = findChildren<QLabel*>();
	for(QLabel *label : labels)
	{
		if(!label) continue;
		if(label->objectName().contains("HelpLabel"))
			label->setVisible(visible);
	}

	if(!persistSetting)
		return;

	QSettings settings;
	settings.beginGroup("ui");
	settings.setValue("show-help-text", visible);
	settings.endGroup();
}

void MainWindow::ApplyCompactModePreference()
{
	compactModeEnabled = ReadCompactModeSetting();
	QWidget *cw = (ui && ui->centralWidget) ? ui->centralWidget : centralWidget();
	if(cw)
	{
		if(compactModeEnabled)
		{
			cw->setStyleSheet(
					"QLabel { margin: 0px; }"
					"QPushButton, QComboBox, QSpinBox, QDoubleSpinBox, QLineEdit {"
					" min-height: 20px;"
					" padding-top: 0px;"
					" padding-bottom: 0px;"
					"}"
					"QGroupBox { margin-top: 6px; }");
		}
		else
		{
			cw->setStyleSheet(QString());
		}
	}

	const bool showHelpText = ReadShowHelpTextSetting();
	UpdateHelpTextVisibility(compactModeEnabled ? false : showHelpText, false);
}

void MainWindow::ApplyVideoContainerExtensionToOutputFilename()
{
	QString current = ui->videoOutputFilenameEdit->text().trimmed();
	if(current.isEmpty()) return;

	QFileInfo info(current);
	QString adjusted = info.path() + "/" + info.completeBaseName() +
			VideoContainerExtensionForMode(videoContainerMode);
	ui->videoOutputFilenameEdit->setText(adjusted);
}

void MainWindow::LoadExtractOutputSettings()
{
	QSettings settings;
	settings.beginGroup("extraction");
	ui->audioOutputFilenameEdit->setText(
			settings.value("output-audio-file", "").toString());
	if(ui->outputAudioCheckBox)
		ui->outputAudioCheckBox->setChecked(
				settings.value("output-audio-enabled", true).toBool());
	ui->outputVideoCheckBox->setChecked(
			settings.value("output-video-enabled", false).toBool());
	ui->videoOutputFilenameEdit->setText(
			settings.value("output-video-file", "").toString());
	ui->outputFilenameTemplateEdit->setText(
			settings.value("output-name-template", "{source}_{datetime}").toString());
	outputConflictMode = ClampRangeInt(
			settings.value("output-conflict-mode", 0).toInt(), 0, 1);
	ui->outputConflictModeComboBox->setCurrentIndex(outputConflictMode);
	outputOpenFolderAfterExport = settings.value("output-open-folder", false).toBool();
	ui->outputOpenFolderCheckBox->setChecked(outputOpenFolderAfterExport);
	autoCleanupTempFilesEnabled =
			settings.value("output-auto-cleanup-temp", true).toBool();
	ui->outputAutoCleanupTempCheckBox->setChecked(autoCleanupTempFilesEnabled);
	exportReportMode = ClampRangeInt(
			settings.value("output-export-report-mode", EXPORT_REPORT_OFF).toInt(),
			EXPORT_REPORT_OFF, EXPORT_REPORT_BOTH);
	ui->outputExportReportModeComboBox->setCurrentIndex(exportReportMode);
	queueBatchReportMode = ClampRangeInt(
			settings.value("queue-batch-report-mode", QUEUE_BATCH_REPORT_OFF).toInt(),
			QUEUE_BATCH_REPORT_OFF, QUEUE_BATCH_REPORT_BOTH);
	ui->queueBatchReportModeComboBox->setCurrentIndex(queueBatchReportMode);
	ui->videoAvOffsetCheckBox->setChecked(
			settings.value("video-av-offset", true).toBool());
	ui->outputFlipHorizontalCheckBox->setChecked(
			settings.value("video-flip-h", false).toBool());
	ui->outputFlipVerticalCheckBox->setChecked(
			settings.value("video-flip-v", false).toBool());
	ui->outputRotationComboBox->setCurrentIndex(ClampRangeInt(
			settings.value("video-rotation-index", 0).toInt(), 0, 3));
	settings.endGroup();
	UpdateExtractOutputControls();
	ApplyVideoContainerExtensionToOutputFilename();
}

void MainWindow::SaveExtractOutputSettings() const
{
	QSettings settings;
	settings.beginGroup("extraction");
	settings.setValue("output-audio-file", ui->audioOutputFilenameEdit->text());
	settings.setValue("output-audio-enabled", AudioOutputEnabled());
	settings.setValue("output-video-enabled", ui->outputVideoCheckBox->isChecked());
	settings.setValue("output-video-file", ui->videoOutputFilenameEdit->text());
	settings.setValue("output-name-template", ui->outputFilenameTemplateEdit->text());
	settings.setValue("output-conflict-mode", ui->outputConflictModeComboBox->currentIndex());
	settings.setValue("output-open-folder", ui->outputOpenFolderCheckBox->isChecked());
	settings.setValue(
			"output-auto-cleanup-temp",
			ui->outputAutoCleanupTempCheckBox->isChecked());
	settings.setValue(
			"output-export-report-mode",
			ui->outputExportReportModeComboBox->currentIndex());
	settings.setValue(
			"queue-batch-report-mode",
			ui->queueBatchReportModeComboBox->currentIndex());
	settings.setValue("video-av-offset", ui->videoAvOffsetCheckBox->isChecked());
	settings.setValue("video-flip-h", ui->outputFlipHorizontalCheckBox->isChecked());
	settings.setValue("video-flip-v", ui->outputFlipVerticalCheckBox->isChecked());
	settings.setValue("video-rotation-index", ui->outputRotationComboBox->currentIndex());
	settings.endGroup();
}

void MainWindow::LoadVideoExportSettings()
{
	QSettings settings;
	settings.beginGroup("video-export");
	videoExportMode = ClampRangeInt(
			settings.value("simple-mode", SIMPLE_EXPORT_STANDARD).toInt(),
			SIMPLE_EXPORT_FAST, SIMPLE_EXPORT_ULTRA);
	videoContainerMode = ClampRangeInt(
			settings.value("container", VIDEO_CONTAINER_MP4).toInt(),
			VIDEO_CONTAINER_MP4, VIDEO_CONTAINER_MKV);
	videoCodecMode = ClampRangeInt(
			settings.value("codec", VIDEO_CODEC_H264).toInt(),
			VIDEO_CODEC_H264, VIDEO_CODEC_MPEG4);
	videoResolutionMode = ClampRangeInt(
			settings.value("resolution-mode", VIDEO_RESOLUTION_SOURCE).toInt(),
			VIDEO_RESOLUTION_SOURCE, VIDEO_RESOLUTION_3840X2160);
	videoAspectRatioMode = ClampRangeInt(
			settings.value("aspect-ratio-mode", VIDEO_ASPECT_RATIO_SOURCE).toInt(),
			VIDEO_ASPECT_RATIO_SOURCE, VIDEO_ASPECT_RATIO_2_76);
	videoQualityPercent = ClampRangeInt(
			settings.value("quality-percent", 85).toInt(), 1, 100);
	videoAudioBitrateKbps = ClampRangeInt(
			settings.value("audio-bitrate-kbps", 192).toInt(), 96, 512);
	videoPresetMode = ClampRangeInt(
			settings.value("preset-mode", 1).toInt(), 0, 2);
	autoOptimizeFramesEnabled =
			settings.value("auto-optimize-frames", false).toBool();
	autoOptimizeVideoEnabled =
			settings.value("auto-optimize-video", false).toBool();
	autoOptimizeColorEnabled =
			settings.value("auto-optimize-color", true).toBool();
	autoOptimizeContrastEnabled =
			settings.value("auto-optimize-contrast", true).toBool();
	autoOptimizeProfileMode = ClampRangeInt(
			settings.value("auto-optimize-profile", 1).toInt(), 0, 2);
	autoContrastLevel = ClampRangeInt(
			settings.value("auto-contrast-level", 100).toInt(), 0, 100);
	autoColorLevel = ClampRangeInt(
			settings.value("auto-color-level", 100).toInt(), 0, 100);
	settings.endGroup();
	UpdateVideoExportControls();
}

void MainWindow::SaveVideoExportSettings() const
{
	QSettings settings;
	settings.beginGroup("video-export");
	settings.setValue("simple-mode", videoExportMode);
	settings.setValue("container", videoContainerMode);
	settings.setValue("codec", videoCodecMode);
	settings.setValue("resolution-mode", videoResolutionMode);
	settings.setValue("aspect-ratio-mode", videoAspectRatioMode);
	settings.setValue("quality-percent", videoQualityPercent);
	settings.setValue("audio-bitrate-kbps", videoAudioBitrateKbps);
	settings.setValue("preset-mode", videoPresetMode);
	settings.setValue("auto-optimize-frames", autoOptimizeFramesEnabled);
	settings.setValue("auto-optimize-video", autoOptimizeVideoEnabled);
	settings.setValue("auto-optimize-color", autoOptimizeColorEnabled);
	settings.setValue("auto-optimize-contrast", autoOptimizeContrastEnabled);
	settings.setValue("auto-optimize-profile", autoOptimizeProfileMode);
	settings.setValue("auto-contrast-level", autoContrastLevel);
	settings.setValue("auto-color-level", autoColorLevel);
	settings.endGroup();
}

void MainWindow::ApplyVideoTargetProfile(int profileMode)
{
	switch(ClampRangeInt(
			profileMode,
			VIDEO_TARGET_PROFILE_CUSTOM,
			VIDEO_TARGET_PROFILE_ARCHIVE))
	{
	case VIDEO_TARGET_PROFILE_QUICK_REVIEW:
		videoExportMode = SIMPLE_EXPORT_FAST;
		videoContainerMode = VIDEO_CONTAINER_MP4;
		videoCodecMode = VIDEO_CODEC_H264;
		videoResolutionMode = VIDEO_RESOLUTION_1280X720;
		videoAspectRatioMode = VIDEO_ASPECT_RATIO_SOURCE;
		videoPresetMode = 0;
		videoQualityPercent = 60;
		videoAudioBitrateKbps = 128;
		break;
	case VIDEO_TARGET_PROFILE_WEB_SHARE:
		videoExportMode = SIMPLE_EXPORT_STANDARD;
		videoContainerMode = VIDEO_CONTAINER_MP4;
		videoCodecMode = VIDEO_CODEC_H264;
		videoResolutionMode = VIDEO_RESOLUTION_1920X1080;
		videoAspectRatioMode = VIDEO_ASPECT_RATIO_SOURCE;
		videoPresetMode = 1;
		videoQualityPercent = 76;
		videoAudioBitrateKbps = 160;
		break;
	case VIDEO_TARGET_PROFILE_ARCHIVE:
		videoExportMode = SIMPLE_EXPORT_ULTRA;
		videoContainerMode = VIDEO_CONTAINER_MOV;
		videoCodecMode = VIDEO_CODEC_H264;
		videoResolutionMode = VIDEO_RESOLUTION_SOURCE;
		videoAspectRatioMode = VIDEO_ASPECT_RATIO_SOURCE;
		videoPresetMode = 2;
		videoQualityPercent = 95;
		videoAudioBitrateKbps = 320;
		break;
	case VIDEO_TARGET_PROFILE_CUSTOM:
	default:
		break;
	}
}

void MainWindow::UpdateVideoTargetProfileFromControls()
{
	videoTargetProfileMode = VIDEO_TARGET_PROFILE_CUSTOM;
	if(videoExportMode == SIMPLE_EXPORT_FAST &&
			videoContainerMode == VIDEO_CONTAINER_MP4 &&
			videoCodecMode == VIDEO_CODEC_H264 &&
			videoResolutionMode == VIDEO_RESOLUTION_1280X720 &&
			videoAspectRatioMode == VIDEO_ASPECT_RATIO_SOURCE &&
			videoPresetMode == 0 &&
			videoQualityPercent == 60 &&
			videoAudioBitrateKbps == 128)
	{
		videoTargetProfileMode = VIDEO_TARGET_PROFILE_QUICK_REVIEW;
		return;
	}
	if(videoExportMode == SIMPLE_EXPORT_STANDARD &&
			videoContainerMode == VIDEO_CONTAINER_MP4 &&
			videoCodecMode == VIDEO_CODEC_H264 &&
			videoResolutionMode == VIDEO_RESOLUTION_1920X1080 &&
			videoAspectRatioMode == VIDEO_ASPECT_RATIO_SOURCE &&
			videoPresetMode == 1 &&
			videoQualityPercent == 76 &&
			videoAudioBitrateKbps == 160)
	{
		videoTargetProfileMode = VIDEO_TARGET_PROFILE_WEB_SHARE;
		return;
	}
	if(videoExportMode == SIMPLE_EXPORT_ULTRA &&
			videoContainerMode == VIDEO_CONTAINER_MOV &&
			videoCodecMode == VIDEO_CODEC_H264 &&
			videoResolutionMode == VIDEO_RESOLUTION_SOURCE &&
			videoAspectRatioMode == VIDEO_ASPECT_RATIO_SOURCE &&
			videoPresetMode == 2 &&
			videoQualityPercent == 95 &&
			videoAudioBitrateKbps == 320)
	{
		videoTargetProfileMode = VIDEO_TARGET_PROFILE_ARCHIVE;
	}
}

void MainWindow::UpdateVideoExportControls()
{
	UpdateVideoTargetProfileFromControls();

	QSignalBlocker blockMode(ui->videoExportModeComboBox);
	QSignalBlocker blockTargetProfile(ui->videoExportTargetProfileComboBox);
	QSignalBlocker blockContainer(ui->videoExportContainerComboBox);
	QSignalBlocker blockCodec(ui->videoExportCodecComboBox);
	QSignalBlocker blockResolution(ui->videoExportResolutionComboBox);
	QSignalBlocker blockAspect(ui->videoExportAspectRatioComboBox);
	QSignalBlocker blockPreset(ui->videoExportPresetComboBox);
	QSignalBlocker blockQuality(ui->videoExportQualitySlider);
	QSignalBlocker blockAudio(ui->videoExportAudioBitrateSpinBox);
	QSignalBlocker blockQuickResolution(ui->outputVideoSizeComboBox);
	QSignalBlocker blockAutoFrames(ui->autoOptimizeFramesCheckBox);
	QSignalBlocker blockAutoVideo(ui->autoOptimizeVideoCheckBox);
	QSignalBlocker blockAutoColor(ui->autoOptimizeColorCheckBox);
	QSignalBlocker blockAutoProfile(ui->autoOptimizeProfileComboBox);

	ui->videoExportModeComboBox->setCurrentIndex(
			ClampRangeInt(videoExportMode, SIMPLE_EXPORT_FAST, SIMPLE_EXPORT_ULTRA));
	ui->videoExportTargetProfileComboBox->setCurrentIndex(
			ClampRangeInt(
					videoTargetProfileMode,
					VIDEO_TARGET_PROFILE_CUSTOM,
					VIDEO_TARGET_PROFILE_ARCHIVE));
	ui->videoExportContainerComboBox->setCurrentIndex(
			ClampRangeInt(videoContainerMode, VIDEO_CONTAINER_MP4, VIDEO_CONTAINER_MKV));
	ui->videoExportCodecComboBox->setCurrentIndex(
			ClampRangeInt(videoCodecMode, VIDEO_CODEC_H264, VIDEO_CODEC_MPEG4));
	ui->videoExportResolutionComboBox->setCurrentIndex(
			ClampRangeInt(videoResolutionMode,
					VIDEO_RESOLUTION_SOURCE, VIDEO_RESOLUTION_3840X2160));
	ui->videoExportAspectRatioComboBox->setCurrentIndex(
			ClampRangeInt(videoAspectRatioMode,
					VIDEO_ASPECT_RATIO_SOURCE, VIDEO_ASPECT_RATIO_2_76));
	ui->outputVideoSizeComboBox->setCurrentIndex(
			ClampRangeInt(videoResolutionMode,
					VIDEO_RESOLUTION_SOURCE, VIDEO_RESOLUTION_3840X2160));
	ui->videoExportPresetComboBox->setCurrentIndex(
			ClampRangeInt(videoPresetMode, 0, 2));
	ui->videoExportQualitySlider->setValue(
			ClampRangeInt(videoQualityPercent, 1, 100));
	ui->videoExportAudioBitrateSpinBox->setValue(
			ClampRangeInt(videoAudioBitrateKbps, 96, 512));
	ui->autoOptimizeFramesCheckBox->setChecked(autoOptimizeFramesEnabled);
	ui->autoOptimizeVideoCheckBox->setChecked(autoOptimizeVideoEnabled);
	ui->autoOptimizeColorCheckBox->setChecked(autoOptimizeColorEnabled);
	if(autoOptimizeContrastCheckBox)
	{
		QSignalBlocker blockAutoContrast(autoOptimizeContrastCheckBox);
		autoOptimizeContrastCheckBox->setChecked(autoOptimizeContrastEnabled);
	}
	if(autoContrastLevelSlider)
	{
		QSignalBlocker blockContrastLevel(autoContrastLevelSlider);
		autoContrastLevelSlider->setValue(autoContrastLevel);
	}
	if(autoColorLevelSlider)
	{
		QSignalBlocker blockColorLevel(autoColorLevelSlider);
		autoColorLevelSlider->setValue(autoColorLevel);
	}
	auto refreshLevelCaption = [](QSlider *slider)
	{
		if(!slider || !slider->parentWidget())
			return;
		const QList<QLabel*> labels = slider->parentWidget()->findChildren<QLabel*>(
				QString(), Qt::FindDirectChildrenOnly);
		if(!labels.isEmpty())
			labels.last()->setText(QString::number(slider->value()) + "%");
	};
	refreshLevelCaption(autoContrastLevelSlider);
	refreshLevelCaption(autoColorLevelSlider);
	ui->autoOptimizeProfileComboBox->setCurrentIndex(
			ClampRangeInt(autoOptimizeProfileMode, 0, 2));

	static const char *modeNames[] = {
		"Snel", "Standaard", "Kwaliteit", "Ultra kwaliteit"
	};
	static const char *containerNames[] = {
		"MP4", "MOV", "MKV"
	};
	static const char *codecNames[] = {
		"H.264", "HEVC", "MPEG-4"
	};
	static const char *profileNames[] = {
		"Aangepast",
		"Snelle review",
		"Web share",
		"Archiefkwaliteit"
	};
	static const char *presetNames[] = {
		"Sneller", "Gebalanceerd", "Langzamer"
	};

	ui->videoExportQualityValueLabel->setText(
			QString("%1%").arg(videoQualityPercent));
	QString summaryText = tr("Profiel: %1.\nActief: %2, %3, %4, %5, aspect %6, preset %7, kwaliteit %8%, audio %9 kbps.")
			.arg(profileNames[ClampRangeInt(videoTargetProfileMode, 0, 3)])
			.arg(modeNames[ClampRangeInt(videoExportMode, 0, 3)])
			.arg(containerNames[ClampRangeInt(videoContainerMode, 0, 2)])
			.arg(codecNames[ClampRangeInt(videoCodecMode, 0, 2)])
			.arg(VideoResolutionLabelForMode(videoResolutionMode))
			.arg(VideoAspectRatioLabelForMode(videoAspectRatioMode))
			.arg(presetNames[ClampRangeInt(videoPresetMode, 0, 2)])
			.arg(videoQualityPercent)
			.arg(videoAudioBitrateKbps);
	QStringList warnings;
	if(videoExportMode == SIMPLE_EXPORT_FAST && videoQualityPercent < 35)
	{
		warnings << tr("Fast + lage kwaliteit kan zichtbare compressie-artefacten geven.");
	}
	if(videoCodecMode == VIDEO_CODEC_MPEG4 &&
			videoResolutionMode >= VIDEO_RESOLUTION_1920X1080)
	{
		warnings << tr("MPEG-4 op HD/4K geeft vaak grotere bestanden met lagere kwaliteit.");
	}
	if(videoAudioBitrateKbps < 128)
	{
		warnings << tr("Audio bitrate < 128 kbps kan hoorbaar kwaliteitsverlies geven.");
	}
	const double sourceFpsHint = this->scan.inFile.SourceFpsHint();
	const double selectedFps = ReadFpsFromUiIndex(ui->filmrate_PD->currentIndex());
	if(sourceFpsHint > 0.0 && std::fabs(sourceFpsHint - selectedFps) > 0.05)
	{
		warnings << tr("FPS mismatch: bron ~%1 fps, ingestelde frame rate %2 fps.")
				.arg(sourceFpsHint, 0, 'f', 3)
				.arg(selectedFps, 0, 'f', 3);
	}
	if(ui->outputVideoCheckBox->isChecked())
	{
		const QString videoPath = ui->videoOutputFilenameEdit->text().trimmed();
		if(videoPath.isEmpty())
		{
			warnings << tr("Video-outputpad ontbreekt. Kies een outputbestand voor video-export.");
		}
		else
		{
			const QString expectedExt =
					VideoContainerExtensionForMode(videoContainerMode).mid(1).toLower();
			const QString actualExt = QFileInfo(videoPath).suffix().toLower();
			if(!actualExt.isEmpty() && actualExt != expectedExt)
			{
				warnings << tr("Container (%1) en bestands-extensie (%2) komen niet overeen.")
						.arg(containerNames[ClampRangeInt(videoContainerMode, 0, 2)])
						.arg(actualExt.toUpper());
			}
		}
	}
	if(!warnings.isEmpty())
	{
		summaryText += tr("\nWaarschuwing: %1").arg(warnings.join(" "));
	}
	ui->videoExportSummaryLabel->setText(summaryText);
	ui->videoExportSummaryLabel->setStyleSheet(warnings.isEmpty() ?
			QString() :
			"QLabel { color: #b86b00; font-weight: 600; }");
#ifdef USELIBAV
	ui->videoExportFfmpegStatusLabel->setText(
			tr("Encoder: ingebouwde LibAV (externe FFmpeg niet vereist)."));
#else
	const QString ffmpegBin = FindExternalFfmpeg();
	if(ffmpegBin.isEmpty())
	{
		ui->videoExportFfmpegStatusLabel->setText(
				tr("FFmpeg niet gevonden. Video-export werkt pas nadat FFmpeg beschikbaar is."));
	}
	else
	{
		ui->videoExportFfmpegStatusLabel->setText(
				tr("FFmpeg pad: %1").arg(QDir::toNativeSeparators(ffmpegBin)));
	}
#endif
	UpdateAutoOptimizationControls();
}

void MainWindow::UpdateAutoOptimizationControls()
{
	const bool autoActive = autoOptimizeFramesEnabled || autoOptimizeVideoEnabled;
	ui->autoOptimizeColorCheckBox->setEnabled(autoActive);
	if(autoOptimizeContrastCheckBox)
		autoOptimizeContrastCheckBox->setEnabled(autoActive);
	ui->autoOptimizeProfileComboBox->setEnabled(autoActive);
	if(autoContrastLevelSlider)
		autoContrastLevelSlider->setEnabled(autoActive && autoOptimizeContrastEnabled);
	if(autoColorLevelSlider)
		autoColorLevelSlider->setEnabled(autoActive && autoOptimizeColorEnabled);
	ui->autoOptimizeAnalyzeButton->setEnabled(
			currentFrameTexture != nullptr && autoActive);

	QString summary = tr("Auto-optimalisatie uit.");
	if(autoOptimizeFramesEnabled || autoOptimizeVideoEnabled)
	{
		double meanLuma = 0.0;
		double lumaLow = 0.0;
		double lumaHigh = 0.0;
		double spread = 0.0;
		if(AnalyzeCurrentFrameAutoStats(meanLuma, lumaLow, lumaHigh, spread))
		{
			const double range = std::max(0.01, lumaHigh - lumaLow);
			summary = tr("Analyse huidig frame: luma %1, bereik %2.")
					.arg(meanLuma, 0, 'f', 2)
					.arg(range, 0, 'f', 2);
			if(autoOptimizeVideoEnabled)
			{
				double b = 0.0, c = 1.0, s = 1.0;
				QString videoSummary;
				if(ComputeAutoVideoEqSettings(b, c, s, &videoSummary))
					summary += QString(" ") + videoSummary;
			}
		}
		else
		{
			summary = tr("Auto-optimalisatie actief, maar frame-analyse is nog niet beschikbaar.");
		}
	}
	ui->autoOptimizeSummaryLabel->setText(summary);
}

void MainWindow::RunProjectHealthCheck()
{
	QStringList okLines;
	QStringList warnLines;
	QStringList failLines;

	if(this->scan.inFile.IsReady())
	{
		okLines << tr("Bron is geladen.");
		const QString sourcePath =
				QString::fromStdString(this->scan.inFile.GetFileName());
		if(sourcePath.trimmed().isEmpty())
			warnLines << tr("Bronpad is leeg in de huidige sessie.");
		else if(QFileInfo(sourcePath).exists())
			okLines << tr("Bronbestand bestaat: %1")
					.arg(QDir::toNativeSeparators(sourcePath));
		else
			failLines << tr("Bronbestand ontbreekt: %1")
					.arg(QDir::toNativeSeparators(sourcePath));
	}
	else
	{
		warnLines << tr("Geen bron geladen.");
	}

	const QString audioPath = ui->audioOutputFilenameEdit->text().trimmed();
	if(!AudioOutputEnabled())
	{
		okLines << tr("Audio-output WAV") + QString(": ") + tr("Uit");
	}
	else if(audioPath.isEmpty())
	{
		warnLines << tr("Audio outputpad is nog leeg.");
	}
	else
	{
		const QString audioDir = QFileInfo(audioPath).absolutePath();
		QFileInfo audioDirInfo(audioDir);
		if(audioDirInfo.exists() && audioDirInfo.isDir() && audioDirInfo.isWritable())
			okLines << tr("Audio outputmap is schrijfbaar.");
		else
			failLines << tr("Audio outputmap is niet schrijfbaar of ontbreekt.");
	}

	if(ui->outputVideoCheckBox->isChecked())
	{
		const QString videoPath = ui->videoOutputFilenameEdit->text().trimmed();
		if(videoPath.isEmpty())
		{
			warnLines << tr("Video-export staat aan, maar video-outputpad is leeg.");
		}
		else
		{
			const QString videoDir = QFileInfo(videoPath).absolutePath();
			QFileInfo videoDirInfo(videoDir);
			if(videoDirInfo.exists() && videoDirInfo.isDir() && videoDirInfo.isWritable())
				okLines << tr("Video outputmap is schrijfbaar.");
			else
				failLines << tr("Video outputmap is niet schrijfbaar of ontbreekt.");
		}
	}

	QString ffmpegError;
	(void)RunFfmpegSelfTest(&ffmpegError);
	if(ffmpegError.trimmed().isEmpty())
		okLines << tr("FFmpeg test: OK.");
	else
		failLines << tr("FFmpeg test faalde: %1").arg(ffmpegError);

	if(this->scan.inFile.IsReady())
	{
		const long numFrames = std::max<long>(
				1, ui->frameOutSpinBox->value() - ui->frameInSpinBox->value() + 1);
		QString estAudioPath = audioPath;
		if(estAudioPath.isEmpty())
		{
			QString baseDir = ReadLastExportDirMain(
					"last-audio-export",
					QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation));
			estAudioPath = QDir(baseDir).filePath("health-check-audio.wav");
		}
		QString estVideoPath;
		if(ui->outputVideoCheckBox->isChecked())
		{
			estVideoPath = ui->videoOutputFilenameEdit->text().trimmed();
			if(estVideoPath.isEmpty())
			{
				const QString baseDir = QFileInfo(estAudioPath).absolutePath();
				estVideoPath = QDir(baseDir).filePath("health-check-video.mp4");
			}
		}
		QString diskDetails;
		if(CheckExportDiskSpace(estAudioPath, estVideoPath, numFrames, &diskDetails))
			okLines << tr("Schijfruimtecheck: OK.");
		else
			failLines << tr("Schijfruimtecheck faalde: %1").arg(diskDetails);
	}

	QString report = tr("Project Health Check\n");
	if(!okLines.isEmpty())
		report += tr("\nOK:\n - %1").arg(okLines.join("\n - "));
	if(!warnLines.isEmpty())
		report += tr("\n\nWaarschuwingen:\n - %1").arg(warnLines.join("\n - "));
	if(!failLines.isEmpty())
		report += tr("\n\nFouten:\n - %1").arg(failLines.join("\n - "));

	if(!failLines.isEmpty())
		QMessageBox::warning(this, tr("Project Health Check"), report);
	else if(!warnLines.isEmpty())
		QMessageBox::information(this, tr("Project Health Check"), report);
	else
		QMessageBox::information(
				this,
				tr("Project Health Check"),
				report + tr("\n\nAlles ziet er goed uit."));
}

void MainWindow::ResetWindowLayoutToStandard()
{
	QSettings settings;
	settings.beginGroup("ui");
	settings.setValue("window-layout-mode", "standard");
	settings.setValue("window-layout-dual-screen", false);
	settings.setValue("window-layout-single-fill", false);
	settings.setValue("window-layout-dual-swap", false);
	settings.setValue("window-layout-target-monitor", 0);
	settings.endGroup();

	if(!previewDockWidget)
		PositionPreviewWindowBesideMainWindow();

	QMessageBox::information(
			this,
			tr("Vensterlayout hersteld"),
			tr("De vensterlayout staat nu op standaard (monitor-onafhankelijk)."));
}

QString MainWindow::RunFfmpegSelfTest(QString *errorOut) const
{
	if(errorOut) errorOut->clear();
#ifdef USELIBAV
	return tr("Ingebouwde LibAV encoder actief (geen externe FFmpeg vereist).");
#else
	const QString ffmpegBin = FindExternalFfmpeg();
	if(ffmpegBin.isEmpty())
	{
		if(errorOut)
		{
			*errorOut = tr("FFmpeg uitvoerbaar bestand niet gevonden in PATH.\n"
					"Installeer FFmpeg of plaats ffmpeg.exe naast AEO-Light.");
		}
		return QString();
	}

	if(!ffmpegSelfTestVersion.isEmpty() && ffmpegSelfTestBinary == ffmpegBin)
		return ffmpegSelfTestVersion;

	// The first start of the bundled ffmpeg.exe can take longer than a few
	// seconds while Windows loads the file and its libraries. Read the version
	// text while waiting, and try once more before reporting a time-out.
	QString lastError;
	for(int attempt = 0; attempt < 2; ++attempt)
	{
		QProcess ffmpeg;
		ffmpeg.setProcessChannelMode(QProcess::MergedChannels);
		ffmpeg.start(ffmpegBin, QStringList() << "-hide_banner" << "-version");
		if(!ffmpeg.waitForStarted(15000)
				&& ffmpeg.state() == QProcess::NotRunning
				&& ffmpeg.error() == QProcess::FailedToStart)
		{
			lastError = tr("FFmpeg kon niet starten via: %1")
					.arg(QDir::toNativeSeparators(ffmpegBin));
			continue;
		}

		QByteArray raw;
		QElapsedTimer timer;
		timer.start();
		const int timeoutMs = 25000;
		bool finished = false;
		while(timer.elapsed() < timeoutMs)
		{
			if(ffmpeg.state() == QProcess::NotRunning)
			{
				finished = true;
				break;
			}
			ffmpeg.waitForReadyRead(200);
			raw += ffmpeg.readAll();
		}
		if(!finished && ffmpeg.state() == QProcess::NotRunning)
			finished = true;
		raw += ffmpeg.readAll();

		if(!finished)
		{
			ffmpeg.kill();
			ffmpeg.waitForFinished(2000);
			lastError = tr("FFmpeg test time-out. Controleer de installatie.");
			continue;
		}

		const QString output = QString::fromLocal8Bit(raw).trimmed();
		if(ffmpeg.exitStatus() != QProcess::NormalExit || ffmpeg.exitCode() != 0)
		{
			if(errorOut)
			{
				*errorOut = tr("FFmpeg reageerde met een foutcode (%1).\n%2")
						.arg(ffmpeg.exitCode())
						.arg(output.left(800));
			}
			return QString();
		}

		QString firstLine;
		const QStringList lines = output.split('\n', Qt::SkipEmptyParts);
		for(const QString &line : lines)
		{
			const QString trimmed = line.trimmed();
			if(!trimmed.isEmpty())
			{
				firstLine = trimmed;
				break;
			}
		}
		if(firstLine.isEmpty())
			firstLine = tr("FFmpeg reageerde zonder versie-output.");
		ffmpegSelfTestBinary = ffmpegBin;
		ffmpegSelfTestVersion = firstLine;
		return firstLine;
	}

	if(errorOut)
		*errorOut = lastError;
	return QString();
#endif
}

QString MainWindow::ExportTempRoot() const
{
	QSettings settings;
	settings.beginGroup("extraction");
	const QString configured = settings.value("temp-directory").toString().trimmed();
	settings.endGroup();
	if(!configured.isEmpty())
	{
		const QFileInfo info(configured);
		if(info.exists() && info.isDir() && info.isWritable())
			return info.absoluteFilePath();
	}
	return QDir::tempPath();
}

void MainWindow::SetExportTempRoot(const QString &directory)
{
	QSettings settings;
	settings.beginGroup("extraction");
	settings.setValue("temp-directory", QFileInfo(directory).absoluteFilePath());
	settings.endGroup();
	settings.sync();
}

bool MainWindow::CheckExportDiskSpace(const QString &audioPath, const QString &videoPath,
		long numFrames, QString *detailsOut) const
{
	if(detailsOut) detailsOut->clear();
	if(numFrames <= 0 || audioPath.trimmed().isEmpty())
		return true;

	const double fps = ReadFpsFromUiIndex(ui->filmrate_PD->currentIndex());
	const int sampleRate = (ui->filerate_PD->currentIndex() == 1) ? 96000 : 48000;
	const int bitDepth = ui->bitDepthComboBox->currentText().split(" ")[0].toInt();
	const int channels = 2;
	const double seconds = std::max(0.01, static_cast<double>(numFrames) / std::max(1.0, fps));
	const double bytesPerSecond = sampleRate * channels * std::max(1, bitDepth) / 8.0;
	const qint64 audioBytes = std::max<qint64>(
			2 * 1024 * 1024,
			static_cast<qint64>(seconds * bytesPerSecond + 2 * 1024 * 1024));

	qint64 videoBytes = 0;
	qint64 tempBytes = 0;
	if(!videoPath.trimmed().isEmpty())
	{
		QSize estimatedSize = VideoResolutionSizeForMode(videoResolutionMode);
		if(estimatedSize.width() <= 0 || estimatedSize.height() <= 0)
		{
			if(currentFrameTexture &&
					currentFrameTexture->width > 0 &&
					currentFrameTexture->height > 0)
			{
				estimatedSize = QSize(
						std::max(320, currentFrameTexture->width),
						std::max(240, currentFrameTexture->height));
			}
			else
			{
				estimatedSize = QSize(1920, 1080);
			}
		}

		double bitsPerPixel = 0.22;
		switch(videoExportMode)
		{
		case SIMPLE_EXPORT_FAST: bitsPerPixel = 0.14; break;
		case SIMPLE_EXPORT_QUALITY: bitsPerPixel = 0.30; break;
		case SIMPLE_EXPORT_ULTRA: bitsPerPixel = 0.45; break;
		default: bitsPerPixel = 0.22; break;
		}
		if(videoCodecMode == VIDEO_CODEC_HEVC) bitsPerPixel *= 0.75;
		if(videoCodecMode == VIDEO_CODEC_MPEG4) bitsPerPixel *= 1.25;

		const long double totalPixels = static_cast<long double>(estimatedSize.width()) *
				static_cast<long double>(estimatedSize.height()) *
				static_cast<long double>(std::max<long>(1, numFrames));
		videoBytes = static_cast<qint64>(totalPixels * bitsPerPixel / 8.0L) +
				16 * 1024 * 1024;

#ifndef USELIBAV
		// External FFmpeg workflow writes temporary PNG frames before muxing.
		tempBytes = static_cast<qint64>(totalPixels * 1.2L) + 64 * 1024 * 1024;
#endif
	}

	QHash<QString, qint64> neededByRoot;
	auto addNeed = [&](const QString &targetPath, qint64 bytes)
	{
		if(targetPath.trimmed().isEmpty() || bytes <= 0) return;
		const QString absolutePath = QFileInfo(targetPath).absolutePath();
		QStorageInfo storage(absolutePath);
		QString root = storage.rootPath();
		if(root.isEmpty())
			root = absolutePath;
		neededByRoot[root] += bytes;
	};

	addNeed(audioPath, audioBytes);
	addNeed(videoPath, videoBytes);
#ifndef USELIBAV
	if(!videoPath.trimmed().isEmpty() && tempBytes > 0)
	{
		const QString tempPlaceholder = QDir(ExportTempRoot()).filePath(
				"aeo-temp-space-check.tmp");
		addNeed(tempPlaceholder, tempBytes);
	}
#endif

	const qint64 safetyMargin = 128 * 1024 * 1024;
	bool enoughSpace = true;
	QStringList lines;
	lines << tr("Geschatte ruimte: audio %1, video %2, tijdelijk %3.")
			.arg(FormatBytesHumanReadable(audioBytes))
			.arg(FormatBytesHumanReadable(videoBytes))
			.arg(FormatBytesHumanReadable(tempBytes));
	if(tempBytes > 0)
	{
		lines << tr("Tijdelijke bestanden: %1")
				.arg(QDir::toNativeSeparators(ExportTempRoot()));
	}

	for(auto it = neededByRoot.constBegin(); it != neededByRoot.constEnd(); ++it)
	{
		const QString root = it.key();
		const qint64 needed = it.value();
		QStorageInfo storage(root);
		const qint64 available = storage.bytesAvailable();
		const qint64 neededWithMargin = needed + safetyMargin;
		const bool availabilityKnown = (available >= 0);
		const bool rootOk = !availabilityKnown || (available >= neededWithMargin);
		enoughSpace = enoughSpace && rootOk;
		if(availabilityKnown)
		{
			lines << tr("Schijf %1: beschikbaar %2, nodig %3 (incl. marge).")
					.arg(QDir::toNativeSeparators(root))
					.arg(FormatBytesHumanReadable(available))
					.arg(FormatBytesHumanReadable(neededWithMargin));
		}
		else
		{
			lines << tr("Schijf %1: beschikbare ruimte kon niet worden bepaald; geschatte nood %2.")
					.arg(QDir::toNativeSeparators(root))
					.arg(FormatBytesHumanReadable(neededWithMargin));
		}
	}

	if(detailsOut)
		*detailsOut = lines.join("\n");
	return enoughSpace;
}

bool MainWindow::ConfirmExportDiskSpace(const QString &audioPath,
		const QString &videoPath, long numFrames)
{
	bool previewHidden = false;
	auto restore = [this, &previewHidden]()
	{
		if(previewHidden && previewContainerWidget)
		{
			previewContainerWidget->setVisible(true);
			previewHidden = false;
		}
	};

	while(true)
	{
		QString details;
		if(CheckExportDiskSpace(audioPath, videoPath, numFrames, &details))
		{
			restore();
			return true;
		}

		if(!previewHidden && previewContainerWidget &&
				previewContainerWidget->isVisible())
		{
			previewContainerWidget->setVisible(false);
			previewHidden = true;
		}

		QMessageBox box(this);
		box.setIcon(QMessageBox::Warning);
		box.setWindowModality(Qt::ApplicationModal);
		box.setWindowFlag(Qt::WindowStaysOnTopHint, true);
		box.setWindowTitle(tr("Mogelijk te weinig schijfruimte"));
		box.setText(tr("De export heeft mogelijk onvoldoende vrije schijfruimte.\n\n%1\n\n"
				"Kies een andere schijf voor de tijdelijke bestanden. "
				"Audio en video blijven op de gekozen exportlocatie.")
				.arg(details));
		QPushButton *proceed = box.addButton(
				tr("Toch doorgaan"), QMessageBox::AcceptRole);
		QPushButton *choose = box.addButton(
				tr("Andere schijf voor tijdelijke bestanden…"),
				QMessageBox::ActionRole);
		box.addButton(tr("Annuleren"), QMessageBox::RejectRole);
		box.setDefaultButton(choose);
		box.exec();

		if(box.clickedButton() == proceed)
		{
			restore();
			return true;
		}
		if(box.clickedButton() != choose)
		{
			lastExtractFailureReason = tr("Export geannuleerd: onvoldoende schijfruimte.");
			restore();
			return false;
		}

		const QString outputHint = QFileInfo(
				videoPath.trimmed().isEmpty() ? audioPath : videoPath).absolutePath();
		const QString startDir = QFileInfo(outputHint).isDir() ?
				outputHint : ExportTempRoot();
		const QString chosen = QFileDialog::getExistingDirectory(
				this,
				tr("Map voor tijdelijke exportbestanden"),
				startDir,
				QFileDialog::ShowDirsOnly | QFileDialog::DontResolveSymlinks);
		if(chosen.trimmed().isEmpty())
			continue;

		const QString chosenDir = QFileInfo(chosen).absoluteFilePath();
		QFile probe(QDir(chosenDir).filePath(".aeo-write-test"));
		if(!QFileInfo(chosenDir).isDir() || !probe.open(QIODevice::WriteOnly))
		{
			QMessageBox::warning(
					this,
					tr("Map niet bruikbaar"),
					tr("Die map is niet schrijfbaar. Kies een andere schijf of map."));
			continue;
		}
		probe.close();
		probe.remove();
		SetExportTempRoot(chosenDir);
	}
}

bool MainWindow::CheckExportIntegrity(const QString &audioPath, const QString &videoPath,
		long numFrames, QString *detailsOut) const
{
	if(detailsOut) detailsOut->clear();
	QStringList issues;
	QStringList info;

	const QFileInfo audioInfo(audioPath);
	if(!audioInfo.exists() || audioInfo.size() <= 44)
	{
		issues << tr("Audio-output ontbreekt of is te klein.");
	}
	else
	{
		const int sampleRate = (ui->filerate_PD->currentIndex() == 1) ? 96000 : 48000;
		const int bitDepth = ui->bitDepthComboBox->currentText().split(" ")[0].toInt();
		const int channels = 2;
		const qint64 payloadBytes = std::max<qint64>(0, audioInfo.size() - 44);
		const double bytesPerSecond = sampleRate * channels * std::max(1, bitDepth) / 8.0;
		const double audioDurationSec = payloadBytes / std::max(1.0, bytesPerSecond);
		info << tr("Audio duur: %1s").arg(audioDurationSec, 0, 'f', 2);
		if(audioDurationSec <= 0.01)
			issues << tr("Audio-output lijkt leeg (duur <= 0).");
		if(numFrames > 0)
		{
			const double expectedDuration = static_cast<double>(numFrames) /
					std::max(1.0, ReadFpsFromUiIndex(ui->filmrate_PD->currentIndex()));
			if(audioDurationSec < expectedDuration * 0.2)
			{
				issues << tr("Audio-outputduur is veel korter dan verwacht.");
			}
		}
	}

	if(!videoPath.trimmed().isEmpty())
	{
		const QFileInfo videoInfo(videoPath);
		if(!videoInfo.exists() || videoInfo.size() <= 1024)
		{
			issues << tr("Video-output ontbreekt of is te klein.");
		}
		else
		{
			info << tr("Video grootte: %1").arg(FormatBytesHumanReadable(videoInfo.size()));
		}
	}

	QString summary;
	if(!info.isEmpty())
		summary += info.join(", ");
	if(!issues.isEmpty())
	{
		if(!summary.isEmpty()) summary += "\n";
		summary += issues.join("\n");
	}
	if(detailsOut) *detailsOut = summary;
	return issues.isEmpty();
}

bool MainWindow::AnalyzeCurrentFrameAutoStats(double &meanLuma, double &lumaLow,
		double &lumaHigh, double &channelSpread,
		double *meanR, double *meanG, double *meanB) const
{
	AutoFrameStats stats;
	if(!ComputeAutoFrameStats(currentFrameTexture, stats))
		return false;
	meanLuma = stats.meanLuma;
	lumaLow = stats.lumaLow;
	lumaHigh = stats.lumaHigh;
	channelSpread = stats.channelSpread;
	if(meanR) *meanR = stats.meanR;
	if(meanG) *meanG = stats.meanG;
	if(meanB) *meanB = stats.meanB;
	return true;
}

void MainWindow::ApplyAutoOptimizationToFrameControls(bool forceApply)
{
	if(autoOptimizeFrameApplyLock || applyingProjectSettings)
		return;
	if(!forceApply && !autoOptimizeFramesEnabled)
		return;
	if(frame_window == NULL || !currentFrameTexture)
	{
		UpdateAutoOptimizationControls();
		return;
	}
	if(frame_window->is_rendering)
		return;

	double meanLuma = 0.0;
	double lumaLow = 0.0;
	double lumaHigh = 0.0;
	double channelSpread = 0.0;
	double meanR = 0.0;
	double meanG = 0.0;
	double meanB = 0.0;
	if(!AnalyzeCurrentFrameAutoStats(
			meanLuma, lumaLow, lumaHigh, channelSpread, &meanR, &meanG, &meanB))
	{
		UpdateAutoOptimizationControls();
		return;
	}

	const double profileStrength = AutoProfileStrength(autoOptimizeProfileMode);
	const double contrastStrength = autoOptimizeContrastEnabled ?
			profileStrength * (std::max(0, autoContrastLevel) / 100.0) : 0.0;
	const double colorStrength = autoOptimizeColorEnabled ?
			profileStrength * (std::max(0, autoColorLevel) / 100.0) : 0.0;
	const double range = std::max(0.01, lumaHigh - lumaLow);
	const double targetMean = 0.52;
	const double targetRange = 0.62;
	const double meanDelta = targetMean - meanLuma;
	const double contrastDelta = targetRange - range;

	autoOptimizeFrameApplyLock = true;
	if(contrastStrength > 0.0)
	{
		const int liftTarget = ClampRangeInt(
				int(std::lround((meanDelta * 120.0 + contrastDelta * 25.0) * contrastStrength)),
				-45, 45);
		const int gammaTarget = ClampRangeInt(
				int(std::lround(100.0 - meanDelta * 50.0 * contrastStrength)),
				80, 130);
		const int gainTarget = ClampRangeInt(
				int(std::lround(100.0 + contrastDelta * 190.0 * contrastStrength)),
				75, 190);
		QSignalBlocker lockLift(ui->liftSlider);
		QSignalBlocker lockGamma(ui->gammaSlider);
		QSignalBlocker lockGain(ui->gainSlider);
		ui->liftSlider->setValue(liftTarget);
		ui->gammaSlider->setValue(gammaTarget);
		ui->gainSlider->setValue(gainTarget);
		ui->liftLabel->setText(QString::number(liftTarget / 100.f, 'f', 2));
		ui->gammaLabel->setText(QString::number(gammaTarget / 100.f, 'f', 2));
		ui->gainLabel->setText(QString::number(gainTarget / 100.f, 'f', 2));
	}
	if(colorStrength > 0.0)
	{
		const double avg = (meanR + meanG + meanB) / 3.0;
		auto channelValue = [&](double channelMean) -> int
		{
			if(channelMean < 0.02) return 100;
			double gain = avg / channelMean;
			gain = 1.0 + (gain - 1.0) * colorStrength;
			gain = std::max(0.70, std::min(1.40, gain));
			return ClampRangeInt(int(std::lround(gain * 100.0)), 70, 140);
		};
		const int redTarget = channelValue(meanR);
		const int greenTarget = channelValue(meanG);
		const int blueTarget = channelValue(meanB);
		QSignalBlocker lockRed(ui->redBalanceSlider);
		QSignalBlocker lockGreen(ui->greenBalanceSlider);
		QSignalBlocker lockBlue(ui->blueBalanceSlider);
		QSignalBlocker lockDesat(ui->desatBox);
		ui->redBalanceSlider->setValue(redTarget);
		ui->greenBalanceSlider->setValue(greenTarget);
		ui->blueBalanceSlider->setValue(blueTarget);
		ui->redBalanceLabel->setText(QString::number(redTarget / 100.f, 'f', 2));
		ui->greenBalanceLabel->setText(QString::number(greenTarget / 100.f, 'f', 2));
		ui->blueBalanceLabel->setText(QString::number(blueTarget / 100.f, 'f', 2));
		if(ui->desatBox->isChecked())
			ui->desatBox->setChecked(false);
	}
	autoOptimizeFrameApplyLock = false;
	GPU_Params_Update(1);
	UpdateAutoOptimizationControls();
}

bool MainWindow::ComputeAutoVideoEqSettings(double &brightness, double &contrast,
		double &saturation, QString *summary) const
{
	double meanLuma = 0.0;
	double lumaLow = 0.0;
	double lumaHigh = 0.0;
	double channelSpread = 0.0;
	if(!AnalyzeCurrentFrameAutoStats(meanLuma, lumaLow, lumaHigh, channelSpread))
		return false;

	const double profileStrength = AutoProfileStrength(autoOptimizeProfileMode);
	const double contrastStrength = autoOptimizeContrastEnabled ?
			profileStrength * (std::max(0, autoContrastLevel) / 100.0) : 0.0;
	const double colorStrength = autoOptimizeColorEnabled ?
			profileStrength * (std::max(0, autoColorLevel) / 100.0) : 0.0;
	const double range = std::max(0.01, lumaHigh - lumaLow);
	brightness = 0.0;
	contrast = 1.0;
	saturation = 1.0;
	if(contrastStrength > 0.0)
	{
		brightness = std::max(-0.20, std::min(0.20,
				(0.52 - meanLuma) * 0.45 * contrastStrength));
		contrast = std::max(0.75, std::min(1.45,
				1.0 + (0.62 - range) * 1.35 * contrastStrength));
	}
	if(colorStrength > 0.0)
	{
		saturation = std::max(0.75, std::min(1.45,
				1.0 + (0.10 - channelSpread) * 2.2 * colorStrength));
	}

	if(summary)
	{
		*summary = tr("Video auto: contrast %1x, helderheid %2, saturatie %3x.")
				.arg(contrast, 0, 'f', 2)
				.arg(brightness, 0, 'f', 2)
				.arg(saturation, 0, 'f', 2);
	}
	return true;
}

void MainWindow::UpdateAudioQualityPresetFromControls()
{
	if(audioQualityPresetSyncLock) return;
	audioQualityPresetSyncLock = true;

	int targetPreset = AUDIO_QUALITY_PRESET_CUSTOM;
	const int samplerateIndex = ui->filerate_PD->currentIndex();
	const int bitDepthIndex = ui->bitDepthComboBox->currentIndex();
	const int bitrateKbps = videoAudioBitrateKbps;

	if(samplerateIndex == 0 && bitDepthIndex == 0 && bitrateKbps == 128)
		targetPreset = AUDIO_QUALITY_PRESET_COMPACT;
	else if(samplerateIndex == 0 && bitDepthIndex == 1 && bitrateKbps == 192)
		targetPreset = AUDIO_QUALITY_PRESET_STANDARD;
	else if(samplerateIndex == 1 && bitDepthIndex == 1 && bitrateKbps == 320)
		targetPreset = AUDIO_QUALITY_PRESET_HIGH;

	if(ui->audioQualityPresetComboBox->currentIndex() != targetPreset)
		ui->audioQualityPresetComboBox->setCurrentIndex(targetPreset);

	audioQualityPresetSyncLock = false;
}

void MainWindow::UpdateAudioOnlyQualityPresetFromControls()
{
	if(audioOnlyQualityPresetSyncLock) return;
	audioOnlyQualityPresetSyncLock = true;

	int targetPreset = AUDIO_QUALITY_PRESET_CUSTOM;
	const int samplerateIndex = ui->filerate_PD->currentIndex();
	const int bitDepthIndex = ui->bitDepthComboBox->currentIndex();

	if(samplerateIndex == 0 && bitDepthIndex == 0)
		targetPreset = AUDIO_QUALITY_PRESET_COMPACT;
	else if(samplerateIndex == 0 && bitDepthIndex == 1)
		targetPreset = AUDIO_QUALITY_PRESET_STANDARD;
	else if(samplerateIndex == 1 && bitDepthIndex == 1)
		targetPreset = AUDIO_QUALITY_PRESET_HIGH;

	if(ui->audioOnlyQualityPresetComboBox->currentIndex() != targetPreset)
		ui->audioOnlyQualityPresetComboBox->setCurrentIndex(targetPreset);

	audioOnlyQualityPresetSyncLock = false;
}

QString MainWindow::BuildOutputNameFromTemplate(const QString &ext) const
{
	QString templ = ui->outputFilenameTemplateEdit->text().trimmed();
	if(templ.isEmpty())
		templ = "{source}_{datetime}";

	QString sourceName = "aeo-light";
	if(this->scan.inFile.IsReady())
	{
		QFileInfo fi(QString::fromStdString(this->scan.inFile.GetFileName()));
		QString base = fi.completeBaseName().trimmed();
		if(!base.isEmpty())
			sourceName = base;
	}

	const QDateTime now = QDateTime::currentDateTime();
	const QString sizeToken = VideoResolutionLabelForMode(videoResolutionMode);
	const QString framesToken = QString("%1-%2")
			.arg(ui->frameInSpinBox->value())
			.arg(ui->frameOutSpinBox->value());

	QString baseName = templ;
	baseName.replace("{source}", sourceName, Qt::CaseInsensitive);
	baseName.replace("{project}", sourceName, Qt::CaseInsensitive);
	baseName.replace("{date}", now.toString("yyyyMMdd"), Qt::CaseInsensitive);
	baseName.replace("{time}", now.toString("HHmmss"), Qt::CaseInsensitive);
	baseName.replace("{datetime}", now.toString("yyyyMMdd_HHmmss"), Qt::CaseInsensitive);
	baseName.replace("{frames}", framesToken, Qt::CaseInsensitive);
	baseName.replace("{size}", sizeToken, Qt::CaseInsensitive);
	baseName = SanitizeFilenamePart(baseName);

	QString safeExt = ext;
	if(!safeExt.isEmpty() && !safeExt.startsWith("."))
		safeExt.prepend(".");
	if(!safeExt.isEmpty() && baseName.endsWith(safeExt, Qt::CaseInsensitive))
		return baseName;
	return baseName + safeExt;
}

void MainWindow::ApplyThemeFromSettings()
{
	QSettings settings;
	settings.beginGroup("ui");
	QString theme = settings.value("theme", "light").toString().toLower();
	settings.endGroup();

	if(theme == "dark")
		qApp->setStyleSheet(BuildDarkThemeStyleSheet());
	else
		qApp->setStyleSheet(BuildLightThemeStyleSheet());

	UpdateEmbeddedPreviewBadgeAppearance();
	paintAeoEta();
}

void MainWindow::on_frame_numberSpinBox_valueChanged(int arg1)
{
	// load the previous frame so that overlap can be computed

	if(arg1 > ui->frame_numberSpinBox->minimum())
		Load_Frame_Texture(arg1-1);


	Load_Frame_Texture(arg1);
    ui->playSlider->setValue(  arg1);
     ui->frameNumberTimeCodeLabel->setText( Compute_Timecode_String(arg1));
	SyncPreviewFrameControls();

}


void MainWindow::on_HeightCalculateBtn_clicked()
{
	if (frame_window!=NULL && frame_window->is_calc==false)
	{
		frame_window->is_calc=false;

		frame_window->bestloc=frame_window->bestmatch.postion;

		this->ui->FramePitchendSlider->setValue(
				int( (1.0-(1.0+(frame_window->overlap[3] -
						frame_window->overlap[0]))) * 1000.0));
		NormalizePitchControls(false);

		frame_window->currmatch = frame_window->bestmatch;
		frame_window->currstart = frame_window->overlap[3];
		frame_window->is_calc=true;

		//this->ui->FramePitchendSlider->setEnabled(false);

		this->ui->HeightCalculateBtn->setText("Unlock Height");
	}
	else
	{
		frame_window->is_calc=false;

		this->ui->FramePitchendSlider->setEnabled(true);

		this->ui->HeightCalculateBtn->setText("Lock Height");
	}
}


void MainWindow::on_extractGLButton_clicked()
{
	if(QApplication::keyboardModifiers() & Qt::ShiftModifier)
		extractGL(false);
	else
		extractGL(true);
}

void MainWindow::on_testRunExportButton_clicked()
{
	if(!this->scan.inFile.IsReady()) return;

	const int minFrame = this->scan.inFile.FirstFrame();
	const int maxFrame = this->scan.inFile.LastFrame();
	if(maxFrame < minFrame) return;

	QDialog dialog(this);
	dialog.setWindowTitle(tr("Test Run - framebereik"));

	QVBoxLayout layout(&dialog);
	QLabel help(
			"Kies een deelbereik om de instellingen te testen.\n"
			"Een bestaand exportbestand wordt niet overschreven "
			"(oplopend nummer wordt toegevoegd).");
	help.setWordWrap(true);
	layout.addWidget(&help);

	QFormLayout form;
	QSpinBox firstSpin;
	QSpinBox lastSpin;
	firstSpin.setRange(minFrame, maxFrame);
	lastSpin.setRange(minFrame, maxFrame);
	firstSpin.setValue(
			std::max(minFrame, std::min(maxFrame, ui->frameInSpinBox->value())));
	lastSpin.setValue(
			std::max(minFrame, std::min(maxFrame, ui->frameOutSpinBox->value())));

	if(lastSpin.value() < firstSpin.value())
		lastSpin.setValue(firstSpin.value());

	form.addRow("Eerste frame", &firstSpin);
	form.addRow("Laatste frame", &lastSpin);
	layout.addLayout(&form);

	QLabel presetLabel("Snelle presets:");
	layout.addWidget(&presetLabel);

	QHBoxLayout presetLayout;
	QPushButton preset5s("5 sec");
	QPushButton preset100("100");
	QPushButton preset300("300");
	QPushButton preset500("500");
	QPushButton preset10s("10 sec");
	QPushButton preset20s("20 sec");
	QPushButton preset60s("1 min");
	presetLayout.addWidget(&preset5s);
	presetLayout.addWidget(&preset100);
	presetLayout.addWidget(&preset300);
	presetLayout.addWidget(&preset500);
	presetLayout.addWidget(&preset10s);
	presetLayout.addWidget(&preset20s);
	presetLayout.addWidget(&preset60s);
	presetLayout.addStretch(1);
	layout.addLayout(&presetLayout);

	auto currentFps = [&]() -> double
	{
		switch(ui->filmrate_PD->currentIndex())
		{
		case 0: return 23.976;
		case 1: return 24.0;
		case 2: return 25.0;
		default: return 24.0;
		}
	};
	auto applyPresetFrames = [&](int frameCount)
	{
		int startFrame = firstSpin.value();
		int endFrame = startFrame + frameCount - 1;
		endFrame = std::max(startFrame, std::min(maxFrame, endFrame));
		lastSpin.setValue(endFrame);
	};
	connect(&preset5s, &QPushButton::clicked, &dialog,
			[&]()
	{
		int frames = std::max(1, static_cast<int>(std::round(currentFps() * 5.0)));
		applyPresetFrames(frames);
	});
	connect(&preset100, &QPushButton::clicked, &dialog,
			[&]() { applyPresetFrames(100); });
	connect(&preset300, &QPushButton::clicked, &dialog,
			[&]() { applyPresetFrames(300); });
	connect(&preset500, &QPushButton::clicked, &dialog,
			[&]() { applyPresetFrames(500); });
	connect(&preset10s, &QPushButton::clicked, &dialog,
			[&]()
	{
		int tenSecondFrames = std::max(1, static_cast<int>(std::round(currentFps() * 10.0)));
		applyPresetFrames(tenSecondFrames);
	});
	connect(&preset20s, &QPushButton::clicked, &dialog,
			[&]()
	{
		int frames = std::max(1, static_cast<int>(std::round(currentFps() * 20.0)));
		applyPresetFrames(frames);
	});
	connect(&preset60s, &QPushButton::clicked, &dialog,
			[&]()
	{
		int frames = std::max(1, static_cast<int>(std::round(currentFps() * 60.0)));
		applyPresetFrames(frames);
	});

	QCheckBox loopCheck("Loop test-run");
	QSpinBox loopCountSpin;
	loopCountSpin.setRange(2, 20);
	loopCountSpin.setValue(3);
	loopCountSpin.setSuffix("x");
	loopCountSpin.setEnabled(false);

	QHBoxLayout loopLayout;
	loopLayout.addWidget(&loopCheck);
	loopLayout.addWidget(&loopCountSpin);
	loopLayout.addStretch(1);
	layout.addLayout(&loopLayout);

	QCheckBox dryRunCheck(
			"Test zonder wegschrijven (tijdelijke bestanden)");
	layout.addWidget(&dryRunCheck);

	connect(&loopCheck, &QCheckBox::toggled, &dialog,
			[&](bool checked)
	{
		loopCountSpin.setEnabled(checked);
	});
	connect(&firstSpin,
			static_cast<void(QSpinBox::*)(int)>(&QSpinBox::valueChanged),
			&dialog,
			[&](int firstValue)
	{
		if(lastSpin.value() < firstValue)
			lastSpin.setValue(firstValue);
	});

	QDialogButtonBox buttons(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
	layout.addWidget(&buttons);
	connect(&buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
	connect(&buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

	if(dialog.exec() != QDialog::Accepted)
		return;

	int first = firstSpin.value();
	int last = lastSpin.value();
	if(last < first)
		std::swap(first, last);

	const int prevFrameIn = ui->frameInSpinBox->value();
	const int prevFrameOut = ui->frameOutSpinBox->value();

	ui->frameInSpinBox->setValue(first);
	ui->frameOutSpinBox->setValue(last);

	const int runCount = loopCheck.isChecked() ? loopCountSpin.value() : 1;
	const bool dryRun = dryRunCheck.isChecked();
	const bool suppressDialogs = (runCount > 1) || dryRun;
	const QString prevAudioOutputText = ui->audioOutputFilenameEdit->text();
	const QString prevVideoOutputText = ui->videoOutputFilenameEdit->text();

	int completedRuns = 0;
	bool success = true;
	QString suggestedAudioForLoop = ui->audioOutputFilenameEdit->text().trimmed();
	QStringList keptTempFiles;

	if(runCount > 1 && !dryRun && suggestedAudioForLoop.isEmpty())
	{
		QString expDir = this->prevExportDir;
		if(expDir.isEmpty())
		{
			QSettings settings;
			settings.beginGroup("default-folder");
			expDir = settings.value("export").toString();
			if(expDir.isEmpty())
			{
				expDir = QStandardPaths::writableLocation(
							QStandardPaths::DocumentsLocation);
			}
			settings.endGroup();
		}
		suggestedAudioForLoop = QDir(expDir).filePath(
				BuildOutputNameFromTemplate(".wav"));
	}
	if(runCount > 1 && !dryRun && !suggestedAudioForLoop.isEmpty())
	{
		ui->audioOutputFilenameEdit->setText(suggestedAudioForLoop);
		if(ui->outputVideoCheckBox->isChecked() &&
				ui->videoOutputFilenameEdit->text().trimmed().isEmpty())
		{
			QString expDir = QFileInfo(suggestedAudioForLoop).absolutePath();
			if(expDir.isEmpty()) expDir = ExportTempRoot();
			ui->videoOutputFilenameEdit->setText(QDir(expDir).filePath(
					BuildOutputNameFromTemplate(
							VideoContainerExtensionForMode(videoContainerMode))));
		}
	}

	for(int i = 0; i < runCount; ++i)
	{
		if(dryRun)
		{
			const QString tempStamp = QString("%1-%2")
					.arg(QDateTime::currentMSecsSinceEpoch())
					.arg(i + 1);
			QString tempAudio = QDir(ExportTempRoot()).filePath(
					QString("aeo-test-%1.wav").arg(tempStamp));
			QString tempVideo;
			if(ui->outputVideoCheckBox->isChecked())
			{
				tempVideo = QDir(ExportTempRoot()).filePath(
						QString("aeo-test-video-%1%2")
								.arg(tempStamp)
								.arg(VideoContainerExtensionForMode(videoContainerMode)));
				ui->videoOutputFilenameEdit->setText(tempVideo);
			}
			ui->audioOutputFilenameEdit->setText(tempAudio);
			success = extractGL(QString(), true, true, true);
			if(autoCleanupTempFilesEnabled)
			{
				QFile::remove(tempAudio);
				if(!tempVideo.isEmpty())
					QFile::remove(tempVideo);
			}
			else
			{
				keptTempFiles << QDir::toNativeSeparators(tempAudio);
				if(!tempVideo.isEmpty())
					keptTempFiles << QDir::toNativeSeparators(tempVideo);
			}
		}
		else
		{
			if(runCount > 1)
				success = extractGL(QString(), true, true, false);
			else
				success = extractGL(true);
		}

		if(!success)
			break;

		++completedRuns;
	}

	ui->frameInSpinBox->setValue(prevFrameIn);
	ui->frameOutSpinBox->setValue(prevFrameOut);
	if(dryRun)
	{
		ui->audioOutputFilenameEdit->setText(prevAudioOutputText);
		ui->videoOutputFilenameEdit->setText(prevVideoOutputText);
		SaveExtractOutputSettings();
	}

	if(suppressDialogs)
	{
		const QString title = success ? tr("Test Run voltooid") :
				tr("Test Run onderbroken");
		const QString mode = dryRun ?
				tr("zonder definitieve outputbestanden") :
				tr("met outputbestanden");
		QString detail = tr("%1 van %2 run(s) uitgevoerd (%3).")
				.arg(completedRuns)
				.arg(runCount)
				.arg(mode);
		if(!keptTempFiles.isEmpty())
		{
			detail += tr("\nTijdelijke bestanden bewaard (%1): %2")
					.arg(keptTempFiles.size())
					.arg(keptTempFiles.join(", "));
		}
		QMessageBox::information(this, title, detail);
	}
}

bool MainWindow::extractGL(QString filename, bool doTimer,
		bool suppressResultDialog, bool skipSidecarWrite)
{
	SaveLastUsedSettingsSnapshot();
	lastExtractFailureReason.clear();
	bool batch = true;
	MetaData meta;
	QString videoFilename;
	outputConflictMode = ClampRangeInt(
			ui->outputConflictModeComboBox->currentIndex(), 0, 1);
	outputOpenFolderAfterExport = ui->outputOpenFolderCheckBox->isChecked();
	autoCleanupTempFilesEnabled = ui->outputAutoCleanupTempCheckBox->isChecked();
	exportReportMode = ClampRangeInt(
			ui->outputExportReportModeComboBox->currentIndex(),
			EXPORT_REPORT_OFF, EXPORT_REPORT_BOTH);
	queueBatchReportMode = ClampRangeInt(
			ui->queueBatchReportModeComboBox->currentIndex(),
			QUEUE_BATCH_REPORT_OFF, QUEUE_BATCH_REPORT_BOTH);
	const bool autoNumberOutputs = (outputConflictMode == 0);
	videoExportMode = ClampRangeInt(
			ui->videoExportModeComboBox->currentIndex(),
			SIMPLE_EXPORT_FAST, SIMPLE_EXPORT_ULTRA);
	videoAudioOffsetCorrectionEnabled = false;
	videoUseStableFrameCrop = ui->videoStableCropCheckBox->isChecked();
	videoDriftSensitivityFactor = std::max(
			0.1f, ui->videoDriftSensitivitySlider->value() / 100.0f);
	videoFlipHorizontal = false;
	videoFlipVertical = false;
	videoRotationDegrees = 0;

	if(!this->scan.inFile.IsReady() || this->scan.inFile.NumFrames() < 2)
	{
		QMessageBox::warning(
				this,
				tr("Exporteren"),
				tr("De geladen bron bevat maar %1 frame. Voor de export is ook het volgende frame nodig.\n"
				   "Open de eerste genummerde afbeelding van de reeks, of open het videobestand.")
						.arg(this->scan.inFile.IsReady() ? this->scan.inFile.NumFrames() : 0));
		lastExtractFailureReason = tr("De geladen bron heeft te weinig frames.");
		return false;
	}
	if(ui->frameInSpinBox->value() < this->scan.inFile.FirstFrame() ||
			ui->frameOutSpinBox->value() > this->scan.inFile.LastFrame() ||
			ui->frameOutSpinBox->value() < ui->frameInSpinBox->value())
	{
		QMessageBox::warning(
				this,
				tr("Exporteren"),
				tr("Het exportbereik valt buiten de geladen bron (%1 tot en met %2).\n"
				   "Open de bron opnieuw als niet alle frames geladen zijn.")
						.arg(this->scan.inFile.FirstFrame())
						.arg(this->scan.inFile.LastFrame()));
		lastExtractFailureReason = tr("Het exportbereik valt buiten de geladen bron.");
		return false;
	}

	long firstFrame =
			ui->frameInSpinBox->value() - this->scan.inFile.FirstFrame();
	long numFrames =
			ui->frameOutSpinBox->value() - ui->frameInSpinBox->value() + 1;

	int samplingRate = 48000;
	if(ui->filerate_PD->currentIndex() == 1) samplingRate = 96000;
	meta.timeReference = ComputeTimeReference(firstFrame, samplingRate);

	int bitDepth=ui->bitDepthComboBox->currentText().split(" ")[0].toInt();

	QString stereo = (ui->monostereo_PD->currentIndex()==0)?"dual-mono":"stereo";

	meta.codingHistory = QString("A=PCM,F=%1,W=%2,M=%3,T=AEO-Light").
			arg(samplingRate).arg(bitDepth).arg(stereo);

	keepAudioOutputFile = AudioOutputEnabled();
	const bool outputVideoWanted = ui->outputVideoCheckBox->isChecked();
	if(!keepAudioOutputFile && !outputVideoWanted)
	{
		QMessageBox::warning(
				this,
				tr("Exporteren"),
				tr("Zet Audio output of Output video aan."));
		lastExtractFailureReason = tr("Zet Audio output of Output video aan.");
		return false;
	}

	// Ask for output filename
	if(filename.isEmpty())
	{
		QString expDir;

		if(this->prevExportDir.isEmpty())
		{
			QSettings settings;
			settings.beginGroup("default-folder");
			expDir = settings.value("export").toString();
			if(expDir.isEmpty())
			{
				expDir = QStandardPaths::writableLocation(
							QStandardPaths::DocumentsLocation);
			}
			settings.endGroup();
		}
		else
		{
			expDir = this->prevExportDir;
		}

		if(keepAudioOutputFile)
		{
			filename = ui->audioOutputFilenameEdit->text().trimmed();
			if(filename.isEmpty())
			{
				const QString suggestedAudio = BuildOutputNameFromTemplate(".wav");
				filename = QFileDialog::getSaveFileName(
						this, tr("Export audio to"),
						QDir(expDir).filePath(suggestedAudio), "*.wav");
				if(filename.isEmpty())
				{
					lastExtractFailureReason = tr("Geen audio-outputbestand gekozen.");
					return false;
				}
				ui->audioOutputFilenameEdit->setText(filename);
			}
			this->prevExportDir = QFileInfo(filename).absolutePath();
			WriteLastExportDirMain("last-audio-export", this->prevExportDir);
		}
		else
		{
			filename = QDir(ExportTempRoot()).filePath(
					QString("aeo-video-audio-%1.wav")
							.arg(QDateTime::currentMSecsSinceEpoch()));
			if(this->prevExportDir.isEmpty())
				this->prevExportDir = expDir;
		}

		const bool outputVideo = ui->outputVideoCheckBox->isChecked();
		if(outputVideo)
		{
			if(this->isVideoMuxingRisky)
			{
				QMessageBox w(QMessageBox::Warning,
						tr("Video Instability Warning"),
						tr("The video creation code is unstable and may crash "
						   "the program when creating a video a second time.\n\n"
						   "Restart AEO-Light to avoid this."),
						QMessageBox::Cancel | QMessageBox::Ignore | QMessageBox::Abort,
						this);
				w.button(QMessageBox::Abort)->setText("Restart");
				w.setDefaultButton(QMessageBox::Cancel);
				int answer = w.exec();
				if(answer == QMessageBox::Abort)
				{
					QTemporaryFile savefile;
					savefile.setAutoRemove(false);
					savefile.open();
					QTextStream stream(&savefile);
					this->saveproject(stream);
					stream << "DeleteMe = true\n";
					savefile.close();
					skipCloseConfirmation = true;
					qApp->quit();
					QStringList args;
					args << savefile.fileName();
					QProcess::startDetached(qApp->arguments()[0], args);
					lastExtractFailureReason = tr("Export afgebroken: herstart aangevraagd.");
					return false;
				}
				else if(answer == QMessageBox::Cancel)
				{
					lastExtractFailureReason = tr("Export geannuleerd door gebruiker.");
					return false;
				}
			}

			videoFilename = ui->videoOutputFilenameEdit->text().trimmed();
			if(videoFilename.isEmpty())
			{
				videoFilename = QDir(expDir).filePath(
						BuildOutputNameFromTemplate(
								VideoContainerExtensionForMode(videoContainerMode)));
				ui->videoOutputFilenameEdit->setText(videoFilename);
			}
			if(videoFilename.isEmpty())
			{
				videoFilename = QFileDialog::getSaveFileName(
						this, tr("Save video as"),
						QDir(expDir).filePath("output" +
								VideoContainerExtensionForMode(videoContainerMode)),
						"*.mp4 *.mov *.mkv");
				if(videoFilename.isEmpty())
				{
					lastExtractFailureReason = tr("Geen video-outputbestand gekozen.");
					return false;
				}
				ui->videoOutputFilenameEdit->setText(videoFilename);
			}
			WriteLastExportDirMain("last-video-export",
					QFileInfo(videoFilename).absolutePath());
			videoAudioOffsetCorrectionEnabled = ui->videoAvOffsetCheckBox->isChecked();
			videoUseStableFrameCrop = ui->videoStableCropCheckBox->isChecked();
			ui->videoStableCropCheckBox->setChecked(videoUseStableFrameCrop);
			UpdateVideoStabilizationControls();
			videoFlipHorizontal = ui->outputFlipHorizontalCheckBox->isChecked();
			videoFlipVertical = ui->outputFlipVerticalCheckBox->isChecked();
			switch(ui->outputRotationComboBox->currentIndex())
			{
			case 1: videoRotationDegrees = 90; break;
			case 2: videoRotationDegrees = 180; break;
			case 3: videoRotationDegrees = 270; break;
			default: videoRotationDegrees = 0; break;
			}
		}
		else
		{
			videoFilename.clear();
			videoAudioOffsetCorrectionEnabled = false;
			videoFlipHorizontal = false;
			videoFlipVertical = false;
			videoRotationDegrees = 0;
		}

		SaveExtractOutputSettings();

		this->currentMeta = &meta;
		batch = false;
	}
	else if(!keepAudioOutputFile)
	{
		filename = QDir(ExportTempRoot()).filePath(
				QString("aeo-video-audio-%1.wav")
						.arg(QDateTime::currentMSecsSinceEpoch()));
		if(outputVideoWanted && videoFilename.isEmpty())
		{
			videoFilename = ui->videoOutputFilenameEdit->text().trimmed();
			if(videoFilename.isEmpty())
			{
				lastExtractFailureReason = tr("Geen video-outputbestand gekozen.");
				return false;
			}
		}
	}

	if(autoNumberOutputs)
	{
		filename = EnsureNonOverwritingPath(filename);
		if(!videoFilename.isEmpty())
			videoFilename = EnsureNonOverwritingPath(videoFilename);
	}

	QString directoryError;
	if(!EnsureOutputParentDirectory(filename, &directoryError))
	{
		QMessageBox::warning(this, tr("Exporteren"), directoryError);
		lastExtractFailureReason = directoryError;
		return false;
	}
	if(!videoFilename.isEmpty() && !EnsureOutputParentDirectory(videoFilename, &directoryError))
	{
		QMessageBox::warning(this, tr("Exporteren"), directoryError);
		lastExtractFailureReason = directoryError;
		return false;
	}

	if(!videoFilename.isEmpty())
	{
		QString ffmpegError;
		RunFfmpegSelfTest(&ffmpegError);
		if(!ffmpegError.isEmpty())
		{
			QMessageBox::warning(
					this,
					tr("Video-export niet klaar"),
					tr("FFmpeg-check mislukt:\n%1").arg(ffmpegError));
			lastExtractFailureReason = tr("FFmpeg-check mislukt: %1").arg(ffmpegError);
			return false;
		}
	}

	if(!ConfirmExportDiskSpace(filename, videoFilename, numFrames))
		return false;

	extractRunning = true;
	extractPaused = false;
	extractStopRequested = false;
	requestCancel = false;
	UpdateExtractRunButtons();

	QElapsedTimer timer;
	timer.start();

	av_log(NULL, AV_LOG_INFO, "Extract()\n");
	av_log(NULL, AV_LOG_INFO, "WriteAudio: %s\n", filename.toStdString().c_str());
	if(!videoFilename.isEmpty())
		av_log(NULL, AV_LOG_INFO, "WriteVideo: %s\n", videoFilename.toStdString().c_str());
	else
		av_log(NULL, AV_LOG_INFO, "WriteVideo: -no-\n");

	bool success = Extract(filename, videoFilename, firstFrame, numFrames,
			EXTRACT_LOG);
	const double elapsedSec = std::max(0.0, timer.elapsed() / 1000.0);

	QString processMsg;
	QString timingMsg;

	if(success)
	{
		lastExtractFailureReason.clear();
		processMsg = tr("Sound Extraction Complete");
		if(doTimer)
		{
			double fps = numFrames / std::max(0.001, elapsedSec);

			timingMsg = QString(tr("Elapsed time: %1 seconds. (%2 fps)")).
					arg(elapsedSec).arg(fps);
		}
		else
		{
			timingMsg = tr("Sound extraction completed successfully.");
		}

		const QString sidecarBase = (!keepAudioOutputFile && !videoFilename.isEmpty()) ?
				videoFilename : filename;
		if(!skipSidecarWrite &&
				ui->xmlSidecarComboBox->currentText() == "Premis")
		{
			write_premis_xml(
					(sidecarBase + QString(".xml")).toStdString().c_str(),
					*frame_window, this->scan.inFile,
					sidecarBase.toStdString().c_str(),
					firstFrame, numFrames
			);
		}
		else if(!skipSidecarWrite &&
				ui->xmlSidecarComboBox->currentText() == "MODS")
		{
			write_mods_xml(
					(sidecarBase + QString(".xml")).toStdString().c_str(),
					*frame_window, this->scan.inFile,
					sidecarBase.toStdString().c_str(),
					firstFrame, numFrames
			);
		}

		QString integrityDetails;
		if(!CheckExportIntegrity(filename, videoFilename, numFrames, &integrityDetails))
		{
			processMsg = tr("Extraction Complete (Integrity Warning)");
			if(!integrityDetails.trimmed().isEmpty())
				timingMsg += QString("\n%1").arg(integrityDetails);
			Log() << "Integrity warning: " << integrityDetails << "\n";
		}
		else if(!integrityDetails.trimmed().isEmpty())
		{
			Log() << "Integrity check: " << integrityDetails << "\n";
		}
	}
	else
	{
		bool hasPartialAudio = QFileInfo::exists(filename);
		bool hasPartialVideo = !videoFilename.isEmpty() &&
				QFileInfo::exists(videoFilename);
		if(this->requestCancel && (hasPartialAudio || hasPartialVideo))
		{
			processMsg = tr("Extraction Stopped (Partial Output Saved)");
			timingMsg = tr("Extraction was stopped early. A short preview file was saved for quality review.");
			lastExtractFailureReason = tr("Geannuleerd door gebruiker (gedeeltelijke output opgeslagen).");
		}
		else if(!this->requestCancel && !lastExtractFailureReason.trimmed().isEmpty())
		{
			processMsg = tr("Export mislukt");
			timingMsg = lastExtractFailureReason;
		}
		else
		{
			processMsg = tr("Sound Extraction Canceled");
			timingMsg = tr("Sound extraction canceled before finishing.");
			lastExtractFailureReason = tr("Extractie mislukt of geannuleerd.");
		}
	}

	Log() << timingMsg << "\n";
	Log() << QDateTime::currentDateTime().toString() << "\n";
	if(!batch && !skipSidecarWrite)
	{
		const bool canceled = (!success && this->requestCancel);
		WriteSingleExportReport(
				filename,
				videoFilename,
				success,
				canceled,
				firstFrame,
				numFrames,
				elapsedSec,
				timingMsg,
				processMsg);
	}
	QString folderToOpen;
	if(success && !batch && outputOpenFolderAfterExport && !suppressResultDialog)
	{
		const QString preferredPath =
				!videoFilename.isEmpty() ? videoFilename : filename;
		folderToOpen = QFileInfo(preferredPath).absolutePath();
	}

	if(!batch)
	{
		this->LogClose();
		this->currentMeta = NULL;

		if(!suppressResultDialog)
		{
			// The embedded preview is a native window. Without an owner
			// and topmost flag, this dialog falls behind the main window
			// and its modality freezes the rest of the app.
			const bool restorePreview = previewContainerWidget &&
					previewContainerWidget->isVisible();
			if(restorePreview)
				previewContainerWidget->setVisible(false);

			QMessageBox msg(this);
			msg.setWindowTitle(tr("AEO-Light"));
			msg.setIcon(QMessageBox::Information);
			msg.setText(processMsg);
			msg.setInformativeText(timingMsg);
			msg.setWindowModality(Qt::ApplicationModal);
			msg.setWindowFlag(Qt::WindowStaysOnTopHint, true);
			QPushButton *viewButton =
					msg.addButton(tr("View Log"), QMessageBox::ActionRole);
			QPushButton *okButton = msg.addButton(QMessageBox::Ok);
			msg.setDefaultButton(okButton);
			const QRect host = this->frameGeometry();
			msg.adjustSize();
			msg.move(host.center() - QPoint(msg.width() / 2, msg.height() / 2));
			this->raise();
			this->activateWindow();
			QTimer *raiseTimer = new QTimer(&msg);
			raiseTimer->setSingleShot(true);
			QObject::connect(raiseTimer, &QTimer::timeout, &msg, [&msg]()
			{
				if(!msg.isVisible()) return;
				msg.raise();
				msg.activateWindow();
			});
			raiseTimer->start(50);
			msg.exec();

			if(restorePreview && previewContainerWidget)
				previewContainerWidget->setVisible(true);

			if(msg.clickedButton() == viewButton)
			{
				#ifdef Q_OS_WIN32
				QProcess::startDetached("cmd", QStringList()
						<< "/c" << "start" << ""
						<< QDir(QDir::homePath()).filePath("AEO-log.txt"));
				#else
				QProcess::startDetached("open", QStringList()
						<< QDir::home().filePath(".aeolight.log.txt"));
				#endif
			}
		}
	}

	if(!folderToOpen.isEmpty())
		QDesktopServices::openUrl(QUrl::fromLocalFile(folderToOpen));

	if(!keepAudioOutputFile && !filename.isEmpty())
		QFile::remove(filename);

	extractRunning = false;
	extractPaused = false;
	extractStopRequested = false;
	UpdateExtractRunButtons();

	return success;
}

//----------------------------------------------------------------------------
void MainWindow::PlaySample(int index)
{
	ExtractedSound sample;

	if(samplesPlayed.size() <= index) return;

	sample = samplesPlayed[index];

	if(sample.sound == NULL) return;

	if(ui->autoLoadSettingsCheckBox->isChecked())
	{
		ExtractionParametersToGUI(sample);
		GPU_Params_Update(true);
	}

    QSoundEffect *sound = sample.sound;
    if(!sound->isPlaying())
		sound->play();

	return;
}

//----------------------------------------------------------------------------
void MainWindow::on_playSampleButton_clicked()
{
	ExtractedSound sample;

	// create a new sample:
	QTemporaryFile qtmp(QDir(ExportTempRoot()).filePath("aeoXXXXXX.wav"));
	// open and close it to ensure the name is fully resolved
	qtmp.setAutoRemove(false);
	qtmp.open();
	qtmp.close();

	long firstFrame = ui->frameInSpinBox->value() -
			this->scan.inFile.FirstFrame();
	long numFrames = 24 * 5;
	if(numFrames >
			this->scan.inFile.LastFrame() -
			ui->frameInSpinBox->value())
	{
		numFrames = this->scan.inFile.LastFrame() -
				ui->frameInSpinBox->value();
	}

	this->currentMeta = NULL;

	sample = Extract(qtmp.fileName(), QString(), firstFrame, numFrames, EXTRACT_LOG);

	static long nSample = 0;

	if(sample.err == 0)
	{
        sample.sound = new QSoundEffect();
        sample.sound->setSource(QUrl::fromLocalFile(qtmp.fileName()));
		sample.sound->play();

		SaveSampleDialog *save = new SaveSampleDialog(this);
		save->setWindowTitle(tr("Save Sample Audio"));
		save->exec();

		if(save->result() == QDialog::Accepted)
		{
			switch(save->SelectedSlot())
			{
			case 1:
				if(samplesPlayed[0].sound != NULL)
					delete samplesPlayed[0].sound;

				samplesPlayed[0] = sample;
				ui->playSample1Button->setEnabled(true);
				ui->loadSample1Button->setEnabled(true);
				break;
			case 2:
				if(samplesPlayed[1].sound != NULL)
					delete samplesPlayed[1].sound;

				samplesPlayed[1] = sample;
				ui->playSample2Button->setEnabled(true);
				ui->loadSample2Button->setEnabled(true);
				break;
			case 3:
				if(samplesPlayed[2].sound != NULL)
					delete samplesPlayed[2].sound;

				samplesPlayed[2] = sample;
				ui->playSample3Button->setEnabled(true);
				ui->loadSample3Button->setEnabled(true);
				break;
			case 4:
				if(samplesPlayed[3].sound != NULL)
					delete samplesPlayed[3].sound;

				samplesPlayed[3] = sample;
				ui->playSample4Button->setEnabled(true);
				ui->loadSample4Button->setEnabled(true);
				break;
			}
		}
	}

	return;
}

void MainWindow::on_playSample1Button_clicked()
{
	PlaySample(0);
}

void MainWindow::on_playSample2Button_clicked()
{
	PlaySample(1);
}

void MainWindow::on_playSample3Button_clicked()
{
	PlaySample(2);
}

void MainWindow::on_playSample4Button_clicked()
{
	PlaySample(3);
}

void MainWindow::on_loadSample1Button_clicked()
{
	ExtractionParametersToGUI(samplesPlayed[0]);
	GPU_Params_Update(true);
}

void MainWindow::on_loadSample2Button_clicked()
{
	ExtractionParametersToGUI(samplesPlayed[1]);
	GPU_Params_Update(true);
}

void MainWindow::on_loadSample3Button_clicked()
{
	ExtractionParametersToGUI(samplesPlayed[2]);
	GPU_Params_Update(true);
}

void MainWindow::on_loadSample4Button_clicked()
{
	ExtractionParametersToGUI(samplesPlayed[3]);
	GPU_Params_Update(true);
}

//----------------------------------------------------------------------------

ExtractedSound MainWindow::Extract(QString filename, QString videoFilename,
		long firstFrame, long numFrames, uint8_t flags)
{
	ExtractedSound ret;
	bool success;

	av_log(NULL, AV_LOG_INFO, "Extract() called:\n");
	av_log(NULL, AV_LOG_INFO, "WriteAudio: %s\n", filename.toStdString().c_str());
	if(!videoFilename.isEmpty())
		av_log(NULL, AV_LOG_INFO, "WriteVideo: %s\n", videoFilename.toStdString().c_str());
	else
		av_log(NULL, AV_LOG_INFO, "WriteVideo: -no-\n");

	// pull requested fps from GUI
	switch(ui->filmrate_PD->currentIndex())
	{
	case 0: this->frame_window->fps = 23.976; break;
	case 1: this->frame_window->fps = 24.000; break;
	case 2: this->frame_window->fps = 25.000; break;
	}

	// duration in milliseconds
	this->frame_window->duration = numFrames * this->frame_window->fps * 100.0;

	// pull requested bit depth from GUI
	this->frame_window->bit_depth =
			ui->bitDepthComboBox->currentText().split(" ")[0].toInt();

	switch(ui->filerate_PD->currentIndex())
	{
	case 0: this->frame_window->sampling_rate = 48000; break;
	case 1: this->frame_window->sampling_rate = 96000; break;
	default: this->frame_window->sampling_rate = 0;
	}

	try
	{
		#if 0
		if(this->scan.inFile.IsSynth())
		{
			int ans = QMessageBox::question(this, "Cheat?",
					"Use exact synthetic overlap? (i.e., cheat)",
					QMessageBox::Yes | QMessageBox::No,
					QMessageBox::No);

			if(ans == QMessageBox::Yes)
				this->scan.cheatOverlap = true;
		}
		#endif

		if(flags & EXTRACT_LOG)
		{
			Log() << QDateTime::currentDateTime().toString() << "\n";
			Log() << Version() << "\n";
			Log() << "Source: " <<
					 QString(scan.inFile.GetFileName().c_str()) << "\n";
			Log() << "Output: " << filename << "\n";

			Log() << "Size: " <<
					 this->scan.inFile.Width() << "x" <<
					 this->scan.inFile.Height() << "\n";

			this->LogSettings();
			this->frame_window->PrintGLVersion(Log());
		}

		if(!this->frame_window->isExposed())
		{
			if(flags & EXTRACT_LOG) Log() << "Frame window not exposed.\n";

			if(PreviewHiddenForCrop())
			{
				if(flags & EXTRACT_LOG)
					Log() << "Frame window hidden for Frame crop. "
							"Preparing the picture context.\n";
				if(!this->frame_window->ensureContext())
				{
					if(flags & EXTRACT_LOG)
						Log() << "Frame window context is not ready.\n";
					ret.err = 1;
					return ret;
				}
			}
			else
			{
				this->frame_window->raise();
				this->frame_window->showNormal();
				this->frame_window->setWindowState(Qt::WindowActive);
				//qApp->setActiveWindow(this->frame_window);

				qApp->processEvents();

				while (!this->frame_window->isExposed())
				{
					if(flags & EXTRACT_LOG)
						Log() << "Frame window still not exposed. "
								"Asking for user help.\n";
					int raise = QMessageBox::question(this, "Select image Window",
							"The image window is obscured. "
							"Please move it to the front.",
							QMessageBox::Ok | QMessageBox::Cancel,
							QMessageBox::Ok);

					if(raise == QMessageBox::Cancel)
					{
						if(flags & EXTRACT_LOG)
							Log() << "User cancelled (could not raise window?)\n";
						ret.err = 1;
						return ret;
					}
				}
			}
		}

		if(flags & EXTRACT_LOG) Log() << "Frame window is exposed.\n";

		void (*prevSegvHandler)(int);
		prevSegvHandler = std::signal(SIGSEGV, SegvHandler);

		traceCurrentOperation = "";
		traceSubroutineOperation = "";
		int jmp = setjmp(segvJumpEnv);
		if(jmp!=0)
		{
			QMessageBox::critical(NULL,"Critical Failure",
					QString("Critical Failure around frame %1.\n%2\n%3").
							arg(lastFrameLoad).arg(traceCurrentOperation).
							arg(traceSubroutineOperation));

			std::exit(1);
		}

		if(flags & EXTRACT_LOG) this->frame_window->logger = &Log();
		this->frame_window->currentOperation = &traceSubroutineOperation;

		success = this->WriteAudioToFile(filename.toStdString().c_str(),
				videoFilename.toStdString().c_str(),
				firstFrame, numFrames);
		this->frame_window->logger = NULL;
		this->frame_window->currentOperation = NULL;

		// restore the previous SEGV handler
		if(prevSegvHandler != SIG_ERR)
			std::signal(SIGSEGV, prevSegvHandler);


	}
	catch(std::exception &e)
	{
		QMessageBox w;
		QString msg("Fout bij het exporteren:\n");
		int answer;

		msg += QString(e.what());

		w.setText(msg);
		w.setStandardButtons(QMessageBox::Abort | QMessageBox::Ok);
		w.setDefaultButton(QMessageBox::Ok);
		answer = w.exec();

		if(answer == QMessageBox::Abort) exit(1);
		ret.err = 2;
		return ret;
	}

	ret = ExtractionParamsFromGUI();

	if(success)
		ret.err = 0;
	else if(this->requestCancel)
		ret.err = 1;
	else
	{
		if(lastExtractFailureReason.trimmed().isEmpty())
			lastExtractFailureReason = tr("Het audiobestand kon niet worden geschreven.");
		Log() << lastExtractFailureReason << "\n";
		ret.err = 3;
	}

	return ret;
}

#ifdef USE_MUX_HACK
//----------------------------------------------------------------------------
//---------------------- MUX.C -----------------------------------------------
//----------------------------------------------------------------------------
/*
 * Copyright (c) 2003 Fabrice Bellard
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL
 * THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
 * THE SOFTWARE.
 */

/**
 * @file
 * libavformat API example.
 *
 * Output a media file in any supported libavformat format. The default
 * codecs are used.
 * @example muxing.c
 */

#define STREAM_DURATION   10.0
#define STREAM_PIX_FMT    AV_PIX_FMT_YUV420P /* default pix_fmt */

#define RGB_PIX_FMT       AV_PIX_FMT_RGBA

#define SCALE_FLAGS SWS_BICUBIC

bool MainWindow::EnqueueNextFrame()
{
	if(this->encCurFrame > this->encNumFrames) return false;

	traceCurrentOperation = "Load Texture";

	av_log(NULL, AV_LOG_INFO, "encStartFrame = %ld\n", this->encStartFrame);
	av_log(NULL, AV_LOG_INFO, "encCurFrame = %ld\n", this->encCurFrame);

	long framenum = this->encStartFrame + this->encCurFrame;

	av_log(NULL, AV_LOG_INFO, "framenum = %ld\n", framenum);

	if(framenum > this->scan.inFile.NumFrames()-1)
	{
		// TODO: correct the sound array allocation steps above
		// so that we don't have to load the final frame twice
		av_log(NULL, AV_LOG_INFO, "Load_Frame_Texture(%ld)\n", framenum-1);
		if(!Load_Frame_Texture(framenum - 1)) return false;
	}
	else
	{
		av_log(NULL, AV_LOG_INFO, "Load_Frame_Texture(%ld)\n", framenum);
		if(!Load_Frame_Texture(framenum)) return false;
	}

	// XXX: Warning: this reads to vo.videobuffer instead -- do not change
	// the argument expecting it to work.
	av_log(NULL, AV_LOG_INFO, "this->frame_window->read_frame_texture(this->outputFrameTexture)\n");
	this->frame_window->read_frame_texture(this->outputFrameTexture);

	av_log(NULL, AV_LOG_INFO, "p = new uint8_t[%ld]\n", this->encVideoBufSize);
	uint8_t *p = new uint8_t[this->encVideoBufSize];
	av_log(NULL, AV_LOG_INFO, "memcpy(p, this->frame_window->vo.videobuffer, this->encVideoBufSize)\n");
	memcpy(p, this->frame_window->vo.videobuffer, this->encVideoBufSize);
	av_log(NULL, AV_LOG_INFO, "enqueue p = %p into this->encVideoQueue\n", p);
	this->encVideoQueue.push(p);

	// update audio signal render buffer length
	this->encAudioLen += this->frame_window->samplesperframe_file;
	av_log(NULL, AV_LOG_INFO, "audio render len = %lu\n", (unsigned long)(this->encAudioLen));

	this->encCurFrame++;

	return true;
}

uint8_t *MainWindow::GetVideoFromQueue()
{
	uint8_t *p;

	av_log(NULL, AV_LOG_INFO, "encVideoQueue.empty() = %c\n", encVideoQueue.empty()?'T':'F');
	av_log(NULL, AV_LOG_INFO, "encVideoQueue.size() = %lu\n", encVideoQueue.size());

	if(this->encVideoQueue.empty())
	{
		if(!EnqueueNextFrame()) return NULL;
	}
	p = this->encVideoQueue.front();
	this->encVideoQueue.pop();

	av_log(NULL, AV_LOG_INFO, "return p = %p\n", p);
	return p;
}

AVFrame *MainWindow::GetAudioFromQueue()
{
	const int nbits=16;

	while(this->encS16Frame->pts + this->encS16Frame->nb_samples > this->encAudioLen)
	{
		if(!EnqueueNextFrame()) return NULL;
	}

	int64_t offset = this->encAudioNextPts - this->encAudioPad;
	av_log(NULL, AV_LOG_INFO, "audio render offset = %lld\n", offset);
	av_log(NULL, AV_LOG_INFO, "audio render len = %lld\n", this->encAudioLen);

	if(this->encS16Frame->channels != 2)
		throw AeoException("sound must be stereo");

	int16_t *samples = (int16_t *)(this->encS16Frame->data[0]);
	int s = 0;

	int16_t v;

	if(offset < 0)
	{
		for(int i = 0; i<this->encS16Frame->nb_samples; ++i)
		{
			for(int c = 0; c < this->encS16Frame->channels; ++c)
			{
				samples[s++] = 0;
			}
		}
		av_log(NULL, AV_LOG_INFO, "Silence written nb_samples = %d x%d\n",
				this->encS16Frame->nb_samples, this->encS16Frame->channels);
	}
	else
	{
		// translate the floating point values to S16:
		float **audio = this->frame_window->FileRealBuffer;
		av_log(NULL, AV_LOG_INFO, "audio = FileRealBuffer = [%p,%p]\n",
				audio[0], audio[1]);
		av_log(NULL, AV_LOG_INFO, "Audio copy nb_samples = %d x%d\n",
				this->encS16Frame->nb_samples, this->encS16Frame->channels);
		for(int i = 0; i<this->encS16Frame->nb_samples; ++i)
		{
			for(int c = 0; c < this->encS16Frame->channels; ++c)
			{
				//av_log(NULL, AV_LOG_INFO, "reading audio[%d][%lld]\n", c, offset+i);
				v = int32_t(
						(audio[c][offset+i]*UMAX(nbits))-(UMAX(nbits)/2));
				//av_log(NULL, AV_LOG_INFO, "writing samples[%d]\n", s);
				samples[s++] = v;
			}
		}
		av_log(NULL, AV_LOG_INFO, "Audio copied nb_samples = %d x%d\n",
				this->encS16Frame->nb_samples, this->encS16Frame->channels);
	}

	this->encS16Frame->pts = this->encAudioNextPts;
	this->encAudioNextPts += this->encS16Frame->nb_samples;

	return this->encS16Frame;
}

static void log_packet(const AVFormatContext *fmt_ctx, const AVPacket *pkt)
{
#if 0
	AVRational *time_base = &fmt_ctx->streams[pkt->stream_index]->time_base;

	printf("pts:%s pts_time:%s dts:%s dts_time:%s duration:%s duration_time:%s stream_index:%d\n",
		   av_ts2str(pkt->pts), av_ts2timestr(pkt->pts, time_base),
		   av_ts2str(pkt->dts), av_ts2timestr(pkt->dts, time_base),
		   av_ts2str(pkt->duration), av_ts2timestr(pkt->duration, time_base),
		   pkt->stream_index);
#endif
}

static int write_frame(AVFormatContext *fmt_ctx, const AVRational *time_base, AVStream *st, AVPacket *pkt)
{
	/* rescale output packet timestamp values from codec to stream timebase */
	av_packet_rescale_ts(pkt, *time_base, st->time_base);
	pkt->stream_index = st->index;

	/* Write the compressed frame to the media file. */
	log_packet(fmt_ctx, pkt);
	return av_interleaved_write_frame(fmt_ctx, pkt);
}

/* Add an output stream. */
static void add_stream(OutputStream *ost, AVFormatContext *oc,
					   AVCodec **codec,
					   enum AVCodecID codec_id)
{
	AVCodecContext *c;
	int i;

	/* find the encoder */
	*codec = avcodec_find_encoder(codec_id);
	if (!(*codec)) {
		fprintf(stderr, "Could not find encoder for '%s'\n",
				avcodec_get_name(codec_id));
		exit(1);
	}

	// allocid: MainWindowStream01
	ost->st = avformat_new_stream(oc, *codec);
	if (!ost->st) {
		fprintf(stderr, "Could not allocate stream\n");
		exit(1);
	}
	av_log(NULL, AV_LOG_INFO,
			"ALLOC new: MainWindowStream01 ost->st->codec = %p\n",
			ost->st->codec);
	ost->st->id = oc->nb_streams-1;
	c = ost->st->codec;

	switch ((*codec)->type) {
	case AVMEDIA_TYPE_AUDIO:
		c->sample_fmt  = (*codec)->sample_fmts ?
			(*codec)->sample_fmts[0] : AV_SAMPLE_FMT_FLTP;
		c->bit_rate    = 64000;

		if(ost->requestedSamplingRate > 0)
			c->sample_rate = ost->requestedSamplingRate;
		else
			c->sample_rate = 44100;

		/* Ugh. Why would you override your setting as soon as you set it?
		 *
		if ((*codec)->supported_samplerates) {
			c->sample_rate = (*codec)->supported_samplerates[0];
			for (i = 0; (*codec)->supported_samplerates[i]; i++) {
				if ((*codec)->supported_samplerates[i] == 44100)
					c->sample_rate = 44100;
			}
		}
		*/

		if ((*codec)->channel_layouts) {
			c->channel_layout = (*codec)->channel_layouts[0];
			for (i = 0; (*codec)->channel_layouts[i]; i++) {
				if ((*codec)->channel_layouts[i] == AV_CH_LAYOUT_STEREO)
					c->channel_layout = AV_CH_LAYOUT_STEREO;
			}
		}
		else
			c->channel_layout = AV_CH_LAYOUT_STEREO;

		c->channels = av_get_channel_layout_nb_channels(c->channel_layout);

		ost->st->time_base.num = 1;
		ost->st->time_base.den = c->sample_rate;
		break;

	case AVMEDIA_TYPE_VIDEO:
		c->codec_id = codec_id;

		c->bit_rate = 400000;
		/* Resolution must be a multiple of two. */
		if(ost->requestedWidth > 0)
		{
			c->width = ost->requestedWidth;
			c->height = ost->requestedHeight;
		}
		else
		{
			c->width    = 352;
			c->height   = 288;
		}

		c->bit_rate = c->width * c->height * 4;

		/* timebase: This is the fundamental unit of time (in seconds) in terms
		 * of which frame timestamps are represented. For fixed-fps content,
		 * timebase should be 1/framerate and timestamp increments should be
		 * identical to 1. */
		ost->st->time_base.num = 1;
		ost->st->time_base.den = ost->requestedTimeBase;

		c->time_base       = ost->st->time_base;

		c->gop_size      = 12; /* emit one intra frame every twelve frames at most */
		c->pix_fmt       = STREAM_PIX_FMT;
		if (c->codec_id == AV_CODEC_ID_MPEG2VIDEO) {
			/* just for testing, we also add B frames */
			c->max_b_frames = 2;
		}
		if (c->codec_id == AV_CODEC_ID_MPEG1VIDEO) {
			/* Needed to avoid using macroblocks in which some coeffs overflow.
			 * This does not happen with normal video, it just happens here as
			 * the motion of the chroma plane does not match the luma plane. */
			c->mb_decision = 2;
		}
	break;

	default:
		break;
	}

#ifndef AV_CODEC_FLAG_GLOBAL_HEADER
#define AV_CODEC_FLAG_GLOBAL_HEADER CODEC_FLAG_GLOBAL_HEADER
#endif

	/* Some formats want stream headers to be separate. */
	if (oc->oformat->flags & AVFMT_GLOBALHEADER)
		c->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;
}

/**************************************************************/
/* audio output */

static AVFrame *alloc_audio_frame(enum AVSampleFormat sample_fmt,
								  uint64_t channel_layout,
								  int sample_rate, int nb_samples)
{
	AVFrame *frame = av_frame_alloc();
	int ret;

	if (!frame) {
		fprintf(stderr, "Error allocating an audio frame\n");
		exit(1);
	}

	frame->format = sample_fmt;
	frame->channel_layout = channel_layout;
	frame->sample_rate = sample_rate;
	frame->nb_samples = nb_samples;

	if (nb_samples) {
		ret = av_frame_get_buffer(frame, 0);
		if (ret < 0) {
			fprintf(stderr, "Error allocating an audio buffer\n");
			exit(1);
		}
	}

	return frame;
}

static void open_audio(AVFormatContext *oc, AVCodec *codec, OutputStream *ost, AVDictionary *opt_arg)
{
	AVCodecContext *c;
	int nb_samples;
	int ret;
	AVDictionary *opt = NULL;

	c = ost->st->codec;

	/* open it */
	av_dict_copy(&opt, opt_arg, 0);
	ret = avcodec_open2(c, codec, &opt);
	av_dict_free(&opt);
	if (ret < 0) {
		fprintf(stderr, "Could not open audio codec: %s\n", aeo_av_err2str(ret));
		exit(1);
	}

	/* init signal generator */
	ost->t     = 0;
	ost->tincr = 2 * M_PI * 110.0 / c->sample_rate;
	/* increment frequency by 110 Hz per second */
	ost->tincr2 = 2 * M_PI * 110.0 / c->sample_rate / c->sample_rate;

#ifndef AV_CODEC_CAP_VARIABLE_FRAME_SIZE
#define AV_CODEC_CAP_VARIABLE_FRAME_SIZE CODEC_CAP_VARIABLE_FRAME_SIZE
#endif

	if(c->codec->capabilities & AV_CODEC_CAP_VARIABLE_FRAME_SIZE)
		nb_samples = 10000;
	else
		nb_samples = c->frame_size;

	// allocid: MainWindowFrame01
	ost->frame     = alloc_audio_frame(c->sample_fmt, c->channel_layout,
									   c->sample_rate, nb_samples);
	av_log(NULL, AV_LOG_INFO, "ALLOC new: MainWindowFrame01 ost->frame = %p\n",
			ost->frame);
	// allocid: MainWindowFrame02
	ost->tmp_frame = alloc_audio_frame(AV_SAMPLE_FMT_S16, c->channel_layout,
									   c->sample_rate, nb_samples);
	av_log(NULL, AV_LOG_INFO,
			"ALLOC new: MainWindowFrame02 ost->tmp_frame = %p\n",
			ost->frame);

	/* create resampler context */
	// allocid: MainWindowSWR01
	ost->swr_ctx = swr_alloc();
	if (!ost->swr_ctx) {
		fprintf(stderr, "Could not allocate resampler context\n");
		exit(1);
	}
	av_log(NULL, AV_LOG_INFO, "ALLOC new: MainWindowSWR01 ost->swr_ctx = %p\n",
			ost->swr_ctx);

	/* set options */
	av_opt_set_int       (ost->swr_ctx, "in_channel_count",   c->channels,       0);
	av_opt_set_int       (ost->swr_ctx, "in_sample_rate",     c->sample_rate,    0);
	av_opt_set_sample_fmt(ost->swr_ctx, "in_sample_fmt",      AV_SAMPLE_FMT_S16, 0);
	av_opt_set_int       (ost->swr_ctx, "out_channel_count",  c->channels,       0);
	av_opt_set_int       (ost->swr_ctx, "out_sample_rate",    c->sample_rate,    0);
	av_opt_set_sample_fmt(ost->swr_ctx, "out_sample_fmt",     c->sample_fmt,     0);

	/* initialize the resampling context */
	if ((ret = swr_init(ost->swr_ctx)) < 0) {
		fprintf(stderr, "Failed to initialize the resampling context\n");
		exit(1);
	}
}

/* Prepare a 16 bit dummy audio frame of 'frame_size' samples and
 * 'nb_channels' channels. */
AVFrame *MainWindow::get_audio_frame(OutputStream *ost)
{
	AVFrame *frame = ost->tmp_frame;
	int j, i, v;
	int16_t *q = (int16_t*)frame->data[0];
	AVRational avr_one;
	avr_one.num = avr_one.den = 1;

	/* check if we want to generate more frames */
	if (av_compare_ts(ost->next_pts, ost->st->codec->time_base,
					  STREAM_DURATION, avr_one) >= 0)
		return NULL;

	av_log(NULL, AV_LOG_INFO, "Audio generate nb_samples = %d x%d\n",
			frame->nb_samples, ost->st->codec->channels);
	for (j = 0; j <frame->nb_samples; j++) {
		v = (int)(sin(ost->t) * 10000);
		for (i = 0; i < ost->st->codec->channels; i++)
			*q++ = v;
		ost->t     += ost->tincr;
		ost->tincr += ost->tincr2;
	}

	frame->pts = ost->next_pts;
	ost->next_pts  += frame->nb_samples;

	return frame;
}

/*
 * encode one audio frame and send it to the muxer
 * return 1 when encoding is finished, 0 otherwise
 */
int MainWindow::write_audio_frame(AVFormatContext *oc, OutputStream *ost)
{
	AVCodecContext *c;
	AVPacket pkt; // data and size must be 0;
	pkt.data = NULL;
	pkt.size = 0;
	AVFrame *frame;
	int ret;
	int got_packet = 0;
	int dst_nb_samples;

	av_init_packet(&pkt);
	c = ost->st->codec;

#if 0
	frame = get_audio_frame(ost);
#else
	av_log(NULL, AV_LOG_INFO, "frame = this->GetAudioFromQueue()\n");
	frame = this->GetAudioFromQueue();
	av_log(NULL, AV_LOG_INFO, "frame = %p\n", frame);
#endif

	if (frame) {
		/* convert samples from native format to destination codec format, using the resampler */
		/* compute destination number of samples */
		av_log(NULL, AV_LOG_INFO, "dst_nb_samples = av_rescale_rnd(...)\n");
		dst_nb_samples = av_rescale_rnd(
				swr_get_delay(ost->swr_ctx, c->sample_rate) + frame->nb_samples,
				c->sample_rate, c->sample_rate, AV_ROUND_UP);
		av_assert0(dst_nb_samples == frame->nb_samples);

		/* when we pass a frame to the encoder, it may keep a reference to it
		 * internally;
		 * make sure we do not overwrite it here
		 */
		av_log(NULL, AV_LOG_INFO, "av_frame_make_writable(ost->frame)\n");
		ret = av_frame_make_writable(ost->frame);
		if (ret < 0)
			exit(1);

		/* convert to destination format */
		ret = swr_convert(ost->swr_ctx,
				ost->frame->data, dst_nb_samples,
				(const uint8_t **)frame->data, frame->nb_samples);
		if (ret < 0) {
			fprintf(stderr, "Error while converting\n");
			exit(1);
		}
		frame = ost->frame;

		AVRational r;
		r.num = 1;
		r.den = c->sample_rate;

		frame->pts = av_rescale_q(ost->samples_count, r, c->time_base);
		ost->samples_count += dst_nb_samples;

		ret = avcodec_encode_audio2(c, &pkt, frame, &got_packet);
		if (ret < 0) {
			fprintf(stderr, "Error encoding audio frame: %s\n", aeo_av_err2str(ret));
			exit(1);
		}

		if (got_packet) {
			ret = write_frame(oc, &c->time_base, ost->st, &pkt);
			if (ret < 0) {
				fprintf(stderr, "Error while writing audio frame: %s\n",
						aeo_av_err2str(ret));
				exit(1);
			}
		}
	}

	return (frame || got_packet) ? 0 : 1;
}

/**************************************************************/
/* video output */

static AVFrame *alloc_picture(enum AVPixelFormat pix_fmt, int width, int height)
{
	AVFrame *picture;
	int ret;

	picture = av_frame_alloc();
	if (!picture)
		return NULL;

	picture->format = pix_fmt;
	picture->width  = width;
	picture->height = height;

	/* allocate the buffers for the frame data */
	ret = av_frame_get_buffer(picture, 32);
	if (ret < 0) {
		fprintf(stderr, "Could not allocate frame data.\n");
		exit(1);
	}

	return picture;
}

static void open_video(AVFormatContext *oc, AVCodec *codec, OutputStream *ost, AVDictionary *opt_arg)
{
	int ret;
	AVCodecContext *c = ost->st->codec;
	AVDictionary *opt = NULL;

	av_log(NULL, AV_LOG_INFO, "av_dict_copy(&opt, opt_arg, 0)\n");
	av_dict_copy(&opt, opt_arg, 0);

	/* open the codec */
	av_log(NULL, AV_LOG_INFO, "ret = avcodec_open2(c, codec, &opt)\n");
	ret = avcodec_open2(c, codec, &opt);
	av_dict_free(&opt);
	if (ret < 0) {
		fprintf(stderr, "Could not open video codec: %s\n", aeo_av_err2str(ret));
		exit(1);
	}

	/* allocate and init a re-usable frame */
	av_log(NULL, AV_LOG_INFO, "ost->frame = alloc_picture(c->pix_fmt, %d, %d)\n",c->width, c->height);
	// allocid: MainWindowFrame03
	ost->frame = alloc_picture(c->pix_fmt, c->width, c->height);
	if (!ost->frame) {
		fprintf(stderr, "Could not allocate video frame\n");
		exit(1);
	}
	av_log(NULL, AV_LOG_INFO, "ALLOC new: MainWindowFrame03 ost->frame = %p\n",
			ost->frame);

	/* If the output format is not RGBA, then a temporary RGBA
	 * picture is needed too. It is then converted to the required
	 * output format. */
	ost->tmp_frame = NULL;
	if(1 || c->pix_fmt != AV_PIX_FMT_RGBA)
	{
		av_log(NULL, AV_LOG_INFO, "ost->tmp_frame = alloc_picture(AV_PIX_FMT_YUV420P, %d, %d)\n",c->width, c->height);
		// allocid: MainWindowFrame04
		ost->tmp_frame = alloc_picture(AV_PIX_FMT_YUV420P, c->width, c->height);
		if (!ost->tmp_frame) {
			fprintf(stderr, "Could not allocate temporary picture\n");
			exit(1);
		}
		av_log(NULL, AV_LOG_INFO,
				"ALLOC new: MainWindowFrame04 ost->tmp_frame = %p\n",
				ost->tmp_frame);
	}
}

/* Prepare a dummy image. */
static void fill_yuv_image(AVFrame *pict, int frame_index,
						   int width, int height)
{
	int x, y, i, ret;

	/* when we pass a frame to the encoder, it may keep a reference to it
	 * internally;
	 * make sure we do not overwrite it here
	 */
	ret = av_frame_make_writable(pict);
	if (ret < 0)
		exit(1);

	i = frame_index;

	/* Y */
	for (y = 0; y < height; y++)
		for (x = 0; x < width; x++)
			pict->data[0][y * pict->linesize[0] + x] = x + y + i * 3;

	/* Cb and Cr */
	for (y = 0; y < height / 2; y++) {
		for (x = 0; x < width / 2; x++) {
			pict->data[1][y * pict->linesize[1] + x] = 128 + y + i * 2;
			pict->data[2][y * pict->linesize[2] + x] = 64 + x + i * 5;
		}
	}
}

/* Prepare a dummy image. */
static void fill_rgba_image(AVFrame *pict, int frame_index,
						   int width, int height)
{
	int x, y, i, ret;

	/* when we pass a frame to the encoder, it may keep a reference to it
	 * internally;
	 * make sure we do not overwrite it here
	 */
	av_log(NULL, AV_LOG_INFO, "av_frame_make_writable(pict)\n");
	ret = av_frame_make_writable(pict);
	if (ret < 0)
		exit(1);

	i = frame_index;

	av_log(NULL, AV_LOG_INFO, "pict->channels: %d\n", pict->channels);
	av_log(NULL, AV_LOG_INFO, "pict->data[0]: %p\n", pict->data[0]);
	av_log(NULL, AV_LOG_INFO, "pict->data[1]: %p\n", pict->data[1]);
	av_log(NULL, AV_LOG_INFO, "pict->data[2]: %p\n", pict->data[2]);
	av_log(NULL, AV_LOG_INFO, "pict->data[3]: %p\n", pict->data[3]);

	av_log(NULL, AV_LOG_INFO, "fill RGBA\n");
	uint8_t *p;
	for (y = 0; y < height; y++)
	{
		for (x = 0; x < width; x++)
		{
			p = pict->data[0] + (y * pict->linesize[0] + x*4);
			p[0] = x + y + i * 3;
			p[1] = 255;
			p[2] = 0;
			p[3] = 255;
		}
	}
}


AVFrame *MainWindow::get_video_frame(OutputStream *ost)
{
	AVCodecContext *c = ost->st->codec;

#if 0
	/* check if we want to generate more frames */
	if (av_compare_ts(ost->next_pts, ost->st->codec->time_base,
					  STREAM_DURATION, (AVRational){ 1, 1 }) >= 0)
		return NULL;

	if (1 || c->pix_fmt != AV_PIX_FMT_YUV420P) {
		/* as we only generate a YUV420P picture, we must convert it
		 * to the codec pixel format if needed */
		if (!ost->sws_ctx) {
			ost->sws_ctx = sws_getContext(c->width, c->height,
										  AV_PIX_FMT_YUV420P,
										  c->width, c->height,
										  c->pix_fmt,
										  SCALE_FLAGS, NULL, NULL, NULL);
			if (!ost->sws_ctx) {
				fprintf(stderr,
						"Could not initialize the conversion context\n");
				exit(1);
			}
		}
		fill_yuv_image(ost->tmp_frame, ost->next_pts, c->width, c->height);
		sws_scale(ost->sws_ctx,
				  (const uint8_t * const *)ost->tmp_frame->data, ost->tmp_frame->linesize,
				  0, c->height, ost->frame->data, ost->frame->linesize);
	} else {
		fill_yuv_image(ost->frame, ost->next_pts, c->width, c->height);
	}
	//#elif 0
	/* check if we want to generate more frames */
	if (av_compare_ts(ost->next_pts, ost->st->codec->time_base,
					  STREAM_DURATION, (AVRational){ 1, 1 }) >= 0)
		return NULL;

	if (1 || c->pix_fmt != AV_PIX_FMT_RGBA) {
		/* as we only generate a RGBA picture, we must convert it
		 * to the codec pixel format if needed */
		if (!ost->sws_ctx) {
			av_log(NULL, AV_LOG_INFO, "sws_getContext(...)\n");
			ost->sws_ctx = sws_getContext(c->width, c->height,
										  RGB_PIX_FMT,
										  c->width, c->height,
										  c->pix_fmt,
										  SCALE_FLAGS, NULL, NULL, NULL);
			if (!ost->sws_ctx) {
				fprintf(stderr,
						"Could not initialize the conversion context\n");
				exit(1);
			}
		}
		av_log(NULL, AV_LOG_INFO, "fill_rgba_image(encRGBFrame, ost->next_pts, c->width, c->height);\n");
		fill_rgba_image(encRGBFrame, ost->next_pts, c->width, c->height);
		av_log(NULL, AV_LOG_INFO, "sws_scale(...)\n");
		sws_scale(ost->sws_ctx,
				  (const uint8_t * const *)encRGBFrame->data, encRGBFrame->linesize,
				  0, c->height, ost->frame->data, ost->frame->linesize);
	} else {
		fill_rgba_image(ost->frame, ost->next_pts, c->width, c->height);
	}
	#else
	/* check if we have more frames */
	uint8_t *buf;

	// discard the first few frames of video in order to sync to audio
	while(this->encVideoSkip >0)
	{
		av_log(NULL, AV_LOG_INFO, "videoSkip: buf = GetVideoFromQueue()\n");
		buf = GetVideoFromQueue();
		if(buf==NULL) return NULL;
		delete [] buf;
		this->encVideoSkip--;
	}

	av_log(NULL, AV_LOG_INFO, "buf = GetVideoFromQueue()\n");
	buf = GetVideoFromQueue();
	if(buf==NULL) return NULL;

	if(!ost->sws_ctx)
	{
		av_log(NULL, AV_LOG_INFO, "sws_getContext(...)\n");
		// allocid: MainWindowSWS01
		ost->sws_ctx = sws_getContext(c->width, c->height,
				RGB_PIX_FMT,
				c->width, c->height,
				c->pix_fmt,
				SCALE_FLAGS, NULL, NULL, NULL);
		if(!ost->sws_ctx)
			throw AeoException("Could not initialize sws_ctx");
		av_log(NULL, AV_LOG_INFO,
				"ALLOC new: MainWindowSWS01 ost->sws_ctx = %p\n",
				ost->sws_ctx);
	}

	uint8_t **bufHandle = &buf;

	av_frame_make_writable(ost->frame);
	av_log(NULL, AV_LOG_INFO, "sws_scale(...)\n");
	sws_scale(ost->sws_ctx,
			  (const uint8_t * const *)bufHandle, encRGBFrame->linesize,
			  0, c->height, ost->frame->data, ost->frame->linesize);

	delete [] buf;

	#endif

	ost->frame->pts = ost->next_pts++;

	return ost->frame;
}

/*
 * encode one video frame and send it to the muxer
 * return 1 when encoding is finished, 0 otherwise
 */
int MainWindow::write_video_frame(AVFormatContext *oc, OutputStream *ost)
{
	int ret;
	AVCodecContext *c;
	AVFrame *frame;
	int got_packet = 0;
	AVPacket pkt;
	pkt.data = NULL;
	pkt.size = 0;

	c = ost->st->codec;

	av_log(NULL, AV_LOG_INFO, "frame = get_video_frame(ost)\n");
	frame = get_video_frame(ost);

	av_log(NULL, AV_LOG_INFO, "av_init_packet(&pkt)\n");
	av_init_packet(&pkt);

	/* encode the image */
	av_log(NULL, AV_LOG_INFO, "ret = avcodec_encode_video2(c, &pkt, frame, &got_packet)\n");
	ret = avcodec_encode_video2(c, &pkt, frame, &got_packet);
	if (ret < 0) {
		fprintf(stderr, "Error encoding video frame: %s\n", aeo_av_err2str(ret));
		exit(1);
	}

	if (got_packet) {
		av_log(NULL, AV_LOG_INFO, "ret = write_frame(oc, &c->time_base, ost->st, &pkt)\n");
		ret = write_frame(oc, &c->time_base, ost->st, &pkt);
	} else {
		ret = 0;
	}

	if (ret < 0) {
		fprintf(stderr, "Error while writing video frame: %s\n", aeo_av_err2str(ret));
		exit(1);
	}

	return (frame || got_packet) ? 0 : 1;
}

static void close_stream(AVFormatContext *oc, OutputStream *ost)
{
	// allocid: MainWindowStream01
	av_log(NULL, AV_LOG_INFO,
			"ALLOC del: MainWindowStream01 ost->st->codec = %p\n",
			ost->st->codec);
	avcodec_close(ost->st->codec);

	// allocid: MainWindowFrame01
	// allocid: MainWindowFrame03
	av_log(NULL, AV_LOG_INFO, "ALLOC del: MainWindowFrame ost->frame = %p\n",
			ost->frame);
	av_frame_free(&ost->frame);

	// allocid: MainWindowFrame02
	// allocid: MainWindowFrame04
	av_log(NULL, AV_LOG_INFO,
			"ALLOC del: MainWindowFrame ost->tmp_frame = %p\n",
			ost->tmp_frame);
	av_frame_free(&ost->tmp_frame);

	// allocid: MainWindowSWS01
	if(ost->sws_ctx)
	{
		av_log(NULL, AV_LOG_INFO, "ALLOC del: MainWindowSWS01 ost->sws_ctx = %p\n",
				ost->sws_ctx);
		sws_freeContext(ost->sws_ctx);
		ost->sws_ctx = NULL;
	}

	// allocid: MainWindowSWR01
	if(ost->swr_ctx)
	{
		av_log(NULL, AV_LOG_INFO, "ALLOC del: MainWindowSWR01 ost->swr_ctx = %p\n",
				ost->swr_ctx);
		swr_free(&ost->swr_ctx);
	}
}

/**************************************************************/
/* media file output */

int MainWindow::MuxMain(const char *fn_arg, long startFrame, long numFrames,
		long vidFrameOffset, QProgressDialog &progress)
{
	int argc = 2;
	const char *argv[] = { "mux_main", fn_arg };
	OutputStream video_st, audio_st;
	memset(&video_st, 0, sizeof(OutputStream));
	memset(&audio_st, 0, sizeof(OutputStream));
	const char *filename = NULL;
	AVOutputFormat *fmt = NULL;
	AVFormatContext *oc = NULL;
	AVCodec *audio_codec = NULL;
	AVCodec *video_codec = NULL;
	int ret;
	int have_video = 0, have_audio = 0;
	int encode_video = 0, encode_audio = 0;
	AVDictionary *opt = NULL;

	// can only do MuxMain once without risking a crash, so mark it now.
	this->isVideoMuxingRisky = true;

	av_log(NULL, AV_LOG_INFO, "MuxMain(\"%s\", %ld, %ld, %ld, progress)\n",
			fn_arg, startFrame, numFrames, vidFrameOffset);


	if (argc < 2) {
		throw AeoException("Invalid call to MuxMain");
	}

	// Call only once (I think libav can handle additional calls all right,
	// but just in case it doesn't...)
	static bool needRegisterAll = true;
	if(needRegisterAll)
	{
		/* Initialize libavcodec, and register all codecs and formats. */
		av_log(NULL, AV_LOG_INFO, "av_register_all()\n");

		av_register_all();
		needRegisterAll = false;
	}

	filename = argv[1];
	/*
	if (argc > 3 && !strcmp(argv[2], "-flags")) {
		av_dict_set(&opt, argv[2]+1, argv[3], 0);
	}
	*/

	/* allocate the output media context */
	av_log(NULL, AV_LOG_INFO, "avformat_alloc_output_context2(&oc, NULL, NULL, filename)\n");
	// allocid: MainWindowOutput01
	avformat_alloc_output_context2(&oc, NULL, NULL, filename);
	if (!oc) {
		printf("Could not deduce output format from file extension: using MPEG.\n");
		avformat_alloc_output_context2(&oc, NULL, "mpeg", filename);
	}
	av_log(NULL, AV_LOG_INFO, "ALLOC new: MainWindowOutput01 oc = %p\n", oc);
	if (!oc)
		return 1;

	fmt = oc->oformat;

	/* Add the audio and video streams using the default format codecs
	 * and initialize the codecs. */
	if (fmt->video_codec != AV_CODEC_ID_NONE) {
		int fps_timbase =24;
		if (ui->filmrate_PD->currentIndex()>1) fps_timbase=25;

		video_st.requestedTimeBase = fps_timbase;

		//video_st.requestedWidth = this->scan.inFile.Width();
		//video_st.requestedHeight = this->scan.inFile.Height();
		video_st.requestedWidth = 640;
		video_st.requestedHeight = 480;

		av_log(NULL, AV_LOG_INFO, "add_stream(&video_st, oc, &video_codec, fmt->video_codec)\n");
		add_stream(&video_st, oc, &video_codec, fmt->video_codec);
		have_video = 1;
		encode_video = 1;
	}
	if (fmt->audio_codec != AV_CODEC_ID_NONE) {
		int samplerate = (this->ui->filerate_PD->currentIndex()+1)*48000;

		int frameratesamples ;
		int fps_timbase =24;

		if (ui->filmrate_PD->currentIndex()==0)
			frameratesamples = (int) (samplerate/23.976);
		else if (ui->filmrate_PD->currentIndex()==1)
			frameratesamples = (int) (samplerate/24.0);
		else
		{
			frameratesamples =  (int) (samplerate/25.0);
			fps_timbase=25;
		}

		av_log(NULL, AV_LOG_INFO, "Requested sample rate: %d\n", samplerate);
		audio_st.requestedSamplingRate = samplerate;
		audio_st.requestedSamplesPerFrame = frameratesamples;
		audio_st.requestedTimeBase = fps_timbase;

		av_log(NULL, AV_LOG_INFO, "add_stream(&audio_st, oc, &audio_codec, fmt->audio_codec)\n");
		add_stream(&audio_st, oc, &audio_codec, fmt->audio_codec);
		have_audio = 1;
		encode_audio = 1;
	}

	/* Now that all the parameters are set, we can open the audio and
	 * video codecs and allocate the necessary encode buffers. */
	if (have_video)
		open_video(oc, video_codec, &video_st, opt);

	/*
	av_log(NULL, AV_LOG_INFO, "this->encRGBFrame = alloc_picture(AV_PIX_FMT_RGBA,%d,%d)\n",
			this->scan.inFile.Width(), this->scan.inFile.Height());
	this->encRGBFrame = alloc_picture(RGB_PIX_FMT,
			this->scan.inFile.Width(), this->scan.inFile.Height());
	*/
	this->encRGBFrame = av_frame_alloc();
	if (!this->encRGBFrame) {
		av_log(NULL, AV_LOG_INFO, "Could not allocate RGBFrame picture\n");
		throw AeoException("Could not allocate RGBFrame picture");
	}
	this->encRGBFrame->format = RGB_PIX_FMT;
	this->encRGBFrame->width = 640;
	this->encRGBFrame->height = 480;
	if(av_frame_get_buffer(this->encRGBFrame, 32) < 0)
		throw AeoException("Could not allocate encRGBFrame buffer");

	if (have_audio)
		open_audio(oc, audio_codec, &audio_st, opt);

	av_dump_format(oc, 0, filename, 1);

	av_log(NULL, AV_LOG_INFO, "encS16Frame = audio_st.tmp_frame = %p\n", audio_st.tmp_frame);
	this->encS16Frame = audio_st.tmp_frame;

	/* open the output file, if needed */
	if (!(fmt->flags & AVFMT_NOFILE)) {
		ret = avio_open(&oc->pb, filename, AVIO_FLAG_WRITE);
		if (ret < 0) {
			fprintf(stderr, "Could not open '%s': %s\n", filename,
					aeo_av_err2str(ret));
			return 1;
		}
	}

	/* Write the stream header, if any. */
	ret = avformat_write_header(oc, &opt);
	if (ret < 0) {
		fprintf(stderr, "Error occurred when opening output file: %s\n",
				aeo_av_err2str(ret));
		return 1;
	}

	this->encCurFrame = 2;
	this->encStartFrame = startFrame;
	this->encNumFrames = numFrames;

	if(vidFrameOffset > 0)
	{
		this->encVideoSkip = vidFrameOffset;
		this->encAudioSkip = 0;
		this->encVideoPad = 0;
		this->encAudioPad = 0;
	}
	else
	{
		this->encVideoSkip = 0;
		this->encAudioSkip = -vidFrameOffset * this->frame_window->samplesperframe_file;
		av_log(NULL, AV_LOG_INFO, "encAudioSkip = %ld\n", this->encAudioSkip);
		this->encVideoPad = 0;
		this->encAudioPad = 0;
	}

	// this had been set to vid.VideoFrameIn->data[0] in the working code
	// via calls to VideoEncoder::ExampleVideoFrame, which set
	// outputFrameTexture->buf to videoFrameIn->data[0], and
	// Frame_Window::PrepareVideoOutput, which set
	// vo.videobuffer to outputFrameTexture->buf

	this->frame_window->vo.videobuffer = this->encRGBFrame->data[0];

	this->encVideoBufSize = 640 * 480 * 4;

	// queue up some black frames to sync the video:
	uint8_t *blackFrame;
	for(int i=0; i<this->encVideoPad; ++i)
	{
		const uint8_t black[4] = { 0, 0, 0, 0xFF };
		blackFrame = new uint8_t[this->encVideoBufSize];
		for(long p = 0; p<this->encVideoBufSize; p+=4)
			memcpy(blackFrame+p, black, 4);
		this->encVideoQueue.push(blackFrame);
	}

	while (encode_video || encode_audio) {
		/* select the stream to encode */
		if (encode_video &&
			(!encode_audio || av_compare_ts(video_st.next_pts, video_st.st->codec->time_base,
											audio_st.next_pts, audio_st.st->codec->time_base) <= 0)) {
			av_log(NULL, AV_LOG_INFO, "encode_video = !write_video_frame(oc, &video_st)\n");
			encode_video = !write_video_frame(oc, &video_st);
		} else {
			av_log(NULL, AV_LOG_INFO, "encode_audio = !write_audio_frame(oc, &audio_st)\n");
			encode_audio = !write_audio_frame(oc, &audio_st);
		}
		progress.setValue(this->encCurFrame);
		if(progress.wasCanceled())
		{
			if(!ConfirmExtractionCancel(
						progress, progress.value(), progress.labelText()))
			{
				continue;
			}
			this->requestCancel = true;
			throw 2;
		}
	}

	/* Write the trailer, if any. The trailer must be written before you
	 * close the CodecContexts open when you wrote the header; otherwise
	 * av_write_trailer() may try to use memory that was freed on
	 * av_codec_close(). */
	av_write_trailer(oc);

	/* Close each codec. */
	if(have_video)
		close_stream(oc, &video_st);

	this->frame_window->vo.videobuffer = NULL;
	av_frame_free(&this->encRGBFrame);

	if(have_audio)
		close_stream(oc, &audio_st);

	if (!(fmt->flags & AVFMT_NOFILE))
		/* Close the output file. */
		avio_closep(&oc->pb);

	/* free the streams */
	// allocid: MainWindowOutput01
	av_log(NULL, AV_LOG_INFO, "ALLOC del: MainWindowOutput01 oc = %p\n", oc);
	avformat_free_context(oc);
	oc = NULL;

	return 0;
}

#undef STREAM_DURATION
#undef STREAM_PIX_FMT
#undef SCALE_FLAGS

//----------------------------------------------------------------------------
//---------------------- END MUX.C -------------------------------------------
//----------------------------------------------------------------------------
#endif

extern "C" void SegvHandler(int param)
{
	longjmp(segvJumpEnv, 1);
}

bool MainWindow::WriteAudioToFile(const char *fn, const char *videoFn,
		long firstFrame, long numFrames)
{
	bool ret;
	long outputNumFrames = numFrames;
	bool stoppedEarlyByUser = false;

	// changing this requires many changes to underlying structures
	const int numChannels = 2;

	ret = true;

	if(videoFn && videoFn[0] == '\0') videoFn = NULL;

	av_log(NULL, AV_LOG_INFO, "WriteAudio: %s\n", fn);
	if(videoFn)
		av_log(NULL, AV_LOG_INFO, "WriteVideo: %s\n", videoFn);
	else
		av_log(NULL, AV_LOG_INFO, "WriteVideo: -no-\n");

	const bool exportingVideo = (videoFn != NULL);
	QProgressDialog progress(
			exportingVideo ? "Extracting Audio/Video..." : "Extracting Audio...",
			"Cancel",0,numFrames);
	progress.setWindowModality(Qt::NonModal);
	progress.setWindowTitle(
			exportingVideo ? "Extracting Audio/Video..." : "Extracting Audio...");
	progress.setMinimumDuration(0);
	EnlargeProgress(progress);

	this->requestCancel = false;
	AeoEtaReset etaReset(this);
	struct AutoOptimizeExtractionGuard
	{
		bool &flag;
		bool previous;
		AutoOptimizeExtractionGuard(bool &ref)
			: flag(ref), previous(ref)
		{
			flag = true;
		}
		~AutoOptimizeExtractionGuard()
		{
			flag = previous;
		}
	} autoOptimizeGuard(suppressFrameAutoOptimizeDuringExtraction);
	QElapsedTimer progressTimer;
	progressTimer.start();
	long progressFramesShown = 0;
	QString progressStatusText = "Audio Rendering...";

	auto updateProgressUi = [&](long completedFrames, const QString &phaseText)
	{
		long shownFrames = std::max<long>(0, std::min<long>(completedFrames, numFrames));
		progressFramesShown = shownFrames;
		progress.setValue(static_cast<int>(shownFrames));

		QString status = QString("%1 (%2/%3 frames)")
				.arg(phaseText)
				.arg(shownFrames)
				.arg(numFrames);
		double elapsedSec = progressTimer.elapsed() / 1000.0;
		status += QString("\nVerstreken: %1")
				.arg(FormatEtaSeconds(elapsedSec));

		if(shownFrames > 0)
		{
			double fps = shownFrames / std::max(0.001, elapsedSec);
			double remainingSec = (numFrames - shownFrames) / std::max(0.001, fps);
			double expectedTotalSec = elapsedSec + remainingSec;
			status += QString(" | Verwacht totaal: %1 | Resterend: %2")
					.arg(FormatEtaSeconds(expectedTotalSec))
					.arg(FormatEtaSeconds(remainingSec));
		}
		else
		{
			status += " | Verwacht totaal: --:-- | Resterend: --:--";
		}

		progressStatusText = status;
		progress.setLabelText(status);
		const bool known = shownFrames > 0;
		const double fps = shownFrames / std::max(0.001, elapsedSec);
		const double remainingSec = known
				? (numFrames - shownFrames) / std::max(0.001, fps)
				: 0.0;
		setAeoEta(AeoRemainingText(known, remainingSec));
	};

	updateProgressUi(0, "Audio Rendering...");
	qApp->processEvents();

	frame_window->overrideOverlap = 0;

	int samplerate = (ui->filerate_PD->currentIndex()+1)*48000;

	int frameratesamples ;
	int fps_timbase =24;
#ifndef USELIBAV
	double exportVideoFps = 24.0;
#endif

	if (ui->filmrate_PD->currentIndex()==0)
	{
		frameratesamples = (int) (samplerate/23.976);
		#ifndef USELIBAV
		exportVideoFps = 23.976;
		#endif
	}
	else if (ui->filmrate_PD->currentIndex()==1)
	{
		frameratesamples = (int) (samplerate/24.0);
		#ifndef USELIBAV
		exportVideoFps = 24.0;
		#endif
	}
	else
	{
		frameratesamples =  (int) (samplerate/25.0);
		fps_timbase=25;
		#ifndef USELIBAV
		exportVideoFps = 25.0;
		#endif
	}

	AudioFromTexture audio(numChannels, samplerate, frameratesamples);

	outputFrameTexture= new FrameTexture();
	outputFrameTexture->width=640;
	outputFrameTexture->height=480;

	// See Reference Point frame_view_gl.cpp:LSJ-20170519-1322
	outputFrameTexture->format=GL_UNSIGNED_INT_8_8_8_8_REV;
	outputFrameTexture->bufSize = 640*480*4;
	outputFrameTexture->isNonNativeEndianess = false;
	outputFrameTexture->nComponents = 4;
#ifndef USELIBAV
	if(outputFrameTexture->buf)
	{
		delete [] outputFrameTexture->buf;
		outputFrameTexture->buf = NULL;
	}
	outputFrameTexture->buf = new uint8_t[outputFrameTexture->bufSize];
#endif

	#ifndef USE_MUX_HACK
		#ifdef USELIBAV
		std::unique_ptr<VideoEncoder> vid;
		if(videoFn)
			vid.reset(new VideoEncoder("a.mov"));
		#else
		const QString videoTempRoot = ExportTempRoot();
		QDir().mkpath(videoTempRoot);
		QTemporaryDir externalVideoFrames(
				QDir(videoTempRoot).filePath("aeo-video-XXXXXX"));
		externalVideoFrames.setAutoRemove(autoCleanupTempFilesEnabled);
		int externalVideoFrameCount = 0;
		int externalVideoSkipFrames = 0;
		bool overlapCenterBaseSet = false;
		float overlapCenterBase = 0.0f;
		const float uiLeftPixNorm = ui->leftPixSpinBox->value() /
				float(std::max(1u, this->scan.inFile.Width()));
		const float uiRightPixNorm = ui->rightPixSpinBox->value() /
				float(std::max(1u, this->scan.inFile.Width()));
		const float uiVideoTopNorm = ui->videoFrameTopSlider->value() / 1000.0f;
		const float uiVideoBottomNorm = ui->videoFrameBottomSlider->value() / 1000.0f;
		#endif
	#endif

	const int videoAudioSyncAdvanceFrames =
			videoAudioOffsetCorrectionEnabled ? 26 : 0;
	av_log(NULL, AV_LOG_INFO, "Video/audio sync correction = %d frames\n",
			videoAudioSyncAdvanceFrames);
	bool useAutoVideoEq = false;
	double autoVideoBrightness = 0.0;
	double autoVideoContrast = 1.0;
	double autoVideoSaturation = 1.0;
	QString autoVideoSummary;

	if(videoFn)
	{
		#ifndef USE_MUX_HACK
			#ifdef USELIBAV
			// set the incoming size and pixel format
			vid->ExampleVideoFrame(this->outputFrameTexture);
			vid->ExampleAudioFrame(&audio);
			#else
			if(!externalVideoFrames.isValid())
				throw std::runtime_error("Could not create temporary folder for video export");
			externalVideoSkipFrames = videoAudioSyncAdvanceFrames;
			#endif
		#endif

		frame_window->PrepareVideoOutput(this->outputFrameTexture);
		frame_window->is_videooutput = true;
	}

	wav wout(samplerate);
	wout.nChannels = numChannels;

	wout.samplesPerFrame = frameratesamples;
	wout.bitsPerSample = frame_window->bit_depth;

	if(this->currentMeta)
	{
		memset(wout.Originator, 0, 32);
		strncpy(wout.Originator, qPrintable(this->currentMeta->originator), 32);

		memset(wout.OriginatorReference, 0, 32);
		strncpy(wout.OriginatorReference,
				qPrintable(this->currentMeta->originatorReference), 32);

		memset(wout.Description, 0, 256);
		strncpy(wout.Description,
				qPrintable(this->currentMeta->description), 256);

		wout.Version = this->currentMeta->version;

		wout.TimeReferenceHigh = this->currentMeta->timeReference >> 32;
		wout.TimeReferenceLow = this->currentMeta->timeReference;

		memset(wout.CodingHistory, 0, 100);
		strncpy(wout.CodingHistory,
				qPrintable(this->currentMeta->codingHistory), 100);

		// INFO block code is below. It executes after writing data.
	}

	strncpy(wout.OriginationDate,
			qPrintable(QDateTime::currentDateTime().toString("yyyy-MM-dd")),
			10);
	strncpy(wout.OriginationTime,
			qPrintable(QDateTime::currentDateTime().toString("hh:mm:ss")),8);

	frame_window->samplesperframe_file =frameratesamples;
	frame_window->PrepareRecording(numFrames * frameratesamples);

	try
	{
		traceCurrentOperation = "Opening Output File";
		if(wout.open(fn) == NULL)
		{
			lastExtractFailureReason = tr("Het audiobestand kon niet worden geopend:\n%1")
					.arg(QDir::toNativeSeparators(QString::fromLocal8Bit(fn)));
			Log() << lastExtractFailureReason << "\n";
			throw 1;
		}

		#ifndef USE_MUX_HACK
		if(videoFn)
		{
			#ifdef USELIBAV
			traceCurrentOperation = "Opening video mux output file";
			vid->Open();
			#endif
		}
		#endif

		traceCurrentOperation = "Load Base Texture";
		if(!Load_Frame_Texture(firstFrame + 0))
		{
			lastExtractFailureReason = tr("Frame %1 kon niet worden gelezen.")
					.arg(this->scan.inFile.FirstFrame() + firstFrame);
			Log() << lastExtractFailureReason << "\n";
			throw 1;
		}
		if(videoFn && autoOptimizeVideoEnabled)
		{
			if(ComputeAutoVideoEqSettings(
					autoVideoBrightness,
					autoVideoContrast,
					autoVideoSaturation,
					&autoVideoSummary))
			{
				useAutoVideoEq = true;
				Log() << "Auto video-optimalisatie actief: "
					  << autoVideoSummary << "\n";
			}
		}
		frame_window->is_rendering=true;

		unsigned int sec;
		unsigned int frames;
        QStringList TCL = this->scan.inFile.TimeCode.split(
            QRegularExpression("[:]"),Qt::SkipEmptyParts);
		sec =(((TCL[0].toInt() * 3600 )+ (TCL[1].toInt()* 60)+TCL[2].toInt()));
		frames = TCL[3].toInt() +firstFrame +( sec * fps_timbase);
		frames += ui->advance_CB->currentIndex();
		sec=frames/fps_timbase;
		frames= frames%fps_timbase;
		wout.set_timecode(sec,frames);

		traceCurrentOperation = "Load Texture";
		if(this->scan.inFile.FirstFrame() + firstFrame + 1 > this->scan.inFile.LastFrame())
		{
			throw AeoException(
					QString("De geladen bron bevat maar %1 frame. Voor de export is ook het volgende frame nodig.")
							.arg(this->scan.inFile.NumFrames()));
		}
		if(!Load_Frame_Texture(firstFrame + 1))
		{
			lastExtractFailureReason = tr("Frame %1 kon niet worden gelezen.")
					.arg(this->scan.inFile.FirstFrame() + firstFrame + 1);
			Log() << lastExtractFailureReason << "\n";
			throw 1;
		}
		outputNumFrames = 1;

		#ifdef USE_MUX_HACK
		if(videoFn)
		{
			traceCurrentOperation = "Mux";
			MuxMain(videoFn, firstFrame, numFrames,
					/* frame skip =  */videoAudioSyncAdvanceFrames,
					progress);
		}
		else
		#endif
		{
			for (long a = 2; a<= numFrames; a++)
			{
				WaitWhileExtractPaused(&progress);
				if(extractStopRequested || requestCancel)
				{
					this->requestCancel = true;
					stoppedEarlyByUser = true;
					break;
				}
				traceCurrentOperation = "Load Texture";\
				if (a + firstFrame > this->scan.inFile.NumFrames()-1 )
				{
					// TODO: correct the sound array allocation steps above
					// so that we don't have to load the final frame twice
					if(!Load_Frame_Texture(firstFrame + a - 1)) break;
				}
				else
				{
					if(!Load_Frame_Texture(firstFrame + a)) break;
				}
				outputNumFrames = a;

				#ifndef USE_MUX_HACK
				if(videoFn)
				{
					frame_window->read_frame_texture(this->outputFrameTexture);
					#ifdef USELIBAV
					vid->WriteVideoFrame(this->outputFrameTexture);
					#else
					if(externalVideoSkipFrames > 0)
					{
						externalVideoSkipFrames--;
					}
					else
					{
						float overlapDriftNorm = 0.0f;
						if(!videoUseStableFrameCrop)
						{
							const float sensitivity =
									std::max(0.1f, videoDriftSensitivityFactor);
							// Use the detected frame-separation line that comes from
							// the overlap search window (Search Size zone). This keeps
							// video crop drift aligned with the same match target used
							// by the overlap detector.
							const float frameSeparationNorm =
									1.0f + (frame_window->overlap[3] -
											frame_window->overlap[0]);
							if(!overlapCenterBaseSet)
							{
								overlapCenterBase = frameSeparationNorm;
								overlapCenterBaseSet = true;
							}
							overlapDriftNorm =
									(frameSeparationNorm - overlapCenterBase) * sensitivity;
							const float driftClamp = std::min(
										0.45f,
										std::max(0.005f,
												frame_window->overlap[1] * sensitivity));
							overlapDriftNorm = std::max(
										-driftClamp,
										std::min(driftClamp, overlapDriftNorm));
						}
						QRect frameCropRect = ExportPictureRect(this->outputFrameTexture);
						if(frameCropRect.width() < 2 || frameCropRect.height() < 2)
						{
							frameCropRect = ComputeAlignedVideoCropRect(
									this->outputFrameTexture, this->frame_window,
									uiLeftPixNorm, uiRightPixNorm,
									uiVideoTopNorm, uiVideoBottomNorm,
									videoUseStableFrameCrop,
									overlapDriftNorm);
						}
						SaveTextureAsPngFrame(
								this->outputFrameTexture,
								externalVideoFrames.path(),
								externalVideoFrameCount++,
								frameCropRect,
								videoFlipHorizontal,
								videoFlipVertical,
								videoRotationDegrees);
					}
					#endif
				}
				#endif

				audio.buf[0] = frame_window->FileRealBuffer[0] +
						(a-2)*frameratesamples;
				if(audio.nChannels == 2)
				{
					audio.buf[1] = frame_window->FileRealBuffer[1] +
							(a-2)*frameratesamples;
				}

				av_log(NULL, AV_LOG_INFO, "audio.buf from FileRealBuffer = [%p,%p]\n",
						frame_window->FileRealBuffer[0],
						frame_window->FileRealBuffer[1]);
				av_log(NULL, AV_LOG_INFO, "offset of %ld*%d yeilds buf = [%p,%p]\n",
						(a-2),frameratesamples, audio.buf[0], audio.buf[1]);

				#ifndef USE_MUX_HACK
				if(videoFn)
				{
					#ifdef USELIBAV
					vid->WriteAudioFrame(&audio);
					#endif
				}
				#endif

				traceCurrentOperation = "Update Progress Bar";

				updateProgressUi(a, videoFn ? "Audio + Video Rendering..." : "Audio Rendering...");
				traceCurrentOperation = "Process GUI events";
				qApp->processEvents();

				if(extractStopRequested || requestCancel || progress.wasCanceled())
				{
					if(!extractStopRequested && !requestCancel &&
							!ConfirmExtractionCancel(progress,
								static_cast<int>(progressFramesShown), progressStatusText))
					{
						continue;
					}
					this->requestCancel = true;
					stoppedEarlyByUser = true;
					break;
				}

				//if(this->requestCancel) throw 2;
			}
		}

		frame_window->is_rendering =false;

		const int recordedSamples = frame_window->GetRecordedSamples();
		outputNumFrames = recordedSamples / frameratesamples;
		if(outputNumFrames < 1)
		{
			lastExtractFailureReason = tr("Er zijn geen audioframes opgenomen.");
			Log() << lastExtractFailureReason << "\n";
			throw 1;
		}

		traceCurrentOperation = "Process Recording";
		frame_window->ProcessRecording(recordedSamples);

		traceCurrentOperation = "Writing wav file";
		wout.writebuffer(frame_window->FileRealBuffer,
				recordedSamples);

		// INFO chunk
		traceCurrentOperation = "Writing Info block";
		updateProgressUi(numFrames, "Finalizing output...");
		wout.BeginInfoChunk();
		wout.AddInfo("ICRD",
				qPrintable(QDate::currentDate().toString("yyyy-MM-dd")));

		if(this->currentMeta)
		{
			wout.AddInfo("IARL",
					qPrintable(this->currentMeta->archivalLocation));
			wout.AddInfo("ICMT",
					qPrintable(this->currentMeta->comment));
			wout.AddInfo("ICOP",
					qPrintable(this->currentMeta->copyright));
		}

		wout.EndInfoChunk();

		traceCurrentOperation = "Closing wav file";
		wout.close();
		traceCurrentOperation = "";

		#ifndef USE_MUX_HACK
		if(videoFn)
		{
			#ifdef USELIBAV
			traceCurrentOperation = "closing video mux output file";
			vid->Close();
			#else
			bool ffmpegCanceled = false;
			if(externalVideoFrameCount <= 0)
				throw std::runtime_error("No video frames were generated for export");
			traceCurrentOperation = "Encoding video file";
			progress.setLabelText("Video coderen... (klik op Cancel om te onderbreken)");
			EncodeVideoWithExternalFfmpeg(
					externalVideoFrames.path(),
					QString::fromLocal8Bit(fn),
					QString::fromLocal8Bit(videoFn),
					exportVideoFps,
					videoExportMode,
					videoContainerMode,
					videoCodecMode,
					videoResolutionMode,
					videoAspectRatioMode,
					videoQualityPercent,
					videoAudioBitrateKbps,
					videoPresetMode,
					useAutoVideoEq,
					autoVideoBrightness,
					autoVideoContrast,
					autoVideoSaturation,
					externalVideoFrameCount,
					&progress,
					&ffmpegCanceled,
					!stoppedEarlyByUser,
					this);
			if(ffmpegCanceled)
			{
				this->requestCancel = true;
				QFile::remove(QString::fromLocal8Bit(videoFn));
				throw 2;
			}
			if(!autoCleanupTempFilesEnabled)
			{
				Log() << "Temp video frames kept at: "
					  << externalVideoFrames.path() << "\n";
			}
			#endif
		}
		#endif
	}
	catch(int e)
	{
		// silently absorb the exception
		if(e==1) ret = false;
	}
	catch(...)
	{
		throw;
	}

	// clean up:

	frame_window->is_rendering =false;
	frame_window->DestroyRecording();

	if(this->requestCancel)
		ret = false;

	return ret;
}

//*********************IMAGE PROCESSING UI ************************************
QString MainWindow::Compute_Timecode_String(int position)
{
	unsigned int sec;
	unsigned int frames;
	int fps_timebase=24;
	int h,m,s,f;
	if(ui->filmrate_PD->currentIndex()>1)
		fps_timebase=25;

    QStringList TCL =  this->scan.inFile.TimeCode.split(
        QRegularExpression("[:]"),Qt::SkipEmptyParts);
	sec =(((TCL[0].toInt() * 3600 )+ (TCL[1].toInt()* 60)+TCL[2].toInt()));
	frames = TCL[3].toInt() +position;
	sec+=frames/fps_timebase;
	frames= frames%fps_timebase;

	h = (sec/3600);
	sec -= h*3600;
	m = sec/60;
	sec -=m*60;
	s = sec +  (frames/fps_timebase);
	f= frames%fps_timebase;

	//return  return QString::number(h,)+":"+QString::number(m)+":" +QString::number(s)+":"+QString::number(f);

	return  QString("%1").arg(h, 2, 10, QChar('0'))+":"+
			QString("%1").arg(m, 2, 10, QChar('0'))+":"+
			QString("%1").arg(s, 2, 10, QChar('0'))+":"+
			QString("%1").arg(f, 2, 10, QChar('0'));
}

uint64_t MainWindow::ComputeTimeReference(int position, int samplingRate)
{
	unsigned int sec;
	unsigned int frames;
	int fps_timebase=24;
	int h,m,s,f;
	if(ui->filmrate_PD->currentIndex()>1)
		fps_timebase=25;

	uint64_t reference;

    QStringList TCL =  this->scan.inFile.TimeCode.split(
        QRegularExpression("[:]"),Qt::SkipEmptyParts);
	sec =(((TCL[0].toInt() * 3600 )+ (TCL[1].toInt()* 60)+TCL[2].toInt()));
	frames = TCL[3].toInt() +position;

	sec+=frames/fps_timebase;
	frames= frames%fps_timebase;

	reference = sec;
	reference *= samplingRate;
	reference += uint64_t(
			double(samplingRate)*double(frames)/double(fps_timebase));

	return reference;
}

void MainWindow::on_gammaSlider_valueChanged(int value)
{
	ui->gammaLabel->setText(QString::number(value/100.f,'f',2));
	GPU_Params_Update(1);
}

void MainWindow::on_liftSlider_valueChanged(int value)
{
	ui->liftLabel->setText(QString::number(value/100.f,'f',2));
	GPU_Params_Update(1);
}
void MainWindow::on_gainSlider_valueChanged(int value)
{
	ui->gainLabel->setText(QString::number(value/100.f,'f',2));
	GPU_Params_Update(1);
}

void MainWindow::on_redBalanceSlider_valueChanged(int value)
{
	ui->redBalanceLabel->setText(QString::number(value/100.f,'f',2));
	GPU_Params_Update(1);
}

void MainWindow::on_greenBalanceSlider_valueChanged(int value)
{
	ui->greenBalanceLabel->setText(QString::number(value/100.f,'f',2));
	GPU_Params_Update(1);
}

void MainWindow::on_blueBalanceSlider_valueChanged(int value)
{
	ui->blueBalanceLabel->setText(QString::number(value/100.f,'f',2));
	GPU_Params_Update(1);
}

void MainWindow::on_thresholdSlider_valueChanged(int value)
{
	ui->threshLabel->setText(QString::number(value/100.f,'f',2));
	GPU_Params_Update(1);
}
void MainWindow::on_blurSlider_valueChanged(int value)
{
	ui->blurLabel->setText(QString::number(value/100.f,'f',2));
	GPU_Params_Update(1);
}

void MainWindow::on_FramePitchendSlider_sliderMoved(int position)
{

}

void MainWindow::on_leftPixSlider_valueChanged(int value)
{
	Q_UNUSED(value);
	horizontalPictureStabilizationReferenceReady = false;
	horizontalPictureStabilizationCurrentShiftPixels = 0.0f;
	verticalPerforationReferenceReady = false;
	verticalPerforationCurrentShiftPixels = 0.0f;
	GPU_Params_Update(1);
}

void MainWindow::on_rightPixSlider_valueChanged(int value)
{
	Q_UNUSED(value);
	horizontalPictureStabilizationReferenceReady = false;
	horizontalPictureStabilizationCurrentShiftPixels = 0.0f;
	verticalPerforationReferenceReady = false;
	verticalPerforationCurrentShiftPixels = 0.0f;
	GPU_Params_Update(1);
}

void MainWindow::on_leftPixSearchSlider_valueChanged(int value)
{
	Q_UNUSED(value);
	RefreshLeftPixSearchLabel();
	horizontalPictureStabilizationReferenceReady = false;
	horizontalPictureStabilizationCurrentShiftPixels = 0.0f;
	verticalPerforationReferenceReady = false;
	verticalPerforationCurrentShiftPixels = 0.0f;
	GPU_Params_Update(1);
}

void MainWindow::on_negBox_clicked()
{
	GPU_Params_Update(1);
}

void MainWindow::on_threshBox_clicked()
{
	GPU_Params_Update(1);
}

void MainWindow::on_FramePitchendSlider_valueChanged(int value)
{
	NormalizePitchControls(false);
	ui->framepitchstartLabel->setText(
			QString::number(ui->framepitchstartSlider->value()/1000.f,'f',3));
	ui->framePitchLabel->setText(
			QString::number(ui->FramePitchendSlider->value()/1000.f,'f',3));
	GPU_Params_Update(1);
}

void MainWindow::on_lift_resetButton_clicked()
{
	ui->liftSlider->setValue(0);
}

void MainWindow::on_gamma_resetButton_clicked()
{
	ui->gammaSlider->setValue(100);
}

void MainWindow::on_gain_resetButton_clicked()
{
	ui->gainSlider->setValue(100);
}

void MainWindow::on_thresh_resetButton_clicked()
{
	ui->thresholdSlider->setValue(300);
}

void MainWindow::on_blur_resetButton_clicked()
{
	ui->blurSlider->setValue(0);
}

void MainWindow::on_desatBox_clicked()
{
	GPU_Params_Update(1);
}

void MainWindow::on_OverlapSoundtrackCheckBox_stateChanged(int arg1)
{
	GPU_Params_Update(1);
}

void MainWindow::on_OverlapPixCheckBox_stateChanged(int arg1)
{
	GPU_Params_Update(1);
}

void MainWindow::on_MainWindow_destroyed()
{
	DestroyPreviewWindow();
}

void MainWindow::on_CalBtn_clicked()
{
	if(this->frame_window!=NULL)
	{
		this->ui->CalEnableCB->setChecked(false);
		this->frame_window->cal_enabled=false;
		this->frame_window->is_caling=true;

		QProgressDialog progress("Calibrating...", "Cancel", 0, 50);
		progress.setWindowTitle(tr("Calibrating"));
		progress.setMinimumDuration(0);
		bool canceled = false;
		progress.setWindowModality(Qt::WindowModal);
		progress.setValue(0);

		this->frame_window->clear_cal=true;
		GPU_Params_Update(1);

		int rnd;
		int floor = 0;
		int ceiling = this->scan.lastFrameIndex-this->scan.firstFrameIndex;
		int range = (ceiling - floor);

		while(this->frame_window->calval<0.5)
		{
			//srand((unsigned)time(0));

			rnd = floor+int(rand()%range);
			Load_Frame_Texture((rnd));

			progress.setValue(100*this->frame_window->calval);
			if(progress.wasCanceled())
			{
				canceled = true;
				break;
			}
		}
		progress.setValue(50); // auto hides the window

		this->frame_window->is_caling=false;
		if(!canceled)
		{
			this->ui->CalEnableCB->setEnabled(true);
			this->ui->CalEnableCB->setChecked(true);
			this->frame_window->cal_enabled=true;
		}
		GPU_Params_Update(1);
	}
}

void MainWindow::on_CalEnableCB_clicked()
{
	if (this->ui->CalEnableCB->isChecked())
	{
		this->frame_window->cal_enabled=true;
	}
	else
	{
		this->frame_window->cal_enabled=false;
	}
	GPU_Params_Update(1);
}

void MainWindow::on_actionAcknowledgements_triggered()
{
	QDesktopServices::openUrl(QUrl("http://imi.cas.sc.edu/mirc/"));
}

void MainWindow::on_actionAbout_triggered()
{
	QMessageBox::information(NULL,
			AppLanguage::appName() + QString(" v") + QString(APP_VERSION_STR),
			"AEO-Light is an open-source software that extracts audio "
			"from optical sound tracks of motion picture film. AEO-Light is "
			"produced at the University of South Carolina by a team comprised "
			"of faculty and staff from the University Libraries' Moving "
			"Image Research Collections (MIRC) and the College of Arts and "
			"Sciences Interdisciplinary Mathematics Institute (IMI), with "
			"contributions from Tommy Aschenbach (Video & Film Solutions). "
			"\n\n"
			"Project funding comes from the Preservation and Access Division"
			"of the National Endowment for the Humanities. AEO-Light is "
			"available through an open-source licensing agreement. The "
			"complete terms are available in the AEO-Light Documentation."
			"\n\n"
			"This software uses libraries from the FFmpeg project under "
			"the GPLv2.0"
			);
}


void MainWindow::DeleteTempSoundFile(void)
{
	try
	{
		ExtractedSound sample;
		ExtractedSound emptySound;
		for(int i=0; i<samplesPlayed.size(); ++i)
		{
			sample = samplesPlayed[i];
			if(sample.sound != NULL)
			{
                sample.sound->stop();
                if(sample.sound->source().isLocalFile())
                    QFile::remove(sample.sound->source().path());
			}
			samplesPlayed[i] = emptySound;
		}
	}
	catch(std::exception &e)
	{
		QMessageBox w;
		QString msg("Error deleting temp file: \n");
		int answer;

		msg += QString(e.what());

		w.setText(msg);
		w.setStandardButtons(QMessageBox::Abort | QMessageBox::Ok);
		w.setDefaultButton(QMessageBox::Ok);
		answer = w.exec();

		if(answer == QMessageBox::Abort) exit(1);
		return;
	}
}

//----------------------------------------------------------------------------
QTextStream &MainWindow::Log()
{
    #ifdef Q_OS_WIN32
	static QFile logfile(QString("%1/%2").arg(QDir::homePath(),
			"AEO-log.txt"));
	#else
	static QFile logfile(QString("%1/%2").arg(QDir::homePath(),
			".aeolight.log.txt"));
	#endif

	if(!log.device() || !log.device()->isOpen())
	{
		logfile.open(QIODevice::WriteOnly);
		log.setDevice(&logfile);
	}

	log.flush();

	return log;
}

void MainWindow::LogSettings()
{
	Log() << "\n----- OpenGL SETTINGS -----\n";
	saveproject(Log());
	Log() << "---------------------------\n";

	if(scan.soundBounds.size() > 0)
	{
		Log() << "\n----- PROJECT SETTINGS -----\n";
		Log() << "FirstFrame: " << scan.firstFrameIndex << "\n";
		Log() << "LastFrame: " << scan.lastFrameIndex << "\n";
		//Log() << "Frames Per Second: " << scan.framesPerSecond << "\n";

		Log() << "Number of soundtracks: " <<
				this->scan.soundBounds.size() << "\n";

		for(int i=0; i<this->scan.soundBounds.size(); ++i)
			Log() << "Sound bounds: " << (scan.soundBounds[i].Left()) <<
					" - " << (scan.soundBounds[i].Right()) << "\n";

		Log() << "----------------------------\n";
	}
}

void MainWindow::on_monostereo_PD_currentIndexChanged(int index)
{
	frame_window->stereo = float(index);
}

void MainWindow::on_actionShow_Soundtrack_Only_triggered()
{
	ui->showSoundtrackOnlyCheckBox->setChecked(
			ui->actionShow_Soundtrack_Only->isChecked());
	GPU_Params_Update(1);
}

void MainWindow::on_actionWaveform_Zoom_triggered()
{
	ui->waveformZoomCheckBox->setChecked(ui->actionWaveform_Zoom->isChecked());
	GPU_Params_Update(1);
}

void MainWindow::on_actionShow_Overlap_triggered()
{
	ui->showOverlapCheckBox->setChecked(ui->actionShow_Overlap->isChecked());
	GPU_Params_Update(1);
}

void MainWindow::on_frameInSpinBox_valueChanged(int arg1)
{
	ui->frameInTimeCodeLabel->setText(Compute_Timecode_String(arg1 - this->scan.inFile.FirstFrame()));
}

void MainWindow::on_waveformZoomCheckBox_clicked(bool checked)
{
	ui->actionWaveform_Zoom->setChecked(checked);
	GPU_Params_Update(1);
}

void MainWindow::on_showOverlapCheckBox_clicked(bool checked)
{
	ui->actionShow_Overlap->setChecked(checked);
	GPU_Params_Update(1);
}

void MainWindow::on_showAutoDetectLineCheckBox_clicked(bool checked)
{
	Q_UNUSED(checked);
	GPU_Params_Update(1);
}

void MainWindow::on_showSoundtrackOnlyCheckBox_clicked(bool checked)
{
	ui->actionShow_Soundtrack_Only->setChecked(checked);
	GPU_Params_Update(1);
}

void MainWindow::on_actionOpen_Source_triggered()
{
	on_sourceButton_clicked();
}

void MainWindow::on_actionLoad_Settings_triggered()
{
	on_loadprojectButton_clicked();
}

void MainWindow::on_actionSave_Settings_triggered()
{
	on_saveprojectButton_clicked();
}

void MainWindow::on_actionSave_Settings_Preset_triggered()
{
	SaveCurrentSettingsPreset();
}

void MainWindow::on_actionLoad_Settings_Preset_triggered()
{
	LoadSettingsPreset();
}

void MainWindow::on_actionDelete_Settings_Preset_triggered()
{
	DeleteSettingsPreset();
}

void MainWindow::on_actionQuit_triggered()
{
	close();
}

static QString FrameSnedeDirectory()
{
	QStringList starts;
	starts << qApp->applicationDirPath() << QDir::currentPath();
	QStringList seen;
	for(int s = 0; s < starts.size(); ++s)
	{
		QDir dir(starts.at(s));
		for(int up = 0; up < 5; ++up)
		{
			const QString candidate = QDir(dir.absolutePath()).filePath("framesnede");
			if(!seen.contains(candidate))
			{
				seen << candidate;
				const QDir folder(candidate);
				if(QFileInfo(folder.filePath("starten.bat")).isFile()
						&& QFileInfo(folder.filePath("framesnede/__main__.py")).isFile())
					return folder.absolutePath();
			}
			if(!dir.cdUp())
				break;
		}
	}
	return QString();
}

void MainWindow::on_actionStartFrameSnede_triggered()
{
	EnsureFrameSnede();
}

bool MainWindow::PreviewSharesMainWindow() const
{
	const QString mode = windowLayoutMode();
	if((mode == "dual" || mode == "dual-full") && QGuiApplication::screens().size() >= 2)
		return false;
	return true;
}

void MainWindow::InstallAeoSplitPanel()
{
	if(aeoSplit || !appTabs || appTabs->count() < 1)
		return;
	QWidget *aeoPage = appTabs->widget(0);
	if(!aeoPage)
		return;
	appTabs->removeTab(0);

	aeoSplit = new QSplitter(Qt::Horizontal, appTabs);
	aeoSplit->setObjectName("aeoSplit");
	aeoSplit->setChildrenCollapsible(false);
	// removeTab hides the page. addWidget does not show it again while the
	// splitter itself is still hidden, so the settings would stay blank.
	aeoSplit->addWidget(aeoPage);
	aeoPage->show();

	previewPanel = new QWidget(aeoSplit);
	previewPanel->setObjectName("previewPanel");
	QVBoxLayout *panelLayout = new QVBoxLayout(previewPanel);
	panelLayout->setContentsMargins(6, 6, 6, 6);
	panelLayout->setSpacing(6);

	previewPanelHost = new QWidget(previewPanel);
	previewPanelHost->setObjectName("previewPanelHost");
	previewPanelHost->setMinimumSize(220, 180);
	previewPanelHost->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
	QVBoxLayout *hostLayout = new QVBoxLayout(previewPanelHost);
	hostLayout->setContentsMargins(0, 0, 0, 0);
	panelLayout->addWidget(previewPanelHost, 1);

	QWidget *frameBar = new QWidget(previewPanel);
	QHBoxLayout *frameLayout = new QHBoxLayout(frameBar);
	frameLayout->setContentsMargins(0, 0, 0, 0);
	frameLayout->setSpacing(6);
	previewPrevButton = new QPushButton(QString::fromUtf8("◀"), frameBar);
	previewNextButton = new QPushButton(QString::fromUtf8("▶"), frameBar);
	previewPrevButton->setToolTip(tr("Vorig frame"));
	previewNextButton->setToolTip(tr("Volgend frame"));
	previewPrevButton->setFixedWidth(42);
	previewNextButton->setFixedWidth(42);
	previewFrameSlider = new QSlider(Qt::Horizontal, frameBar);
	previewFrameSlider->setMinimum(0);
	previewFrameSlider->setMaximum(0);
	frameLayout->addWidget(previewPrevButton);
	frameLayout->addWidget(previewFrameSlider, 1);
	frameLayout->addWidget(previewNextButton);
	panelLayout->addWidget(frameBar);

	connect(previewPrevButton, &QPushButton::clicked, this, [this]() {
		StepPreviewFrame(-1);
	});
	connect(previewNextButton, &QPushButton::clicked, this, [this]() {
		StepPreviewFrame(1);
	});
	connect(previewFrameSlider, &QSlider::valueChanged, this, [this](int value) {
		if(!ui || !ui->frame_numberSpinBox)
			return;
		if(ui->frame_numberSpinBox->value() != value)
			ui->frame_numberSpinBox->setValue(value);
	});

	aeoSplit->addWidget(previewPanel);
	previewPanel->show();
	aeoSplit->setStretchFactor(0, 1);
	aeoSplit->setStretchFactor(1, 1);
	appTabs->insertTab(0, aeoSplit, tr("AEO-Light"));
	appTabs->setCurrentIndex(0);
	aeoPage->show();
	previewPanel->show();
}

void MainWindow::FillScreenForSplit()
{
	if(!PreviewSharesMainWindow())
		return;
	ClearMainWindowWidthLimit();
	if(!isMaximized())
		showMaximized();
}

void MainWindow::ApplyAeoSplitSizes()
{
	if(!aeoSplit)
		return;
	const bool shared = PreviewSharesMainWindow();
	if(aeoSplit->widget(0))
		aeoSplit->widget(0)->show();
	if(previewPanel)
		previewPanel->setVisible(shared);
	if(!shared)
		return;

	const int total = std::max(aeoSplit->width(), width() - 24);
	int neededLeft = 920;
	if(ui && ui->extractOutputGroupBox)
		neededLeft = std::max(neededLeft, ui->extractOutputGroupBox->minimumSizeHint().width() + 36);
	if(ui && ui->horizontalLayoutWidget_3)
		neededLeft = std::max(neededLeft, ui->horizontalLayoutWidget_3->minimumSizeHint().width() + 36);
	if(ui && ui->layoutWidget1)
		neededLeft = std::max(neededLeft, ui->layoutWidget1->minimumSizeHint().width() + 36);
	const int previewMin = 300;
	int left = std::max(total / 2, neededLeft);
	if(left > total - previewMin)
		left = std::max(std::min(neededLeft, total - 240), total - previewMin);
	left = std::max(520, std::min(left, total - 240));
	QList<int> sizes;
	sizes << left << std::max(280, total - left);
	aeoSplit->setSizes(sizes);
	FillControlPanelToWindow();
}

void MainWindow::SetupPreviewInPanel(const QString &sourceTitle)
{
	if(!frame_window || !previewPanelHost)
		return;
	if(previewContainerWidget)
	{
		delete previewContainerWidget;
		previewContainerWidget = NULL;
	}
	previewContainerWidget = QWidget::createWindowContainer(frame_window, previewPanelHost);
	previewContainerWidget->setFocusPolicy(Qt::StrongFocus);
	previewContainerWidget->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
	if(previewPanelHost->layout())
		previewPanelHost->layout()->addWidget(previewContainerWidget);
	previewHostedInPanel = true;
	frame_window->setTitle(sourceTitle);
	frame_window->show();
	ApplyAeoSplitSizes();
	SyncPreviewFrameControls();
}

void MainWindow::SyncPreviewFrameControls()
{
	if(!ui || !ui->playSlider || !previewFrameSlider)
		return;
	const int maximum = std::max(0, ui->playSlider->maximum());
	const int value = ui->playSlider->value();
	const QSignalBlocker block(previewFrameSlider);
	previewFrameSlider->setMaximum(maximum);
	previewFrameSlider->setValue(value);
	const bool ready = maximum > 0 || (ui->frame_numberSpinBox && ui->frame_numberSpinBox->maximum() > 0);
	if(previewPrevButton)
		previewPrevButton->setEnabled(ready && value > previewFrameSlider->minimum());
	if(previewNextButton)
		previewNextButton->setEnabled(ready && value < maximum);
	previewFrameSlider->setEnabled(ready);
}

void MainWindow::StepPreviewFrame(int delta)
{
	if(!ui || !ui->frame_numberSpinBox)
		return;
	const int next = ui->frame_numberSpinBox->value() + delta;
	const int maximum = ui->playSlider ? ui->playSlider->maximum() : ui->frame_numberSpinBox->maximum();
	if(next < ui->frame_numberSpinBox->minimum() || next > maximum)
		return;
	ui->frame_numberSpinBox->setValue(next);
}

void MainWindow::InstallAppTabs()
{
	if(appTabs || !ui || !ui->centralWidget)
		return;
	QWidget *aeoPage = takeCentralWidget();
	if(!aeoPage)
		return;
	appTabs = new QTabWidget(this);
	appTabs->setObjectName("appTabs");
	appTabs->setDocumentMode(false);
	QTabBar *bar = appTabs->tabBar();
	bar->setObjectName("appTabBar");
	bar->setExpanding(true);
	bar->setUsesScrollButtons(false);
	bar->setElideMode(Qt::ElideNone);
	bar->setStyleSheet(
			"QTabBar::tab { font-size: 14px; min-height: 28px; "
			"min-width: 200px; padding: 8px 24px; }");
	appTabs->addTab(aeoPage, tr("AEO-Light"));
	InstallAeoSplitPanel();
	framesnedePage = new QWidget(appTabs);
	QVBoxLayout *hold = new QVBoxLayout(framesnedePage);
	hold->setContentsMargins(12, 12, 12, 12);
	QLabel *waiting = new QLabel(
			tr("FrameSnede wordt geladen wanneer je dit tabblad opent."),
			framesnedePage);
	waiting->setObjectName("framesnedeWaiting");
	waiting->setAlignment(Qt::AlignCenter);
	waiting->setWordWrap(true);
	hold->addWidget(waiting);
	appTabs->addTab(framesnedePage, tr("Frame crop"));
	setCentralWidget(appTabs);
	FillScreenForSplit();
	ApplyAeoSplitSizes();
	installLanguageChoice();
	connect(appTabs, &QTabWidget::currentChanged, this, [this](int index) {
		const bool crop = appTabs && appTabs->widget(index) == framesnedePage;
		if(crop && cropOnOtherScreen())
		{
			EnsureFrameSnede(false);
			ApplyProgramScreens();
			if(!framesnedeWindow.isNull())
			{
				framesnedeWindow->show();
				framesnedeWindow->raise();
				framesnedeWindow->activateWindow();
			}
			appTabs->setCurrentIndex(0);
			return;
		}
		if(crop)
			EnsureFrameSnede();
		attachCropStatus();
		SyncProgramPreviews();
	});
	ApplyProgramScreens();
}

QString MainWindow::windowLayoutMode() const
{
	QSettings settings;
	settings.beginGroup("ui");
	QString mode = settings.value("window-layout-mode", "").toString().toLower().trimmed();
	if(mode.isEmpty())
	{
		if(settings.value("window-layout-dual-screen", false).toBool())
			mode = "dual";
		else if(settings.value("window-layout-single-fill", false).toBool())
			mode = "single";
		else
			mode = "single";
	}
	settings.endGroup();
	return mode;
}

bool MainWindow::cropOnOtherScreen() const
{
	return windowLayoutMode() == "split-programs" && QGuiApplication::screens().size() >= 2;
}

void MainWindow::ApplyProgramScreens()
{
	const QList<QScreen *> screens = QGuiApplication::screens();
	const bool split = cropOnOtherScreen();
	QSettings settings;
	settings.beginGroup("ui");
	const bool dualSwap = settings.value("window-layout-dual-swap", false).toBool();
	settings.endGroup();

	if(split)
	{
		EnsureFrameSnede(false);
		if(framesnedeWindow.isNull() || !framesnedePage)
			return;
		int mainIndex = dualSwap ? 1 : 0;
		int cropIndex = dualSwap ? 0 : 1;
		mainIndex = std::max(0, std::min(mainIndex, screens.size() - 1));
		cropIndex = std::max(0, std::min(cropIndex, screens.size() - 1));
		if(mainIndex == cropIndex)
			cropIndex = (mainIndex + 1) % screens.size();
		if(!cropDetached)
		{
			if(framesnedePage->layout())
				framesnedePage->layout()->removeWidget(framesnedeWindow);
			framesnedeWindow->hide();
			framesnedeWindow->setParent(0);
			framesnedeWindow->setWindowFlags(Qt::Window
					| Qt::WindowTitleHint
					| Qt::WindowSystemMenuHint
					| Qt::WindowMinimizeButtonHint
					| Qt::WindowMaximizeButtonHint
					| Qt::WindowCloseButtonHint);
			framesnedeWindow->setWindowTitle(tr("Frame crop"));
			framesnedeWindow->keepStatusInWindow();
			cropDetached = true;
		}
		if(!cropAwayLabel && framesnedePage->layout())
		{
			cropAwayLabel = new QLabel(tr("Frame crop staat op het andere scherm."), framesnedePage);
			cropAwayLabel->setAlignment(Qt::AlignCenter);
			cropAwayLabel->setWordWrap(true);
			framesnedePage->layout()->addWidget(cropAwayLabel);
		}
		if(cropAwayLabel)
			cropAwayLabel->show();
		this->setGeometry(screens.at(mainIndex)->availableGeometry());
		framesnedeWindow->setGeometry(screens.at(cropIndex)->availableGeometry());
		framesnedeWindow->show();
		if(appTabs)
			appTabs->setCurrentIndex(0);
		attachCropStatus();
		SyncProgramPreviews();
		return;
	}

	if(cropDetached && !framesnedeWindow.isNull() && framesnedePage)
	{
		framesnedeWindow->hide();
		framesnedeWindow->setParent(framesnedePage);
		framesnedeWindow->setWindowFlags(Qt::Widget);
		if(framesnedePage->layout())
			framesnedePage->layout()->addWidget(framesnedeWindow);
		cropDetached = false;
		if(appTabs && appTabs->currentWidget() == framesnedePage)
			framesnedeWindow->show();
	}
	if(cropAwayLabel)
		cropAwayLabel->hide();
	attachCropStatus();
	FillScreenForSplit();
	ApplyAeoSplitSizes();
	SyncProgramPreviews();
}

void MainWindow::SyncProgramPreviews()
{
	const bool crop = !cropOnOtherScreen()
			&& appTabs && framesnedePage && appTabs->currentWidget() == framesnedePage;
	if(crop)
	{
		if(previewDockWidget)
			previewDockWidget->hide();
		if(frame_window)
		{
			if(frame_window->visibility() == QWindow::FullScreen)
				frame_window->showNormal();
			frame_window->hide();
		}
		previewHiddenForCrop = previewDockWidget || frame_window;
		raise();
		activateWindow();
		return;
	}
	if(!previewHiddenForCrop)
		return;
	previewHiddenForCrop = false;
	if(previewDockWidget)
		previewDockWidget->show();
	if(frame_window)
	{
		frame_window->show();
		if(!previewDockWidget)
			PositionPreviewWindowBesideMainWindow();
		qApp->processEvents();
		if(pendingHiddenFrameLoad >= 0 && scan.inFile.IsReady())
		{
			const int frame = pendingHiddenFrameLoad;
			pendingHiddenFrameLoad = -1;
			Load_Frame_Texture(frame);
		}
		else
			frame_window->renderNow();
	}
}

FrameSnedeWindow *MainWindow::EnsureFrameSnede(bool activate)
{
	if(activate && appTabs && framesnedePage)
		appTabs->setCurrentWidget(framesnedePage);
	const QString folder = FrameSnedeDirectory();
	if(folder.isEmpty())
	{
		if(QLabel *waiting = framesnedePage
				? framesnedePage->findChild<QLabel*>("framesnedeWaiting") : 0)
			waiting->setText(tr("FrameSnede is niet gevonden. Zet de map framesnede naast AEO-Light, of start vanuit de bronmap."));
		return 0;
	}
	if(framesnedeWindow.isNull())
	{
		QWidget *parent = framesnedePage ? framesnedePage : this;
		framesnedeWindow = new FrameSnedeWindow(folder, parent, framesnedePage != 0);
		BindFrameSnedeLink();
		if(framesnedePage && framesnedePage->layout())
		{
			QLayout *layout = framesnedePage->layout();
			while(QLayoutItem *item = layout->takeAt(0))
			{
				delete item->widget();
				delete item;
			}
			layout->setContentsMargins(0, 0, 0, 0);
			layout->addWidget(framesnedeWindow);
		}
	}
	if(cropDetached || !appTabs || !framesnedePage || appTabs->currentWidget() == framesnedePage)
		framesnedeWindow->show();
	ButtonHelp::apply(framesnedeWindow);
	attachCropStatus();
	AppFont::apply(framesnedeWindow);
	SyncProgramPreviews();
	return framesnedeWindow;
}

void MainWindow::OpenLinkedFrameSnede()
{
	const QString cropName = FindLinkedCropProject();
	if(cropName.isEmpty())
		return;
	pendingFrameSnedeProject = cropName;
	FrameSnedeWindow *window = EnsureFrameSnede(false);
	if(!window)
		return;
	if(window->linkedProjectName().compare(cropName, Qt::CaseInsensitive) == 0
			&& window->hasOpenFolder())
	{
		window->setLinkedAeoProject(currentProjectFile);
		SyncProgramPreviews();
		return;
	}
	window->setLinkedAeoProject(currentProjectFile);
	window->setSuppressAeoLink(true);
	window->openNamedProject(cropName);
	SyncProgramPreviews();
}

void MainWindow::OpenLinkedAeoProject(const QString &path)
{
	const QString clean = QFileInfo(path).absoluteFilePath();
	const QString cropName = framesnedeWindow.isNull()
			? QString() : framesnedeWindow->linkedProjectName();
	const bool alreadyOpen = AeoProjectAlreadyOpen(clean);
	if(!alreadyOpen && (clean.isEmpty() || !QFileInfo(clean).isFile()))
	{
		QMessageBox::information(this, tr("AEO-Light"),
				tr("Het gekoppelde AEO-Light-project is niet gevonden:\n%1")
						.arg(QDir::toNativeSeparators(path)));
		return;
	}
	if(!alreadyOpen)
	{
		suppressFrameSnedeLink = true;
		const bool ok = OpenProject(clean);
		suppressFrameSnedeLink = false;
		if(ok)
		{
			currentProjectFile = clean;
			prevProjectDir = QFileInfo(clean).absolutePath();
		}
	}
	FrameSnedeWindow *window = framesnedeWindow.isNull()
			? EnsureFrameSnede(false) : framesnedeWindow.data();
	const bool cropOpen = window && !cropName.isEmpty()
			&& window->linkedProjectName().compare(cropName, Qt::CaseInsensitive) == 0
			&& window->hasOpenFolder();
	if(window && !cropName.isEmpty() && !cropOpen)
	{
		window->setLinkedAeoProject(currentProjectFile);
		window->setSuppressAeoLink(true);
		window->openNamedProject(cropName);
	}
	else if(window && !currentProjectFile.isEmpty())
		window->setLinkedAeoProject(currentProjectFile);
	SyncProgramPreviews();
	QTimer::singleShot(0, this, [this]() { SyncProgramPreviews(); });
}

void MainWindow::WriteFrameSnedeLink(const QString &name)
{
	const QString clean = name.trimmed();
	if(clean.isEmpty() || currentProjectFile.isEmpty())
		return;
	QFile file(currentProjectFile);
	if(!file.exists() || !file.open(QIODevice::ReadOnly))
		return;
	const QString text = QString::fromUtf8(file.readAll());
	file.close();
	if(!text.startsWith("AEO-Light Project Settings"))
		return;
	const QString line = QString("FrameSnede Project = %1").arg(clean);
	QStringList lines = text.split('\n');
	bool found = false;
	for(int i = 0; i < lines.size(); ++i)
	{
		if(lines.at(i).trimmed().startsWith("FrameSnede Project ="))
		{
			lines[i] = line;
			found = true;
			break;
		}
	}
	if(!found)
	{
		if(!lines.isEmpty() && lines.last().isEmpty())
			lines.insert(lines.size() - 1, line);
		else
			lines.append(line);
	}
	if(!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
		return;
	QString written = lines.join("\n");
	if(text.endsWith('\n') && !written.endsWith('\n'))
		written += '\n';
	QTextStream out(&file);
	out << written;
}

bool MainWindow::StartSharedProject()
{
	bool ok = false;
	const QString typed = QInputDialog::getText(
			this,
			tr("Nieuw project"),
			tr("Naam van het nieuwe project"),
			QLineEdit::Normal,
			sharedProjectName,
			&ok).trimmed();
	if(!ok || typed.isEmpty())
		return false;
	FrameSnedeWindow *window = EnsureFrameSnede();
	if(!window)
		return false;
	if(appTabs)
		appTabs->setCurrentIndex(0);
	return window->newProjectNamed(typed);
}

void MainWindow::ShowSharedProjectName(const QString &name)
{
	sharedProjectName = name.trimmed();
	if(sharedProjectName.isEmpty())
		setWindowTitle(tr("Film restoration"));
	else
		setWindowTitle(tr("Film restoration") + " - " + sharedProjectName);
}

void MainWindow::ApplySharedAeoSettings(const QString &settings)
{
	if(settings.trimmed().isEmpty())
		return;
	QTemporaryFile temp;
	temp.setAutoRemove(true);
	if(!temp.open())
		return;
	QTextStream out(&temp);
	out << settings;
	out.flush();
	temp.flush();
	suppressFrameSnedeLink = true;
	LoadProjectSettings(temp.fileName());
	suppressFrameSnedeLink = false;
}

static double VideoAspectRatioValueForMode(int mode)
{
	switch(mode)
	{
	case VIDEO_ASPECT_RATIO_1_1: return 1.0;
	case VIDEO_ASPECT_RATIO_4_3: return 4.0 / 3.0;
	case VIDEO_ASPECT_RATIO_16_9: return 16.0 / 9.0;
	case VIDEO_ASPECT_RATIO_16_10: return 16.0 / 10.0;
	case VIDEO_ASPECT_RATIO_5_4: return 5.0 / 4.0;
	case VIDEO_ASPECT_RATIO_1_37: return 1.37;
	case VIDEO_ASPECT_RATIO_1_66: return 1.66;
	case VIDEO_ASPECT_RATIO_1_85: return 1.85;
	case VIDEO_ASPECT_RATIO_2_00: return 2.0;
	case VIDEO_ASPECT_RATIO_2_20: return 2.2;
	case VIDEO_ASPECT_RATIO_2_35: return 2.35;
	case VIDEO_ASPECT_RATIO_2_39: return 2.39;
	case VIDEO_ASPECT_RATIO_2_40: return 2.4;
	case VIDEO_ASPECT_RATIO_2_55: return 2.55;
	case VIDEO_ASPECT_RATIO_2_66: return 2.66;
	case VIDEO_ASPECT_RATIO_2_76: return 2.76;
	default: return 0.0;
	}
}

static QRect ClipRectAwayFromSoundtrack(const QRect &rect, int soundLeft, int soundRight)
{
	if(rect.width() < 2 || soundRight <= soundLeft + 2)
		return rect;
	const int left = std::min(soundLeft, soundRight);
	const int right = std::max(soundLeft, soundRight);
	if(rect.right() < left || rect.left() > right)
		return rect;
	const QRect leftPart(rect.left(), rect.top(), std::max(0, left - rect.left()), rect.height());
	const QRect rightPart(right + 1, rect.top(), std::max(0, rect.right() - right), rect.height());
	if(rightPart.width() >= leftPart.width() && rightPart.width() >= 2)
		return rightPart;
	if(leftPart.width() >= 2)
		return leftPart;
	return rect;
}

QRect MainWindow::SharedPictureRect() const
{
	if(!ui || !scan.inFile.IsReady())
		return QRect();
	const int srcW = std::max(1, static_cast<int>(scan.inFile.Width()));
	const int srcH = std::max(1, static_cast<int>(scan.inFile.Height()));
	if(!framesnedeWindow.isNull())
	{
		const QRect crop = framesnedeWindow->cropPixelRect();
		if(crop.width() >= 8 && crop.height() >= 8
				&& crop.right() < srcW + 8 && crop.bottom() < srcH + 8)
			return crop.intersected(QRect(0, 0, srcW, srcH));
	}

	int left = std::min(ui->leftPixSpinBox->value(), ui->rightPixSpinBox->value());
	int right = std::max(ui->leftPixSpinBox->value(), ui->rightPixSpinBox->value());
	const int soundLeft = std::min(ui->leftSpinBox->value(), ui->rightSpinBox->value());
	const int soundRight = std::max(ui->leftSpinBox->value(), ui->rightSpinBox->value());
	if(right - left < srcW / 5)
	{
		left = 0;
		right = srcW - 1;
		if(soundRight > soundLeft + 2)
		{
			if((soundLeft + soundRight) / 2 < srcW / 2)
				left = std::min(srcW - 2, soundRight + 1);
			else
				right = std::max(1, soundLeft - 1);
		}
	}
	left = std::max(0, std::min(srcW - 2, left));
	right = std::max(left + 1, std::min(srcW - 1, right));

	const int top = static_cast<int>(ui->videoFrameTopSlider->value() / 1000.0 * srcH + 0.5);
	const int bottom = static_cast<int>((1.0 - ui->videoFrameBottomSlider->value() / 1000.0) * srcH + 0.5);
	const int y1 = std::max(0, std::min(srcH - 2, std::min(top, bottom)));
	const int y2 = std::max(y1 + 1, std::min(srcH - 1, std::max(top, bottom)));
	return QRect(left, y1, right - left + 1, y2 - y1 + 1);
}

QSize MainWindow::SharedPictureSize() const
{
	const QRect rect = SharedPictureRect();
	if(rect.width() < 2 || rect.height() < 2)
		return QSize();
	return rect.size();
}

void MainWindow::ApplySharedPictureSize(int width, int height)
{
	if(frameSizeSyncLock || !ui || !scan.inFile.IsReady())
		return;
	const int srcW = std::max(1, static_cast<int>(scan.inFile.Width()));
	const int srcH = std::max(1, static_cast<int>(scan.inFile.Height()));
	width = std::max(8, std::min(srcW, width));
	height = std::max(8, std::min(srcH, height));
	if(width % 2)
		--width;
	if(height % 2)
		--height;
	if(width < 8 || height < 8)
		return;

	QRect place = SharedPictureRect();
	int left = place.isValid() ? place.left() : 0;
	int top = place.isValid() ? place.top() : 0;
	const int soundLeft = std::min(ui->leftSpinBox->value(), ui->rightSpinBox->value());
	const int soundRight = std::max(ui->leftSpinBox->value(), ui->rightSpinBox->value());
	int picLeft = 0;
	int picRight = srcW;
	if(soundRight > soundLeft + 2)
	{
		if((soundLeft + soundRight) / 2 < srcW / 2)
			picLeft = std::min(srcW - 8, soundRight + 1);
		else
			picRight = std::max(8, soundLeft);
	}
	if(left < picLeft)
		left = picLeft;
	if(left + width > picRight)
		left = std::max(picLeft, picRight - width);
	if(left + width > srcW)
		left = std::max(0, srcW - width);
	if(top + height > srcH)
		top = std::max(0, srcH - height);

	frameSizeSyncLock = true;
	{
		QSignalBlocker b1(ui->leftPixSpinBox);
		QSignalBlocker b2(ui->rightPixSpinBox);
		QSignalBlocker b3(ui->leftPixSlider);
		QSignalBlocker b4(ui->rightPixSlider);
		QSignalBlocker b5(ui->videoFrameTopSlider);
		QSignalBlocker b6(ui->videoFrameBottomSlider);
		ui->leftPixSpinBox->setValue(left);
		ui->leftPixSlider->setValue(left);
		ui->rightPixSpinBox->setValue(left + width - 1);
		ui->rightPixSlider->setValue(left + width - 1);
		const int topTick = std::max(0, std::min(1000, static_cast<int>(top * 1000.0 / srcH + 0.5)));
		const int bottomTick = std::max(0, std::min(1000,
				static_cast<int>((srcH - (top + height)) * 1000.0 / srcH + 0.5)));
		ui->videoFrameTopSlider->setValue(topTick);
		ui->videoFrameBottomSlider->setValue(bottomTick);
	}
	UpdateVideoCropLabels();
	GPU_Params_Update(1);
	if(!framesnedeWindow.isNull())
		framesnedeWindow->setCropPixelSize(width, height);
	frameSizeSyncLock = false;
	RefreshExtractSettingsSummary();
}

void MainWindow::PushSharedPictureSizeToCrop()
{
	if(frameSizeSyncLock || framesnedeWindow.isNull())
		return;
	if(!ui || !scan.inFile.IsReady())
		return;
	const int left = std::min(ui->leftPixSpinBox->value(), ui->rightPixSpinBox->value());
	const int right = std::max(ui->leftPixSpinBox->value(), ui->rightPixSpinBox->value());
	const int srcH = std::max(1, static_cast<int>(scan.inFile.Height()));
	const int top = static_cast<int>(ui->videoFrameTopSlider->value() / 1000.0 * srcH + 0.5);
	const int bottom = static_cast<int>((1.0 - ui->videoFrameBottomSlider->value() / 1000.0) * srcH + 0.5);
	const int width = right - left + 1;
	const int height = std::abs(bottom - top);
	if(width < 8 || height < 8)
		return;
	frameSizeSyncLock = true;
	framesnedeWindow->setCropPixelSize(width, height);
	frameSizeSyncLock = false;
}

void MainWindow::ApplyExportFormatToPicture()
{
	if(!scan.inFile.IsReady())
		return;
	const int srcW = std::max(1, static_cast<int>(scan.inFile.Width()));
	const int srcH = std::max(1, static_cast<int>(scan.inFile.Height()));
	QSize size = SharedPictureSize();
	int width = size.width();
	int height = size.height();
	const QSize resolution = VideoResolutionSizeForMode(videoResolutionMode);
	const double aspect = VideoAspectRatioValueForMode(videoAspectRatioMode);
	if(resolution.width() > 0 && resolution.height() > 0)
	{
		width = resolution.width();
		height = resolution.height();
		if(width > srcW)
		{
			height = std::max(8, static_cast<int>(height * (srcW / double(width)) + 0.5));
			width = srcW;
		}
		if(height > srcH)
		{
			width = std::max(8, static_cast<int>(width * (srcH / double(height)) + 0.5));
			height = srcH;
		}
	}
	else if(aspect > 0.0 && width >= 8)
	{
		height = std::max(8, static_cast<int>(width / aspect + 0.5));
		if(height > srcH)
		{
			height = srcH;
			width = std::max(8, static_cast<int>(height * aspect + 0.5));
		}
	}
	else
		return;
	ApplySharedPictureSize(width, height);
}

QRect MainWindow::ExportPictureRect(const FrameTexture *frame) const
{
	if(!frame || frame->width <= 1 || frame->height <= 1 || !ui)
		return QRect();
	QRect rect = SharedPictureRect();
	if(!framesnedeWindow.isNull())
	{
		const QRect crop = framesnedeWindow->cropPixelRect();
		if(crop.width() >= 8 && crop.height() >= 8)
			rect = crop;
	}
	rect = rect.intersected(QRect(0, 0, frame->width, frame->height));
	const int soundLeft = frame_window ?
			std::min(static_cast<int>(frame_window->bounds[0]), static_cast<int>(frame_window->bounds[1])) :
			std::min(ui->leftSpinBox->value(), ui->rightSpinBox->value());
	const int soundRight = frame_window ?
			std::max(static_cast<int>(frame_window->bounds[0]), static_cast<int>(frame_window->bounds[1])) :
			std::max(ui->leftSpinBox->value(), ui->rightSpinBox->value());
	rect = ClipRectAwayFromSoundtrack(rect, soundLeft, soundRight);
	rect = rect.intersected(QRect(0, 0, frame->width, frame->height));
	int w = rect.width();
	int h = rect.height();
	if(w % 2)
		--w;
	if(h % 2)
		--h;
	if(w < 2 || h < 2)
		return QRect();
	return QRect(rect.x(), rect.y(), w, h);
}

void MainWindow::UseCropOutputAsSource(const QString &folder)
{
	const QDir dir(folder);
	if(!dir.exists())
		return;
	const QStringList names = dir.entryList(
			QStringList() << "*.png" << "*.tif" << "*.tiff" << "*.jpg" << "*.jpeg" << "*.dpx",
			QDir::Files,
			QDir::Name);
	if(names.isEmpty())
		return;
	const QString first = dir.absoluteFilePath(names.first());
	const QString current = QString::fromUtf8(scan.inFile.GetFileName().c_str());
	if(!current.isEmpty() && QFileInfo(current).absolutePath() == dir.absolutePath())
		return;
	NewSource(first, SOURCE_UNKNOWN);
}

void MainWindow::SaveSharedAeoProject(const QString &name)
{
	if(framesnedeWindow.isNull())
		return;
	const QString folder = framesnedeWindow->projectFolder();
	const QString clean = name.trimmed();
	if(folder.isEmpty() || clean.isEmpty())
		return;
	const QString path = QDir(folder).filePath(clean + ".aeo");
	QFile file(path);
	if(!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
		return;
	QTextStream out(&file);
	saveproject(out);
	file.close();
	currentProjectFile = QFileInfo(path).absoluteFilePath();
	prevProjectDir = QFileInfo(path).absolutePath();
	framesnedeWindow->setLinkedAeoProject(currentProjectFile);
}

void MainWindow::BindFrameSnedeLink()
{
	if(framesnedeWindow.isNull())
		return;
	framesnedeWindow->setOpenAeoHandler([this](const QString &path) {
		OpenLinkedAeoProject(path);
	});
	framesnedeWindow->setRememberLinkHandler([this](const QString &name) {
		WriteFrameSnedeLink(name);
	});
	framesnedeWindow->setAeoSettingsHandlers(
			[this]() { return SerializeCurrentSettings(); },
			[this](const QString &settings) { ApplySharedAeoSettings(settings); });
	framesnedeWindow->setSharedTitleHandler([this](const QString &name) {
		ShowSharedProjectName(name);
	});
	framesnedeWindow->setSharedNameHandler([this](const QString &name) {
		ShowSharedProjectName(name);
		SaveSharedAeoProject(name);
	});
	framesnedeWindow->setOutputReadyHandler([this](const QString &folder) {
		UseCropOutputAsSource(folder);
	});
	framesnedeWindow->setCropSizeHandler([this](int width, int height) {
		if(frameSizeSyncLock)
			return;
		ApplySharedPictureSize(width, height);
	});
	const QSize cropSize = framesnedeWindow->cropPixelSize();
	if(cropSize.width() >= 8 && cropSize.height() >= 8)
		ApplySharedPictureSize(cropSize.width(), cropSize.height());
	else
		PushSharedPictureSizeToCrop();
	if(!currentProjectFile.isEmpty())
		framesnedeWindow->setLinkedAeoProject(currentProjectFile);
}

void MainWindow::InstallFrameSnedeProjectMenu()
{
	ui->menuFrameSnede->addSeparator();
	frameNewAction = ui->menuFrameSnede->addAction(tr("Nieuw project"));
	frameSaveAction = ui->menuFrameSnede->addAction(tr("Bewaar project"));
	frameOpenAction = ui->menuFrameSnede->addAction(tr("Open project"));
	frameCloseAction = ui->menuFrameSnede->addAction(tr("Close project"));
	QAction *fresh = frameNewAction;
	QAction *save = frameSaveAction;
	QAction *open = frameOpenAction;
	QAction *close = frameCloseAction;
	connect(fresh, &QAction::triggered, this, [this]() {
		FrameSnedeWindow *window = EnsureFrameSnede();
		if(!window)
			return;
		window->showProjectPage();
		window->newProject();
	});
	connect(save, &QAction::triggered, this, [this]() {
		FrameSnedeWindow *window = EnsureFrameSnede();
		if(!window)
			return;
		window->showProjectPage();
		window->saveLinkedProject();
	});
	connect(open, &QAction::triggered, this, [this]() {
		FrameSnedeWindow *window = EnsureFrameSnede();
		if(window)
			window->showProjectPage();
	});
	connect(close, &QAction::triggered, this, [this]() {
		FrameSnedeWindow *window = EnsureFrameSnede();
		if(window)
			window->closeLinkedProject();
	});
}

void MainWindow::installLanguageChoice()
{
	if(!appTabs || languageButton)
		return;
	QWidget *corner = new QWidget(appTabs);
	QHBoxLayout *cornerLayout = new QHBoxLayout(corner);
	cornerLayout->setContentsMargins(0, 6, 8, 8);
	cornerLayout->setSpacing(8);
	helpBox = new QCheckBox(tr("Help"), corner);
	helpBox->setObjectName("helpBox");
	helpBox->setChecked(ButtonHelp::enabled());
	helpBox->setToolTip(tr("Toon een korte uitleg als je de muis op een knop houdt."));
	languageButton = new QPushButton(QStringLiteral("Select language"), corner);
	languageButton->setObjectName("languageButton");
	languageButton->setMinimumWidth(
			languageButton->fontMetrics().horizontalAdvance(languageButton->text()) + 28);
	aeoEtaLabel = new QLabel(tr("Resterende tijd: -"), corner);
	aeoEtaLabel->setObjectName("aeoEtaLabel");
	aeoEtaLabel->setAlignment(Qt::AlignCenter);
	cornerLayout->addWidget(aeoEtaLabel);
	cornerLayout->addWidget(helpBox);
	cornerLayout->addWidget(languageButton);
	appTabs->setCornerWidget(corner, Qt::TopRightCorner);
	paintAeoEta();
	attachCropStatus();
	QTimer::singleShot(0, this, [this]() {
		if(QWidget *shown = appTabs ? appTabs->cornerWidget(Qt::TopRightCorner) : 0)
			shown->show();
		attachCropStatus();
	});
	connect(helpBox, &QCheckBox::toggled, this, [](bool on) {
		ButtonHelp::setEnabled(on);
	});
	connect(languageButton, &QPushButton::clicked, this, [this]() {
		openLanguageSettings();
	});
}

void MainWindow::openLanguageSettings()
{
	QDialog dialog(this);
	dialog.setWindowTitle(tr("Language"));
	QVBoxLayout *layout = new QVBoxLayout(&dialog);
	QComboBox *choice = new QComboBox(&dialog);
	choice->addItem(QString("English"), QString("en"));
	choice->addItem(QString("Nederlands"), QString("nl"));
	const int index = choice->findData(AppLanguage::code());
	choice->setCurrentIndex(index < 0 ? 0 : index);
	layout->addWidget(choice);
	QDialogButtonBox *buttons = new QDialogButtonBox(QDialogButtonBox::Ok, &dialog);
	layout->addWidget(buttons);
	connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
	if(dialog.exec() == QDialog::Accepted)
		AppLanguage::setCode(choice->itemData(choice->currentIndex()).toString());
}

void MainWindow::applyShortcuts()
{
	if(aeoTabKey)
		aeoTabKey->setKey(AppShortcuts::sequence("aeo-tab"));
	if(cropTabKey)
		cropTabKey->setKey(AppShortcuts::sequence("crop-tab"));
	if(extractShortcut)
		extractShortcut->setKey(AppShortcuts::sequence("extract"));
	if(testRunShortcut)
		testRunShortcut->setKey(AppShortcuts::sequence("test-run"));
	if(enqueueShortcut)
		enqueueShortcut->setKey(AppShortcuts::sequence("enqueue"));
	if(lastSettingsShortcut)
		lastSettingsShortcut->setKey(AppShortcuts::sequence("last-settings"));
	if(ui)
	{
		ui->actionOpen_Source->setShortcut(AppShortcuts::sequence("new-project"));
		ui->actionLoad_Settings->setShortcut(AppShortcuts::sequence("open-project"));
		ui->actionSave_Settings->setShortcut(AppShortcuts::sequence("save-project"));
		ui->actionQuit->setShortcut(AppShortcuts::sequence("quit"));
		ui->actionWaveform_Zoom->setShortcut(AppShortcuts::sequence("waveform-zoom"));
		ui->actionShow_Overlap->setShortcut(AppShortcuts::sequence("show-overlap"));
		ui->actionShow_Soundtrack_Only->setShortcut(AppShortcuts::sequence("soundtrack-only"));
	}
	if(!framesnedeWindow.isNull())
		framesnedeWindow->applyShortcuts();
}

void MainWindow::attachCropStatus()
{
	if(!appTabs)
		return;
	QWidget *corner = appTabs->cornerWidget(Qt::TopRightCorner);
	const bool crop = appTabs->currentWidget() == framesnedePage;
	if(!framesnedeWindow.isNull() && corner)
	{
		QWidget *strip = framesnedeWindow->statusStrip();
		if(strip && cropDetached)
			framesnedeWindow->keepStatusInWindow();
		else if(strip)
		{
			QHBoxLayout *cornerLayout = qobject_cast<QHBoxLayout *>(corner->layout());
			if(cornerLayout && cornerLayout->indexOf(strip) < 0)
				cornerLayout->insertWidget(0, strip, 1, Qt::AlignVCenter);
			strip->setVisible(crop);
			if(crop)
				framesnedeWindow->fitStatusToTabBar(60);
		}
	}
	if(aeoEtaLabel)
	{
		aeoEtaLabel->setVisible(!crop || cropDetached || framesnedeWindow.isNull());
		paintAeoEta();
	}
	if(corner)
		corner->show();
	fitAppTabBarToEta();
}

void MainWindow::fitAppTabBarToEta()
{
	if(!appTabs || !appTabs->tabBar())
		return;
	QLabel *label = aeoEtaLabel;
	const bool crop = appTabs->currentWidget() == framesnedePage;
	if(crop && !cropDetached && !framesnedeWindow.isNull() && framesnedeWindow->topEtaLabel())
		label = framesnedeWindow->topEtaLabel();
	int need = 56;
	if(label)
	{
		label->ensurePolished();
		need = qMax(need, label->sizeHint().height());
		need = qMax(need, label->minimumSizeHint().height());
		QFont font = label->font();
		font.setBold(true);
		const int basePoint = label->property("appFontBasePt").toInt();
		if(basePoint > font.pointSize())
			font.setPointSize(basePoint);
		need = qMax(need, QFontMetrics(font).height() + 18);
	}
	const int bar = need + 24;
	QTabBar *tabBar = appTabs->tabBar();
	tabBar->setMinimumHeight(bar);
	tabBar->setStyleSheet(QString(
			"QTabBar::tab { font-size: 14px; min-height: %1px; "
			"min-width: 200px; padding: 6px 24px; }").arg(need + 8));
	tabBar->updateGeometry();
	if(QWidget *corner = appTabs->cornerWidget(Qt::TopRightCorner))
	{
		corner->setMinimumHeight(bar);
		corner->updateGeometry();
	}
	if(crop && !cropDetached && !framesnedeWindow.isNull())
		framesnedeWindow->fitStatusToTabBar(bar);
	appTabs->updateGeometry();
}

void MainWindow::paintAeoEta()
{
	if(!aeoEtaLabel)
		return;
	static bool painting = false;
	if(painting)
		return;
	painting = true;
	struct PaintGuard
	{
		bool &flag;
		~PaintGuard() { flag = false; }
	} paintGuard{painting};
	QSettings settings;
	settings.beginGroup("ui");
	const bool dark = settings.value("theme", "light").toString().toLower() == "dark";
	settings.endGroup();
	const QString ink = dark ? QString("#ffd24a") : QString("#9a5b00");
	const QStringList samples = QStringList()
			<< aeoEtaLabel->text()
			<< tr("Resterende tijd: -")
			<< tr("Resterende tijd: berekenen...")
			<< tr("Resterende tijd: minder dan een seconde")
			<< tr("Resterende tijd: nog 00:00:00");
	int available = 0;
	if(appTabs)
	{
		int tabsWidth = 420;
		if(QTabBar *tabBar = appTabs->tabBar())
			tabsWidth = qMax(tabsWidth, tabBar->sizeHint().width());
		int controls = 24;
		if(helpBox)
			controls += helpBox->sizeHint().width() + 8;
		if(languageButton)
			controls += languageButton->sizeHint().width() + 8;
		available = appTabs->width() - tabsWidth - controls;
	}
	int pointSize = 28;
	int textWidth = 0;
	while(true)
	{
		QFont measure = aeoEtaLabel->font();
		measure.setBold(true);
		measure.setPointSize(pointSize);
		QFontMetrics metrics(measure);
		textWidth = 0;
		for(const QString &sample : samples)
			textWidth = qMax(textWidth, metrics.horizontalAdvance(sample));
		if(pointSize <= 12 || available < 160 || textWidth + 28 <= available)
			break;
		--pointSize;
	}
	QFont font = aeoEtaLabel->font();
	font.setBold(true);
	font.setPointSize(pointSize);
	aeoEtaLabel->setFont(font);
	aeoEtaLabel->setProperty("appFontBasePt", pointSize);
	aeoEtaLabel->setProperty("appFontBasePx", false);
	const QString style = QString(
			"QLabel { background: transparent; color: %1; font-weight: 800;"
			" font-size: %2pt; padding: 4px 10px; border: 2px solid %1; }")
			.arg(ink)
			.arg(pointSize);
	aeoEtaLabel->setProperty("appFontBaseStyle", style);
	aeoEtaLabel->setStyleSheet(style);
	aeoEtaLabel->setMinimumHeight(qMax(40, pointSize + 28));
	const int wanted = qMax(220, textWidth + 28);
	if(available >= 160)
	{
		aeoEtaLabel->setMinimumWidth(qMin(wanted, available));
		aeoEtaLabel->setMaximumWidth(available);
	}
	else
	{
		aeoEtaLabel->setMinimumWidth(wanted);
		aeoEtaLabel->setMaximumWidth(QWIDGETSIZE_MAX);
	}
	aeoEtaLabel->setSizePolicy(QSizePolicy::Minimum, QSizePolicy::Preferred);
	aeoEtaLabel->updateGeometry();
	fitAppTabBarToEta();
}

void MainWindow::setAeoEta(const QString &text)
{
	if(!aeoEtaLabel)
		return;
	aeoEtaLabel->setText(text);
	paintAeoEta();
	attachCropStatus();
	aeoEtaLabel->repaint();
}

void MainWindow::clearAeoEta()
{
	if(queueBatchRunning)
		return;
	setAeoEta(tr("Resterende tijd: -"));
}

void MainWindow::retranslateChrome()
{
	if(sharedProjectName.isEmpty())
		setWindowTitle(tr("Film restoration"));
	else
		setWindowTitle(tr("Film restoration") + " - " + sharedProjectName);
	applyInnerTabLabels();
	if(appTabs && framesnedePage)
	{
		const int aeo = appTabs->indexOf(appTabs->widget(0));
		if(aeo >= 0)
			appTabs->setTabText(0, tr("AEO-Light"));
		const int crop = appTabs->indexOf(framesnedePage);
		if(crop >= 0)
			appTabs->setTabText(crop, tr("Frame crop"));
	}
	if(QLabel *waiting = framesnedePage
			? framesnedePage->findChild<QLabel*>("framesnedeWaiting") : 0)
	{
		if(framesnedeWindow.isNull())
			waiting->setText(tr("FrameSnede wordt geladen wanneer je dit tabblad opent."));
	}
	if(frameNewAction)
		frameNewAction->setText(tr("Nieuw project"));
	if(frameSaveAction)
		frameSaveAction->setText(tr("Bewaar project"));
	if(frameOpenAction)
		frameOpenAction->setText(tr("Open project"));
	if(frameCloseAction)
		frameCloseAction->setText(tr("Close project"));
	if(languageButton)
	{
		languageButton->setText(QStringLiteral("Select language"));
		languageButton->setMinimumWidth(
				languageButton->fontMetrics().horizontalAdvance(languageButton->text()) + 28);
	}
	if(helpBox)
	{
		helpBox->setText(tr("Help"));
		helpBox->setToolTip(tr("Toon een korte uitleg als je de muis op een knop houdt."));
	}
	if(aeoEtaLabel && !extractRunning && !queueBatchRunning)
		aeoEtaLabel->setText(tr("Resterende tijd: -"));
	if(QAction *manual = findChild<QAction *>(QString("manualAction")))
		manual->setText(tr("Handleiding"));
	ButtonHelp::apply(this);
	if(!framesnedeWindow.isNull())
		ButtonHelp::apply(framesnedeWindow);
}

void MainWindow::changeEvent(QEvent *event)
{
	if(event->type() == QEvent::LanguageChange && ui)
	{
		ui->retranslateUi(this);
		retranslateChrome();
		UpdateVideoCropLabels();
		UpdateVideoStabilizationControls();
		UpdateHorizontalPictureStabilizationControls();
		UpdateExtractOutputControls();
		UpdateVideoExportControls();
		UpdateAutoOptimizationControls();
		if(imageBalanceGroupBox)
			imageBalanceGroupBox->setTitle(tr("Witbalans && Rotatie"));
		FitImageProcActionButtons();
		UpdateQueueWidgets();
		ButtonHelp::apply(this);
		FitControlsToFont();
		if(!framesnedeWindow.isNull())
			ButtonHelp::apply(framesnedeWindow);
	}
	QMainWindow::changeEvent(event);
	if(event->type() == QEvent::WindowStateChange && (isMaximized() || isFullScreen())
			&& !PreviewSharesMainWindow())
	{
		QTimer::singleShot(0, this, [this]() {
			PositionPreviewWindowBesideMainWindow();
		});
	}
}

void MainWindow::on_frame_numberSpinBox_editingFinished()
{

}

void MainWindow::on_frameOutSpinBox_valueChanged(int arg1)
{
	ui->frameOutTimeCodeLabel->setText(Compute_Timecode_String(arg1 - this->scan.inFile.FirstFrame()));
}

void MainWindow::InstallExtractFrameKeyboardEntry()
{
	if(!ui)
		return;
	const QList<QSpinBox *> boxes = { ui->frameInSpinBox, ui->frameOutSpinBox };
	for(QSpinBox *box : boxes)
	{
		if(!box)
			continue;
		box->setKeyboardTracking(true);
		box->setFocusPolicy(Qt::StrongFocus);
		if(QLineEdit *edit = box->findChild<QLineEdit *>())
		{
			edit->setReadOnly(false);
			edit->installEventFilter(this);
		}
		connect(box, &QSpinBox::editingFinished,
				this, &MainWindow::ClampExtractFrameRange);
	}
}

void MainWindow::ClampExtractFrameRange()
{
	if(!ui || !ui->frameInSpinBox || !ui->frameOutSpinBox || !scan.inFile.IsReady())
		return;
	const int firstLoaded = int(scan.inFile.FirstFrame());
	const int lastLoaded = int(scan.inFile.LastFrame());
	if(lastLoaded < firstLoaded)
		return;
	ui->frameInSpinBox->setMinimum(firstLoaded);
	ui->frameInSpinBox->setMaximum(lastLoaded);
	ui->frameOutSpinBox->setMinimum(firstLoaded);
	ui->frameOutSpinBox->setMaximum(lastLoaded);
	const int frameIn = std::max(firstLoaded,
			std::min(lastLoaded, ui->frameInSpinBox->value()));
	const int frameOut = std::max(frameIn,
			std::min(lastLoaded, ui->frameOutSpinBox->value()));
	if(ui->frameInSpinBox->value() != frameIn)
		ui->frameInSpinBox->setValue(frameIn);
	if(ui->frameOutSpinBox->value() != frameOut)
		ui->frameOutSpinBox->setValue(frameOut);
	ui->frameInTimeCodeLabel->setText(
			Compute_Timecode_String(frameIn - firstLoaded));
	ui->frameOutTimeCodeLabel->setText(
			Compute_Timecode_String(frameOut - firstLoaded));
}

bool MainWindow::eventFilter(QObject *watched, QEvent *event)
{
	if(event && ui &&
			(event->type() == QEvent::FocusIn ||
			 event->type() == QEvent::MouseButtonRelease))
	{
		QLineEdit *edit = qobject_cast<QLineEdit *>(watched);
		QLineEdit *frameInEdit = ui->frameInSpinBox ?
				ui->frameInSpinBox->findChild<QLineEdit *>() : nullptr;
		QLineEdit *frameOutEdit = ui->frameOutSpinBox ?
				ui->frameOutSpinBox->findChild<QLineEdit *>() : nullptr;
		if(edit && (edit == frameInEdit || edit == frameOutEdit))
		{
			QTimer::singleShot(0, edit, [edit]() {
				if(edit->hasFocus())
					edit->selectAll();
			});
		}
	}
	return QMainWindow::eventFilter(watched, event);
}


void MainWindow::on_enqueueButton_clicked()
{
	if(this->extractQueue.size() >= 5) return; // queue full

	// Ask for output filename
	QString expDir;

	if(this->prevExportDir.isEmpty())
	{
		QSettings settings;
		settings.beginGroup("default-folder");
		expDir = settings.value("export").toString();
		if(expDir.isEmpty())
		{
			expDir = QStandardPaths::writableLocation(
						QStandardPaths::DocumentsLocation);
		}
		settings.endGroup();
	}
	else
	{
		expDir = this->prevExportDir;
	}

	QString filename = QFileDialog::getSaveFileName(
				this,tr("Export audio to"),expDir,"*.wav");
	if(filename.isEmpty()) return;

	this->prevExportDir = QFileInfo(filename).absolutePath();

	ExtractTask task;
	task.output = filename;
	task.source = QString(this->scan.inFile.GetFileName().c_str());
	task.srcFormat = this->scan.inFile.GetFormat();

	qDebug() << task.source;

	task.params = ExtractionParamsFromGUI();
	this->extractQueue.push_back(task);

	UpdateQueueWidgets();
}

void MainWindow::UpdateQueueWidgets(void)
{
	size_t i;
	const bool queueIdle = !queueBatchRunning;

	QLabel *label[5];
	label[0] = ui->queue1Label;
	label[1] = ui->queue2Label;
	label[2] = ui->queue3Label;
	label[3] = ui->queue4Label;
	label[4] = ui->queue5Label;

	QPushButton *btn[5];
	btn[0] = ui->queueDelete1Button;
	btn[1] = ui->queueDelete2Button;
	btn[2] = ui->queueDelete3Button;
	btn[3] = ui->queueDelete4Button;
	btn[4] = ui->queueDelete5Button;

    QPushButton *loadBtn[5];
    loadBtn[0] = ui->queueLoad1Button;
    loadBtn[1] = ui->queueLoad2Button;
    loadBtn[2] = ui->queueLoad3Button;
    loadBtn[3] = ui->queueLoad4Button;
    loadBtn[4] = ui->queueLoad5Button;

    QPushButton *updateBtn[5];
    updateBtn[0] = ui->queueUpdate1Button;
    updateBtn[1] = ui->queueUpdate2Button;
    updateBtn[2] = ui->queueUpdate3Button;
    updateBtn[3] = ui->queueUpdate4Button;
    updateBtn[4] = ui->queueUpdate5Button;

	QPushButton *duplicateBtn[5];
	duplicateBtn[0] = ui->queueDuplicate1Button;
	duplicateBtn[1] = ui->queueDuplicate2Button;
	duplicateBtn[2] = ui->queueDuplicate3Button;
	duplicateBtn[3] = ui->queueDuplicate4Button;
	duplicateBtn[4] = ui->queueDuplicate5Button;

	QPushButton *upBtn[5];
	upBtn[0] = ui->queueUp1Button;
	upBtn[1] = ui->queueUp2Button;
	upBtn[2] = ui->queueUp3Button;
	upBtn[3] = ui->queueUp4Button;
	upBtn[4] = ui->queueUp5Button;

	QPushButton *downBtn[5];
	downBtn[0] = ui->queueDown1Button;
	downBtn[1] = ui->queueDown2Button;
	downBtn[2] = ui->queueDown3Button;
	downBtn[3] = ui->queueDown4Button;
	downBtn[4] = ui->queueDown5Button;

    for(i=0; i<this->extractQueue.size(); ++i)
	{
		label[i]->setText(
				QString("%1-%2 %3").
				arg(extractQueue[i].params.frameIn).
				arg(extractQueue[i].params.frameOut).
				arg(QFileInfo(extractQueue[i].source).fileName()));
		label[i]->setEnabled(true);
		btn[i]->setEnabled(queueIdle);
        loadBtn[i]->setEnabled(queueIdle);
        updateBtn[i]->setEnabled(queueIdle);
		duplicateBtn[i]->setEnabled(
				queueIdle && this->extractQueue.size() < 5);
		upBtn[i]->setEnabled(queueIdle && i > 0);
		downBtn[i]->setEnabled(
				queueIdle && i + 1 < this->extractQueue.size());
	}
	ui->queueExtractButton->setEnabled(queueIdle && i > 0);
	for(i=this->extractQueue.size(); i<5; ++i)
	{
		label[i]->setText("Not Set");
		label[i]->setEnabled(false);
		btn[i]->setEnabled(false);
        loadBtn[i]->setEnabled(false);
        updateBtn[i]->setEnabled(false);
		duplicateBtn[i]->setEnabled(false);
		upBtn[i]->setEnabled(false);
		downBtn[i]->setEnabled(false);
    }
	ui->queueStopAfterCurrentCheckBox->setEnabled(
			queueIdle && !this->extractQueue.empty());
	ui->queueRetryFailedButton->setEnabled(
			queueIdle && !failedQueueItems.empty());
	ui->queueImportVFBClipsButton->setEnabled(queueIdle);
	ui->queueSavePresetButton->setEnabled(queueIdle);
	ui->queueLoadPresetButton->setEnabled(queueIdle);
	ui->queueDeletePresetButton->setEnabled(queueIdle);
	ui->queuePauseResumeButton->setEnabled(queueBatchRunning);
	ui->queueSkipCurrentButton->setEnabled(queueBatchRunning);
	ui->queuePauseResumeButton->setText(
			queueBatchPaused ?
					tr("Resume Batch") :
					tr("Pause Batch"));
}


void MainWindow::on_queueDelete1Button_clicked()
{
	if(this->extractQueue.size() < 1) return;
	this->extractQueue.erase(extractQueue.begin());
	UpdateQueueWidgets();
}

void MainWindow::on_queueDelete2Button_clicked()
{
	if(this->extractQueue.size() < 2) return;
	this->extractQueue.erase(extractQueue.begin()+1);
	UpdateQueueWidgets();
}

void MainWindow::on_queueDelete3Button_clicked()
{
	if(this->extractQueue.size() < 3) return;
	this->extractQueue.erase(extractQueue.begin()+2);
	UpdateQueueWidgets();
}

void MainWindow::on_queueDelete4Button_clicked()
{
	if(this->extractQueue.size() < 4) return;
	this->extractQueue.erase(extractQueue.begin()+3);
	UpdateQueueWidgets();
}

void MainWindow::on_queueDelete5Button_clicked()
{
	if(this->extractQueue.size() < 5) return;
	this->extractQueue.erase(extractQueue.begin()+4);
	UpdateQueueWidgets();
}

void MainWindow::QueueLoadSettings(size_t idx)
{
    if(extractQueue.size() <= idx) return;
    if(extractQueue.at(idx).source != QString(scan.inFile.GetFileName().c_str()))
    {
        int ret = QMessageBox::question(
            this, tr("Source Differs"),
            tr("This queue item is for a different source.\n")+
               extractQueue.at(idx).source,
            QMessageBox::Ok | QMessageBox::Cancel,
            QMessageBox::Ok);
        if(ret == QMessageBox::Cancel) return;
    }
    ExtractionParametersToGUI(extractQueue.at(idx).params);
    ui->frame_numberSpinBox->setValue(extractQueue.at(idx).params.frameIn);
}

void MainWindow::QueueUpdateSettings(size_t idx)
{
    if(extractQueue.size() <= idx) return;
    if(extractQueue.at(idx).source != QString(scan.inFile.GetFileName().c_str()))
    {
        int ret = QMessageBox::question(
            this, tr("Source Differs"),
            tr("This queue item is for a different source.\n")+
                extractQueue.at(idx).source,
            QMessageBox::Ok | QMessageBox::Cancel,
            QMessageBox::Ok);
        if(ret == QMessageBox::Cancel) return;
    }
    ExtractedSound params = ExtractionParamsFromGUI();
    ExtractTask task = extractQueue.at(idx);
    task.params = params;
    extractQueue.at(idx) = task;
}

void MainWindow::QueueDuplicateSettings(size_t idx)
{
	if(extractQueue.size() <= idx) return;
	if(extractQueue.size() >= 5)
	{
		QMessageBox::information(
				this,
				tr("Queue vol"),
				tr("De queue bevat al 5 items. Verwijder eerst een item om te dupliceren."));
		return;
	}
	extractQueue.insert(extractQueue.begin() + idx + 1, extractQueue.at(idx));
	UpdateQueueWidgets();
}

void MainWindow::QueueMoveSettingsUp(size_t idx)
{
	if(idx == 0 || extractQueue.size() <= idx) return;
	std::swap(extractQueue[idx - 1], extractQueue[idx]);
	UpdateQueueWidgets();
}

void MainWindow::QueueMoveSettingsDown(size_t idx)
{
	if(extractQueue.size() <= idx + 1) return;
	std::swap(extractQueue[idx], extractQueue[idx + 1]);
	UpdateQueueWidgets();
}

void MainWindow::QueueImportVFB()
{
    if(this->extractQueue.size() >= 5) return; // queue full

    int nSlots = 5 - this->extractQueue.size();

    static QString prevDir = "";
    QString srcDir;
    QString expDir;

    if(this->prevExportDir.isEmpty())
    {
        QSettings settings;
        settings.beginGroup("default-folder");
        expDir = settings.value("export").toString();
        if(expDir.isEmpty())
        {
            expDir = QStandardPaths::writableLocation(
                QStandardPaths::DocumentsLocation);
        }
        settings.endGroup();
    }
    else
    {
        expDir = this->prevExportDir;
    }

    if(prevDir.isEmpty())
    {
        QSettings settings;
        settings.beginGroup("default-folder");
        srcDir = settings.value("source").toString();
        if(srcDir.isEmpty())
        {
            QStringList l;
            l = QStandardPaths::standardLocations(
                QStandardPaths::DocumentsLocation);
            if(l.size()) srcDir = l.at(0);
            else srcDir = "/";
        }
        settings.endGroup();
    }
    else
    {
        srcDir = prevDir;
    }

    QString xmlFilename = QFileDialog::getOpenFileName(
        this,
        tr("Virtual Film Bench Exported Clips"),
        srcDir,
        "VFB Export (*.xml)");

    if(xmlFilename.isEmpty()) return;

    prevDir = QFileInfo(xmlFilename).absolutePath();

    QFile xmlFile(xmlFilename);
    if(!xmlFile.open(QFile::ReadOnly | QFile::Text))
    {
        QMessageBox msgError;
        msgError.setText(
            QString("Cannot open file %1").arg(xmlFilename));
        msgError.setIcon(QMessageBox::Critical);
        msgError.setWindowTitle("Error opening XML file");
        msgError.exec();
        return;
    }

    QDomDocument xmlBOM;
    // Set data into the QDomDocument for processing
    QString parseErrorMessage;
    int parseErrorLine(0);
    int parseErrorColumn(0);
    bool parseOk = xmlBOM.setContent(&xmlFile, &parseErrorMessage,
                                     &parseErrorLine, &parseErrorColumn);
    xmlFile.close();

    // nb: the 6.5 docs say casting to bool returns true if there is an
    // error and false otherwise, but the opposite is the case.
    if(!parseOk)
    {
        QMessageBox msgError;
        msgError.setText(
            QString("Error reading XML file, line %1, column %2<br/>%3")
                .arg(parseErrorLine)
                .arg(parseErrorColumn)
                .arg(parseErrorMessage.toHtmlEscaped()));
        msgError.setIcon(QMessageBox::Critical);
        msgError.setWindowTitle("Error reading XML file");
        msgError.exec();
        return;
    }

    QDomElement root = xmlBOM.documentElement();
    QDomElement element;
    QDomElement attr;

    uint32_t start(0);
    uint32_t end(0);
    bool isClip;
    QString tagName;
    QString clipType;

    struct ClipSetting {
        uint32_t start;
        uint32_t end;
        QString label;
    } clip;

    QList<ClipSetting> clipList;

    for(element = root.firstChildElement();
         !element.isNull();
         element = element.nextSiblingElement())
    {
        if(element.tagName() != "event") continue;

        start = end = 0;
        isClip = false;
        clipType = QString();

        // loop over the attributes of this event to find clip params
        for(attr = element.firstChildElement();
             !attr.isNull();
             attr = attr.nextSiblingElement())
        {
            tagName = attr.tagName();

            if(tagName=="location_absolute_in")
            {
                start = attr.firstChild().toText().data().toULong();
            }
            else if(tagName=="location_absolute_out")
            {
                end = attr.firstChild().toText().data().toULong();
            }
            else if(tagName.compare("clip", Qt::CaseInsensitive) == 0)
            {
                isClip = true;
                clipType = attr.firstChild().toText().data();
            }
            else if (tagName=="event_type")
            {
                if(attr.firstChild().toText().data().
                    compare("clip", Qt::CaseInsensitive) == 0)
                {
                    isClip = true;
                }
            }
            else if(tagName.compare("clipType", Qt::CaseInsensitive) == 0)
            {
                clipType = attr.firstChild().toText().data();
            }
        }

        if(isClip)
        {
            clip.start = start;
            clip.end = end;
            clip.label = clipType;
            clipList.append(ClipSetting(clip));
        }
    }

    if(clipList.isEmpty())
    {
        QMessageBox msgError;
        msgError.setText(QString("No 'Clip' event types found"));
        msgError.setIcon(QMessageBox::Information);
        msgError.setWindowTitle("No clips found");
        msgError.exec();
        return;
    }

    ExtractedSound params = ExtractionParamsFromGUI();

    if(clipList.size() > 1 && nSlots > 1)
    {
        QMessageBox msg(this);

        if(clipList.size() <= nSlots)
        {
            msg.setText(QString("%1 clips found.\n"
                        "Do you wish to name the output files "
                        "individually or use a base name plus a count?").
                    arg(clipList.size()));
        }
        else
        {
            msg.setText(QString("%1 clips found, first %2 will be used.\n"
                        "Do you wish to name the output files "
                        "individually or use a base name plus a count?").
                    arg(clipList.size()).arg(nSlots));
            while(clipList.size() > nSlots) clipList.removeLast();
        }

        msg.setWindowTitle("Multiple clips found");
        QPushButton *indButton = new QPushButton("Individually");
        msg.addButton(indButton, QMessageBox::AcceptRole);
        QPushButton *baseButton = new QPushButton("Base with Count");
        msg.addButton(baseButton, QMessageBox::AcceptRole);
        msg.addButton(QMessageBox::Cancel);

        msg.exec();

        if(msg.clickedButton() == baseButton)
        {
            QString filename = QFileDialog::getSaveFileName(
                this,
                tr("Export audio file basename"),
                expDir,"*.wav");
            if(filename.isEmpty()) return;

            QString base = QFileInfo(filename).completeBaseName();
            QString path = QFileInfo(filename).path();
            QString ext = QFileInfo(filename).suffix();

            filename = path + "/" + base + "-%1." + ext;

            for(int i=0; i<clipList.size(); i++)
            {
                clip = clipList.at(i);

                ExtractTask task;
                task.output = filename.arg(i);
                task.source = QString(this->scan.inFile.GetFileName().c_str());
                task.srcFormat = this->scan.inFile.GetFormat();
                task.params = params;
                task.params.frameIn = clip.start;
                task.params.frameOut = clip.end;
                this->extractQueue.push_back(task);
            }
            UpdateQueueWidgets();
            return;
        }
        else if(msg.clickedButton() != indButton) return;

        // individually: fall through to loop below
    }

    // At this point, either:
    // nSlots is 1,
    // clipSize is 1,
    // or user selected to name each output file individually.

    if(nSlots == 1 && clipList.size() > 1)
    {
        QMessageBox::StandardButton btn =
            QMessageBox::information(this, "Multiple Clips Found",
                QString("%1 clips found, first 1 will be used.\n").
                    arg(clipList.size()),
            QMessageBox::Cancel | QMessageBox::Ok,
            QMessageBox::Ok);
        if(btn != QMessageBox::Ok) return;

        while(clipList.size() > 1) clipList.removeLast();
    }

    QList<ExtractTask> taskList;
    for(int i=0; i<clipList.size(); i++)
    {
        clip = clipList.at(i);
        QString filename = QFileDialog::getSaveFileName(
            this,
            tr("Clip (%1 to %2): Export audio to").
                arg(clip.start).arg(clip.end),
            expDir,"*.wav");
        if(filename.isEmpty()) return;

        this->prevExportDir = QFileInfo(filename).absolutePath();

        ExtractTask task;
        task.output = filename;
        task.source = QString(this->scan.inFile.GetFileName().c_str());
        task.srcFormat = this->scan.inFile.GetFormat();
        task.params = ExtractionParamsFromGUI();
        task.params.frameIn = clip.start;
        task.params.frameOut = clip.end;

        taskList.append(task);
    }

    for(auto &task : taskList) this->extractQueue.push_back(task);

    UpdateQueueWidgets();
}

void MainWindow::on_queueExtractButton_clicked()
{
	if(queueBatchRunning)
	{
		QMessageBox::information(
				this,
				tr("Batch bezig"),
				tr("Er is al een batch bezig. Wacht tot die klaar is."));
		return;
	}

	if(this->extractQueue.empty())
	{
		ui->queueBatchStatusLabel->setText(
				tr("Batch status: geen items in de queue."));
		return;
	}

	queueBatchRunning = true;
	queueBatchPaused = false;
	queueBatchSkipRequested = false;
	AeoEtaReset etaReset(this);
	setAeoEta(tr("Resterende tijd: berekenen..."));
	UpdateQueueWidgets();
	bool retryFailedAfterDialog = false;

	try
	{
	const bool stopAfterCurrent = ui->queueStopAfterCurrentCheckBox->isChecked();
	failedQueueItems.clear();

	const size_t initialTotal = this->extractQueue.size();
	size_t successCount = 0;
	size_t failedCount = 0;
	size_t skippedCount = 0;
	size_t processedCount = 0;
	QStringList batchItemLines;
	QStringList failedDetailLines;
	QStringList skippedDetailLines;
	std::vector<ExtractTask> skippedQueueItems;
	QMap<QString, int> failureReasonCounts;
	QList<double> itemDurationsSec;
	QElapsedTimer batchTimer;
	batchTimer.start();

	while(!this->extractQueue.empty())
	{
		while(queueBatchPaused)
		{
			ui->queueBatchStatusLabel->setText(
					tr("Batch gepauzeerd: %1/%2 verwerkt. Klik Resume Batch om verder te gaan.")
					.arg(processedCount)
					.arg(initialTotal));
			qApp->processEvents();
		}

		QElapsedTimer itemTimer;
		itemTimer.start();
		ExtractTask task = this->extractQueue.front();
		this->extractQueue.erase(this->extractQueue.begin());
		UpdateQueueWidgets();

		const double elapsedSec = std::max(0.0, batchTimer.elapsed() / 1000.0);
		const int progressPct = int(std::round(
				(100.0 * double(processedCount)) /
				std::max<size_t>(1, initialTotal)));
		QString etaText = "--:--";
		const QString currentSourceName = QFileInfo(task.source).fileName();
		const QString currentRangeText = QString("%1-%2")
				.arg(task.params.frameIn)
				.arg(task.params.frameOut);
		if(processedCount > 0)
		{
			const double avgSecPerItem = elapsedSec / double(processedCount);
			const double remainingSec =
					avgSecPerItem * double(initialTotal - processedCount);
			etaText = FormatEtaSeconds(remainingSec);
		}
		ui->queueBatchStatusLabel->setText(
				tr("Batch bezig: item %1/%2 (%3%) - ETA %4 - %5 [%6]")
				.arg(processedCount + 1)
				.arg(initialTotal)
				.arg(progressPct)
				.arg(etaText)
				.arg(currentSourceName)
				.arg(currentRangeText));
		setAeoEta(processedCount > 0
				? tr("Resterende tijd: nog %1").arg(etaText)
				: tr("Resterende tijd: berekenen..."));
		qApp->processEvents();
		Log() << "Batch start item: "
			  << currentSourceName
			  << " ["
			  << currentRangeText
			  << "]\n";

		bool skippedByUser = false;
		if(queueBatchSkipRequested)
		{
			queueBatchSkipRequested = false;
			this->requestCancel = false;
			skippedByUser = true;
		}

		bool sourceReady = false;
		bool success = false;
		QString outcome = tr("Mislukt");
		QString failureReason;
		if(skippedByUser)
		{
			outcome = tr("Overgeslagen");
			failureReason = tr("Handmatig overgeslagen door gebruiker.");
		}
		else
		{
			sourceReady = this->NewSource(task.source, task.srcFormat);
			if(sourceReady)
			{
				this->ExtractionParametersToGUI(task.params);
				success = this->extractGL(task.output);
				if(success)
					outcome = tr("Gelukt");
				else if(queueBatchSkipRequested)
				{
					outcome = tr("Overgeslagen");
					failureReason = tr("Handmatig overgeslagen door gebruiker.");
					skippedByUser = true;
					queueBatchSkipRequested = false;
					this->requestCancel = false;
				}
				else if(this->requestCancel)
					outcome = tr("Geannuleerd");
				if(!success && !skippedByUser)
				{
					failureReason = this->lastExtractFailureReason.trimmed();
					if(failureReason.isEmpty())
					{
						failureReason = this->requestCancel ?
								tr("Geannuleerd door gebruiker.") :
								tr("Onbekende fout tijdens extractie.");
					}
				}
			}
			else
			{
				outcome = tr("Bron niet geladen");
				failureReason = tr("Bron kon niet geladen worden.");
			}
		}
		const double itemElapsedSec = std::max(0.0, itemTimer.elapsed() / 1000.0);
		itemDurationsSec.append(itemElapsedSec);

		++processedCount;
		QString itemLine = QString("%1 | %2 | frames %3-%4 | %5 | %6s")
				.arg(outcome)
				.arg(QFileInfo(task.source).fileName())
				.arg(task.params.frameIn)
				.arg(task.params.frameOut)
				.arg(QDir::toNativeSeparators(task.output))
				.arg(QString::number(itemElapsedSec, 'f', 2));
		if(!failureReason.isEmpty())
			itemLine += QString(" | %1").arg(failureReason);
		batchItemLines << itemLine;
		Log() << "Batch item: " << itemLine << "\n";
		if(success)
		{
			++successCount;
		}
		else if(skippedByUser)
		{
			++skippedCount;
			skippedQueueItems.push_back(task);
			QString skipLine = QString("%1 | frames %2-%3 | %4 | %5s | %6")
					.arg(QFileInfo(task.source).fileName())
					.arg(task.params.frameIn)
					.arg(task.params.frameOut)
					.arg(QDir::toNativeSeparators(task.output))
					.arg(QString::number(itemElapsedSec, 'f', 2))
					.arg(failureReason.trimmed().isEmpty() ?
							tr("Handmatig overgeslagen door gebruiker.") :
							failureReason.trimmed());
			skippedDetailLines << skipLine;
		}
		else
		{
			++failedCount;
			failedQueueItems.push_back(task);
			QString groupedReason = failureReason.trimmed();
			if(groupedReason.isEmpty())
				groupedReason = tr("Onbekende fout tijdens extractie.");
			failureReasonCounts[groupedReason] =
					failureReasonCounts.value(groupedReason, 0) + 1;
			QString failLine = QString("%1 | frames %2-%3 | %4")
					.arg(QFileInfo(task.source).fileName())
					.arg(task.params.frameIn)
					.arg(task.params.frameOut)
					.arg(QDir::toNativeSeparators(task.output));
			failLine += QString(" | %1s").arg(QString::number(itemElapsedSec, 'f', 2));
			failLine += QString(" | %1").arg(groupedReason);
			failedDetailLines << failLine;
			// If the user explicitly canceled, stop the current batch loop.
			if(this->requestCancel)
				break;
		}
		if(stopAfterCurrent)
			break;
	}

	const size_t pendingCount = this->extractQueue.size();
	const double batchElapsedSec = std::max(0.0, batchTimer.elapsed() / 1000.0);
	const double avgSecPerItem =
			batchElapsedSec / std::max<double>(1.0, double(processedCount));
	const double maxSecPerItem = itemDurationsSec.isEmpty() ?
			0.0 :
			*std::max_element(itemDurationsSec.constBegin(), itemDurationsSec.constEnd());
	const QStringList generatedBatchReports = WriteQueueBatchReport(
			initialTotal,
			successCount,
			failedCount,
			skippedCount,
			pendingCount,
			batchElapsedSec,
			failureReasonCounts,
			itemDurationsSec,
			skippedDetailLines,
			batchItemLines);
	const QString reportSuffix = generatedBatchReports.isEmpty() ?
			QString() :
			tr(" Rapport opgeslagen.");
	QList<QPair<QString, int>> sortedFailureReasons;
	for(auto it = failureReasonCounts.constBegin();
			it != failureReasonCounts.constEnd(); ++it)
	{
		sortedFailureReasons.append(qMakePair(it.key(), it.value()));
	}
	std::sort(
			sortedFailureReasons.begin(),
			sortedFailureReasons.end(),
			[](const QPair<QString, int> &a, const QPair<QString, int> &b)
	{
		if(a.second != b.second)
			return a.second > b.second;
		return a.first.toLower() < b.first.toLower();
	});
	QString topFailureSuffix;
	if(failedCount > 0 && !sortedFailureReasons.isEmpty())
	{
		topFailureSuffix = tr(" Top fout: %1 (%2x).")
				.arg(sortedFailureReasons.first().first)
				.arg(sortedFailureReasons.first().second);
	}
	const QString batchSummaryHeader =
			tr("Batch samenvatting: %1 gelukt, %2 gefaald, %3 overgeslagen, %4 wachtend, duur %5, gem. %6s/item.")
					.arg(successCount)
					.arg(failedCount)
					.arg(skippedCount)
					.arg(pendingCount)
					.arg(FormatEtaSeconds(batchElapsedSec))
					.arg(QString::number(avgSecPerItem, 'f', 2));
	const QString batchDoneStatusLine =
			tr("Batch klaar: %1 gelukt, %2 gefaald, %3 overgeslagen, %4 wachtend, duur %5, gem. %6s/item, max %7s/item.%8%9")
					.arg(successCount)
					.arg(failedCount)
					.arg(skippedCount)
					.arg(pendingCount)
					.arg(FormatEtaSeconds(batchElapsedSec))
					.arg(QString::number(avgSecPerItem, 'f', 2))
					.arg(QString::number(maxSecPerItem, 'f', 2))
					.arg(reportSuffix)
					.arg(topFailureSuffix);
	ui->queueBatchStatusLabel->setText(batchDoneStatusLine);
	if(!failedDetailLines.isEmpty() || !skippedDetailLines.isEmpty())
	{
		const QString failureDetailsText = failedDetailLines.join("\n");
		const QString skippedDetailsText = skippedDetailLines.join("\n");
		QStringList reasonLines;
		for(const QPair<QString, int> &entry : sortedFailureReasons)
		{
			reasonLines << QString("%1 (%2x)")
					.arg(entry.first)
					.arg(entry.second);
		}
		const QString reasonSummary = reasonLines.isEmpty() ?
				QString() :
				tr("Fouttypes:\n- %1").arg(reasonLines.join("\n- "));
		QString reasonCopyText;
		if(!reasonLines.isEmpty())
		{
			reasonCopyText = tr("Fouttypes (%1)\n- %2")
					.arg(reasonLines.size())
					.arg(reasonLines.join("\n- "));
		}
		const QString batchTimestamp = QDateTime::currentDateTime().toString(Qt::ISODate);
		const QString appVersion = Version();
		const QString qtVersion = QString::fromLatin1(qVersion());
		const QString osName = QSysInfo::prettyProductName();
		const QString runtimeInfoText = tr("Runtime: %1 | Qt %2 | OS %3")
				.arg(appVersion)
				.arg(qtVersion)
				.arg(osName);
		QString summaryCopyText = tr("Batch samenvatting\nTimestamp: %1\n%2")
				.arg(batchTimestamp)
				.arg(batchSummaryHeader);
		summaryCopyText += QString("\n%1").arg(runtimeInfoText);
		if(!reasonSummary.isEmpty())
			summaryCopyText += QString("\n%1").arg(reasonSummary);
		QStringList reportPathsNative;
		for(const QString &path : generatedBatchReports)
			reportPathsNative << QDir::toNativeSeparators(path);
		if(!reportPathsNative.isEmpty())
		{
			summaryCopyText += tr("\nRapportbestanden (%1):\n- %2")
					.arg(reportPathsNative.size())
					.arg(reportPathsNative.join("\n- "));
		}
		QString copyText = tr("Batch resultaten (fouten: %1, overgeslagen: %2)\nTimestamp: %3\n%4")
				.arg(failedDetailLines.size())
				.arg(skippedDetailLines.size())
				.arg(batchTimestamp)
				.arg(batchSummaryHeader);
		copyText += QString("\n%1").arg(runtimeInfoText);
		if(!reasonSummary.isEmpty())
			copyText += QString("\n%1").arg(reasonSummary);
		if(!failureDetailsText.isEmpty())
			copyText += QString("\n\nMislukte items:\n%1").arg(failureDetailsText);
		if(!skippedDetailsText.isEmpty())
			copyText += QString("\n\nOvergeslagen items:\n%1").arg(skippedDetailsText);
		if(!reportPathsNative.isEmpty())
		{
			copyText += tr("\n\nRapportbestanden (%1):\n- %2")
					.arg(reportPathsNative.size())
					.arg(reportPathsNative.join("\n- "));
		}
		QString failedOnlyCopyText;
		if(!failureDetailsText.isEmpty())
		{
			failedOnlyCopyText = tr("Mislukte items (%1)\nTimestamp: %2\n\n%3")
					.arg(failedDetailLines.size())
					.arg(batchTimestamp)
					.arg(failureDetailsText);
		}
		QString skippedOnlyCopyText;
		if(!skippedDetailsText.isEmpty())
		{
			skippedOnlyCopyText = tr("Overgeslagen items (%1)\nTimestamp: %2\n\n%3")
					.arg(skippedDetailLines.size())
					.arg(batchTimestamp)
					.arg(skippedDetailsText);
		}
		const auto buildBatchDetailsJson = [&]() -> QJsonObject
		{
			QJsonObject root;
			root.insert("timestamp", batchTimestamp);
			root.insert("successCount", static_cast<int>(successCount));
			root.insert("failedCount", static_cast<int>(failedCount));
			root.insert("skippedCount", static_cast<int>(skippedCount));
			root.insert("pendingCount", static_cast<int>(pendingCount));
			root.insert("elapsedSeconds", batchElapsedSec);
			root.insert("avgSecondsPerItem", avgSecPerItem);
			root.insert("summary", batchSummaryHeader);
			root.insert("appVersion", appVersion);
			root.insert("qtVersion", qtVersion);
			root.insert("os", osName);
			if(!reasonSummary.isEmpty())
				root.insert("reasonSummary", reasonSummary);
			QJsonObject reasonCountsObj;
			for(auto it = failureReasonCounts.constBegin();
					it != failureReasonCounts.constEnd(); ++it)
			{
				reasonCountsObj.insert(it.key(), it.value());
			}
			root.insert("failureReasonCounts", reasonCountsObj);
			QJsonArray failedItems;
			for(const QString &line : failedDetailLines)
				failedItems.append(line);
			root.insert("failedItems", failedItems);
			QJsonArray skippedItems;
			for(const QString &line : skippedDetailLines)
				skippedItems.append(line);
			root.insert("skippedItems", skippedItems);
			QJsonArray reportFiles;
			for(const QString &path : generatedBatchReports)
				reportFiles.append(QDir::toNativeSeparators(path));
			root.insert("reportFiles", reportFiles);
			if(!generatedBatchReports.isEmpty())
			{
				root.insert(
						"reportDirectory",
						QDir::toNativeSeparators(
								QFileInfo(generatedBatchReports.first()).absolutePath()));
			}
			return root;
		};
		const QByteArray copyJsonBytes =
				QJsonDocument(buildBatchDetailsJson()).toJson(QJsonDocument::Indented);
		const QString copyJsonText = QString::fromUtf8(copyJsonBytes);
		QString supportBundleText = tr("AEO-Light batch support-pakket\nTimestamp: %1\n\nStatusregel:\n%2\n\n%3")
				.arg(batchTimestamp)
				.arg(batchDoneStatusLine)
				.arg(copyText);
		supportBundleText += tr("\n\nJSON details:\n%1").arg(copyJsonText);
		QMessageBox batchWarn(this);
		const bool hasFailures = !failedDetailLines.isEmpty();
		batchWarn.setIcon((this->requestCancel || !hasFailures) ?
				QMessageBox::Information :
				QMessageBox::Warning);
		batchWarn.setWindowTitle(this->requestCancel ?
				tr("Batch onderbroken") :
				(hasFailures ? tr("Batch voltooid met fouten") :
					tr("Batch voltooid met overgeslagen items")));
		if(hasFailures)
		{
			batchWarn.setText(tr("%1 item(s) gefaald, %2 overgeslagen. Open Details voor uitsplitsing.")
					.arg(failedDetailLines.size())
					.arg(skippedDetailLines.size()));
		}
		else
		{
			batchWarn.setText(tr("%1 item(s) overgeslagen. Open Details voor uitsplitsing.")
					.arg(skippedDetailLines.size()));
		}
		QString informative = batchSummaryHeader;
		if(!reasonSummary.isEmpty())
			informative += QString("\n%1").arg(reasonSummary);
		batchWarn.setInformativeText(informative);
		QString detailsText;
		if(!failureDetailsText.isEmpty())
			detailsText += tr("Mislukte items:\n%1").arg(failureDetailsText);
		if(!skippedDetailsText.isEmpty())
		{
			if(!detailsText.isEmpty())
				detailsText += "\n\n";
			detailsText += tr("Overgeslagen items:\n%1").arg(skippedDetailsText);
		}
		batchWarn.setDetailedText(detailsText);
		QPushButton *retryFailedButton = nullptr;
		if(hasFailures)
		{
			const int failedRetryCount = failedDetailLines.size();
			retryFailedButton = batchWarn.addButton(
					tr("Retry gefaalde items (%1)").arg(failedRetryCount),
					QMessageBox::AcceptRole);
		}
		QPushButton *saveDetailsButton = batchWarn.addButton(
				tr("Bewaar details..."),
				QMessageBox::ActionRole);
		QPushButton *copyStatusLineButton = batchWarn.addButton(
				tr("Kopieer statusregel"),
				QMessageBox::ActionRole);
		QPushButton *copySummaryButton = batchWarn.addButton(
				tr("Kopieer samenvatting"),
				QMessageBox::ActionRole);
		QPushButton *copySupportBundleButton = batchWarn.addButton(
				tr("Kopieer support-pakket"),
				QMessageBox::ActionRole);
		QPushButton *copyReasonsButton = nullptr;
		if(!reasonLines.isEmpty())
		{
			copyReasonsButton = batchWarn.addButton(
					tr("Kopieer fouttypes (%1)").arg(reasonLines.size()),
					QMessageBox::ActionRole);
		}
		QPushButton *copyFailedOnlyButton = nullptr;
		if(!failedDetailLines.isEmpty())
		{
			copyFailedOnlyButton = batchWarn.addButton(
					tr("Kopieer mislukte items (%1)").arg(failedDetailLines.size()),
					QMessageBox::ActionRole);
		}
		QPushButton *copySkippedOnlyButton = nullptr;
		if(!skippedDetailLines.isEmpty())
		{
			copySkippedOnlyButton = batchWarn.addButton(
					tr("Kopieer overgeslagen items (%1)").arg(skippedDetailLines.size()),
					QMessageBox::ActionRole);
		}
		QPushButton *copyDetailsButton = batchWarn.addButton(
				tr("Kopieer details"),
				QMessageBox::ActionRole);
		QPushButton *copyJsonButton = batchWarn.addButton(
				tr("Kopieer JSON"),
				QMessageBox::ActionRole);
		QPushButton *openReportFolderButton = nullptr;
		QPushButton *openReportFileButton = nullptr;
		QPushButton *copyReportPathsButton = nullptr;
		QPushButton *requeueSkippedButton = nullptr;
		QPushButton *requeueAllUnsuccessfulButton = nullptr;
		if(!generatedBatchReports.isEmpty())
		{
			openReportFileButton = batchWarn.addButton(
					tr("Open laatste rapport"),
					QMessageBox::ActionRole);
			openReportFolderButton = batchWarn.addButton(
					tr("Open rapportmap"),
					QMessageBox::ActionRole);
			copyReportPathsButton = batchWarn.addButton(
					tr("Kopieer rapportpaden"),
					QMessageBox::ActionRole);
		}
		if(!skippedQueueItems.empty())
		{
			const int skippedRetryCount = static_cast<int>(skippedQueueItems.size());
			requeueSkippedButton = batchWarn.addButton(
					tr("Zet overgeslagen terug in queue (%1)").arg(skippedRetryCount),
					QMessageBox::ActionRole);
		}
		if(!failedQueueItems.empty() && !skippedQueueItems.empty())
		{
			const int unsuccessfulCount = static_cast<int>(
					failedQueueItems.size() + skippedQueueItems.size());
			requeueAllUnsuccessfulButton = batchWarn.addButton(
					tr("Zet alle niet-gelukte terug in queue (%1)")
							.arg(unsuccessfulCount),
					QMessageBox::ActionRole);
		}
		batchWarn.addButton(QMessageBox::Ok);
		batchWarn.exec();
		if(retryFailedButton && batchWarn.clickedButton() == retryFailedButton)
		{
			retryFailedAfterDialog = true;
		}
		else if(batchWarn.clickedButton() == saveDetailsButton)
		{
			QString baseDir = prevExportDir;
			if(baseDir.isEmpty())
			{
				baseDir = ReadLastExportDirMain(
						"last-audio-export",
						QStandardPaths::writableLocation(
								QStandardPaths::DocumentsLocation));
			}
			const QString suggestName = QString("aeo-batch-resultaten-%1.txt")
					.arg(QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss"));
			QString selectedFilter;
			const QString savePath = QFileDialog::getSaveFileName(
					this,
					tr("Bewaar batch-resultaatdetails"),
					QDir(baseDir).filePath(suggestName),
					tr("Text files (*.txt);;JSON files (*.json)"),
					&selectedFilter);
			if(!savePath.isEmpty())
			{
				bool saveAsJson = selectedFilter.contains(
						"JSON", Qt::CaseInsensitive);
				QString finalSavePath = savePath;
				const QString chosenExt = QFileInfo(finalSavePath).suffix().toLower();
				if(chosenExt == "json")
					saveAsJson = true;
				else if(chosenExt == "txt")
					saveAsJson = false;
				else if(chosenExt.isEmpty())
					finalSavePath += saveAsJson ? ".json" : ".txt";

				QFile outFile(finalSavePath);
				if(outFile.open(QIODevice::WriteOnly | QIODevice::Text))
				{
					if(saveAsJson)
					{
						outFile.write(copyJsonBytes);
					}
					else
					{
						QTextStream out(&outFile);
						out << copyText << "\n";
					}
					outFile.close();
					QMessageBox::information(
							this,
							tr("Details bewaard"),
							tr("Batch-resultaatdetails opgeslagen naar:\n%1")
									.arg(QDir::toNativeSeparators(finalSavePath)));
				}
				else
				{
					QMessageBox::warning(
							this,
							tr("Opslaan mislukt"),
							tr("Kon batch-resultaatdetails niet opslaan naar:\n%1")
									.arg(QDir::toNativeSeparators(finalSavePath)));
				}
			}
		}
		else if(batchWarn.clickedButton() == copyStatusLineButton)
		{
			QApplication::clipboard()->setText(batchDoneStatusLine);
			QMessageBox::information(
					this,
					tr("Statusregel gekopieerd"),
					tr("De batch-statusregel is naar het klembord gekopieerd."));
		}
		else if(batchWarn.clickedButton() == copyDetailsButton)
		{
			QApplication::clipboard()->setText(
					copyText);
			QMessageBox::information(
					this,
					tr("Details gekopieerd"),
					tr("Batch-resultaatdetails zijn naar het klembord gekopieerd."));
		}
		else if(batchWarn.clickedButton() == copySummaryButton)
		{
			QApplication::clipboard()->setText(summaryCopyText);
			QMessageBox::information(
					this,
					tr("Samenvatting gekopieerd"),
					tr("Batch-samenvatting is naar het klembord gekopieerd."));
		}
		else if(batchWarn.clickedButton() == copySupportBundleButton)
		{
			QApplication::clipboard()->setText(supportBundleText);
			QMessageBox::information(
					this,
					tr("Support-pakket gekopieerd"),
					tr("Het batch support-pakket is naar het klembord gekopieerd."));
		}
		else if(copyReasonsButton &&
				batchWarn.clickedButton() == copyReasonsButton)
		{
			QApplication::clipboard()->setText(reasonCopyText);
			QMessageBox::information(
					this,
					tr("Fouttypes gekopieerd"),
					tr("De fouttype-samenvatting is naar het klembord gekopieerd."));
		}
		else if(copyFailedOnlyButton &&
				batchWarn.clickedButton() == copyFailedOnlyButton)
		{
			QApplication::clipboard()->setText(failedOnlyCopyText);
			QMessageBox::information(
					this,
					tr("Mislukte items gekopieerd"),
					tr("De mislukte items zijn naar het klembord gekopieerd."));
		}
		else if(copySkippedOnlyButton &&
				batchWarn.clickedButton() == copySkippedOnlyButton)
		{
			QApplication::clipboard()->setText(skippedOnlyCopyText);
			QMessageBox::information(
					this,
					tr("Overgeslagen items gekopieerd"),
					tr("De overgeslagen items zijn naar het klembord gekopieerd."));
		}
		else if(batchWarn.clickedButton() == copyJsonButton)
		{
			QApplication::clipboard()->setText(copyJsonText);
			QMessageBox::information(
					this,
					tr("JSON gekopieerd"),
					tr("Batch-resultaatdetails (JSON) zijn naar het klembord gekopieerd."));
		}
		else if(openReportFolderButton &&
				batchWarn.clickedButton() == openReportFolderButton)
		{
			const QString reportDir =
					QFileInfo(generatedBatchReports.first()).absolutePath();
			if(!QDesktopServices::openUrl(QUrl::fromLocalFile(reportDir)))
			{
				QMessageBox::warning(
						this,
						tr("Map openen mislukt"),
						tr("Kon rapportmap niet openen:\n%1")
								.arg(QDir::toNativeSeparators(reportDir)));
			}
		}
		else if(openReportFileButton &&
				batchWarn.clickedButton() == openReportFileButton)
		{
			const QString reportPath = generatedBatchReports.last();
			if(!QDesktopServices::openUrl(QUrl::fromLocalFile(reportPath)))
			{
				QMessageBox::warning(
						this,
						tr("Rapport openen mislukt"),
						tr("Kon rapport niet openen:\n%1")
								.arg(QDir::toNativeSeparators(reportPath)));
			}
		}
		else if(copyReportPathsButton &&
				batchWarn.clickedButton() == copyReportPathsButton)
		{
			const QString reportPathsText = reportPathsNative.join("\n");
			QApplication::clipboard()->setText(reportPathsText);
			QMessageBox::information(
					this,
					tr("Rapportpaden gekopieerd"),
					tr("De rapportpaden zijn naar het klembord gekopieerd."));
		}
		else if(requeueSkippedButton &&
				batchWarn.clickedButton() == requeueSkippedButton)
		{
			std::vector<ExtractTask> merged = skippedQueueItems;
			merged.insert(merged.end(), extractQueue.begin(), extractQueue.end());
			const size_t requestedCount = merged.size();
			size_t droppedCount = 0;
			if(merged.size() > 5)
			{
				droppedCount = merged.size() - 5;
				merged.resize(5);
				QMessageBox::information(
						this,
						tr("Queue limiet"),
						tr("Queue toegevoegd: %1 item(s). %2 item(s) niet toegevoegd door queue-limiet.")
								.arg(merged.size())
								.arg(droppedCount));
			}
			extractQueue = merged;
			UpdateQueueWidgets();
			QString requeueStatus = tr("Batch status: %1 overgeslagen item(s) terug in de queue gezet (%2/%3).")
					.arg(skippedQueueItems.size())
					.arg(extractQueue.size())
					.arg(requestedCount);
			if(droppedCount > 0)
			{
				requeueStatus += tr(" %1 item(s) over limiet.").arg(droppedCount);
			}
			ui->queueBatchStatusLabel->setText(requeueStatus);
		}
		else if(requeueAllUnsuccessfulButton &&
				batchWarn.clickedButton() == requeueAllUnsuccessfulButton)
		{
			const size_t failedRequeueCount = failedQueueItems.size();
			const size_t skippedRequeueCount = skippedQueueItems.size();
			std::vector<ExtractTask> merged = failedQueueItems;
			merged.insert(
					merged.end(),
					skippedQueueItems.begin(),
					skippedQueueItems.end());
			merged.insert(merged.end(), extractQueue.begin(), extractQueue.end());
			const size_t requestedCount = merged.size();
			size_t droppedCount = 0;
			if(merged.size() > 5)
			{
				droppedCount = merged.size() - 5;
				merged.resize(5);
				QMessageBox::information(
						this,
						tr("Queue limiet"),
						tr("Queue toegevoegd: %1 item(s). %2 item(s) niet toegevoegd door queue-limiet.")
								.arg(merged.size())
								.arg(droppedCount));
			}
			extractQueue = merged;
			failedQueueItems.clear();
			UpdateQueueWidgets();
			QString requeueAllStatus = tr("Batch status: %1 gefaalde en %2 overgeslagen item(s) terug in de queue gezet (%3/%4).")
					.arg(failedRequeueCount)
					.arg(skippedRequeueCount)
					.arg(extractQueue.size())
					.arg(requestedCount);
			if(droppedCount > 0)
			{
				requeueAllStatus += tr(" %1 item(s) over limiet.").arg(droppedCount);
			}
			ui->queueBatchStatusLabel->setText(requeueAllStatus);
		}
	}
	queueBatchPaused = false;
	queueBatchSkipRequested = false;
	queueBatchRunning = false;
	UpdateQueueWidgets();
	if(retryFailedAfterDialog)
	{
		QTimer::singleShot(0, this, [this]() { this->RetryFailedQueueItems(); });
	}
	}
	catch(const std::exception &e)
	{
		queueBatchPaused = false;
		queueBatchSkipRequested = false;
		queueBatchRunning = false;
		UpdateQueueWidgets();
		ui->queueBatchStatusLabel->setText(
				tr("Batch status: afgebroken door onverwachte fout."));
		QMessageBox::warning(
				this,
				tr("Batch afgebroken"),
				tr("Onverwachte fout tijdens batch:\n%1")
						.arg(QString::fromLocal8Bit(e.what())));
	}
	catch(...)
	{
		queueBatchPaused = false;
		queueBatchSkipRequested = false;
		queueBatchRunning = false;
		UpdateQueueWidgets();
		ui->queueBatchStatusLabel->setText(
				tr("Batch status: afgebroken door onverwachte fout."));
		QMessageBox::warning(
				this,
				tr("Batch afgebroken"),
				tr("Onverwachte fout tijdens batch (onbekende oorzaak)."));
	}
}

void MainWindow::on_soundtrackDefaultsButton_clicked()
{
	if(!scan.inFile.IsReady())
	{
		QMessageBox::information(
				this,
				tr("Geen bron geladen"),
				tr("Open eerst een bronbestand om A/V-track defaults op te slaan."));
		return;
	}
	SaveDefaultsSoundtrack();
	ShowDefaultsSavedFeedback(
			ui->soundtrackDefaultsButton,
			tr("Saved"),
			tr("Set as Default: A/V-track instellingen opgeslagen."));
}

void MainWindow::ResetSoundtrackSectionToFactoryDefaults()
{
	if(!scan.inFile.IsReady()) return;

	const int w = scan.inFile.Width();
	ui->OverlapSoundtrackCheckBox->setChecked(true);
	ui->leftSpinBox->setValue(0);
	ui->rightSpinBox->setValue(std::max(1, w - 1));
	ui->monostereo_PD->setCurrentIndex(0);

	ui->OverlapPixCheckBox->setChecked(false);
	ui->leftPixSpinBox->setValue(int(w * 0.475));
	ui->rightPixSpinBox->setValue(int(w * 0.525));
	ui->leftPixSearchSlider->setValue(60);
	on_OverlapPixCheckBox_clicked(false);

	ui->framepitchstartSlider->setValue(100);
	ui->FramePitchendSlider->setValue(100);
	NormalizePitchControls(true);
	ui->framepitchstartLabel->setText(
			QString::number(ui->framepitchstartSlider->value()/1000.f,'f',3));
	ui->framePitchLabel->setText(
			QString::number(ui->FramePitchendSlider->value()/1000.f,'f',3));

	ui->videoFrameTopSlider->setValue(100);
	ui->videoFrameBottomSlider->setValue(100);
	NormalizeVideoCropControls(true);
	UpdateVideoCropLabels();
	ui->videoStableCropCheckBox->setChecked(true);
	ui->videoDriftSensitivitySlider->setValue(100);
	UpdateVideoStabilizationControls();
	ui->horizontalPictureStabilizationCheckBox->setChecked(false);
	ui->horizontalPictureStabilizationStrengthSlider->setValue(100);
	ui->horizontalPictureStabilizationMaxShiftSpinBox->setValue(80);
	ui->perforationAwareStabilizationCheckBox->setChecked(false);
	ui->perforationPolarityComboBox->setCurrentIndex(PERFORATION_POLARITY_AUTO);
	ui->verticalPerforationLockCheckBox->setChecked(false);
	ui->verticalPerforationMaxShiftSpinBox->setValue(80);
	UpdateHorizontalPictureStabilizationControls();

	ui->overlapSlider->setValue(5);
	ui->overlap_label->setText(QString::number(ui->overlapSlider->value()/100.f,'f',2));
	ui->HeightCalculateBtn->setChecked(false);
	ui->HeightCalculateBtn->setText("Lock Height");

	GPU_Params_Update(1);
}

void MainWindow::on_soundtrackResetButton_clicked()
{
	if(!scan.inFile.IsReady()) return;

	QSettings settings;
	settings.beginGroup("soundtrack");

	const int w = scan.inFile.Width();
	const int h = scan.inFile.Height();

	int intv = int(settings.value("bounds/left", 0.0).toDouble() * w + 0.5);
	ui->leftSpinBox->setValue(intv);
	intv = int(settings.value("bounds/right", 1.0).toDouble() * w + 0.5);
	ui->rightSpinBox->setValue(std::max(1, intv));
	ui->OverlapSoundtrackCheckBox->setChecked(
			settings.value("bounds/use", true).toBool());
	ui->monostereo_PD->setCurrentIndex(
			settings.value("isstereo", 0).toInt());

	intv = int(settings.value("pixbounds/left", 0.475).toDouble() * w + 0.5);
	ui->leftPixSpinBox->setValue(intv);
	intv = int(settings.value("pixbounds/right", 0.525).toDouble() * w + 0.5);
	ui->rightPixSpinBox->setValue(intv);
	ui->OverlapPixCheckBox->setChecked(
			settings.value("pixbounds/use", false).toBool());
	ui->leftPixSearchSlider->setValue(
			settings.value("pixbounds/left-search", 60).toInt());
	on_OverlapPixCheckBox_clicked(ui->OverlapPixCheckBox->isChecked());

	intv = int(settings.value("framepitch/start", 0.1).toDouble() * h + 0.5);
	ui->framepitchstartSlider->setValue(intv);
	intv = int(settings.value("framepitch/end", 0.1).toDouble() * h + 0.5);
	ui->FramePitchendSlider->setValue(intv);
	NormalizePitchControls(true);
	ui->framepitchstartLabel->setText(
			QString::number(ui->framepitchstartSlider->value()/1000.f,'f',3));
	ui->framePitchLabel->setText(
			QString::number(ui->FramePitchendSlider->value()/1000.f,'f',3));

	intv = int(settings.value("videoframe/top", 0.1).toDouble() * 1000 + 0.5);
	ui->videoFrameTopSlider->setValue(intv);
	intv = int(settings.value("videoframe/bottom", 0.1).toDouble() * 1000 + 0.5);
	ui->videoFrameBottomSlider->setValue(intv);
	NormalizeVideoCropControls(true);
	UpdateVideoCropLabels();
	ui->videoStableCropCheckBox->setChecked(
			settings.value("video/stable-crop", true).toBool());
	ui->videoDriftSensitivitySlider->setValue(
			settings.value("video/drift-sensitivity", 100).toInt());
	UpdateVideoStabilizationControls();
	stabilizationMethod = ClampRangeInt(
			settings.value("video/stabilization-method", 0).toInt(), 0, 1);
	if(stabilizationMethodCombo)
		stabilizationMethodCombo->setCurrentIndex(stabilizationMethod);
	ui->horizontalPictureStabilizationCheckBox->setChecked(
			settings.value("video/horizontal-picture-stabilize", false).toBool());
	ui->horizontalPictureStabilizationStrengthSlider->setValue(
			settings.value("video/horizontal-picture-stabilize-strength", 100).toInt());
	ui->horizontalPictureStabilizationMaxShiftSpinBox->setValue(
			settings.value("video/horizontal-picture-stabilize-max-shift", 80).toInt());
	ui->perforationAwareStabilizationCheckBox->setChecked(
			settings.value("video/perforation-aware-stabilize", false).toBool());
	ui->perforationPolarityComboBox->setCurrentIndex(ClampRangeInt(
			settings.value("video/perforation-polarity",
					PERFORATION_POLARITY_AUTO).toInt(),
			PERFORATION_POLARITY_AUTO,
			PERFORATION_POLARITY_BLACK_ON_WHITE));
	ui->verticalPerforationLockCheckBox->setChecked(
			settings.value("video/vertical-perforation-lock", false).toBool());
	ui->verticalPerforationMaxShiftSpinBox->setValue(
			settings.value("video/vertical-perforation-max-shift", 80).toInt());
	UpdateHorizontalPictureStabilizationControls();

	ui->overlapSlider->setValue(settings.value("overlap/radius", 5).toInt());
	ui->overlap_label->setText(QString::number(ui->overlapSlider->value()/100.f,'f',2));
	ui->HeightCalculateBtn->setChecked(
			settings.value("overlap/lock", false).toBool());
	ui->HeightCalculateBtn->setText(
			ui->HeightCalculateBtn->isChecked() ? "Unlock Height" : "Lock Height");
	settings.endGroup();

	GPU_Params_Update(1);
}

void MainWindow::on_imageDefaultsButton_clicked()
{
	SaveDefaultsImage();
	ShowDefaultsSavedFeedback(
			ui->imageDefaultsButton,
			tr("Saved"),
			tr("Set as Default: Image Processing instellingen opgeslagen."));
}

void MainWindow::ResetImageSectionToFactoryDefaults()
{
	ActiveImageProcTarget() = FactoryImageProcTarget();
	ApplyImageProcTargetToControls(ActiveImageProcTarget());
	SaveImageProcTargets();
	GPU_Params_Update(1);
}

void MainWindow::on_imageResetButton_clicked()
{
	QSettings settings;
	const QString group = imageProcTargetMode == 0 ? "image" : "image-picture";
	settings.beginGroup(group);
	ImageProcTargetValues values = FactoryImageProcTarget();
	values.lift = settings.value("lift", values.lift).toInt();
	values.gamma = settings.value("gamma", values.gamma).toInt();
	values.gain = settings.value("gain", values.gain).toInt();
	values.red = settings.value("red-balance", values.red).toInt();
	values.green = settings.value("green-balance", values.green).toInt();
	values.blue = settings.value("blue-balance", values.blue).toInt();
	values.threshold = settings.value("s-curve", values.threshold).toInt();
	values.blur = settings.value("blur-sharp", values.blur).toInt();
	values.thresholdOn = settings.value("s-curve-on", values.thresholdOn).toBool();
	values.negative = settings.value("negative", values.negative).toBool();
	values.desaturate = settings.value("desaturate", values.desaturate).toBool();
	values.brightness = settings.value("brightness", values.brightness).toInt();
	values.contrast = settings.value("contrast", values.contrast).toInt();
	values.shadowRed = settings.value("shadow-red", values.shadowRed).toInt();
	values.shadowGreen = settings.value("shadow-green", values.shadowGreen).toInt();
	values.shadowBlue = settings.value("shadow-blue", values.shadowBlue).toInt();
	settings.endGroup();
	ActiveImageProcTarget() = values;
	ApplyImageProcTargetToControls(values);
	SaveImageProcTargets();
	GPU_Params_Update(1);
}

void MainWindow::on_extractDefaultsButton_clicked()
{
	SaveDefaultsAudio();
	ShowDefaultsSavedFeedback(
			ui->extractDefaultsButton,
			tr("Saved"),
			tr("Set as Default: Extract A/V instellingen opgeslagen."));
}

void MainWindow::ResetExtractSectionToFactoryDefaults()
{
	if(scan.inFile.IsReady())
	{
		ui->frameInSpinBox->setValue(scan.inFile.FirstFrame());
		ui->frameOutSpinBox->setValue(scan.inFile.LastFrame());
	}
	ui->filerate_PD->setCurrentIndex(0);
	ui->bitDepthComboBox->setCurrentIndex(0);
	const int idx16mm = ui->advance_CB->findText("26 - 16mm Standard",
			Qt::MatchFixedString);
	ui->advance_CB->setCurrentIndex(idx16mm >= 0 ? idx16mm : 0);
	ui->audioQualityPresetComboBox->setCurrentIndex(AUDIO_QUALITY_PRESET_COMPACT);
	ui->audioOnlyQualityPresetComboBox->setCurrentIndex(AUDIO_QUALITY_PRESET_COMPACT);
	if(ui->outputAudioCheckBox)
		ui->outputAudioCheckBox->setChecked(true);
	ui->outputVideoCheckBox->setChecked(false);
	ui->videoAvOffsetCheckBox->setChecked(true);
	ui->outputFlipHorizontalCheckBox->setChecked(false);
	ui->outputFlipVerticalCheckBox->setChecked(false);
	ui->outputRotationComboBox->setCurrentIndex(0);
	ui->outputVideoSizeComboBox->setCurrentIndex(VIDEO_RESOLUTION_SOURCE);
	videoAspectRatioMode = VIDEO_ASPECT_RATIO_SOURCE;
	ui->outputFilenameTemplateEdit->setText("{source}_{datetime}");
	ui->outputConflictModeComboBox->setCurrentIndex(0);
	ui->outputOpenFolderCheckBox->setChecked(false);
	ui->outputAutoCleanupTempCheckBox->setChecked(true);
	ui->outputExportReportModeComboBox->setCurrentIndex(EXPORT_REPORT_OFF);
	ui->queueBatchReportModeComboBox->setCurrentIndex(QUEUE_BATCH_REPORT_OFF);
	videoResolutionMode = VIDEO_RESOLUTION_SOURCE;
	UpdateExtractOutputControls();
	UpdateVideoExportControls();
}

void MainWindow::on_extractResetButton_clicked()
{
	if(scan.inFile.IsReady())
	{
		ui->frameInSpinBox->setValue(scan.inFile.FirstFrame());
		ui->frameOutSpinBox->setValue(scan.inFile.LastFrame());
	}

	QSettings settings;
	settings.beginGroup("extraction");
	QString txt = settings.value("sampling-rate", QString()).toString();
	int intv = ui->filerate_PD->findText(txt, Qt::MatchFixedString);
	if(intv == -1) intv = 0;
	ui->filerate_PD->setCurrentIndex(intv);
	txt = settings.value("bit-depth", QString()).toString();
	intv = ui->bitDepthComboBox->findText(txt, Qt::MatchFixedString);
	if(intv == -1) intv = 0;
	ui->bitDepthComboBox->setCurrentIndex(intv);
	txt = settings.value("time-code-advance", QString()).toString();
	intv = ui->advance_CB->findText(txt, Qt::MatchFixedString);
	if(intv == -1)
	{
		const int idx16mm = ui->advance_CB->findText(
				"26 - 16mm Standard", Qt::MatchFixedString);
		intv = (idx16mm >= 0 ? idx16mm : 0);
	}
	ui->advance_CB->setCurrentIndex(intv);
	ui->audioQualityPresetComboBox->setCurrentIndex(ClampRangeInt(
			settings.value("audio-quality-preset",
					AUDIO_QUALITY_PRESET_COMPACT).toInt(),
			AUDIO_QUALITY_PRESET_COMPACT,
			AUDIO_QUALITY_PRESET_CUSTOM));
	ui->audioOnlyQualityPresetComboBox->setCurrentIndex(ClampRangeInt(
			settings.value("audio-only-quality-preset",
					AUDIO_QUALITY_PRESET_COMPACT).toInt(),
			AUDIO_QUALITY_PRESET_COMPACT,
			AUDIO_QUALITY_PRESET_CUSTOM));
	settings.endGroup();

	LoadExtractOutputSettings();
	LoadVideoExportSettings();
	UpdateExtractOutputControls();
	UpdateVideoExportControls();
}

void MainWindow::on_actionPreferences_triggered()
{
	const bool wasEmbeddedPreviewEnabled = IsEmbeddedPreviewEnabled();
	preferencesdialog *pref = new preferencesdialog(this);
	pref->setWindowTitle(tr("Preferences"));
	const int result = pref->exec();

	// the dialog itself modifies the app's preferences if accepted,
	// so we only need to re-apply live UI preferences after save.
	if(result == QDialog::Accepted)
	{
		ApplyThemeFromSettings();
		ApplyCompactModePreference();
		UpdateAdaptiveUiScale();
		AppFont::applyAll();
		fitAppTabBarToEta();
		applyShortcuts();
		if(!framesnedeWindow.isNull())
			framesnedeWindow->applyProjectsFolder();
		if(previewDockWidget)
			ApplyEmbeddedPreviewDockSizing(true);
		ApplyProgramScreens();
		PositionPreviewWindowBesideMainWindow();
		SyncProgramPreviews();
		const bool isEmbeddedPreviewEnabled = IsEmbeddedPreviewEnabled();
		if(wasEmbeddedPreviewEnabled != isEmbeddedPreviewEnabled)
		{
			QMessageBox::information(
					this,
					tr("Preview-instelling aangepast"),
					tr("De wijziging voor ingesloten preview (beta) wordt "
					   "toegepast wanneer je een bron opnieuw opent of de app "
					   "herstart."));
		}
	}

	delete pref;
}

void MainWindow::on_actionReport_or_track_an_issue_triggered()
{
	QDesktopServices::openUrl(QUrl("https://github.com/usc-imi/aeo-light/issues"));
}

void MainWindow::on_OverlapPixCheckBox_clicked(bool checked)
{
	ui->pixLabel->setEnabled(checked);
	ui->leftPixSpinBox->setEnabled(checked);
	ui->rightPixSpinBox->setEnabled(checked);
	ui->leftPixSlider->setEnabled(checked);
	ui->rightPixSlider->setEnabled(checked);
	ui->leftPixSearchTextLabel->setEnabled(checked);
	ui->leftPixSearchValueLabel->setEnabled(checked);
	ui->leftPixSearchSlider->setEnabled(checked);

	horizontalPictureStabilizationReferenceReady = false;
	horizontalPictureStabilizationCurrentShiftPixels = 0.0f;
	verticalPerforationReferenceReady = false;
	verticalPerforationCurrentShiftPixels = 0.0f;
	UpdateHorizontalPictureStabilizationControls();
}

void MainWindow::on_degreeSpinBox_valueChanged(double arg1)
{

    GPU_Params_Update(1);
}


void MainWindow::on_rotateCheckbox_stateChanged(int arg1)
{
        GPU_Params_Update(1);
}

void MainWindow::on_audioOutputBrowseButton_clicked()
{
	QString startDir = prevExportDir;
	if(startDir.isEmpty())
	{
		startDir = ReadLastExportDirMain("last-audio-export",
				QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation));
	}
	QString filename = QFileDialog::getSaveFileName(
			this, tr("Export audio to"),
			QDir(startDir).filePath(ui->audioOutputFilenameEdit->text()),
			"*.wav");
	if(filename.isEmpty()) return;

	ui->audioOutputFilenameEdit->setText(filename);
	prevExportDir = QFileInfo(filename).absolutePath();
	WriteLastExportDirMain("last-audio-export", prevExportDir);

	if(ui->videoOutputFilenameEdit->text().trimmed().isEmpty())
	{
		QFileInfo fi(filename);
		ui->videoOutputFilenameEdit->setText(
				fi.path() + "/" + fi.completeBaseName() +
				VideoContainerExtensionForMode(videoContainerMode));
	}
	UpdateVideoExportControls();
	SaveExtractOutputSettings();
}

void MainWindow::on_videoOutputBrowseButton_clicked()
{
	QString fallback = prevExportDir;
	if(fallback.isEmpty())
		fallback = ReadLastExportDirMain("last-video-export",
				QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation));
	QString filename = QFileDialog::getSaveFileName(
			this, tr("Save video as"),
			QDir(fallback).filePath(ui->videoOutputFilenameEdit->text()),
			"*.mp4 *.mov *.mkv");
	if(filename.isEmpty()) return;

	ui->videoOutputFilenameEdit->setText(filename);
	QString suffix = QFileInfo(filename).suffix().toLower();
	if(suffix == "mov")
		videoContainerMode = VIDEO_CONTAINER_MOV;
	else if(suffix == "mkv")
		videoContainerMode = VIDEO_CONTAINER_MKV;
	else
		videoContainerMode = VIDEO_CONTAINER_MP4;
	UpdateVideoExportControls();
	SaveVideoExportSettings();
	WriteLastExportDirMain("last-video-export", QFileInfo(filename).absolutePath());
	SaveExtractOutputSettings();
}

void MainWindow::on_videoOutputFilenameEdit_editingFinished()
{
	UpdateVideoExportControls();
	SaveExtractOutputSettings();
}

void MainWindow::on_outputVideoSizeComboBox_currentIndexChanged(int index)
{
	videoResolutionMode = ClampRangeInt(
			index, VIDEO_RESOLUTION_SOURCE, VIDEO_RESOLUTION_3840X2160);
	SaveVideoExportSettings();
	UpdateVideoExportControls();
	ApplyExportFormatToPicture();
}

void MainWindow::on_outputFilenameTemplateEdit_editingFinished()
{
	SaveExtractOutputSettings();
}

void MainWindow::on_outputConflictModeComboBox_currentIndexChanged(int index)
{
	outputConflictMode = ClampRangeInt(index, 0, 1);
	SaveExtractOutputSettings();
}

void MainWindow::on_outputOpenFolderCheckBox_toggled(bool checked)
{
	outputOpenFolderAfterExport = checked;
	SaveExtractOutputSettings();
}

void MainWindow::on_outputAutoCleanupTempCheckBox_toggled(bool checked)
{
	autoCleanupTempFilesEnabled = checked;
	SaveExtractOutputSettings();
}

void MainWindow::on_outputExportReportModeComboBox_currentIndexChanged(int index)
{
	exportReportMode = ClampRangeInt(index, EXPORT_REPORT_OFF, EXPORT_REPORT_BOTH);
	SaveExtractOutputSettings();
}

void MainWindow::on_outputAudioCheckBox_toggled(bool checked)
{
	Q_UNUSED(checked);
	UpdateExtractOutputControls();
	SaveExtractOutputSettings();
	RefreshExtractSettingsSummary();
}

void MainWindow::on_outputVideoCheckBox_toggled(bool checked)
{
	if(checked && ui->videoOutputFilenameEdit->text().trimmed().isEmpty())
	{
		QString audioPath = ui->audioOutputFilenameEdit->text().trimmed();
		if(!audioPath.isEmpty())
		{
			QFileInfo fi(audioPath);
			ui->videoOutputFilenameEdit->setText(
					fi.path() + "/" + fi.completeBaseName() +
					VideoContainerExtensionForMode(videoContainerMode));
		}
	}
	UpdateExtractOutputControls();
	UpdateVideoExportControls();
	SaveExtractOutputSettings();
}

void MainWindow::on_outputVideoOrientationPresetButton_clicked()
{
	ui->outputFlipHorizontalCheckBox->setChecked(true);
	ui->outputFlipVerticalCheckBox->setChecked(false);
	ui->outputRotationComboBox->setCurrentIndex(0);
	SaveExtractOutputSettings();
}

void MainWindow::on_outputFlipHorizontalCheckBox_toggled(bool checked)
{
	Q_UNUSED(checked);
	SaveExtractOutputSettings();
}

void MainWindow::on_outputFlipVerticalCheckBox_toggled(bool checked)
{
	Q_UNUSED(checked);
	SaveExtractOutputSettings();
}

void MainWindow::on_audioQualityPresetComboBox_currentIndexChanged(int index)
{
	if(audioQualityPresetSyncLock) return;

	audioQualityPresetSyncLock = true;
	switch(index)
	{
	case AUDIO_QUALITY_PRESET_COMPACT:
		ui->filerate_PD->setCurrentIndex(0); // 48khz
		ui->bitDepthComboBox->setCurrentIndex(0); // 16 bit
		ui->videoExportAudioBitrateSpinBox->setValue(128);
		break;
	case AUDIO_QUALITY_PRESET_STANDARD:
		ui->filerate_PD->setCurrentIndex(0); // 48khz
		ui->bitDepthComboBox->setCurrentIndex(1); // 24 bit
		ui->videoExportAudioBitrateSpinBox->setValue(192);
		break;
	case AUDIO_QUALITY_PRESET_HIGH:
		ui->filerate_PD->setCurrentIndex(1); // 96khz
		ui->bitDepthComboBox->setCurrentIndex(1); // 24 bit
		ui->videoExportAudioBitrateSpinBox->setValue(320);
		break;
	case AUDIO_QUALITY_PRESET_CUSTOM:
	default:
		break;
	}
	audioQualityPresetSyncLock = false;

	UpdateAudioOnlyQualityPresetFromControls();
	SaveDefaultsAudio();
}

void MainWindow::on_audioOnlyQualityPresetComboBox_currentIndexChanged(int index)
{
	if(audioOnlyQualityPresetSyncLock) return;

	audioOnlyQualityPresetSyncLock = true;
	switch(index)
	{
	case AUDIO_QUALITY_PRESET_COMPACT:
		ui->filerate_PD->setCurrentIndex(0); // 48khz
		ui->bitDepthComboBox->setCurrentIndex(0); // 16 bit
		break;
	case AUDIO_QUALITY_PRESET_STANDARD:
		ui->filerate_PD->setCurrentIndex(0); // 48khz
		ui->bitDepthComboBox->setCurrentIndex(1); // 24 bit
		break;
	case AUDIO_QUALITY_PRESET_HIGH:
		ui->filerate_PD->setCurrentIndex(1); // 96khz
		ui->bitDepthComboBox->setCurrentIndex(1); // 24 bit
		break;
	case AUDIO_QUALITY_PRESET_CUSTOM:
	default:
		break;
	}
	audioOnlyQualityPresetSyncLock = false;

	UpdateAudioQualityPresetFromControls();
	SaveDefaultsAudio();
}

void MainWindow::on_filmrate_PD_currentIndexChanged(int index)
{
	Q_UNUSED(index);
	UpdateVideoExportControls();
}

void MainWindow::on_filerate_PD_currentIndexChanged(int index)
{
	Q_UNUSED(index);
	UpdateAudioOnlyQualityPresetFromControls();
	UpdateAudioQualityPresetFromControls();
}

void MainWindow::on_bitDepthComboBox_currentIndexChanged(int index)
{
	Q_UNUSED(index);
	UpdateAudioOnlyQualityPresetFromControls();
	UpdateAudioQualityPresetFromControls();
}

void MainWindow::on_videoAvOffsetCheckBox_toggled(bool checked)
{
	Q_UNUSED(checked);
	SaveExtractOutputSettings();
}

void MainWindow::on_outputRotationComboBox_currentIndexChanged(int index)
{
	Q_UNUSED(index);
	SaveExtractOutputSettings();
}

void MainWindow::on_videoExportModeComboBox_currentIndexChanged(int index)
{
	videoExportMode = ClampRangeInt(index, SIMPLE_EXPORT_FAST, SIMPLE_EXPORT_ULTRA);
	SaveVideoExportSettings();
	UpdateVideoExportControls();
}

void MainWindow::on_videoExportTargetProfileComboBox_currentIndexChanged(int index)
{
	videoTargetProfileMode = ClampRangeInt(
			index,
			VIDEO_TARGET_PROFILE_CUSTOM,
			VIDEO_TARGET_PROFILE_ARCHIVE);
	if(videoTargetProfileMode != VIDEO_TARGET_PROFILE_CUSTOM)
	{
		ApplyVideoTargetProfile(videoTargetProfileMode);
		ApplyVideoContainerExtensionToOutputFilename();
		SaveExtractOutputSettings();
	}
	SaveVideoExportSettings();
	UpdateVideoExportControls();
}

void MainWindow::on_videoExportResolutionComboBox_currentIndexChanged(int index)
{
	videoResolutionMode = ClampRangeInt(
			index, VIDEO_RESOLUTION_SOURCE, VIDEO_RESOLUTION_3840X2160);
	SaveVideoExportSettings();
	UpdateVideoExportControls();
	ApplyExportFormatToPicture();
}

void MainWindow::on_videoExportContainerComboBox_currentIndexChanged(int index)
{
	videoContainerMode = ClampRangeInt(index, VIDEO_CONTAINER_MP4, VIDEO_CONTAINER_MKV);
	ApplyVideoContainerExtensionToOutputFilename();
	SaveVideoExportSettings();
	SaveExtractOutputSettings();
	UpdateVideoExportControls();
}

void MainWindow::on_videoExportCodecComboBox_currentIndexChanged(int index)
{
	videoCodecMode = ClampRangeInt(index, VIDEO_CODEC_H264, VIDEO_CODEC_MPEG4);
	SaveVideoExportSettings();
	UpdateVideoExportControls();
}

void MainWindow::on_videoExportAspectRatioComboBox_currentIndexChanged(int index)
{
	videoAspectRatioMode = ClampRangeInt(
			index, VIDEO_ASPECT_RATIO_SOURCE, VIDEO_ASPECT_RATIO_2_76);
	SaveVideoExportSettings();
	UpdateVideoExportControls();
	ApplyExportFormatToPicture();
}

void MainWindow::on_videoExportPresetComboBox_currentIndexChanged(int index)
{
	videoPresetMode = ClampRangeInt(index, 0, 2);
	SaveVideoExportSettings();
	UpdateVideoExportControls();
}

void MainWindow::on_videoExportQualitySlider_valueChanged(int value)
{
	videoQualityPercent = ClampRangeInt(value, 1, 100);
	SaveVideoExportSettings();
	UpdateVideoExportControls();
}

void MainWindow::on_videoExportAudioBitrateSpinBox_valueChanged(int arg1)
{
	videoAudioBitrateKbps = ClampRangeInt(arg1, 96, 512);
	SaveVideoExportSettings();
	UpdateVideoExportControls();
	UpdateAudioQualityPresetFromControls();
}

void MainWindow::on_queueBatchReportModeComboBox_currentIndexChanged(int index)
{
	queueBatchReportMode = ClampRangeInt(
			index, QUEUE_BATCH_REPORT_OFF, QUEUE_BATCH_REPORT_BOTH);
	SaveExtractOutputSettings();
}

void MainWindow::on_queuePauseResumeButton_clicked()
{
	if(!queueBatchRunning)
		return;
	queueBatchPaused = !queueBatchPaused;
	if(queueBatchPaused)
	{
		ui->queueBatchStatusLabel->setText(
				tr("Batch gepauzeerd. Klik Resume Batch om verder te gaan."));
	}
	else
	{
		ui->queueBatchStatusLabel->setText(
				tr("Batch hervat..."));
	}
	UpdateQueueWidgets();
}

void MainWindow::on_queueSkipCurrentButton_clicked()
{
	if(!queueBatchRunning)
		return;
	queueBatchSkipRequested = true;
	this->requestCancel = true;
	ui->queueBatchStatusLabel->setText(
			tr("Batch: skip huidig item aangevraagd..."));
}

void MainWindow::on_videoExportTestFfmpegButton_clicked()
{
	ffmpegSelfTestBinary.clear();
	ffmpegSelfTestVersion.clear();
	QString error;
	const QString testResult = RunFfmpegSelfTest(&error);
	if(error.isEmpty())
	{
		ui->videoExportFfmpegStatusLabel->setText(testResult);
		QMessageBox::information(
				this,
				tr("FFmpeg-test geslaagd"),
				tr("FFmpeg reageert correct.\n%1").arg(testResult));
	}
	else
	{
		ui->videoExportFfmpegStatusLabel->setText(
				tr("FFmpeg-check mislukt: %1").arg(error));
		QMessageBox::warning(
				this,
				tr("FFmpeg-test mislukt"),
				error);
	}
}

void MainWindow::on_autoOptimizeFramesCheckBox_toggled(bool checked)
{
	autoOptimizeFramesEnabled = checked;
	SaveVideoExportSettings();
	if(checked)
		ApplyAutoOptimizationToFrameControls(true);
	else
		UpdateAutoOptimizationControls();
}

void MainWindow::on_autoOptimizeVideoCheckBox_toggled(bool checked)
{
	autoOptimizeVideoEnabled = checked;
	SaveVideoExportSettings();
	UpdateAutoOptimizationControls();
}

void MainWindow::on_autoOptimizeColorCheckBox_toggled(bool checked)
{
	autoOptimizeColorEnabled = checked;
	SaveVideoExportSettings();
	if(autoOptimizeFramesEnabled)
		ApplyAutoOptimizationToFrameControls(true);
	else
		UpdateAutoOptimizationControls();
}

void MainWindow::on_autoOptimizeProfileComboBox_currentIndexChanged(int index)
{
	autoOptimizeProfileMode = ClampRangeInt(index, 0, 2);
	SaveVideoExportSettings();
	if(autoOptimizeFramesEnabled)
		ApplyAutoOptimizationToFrameControls(true);
	else
		UpdateAutoOptimizationControls();
}

void MainWindow::on_autoOptimizeAnalyzeButton_clicked()
{
	if(!currentFrameTexture)
	{
		QMessageBox::information(
				this,
				tr("Auto-optimalisatie"),
				tr("Laad eerst een bronframe om automatische analyse uit te voeren."));
		return;
	}

	const bool shouldApplyFrameAdjust = autoOptimizeFramesEnabled;
	if(shouldApplyFrameAdjust)
		ApplyAutoOptimizationToFrameControls(true);
	else
		UpdateAutoOptimizationControls();

	if(autoOptimizeVideoEnabled)
	{
		double b = 0.0, c = 1.0, s = 1.0;
		QString summary;
		if(ComputeAutoVideoEqSettings(b, c, s, &summary))
		{
			QMessageBox::information(
					this,
					tr("Video auto-optimalisatie"),
					summary);
		}
	}
}

