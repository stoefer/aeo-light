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

#include "framesnedewindow.h"
#include "appfont.h"
#include "appshortcuts.h"
#include "buttonhelp.h"
#include "mainwindow.h"

#include <QSizePolicy>

#include <QAbstractItemView>
#include <QApplication>
#include <QCheckBox>
#include <QColor>
#include <QColorDialog>
#include <QComboBox>
#include <QCoreApplication>
#include <QFileInfo>
#include <QDoubleSpinBox>
#include <QtMath>
#include <QDateTime>
#include <QDir>
#include <QEvent>
#include <QEventLoop>
#include <QFileDialog>
#include <QFont>
#include <QFrame>
#include <QFontMetrics>
#include <QFormLayout>
#include <QBoxLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QImage>
#include <QInputDialog>
#include <QMessageBox>
#include <QJsonArray>
#include <QKeyEvent>
#include <QMenu>
#include <QJsonDocument>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMouseEvent>
#include <QPalette>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPainter>
#include <QPaintEvent>
#include <QPen>
#include <QProcess>
#include <QShortcut>
#include <QTextStream>
#include <algorithm>
#include <QProcessEnvironment>
#include <QPushButton>
#include <QScrollArea>
#include <QShowEvent>
#include <QSettings>
#include <QSet>
#include <QSignalBlocker>
#include <QSlider>
#include <QSpinBox>
#include <QSplitter>
#include <QStandardPaths>
#include <QTabBar>
#include <QTabWidget>
#include <QTimer>
#include <QTransform>
#include <QListWidgetItem>
#include <QUrl>
#include <QVBoxLayout>
#include <QWidget>

namespace {

const int kPreviewPort = 8765;

QString lastLine(const QByteArray &raw)
{
	const QString text = QString::fromUtf8(raw).trimmed();
	const int nl = text.lastIndexOf('\n');
	return nl < 0 ? text : text.mid(nl + 1).trimmed();
}

bool boxOk(const QJsonObject &box)
{
	return box.value("right").toInt() - box.value("left").toInt() >= 8
			&& box.value("bottom").toInt() - box.value("top").toInt() >= 8;
}

bool sameFaultSet(const QHash<QString, QString> &left, const QHash<QString, QString> &right)
{
	if(left.size() != right.size())
		return false;
	QHash<QString, QString>::const_iterator it = left.constBegin();
	for(; it != left.constEnd(); ++it)
	{
		if(!right.contains(it.key()))
			return false;
	}
	return true;
}

QString buttonChrome(const QString &fill, const QString &ink, const QString &pressed, const QString &disabled)
{
	return QString(
			"QPushButton { background: %1; color: %2; padding: 3px 8px; font-weight: 500;"
			" border: 1px solid #2c2c2c; }"
			"QPushButton:hover { background: %1; }"
			"QPushButton:pressed, QPushButton[held=\"true\"] { background: %3; border: 1px solid #1a1a1a; }"
			"QPushButton:disabled { background: %4; color: #c8c0b0; border: 1px solid #4a4a4a; }")
			.arg(fill, ink, pressed, disabled);
}

void paintButton(QPushButton *button, const QString &fill, const QString &ink, const QString &pressed, const QString &disabled)
{
	button->setStyleSheet(buttonChrome(fill, ink, pressed, disabled));
}

void paintPlain(QPushButton *button)
{
	paintButton(button, "#4e4e4e", "#f2f2f2", "#3a3a3a", "#3a3a3a");
}

void paintColorButton(QPushButton *button, const QString &fill)
{
	button->setStyleSheet(buttonChrome(fill, "#111111", fill, "#4a4a4a"));
}

void paintDanger(QPushButton *button)
{
	paintButton(button, "#8a5a54", "#f3ece8", "#734843", "#6a4a44");
}

void paintDarkRed(QPushButton *button)
{
	paintButton(button, "#6e3434", "#f6e8e8", "#5a2a2a", "#5a3030");
}

void paintDeepBlue(QPushButton *button)
{
	paintButton(button, "#4d678c", "#f4f7ff", "#3c5270", "#3a4a66");
}

void paintSearch(QPushButton *button)
{
	paintButton(button, "#6a8a74", "#f2f2f2", "#587564", "#4f6a58");
}

void paintGold(QPushButton *button)
{
	paintButton(button, "#8a7848", "#f6f0dc", "#706038", "#6a6248");
}

void paintOrange(QPushButton *button)
{
	paintButton(button, "#8a6848", "#f6efe8", "#745438", "#6a5344");
}

void paintOpen(QPushButton *button)
{
	paintButton(button, "#5a7d66", "#f2f2f2", "#4c6c56", "#4a6a58");
}

void paintFresh(QPushButton *button)
{
	paintButton(button, "#667a96", "#f4f7ff", "#556880", "#4a5670");
}

void paintBrown(QPushButton *button)
{
	paintButton(button, "#7a5a42", "#f6efe8", "#644832", "#5a4a40");
}

void rememberPress(QPushButton *button)
{
	button->setProperty("held", true);
	button->style()->unpolish(button);
	button->style()->polish(button);
	button->update();
	QTimer::singleShot(260, button, [button]() {
		button->setProperty("held", false);
		button->style()->unpolish(button);
		button->style()->polish(button);
		button->update();
	});
}

class WholeTabBar : public QTabBar
{
public:
	explicit WholeTabBar(QWidget *parent = 0) : QTabBar(parent) {}

protected:
	QSize tabSizeHint(int index) const
	{
		QSize size = QTabBar::tabSizeHint(index);
		const QFontMetrics metrics(font());
		const int text = metrics.boundingRect(tabText(index)).width();
		// The Windows style draws its own tab margin inside the tab, on top of
		// the stylesheet padding. 36 px leaves the whole label visible.
		size.setWidth(qMax(size.width(), text + 36));
		return size;
	}

	QSize minimumTabSizeHint(int index) const
	{
		return tabSizeHint(index);
	}
};

class WholeTabWidget : public QTabWidget
{
public:
	explicit WholeTabWidget(QWidget *parent = 0) : QTabWidget(parent)
	{
		setTabBar(new WholeTabBar(this));
	}
};

QScrollArea *scrollPage(QWidget *page)
{
	QScrollArea *scroll = new QScrollArea;
	scroll->setWidget(page);
	scroll->setWidgetResizable(true);
	scroll->setFrameShape(QFrame::NoFrame);
	scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
	return scroll;
}

void keepTabTextWhole(QTabWidget *tabs)
{
	QFont font = tabs->tabBar()->font();
	font.setBold(false);
	font.setWeight(QFont::Normal);
	tabs->tabBar()->setFont(font);
	tabs->tabBar()->setExpanding(false);
	tabs->tabBar()->setElideMode(Qt::ElideNone);
	tabs->tabBar()->setUsesScrollButtons(true);
	tabs->tabBar()->setStyleSheet(
			"QTabBar::tab { background: #363636; color: #e8e8e8; padding: 6px 8px;"
			" margin-right: 1px; border: 1px solid #555555; border-bottom: none;"
			" font-weight: 500; }"
			"QTabBar::tab:selected { background: #4f8cc9; color: #ffffff;"
			" border-color: #74a6d8; font-weight: 500; }"
			"QTabBar::tab:hover:!selected { background: #454545; }");
	tabs->tabBar()->updateGeometry();
}

bool darkFrameTheme()
{
	QSettings settings;
	settings.beginGroup("ui");
	const QString theme = settings.value("theme", "light").toString().toLower();
	settings.endGroup();
	if(theme == "dark")
		return true;
	return qApp && qApp->styleSheet().contains(QLatin1String("#2b2b2b"));
}

QString fieldInk()
{
	return darkFrameTheme() ? QString("#f4f4f4") : QString("#1a1a1a");
}

void paintFieldPalette(QWidget *widget)
{
	const bool dark = darkFrameTheme();
	QPalette palette = widget->palette();
	const QColor ink = dark ? QColor("#f4f4f4") : QColor("#1a1a1a");
	const QColor fill = dark ? QColor("#3f3f3f") : QColor("#ffffff");
	const QColor dimFill = dark ? QColor("#4a4a4a") : QColor("#ececec");
	const QColor dimInk = dark ? QColor("#f0f0f0") : QColor("#333333");
	palette.setColor(QPalette::Text, ink);
	palette.setColor(QPalette::WindowText, ink);
	palette.setColor(QPalette::ButtonText, ink);
	palette.setColor(QPalette::Base, fill);
	palette.setColor(QPalette::Window, fill);
	palette.setColor(QPalette::Disabled, QPalette::Text, dimInk);
	palette.setColor(QPalette::Disabled, QPalette::WindowText, dimInk);
	palette.setColor(QPalette::Disabled, QPalette::ButtonText, dimInk);
	palette.setColor(QPalette::Disabled, QPalette::Base, dimFill);
	palette.setColor(QPalette::Disabled, QPalette::Window, dimFill);
	widget->setPalette(palette);
}

void paintDisplay(QLabel *label)
{
	QFont font = label->font();
	font.setBold(true);
	label->setFont(font);
	label->setAlignment(Qt::AlignCenter);
	label->setStyleSheet(QString(
			"QLabel { background: transparent; color: %1; font-weight: 700;"
			" padding: 3px 6px; border: 1px solid #8a8a8a; }").arg(fieldInk()));
}

void paintMeter(QLabel *label, const QString &ink, int pointSize, int border)
{
	QFont font = label->font();
	font.setBold(true);
	font.setPointSize(pointSize);
	label->setFont(font);
	label->setProperty("appFontBasePt", pointSize);
	label->setProperty("appFontBasePx", false);
	label->setAlignment(Qt::AlignCenter);
	const QString style = QString(
			"QLabel { background: transparent; color: %1; font-weight: 800;"
			" font-size: %2pt; padding: 4px 10px; border: %3px solid %1; }")
			.arg(ink)
			.arg(pointSize)
			.arg(border);
	label->setProperty("appFontBaseStyle", style);
	label->setStyleSheet(style);
}

QString etaInk()
{
	return darkFrameTheme() ? QString("#ffd24a") : QString("#9a5b00");
}

void paintFolderDisplay(QLabel *label, const QString &ink)
{
	paintMeter(label, ink, 22, 2);
	label->setMinimumHeight(46);
}

QString sourceFolderInk()
{
	return darkFrameTheme() ? QString("#d08078") : QString("#a33b34");
}

QString outputFolderInk()
{
	return darkFrameTheme() ? QString("#86b894") : QString("#1f7a3a");
}

void paintCount(QLabel *label, bool large, const QString &fill, const QString &ink, const QString &border)
{
	Q_UNUSED(large);
	Q_UNUSED(fill);
	Q_UNUSED(ink);
	Q_UNUSED(border);
	label->setWordWrap(true);
	paintDisplay(label);
}

void paintRangeDisplay(QSpinBox *spin, const QString &caption)
{
	QFont font = spin->font();
	font.setBold(true);
	spin->setFont(font);
	spin->setPrefix(caption);
	spin->setAlignment(Qt::AlignCenter);
	spin->setButtonSymbols(QAbstractSpinBox::NoButtons);
	spin->setStyleSheet(QString(
			"QSpinBox { background: transparent; color: %1; font-weight: 700;"
			" padding: 3px 6px; border: 1px solid #8a8a8a; }"
			"QSpinBox:disabled { color: %1; }"
			"QSpinBox QLineEdit { color: %1; background: transparent; }").arg(fieldInk()));
	paintFieldPalette(spin);
}

void paintEta(QLabel *label)
{
	label->setWordWrap(true);
	paintMeter(label, etaInk(), 16, 2);
	label->setText(QObject::tr("Resterende tijd: -"));
}

void paintTopEta(QLabel *label, int maxWidth = 0)
{
	label->setWordWrap(false);
	if(label->text().isEmpty())
		label->setText(QObject::tr("Resterende tijd: -"));
	int point = 28;
	int need = 280;
	while(true)
	{
		paintMeter(label, etaInk(), point, 2);
		label->setMinimumHeight(56);
		const int idleWidth = label->fontMetrics().horizontalAdvance(QObject::tr("Resterende tijd: -"));
		const int textWidth = label->fontMetrics().horizontalAdvance(label->text());
		need = qMax(280, qMax(idleWidth, textWidth) + 28);
		if(maxWidth <= 0 || need <= maxWidth || point <= 18)
			break;
		point -= 1;
	}
	label->setMinimumWidth(maxWidth > 0 ? qMin(need, maxWidth) : need);
	label->setSizePolicy(QSizePolicy::Minimum, QSizePolicy::Preferred);
	label->updateGeometry();
}

QJsonObject blankImprint()
{
	QJsonObject item;
	item.insert("text", QString());
	item.insert("place", QString("bottom-center"));
	item.insert("shift", 0);
	item.insert("start", 1);
	item.insert("end", 1000000);
	item.insert("transparency", 0);
	item.insert("color", QString("#ffffff"));
	item.insert("size", 36);
	return item;
}

QString formatDuration(qint64 milliseconds)
{
	qint64 seconds = qMax(qint64(1), milliseconds / 1000);
	const qint64 minutes = seconds / 60;
	const qint64 rest = seconds % 60;
	if(minutes < 60)
	{
		if(rest)
			return QObject::tr("%1 min %2 s").arg(minutes).arg(rest);
		return QObject::tr("%1 min").arg(minutes);
	}
	const qint64 hours = minutes / 60;
	const qint64 minuteRest = minutes % 60;
	if(minuteRest)
		return QObject::tr("%1 u %2 min").arg(hours).arg(minuteRest);
	return QObject::tr("%1 u").arg(hours);
}

QProcessEnvironment pythonEnvironment()
{
	QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
	env.insert("PYTHONUNBUFFERED", "1");
	env.insert("PYTHONIOENCODING", "utf-8");
	env.insert("PYTHONUTF8", "1");
	QSettings settings;
	settings.beginGroup("default-folder");
	QString projects = settings.value("frame-crop-project").toString().trimmed();
	if(projects.isEmpty())
		projects = settings.value("project").toString().trimmed();
	settings.endGroup();
	if(!projects.isEmpty())
		env.insert("FRAMESNEDE_PROJECTS", projects);
	return env;
}

} // namespace

static int clampByte(int value)
{
	return qBound(0, value, 255);
}

static int lumaOf(int red, int green, int blue)
{
	return qRound(0.299 * red + 0.587 * green + 0.114 * blue);
}

static double meanLuma(const QImage &image)
{
	double sum = 0.0;
	const int count = qMax(1, image.width() * image.height());
	for(int y = 0; y < image.height(); ++y)
	{
		const QRgb *line = reinterpret_cast<const QRgb *>(image.constScanLine(y));
		for(int x = 0; x < image.width(); ++x)
			sum += lumaOf(qRed(line[x]), qGreen(line[x]), qBlue(line[x]));
	}
	return sum / count;
}

static void rgbToYuv(int red, int green, int blue, int &y, int &u, int &v)
{
	y = clampByte(qRound(0.299 * red + 0.587 * green + 0.114 * blue));
	u = clampByte(qRound(128.0 - 0.168736 * red - 0.331264 * green + 0.5 * blue));
	v = clampByte(qRound(128.0 + 0.5 * red - 0.418688 * green - 0.081312 * blue));
}

static QRgb yuvToRgb(int y, int u, int v)
{
	const double du = u - 128.0;
	const double dv = v - 128.0;
	return qRgb(
			clampByte(qRound(y + 1.402 * dv)),
			clampByte(qRound(y - 0.344136 * du - 0.714136 * dv)),
			clampByte(qRound(y + 1.772 * du)));
}

static int mapRange(int value, int low, int high, int outLow, int outHigh)
{
	if(high <= low)
		return value;
	if(value <= low)
		return outLow;
	if(value >= high)
		return outHigh;
	return outLow + qRound((value - low) * (outHigh - outLow) / double(qMax(1, high - low)));
}

static QImage autoContrast(const QImage &image)
{
	// Zelfde rekensom als het uitgesneden bestand: 1 procent van de
	// donkerste en lichtste pixels telt niet mee. Anders houden een witte
	// inprint of een paar stofjes het beeld vlak.
	int histogram[3][256];
	for(int channel = 0; channel < 3; ++channel)
	{
		for(int value = 0; value < 256; ++value)
			histogram[channel][value] = 0;
	}
	for(int y = 0; y < image.height(); ++y)
	{
		const QRgb *line = reinterpret_cast<const QRgb *>(image.constScanLine(y));
		for(int x = 0; x < image.width(); ++x)
		{
			++histogram[0][qRed(line[x])];
			++histogram[1][qGreen(line[x])];
			++histogram[2][qBlue(line[x])];
		}
	}
	const int pixels = image.width() * image.height();
	int lut[3][256];
	for(int channel = 0; channel < 3; ++channel)
	{
		int cut = pixels * 1 / 100;
		for(int low = 0; low < 256 && cut > 0; ++low)
		{
			if(cut > histogram[channel][low])
			{
				cut -= histogram[channel][low];
				histogram[channel][low] = 0;
			}
			else
			{
				histogram[channel][low] -= cut;
				cut = 0;
			}
		}
		cut = pixels * 1 / 100;
		for(int high = 255; high >= 0 && cut > 0; --high)
		{
			if(cut > histogram[channel][high])
			{
				cut -= histogram[channel][high];
				histogram[channel][high] = 0;
			}
			else
			{
				histogram[channel][high] -= cut;
				cut = 0;
			}
		}
		int low = 0;
		int high = 255;
		while(low < 256 && histogram[channel][low] == 0)
			++low;
		while(high >= 0 && histogram[channel][high] == 0)
			--high;
		if(low >= 256 || high < 0 || high <= low)
		{
			for(int value = 0; value < 256; ++value)
				lut[channel][value] = value;
			continue;
		}
		const double scale = 255.0 / double(high - low);
		const double offset = -low * scale;
		for(int value = 0; value < 256; ++value)
			lut[channel][value] = clampByte(int(value * scale + offset));
	}
	QImage stretched = image;
	for(int y = 0; y < image.height(); ++y)
	{
		const QRgb *src = reinterpret_cast<const QRgb *>(image.constScanLine(y));
		QRgb *dst = reinterpret_cast<QRgb *>(stretched.scanLine(y));
		for(int x = 0; x < image.width(); ++x)
		{
			dst[x] = qRgb(
					lut[0][qRed(src[x])],
					lut[1][qGreen(src[x])],
					lut[2][qBlue(src[x])]);
		}
	}
	return stretched;
}

static QImage applyColorYuv(const QImage &image, const QJsonObject &item)
{
	const bool useY = item.value("y").toBool(true);
	const bool useU = item.value("u").toBool(true);
	const bool useV = item.value("v").toBool(true);
	const QString levels = item.value("levels").toString();
	QImage out = image.convertToFormat(QImage::Format_RGB32);
	int yMin = 255;
	int yMax = 0;
	double uSum = 0.0;
	double vSum = 0.0;
	const int count = qMax(1, out.width() * out.height());
	for(int y = 0; y < out.height(); ++y)
	{
		const QRgb *line = reinterpret_cast<const QRgb *>(out.constScanLine(y));
		for(int x = 0; x < out.width(); ++x)
		{
			int yy, uu, vv;
			rgbToYuv(qRed(line[x]), qGreen(line[x]), qBlue(line[x]), yy, uu, vv);
			yMin = qMin(yMin, yy);
			yMax = qMax(yMax, yy);
			uSum += uu;
			vSum += vv;
		}
	}
	const int uShift = 128 - qRound(uSum / count);
	const int vShift = 128 - qRound(vSum / count);
	const int gainLow = qMax(yMin, 16);
	const int gainHigh = qMin(yMax, 235);
	for(int y = 0; y < out.height(); ++y)
	{
		QRgb *line = reinterpret_cast<QRgb *>(out.scanLine(y));
		for(int x = 0; x < out.width(); ++x)
		{
			int yy, uu, vv;
			rgbToYuv(qRed(line[x]), qGreen(line[x]), qBlue(line[x]), yy, uu, vv);
			const int baseY = yy;
			const int baseU = uu;
			const int baseV = vv;
			if(levels == QLatin1String("pc_to_tv"))
			{
				yy = mapRange(yy, 0, 255, 16, 235);
				uu = mapRange(uu, 0, 255, 16, 240);
				vv = mapRange(vv, 0, 255, 16, 240);
			}
			else if(levels == QLatin1String("tv_to_pc"))
			{
				yy = mapRange(yy, 16, 235, 0, 255);
				uu = mapRange(uu, 16, 240, 0, 255);
				vv = mapRange(vv, 16, 240, 0, 255);
			}
			if(item.value("autowhite").toBool())
			{
				uu = clampByte(uu + uShift);
				vv = clampByte(vv + vShift);
			}
			if(item.value("autogain").toBool() && gainHigh > gainLow)
				yy = mapRange(yy, gainLow, gainHigh, 16, 235);
			if(item.value("clip_tv").toBool())
			{
				yy = qBound(16, yy, 235);
				uu = qBound(16, uu, 240);
				vv = qBound(16, vv, 240);
			}
			if(!useY)
				yy = baseY;
			if(!useU)
				uu = baseU;
			if(!useV)
				vv = baseV;
			line[x] = yuvToRgb(yy, uu, vv);
		}
	}
	return out;
}

static QImage applyFrameFilters(QImage image, const QJsonArray &filters)
{
	if(image.isNull() || filters.isEmpty())
		return image;
	QImage current = image.convertToFormat(QImage::Format_RGB32);
	for(int i = 0; i < filters.size(); ++i)
	{
		const QJsonObject item = filters.at(i).toObject();
		const QString kind = item.value("id").toString();
		if(kind == QLatin1String("crop"))
		{
			const int left = item.value("left").toInt();
			const int right = item.value("right").toInt();
			const int top = item.value("top").toInt();
			const int bottom = item.value("bottom").toInt();
			const int width = current.width();
			const int height = current.height();
			const int x0 = qMin(left, qMax(0, width - 2));
			const int y0 = qMin(top, qMax(0, height - 2));
			const int x1 = qMax(x0 + 2, width - right);
			const int y1 = qMax(y0 + 2, height - bottom);
			if(x1 > x0 && y1 > y0)
				current = current.copy(x0, y0, x1 - x0, y1 - y0);
		}
		else if(kind == QLatin1String("resize"))
		{
			int wantW = item.value("width").toInt();
			int wantH = item.value("height").toInt();
			if(wantW <= 0 && wantH <= 0)
				continue;
			if(wantW <= 0)
				wantW = qMax(2, qRound(current.width() * wantH / double(qMax(1, current.height()))));
			if(wantH <= 0)
				wantH = qMax(2, qRound(current.height() * wantW / double(qMax(1, current.width()))));
			current = current.scaled(wantW, wantH, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
		}
		else if(kind == QLatin1String("rotate"))
		{
			QTransform turn;
			turn.rotate(item.value("value").toInt(90));
			current = current.transformed(turn, Qt::SmoothTransformation);
		}
		else if(kind == QLatin1String("flip_h"))
			current = current.mirrored(true, false);
		else if(kind == QLatin1String("flip_v"))
			current = current.mirrored(false, true);
		else if(kind == QLatin1String("greyscale"))
		{
			for(int y = 0; y < current.height(); ++y)
			{
				QRgb *line = reinterpret_cast<QRgb *>(current.scanLine(y));
				for(int x = 0; x < current.width(); ++x)
				{
					const int grey = qGray(line[x]);
					line[x] = qRgb(grey, grey, grey);
				}
			}
		}
		else if(kind == QLatin1String("color_yuv"))
			current = applyColorYuv(current, item);
		else if(kind == QLatin1String("brightness") || kind == QLatin1String("contrast")
				|| kind == QLatin1String("saturation") || kind == QLatin1String("gamma")
				|| kind == QLatin1String("invert"))
		{
			double value = item.value("value").toDouble();
			double gamma = kind == QLatin1String("gamma") ? qMax(0.2, value) : 1.0;
			if(item.value("auto").toBool() && kind == QLatin1String("brightness"))
				value = (128.0 - meanLuma(current)) * 100.0 / 255.0;
			else if(item.value("auto").toBool() && kind == QLatin1String("contrast"))
			{
				current = autoContrast(current);
				continue;
			}
			else if(item.value("auto").toBool() && kind == QLatin1String("gamma"))
			{
				const double mean = meanLuma(current) / 255.0;
				gamma = (mean <= 0.02 || mean >= 0.98) ? 1.0 : qBound(0.2, qLn(mean) / qLn(0.5), 3.0);
			}
			for(int y = 0; y < current.height(); ++y)
			{
				QRgb *line = reinterpret_cast<QRgb *>(current.scanLine(y));
				for(int x = 0; x < current.width(); ++x)
				{
					int r = qRed(line[x]);
					int g = qGreen(line[x]);
					int b = qBlue(line[x]);
					if(kind == QLatin1String("invert"))
					{
						r = 255 - r;
						g = 255 - g;
						b = 255 - b;
					}
					else if(kind == QLatin1String("brightness"))
					{
						const int add = qRound(value * 255.0 / 100.0);
						r += add;
						g += add;
						b += add;
					}
					else if(kind == QLatin1String("contrast"))
					{
						const double factor = 1.0 + value / 100.0;
						r = qRound((r - 128) * factor + 128);
						g = qRound((g - 128) * factor + 128);
						b = qRound((b - 128) * factor + 128);
					}
					else if(kind == QLatin1String("saturation"))
					{
						const int grey = qGray(r, g, b);
						const double factor = 1.0 + value / 100.0;
						r = qRound(grey + (r - grey) * factor);
						g = qRound(grey + (g - grey) * factor);
						b = qRound(grey + (b - grey) * factor);
					}
					else
					{
						r = qRound(qPow(r / 255.0, 1.0 / gamma) * 255.0);
						g = qRound(qPow(g / 255.0, 1.0 / gamma) * 255.0);
						b = qRound(qPow(b / 255.0, 1.0 / gamma) * 255.0);
					}
					line[x] = qRgb(clampByte(r), clampByte(g), clampByte(b));
				}
			}
		}
		else if(kind == QLatin1String("blur") || kind == QLatin1String("sharpen") || kind == QLatin1String("denoise"))
		{
			const int radius = kind == QLatin1String("denoise")
					? qMax(1, item.value("value").toInt(3) / 2)
					: qMax(1, qRound(item.value("value").toDouble(1.0)));
			QImage next = current;
			for(int y = 0; y < current.height(); ++y)
			{
				QRgb *line = reinterpret_cast<QRgb *>(next.scanLine(y));
				for(int x = 0; x < current.width(); ++x)
				{
					int r = 0;
					int g = 0;
					int b = 0;
					int n = 0;
					for(int oy = -radius; oy <= radius; ++oy)
					{
						const int sy = qBound(0, y + oy, current.height() - 1);
						const QRgb *src = reinterpret_cast<const QRgb *>(current.constScanLine(sy));
						for(int ox = -radius; ox <= radius; ++ox)
						{
							const int sx = qBound(0, x + ox, current.width() - 1);
							r += qRed(src[sx]);
							g += qGreen(src[sx]);
							b += qBlue(src[sx]);
							++n;
						}
					}
					r /= n;
					g /= n;
					b /= n;
					if(kind == QLatin1String("sharpen"))
					{
						const QRgb was = current.pixel(x, y);
						const double amount = item.value("value").toDouble(1.0);
						r = qRound(qRed(was) + (qRed(was) - r) * amount);
						g = qRound(qGreen(was) + (qGreen(was) - g) * amount);
						b = qRound(qBlue(was) + (qBlue(was) - b) * amount);
					}
					line[x] = qRgb(clampByte(r), clampByte(g), clampByte(b));
				}
			}
			current = next;
		}
	}
	return current;
}

QString fillCornerName(const QString &side, const QRect &rect, int midX, int midY)
{
	if(side == QLatin1String("left") || side == QLatin1String("right"))
	{
		const bool top = rect.center().y() < midY;
		return side + QLatin1Char('-') + (top ? QString("top") : QString("bottom"));
	}
	if(side == QLatin1String("top") || side == QLatin1String("bottom"))
	{
		const bool left = rect.center().x() < midX;
		return (left ? QString("left-") : QString("right-")) + side;
	}
	return QString();
}

class FrameSnedeView : public QWidget
{
public:
	enum DragKind {
		DragNone = 0,
		DragLeft,
		DragRight,
		DragTop,
		DragBottom,
		DragMove,
		DragMoveX,
		DragMoveY,
		DragPerfMove,
		DragPerfLeft,
		DragPerfRight,
		DragPerfTop,
		DragPerfBottom
	};

	struct Stamp {
		QString text;
		QString place;
		QString color;
		int shift = 0;
		int size = 36;
		int transparency = 0;
		int start = 1;
		int end = 1000000;
	};

	struct FillHole {
		QRect rect;
		QString side;
	};

	std::function<void(int, int, int, int)> onOffsets;
	std::function<void(int, int, int, int)> onRepair;
	std::function<void(int, int, int, int)> onFrame;
	std::function<void(int, int, int, int)> onHole;
	std::function<void(int, int, int, int)> onSecond;
	std::function<void(int, int, int, int)> onPartner;
	std::function<void()> onEditStart;
	std::function<void()> onEditEnd;
	std::function<void(const QString &, int, int, int, int)> onFillAdjust;
	std::function<void()> onFillConfirm;
	std::function<void()> onFillBack;
	std::function<void(int, int, int, int, int)> onSpotAdjust;
	std::function<void(int, int, int, int, int)> onCloneAdjust;

	struct Mark {
		QString text;
		QString logo;
		QString place;
		QString color;
		int shift = 0;
		int size = 28;
		int logoSize = 80;
		int transparency = 40;
	};

	explicit FrameSnedeView(QWidget *parent = 0)
		: QWidget(parent)
	{
		setMouseTracking(true);
		setMinimumSize(360, 280);
		setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
	}

	void clearImage()
	{
		image = QImage();
		update();
	}

	void setImage(const QImage &next, int width, int height)
	{
		image = next;
		if(width > 0 && height > 0)
		{
			fullW = width;
			fullH = height;
		}
		update();
	}

	void setPerforation(bool present, const QRect &rect)
	{
		showHole = present;
		hole = rect;
		update();
	}

	void setPartner(bool present, const QRect &rect)
	{
		showPartner = present;
		partner = rect;
		update();
	}

	void setSecond(bool present, const QRect &rect)
	{
		showSecond = present;
		second = rect;
		update();
	}

	void setCrop(bool present, int ax, int ay, int cropLeft, int cropRight,
			int cropTop, int cropBottom, bool resize, bool move)
	{
		haveCrop = present;
		anchorX = ax;
		anchorY = ay;
		left = cropLeft;
		right = cropRight;
		top = cropTop;
		bottom = cropBottom;
		resizeEdges = resize;
		moveCrop = move;
		update();
	}

	void setStamps(const QList<Stamp> &next, int frameNumber)
	{
		stamps = next;
		stampFrame = frameNumber < 1 ? 1 : frameNumber;
		update();
	}

	void setWatermark(const Mark &next)
	{
		watermark = next;
		update();
	}

	void setRepairMode(bool on)
	{
		repairMode = on;
		if(!on)
			draggingRepair = false;
		update();
	}

	void setDrawFrame(bool on)
	{
		drawFrame = on;
		if(!on)
			draggingFrame = false;
		setCursor(on ? Qt::CrossCursor : Qt::ArrowCursor);
		update();
	}

	void setHoleDraggable(bool on)
	{
		holeDraggable = on;
	}

	struct RepairPatch
	{
		QRect dest;
		QRect source;
		bool neighbor = false;
		bool spot = false;
	};

	void setRepair(bool present, int x0, int y0, int x1, int y1)
	{
		repairs.clear();
		if(present)
		{
			RepairPatch patch;
			patch.dest = QRect(QPoint(qMin(x0, x1), qMin(y0, y1)), QPoint(qMax(x0, x1) - 1, qMax(y0, y1) - 1));
			patch.neighbor = true;
			repairs.append(patch);
		}
		haveRepair = !repairs.isEmpty();
		update();
	}

	void setRepairs(const QList<RepairPatch> &next)
	{
		repairs = next;
		haveRepair = !repairs.isEmpty();
		update();
	}

	void setSpotFill(int fromFrame, int toFrame, int feather)
	{
		spotFrom = qMax(1, fromFrame);
		spotTo = qMax(spotFrom, toFrame);
		spotFeather = qMax(0, feather);
		update();
	}

	void setPendingRepair(bool present, int x0, int y0, int x1, int y1)
	{
		havePending = present;
		pendingX0 = qMin(x0, x1);
		pendingY0 = qMin(y0, y1);
		pendingX1 = qMax(x0, x1);
		pendingY1 = qMax(y0, y1);
		update();
	}

	void setRepairFeather(int pixels)
	{
		repairFeather = qMax(0, pixels);
		update();
	}

	void setSideInners(int leftEdge, int rightEdge)
	{
		leftInner = leftEdge;
		rightInner = rightEdge;
		update();
	}

	void setFillGuide(int step, const QString &corner)
	{
		fillStep = step;
		fillActiveCorner = corner;
		update();
	}

	void setMaskView(bool hide, const QString &focus)
	{
		hideMasks = hide;
		maskFocus = focus;
		update();
	}

	bool maskShown(const QString &which) const
	{
		return !hideMasks || maskFocus == which;
	}

	void setCloneRects(const QList<QRect> &next)
	{
		cloneRects = next;
		update();
	}

	void setFill(bool on, const QList<FillHole> &holes, bool leftTopSet, const QRect &leftTopSource,
			bool leftBottomSet, const QRect &leftBottomSource, bool rightTopSet, const QRect &rightTopSource,
			bool rightBottomSet, const QRect &rightBottomSource)
	{
		fillOn = on;
		fillHoles = holes;
		fillLeftTopSet = leftTopSet;
		fillLeftTop = leftTopSource;
		fillLeftBottomSet = leftBottomSet;
		fillLeftBottom = leftBottomSource;
		fillRightTopSet = rightTopSet;
		fillRightTop = rightTopSource;
		fillRightBottomSet = rightBottomSet;
		fillRightBottom = rightBottomSource;
		update();
	}

	bool fillSourceFor(const QString &corner, QRect *source) const
	{
		if(corner == QLatin1String("left-top") && fillLeftTopSet)
		{
			*source = fillLeftTop;
			return true;
		}
		if(corner == QLatin1String("left-bottom") && fillLeftBottomSet)
		{
			*source = fillLeftBottom;
			return true;
		}
		if(corner == QLatin1String("right-top") && fillRightTopSet)
		{
			*source = fillRightTop;
			return true;
		}
		if(corner == QLatin1String("right-bottom") && fillRightBottomSet)
		{
			*source = fillRightBottom;
			return true;
		}
		return false;
	}

	void setFilters(const QJsonArray &next, bool preview)
	{
		filters = next;
		showFilters = preview;
		update();
	}

protected:
	void paintEvent(QPaintEvent *)
	{
		QPainter painter(this);
		painter.fillRect(rect(), QColor(20, 20, 20));
		const QRectF dest = fitted();
		QImage shown = repairedImage();
		if(showFilters && haveCrop && !filters.isEmpty() && !shown.isNull() && fullW > 0 && fullH > 0)
		{
			const double sx = shown.width() / double(fullW);
			const double sy = shown.height() / double(fullH);
			const int x0 = qBound(0, qRound((anchorX + left) * sx), shown.width());
			const int y0 = qBound(0, qRound((anchorY + top) * sy), shown.height());
			const int x1 = qBound(0, qRound((anchorX + right) * sx), shown.width());
			const int y1 = qBound(0, qRound((anchorY + bottom) * sy), shown.height());
			if(x1 - x0 >= 2 && y1 - y0 >= 2)
			{
				QImage piece = applyFrameFilters(shown.copy(x0, y0, x1 - x0, y1 - y0), filters);
				if(!piece.isNull())
				{
					QPainter cropPaint(&shown);
					cropPaint.drawImage(QRect(x0, y0, x1 - x0, y1 - y0), piece);
				}
			}
		}
		if(!shown.isNull() && !dest.isNull())
		{
			painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
			painter.drawImage(dest, shown);
		}
		if(maskShown(QString("crop")) && showPartner && !partner.isNull())
		{
			painter.setPen(QPen(QColor("#8dcea0"), 2.0, Qt::DashLine));
			painter.setBrush(QColor(141, 206, 160, 28));
			painter.drawRect(fullToWidget(
					partner.x(), partner.y(), partner.x() + partner.width(), partner.y() + partner.height()));
		}
		if(maskShown(QString("crop")) && showSecond && !second.isNull())
		{
			painter.setPen(QPen(QColor("#b7f0c8"), 2.5));
			painter.setBrush(QColor(183, 240, 200, 36));
			painter.drawRect(fullToWidget(
					second.x(), second.y(), second.x() + second.width(), second.y() + second.height()));
		}
		if(maskShown(QString("crop")) && showHole && !hole.isNull())
		{
			painter.setPen(QPen(QColor("#6fce8c"), 2.5));
			painter.setBrush(QColor(111, 206, 140, 48));
			painter.drawRect(fullToWidget(hole.x(), hole.y(), hole.x() + hole.width(), hole.y() + hole.height()));
		}
		if(haveCrop)
		{
			const QRectF crop = fullToWidget(
					anchorX + left, anchorY + top, anchorX + right, anchorY + bottom);
			if(maskShown(QString("crop")))
			{
				painter.setPen(QPen(QColor("#f0c14a"), 2));
				painter.setBrush(Qt::NoBrush);
				painter.drawRect(crop);
			}
			paintStamps(painter, crop);
			paintWatermark(painter, crop);
		}
		if(draggingFrame && maskShown(QString("frame")))
		{
			painter.setPen(QPen(QColor("#f0c14a"), 2, Qt::DashLine));
			painter.setBrush(QColor(240, 193, 74, 36));
			painter.drawRect(fullToWidget(
					qMin(dragX0, dragX1), qMin(dragY0, dragY1),
					qMax(dragX0, dragX1) + 1, qMax(dragY0, dragY1) + 1));
		}
		for(int i = 0; maskShown(QString("clone")) && i < cloneRects.size(); ++i)
		{
			const QRect &rect = cloneRects.at(i);
			painter.setPen(QPen(QColor("#f0a0d0"), 2));
			painter.setBrush(QColor(240, 160, 208, 40));
			painter.drawRect(fullToWidget(rect.left(), rect.top(), rect.right() + 1, rect.bottom() + 1));
		}
		if(fillOn && maskShown(QString("fill")))
		{
			const QRect sources[4] = { fillLeftTop, fillLeftBottom, fillRightTop, fillRightBottom };
			const bool set[4] = { fillLeftTopSet, fillLeftBottomSet, fillRightTopSet, fillRightBottomSet };
			painter.setBrush(Qt::NoBrush);
			const QString corners[4] = {
				QString("left-top"), QString("left-bottom"), QString("right-top"), QString("right-bottom")
			};
			for(int i = 0; i < 4; ++i)
			{
				if(!set[i])
					continue;
				const bool active = fillStep > 0 && corners[i] == fillActiveCorner;
				painter.setPen(QPen(active ? QColor("#e23b3b") : QColor("#9ad7ff"), active ? 3 : 2,
						active ? Qt::SolidLine : Qt::DashLine));
				painter.drawRect(fullToWidget(sources[i].left(), sources[i].top(),
						sources[i].right() + 1, sources[i].bottom() + 1));
			}
		}
		for(int i = 0; i < repairs.size(); ++i)
		{
			const RepairPatch &patch = repairs.at(i);
			if(!maskShown(patch.spot ? QString("spot") : QString("repair")))
				continue;
			painter.setPen(QPen(QColor(patch.spot ? "#f2b36d" : "#7fd4ff"), 2));
			painter.setBrush(Qt::NoBrush);
			painter.drawRect(fullToWidget(patch.dest.left(), patch.dest.top(), patch.dest.right() + 1, patch.dest.bottom() + 1));
			if(!patch.neighbor && patch.source.width() > 1 && patch.source.height() > 1)
			{
				painter.setPen(QPen(QColor("#e07a2f"), 2, Qt::DashLine));
				painter.drawRect(fullToWidget(patch.source.left(), patch.source.top(), patch.source.right() + 1, patch.source.bottom() + 1));
			}
		}
		if(havePending && maskShown(QString("repair")))
		{
			painter.setPen(QPen(QColor("#7fd4ff"), 2, Qt::DashLine));
			painter.setBrush(Qt::NoBrush);
			painter.drawRect(fullToWidget(pendingX0, pendingY0, pendingX1, pendingY1));
		}
		if(draggingRepair && (!hideMasks || maskFocus != QLatin1String("crop")))
		{
			painter.setPen(QPen(QColor("#7fd4ff"), 2));
			painter.setBrush(Qt::NoBrush);
			painter.drawRect(fullToWidget(
					qMin(dragX0, dragX1), qMin(dragY0, dragY1),
					qMax(dragX0, dragX1) + 1, qMax(dragY0, dragY1) + 1));
		}
	}

	void mousePressEvent(QMouseEvent *event)
	{
		if(event->button() == Qt::RightButton)
		{
			if(onFillBack)
				onFillBack();
			return;
		}
		if(event->button() != Qt::LeftButton)
			return;
		if(drawFrame)
		{
			if(onEditStart)
				onEditStart();
			const QPointF full = widgetToFull(event->pos());
			draggingFrame = true;
			dragX0 = dragX1 = qRound(full.x());
			dragY0 = dragY1 = qRound(full.y());
			update();
			return;
		}
		if(fillStep != 1 && beginAdjust(event->pos()))
		{
			if(onEditStart)
				onEditStart();
			adjustMoved = false;
			return;
		}
		if(fillStep == 2)
			return;
		if(repairMode)
		{
			if(onEditStart)
				onEditStart();
			const QPointF full = widgetToFull(event->pos());
			draggingRepair = true;
			dragX0 = dragX1 = qRound(full.x());
			dragY0 = dragY1 = qRound(full.y());
			return;
		}
		const DragKind holeHit = hitHole(event->pos());
		if(holeHit != DragNone)
		{
			if(onEditStart)
				onEditStart();
			drag = holeHit;
			dragSecond = false;
			dragPartner = false;
			origin = widgetToFull(event->pos());
			baseHole = hole;
			return;
		}
		const DragKind secondHit = hitSecond(event->pos());
		if(secondHit != DragNone)
		{
			if(onEditStart)
				onEditStart();
			drag = secondHit;
			dragSecond = true;
			dragPartner = false;
			origin = widgetToFull(event->pos());
			baseHole = second;
			return;
		}
		const DragKind partnerHit = hitPartner(event->pos());
		if(partnerHit != DragNone)
		{
			if(onEditStart)
				onEditStart();
			drag = partnerHit;
			dragSecond = false;
			dragPartner = true;
			origin = widgetToFull(event->pos());
			baseHole = partner;
			return;
		}
		drag = hit(event->pos());
		dragSecond = false;
		dragPartner = false;
		if(drag == DragNone)
			return;
		if(onEditStart)
			onEditStart();
		origin = widgetToFull(event->pos());
		baseL = left;
		baseR = right;
		baseT = top;
		baseB = bottom;
		baseAx = anchorX;
		baseAy = anchorY;
	}

	void mouseMoveEvent(QMouseEvent *event)
	{
		if(adjustingRect)
		{
			adjustMoved = true;
			moveAdjust(widgetToFull(event->pos()));
			return;
		}
		if(draggingFrame || draggingRepair)
		{
			const QPointF full = widgetToFull(event->pos());
			dragX1 = qRound(full.x());
			dragY1 = qRound(full.y());
			update();
			return;
		}
		if(drag == DragPerfMove || drag == DragPerfLeft || drag == DragPerfRight
				|| drag == DragPerfTop || drag == DragPerfBottom)
		{
			moveHole(widgetToFull(event->pos()));
			return;
		}
		if(drag == DragNone)
		{
			updateCursor(event->pos());
			return;
		}
		const QPointF now = widgetToFull(event->pos());
		int l = baseL;
		int r = baseR;
		int t = baseT;
		int b = baseB;
		if(drag == DragMove || drag == DragMoveX || drag == DragMoveY)
		{
			const int dx = qRound(now.x() - origin.x());
			const int dy = qRound(now.y() - origin.y());
			if(drag == DragMove || drag == DragMoveX)
			{
				l += dx;
				r += dx;
			}
			if(drag == DragMove || drag == DragMoveY)
			{
				t += dy;
				b += dy;
			}
		}
		else
		{
			const int fx = qRound(now.x());
			const int fy = qRound(now.y());
			if(drag == DragLeft)
				l = qMin(fx - baseAx, r - 8);
			else if(drag == DragRight)
				r = qMax(fx - baseAx, l + 8);
			else if(drag == DragTop)
				t = qMin(fy - baseAy, b - 8);
			else if(drag == DragBottom)
				b = qMax(fy - baseAy, t + 8);
		}
		if(onOffsets)
			onOffsets(l, r, t, b);
	}

	void mouseReleaseEvent(QMouseEvent *event)
	{
		if(event->button() != Qt::LeftButton)
			return;
		if(adjustingRect)
		{
			const bool moved = adjustMoved;
			finishAdjust();
			if(onEditEnd)
				onEditEnd();
			update();
			if(fillStep == 2 && !moved && onFillConfirm)
				onFillConfirm();
			return;
		}
		if(fillStep == 2 && event->button() == Qt::LeftButton && onFillConfirm)
		{
			onFillConfirm();
			return;
		}
		if(draggingFrame || draggingRepair)
		{
			const bool frame = draggingFrame;
			draggingFrame = false;
			draggingRepair = false;
			const int x0 = qMin(dragX0, dragX1);
			const int y0 = qMin(dragY0, dragY1);
			const int x1 = qMax(dragX0, dragX1) + 1;
			const int y1 = qMax(dragY0, dragY1) + 1;
			const int minSpan = frame ? 8 : 4;
			if(x1 - x0 >= minSpan && y1 - y0 >= minSpan)
			{
				if(frame && onFrame)
					onFrame(x0, y0, x1, y1);
				else if(!frame && onRepair)
					onRepair(x0, y0, x1, y1);
			}
			if(onEditEnd)
				onEditEnd();
			update();
			return;
		}
		if(dragPartner && onPartner && !partner.isNull())
			onPartner(partner.x(), partner.y(), partner.width(), partner.height());
		drag = DragNone;
		dragSecond = false;
		dragPartner = false;
		if(onEditEnd)
			onEditEnd();
		updateCursor(event->pos());
	}

	void leaveEvent(QEvent *)
	{
		if(drag == DragNone)
			unsetCursor();
	}

private:
	QRectF fitted() const
	{
		if(fullW < 1 || fullH < 1 || width() < 2 || height() < 2)
			return QRectF();
		const double scale = qMin(width() / double(fullW), height() / double(fullH));
		const double w = fullW * scale;
		const double h = fullH * scale;
		return QRectF((width() - w) / 2.0, (height() - h) / 2.0, w, h);
	}

	QPointF widgetToFull(const QPoint &pos) const
	{
		const QRectF dest = fitted();
		if(dest.width() < 1.0 || dest.height() < 1.0)
			return QPointF();
		return QPointF(
				(pos.x() - dest.left()) / dest.width() * fullW,
				(pos.y() - dest.top()) / dest.height() * fullH);
	}

	QRectF fullToWidget(int x0, int y0, int x1, int y1) const
	{
		const QRectF dest = fitted();
		if(dest.width() < 1.0 || fullW < 1 || fullH < 1)
			return QRectF();
		const double sx = dest.width() / fullW;
		const double sy = dest.height() / fullH;
		return QRectF(
				QPointF(dest.left() + x0 * sx, dest.top() + y0 * sy),
				QPointF(dest.left() + x1 * sx, dest.top() + y1 * sy)).normalized();
	}

	void moveHole(const QPointF &now)
	{
		if(baseHole.isNull())
			return;
		const int fx = qRound(now.x());
		const int fy = qRound(now.y());
		const int ox = qRound(origin.x());
		const int oy = qRound(origin.y());
		int x = baseHole.x();
		int y = baseHole.y();
		int w = baseHole.width();
		int h = baseHole.height();
		const int right = x + w;
		const int bottom = y + h;
		if(drag == DragPerfMove)
		{
			x += fx - ox;
			y += fy - oy;
		}
		else if(drag == DragPerfLeft)
		{
			x = qMin(x + (fx - ox), right - 8);
			w = right - x;
		}
		else if(drag == DragPerfRight)
			w = qMax(8, (right + (fx - ox)) - x);
		else if(drag == DragPerfTop)
		{
			y = qMin(y + (fy - oy), bottom - 8);
			h = bottom - y;
		}
		else if(drag == DragPerfBottom)
			h = qMax(8, (bottom + (fy - oy)) - y);
		if(fullW > 0 && fullH > 0)
		{
			w = qBound(8, w, fullW);
			h = qBound(8, h, fullH);
			x = qBound(0, x, fullW - w);
			y = qBound(0, y, fullH - h);
		}
		if(dragPartner)
		{
			partner = QRect(x, y, w, h);
			update();
			return;
		}
		if(dragSecond)
		{
			if(onSecond)
				onSecond(x, y, w, h);
			return;
		}
		if(onHole)
			onHole(x, y, w, h);
	}

	int hitBox(const QPoint &pos, const QRect &rect) const
	{
		if(rect.width() < 2 || rect.height() < 2)
			return 0;
		const QRectF box = fullToWidget(rect.left(), rect.top(), rect.right() + 1, rect.bottom() + 1);
		if(box.isNull())
			return 0;
		const double thresh = 10.0;
		const bool yNear = pos.y() >= box.top() - thresh && pos.y() <= box.bottom() + thresh;
		const bool xNear = pos.x() >= box.left() - thresh && pos.x() <= box.right() + thresh;
		int edge = 0;
		double best = thresh + 1.0;
		if(yNear)
		{
			const double dl = qAbs(pos.x() - box.left());
			const double dr = qAbs(pos.x() - box.right());
			if(dl < best)
			{
				best = dl;
				edge = 2;
			}
			if(dr < best)
			{
				best = dr;
				edge = 3;
			}
		}
		if(xNear)
		{
			const double dt = qAbs(pos.y() - box.top());
			const double db = qAbs(pos.y() - box.bottom());
			if(dt < best)
			{
				best = dt;
				edge = 4;
			}
			if(db < best)
			{
				best = db;
				edge = 5;
			}
		}
		if(edge != 0 && best <= thresh)
			return edge;
		if(box.contains(pos))
			return 1;
		return 0;
	}

	bool beginAdjust(const QPoint &pos)
	{
		adjustKind = 0;
		adjustIndex = -1;
		adjustCorner.clear();
		const QString corners[4] = {
			QString("left-top"), QString("left-bottom"), QString("right-top"), QString("right-bottom")
		};
		const QRect sources[4] = { fillLeftTop, fillLeftBottom, fillRightTop, fillRightBottom };
		const bool set[4] = { fillLeftTopSet, fillLeftBottomSet, fillRightTopSet, fillRightBottomSet };
		if(fillOn && fillStep != 1)
		{
			for(int i = 0; i < 4; ++i)
			{
				if(!set[i])
					continue;
				if(fillStep == 2 && corners[i] != fillActiveCorner)
					continue;
				const int hit = hitBox(pos, sources[i]);
				if(hit == 0)
					continue;
				adjustKind = 1;
				adjustCorner = corners[i];
				adjustBase = sources[i];
				adjustDrag = hit;
				adjustOrigin = widgetToFull(pos);
				adjustingRect = true;
				return true;
			}
		}
		for(int i = repairs.size() - 1; i >= 0; --i)
		{
			if(!repairs.at(i).spot)
				continue;
			const int hit = hitBox(pos, repairs.at(i).dest);
			if(hit == 0)
				continue;
			adjustKind = 2;
			adjustIndex = i;
			adjustBase = repairs.at(i).dest;
			adjustDrag = hit;
			adjustOrigin = widgetToFull(pos);
			adjustingRect = true;
			return true;
		}
		for(int i = cloneRects.size() - 1; i >= 0; --i)
		{
			const int hit = hitBox(pos, cloneRects.at(i));
			if(hit == 0)
				continue;
			adjustKind = 3;
			adjustIndex = i;
			adjustBase = cloneRects.at(i);
			adjustDrag = hit;
			adjustOrigin = widgetToFull(pos);
			adjustingRect = true;
			return true;
		}
		return false;
	}

	void moveAdjust(const QPointF &now)
	{
		int left = adjustBase.left();
		int top = adjustBase.top();
		int right = adjustBase.right() + 1;
		int bottom = adjustBase.bottom() + 1;
		const int dx = qRound(now.x() - adjustOrigin.x());
		const int dy = qRound(now.y() - adjustOrigin.y());
		if(adjustDrag == 1)
		{
			left += dx;
			right += dx;
			top += dy;
			bottom += dy;
		}
		else if(adjustDrag == 2)
			left = qMin(qRound(now.x()), right - 4);
		else if(adjustDrag == 3)
			right = qMax(qRound(now.x()), left + 4);
		else if(adjustDrag == 4)
			top = qMin(qRound(now.y()), bottom - 4);
		else if(adjustDrag == 5)
			bottom = qMax(qRound(now.y()), top + 4);
		if(fullW > 0)
		{
			const int width = right - left;
			const int height = bottom - top;
			left = qBound(0, left, qMax(0, fullW - width));
			top = qBound(0, top, qMax(0, fullH - height));
			right = left + width;
			bottom = top + height;
		}
		const QRect next(QPoint(left, top), QPoint(right - 1, bottom - 1));
		if(adjustKind == 1)
		{
			if(adjustCorner == QLatin1String("left-bottom"))
				fillLeftBottom = next;
			else if(adjustCorner == QLatin1String("right-top"))
				fillRightTop = next;
			else if(adjustCorner == QLatin1String("right-bottom"))
				fillRightBottom = next;
			else
				fillLeftTop = next;
		}
		else if(adjustKind == 2 && adjustIndex >= 0 && adjustIndex < repairs.size())
			repairs[adjustIndex].dest = next;
		else if(adjustKind == 3 && adjustIndex >= 0 && adjustIndex < cloneRects.size())
			cloneRects[adjustIndex] = next;
		update();
	}

	void finishAdjust()
	{
		adjustingRect = false;
		if(adjustKind == 1 && onFillAdjust)
		{
			QRect rect = fillLeftTop;
			if(adjustCorner == QLatin1String("left-bottom"))
				rect = fillLeftBottom;
			else if(adjustCorner == QLatin1String("right-top"))
				rect = fillRightTop;
			else if(adjustCorner == QLatin1String("right-bottom"))
				rect = fillRightBottom;
			onFillAdjust(adjustCorner, rect.left(), rect.top(), rect.right() + 1, rect.bottom() + 1);
		}
		else if(adjustKind == 2 && onSpotAdjust && adjustIndex >= 0 && adjustIndex < repairs.size())
		{
			int spotIndex = -1;
			for(int i = 0; i <= adjustIndex; ++i)
			{
				if(repairs.at(i).spot)
					++spotIndex;
			}
			const QRect rect = repairs.at(adjustIndex).dest;
			onSpotAdjust(spotIndex, rect.left(), rect.top(), rect.right() + 1, rect.bottom() + 1);
		}
		else if(adjustKind == 3 && onCloneAdjust && adjustIndex >= 0 && adjustIndex < cloneRects.size())
		{
			const QRect rect = cloneRects.at(adjustIndex);
			onCloneAdjust(adjustIndex, rect.left(), rect.top(), rect.right() + 1, rect.bottom() + 1);
		}
		adjustKind = 0;
	}

	DragKind hitHole(const QPoint &pos) const
	{
		if(!holeDraggable || !showHole || hole.isNull())
			return DragNone;
		const QRectF box = fullToWidget(hole.x(), hole.y(), hole.x() + hole.width(), hole.y() + hole.height());
		if(box.isNull())
			return DragNone;
		const double thresh = 14.0;
		const bool yNear = pos.y() >= box.top() - thresh && pos.y() <= box.bottom() + thresh;
		const bool xNear = pos.x() >= box.left() - thresh && pos.x() <= box.right() + thresh;
		DragKind edge = DragNone;
		double best = thresh + 1.0;
		if(yNear)
		{
			const double dl = qAbs(pos.x() - box.left());
			const double dr = qAbs(pos.x() - box.right());
			if(dl < best)
			{
				best = dl;
				edge = DragPerfLeft;
			}
			if(dr < best)
			{
				best = dr;
				edge = DragPerfRight;
			}
		}
		if(xNear)
		{
			const double dt = qAbs(pos.y() - box.top());
			const double db = qAbs(pos.y() - box.bottom());
			if(dt < best)
			{
				best = dt;
				edge = DragPerfTop;
			}
			if(db < best)
			{
				best = db;
				edge = DragPerfBottom;
			}
		}
		if(edge != DragNone && best <= thresh)
			return edge;
		if(box.contains(pos))
			return DragPerfMove;
		return DragNone;
	}

	DragKind hitSecond(const QPoint &pos) const
	{
		if(!holeDraggable || !showSecond || second.isNull())
			return DragNone;
		const QRectF box = fullToWidget(
				second.x(), second.y(), second.x() + second.width(), second.y() + second.height());
		if(box.isNull())
			return DragNone;
		const double thresh = 14.0;
		const bool yNear = pos.y() >= box.top() - thresh && pos.y() <= box.bottom() + thresh;
		const bool xNear = pos.x() >= box.left() - thresh && pos.x() <= box.right() + thresh;
		DragKind edge = DragNone;
		double best = thresh + 1.0;
		if(yNear)
		{
			const double dl = qAbs(pos.x() - box.left());
			const double dr = qAbs(pos.x() - box.right());
			if(dl < best)
			{
				best = dl;
				edge = DragPerfLeft;
			}
			if(dr < best)
			{
				best = dr;
				edge = DragPerfRight;
			}
		}
		if(xNear)
		{
			const double dt = qAbs(pos.y() - box.top());
			const double db = qAbs(pos.y() - box.bottom());
			if(dt < best)
			{
				best = dt;
				edge = DragPerfTop;
			}
			if(db < best)
			{
				best = db;
				edge = DragPerfBottom;
			}
		}
		if(edge != DragNone && best <= thresh)
			return edge;
		if(box.contains(pos))
			return DragPerfMove;
		return DragNone;
	}

	DragKind hitPartner(const QPoint &pos) const
	{
		if(!holeDraggable || !showPartner || partner.isNull())
			return DragNone;
		const QRectF box = fullToWidget(
				partner.x(), partner.y(), partner.x() + partner.width(), partner.y() + partner.height());
		if(box.isNull())
			return DragNone;
		const double thresh = 14.0;
		const bool yNear = pos.y() >= box.top() - thresh && pos.y() <= box.bottom() + thresh;
		const bool xNear = pos.x() >= box.left() - thresh && pos.x() <= box.right() + thresh;
		DragKind edge = DragNone;
		double best = thresh + 1.0;
		if(yNear)
		{
			const double dl = qAbs(pos.x() - box.left());
			const double dr = qAbs(pos.x() - box.right());
			if(dl < best)
			{
				best = dl;
				edge = DragPerfLeft;
			}
			if(dr < best)
			{
				best = dr;
				edge = DragPerfRight;
			}
		}
		if(xNear)
		{
			const double dt = qAbs(pos.y() - box.top());
			const double db = qAbs(pos.y() - box.bottom());
			if(dt < best)
			{
				best = dt;
				edge = DragPerfTop;
			}
			if(db < best)
			{
				best = db;
				edge = DragPerfBottom;
			}
		}
		if(edge != DragNone && best <= thresh)
			return edge;
		if(box.contains(pos))
			return DragPerfMove;
		return DragNone;
	}

	DragKind hit(const QPoint &pos) const
	{
		if(!haveCrop)
			return DragNone;
		const QRectF box = fullToWidget(anchorX + left, anchorY + top, anchorX + right, anchorY + bottom);
		if(box.isNull())
			return DragNone;
		const double thresh = 8.0;
		const bool yNear = pos.y() >= box.top() - thresh && pos.y() <= box.bottom() + thresh;
		const bool xNear = pos.x() >= box.left() - thresh && pos.x() <= box.right() + thresh;
		DragKind edge = DragNone;
		double best = thresh + 1.0;
		if(yNear)
		{
			const double dl = qAbs(pos.x() - box.left());
			const double dr = qAbs(pos.x() - box.right());
			if(dl < best)
			{
				best = dl;
				edge = DragLeft;
			}
			if(dr < best)
			{
				best = dr;
				edge = DragRight;
			}
		}
		if(xNear)
		{
			const double dt = qAbs(pos.y() - box.top());
			const double db = qAbs(pos.y() - box.bottom());
			if(dt < best)
			{
				best = dt;
				edge = DragTop;
			}
			if(db < best)
			{
				best = db;
				edge = DragBottom;
			}
		}
		if(edge != DragNone && best <= thresh)
		{
			if(resizeEdges)
				return edge;
			if(moveCrop)
				return (edge == DragLeft || edge == DragRight) ? DragMoveX : DragMoveY;
			return DragNone;
		}
		if((moveCrop || resizeEdges) && box.contains(pos))
			return DragMove;
		return DragNone;
	}

	void featherPatch(QImage &copy, const QImage &original, int x0, int y0, int x1, int y1, double sx, int feather = -1) const
	{
		const int featherPxSource = feather < 0 ? repairFeather : feather;
		int featherPx = qRound(featherPxSource * sx);
		if(featherPxSource > 0 && featherPx < 1)
			featherPx = 1;
		if(featherPx <= 0)
			return;
		for(int y = y0; y < y1; ++y)
		{
			const int dy = qMin(y - y0, y1 - 1 - y);
			for(int x = x0; x < x1; ++x)
			{
				const int dist = qMin(dy, qMin(x - x0, x1 - 1 - x));
				if(dist >= featherPx)
					continue;
				double amount = (dist + 0.5) / double(featherPx);
				if(amount > 1.0)
					amount = 1.0;
				const double weight = amount * amount * (3.0 - 2.0 * amount);
				const QRgb was = original.pixel(x, y);
				const QRgb now = copy.pixel(x, y);
				auto mix = [&](int filled, int before) {
					return qBound(0, qRound(weight * filled + (1.0 - weight) * before), 255);
				};
				copy.setPixel(x, y, qRgba(
						mix(qRed(now), qRed(was)),
						mix(qGreen(now), qGreen(was)),
						mix(qBlue(now), qBlue(was)),
						255));
			}
		}
	}

	void fillSideStrip(QImage &copy, const QImage &original, int x0, int x1, int y0, int y1, bool fromRight) const
	{
		if(x1 - x0 < 2 || y1 - y0 < 2)
			return;
		const int span = x1 - x0;
		for(int offset = 0; offset < span; ++offset)
		{
			const int dest = fromRight ? x1 - 1 - offset : x0 + offset;
			const int source = fromRight
					? qMin(original.width() - 1, x1 + offset)
					: qMax(0, x0 - 1 - offset);
			for(int y = y0; y < y1; ++y)
				copy.setPixel(dest, y, original.pixel(source, y));
		}
	}

	QImage repairedImage() const
	{
		if(image.isNull() || fullW < 1 || fullH < 1 || !haveCrop)
			return image;
		const double sx = image.width() / double(fullW);
		const double sy = image.height() / double(fullH);
		const int cropX0 = qBound(0, qRound((anchorX + left) * sx), image.width());
		const int cropX1 = qBound(0, qRound((anchorX + right) * sx), image.width());
		const int cropY0 = qBound(0, qRound((anchorY + top) * sy), image.height());
		const int cropY1 = qBound(0, qRound((anchorY + bottom) * sy), image.height());
		if(repairs.isEmpty() && (!fillOn || fillHoles.isEmpty()))
			return image;
		QImage copy = image.convertToFormat(QImage::Format_ARGB32);
		const QImage original = copy;
		if(fillOn)
		{
			for(int i = 0; i < fillHoles.size(); ++i)
			{
				const FillHole &hole = fillHoles.at(i);
				if(hole.side != QLatin1String("left") && hole.side != QLatin1String("right")
						&& hole.side != QLatin1String("top") && hole.side != QLatin1String("bottom"))
					continue;
				const int marginX = qMax(2, (hole.rect.width() + 7) / 8);
				const int marginY = qMax(2, (hole.rect.height() + 7) / 8);
				int x0 = qBound(cropX0, qRound((hole.rect.left() - marginX) * sx), cropX1);
				int y0 = qBound(cropY0, qRound((hole.rect.top() - marginY) * sy), cropY1);
				int x1 = qBound(cropX0, qRound((hole.rect.right() + 1 + marginX) * sx), cropX1);
				int y1 = qBound(cropY0, qRound((hole.rect.bottom() + 1 + marginY) * sy), cropY1);
				if(x1 - x0 < 2 || y1 - y0 < 2)
					continue;
				int sx0 = 0;
				int sy0 = 0;
				int sx1 = 0;
				int sy1 = 0;
				QRect source;
				const int midX = anchorX + (left + right) / 2;
				const int midY = anchorY + (top + bottom) / 2;
				const QString corner = fillCornerName(hole.side, hole.rect, midX, midY);
				const bool manual = fillSourceFor(corner, &source);
				if(manual)
				{
					sx0 = qBound(cropX0, qRound(source.left() * sx), cropX1);
					sy0 = qBound(cropY0, qRound(source.top() * sy), cropY1);
					sx1 = qBound(cropX0, qRound((source.right() + 1) * sx), cropX1);
					sy1 = qBound(cropY0, qRound((source.bottom() + 1) * sy), cropY1);
				}
				else
				{
					const int spanX = x1 - x0;
					const int spanY = y1 - y0;
					sx0 = x0;
					sx1 = x1;
					sy0 = y0;
					sy1 = y1;
					if(hole.side == QLatin1String("left"))
					{
						sx0 = x1;
						sx1 = sx0 + spanX;
					}
					else if(hole.side == QLatin1String("right"))
					{
						sx1 = x0;
						sx0 = sx1 - spanX;
					}
					else if(hole.side == QLatin1String("top"))
					{
						sy0 = y1;
						sy1 = sy0 + spanY;
					}
					else
					{
						sy1 = y0;
						sy0 = sy1 - spanY;
					}
					if(sx0 < cropX0)
					{
						sx1 -= sx0 - cropX0;
						sx0 = cropX0;
					}
					if(sx1 > cropX1)
					{
						sx0 -= sx1 - cropX1;
						sx1 = cropX1;
					}
					if(sy0 < cropY0)
					{
						sy1 -= sy0 - cropY0;
						sy0 = cropY0;
					}
					if(sy1 > cropY1)
					{
						sy0 -= sy1 - cropY1;
						sy1 = cropY1;
					}
					sx0 = qBound(cropX0, sx0, cropX1);
					sy0 = qBound(cropY0, sy0, cropY1);
					sx1 = qBound(cropX0, qMax(sx0 + 1, sx1), cropX1);
					sy1 = qBound(cropY0, qMax(sy0 + 1, sy1), cropY1);
				}
				const int srcW = sx1 - sx0;
				const int srcH = sy1 - sy0;
				if(srcW < 1 || srcH < 1)
					continue;
				for(int y = 0; y < y1 - y0; ++y)
				{
					const int sourceY = sy0 + qMin(srcH - 1, y * srcH / (y1 - y0));
					for(int x = 0; x < x1 - x0; ++x)
					{
						const int sourceX = sx0 + qMin(srcW - 1, x * srcW / (x1 - x0));
						copy.setPixel(x0 + x, y0 + y, original.pixel(sourceX, sourceY));
					}
				}
				featherPatch(copy, original, x0, y0, x1, y1, sx);
			}
		}
		for(int i = 0; i < repairs.size(); ++i)
		{
			const RepairPatch &patch = repairs.at(i);
			int x0 = qBound(0, qRound(patch.dest.left() * sx), copy.width());
			int x1 = qBound(0, qRound((patch.dest.right() + 1) * sx), copy.width());
			int y0 = qBound(0, qRound(patch.dest.top() * sy), copy.height());
			int y1 = qBound(0, qRound((patch.dest.bottom() + 1) * sy), copy.height());
			if(x1 - x0 < 2 || y1 - y0 < 2)
				continue;
			if(patch.spot && (stampFrame < spotFrom || stampFrame > spotTo))
				continue;
			if(!patch.neighbor)
			{
				int sx0 = qBound(0, qRound(patch.source.left() * sx), original.width());
				int sx1 = qBound(0, qRound((patch.source.right() + 1) * sx), original.width());
				int sy0 = qBound(0, qRound(patch.source.top() * sy), original.height());
				int sy1 = qBound(0, qRound((patch.source.bottom() + 1) * sy), original.height());
				const int destW = x1 - x0;
				const int destH = y1 - y0;
				const int srcW = sx1 - sx0;
				const int srcH = sy1 - sy0;
				if(srcW < 1 || srcH < 1)
					continue;
				for(int y = 0; y < destH; ++y)
				{
					const int sourceY = sy0 + qMin(srcH - 1, y * srcH / destH);
					for(int x = 0; x < destW; ++x)
					{
						const int sourceX = sx0 + qMin(srcW - 1, x * srcW / destW);
						copy.setPixel(x0 + x, y0 + y, original.pixel(sourceX, sourceY));
					}
				}
			}
			else
			{
				const double centerX = (anchorX + (left + right) / 2.0) * sx;
				const double centerY = (anchorY + (top + bottom) / 2.0) * sy;
				const double midX = (x0 + x1) / 2.0;
				const double midY = (y0 + y1) / 2.0;
				const double towardX = centerX - midX;
				const double towardY = centerY - midY;
				const int spanX = x1 - x0;
				const int spanY = y1 - y0;
				if(qAbs(towardX) >= qAbs(towardY))
				{
					if(towardX >= 0)
					{
						for(int offset = 0; offset < spanX; ++offset)
						{
							const int source = qMin(original.width() - 1, x1 + offset);
							for(int y = y0; y < y1; ++y)
								copy.setPixel(x0 + offset, y, original.pixel(source, y));
						}
					}
					else
					{
						for(int offset = 0; offset < spanX; ++offset)
						{
							const int source = qMax(0, x0 - spanX + offset);
							for(int y = y0; y < y1; ++y)
								copy.setPixel(x0 + offset, y, original.pixel(source, y));
						}
					}
				}
				else if(towardY >= 0)
				{
					for(int offset = 0; offset < spanY; ++offset)
					{
						const int source = qMin(original.height() - 1, y1 + offset);
						for(int x = x0; x < x1; ++x)
							copy.setPixel(x, y0 + offset, original.pixel(x, source));
					}
				}
				else
				{
					for(int offset = 0; offset < spanY; ++offset)
					{
						const int source = qMax(0, y0 - spanY + offset);
						for(int x = x0; x < x1; ++x)
							copy.setPixel(x, y0 + offset, original.pixel(x, source));
					}
				}
			}
			featherPatch(copy, original, x0, y0, x1, y1, sx, patch.spot ? spotFeather : repairFeather);
		}
		return copy;
	}

	void paintStamps(QPainter &painter, const QRectF &crop)
	{
		if(stamps.isEmpty() || crop.width() < 4.0 || right - left < 8)
			return;
		painter.save();
		painter.setClipRect(crop);
		const double scale = crop.width() / double(right - left);
		const int margin = qMax(2, qRound(12.0 * scale));
		const QRectF area = crop.adjusted(margin, margin, -margin, -margin);
		for(int i = 0; i < stamps.size(); ++i)
		{
			const Stamp &stamp = stamps.at(i);
			const QString text = stamp.text.trimmed();
			if(text.isEmpty() || stamp.transparency >= 100)
				continue;
			if(stampFrame < stamp.start || stampFrame > stamp.end)
				continue;
			QFont font = painter.font();
			font.setPixelSize(qMax(8, qRound(stamp.size * scale)));
			painter.setFont(font);
			QColor color(stamp.color);
			if(!color.isValid())
				color = QColor("#ffffff");
			color.setAlpha(qRound((100 - stamp.transparency) * 255.0 / 100.0));
			painter.setPen(color);
			Qt::Alignment align = Qt::AlignHCenter | Qt::AlignVCenter;
			const QString place = stamp.place;
			if(place.endsWith("left"))
				align = Qt::AlignLeft;
			else if(place.endsWith("right"))
				align = Qt::AlignRight;
			else
				align = Qt::AlignHCenter;
			if(place.startsWith("top"))
				align |= Qt::AlignTop;
			else if(place.startsWith("bottom"))
				align |= Qt::AlignBottom;
			else
				align |= Qt::AlignVCenter;
			painter.drawText(area.translated(0, stamp.shift * scale), align, text);
		}
		painter.restore();
	}

	void paintWatermark(QPainter &painter, const QRectF &crop)
	{
		if(crop.width() < 4.0 || right - left < 8 || watermark.transparency >= 100)
			return;
		const QString text = watermark.text.trimmed();
		const bool haveLogo = !watermark.logo.isEmpty() && QFileInfo(watermark.logo).isFile();
		if(text.isEmpty() && !haveLogo)
			return;
		painter.save();
		painter.setClipRect(crop);
		const double scale = crop.width() / double(right - left);
		const int margin = qMax(2, qRound(12.0 * scale));
		const QRectF area = crop.adjusted(margin, margin, -margin, -margin);
		const int alpha = qRound((100 - watermark.transparency) * 255.0 / 100.0);
		Qt::Alignment align = Qt::AlignHCenter | Qt::AlignVCenter;
		const QString place = watermark.place;
		if(place.endsWith("left"))
			align = Qt::AlignLeft;
		else if(place.endsWith("right"))
			align = Qt::AlignRight;
		else
			align = Qt::AlignHCenter;
		if(place.startsWith("top"))
			align |= Qt::AlignTop;
		else if(place.startsWith("bottom"))
			align |= Qt::AlignBottom;
		else
			align |= Qt::AlignVCenter;
		if(haveLogo)
		{
			QImage logo(watermark.logo);
			if(!logo.isNull())
			{
				const int limit = qMax(8, qRound(watermark.logoSize * scale));
				logo = logo.scaled(limit, limit, Qt::KeepAspectRatio, Qt::SmoothTransformation);
				QRect box(0, 0, logo.width(), logo.height());
				box.moveCenter(area.center().toPoint());
				if(align & Qt::AlignLeft)
					box.moveLeft(qRound(area.left()));
				else if(align & Qt::AlignRight)
					box.moveRight(qRound(area.right()));
				if(align & Qt::AlignTop)
					box.moveTop(qRound(area.top()) + qRound(watermark.shift * scale));
				else if(align & Qt::AlignBottom)
					box.moveBottom(qRound(area.bottom()) + qRound(watermark.shift * scale));
				else
					box.moveTop(box.top() + qRound(watermark.shift * scale));
				painter.setOpacity(alpha / 255.0);
				painter.drawImage(box, logo);
				painter.setOpacity(1.0);
			}
		}
		if(!text.isEmpty())
		{
			QFont font = painter.font();
			font.setPixelSize(qMax(8, qRound(watermark.size * scale)));
			painter.setFont(font);
			QColor color(watermark.color);
			if(!color.isValid())
				color = QColor("#ffffff");
			color.setAlpha(alpha);
			painter.setPen(color);
			painter.drawText(area.translated(0, qRound(watermark.shift * scale)), align, text);
		}
		painter.restore();
	}

	void updateCursor(const QPoint &pos)
	{
		if(drawFrame)
		{
			setCursor(Qt::CrossCursor);
			return;
		}
		const DragKind holeKind = hitHole(pos);
		const DragKind secondKind = holeKind != DragNone ? DragNone : hitSecond(pos);
		const DragKind partnerKind = (holeKind != DragNone || secondKind != DragNone) ? DragNone : hitPartner(pos);
		const DragKind kind = holeKind != DragNone ? holeKind
				: (secondKind != DragNone ? secondKind : (partnerKind != DragNone ? partnerKind : hit(pos)));
		if(kind == DragPerfLeft || kind == DragPerfRight)
			setCursor(Qt::SizeHorCursor);
		else if(kind == DragPerfTop || kind == DragPerfBottom)
			setCursor(Qt::SizeVerCursor);
		else if(kind == DragPerfMove)
			setCursor(Qt::SizeAllCursor);
		else if(kind == DragLeft || kind == DragRight || kind == DragMoveX)
			setCursor(Qt::SizeHorCursor);
		else if(kind == DragTop || kind == DragBottom || kind == DragMoveY)
			setCursor(Qt::SizeVerCursor);
		else if(kind == DragMove)
			setCursor(Qt::SizeAllCursor);
		else
			unsetCursor();
	}

	QImage image;
	QRect hole;
	QPointF origin;
	int fullW = 0;
	int fullH = 0;
	int anchorX = 0;
	int anchorY = 0;
	int left = 0;
	int right = 0;
	int top = 0;
	int bottom = 0;
	int baseL = 0;
	int baseR = 0;
	int baseT = 0;
	int baseB = 0;
	int baseAx = 0;
	int baseAy = 0;
	bool showHole = false;
	bool showPartner = false;
	bool showSecond = false;
	bool dragSecond = false;
	bool dragPartner = false;
	QRect partner;
	QRect second;
	bool haveCrop = false;
	bool resizeEdges = false;
	bool moveCrop = false;
	bool repairMode = false;
	bool haveRepair = false;
	bool havePending = false;
	bool draggingRepair = false;
	QList<RepairPatch> repairs;
	QList<QRect> cloneRects;
	bool hideMasks = false;
	QString maskFocus;
	int fillStep = 0;
	QString fillActiveCorner;
	bool adjustMoved = false;
	bool adjustingRect = false;
	int adjustDrag = 0;
	int adjustKind = 0;
	int adjustIndex = -1;
	QString adjustCorner;
	QRect adjustBase;
	QPointF adjustOrigin;
	bool drawFrame = false;
	bool draggingFrame = false;
	bool holeDraggable = true;
	QRect baseHole;
	DragKind drag = DragNone;
	QList<Stamp> stamps;
	Mark watermark;
	int stampFrame = 1;
	int pendingX0 = 0;
	int pendingY0 = 0;
	int pendingX1 = 0;
	int pendingY1 = 0;
	int repairFeather = 20;
	int spotFeather = 20;
	int spotFrom = 1;
	int spotTo = 1;
	int leftInner = -1;
	int rightInner = -1;
	bool fillOn = true;
	QList<FillHole> fillHoles;
	bool fillLeftTopSet = false;
	bool fillLeftBottomSet = false;
	bool fillRightTopSet = false;
	bool fillRightBottomSet = false;
	QRect fillLeftTop;
	QRect fillLeftBottom;
	QRect fillRightTop;
	QRect fillRightBottom;
	bool showFilters = false;
	QJsonArray filters;
	int dragX0 = 0;
	int dragY0 = 0;
	int dragX1 = 0;
	int dragY1 = 0;
};

FrameSnedeWindow::FrameSnedeWindow(const QString &folder, QWidget *parent, bool asPage)
	: QDialog(parent), appFolder(folder), embedded(asPage)
{
	if(asPage)
	{
		setWindowFlags(Qt::Widget);
		setSizeGripEnabled(false);
		setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
	}
	else
	{
		setWindowFlags(Qt::Window
				| Qt::WindowTitleHint
				| Qt::WindowSystemMenuHint
				| Qt::WindowMinimizeButtonHint
				| Qt::WindowMaximizeButtonHint
				| Qt::WindowCloseButtonHint);
		resize(1180, 740);
	}
	setWindowTitle(tr("Frame crop"));
	net = new QNetworkAccessManager(this);
	pollTimer = new QTimer(this);
	pollTimer->setInterval(400);
	armTimer = new QTimer(this);
	armTimer->setSingleShot(true);
	armTimer->setInterval(5000);
	connect(pollTimer, &QTimer::timeout, this, [this]() { pollOnce(); });
	connect(armTimer, &QTimer::timeout, this, [this]() {
		confirmKind = ConfirmNone;
		paintButtons();
	});
	projectSaveTimer = new QTimer(this);
	projectSaveTimer->setInterval(1500);
	connect(projectSaveTimer, &QTimer::timeout, this, [this]() {
		if(!projectSaved || holdingProjectSave || jobActive || !engineReady)
			return;
		const QByteArray now = QJsonDocument(projectPayload()).toJson(QJsonDocument::Compact);
		if(now == lastProjectPayload)
			return;
		saveOpenProject();
	});
	projectSaveTimer->start();
	buildUi();
	startEngine();
}

void FrameSnedeWindow::reject()
{
	if(embedded)
		return;
	QDialog::reject();
}

namespace {

template <typename Widget>
Widget *i18n(Widget *widget, const char *source)
{
	widget->setProperty("i18nSource", QByteArray(source));
	widget->setText(QCoreApplication::translate("QDialog", source));
	return widget;
}

void addI18nRow(QFormLayout *form, const char *source, QWidget *field)
{
	QWidget *parent = form->parentWidget() ? form->parentWidget() : field;
	form->addRow(i18n(new QLabel(parent), source), field);
}

void addI18nRow(QFormLayout *form, const char *source, QLayout *field)
{
	QWidget *parent = form->parentWidget();
	form->addRow(i18n(new QLabel(parent), source), field);
}

void addI18nItem(QComboBox *box, const char *source, const QString &data)
{
	box->addItem(QCoreApplication::translate("QDialog", source), data);
	QStringList sources = box->property("i18nItems").toStringList();
	sources.append(QString::fromUtf8(source));
	box->setProperty("i18nItems", sources);
}

QGroupBox *i18nGroup(QWidget *parent, const char *source)
{
	QGroupBox *box = new QGroupBox(parent);
	box->setProperty("i18nSource", QByteArray(source));
	box->setTitle(QCoreApplication::translate("QDialog", source));
	box->setStyleSheet(
			"QGroupBox { border: 1px solid #8a8a8a;"
			" margin-top: 12px; padding: 8px 4px 4px 4px; }"
			"QGroupBox::title { subcontrol-origin: margin; left: 8px; padding: 0 4px; color: #f2d48a; }"
			"QGroupBox::indicator { width: 12px; height: 12px; }"
			"QGroupBox::indicator:checked { background: #f2d48a; border: 1px solid #8a8a8a; }"
			"QGroupBox::indicator:unchecked { background: transparent; border: 1px solid #8a8a8a; }");
	return box;
}

void makeCollapsible(QGroupBox *group)
{
	if(!group || group->property("collapsible").toBool() || !group->layout())
		return;
	QLayout *oldLayout = group->layout();
	QWidget *body = new QWidget();
	body->setObjectName(QStringLiteral("groupBody"));
	body->setLayout(oldLayout);
	QVBoxLayout *outer = new QVBoxLayout(group);
	outer->setContentsMargins(4, 6, 4, 4);
	outer->addWidget(body);
	group->setCheckable(true);
	group->setChecked(true);
	group->setProperty("collapsible", true);
	group->setToolTip(QCoreApplication::translate("QDialog", "Samenklappen"));
	int stretch = 0;
	if(group->parentWidget())
	{
		if(QBoxLayout *parentBox = qobject_cast<QBoxLayout *>(group->parentWidget()->layout()))
		{
			const int index = parentBox->indexOf(group);
			if(index >= 0)
				stretch = parentBox->stretch(index);
		}
	}
	if(stretch == 0)
		group->setSizePolicy(group->sizePolicy().horizontalPolicy(), QSizePolicy::Maximum);
	group->setProperty("openVPolicy", int(group->sizePolicy().verticalPolicy()));
	QObject::connect(group, &QGroupBox::toggled, group, [group, body](bool on) {
		body->setVisible(on);
		if(on)
			group->setSizePolicy(group->sizePolicy().horizontalPolicy(),
					QSizePolicy::Policy(group->property("openVPolicy").toInt()));
		else
			group->setSizePolicy(group->sizePolicy().horizontalPolicy(), QSizePolicy::Maximum);
		group->updateGeometry();
		QWidget *parent = group->parentWidget();
		while(parent)
		{
			if(parent->layout())
				parent->layout()->activate();
			parent->updateGeometry();
			parent = parent->parentWidget();
		}
	});
}

void markPlaceholder(QLineEdit *edit, const char *source)
{
	edit->setProperty("i18nPlaceholder", QByteArray(source));
	edit->setPlaceholderText(QCoreApplication::translate("QDialog", source));
}

}

void FrameSnedeWindow::applyFieldTheme()
{
	if(fieldThemeBusy)
		return;
	fieldThemeBusy = true;
	const bool dark = darkFrameTheme();
	const QString fill = dark ? QString("#3f3f3f") : QString("#ffffff");
	const QString ink = dark ? QString("#f4f4f4") : QString("#1a1a1a");
	const QString dimFill = dark ? QString("#333333") : QString("#e4e4e4");
	const QString dimInk = dark ? QString("#8e8e8e") : QString("#777777");
	setStyleSheet(QString(
			"QLineEdit, QSpinBox, QDoubleSpinBox, QComboBox, QListWidget {"
			" background: %1; color: %2; padding: 2px 4px;"
			" border: 1px solid #8a8a8a; }"
			"QLineEdit:disabled, QSpinBox:disabled, QDoubleSpinBox:disabled, QComboBox:disabled, QListWidget:disabled {"
			" background: %3; color: %4; }"
			"QComboBox QAbstractItemView { background: %1; color: %2;"
			" selection-background-color: #4f8cc9; selection-color: #ffffff; }"
			"QSpinBox QLineEdit, QDoubleSpinBox QLineEdit { background: transparent; color: %2; }"
			"QSpinBox:disabled QLineEdit, QDoubleSpinBox:disabled QLineEdit { color: %4; }")
			.arg(fill, ink, dimFill, dimInk));
	const QList<QWidget *> fields = findChildren<QWidget *>();
	for(int i = 0; i < fields.size(); ++i)
	{
		QWidget *field = fields.at(i);
		if(qobject_cast<QLineEdit *>(field) || qobject_cast<QSpinBox *>(field)
				|| qobject_cast<QDoubleSpinBox *>(field) || qobject_cast<QComboBox *>(field)
				|| qobject_cast<QListWidget *>(field))
			paintFieldPalette(field);
	}
	if(inputCountDisplay)
		paintFolderDisplay(inputCountDisplay, sourceFolderInk());
	if(outputCountDisplay)
		paintFolderDisplay(outputCountDisplay, outputFolderInk());
	if(faultCountDisplay)
		paintDisplay(faultCountDisplay);
	if(dupCountDisplay)
		paintDisplay(dupCountDisplay);
	if(processEta)
		paintDisplay(processEta);
	if(scanEta)
		paintDisplay(scanEta);
	if(dupEta)
		paintDisplay(dupEta);
	if(statusEta)
		paintTopEta(statusEta);
	limitStatusStrip();
	if(mp4Eta)
		paintDisplay(mp4Eta);
	if(statusLabel)
		paintDisplay(statusLabel);
	if(countLabel)
		paintDisplay(countLabel);
	if(frameLabel)
		paintDisplay(frameLabel);
	if(cropSize)
		paintDisplay(cropSize);
	if(fillCornerLabel)
		paintDisplay(fillCornerLabel);
	if(sensitivityLabel)
		paintDisplay(sensitivityLabel);
	if(pairLabel)
		paintDisplay(pairLabel);
	if(bandLabel)
		paintDisplay(bandLabel);
	if(rangeFromSpin)
		paintRangeDisplay(rangeFromSpin, tr("Van: "));
	if(rangeToSpin)
		paintRangeDisplay(rangeToSpin, tr("Tot: "));
	if(sourceRangeFrom)
		paintRangeDisplay(sourceRangeFrom, tr("Van: "));
	if(sourceRangeTo)
		paintRangeDisplay(sourceRangeTo, tr("Tot: "));
	if(referenceFrom)
		paintRangeDisplay(referenceFrom, tr("Van: "));
	if(referenceTo)
		paintRangeDisplay(referenceTo, tr("Tot: "));
	if(selectionFrom)
		paintRangeDisplay(selectionFrom, tr("Van: "));
	if(selectionTo)
		paintRangeDisplay(selectionTo, tr("Tot: "));
	if(spotFromSpin)
		paintRangeDisplay(spotFromSpin, tr("Van: "));
	if(spotToSpin)
		paintRangeDisplay(spotToSpin, tr("Tot: "));
	const QString groove = dark ? QString("#5c5c5c") : QString("#c4c4c4");
	const QString filled = dark ? QString("#6d87a4") : QString("#5a7d9a");
	const QString handle = dark ? QString("#d8d8d8") : QString("#f4f4f4");
	const QString handleEdge = dark ? QString("#9a9a9a") : QString("#6a6a6a");
	const QString sliderStyle = QString(
			"QSlider::groove:horizontal {"
			" background: %1; height: 6px; border-radius: 3px; }"
			"QSlider::sub-page:horizontal {"
			" background: %2; height: 6px; border-radius: 3px; }"
			"QSlider::add-page:horizontal {"
			" background: %1; height: 6px; border-radius: 3px; }"
			"QSlider::handle:horizontal {"
			" background: %3; border: 1px solid %4;"
			" width: 12px; height: 16px; margin: -6px 0; border-radius: 2px; }"
			"QSlider::groove:horizontal:disabled, QSlider::sub-page:horizontal:disabled, QSlider::add-page:horizontal:disabled {"
			" background: %5; }"
			"QSlider::handle:horizontal:disabled {"
			" background: %6; border: 1px solid %6; }")
			.arg(groove, filled, handle, handleEdge,
					dark ? QString("#3a3a3a") : QString("#d8d8d8"),
					dark ? QString("#6e6e6e") : QString("#b0b0b0"));
	QSlider *filterSliders[] = {
		filterValueSlider, filterGammaSlider,
		filterCropLeftSlider, filterCropRightSlider, filterCropTopSlider, filterCropBottomSlider,
		filterResizeWSlider, filterResizeHSlider,
		watermarkPlaceSlider, watermarkTransparencySlider, watermarkSizeSlider,
		watermarkLogoSizeSlider, watermarkShiftSlider,
		imprintPlaceSlider, imprintTransparencySlider, imprintSizeSlider,
		imprintShiftSlider, imprintStartSlider, imprintEndSlider
	};
	for(int i = 0; i < 19; ++i)
	{
		if(filterSliders[i])
		{
			filterSliders[i]->setMinimumHeight(22);
			filterSliders[i]->setStyleSheet(sliderStyle);
		}
	}
	fieldThemeBusy = false;
	AppFont::apply(this);
}

void FrameSnedeWindow::buildUi()
{
	applyFieldTheme();
	view = new FrameSnedeView(this);
	view->onOffsets = [this](int l, int r, int t, int b) {
		applyOffsets(l, r, t, b, true);
	};
	view->onRepair = [this](int x0, int y0, int x1, int y1) {
		if(!cloneFrom.isEmpty())
			addClonePatch(x0, y0, x1, y1);
		else if(fillDrawMode)
			setFillSource(x0, y0, x1, y1);
		else if(spotMode)
			setSpotRect(x0, y0, x1, y1);
		else
			setRepairRect(x0, y0, x1, y1);
	};
	view->onFillAdjust = [this](const QString &corner, int x0, int y0, int x1, int y1) {
		adjustFillSource(corner, x0, y0, x1, y1);
	};
	view->onFillConfirm = [this]() { confirmFill(); };
	view->onFillBack = [this]() { backFill(); };
	view->onSpotAdjust = [this](int spotIndex, int x0, int y0, int x1, int y1) {
		adjustSpot(spotIndex, x0, y0, x1, y1);
	};
	view->onCloneAdjust = [this](int patchIndex, int x0, int y0, int x1, int y1) {
		adjustClone(patchIndex, x0, y0, x1, y1);
	};
	frameSlider = new QSlider(Qt::Horizontal, this);
	frameSlider->setRange(1, 1);
	frameSlider->setValue(1);
	frameSlider->setEnabled(false);
	view->onFrame = [this](int x0, int y0, int x1, int y1) {
		setFrameRect(x0, y0, x1, y1);
	};
	view->onHole = [this](int x, int y, int w, int h) {
		placeHole(x, y, w, h);
	};
	view->onSecond = [this](int x, int y, int w, int h) {
		placeSecondHole(x, y, w, h);
	};
	view->onPartner = [this](int x, int y, int w, int h) {
		placePartnerHole(x, y, w, h);
	};
	view->onEditStart = [this]() {
		if(jobActive || restoringHistory)
			return;
		rememberEdit();
		editGesture = true;
	};
	view->onEditEnd = [this]() {
		editGesture = false;
	};

	sourceEdit = new QLineEdit(this);
	sourceEdit->setReadOnly(true);
	outputEdit = new QLineEdit(this);
	outputEdit->setReadOnly(true);
	countLabel = i18n(new QLabel(this), "Geen bronmap");
	paintDisplay(countLabel);
	processSummary = new QLabel(this);
	processSummary->setWordWrap(true);
	chooseSourceButton = i18n(new QPushButton(this), "Kies bronmap");
	chooseOutputButton = i18n(new QPushButton(this), "Kies doelmap");
	processButton = i18n(new QPushButton(this), "Uitsnijden");
	paintOpen(processButton);
	scanButton = i18n(new QPushButton(this), "Toon foute frames");
	rescanButton = i18n(new QPushButton(this), "Her-scan foute frames");
	folderButton = i18n(new QPushButton(this), "Her-scan de hele map");
	restoreButton = i18n(new QPushButton(this), "Zet vorige foute frames terug");
	saveFixButton = i18n(new QPushButton(this), "Bewaar correctie");
	placeFixButton = i18n(new QPushButton(this), "Plaats gecorrigeerde frames terug");
	paintOpen(saveFixButton);
	paintOpen(placeFixButton);
	resetButton = i18n(new QPushButton(this), "Zet lijnen op het voorstel");
	resetHoleButton = i18n(new QPushButton(this), "Zet perforatie terug");
	drawFrameButton = i18n(new QPushButton(this), "Teken frame");
	paintFresh(drawFrameButton);
	stopButton = i18n(new QPushButton(this), "Stop");
	paintDanger(stopButton);
	sectionStopButton = i18n(new QPushButton(this), "Stop");
	paintDanger(sectionStopButton);
	resetInputsButton = i18n(new QPushButton(this), "Zet invoer terug");
	prevButton = i18n(new QPushButton(this), "Vorige");
	nextButton = i18n(new QPushButton(this), "Volgende");
	gotoSpin = new QSpinBox(this);
	gotoSpin->setRange(1, 1);
	gotoButton = i18n(new QPushButton(this), "Ga naar");
	wipeButton = i18n(new QPushButton(this), "Wis frame");
	moveButton = i18n(new QPushButton(this), "Verplaats frame");
	renumberPrefix = new QLineEdit(this);
	renumberPrefix->setMaxLength(12);
	renumberPrefix->setText(QStringLiteral("IMG"));
	renumberPrefix->setMaximumWidth(120);
	renumberFrom = new QSpinBox(this);
	renumberFrom->setRange(0, 999999);
	renumberFrom->setValue(1);
	renumberTo = new QSpinBox(this);
	renumberTo->setRange(0, 999999);
	renumberTo->setValue(1);
	renumberButton = i18n(new QPushButton(this), "Hernummer frames");
	saveProjectButton = i18n(new QPushButton(this), "Bewaar project");
	newProjectButton = i18n(new QPushButton(this), "Nieuw project");
	openProjectButton = i18n(new QPushButton(this), "Open project");
	closeProjectButton = i18n(new QPushButton(this), "Close project");
	projectNameEdit = new QLineEdit(this);
	projectList = new QListWidget(this);
	paintOpen(scanButton);
	paintFresh(folderButton);
	paintDanger(wipeButton);
	paintOpen(rescanButton);
	paintOpen(restoreButton);
	paintOpen(moveButton);
	paintFresh(renumberButton);
	paintDanger(saveProjectButton);
	paintOpen(newProjectButton);
	paintOpen(openProjectButton);
	paintDarkRed(closeProjectButton);
	findDupButton = i18n(new QPushButton(this), "Zoek identieke frames");
	extractDupButton = i18n(new QPushButton(this), "Verplaats naar dubbel");
	paintSearch(findDupButton);
	paintOpen(extractDupButton);
	findWhiteBandButton = i18n(new QPushButton(this), "Zoek witte band");
	moveWhiteBandButton = i18n(new QPushButton(this), "Verplaats naar witte band");
	paintSearch(findWhiteBandButton);
	paintOpen(moveWhiteBandButton);
	moveWhiteBandButton->setVisible(false);
	shiftSpin = new QSpinBox(this);
	shiftSpin->setRange(0, 4000);
	shiftSpin->setProperty("i18nSpecial", QByteArray("automatisch")); shiftSpin->setSpecialValueText(tr("automatisch"));
	shiftSpin->setValue(0);
	inputCountDisplay = i18n(new QLabel(this), "Bronmap: geen map");
	outputCountDisplay = i18n(new QLabel(this), "Doelmap: niet gekozen");
	faultCountDisplay = i18n(new QLabel(this), "Foute frames: 0");
	dupCountDisplay = i18n(new QLabel(this), "Dubbele frames: 0");
	whiteBandCountDisplay = i18n(new QLabel(this), "Witte band: 0");
	processEta = new QLabel(this);
	scanEta = new QLabel(this);
	dupEta = new QLabel(this);
	whiteBandEta = new QLabel(this);
	statusEta = new QLabel(this);
	dupSummary = new QLabel(this);
	dupSummary->setWordWrap(true);
	dupList = new QListWidget(this);
	dupList->setMaximumHeight(96);
	whiteBandSummary = new QLabel(this);
	whiteBandSummary->setWordWrap(true);
	whiteBandList = new QListWidget(this);
	whiteBandList->setMaximumHeight(96);
	whiteBandList->setVisible(false);
	paintFolderDisplay(inputCountDisplay, sourceFolderInk());
	paintFolderDisplay(outputCountDisplay, outputFolderInk());
	paintCount(faultCountDisplay, false, "#6e2222", "#fff4f2", "#3d1212");
	paintCount(dupCountDisplay, false, "#6e2222", "#fff4f2", "#3d1212");
	paintCount(whiteBandCountDisplay, false, "#6e2222", "#fff4f2", "#3d1212");
	paintEta(processEta);
	paintEta(scanEta);
	paintEta(whiteBandEta);
	paintEta(dupEta);
	paintTopEta(statusEta);
	formatNameEdit = new QLineEdit(this);
	markPlaceholder(formatNameEdit, "Naam van het formaat");
	formatList = new QListWidget(this);
	formatList->setMaximumHeight(120);
	saveFormatButton = i18n(new QPushButton(this), "Bewaar formaat");
	useFormatButton = i18n(new QPushButton(this), "Gebruik formaat");
	deleteFormatButton = i18n(new QPushButton(this), "Wis formaat");
	paintDanger(saveFormatButton);
	paintOpen(useFormatButton);
	rangeFromSpin = new QSpinBox(this);
	rangeToSpin = new QSpinBox(this);
	sourceRangeFrom = new QSpinBox(this);
	sourceRangeTo = new QSpinBox(this);
	referenceBox = i18n(new QCheckBox(this), "Zichtbaar beeld als referentie");
	referenceScope = new QComboBox(this);
	addI18nItem(referenceScope, "Alle frames", QString("all"));
	addI18nItem(referenceScope, "Dit bereik", QString("range"));
	referenceFrom = new QSpinBox(this);
	referenceTo = new QSpinBox(this);
	for(QSpinBox *spin : {rangeFromSpin, rangeToSpin, sourceRangeFrom, sourceRangeTo, referenceFrom, referenceTo})
	{
		spin->setRange(1, 1);
		spin->setValue(1);
	}
	paintRangeDisplay(rangeFromSpin, tr("Van: "));
	paintRangeDisplay(rangeToSpin, tr("Tot: "));
	paintRangeDisplay(sourceRangeFrom, tr("Van: "));
	paintRangeDisplay(sourceRangeTo, tr("Tot: "));
	paintRangeDisplay(referenceFrom, tr("Van: "));
	paintRangeDisplay(referenceTo, tr("Tot: "));
	rangeButton = i18n(new QPushButton(this), "Her-scan dit bereik");
	sourceScanButton = i18n(new QPushButton(this), "Zoek foute frames");
	sourceRescanButton = i18n(new QPushButton(this), "Her-scan de hele map");
	sourceRangeButton = i18n(new QPushButton(this), "Her-scan dit bereik");
	paintFresh(rangeButton);
	paintSearch(sourceScanButton);
	paintFresh(sourceRescanButton);
	paintFresh(sourceRangeButton);
	auto makeHold = [this](QPushButton *&pause, QPushButton *&resume) {
		pause = i18n(new QPushButton(this), "Pauze");
		resume = i18n(new QPushButton(this), "Ga verder");
		paintOrange(pause);
		paintFresh(resume);
	};
	makeHold(processPauseButton, processResumeButton);
	makeHold(sourceScanPauseButton, sourceScanResumeButton);
	makeHold(sourceRescanPauseButton, sourceRescanResumeButton);
	makeHold(sourceRangePauseButton, sourceRangeResumeButton);
	makeHold(dupPauseButton, dupResumeButton);
	tweenSpanSpin = new QSpinBox(this);
	tweenCountSpin = new QSpinBox(this);
	tweenSpanSpin->setRange(1, 4);
	tweenCountSpin->setRange(1, 4);
	tweenSpanSpin->setValue(1);
	tweenCountSpin->setValue(1);
	tweenButton = i18n(new QPushButton(this), "Maak tussenframes");
	paintOpen(tweenButton);
	repairButton = i18n(new QPushButton(this), "Teken herstelvak");
	clearRepairButton = i18n(new QPushButton(this), "Wis herstelvak");
	spotButton = i18n(new QPushButton(this), "Teken vulvlak");
	clearSpotButton = i18n(new QPushButton(this), "Wis vulvlak");
	paintOpen(repairButton);
	paintOpen(spotButton);
	repairFeatherSpin = new QSpinBox(this);
	repairFeatherSpin->setRange(0, 80);
	repairFeatherSpin->setValue(20);
	repairFeatherSpin->setSuffix(tr(" px"));
	spotFeatherSpin = new QSpinBox(this);
	spotFeatherSpin->setRange(0, 80);
	spotFeatherSpin->setValue(20);
	spotFeatherSpin->setSuffix(tr(" px"));
	spotFromSpin = new QSpinBox(this);
	spotToSpin = new QSpinBox(this);
	spotFromSpin->setRange(1, 1);
	spotToSpin->setRange(1, 1);
	paintRangeDisplay(spotFromSpin, tr("Van: "));
	paintRangeDisplay(spotToSpin, tr("Tot: "));
	repairHint = i18n(new QLabel(this), "Teken herstelvak zet eerst de grootte in een hoek van het kader. Daarna sleep je de uitsnede die die hoek vult. Dat kan in de vier hoeken, tegelijk. Zachte rand vervaagt de overgang. 0 houdt een harde lijn. Perforatie opvullen vult elk gat met een stuk van ongeveer dezelfde grootte. Kies links-boven, links-onder, rechts-boven of rechts-onder en teken zelf het opvuldeel. Zachte rand vervaagt ook die overgang.");
	repairHint->setWordWrap(true);
	repairHint->setAlignment(Qt::AlignLeft | Qt::AlignTop);
	repairHint->setMargin(0);
	hintToggle = i18n(new QPushButton(this), "Uitleg");
	hintToggle->setCheckable(true);
	hintToggle->setChecked(QSettings().value(QString("ui/frameHints"), true).toBool());
	connect(hintToggle, &QPushButton::toggled, this, [this](bool open) { setHintsOpen(open); });
	imprintList = new QListWidget(this);
	imprintList->setMaximumHeight(88);
	imprintText = new QLineEdit(this);
	imprintText->setMaxLength(80);
	markPlaceholder(imprintText, "Tekst op de uitsnede");
	imprintPlace = new QComboBox(this);
	addI18nItem(imprintPlace, "Linksboven", QString("top-left"));
	addI18nItem(imprintPlace, "Midden boven", QString("top-center"));
	addI18nItem(imprintPlace, "Rechtsboven", QString("top-right"));
	addI18nItem(imprintPlace, "Links", QString("middle-left"));
	addI18nItem(imprintPlace, "Midden", QString("middle-center"));
	addI18nItem(imprintPlace, "Rechts", QString("middle-right"));
	addI18nItem(imprintPlace, "Linksonder", QString("bottom-left"));
	addI18nItem(imprintPlace, "Midden onder", QString("bottom-center"));
	addI18nItem(imprintPlace, "Rechtsonder", QString("bottom-right"));
	watermarkText = new QLineEdit(this);
	watermarkText->setMaxLength(80);
	markPlaceholder(watermarkText, "Tekst van het watermerk");
	watermarkLogo = new QLineEdit(this);
	watermarkLogo->setReadOnly(true);
	markPlaceholder(watermarkLogo, "Geen logo");
	watermarkLogoButton = i18n(new QPushButton(this), "Kies logo");
	watermarkClearButton = i18n(new QPushButton(this), "Wis logo");
	paintDanger(watermarkClearButton);
	watermarkPlace = new QComboBox(this);
	addI18nItem(watermarkPlace, "Linksboven", QString("top-left"));
	addI18nItem(watermarkPlace, "Midden boven", QString("top-center"));
	addI18nItem(watermarkPlace, "Rechtsboven", QString("top-right"));
	addI18nItem(watermarkPlace, "Links", QString("middle-left"));
	addI18nItem(watermarkPlace, "Midden", QString("middle-center"));
	addI18nItem(watermarkPlace, "Rechts", QString("middle-right"));
	addI18nItem(watermarkPlace, "Linksonder", QString("bottom-left"));
	addI18nItem(watermarkPlace, "Midden onder", QString("bottom-center"));
	addI18nItem(watermarkPlace, "Rechtsonder", QString("bottom-right"));
	watermarkPlace->setCurrentIndex(8);
	watermarkColorButton = i18n(new QPushButton(this), "#ffffff");
	watermarkTransparency = new QSpinBox(this);
	watermarkTransparency->setRange(0, 100);
	watermarkTransparency->setValue(40);
	watermarkSize = new QSpinBox(this);
	watermarkSize->setRange(8, 400);
	watermarkSize->setValue(28);
	watermarkLogoSize = new QSpinBox(this);
	watermarkLogoSize->setRange(8, 800);
	watermarkLogoSize->setValue(80);
	watermarkShift = new QSpinBox(this);
	watermarkShift->setRange(-4000, 4000);
	imprintColorButton = i18n(new QPushButton(this), "#ffffff");
	imprintTransparency = new QSpinBox(this);
	imprintTransparency->setRange(0, 100);
	imprintSize = new QSpinBox(this);
	imprintSize->setRange(8, 400);
	imprintSize->setValue(36);
	imprintShift = new QSpinBox(this);
	imprintShift->setRange(-4000, 4000);
	imprintStart = new QSpinBox(this);
	imprintEnd = new QSpinBox(this);
	imprintStart->setRange(1, 1000000);
	imprintEnd->setRange(1, 1000000);
	imprintStart->setValue(1);
	imprintEnd->setValue(1000000);
	addImprintButton = i18n(new QPushButton(this), "Tekst toevoegen");
	removeImprintButton = i18n(new QPushButton(this), "Verwijder");
	paintOpen(addImprintButton);
	paintDanger(removeImprintButton);

	edgeBox = new QComboBox(this);
	addI18nItem(edgeBox, "Donkere rand, licht gat", QString("dark"));
	addI18nItem(edgeBox, "Doorzichtige rand", QString("clear"));
	addI18nItem(edgeBox, "Automatisch", QString("auto"));
	sideBox = new QComboBox(this);
	addI18nItem(sideBox, "Automatisch", QString("auto"));
	addI18nItem(sideBox, "Links", QString("left"));
	addI18nItem(sideBox, "Rechts", QString("right"));
	addI18nItem(sideBox, "Boven", QString("top"));
	addI18nItem(sideBox, "Onder", QString("bottom"));
	heldEdge = edgeBox->currentData().toString();
	heldSide = sideBox->currentData().toString();
	sensitivitySlider = new QSlider(Qt::Horizontal, this);
	sensitivitySlider->setRange(0, 100);
	sensitivitySlider->setValue(sensitivity);
	sensitivityLabel = new QLabel(QString::number(sensitivity), this);
	paintDisplay(sensitivityLabel);
	pairBox = i18n(new QCheckBox(this), "Tweede referentie");
	pairBox->setStyleSheet(
			"QCheckBox { color: #d7ffe4; font-size: 14px; font-weight: 600; padding: 6px 4px; spacing: 8px; }");
	secondBox = i18n(new QCheckBox(this), "Tweede perforatievlak");
	secondBox->setStyleSheet(
			"QCheckBox { color: #d7ffe4; font-size: 14px; font-weight: 600; padding: 6px 4px; spacing: 8px; }");
	secondSideBox = new QComboBox(this);
	addI18nItem(secondSideBox, "Links", QString("left"));
	addI18nItem(secondSideBox, "Rechts", QString("right"));
	addI18nItem(secondSideBox, "Boven", QString("top"));
	addI18nItem(secondSideBox, "Onder", QString("bottom"));
	secondSideBox->setCurrentIndex(1);
	heldSecondSide = secondSideBox->currentData().toString();
	pairSlider = new QSlider(Qt::Horizontal, this);
	pairSlider->setRange(0, 100);
	pairSlider->setValue(pairSens);
	pairLabel = new QLabel(QString::number(pairSens), this);
	paintDisplay(pairLabel);
	bandSlider = new QSlider(Qt::Horizontal, this);
	bandSlider->setRange(8, 50);
	bandSlider->setValue(36);
	bandLabel = new QLabel("36%", this);
	paintDisplay(bandLabel);
	padLeftSpin = new QSpinBox(this);
	padRightSpin = new QSpinBox(this);
	padTopSpin = new QSpinBox(this);
	padBottomSpin = new QSpinBox(this);
	padLeftSpin->setRange(-4000, 4000);
	padRightSpin->setRange(-4000, 4000);
	padTopSpin->setRange(-4000, 4000);
	padBottomSpin->setRange(-4000, 4000);
	perfLabel = i18n(new QLabel(this), "Het groene vlak dekt de perforatie tot de rand. Sleep een zijde om die rand te zetten, of gebruik de groene randen hieronder. Het kader volgt die hoek.");
	perfLabel->setWordWrap(true);

	spinLeft = new QSpinBox(this);
	spinRight = new QSpinBox(this);
	spinTop = new QSpinBox(this);
	spinBottom = new QSpinBox(this);
	spinLeft->setRange(-20000, 20000);
	spinRight->setRange(-20000, 20000);
	spinTop->setRange(-20000, 20000);
	spinBottom->setRange(-20000, 20000);
	spinCropW = new QSpinBox(this);
	spinCropH = new QSpinBox(this);
	spinCropW->setRange(8, 20000);
	spinCropH->setRange(8, 20000);
	spinCropW->setSuffix(QString(" px"));
	spinCropH->setSuffix(QString(" px"));
	spinCropW->setEnabled(false);
	spinCropH->setEnabled(false);
	maskBox = i18n(new QCheckBox(this), "Verberg maskers");
	lockBox = i18n(new QCheckBox(this), "Fixeer afmetingen");
	lockBox->setStyleSheet(
			"QCheckBox { color: #ffe7a3; font-size: 14px; font-weight: 600; padding: 8px 4px; spacing: 8px; }");
	{
		const QFontMetrics metrics(lockBox->font());
		lockBox->setMinimumWidth(metrics.boundingRect(lockBox->text()).width() + 48);
	}
	cropSize = i18n(new QLabel(this), "Nog geen kader");
	paintDisplay(cropSize);
	lineHint = new QLabel(this);
	lineHint->setWordWrap(true);
	scanSummary = new QLabel(this);
	scanSummary->setWordWrap(true);
	faultList = new QListWidget(this);
	faultList->setMinimumHeight(120);
	faultList->setSelectionMode(QAbstractItemView::ExtendedSelection);
	frameLabel = i18n(new QLabel(this), "Geen frame");
	frameLabel->setWordWrap(true);
	paintDisplay(frameLabel);
	skippedBox = i18n(new QCheckBox(this), "Alleen door foute frames");
	faultBrowseBox = i18n(new QCheckBox(this), "Alleen door foute frames");
	statusLabel = new QLabel(this);
	statusLabel->setWordWrap(false);
	statusLabel->setMinimumWidth(120);
	statusLabel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);

	QWidget *projectTab = new QWidget(this);
	QVBoxLayout *projectLayout = new QVBoxLayout(projectTab);
	QGroupBox *projectGroup = i18nGroup(projectTab, "Project");
	QVBoxLayout *projectGroupLayout = new QVBoxLayout(projectGroup);
	QLabel *projectHint = i18n(new QLabel(projectGroup), "Nieuw project vraagt een naam. Daarna worden de volgende acties in dat project bewaard. Bewaar project legt de bronmap, de doelmap, de lijnen en de foute frames vast. Zonder naam gebruikt Frame crop de naam van de bronmap. Een bewaard AEO-Light-project opent dit project mee, en dit project opent dat AEO-Light-project.");
	projectHint->setWordWrap(true);
	projectGroupLayout->addWidget(projectHint);
	projectGroupLayout->addWidget(projectNameEdit);
	projectGroupLayout->addWidget(saveProjectButton);
	QHBoxLayout *projectButtons = new QHBoxLayout();
	projectButtons->addWidget(newProjectButton);
	projectButtons->addWidget(openProjectButton);
	projectButtons->addWidget(closeProjectButton);
	projectButtons->addStretch(1);
	projectGroupLayout->addLayout(projectButtons);
	projectLayout->addWidget(projectGroup);
	QGroupBox *savedProjects = i18nGroup(projectTab, "Bewaarde projecten");
	QVBoxLayout *savedLayout = new QVBoxLayout(savedProjects);
	QLabel *savedHint = i18n(new QLabel(savedProjects), "Klik een project om het te kiezen. Open project leest dat project. Delete en Wis project vragen eerst om bevestiging. Rechtsklikken geeft verwijderen, hernoemen en rangschikken.");
	savedHint->setWordWrap(true);
	savedLayout->addWidget(savedHint);
	projectList->setMinimumHeight(160);
	projectList->setSelectionMode(QAbstractItemView::SingleSelection);
	projectList->setContextMenuPolicy(Qt::CustomContextMenu);
	projectList->installEventFilter(this);
	savedLayout->addWidget(projectList, 1);
	projectLayout->addWidget(savedProjects, 1);

	QWidget *sourceTab = new QWidget(this);
	QVBoxLayout *sourceLayout = new QVBoxLayout(sourceTab);
	QGroupBox *folderGroup = i18nGroup(sourceTab, "Mappen");
	QVBoxLayout *folderLayout = new QVBoxLayout(folderGroup);
	QHBoxLayout *sourceRow = new QHBoxLayout();
	sourceRow->addWidget(sourceEdit, 1);
	sourceRow->addWidget(chooseSourceButton);
	sourceRow->setAlignment(chooseSourceButton, Qt::AlignRight | Qt::AlignVCenter);
	QHBoxLayout *outputRow = new QHBoxLayout();
	outputRow->addWidget(outputEdit, 1);
	outputRow->addWidget(chooseOutputButton);
	outputRow->setAlignment(chooseOutputButton, Qt::AlignRight | Qt::AlignVCenter);
	folderLayout->addLayout(sourceRow);
	QHBoxLayout *bigCounts = new QHBoxLayout();
	bigCounts->addWidget(inputCountDisplay, 1);
	bigCounts->addWidget(outputCountDisplay, 1);
	folderLayout->addLayout(bigCounts);
	folderLayout->addLayout(outputRow);
	sourceLayout->addWidget(folderGroup);
	QGroupBox *cropGroup = i18nGroup(sourceTab, "Uitsnijden");
	QVBoxLayout *cropLayout = new QVBoxLayout(cropGroup);
	undoButton = i18n(new QPushButton(this), "Ongedaan");
	redoButton = i18n(new QPushButton(this), "Opnieuw");
	QHBoxLayout *cropTools = new QHBoxLayout();
	cropTools->addWidget(processButton);
	cropTools->addWidget(processPauseButton);
	cropTools->addWidget(processResumeButton);
	cropTools->addWidget(sectionStopButton);
	cropTools->addStretch(1);
	cropLayout->addLayout(cropTools);
	QHBoxLayout *undoRow = new QHBoxLayout();
	undoRow->addWidget(undoButton);
	undoRow->addWidget(resetInputsButton);
	undoRow->addWidget(redoButton);
	undoRow->addStretch(1);
	cropLayout->addLayout(undoRow);
	cropLayout->addWidget(referenceBox);
	QHBoxLayout *referenceRow = new QHBoxLayout();
	referenceRow->addWidget(referenceScope);
	referenceRow->addWidget(referenceFrom, 1);
	referenceRow->addWidget(referenceTo, 1);
	cropLayout->addLayout(referenceRow);
	QLabel *referenceHint = i18n(new QLabel(cropGroup), "De lijnen en de perforatie van het beeld in beeld gelden voor de gekozen frames.");
	referenceHint->setWordWrap(true);
	cropLayout->addWidget(referenceHint);
	selectionBox = i18n(new QCheckBox(cropGroup), "Alleen de selecties");
	cropLayout->addWidget(selectionBox);
	autoCropBox = i18n(new QCheckBox(cropGroup), "Automatische uitsnede");
	cropLayout->addWidget(autoCropBox);
	QLabel *autoCropHint = i18n(new QLabel(cropGroup), "Automatische uitsnede kiest per frame de rand, de kant en de gevoeligheid. Het kader valt op het filmbeeld, zonder de filmrand links.");
	autoCropHint->setWordWrap(true);
	cropLayout->addWidget(autoCropHint);
	QLabel *selectionHint = i18n(new QLabel(cropGroup), "Voeg een bereik of dit frame toe. Elke selectie bewaart de instellingen, het frame en de perforatie van dat moment. De lijst toont de filters als afkorting. Met Alleen de selecties snijdt Uitsnijden alle selecties in één run uit.");
	selectionHint->setWordWrap(true);
	cropLayout->addWidget(selectionHint);
	selectionFrom = new QSpinBox(cropGroup);
	selectionTo = new QSpinBox(cropGroup);
	selectionFrom->setRange(1, 1);
	selectionTo->setRange(1, 1);
	paintRangeDisplay(selectionFrom, tr("Van: "));
	paintRangeDisplay(selectionTo, tr("Tot: "));
	QHBoxLayout *selectionRange = new QHBoxLayout();
	selectionRange->addWidget(selectionFrom, 1);
	selectionRange->addWidget(selectionTo, 1);
	cropLayout->addLayout(selectionRange);
	selectionAddButton = i18n(new QPushButton(cropGroup), "Selectie toevoegen");
	selectionFrameButton = i18n(new QPushButton(cropGroup), "Dit frame");
	selectionRemoveButton = i18n(new QPushButton(cropGroup), "Verwijder");
	paintOpen(selectionAddButton);
	paintFresh(selectionFrameButton);
	paintDanger(selectionRemoveButton);
	QHBoxLayout *selectionButtons = new QHBoxLayout();
	selectionButtons->addWidget(selectionAddButton);
	selectionButtons->addWidget(selectionFrameButton);
	selectionButtons->addWidget(selectionRemoveButton);
	selectionButtons->addStretch(1);
	cropLayout->addLayout(selectionButtons);
	selectionList = new QListWidget(cropGroup);
	selectionList->setMinimumHeight(72);
	cropLayout->addWidget(selectionList);
	cropLayout->addWidget(processEta);
	cropLayout->addWidget(processSummary);
	sourceLayout->addWidget(cropGroup);
	QGroupBox *mp4Group = i18nGroup(sourceTab, "MP4");
	QVBoxLayout *mp4Layout = new QVBoxLayout(mp4Group);
	QHBoxLayout *mp4Row = new QHBoxLayout();
	mp4Row->addWidget(i18n(new QLabel(mp4Group), "Framesnelheid"));
	mp4FpsSpin = new QSpinBox(this);
	mp4FpsSpin->setRange(1, 60);
	mp4FpsSpin->setValue(24);
	mp4FpsSpin->setSuffix(tr(" fps"));
	mp4Row->addWidget(mp4FpsSpin);
	mp4Button = i18n(new QPushButton(this), "Maak MP4");
	paintOpen(mp4Button);
	mp4Row->addWidget(mp4Button);
	mp4Layout->addLayout(mp4Row);
	mp4Eta = i18n(new QLabel(mp4Group), "Resterende tijd: -");
	paintEta(mp4Eta);
	mp4Layout->addWidget(mp4Eta);
	sourceLayout->addWidget(mp4Group);
	QGroupBox *whiteBandGroup = i18nGroup(sourceTab, "Witte band");
	QVBoxLayout *whiteBandLayout = new QVBoxLayout(whiteBandGroup);
	QLabel *whiteBandHint = i18n(new QLabel(whiteBandGroup), "Zoek witte band zoekt in de doelmap naar uitgesneden frames met een witte verticale band links. Verplaats zet die frames in de map witte band in de doelmap.");
	whiteBandHint->setWordWrap(true);
	whiteBandLayout->addWidget(whiteBandHint);
	QHBoxLayout *whiteBandSearchRow = new QHBoxLayout();
	whiteBandSearchRow->addWidget(whiteBandCountDisplay);
	whiteBandSearchRow->addWidget(findWhiteBandButton);
	whiteBandLayout->addLayout(whiteBandSearchRow);
	whiteBandLayout->addWidget(whiteBandEta);
	whiteBandLayout->addWidget(whiteBandSummary);
	whiteBandLayout->addWidget(whiteBandList);
	whiteBandLayout->addWidget(moveWhiteBandButton);
	sourceLayout->addWidget(whiteBandGroup);
	sourceLayout->addStretch(1);
	QGroupBox *faultSearchGroup = i18nGroup(this, "Foute frames");
	QVBoxLayout *faultSearchLayout = new QVBoxLayout(faultSearchGroup);
	QHBoxLayout *faultSearchRow = new QHBoxLayout();
	faultSearchRow->addWidget(faultCountDisplay);
	faultSearchRow->addWidget(sourceScanButton);
	faultSearchLayout->addLayout(faultSearchRow);
	QHBoxLayout *scanHold = new QHBoxLayout();
	scanHold->addWidget(sourceScanPauseButton);
	scanHold->addWidget(sourceScanResumeButton);
	scanHold->addStretch(1);
	faultSearchLayout->addLayout(scanHold);
	QGroupBox *dupGroup = i18nGroup(this, "Dubbele frames");
	QVBoxLayout *dupLayout = new QVBoxLayout(dupGroup);
	QLabel *dupHint = i18n(new QLabel(dupGroup), "Zoek identieke frames vergelijkt opeenvolgende opnames. De afwijkende opname gaat naar de map dubbel in de bronmap. De andere blijft staan.");
	dupHint->setWordWrap(true);
	dupLayout->addWidget(dupHint);
	QHBoxLayout *shiftRow = new QHBoxLayout();
	shiftRow->addWidget(i18n(new QLabel(dupGroup), "Verschuiving in pixels"));
	shiftRow->addWidget(shiftSpin, 1);
	dupLayout->addLayout(shiftRow);
	QHBoxLayout *dupSearchRow = new QHBoxLayout();
	dupSearchRow->addWidget(dupCountDisplay);
	dupSearchRow->addWidget(findDupButton);
	dupLayout->addLayout(dupSearchRow);
	QHBoxLayout *dupHold = new QHBoxLayout();
	dupHold->addWidget(dupPauseButton);
	dupHold->addWidget(dupResumeButton);
	dupHold->addStretch(1);
	dupLayout->addLayout(dupHold);
	dupLayout->addWidget(dupEta);
	dupLayout->addWidget(dupSummary);
	dupLayout->addWidget(dupList);
	dupLayout->addWidget(extractDupButton);
	QGroupBox *rescanGroup = i18nGroup(this, "Her-scan");
	QVBoxLayout *rescanLayout = new QVBoxLayout(rescanGroup);
	QLabel *rescanHint = i18n(new QLabel(rescanGroup), "Her-scan meet de map opnieuw. De hele map, of alleen de frames van tot en met.");
	rescanHint->setWordWrap(true);
	rescanLayout->addWidget(rescanHint);
	rescanLayout->addWidget(sourceRescanButton);
	QHBoxLayout *rescanHold = new QHBoxLayout();
	rescanHold->addWidget(sourceRescanPauseButton);
	rescanHold->addWidget(sourceRescanResumeButton);
	rescanHold->addStretch(1);
	rescanLayout->addLayout(rescanHold);
	QHBoxLayout *sourceRangeRow = new QHBoxLayout();
	sourceRangeRow->addWidget(sourceRangeFrom, 1);
	sourceRangeRow->addWidget(sourceRangeTo, 1);
	rescanLayout->addLayout(sourceRangeRow);
	rescanLayout->addWidget(sourceRangeButton);
	QHBoxLayout *rangeHold = new QHBoxLayout();
	rangeHold->addWidget(sourceRangePauseButton);
	rangeHold->addWidget(sourceRangeResumeButton);
	rangeHold->addStretch(1);
	rescanLayout->addLayout(rangeHold);

	QWidget *perfTab = new QWidget(this);
	QVBoxLayout *perfLayout = new QVBoxLayout(perfTab);
	QGroupBox *measureGroup = i18nGroup(perfTab, "Meten");
	QFormLayout *perfForm = new QFormLayout(measureGroup);
	addI18nRow(perfForm, "Rand", edgeBox);
	addI18nRow(perfForm, "Kant", sideBox);
	QHBoxLayout *sensRow = new QHBoxLayout();
	sensRow->addWidget(sensitivitySlider, 1);
	sensRow->addWidget(sensitivityLabel);
	addI18nRow(perfForm, "Gevoeligheid", sensRow);
	QHBoxLayout *bandRow = new QHBoxLayout();
	bandRow->addWidget(bandSlider, 1);
	bandRow->addWidget(bandLabel);
	addI18nRow(perfForm, "Zoekzone", bandRow);
	filmFormatBox = new QComboBox(this);
	addI18nItem(filmFormatBox, "8mm", QString("8mm"));
	addI18nItem(filmFormatBox, "Super 8", QString("super8"));
	addI18nItem(filmFormatBox, "16mm", QString("16mm"));
	addI18nItem(filmFormatBox, "16mm dubbele perforatie", QString("16mm-double"));
	addI18nItem(filmFormatBox, "S16mm", QString("s16mm"));
	addI18nItem(filmFormatBox, "35mm", QString("35mm"));
	addI18nItem(filmFormatBox, "70mm", QString("70mm"));
	filmFormatBox->setCurrentIndex(2);
	filmFormat = filmFormatBox->currentData().toString();
	addI18nRow(perfForm, "Filmformaat", filmFormatBox);
	perfLayout->addWidget(measureGroup);
	QGroupBox *secondGroup = i18nGroup(perfTab, "Tweede vlak");
	QFormLayout *secondForm = new QFormLayout(secondGroup);
	secondForm->addRow(pairBox);
	secondForm->addRow(secondBox);
	addI18nRow(secondForm, "Kant tweede vlak", secondSideBox);
	QLabel *secondHint = i18n(new QLabel(secondGroup), "Aanvinken tekent een tweede groen vlak op de gekozen kant. Sleep een zijde om die rand te zetten. Links en rechts volgt de vulling van de perforatiestrook die rand.");
	secondHint->setWordWrap(true);
	secondForm->addRow(secondHint);
	QHBoxLayout *pairRow = new QHBoxLayout();
	pairRow->addWidget(pairSlider, 1);
	pairRow->addWidget(pairLabel);
	addI18nRow(secondForm, "Wisselgevoeligheid", pairRow);
	QLabel *pairHint = i18n(new QLabel(secondGroup), "De lijnen en beide perforatievierkanten moeten aan elkaar vastzitten. Lukt het ene gat niet, dan geldt het andere. Staat het tweede gat niet op de juiste plaats, dan volgt het de standaardafstand van het filmformaat. Sleep of vergroot het gestreepte vlak als het gat niet helemaal gedekt is. 0 wisselt alleen als een gat ontbreekt. Hoger wisselt ook bij een zwakke meting.");
	pairHint->setWordWrap(true);
	secondForm->addRow(pairHint);
	perfLayout->addWidget(secondGroup);
	QGroupBox *padGroup = i18nGroup(perfTab, "Groene rand");
	QFormLayout *padForm = new QFormLayout(padGroup);
	addI18nRow(padForm, "Groene rand links", padLeftSpin);
	addI18nRow(padForm, "Groene rand rechts", padRightSpin);
	addI18nRow(padForm, "Groene rand boven", padTopSpin);
	addI18nRow(padForm, "Groene rand onder", padBottomSpin);
	padForm->addRow(perfLabel);
	padForm->addRow(resetHoleButton);
	perfLayout->addWidget(padGroup);

	QWidget *lineTab = new QWidget(this);
	QVBoxLayout *lineLayout = new QVBoxLayout(lineTab);
	QGroupBox *lockGroup = i18nGroup(lineTab, "Vastzetten");
	QVBoxLayout *lockLayout = new QVBoxLayout(lockGroup);
	lockLayout->addWidget(lockBox);
	lockLayout->addWidget(maskBox);
	lineLayout->addWidget(lockGroup);
	QGroupBox *cropGroupLines = i18nGroup(lineTab, "Kader");
	QVBoxLayout *cropLineLayout = new QVBoxLayout(cropGroupLines);
	QFormLayout *lineForm = new QFormLayout();
	addI18nRow(lineForm, "Links", spinLeft);
	addI18nRow(lineForm, "Rechts", spinRight);
	addI18nRow(lineForm, "Boven", spinTop);
	addI18nRow(lineForm, "Onder", spinBottom);
	addI18nRow(lineForm, "Breedte", spinCropW);
	addI18nRow(lineForm, "Hoogte", spinCropH);
	cropLineLayout->addLayout(lineForm);
	cropLineLayout->addWidget(cropSize);
	QLabel *sizeHint = i18n(new QLabel(cropGroupLines), "Breedte en hoogte zetten de uitsnede in pixels. De rand bij de perforatie blijft staan.");
	sizeHint->setWordWrap(true);
	cropLineLayout->addWidget(sizeHint);
	cropLineLayout->addWidget(lineHint);
	cropLineLayout->addWidget(drawFrameButton);
	cropLineLayout->addWidget(resetButton);
	lineLayout->addWidget(cropGroupLines);
	QGroupBox *formatGroup = i18nGroup(lineTab, "Formaten");
	QVBoxLayout *formatLayout = new QVBoxLayout(formatGroup);
	QLabel *formatHint = i18n(new QLabel(formatGroup), "Bewaar de afmetingen en de perforatie als een formaat. Kies het later in de lijst om het opnieuw te gebruiken.");
	formatHint->setWordWrap(true);
	formatLayout->addWidget(formatHint);
	formatLayout->addWidget(formatNameEdit);
	formatLayout->addWidget(saveFormatButton);
	formatLayout->addWidget(formatList);
	QHBoxLayout *formatButtons = new QHBoxLayout();
	formatButtons->addWidget(useFormatButton);
	formatButtons->addWidget(deleteFormatButton);
	formatButtons->addStretch(1);
	formatLayout->addLayout(formatButtons);
	lineLayout->addWidget(formatGroup);
	lineLayout->addStretch(1);

	QWidget *faultTab = new QWidget(this);
	QVBoxLayout *faultLayout = new QVBoxLayout(faultTab);
	faultLayout->addWidget(faultSearchGroup);
	faultLayout->addWidget(dupGroup);
	faultLayout->addWidget(rescanGroup);
	QGroupBox *faultSearchBox = i18nGroup(faultTab, "Zoeken");
	QVBoxLayout *faultSearchBoxLayout = new QVBoxLayout(faultSearchBox);
	faultSearchBoxLayout->addWidget(faultBrowseBox);
	faultSearchBoxLayout->addWidget(scanButton);
	faultSearchBoxLayout->addWidget(rescanButton);
	faultSearchBoxLayout->addWidget(restoreButton);
	faultSearchBoxLayout->addWidget(saveFixButton);
	faultSearchBoxLayout->addWidget(placeFixButton);
	faultSearchBoxLayout->addWidget(scanEta);
	faultSearchBoxLayout->addWidget(scanSummary);
	faultLayout->addWidget(faultSearchBox);
	folderButton->hide();
	rangeFromSpin->hide();
	rangeToSpin->hide();
	rangeButton->hide();
	QGroupBox *moveGroup = i18nGroup(faultTab, "Verplaatsen");
	QVBoxLayout *moveLayout = new QVBoxLayout(moveGroup);
	QLabel *moveHint = i18n(new QLabel(moveGroup), "Zet het kader en de perforatie op dit foute frame en bewaar de correctie. Doe dat voor elk fout frame. Plaats gecorrigeerde frames terug snijdt ze daarna uit met die bewaarde stand. Wis frame en Verplaats frame zetten het beeld in de map Foute frames in de bronmap. Het bestand blijft daar staan.");
	moveHint->setWordWrap(true);
	moveLayout->addWidget(moveHint);
	QHBoxLayout *moveRow = new QHBoxLayout();
	moveRow->addWidget(wipeButton);
	moveRow->addWidget(moveButton);
	moveRow->addStretch(1);
	moveLayout->addLayout(moveRow);
	moveLayout->addWidget(faultList, 1);
	faultLayout->addWidget(moveGroup, 100);
	QGroupBox *renumberGroup = i18nGroup(faultTab, "Hernummeren");
	QVBoxLayout *renumberLayout = new QVBoxLayout(renumberGroup);
	QLabel *renumberHint = i18n(new QLabel(renumberGroup), "Hernummeren geeft elk frame in de bronmap een nieuwe voortekst en een gesloten nummering van Van tot Tot. Doe dit pas nadat de foute frames uit de map zijn gehaald. De toets staat bij Voorkeuren.");
	renumberHint->setWordWrap(true);
	renumberLayout->addWidget(renumberHint);
	QHBoxLayout *renumberRow = new QHBoxLayout();
	renumberRow->addWidget(i18n(new QLabel(renumberGroup), "Voortekst"));
	renumberRow->addWidget(renumberPrefix);
	renumberRow->addWidget(i18n(new QLabel(renumberGroup), "Van"));
	renumberRow->addWidget(renumberFrom);
	renumberRow->addWidget(i18n(new QLabel(renumberGroup), "Tot"));
	renumberRow->addWidget(renumberTo);
	renumberRow->addStretch(1);
	renumberLayout->addLayout(renumberRow);
	renumberLayout->addWidget(renumberButton);
	faultLayout->addWidget(renumberGroup);
	faultLayout->addStretch(1);

	QWidget *filterTab = new QWidget(this);
	QVBoxLayout *filterLayout = new QVBoxLayout(filterTab);
	QLabel *filterHint = i18n(new QLabel(this), "Filters gelden voor alle frames bij het uitsnijden. Voeg ze toe in de volgorde waarin ze moeten werken.");
	filterHint->setWordWrap(true);
	QGroupBox *filterListGroup = i18nGroup(filterTab, "Filterlijst");
	QVBoxLayout *filterListLayout = new QVBoxLayout(filterListGroup);
	filterListLayout->addWidget(filterHint);
	filterPreviewBox = i18n(new QCheckBox(this), "Toon filters op het beeld");
	filterPreviewBox->setChecked(true);
	filterListLayout->addWidget(filterPreviewBox);
	QHBoxLayout *filterLists = new QHBoxLayout();
	QVBoxLayout *filterLeft = new QVBoxLayout();
	QLabel *filterAvailableLabel = i18n(new QLabel(this), "Beschikbaar");
	filterAvailableLabel->setStyleSheet("QLabel { color: #6fce8c; font-weight: 700; }");
	filterLeft->addWidget(filterAvailableLabel);
	filterAvailable = new QListWidget(this);
	filterAvailable->setMinimumHeight(140);
	filterLeft->addWidget(filterAvailable, 1);
	QVBoxLayout *filterRight = new QVBoxLayout();
	QLabel *filterActiveLabel = i18n(new QLabel(this), "Actief");
	filterActiveLabel->setStyleSheet("QLabel { color: #e15b4c; font-weight: 700; }");
	filterRight->addWidget(filterActiveLabel);
	filterActive = new QListWidget(this);
	filterActive->setMinimumHeight(140);
	filterRight->addWidget(filterActive, 1);
	filterLists->addLayout(filterLeft, 1);
	filterLists->addLayout(filterRight, 1);
	filterListLayout->addLayout(filterLists, 1);
	QHBoxLayout *filterButtons = new QHBoxLayout();
	filterAddButton = i18n(new QPushButton(this), "Toevoegen");
	filterRemoveButton = i18n(new QPushButton(this), "Verwijderen");
	paintOpen(filterAddButton);
	paintDanger(filterRemoveButton);
	filterButtons->addWidget(filterAddButton);
	filterButtons->addWidget(filterRemoveButton);
	filterButtons->addStretch(1);
	filterListLayout->addLayout(filterButtons);
	QHBoxLayout *filterMoveButtons = new QHBoxLayout();
	filterUpButton = i18n(new QPushButton(this), "Omhoog");
	filterDownButton = i18n(new QPushButton(this), "Omlaag");
	paintPlain(filterUpButton);
	paintPlain(filterDownButton);
	filterMoveButtons->addWidget(filterUpButton);
	filterMoveButtons->addWidget(filterDownButton);
	filterMoveButtons->addStretch(1);
	filterListLayout->addLayout(filterMoveButtons);
	filterLayout->addWidget(filterListGroup, 100);
	filterValueLabel = i18n(new QLabel(this), "Waarde");
	filterValueSpin = new QSpinBox(this);
	filterValueSpin->setRange(-100, 100);
	filterGammaSpin = new QDoubleSpinBox(this);
	filterGammaSpin->setRange(0.2, 3.0);
	filterGammaSpin->setSingleStep(0.1);
	filterGammaSpin->setValue(1.0);
	filterRotateBox = new QComboBox(this);
	filterRotateBox->addItem(QString("90"), 90);
	filterRotateBox->addItem(QString("180"), 180);
	filterRotateBox->addItem(QString("270"), 270);
	filterCropLeft = new QSpinBox(this);
	filterCropRight = new QSpinBox(this);
	filterCropTop = new QSpinBox(this);
	filterCropBottom = new QSpinBox(this);
	filterResizeW = new QSpinBox(this);
	filterResizeH = new QSpinBox(this);
	for(QSpinBox *spin : {filterCropLeft, filterCropRight, filterCropTop, filterCropBottom})
		spin->setRange(0, 4000);
	filterResizeW->setRange(0, 8000);
	filterResizeH->setRange(0, 8000);
	auto spinSliderRow = [this](QSpinBox *spin, QSlider *&slider) {
		QWidget *row = new QWidget(this);
		QHBoxLayout *line = new QHBoxLayout(row);
		line->setContentsMargins(0, 0, 0, 0);
		slider = new QSlider(Qt::Horizontal, row);
		slider->setMinimumHeight(22);
		slider->setRange(spin->minimum(), spin->maximum());
		slider->setSingleStep(spin->singleStep());
		slider->setPageStep(qMax(1, spin->singleStep() * 10));
		slider->setValue(spin->value());
		spin->setParent(row);
		line->addWidget(slider, 1);
		line->addWidget(spin);
		connect(slider, &QSlider::valueChanged, spin, [spin, slider](int value) {
			int next = value;
			const int step = spin->singleStep();
			if(step > 1)
			{
				const int min = spin->minimum();
				next = min + qRound(double(value - min) / double(step)) * step;
				if(next < min)
					next = min;
				if(next > spin->maximum())
					next = spin->maximum();
				if(next != value)
				{
					QSignalBlocker block(slider);
					slider->setValue(next);
				}
			}
			spin->setValue(next);
		});
		connect(spin, static_cast<void (QSpinBox::*)(int)>(&QSpinBox::valueChanged),
				slider, [slider](int value) {
			QSignalBlocker block(slider);
			slider->setValue(value);
		});
		return row;
	};
	filterValueRow = spinSliderRow(filterValueSpin, filterValueSlider);
	filterCropLeftRow = spinSliderRow(filterCropLeft, filterCropLeftSlider);
	filterCropRightRow = spinSliderRow(filterCropRight, filterCropRightSlider);
	filterCropTopRow = spinSliderRow(filterCropTop, filterCropTopSlider);
	filterCropBottomRow = spinSliderRow(filterCropBottom, filterCropBottomSlider);
	filterResizeWRow = spinSliderRow(filterResizeW, filterResizeWSlider);
	filterResizeHRow = spinSliderRow(filterResizeH, filterResizeHSlider);
	filterGammaRow = new QWidget(this);
	QHBoxLayout *gammaLine = new QHBoxLayout(filterGammaRow);
	gammaLine->setContentsMargins(0, 0, 0, 0);
	filterGammaSlider = new QSlider(Qt::Horizontal, filterGammaRow);
	filterGammaSlider->setMinimumHeight(22);
	filterGammaSlider->setRange(20, 300);
	filterGammaSlider->setSingleStep(10);
	filterGammaSlider->setPageStep(20);
	filterGammaSlider->setValue(100);
	filterGammaSpin->setParent(filterGammaRow);
	gammaLine->addWidget(filterGammaSlider, 1);
	gammaLine->addWidget(filterGammaSpin);
	connect(filterGammaSlider, &QSlider::valueChanged, filterGammaSpin, [this](int value) {
		filterGammaSpin->setValue(value / 100.0);
	});
	connect(filterGammaSpin, static_cast<void (QDoubleSpinBox::*)(double)>(&QDoubleSpinBox::valueChanged),
			filterGammaSlider, [this](double value) {
		QSignalBlocker block(filterGammaSlider);
		filterGammaSlider->setValue(qRound(value * 100.0));
	});
	filterAutoBox = i18n(new QCheckBox(this), "Automatisch");
	filterYBox = new QCheckBox(QString("Y"), this);
	filterUBox = new QCheckBox(QString("U"), this);
	filterVBox = new QCheckBox(QString("V"), this);
	filterWhiteBox = i18n(new QCheckBox(this), "AutoWhite");
	filterGainBox = i18n(new QCheckBox(this), "AutoGain");
	filterClipBox = i18n(new QCheckBox(this), "Clip naar TV-bereik");
	filterLevelsBox = new QComboBox(this);
	filterLevelsBox->addItem(tr("Geen"), QString("none"));
	filterLevelsBox->addItem(tr("PC naar TV"), QString("pc_to_tv"));
	filterLevelsBox->addItem(tr("TV naar PC"), QString("tv_to_pc"));
	filterForm = new QFormLayout();
	filterForm->addRow(filterValueLabel, filterValueRow);
	addI18nRow(filterForm, "Gamma", filterGammaRow);
	filterForm->addRow(filterAutoBox);
	addI18nRow(filterForm, "Draaien", filterRotateBox);
	addI18nRow(filterForm, "Links", filterCropLeftRow);
	addI18nRow(filterForm, "Rechts", filterCropRightRow);
	addI18nRow(filterForm, "Boven", filterCropTopRow);
	addI18nRow(filterForm, "Onder", filterCropBottomRow);
	addI18nRow(filterForm, "Breedte", filterResizeWRow);
	addI18nRow(filterForm, "Hoogte", filterResizeHRow);
	filterForm->addRow(filterYBox);
	filterForm->addRow(filterUBox);
	filterForm->addRow(filterVBox);
	filterForm->addRow(filterWhiteBox);
	filterForm->addRow(filterGainBox);
	filterForm->addRow(filterClipBox);
	addI18nRow(filterForm, "Levels", filterLevelsBox);
	QGroupBox *filterValueGroup = i18nGroup(filterTab, "Filterwaarden");
	QVBoxLayout *filterValueLayout = new QVBoxLayout(filterValueGroup);
	filterValueLayout->addLayout(filterForm);
	filterLayout->addWidget(filterValueGroup);
	filterLayout->addStretch(1);
	const char *filterIds[] = {
		"crop", "resize", "rotate", "flip_h", "flip_v", "greyscale",
		"brightness", "contrast", "gamma", "saturation", "sharpen", "blur", "denoise", "invert",
		"color_yuv"
	};
	for(int i = 0; i < 15; ++i)
	{
		QListWidgetItem *row = new QListWidgetItem(filterLabel(QString::fromLatin1(filterIds[i])), filterAvailable);
		row->setData(Qt::UserRole, QString::fromLatin1(filterIds[i]));
	}
	showFilterParams();

	tabs = new WholeTabWidget(this);
	tabs->setMinimumWidth(0);
	tabs->addTab(scrollPage(projectTab), tr("Project"));
	tabs->addTab(scrollPage(sourceTab), tr("Exporteren"));
	tabs->addTab(scrollPage(perfTab), tr("Perforatie"));
	tabs->addTab(scrollPage(lineTab), tr("Frames"));
	QWidget *imprintTab = new QWidget(this);
	QVBoxLayout *imprintLayout = new QVBoxLayout(imprintTab);
	QGroupBox *textGroup = i18nGroup(imprintTab, "Tekst");
	QVBoxLayout *textLayout = new QVBoxLayout(textGroup);
	QLabel *imprintHint = i18n(new QLabel(textGroup), "Tot negen teksten op de uitsnede. Omhoog is een negatieve verschuiving, omlaag een positieve. Van en tot zijn framenummers. Transparantie 0 is dekkend, 100 is onzichtbaar.");
	imprintHint->setWordWrap(true);
	textLayout->addWidget(imprintHint);
	textLayout->addWidget(imprintList);
	QHBoxLayout *imprintAddRow = new QHBoxLayout();
	imprintAddRow->addWidget(addImprintButton);
	imprintAddRow->addWidget(removeImprintButton);
	imprintAddRow->addStretch(1);
	textLayout->addLayout(imprintAddRow);
	textLayout->addWidget(imprintText);
	QFormLayout *imprintForm = new QFormLayout();
	imprintPlaceSlider = new QSlider(Qt::Horizontal, this);
	imprintPlaceSlider->setRange(0, imprintPlace->count() - 1);
	imprintPlaceSlider->setSingleStep(1);
	imprintPlaceSlider->setPageStep(1);
	imprintPlaceSlider->setMinimumHeight(22);
	imprintPlaceSlider->setValue(imprintPlace->currentIndex());
	QWidget *imprintPlaceRow = new QWidget(this);
	QHBoxLayout *imprintPlaceLine = new QHBoxLayout(imprintPlaceRow);
	imprintPlaceLine->setContentsMargins(0, 0, 0, 0);
	imprintPlaceSlider->setParent(imprintPlaceRow);
	imprintPlace->setParent(imprintPlaceRow);
	imprintPlaceLine->addWidget(imprintPlaceSlider, 1);
	imprintPlaceLine->addWidget(imprintPlace);
	QWidget *imprintTransparencyRow = spinSliderRow(imprintTransparency, imprintTransparencySlider);
	QWidget *imprintSizeRow = spinSliderRow(imprintSize, imprintSizeSlider);
	QWidget *imprintShiftRow = spinSliderRow(imprintShift, imprintShiftSlider);
	auto frameSliderRow = [this](QSpinBox *spin, QSlider *&slider) {
		QWidget *row = new QWidget(this);
		QHBoxLayout *line = new QHBoxLayout(row);
		line->setContentsMargins(0, 0, 0, 0);
		slider = new QSlider(Qt::Horizontal, row);
		slider->setMinimumHeight(22);
		slider->setRange(1, 1);
		slider->setValue(1);
		spin->setParent(row);
		line->addWidget(slider, 1);
		line->addWidget(spin);
		connect(slider, &QSlider::valueChanged, spin, [spin](int value) { spin->setValue(value); });
		connect(spin, static_cast<void (QSpinBox::*)(int)>(&QSpinBox::valueChanged),
				slider, [slider](int value) {
			QSignalBlocker block(slider);
			slider->setValue(qBound(slider->minimum(), value, slider->maximum()));
		});
		return row;
	};
	QWidget *imprintStartRow = frameSliderRow(imprintStart, imprintStartSlider);
	QWidget *imprintEndRow = frameSliderRow(imprintEnd, imprintEndSlider);
	addI18nRow(imprintForm, "Plaats", imprintPlaceRow);
	addI18nRow(imprintForm, "Kleur", imprintColorButton);
	addI18nRow(imprintForm, "Transparantie", imprintTransparencyRow);
	addI18nRow(imprintForm, "Grootte", imprintSizeRow);
	addI18nRow(imprintForm, "Omlaag", imprintShiftRow);
	addI18nRow(imprintForm, "Van frame", imprintStartRow);
	addI18nRow(imprintForm, "Tot frame", imprintEndRow);
	textLayout->addLayout(imprintForm);
	imprintLayout->addWidget(textGroup);
	QGroupBox *watermarkGroup = i18nGroup(imprintTab, "Watermerk");
	QVBoxLayout *watermarkLayout = new QVBoxLayout(watermarkGroup);
	QLabel *watermarkHint = i18n(new QLabel(watermarkGroup), "Het watermerk komt op elk uitgesneden frame, als tekst, als logo, of allebei. Transparantie 0 is dekkend, 100 is onzichtbaar.");
	watermarkHint->setWordWrap(true);
	watermarkLayout->addWidget(watermarkHint);
	watermarkLayout->addWidget(watermarkText);
	QHBoxLayout *logoRow = new QHBoxLayout();
	logoRow->addWidget(watermarkLogo, 1);
	logoRow->addWidget(watermarkLogoButton);
	logoRow->addWidget(watermarkClearButton);
	watermarkLayout->addLayout(logoRow);
	QFormLayout *watermarkForm = new QFormLayout();
	watermarkPlaceSlider = new QSlider(Qt::Horizontal, this);
	watermarkPlaceSlider->setRange(0, watermarkPlace->count() - 1);
	watermarkPlaceSlider->setSingleStep(1);
	watermarkPlaceSlider->setPageStep(1);
	watermarkPlaceSlider->setMinimumHeight(22);
	watermarkPlaceSlider->setValue(watermarkPlace->currentIndex());
	QWidget *watermarkPlaceRow = new QWidget(this);
	QHBoxLayout *watermarkPlaceLine = new QHBoxLayout(watermarkPlaceRow);
	watermarkPlaceLine->setContentsMargins(0, 0, 0, 0);
	watermarkPlaceSlider->setParent(watermarkPlaceRow);
	watermarkPlace->setParent(watermarkPlaceRow);
	watermarkPlaceLine->addWidget(watermarkPlaceSlider, 1);
	watermarkPlaceLine->addWidget(watermarkPlace);
	QWidget *watermarkTransparencyRow = spinSliderRow(watermarkTransparency, watermarkTransparencySlider);
	QWidget *watermarkSizeRow = spinSliderRow(watermarkSize, watermarkSizeSlider);
	QWidget *watermarkLogoSizeRow = spinSliderRow(watermarkLogoSize, watermarkLogoSizeSlider);
	QWidget *watermarkShiftRow = spinSliderRow(watermarkShift, watermarkShiftSlider);
	addI18nRow(watermarkForm, "Plaats", watermarkPlaceRow);
	addI18nRow(watermarkForm, "Kleur", watermarkColorButton);
	addI18nRow(watermarkForm, "Transparantie", watermarkTransparencyRow);
	addI18nRow(watermarkForm, "Grootte", watermarkSizeRow);
	addI18nRow(watermarkForm, "Logo grootte", watermarkLogoSizeRow);
	addI18nRow(watermarkForm, "Omlaag", watermarkShiftRow);
	watermarkLayout->addLayout(watermarkForm);
	imprintLayout->addWidget(watermarkGroup);
	imprintLayout->addStretch(1);
	tabs->addTab(scrollPage(imprintTab), tr("Inprint"));
	tabs->addTab(scrollPage(faultTab), tr("Foute frames"));
	tabs->addTab(scrollPage(filterTab), tr("Filters"));
	tabs->setCurrentIndex(0);
	keepTabTextWhole(tabs);
	nextTabKey = new QShortcut(AppShortcuts::sequence("next-tab"), this);
	nextTabKey->setContext(Qt::WidgetWithChildrenShortcut);
	connect(nextTabKey, &QShortcut::activated, this, [this]() {
		if(!tabs || tabs->count() < 1)
			return;
		tabs->setCurrentIndex((tabs->currentIndex() + 1) % tabs->count());
	});
	prevTabKey = new QShortcut(AppShortcuts::sequence("prev-tab"), this);
	prevTabKey->setContext(Qt::WidgetWithChildrenShortcut);
	connect(prevTabKey, &QShortcut::activated, this, [this]() {
		if(!tabs || tabs->count() < 1)
			return;
		const int count = tabs->count();
		tabs->setCurrentIndex((tabs->currentIndex() + count - 1) % count);
	});

	QHBoxLayout *transport = new QHBoxLayout();
	transport->addWidget(prevButton);
	transport->addWidget(nextButton);
	transport->addWidget(gotoSpin);
	transport->addWidget(gotoButton);
	transport->addWidget(frameLabel, 1);
	QGroupBox *tweenGroup = i18nGroup(perfTab, "Tussenframes");
	QVBoxLayout *tweenLayout = new QVBoxLayout(tweenGroup);
	tweenLayout->addWidget(skippedBox);
	QHBoxLayout *tweenRow = new QHBoxLayout();
	tweenRow->addWidget(i18n(new QLabel(tweenGroup), "Bereik"));
	tweenRow->addWidget(tweenSpanSpin);
	tweenRow->addWidget(i18n(new QLabel(tweenGroup), "Tussen"));
	tweenRow->addWidget(tweenCountSpin);
	tweenLayout->addLayout(tweenRow);
	tweenLayout->addWidget(tweenButton);
	perfLayout->addWidget(tweenGroup);
	QGroupBox *fillGroup = i18nGroup(perfTab, "Opvullen");
	QVBoxLayout *fillLayout = new QVBoxLayout(fillGroup);
	fillBox = i18n(new QCheckBox(fillGroup), "Perforatie opvullen");
	fillBox->setChecked(true);
	fillLayout->addWidget(fillBox);
	fillSideBox = new QComboBox(fillGroup);
	addI18nItem(fillSideBox, "Links-boven", QString("left-top"));
	addI18nItem(fillSideBox, "Links-onder", QString("left-bottom"));
	addI18nItem(fillSideBox, "Rechts-boven", QString("right-top"));
	addI18nItem(fillSideBox, "Rechts-onder", QString("right-bottom"));
	addI18nItem(fillSideBox, "Automatisch", QString("auto"));
	fillCornerLabel = new QLabel(fillGroup);
	fillCornerLabel->setAlignment(Qt::AlignCenter);
	fillCornerLabel->setMinimumWidth(28);
	paintDisplay(fillCornerLabel);
	fillDrawButton = i18n(new QPushButton(fillGroup), "Teken opvuldeel");
	fillClearButton = i18n(new QPushButton(fillGroup), "Wissen");
	paintDanger(fillClearButton);
	QHBoxLayout *fillChoice = new QHBoxLayout();
	fillChoice->addWidget(fillSideBox, 1);
	fillChoice->addWidget(fillCornerLabel);
	fillLayout->addLayout(fillChoice);
	QHBoxLayout *fillRow = new QHBoxLayout();
	fillRow->addWidget(fillDrawButton);
	fillRow->addWidget(fillClearButton);
	fillRow->addStretch(1);
	fillLayout->addLayout(fillRow);
	perfLayout->addWidget(fillGroup);
	QGroupBox *repairGroup = i18nGroup(perfTab, "Herstel");
	QVBoxLayout *repairLayout = new QVBoxLayout(repairGroup);
	QHBoxLayout *repairRow = new QHBoxLayout();
	repairRow->addWidget(repairButton);
	repairRow->addWidget(clearRepairButton);
	repairRow->addStretch(1);
	repairLayout->addLayout(repairRow);
	QHBoxLayout *featherRow = new QHBoxLayout();
	featherRow->addWidget(i18n(new QLabel(repairGroup), "Zachte rand"));
	featherRow->addWidget(repairFeatherSpin);
	featherRow->addStretch(1);
	featherRow->addWidget(hintToggle);
	repairLayout->addLayout(featherRow);
	repairLayout->addWidget(repairHint);
	perfLayout->addWidget(repairGroup);
	QGroupBox *spotGroup = i18nGroup(perfTab, "Vulvlak");
	QVBoxLayout *spotLayout = new QVBoxLayout(spotGroup);
	QHBoxLayout *spotRow = new QHBoxLayout();
	spotRow->addWidget(spotButton);
	spotRow->addWidget(clearSpotButton);
	spotRow->addStretch(1);
	spotLayout->addLayout(spotRow);
	QHBoxLayout *spotRangeRow = new QHBoxLayout();
	spotRangeRow->addWidget(i18n(new QLabel(spotGroup), "Vulbereik"));
	spotRangeRow->addWidget(spotFromSpin, 1);
	spotRangeRow->addWidget(spotToSpin, 1);
	spotLayout->addLayout(spotRangeRow);
	QHBoxLayout *spotFeatherRow = new QHBoxLayout();
	spotFeatherRow->addWidget(i18n(new QLabel(spotGroup), "Zachte rand vulvlak"));
	spotFeatherRow->addWidget(spotFeatherSpin);
	spotFeatherRow->addStretch(1);
	spotLayout->addLayout(spotFeatherRow);
	spotHint = i18n(new QLabel(spotGroup), "Teken vulvlak zet een rechthoek op een vrije plaats in het kader. Dat vlak wordt gevuld met het beeld ernaast, alleen op de frames van het vulbereik. Zachte rand vulvlak vervaagt de overgang. 0 houdt een harde lijn.");
	spotHint->setWordWrap(true);
	spotHint->setAlignment(Qt::AlignLeft | Qt::AlignTop);
	spotHint->setMargin(0);
	spotLayout->addWidget(spotHint);
	perfLayout->addWidget(spotGroup);
	QGroupBox *cloneGroup = i18nGroup(perfTab, "Kopiëren");
	QVBoxLayout *cloneLayout = new QVBoxLayout(cloneGroup);
	clonePrevButton = i18n(new QPushButton(cloneGroup), "Kopieer van vorig frame");
	cloneNextButton = i18n(new QPushButton(cloneGroup), "Kopieer van volgend frame");
	restoreFixedButton = i18n(new QPushButton(cloneGroup), "Zet herstelde frames terug");
	restoreDamagedButton = i18n(new QPushButton(cloneGroup), "Zet beschadigde frames terug");
	cropFixedButton = i18n(new QPushButton(cloneGroup), "Snij herstelde frames uit");
	paintOpen(cropFixedButton);
	fixSummary = new QLabel(cloneGroup);
	fixSummary->setWordWrap(true);
	cloneLayout->addWidget(clonePrevButton);
	cloneLayout->addWidget(cloneNextButton);
	QLabel *cloneHint = i18n(new QLabel(cloneGroup), "Sleep een vlak. Dat stuk komt van het vorige of volgende frame op precies dezelfde plaats. Het herstelde frame gaat naar fixed frames. Het origineel gaat naar Beschadigde frames. Een getekend opvuldeel of vulvlak kun je verslepen en aan de randen groter of kleiner maken. Snij herstelde frames uit zet de goedgekeurde frames terug bij de film en bewaart de uitsnede in de doelmap.");
	cloneHint->setWordWrap(true);
	cloneLayout->addWidget(cloneHint);
	cloneLayout->addWidget(restoreFixedButton);
	cloneLayout->addWidget(restoreDamagedButton);
	cloneLayout->addWidget(cropFixedButton);
	cloneLayout->addWidget(fixSummary);
	perfLayout->addWidget(cloneGroup);
	setHintsOpen(hintToggle->isChecked());
	perfLayout->addStretch(1);

	QWidget *left = new QWidget(this);
	QVBoxLayout *leftLayout = new QVBoxLayout(left);
	leftLayout->setContentsMargins(0, 0, 0, 0);
	leftLayout->addWidget(view, 1);
	leftLayout->addWidget(frameSlider);
	leftLayout->addLayout(transport);

	statusBarStrip = new QWidget(this);
	statusBarStrip->setObjectName(QStringLiteral("cropStatusStrip"));
	QHBoxLayout *statusRow = new QHBoxLayout(statusBarStrip);
	statusRow->setContentsMargins(0, 0, 0, 0);
	statusRow->setSpacing(6);
	statusEta->setWordWrap(false);
	statusEta->setMinimumWidth(320);
	statusRow->addWidget(statusLabel, 1);
	statusRow->addWidget(statusEta, 0, Qt::AlignVCenter);
	statusRow->addWidget(stopButton, 0, Qt::AlignVCenter);

	sidePanel = new QWidget(this);
	QVBoxLayout *sideLayout = new QVBoxLayout(sidePanel);
	sideLayout->setContentsMargins(0, 0, 0, 0);
	sideLayout->setSpacing(6);
	sideLayout->addWidget(tabs, 1);
	if(!embedded)
		sideLayout->addWidget(statusBarStrip);

	split = new QSplitter(Qt::Horizontal, this);
	split->addWidget(left);
	split->addWidget(sidePanel);
	split->setStretchFactor(0, 1);
	split->setStretchFactor(1, 0);
	split->setChildrenCollapsible(false);

	QVBoxLayout *root = new QVBoxLayout(this);
	root->addWidget(split, 1);
	fitSidePanel();
	AppFont::apply(this);

	connect(chooseSourceButton, &QPushButton::clicked, this, [this]() { chooseSource(); });
	connect(chooseOutputButton, &QPushButton::clicked, this, [this]() { chooseOutput(); });
	connect(processButton, &QPushButton::clicked, this, [this]() { startProcess(); });
	connect(selectionAddButton, &QPushButton::clicked, this, [this]() {
		addCropSelection(selectionFrom->value(), selectionTo->value());
	});
	connect(selectionFrameButton, &QPushButton::clicked, this, [this]() {
		if(frames.isEmpty())
			return;
		addCropSelection(index + 1, index + 1);
	});
	connect(selectionRemoveButton, &QPushButton::clicked, this, [this]() {
		const int row = selectionList ? selectionList->currentRow() : -1;
		if(row < 0 || row >= cropSelections.size())
		{
			setStatus(tr("Kies een selectie."), true);
			return;
		}
		cropSelections.removeAt(row);
		refreshSelectionList();
	});
	connect(selectionBox, &QCheckBox::toggled, this, [this](bool) { paintButtons(); });
	connect(selectionList, &QListWidget::itemClicked, this, [this](QListWidgetItem *row) {
		if(!selectionList || !row)
			return;
		restoreSelection(selectionList->row(row));
	});
	connect(mp4Button, &QPushButton::clicked, this, [this]() { exportMp4(); });
	connect(undoButton, &QPushButton::clicked, this, [this]() { undoEdit(); });
	connect(redoButton, &QPushButton::clicked, this, [this]() { redoEdit(); });
	editBurstTimer = new QTimer(this);
	editBurstTimer->setSingleShot(true);
	connect(editBurstTimer, &QTimer::timeout, this, [this]() { editBurst = false; });
	undoKeys = new QShortcut(AppShortcuts::sequence("undo"), this);
	undoKeys->setContext(Qt::WidgetWithChildrenShortcut);
	connect(undoKeys, &QShortcut::activated, this, [this]() { undoEdit(); });
	redoKeys = new QShortcut(AppShortcuts::sequence("redo"), this);
	redoKeys->setContext(Qt::WidgetWithChildrenShortcut);
	connect(redoKeys, &QShortcut::activated, this, [this]() { redoEdit(); });
	connect(watermarkText, &QLineEdit::textEdited, this, [this](const QString &) { writeWatermark(); });
	connect(watermarkLogoButton, &QPushButton::clicked, this, [this]() { chooseWatermarkLogo(); });
	connect(watermarkClearButton, &QPushButton::clicked, this, [this]() { clearWatermarkLogo(); });
	connect(watermarkPlace, static_cast<void (QComboBox::*)(int)>(&QComboBox::currentIndexChanged),
			this, [this](int index) {
		if(watermarkPlaceSlider)
		{
			QSignalBlocker block(watermarkPlaceSlider);
			watermarkPlaceSlider->setValue(index);
		}
		writeWatermark();
	});
	connect(watermarkPlaceSlider, &QSlider::valueChanged, this, [this](int index) {
		if(watermarkPlace && watermarkPlace->currentIndex() != index)
			watermarkPlace->setCurrentIndex(index);
	});
	connect(watermarkColorButton, &QPushButton::clicked, this, [this]() {
		const QColor picked = QColorDialog::getColor(QColor(watermarkColorButton->text()), this, tr("Kleur van het watermerk"));
		if(!picked.isValid())
			return;
		rememberEdit();
		watermarkColorButton->setText(picked.name());
		paintColorButton(watermarkColorButton, picked.name());
		writeWatermark();
	});
	connect(watermarkTransparency, static_cast<void (QSpinBox::*)(int)>(&QSpinBox::valueChanged),
			this, [this](int) { writeWatermark(); });
	connect(watermarkSize, static_cast<void (QSpinBox::*)(int)>(&QSpinBox::valueChanged),
			this, [this](int) { writeWatermark(); });
	connect(watermarkLogoSize, static_cast<void (QSpinBox::*)(int)>(&QSpinBox::valueChanged),
			this, [this](int) { writeWatermark(); });
	connect(watermarkShift, static_cast<void (QSpinBox::*)(int)>(&QSpinBox::valueChanged),
			this, [this](int) { writeWatermark(); });
	paintColorButton(watermarkColorButton, QString("#ffffff"));
	heldWatermark = watermarkObject();
	heldShift = shiftSpin ? shiftSpin->value() : 0;
	connect(shiftSpin, static_cast<void (QSpinBox::*)(int)>(&QSpinBox::valueChanged),
			this, [this](int value) {
		if(!applying && !restoringHistory)
			noteEdit();
		heldShift = value;
	});
	connect(processPauseButton, &QPushButton::clicked, this, [this]() { pauseRunningJob(); });
	connect(processResumeButton, &QPushButton::clicked, this, [this]() { continuePaused(QString("process")); });
	connect(sourceScanButton, &QPushButton::clicked, this, [this]() { arm(ConfirmScan); });
	connect(sourceScanPauseButton, &QPushButton::clicked, this, [this]() { pauseRunningJob(); });
	connect(sourceScanResumeButton, &QPushButton::clicked, this, [this]() { continuePaused(QString("scan-first")); });
	connect(sourceRescanPauseButton, &QPushButton::clicked, this, [this]() { pauseRunningJob(); });
	connect(sourceRescanResumeButton, &QPushButton::clicked, this, [this]() { continuePaused(QString("scan-full")); });
	connect(sourceRangePauseButton, &QPushButton::clicked, this, [this]() { pauseRunningJob(); });
	connect(sourceRangeResumeButton, &QPushButton::clicked, this, [this]() { continuePaused(QString("scan-range")); });
	connect(dupPauseButton, &QPushButton::clicked, this, [this]() { pauseRunningJob(); });
	connect(dupResumeButton, &QPushButton::clicked, this, [this]() { continuePaused(QString("duplicates")); });
	connect(findWhiteBandButton, &QPushButton::clicked, this, [this]() { armWhiteBands(); });
	connect(moveWhiteBandButton, &QPushButton::clicked, this, [this]() { armWhiteMove(); });
	connect(stopButton, &QPushButton::clicked, this, [this]() { cancelJob(); });
	connect(sectionStopButton, &QPushButton::clicked, this, [this]() { cancelJob(); });
	connect(resetInputsButton, &QPushButton::clicked, this, [this]() { resetInputs(); });
	connect(referenceBox, &QCheckBox::toggled, this, [this](bool) { paintButtons(); });
	connect(referenceScope, static_cast<void (QComboBox::*)(int)>(&QComboBox::currentIndexChanged),
			this, [this](int) { paintButtons(); });
	connect(scanButton, &QPushButton::clicked, this, [this]() { arm(ConfirmScan); });
	connect(rescanButton, &QPushButton::clicked, this, [this]() { arm(ConfirmRescan); });
	connect(folderButton, &QPushButton::clicked, this, [this]() { arm(ConfirmFolder); });
	connect(restoreButton, &QPushButton::clicked, this, [this]() { restoreFaults(); });
	connect(saveFixButton, &QPushButton::clicked, this, [this]() { saveFaultFix(false); });
	connect(placeFixButton, &QPushButton::clicked, this, [this]() { placeFaultFixes(); });
	connect(resetButton, &QPushButton::clicked, this, [this]() { resetLines(); });
	connect(resetHoleButton, &QPushButton::clicked, this, [this]() { resetHole(); });
	connect(drawFrameButton, &QPushButton::clicked, this, [this]() { toggleDrawFrame(); });
	connect(prevButton, &QPushButton::clicked, this, [this]() { stepFrame(-1); });
	connect(nextButton, &QPushButton::clicked, this, [this]() { stepFrame(1); });
	connect(gotoButton, &QPushButton::clicked, this, [this]() { goToFrame(); });
	connect(gotoSpin, &QSpinBox::editingFinished, this, [this]() { goToFrame(); });
	connect(frameSlider, &QSlider::valueChanged, this, [this](int value) { slideFrame(value); });
	auto addChosenFilter = [this](QListWidgetItem *row) {
		if(!row)
			row = filterAvailable->currentItem();
		if(!row || frameFilters.size() >= 16)
			return;
		filterAvailable->setCurrentItem(row);
		rememberEdit();
		frameFilters.append(defaultFilter(row->data(Qt::UserRole).toString()));
		refreshFilterLists();
		filterActive->setCurrentRow(frameFilters.size() - 1);
		syncView();
	};
	auto removeChosenFilter = [this](QListWidgetItem *item) {
		const int row = item ? filterActive->row(item) : filterActive->currentRow();
		if(row < 0 || row >= frameFilters.size())
			return;
		rememberEdit();
		frameFilters.removeAt(row);
		refreshFilterLists();
		syncView();
	};
	connect(filterAddButton, &QPushButton::clicked, this, [addChosenFilter]() { addChosenFilter(0); });
	connect(filterAvailable, &QListWidget::itemDoubleClicked, this, [addChosenFilter](QListWidgetItem *row) {
		addChosenFilter(row);
	});
	connect(filterRemoveButton, &QPushButton::clicked, this, [removeChosenFilter]() { removeChosenFilter(0); });
	connect(filterActive, &QListWidget::itemDoubleClicked, this, [removeChosenFilter](QListWidgetItem *row) {
		removeChosenFilter(row);
	});
	connect(filterUpButton, &QPushButton::clicked, this, [this]() {
		const int row = filterActive->currentRow();
		if(row <= 0 || row >= frameFilters.size())
			return;
		rememberEdit();
		const QJsonValue item = frameFilters.at(row);
		frameFilters.removeAt(row);
		frameFilters.insert(row - 1, item);
		refreshFilterLists();
		filterActive->setCurrentRow(row - 1);
		syncView();
	});
	connect(filterDownButton, &QPushButton::clicked, this, [this]() {
		const int row = filterActive->currentRow();
		if(row < 0 || row + 1 >= frameFilters.size())
			return;
		rememberEdit();
		const QJsonValue item = frameFilters.at(row);
		frameFilters.removeAt(row);
		frameFilters.insert(row + 1, item);
		refreshFilterLists();
		filterActive->setCurrentRow(row + 1);
		syncView();
	});
	connect(filterActive, &QListWidget::currentRowChanged, this, [this](int) { showFilterParams(); });
	connect(filterPreviewBox, &QCheckBox::toggled, this, [this](bool) { syncView(); });
	connect(filterValueSpin, static_cast<void (QSpinBox::*)(int)>(&QSpinBox::valueChanged),
			this, [this](int) { writeFilterParams(); });
	connect(filterGammaSpin, static_cast<void (QDoubleSpinBox::*)(double)>(&QDoubleSpinBox::valueChanged),
			this, [this](double) { writeFilterParams(); });
	connect(filterRotateBox, static_cast<void (QComboBox::*)(int)>(&QComboBox::currentIndexChanged),
			this, [this](int) { writeFilterParams(); });
	for(QSpinBox *spin : {filterCropLeft, filterCropRight, filterCropTop, filterCropBottom, filterResizeW, filterResizeH})
	{
		connect(spin, static_cast<void (QSpinBox::*)(int)>(&QSpinBox::valueChanged),
				this, [this](int) { writeFilterParams(); });
	}
	for(QCheckBox *box : {filterAutoBox, filterYBox, filterUBox, filterVBox, filterWhiteBox, filterGainBox, filterClipBox})
	{
		connect(box, &QCheckBox::toggled, this, [this](bool) { writeFilterParams(); });
	}
	connect(filterLevelsBox, static_cast<void (QComboBox::*)(int)>(&QComboBox::currentIndexChanged),
			this, [this](int) { writeFilterParams(); });
	connect(wipeButton, &QPushButton::clicked, this, [this]() { armMove(ConfirmWipe); });
	connect(moveButton, &QPushButton::clicked, this, [this]() { armMove(ConfirmMove); });
	connect(renumberButton, &QPushButton::clicked, this, [this]() { armRenumber(); });
	connect(renumberFrom, static_cast<void (QSpinBox::*)(int)>(&QSpinBox::valueChanged),
			this, [this](int) { syncRenumberRange(); });
	renumberKeys = new QShortcut(AppShortcuts::sequence("renumber"), this);
	renumberKeys->setContext(Qt::WidgetWithChildrenShortcut);
	connect(renumberKeys, &QShortcut::activated, this, [this]() { armRenumber(); });
	connect(saveProjectButton, &QPushButton::clicked, this, [this]() { saveLinkedProject(); });
	connect(newProjectButton, &QPushButton::clicked, this, [this]() { newProject(); });
	connect(openProjectButton, &QPushButton::clicked, this, [this]() {
		openNamedProject(selectedProject());
	});
	connect(projectList, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem *item) {
		if(item)
			openNamedProject(item->data(Qt::UserRole).toString());
	});
	connect(projectList, &QListWidget::currentRowChanged, this, [this](int) { paintButtons(); });
	connect(projectList, &QListWidget::customContextMenuRequested, this, [this](const QPoint &pos) {
		showProjectMenu(pos);
	});
	connect(closeProjectButton, &QPushButton::clicked, this, [this]() { closeLinkedProject(); });
	connect(findDupButton, &QPushButton::clicked, this, [this]() { armDuplicates(); });
	connect(extractDupButton, &QPushButton::clicked, this, [this]() { armExtract(); });
	connect(saveFormatButton, &QPushButton::clicked, this, [this]() { saveFormat(); });
	connect(useFormatButton, &QPushButton::clicked, this, [this]() { useFormat(); });
	connect(deleteFormatButton, &QPushButton::clicked, this, [this]() { deleteFormat(); });
	connect(formatList, &QListWidget::currentTextChanged, this, [this](const QString &name) {
		if(!name.isEmpty())
			formatNameEdit->setText(name);
	});
	connect(formatList, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem *) { useFormat(); });
	connect(rangeButton, &QPushButton::clicked, this, [this]() {
		armRange(rangeFromSpin->value(), rangeToSpin->value());
	});
	connect(sourceRescanButton, &QPushButton::clicked, this, [this]() { arm(ConfirmFolder); });
	connect(sourceRangeButton, &QPushButton::clicked, this, [this]() {
		armRange(sourceRangeFrom->value(), sourceRangeTo->value());
	});
	connect(tweenButton, &QPushButton::clicked, this, [this]() { armTween(); });
	connect(fillBox, &QCheckBox::toggled, this, [this](bool checked) {
		if(!applying && !restoringHistory)
			rememberEdit();
		fillOn = checked;
		syncView();
	});
	connect(fillDrawButton, &QPushButton::clicked, this, [this]() { toggleFillDraw(); });
	connect(fillSideBox, static_cast<void (QComboBox::*)(int)>(&QComboBox::currentIndexChanged),
			this, [this](int) { paintButtons(); });
	connect(fillClearButton, &QPushButton::clicked, this, [this]() { clearFillSource(); });
	connect(clonePrevButton, &QPushButton::clicked, this, [this]() { toggleClone(QString("prev")); });
	connect(cloneNextButton, &QPushButton::clicked, this, [this]() { toggleClone(QString("next")); });
	connect(restoreFixedButton, &QPushButton::clicked, this, [this]() { restoreFixedFrames(); });
	connect(restoreDamagedButton, &QPushButton::clicked, this, [this]() { restoreDamagedFrames(); });
	connect(cropFixedButton, &QPushButton::clicked, this, [this]() { cropFixedFrames(); });
	connect(repairButton, &QPushButton::clicked, this, [this]() { toggleRepair(); });
	connect(repairFeatherSpin, static_cast<void (QSpinBox::*)(int)>(&QSpinBox::valueChanged),
			this, [this](int value) {
		if(!applying && !restoringHistory)
			noteEdit();
		repairFeather = qMax(0, value);
		syncView();
	});
	connect(clearRepairButton, &QPushButton::clicked, this, [this]() { clearRepair(); });
	connect(spotButton, &QPushButton::clicked, this, [this]() { toggleSpot(); });
	connect(clearSpotButton, &QPushButton::clicked, this, [this]() { clearSpots(); });
	connect(spotFeatherSpin, static_cast<void (QSpinBox::*)(int)>(&QSpinBox::valueChanged),
			this, [this](int value) {
		if(!applying && !restoringHistory)
			noteEdit();
		spotFeather = qMax(0, value);
		syncView();
	});
	connect(spotFromSpin, static_cast<void (QSpinBox::*)(int)>(&QSpinBox::valueChanged),
			this, [this](int) {
		if(!applying && !restoringHistory)
			noteEdit();
		syncView();
	});
	connect(spotToSpin, static_cast<void (QSpinBox::*)(int)>(&QSpinBox::valueChanged),
			this, [this](int) {
		if(!applying && !restoringHistory)
			noteEdit();
		syncView();
	});
	connect(addImprintButton, &QPushButton::clicked, this, [this]() {
		if(imprints.size() >= 9)
			return;
		rememberEdit();
		imprints.append(blankImprint());
		imprintRow = imprints.size() - 1;
		refreshImprintList();
		loadImprintRow(imprintRow);
		imprintText->setFocus();
	});
	connect(removeImprintButton, &QPushButton::clicked, this, [this]() {
		if(imprintRow < 0 || imprintRow >= imprints.size())
			return;
		rememberEdit();
		imprints.removeAt(imprintRow);
		const int next = qMin(imprintRow, imprints.size() - 1);
		refreshImprintList();
		if(next >= 0)
			imprintList->setCurrentRow(next);
		else
		{
			imprintRow = -1;
			pushStamps();
		}
	});
	connect(imprintList, &QListWidget::currentRowChanged, this, [this](int row) { loadImprintRow(row); });
	connect(imprintText, &QLineEdit::textEdited, this, [this](const QString &) { writeImprintRow(); });
	connect(imprintPlace, static_cast<void (QComboBox::*)(int)>(&QComboBox::currentIndexChanged),
			this, [this](int index) {
		if(imprintPlaceSlider)
		{
			QSignalBlocker block(imprintPlaceSlider);
			imprintPlaceSlider->setValue(index);
		}
		writeImprintRow();
	});
	connect(imprintPlaceSlider, &QSlider::valueChanged, this, [this](int index) {
		if(imprintPlace && imprintPlace->currentIndex() != index)
			imprintPlace->setCurrentIndex(index);
	});
	connect(imprintColorButton, &QPushButton::clicked, this, [this]() {
		const QColor picked = QColorDialog::getColor(QColor(imprintColorButton->text()), this, tr("Kleur van de inprint"));
		if(!picked.isValid())
			return;
		imprintColorButton->setText(picked.name());
		paintColorButton(imprintColorButton, picked.name());
		writeImprintRow();
	});
	connect(imprintTransparency, static_cast<void (QSpinBox::*)(int)>(&QSpinBox::valueChanged),
			this, [this](int) { writeImprintRow(); });
	connect(imprintSize, static_cast<void (QSpinBox::*)(int)>(&QSpinBox::valueChanged),
			this, [this](int) { writeImprintRow(); });
	connect(imprintShift, static_cast<void (QSpinBox::*)(int)>(&QSpinBox::valueChanged),
			this, [this](int) { writeImprintRow(); });
	connect(imprintStart, static_cast<void (QSpinBox::*)(int)>(&QSpinBox::valueChanged),
			this, [this](int) { writeImprintRow(); });
	connect(imprintEnd, static_cast<void (QSpinBox::*)(int)>(&QSpinBox::valueChanged),
			this, [this](int) { writeImprintRow(); });
	{
		QList<QPushButton *> pressButtons;
		pressButtons << saveProjectButton << newProjectButton << openProjectButton << closeProjectButton << processButton
				<< processPauseButton << processResumeButton
				<< scanButton << rescanButton << folderButton << restoreButton
				<< saveFixButton << placeFixButton
				<< wipeButton << moveButton << renumberButton << prevButton << nextButton << gotoButton
				<< findDupButton << extractDupButton << dupPauseButton << dupResumeButton
				<< findWhiteBandButton << moveWhiteBandButton
				<< saveFormatButton << useFormatButton << deleteFormatButton
				<< rangeButton << sourceScanButton << sourceRescanButton << sourceRangeButton
				<< sourceScanPauseButton << sourceScanResumeButton
				<< sourceRescanPauseButton << sourceRescanResumeButton
				<< sourceRangePauseButton << sourceRangeResumeButton
				<< tweenButton << repairButton << clearRepairButton << drawFrameButton
				<< cropFixedButton
				<< addImprintButton << removeImprintButton;
		for(int i = 0; i < pressButtons.size(); ++i)
		{
			QPushButton *button = pressButtons.at(i);
			connect(button, &QPushButton::clicked, button, [button]() { rememberPress(button); });
		}
	}
	connect(maskBox, &QCheckBox::toggled, this, [this](bool checked) {
		hideMasks = checked;
		syncView();
	});
	connect(lockBox, &QCheckBox::toggled, this, [this](bool checked) {
		if(!applying && !restoringHistory)
			rememberEdit();
		cropLocked = checked;
		if(!checked && pairOn && !applying)
		{
			setStatus(tr("De tweede referentie gaat uit. De lijnen en de perforatievierkanten zitten niet meer aan elkaar vast."), false);
			clearPair(true);
		}
		else
		{
			syncView();
			paintButtons();
		}
	});
	connect(pairBox, &QCheckBox::toggled, this, [this](bool checked) {
		if(!applying)
		{
			if(!restoringHistory)
				rememberEdit();
			setPairEnabled(checked);
		}
	});
	connect(secondBox, &QCheckBox::toggled, this, [this](bool checked) {
		if(applying)
			return;
		if(!restoringHistory)
			rememberEdit();
		secondOn = checked;
		if(checked)
		{
			secondPadLeft = secondPadTop = secondPadRight = secondPadBottom = 0;
			const QString side = jobSide();
			QString want = QString("right");
			if(side == QLatin1String("right"))
				want = QString("left");
			else if(side == QLatin1String("top"))
				want = QString("bottom");
			else if(side == QLatin1String("bottom"))
				want = QString("top");
			const int found = secondSideBox->findData(want);
			if(found >= 0)
			{
				QSignalBlocker block(secondSideBox);
				secondSideBox->setCurrentIndex(found);
			}
		}
		paintButtons();
		if(!frames.isEmpty())
			loadFrame(index);
		setStatus(checked
				? tr("Het tweede perforatievlak staat aan.")
				: tr("Het tweede perforatievlak staat uit."), false);
	});
	connect(secondSideBox, static_cast<void (QComboBox::*)(int)>(&QComboBox::currentIndexChanged),
			this, [this](int) {
		if(applying || !secondOn)
			return;
		if(!restoringHistory)
			rememberCombo(QString("secondSide"), heldSecondSide);
		heldSecondSide = secondSideBox->currentData().toString();
		secondPadLeft = secondPadTop = secondPadRight = secondPadBottom = 0;
		if(!frames.isEmpty())
			loadFrame(index);
	});
	connect(pairSlider, &QSlider::sliderPressed, this, [this]() { rememberEdit(); });
	connect(pairSlider, static_cast<void (QSlider::*)(int)>(&QSlider::valueChanged),
			this, [this](int value) {
		pairSens = value;
		pairLabel->setText(QString::number(value));
	});
	connect(pairSlider, &QSlider::sliderReleased, this, [this]() {
		pairSens = pairSlider->value();
		if(pairOn && !frames.isEmpty())
			loadFrame(index);
	});
	connect(skippedBox, &QCheckBox::toggled, this, [this](bool checked) { applyBrowse(checked); });
	connect(faultBrowseBox, &QCheckBox::toggled, this, [this](bool checked) { applyBrowse(checked); });
	connect(autoCropBox, &QCheckBox::toggled, this, [this](bool) {
		if(!applying && !frames.isEmpty())
			loadFrame(index);
		paintButtons();
	});
	connect(edgeBox, static_cast<void (QComboBox::*)(int)>(&QComboBox::currentIndexChanged),
			this, [this](int) {
		if(!applying && !restoringHistory)
			rememberCombo(QString("edge"), heldEdge);
		heldEdge = edgeBox->currentData().toString();
		if(!applying && !frames.isEmpty())
			loadFrame(index);
	});
	connect(sideBox, static_cast<void (QComboBox::*)(int)>(&QComboBox::currentIndexChanged),
			this, [this](int) {
		if(!applying && !restoringHistory)
			rememberCombo(QString("side"), heldSide);
		heldSide = sideBox->currentData().toString();
		if(!applying && pairOn)
		{
			clearPair(false);
			setStatus(tr("De tweede referentie gaat uit omdat de kant verandert."), false);
		}
		if(!applying && !frames.isEmpty())
			loadFrame(index);
	});
	connect(sensitivitySlider, &QSlider::sliderPressed, this, [this]() { rememberEdit(); });
	connect(sensitivitySlider, static_cast<void (QSlider::*)(int)>(&QSlider::valueChanged),
			this, [this](int value) {
		sensitivity = value;
		sensitivityLabel->setText(QString::number(value));
	});
	connect(sensitivitySlider, &QSlider::sliderReleased, this, [this]() {
		sensitivity = sensitivitySlider->value();
		if(!frames.isEmpty())
			loadFrame(index);
	});
	connect(filmFormatBox, static_cast<void (QComboBox::*)(int)>(&QComboBox::currentIndexChanged),
			this, [this](int) {
		if(!applying && !restoringHistory)
			rememberEdit();
		filmFormat = filmFormatBox->currentData().toString();
		if(applying)
			return;
		if(pairOn)
		{
			const bool vertical = pairSide == QLatin1String("left") || pairSide == QLatin1String("right");
			const int along = vertical ? qAbs(pairDy) : qAbs(pairDx);
			const int pitch = formatPitchPixels();
			if(pitch < 8 || qAbs(along - pitch) > qMax(8, pitch / 4))
			{
				if(lockFormatPair())
				{
					setStatus(tr("De tweede referentie volgt de standaardafstand van het filmformaat."), false);
					syncView();
				}
			}
		}
		if(!frames.isEmpty())
			loadFrame(index);
	});
	connect(bandSlider, &QSlider::sliderPressed, this, [this]() { rememberEdit(); });
	connect(bandSlider, static_cast<void (QSlider::*)(int)>(&QSlider::valueChanged),
			this, [this](int value) {
		band = value / 100.0;
		bandLabel->setText(QString::number(value) + QLatin1String("%"));
	});
	connect(bandSlider, &QSlider::sliderReleased, this, [this]() {
		band = bandSlider->value() / 100.0;
		if(!frames.isEmpty())
			loadFrame(index);
	});
	const auto readPad = [this](int) {
		if(applying)
			return;
		noteEdit();
		historyNoted = true;
		padLeft = padLeftSpin->value();
		padRight = padRightSpin->value();
		padTop = padTopSpin->value();
		padBottom = padBottomSpin->value();
		if(!realPerf && haveManual)
			manualWindow = padLeft || padTop || padRight || padBottom;
		applyHolePad();
		tieCropToHole();
		noteFaultEdit();
		syncView();
		historyNoted = false;
	};
	connect(padLeftSpin, static_cast<void (QSpinBox::*)(int)>(&QSpinBox::valueChanged), this, readPad);
	connect(padRightSpin, static_cast<void (QSpinBox::*)(int)>(&QSpinBox::valueChanged), this, readPad);
	connect(padTopSpin, static_cast<void (QSpinBox::*)(int)>(&QSpinBox::valueChanged), this, readPad);
	connect(padBottomSpin, static_cast<void (QSpinBox::*)(int)>(&QSpinBox::valueChanged), this, readPad);
	connect(spinLeft, static_cast<void (QSpinBox::*)(int)>(&QSpinBox::valueChanged),
			this, [this](int value) { changeOffset(0, value); });
	connect(spinRight, static_cast<void (QSpinBox::*)(int)>(&QSpinBox::valueChanged),
			this, [this](int value) { changeOffset(1, value); });
	connect(spinTop, static_cast<void (QSpinBox::*)(int)>(&QSpinBox::valueChanged),
			this, [this](int value) { changeOffset(2, value); });
	connect(spinBottom, static_cast<void (QSpinBox::*)(int)>(&QSpinBox::valueChanged),
			this, [this](int value) { changeOffset(3, value); });
	connect(spinCropW, static_cast<void (QSpinBox::*)(int)>(&QSpinBox::valueChanged),
			this, [this](int) { changeCropSize(); });
	connect(spinCropH, static_cast<void (QSpinBox::*)(int)>(&QSpinBox::valueChanged),
			this, [this](int) { changeCropSize(); });
	connect(faultList, &QListWidget::itemClicked, this, [this](QListWidgetItem *item) {
		if(item)
			loadFrame(item->data(Qt::UserRole).toInt());
	});
	paintColorButton(imprintColorButton, QString("#ffffff"));
	if(imprints.isEmpty())
	{
		imprints.append(blankImprint());
		imprintRow = 0;
	}
	refreshImprintList();
	loadImprintRow(imprintRow);
	refreshFormats();
	const QList<QPushButton *> plainButtons = findChildren<QPushButton *>();
	for(int i = 0; i < plainButtons.size(); ++i)
	{
		if(plainButtons.at(i)->styleSheet().isEmpty())
			paintPlain(plainButtons.at(i));
	}
	paintDisplay(statusLabel);
	paintFresh(chooseSourceButton);
	paintDeepBlue(chooseOutputButton);
	paintOpen(fillDrawButton);
	paintFresh(clonePrevButton);
	paintOpen(cloneNextButton);
	paintBrown(restoreFixedButton);
	paintFresh(restoreDamagedButton);
	paintOpen(watermarkLogoButton);
	paintButtons();
	applyFieldTheme();
	const QList<QGroupBox *> groups = findChildren<QGroupBox *>();
	for(int i = 0; i < groups.size(); ++i)
		makeCollapsible(groups.at(i));
	syncView();
	ButtonHelp::apply(this);
}

void FrameSnedeWindow::changeEvent(QEvent *event)
{
	if(event->type() == QEvent::LanguageChange)
		retranslate();
	QDialog::changeEvent(event);
	if(event->type() == QEvent::StyleChange || event->type() == QEvent::PaletteChange
			|| event->type() == QEvent::ApplicationPaletteChange)
		applyFieldTheme();
}

void FrameSnedeWindow::retranslate()
{
	setWindowTitle(tr("Frame crop"));
	const QList<QWidget *> widgets = findChildren<QWidget *>();
	for(QWidget *widget : widgets)
	{
		if(widget == perfLabel)
			continue;
		const QByteArray source = widget->property("i18nSource").toByteArray();
		if(source.isEmpty())
			continue;
		const QString text = tr(source.constData());
		if(QLabel *label = qobject_cast<QLabel *>(widget))
			label->setText(text);
		else if(QPushButton *button = qobject_cast<QPushButton *>(widget))
			button->setText(text);
		else if(QCheckBox *box = qobject_cast<QCheckBox *>(widget))
			box->setText(text);
		else if(QGroupBox *group = qobject_cast<QGroupBox *>(widget))
		{
			group->setTitle(text);
			if(group->property("collapsible").toBool())
				group->setToolTip(tr("Samenklappen"));
		}
	}
	for(QLineEdit *edit : findChildren<QLineEdit *>())
	{
		const QByteArray source = edit->property("i18nPlaceholder").toByteArray();
		if(!source.isEmpty())
			edit->setPlaceholderText(tr(source.constData()));
	}
	for(QComboBox *box : findChildren<QComboBox *>())
	{
		const QStringList sources = box->property("i18nItems").toStringList();
		if(sources.isEmpty())
			continue;
		QSignalBlocker blocker(box);
		for(int i = 0; i < sources.size() && i < box->count(); ++i)
			box->setItemText(i, tr(sources.at(i).toUtf8().constData()));
	}
	for(QSpinBox *spin : findChildren<QSpinBox *>())
	{
		const QByteArray source = spin->property("i18nSpecial").toByteArray();
		if(!source.isEmpty())
			spin->setSpecialValueText(tr(source.constData()));
	}
	if(repairFeatherSpin)
		repairFeatherSpin->setSuffix(tr(" px"));
	if(tabs)
	{
		const char *names[] = {
			"Project", "Exporteren", "Perforatie", "Frames", "Inprint", "Foute frames", "Filters"
		};
		for(int i = 0; i < 7 && i < tabs->count(); ++i)
			tabs->setTabText(i, tr(names[i]));
		keepTabTextWhole(tabs);
	}
	if(filterAvailable)
	{
		for(int i = 0; i < filterAvailable->count(); ++i)
		{
			QListWidgetItem *row = filterAvailable->item(i);
			row->setText(filterLabel(row->data(Qt::UserRole).toString()));
		}
		refreshFilterLists();
	}
	if(filterLevelsBox)
	{
		filterLevelsBox->setItemText(0, tr("Geen"));
		filterLevelsBox->setItemText(1, tr("PC naar TV"));
		filterLevelsBox->setItemText(2, tr("TV naar PC"));
	}
	paintRangeDisplay(rangeFromSpin, tr("Van: "));
	paintRangeDisplay(rangeToSpin, tr("Tot: "));
	paintRangeDisplay(sourceRangeFrom, tr("Van: "));
	paintRangeDisplay(sourceRangeTo, tr("Tot: "));
	paintRangeDisplay(referenceFrom, tr("Van: "));
	paintRangeDisplay(referenceTo, tr("Tot: "));
	if(lockBox)
	{
		const QFontMetrics metrics(lockBox->font());
		lockBox->setMinimumWidth(metrics.boundingRect(lockBox->text()).width() + 48);
	}
	if(!realPerf && perfLabel)
		perfLabel->setText(tr("Het groene vlak dekt de perforatie tot de rand. Sleep een zijde om die rand te zetten, of gebruik de groene randen hieronder. Het kader volgt die hoek."));
	if(inputDir.isEmpty())
		countLabel->setText(tr("Geen bronmap"));
	else if(frames.size() == 1)
		countLabel->setText(tr("1 beeld"));
	else
		countLabel->setText(tr("%1 beelden").arg(frames.size()));
	paintButtons();
	paintCounts();
	updateTransport();
	syncView();
	fitSidePanel();
	ButtonHelp::apply(this);
}

void FrameSnedeWindow::fitSidePanel()
{
	if(!tabs || !sidePanel)
		return;
	keepTabTextWhole(tabs);
	int width = 0;
	for(int i = 0; i < tabs->count(); ++i)
		width = qMax(width, tabs->tabBar()->tabRect(i).right() + 1);
	if(width < 2)
		width = tabs->tabBar()->sizeHint().width();
	width += 8;
	int panel = width;
	const QList<QPushButton *> buttons = findChildren<QPushButton *>();
	int textHeight = 0;
	for(int i = 0; i < buttons.size(); ++i)
	{
		const QFontMetrics metrics(buttons.at(i)->font());
		textHeight = qMax(textHeight, metrics.height());
	}
	const int buttonHeight = textHeight + 12;
	int widest = 0;
	for(int i = 0; i < buttons.size(); ++i)
	{
		QPushButton *button = buttons.at(i);
		const QFontMetrics metrics(button->font());
		const int buttonWidth = metrics.boundingRect(button->text()).width() + 22;
		button->setFixedSize(buttonWidth, buttonHeight);
		button->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
		if(sidePanel->isAncestorOf(button) && !button->isHidden())
			widest = qMax(widest, buttonWidth);
	}
	panel = qMax(panel, widest + 28);
	const QList<QHBoxLayout *> rows = sidePanel->findChildren<QHBoxLayout *>();
	for(int i = 0; i < rows.size(); ++i)
	{
		QHBoxLayout *row = rows.at(i);
		int need = 0;
		int shown = 0;
		for(int j = 0; j < row->count(); ++j)
		{
			QWidget *widget = row->itemAt(j)->widget();
			if(!widget || widget->isHidden())
				continue;
			if(qobject_cast<QPushButton *>(widget))
				need += widget->width();
			else if(widget->sizePolicy().horizontalPolicy() == QSizePolicy::Expanding
					|| widget->sizePolicy().horizontalPolicy() == QSizePolicy::MinimumExpanding)
				need += 72;
			else
				need += widget->minimumSizeHint().width();
			++shown;
		}
		if(shown > 1)
			need += row->spacing() * (shown - 1);
		panel = qMax(panel, need + 36);
	}
	const QList<QLayout *> layouts = findChildren<QLayout *>();
	for(int i = 0; i < layouts.size(); ++i)
	{
		QLayout *layout = layouts.at(i);
		for(int j = 0; j < layout->count(); ++j)
		{
			QWidget *widget = layout->itemAt(j)->widget();
			if(!qobject_cast<QPushButton *>(widget))
				continue;
			if(widget == chooseSourceButton || widget == chooseOutputButton)
				layout->setAlignment(widget, Qt::AlignRight | Qt::AlignVCenter);
			else
				layout->setAlignment(widget, Qt::AlignLeft | Qt::AlignVCenter);
		}
	}
	const QList<QCheckBox *> boxes = sidePanel->findChildren<QCheckBox *>();
	for(int i = 0; i < boxes.size(); ++i)
	{
		QCheckBox *box = boxes.at(i);
		const QFontMetrics metrics(box->font());
		const int needed = metrics.boundingRect(box->text()).width() + 36;
		box->setMinimumWidth(needed);
		panel = qMax(panel, needed + 28);
	}
	sidePanel->setFixedWidth(panel);
	if(repairHint)
		repairHint->updateGeometry();
	if(spotHint)
		spotHint->updateGeometry();
	if(toolScroll)
		toolScroll->updateGeometry();
}

void FrameSnedeWindow::setHintsOpen(bool open)
{
	if(repairHint)
		repairHint->setVisible(open);
	if(spotHint)
		spotHint->setVisible(open);
	if(hintToggle && hintToggle->isChecked() != open)
		hintToggle->setChecked(open);
	QSettings settings;
	settings.setValue(QString("ui/frameHints"), open);
	if(toolScroll && toolScroll->widget())
		toolScroll->widget()->updateGeometry();
	if(toolScroll)
		toolScroll->updateGeometry();
}

void FrameSnedeWindow::showEvent(QShowEvent *event)
{
	QDialog::showEvent(event);
	fitSidePanel();
	QTimer::singleShot(0, this, [this]() { fitSidePanel(); });
}

QStringList FrameSnedeWindow::pythonCommand(const QStringList &tail) const
{
	QStringList args = pythonPrefix;
	args << tail;
	return args;
}

void FrameSnedeWindow::hideConsole(QProcess *process) const
{
#ifdef Q_OS_WIN
	process->setCreateProcessArgumentsModifier([](QProcess::CreateProcessArguments *args) {
		args->flags |= 0x08000000; // CREATE_NO_WINDOW
	});
#else
	Q_UNUSED(process);
#endif
}

void FrameSnedeWindow::collectPythonChoices()
{
	pythonPrograms.clear();
	pythonPrefixes.clear();
	pythonChoice = 0;
	auto addChoice = [this](const QString &program, const QStringList &prefix) {
		if(program.isEmpty())
			return;
		for(int i = 0; i < pythonPrograms.size(); ++i)
		{
			if(pythonPrograms.at(i) == program && pythonPrefixes.at(i) == prefix)
				return;
		}
		pythonPrograms << program;
		pythonPrefixes << prefix;
	};
#ifdef Q_OS_WIN
	const QString bundled = QDir(QCoreApplication::applicationDirPath()).filePath(QString("python/python.exe"));
	if(QFileInfo(bundled).isFile())
		addChoice(bundled, QStringList());
	const QString py = QStandardPaths::findExecutable(QString("py"));
	addChoice(py, QStringList() << QString("-3.12"));
	addChoice(py, QStringList() << QString("-3.11"));
	addChoice(py, QStringList() << QString("-3.10"));
	addChoice(py, QStringList() << QString("-3"));
	const QString pathPython = QStandardPaths::findExecutable(QString("python"));
	if(!pathPython.contains(QString("WindowsApps"), Qt::CaseInsensitive))
		addChoice(pathPython, QStringList());
	const QString local = QString::fromLocal8Bit(qgetenv("LOCALAPPDATA"));
	QDir localRoot(QDir(local).filePath(QString("Programs/Python")));
	const QStringList localDirs = localRoot.entryList(QStringList() << QString("Python3*"), QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name | QDir::Reversed);
	for(int i = 0; i < localDirs.size(); ++i)
		addChoice(localRoot.filePath(localDirs.at(i) + QString("/python.exe")), QStringList());
	const QString programFiles = QString::fromLocal8Bit(qgetenv("ProgramFiles"));
	QDir machineRoot(programFiles);
	const QStringList machineDirs = machineRoot.entryList(QStringList() << QString("Python3*"), QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name | QDir::Reversed);
	for(int i = 0; i < machineDirs.size(); ++i)
		addChoice(machineRoot.filePath(machineDirs.at(i) + QString("/python.exe")), QStringList());
#else
	addChoice(QStandardPaths::findExecutable(QString("python3")), QStringList());
	addChoice(QStandardPaths::findExecutable(QString("python")), QStringList());
#endif
}

bool FrameSnedeWindow::usePythonChoice(int choice)
{
	if(choice < 0 || choice >= pythonPrograms.size())
		return false;
	pythonChoice = choice;
	pythonProgram = pythonPrograms.at(choice);
	pythonPrefix = pythonPrefixes.at(choice);
	pipTried = false;
	return true;
}

void FrameSnedeWindow::startEngine()
{
	collectPythonChoices();
	if(!usePythonChoice(0) || appFolder.isEmpty())
	{
		setStatus(tr("FrameSnede kon niet starten. Python 3.10 of nieuwer is nodig."), true);
		return;
	}
	setStatus(tr("FrameSnede starten..."), false);
	checkPython();
}

void FrameSnedeWindow::checkPython()
{
	QProcess *check = new QProcess(this);
	check->setWorkingDirectory(appFolder);
	check->setProcessEnvironment(pythonEnvironment());
	hideConsole(check);
	connect(check, static_cast<void (QProcess::*)(int, QProcess::ExitStatus)>(&QProcess::finished),
			this, [this, check](int code, QProcess::ExitStatus) {
		const QString detail = lastLine(check->readAllStandardError());
		check->deleteLater();
		if(code == 0)
		{
			checkLibraries();
			return;
		}
		if(usePythonChoice(pythonChoice + 1))
		{
			checkPython();
			return;
		}
		setStatus(detail.isEmpty()
				? tr("FrameSnede kon niet starten. Python 3.10 of nieuwer is nodig.")
				: detail, true);
	});
	connect(check, &QProcess::errorOccurred, this, [this, check](QProcess::ProcessError error) {
		if(error != QProcess::FailedToStart)
			return;
		check->deleteLater();
		if(usePythonChoice(pythonChoice + 1))
		{
			checkPython();
			return;
		}
		setStatus(tr("FrameSnede kon niet starten. Python 3.10 of nieuwer is nodig."), true);
	});
	check->start(pythonProgram, pythonCommand(QStringList()
			<< "-c"
			<< "import sys\n"
			   "raise SystemExit(0 if sys.version_info >= (3, 10) else 3)\n"));
}

void FrameSnedeWindow::checkLibraries()
{
	QProcess *check = new QProcess(this);
	check->setWorkingDirectory(appFolder);
	check->setProcessEnvironment(pythonEnvironment());
	hideConsole(check);
	connect(check, static_cast<void (QProcess::*)(int, QProcess::ExitStatus)>(&QProcess::finished),
			this, [this, check](int code, QProcess::ExitStatus) {
		const QString detail = lastLine(check->readAllStandardError());
		check->deleteLater();
		if(code == 0)
		{
			startServer();
			return;
		}
		if(!pipTried)
		{
			pipTried = true;
			installRequirements();
			return;
		}
		setStatus(detail.isEmpty()
				? tr("De bibliotheken van FrameSnede ontbreken.")
				: detail, true);
	});
	connect(check, &QProcess::errorOccurred, this, [this, check](QProcess::ProcessError error) {
		if(error != QProcess::FailedToStart)
			return;
		check->deleteLater();
		setStatus(tr("De bibliotheken van FrameSnede ontbreken."), true);
	});
	check->start(pythonProgram, pythonCommand(QStringList()
			<< "-c"
			<< "import cv2, PIL, numpy\n"));
}

void FrameSnedeWindow::installRequirements()
{
	setStatus(tr("Bibliotheken installeren. Dit kan even duren."), false);
	QProcess *pip = new QProcess(this);
	pip->setWorkingDirectory(appFolder);
	pip->setProcessEnvironment(pythonEnvironment());
	hideConsole(pip);
	connect(pip, &QProcess::errorOccurred, this, [this, pip](QProcess::ProcessError error) {
		if(error != QProcess::FailedToStart)
			return;
		pip->deleteLater();
		setStatus(tr("De bibliotheken konden niet geinstalleerd worden."), true);
	});
	connect(pip, static_cast<void (QProcess::*)(int, QProcess::ExitStatus)>(&QProcess::finished),
			this, [this, pip](int code, QProcess::ExitStatus) {
		const QString detail = lastLine(pip->readAllStandardError());
		pip->deleteLater();
		if(code == 0)
			checkLibraries();
		else
			setStatus(detail.isEmpty()
					? tr("De bibliotheken konden niet geinstalleerd worden.")
					: detail, true);
	});
	pip->start(pythonProgram, pythonCommand(QStringList()
			<< "-m" << "pip" << "install" << "-r"
			<< QDir(appFolder).filePath("requirements.txt")));
}

void FrameSnedeWindow::startServer()
{
	if(engine)
		return;
	engine = new QProcess(this);
	engine->setWorkingDirectory(appFolder);
	engine->setProcessEnvironment(pythonEnvironment());
	hideConsole(engine);
	connect(engine, &QProcess::readyReadStandardOutput, this, [this]() { readEngineOutput(); });
	connect(engine, static_cast<void (QProcess::*)(int, QProcess::ExitStatus)>(&QProcess::finished),
			this, [this](int, QProcess::ExitStatus) {
		if(!engineReady)
		{
			const QString detail = lastLine(engine->readAllStandardError());
			setStatus(detail.isEmpty()
					? tr("FrameSnede kon niet starten. Python 3.10 of nieuwer is nodig.")
					: detail, true);
			return;
		}
		engineReady = false;
		baseUrl.clear();
		setStatus(tr("FrameSnede is gestopt."), true);
		paintButtons();
	});
	connect(engine, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
		if(error == QProcess::FailedToStart)
			setStatus(tr("FrameSnede kon niet starten. Python 3.10 of nieuwer is nodig."), true);
	});
	engine->start(pythonProgram, pythonCommand(QStringList()
			<< "-m" << "framesnede" << "serve" << "--no-browser" << "--port" << QString::number(kPreviewPort)));
	QTimer::singleShot(8000, this, [this]() {
		if(!engineReady)
			setStatus(tr("FrameSnede start niet. Python 3.10 of nieuwer is nodig."), true);
	});
}

void FrameSnedeWindow::readEngineOutput()
{
	engineOut += engine->readAllStandardOutput();
	if(engineReady)
		return;
	const QByteArray key("draait op ");
	const int mark = engineOut.indexOf(key);
	if(mark < 0)
		return;
	const int start = mark + key.size();
	const int end = engineOut.indexOf('\n', start);
	if(end < 0)
		return;
	const QString url = QString::fromUtf8(engineOut.mid(start, end - start)).trimmed();
	if(!url.startsWith("http://"))
		return;
	baseUrl = url;
	pingEngine(0);
}

void FrameSnedeWindow::pingEngine(int attempt)
{
	if(baseUrl.isEmpty())
		return;
	QNetworkRequest request(QUrl(baseUrl + "/api/job"));
	QNetworkReply *reply = net->get(request);
	connect(reply, &QNetworkReply::finished, this, [this, reply, attempt]() {
		reply->deleteLater();
		const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
		if(status == 200)
		{
			engineReady = true;
			setStatus(tr("FrameSnede is klaar."), false);
			paintButtons();
			QTimer::singleShot(0, this, [this]() {
				applyProjectsFolder();
				refreshProjects();
				if(!queuedNewProject.isEmpty())
				{
					const QString name = queuedNewProject;
					queuedNewProject.clear();
					newProjectNamed(name);
				}
				else if(!queuedProject.isEmpty())
				{
					const QString name = queuedProject;
					queuedProject.clear();
					openNamedProject(name);
				}
			});
			return;
		}
		if(attempt >= 80)
		{
			setStatus(tr("FrameSnede antwoordt niet."), true);
			return;
		}
		QTimer::singleShot(250, this, [this, attempt]() { pingEngine(attempt + 1); });
	});
}

void FrameSnedeWindow::setStatus(const QString &text, bool error)
{
	const QByteArray bytes = text.toUtf8();
	const QString shown = QCoreApplication::translate("QDialog", bytes.constData());
	statusFullText = shown;
	statusLabel->setToolTip(shown);
	statusLabel->setText(shown);
	paintDisplay(statusLabel);
	elideStatus();
	if(error)
		statusLabel->setStyleSheet(
				"QLabel { background: transparent; color: #e15b4c; font-weight: 700;"
				" padding: 3px 6px; border: 1px solid #8a8a8a; }");
}

void FrameSnedeWindow::paintButtons()
{
	const bool ready = readyForJob();
	const bool canRun = ready && !jobSide().isEmpty();
	const int count = faults.size();
	const bool previous = !kept.isEmpty() && !sameFaultSet(kept, faults);
	scanButton->setEnabled(canRun);
	rescanButton->setVisible(count > 0);
	rescanButton->setEnabled(canRun && count > 0);
	folderButton->setVisible(false);
	folderButton->setEnabled(canRun);
	sourceScanButton->setEnabled(canRun);
	sourceRescanButton->setEnabled(canRun);
	rangeButton->setEnabled(canRun && !frames.isEmpty());
	sourceRangeButton->setEnabled(canRun && !frames.isEmpty());
	const auto gateTask = [this](QPushButton *pause, QPushButton *resume, const char *task) {
		pause->setEnabled(jobActive && activeTask == QLatin1String(task) && !pausing);
		resume->setEnabled(!jobActive && pausedTask == QLatin1String(task));
	};
	gateTask(processPauseButton, processResumeButton, "process");
	gateTask(sourceScanPauseButton, sourceScanResumeButton, "scan-first");
	gateTask(sourceRescanPauseButton, sourceRescanResumeButton, "scan-full");
	gateTask(sourceRangePauseButton, sourceRangeResumeButton, "scan-range");
	gateTask(dupPauseButton, dupResumeButton, "duplicates");
	rangeFromSpin->setEnabled(!jobActive && !frames.isEmpty());
	rangeToSpin->setEnabled(!jobActive && !frames.isEmpty());
	sourceRangeFrom->setEnabled(!jobActive && !frames.isEmpty());
	sourceRangeTo->setEnabled(!jobActive && !frames.isEmpty());
	restoreButton->setVisible(previous);
	restoreButton->setEnabled(!jobActive && previous);
	if(saveFixButton)
		saveFixButton->setEnabled(!jobActive && editingFault() && haveOffsets);
	if(placeFixButton)
		placeFixButton->setEnabled(!jobActive && !faultFixes.isEmpty() && !outputDir.trimmed().isEmpty());
	processButton->setEnabled(canRun && !outputDir.trimmed().isEmpty());
	if(mp4Button)
		mp4Button->setEnabled(!jobActive && !mp4Process && !outputDir.trimmed().isEmpty());
	paintHistoryButtons();
	if(mp4FpsSpin)
		mp4FpsSpin->setEnabled(!mp4Process);
	stopButton->setEnabled(jobActive || mp4Process);
	if(sectionStopButton)
		sectionStopButton->setEnabled(jobActive || mp4Process);
	if(resetInputsButton)
		resetInputsButton->setEnabled(!jobActive);
	if(referenceBox)
	{
		const bool ready = !jobActive && !frames.isEmpty();
		const bool referenceOn = ready && referenceBox->isChecked();
		const bool referenceRange = referenceOn
				&& referenceScope->currentData().toString() == QLatin1String("range");
		referenceBox->setEnabled(ready);
		referenceScope->setEnabled(referenceOn);
		referenceFrom->setEnabled(referenceRange);
		referenceTo->setEnabled(referenceRange);
	}
	if(selectionBox)
	{
		const bool ready = !jobActive && !frames.isEmpty();
		selectionBox->setEnabled(ready);
		if(selectionFrom)
			selectionFrom->setEnabled(ready);
		if(selectionTo)
			selectionTo->setEnabled(ready);
		if(selectionAddButton)
			selectionAddButton->setEnabled(ready);
		if(selectionFrameButton)
			selectionFrameButton->setEnabled(ready);
		if(selectionRemoveButton)
			selectionRemoveButton->setEnabled(ready && selectionList && selectionList->count() > 0);
		if(selectionList)
			selectionList->setEnabled(ready);
	}
	chooseSourceButton->setEnabled(engineReady && !jobActive);
	chooseOutputButton->setEnabled(!jobActive);
	edgeBox->setEnabled(!frames.isEmpty() && !jobActive);
	if(filmFormatBox)
		filmFormatBox->setEnabled(!frames.isEmpty() && !jobActive);
	sideBox->setEnabled(!frames.isEmpty() && !jobActive);
	sensitivitySlider->setEnabled(!frames.isEmpty() && !jobActive);
	pairBox->setEnabled(!frames.isEmpty() && !jobActive);
	pairSlider->setEnabled((pairOn || pairPlacing) && !jobActive);
	if(secondBox)
		secondBox->setEnabled(!frames.isEmpty() && !jobActive);
	if(secondSideBox)
		secondSideBox->setEnabled(secondOn && !frames.isEmpty() && !jobActive);
	bandSlider->setEnabled(!frames.isEmpty() && !jobActive);
	const bool hold = linesHeld();
	const bool lines = haveOffsets && !hold && !jobActive;
	spinLeft->setEnabled(lines);
	spinRight->setEnabled(lines);
	spinTop->setEnabled(lines);
	spinBottom->setEnabled(lines);
	if(spinCropW)
		spinCropW->setEnabled(lines);
	if(spinCropH)
		spinCropH->setEnabled(lines);
	lockBox->setEnabled(haveOffsets && !jobActive);
	resetButton->setEnabled(realPerf && boxOk(lastSuggestion) && !hold && !jobActive);
	if(resetHoleButton)
		resetHoleButton->setEnabled(!frames.isEmpty() && !jobActive);
	skippedBox->setEnabled(!faults.isEmpty());
	faultBrowseBox->setEnabled(!faults.isEmpty());
	const bool canShift = engineReady && !frames.isEmpty() && !jobActive;
	wipeButton->setEnabled(canShift);
	moveButton->setEnabled(canShift);
	const bool canRenumber = canShift && !faultsStillInFolder();
	if(renumberButton)
		renumberButton->setEnabled(canRenumber);
	if(renumberPrefix)
		renumberPrefix->setEnabled(canShift);
	if(renumberFrom)
		renumberFrom->setEnabled(canShift);
	if(renumberTo)
		renumberTo->setEnabled(canShift);
	if(renumberButton)
	{
		if(confirmKind != ConfirmRenumber)
			renumberButton->setText(tr("Hernummer frames"));
		else
			renumberButton->setText(tr("Ja, hernummer"));
	}
	gotoButton->setEnabled(canShift);
	findDupButton->setEnabled(canRun);
	extractDupButton->setEnabled(!jobActive && !duplicateNames.isEmpty());
	extractDupButton->setVisible(!duplicateNames.isEmpty());
	dupList->setVisible(!duplicateNames.isEmpty());
	findWhiteBandButton->setEnabled(engineReady && !jobActive && !outputDir.trimmed().isEmpty());
	moveWhiteBandButton->setEnabled(!jobActive && !whiteBandNames.isEmpty());
	moveWhiteBandButton->setVisible(!whiteBandNames.isEmpty());
	whiteBandList->setVisible(!whiteBandNames.isEmpty());
	shiftSpin->setEnabled(!jobActive && !frames.isEmpty());
	saveProjectButton->setEnabled(engineReady && !jobActive && !inputDir.isEmpty());
	newProjectButton->setEnabled(engineReady && !jobActive);
	openProjectButton->setEnabled(engineReady && !jobActive && !selectedProject().isEmpty());
	closeProjectButton->setEnabled(engineReady && !jobActive);
	if(confirmKind != ConfirmWipe)
		wipeButton->setText(tr("Wis frame"));
	else
		wipeButton->setText(tr("Ja, wis"));
	if(confirmKind != ConfirmMove)
		moveButton->setText(tr("Verplaats frame"));
	else
		moveButton->setText(tr("Ja, verplaats"));
	if(confirmKind != ConfirmScan)
	{
		scanButton->setText(tr("Toon foute frames"));
		sourceScanButton->setText(tr("Zoek foute frames"));
	}
	else
	{
		scanButton->setText(tr("Ja, scan"));
		sourceScanButton->setText(tr("Ja, scan"));
	}
	if(confirmKind != ConfirmRescan)
	{
		rescanButton->setText(count == 1
				? tr("Her-scan het foute frame")
				: tr("Her-scan %1 foute frames").arg(count));
	}
	else
		rescanButton->setText(tr("Ja, her-scan"));
	if(confirmKind != ConfirmFolder)
	{
		folderButton->setText(tr("Her-scan de hele map"));
		sourceRescanButton->setText(tr("Her-scan de hele map"));
	}
	else
	{
		folderButton->setText(tr("Ja, hele map"));
		sourceRescanButton->setText(tr("Ja, hele map"));
	}
	if(confirmKind != ConfirmRange)
	{
		rangeButton->setText(tr("Her-scan dit bereik"));
		sourceRangeButton->setText(tr("Her-scan dit bereik"));
	}
	else
	{
		rangeButton->setText(tr("Ja, dit bereik"));
		sourceRangeButton->setText(tr("Ja, dit bereik"));
	}
	if(confirmKind != ConfirmTween)
		tweenButton->setText(tr("Maak tussenframes"));
	else
		tweenButton->setText(tr("Ja, maak ze"));
	if(confirmKind != ConfirmDeleteFormat)
		deleteFormatButton->setText(tr("Wis formaat"));
	else
		deleteFormatButton->setText(tr("Ja, wis"));
	saveFormatButton->setEnabled(haveOffsets && !jobActive);
	useFormatButton->setEnabled(!jobActive && formatList->currentItem() != 0);
	deleteFormatButton->setEnabled(!jobActive && formatList->currentItem() != 0);
	tweenButton->setEnabled(engineReady && frames.size() >= 2 && !jobActive);
	tweenSpanSpin->setEnabled(tweenButton->isEnabled());
	tweenCountSpin->setEnabled(tweenButton->isEnabled());
	addImprintButton->setEnabled(!jobActive && imprints.size() < 9);
	removeImprintButton->setEnabled(!jobActive && imprintRow >= 0);
	const bool editImprint = !jobActive;
	imprintText->setEnabled(editImprint);
	if(fillBox)
		fillBox->setEnabled(!jobActive);
	if(fillSideBox)
		fillSideBox->setEnabled(!jobActive && fillOn);
	if(fillCornerLabel)
	{
		const QString corner = activeFillCorner();
		QString mark = tr("LB");
		QString name = tr("Links-boven");
		if(corner == QLatin1String("left-bottom"))
		{
			mark = tr("LO");
			name = tr("Links-onder");
		}
		else if(corner == QLatin1String("right-top"))
		{
			mark = tr("RB");
			name = tr("Rechts-boven");
		}
		else if(corner == QLatin1String("right-bottom"))
		{
			mark = tr("RO");
			name = tr("Rechts-onder");
		}
		fillCornerLabel->setText(mark);
		fillCornerLabel->setToolTip(name);
		fillCornerLabel->setEnabled(!jobActive && fillOn);
	}
	if(fillDrawButton)
	{
		fillDrawButton->setEnabled(!jobActive && fillOn && !frames.isEmpty());
		const QString corner = activeFillCorner();
		const bool sideSet = (corner == QLatin1String("left-bottom") && fillLeftBottomSet)
				|| (corner == QLatin1String("right-top") && fillRightTopSet)
				|| (corner == QLatin1String("right-bottom") && fillRightBottomSet)
				|| (corner == QLatin1String("left-top") && fillLeftTopSet);
		fillDrawButton->setText(fillDrawMode ? tr("Sleep het opvuldeel")
				: (sideSet ? tr("Vervang opvuldeel") : tr("Teken opvuldeel")));
		fillDrawButton->setToolTip(!fillDrawMode && sideSet
				? tr("Sleep een nieuw vlak. Dat vlak vervangt het vorige opvuldeel van deze kant.")
				: tr("Sleep het stuk beeld dat de gekozen perforatie vult."));
	}
	if(fillClearButton)
		fillClearButton->setEnabled(!jobActive && (fillLeftTopSet || fillLeftBottomSet || fillRightTopSet || fillRightBottomSet));
	if(clonePrevButton)
	{
		clonePrevButton->setEnabled(!jobActive && (!frames.isEmpty() || holdingFix));
		clonePrevButton->setText(cloneFrom == QLatin1String("prev") ? tr("Sleep het vlak") : tr("Kopieer van vorig frame"));
	}
	if(cloneNextButton)
	{
		cloneNextButton->setEnabled(!jobActive && (!frames.isEmpty() || holdingFix));
		cloneNextButton->setText(cloneFrom == QLatin1String("next") ? tr("Sleep het vlak") : tr("Kopieer van volgend frame"));
	}
	if(restoreFixedButton)
		restoreFixedButton->setEnabled(!jobActive && !inputDir.isEmpty());
	if(restoreDamagedButton)
		restoreDamagedButton->setEnabled(!jobActive && !inputDir.isEmpty());
	if(cropFixedButton)
		cropFixedButton->setEnabled(!jobActive && !fixedNames.isEmpty() && !outputDir.trimmed().isEmpty());
	repairButton->setEnabled(!jobActive && !frames.isEmpty());
	clearRepairButton->setEnabled(!jobActive && haveRepair);
	repairFeatherSpin->setEnabled(!jobActive);
	if(spotButton)
	{
		spotButton->setEnabled(!jobActive && !frames.isEmpty());
		spotButton->setText(spotMode ? tr("Sleep het vulvlak") : tr("Teken vulvlak"));
	}
	if(clearSpotButton)
		clearSpotButton->setEnabled(!jobActive && !spotPatches.isEmpty());
	if(spotFeatherSpin)
		spotFeatherSpin->setEnabled(!jobActive);
	if(spotFromSpin)
		spotFromSpin->setEnabled(!jobActive && !frames.isEmpty());
	if(spotToSpin)
		spotToSpin->setEnabled(!jobActive && !frames.isEmpty());
	repairButton->setText(!repairMode ? tr("Teken herstelvak")
			: (repairStep == 2 ? tr("Sleep de uitsnede") : tr("Sleep de grootte")));
	drawFrameButton->setEnabled(!jobActive && !frames.isEmpty());
	drawFrameButton->setText(drawFrameMode ? tr("Sleep de rechthoek") : tr("Teken frame"));
	const bool canPad = !jobActive && (realPerf || haveManual);
	padLeftSpin->setEnabled(canPad);
	padRightSpin->setEnabled(canPad);
	padTopSpin->setEnabled(canPad);
	padBottomSpin->setEnabled(canPad);
	imprintPlace->setEnabled(editImprint);
	imprintColorButton->setEnabled(editImprint);
	imprintTransparency->setEnabled(editImprint);
	imprintSize->setEnabled(editImprint);
	imprintShift->setEnabled(editImprint);
	imprintStart->setEnabled(editImprint);
	imprintEnd->setEnabled(editImprint);
	if(imprintPlaceSlider)
		imprintPlaceSlider->setEnabled(editImprint);
	if(imprintTransparencySlider)
		imprintTransparencySlider->setEnabled(editImprint);
	if(imprintSizeSlider)
		imprintSizeSlider->setEnabled(editImprint);
	if(imprintShiftSlider)
		imprintShiftSlider->setEnabled(editImprint);
	if(imprintStartSlider)
		imprintStartSlider->setEnabled(editImprint);
	if(imprintEndSlider)
		imprintEndSlider->setEnabled(editImprint);
	if(confirmKind != ConfirmDuplicates)
		findDupButton->setText(tr("Zoek identieke frames"));
	else
		findDupButton->setText(tr("Ja, zoek"));
	if(confirmKind != ConfirmExtract)
		extractDupButton->setText(duplicateNames.size() == 1
				? tr("Verplaats naar dubbel")
				: tr("Verplaats %1 naar dubbel").arg(duplicateNames.size()));
	else
		extractDupButton->setText(tr("Ja, verplaats"));
	if(confirmKind != ConfirmWhiteBand)
		findWhiteBandButton->setText(tr("Zoek witte band"));
	else
		findWhiteBandButton->setText(tr("Ja, zoek"));
	if(confirmKind != ConfirmWhiteMove)
		moveWhiteBandButton->setText(whiteBandNames.size() == 1
				? tr("Verplaats naar witte band")
				: tr("Verplaats %1 naar witte band").arg(whiteBandNames.size()));
	else
		moveWhiteBandButton->setText(tr("Ja, verplaats"));
	const int keptCount = kept.size();
	restoreButton->setText(keptCount == 1
			? tr("Zet het vorige foute frame terug")
			: tr("Zet %1 vorige foute frames terug").arg(keptCount));
	if(hold)
	{
		lineHint->setText(tr("Alleen door foute frames houdt de lijnen vast. Fixeer afmetingen om het kader te verplaatsen."));
	}
	else if(drawFrameMode)
	{
		lineHint->setText(tr("Sleep een rechthoek om het beeld. Die rechthoek wordt het kader en blijft aan de perforatie hangen."));
	}
	else if(cropLocked && pairOn)
	{
		lineHint->setText(tr("De lijnen en beide perforatievierkanten zitten aan elkaar vast. Lukt het ene gat niet, dan geldt het andere. Sleep een vierkant om alles samen te verplaatsen."));
	}
	else if(cropLocked)
	{
		lineHint->setText(tr("De lijnen schuiven niet meer los van elkaar. Sleep het kader om het te verplaatsen. Sleep een zijde van het groene vlak om de rand van de perforatie te zetten. Het kader schuift mee."));
	}
	else
	{
		lineHint->setText(tr("Teken frame zet het kader met een rechthoek. Het groene vlak dekt de perforatie tot de rand. Sleep een zijde om die rand bij te stellen. Het kader volgt die hoek. De lijnen mogen een deel van de perforatie meenemen, links en rechts. Dat stuk wordt gevuld met het beeld ernaast."));
	}
	fitSidePanel();
}

void FrameSnedeWindow::syncView()
{
	const bool hold = linesHeld();
	const bool canResize = haveOffsets && !hold && !cropLocked && !jobActive && !drawFrameMode && !fillDrawMode;
	const bool canMove = haveOffsets && !hold && !jobActive && !drawFrameMode && !fillDrawMode;
	if(realPerf)
		view->setPerforation(true, perfRect);
	else
		view->setPerforation(haveManual, manualRect);
	{
		const QRect partner = partnerRect();
		view->setPartner((pairOn || pairPlacing) && !partner.isNull(), partner);
	}
	view->setSecond(secondOn && !secondRect.isNull(), secondRect);
	view->setDrawFrame(drawFrameMode && !jobActive);
	view->setHoleDraggable(!jobActive && !drawFrameMode && !repairMode && !fillDrawMode && !spotMode && cloneFrom.isEmpty() && (realPerf || haveManual));
	const bool tied = anchorModeHole && (realPerf || haveManual);
	const int ax = tied ? anchorX : 0;
	const int ay = tied ? anchorY : 0;
	view->setCrop(haveOffsets, ax, ay, offLeft, offRight, offTop, offBottom, canResize, canMove);
	view->setRepairMode((repairMode || spotMode || (fillDrawMode && fillStep == 1) || !cloneFrom.isEmpty()) && !jobActive);
	view->setFillGuide(fillDrawMode ? fillStep : 0, activeFillCorner());
	{
		QString focus = QString("crop");
		if(!cloneFrom.isEmpty())
			focus = QString("clone");
		else if(fillDrawMode)
			focus = QString("fill");
		else if(spotMode)
			focus = QString("spot");
		else if(repairMode)
			focus = QString("repair");
		else if(drawFrameMode)
			focus = QString("frame");
		view->setMaskView(hideMasks, focus);
	}
	showCloneRects();
	view->setRepairFeather(repairFeather);
	view->setSpotFill(
			spotFromSpin ? spotFromSpin->value() : 1,
			spotToSpin ? spotToSpin->value() : 1,
			spotFeather);
	view->setSideInners(leftInner, rightInner);
	rebuildFillHoles();
	{
		const bool tiedFill = anchorModeHole && (realPerf || haveManual);
		const int fax = tiedFill ? anchorX : 0;
		const int fay = tiedFill ? anchorY : 0;
		QList<FrameSnedeView::FillHole> shown;
		for(int i = 0; i < fillHoleRects.size(); ++i)
		{
			FrameSnedeView::FillHole hole;
			hole.rect = fillHoleRects.at(i);
			hole.side = fillHoleSides.value(i);
			shown.append(hole);
		}
		const QRect leftTopSource(fillLeftTop.translated(fax, fay));
		const QRect leftBottomSource(fillLeftBottom.translated(fax, fay));
		const QRect rightTopSource(fillRightTop.translated(fax, fay));
		const QRect rightBottomSource(fillRightBottom.translated(fax, fay));
		view->setFill(fillOn, shown, fillLeftTopSet, leftTopSource, fillLeftBottomSet, leftBottomSource,
				fillRightTopSet, rightTopSource, fillRightBottomSet, rightBottomSource);
	}
	view->setFilters(frameFilters, filterPreviewBox && filterPreviewBox->isChecked());
	showRepairs();
	{
		QSignalBlocker b1(spinLeft);
		QSignalBlocker b2(spinRight);
		QSignalBlocker b3(spinTop);
		QSignalBlocker b4(spinBottom);
		spinLeft->setValue(offLeft);
		spinRight->setValue(offRight);
		spinTop->setValue(offTop);
		spinBottom->setValue(offBottom);
	}
	if(spinCropW && spinCropH)
	{
		QSignalBlocker bw(spinCropW);
		QSignalBlocker bh(spinCropH);
		if(haveOffsets)
		{
			spinCropW->setValue(offRight - offLeft);
			spinCropH->setValue(offBottom - offTop);
		}
	}
	{
		QSignalBlocker p1(padLeftSpin);
		QSignalBlocker p2(padRightSpin);
		QSignalBlocker p3(padTopSpin);
		QSignalBlocker p4(padBottomSpin);
		padLeftSpin->setValue(padLeft);
		padRightSpin->setValue(padRight);
		padTopSpin->setValue(padTop);
		padBottomSpin->setValue(padBottom);
	}
	if(!haveOffsets)
		cropSize->setText(tr("Nog geen kader"));
	else
	{
		cropSize->setText(tr("%1 x %2 px")
				.arg(offRight - offLeft)
				.arg(offBottom - offTop));
	}
	pushStamps();
}

bool FrameSnedeWindow::applyOffsets(int left, int right, int top, int bottom, bool fromUser)
{
	if(right - left < 8 || bottom - top < 8)
		return false;
	if(fromUser && !historyNoted && !editGesture && !restoringHistory)
		rememberEdit();
	applying = true;
	offLeft = left;
	offRight = right;
	offTop = top;
	offBottom = bottom;
	haveOffsets = true;
	if(fromUser)
	{
		fallback = false;
		noteFaultEdit();
	}
	syncView();
	paintButtons();
	applying = false;
	const int cropWidth = offRight - offLeft;
	const int cropHeight = offBottom - offTop;
	if(cropSizeHandler && (cropWidth != notedCropWidth || cropHeight != notedCropHeight))
	{
		notedCropWidth = cropWidth;
		notedCropHeight = cropHeight;
		cropSizeHandler(cropWidth, cropHeight);
	}
	return true;
}

void FrameSnedeWindow::applyInfo(const QJsonObject &info)
{
	const bool hadOutline = haveOffsets;
	QRect keptHole;
	QString keptSide;
	QRect keptCrop;
	if(hadOutline)
	{
		const bool tied = anchorModeHole && (realPerf || haveManual);
		keptHole = realPerf ? perfRect : manualRect;
		keptSide = realPerf ? perfSide : manualSide;
		const int ax = tied ? anchorX : 0;
		const int ay = tied ? anchorY : 0;
		keptCrop = QRect(ax + offLeft, ay + offTop, offRight - offLeft, offBottom - offTop);
	}
	const QString frameName = info.value("name").toString();
	const bool sameFrame = !shownFrame.isEmpty() && shownFrame == frameName;
	const bool hadHole = (realPerf && !rawPerf.isNull())
			|| (haveManual && !rawManual.isNull() && haveOffsets);
	if(!info.value("perforation").isObject() && sameFrame && hadHole)
	{
		fullW = info.value("width").toInt();
		fullH = info.value("height").toInt();
		rememberPartner(info.value("partner").toObject());
		if(pairPending)
		{
			pairPending = false;
			if(capturePair())
			{
				pairOn = true;
				if(pairBox)
				{
					QSignalBlocker block(pairBox);
					pairBox->setChecked(true);
				}
				setStatus(tr("De twee perforaties en de lijnen zitten aan elkaar vast. Lukt het ene gat niet, dan geldt het andere."), false);
			}
			else if(lockFormatPair())
			{
				pairOn = true;
				if(pairBox)
				{
					QSignalBlocker block(pairBox);
					pairBox->setChecked(true);
				}
				setStatus(tr("De tweede referentie volgt de standaardafstand van het filmformaat."), false);
			}
			else
				beginPairPlacement();
			if(!pendingSelectionReference.isEmpty())
				applySelectionReference();
			refreshPairVector();
			keepOutlinesInside();
			syncView();
			paintButtons();
			return;
		}
		if(!pendingSelectionReference.isEmpty())
			applySelectionReference();
		refreshPairVector();
		keepOutlinesInside();
		setStatus(tr("De perforatie van dit frame is niet opnieuw gemeten. De lijnen en het perforatievlak blijven staan."), true);
		syncView();
		paintButtons();
		return;
	}
	fullW = info.value("width").toInt();
	fullH = info.value("height").toInt();
	const QString message = info.value("message").toString();
	const QString anchorText = info.value("anchor_text").toString();
	perfLabel->setText(anchorText.isEmpty() ? message : message + "\n" + anchorText);
	if(autoCropBox && autoCropBox->isChecked() && info.value("perforation").isObject() && !message.isEmpty())
		setStatus(message, false);

	realPerf = info.value("perforation").isObject();
	haveManual = info.value("manual_perforation").isObject();
	rawOpposite = QRect();
	if(info.value("opposite").isObject())
	{
		const QJsonObject other = info.value("opposite").toObject();
		rawOpposite = QRect(other.value("x").toInt(), other.value("y").toInt(),
				other.value("width").toInt(), other.value("height").toInt());
	}
	rawSecond = QRect();
	secondFoundSide.clear();
	if(secondOn && info.value("second").isObject())
	{
		const QJsonObject other = info.value("second").toObject();
		rawSecond = QRect(other.value("x").toInt(), other.value("y").toInt(),
				other.value("width").toInt(), other.value("height").toInt());
		secondFoundSide = other.value("side").toString();
	}
	fillExtraHoles = info.value("perforations").toArray();
	const QJsonArray opposites = info.value("opposites").toArray();
	for(int i = 0; i < opposites.size(); ++i)
		fillExtraHoles.append(opposites.at(i));
	manualRect = QRect();
	rawManual = QRect();
	if(realPerf)
	{
		const QJsonObject perf = info.value("perforation").toObject();
		perfSide = perf.value("side").toString();
		rawPerf = QRect(perf.value("x").toInt(), perf.value("y").toInt(),
				perf.value("width").toInt(), perf.value("height").toInt());
		lastSuggestion = info.value("suggestion").toObject();
	}
	else
	{
		perfSide.clear();
		rawPerf = QRect();
		lastSuggestion = QJsonObject();
		manualSide.clear();
		if(haveManual)
		{
			const QJsonObject perf = info.value("manual_perforation").toObject();
			rawManual = QRect(perf.value("x").toInt(), perf.value("y").toInt(),
					perf.value("width").toInt(), perf.value("height").toInt());
			manualSide = perf.value("side").toString();
			if(manualSide.isEmpty())
				manualSide = QString("left");
		}
	}
	if(info.value("pair_role").toString() != QLatin1String("second"))
	{
		haveDetect = false;
		havePartner = false;
		partnerHole = QRect();
		if(realPerf)
		{
			const QJsonObject perf = info.value("perforation").toObject();
			detectAx = perf.value("anchor_x").toInt();
			detectAy = perf.value("anchor_y").toInt();
			detectW = perf.value("width").toInt();
			detectH = perf.value("height").toInt();
			detectSide = perf.value("side").toString();
			haveDetect = detectW >= 4 && detectH >= 4 && !detectSide.isEmpty();
		}
		rememberPartner(info.value("partner").toObject());
	}
	applyHolePad();
	recoverLostHole();
	if(!pendingManual.isNull() && !realPerf && haveManual)
	{
		const QRect want = pendingManual;
		pendingManual = QRect();
		placeHole(want.x(), want.y(), want.width(), want.height());
	}
	if(pairPending)
	{
		pairPending = false;
		if(capturePair())
		{
			pairOn = true;
			if(pairBox)
			{
				QSignalBlocker block(pairBox);
				pairBox->setChecked(true);
			}
			setStatus(tr("De twee perforaties en de lijnen zitten aan elkaar vast. Lukt het ene gat niet, dan geldt het andere."), false);
		}
		else if(lockFormatPair())
		{
			pairOn = true;
			if(pairBox)
			{
				QSignalBlocker block(pairBox);
				pairBox->setChecked(true);
			}
			setStatus(tr("De tweede referentie volgt de standaardafstand van het filmformaat."), false);
		}
		else
			beginPairPlacement();
	}
	if(secondOn && rawSecond.isNull())
		setStatus(tr("Geen tweede perforatie op de gekozen kant."), true);

	const QJsonObject suggestion = info.value("suggestion").toObject();
	const bool autoCrop = autoCropBox && autoCropBox->isChecked();
	if(realPerf && boxOk(suggestion) && (fallback || !haveOffsets || autoCrop))
	{
		const bool prevHole = anchorModeHole;
		const bool prevFallback = fallback;
		anchorModeHole = true;
		fallback = false;
		if(!applyOffsets(
				suggestion.value("left").toInt() - anchorX,
				suggestion.value("right").toInt() - anchorX,
				suggestion.value("top").toInt() - anchorY,
				suggestion.value("bottom").toInt() - anchorY,
				false))
		{
			anchorModeHole = prevHole;
			fallback = prevFallback;
			syncView();
		}
		else if(refW == 0)
		{
			refW = fullW;
			refH = fullH;
		}
	}
	else if(realPerf && !anchorModeHole && haveOffsets && !fallback)
	{
		const bool prevHole = anchorModeHole;
		anchorModeHole = true;
		if(!applyOffsets(offLeft - anchorX, offRight - anchorX, offTop - anchorY, offBottom - anchorY, false))
		{
			anchorModeHole = prevHole;
			syncView();
		}
		else if(refW == 0)
		{
			refW = fullW;
			refH = fullH;
		}
	}
	else if(!realPerf && !haveOffsets && fullW > 0 && fullH > 0)
	{
		const int marginX = qMax(8, qRound(fullW * 0.12));
		const int marginY = qMax(8, qRound(fullH * 0.12));
		anchorModeHole = false;
		fallback = true;
		applyOffsets(marginX, qMax(marginX + 8, fullW - marginX),
				marginY, qMax(marginY + 8, fullH - marginY), false);
	}
	else
		syncView();
	const bool applyingFix = !pendingSelectionReference.isEmpty();
	if(applyingFix)
		applySelectionReference();
	if(!realPerf)
	{
		if(!applyingFix && hadOutline && keptCrop.width() >= 8 && keptCrop.height() >= 8)
			restoreHeldOutline(keptHole, keptSide, keptCrop);
		keepOutlinesInside();
		if(!applyingFix)
			setStatus(tr("Geen perforatie gevonden. Het kader en het groene vlak blijven binnen het beeld."), true);
	}
	refreshPairVector();
	if(pairOn)
		syncView();
	if(pairPlacing)
		beginPairPlacement();
	if(!frameName.isEmpty())
		shownFrame = frameName;
	if(!heldActionStatus.isEmpty())
	{
		setStatus(heldActionStatus, false);
		heldActionStatus.clear();
	}
	paintButtons();
}

void FrameSnedeWindow::loadFrame(int nextIndex)
{
	if(frames.isEmpty() || baseUrl.isEmpty())
		return;
	if(nextIndex < 0)
		nextIndex = 0;
	if(nextIndex >= frames.size())
		nextIndex = frames.size() - 1;
	if(faultEditDirty && faults.contains(shownFrame))
		saveFaultFix(true);
	holdingFix = false;
	heldActionStatus.clear();
	index = nextIndex;
	if(skippedOnly && faultCropHeld)
		putSharedCrop();
	if(cloneTarget != frames.value(index))
	{
		clonePatches = QJsonArray();
		cloneTarget.clear();
		cloneFrom.clear();
	}
	const int token = ++loadGeneration;
	updateTransport();
	selectFaultRow();
	view->clearImage();
	const QString path = QString("/api/frame?index=%1&side=%2&band=%3&sensitivity=%4&edge=%5")
			.arg(index)
			.arg(sideBox->currentData().toString())
			.arg(QString::number(band, 'f', 3))
			.arg(sensitivity)
			.arg(edgeName())
			+ QString("&format=") + (filmFormat.isEmpty() ? QString("16mm") : filmFormat)
			+ (autoCropBox && autoCropBox->isChecked() ? QString("&auto=1") : QString())
			+ pairQuery() + secondQuery() + holeQuery();
	send("GET", path, QByteArray(),
			[this, token](const QJsonObject &info) {
		if(token != loadGeneration)
			return;
		if(faultFixes.contains(info.value("name").toString()))
			pendingSelectionReference = faultFixes.value(info.value("name").toString());
		applyInfo(info);
		faultEditDirty = false;
		loadPreview(info.value("preview_url").toString(), token);
	},
			[this, token](const QString &message) {
		if(token != loadGeneration)
			return;
		pendingSelectionReference = QJsonObject();
		setStatus(message, true);
	});
}

void FrameSnedeWindow::loadPreview(const QString &path, int token)
{
	if(path.isEmpty() || baseUrl.isEmpty())
		return;
	QNetworkRequest request(QUrl(baseUrl + path));
	QNetworkReply *reply = net->get(request);
	connect(reply, &QNetworkReply::finished, this, [this, reply, token]() {
		reply->deleteLater();
		if(token != loadGeneration)
			return;
		const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
		QImage image;
		if(status != 200 || !image.loadFromData(reply->readAll(), "JPEG"))
		{
			setStatus(tr("Het voorbeeldbeeld kon niet geladen worden."), true);
			return;
		}
		view->setImage(image, fullW, fullH);
	});
}

void FrameSnedeWindow::updateTransport()
{
	const QString name = holdingFix && !cloneTarget.isEmpty() ? cloneTarget : frames.value(index);
	if(skippedOnly)
	{
		const QList<int> ids = faultIndexes();
		const int pos = ids.indexOf(index);
		frameLabel->setText(tr("Fout frame %1 van %2 - %3")
				.arg(pos < 0 ? 0 : pos + 1)
				.arg(ids.size())
				.arg(name));
		prevButton->setEnabled(pos > 0);
		nextButton->setEnabled(pos >= 0 && pos < ids.size() - 1);
	}
	else
	{
		frameLabel->setText(tr("Frame %1 van %2 - %3")
				.arg(frames.isEmpty() ? 0 : index + 1)
				.arg(frames.size())
				.arg(name));
		prevButton->setEnabled(index > 0);
		nextButton->setEnabled(!frames.isEmpty() && index < frames.size() - 1);
	}
	if(holdingFix && !cloneTarget.isEmpty())
	{
		prevButton->setEnabled(remainingIndex(cloneTarget, -1) >= 0);
		nextButton->setEnabled(remainingIndex(cloneTarget, 1) >= 0);
	}
	if(frameSlider)
	{
		QSignalBlocker block(frameSlider);
		if(skippedOnly)
		{
			const QList<int> ids = faultIndexes();
			const int pos = ids.indexOf(index);
			frameSlider->setRange(1, qMax(1, ids.size()));
			frameSlider->setValue(pos < 0 ? 1 : pos + 1);
			frameSlider->setEnabled(!ids.isEmpty());
		}
		else
		{
			frameSlider->setRange(1, qMax(1, frames.size()));
			frameSlider->setValue(frames.isEmpty() ? 1 : index + 1);
			frameSlider->setEnabled(!frames.isEmpty());
		}
	}
	if(!gotoSpin->hasFocus())
	{
		QSignalBlocker block(gotoSpin);
		gotoSpin->setRange(1, qMax(1, frames.size()));
		gotoSpin->setValue(frames.isEmpty() ? 1 : index + 1);
	}
	syncRenumberRange();
	const int last = qMax(1, frames.size());
	for(QSpinBox *spin : {rangeFromSpin, rangeToSpin, sourceRangeFrom, sourceRangeTo, referenceFrom, referenceTo, selectionFrom, selectionTo, spotFromSpin, spotToSpin})
	{
		if(!spin)
			continue;
		QSignalBlocker block(spin);
		spin->setRange(1, last);
		if(spin->value() > last)
			spin->setValue(last);
	}
	if(spotToSpin && spotToSpin->value() <= 1 && last > 1 && spotPatches.isEmpty())
	{
		QSignalBlocker block(spotToSpin);
		spotToSpin->setValue(last);
	}
	if(imprintStartSlider && imprintStart)
	{
		QSignalBlocker block(imprintStartSlider);
		imprintStartSlider->setRange(1, last);
		imprintStartSlider->setValue(qBound(1, imprintStart->value(), last));
	}
	if(imprintEndSlider && imprintEnd)
	{
		QSignalBlocker block(imprintEndSlider);
		imprintEndSlider->setRange(1, last);
		imprintEndSlider->setValue(qBound(1, imprintEnd->value(), last));
	}
	pushStamps();
}

void FrameSnedeWindow::setBrowseChecked(bool on)
{
	QSignalBlocker blockSkipped(skippedBox);
	QSignalBlocker blockFaults(faultBrowseBox);
	skippedBox->setChecked(on);
	faultBrowseBox->setChecked(on);
}

void FrameSnedeWindow::applyBrowse(bool checked)
{
	if(applying)
		return;
	if(checked && faults.isEmpty())
	{
		setBrowseChecked(false);
		setStatus(tr("Er zijn geen foute frames."), true);
		return;
	}
	if(checked)
		holdSharedCrop();
	else
	{
		if(faultEditDirty && faults.contains(shownFrame))
			saveFaultFix(true);
		releaseSharedCrop();
	}
	skippedOnly = checked;
	setBrowseChecked(checked);
	if(!checked && !frames.isEmpty())
	{
		syncView();
		paintButtons();
		loadFrame(index);
		return;
	}
	if(skippedOnly && !faults.contains(frames.value(index)))
	{
		const int first = firstFaultIndex();
		if(first >= 0)
		{
			syncView();
			paintButtons();
			loadFrame(first);
			return;
		}
	}
	syncView();
	paintButtons();
	updateTransport();
}

void FrameSnedeWindow::stepFrame(int direction)
{
	QList<int> ids;
	if(skippedOnly)
		ids = faultIndexes();
	else
	{
		for(int i = 0; i < frames.size(); ++i)
			ids.append(i);
	}
	if(holdingFix && !cloneTarget.isEmpty())
	{
		const int next = remainingIndex(cloneTarget, direction);
		if(next >= 0)
			loadFrame(next);
		return;
	}
	if(ids.isEmpty())
		return;
	int pos = ids.indexOf(index);
	if(pos < 0)
		pos = direction > 0 ? -1 : ids.size();
	const int next = pos + direction;
	if(next < 0 || next >= ids.size())
		return;
	loadFrame(ids.at(next));
}

QList<int> FrameSnedeWindow::faultIndexes() const
{
	QList<int> ids;
	for(int i = 0; i < frames.size(); ++i)
	{
		if(faults.contains(frames.at(i)))
			ids.append(i);
	}
	return ids;
}

int FrameSnedeWindow::firstFaultIndex() const
{
	const QList<int> ids = faultIndexes();
	return ids.isEmpty() ? -1 : ids.first();
}

void FrameSnedeWindow::selectFaultRow()
{
	for(int i = 0; i < faultList->count(); ++i)
	{
		QListWidgetItem *item = faultList->item(i);
		if(item->data(Qt::UserRole).toInt() == index)
		{
			QSignalBlocker block(faultList);
			faultList->setCurrentItem(item);
			return;
		}
	}
}

void FrameSnedeWindow::rebuildFaults()
{
	faultList->clear();
	for(int i = 0; i < frames.size(); ++i)
	{
		const QString name = frames.at(i);
		if(!faults.contains(name))
			continue;
		QString label = name + " - " + faults.value(name);
		if(faultFixes.contains(name))
			label += tr(" - Gecorrigeerd");
		QListWidgetItem *item = new QListWidgetItem(label, faultList);
		item->setData(Qt::UserRole, i);
	}
	selectFaultRow();
	paintCounts();
}

void FrameSnedeWindow::rememberFaults()
{
	if(faults.isEmpty())
		return;
	kept.clear();
	for(int i = 0; i < frames.size(); ++i)
	{
		const QString name = frames.at(i);
		if(faults.contains(name))
			kept.insert(name, faults.value(name));
	}
}

bool FrameSnedeWindow::readyForJob() const
{
	return engineReady && !jobActive && !inputDir.isEmpty() && haveOffsets
			&& (anchorModeHole || realPerf || haveManual);
}

void FrameSnedeWindow::ensureCropReady()
{
	if(anchorModeHole || !(realPerf || haveManual) || !haveOffsets)
		return;
	tieCropToHole();
}

QString FrameSnedeWindow::edgeName() const
{
	const QString value = edgeBox ? edgeBox->currentData().toString() : QString("dark");
	if(value == QLatin1String("clear"))
		return QString("clear");
	if(value == QLatin1String("auto"))
		return QString("auto");
	return QString("dark");
}

QString FrameSnedeWindow::jobSide() const
{
	const QString chosen = sideBox->currentData().toString();
	if(chosen != "auto")
		return chosen;
	if(realPerf && !perfSide.isEmpty())
		return perfSide;
	if(!manualSide.isEmpty())
		return manualSide;
	if(haveOffsets)
		return QString("left");
	return QString();
}

QJsonObject FrameSnedeWindow::jobBody(bool subset) const
{
	QJsonObject offsets;
	offsets.insert("left", offLeft);
	offsets.insert("right", offRight);
	offsets.insert("top", offTop);
	offsets.insert("bottom", offBottom);
	QJsonObject body;
	body.insert("side", jobSide());
	body.insert("band", band);
	body.insert("sensitivity", sensitivity);
	body.insert("edge", edgeName());
	body.insert("film_format", filmFormat.isEmpty() ? QString("16mm") : filmFormat);
	QJsonObject pad;
	pad.insert("left", padLeft);
	pad.insert("top", padTop);
	pad.insert("right", padRight);
	pad.insert("bottom", padBottom);
	body.insert("perf_pad", pad);
	if(secondOn && secondSideBox)
	{
		body.insert("second_side", secondSideBox->currentData().toString());
		QJsonObject secondPad;
		secondPad.insert("left", secondPadLeft);
		secondPad.insert("top", secondPadTop);
		secondPad.insert("right", secondPadRight);
		secondPad.insert("bottom", secondPadBottom);
		body.insert("second_pad", secondPad);
	}
	else
		body.insert("second_side", QString());
	body.insert("manual_window", manualWindow || haveOffsets);
	body.insert("auto_crop", autoCropBox && autoCropBox->isChecked());
	if(autoCropBox && autoCropBox->isChecked())
		body.insert("side", sideBox->currentData().toString());
	body.insert("offsets", offsets);
	if(refW > 0 && refH > 0)
	{
		QJsonObject size;
		size.insert("width", refW);
		size.insert("height", refH);
		body.insert("reference_size", size);
	}
	if(subset)
	{
		QJsonArray only;
		for(int i = 0; i < frames.size(); ++i)
		{
			if(faults.contains(frames.at(i)))
				only.append(frames.at(i));
		}
		body.insert("only", only);
	}
	QJsonArray texts;
	for(int i = 0; i < imprints.size(); ++i)
	{
		QJsonObject item = imprints.at(i).toObject();
		if(item.value("text").toString().trimmed().isEmpty())
			continue;
		texts.append(item);
	}
	body.insert("imprints", texts);
	body.insert("repair", repairObject());
	body.insert("filters", frameFilters);
	body.insert("watermark", watermarkObject());
	body.insert("crop_selections", selectionPayload());
	if(pairOn && cropLocked)
		body.insert("pair", pairObject());
	else
		body.insert("pair", QJsonValue());
	return body;
}

void FrameSnedeWindow::arm(ConfirmKind kind)
{
	if(kind == ConfirmWipe || kind == ConfirmMove)
	{
		armMove(kind);
		return;
	}
	if(!readyForJob() || jobSide().isEmpty())
	{
		setStatus(tr("Er is nog geen perforatie gevonden om de lijnen aan vast te zetten."), true);
		return;
	}
	if(kind == ConfirmRescan && faults.isEmpty())
	{
		setStatus(tr("Er zijn geen foute frames om opnieuw te scannen."), true);
		return;
	}
	if(confirmKind != kind)
	{
		confirmKind = kind;
		armTimer->start(5000);
		paintButtons();
		if(kind == ConfirmScan)
			setStatus(tr("De scan kan even duren. Klik nogmaals om de foute frames te zoeken."), false);
		else if(kind == ConfirmRescan)
			setStatus(tr("Alleen de foute frames worden opnieuw gemeten. De lijst van voor de scan blijft bewaard. Klik nogmaals om te starten."), false);
		else if(kind == ConfirmRange)
			setStatus(tr("Frames %1 tot %2 worden opnieuw gemeten. Foute frames buiten dit bereik blijven staan. Klik nogmaals om te starten.")
					.arg(pendingRangeFrom).arg(pendingRangeTo), false);
		else
			setStatus(tr("De hele map wordt opnieuw gemeten. De foute frames van voor de scan blijven bewaard. Klik nogmaals om te starten."), false);
		return;
	}
	confirmKind = ConfirmNone;
	armTimer->stop();
	paintButtons();
	if(kind == ConfirmScan)
		startScanJob(false, false);
	else if(kind == ConfirmRescan)
		startScanJob(true, false);
	else if(kind == ConfirmRange)
	{
		QStringList names;
		const int first = qBound(1, qMin(pendingRangeFrom, pendingRangeTo), frames.size());
		const int last = qBound(1, qMax(pendingRangeFrom, pendingRangeTo), frames.size());
		for(int i = first - 1; i < last && i < frames.size(); ++i)
			names << frames.at(i);
		startScanJob(false, false, names);
	}
	else
		startScanJob(false, true);
}

void FrameSnedeWindow::armRange(int from, int to)
{
	if(!readyForJob() || jobSide().isEmpty())
	{
		setStatus(tr("Er is nog geen perforatie gevonden om de lijnen aan vast te zetten."), true);
		return;
	}
	if(frames.isEmpty())
	{
		setStatus(tr("Open eerst een bronmap."), true);
		return;
	}
	pendingRangeFrom = qBound(1, qMin(from, to), frames.size());
	pendingRangeTo = qBound(1, qMax(from, to), frames.size());
	arm(ConfirmRange);
}

void FrameSnedeWindow::startScanJob(bool subset, bool fullFolder, const QStringList &onlyNames)
{
	if(faultEditDirty && faults.contains(shownFrame))
		saveFaultFix(true);
	if(faultCropHeld)
		putSharedCrop();
	ensureCropReady();
	const QString side = jobSide();
	if(!readyForJob() || side.isEmpty())
	{
		setStatus(tr("Er is nog geen perforatie gevonden om de lijnen aan vast te zetten."), true);
		return;
	}
	if(subset && faults.isEmpty())
	{
		setStatus(tr("Er zijn geen foute frames om opnieuw te scannen."), true);
		return;
	}
	if(!onlyNames.isEmpty() && frames.isEmpty())
	{
		setStatus(tr("Open eerst een bronmap."), true);
		return;
	}
	rememberFaults();
	const bool ranged = !onlyNames.isEmpty();
	partialRange = ranged;
	fullRescan = fullFolder && !ranged;
	scanMerge = false;
	if(ranged)
		activeTask = QString("scan-range");
	else if(subset)
		activeTask = QString("scan-faults");
	else if(fullFolder)
		activeTask = QString("scan-full");
	else
		activeTask = QString("scan-first");
	jobKind = QString("scan");
	scanEta->setText(tr("Resterende tijd: berekenen..."));
	showTopEta(scanEta->text());
	if(ranged)
		scanSummary->setText(tr("Deel van de map opnieuw meten, frames %1 tot %2...")
				.arg(pendingRangeFrom).arg(pendingRangeTo));
	else if(subset)
		scanSummary->setText(tr("Foute frames opnieuw meten..."));
	else if(fullFolder)
		scanSummary->setText(tr("Hele map opnieuw meten..."));
	else
		scanSummary->setText(tr("Map scannen..."));
	setStatus(scanSummary->text(), false);
	QJsonObject body = jobBody(subset && !ranged);
	if(ranged)
	{
		QJsonArray only;
		for(int i = 0; i < onlyNames.size(); ++i)
			only.append(onlyNames.at(i));
		body.insert("only", only);
	}
	if(!applyVisibleReference(body, false))
	{
		partialRange = false;
		fullRescan = false;
		activeTask.clear();
		jobKind.clear();
		return;
	}
	if(partialRange && referenceBox && referenceBox->isChecked()
			&& referenceScope->currentData().toString() == QLatin1String("range"))
	{
		scanSummary->setText(tr("Deel van de map opnieuw meten, frames %1 tot %2...")
				.arg(pendingRangeFrom).arg(pendingRangeTo));
		setStatus(scanSummary->text(), false);
	}
	send("POST", "/api/scan", QJsonDocument(body).toJson(QJsonDocument::Compact),
			[this](const QJsonObject &) {
		haveScanned = true;
		pausedTask.clear();
		resuming = false;
		beginJob();
	},
			[this](const QString &message) {
		fullRescan = false;
		partialRange = false;
		scanSummary->setText(message);
		setStatus(message, true);
	});
}

void FrameSnedeWindow::startProcess()
{
	if(faultEditDirty && faults.contains(shownFrame))
		saveFaultFix(true);
	if(faultCropHeld)
		putSharedCrop();
	ensureCropReady();
	if(!readyForJob() || jobSide().isEmpty())
	{
		setStatus(tr("Er is nog geen perforatie gevonden om de lijnen aan vast te zetten."), true);
		return;
	}
	if(outputDir.trimmed().isEmpty())
	{
		setStatus(tr("Kies een doelmap."), true);
		return;
	}
	if(QDir(outputDir).absolutePath() == QDir(inputDir).absolutePath())
	{
		setStatus(tr("De doelmap moet een andere map zijn dan de bronmap."), true);
		return;
	}
	QJsonObject body = jobBody(false);
	body.insert("output_dir", outputDir);
	body.insert("input_dir", inputDir);
	const QString project = projectNameEdit->text().trimmed();
	body.insert("name", project.isEmpty() ? QDir(inputDir).dirName() : project);
	if(!applyVisibleReference(body, true))
		return;
	if(!faultFixes.isEmpty())
		body.insert("frame_fixes", faultFixPayload());
	selectionRun = false;
	if(selectionBox && selectionBox->isChecked())
	{
		if(!applySelectionBatch(body))
			return;
		selectionRun = true;
	}
	outputBase = qMax(0, outputImages);
	activeTask = QString("process");
	scanMerge = false;
	jobKind = QString("process");
	if(referenceBox && referenceBox->isChecked()
			&& referenceScope->currentData().toString() == QLatin1String("range"))
		processSummary->setText(tr("Bezig met uitsnijden met het zichtbare beeld, frames %1 tot %2...")
				.arg(qMin(referenceFrom->value(), referenceTo->value()))
				.arg(qMax(referenceFrom->value(), referenceTo->value())));
	else if(referenceBox && referenceBox->isChecked())
		processSummary->setText(tr("Bezig met uitsnijden met het zichtbare beeld..."));
	else if(selectionRun)
		processSummary->setText(tr("Bezig met uitsnijden van de selecties..."));
	else
		processSummary->setText(tr("Bezig met uitsnijden..."));
	processEta->setText(tr("Resterende tijd: berekenen..."));
	if(selectionRun)
		refreshSelectionList();
	showTopEta(processEta->text());
	setStatus(processSummary->text(), false);
	send("POST", "/api/process", QJsonDocument(body).toJson(QJsonDocument::Compact),
			[this](const QJsonObject &) {
		pausedTask.clear();
		resuming = false;
		beginJob();
	},
			[this](const QString &message) {
		processSummary->setText(message);
		setStatus(message, true);
	});
}

void FrameSnedeWindow::pauseRunningJob()
{
	if(!jobActive || pausing)
		return;
	pausing = true;
	paintButtons();
	QJsonObject body = jobBody(false);
	body.insert("input_dir", inputDir);
	body.insert("output_dir", outputDir);
	body.insert("crop_locked", cropLocked);
	body.insert("aeo_project", linkedAeoProject);
	const QString project = projectNameEdit->text().trimmed();
	body.insert("name", project.isEmpty() ? QDir(inputDir).dirName() : project);
	if(shiftSpin->value() > 0)
		body.insert("shift_pixels", shiftSpin->value());
	setStatus(tr("Pauzeren..."), false);
	send("POST", "/api/pause", QJsonDocument(body).toJson(QJsonDocument::Compact),
			[this](const QJsonObject &) {},
			[this](const QString &message) {
		pausing = false;
		setStatus(message, true);
		paintButtons();
	});
}

void FrameSnedeWindow::continuePaused(const QString &task)
{
	if(jobActive || task.isEmpty() || pausedTask != task)
		return;
	activeTask = task;
	scanMerge = task.startsWith(QLatin1String("scan"));
	partialRange = task == QLatin1String("scan-range");
	fullRescan = task == QLatin1String("scan-full");
	if(task == QLatin1String("process"))
	{
		jobKind = QString("process");
		outputBase = qMax(0, outputImages);
		processSummary->setText(tr("Bezig met uitsnijden..."));
		processEta->setText(tr("Resterende tijd: berekenen..."));
		showTopEta(processEta->text());
		setStatus(processSummary->text(), false);
	}
	else if(task == QLatin1String("duplicates"))
	{
		jobKind = QString("duplicates");
		dupSummary->setText(tr("Identieke frames zoeken..."));
		dupEta->setText(tr("Resterende tijd: berekenen..."));
		showTopEta(dupEta->text());
		setStatus(dupSummary->text(), false);
	}
	else
	{
		jobKind = QString("scan");
		scanEta->setText(tr("Resterende tijd: berekenen..."));
		showTopEta(scanEta->text());
		if(task == QLatin1String("scan-range"))
			scanSummary->setText(tr("Deel van de map opnieuw meten, frames %1 tot %2...")
					.arg(pendingRangeFrom).arg(pendingRangeTo));
		else if(task == QLatin1String("scan-full"))
			scanSummary->setText(tr("Hele map opnieuw meten..."));
		else
			scanSummary->setText(tr("Map scannen..."));
		setStatus(scanSummary->text(), false);
	}
	send("POST", "/api/resume", QByteArray("{}"),
			[this](const QJsonObject &) {
		resuming = true;
		pausedTask.clear();
		beginJob();
	},
			[this](const QString &message) {
		scanMerge = false;
		partialRange = false;
		fullRescan = false;
		resuming = false;
		setStatus(message, true);
		paintButtons();
	});
}

void FrameSnedeWindow::exportMp4()
{
	if(mp4Process || jobActive)
		return;
	if(outputDir.trimmed().isEmpty() || !QDir(outputDir).exists())
	{
		setStatus(tr("Kies een doelmap."), true);
		return;
	}
	QDir folder(outputDir);
	QStringList names = folder.entryList(
			QStringList() << "*.jpg" << "*.jpeg" << "*.png" << "*.tif" << "*.tiff" << "*.bmp" << "*.webp"
			<< "*.JPG" << "*.JPEG" << "*.PNG" << "*.TIF" << "*.TIFF" << "*.BMP" << "*.WEBP",
			QDir::Files, QDir::Name);
	if(names.isEmpty())
	{
		setStatus(tr("Er staan geen uitgesneden frames in de doelmap."), true);
		return;
	}
	std::sort(names.begin(), names.end(), [](const QString &left, const QString &right) {
		int i = 0;
		int j = 0;
		while(i < left.size() && j < right.size())
		{
			if(left.at(i).isDigit() && right.at(j).isDigit())
			{
				int a = i;
				int b = j;
				while(a < left.size() && left.at(a).isDigit())
					++a;
				while(b < right.size() && right.at(b).isDigit())
					++b;
				const qulonglong leftNumber = left.mid(i, a - i).toULongLong();
				const qulonglong rightNumber = right.mid(j, b - j).toULongLong();
				if(leftNumber != rightNumber)
					return leftNumber < rightNumber;
				i = a;
				j = b;
				continue;
			}
			const QChar leftChar = left.at(i).toLower();
			const QChar rightChar = right.at(j).toLower();
			if(leftChar != rightChar)
				return leftChar < rightChar;
			++i;
			++j;
		}
		return left.size() < right.size();
	});
	const QImage first(folder.filePath(names.first()));
	if(first.isNull())
	{
		setStatus(tr("Er staan geen uitgesneden frames in de doelmap."), true);
		return;
	}
	const int width = qMax(2, first.width() & ~1);
	const int height = qMax(2, first.height() & ~1);
	QString ffmpeg = QDir(QCoreApplication::applicationDirPath()).filePath(QString("ffmpeg.exe"));
	if(!QFileInfo(ffmpeg).isFile())
		ffmpeg = QDir(QCoreApplication::applicationDirPath()).filePath(QString("ffmpeg"));
	if(!QFileInfo(ffmpeg).isFile())
		ffmpeg = QStandardPaths::findExecutable(QString("ffmpeg"));
	if(ffmpeg.isEmpty())
	{
		setStatus(tr("FFmpeg is niet gevonden."), true);
		return;
	}
	const QString suggested = QDir(outputDir).filePath(QDir(outputDir).dirName() + QString(".mp4"));
	const QString chosen = QFileDialog::getSaveFileName(this, tr("Kies waar het MP4-bestand komt"),
			suggested, tr("MP4-bestand (*.mp4)"));
	if(chosen.isEmpty())
		return;
	mp4OutputPath = chosen;
	if(!mp4OutputPath.endsWith(QLatin1String(".mp4"), Qt::CaseInsensitive))
		mp4OutputPath += QString(".mp4");
	mp4ListPath = QDir(QDir::tempPath()).filePath(QString("frame-crop-mp4-%1.txt").arg(QCoreApplication::applicationPid()));
	QFile list(mp4ListPath);
	if(!list.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text))
	{
		setStatus(tr("MP4 maken is mislukt."), true);
		return;
	}
	QTextStream out(&list);
	out.setCodec("UTF-8");
	for(int i = 0; i < names.size(); ++i)
	{
		QString path = QDir::fromNativeSeparators(folder.filePath(names.at(i)));
		path.replace(QLatin1Char('\''), QLatin1String("'\\''"));
		out << "file '" << path << "'\n";
	}
	list.close();
	mp4Process = new QProcess(this);
	hideConsole(mp4Process);
	mp4Total = names.size();
	mp4Done = 0;
	mp4StartedMs = QDateTime::currentMSecsSinceEpoch();
	mp4Progress.clear();
	if(mp4Eta)
		mp4Eta->setText(tr("Resterende tijd: berekenen..."));
	connect(mp4Process, &QProcess::readyReadStandardOutput, this, [this]() { readMp4Progress(); });
	connect(mp4Process, static_cast<void (QProcess::*)(int, QProcess::ExitStatus)>(&QProcess::finished),
			this, [this](int code, QProcess::ExitStatus) {
		readMp4Progress();
		const QString detail = lastLine(mp4Process->readAllStandardError());
		mp4Process->deleteLater();
		mp4Process = 0;
		QFile::remove(mp4ListPath);
		paintButtons();
		if(mp4Eta)
			mp4Eta->setText(tr("Resterende tijd: -"));
		if(mp4Canceled)
		{
			mp4Canceled = false;
			setStatus(tr("MP4 maken is gestopt."), false);
		}
		else if(code == 0 && QFileInfo(mp4OutputPath).isFile())
			setStatus(tr("MP4 is klaar: %1").arg(QDir::toNativeSeparators(mp4OutputPath)), false);
		else
			setStatus(detail.isEmpty() ? tr("MP4 maken is mislukt.") : detail, true);
	});
	connect(mp4Process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
		if(error != QProcess::FailedToStart || !mp4Process)
			return;
		mp4Process->deleteLater();
		mp4Process = 0;
		if(mp4Eta)
			mp4Eta->setText(tr("Resterende tijd: -"));
		QFile::remove(mp4ListPath);
		paintButtons();
		setStatus(tr("FFmpeg is niet gevonden."), true);
	});
	const int fps = mp4FpsSpin ? mp4FpsSpin->value() : 24;
	QStringList args;
	args << "-y" << "-progress" << "pipe:1" << "-nostats" << "-r" << QString::number(fps)
			<< "-f" << "concat" << "-safe" << "0" << "-i" << mp4ListPath
			<< "-vf" << QString("scale=%1:%2").arg(width).arg(height)
			<< "-c:v" << "libx264" << "-pix_fmt" << "yuv420p" << "-movflags" << "+faststart"
			<< mp4OutputPath;
	setStatus(tr("MP4 maken..."), false);
	paintButtons();
	mp4Process->start(ffmpeg, args);
}

void FrameSnedeWindow::cancelJob()
{
	if(mp4Process)
	{
		mp4Canceled = true;
		mp4Process->kill();
		setStatus(tr("MP4 maken is gestopt."), false);
		return;
	}
	if(!jobActive)
		return;
	setStatus(tr("Stoppen..."), false);
	send("POST", "/api/cancel", QByteArray("{}"),
			[this](const QJsonObject &) {},
			[this](const QString &message) { setStatus(message, true); });
}

void FrameSnedeWindow::resetInputs()
{
	if(jobActive)
		return;
	rememberEdit();
	applying = true;
	if(edgeBox)
		edgeBox->setCurrentIndex(0);
	if(sideBox)
		sideBox->setCurrentIndex(0);
	sensitivity = 50;
	if(sensitivitySlider)
		sensitivitySlider->setValue(50);
	if(sensitivityLabel)
		sensitivityLabel->setText(QString::number(50));
	pairSens = 40;
	if(pairSlider)
		pairSlider->setValue(40);
	if(pairLabel)
		pairLabel->setText(QString::number(40));
	band = 0.36;
	if(bandSlider)
		bandSlider->setValue(36);
	if(bandLabel)
		bandLabel->setText(QLatin1String("36%"));
	padLeft = padTop = padRight = padBottom = 0;
	secondOn = false;
	secondPadLeft = secondPadTop = secondPadRight = secondPadBottom = 0;
	rawSecond = QRect();
	secondRect = QRect();
	secondFoundSide.clear();
	if(secondBox)
	{
		QSignalBlocker block(secondBox);
		secondBox->setChecked(false);
	}
	if(secondSideBox)
	{
		QSignalBlocker block(secondSideBox);
		secondSideBox->setCurrentIndex(1);
	}
	for(QSpinBox *spin : {padLeftSpin, padRightSpin, padTopSpin, padBottomSpin})
	{
		if(spin)
			spin->setValue(0);
	}
	if(lockBox)
		lockBox->setChecked(false);
	cropLocked = false;
	if(shiftSpin)
		shiftSpin->setValue(0);
	heldShift = 0;
	if(repairFeatherSpin)
		repairFeatherSpin->setValue(20);
	repairFeather = 20;
	haveRepair = false;
	repairMode = false;
	repairStep = 0;
	repairPatches = QJsonArray();
	fillOn = true;
	fillDrawMode = false;
	fillLeftTopSet = false;
	fillLeftBottomSet = false;
	fillRightTopSet = false;
	fillRightBottomSet = false;
	if(fillBox)
	{
		QSignalBlocker block(fillBox);
		fillBox->setChecked(true);
	}
	spotMode = false;
	spotPatches = QJsonArray();
	spotFeather = 20;
	if(spotFeatherSpin)
		spotFeatherSpin->setValue(20);
	drawFrameMode = false;
	manualWindow = false;
	haveOffsets = false;
	fallback = true;
	imprints = QJsonArray();
	imprintRow = -1;
	if(imprintGuard == false)
		imprintGuard = true;
	if(imprintText)
		imprintText->clear();
	if(imprintPlace)
	{
		const int place = imprintPlace->findData(QString("bottom-center"));
		imprintPlace->setCurrentIndex(place >= 0 ? place : 0);
	}
	if(imprintColorButton)
	{
		imprintColorButton->setText(QString("#ffffff"));
		paintColorButton(imprintColorButton, QString("#ffffff"));
	}
	if(imprintTransparency)
		imprintTransparency->setValue(0);
	if(imprintSize)
		imprintSize->setValue(36);
	if(imprintShift)
		imprintShift->setValue(0);
	if(imprintStart)
		imprintStart->setValue(1);
	if(imprintEnd)
		imprintEnd->setValue(1000000);
	imprintGuard = false;
	refreshImprintList();
	loadWatermark(QJsonObject());
	if(tweenSpanSpin)
		tweenSpanSpin->setValue(1);
	if(tweenCountSpin)
		tweenCountSpin->setValue(1);
	if(formatNameEdit)
		formatNameEdit->clear();
	const int last = qMax(1, frames.size());
	for(QSpinBox *spin : {rangeFromSpin, sourceRangeFrom, referenceFrom})
	{
		if(spin)
			spin->setValue(1);
	}
	for(QSpinBox *spin : {rangeToSpin, sourceRangeTo, referenceTo})
	{
		if(spin)
			spin->setValue(last);
	}
	if(referenceBox)
		referenceBox->setChecked(false);
	if(referenceScope)
		referenceScope->setCurrentIndex(0);
	frameFilters = QJsonArray();
	refreshFilterLists();
	setBrowseChecked(false);
	skippedOnly = false;
	faultEditDirty = false;
	faultCropHeld = false;
	clearPair(false);
	applying = false;
	syncView();
	paintButtons();
	if(!frames.isEmpty())
		loadFrame(index);
	setStatus(tr("Invoer staat weer op de beginwaarden. Bronmap en doelmap blijven staan."), false);
}

QJsonObject FrameSnedeWindow::visibleReference() const
{
	const bool tied = anchorModeHole && (realPerf || haveManual);
	const QRect hole = realPerf ? perfRect : manualRect;
	const QString side = realPerf ? perfSide : manualSide;
	if(!haveOffsets || hole.width() < 4 || hole.height() < 4 || side.isEmpty())
		return QJsonObject();
	const int ax = tied ? anchorX : 0;
	const int ay = tied ? anchorY : 0;
	QJsonObject crop;
	crop.insert("left", ax + offLeft);
	crop.insert("top", ay + offTop);
	crop.insert("right", ax + offRight);
	crop.insert("bottom", ay + offBottom);
	QJsonObject perf;
	perf.insert("x", hole.x());
	perf.insert("y", hole.y());
	perf.insert("width", hole.width());
	perf.insert("height", hole.height());
	perf.insert("side", side);
	QJsonObject fixed;
	fixed.insert("crop", crop);
	fixed.insert("perforation", perf);
	if(leftInner >= 0)
		fixed.insert("left_inner", leftInner);
	if(rightInner >= 0)
		fixed.insert("right_inner", rightInner);
	return fixed;
}

QStringList FrameSnedeWindow::referenceNames() const
{
	QStringList names;
	if(frames.isEmpty() || !referenceFrom || !referenceTo)
		return names;
	const int last = frames.size();
	const int from = qBound(1, qMin(referenceFrom->value(), referenceTo->value()), last);
	const int to = qBound(1, qMax(referenceFrom->value(), referenceTo->value()), last);
	for(int i = from - 1; i < to; ++i)
		names.append(frames.at(i));
	return names;
}

bool FrameSnedeWindow::applyVisibleReference(QJsonObject &body, bool cropping)
{
	if(!referenceBox || !referenceBox->isChecked())
		return true;
	const QJsonObject fixed = visibleReference();
	if(fixed.isEmpty())
	{
		setStatus(tr("Het zichtbare beeld heeft nog geen lijnen en perforatie."), true);
		return false;
	}
	body.insert("fixed_reference", fixed);
	if(!referenceScope || referenceScope->currentData().toString() != QLatin1String("range"))
		return true;
	const QStringList names = referenceNames();
	if(names.isEmpty())
	{
		setStatus(tr("Er zijn geen frames in dit bereik."), true);
		return false;
	}
	QSet<QString> allowed;
	QJsonArray list;
	for(int i = 0; i < names.size(); ++i)
	{
		allowed.insert(names.at(i));
		list.append(names.at(i));
	}
	if(body.contains("only"))
	{
		QJsonArray kept;
		const QJsonArray current = body.value("only").toArray();
		for(int i = 0; i < current.size(); ++i)
		{
			if(allowed.contains(current.at(i).toString()))
				kept.append(current.at(i));
		}
		if(kept.isEmpty())
		{
			setStatus(tr("Er zijn geen frames in dit bereik."), true);
			return false;
		}
		body.insert("only", kept);
		return true;
	}
	if(cropping)
	{
		body.insert("range_names", list);
		return true;
	}
	body.insert("only", list);
	partialRange = true;
	pendingRangeFrom = qBound(1, qMin(referenceFrom->value(), referenceTo->value()), frames.size());
	pendingRangeTo = qBound(1, qMax(referenceFrom->value(), referenceTo->value()), frames.size());
	return true;
}

QJsonArray FrameSnedeWindow::selectionPayload() const
{
	return cropSelections;
}

void FrameSnedeWindow::loadSelections(const QJsonArray &items)
{
	cropSelections = QJsonArray();
	const int last = qMax(1, frames.size());
	for(int i = 0; i < items.size(); ++i)
	{
		const QJsonObject item = items.at(i).toObject();
		int from = item.value("from").toInt();
		int to = item.value("to").toInt();
		if(from < 1 || to < 1)
			continue;
		if(to < from)
		{
			const int swap = from;
			from = to;
			to = swap;
		}
		from = qBound(1, from, last);
		to = qBound(1, to, last);
		QJsonObject kept;
		kept.insert("from", from);
		kept.insert("to", to);
		kept.insert("processed", item.value("processed").toString());
		if(item.value("settings").isObject())
			kept.insert("settings", item.value("settings").toObject());
		if(item.value("job").isObject())
			kept.insert("job", item.value("job").toObject());
		cropSelections.append(kept);
	}
	refreshSelectionList();
}

void FrameSnedeWindow::refreshSelectionList()
{
	if(!selectionList)
		return;
	const int keep = selectionList->currentRow();
	selectionList->clear();
	for(int i = 0; i < cropSelections.size(); ++i)
	{
		const QJsonObject item = cropSelections.at(i).toObject();
		const int from = item.value("from").toInt();
		const int to = item.value("to").toInt();
		QString label = from == to
				? tr("Frame %1").arg(from)
				: tr("Frames %1-%2").arg(from).arg(to);
		const QJsonArray filters = item.value("job").toObject().value("filters").toArray();
		const QString codes = filterCodes(filters);
		if(!codes.isEmpty())
			label += QString(" — ") + codes;
		const QString processed = item.value("processed").toString();
		if(selectionRun && processed.isEmpty())
			label += tr(" — bezig");
		else if(processed.isEmpty())
			label += tr(" — nog niet verwerkt");
		else
			label += tr(" — verwerkt %1").arg(processed);
		selectionList->addItem(label);
	}
	if(keep >= 0 && keep < selectionList->count())
	{
		selectionGuard = true;
		selectionList->setCurrentRow(keep);
		selectionGuard = false;
	}
}

void FrameSnedeWindow::addCropSelection(int from, int to)
{
	if(jobActive || frames.isEmpty())
	{
		setStatus(tr("Open eerst een bronmap."), true);
		return;
	}
	const int last = frames.size();
	from = qBound(1, from, last);
	to = qBound(1, to, last);
	if(to < from)
	{
		const int swap = from;
		from = to;
		to = swap;
	}
	for(int i = 0; i < cropSelections.size(); ++i)
	{
		const QJsonObject item = cropSelections.at(i).toObject();
		if(item.value("from").toInt() == from && item.value("to").toInt() == to)
		{
			if(selectionList)
				selectionList->setCurrentRow(i);
			setStatus(tr("Deze selectie staat er al."), true);
			return;
		}
	}
	QJsonObject item;
	item.insert("from", from);
	item.insert("to", to);
	item.insert("processed", QString());
	QJsonObject settings = editSnapshot();
	const QJsonObject reference = visibleReference();
	settings.insert("frame", index + 1);
	if(!reference.isEmpty())
		settings.insert("reference", reference);
	item.insert("settings", settings);
	item.insert("job", selectionJob());
	cropSelections.append(item);
	refreshSelectionList();
	if(selectionList)
		selectionList->setCurrentRow(cropSelections.size() - 1);
	paintButtons();
}

bool FrameSnedeWindow::applySelectionBatch(QJsonObject &body)
{
	if(cropSelections.isEmpty())
	{
		setStatus(tr("Er is nog geen selectie."), true);
		return false;
	}
	QSet<QString> allowed;
	const bool limited = body.contains("range_names");
	if(limited)
	{
		const QJsonArray current = body.value("range_names").toArray();
		for(int i = 0; i < current.size(); ++i)
			allowed.insert(current.at(i).toString());
	}
	QJsonArray batches;
	QJsonArray list;
	QSet<QString> names;
	const QJsonObject fallback = selectionJob();
	for(int i = 0; i < cropSelections.size(); ++i)
	{
		QJsonObject item = cropSelections.at(i).toObject();
		if(!item.value("job").isObject())
		{
			item.insert("settings", editSnapshot());
			item.insert("job", fallback);
			cropSelections.replace(i, item);
		}
		const int from = qBound(1, item.value("from").toInt(), frames.size());
		const int to = qBound(1, item.value("to").toInt(), frames.size());
		const int first = qMin(from, to);
		const int last = qMax(from, to);
		QJsonArray batchNames;
		for(int frame = first - 1; frame < last && frame < frames.size(); ++frame)
		{
			const QString name = frames.at(frame);
			if(name.isEmpty() || (limited && !allowed.contains(name)))
				continue;
			batchNames.append(name);
			if(!names.contains(name))
			{
				names.insert(name);
				list.append(name);
			}
		}
		if(batchNames.isEmpty())
			continue;
		QJsonObject batch = item.value("job").toObject();
		batch.insert("names", batchNames);
		batches.append(batch);
	}
	if(list.isEmpty() || batches.isEmpty())
	{
		setStatus(tr("Er zijn geen frames in de selecties."), true);
		return false;
	}
	body.insert("range_names", list);
	body.insert("selection_batches", batches);
	selectionRunNames.clear();
	for(int i = 0; i < list.size(); ++i)
		selectionRunNames.append(list.at(i).toString());
	refreshSelectionList();
	return true;
}

QJsonObject FrameSnedeWindow::selectionJob() const
{
	QJsonObject body = jobBody(false);
	body.remove("crop_selections");
	const QJsonObject fixed = visibleReference();
	if(!fixed.isEmpty())
		body.insert("fixed_reference", fixed);
	return body;
}

QString FrameSnedeWindow::filterCodes(const QJsonArray &filters) const
{
	QStringList codes;
	for(int i = 0; i < filters.size(); ++i)
	{
		const QString id = filters.at(i).toObject().value("id").toString();
		QString code;
		if(id == QLatin1String("crop"))
			code = QString("us");
		else if(id == QLatin1String("resize"))
			code = QString("fm");
		else if(id == QLatin1String("rotate"))
			code = QString("dr");
		else if(id == QLatin1String("flip_h"))
			code = QString("sh");
		else if(id == QLatin1String("flip_v"))
			code = QString("sv");
		else if(id == QLatin1String("greyscale"))
			code = QString("zww");
		else if(id == QLatin1String("brightness"))
			code = QString("hl");
		else if(id == QLatin1String("contrast"))
			code = QString("ct");
		else if(id == QLatin1String("gamma"))
			code = QString("gm");
		else if(id == QLatin1String("saturation"))
			code = QString("vz");
		else if(id == QLatin1String("sharpen"))
			code = QString("vs");
		else if(id == QLatin1String("blur"))
			code = QString("vg");
		else if(id == QLatin1String("denoise"))
			code = QString("rn");
		else if(id == QLatin1String("invert"))
			code = QString("om");
		else if(id == QLatin1String("color_yuv"))
			code = QString("kl");
		if(!code.isEmpty())
			codes.append(code);
	}
	return codes.join(QString(", "));
}

void FrameSnedeWindow::restoreSelection(int row)
{
	if(selectionGuard || jobActive || row < 0 || row >= cropSelections.size())
		return;
	const QJsonObject settings = cropSelections.at(row).toObject().value("settings").toObject();
	if(settings.isEmpty())
		return;
	pendingSelectionReference = settings.value("reference").toObject();
	applyEditSnapshot(settings);
	const int frame = settings.value("frame").toInt(index + 1);
	if(!frames.isEmpty())
		loadFrame(qBound(1, frame, frames.size()) - 1);
	else if(!pendingSelectionReference.isEmpty())
		applySelectionReference();
}

void FrameSnedeWindow::applySelectionReference()
{
	const QJsonObject reference = pendingSelectionReference;
	pendingSelectionReference = QJsonObject();
	const QJsonObject crop = reference.value("crop").toObject();
	const QJsonObject hole = reference.value("perforation").toObject();
	const QRect shown(
			hole.value("x").toInt(),
			hole.value("y").toInt(),
			hole.value("width").toInt(),
			hole.value("height").toInt());
	if(shown.width() < 4 || shown.height() < 4 || !crop.contains("left"))
		return;
	const QString side = hole.value("side").toString();
	if(realPerf)
	{
		perfSide = side.isEmpty() ? perfSide : side;
		if(!rawPerf.isNull())
		{
			padLeft = rawPerf.x() - shown.x();
			padTop = rawPerf.y() - shown.y();
			padRight = (shown.x() + shown.width()) - (rawPerf.x() + rawPerf.width());
			padBottom = (shown.y() + shown.height()) - (rawPerf.y() + rawPerf.height());
			applyHolePad();
		}
		else
			perfRect = shown;
	}
	else
	{
		haveManual = true;
		manualSide = side.isEmpty() ? manualSide : side;
		if(manualSide.isEmpty())
			manualSide = QString("left");
		if(!rawManual.isNull())
		{
			padLeft = rawManual.x() - shown.x();
			padTop = rawManual.y() - shown.y();
			padRight = (shown.x() + shown.width()) - (rawManual.x() + rawManual.width());
			padBottom = (shown.y() + shown.height()) - (rawManual.y() + rawManual.height());
			applyHolePad();
		}
		else
			manualRect = shown;
	}
	const QRect placed = realPerf ? perfRect : manualRect;
	if(placed.width() < 4 || placed.height() < 4)
		return;
	const QString placedSide = realPerf ? perfSide : manualSide;
	if(placedSide == QLatin1String("left"))
	{
		anchorX = placed.x() + placed.width();
		anchorY = placed.y();
	}
	else if(placedSide == QLatin1String("right"))
	{
		anchorX = placed.x();
		anchorY = placed.y();
	}
	else if(placedSide == QLatin1String("top"))
	{
		anchorX = placed.x();
		anchorY = placed.y() + placed.height();
	}
	else
	{
		anchorX = placed.x();
		anchorY = placed.y();
	}
	offLeft = crop.value("left").toInt() - anchorX;
	offRight = crop.value("right").toInt() - anchorX;
	offTop = crop.value("top").toInt() - anchorY;
	offBottom = crop.value("bottom").toInt() - anchorY;
	haveOffsets = true;
	fallback = false;
	anchorModeHole = true;
	if(reference.contains("left_inner"))
		leftInner = reference.value("left_inner").toInt(-1);
	if(reference.contains("right_inner"))
		rightInner = reference.value("right_inner").toInt(-1);
	syncView();
}

void FrameSnedeWindow::markSelectionsProcessed()
{
	const QString stamp = QDateTime::currentDateTime().toString(QString("dd-MM-yyyy HH:mm"));
	QSet<QString> done;
	for(int i = 0; i < selectionRunNames.size(); ++i)
		done.insert(selectionRunNames.at(i));
	for(int i = 0; i < cropSelections.size(); ++i)
	{
		QJsonObject item = cropSelections.at(i).toObject();
		const int from = qBound(1, item.value("from").toInt(), frames.size());
		const int to = qBound(1, item.value("to").toInt(), frames.size());
		const int first = qMin(from, to);
		const int last = qMax(from, to);
		bool covered = last >= first && !frames.isEmpty();
		for(int frame = first - 1; covered && frame < last && frame < frames.size(); ++frame)
		{
			if(!done.contains(frames.at(frame)))
				covered = false;
		}
		if(!covered)
			continue;
		item.insert("processed", stamp);
		cropSelections.replace(i, item);
	}
	selectionRunNames.clear();
}

void FrameSnedeWindow::beginJob()
{
	jobActive = true;
	jobStartedMs = QDateTime::currentMSecsSinceEpoch();
	pollErrors = 0;
	confirmKind = ConfirmNone;
	armTimer->stop();
	paintButtons();
	syncView();
	if(!pollTimer->isActive())
		pollTimer->start(400);
	pollOnce();
}

void FrameSnedeWindow::pollOnce()
{
	if(!jobActive || baseUrl.isEmpty())
		return;
	send("GET", "/api/job", QByteArray(),
			[this](const QJsonObject &job) { onJob(job); },
			[this](const QString &message) {
		if(!jobActive)
			return;
		pollErrors += 1;
		setStatus(message, true);
		if(pollErrors >= 5)
		{
			jobActive = false;
			pollTimer->stop();
			paintButtons();
			if(!queuedProject.isEmpty())
			{
				const QString name = queuedProject;
				queuedProject.clear();
				QTimer::singleShot(0, this, [this, name]() { openNamedProject(name); });
			}
		}
	});
}

void FrameSnedeWindow::onJob(const QJsonObject &job)
{
	if(!jobActive)
		return;
	pollErrors = 0;
	if(job.value("running").toBool())
	{
		showProgress(job);
		return;
	}
	jobActive = false;
	pausing = false;
	pollTimer->stop();
	resetEta();
	const QString kind = job.value("kind").toString();
	if(kind == "scan")
		finishScan(job);
	else if(kind == "duplicates")
		finishDuplicates(job);
	else if(kind == "white-band")
		finishWhiteBands(job);
	else
		finishProcess(job);
	paintCounts();
	paintButtons();
	syncView();
	if(!queuedProject.isEmpty())
	{
		const QString name = queuedProject;
		queuedProject.clear();
		QTimer::singleShot(0, this, [this, name]() { openNamedProject(name); });
	}
}

void FrameSnedeWindow::showProgress(const QJsonObject &job)
{
	QString label = tr("Bezig");
	const QString kind = job.value("kind").toString();
	if(pausing || job.value("pausing").toBool())
		label = tr("Pauzeren...");
	else if(kind == "scan")
		label = (job.value("rescan").toBool() || fullRescan) ? tr("Her-scan") : tr("Scannen");
	else if(kind == "duplicates")
		label = tr("Identieke frames");
	else if(kind == "white-band")
		label = tr("Witte band");
	else if(kind == "process")
		label = tr("Uitsnijden");
	jobKind = kind;
	const int current = job.value("current").toInt();
	const int total = job.value("total").toInt();
	const QString text = tr("%1 %2 / %3 - %4")
			.arg(label)
			.arg(current)
			.arg(total)
			.arg(job.value("name").toString());
	const QString eta = remainingTime(current, total);
	setStatus(text, false);
	showTopEta(eta);
	if(kind == "scan")
	{
		scanSummary->setText(text);
		scanEta->setText(eta);
	}
	else if(kind == "duplicates")
	{
		dupSummary->setText(text);
		dupEta->setText(eta);
	}
	else if(kind == "white-band")
	{
		whiteBandSummary->setText(text);
		whiteBandEta->setText(eta);
	}
	else
	{
		processSummary->setText(text);
		processEta->setText(eta);
		if(kind == "process")
		{
			outputImages = outputBase + job.value("succeeded").toInt();
			outputExists = outputImages > 0 || outputExists;
			paintCounts();
		}
	}
}

void FrameSnedeWindow::finishScan(const QJsonObject &job)
{
	const QString error = job.value("error").toString();
	if(!error.isEmpty())
	{
		if(resuming)
			pausedTask = activeTask;
		resuming = false;
		scanMerge = false;
		fullRescan = false;
		partialRange = false;
		scanSummary->setText(error);
		setStatus(error, true);
		return;
	}
	const bool rescan = job.value("rescan").toBool();
	const int sensitivityUsed = qRound(job.value("sensitivity").toDouble(sensitivity));
	double bandUsed = band;
	if(job.value("band_fraction").isDouble())
		bandUsed = job.value("band_fraction").toDouble();
	const int zone = qRound(bandUsed * 100.0);

	QHash<QString, QString> fresh;
	const QJsonArray failArr = job.value("failures").toArray();
	for(int i = 0; i < failArr.size(); ++i)
	{
		const QJsonObject item = failArr.at(i).toObject();
		const QString name = item.value("name").toString();
		if(!name.isEmpty() && !fresh.contains(name))
			fresh.insert(name, item.value("message").toString());
	}
	QSet<QString> checked;
	const QJsonArray checkedArr = job.value("checked").toArray();
	for(int i = 0; i < checkedArr.size(); ++i)
		checked.insert(checkedArr.at(i).toString());

	int unchecked = 0;
	if(rescan)
	{
		QHash<QString, QString>::const_iterator it = faults.constBegin();
		for(; it != faults.constEnd(); ++it)
		{
			if(!checked.contains(it.key()))
				unchecked += 1;
		}
	}

	const bool paused = job.value("paused").toBool();
	const bool mergeChecked = partialRange || paused || scanMerge;
	QHash<QString, QString> next;
	if(mergeChecked)
	{
		next = faults;
		QSet<QString>::const_iterator checkedIt = checked.constBegin();
		for(; checkedIt != checked.constEnd(); ++checkedIt)
		{
			if(fresh.contains(*checkedIt))
				next.insert(*checkedIt, fresh.value(*checkedIt));
			else
				next.remove(*checkedIt);
		}
	}
	else if(rescan)
	{
		for(int i = 0; i < frames.size(); ++i)
		{
			const QString name = frames.at(i);
			if(!faults.contains(name))
				continue;
			if(checked.contains(name) && !fresh.contains(name))
				continue;
			if(fresh.contains(name))
				next.insert(name, fresh.value(name));
			else
			{
				const QString old = faults.value(name);
				next.insert(name, old.isEmpty() ? tr("Nog niet opnieuw gemeten.") : old);
			}
		}
	}
	else
	{
		for(int i = 0; i < frames.size(); ++i)
		{
			const QString name = frames.at(i);
			if(fresh.contains(name))
				next.insert(name, fresh.value(name));
		}
	}
	faults = next;

	QString stopped;
	if(paused)
		stopped = tr("Gepauzeerd. Klik Ga verder. ");
	else if(job.value("cancelled").toBool())
		stopped = tr("Gestopt. ");
	else if(scanMerge)
		stopped = tr("Verdergegaan. ");
	QString summary;
	if(partialRange)
	{
		summary = tr("%1Her-scan van frames %2 tot %3, gevoeligheid %4, zoekzone %5%%: %6 van %7 fout.")
				.arg(stopped)
				.arg(pendingRangeFrom)
				.arg(pendingRangeTo)
				.arg(sensitivityUsed)
				.arg(zone)
				.arg(job.value("failed").toInt())
				.arg(job.value("total").toInt());
		partialRange = false;
	}
	else if(rescan)
	{
		const int recovered = job.value("succeeded").toInt();
		summary = tr("%1Her-scan, gevoeligheid %2, zoekzone %3%%: %4 van %5 nog fout.")
				.arg(stopped)
				.arg(sensitivityUsed)
				.arg(zone)
				.arg(job.value("failed").toInt())
				.arg(job.value("total").toInt());
		if(recovered == 1)
			summary += tr(" 1 frame is nu goed.");
		else if(recovered > 1)
			summary += tr(" %1 frames zijn nu goed.").arg(recovered);
		if(unchecked == 1)
			summary += tr(" 1 frame is nog niet opnieuw gemeten.");
		else if(unchecked > 1)
			summary += tr(" %1 frames zijn nog niet opnieuw gemeten.").arg(unchecked);
	}
	else if(fullRescan)
	{
		summary = tr("%1Her-scan van de hele map, gevoeligheid %2, zoekzone %3%%: %4 van %5 fout.")
				.arg(stopped)
				.arg(sensitivityUsed)
				.arg(zone)
				.arg(job.value("failed").toInt())
				.arg(job.value("total").toInt());
	}
	else
	{
		summary = tr("%1Gevoeligheid %2, zoekzone %3%%: %4 van %5 fout.")
				.arg(stopped)
				.arg(sensitivityUsed)
				.arg(zone)
				.arg(job.value("failed").toInt())
				.arg(job.value("total").toInt());
	}
	if(paused)
		pausedTask = activeTask;
	else
		pausedTask.clear();
	resuming = false;
	scanMerge = false;
	fullRescan = false;
	partialRange = false;
	int keptLeft = 0;
	QHash<QString, QString>::const_iterator it = kept.constBegin();
	for(; it != kept.constEnd(); ++it)
	{
		if(!faults.contains(it.key()))
			keptLeft += 1;
	}
	if(keptLeft > 0)
		summary += tr(" De vorige foute frames kun je terugzetten.");
	if(!faults.isEmpty())
		summary += tr(" Vorige en Volgende lopen nu alleen langs de foute frames.");
	scanSummary->setText(summary);
	setStatus(summary, false);
	rebuildFaults();
	if(!faults.isEmpty())
	{
		holdSharedCrop();
		skippedOnly = true;
		setBrowseChecked(true);
		syncView();
		if(!faults.contains(frames.value(index)))
		{
			const int first = firstFaultIndex();
			if(first >= 0)
			{
				loadFrame(first);
				return;
			}
		}
		updateTransport();
	}
	else if(skippedOnly)
	{
		releaseSharedCrop();
		skippedOnly = false;
		setBrowseChecked(false);
		syncView();
		updateTransport();
	}
}

void FrameSnedeWindow::finishProcess(const QJsonObject &job)
{
	const QString error = job.value("error").toString();
	if(!error.isEmpty())
	{
		if(resuming)
			pausedTask = activeTask;
		resuming = false;
		selectionRun = false;
		refreshSelectionList();
		processSummary->setText(error);
		setStatus(error, true);
		placingFixes = false;
		placingFixed = false;
		return;
	}
	const bool paused = job.value("paused").toBool();
	QString summary = tr("%1 frames uitgesneden, %2 overgeslagen.")
			.arg(job.value("succeeded").toInt())
			.arg(job.value("failed").toInt());
	if(paused)
	{
		pausedTask = QString("process");
		summary = tr("Gepauzeerd. Klik Ga verder om de rest uit te snijden. ") + summary;
	}
	else if(job.value("cancelled").toBool())
		summary = tr("Gestopt. ") + summary;
	resuming = false;
	const QString report = job.value("report_path").toString();
	if(!report.isEmpty())
		summary += tr(" Rapport: %1").arg(report);
	if(!paused && !job.value("cancelled").toBool() && job.value("failed").toInt() > 0)
		summary += tr(" De overgeslagen frames staan in de map overgeslagen in de bronmap.");
	if(placingFixes && !paused && !job.value("cancelled").toBool())
	{
		dropPlacedFaults(job);
		summary = tr("%1 gecorrigeerde frames teruggeplaatst, %2 nog fout.")
				.arg(job.value("succeeded").toInt())
				.arg(job.value("failed").toInt());
	}
	placingFixes = false;
	if(placingFixed && !paused && !job.value("cancelled").toBool())
	{
		const QJsonArray returned = job.value("frames").toArray();
		if(!returned.isEmpty())
		{
			frames.clear();
			for(int i = 0; i < returned.size(); ++i)
				frames.append(returned.at(i).toString());
			if(index >= frames.size())
				index = qMax(0, frames.size() - 1);
			takeFrameOrder(job);
		}
		noteFixLists(job);
		summary = tr("%1 herstelde frames uitgesneden, %2 overgeslagen.")
				.arg(job.value("succeeded").toInt())
				.arg(job.value("failed").toInt());
		if(!frames.isEmpty())
			loadFrame(qBound(0, index, frames.size() - 1));
	}
	placingFixed = false;
	processSummary->setText(summary);
	setStatus(summary, false);
	if(selectionRun && !paused && !job.value("cancelled").toBool())
		markSelectionsProcessed();
	if(!paused)
		selectionRun = false;
	refreshSelectionList();
	refreshOutputCount();
	if(!paused && !job.value("cancelled").toBool())
		noteCropOutput();
	if(!paused && !job.value("cancelled").toBool())
		collectSkipped();
}

QString FrameSnedeWindow::remainingTime(int current, int total) const
{
	const int done = qMax(0, current - 1);
	if(total <= 0 || done < 1 || jobStartedMs <= 0)
		return tr("Resterende tijd: berekenen...");
	const qint64 elapsed = QDateTime::currentMSecsSinceEpoch() - jobStartedMs;
	if(elapsed <= 0)
		return tr("Resterende tijd: berekenen...");
	const double remaining = (double(elapsed) / double(done)) * double(total - done);
	if(remaining < 1000.0)
		return tr("Resterende tijd: minder dan een seconde");
	return tr("Resterende tijd: nog %1").arg(formatDuration(qint64(remaining)));
}

void FrameSnedeWindow::resetEta()
{
	const QString idle = tr("Resterende tijd: -");
	processEta->setText(idle);
	scanEta->setText(idle);
	dupEta->setText(idle);
	whiteBandEta->setText(idle);
	showTopEta(idle);
	jobStartedMs = 0;
}

void FrameSnedeWindow::paintCounts()
{
	if(inputDir.isEmpty())
		inputCountDisplay->setText(tr("Bronmap: geen map"));
	else if(frames.size() == 1)
		inputCountDisplay->setText(tr("Bronmap: 1 frame"));
	else
		inputCountDisplay->setText(tr("Bronmap: %1 frames").arg(frames.size()));
	if(outputDir.trimmed().isEmpty())
		outputCountDisplay->setText(tr("Doelmap: niet gekozen"));
	else if(!outputExists && outputImages < 0)
		outputCountDisplay->setText(tr("Doelmap: nog geen map"));
	else if(outputImages == 1)
		outputCountDisplay->setText(tr("Doelmap: 1 frame"));
	else
		outputCountDisplay->setText(tr("Doelmap: %1 frames").arg(qMax(0, outputImages)));
	faultCountDisplay->setText(faults.size() == 1
			? tr("Foute frames: 1")
			: tr("Foute frames: %1").arg(faults.size()));
	dupCountDisplay->setText(duplicateNames.size() == 1
			? tr("Dubbele frames: 1")
			: tr("Dubbele frames: %1").arg(duplicateNames.size()));
	whiteBandCountDisplay->setText(whiteBandNames.size() == 1
			? tr("Witte band: 1")
			: tr("Witte band: %1").arg(whiteBandNames.size()));
	faultCountDisplay->updateGeometry();
	dupCountDisplay->updateGeometry();
	whiteBandCountDisplay->updateGeometry();
}

void FrameSnedeWindow::collectSkipped()
{
	if(!engineReady || inputDir.trimmed().isEmpty() || outputDir.trimmed().isEmpty() || jobActive)
		return;
	QJsonObject body;
	body.insert("output_dir", outputDir);
	send("POST", "/api/collect-skipped", QJsonDocument(body).toJson(QJsonDocument::Compact),
			[this](const QJsonObject &result) {
		const QString current = frames.value(index);
		frames.clear();
		const QJsonArray arr = result.value("frames").toArray();
		for(int i = 0; i < arr.size(); ++i)
			frames.append(arr.at(i).toString());
		const int kept = frames.indexOf(current);
		index = kept >= 0 ? kept : qBound(0, index, qMax(0, frames.size() - 1));
		countLabel->setText(frames.size() == 1
				? tr("1 beeld")
				: tr("%1 beelden").arg(frames.size()));
		const int moved = result.value("moved").toArray().size();
		if(moved > 0)
			setStatus(tr("%1 overgeslagen frames staan in de map overgeslagen.").arg(moved), false);
		paintButtons();
		updateTransport();
		if(!frames.isEmpty())
			loadFrame(index);
	},
			[this](const QString &) {});
}

void FrameSnedeWindow::refreshOutputCount()
{
	const int token = ++outputCountToken;
	if(!engineReady || outputDir.trimmed().isEmpty())
	{
		outputImages = -1;
		outputExists = false;
		paintCounts();
		return;
	}
	const QString path = QString("/api/count?path=%1")
			.arg(QString::fromUtf8(QUrl::toPercentEncoding(outputDir)));
	send("GET", path, QByteArray(),
			[this, token](const QJsonObject &result) {
		if(token != outputCountToken)
			return;
		if(jobActive && jobKind == "process")
			return;
		outputExists = result.value("exists").toBool();
		outputImages = result.value("images").toInt();
		paintCounts();
	},
			[this, token](const QString &) {
		if(token != outputCountToken || (jobActive && jobKind == "process"))
			return;
		outputImages = -1;
		outputExists = false;
		paintCounts();
	});
}

void FrameSnedeWindow::rebuildDuplicates()
{
	dupList->clear();
	for(int i = 0; i < duplicateNames.size() && i < duplicateMessages.size(); ++i)
	{
		QListWidgetItem *item = new QListWidgetItem(duplicateMessages.at(i), dupList);
		item->setData(Qt::UserRole, duplicateNames.at(i));
	}
	paintCounts();
	paintButtons();
}

void FrameSnedeWindow::armDuplicates()
{
	if(!readyForJob() || jobSide().isEmpty())
	{
		setStatus(tr("Er is nog geen perforatie gevonden om de opnames te vergelijken."), true);
		return;
	}
	if(confirmKind != ConfirmDuplicates)
	{
		confirmKind = ConfirmDuplicates;
		armTimer->start(5000);
		paintButtons();
		setStatus(tr("Het zoeken kan even duren. Klik nogmaals om identieke frames te zoeken."), false);
		return;
	}
	confirmKind = ConfirmNone;
	armTimer->stop();
	paintButtons();
	startDuplicates();
}

void FrameSnedeWindow::startDuplicates()
{
	ensureCropReady();
	const QString side = jobSide();
	if(!readyForJob() || side.isEmpty())
	{
		setStatus(tr("Er is nog geen perforatie gevonden om de opnames te vergelijken."), true);
		return;
	}
	duplicateNames.clear();
	duplicateMessages.clear();
	rebuildDuplicates();
	activeTask = QString("duplicates");
	scanMerge = false;
	QJsonObject body = jobBody(false);
	if(shiftSpin->value() > 0)
		body.insert("shift_pixels", shiftSpin->value());
	jobKind = QString("duplicates");
	dupSummary->setText(tr("Identieke frames zoeken..."));
	dupEta->setText(tr("Resterende tijd: berekenen..."));
	showTopEta(dupEta->text());
	setStatus(dupSummary->text(), false);
	send("POST", "/api/duplicates", QJsonDocument(body).toJson(QJsonDocument::Compact),
			[this](const QJsonObject &) {
		pausedTask.clear();
		resuming = false;
		beginJob();
	},
			[this](const QString &message) {
		dupSummary->setText(message);
		setStatus(message, true);
		resetEta();
	});
}

void FrameSnedeWindow::finishDuplicates(const QJsonObject &job)
{
	const QString error = job.value("error").toString();
	if(!error.isEmpty())
	{
		if(resuming)
			pausedTask = activeTask;
		resuming = false;
		dupSummary->setText(error);
		setStatus(error, true);
		return;
	}
	if(job.value("paused").toBool())
	{
		pausedTask = QString("duplicates");
		resuming = false;
		dupSummary->setText(tr("Gepauzeerd. Klik Ga verder om de rest te vergelijken."));
		setStatus(dupSummary->text(), false);
		return;
	}
	resuming = false;
	pausedTask.clear();
	duplicateNames.clear();
	duplicateMessages.clear();
	const QJsonArray found = job.value("duplicates").toArray();
	for(int i = 0; i < found.size(); ++i)
	{
		const QJsonObject item = found.at(i).toObject();
		const QString name = item.value("name").toString();
		if(name.isEmpty() || duplicateNames.contains(name))
			continue;
		duplicateNames.append(name);
		const QString message = item.value("message").toString();
		duplicateMessages.append(message.isEmpty() ? name : message);
	}
	const QString stopped = job.value("cancelled").toBool() ? tr("Gestopt. ") : QString();
	if(duplicateNames.isEmpty())
		dupSummary->setText(stopped + tr("Geen identieke frames gevonden."));
	else if(duplicateNames.size() == 1)
		dupSummary->setText(stopped + tr("1 identiek frame. Verplaats het naar de map dubbel."));
	else
		dupSummary->setText(stopped + tr("%1 identieke frames. Verplaats ze naar de map dubbel.").arg(duplicateNames.size()));
	setStatus(dupSummary->text(), false);
	rebuildDuplicates();
}

void FrameSnedeWindow::armExtract()
{
	if(jobActive || duplicateNames.isEmpty())
	{
		setStatus(tr("Er zijn geen identieke frames om te verplaatsen."), true);
		return;
	}
	if(confirmKind != ConfirmExtract)
	{
		confirmKind = ConfirmExtract;
		armTimer->start(5000);
		paintButtons();
		setStatus(tr("De afwijkende opnames verhuizen naar de map dubbel in de bronmap. De andere opname blijft staan. Klik nogmaals om te verplaatsen."), false);
		return;
	}
	confirmKind = ConfirmNone;
	armTimer->stop();
	paintButtons();
	extractDuplicates();
}

void FrameSnedeWindow::extractDuplicates()
{
	if(duplicateNames.isEmpty() || jobActive)
		return;
	QJsonArray names;
	for(int i = 0; i < duplicateNames.size(); ++i)
		names.append(duplicateNames.at(i));
	QJsonObject body;
	body.insert("names", names);
	send("POST", "/api/duplicates/extract", QJsonDocument(body).toJson(QJsonDocument::Compact),
			[this](const QJsonObject &result) {
		const QString message = result.value("moved").toArray().size() == 1
				? tr("1 opname staat nu in de map dubbel. De andere blijft staan.")
				: tr("%1 opnames staan nu in de map dubbel. De andere blijven staan.")
						.arg(result.value("moved").toArray().size());
		duplicateNames.clear();
		duplicateMessages.clear();
		QJsonObject moved = result;
		moved.insert("message", message);
		if(!moved.contains("index"))
		{
			const QString current = frames.value(index);
			const QJsonArray next = result.value("frames").toArray();
			int place = next.isEmpty() ? 0 : qMin(index, next.size() - 1);
			for(int i = 0; i < next.size(); ++i)
			{
				if(next.at(i).toString() == current)
				{
					place = i;
					break;
				}
			}
			moved.insert("index", place);
		}
		applyMoved(moved);
		dupSummary->setText(message);
	},
			[this](const QString &message) { setStatus(message, true); });
}

void FrameSnedeWindow::armWhiteBands()
{
	if(!engineReady || jobActive || outputDir.trimmed().isEmpty())
	{
		setStatus(tr("Kies een doelmap."), true);
		return;
	}
	if(confirmKind != ConfirmWhiteBand)
	{
		confirmKind = ConfirmWhiteBand;
		armTimer->start(5000);
		paintButtons();
		setStatus(tr("Het zoeken kan even duren. Klik nogmaals om frames met een witte band te zoeken."), false);
		return;
	}
	confirmKind = ConfirmNone;
	armTimer->stop();
	paintButtons();
	startWhiteBands();
}

void FrameSnedeWindow::startWhiteBands()
{
	if(!engineReady || jobActive || outputDir.trimmed().isEmpty())
	{
		setStatus(tr("Kies een doelmap."), true);
		return;
	}
	whiteBandNames.clear();
	whiteBandMessages.clear();
	whiteBandList->clear();
	activeTask = QString("white-band");
	QJsonObject body;
	body.insert("output_dir", outputDir);
	jobKind = QString("white-band");
	whiteBandSummary->setText(tr("Witte band zoeken..."));
	whiteBandEta->setText(tr("Resterende tijd: berekenen..."));
	showTopEta(whiteBandEta->text());
	setStatus(whiteBandSummary->text(), false);
	send("POST", "/api/white-band", QJsonDocument(body).toJson(QJsonDocument::Compact),
			[this](const QJsonObject &) {
		pausedTask.clear();
		resuming = false;
		beginJob();
	},
			[this](const QString &message) {
		whiteBandSummary->setText(message);
		setStatus(message, true);
		resetEta();
	});
}

void FrameSnedeWindow::finishWhiteBands(const QJsonObject &job)
{
	const QString error = job.value("error").toString();
	if(!error.isEmpty())
	{
		whiteBandSummary->setText(error);
		setStatus(error, true);
		return;
	}
	whiteBandNames.clear();
	whiteBandMessages.clear();
	const QJsonArray found = job.value("white_bands").toArray();
	for(int i = 0; i < found.size(); ++i)
	{
		const QJsonObject item = found.at(i).toObject();
		const QString name = item.value("name").toString();
		if(name.isEmpty() || whiteBandNames.contains(name))
			continue;
		whiteBandNames.append(name);
		const QString message = item.value("message").toString();
		whiteBandMessages.append(message.isEmpty() ? name : message);
	}
	whiteBandList->clear();
	for(int i = 0; i < whiteBandMessages.size(); ++i)
		whiteBandList->addItem(whiteBandMessages.at(i));
	const QString stopped = job.value("cancelled").toBool() ? tr("Gestopt. ") : QString();
	if(whiteBandNames.isEmpty())
		whiteBandSummary->setText(stopped + tr("Geen frames met een witte band gevonden."));
	else if(whiteBandNames.size() == 1)
		whiteBandSummary->setText(stopped + tr("1 frame met een witte band. Verplaats het naar de map witte band."));
	else
		whiteBandSummary->setText(stopped + tr("%1 frames met een witte band. Verplaats ze naar de map witte band.").arg(whiteBandNames.size()));
	setStatus(whiteBandSummary->text(), false);
	paintCounts();
}

void FrameSnedeWindow::armWhiteMove()
{
	if(jobActive || whiteBandNames.isEmpty())
	{
		setStatus(tr("Er zijn geen frames met een witte band om te verplaatsen."), true);
		return;
	}
	if(confirmKind != ConfirmWhiteMove)
	{
		confirmKind = ConfirmWhiteMove;
		armTimer->start(5000);
		paintButtons();
		setStatus(tr("De frames met een witte band verhuizen naar de map witte band in de doelmap. Klik nogmaals om te verplaatsen."), false);
		return;
	}
	confirmKind = ConfirmNone;
	armTimer->stop();
	paintButtons();
	extractWhiteBands();
}

void FrameSnedeWindow::extractWhiteBands()
{
	if(whiteBandNames.isEmpty() || jobActive)
		return;
	QJsonArray names;
	for(int i = 0; i < whiteBandNames.size(); ++i)
		names.append(whiteBandNames.at(i));
	QJsonObject body;
	body.insert("output_dir", outputDir);
	body.insert("names", names);
	send("POST", "/api/white-band/extract", QJsonDocument(body).toJson(QJsonDocument::Compact),
			[this](const QJsonObject &result) {
		const int moved = result.value("moved").toArray().size();
		const QString message = moved == 1
				? tr("1 frame staat nu in de map witte band.")
				: tr("%1 frames staan nu in de map witte band.").arg(moved);
		whiteBandNames.clear();
		whiteBandMessages.clear();
		whiteBandList->clear();
		whiteBandSummary->setText(message);
		setStatus(message, false);
		outputImages = result.value("images").toInt();
		outputExists = true;
		paintCounts();
		paintButtons();
	},
			[this](const QString &message) { setStatus(message, true); });
}

void FrameSnedeWindow::armTween()
{
	if(!engineReady || jobActive || frames.size() < 2)
	{
		setStatus(tr("Er zijn minstens twee frames nodig."), true);
		return;
	}
	const int span = tweenSpanSpin->value();
	const int count = tweenCountSpin->value();
	if(index + span >= frames.size())
	{
		setStatus(tr("Het bereik loopt voorbij het laatste frame."), true);
		return;
	}
	if(confirmKind != ConfirmTween)
	{
		confirmKind = ConfirmTween;
		armTimer->start(5000);
		paintButtons();
		setStatus(tr("Er komen %1 geschatte beelden over %2 frame(s). Een bereik groter dan 1 verhuist de frames ertussen naar de map verwijderd. Klik nogmaals om ze te maken.")
				.arg(count).arg(span), false);
		return;
	}
	confirmKind = ConfirmNone;
	armTimer->stop();
	paintButtons();
	startTween();
}

void FrameSnedeWindow::startTween()
{
	if(!engineReady || jobActive || frames.size() < 2)
		return;
	const int span = tweenSpanSpin->value();
	const int count = tweenCountSpin->value();
	if(span < 1 || span > 4 || count < 1 || count > 4 || index + span >= frames.size())
	{
		setStatus(tr("Het bereik loopt voorbij het laatste frame."), true);
		return;
	}
	QJsonObject body;
	body.insert("index", index);
	body.insert("span", span);
	body.insert("count", count);
	setStatus(count == 1 ? tr("Tussenframe maken...") : tr("Tussenframes maken..."), false);
	send("POST", "/api/frame/tween", QJsonDocument(body).toJson(QJsonDocument::Compact),
			[this](const QJsonObject &result) { applyMoved(result); },
			[this](const QString &message) { setStatus(message, true); });
}

void FrameSnedeWindow::refreshFormats()
{
	QSettings settings;
	settings.beginGroup("framesnede-formats");
	const QString current = formatList->currentItem() ? formatList->currentItem()->text() : formatNameEdit->text().trimmed();
	formatList->clear();
	const QStringList names = settings.childKeys();
	for(int i = 0; i < names.size(); ++i)
		formatList->addItem(names.at(i));
	formatList->sortItems();
	const QList<QListWidgetItem *> found = formatList->findItems(current, Qt::MatchExactly);
	if(!found.isEmpty())
		formatList->setCurrentItem(found.first());
	paintButtons();
}

void FrameSnedeWindow::saveFormat()
{
	if(!haveOffsets)
	{
		setStatus(tr("Zet eerst de lijnen. Daarna kun je het formaat bewaren."), true);
		return;
	}
	const QString name = formatNameEdit->text().trimmed();
	if(name.isEmpty())
	{
		setStatus(tr("Geef het formaat een naam."), true);
		return;
	}
	QSettings settings;
	settings.beginGroup("framesnede-formats");
	QJsonObject stored;
	stored.insert("left", offLeft);
	stored.insert("right", offRight);
	stored.insert("top", offTop);
	stored.insert("bottom", offBottom);
	const QString side = jobSide();
	stored.insert("side", side.isEmpty() ? sideBox->currentData().toString() : side);
	stored.insert("sensitivity", sensitivity);
	stored.insert("band", band);
	stored.insert("edge", edgeName());
	stored.insert("auto_crop", autoCropBox && autoCropBox->isChecked());
	stored.insert("film_format", filmFormat);
	stored.insert("pad_left", padLeft);
	stored.insert("pad_top", padTop);
	stored.insert("pad_right", padRight);
	stored.insert("pad_bottom", padBottom);
	stored.insert("second_on", secondOn);
	if(secondSideBox)
		stored.insert("second_side", secondSideBox->currentData().toString());
	stored.insert("second_pad_left", secondPadLeft);
	stored.insert("second_pad_top", secondPadTop);
	stored.insert("second_pad_right", secondPadRight);
	stored.insert("second_pad_bottom", secondPadBottom);
	if(pairOn && cropLocked)
	{
		stored.insert("pair", true);
		stored.insert("pair_dx", pairDx);
		stored.insert("pair_dy", pairDy);
		stored.insert("pair_px", pairPx);
		stored.insert("pair_py", pairPy);
		stored.insert("pair_w", pairPw);
		stored.insert("pair_h", pairPh);
		stored.insert("pair_partner_w", pairPartnerW);
		stored.insert("pair_partner_h", pairPartnerH);
		stored.insert("pair_manual", pairManual);
		stored.insert("pair_side", pairSide);
		stored.insert("pair_sens", pairSens);
	}
	settings.setValue(name, QString::fromUtf8(QJsonDocument(stored).toJson(QJsonDocument::Compact)));
	settings.endGroup();
	refreshFormats();
	setStatus(tr("Formaat %1 bewaard. Afmetingen en perforatie zitten erin.").arg(name), false);
}

void FrameSnedeWindow::useFormat()
{
	QListWidgetItem *item = formatList->currentItem();
	if(!item || jobActive)
	{
		setStatus(tr("Kies een formaat in de lijst."), true);
		return;
	}
	const QString name = item->text();
	QSettings settings;
	settings.beginGroup("framesnede-formats");
	const QByteArray raw = settings.value(name).toString().toUtf8();
	const QJsonObject stored = QJsonDocument::fromJson(raw).object();
	if(stored.isEmpty())
	{
		setStatus(tr("Dit formaat kan niet gelezen worden."), true);
		return;
	}
	const int left = stored.value("left").toInt();
	const int right = stored.value("right").toInt();
	const int top = stored.value("top").toInt();
	const int bottom = stored.value("bottom").toInt();
	if(right - left < 8 || bottom - top < 8)
	{
		setStatus(tr("Dit formaat heeft geen bruikbare afmetingen."), true);
		return;
	}
	const QString side = stored.value("side").toString();
	const int sideIndex = sideBox->findData(side);
	if(sideIndex >= 0)
	{
		QSignalBlocker block(sideBox);
		sideBox->setCurrentIndex(sideIndex);
	}
	sensitivity = qBound(0, stored.value("sensitivity").toInt(sensitivity), 100);
	band = stored.value("band").toDouble(band);
	if(stored.contains("pad_left"))
	{
		padLeft = stored.value("pad_left").toInt();
		padTop = stored.value("pad_top").toInt();
		padRight = stored.value("pad_right").toInt();
		padBottom = stored.value("pad_bottom").toInt();
		applyHolePad();
	}
	{
		const int formatIndex = filmFormatBox ? filmFormatBox->findData(stored.value("film_format").toString("16mm")) : -1;
		if(formatIndex >= 0)
		{
			QSignalBlocker block(filmFormatBox);
			filmFormatBox->setCurrentIndex(formatIndex);
			filmFormat = filmFormatBox->currentData().toString();
		}
		if(autoCropBox)
		{
			QSignalBlocker block(autoCropBox);
			autoCropBox->setChecked(stored.value("auto_crop").toBool());
		}
		const int edgeIndex = edgeBox->findData(stored.value("edge").toString("dark"));
		if(edgeIndex >= 0)
		{
			QSignalBlocker block(edgeBox);
			edgeBox->setCurrentIndex(edgeIndex);
		}
	}
	if(band < 0.08)
		band = 0.08;
	if(band > 0.50)
		band = 0.50;
	{
		QSignalBlocker block(sensitivitySlider);
		sensitivitySlider->setValue(sensitivity);
	}
	sensitivityLabel->setText(QString::number(sensitivity));
	{
		QSignalBlocker block(bandSlider);
		bandSlider->setValue(qRound(band * 100.0));
	}
	bandLabel->setText(QString::number(qRound(band * 100.0)) + "%");
	anchorModeHole = true;
	fallback = false;
	cropLocked = true;
	{
		QSignalBlocker block(lockBox);
		lockBox->setChecked(true);
	}
	pairOn = stored.value("pair").toBool() && !stored.value("pair_side").toString().isEmpty();
	if(pairOn)
	{
		pairDx = stored.value("pair_dx").toInt();
		pairDy = stored.value("pair_dy").toInt();
		pairPx = stored.value("pair_px").toDouble();
		pairPy = stored.value("pair_py").toDouble();
		pairPw = stored.value("pair_w").toInt();
		pairPh = stored.value("pair_h").toInt();
		pairPartnerW = stored.value("pair_partner_w").toInt();
		pairPartnerH = stored.value("pair_partner_h").toInt();
		pairManual = stored.value("pair_manual").toBool();
		pairSide = stored.value("pair_side").toString();
		pairSens = qBound(0, stored.value("pair_sens").toInt(pairSens), 100);
	}
	{
		QSignalBlocker block(pairBox);
		pairBox->setChecked(pairOn);
	}
	{
		QSignalBlocker block(pairSlider);
		pairSlider->setValue(pairSens);
	}
	pairLabel->setText(QString::number(pairSens));
	secondOn = stored.value("second_on").toBool();
	secondPadLeft = stored.value("second_pad_left").toInt();
	secondPadTop = stored.value("second_pad_top").toInt();
	secondPadRight = stored.value("second_pad_right").toInt();
	secondPadBottom = stored.value("second_pad_bottom").toInt();
	if(secondSideBox)
	{
		const int secondIndex = secondSideBox->findData(stored.value("second_side").toString("right"));
		if(secondIndex >= 0)
		{
			QSignalBlocker block(secondSideBox);
			secondSideBox->setCurrentIndex(secondIndex);
		}
	}
	if(secondBox)
	{
		QSignalBlocker block(secondBox);
		secondBox->setChecked(secondOn);
	}
	applyOffsets(left, right, top, bottom, true);
	formatNameEdit->setText(name);
	setStatus(tr("Formaat %1 staat aan. De maat blijft gelijk.").arg(name), false);
	if(!frames.isEmpty())
		loadFrame(index);
}

void FrameSnedeWindow::deleteFormat()
{
	QListWidgetItem *item = formatList->currentItem();
	if(!item || jobActive)
	{
		setStatus(tr("Kies een formaat in de lijst."), true);
		return;
	}
	const QString name = item->text();
	if(confirmKind != ConfirmDeleteFormat || pendingFormatName != name)
	{
		pendingFormatName = name;
		confirmKind = ConfirmDeleteFormat;
		armTimer->start(5000);
		paintButtons();
		setStatus(tr("Formaat %1 wordt gewist. Klik nogmaals om te bevestigen.").arg(name), false);
		return;
	}
	confirmKind = ConfirmNone;
	const QString doomed = pendingFormatName;
	pendingFormatName.clear();
	armTimer->stop();
	QSettings settings;
	settings.beginGroup("framesnede-formats");
	settings.remove(doomed);
	settings.endGroup();
	if(formatNameEdit->text().trimmed() == name)
		formatNameEdit->clear();
	refreshFormats();
	setStatus(tr("Formaat %1 is gewist.").arg(name), false);
}

void FrameSnedeWindow::refreshImprintList()
{
	const int keep = imprintRow;
	QSignalBlocker block(imprintList);
	imprintList->clear();
	for(int i = 0; i < imprints.size(); ++i)
	{
		const QString text = imprints.at(i).toObject().value("text").toString().trimmed();
		imprintList->addItem(text.isEmpty()
				? tr("%1. (leeg)").arg(i + 1)
				: tr("%1. %2").arg(i + 1).arg(text));
	}
	if(keep >= 0 && keep < imprints.size())
	{
		imprintList->setCurrentRow(keep);
		imprintRow = keep;
	}
	else if(imprints.isEmpty())
	{
		imprintRow = -1;
		imprintGuard = true;
		imprintText->clear();
		imprintGuard = false;
	}
	paintButtons();
	pushStamps();
}

void FrameSnedeWindow::loadImprintRow(int row)
{
	imprintRow = row;
	imprintGuard = true;
	if(row < 0 || row >= imprints.size())
	{
		imprintText->clear();
		imprintGuard = false;
		paintButtons();
		return;
	}
	const QJsonObject item = imprints.at(row).toObject();
	imprintText->setText(item.value("text").toString());
	const int place = imprintPlace->findData(item.value("place").toString());
	imprintPlace->setCurrentIndex(place >= 0 ? place : imprintPlace->findData(QString("bottom-center")));
	const QString color = item.value("color").toString("#ffffff");
	imprintColorButton->setText(color);
	paintColorButton(imprintColorButton, color);
	imprintTransparency->setValue(item.value("transparency").toInt());
	imprintSize->setValue(qBound(8, item.value("size").toInt(36), 400));
	imprintShift->setValue(item.value("shift").toInt());
	imprintStart->setValue(qMax(1, item.value("start").toInt(1)));
	imprintEnd->setValue(qMax(1, item.value("end").toInt(1000000)));
	imprintGuard = false;
	paintButtons();
}

void FrameSnedeWindow::writeImprintRow()
{
	if(imprintGuard)
		return;
	noteEdit();
	if(imprintRow < 0 || imprintRow >= imprints.size())
	{
		if(imprints.size() >= 9)
			return;
		imprints.append(blankImprint());
		imprintRow = imprints.size() - 1;
		QSignalBlocker block(imprintList);
		imprintList->addItem(tr("%1. (leeg)").arg(imprintRow + 1));
		imprintList->setCurrentRow(imprintRow);
		paintButtons();
	}
	QJsonObject item = imprints.at(imprintRow).toObject();
	item.insert("text", imprintText->text());
	item.insert("place", imprintPlace->currentData().toString());
	item.insert("color", imprintColorButton->text());
	item.insert("transparency", imprintTransparency->value());
	item.insert("size", imprintSize->value());
	item.insert("shift", imprintShift->value());
	item.insert("start", imprintStart->value());
	item.insert("end", imprintEnd->value());
	imprints.replace(imprintRow, item);
	const QString text = imprintText->text().trimmed();
	if(QListWidgetItem *row = imprintList->item(imprintRow))
	{
		row->setText(text.isEmpty()
				? tr("%1. (leeg)").arg(imprintRow + 1)
				: tr("%1. %2").arg(imprintRow + 1).arg(text));
	}
	pushStamps();
}

void FrameSnedeWindow::applyHolePad()
{
	const bool measured = realPerf && !rawPerf.isNull();
	const bool manual = !measured && haveManual && !rawManual.isNull();
	if(!measured && !manual)
	{
		anchorX = 0;
		anchorY = 0;
		perfRect = QRect();
		secondRect = QRect();
		leftInner = -1;
		rightInner = -1;
		return;
	}
	const QRect raw = measured ? rawPerf : rawManual;
	const QString side = measured ? perfSide : manualSide;
	int left = padLeft;
	int top = padTop;
	int right = padRight;
	int bottom = padBottom;
	if(raw.width() + left + right < 8)
	{
		const int overflow = 8 - (raw.width() + left + right);
		if(qAbs(right) >= qAbs(left))
			right += overflow;
		else
			left += overflow;
	}
	if(raw.height() + top + bottom < 8)
	{
		const int overflow = 8 - (raw.height() + top + bottom);
		if(qAbs(bottom) >= qAbs(top))
			bottom += overflow;
		else
			top += overflow;
	}
	padLeft = left;
	padTop = top;
	padRight = right;
	padBottom = bottom;
	int x1 = raw.x() - left;
	int y1 = raw.y() - top;
	int x2 = raw.x() + raw.width() + right;
	int y2 = raw.y() + raw.height() + bottom;
	if(fullW > 0 && fullH > 0)
	{
		const int limitX = qMax(0, fullW - 2);
		const int limitY = qMax(0, fullH - 2);
		x1 = qBound(0, x1, limitX);
		y1 = qBound(0, y1, limitY);
		x2 = qBound(x1 + 1, x2, qMax(1, fullW));
		y2 = qBound(y1 + 1, y2, qMax(1, fullH));
		if(x2 - x1 < 4)
			x2 = qMin(qMax(1, fullW), x1 + 4);
		if(y2 - y1 < 4)
			y2 = qMin(qMax(1, fullH), y1 + 4);
	}
	padLeft = raw.x() - x1;
	padTop = raw.y() - y1;
	padRight = x2 - (raw.x() + raw.width());
	padBottom = y2 - (raw.y() + raw.height());
	const QRect shown(x1, y1, x2 - x1, y2 - y1);
	if(measured)
		perfRect = shown;
	else
		manualRect = shown;
	if(side == QLatin1String("left"))
	{
		anchorX = x2;
		anchorY = y1;
	}
	else if(side == QLatin1String("right"))
	{
		anchorX = x1;
		anchorY = y1;
	}
	else if(side == QLatin1String("top"))
	{
		anchorX = x1;
		anchorY = y2;
	}
	else
	{
		anchorX = x1;
		anchorY = y1;
	}
	leftInner = -1;
	rightInner = -1;
	if(side == QLatin1String("left"))
		leftInner = anchorX;
	else if(side == QLatin1String("right"))
		rightInner = anchorX;
	if(!rawOpposite.isNull() && (side == QLatin1String("left") || side == QLatin1String("right")))
	{
		const int otherX1 = rawOpposite.x() - padLeft;
		const int otherX2 = rawOpposite.x() + rawOpposite.width() + padRight;
		if(side == QLatin1String("left"))
			rightInner = otherX1;
		else
			leftInner = otherX2;
	}
	secondRect = QRect();
	if(secondOn && !rawSecond.isNull() && rawSecond.width() >= 4 && rawSecond.height() >= 4)
	{
		int x1 = rawSecond.x() - secondPadLeft;
		int y1 = rawSecond.y() - secondPadTop;
		int x2 = rawSecond.x() + rawSecond.width() + secondPadRight;
		int y2 = rawSecond.y() + rawSecond.height() + secondPadBottom;
		if(fullW > 0 && fullH > 0)
		{
			x1 = qBound(0, x1, qMax(0, fullW - 2));
			y1 = qBound(0, y1, qMax(0, fullH - 2));
			x2 = qBound(x1 + 1, x2, qMax(1, fullW));
			y2 = qBound(y1 + 1, y2, qMax(1, fullH));
		}
		if(x2 - x1 >= 4 && y2 - y1 >= 4)
		{
			secondRect = QRect(x1, y1, x2 - x1, y2 - y1);
			if(secondFoundSide == QLatin1String("left"))
				leftInner = x2;
			else if(secondFoundSide == QLatin1String("right"))
				rightInner = x1;
		}
	}
}

void FrameSnedeWindow::placeSecondHole(int x, int y, int w, int h)
{
	if(!secondOn || rawSecond.isNull() || w < 8 || h < 8)
		return;
	if(!editGesture && !historyNoted)
		rememberEdit();
	secondPadLeft = rawSecond.x() - x;
	secondPadRight = (x + w) - (rawSecond.x() + rawSecond.width());
	secondPadTop = rawSecond.y() - y;
	secondPadBottom = (y + h) - (rawSecond.y() + rawSecond.height());
	applyHolePad();
	syncView();
}

void FrameSnedeWindow::placeHole(int x, int y, int w, int h)
{
	const bool measured = realPerf && !rawPerf.isNull();
	const QRect raw = measured ? rawPerf : rawManual;
	if(raw.isNull() || w < 8 || h < 8)
		return;
	if(!editGesture && !historyNoted)
		rememberEdit();
	historyNoted = true;
	if(!measured)
		manualWindow = true;
	padLeft = raw.x() - x;
	padRight = (x + w) - (raw.x() + raw.width());
	padTop = raw.y() - y;
	padBottom = (y + h) - (raw.y() + raw.height());
	applyHolePad();
	tieCropToHole();
	noteFaultEdit();
	syncView();
	historyNoted = false;
	if(!measured)
	{
		const QString edge = nearestSide(QRect(x, y, w, h));
		if(!edge.isEmpty() && edge != manualSide && sideBox)
		{
			pendingManual = QRect(x, y, w, h);
			const int found = sideBox->findData(edge);
			if(found >= 0)
			{
				QSignalBlocker block(sideBox);
				sideBox->setCurrentIndex(found);
				heldSide = edge;
			}
			manualSide = edge;
			if(!frames.isEmpty())
				loadFrame(index);
		}
	}
}

void FrameSnedeWindow::tieCropToHole()
{
	if(!(realPerf || haveManual))
		return;
	if(!anchorModeHole && haveOffsets)
	{
		offLeft -= anchorX;
		offRight -= anchorX;
		offTop -= anchorY;
		offBottom -= anchorY;
		fallback = false;
	}
	anchorModeHole = true;
}

void FrameSnedeWindow::setPairEnabled(bool on)
{
	if(!on)
	{
		clearPair(true);
		setStatus(tr("De tweede referentie staat uit. Het kader hangt weer aan één perforatie."), false);
		return;
	}
	if(!cropLocked)
	{
		QSignalBlocker block(lockBox);
		lockBox->setChecked(true);
		cropLocked = true;
	}
	if(!capturePair())
	{
		pairPending = true;
		if(!frames.isEmpty())
			loadFrame(index);
		return;
	}
	pairOn = true;
	setStatus(tr("De twee perforaties en de lijnen zitten aan elkaar vast. Lukt het ene gat niet, dan geldt het andere."), false);
	syncView();
	paintButtons();
	if(!frames.isEmpty())
		loadFrame(index);
}

void FrameSnedeWindow::partnerAnchor(const QRect &hole, const QString &side, int &ax, int &ay) const
{
	if(side == QLatin1String("left"))
	{
		ax = hole.x() + hole.width();
		ay = hole.y();
	}
	else if(side == QLatin1String("right"))
	{
		ax = hole.x();
		ay = hole.y();
	}
	else if(side == QLatin1String("top"))
	{
		ax = hole.x();
		ay = hole.y() + hole.height();
	}
	else
	{
		ax = hole.x();
		ay = hole.y();
	}
}

void FrameSnedeWindow::rememberPartner(const QJsonObject &partner)
{
	if(!partner.contains("anchor_x") && !partner.contains("x"))
		return;
	partnerAx = partner.value("anchor_x").toInt();
	partnerAy = partner.value("anchor_y").toInt();
	partnerHole = QRect(
			partner.value("x").toInt(),
			partner.value("y").toInt(),
			partner.value("width").toInt(),
			partner.value("height").toInt());
	havePartner = partnerHole.width() >= 4 && partnerHole.height() >= 4;
	if(!havePartner && partner.contains("anchor_x"))
		havePartner = true;
}

bool FrameSnedeWindow::capturePair()
{
	const bool measured = realPerf && !rawPerf.isNull();
	const QRect hole = measured ? perfRect : manualRect;
	const QString side = measured ? perfSide : manualSide;
	if(hole.width() < 4 || hole.height() < 4 || side.isEmpty() || !havePartner || fullW < 1 || fullH < 1)
		return false;
	int partnerX = partnerAx;
	int partnerY = partnerAy;
	if(partnerHole.width() >= 4 && partnerHole.height() >= 4)
		partnerAnchor(partnerHole, side, partnerX, partnerY);
	if(qAbs(partnerX - anchorX) < 4 && qAbs(partnerY - anchorY) < 4)
		return false;
	if(!partnerInCorrectPlace())
		return false;
	pairDx = partnerX - anchorX;
	pairDy = partnerY - anchorY;
	pairPx = double(anchorX) / double(fullW);
	pairPy = double(anchorY) / double(fullH);
	pairPw = hole.width();
	pairPh = hole.height();
	pairPartnerW = partnerHole.width() >= 8 ? partnerHole.width() : hole.width();
	pairPartnerH = partnerHole.height() >= 8 ? partnerHole.height() : hole.height();
	pairManual = false;
	pairSide = side;
	if(pairSlider)
		pairSens = pairSlider->value();
	return true;
}

int FrameSnedeWindow::formatPitchPixels() const
{
	const bool measured = realPerf && !rawPerf.isNull();
	const QRect raw = measured ? rawPerf : rawManual;
	const QString side = measured ? perfSide : manualSide;
	if(raw.width() < 4 || raw.height() < 4)
		return 0;
	const bool vertical = side != QLatin1String("top") && side != QLatin1String("bottom");
	const int along = vertical ? raw.height() : raw.width();
	const int across = vertical ? raw.width() : raw.height();
	double pitchMm = 7.620;
	double holeMm = 1.270;
	if(filmFormat == QLatin1String("8mm"))
	{
		pitchMm = 3.810;
		holeMm = 1.270;
	}
	else if(filmFormat == QLatin1String("super8"))
	{
		pitchMm = 4.234;
		holeMm = 1.143;
	}
	else if(filmFormat == QLatin1String("35mm") || filmFormat == QLatin1String("70mm"))
	{
		pitchMm = 4.750;
		holeMm = 1.981;
		if(across > 0)
		{
			const double ratio = double(along) / double(across);
			if(qAbs(ratio - (1.854 / 2.794)) < qAbs(ratio - (1.981 / 2.794)))
				holeMm = 1.854;
		}
	}
	if(holeMm <= 0.0 || along < 4)
		return 0;
	return qMax(8, qRound(along * pitchMm / holeMm));
}

bool FrameSnedeWindow::partnerInCorrectPlace() const
{
	if(!havePartner || partnerHole.width() < 4 || partnerHole.height() < 4)
		return false;
	const bool measured = realPerf && !perfRect.isNull();
	const QRect hole = measured ? perfRect : manualRect;
	const QString side = measured ? perfSide : manualSide;
	if(hole.width() < 4 || hole.height() < 4 || side.isEmpty())
		return false;
	int partnerX = partnerAx;
	int partnerY = partnerAy;
	partnerAnchor(partnerHole, side, partnerX, partnerY);
	const int pitch = formatPitchPixels();
	if(pitch < 8)
		return false;
	const bool vertical = side == QLatin1String("left") || side == QLatin1String("right");
	const int along = vertical ? qAbs(partnerY - anchorY) : qAbs(partnerX - anchorX);
	const int across = vertical ? qAbs(partnerX - anchorX) : qAbs(partnerY - anchorY);
	const int acrossLimit = qMax(8, (vertical ? hole.width() : hole.height()) / 5);
	if(across > acrossLimit)
		return false;
	return qAbs(along - pitch) <= qMax(8, pitch / 4);
}

bool FrameSnedeWindow::lockFormatPair()
{
	const bool measured = realPerf && !perfRect.isNull();
	const QRect hole = measured ? perfRect : manualRect;
	const QString side = measured ? perfSide : manualSide;
	const int pitch = formatPitchPixels();
	if(hole.width() < 8 || hole.height() < 8 || side.isEmpty() || pitch < 8)
		return false;
	QRect placed(hole);
	if(side == QLatin1String("left") || side == QLatin1String("right"))
	{
		if(hole.y() - pitch >= 0)
			placed.moveTop(hole.y() - pitch);
		else
			placed.moveTop(hole.y() + pitch);
	}
	else if(hole.x() - pitch >= 0)
		placed.moveLeft(hole.x() - pitch);
	else
		placed.moveLeft(hole.x() + pitch);
	if(fullW > 0 && fullH > 0)
		placed = placed.intersected(QRect(0, 0, fullW, fullH));
	if(placed.width() < 8 || placed.height() < 8)
		return false;
	if(side == QLatin1String("left"))
		placed.moveRight(hole.x() + hole.width() - 1);
	else if(side == QLatin1String("right"))
		placed.moveLeft(hole.x());
	else if(side == QLatin1String("top"))
		placed.moveBottom(hole.y() + hole.height() - 1);
	else
		placed.moveTop(hole.y());
	if(!lockPairFromRect(placed))
		return false;
	pairManual = false;
	pairPlacing = false;
	pairPlaceRect = QRect();
	return true;
}

void FrameSnedeWindow::beginPairPlacement()
{
	const bool measured = realPerf && !perfRect.isNull();
	const QRect hole = measured ? perfRect : manualRect;
	const QString side = measured ? perfSide : manualSide;
	pairOn = false;
	pairPlacing = false;
	pairPlaceRect = QRect();
	if(hole.width() < 8 || hole.height() < 8 || side.isEmpty())
	{
		if(pairBox)
		{
			QSignalBlocker block(pairBox);
			pairBox->setChecked(false);
		}
		setStatus(tr("Er is geen tweede perforatie op dit frame om vast te zetten."), true);
		return;
	}
	int pitch = formatPitchPixels();
	if(pitch < 8)
		pitch = qMax(8, qRound((side == QLatin1String("left") || side == QLatin1String("right")
				? hole.height() : hole.width()) * 7.620 / 1.270));
	QRect placed(hole);
	if(side == QLatin1String("left") || side == QLatin1String("right"))
	{
		if(hole.y() - pitch >= 0)
			placed.moveTop(hole.y() - pitch);
		else
			placed.moveTop(qMin(qMax(0, fullH - hole.height()), hole.y() + pitch));
	}
	else if(hole.x() - pitch >= 0)
		placed.moveLeft(hole.x() - pitch);
	else
		placed.moveLeft(qMin(qMax(0, fullW - hole.width()), hole.x() + pitch));
	if(fullW > 0 && fullH > 0)
		placed = placed.intersected(QRect(0, 0, fullW, fullH));
	if(placed.width() < 8 || placed.height() < 8)
	{
		if(pairBox)
		{
			QSignalBlocker block(pairBox);
			pairBox->setChecked(false);
		}
		setStatus(tr("Er is geen tweede perforatie op dit frame om vast te zetten."), true);
		return;
	}
	pairPlacing = true;
	pairPlaceRect = placed;
	if(pairBox)
	{
		QSignalBlocker block(pairBox);
		pairBox->setChecked(true);
	}
	setStatus(tr("Sleep of vergroot het gestreepte vlak tot het het bovenste perforatiegat dekt. Laat los om de afstand vast te zetten."), false);
	syncView();
	paintButtons();
}

bool FrameSnedeWindow::lockPairFromRect(const QRect &partner)
{
	const bool measured = realPerf && !perfRect.isNull();
	const QRect hole = measured ? perfRect : manualRect;
	const QString side = measured ? perfSide : manualSide;
	if(partner.width() < 8 || partner.height() < 8 || hole.width() < 4 || hole.height() < 4
			|| side.isEmpty() || fullW < 1 || fullH < 1)
		return false;
	int partnerX = 0;
	int partnerY = 0;
	partnerAnchor(partner, side, partnerX, partnerY);
	if(qAbs(partnerX - anchorX) < 4 && qAbs(partnerY - anchorY) < 4)
		return false;
	pairDx = partnerX - anchorX;
	pairDy = partnerY - anchorY;
	pairPx = double(anchorX) / double(fullW);
	pairPy = double(anchorY) / double(fullH);
	pairPw = hole.width();
	pairPh = hole.height();
	pairPartnerW = partner.width();
	pairPartnerH = partner.height();
	pairSide = side;
	if(pairSlider)
		pairSens = pairSlider->value();
	return true;
}

void FrameSnedeWindow::placePartnerHole(int x, int y, int w, int h)
{
	if((!pairPlacing && !pairOn) || w < 8 || h < 8)
		return;
	const QRect placed(x, y, w, h);
	if(!lockPairFromRect(placed))
	{
		setStatus(tr("Zet het gestreepte vlak op het andere perforatiegat."), true);
		syncView();
		return;
	}
	pairPlacing = false;
	pairPlaceRect = QRect();
	pairOn = true;
	pairManual = true;
	setStatus(tr("Het gestreepte vlak is bijgesteld. Sleep of vergroot het tot het perforatiegat gedekt is."), false);
	syncView();
	paintButtons();
	if(!frames.isEmpty())
		loadFrame(index);
}

void FrameSnedeWindow::clearPair(bool reload)
{
	pairOn = false;
	pairPlacing = false;
	pairPlaceRect = QRect();
	pairDx = 0;
	pairDy = 0;
	pairPx = 0.0;
	pairPy = 0.0;
	pairPw = 0;
	pairPh = 0;
	pairPartnerW = 0;
	pairPartnerH = 0;
	pairManual = false;
	pairSide.clear();
	if(pairBox)
	{
		QSignalBlocker block(pairBox);
		pairBox->setChecked(false);
	}
	syncView();
	paintButtons();
	if(reload && !frames.isEmpty())
		loadFrame(index);
}

QRect FrameSnedeWindow::partnerRect() const
{
	if(pairPlacing)
		return pairPlaceRect;
	if(!pairOn || !cropLocked)
		return QRect();
	const bool measured = realPerf && !perfRect.isNull();
	const bool placed = !measured && haveManual && !manualRect.isNull();
	if(!measured && !placed)
		return QRect();
	const QRect hole = measured ? perfRect : manualRect;
	QString side = pairSide;
	if(side.isEmpty())
		side = measured ? perfSide : manualSide;
	if(hole.width() < 4 || hole.height() < 4)
		return QRect();
	const int storedX = anchorX + pairDx;
	const int storedY = anchorY + pairDy;
	if(!pairManual && havePartner && partnerHole.width() >= 8 && partnerHole.height() >= 8)
	{
		int foundX = 0;
		int foundY = 0;
		partnerAnchor(partnerHole, side, foundX, foundY);
		if(qAbs(foundX - storedX) <= 12 && qAbs(foundY - storedY) <= 12)
			return partnerHole;
	}
	const int w = pairPartnerW >= 8 ? pairPartnerW : hole.width();
	const int h = pairPartnerH >= 8 ? pairPartnerH : hole.height();
	int x = storedX;
	int y = storedY;
	if(side == QLatin1String("left"))
		x -= w;
	else if(side == QLatin1String("top"))
		y -= h;
	return QRect(x, y, w, h);
}

void FrameSnedeWindow::refreshPairVector()
{
	if(!pairOn || !cropLocked || !havePartner || pairSide.isEmpty())
		return;
	if(partnerHole.width() < 4 || partnerHole.height() < 4)
		return;
	const bool measured = realPerf && !perfRect.isNull();
	const QRect hole = measured ? perfRect : manualRect;
	const QString side = measured ? perfSide : manualSide;
	if(hole.width() < 4 || hole.height() < 4 || side != pairSide)
		return;
	int partnerX = 0;
	int partnerY = 0;
	partnerAnchor(partnerHole, pairSide, partnerX, partnerY);
	const int storedX = anchorX + pairDx;
	const int storedY = anchorY + pairDy;
	const int deltaX = partnerX - storedX;
	const int deltaY = partnerY - storedY;
	const bool vertical = pairSide == QLatin1String("left") || pairSide == QLatin1String("right");
	const int along = vertical ? hole.height() : hole.width();
	const int slip = vertical ? deltaY : deltaX;
	const int across = vertical ? deltaX : deltaY;
	if(along < 8 || qAbs(across) > qMax(12, along / 3))
		return;
	if(qAbs(qAbs(slip) - along) > qMax(12, along / 3))
		return;
	pairDx = partnerX - anchorX;
	pairDy = partnerY - anchorY;
}

QString FrameSnedeWindow::holeQuery() const
{
	const bool measured = realPerf && !perfRect.isNull();
	const QRect hole = measured ? perfRect : manualRect;
	if(hole.width() < 8 || hole.height() < 8)
		return QString();
	QString query = QString("&hx=%1&hy=%2&hw=%3&hh=%4")
			.arg(hole.x())
			.arg(hole.y())
			.arg(hole.width())
			.arg(hole.height());
	if(!realPerf && haveManual)
		query += QString("&manual=1");
	return query;
}

QString FrameSnedeWindow::nearestSide(const QRect &hole) const
{
	if(fullW < 1 || fullH < 1 || hole.width() < 4 || hole.height() < 4)
		return QString();
	const int centerX = hole.x() + hole.width() / 2;
	const int centerY = hole.y() + hole.height() / 2;
	const int left = centerX;
	const int right = fullW - centerX;
	const int top = centerY;
	const int bottom = fullH - centerY;
	int best = left;
	QString side = QString("left");
	if(right < best)
	{
		best = right;
		side = QString("right");
	}
	if(top < best)
	{
		best = top;
		side = QString("top");
	}
	if(bottom < best)
		side = QString("bottom");
	return side;
}

QString FrameSnedeWindow::secondQuery() const
{
	if(!secondOn || !secondSideBox)
		return QString();
	const QString side = secondSideBox->currentData().toString();
	if(side.isEmpty())
		return QString();
	return QString("&second=") + side;
}

QString FrameSnedeWindow::pairQuery() const
{
	if(!pairOn || !cropLocked || pairSide.isEmpty())
		return QString();
	return QString("&pair=1&pdx=%1&pdy=%2&px=%3&py=%4&pw=%5&ph=%6&pside=%7&psens=%8")
			.arg(pairDx)
			.arg(pairDy)
			.arg(QString::number(pairPx, 'f', 6))
			.arg(QString::number(pairPy, 'f', 6))
			.arg(pairPw)
			.arg(pairPh)
			.arg(pairSide)
			.arg(pairSens);
}

QJsonObject FrameSnedeWindow::pairObject() const
{
	QJsonObject pair;
	pair.insert("enabled", true);
	pair.insert("sensitivity", pairSens);
	pair.insert("dx", pairDx);
	pair.insert("dy", pairDy);
	pair.insert("primary_x", pairPx);
	pair.insert("primary_y", pairPy);
	pair.insert("primary_w", pairPw);
	pair.insert("primary_h", pairPh);
	pair.insert("partner_w", pairPartnerW);
	pair.insert("partner_h", pairPartnerH);
	pair.insert("manual", pairManual);
	pair.insert("side", pairSide);
	return pair;
}

void FrameSnedeWindow::toggleDrawFrame()
{
	if(jobActive || frames.isEmpty())
	{
		setStatus(tr("Open eerst een bronmap."), true);
		return;
	}
	drawFrameMode = !drawFrameMode;
	if(drawFrameMode)
	{
		repairMode = false;
		spotMode = false;
	}
	setStatus(drawFrameMode
			? tr("Sleep een rechthoek om het beeld. Die rechthoek wordt het kader.")
			: tr("Het kader blijft staan."), false);
	syncView();
	paintButtons();
}

void FrameSnedeWindow::setFrameRect(int x0, int y0, int x1, int y1)
{
	if(!editGesture)
		rememberEdit();
	historyNoted = true;
	drawFrameMode = false;
	if(realPerf || haveManual)
	{
		applyHolePad();
		anchorModeHole = true;
	}
	const bool tied = anchorModeHole && (realPerf || haveManual);
	const int ax = tied ? anchorX : 0;
	const int ay = tied ? anchorY : 0;
	const int left = qMin(x0, x1) - ax;
	const int right = qMax(x0, x1) - ax;
	const int top = qMin(y0, y1) - ay;
	const int bottom = qMax(y0, y1) - ay;
	if(right - left < 8 || bottom - top < 8)
	{
		setStatus(tr("Teken een grotere rechthoek om het beeld."), true);
		syncView();
		paintButtons();
		historyNoted = false;
		return;
	}
	fallback = false;
	applyOffsets(left, right, top, bottom, true);
	historyNoted = false;
	if(refW == 0)
	{
		refW = fullW;
		refH = fullH;
	}
	setStatus(tr("Het kader volgt de getekende rechthoek. Verschuif het groene venster om het op de perforatie te zetten."), false);
	paintButtons();
}

void FrameSnedeWindow::toggleSpot()
{
	if(jobActive || frames.isEmpty())
	{
		setStatus(tr("Open eerst een bronmap."), true);
		return;
	}
	spotMode = !spotMode;
	if(spotMode)
	{
		repairMode = false;
		repairStep = 0;
		drawFrameMode = false;
	}
	setStatus(spotMode
			? tr("Sleep een rechthoek op de plaats die gevuld moet worden.")
			: tr("Het vulvlak blijft staan."), false);
	syncView();
	paintButtons();
}

void FrameSnedeWindow::clearSpots()
{
	rememberEdit();
	spotMode = false;
	spotPatches = QJsonArray();
	syncView();
	paintButtons();
	setStatus(tr("Het vulvlak is gewist."), false);
}

void FrameSnedeWindow::setSpotRect(int x0, int y0, int x1, int y1)
{
	if(!haveOffsets)
	{
		setStatus(tr("Zet eerst het kader. Het vulvlak komt in dat kader."), true);
		return;
	}
	const bool tied = anchorModeHole && (realPerf || haveManual);
	const int ax = tied ? anchorX : 0;
	const int ay = tied ? anchorY : 0;
	const int cropLeft = ax + offLeft;
	const int cropTop = ay + offTop;
	const int cropRight = ax + offRight;
	const int cropBottom = ay + offBottom;
	int left = qBound(cropLeft, qMin(x0, x1), cropRight);
	int right = qBound(cropLeft, qMax(x0, x1), cropRight);
	int top = qBound(cropTop, qMin(y0, y1), cropBottom);
	int bottom = qBound(cropTop, qMax(y0, y1), cropBottom);
	if(right - left < 4 || bottom - top < 4)
	{
		setStatus(tr("Teken een grotere rechthoek over het stuk dat weg moet."), true);
		return;
	}
	if(spotPatches.size() >= 8)
	{
		setStatus(tr("Er staan al acht vulvlakken. Wis het vulvlak om opnieuw te beginnen."), true);
		return;
	}
	if(!editGesture)
		rememberEdit();
	QJsonObject spot;
	spot.insert("left", left - ax);
	spot.insert("right", right - ax);
	spot.insert("top", top - ay);
	spot.insert("bottom", bottom - ay);
	spotPatches.append(spot);
	syncView();
	paintButtons();
	setStatus(tr("Het vulvlak wordt gevuld met het beeld ernaast, binnen het vulbereik."), false);
}

void FrameSnedeWindow::toggleRepair()
{
	if(jobActive || frames.isEmpty())
	{
		setStatus(tr("Open eerst een bronmap."), true);
		return;
	}
	repairMode = !repairMode;
	repairStep = repairMode ? 1 : 0;
	if(repairMode)
	{
		drawFrameMode = false;
		spotMode = false;
	}
	setStatus(repairMode
			? tr("Sleep de grootte van het herstelvak in een hoek van het kader.")
			: tr("Het herstelvak blijft staan."), false);
	syncView();
	paintButtons();
}

void FrameSnedeWindow::clearRepair()
{
	rememberEdit();
	haveRepair = false;
	repairMode = false;
	repairStep = 0;
	repairPatches = QJsonArray();
	syncView();
	paintButtons();
	setStatus(tr("Het herstelvak is gewist."), false);
}

QJsonObject FrameSnedeWindow::repairObject() const
{
	QJsonObject repair;
	repair.insert("feather", repairFeather);
	repair.insert("patches", repairPatches);
	repair.insert("spots", spotPatches);
	repair.insert("spot_feather", spotFeather);
	repair.insert("spot_from", spotFromSpin ? spotFromSpin->value() : 1);
	repair.insert("spot_to", spotToSpin ? spotToSpin->value() : 1);
	repair.insert("fill_perforation", fillOn);
	const auto putSource = [&repair](const char *key, bool set, const QRect &rect) {
		if(!set)
			return;
		QJsonObject source;
		source.insert("left", rect.left());
		source.insert("top", rect.top());
		source.insert("right", rect.right() + 1);
		source.insert("bottom", rect.bottom() + 1);
		repair.insert(QString::fromLatin1(key), source);
	};
	putSource("fill_left_top", fillLeftTopSet, fillLeftTop);
	putSource("fill_left_bottom", fillLeftBottomSet, fillLeftBottom);
	putSource("fill_right_top", fillRightTopSet, fillRightTop);
	putSource("fill_right_bottom", fillRightBottomSet, fillRightBottom);
	return repair;
}

void FrameSnedeWindow::rebuildFillHoles()
{
	fillHoleRects.clear();
	fillHoleSides.clear();
	const auto addHole = [this](QRect rect, const QString &side) {
		if(rect.width() < 2 || rect.height() < 2 || side.isEmpty())
			return;
		for(int i = 0; i < fillHoleRects.size(); ++i)
		{
			if(fillHoleRects.at(i) == rect && fillHoleSides.at(i) == side)
				return;
		}
		fillHoleRects.append(rect);
		fillHoleSides.append(side);
	};
	if(realPerf && !perfRect.isNull())
		addHole(perfRect, perfSide);
	else if(haveManual && !manualRect.isNull())
		addHole(manualRect, manualSide);
	const QString chosen = realPerf ? perfSide : manualSide;
	QString otherSide = QString("right");
	if(chosen == QLatin1String("right"))
		otherSide = QString("left");
	else if(chosen == QLatin1String("top"))
		otherSide = QString("bottom");
	else if(chosen == QLatin1String("bottom"))
		otherSide = QString("top");
	if(!rawOpposite.isNull())
	{
		QRect other = rawOpposite.adjusted(-padLeft, -padTop, padRight, padBottom);
		addHole(other, otherSide);
	}
	if(secondOn && !secondRect.isNull())
		addHole(secondRect, secondFoundSide);
	for(int i = 0; i < fillExtraHoles.size(); ++i)
	{
		const QJsonObject item = fillExtraHoles.at(i).toObject();
		QRect rect(item.value("x").toInt(), item.value("y").toInt(),
				item.value("width").toInt(), item.value("height").toInt());
		const QString side = item.value("side").toString();
		if(side == chosen)
			rect = rect.adjusted(-padLeft, -padTop, padRight, padBottom);
		else if(side == otherSide)
			rect = rect.adjusted(-padLeft, -padTop, padRight, padBottom);
		addHole(rect, side);
	}
}

void FrameSnedeWindow::toggleFillDraw()
{
	if(jobActive || frames.isEmpty())
	{
		setStatus(tr("Open eerst een bronmap."), true);
		return;
	}
	fillDrawMode = !fillDrawMode;
	fillStep = fillDrawMode ? 1 : 0;
	if(fillDrawMode)
	{
		repairMode = false;
		repairStep = 0;
		spotMode = false;
		drawFrameMode = false;
		fillOn = true;
		if(fillBox)
		{
			QSignalBlocker block(fillBox);
			fillBox->setChecked(true);
		}
		if(fillSideBox && fillSideBox->currentData().toString() == QLatin1String("auto"))
			fillCorner = QString("left-top");
		else
			fillCorner = activeFillCorner();
	}
	const QString corner = activeFillCorner();
	QString dragText = tr("Stap 1: snijd het perforatievlak uit voor links-boven.");
	if(corner == QLatin1String("left-bottom"))
		dragText = tr("Stap 1: snijd het perforatievlak uit voor links-onder.");
	else if(corner == QLatin1String("right-top"))
		dragText = tr("Stap 1: snijd het perforatievlak uit voor rechts-boven.");
	else if(corner == QLatin1String("right-bottom"))
		dragText = tr("Stap 1: snijd het perforatievlak uit voor rechts-onder.");
	setStatus(fillDrawMode ? dragText : tr("Het opvuldeel blijft staan."), false);
	syncView();
	paintButtons();
}

void FrameSnedeWindow::setFillSource(int x0, int y0, int x1, int y1)
{
	const bool tied = anchorModeHole && (realPerf || haveManual);
	const int ax = tied ? anchorX : 0;
	const int ay = tied ? anchorY : 0;
	const int left = qMin(x0, x1) - ax;
	const int right = qMax(x0, x1) - ax;
	const int top = qMin(y0, y1) - ay;
	const int bottom = qMax(y0, y1) - ay;
	if(right - left < 4 || bottom - top < 4)
	{
		setStatus(tr("Teken een groter opvuldeel."), true);
		return;
	}
	if(!editGesture)
		rememberEdit();
	const QString corner = activeFillCorner();
	const QRect source(QPoint(left, top), QPoint(right - 1, bottom - 1));
	if(corner == QLatin1String("left-bottom"))
	{
		fillLeftBottom = source;
		fillLeftBottomSet = true;
	}
	else if(corner == QLatin1String("right-top"))
	{
		fillRightTop = source;
		fillRightTopSet = true;
	}
	else if(corner == QLatin1String("right-bottom"))
	{
		fillRightBottom = source;
		fillRightBottomSet = true;
	}
	else
	{
		fillLeftTop = source;
		fillLeftTopSet = true;
	}
	fillDrawMode = true;
	fillStep = 2;
	fillCorner = corner;
	fillOn = true;
	if(fillBox)
	{
		QSignalBlocker block(fillBox);
		fillBox->setChecked(true);
	}
	syncView();
	paintButtons();
	setStatus(tr("Stap 2: plaats het vlak over de perforatie. Verslepen en de randen aanpassen mag. Stap 3: klik links om te bevestigen. Rechts gaat een stap terug."), false);
}

QString FrameSnedeWindow::activeFillCorner() const
{
	const QString chosen = fillSideBox ? fillSideBox->currentData().toString() : QString("left-top");
	if(chosen != QLatin1String("auto"))
		return chosen.isEmpty() ? QString("left-top") : chosen;
	if(fillCorner == QLatin1String("left-bottom") || fillCorner == QLatin1String("right-top")
			|| fillCorner == QLatin1String("right-bottom"))
		return fillCorner;
	return QString("left-top");
}

void FrameSnedeWindow::confirmFill()
{
	if(!fillDrawMode || fillStep < 2)
		return;
	const bool automatic = fillSideBox && fillSideBox->currentData().toString() == QLatin1String("auto");
	const QString corner = activeFillCorner();
	QString next;
	if(automatic && corner == QLatin1String("left-top"))
		next = QString("left-bottom");
	else if(automatic && corner == QLatin1String("left-bottom"))
		next = QString("right-top");
	else if(automatic && corner == QLatin1String("right-top"))
		next = QString("right-bottom");
	if(next.isEmpty())
	{
		fillDrawMode = false;
		fillStep = 0;
		syncView();
		paintButtons();
		setStatus(tr("De perforatievlakken staan vast."), false);
		return;
	}
	fillCorner = next;
	fillStep = 1;
	syncView();
	paintButtons();
	QString dragText = tr("Stap 1: snijd het perforatievlak uit voor links-onder.");
	if(next == QLatin1String("right-top"))
		dragText = tr("Stap 1: snijd het perforatievlak uit voor rechts-boven.");
	else if(next == QLatin1String("right-bottom"))
		dragText = tr("Stap 1: snijd het perforatievlak uit voor rechts-onder.");
	setStatus(dragText, false);
}

void FrameSnedeWindow::backFill()
{
	if(!fillDrawMode)
		return;
	if(fillStep >= 2)
	{
		fillStep = 1;
		syncView();
		paintButtons();
		setStatus(tr("Stap 1: snijd het perforatievlak opnieuw uit. Rechts gaat nog een stap terug."), false);
		return;
	}
	const bool automatic = fillSideBox && fillSideBox->currentData().toString() == QLatin1String("auto");
	const QString corner = activeFillCorner();
	QString previous;
	if(automatic && corner == QLatin1String("right-bottom"))
		previous = QString("right-top");
	else if(automatic && corner == QLatin1String("right-top"))
		previous = QString("left-bottom");
	else if(automatic && corner == QLatin1String("left-bottom"))
		previous = QString("left-top");
	if(previous.isEmpty())
	{
		fillDrawMode = false;
		fillStep = 0;
		syncView();
		paintButtons();
		setStatus(tr("Het opvuldeel blijft staan."), false);
		return;
	}
	fillCorner = previous;
	fillStep = 2;
	syncView();
	paintButtons();
	setStatus(tr("Stap 2: plaats het vlak over de perforatie. Verslepen en de randen aanpassen mag. Stap 3: klik links om te bevestigen. Rechts gaat een stap terug."), false);
}

void FrameSnedeWindow::clearFillSource()
{
	rememberEdit();
	const QString corner = activeFillCorner();
	if(corner == QLatin1String("left-bottom"))
		fillLeftBottomSet = false;
	else if(corner == QLatin1String("right-top"))
		fillRightTopSet = false;
	else if(corner == QLatin1String("right-bottom"))
		fillRightBottomSet = false;
	else
		fillLeftTopSet = false;
	fillDrawMode = false;
	fillStep = 0;
	syncView();
	paintButtons();
	setStatus(tr("Het opvuldeel is gewist. De perforatie gebruikt weer een stuk van dezelfde grootte ernaast."), false);
}

void FrameSnedeWindow::adjustFillSource(const QString &corner, int x0, int y0, int x1, int y1)
{
	const bool tied = anchorModeHole && (realPerf || haveManual);
	const int ax = tied ? anchorX : 0;
	const int ay = tied ? anchorY : 0;
	const int left = qMin(x0, x1) - ax;
	const int right = qMax(x0, x1) - ax;
	const int top = qMin(y0, y1) - ay;
	const int bottom = qMax(y0, y1) - ay;
	if(right - left < 4 || bottom - top < 4)
		return;
	if(!editGesture)
		rememberEdit();
	const QRect source(QPoint(left, top), QPoint(right - 1, bottom - 1));
	if(corner == QLatin1String("left-bottom"))
	{
		fillLeftBottom = source;
		fillLeftBottomSet = true;
	}
	else if(corner == QLatin1String("right-top"))
	{
		fillRightTop = source;
		fillRightTopSet = true;
	}
	else if(corner == QLatin1String("right-bottom"))
	{
		fillRightBottom = source;
		fillRightBottomSet = true;
	}
	else
	{
		fillLeftTop = source;
		fillLeftTopSet = true;
	}
	syncView();
	setStatus(tr("Het opvuldeel is verplaatst of van grootte veranderd."), false);
}

void FrameSnedeWindow::adjustSpot(int spotIndex, int x0, int y0, int x1, int y1)
{
	if(spotIndex < 0 || spotIndex >= spotPatches.size())
		return;
	const bool tied = anchorModeHole && (realPerf || haveManual);
	const int ax = tied ? anchorX : 0;
	const int ay = tied ? anchorY : 0;
	const int left = qMin(x0, x1) - ax;
	const int right = qMax(x0, x1) - ax;
	const int top = qMin(y0, y1) - ay;
	const int bottom = qMax(y0, y1) - ay;
	if(right - left < 4 || bottom - top < 4)
		return;
	if(!editGesture)
		rememberEdit();
	QJsonObject spot = spotPatches.at(spotIndex).toObject();
	spot.insert("left", left);
	spot.insert("right", right);
	spot.insert("top", top);
	spot.insert("bottom", bottom);
	spotPatches.replace(spotIndex, spot);
	syncView();
	setStatus(tr("Het vulvlak is verplaatst of van grootte veranderd."), false);
}

void FrameSnedeWindow::takeFrameOrder(const QJsonObject &result)
{
	const QJsonArray order = result.value("order").toArray();
	sequenceNames.clear();
	if(order.isEmpty())
	{
		sequenceNames = frames;
		return;
	}
	for(int i = 0; i < order.size(); ++i)
		sequenceNames.append(order.at(i).toString());
}

QString FrameSnedeWindow::neighborName(const QString &name, int direction) const
{
	const QStringList &order = sequenceNames.isEmpty() ? frames : sequenceNames;
	const int pos = order.indexOf(name);
	const int next = pos + direction;
	if(pos < 0 || next < 0 || next >= order.size())
		return QString();
	return order.at(next);
}

int FrameSnedeWindow::remainingIndex(const QString &name, int direction) const
{
	const QStringList &order = sequenceNames.isEmpty() ? frames : sequenceNames;
	const int pos = order.indexOf(name);
	if(pos < 0 || direction == 0)
		return -1;
	for(int i = pos + direction; i >= 0 && i < order.size(); i += direction)
	{
		const int found = frames.indexOf(order.at(i));
		if(found < 0)
			continue;
		if(skippedOnly && !faults.contains(order.at(i)))
			continue;
		return found;
	}
	return -1;
}

void FrameSnedeWindow::toggleClone(const QString &which)
{
	if(jobActive || (frames.isEmpty() && !holdingFix))
	{
		setStatus(tr("Open eerst een bronmap."), true);
		return;
	}
	if(cloneFrom == which)
		cloneFrom.clear();
	else
		cloneFrom = which;
	if(!cloneFrom.isEmpty())
	{
		repairMode = false;
		spotMode = false;
		fillDrawMode = false;
		drawFrameMode = false;
		const QString target = holdingFix && !cloneTarget.isEmpty() ? cloneTarget : frames.value(index);
		const QString neighbor = neighborName(target, cloneFrom == QLatin1String("prev") ? -1 : 1);
		if(target.isEmpty() || neighbor.isEmpty())
		{
			cloneFrom.clear();
			setStatus(which == QLatin1String("prev")
					? tr("Er is geen vorig frame.")
					: tr("Er is geen volgend frame."), true);
			syncView();
			paintButtons();
			return;
		}
		cloneNeighbor = neighbor;
		cloneTarget = target;
	}
	setStatus(cloneFrom.isEmpty()
			? tr("Het kopiëren staat uit.")
			: tr("Sleep het vlak dat van het andere frame moet komen."), false);
	syncView();
	paintButtons();
}

void FrameSnedeWindow::addClonePatch(int x0, int y0, int x1, int y1)
{
	if(cloneFrom.isEmpty() || cloneNeighbor.isEmpty() || cloneTarget.isEmpty())
		return;
	const int left = qMin(x0, x1);
	const int right = qMax(x0, x1);
	const int top = qMin(y0, y1);
	const int bottom = qMax(y0, y1);
	if(right - left < 4 || bottom - top < 4)
	{
		setStatus(tr("Teken een groter vlak om te kopiëren."), true);
		return;
	}
	QJsonObject patch;
	patch.insert("neighbor", cloneNeighbor);
	patch.insert("left", left);
	patch.insert("top", top);
	patch.insert("right", right);
	patch.insert("bottom", bottom);
	clonePatches.append(patch);
	saveClone();
}

void FrameSnedeWindow::adjustClone(int patchIndex, int x0, int y0, int x1, int y1)
{
	if(patchIndex < 0 || patchIndex >= clonePatches.size())
		return;
	const int left = qMin(x0, x1);
	const int right = qMax(x0, x1);
	const int top = qMin(y0, y1);
	const int bottom = qMax(y0, y1);
	if(right - left < 4 || bottom - top < 4)
		return;
	QJsonObject patch = clonePatches.at(patchIndex).toObject();
	patch.insert("left", left);
	patch.insert("top", top);
	patch.insert("right", right);
	patch.insert("bottom", bottom);
	clonePatches.replace(patchIndex, patch);
	saveClone();
}

void FrameSnedeWindow::showCloneRects()
{
	QList<QRect> shown;
	for(int i = 0; i < clonePatches.size(); ++i)
	{
		const QJsonObject patch = clonePatches.at(i).toObject();
		shown.append(QRect(QPoint(patch.value("left").toInt(), patch.value("top").toInt()),
				QPoint(patch.value("right").toInt() - 1, patch.value("bottom").toInt() - 1)));
	}
	if(view)
		view->setCloneRects(shown);
}

void FrameSnedeWindow::saveClone()
{
	if(cloneTarget.isEmpty() || clonePatches.isEmpty() || inputDir.isEmpty())
		return;
	QJsonObject body;
	body.insert("name", cloneTarget);
	body.insert("patches", clonePatches);
	send("POST", "/api/frame/fix", QJsonDocument(body).toJson(QJsonDocument::Compact),
			[this](const QJsonObject &result) {
		frames.clear();
		const QJsonArray arr = result.value("frames").toArray();
		for(int i = 0; i < arr.size(); ++i)
			frames.append(arr.at(i).toString());
		takeFrameOrder(result);
		if(index >= frames.size())
			index = qMax(0, frames.size() - 1);
		noteFixLists(result);
		setStatus(result.value("message").toString(), false);
		const QString preview = result.value("preview_url").toString();
		const int token = ++loadGeneration;
		if(!preview.isEmpty())
			loadPreview(preview, token);
		holdingFix = true;
		showCloneRects();
		paintButtons();
		updateTransport();
	},
			[this](const QString &message) { setStatus(message, true); });
}

void FrameSnedeWindow::restoreFixedFrames()
{
	if(jobActive || inputDir.isEmpty())
		return;
	send("POST", "/api/frame/restore-fixed", QByteArray("{}"),
			[this](const QJsonObject &result) {
		frames.clear();
		const QJsonArray arr = result.value("frames").toArray();
		for(int i = 0; i < arr.size(); ++i)
			frames.append(arr.at(i).toString());
		takeFrameOrder(result);
		clonePatches = QJsonArray();
		cloneTarget.clear();
		cloneFrom.clear();
		holdingFix = false;
		noteFixLists(result);
		setStatus(result.value("message").toString(), false);
		if(!frames.isEmpty())
			loadFrame(qBound(0, index, frames.size() - 1));
		paintButtons();
	},
			[this](const QString &message) { setStatus(message, true); });
}

void FrameSnedeWindow::restoreDamagedFrames()
{
	if(jobActive || inputDir.isEmpty())
		return;
	send("POST", "/api/frame/restore-damaged", QByteArray("{}"),
			[this](const QJsonObject &result) {
		frames.clear();
		const QJsonArray arr = result.value("frames").toArray();
		for(int i = 0; i < arr.size(); ++i)
			frames.append(arr.at(i).toString());
		takeFrameOrder(result);
		clonePatches = QJsonArray();
		cloneTarget.clear();
		cloneFrom.clear();
		holdingFix = false;
		noteFixLists(result);
		setStatus(result.value("message").toString(), false);
		if(!frames.isEmpty())
			loadFrame(qBound(0, index, frames.size() - 1));
		paintButtons();
	},
			[this](const QString &message) { setStatus(message, true); });
}

void FrameSnedeWindow::noteFixLists(const QJsonObject &result)
{
	fixedNames.clear();
	const QJsonArray fixed = result.value("fixed").toArray();
	for(int i = 0; i < fixed.size(); ++i)
		fixedNames.append(fixed.at(i).toString());
	if(fixSummary)
		fixSummary->setText(tr("%1 herstelde frames, %2 beschadigde frames.")
				.arg(fixedNames.size())
				.arg(result.value("damaged").toArray().size()));
}

void FrameSnedeWindow::cropFixedFrames()
{
	if(jobActive)
		return;
	if(fixedNames.isEmpty())
	{
		setStatus(tr("Er zijn geen herstelde frames om uit te snijden."), true);
		return;
	}
	if(outputDir.trimmed().isEmpty())
	{
		setStatus(tr("Kies een doelmap."), true);
		return;
	}
	if(QDir(outputDir).absolutePath() == QDir(inputDir).absolutePath())
	{
		setStatus(tr("De doelmap moet een andere map zijn dan de bronmap."), true);
		return;
	}
	if(jobSide().isEmpty())
	{
		setStatus(tr("Zet eerst de kant van de perforatie vast."), true);
		return;
	}
	if(faultCropHeld)
		putSharedCrop();
	ensureCropReady();
	if(!readyForJob())
	{
		setStatus(tr("Er is nog geen perforatie gevonden om de lijnen aan vast te zetten."), true);
		return;
	}
	QJsonObject body = jobBody(false);
	body.insert("output_dir", outputDir);
	body.insert("input_dir", inputDir);
	const QString project = projectNameEdit->text().trimmed();
	body.insert("name", project.isEmpty() ? QDir(inputDir).dirName() : project);
	if(referenceBox && referenceBox->isChecked())
	{
		const QJsonObject fixed = visibleReference();
		if(fixed.isEmpty())
		{
			setStatus(tr("Het zichtbare beeld heeft nog geen lijnen en perforatie."), true);
			return;
		}
		body.insert("fixed_reference", fixed);
	}
	body.insert("place_fixed", true);
	placingFixed = true;
	outputBase = qMax(0, outputImages);
	activeTask = QString("process");
	scanMerge = false;
	jobKind = QString("process");
	processSummary->setText(tr("Bezig met uitsnijden van de herstelde frames..."));
	processEta->setText(tr("Resterende tijd: berekenen..."));
	showTopEta(processEta->text());
	setStatus(processSummary->text(), false);
	send("POST", "/api/process", QJsonDocument(body).toJson(QJsonDocument::Compact),
			[this](const QJsonObject &) {
		pausedTask.clear();
		resuming = false;
		beginJob();
	},
			[this](const QString &message) {
		placingFixed = false;
		processSummary->setText(message);
		setStatus(message, true);
	});
}

void FrameSnedeWindow::showRepairs()
{
	const bool tied = anchorModeHole && (realPerf || haveManual);
	const int ax = tied ? anchorX : 0;
	const int ay = tied ? anchorY : 0;
	QList<FrameSnedeView::RepairPatch> shown;
	for(int i = 0; i < repairPatches.size(); ++i)
	{
		const QJsonObject item = repairPatches.at(i).toObject();
		FrameSnedeView::RepairPatch patch;
		patch.dest = QRect(
				QPoint(ax + item.value("left").toInt(), ay + item.value("top").toInt()),
				QPoint(ax + item.value("right").toInt() - 1, ay + item.value("bottom").toInt() - 1));
		patch.neighbor = !item.contains("source_left");
		if(!patch.neighbor)
		{
			patch.source = QRect(
					QPoint(ax + item.value("source_left").toInt(), ay + item.value("source_top").toInt()),
					QPoint(ax + item.value("source_right").toInt() - 1, ay + item.value("source_bottom").toInt() - 1));
		}
		shown.append(patch);
	}
	for(int i = 0; i < spotPatches.size(); ++i)
	{
		const QJsonObject item = spotPatches.at(i).toObject();
		FrameSnedeView::RepairPatch patch;
		patch.dest = QRect(
				QPoint(ax + item.value("left").toInt(), ay + item.value("top").toInt()),
				QPoint(ax + item.value("right").toInt() - 1, ay + item.value("bottom").toInt() - 1));
		patch.neighbor = true;
		patch.spot = true;
		shown.append(patch);
	}
	view->setRepairs(shown);
	if(repairMode && repairStep == 2)
		view->setPendingRepair(true, ax + pendingLeft, ay + pendingTop, ax + pendingRight, ay + pendingBottom);
	else
		view->setPendingRepair(false, 0, 0, 0, 0);
}

void FrameSnedeWindow::setRepairRect(int x0, int y0, int x1, int y1)
{
	if(!haveOffsets)
	{
		setStatus(tr("Zet eerst het kader. Het herstelvak komt in een hoek van dat kader."), true);
		return;
	}
	const bool tied = anchorModeHole && (realPerf || haveManual);
	const int ax = tied ? anchorX : 0;
	const int ay = tied ? anchorY : 0;
	const int cropLeft = ax + offLeft;
	const int cropTop = ay + offTop;
	const int cropRight = ax + offRight;
	const int cropBottom = ay + offBottom;
	if(repairStep != 2)
	{
		int width = qMax(x0, x1) - qMin(x0, x1);
		int height = qMax(y0, y1) - qMin(y0, y1);
		if(width < 4 || height < 4)
		{
			setStatus(tr("Teken een grotere rechthoek over het stuk dat weg moet."), true);
			return;
		}
		width = qMin(width, cropRight - cropLeft);
		height = qMin(height, cropBottom - cropTop);
		const int midX = (qMin(x0, x1) + qMax(x0, x1)) / 2;
		const int midY = (qMin(y0, y1) + qMax(y0, y1)) / 2;
		const bool rightSide = midX >= (cropLeft + cropRight) / 2;
		const bool bottomSide = midY >= (cropTop + cropBottom) / 2;
		const int destLeft = rightSide ? cropRight - width : cropLeft;
		const int destTop = bottomSide ? cropBottom - height : cropTop;
		pendingCorner = (bottomSide ? 2 : 0) + (rightSide ? 1 : 0);
		pendingLeft = destLeft - ax;
		pendingRight = destLeft + width - ax;
		pendingTop = destTop - ay;
		pendingBottom = destTop + height - ay;
		repairStep = 2;
		syncView();
		paintButtons();
		setStatus(tr("Sleep nu de uitsnede die dat hoekstuk moet vullen."), false);
		return;
	}
	const int sourceLeft = qMin(x0, x1) - ax;
	const int sourceRight = qMax(x0, x1) - ax;
	const int sourceTop = qMin(y0, y1) - ay;
	const int sourceBottom = qMax(y0, y1) - ay;
	if(sourceRight - sourceLeft < 4 || sourceBottom - sourceTop < 4)
	{
		setStatus(tr("Teken een grotere uitsnede om het hoekstuk te vullen."), true);
		return;
	}
	QJsonObject patch;
	patch.insert("corner", pendingCorner);
	patch.insert("left", pendingLeft);
	patch.insert("right", pendingRight);
	patch.insert("top", pendingTop);
	patch.insert("bottom", pendingBottom);
	patch.insert("source_left", sourceLeft);
	patch.insert("source_right", sourceRight);
	patch.insert("source_top", sourceTop);
	patch.insert("source_bottom", sourceBottom);
	QJsonArray next;
	for(int i = 0; i < repairPatches.size(); ++i)
	{
		const QJsonObject item = repairPatches.at(i).toObject();
		if(item.value("corner").toInt(-1) != pendingCorner)
			next.append(item);
	}
	if(next.size() >= 4)
	{
		setStatus(tr("Er staan al vier hoeken. Wis het herstelvak om opnieuw te beginnen."), true);
		return;
	}
	if(!editGesture)
		rememberEdit();
	next.append(patch);
	repairPatches = next;
	haveRepair = true;
	repairStep = 1;
	syncView();
	paintButtons();
	setStatus(tr("Het hoekstuk is gevuld met die uitsnede. Je kunt nog een hoek doen, tot vier."), false);
}

QString FrameSnedeWindow::filterLabel(const QString &id) const
{
	if(id == QLatin1String("crop"))
		return tr("Uitsnede");
	if(id == QLatin1String("resize"))
		return tr("Formaat");
	if(id == QLatin1String("rotate"))
		return tr("Draaien");
	if(id == QLatin1String("flip_h"))
		return tr("Spiegel horizontaal");
	if(id == QLatin1String("flip_v"))
		return tr("Spiegel verticaal");
	if(id == QLatin1String("greyscale"))
		return tr("Grijswaarden");
	if(id == QLatin1String("brightness"))
		return tr("Helderheid");
	if(id == QLatin1String("contrast"))
		return tr("Contrast");
	if(id == QLatin1String("gamma"))
		return tr("Gamma");
	if(id == QLatin1String("saturation"))
		return tr("Verzadiging");
	if(id == QLatin1String("sharpen"))
		return tr("Verscherpen");
	if(id == QLatin1String("blur"))
		return tr("Vervagen");
	if(id == QLatin1String("denoise"))
		return tr("Ruisonderdrukking");
	if(id == QLatin1String("invert"))
		return tr("Omkeren");
	if(id == QLatin1String("color_yuv"))
		return tr("Color YUV");
	return id;
}

QJsonObject FrameSnedeWindow::defaultFilter(const QString &id) const
{
	QJsonObject item;
	item.insert("id", id);
	if(id == QLatin1String("rotate"))
		item.insert("value", 90);
	else if(id == QLatin1String("gamma"))
	{
		item.insert("value", 1.0);
		item.insert("auto", false);
	}
	else if(id == QLatin1String("sharpen") || id == QLatin1String("blur"))
		item.insert("value", 1.0);
	else if(id == QLatin1String("denoise"))
		item.insert("value", 3);
	else if(id == QLatin1String("brightness") || id == QLatin1String("contrast") || id == QLatin1String("saturation"))
	{
		item.insert("value", 0);
		if(id != QLatin1String("saturation"))
			item.insert("auto", false);
	}
	else if(id == QLatin1String("color_yuv"))
	{
		item.insert("y", true);
		item.insert("u", true);
		item.insert("v", true);
		item.insert("autowhite", true);
		item.insert("autogain", true);
		item.insert("clip_tv", false);
		item.insert("levels", QString("none"));
	}
	else if(id == QLatin1String("crop"))
	{
		item.insert("left", 0);
		item.insert("right", 0);
		item.insert("top", 0);
		item.insert("bottom", 0);
	}
	else if(id == QLatin1String("resize"))
	{
		item.insert("width", 0);
		item.insert("height", 0);
	}
	return item;
}

void FrameSnedeWindow::refreshFilterLists()
{
	if(!filterActive)
		return;
	const int keep = filterActive->currentRow();
	QSignalBlocker block(filterActive);
	filterActive->clear();
	for(int i = 0; i < frameFilters.size(); ++i)
		filterActive->addItem(filterLabel(frameFilters.at(i).toObject().value("id").toString()));
	if(keep >= 0 && keep < frameFilters.size())
		filterActive->setCurrentRow(keep);
	else if(!frameFilters.isEmpty())
		filterActive->setCurrentRow(0);
	showFilterParams();
}

void FrameSnedeWindow::showFilterParams()
{
	if(!filterForm)
		return;
	const int row = filterActive ? filterActive->currentRow() : -1;
	const QString id = (row >= 0 && row < frameFilters.size())
			? frameFilters.at(row).toObject().value("id").toString()
			: QString();
	const QJsonObject item = (row >= 0 && row < frameFilters.size()) ? frameFilters.at(row).toObject() : QJsonObject();
	const bool strength = id == QLatin1String("brightness") || id == QLatin1String("contrast")
			|| id == QLatin1String("saturation") || id == QLatin1String("sharpen")
			|| id == QLatin1String("blur") || id == QLatin1String("denoise");
	const bool leveled = id == QLatin1String("brightness") || id == QLatin1String("contrast")
			|| id == QLatin1String("gamma");
	const bool yuv = id == QLatin1String("color_yuv");
	filterValueLabel->setVisible(strength);
	filterValueRow->setVisible(strength);
	filterGammaRow->setVisible(id == QLatin1String("gamma"));
	filterAutoBox->setVisible(leveled);
	filterYBox->setVisible(yuv);
	filterUBox->setVisible(yuv);
	filterVBox->setVisible(yuv);
	filterWhiteBox->setVisible(yuv);
	filterGainBox->setVisible(yuv);
	filterClipBox->setVisible(yuv);
	filterLevelsBox->setVisible(yuv);
	filterRotateBox->setVisible(id == QLatin1String("rotate"));
	filterCropLeftRow->setVisible(id == QLatin1String("crop"));
	filterCropRightRow->setVisible(id == QLatin1String("crop"));
	filterCropTopRow->setVisible(id == QLatin1String("crop"));
	filterCropBottomRow->setVisible(id == QLatin1String("crop"));
	filterResizeWRow->setVisible(id == QLatin1String("resize"));
	filterResizeHRow->setVisible(id == QLatin1String("resize"));
	for(int i = 0; i < filterForm->rowCount(); ++i)
	{
		QLayoutItem *labelItem = filterForm->itemAt(i, QFormLayout::LabelRole);
		QLayoutItem *fieldItem = filterForm->itemAt(i, QFormLayout::FieldRole);
		QWidget *field = fieldItem ? fieldItem->widget() : 0;
		if(labelItem && labelItem->widget())
			labelItem->widget()->setVisible(field && field->isVisible());
	}
	if(id.isEmpty())
		return;
	applying = true;
	if(strength)
	{
		if(id == QLatin1String("sharpen") || id == QLatin1String("blur"))
		{
			filterValueSpin->setSingleStep(1);
			filterValueSpin->setRange(1, 50);
			filterValueSpin->setValue(qRound(item.value("value").toDouble(1.0) * 10.0));
		}
		else if(id == QLatin1String("denoise"))
		{
			filterValueSpin->setRange(3, 7);
			filterValueSpin->setSingleStep(2);
			filterValueSpin->setValue(item.value("value").toInt(3));
		}
		else
		{
			filterValueSpin->setSingleStep(1);
			filterValueSpin->setRange(-100, 100);
			filterValueSpin->setValue(item.value("value").toInt());
		}
	}
	filterGammaSpin->setValue(item.value("value").toDouble(1.0));
	filterAutoBox->setChecked(item.value("auto").toBool());
	filterValueSpin->setEnabled(!leveled || !filterAutoBox->isChecked() || id == QLatin1String("saturation"));
	filterGammaSpin->setEnabled(id != QLatin1String("gamma") || !filterAutoBox->isChecked());
	filterValueSlider->setRange(filterValueSpin->minimum(), filterValueSpin->maximum());
	filterValueSlider->setSingleStep(filterValueSpin->singleStep());
	filterValueSlider->setPageStep(qMax(1, filterValueSpin->singleStep() * 10));
	filterValueSlider->setEnabled(filterValueSpin->isEnabled());
	filterGammaSlider->setEnabled(filterGammaSpin->isEnabled());
	{
		QSignalBlocker blockValue(filterValueSlider);
		QSignalBlocker blockGamma(filterGammaSlider);
		filterValueSlider->setValue(filterValueSpin->value());
		filterGammaSlider->setValue(qRound(filterGammaSpin->value() * 100.0));
	}
	filterYBox->setChecked(item.value("y").toBool(true));
	filterUBox->setChecked(item.value("u").toBool(true));
	filterVBox->setChecked(item.value("v").toBool(true));
	filterWhiteBox->setChecked(item.value("autowhite").toBool(true));
	filterGainBox->setChecked(item.value("autogain").toBool(true));
	filterClipBox->setChecked(item.value("clip_tv").toBool());
	const QString levels = item.value("levels").toString(QString("none"));
	filterLevelsBox->setCurrentIndex(levels == QLatin1String("pc_to_tv") ? 1 : (levels == QLatin1String("tv_to_pc") ? 2 : 0));
	const int turn = item.value("value").toInt(90);
	filterRotateBox->setCurrentIndex(turn == 180 ? 1 : (turn == 270 ? 2 : 0));
	filterCropLeft->setValue(item.value("left").toInt());
	filterCropRight->setValue(item.value("right").toInt());
	filterCropTop->setValue(item.value("top").toInt());
	filterCropBottom->setValue(item.value("bottom").toInt());
	filterResizeW->setValue(item.value("width").toInt());
	filterResizeH->setValue(item.value("height").toInt());
	applying = false;
}

void FrameSnedeWindow::writeFilterParams()
{
	if(applying || !filterActive)
		return;
	const int row = filterActive->currentRow();
	if(row < 0 || row >= frameFilters.size())
		return;
	noteEdit();
	QJsonObject item = frameFilters.at(row).toObject();
	const QString id = item.value("id").toString();
	if(id == QLatin1String("sharpen") || id == QLatin1String("blur"))
		item.insert("value", filterValueSpin->value() / 10.0);
	else if(id == QLatin1String("denoise") || id == QLatin1String("brightness")
			|| id == QLatin1String("contrast") || id == QLatin1String("saturation"))
		item.insert("value", filterValueSpin->value());
	else if(id == QLatin1String("gamma"))
		item.insert("value", filterGammaSpin->value());
	else if(id == QLatin1String("rotate"))
		item.insert("value", filterRotateBox->currentData().toInt());
	else if(id == QLatin1String("crop"))
	{
		item.insert("left", filterCropLeft->value());
		item.insert("right", filterCropRight->value());
		item.insert("top", filterCropTop->value());
		item.insert("bottom", filterCropBottom->value());
	}
	else if(id == QLatin1String("resize"))
	{
		item.insert("width", filterResizeW->value());
		item.insert("height", filterResizeH->value());
	}
	if(id == QLatin1String("brightness") || id == QLatin1String("contrast") || id == QLatin1String("gamma"))
	{
		item.insert("auto", filterAutoBox->isChecked());
		filterValueSpin->setEnabled(id == QLatin1String("gamma") || !filterAutoBox->isChecked());
		filterGammaSpin->setEnabled(!filterAutoBox->isChecked());
		filterValueSlider->setEnabled(filterValueSpin->isEnabled());
		filterGammaSlider->setEnabled(filterGammaSpin->isEnabled());
	}
	else if(id == QLatin1String("color_yuv"))
	{
		item.insert("y", filterYBox->isChecked());
		item.insert("u", filterUBox->isChecked());
		item.insert("v", filterVBox->isChecked());
		item.insert("autowhite", filterWhiteBox->isChecked());
		item.insert("autogain", filterGainBox->isChecked());
		item.insert("clip_tv", filterClipBox->isChecked());
		item.insert("levels", filterLevelsBox->currentData().toString());
	}
	frameFilters.replace(row, item);
	syncView();
}

void FrameSnedeWindow::slideFrame(int value)
{
	if(frames.isEmpty())
		return;
	int next = value - 1;
	if(skippedOnly)
	{
		const QList<int> ids = faultIndexes();
		if(value < 1 || value > ids.size())
			return;
		next = ids.at(value - 1);
	}
	if(next < 0 || next >= frames.size() || next == index)
		return;
	loadFrame(next);
}

void FrameSnedeWindow::pushStamps()
{
	QList<FrameSnedeView::Stamp> stamps;
	for(int i = 0; i < imprints.size(); ++i)
	{
		const QJsonObject item = imprints.at(i).toObject();
		FrameSnedeView::Stamp stamp;
		stamp.text = item.value("text").toString();
		stamp.place = item.value("place").toString();
		stamp.color = item.value("color").toString();
		stamp.shift = item.value("shift").toInt();
		stamp.size = item.value("size").toInt(36);
		stamp.transparency = item.value("transparency").toInt();
		stamp.start = item.value("start").toInt(1);
		stamp.end = item.value("end").toInt(1000000);
		stamps.append(stamp);
	}
	view->setStamps(stamps, frames.isEmpty() ? 1 : index + 1);
	pushWatermark();
}

QJsonObject FrameSnedeWindow::watermarkObject() const
{
	QJsonObject mark;
	mark.insert("text", watermarkText ? watermarkText->text() : QString());
	mark.insert("logo", watermarkLogo ? watermarkLogo->text() : QString());
	mark.insert("place", watermarkPlace ? watermarkPlace->currentData().toString() : QString("bottom-right"));
	mark.insert("color", watermarkColorButton ? watermarkColorButton->text() : QString("#ffffff"));
	mark.insert("transparency", watermarkTransparency ? watermarkTransparency->value() : 40);
	mark.insert("size", watermarkSize ? watermarkSize->value() : 28);
	mark.insert("logo_size", watermarkLogoSize ? watermarkLogoSize->value() : 80);
	mark.insert("shift", watermarkShift ? watermarkShift->value() : 0);
	return mark;
}

void FrameSnedeWindow::pushWatermark()
{
	if(!view)
		return;
	FrameSnedeView::Mark mark;
	const QJsonObject item = watermarkObject();
	mark.text = item.value("text").toString();
	mark.logo = item.value("logo").toString();
	mark.place = item.value("place").toString();
	mark.color = item.value("color").toString();
	mark.shift = item.value("shift").toInt();
	mark.size = item.value("size").toInt(28);
	mark.logoSize = item.value("logo_size").toInt(80);
	mark.transparency = item.value("transparency").toInt(40);
	view->setWatermark(mark);
}

void FrameSnedeWindow::loadWatermark(const QJsonObject &mark)
{
	watermarkGuard = true;
	if(watermarkText)
		watermarkText->setText(mark.value("text").toString());
	if(watermarkLogo)
		watermarkLogo->setText(mark.value("logo").toString());
	if(watermarkPlace)
	{
		const int place = watermarkPlace->findData(mark.value("place").toString("bottom-right"));
		watermarkPlace->setCurrentIndex(place >= 0 ? place : 8);
		if(watermarkPlaceSlider)
		{
			QSignalBlocker block(watermarkPlaceSlider);
			watermarkPlaceSlider->setValue(watermarkPlace->currentIndex());
		}
	}
	const QString color = mark.value("color").toString("#ffffff");
	if(watermarkColorButton)
	{
		watermarkColorButton->setText(color);
		paintColorButton(watermarkColorButton, color);
	}
	if(watermarkTransparency)
		watermarkTransparency->setValue(mark.value("transparency").toInt(40));
	if(watermarkSize)
		watermarkSize->setValue(mark.value("size").toInt(28));
	if(watermarkLogoSize)
		watermarkLogoSize->setValue(mark.value("logo_size").toInt(80));
	if(watermarkShift)
		watermarkShift->setValue(mark.value("shift").toInt());
	watermarkGuard = false;
	heldWatermark = watermarkObject();
	pushWatermark();
}

void FrameSnedeWindow::writeWatermark()
{
	if(watermarkGuard || restoringHistory)
		return;
	if(!editBurst && !jobActive && !mp4Process)
	{
		rememberEdit();
		editBurst = true;
		if(editBurstTimer)
			editBurstTimer->start(800);
	}
	heldWatermark = watermarkObject();
	pushWatermark();
}

void FrameSnedeWindow::chooseWatermarkLogo()
{
	const QString picked = QFileDialog::getOpenFileName(this, tr("Kies een logo"),
			watermarkLogo ? watermarkLogo->text() : QString(),
			tr("Afbeelding (*.png *.jpg *.jpeg *.bmp *.tif *.tiff *.webp)"));
	if(picked.isEmpty())
		return;
	rememberEdit();
	if(watermarkLogo)
		watermarkLogo->setText(picked);
	heldWatermark = watermarkObject();
	pushWatermark();
}

void FrameSnedeWindow::clearWatermarkLogo()
{
	if(!watermarkLogo || watermarkLogo->text().isEmpty())
		return;
	rememberEdit();
	watermarkLogo->clear();
	heldWatermark = watermarkObject();
	pushWatermark();
}

QJsonObject FrameSnedeWindow::editSnapshot() const
{
	QJsonObject snap;
	snap.insert("offLeft", offLeft);
	snap.insert("offRight", offRight);
	snap.insert("offTop", offTop);
	snap.insert("offBottom", offBottom);
	snap.insert("haveOffsets", haveOffsets);
	snap.insert("fallback", fallback);
	snap.insert("anchorModeHole", anchorModeHole);
	snap.insert("manualWindow", manualWindow);
	snap.insert("padLeft", padLeft);
	snap.insert("padTop", padTop);
	snap.insert("padRight", padRight);
	snap.insert("padBottom", padBottom);
	snap.insert("secondOn", secondOn);
	snap.insert("secondPadLeft", secondPadLeft);
	snap.insert("secondPadTop", secondPadTop);
	snap.insert("secondPadRight", secondPadRight);
	snap.insert("secondPadBottom", secondPadBottom);
	snap.insert("cropLocked", cropLocked);
	snap.insert("pairOn", pairOn);
	snap.insert("pairSens", pairSens);
	snap.insert("pairDx", pairDx);
	snap.insert("pairDy", pairDy);
	snap.insert("pairPx", pairPx);
	snap.insert("pairPy", pairPy);
	snap.insert("pairPw", pairPw);
	snap.insert("pairPh", pairPh);
	snap.insert("pairPartnerW", pairPartnerW);
	snap.insert("pairPartnerH", pairPartnerH);
	snap.insert("pairManual", pairManual);
	snap.insert("pairSide", pairSide);
	snap.insert("sensitivity", sensitivity);
	snap.insert("band", band);
	snap.insert("edge", heldEdge.isEmpty() && edgeBox ? edgeBox->currentData().toString() : heldEdge);
	snap.insert("side", heldSide.isEmpty() && sideBox ? sideBox->currentData().toString() : heldSide);
	snap.insert("secondSide", heldSecondSide.isEmpty() && secondSideBox ? secondSideBox->currentData().toString() : heldSecondSide);
	snap.insert("shift", heldShift);
	snap.insert("repair", repairObject());
	snap.insert("filters", frameFilters);
	snap.insert("imprints", imprints);
	snap.insert("imprintRow", imprintRow);
	snap.insert("watermark", heldWatermark.isEmpty() ? watermarkObject() : heldWatermark);
	return snap;
}

void FrameSnedeWindow::rememberCombo(const QString &key, const QString &previous)
{
	if(restoringHistory || jobActive || mp4Process)
		return;
	editBurst = false;
	if(editBurstTimer)
		editBurstTimer->stop();
	QJsonObject snap = editSnapshot();
	snap.insert(key, previous);
	const QByteArray raw = QJsonDocument(snap).toJson(QJsonDocument::Compact);
	if(!undoStack.isEmpty() && undoStack.last() == raw)
		return;
	undoStack.append(raw);
	while(undoStack.size() > 80)
		undoStack.removeFirst();
	redoStack.clear();
	paintHistoryButtons();
}

void FrameSnedeWindow::rememberEdit()
{
	if(restoringHistory || jobActive || mp4Process)
		return;
	editBurst = false;
	if(editBurstTimer)
		editBurstTimer->stop();
	const QByteArray snap = QJsonDocument(editSnapshot()).toJson(QJsonDocument::Compact);
	if(!undoStack.isEmpty() && undoStack.last() == snap)
		return;
	undoStack.append(snap);
	while(undoStack.size() > 80)
		undoStack.removeFirst();
	redoStack.clear();
	paintHistoryButtons();
}

void FrameSnedeWindow::noteEdit()
{
	if(restoringHistory || applying || editGesture || jobActive || mp4Process)
		return;
	if(editBurst)
		return;
	rememberEdit();
	editBurst = true;
	if(editBurstTimer)
		editBurstTimer->start(800);
}

void FrameSnedeWindow::clearHistory()
{
	undoStack.clear();
	redoStack.clear();
	editBurst = false;
	editGesture = false;
	historyNoted = false;
	paintHistoryButtons();
}

void FrameSnedeWindow::paintHistoryButtons()
{
	const bool ready = !jobActive && !mp4Process;
	if(undoButton)
		undoButton->setEnabled(ready && !undoStack.isEmpty());
	if(redoButton)
		redoButton->setEnabled(ready && !redoStack.isEmpty());
}

void FrameSnedeWindow::applyEditSnapshot(const QJsonObject &snap)
{
	restoringHistory = true;
	applying = true;
	const QString oldSide = sideBox ? sideBox->currentData().toString() : QString();
	const QString oldEdge = edgeBox ? edgeBox->currentData().toString() : QString();
	const int oldSens = sensitivity;
	const double oldBand = band;
	const bool oldSecond = secondOn;
	const QString oldSecondSide = secondSideBox ? secondSideBox->currentData().toString() : QString();
	offLeft = snap.value("offLeft").toInt();
	offRight = snap.value("offRight").toInt();
	offTop = snap.value("offTop").toInt();
	offBottom = snap.value("offBottom").toInt();
	haveOffsets = snap.value("haveOffsets").toBool();
	fallback = snap.value("fallback").toBool();
	anchorModeHole = snap.value("anchorModeHole").toBool();
	manualWindow = snap.value("manualWindow").toBool();
	padLeft = snap.value("padLeft").toInt();
	padTop = snap.value("padTop").toInt();
	padRight = snap.value("padRight").toInt();
	padBottom = snap.value("padBottom").toInt();
	secondOn = snap.value("secondOn").toBool();
	secondPadLeft = snap.value("secondPadLeft").toInt();
	secondPadTop = snap.value("secondPadTop").toInt();
	secondPadRight = snap.value("secondPadRight").toInt();
	secondPadBottom = snap.value("secondPadBottom").toInt();
	cropLocked = snap.value("cropLocked").toBool();
	pairOn = snap.value("pairOn").toBool();
	pairSens = snap.value("pairSens").toInt(40);
	pairDx = snap.value("pairDx").toInt();
	pairDy = snap.value("pairDy").toInt();
	pairPx = snap.value("pairPx").toDouble();
	pairPy = snap.value("pairPy").toDouble();
	pairPw = snap.value("pairPw").toInt();
	pairPh = snap.value("pairPh").toInt();
	pairPartnerW = snap.value("pairPartnerW").toInt();
	pairPartnerH = snap.value("pairPartnerH").toInt();
	pairManual = snap.value("pairManual").toBool();
	pairSide = snap.value("pairSide").toString();
	sensitivity = snap.value("sensitivity").toInt(50);
	band = snap.value("band").toDouble(0.36);
	if(sideBox)
	{
		const int sideIndex = sideBox->findData(snap.value("side").toString());
		if(sideIndex >= 0)
		{
			QSignalBlocker block(sideBox);
			sideBox->setCurrentIndex(sideIndex);
		}
	}
	if(edgeBox)
	{
		const int edgeIndex = edgeBox->findData(snap.value("edge").toString("dark"));
		if(edgeIndex >= 0)
		{
			QSignalBlocker block(edgeBox);
			edgeBox->setCurrentIndex(edgeIndex);
		}
	}
	if(sensitivitySlider)
	{
		QSignalBlocker block(sensitivitySlider);
		sensitivitySlider->setValue(sensitivity);
	}
	if(sensitivityLabel)
		sensitivityLabel->setText(QString::number(sensitivity));
	if(bandSlider)
	{
		QSignalBlocker block(bandSlider);
		bandSlider->setValue(qRound(band * 100.0));
	}
	if(bandLabel)
		bandLabel->setText(QString::number(qRound(band * 100.0)) + "%");
	if(shiftSpin)
	{
		QSignalBlocker block(shiftSpin);
		shiftSpin->setValue(snap.value("shift").toInt());
		heldShift = snap.value("shift").toInt();
	}
	if(secondBox)
	{
		QSignalBlocker block(secondBox);
		secondBox->setChecked(secondOn);
	}
	if(secondSideBox)
	{
		const int secondIndex = secondSideBox->findData(snap.value("secondSide").toString());
		if(secondIndex >= 0)
		{
			QSignalBlocker block(secondSideBox);
			secondSideBox->setCurrentIndex(secondIndex);
		}
	}
	if(lockBox)
	{
		QSignalBlocker block(lockBox);
		lockBox->setChecked(cropLocked);
	}
	if(pairBox)
	{
		QSignalBlocker block(pairBox);
		pairBox->setChecked(pairOn);
	}
	if(pairSlider)
	{
		QSignalBlocker block(pairSlider);
		pairSlider->setValue(pairSens);
	}
	if(pairLabel)
		pairLabel->setText(QString::number(pairSens));
	const QJsonObject repair = snap.value("repair").toObject();
	repairPatches = repair.value("patches").toArray();
	haveRepair = !repairPatches.isEmpty();
	repairFeather = repair.contains("feather") ? qBound(0, repair.value("feather").toInt(), 80) : 20;
	if(repairFeatherSpin)
	{
		QSignalBlocker block(repairFeatherSpin);
		repairFeatherSpin->setValue(repairFeather);
	}
	spotPatches = repair.value("spots").toArray();
	spotFeather = repair.contains("spot_feather") ? qBound(0, repair.value("spot_feather").toInt(), 80) : 20;
	if(spotFeatherSpin)
	{
		QSignalBlocker block(spotFeatherSpin);
		spotFeatherSpin->setValue(spotFeather);
	}
	if(spotFromSpin)
	{
		QSignalBlocker block(spotFromSpin);
		spotFromSpin->setValue(repair.value("spot_from").toInt(1));
	}
	if(spotToSpin)
	{
		QSignalBlocker block(spotToSpin);
		spotToSpin->setValue(repair.value("spot_to").toInt(1));
	}
	fillOn = repair.value("fill_perforation").toBool(true);
	if(fillBox)
	{
		QSignalBlocker block(fillBox);
		fillBox->setChecked(fillOn);
	}
	fillLeftTopSet = false;
	fillLeftBottomSet = false;
	fillRightTopSet = false;
	fillRightBottomSet = false;
	const auto readSource = [&repair](const char *key, QRect *rect, bool *set) {
		if(!repair.value(QString::fromLatin1(key)).isObject())
			return;
		const QJsonObject source = repair.value(QString::fromLatin1(key)).toObject();
		*rect = QRect(QPoint(source.value("left").toInt(), source.value("top").toInt()),
				QPoint(source.value("right").toInt() - 1, source.value("bottom").toInt() - 1));
		*set = rect->width() >= 2 && rect->height() >= 2;
	};
	readSource("fill_left_top", &fillLeftTop, &fillLeftTopSet);
	readSource("fill_left_bottom", &fillLeftBottom, &fillLeftBottomSet);
	readSource("fill_right_top", &fillRightTop, &fillRightTopSet);
	readSource("fill_right_bottom", &fillRightBottom, &fillRightBottomSet);
	fillDrawMode = false;
	repairMode = false;
	repairStep = 0;
	spotMode = false;
	frameFilters = snap.value("filters").toArray();
	refreshFilterLists();
	imprints = snap.value("imprints").toArray();
	imprintRow = snap.value("imprintRow").toInt(-1);
	refreshImprintList();
	if(imprintRow >= 0 && imprintRow < imprints.size())
		loadImprintRow(imprintRow);
	heldEdge = snap.value("edge").toString();
	heldSide = snap.value("side").toString();
	heldSecondSide = snap.value("secondSide").toString();
	loadWatermark(snap.value("watermark").toObject());
	applyHolePad();
	applying = false;
	const bool remeasure = oldSide != (sideBox ? sideBox->currentData().toString() : QString())
			|| oldEdge != (edgeBox ? edgeBox->currentData().toString() : QString())
			|| oldSens != sensitivity
			|| qAbs(oldBand - band) > 0.0001
			|| oldSecond != secondOn
			|| oldSecondSide != (secondSideBox ? secondSideBox->currentData().toString() : QString());
	if(remeasure && !frames.isEmpty())
		loadFrame(index);
	else
		syncView();
	paintButtons();
	restoringHistory = false;
}

void FrameSnedeWindow::undoEdit()
{
	if(jobActive || mp4Process || undoStack.isEmpty())
		return;
	const QByteArray current = QJsonDocument(editSnapshot()).toJson(QJsonDocument::Compact);
	const QByteArray previous = undoStack.takeLast();
	if(previous == current && !undoStack.isEmpty())
	{
		redoStack.append(current);
		applyEditSnapshot(QJsonDocument::fromJson(undoStack.takeLast()).object());
		redoStack.append(previous);
	}
	else
	{
		redoStack.append(current);
		applyEditSnapshot(QJsonDocument::fromJson(previous).object());
	}
	paintHistoryButtons();
	setStatus(tr("De vorige bewerking is ongedaan gemaakt."), false);
}

void FrameSnedeWindow::redoEdit()
{
	if(jobActive || mp4Process || redoStack.isEmpty())
		return;
	const QByteArray current = QJsonDocument(editSnapshot()).toJson(QJsonDocument::Compact);
	undoStack.append(current);
	applyEditSnapshot(QJsonDocument::fromJson(redoStack.takeLast()).object());
	paintHistoryButtons();
	setStatus(tr("De bewerking is opnieuw uitgevoerd."), false);
}

void FrameSnedeWindow::readMp4Progress()
{
	if(!mp4Process)
		return;
	mp4Progress += mp4Process->readAllStandardOutput();
	if(mp4Progress.size() > 8000)
		mp4Progress = mp4Progress.right(4000);
	int frame = -1;
	const QList<QByteArray> lines = mp4Progress.split('\n');
	for(int i = 0; i < lines.size(); ++i)
	{
		const QByteArray line = lines.at(i).trimmed();
		if(line.startsWith("frame="))
			frame = line.mid(6).trimmed().toInt();
	}
	if(frame < 0)
		return;
	mp4Done = frame;
	QString eta = tr("Resterende tijd: berekenen...");
	if(mp4Total > 0 && mp4Done >= 1 && mp4StartedMs > 0)
	{
		const qint64 elapsed = QDateTime::currentMSecsSinceEpoch() - mp4StartedMs;
		if(elapsed > 0)
		{
			const double remaining = (double(elapsed) / double(mp4Done)) * double(qMax(0, mp4Total - mp4Done));
			if(remaining < 1000.0)
				eta = tr("Resterende tijd: minder dan een seconde");
			else
				eta = tr("Resterende tijd: nog %1").arg(formatDuration(qint64(remaining)));
		}
	}
	if(mp4Eta)
		mp4Eta->setText(eta);
	setStatus(tr("MP4 maken...") + QString(" ") + eta, false);
}

bool FrameSnedeWindow::editingFault() const
{
	return skippedOnly && faults.contains(frames.value(index));
}

bool FrameSnedeWindow::linesHeld() const
{
	return skippedOnly && !cropLocked && !editingFault();
}

void FrameSnedeWindow::noteFaultEdit()
{
	if(editingFault())
		faultEditDirty = true;
}

void FrameSnedeWindow::holdSharedCrop()
{
	if(faultCropHeld)
		return;
	sharedLeft = offLeft;
	sharedRight = offRight;
	sharedTop = offTop;
	sharedBottom = offBottom;
	sharedPadLeft = padLeft;
	sharedPadTop = padTop;
	sharedPadRight = padRight;
	sharedPadBottom = padBottom;
	sharedLeftInner = leftInner;
	sharedRightInner = rightInner;
	sharedHaveOffsets = haveOffsets;
	sharedFallback = fallback;
	sharedAnchor = anchorModeHole;
	faultCropHeld = true;
}

void FrameSnedeWindow::putSharedCrop()
{
	if(!faultCropHeld)
		return;
	offLeft = sharedLeft;
	offRight = sharedRight;
	offTop = sharedTop;
	offBottom = sharedBottom;
	padLeft = sharedPadLeft;
	padTop = sharedPadTop;
	padRight = sharedPadRight;
	padBottom = sharedPadBottom;
	leftInner = sharedLeftInner;
	rightInner = sharedRightInner;
	haveOffsets = sharedHaveOffsets;
	fallback = sharedFallback;
	anchorModeHole = sharedAnchor;
}

void FrameSnedeWindow::releaseSharedCrop()
{
	putSharedCrop();
	faultCropHeld = false;
	faultEditDirty = false;
}

QJsonObject FrameSnedeWindow::faultFixPayload() const
{
	QJsonObject fixes;
	QHash<QString, QJsonObject>::const_iterator it = faultFixes.constBegin();
	for(; it != faultFixes.constEnd(); ++it)
		fixes.insert(it.key(), it.value());
	return fixes;
}

bool FrameSnedeWindow::saveFaultFix(bool quiet)
{
	const QString name = shownFrame.isEmpty() ? frames.value(index) : shownFrame;
	if(!faults.contains(name))
	{
		if(!quiet)
			setStatus(tr("Dit frame staat niet bij de foute frames."), true);
		return false;
	}
	const QJsonObject fix = visibleReference();
	if(fix.isEmpty())
	{
		if(!quiet)
			setStatus(tr("Zet eerst het kader en de perforatie op dit frame."), true);
		return false;
	}
	faultFixes.insert(name, fix);
	faultEditDirty = false;
	rebuildFaults();
	paintButtons();
	if(!quiet)
		setStatus(tr("Correctie van %1 bewaard. Corrigeer de andere foute frames en plaats ze daarna terug.").arg(name), false);
	return true;
}

void FrameSnedeWindow::placeFaultFixes()
{
	if(jobActive)
		return;
	if(faultEditDirty && faults.contains(shownFrame))
		saveFaultFix(true);
	if(faultFixes.isEmpty())
	{
		setStatus(tr("Er zijn geen gecorrigeerde frames om terug te plaatsen."), true);
		return;
	}
	if(outputDir.trimmed().isEmpty())
	{
		setStatus(tr("Kies een doelmap."), true);
		return;
	}
	if(jobSide().isEmpty())
	{
		setStatus(tr("Zet eerst de kant van de perforatie vast."), true);
		return;
	}
	if(faultCropHeld)
		putSharedCrop();
	QJsonObject body = jobBody(false);
	body.insert("output_dir", outputDir);
	body.insert("input_dir", inputDir);
	const QString project = projectNameEdit->text().trimmed();
	body.insert("name", project.isEmpty() ? QDir(inputDir).dirName() : project);
	body.insert("frame_fixes", faultFixPayload());
	body.insert("place_fixes", true);
	placingFixes = true;
	outputBase = qMax(0, outputImages);
	activeTask = QString("process");
	scanMerge = false;
	jobKind = QString("process");
	processSummary->setText(tr("Gecorrigeerde frames terugplaatsen..."));
	processEta->setText(tr("Resterende tijd: berekenen..."));
	showTopEta(processEta->text());
	setStatus(processSummary->text(), false);
	send("POST", "/api/process", QJsonDocument(body).toJson(QJsonDocument::Compact),
			[this](const QJsonObject &) {
		pausedTask.clear();
		resuming = false;
		beginJob();
	},
			[this](const QString &message) {
		placingFixes = false;
		processSummary->setText(message);
		setStatus(message, true);
	});
}

void FrameSnedeWindow::dropPlacedFaults(const QJsonObject &job)
{
	QSet<QString> failed;
	const QJsonArray failures = job.value("failures").toArray();
	for(int i = 0; i < failures.size(); ++i)
		failed.insert(failures.at(i).toObject().value("name").toString());
	QStringList placed;
	QHash<QString, QJsonObject>::const_iterator it = faultFixes.constBegin();
	for(; it != faultFixes.constEnd(); ++it)
	{
		if(!failed.contains(it.key()))
			placed.append(it.key());
	}
	for(int i = 0; i < placed.size(); ++i)
	{
		faults.remove(placed.at(i));
		faultFixes.remove(placed.at(i));
	}
	rebuildFaults();
	if(faults.isEmpty())
	{
		releaseSharedCrop();
		skippedOnly = false;
		setBrowseChecked(false);
	}
}

void FrameSnedeWindow::restoreFaults()
{
	if(jobActive || kept.isEmpty())
		return;
	faults.clear();
	for(int i = 0; i < frames.size(); ++i)
	{
		const QString name = frames.at(i);
		if(kept.contains(name))
			faults.insert(name, kept.value(name));
	}
	skippedOnly = !faults.isEmpty();
	setBrowseChecked(skippedOnly);
	rebuildFaults();
	paintButtons();
	syncView();
	const int count = faults.size();
	setStatus(count == 1
			? tr("Het vorige foute frame staat terug.")
			: tr("%1 vorige foute frames staan terug.").arg(count), false);
	if(!faults.isEmpty())
	{
		const int first = firstFaultIndex();
		if(first >= 0)
			loadFrame(first);
	}
	else
		updateTransport();
}

void FrameSnedeWindow::chooseSource()
{
	if(!engineReady || jobActive)
		return;
	QString start = inputDir;
	if(start.isEmpty())
	{
		QSettings settings;
		settings.beginGroup("default-folder");
		start = settings.value("source").toString().trimmed();
		settings.endGroup();
	}
	if(start.isEmpty() || !QDir(start).exists())
		start = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
	const QString picked = QFileDialog::getExistingDirectory(this, tr("Bronmap kiezen"), start);
	if(!picked.isEmpty())
		openSource(picked);
}

void FrameSnedeWindow::chooseOutput()
{
	if(jobActive)
		return;
	QString start = outputDir;
	if(start.isEmpty())
		start = inputDir;
	if(start.isEmpty())
	{
		QSettings settings;
		settings.beginGroup("default-folder");
		start = settings.value("export").toString().trimmed();
		settings.endGroup();
	}
	if(start.isEmpty() || !QDir(start).exists())
		start = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
	const QString picked = QFileDialog::getExistingDirectory(this, tr("Doelmap kiezen"), start);
	if(picked.isEmpty())
		return;
	outputDir = picked;
	outputEdit->setText(outputDir);
	paintButtons();
	refreshOutputCount();
	collectSkipped();
	noteCropOutput();
}

void FrameSnedeWindow::openSource(const QString &path)
{
	if(!engineReady || jobActive)
	{
		if(!pendingRestore.isEmpty())
			queuedProject = pendingRestore.value("name").toString();
		return;
	}
	QJsonObject body;
	body.insert("path", path);
	send("POST", "/api/open", QJsonDocument(body).toJson(QJsonDocument::Compact),
			[this](const QJsonObject &result) {
		const QJsonObject restore = pendingRestore;
		const bool restoring = !restore.isEmpty();
		pendingRestore = QJsonObject();
		clearHistory();
		inputDir = result.value("path").toString();
		sourceEdit->setText(inputDir);
		frames.clear();
		const QJsonArray arr = result.value("frames").toArray();
		for(int i = 0; i < arr.size(); ++i)
			frames.append(arr.at(i).toString());
		takeFrameOrder(result);
		holdingFix = false;
		cloneTarget.clear();
		cloneFrom.clear();
		clonePatches = QJsonArray();
		noteFixLists(result);
		faults.clear();
		kept.clear();
		faultFixes.clear();
		faultEditDirty = false;
		faultCropHeld = false;
		haveOffsets = false;
		fallback = true;
		anchorModeHole = false;
		haveScanned = false;
		fullRescan = false;
		skippedOnly = false;
		realPerf = false;
		haveManual = false;
		shownFrame.clear();
		refW = 0;
		refH = 0;
		index = 0;
		lastSuggestion = QJsonObject();
		duplicateNames.clear();
		duplicateMessages.clear();
		rebuildDuplicates();
		imprints = QJsonArray();
		imprintRow = -1;
		refreshImprintList();
		if(!restoring)
		{
			cropSelections = QJsonArray();
			selectionRun = false;
			if(selectionBox)
			{
				QSignalBlocker block(selectionBox);
				selectionBox->setChecked(false);
			}
			refreshSelectionList();
		}
		haveRepair = false;
		repairMode = false;
		repairStep = 0;
		repairPatches = QJsonArray();
		spotMode = false;
		spotPatches = QJsonArray();
		drawFrameMode = false;
		if(!restoring)
		{
			padLeft = 0;
			padTop = 0;
			padRight = 0;
			padBottom = 0;
			manualWindow = false;
		}
		setBrowseChecked(false);
		if(restoring)
		{
			holdingProjectSave = true;
			applyRestore(restore);
			holdingProjectSave = false;
			lastProjectPayload = QJsonDocument(projectPayload()).toJson(QJsonDocument::Compact);
		}
		else if(projectSaved && !projectName.isEmpty())
		{
			projectNameEdit->setText(projectName);
			clearPair(false);
		}
		else
		{
			projectName = QDir(inputDir).dirName();
			projectNameEdit->setText(projectName);
			projectSaved = false;
			clearPair(false);
		}
		countLabel->setText(frames.size() == 1
				? tr("1 beeld")
				: tr("%1 beelden").arg(frames.size()));
		scanSummary->clear();
		rebuildFaults();
		paintButtons();
		setStatus(restoring ? tr("Project geopend.") : tr("Bronmap geopend."), false);
		loadFrame(0);
	},
			[this](const QString &message) {
		pendingRestore = QJsonObject();
		setStatus(message, true);
	});
}

void FrameSnedeWindow::recoverLostHole()
{
	const bool measured = realPerf && !rawPerf.isNull();
	const QRect shown = measured ? perfRect : manualRect;
	if(shown.width() >= 8 && shown.height() >= 8)
		return;
	if(!measured && rawManual.isNull())
		return;
	padLeft = 0;
	padTop = 0;
	padRight = 0;
	padBottom = 0;
	applyHolePad();
}

void FrameSnedeWindow::resetHole()
{
	if(frames.isEmpty() || jobActive)
		return;
	rememberEdit();
	padLeft = 0;
	padTop = 0;
	padRight = 0;
	padBottom = 0;
	manualWindow = false;
	pendingManual = QRect();
	haveManual = false;
	manualRect = QRect();
	rawManual = QRect();
	applyHolePad();
	setStatus(tr("De perforatie wordt opnieuw gezocht."), false);
	loadFrame(index);
}

void FrameSnedeWindow::resetLines()
{
	if(!realPerf || !boxOk(lastSuggestion))
	{
		setStatus(tr("Er is nog geen perforatie gevonden om de lijnen aan vast te zetten."), true);
		return;
	}
	if(linesHeld())
		return;
	rememberEdit();
	historyNoted = true;
	anchorModeHole = true;
	fallback = false;
	applyOffsets(
			lastSuggestion.value("left").toInt() - anchorX,
			lastSuggestion.value("right").toInt() - anchorX,
			lastSuggestion.value("top").toInt() - anchorY,
			lastSuggestion.value("bottom").toInt() - anchorY,
			true);
	historyNoted = false;
}

void FrameSnedeWindow::changeOffset(int edge, int value)
{
	if(applying)
		return;
	if(linesHeld())
	{
		syncView();
		return;
	}
	int l = offLeft;
	int r = offRight;
	int t = offTop;
	int b = offBottom;
	if(cropLocked)
	{
		if(edge == 0 || edge == 1)
		{
			const int delta = value - (edge == 0 ? offLeft : offRight);
			l += delta;
			r += delta;
		}
		else
		{
			const int delta = value - (edge == 2 ? offTop : offBottom);
			t += delta;
			b += delta;
		}
		applyOffsets(l, r, t, b, true);
		return;
	}
	if(edge == 0)
		l = value;
	else if(edge == 1)
		r = value;
	else if(edge == 2)
		t = value;
	else
		b = value;
	if(r - l < 8)
	{
		setStatus(tr("De uitsnede is te smal."), true);
		syncView();
		return;
	}
	if(b - t < 8)
	{
		setStatus(tr("De uitsnede is te laag."), true);
		syncView();
		return;
	}
	applyOffsets(l, r, t, b, true);
}

void FrameSnedeWindow::changeCropSize()
{
	if(applying || !spinCropW || !spinCropH)
		return;
	if(!haveOffsets)
	{
		syncView();
		return;
	}
	if(linesHeld())
	{
		syncView();
		return;
	}
	const int width = spinCropW->value();
	const int height = spinCropH->value();
	if(width == offRight - offLeft && height == offBottom - offTop)
		return;
	QString side = realPerf ? perfSide : manualSide;
	if(side.isEmpty())
		side = jobSide();
	int left = offLeft;
	int right = offRight;
	int top = offTop;
	int bottom = offBottom;
	// De rand bij de perforatie blijft staan. De overkant schuift mee.
	if(side == QLatin1String("right"))
		left = right - width;
	else
		right = left + width;
	if(side == QLatin1String("bottom"))
		top = bottom - height;
	else
		bottom = top + height;
	if(!applyOffsets(left, right, top, bottom, true))
		syncView();
}

QString FrameSnedeWindow::linkedProjectName() const
{
	return projectSaved ? projectName : QString();
}

QString FrameSnedeWindow::projectFolder() const
{
	return projectsFolder;
}

void FrameSnedeWindow::currentPerforationSettings(
		QString &side, QString &edge, int &sensitivityOut, int &bandPercent) const
{
	side = sideBox ? sideBox->currentData().toString() : heldSide;
	edge = edgeBox ? edgeBox->currentData().toString() : heldEdge;
	sensitivityOut = sensitivity;
	bandPercent = int(band * 100.0 + 0.5);
	if(side.isEmpty())
		side = heldSide;
	if(edge.isEmpty())
		edge = heldEdge.isEmpty() ? QString("dark") : heldEdge;
}

void FrameSnedeWindow::applyProjectsFolder()
{
	QSettings settings;
	settings.beginGroup("default-folder");
	QString folder = settings.value("frame-crop-project").toString().trimmed();
	if(folder.isEmpty())
		folder = settings.value("project").toString().trimmed();
	settings.endGroup();
	if(folder.isEmpty())
		return;
	QDir().mkpath(folder);
	if(!engineReady || baseUrl.isEmpty())
		return;
	QJsonObject body;
	body.insert("folder", folder);
	QJsonObject saved;
	QString error;
	if(!waitForJson("POST", "/api/project/folder",
			QJsonDocument(body).toJson(QJsonDocument::Compact), &saved, &error))
		return;
	const QString next = saved.value("folder").toString();
	if(!next.isEmpty())
		projectsFolder = next;
	applyProjectList(saved.value("projects").toArray());
}

QWidget *FrameSnedeWindow::statusStrip() const
{
	return statusBarStrip;
}

QLabel *FrameSnedeWindow::topEtaLabel() const
{
	return statusEta;
}

void FrameSnedeWindow::fitStatusToTabBar(int height)
{
	const int tall = qMax(60, height);
	if(statusBarStrip)
		statusBarStrip->setMinimumHeight(tall);
	if(statusLabel)
	{
		statusLabel->setWordWrap(false);
		statusLabel->setMinimumHeight(tall);
		statusLabel->setMaximumHeight(QWIDGETSIZE_MAX);
	}
	if(statusEta)
	{
		statusEta->setWordWrap(false);
		statusEta->setMaximumHeight(QWIDGETSIZE_MAX);
		paintTopEta(statusEta);
	}
	limitStatusStrip();
	QTimer::singleShot(0, this, [this]() { elideStatus(); });
}

void FrameSnedeWindow::showTopEta(const QString &text)
{
	if(!statusEta)
		return;
	statusEta->setText(text);
	paintTopEta(statusEta);
	limitStatusStrip();
	if(MainWindow *main = qobject_cast<MainWindow *>(window()))
		main->fitAppTabBarToEta();
}

void FrameSnedeWindow::elideStatus()
{
	if(!statusLabel || statusFullText.isEmpty())
		return;
	const int room = qMax(36, statusLabel->contentsRect().width() - 14);
	statusLabel->setText(statusLabel->fontMetrics().elidedText(
			statusFullText, Qt::ElideRight, room));
}

void FrameSnedeWindow::limitStatusStrip()
{
	if(!statusBarStrip)
		return;
	statusBarStrip->setMaximumWidth(QWIDGETSIZE_MAX);
	statusBarStrip->updateGeometry();
	QWidget *corner = statusBarStrip->parentWidget();
	QTabWidget *tabs = corner ? qobject_cast<QTabWidget *>(corner->parentWidget()) : 0;
	if(!tabs || !tabs->tabBar() || !statusBarStrip->isVisible())
	{
		statusBarStrip->setMinimumWidth(qMax(620, statusBarStrip->sizeHint().width()));
		return;
	}
	int tabsRight = 0;
	QTabBar *bar = tabs->tabBar();
	for(int i = 0; i < bar->count(); ++i)
		tabsRight = qMax(tabsRight, bar->tabRect(i).right());
	int reserved = 16;
	if(QLayout *layout = corner->layout())
	{
		for(int i = 0; i < layout->count(); ++i)
		{
			QWidget *widget = layout->itemAt(i)->widget();
			if(widget && widget != statusBarStrip && widget->isVisible())
				reserved += widget->sizeHint().width() + layout->spacing();
		}
	}
	const int room = tabs->width() - tabsRight - reserved - 8;
	if(room <= 280)
	{
		statusBarStrip->setMinimumWidth(qMax(620, statusBarStrip->sizeHint().width()));
		return;
	}
	const int stopNeed = stopButton ? stopButton->sizeHint().width() + 8 : 72;
	const int statusFloor = 48;
	const int etaRoom = qMax(220, room - stopNeed - statusFloor - 12);
	if(statusEta)
		paintTopEta(statusEta, etaRoom);
	const int etaNeed = statusEta ? statusEta->minimumWidth() : 280;
	const int statusRoom = qMax(statusFloor, room - stopNeed - etaNeed - 12);
	if(statusLabel)
		statusLabel->setMinimumWidth(qMin(120, statusRoom));
	const int wanted = etaNeed + stopNeed + qMin(120, statusRoom) + 12;
	statusBarStrip->setMaximumWidth(room);
	statusBarStrip->setMinimumWidth(qMin(room, qMax(wanted, etaNeed + stopNeed + statusFloor)));
	QTimer::singleShot(0, this, [this]() { elideStatus(); });
}

void FrameSnedeWindow::applyShortcuts()
{
	if(nextTabKey)
		nextTabKey->setKey(AppShortcuts::sequence("next-tab"));
	if(prevTabKey)
		prevTabKey->setKey(AppShortcuts::sequence("prev-tab"));
	if(undoKeys)
		undoKeys->setKey(AppShortcuts::sequence("undo"));
	if(redoKeys)
		redoKeys->setKey(AppShortcuts::sequence("redo"));
	if(renumberKeys)
		renumberKeys->setKey(AppShortcuts::sequence("renumber"));
}

void FrameSnedeWindow::keepStatusInWindow()
{
	if(!statusBarStrip || !sidePanel)
		return;
	QVBoxLayout *sideLayout = qobject_cast<QVBoxLayout *>(sidePanel->layout());
	if(!sideLayout)
		return;
	if(sideLayout->indexOf(statusBarStrip) < 0)
		sideLayout->addWidget(statusBarStrip);
	statusBarStrip->show();
}

void FrameSnedeWindow::setLinkedAeoProject(const QString &path)
{
	linkedAeoProject = path.trimmed();
}

void FrameSnedeWindow::setSuppressAeoLink(bool on)
{
	suppressAeoLink = on;
}

void FrameSnedeWindow::setOpenAeoHandler(const std::function<void(const QString &)> &handler)
{
	openAeoHandler = handler;
}

void FrameSnedeWindow::setRememberLinkHandler(const std::function<void(const QString &)> &handler)
{
	rememberLinkHandler = handler;
}

void FrameSnedeWindow::setAeoSettingsHandlers(const std::function<QString()> &provider,
		const std::function<void(const QString &)> &applier)
{
	aeoSettingsProvider = provider;
	aeoSettingsApplier = applier;
}

void FrameSnedeWindow::setSharedNameHandler(const std::function<void(const QString &)> &handler)
{
	sharedNameHandler = handler;
}

void FrameSnedeWindow::setSharedTitleHandler(const std::function<void(const QString &)> &handler)
{
	sharedTitleHandler = handler;
}

void FrameSnedeWindow::setOutputReadyHandler(const std::function<void(const QString &)> &handler)
{
	outputReadyHandler = handler;
}

bool FrameSnedeWindow::hasOpenFolder() const
{
	return !inputDir.isEmpty();
}

QSize FrameSnedeWindow::cropPixelSize() const
{
	if(!haveOffsets)
		return QSize();
	return QSize(offRight - offLeft, offBottom - offTop);
}

QRect FrameSnedeWindow::cropPixelRect() const
{
	if(!haveOffsets)
		return QRect();
	const bool tied = anchorModeHole && (realPerf || haveManual);
	const int ax = tied ? anchorX : 0;
	const int ay = tied ? anchorY : 0;
	return QRect(ax + offLeft, ay + offTop, offRight - offLeft, offBottom - offTop);
}

bool FrameSnedeWindow::setCropPixelSize(int width, int height)
{
	if(!haveOffsets || !spinCropW || !spinCropH || width < 8 || height < 8)
		return false;
	if(fullW > 0)
		width = qMin(width, fullW);
	if(fullH > 0)
		height = qMin(height, fullH);
	if(width == offRight - offLeft && height == offBottom - offTop)
		return true;
	{
		QSignalBlocker blockW(spinCropW);
		QSignalBlocker blockH(spinCropH);
		spinCropW->setValue(width);
		spinCropH->setValue(height);
	}
	changeCropSize();
	return offRight - offLeft == width && offBottom - offTop == height;
}

void FrameSnedeWindow::setCropSizeHandler(const std::function<void(int, int)> &handler)
{
	cropSizeHandler = handler;
}

void FrameSnedeWindow::showProjectPage()
{
	if(tabs)
		tabs->setCurrentIndex(0);
	show();
	raise();
	activateWindow();
}

void FrameSnedeWindow::applyRestore(const QJsonObject &project)
{
	clearHistory();
	projectName = project.value("name").toString();
	projectNameEdit->setText(projectName);
	projectSaved = !projectName.isEmpty();
	outputDir = project.value("output_dir").toString();
	outputEdit->setText(outputDir);
	const QString side = project.value("side").toString();
	const int sideIndex = sideBox->findData(side);
	if(sideIndex >= 0)
	{
		QSignalBlocker block(sideBox);
		sideBox->setCurrentIndex(sideIndex);
	}
	sensitivity = qBound(0, qRound(project.value("sensitivity").toDouble(sensitivity)), 100);
	band = project.value("band").toDouble(band);
	{
		const QJsonObject pad = project.value("perf_pad").toObject();
		padLeft = pad.value("left").toInt();
		padTop = pad.value("top").toInt();
		padRight = pad.value("right").toInt();
		padBottom = pad.value("bottom").toInt();
		manualWindow = project.value("manual_window").toBool();
	}
	{
		const int formatIndex = filmFormatBox ? filmFormatBox->findData(project.value("film_format").toString("16mm")) : -1;
		if(formatIndex >= 0)
		{
			QSignalBlocker block(filmFormatBox);
			filmFormatBox->setCurrentIndex(formatIndex);
			filmFormat = filmFormatBox->currentData().toString();
		}
		const int edgeIndex = edgeBox->findData(project.value("edge").toString("dark"));
		if(edgeIndex >= 0)
		{
			QSignalBlocker block(edgeBox);
			edgeBox->setCurrentIndex(edgeIndex);
		}
	}
	if(band < 0.08)
		band = 0.08;
	if(band > 0.50)
		band = 0.50;
	{
		QSignalBlocker block(sensitivitySlider);
		sensitivitySlider->setValue(sensitivity);
	}
	sensitivityLabel->setText(QString::number(sensitivity));
	{
		QSignalBlocker block(bandSlider);
		bandSlider->setValue(qRound(band * 100.0));
	}
	bandLabel->setText(QString::number(qRound(band * 100.0)) + "%");
	const QJsonObject offsets = project.value("offsets").toObject();
	if(boxOk(offsets))
	{
		anchorModeHole = true;
		fallback = false;
		haveOffsets = true;
		offLeft = offsets.value("left").toInt();
		offRight = offsets.value("right").toInt();
		offTop = offsets.value("top").toInt();
		offBottom = offsets.value("bottom").toInt();
	}
	cropLocked = project.value("crop_locked").toBool();
	{
		QSignalBlocker block(lockBox);
		lockBox->setChecked(cropLocked);
	}
	{
		const QJsonObject pair = project.value("pair").toObject();
		pairOn = cropLocked && pair.value("enabled").toBool() && !pair.value("side").toString().isEmpty();
		if(pairOn)
		{
			pairDx = pair.value("dx").toInt();
			pairDy = pair.value("dy").toInt();
			pairPx = pair.value("primary_x").toDouble();
			pairPy = pair.value("primary_y").toDouble();
			pairPw = pair.value("primary_w").toInt();
			pairPh = pair.value("primary_h").toInt();
			pairPartnerW = pair.value("partner_w").toInt();
			pairPartnerH = pair.value("partner_h").toInt();
			pairManual = pair.value("manual").toBool();
			pairSide = pair.value("side").toString();
			pairSens = qBound(0, qRound(pair.value("sensitivity").toDouble(pairSens)), 100);
		}
		if(pairBox)
		{
			QSignalBlocker block(pairBox);
			pairBox->setChecked(pairOn);
		}
		if(pairSlider)
		{
			QSignalBlocker block(pairSlider);
			pairSlider->setValue(pairSens);
		}
		if(pairLabel)
			pairLabel->setText(QString::number(pairSens));
	}
	{
		const QString savedSide = project.value("second_side").toString();
		secondOn = savedSide == QLatin1String("left") || savedSide == QLatin1String("right")
				|| savedSide == QLatin1String("top") || savedSide == QLatin1String("bottom");
		const QJsonObject secondPad = project.value("second_pad").toObject();
		secondPadLeft = secondPad.value("left").toInt();
		secondPadTop = secondPad.value("top").toInt();
		secondPadRight = secondPad.value("right").toInt();
		secondPadBottom = secondPad.value("bottom").toInt();
		if(secondSideBox && secondOn)
		{
			const int secondIndex = secondSideBox->findData(savedSide);
			if(secondIndex >= 0)
			{
				QSignalBlocker block(secondSideBox);
				secondSideBox->setCurrentIndex(secondIndex);
			}
		}
		if(secondBox)
		{
			QSignalBlocker block(secondBox);
			secondBox->setChecked(secondOn);
		}
	}
	const QJsonObject repair = project.value("repair").toObject();
	repairPatches = QJsonArray();
	const QJsonArray savedPatches = repair.value("patches").toArray();
	for(int i = 0; i < savedPatches.size() && repairPatches.size() < 4; ++i)
	{
		const QJsonObject item = savedPatches.at(i).toObject();
		if(item.value("right").toInt() - item.value("left").toInt() >= 2
				&& item.value("bottom").toInt() - item.value("top").toInt() >= 2)
			repairPatches.append(item);
	}
	if(repairPatches.isEmpty()
			&& repair.contains("left") && repair.contains("right")
			&& repair.value("right").toInt() - repair.value("left").toInt() >= 2
			&& repair.value("bottom").toInt() - repair.value("top").toInt() >= 2)
	{
		QJsonObject old;
		old.insert("left", repair.value("left").toInt());
		old.insert("right", repair.value("right").toInt());
		old.insert("top", repair.value("top").toInt());
		old.insert("bottom", repair.value("bottom").toInt());
		repairPatches.append(old);
	}
	haveRepair = !repairPatches.isEmpty();
	if(haveRepair)
	{
		repairFeather = repair.contains("feather") ? qBound(0, repair.value("feather").toInt(), 80) : 20;
		if(repairFeatherSpin)
		{
			QSignalBlocker block(repairFeatherSpin);
			repairFeatherSpin->setValue(repairFeather);
		}
	}
	else
	{
		repairFeather = 20;
		if(repairFeatherSpin)
		{
			QSignalBlocker block(repairFeatherSpin);
			repairFeatherSpin->setValue(20);
		}
	}
	repairMode = false;
	repairStep = 0;
	spotMode = false;
	spotPatches = QJsonArray();
	fillOn = repair.value("fill_perforation").toBool(true);
	if(fillBox)
	{
		QSignalBlocker block(fillBox);
		fillBox->setChecked(fillOn);
	}
	fillLeftTopSet = false;
	fillLeftBottomSet = false;
	fillRightTopSet = false;
	fillRightBottomSet = false;
	const auto readSource = [&repair](const char *key, QRect *rect, bool *set) {
		if(!repair.value(QString::fromLatin1(key)).isObject())
			return;
		const QJsonObject source = repair.value(QString::fromLatin1(key)).toObject();
		*rect = QRect(QPoint(source.value("left").toInt(), source.value("top").toInt()),
				QPoint(source.value("right").toInt() - 1, source.value("bottom").toInt() - 1));
		*set = rect->width() >= 2 && rect->height() >= 2;
	};
	readSource("fill_left_top", &fillLeftTop, &fillLeftTopSet);
	readSource("fill_left_bottom", &fillLeftBottom, &fillLeftBottomSet);
	readSource("fill_right_top", &fillRightTop, &fillRightTopSet);
	readSource("fill_right_bottom", &fillRightBottom, &fillRightBottomSet);
	if(!fillLeftTopSet && !fillLeftBottomSet)
	{
		readSource("fill_left", &fillLeftTop, &fillLeftTopSet);
		if(fillLeftTopSet)
		{
			fillLeftBottom = fillLeftTop;
			fillLeftBottomSet = true;
		}
	}
	if(!fillRightTopSet && !fillRightBottomSet)
	{
		readSource("fill_right", &fillRightTop, &fillRightTopSet);
		if(fillRightTopSet)
		{
			fillRightBottom = fillRightTop;
			fillRightBottomSet = true;
		}
	}
	fillDrawMode = false;
	const QJsonArray savedSpots = repair.value("spots").toArray();
	for(int i = 0; i < savedSpots.size() && spotPatches.size() < 8; ++i)
	{
		const QJsonObject item = savedSpots.at(i).toObject();
		if(item.value("right").toInt() - item.value("left").toInt() >= 2
				&& item.value("bottom").toInt() - item.value("top").toInt() >= 2)
			spotPatches.append(item);
	}
	spotFeather = repair.contains("spot_feather") ? qBound(0, repair.value("spot_feather").toInt(), 80) : 20;
	if(spotFeatherSpin)
	{
		QSignalBlocker block(spotFeatherSpin);
		spotFeatherSpin->setValue(spotFeather);
	}
	const int spotLast = qMax(1, frames.size());
	if(spotFromSpin)
	{
		QSignalBlocker block(spotFromSpin);
		spotFromSpin->setRange(1, spotLast);
		spotFromSpin->setValue(qBound(1, repair.value("spot_from").toInt(1), spotLast));
	}
	if(spotToSpin)
	{
		QSignalBlocker block(spotToSpin);
		spotToSpin->setRange(1, spotLast);
		spotToSpin->setValue(qBound(1, repair.value("spot_to").toInt(spotLast), spotLast));
	}
	const QJsonObject ref = project.value("reference_size").toObject();
	refW = ref.value("width").toInt();
	refH = ref.value("height").toInt();
	QSet<QString> present;
	for(int i = 0; i < frames.size(); ++i)
		present.insert(frames.at(i));
	faultFixes.clear();
	const QJsonObject savedFixes = project.value("frame_fixes").toObject();
	for(QJsonObject::const_iterator fixIt = savedFixes.constBegin(); fixIt != savedFixes.constEnd(); ++fixIt)
	{
		if(fixIt.value().isObject())
			faultFixes.insert(fixIt.key(), fixIt.value().toObject());
	}
	faults.clear();
	const QJsonArray faultNames = project.value("faults").toArray();
	for(int i = 0; i < faultNames.size(); ++i)
	{
		const QString name = faultNames.at(i).toString();
		if(present.contains(name))
			faults.insert(name, tr("Bewaard in het project."));
	}
	kept.clear();
	const QJsonArray keptNames = project.value("kept_faults").toArray();
	for(int i = 0; i < keptNames.size(); ++i)
	{
		const QString name = keptNames.at(i).toString();
		if(present.contains(name))
			kept.insert(name, tr("Bewaard in het project."));
	}
	haveScanned = !faults.isEmpty() || !kept.isEmpty();
	imprints = project.value("imprints").toArray();
	imprintRow = imprints.isEmpty() ? -1 : 0;
	frameFilters = project.value("filters").toArray();
	loadWatermark(project.value("watermark").toObject());
	loadSelections(project.value("crop_selections").toArray());
	refreshFilterLists();
	noteSharedProject();
	noteCropOutput();
	applyStoredAeoSettings(project);
	refreshImprintList();
	if(!imprints.isEmpty())
		loadImprintRow(0);
	if(edgeBox)
		heldEdge = edgeBox->currentData().toString();
	if(sideBox)
		heldSide = sideBox->currentData().toString();
	if(secondSideBox)
		heldSecondSide = secondSideBox->currentData().toString();
	heldShift = shiftSpin ? shiftSpin->value() : 0;
	if(!outputDir.trimmed().isEmpty())
		collectSkipped();
}

QString FrameSnedeWindow::selectedProject() const
{
	if(!projectList || !projectList->currentItem())
		return QString();
	return projectList->currentItem()->data(Qt::UserRole).toString();
}

void FrameSnedeWindow::fitRectInside(QRect &rect, int minSize) const
{
	if(fullW < minSize || fullH < minSize || rect.width() < 1 || rect.height() < 1)
		return;
	int width = qMin(rect.width(), fullW);
	int height = qMin(rect.height(), fullH);
	width = qMax(width, qMin(minSize, fullW));
	height = qMax(height, qMin(minSize, fullH));
	int x = rect.x();
	int y = rect.y();
	if(x < 0)
		x = 0;
	if(y < 0)
		y = 0;
	if(x + width > fullW)
		x = fullW - width;
	if(y + height > fullH)
		y = fullH - height;
	rect = QRect(qMax(0, x), qMax(0, y), width, height);
}

void FrameSnedeWindow::restoreHeldOutline(const QRect &hole, const QString &side, const QRect &crop)
{
	if(hole.width() >= 4 && hole.height() >= 4 && !side.isEmpty())
	{
		realPerf = false;
		haveManual = true;
		manualSide = side;
		rawManual = hole;
		manualRect = hole;
		padLeft = 0;
		padTop = 0;
		padRight = 0;
		padBottom = 0;
		applyHolePad();
		anchorModeHole = true;
	}
	const bool tied = anchorModeHole && (realPerf || haveManual);
	const int ax = tied ? anchorX : 0;
	const int ay = tied ? anchorY : 0;
	offLeft = crop.x() - ax;
	offRight = crop.x() + crop.width() - ax;
	offTop = crop.y() - ay;
	offBottom = crop.y() + crop.height() - ay;
	haveOffsets = true;
	fallback = false;
	syncView();
}

void FrameSnedeWindow::keepOutlinesInside()
{
	if(fullW < 8 || fullH < 8 || !haveOffsets)
		return;
	const bool measured = realPerf && !perfRect.isNull();
	const bool manual = !measured && haveManual && !manualRect.isNull();
	QRect hole = measured ? perfRect : manualRect;
	const bool tied = anchorModeHole && (measured || manual);
	const int ax = tied ? anchorX : 0;
	const int ay = tied ? anchorY : 0;
	QRect crop(ax + offLeft, ay + offTop, offRight - offLeft, offBottom - offTop);
	const QRect beforeCrop = crop;
	const QRect beforeHole = hole;
	fitRectInside(crop, 8);
	if(measured || manual)
		fitRectInside(hole, 4);
	if(crop == beforeCrop && hole == beforeHole)
		return;
	if((measured || manual) && hole != beforeHole)
	{
		if(measured)
			rawPerf = hole;
		else
		{
			rawManual = hole;
			haveManual = true;
		}
		padLeft = 0;
		padTop = 0;
		padRight = 0;
		padBottom = 0;
		applyHolePad();
	}
	const bool nowTied = anchorModeHole && ((realPerf && !perfRect.isNull()) || (haveManual && !manualRect.isNull()));
	const int nowX = nowTied ? anchorX : 0;
	const int nowY = nowTied ? anchorY : 0;
	offLeft = crop.x() - nowX;
	offRight = crop.x() + crop.width() - nowX;
	offTop = crop.y() - nowY;
	offBottom = crop.y() + crop.height() - nowY;
	haveOffsets = true;
	syncView();
}

void FrameSnedeWindow::refreshProjects()
{
	if(!engineReady || baseUrl.isEmpty() || !projectList)
		return;
	send("GET", "/api/projects", QByteArray(),
			[this](const QJsonObject &result) {
		const QString folder = result.value("folder").toString();
		if(!folder.isEmpty())
			projectsFolder = folder;
		applyProjectList(result.value("projects").toArray());
	},
			[this](const QString &) {});
}

void FrameSnedeWindow::applyProjectList(const QJsonArray &items)
{
	if(!projectList)
		return;
	const QString current = selectedProject();
	QSignalBlocker block(projectList);
	projectList->clear();
	for(int i = 0; i < items.size(); ++i)
	{
		const QJsonObject item = items.at(i).toObject();
		const QString name = item.value("name").toString();
		if(name.isEmpty())
			continue;
		QListWidgetItem *row = new QListWidgetItem(name, projectList);
		row->setData(Qt::UserRole, name);
	}
	const QString wanted = projectName.isEmpty() ? current : projectName;
	int pick = -1;
	for(int i = 0; i < projectList->count(); ++i)
	{
		if(projectList->item(i)->data(Qt::UserRole).toString() == wanted)
		{
			pick = i;
			break;
		}
	}
	if(pick < 0 && projectList->count() > 0)
		pick = 0;
	if(pick >= 0)
		projectList->setCurrentRow(pick);
	paintButtons();
}

bool FrameSnedeWindow::eventFilter(QObject *watched, QEvent *event)
{
	if(watched == projectList && event->type() == QEvent::KeyPress)
	{
		QKeyEvent *key = static_cast<QKeyEvent *>(event);
		if(key->key() == Qt::Key_Delete)
		{
			deleteSelectedProject();
			return true;
		}
	}
	return QDialog::eventFilter(watched, event);
}

void FrameSnedeWindow::showProjectMenu(const QPoint &pos)
{
	if(!projectList)
		return;
	QListWidgetItem *item = projectList->itemAt(pos);
	if(item)
		projectList->setCurrentItem(item);
	if(selectedProject().isEmpty())
		return;
	QMenu menu(this);
	QAction *remove = menu.addAction(tr("Wis project"));
	QAction *rename = menu.addAction(tr("Hernoemen"));
	QMenu *rank = menu.addMenu(tr("Rangschikken"));
	QAction *byName = rank->addAction(tr("Op naam"));
	QAction *byDate = rank->addAction(tr("Nieuwste eerst"));
	QAction *up = rank->addAction(tr("Omhoog"));
	QAction *down = rank->addAction(tr("Omlaag"));
	QAction *chosen = menu.exec(projectList->viewport()->mapToGlobal(pos));
	if(chosen == remove)
		deleteSelectedProject();
	else if(chosen == rename)
		renameSelectedProject();
	else if(chosen == byName)
		sortProjects(QString("name"));
	else if(chosen == byDate)
		sortProjects(QString("recent"));
	else if(chosen == up)
		moveSelectedProject(-1);
	else if(chosen == down)
		moveSelectedProject(1);
}

void FrameSnedeWindow::deleteSelectedProject()
{
	const QString name = selectedProject();
	if(name.isEmpty() || jobActive)
	{
		setStatus(tr("Kies een project in de lijst."), true);
		return;
	}
	QMessageBox box(this);
	box.setWindowTitle(tr("Wis project"));
	box.setText(tr("Project %1 wissen?").arg(name));
	QPushButton *confirm = box.addButton(tr("Bevestigen"), QMessageBox::AcceptRole);
	QPushButton *cancel = box.addButton(tr("Annuleren"), QMessageBox::RejectRole);
	box.setDefaultButton(cancel);
	box.exec();
	if(box.clickedButton() != confirm)
		return;
	QJsonObject body;
	body.insert("name", name);
	QJsonObject saved;
	QString error;
	if(!waitForJson("POST", "/api/project/delete", QJsonDocument(body).toJson(QJsonDocument::Compact), &saved, &error))
	{
		setStatus(error, true);
		return;
	}
	if(projectName == name)
		projectName.clear();
	applyProjectList(saved.value("projects").toArray());
	setStatus(tr("Project %1 is gewist.").arg(name), false);
}

void FrameSnedeWindow::renameSelectedProject()
{
	const QString name = selectedProject();
	if(name.isEmpty() || jobActive)
	{
		setStatus(tr("Kies een project in de lijst."), true);
		return;
	}
	bool ok = false;
	const QString typed = QInputDialog::getText(
			this,
			tr("Hernoemen"),
			tr("Nieuwe naam"),
			QLineEdit::Normal,
			name,
			&ok).trimmed();
	if(!ok || typed.isEmpty() || typed == name)
		return;
	QJsonObject body;
	body.insert("name", name);
	body.insert("new_name", typed);
	QJsonObject saved;
	QString error;
	if(!waitForJson("POST", "/api/project/rename", QJsonDocument(body).toJson(QJsonDocument::Compact), &saved, &error))
	{
		setStatus(error, true);
		return;
	}
	const QString renamed = saved.value("name").toString();
	if(projectName == name)
	{
		projectName = renamed;
		if(projectNameEdit)
			projectNameEdit->setText(renamed);
		if(sharedNameHandler && !projectName.isEmpty())
			sharedNameHandler(projectName);
		else
			noteSharedProject();
	}
	applyProjectList(saved.value("projects").toArray());
	setStatus(tr("Project heet nu %1.").arg(renamed), false);
}

void FrameSnedeWindow::moveSelectedProject(int delta)
{
	if(!projectList || jobActive)
		return;
	const int row = projectList->currentRow();
	const int next = row + delta;
	if(row < 0 || next < 0 || next >= projectList->count())
		return;
	QStringList names;
	for(int i = 0; i < projectList->count(); ++i)
		names.append(projectList->item(i)->data(Qt::UserRole).toString());
	names.swapItemsAt(row, next);
	QJsonArray order;
	for(int i = 0; i < names.size(); ++i)
		order.append(names.at(i));
	QJsonObject body;
	body.insert("mode", QString("custom"));
	body.insert("names", order);
	QJsonObject saved;
	QString error;
	if(!waitForJson("POST", "/api/project/order", QJsonDocument(body).toJson(QJsonDocument::Compact), &saved, &error))
	{
		setStatus(error, true);
		return;
	}
	applyProjectList(saved.value("projects").toArray());
	for(int i = 0; i < projectList->count(); ++i)
	{
		if(projectList->item(i)->data(Qt::UserRole).toString() == names.at(next))
		{
			projectList->setCurrentRow(i);
			break;
		}
	}
}

void FrameSnedeWindow::sortProjects(const QString &mode)
{
	if(jobActive)
		return;
	QJsonObject body;
	body.insert("mode", mode);
	QJsonObject saved;
	QString error;
	if(!waitForJson("POST", "/api/project/order", QJsonDocument(body).toJson(QJsonDocument::Compact), &saved, &error))
	{
		setStatus(error, true);
		return;
	}
	applyProjectList(saved.value("projects").toArray());
}

QJsonObject FrameSnedeWindow::projectPayload() const
{
	QJsonObject body = jobBody(false);
	body.insert("partial", true);
	body.insert("name", projectName);
	body.insert("input_dir", inputDir);
	body.insert("output_dir", outputDir);
	body.insert("crop_locked", cropLocked);
	body.insert("aeo_project", linkedAeoProject);
	QJsonArray faultNames;
	QJsonArray keptNames;
	for(int i = 0; i < frames.size(); ++i)
	{
		const QString name = frames.at(i);
		if(faults.contains(name))
			faultNames.append(name);
		if(kept.contains(name))
			keptNames.append(name);
	}
	body.insert("faults", faultNames);
	body.insert("kept_faults", keptNames);
	body.insert("frame_fixes", faultFixPayload());
	body.insert("crop_selections", selectionPayload());
	if(aeoSettingsProvider)
	{
		const QString settings = aeoSettingsProvider();
		if(!settings.isEmpty())
			body.insert("aeo_settings", settings);
	}
	return body;
}

void FrameSnedeWindow::noteSharedProject()
{
	if(sharedTitleHandler && !projectName.isEmpty())
		sharedTitleHandler(projectName);
}

void FrameSnedeWindow::noteCropOutput()
{
	if(outputReadyHandler && !outputDir.trimmed().isEmpty())
		outputReadyHandler(outputDir);
}

void FrameSnedeWindow::applyStoredAeoSettings(const QJsonObject &project)
{
	const QString settings = project.value("aeo_settings").toString();
	const QString fromFile = project.value("aeo_project").toString().trimmed();
	const QString keep = suppressAeoLink ? linkedAeoProject : QString();
	if(!fromFile.isEmpty() && (linkedAeoProject.isEmpty() || !suppressAeoLink))
		linkedAeoProject = keep.isEmpty() ? fromFile : keep;
	else if(!keep.isEmpty())
		linkedAeoProject = keep;
	const bool openAeo = !suppressAeoLink && !linkedAeoProject.isEmpty();
	const QString aeoPath = linkedAeoProject;
	const bool applySettings = !settings.isEmpty() && aeoSettingsApplier;
	suppressAeoLink = false;
	if(openAeo && openAeoHandler)
	{
		const auto handler = openAeoHandler;
		QTimer::singleShot(0, this, [handler, aeoPath]() { handler(aeoPath); });
	}
	if(applySettings)
	{
		const auto applier = aeoSettingsApplier;
		QTimer::singleShot(0, this, [applier, settings]() { applier(settings); });
	}
}

bool FrameSnedeWindow::saveOpenProject()
{
	if(!projectSaved || projectName.isEmpty() || !engineReady || jobActive)
		return false;
	holdingProjectSave = true;
	const QJsonObject body = projectPayload();
	QJsonObject saved;
	QString error;
	const bool ok = waitForJson("POST", "/api/project", QJsonDocument(body).toJson(QJsonDocument::Compact), &saved, &error);
	holdingProjectSave = false;
	if(!ok)
	{
		setStatus(error, true);
		return false;
	}
	lastProjectPayload = QJsonDocument(body).toJson(QJsonDocument::Compact);
	if(sharedNameHandler && !projectName.isEmpty())
		sharedNameHandler(projectName);
	return true;
}

void FrameSnedeWindow::showProjectShell(const QJsonObject &project)
{
	holdingProjectSave = true;
	projectName = project.value("name").toString();
	projectNameEdit->setText(projectName);
	projectSaved = !projectName.isEmpty();
	outputDir = project.value("output_dir").toString();
	if(outputEdit)
		outputEdit->setText(outputDir);
	const QString fromFile = project.value("aeo_project").toString().trimmed();
	if(!suppressAeoLink && !fromFile.isEmpty())
		linkedAeoProject = fromFile;
	holdingProjectSave = false;
	lastProjectPayload = QJsonDocument(projectPayload()).toJson(QJsonDocument::Compact);
	noteSharedProject();
	noteCropOutput();
	applyStoredAeoSettings(project);
	refreshProjects();
	paintButtons();
	setStatus(tr("Project geopend. Kies een bronmap."), false);
}

void FrameSnedeWindow::applyNewProject(const QString &name)
{
	projectName = name;
	projectNameEdit->setText(name);
	projectSaved = true;
	lastProjectPayload.clear();
	if(rememberLinkHandler && !projectName.isEmpty())
		rememberLinkHandler(projectName);
	if(sharedNameHandler && !projectName.isEmpty())
		sharedNameHandler(projectName);
	else
		noteSharedProject();
	refreshProjects();
	paintButtons();
	setStatus(tr("Project %1 is aangemaakt. De volgende acties worden in dit project bewaard.").arg(name), false);
	if(!quietNewProject)
		chooseSource();
	quietNewProject = false;
}

bool FrameSnedeWindow::newProjectNamed(const QString &name)
{
	const QString typed = name.trimmed();
	if(typed.isEmpty())
	{
		setStatus(tr("Geef het project een naam."), true);
		return false;
	}
	if(!engineReady)
	{
		queuedNewProject = typed;
		return true;
	}
	if(jobActive)
	{
		setStatus(tr("Wacht tot de lopende verwerking klaar is."), true);
		return false;
	}
	applyProjectsFolder();
	QJsonObject body;
	body.insert("name", typed);
	QJsonObject saved;
	QString error;
	if(!waitForJson("POST", "/api/project/new", QJsonDocument(body).toJson(QJsonDocument::Compact), &saved, &error))
	{
		setStatus(error, true);
		return false;
	}
	const QString folder = saved.value("folder").toString();
	if(!folder.isEmpty())
		projectsFolder = folder;
	const QString created = saved.value("name").toString();
	if(created.isEmpty())
		return false;
	if(projectSaved)
		saveOpenProject();
	quietNewProject = true;
	if(!inputDir.isEmpty() || !projectName.isEmpty())
	{
		pendingNewProject = created;
		closeLinkedProject();
		return true;
	}
	projectName = created;
	projectNameEdit->setText(created);
	projectSaved = true;
	lastProjectPayload.clear();
	if(rememberLinkHandler)
		rememberLinkHandler(created);
	noteSharedProject();
	refreshProjects();
	paintButtons();
	quietNewProject = false;
	setStatus(tr("Project %1 is aangemaakt. De volgende acties worden in dit project bewaard.").arg(created), false);
	return true;
}

void FrameSnedeWindow::newProject()
{
	if(!engineReady)
	{
		setStatus(tr("FrameSnede is nog niet gestart."), true);
		return;
	}
	if(jobActive)
	{
		setStatus(tr("Wacht tot de lopende verwerking klaar is."), true);
		return;
	}
	bool ok = false;
	const QString typed = QInputDialog::getText(
			this,
			tr("Nieuw project"),
			tr("Naam van het nieuwe project"),
			QLineEdit::Normal,
			QString(),
			&ok).trimmed();
	if(!ok)
		return;
	if(typed.isEmpty())
	{
		setStatus(tr("Geef het project een naam."), true);
		return;
	}
	applyProjectsFolder();
	QJsonObject body;
	body.insert("name", typed);
	QJsonObject saved;
	QString error;
	if(!waitForJson("POST", "/api/project/new", QJsonDocument(body).toJson(QJsonDocument::Compact), &saved, &error))
	{
		setStatus(error, true);
		return;
	}
	const QString folder = saved.value("folder").toString();
	if(!folder.isEmpty())
		projectsFolder = folder;
	const QString created = saved.value("name").toString();
	if(created.isEmpty())
	{
		setStatus(tr("Geef het project een naam."), true);
		return;
	}
	if(projectSaved)
		saveOpenProject();
	if(!inputDir.isEmpty() || !projectName.isEmpty())
	{
		pendingNewProject = created;
		closeLinkedProject();
		return;
	}
	applyNewProject(created);
}

void FrameSnedeWindow::openNamedProject(const QString &name)
{
	const QString clean = name.trimmed();
	if(clean.isEmpty())
	{
		setStatus(tr("Er is geen bewaard project."), true);
		return;
	}
	if(!engineReady || jobActive)
	{
		queuedProject = clean;
		if(jobActive)
			setStatus(tr("Wacht tot de lopende verwerking klaar is."), true);
		return;
	}
	const QString path = QString("/api/project?name=%1")
			.arg(QString::fromUtf8(QUrl::toPercentEncoding(clean)));
	send("GET", path, QByteArray(),
			[this](const QJsonObject &project) {
		const QString folder = project.value("input_dir").toString();
		if(folder.isEmpty())
		{
			pendingShell = project;
			if(inputDir.isEmpty())
			{
				const QJsonObject shell = pendingShell;
				pendingShell = QJsonObject();
				showProjectShell(shell);
			}
			else
				closeLinkedProject();
			return;
		}
		pendingRestore = project;
		openSource(folder);
	},
			[this](const QString &message) { setStatus(message, true); });
}

bool FrameSnedeWindow::saveLinkedProject()
{
	if(!engineReady)
	{
		setStatus(tr("FrameSnede is nog niet gestart."), true);
		return false;
	}
	ensureCropReady();
	if(inputDir.isEmpty() || !haveOffsets)
	{
		setStatus(tr("Open een bronmap en zet de lijnen vast voor je het project bewaart."), true);
		return false;
	}
	if(jobSide().isEmpty())
	{
		setStatus(tr("Kies de kant van de perforatie. Automatisch vindt op dit frame geen gat."), true);
		return false;
	}
	if(outputDir.trimmed().isEmpty())
	{
		setStatus(tr("Kies een doelmap. Het project wordt samen met die map bewaard."), true);
		return false;
	}
	QJsonObject body = jobBody(false);
	const QString typed = projectNameEdit->text().trimmed();
	if(!typed.isEmpty())
		body.insert("name", typed);
	body.insert("input_dir", inputDir);
	body.insert("output_dir", outputDir);
	body.insert("crop_locked", cropLocked);
	body.insert("aeo_project", linkedAeoProject);
	if(aeoSettingsProvider)
	{
		const QString settings = aeoSettingsProvider();
		if(!settings.isEmpty())
			body.insert("aeo_settings", settings);
	}
	QJsonArray faultNames;
	QJsonArray keptNames;
	for(int i = 0; i < frames.size(); ++i)
	{
		const QString name = frames.at(i);
		if(faults.contains(name))
			faultNames.append(name);
		if(kept.contains(name))
			keptNames.append(name);
	}
	body.insert("faults", faultNames);
	body.insert("kept_faults", keptNames);
	body.insert("frame_fixes", faultFixPayload());
	body.insert("crop_selections", selectionPayload());
	QJsonObject saved;
	QString error;
	if(!waitForJson("POST", "/api/project", QJsonDocument(body).toJson(QJsonDocument::Compact), &saved, &error))
	{
		setStatus(error, true);
		return false;
	}
	projectName = saved.value("name").toString();
	if(projectName.isEmpty())
		projectName = typed;
	projectNameEdit->setText(projectName);
	projectSaved = true;
	lastProjectPayload = QJsonDocument(projectPayload()).toJson(QJsonDocument::Compact);
	if(rememberLinkHandler && !projectName.isEmpty())
		rememberLinkHandler(projectName);
	if(sharedNameHandler && !projectName.isEmpty())
		sharedNameHandler(projectName);
	const QString message = saved.value("message").toString();
	setStatus(message.isEmpty() ? tr("Project bewaard.") : message, false);
	refreshProjects();
	return true;
}

void FrameSnedeWindow::closeLinkedProject()
{
	clearHistory();
	if(projectSaved)
		saveOpenProject();
	if(!engineReady)
	{
		setStatus(tr("FrameSnede is nog niet gestart."), true);
		return;
	}
	if(jobActive)
	{
		setStatus(tr("Wacht tot de lopende verwerking klaar is."), true);
		return;
	}
	send("POST", "/api/close", QByteArray("{}"),
			[this](const QJsonObject &) {
		inputDir.clear();
		outputDir.clear();
		sourceEdit->clear();
		outputEdit->clear();
		frames.clear();
		faults.clear();
		kept.clear();
		faultFixes.clear();
		faultEditDirty = false;
		faultCropHeld = false;
		haveOffsets = false;
		fallback = true;
		anchorModeHole = false;
		haveScanned = false;
		fullRescan = false;
		skippedOnly = false;
		realPerf = false;
		haveManual = false;
		shownFrame.clear();
		refW = 0;
		refH = 0;
		index = 0;
		outputImages = -1;
		outputExists = false;
		duplicateNames.clear();
		duplicateMessages.clear();
		dupSummary->clear();
		imprints = QJsonArray();
		imprintRow = -1;
		refreshImprintList();
		cropSelections = QJsonArray();
		selectionRun = false;
		if(selectionBox)
		{
			QSignalBlocker block(selectionBox);
			selectionBox->setChecked(false);
		}
		refreshSelectionList();
		haveRepair = false;
		repairMode = false;
		repairStep = 0;
		repairPatches = QJsonArray();
		repairFeather = 20;
		spotMode = false;
		spotPatches = QJsonArray();
		spotFeather = 20;
		if(repairFeatherSpin)
		{
			QSignalBlocker block(repairFeatherSpin);
			repairFeatherSpin->setValue(20);
		}
		if(spotFeatherSpin)
		{
			QSignalBlocker block(spotFeatherSpin);
			spotFeatherSpin->setValue(20);
		}
		drawFrameMode = false;
		clearPair(false);
		padLeft = 0;
		padTop = 0;
		padRight = 0;
		padBottom = 0;
		manualWindow = false;
		projectName.clear();
		projectSaved = false;
		lastProjectPayload.clear();
		linkedAeoProject.clear();
		suppressAeoLink = false;
		projectNameEdit->clear();
		pendingRestore = QJsonObject();
		setBrowseChecked(false);
		view->clearImage();
		countLabel->setText(tr("Geen bronmap"));
		scanSummary->clear();
		rebuildDuplicates();
		rebuildFaults();
		updateTransport();
		paintButtons();
		if(!pendingShell.isEmpty())
		{
			const QJsonObject shell = pendingShell;
			pendingShell = QJsonObject();
			showProjectShell(shell);
			return;
		}
		if(!pendingNewProject.isEmpty())
		{
			const QString created = pendingNewProject;
			pendingNewProject.clear();
			applyNewProject(created);
			return;
		}
		setStatus(tr("Project gesloten."), false);
	},
			[this](const QString &message) {
		pendingNewProject.clear();
		pendingShell = QJsonObject();
		setStatus(message, true);
	});
}

void FrameSnedeWindow::goToFrame()
{
	if(frames.isEmpty())
	{
		setStatus(tr("Open eerst een bronmap."), true);
		return;
	}
	const int number = gotoSpin->value();
	if(number < 1 || number > frames.size())
	{
		setStatus(tr("Kies een frame tussen 1 en %1.").arg(frames.size()), true);
		return;
	}
	const int next = number - 1;
	if(next == index)
		return;
	if(skippedOnly && !faults.contains(frames.value(next)))
	{
		setStatus(tr("Frame %1 hoort niet bij de foute frames.").arg(number), true);
		return;
	}
	loadFrame(next);
}

bool FrameSnedeWindow::faultsStillInFolder() const
{
	for(int i = 0; i < frames.size(); ++i)
	{
		if(faults.contains(frames.at(i)))
			return true;
	}
	return false;
}

void FrameSnedeWindow::syncRenumberRange()
{
	if(!renumberFrom || !renumberTo)
		return;
	const int count = frames.size();
	if(count == renumberCount && renumberTo->hasFocus())
		return;
	const int start = renumberFrom->value();
	const int end = count > 0 ? start + count - 1 : start;
	if(renumberTo->value() != end)
	{
		QSignalBlocker block(renumberTo);
		renumberTo->setValue(qBound(0, end, 999999));
	}
	renumberCount = count;
}

void FrameSnedeWindow::armRenumber()
{
	if(jobActive || frames.isEmpty() || inputDir.isEmpty())
	{
		setStatus(tr("Open eerst een bronmap."), true);
		return;
	}
	if(faultsStillInFolder())
	{
		setStatus(tr("Haal eerst de foute frames uit de map."), true);
		return;
	}
	syncRenumberRange();
	const QString prefix = renumberPrefix ? renumberPrefix->text().trimmed() : QString();
	const int start = renumberFrom ? renumberFrom->value() : 1;
	const int end = renumberTo ? renumberTo->value() : 0;
	if(prefix.isEmpty())
	{
		setStatus(tr("Vul een voortekst in."), true);
		return;
	}
	if(end < start || end - start + 1 != frames.size())
	{
		setStatus(tr("Van en Tot moeten precies zoveel nummers hebben als er frames in de map staan."), true);
		return;
	}
	if(confirmKind != ConfirmRenumber)
	{
		confirmKind = ConfirmRenumber;
		armTimer->start(5000);
		paintButtons();
		setStatus(tr("Alle %1 frames krijgen de voortekst %2 en de nummers %3 tot %4. Klik nogmaals om te hernummeren.")
				.arg(frames.size()).arg(prefix).arg(start).arg(end), false);
		return;
	}
	confirmKind = ConfirmNone;
	armTimer->stop();
	paintButtons();
	startRenumber();
}

void FrameSnedeWindow::startRenumber()
{
	if(!engineReady || jobActive || frames.isEmpty() || faultsStillInFolder())
		return;
	QJsonArray faultNames;
	QHash<QString, QString>::const_iterator it = faults.constBegin();
	while(it != faults.constEnd())
	{
		faultNames.append(it.key());
		++it;
	}
	QJsonObject body;
	body.insert("prefix", renumberPrefix ? renumberPrefix->text().trimmed() : QString());
	body.insert("start", renumberFrom ? renumberFrom->value() : 1);
	body.insert("end", renumberTo ? renumberTo->value() : 0);
	body.insert("faults", faultNames);
	setStatus(tr("Frames hernummeren..."), false);
	send("POST", "/api/frame/renumber", QJsonDocument(body).toJson(QJsonDocument::Compact),
			[this](const QJsonObject &result) { applyMoved(result); },
			[this](const QString &message) { setStatus(message, true); });
}

void FrameSnedeWindow::armMove(ConfirmKind kind)
{
	if(jobActive || frames.isEmpty() || inputDir.isEmpty())
	{
		setStatus(tr("Open eerst een bronmap."), true);
		return;
	}
	QStringList names;
	if(kind == ConfirmWipe)
		names << frames.value(index);
	else
	{
		const QList<QListWidgetItem *> selected = faultList->selectedItems();
		for(int i = 0; i < selected.size(); ++i)
		{
			const int frameIndex = selected.at(i)->data(Qt::UserRole).toInt();
			const QString name = frames.value(frameIndex);
			if(!name.isEmpty() && !names.contains(name))
				names << name;
		}
		if(names.isEmpty())
			names << frames.value(index);
	}
	names.removeAll(QString());
	if(names.isEmpty())
	{
		setStatus(tr("Kies een frame."), true);
		return;
	}
	if(confirmKind != kind)
	{
		confirmKind = kind;
		armTimer->start(5000);
		paintButtons();
		if(kind == ConfirmWipe)
			setStatus(tr("Het frame verhuist naar de map Foute frames in de bronmap. Het bestand blijft daar staan. Klik nogmaals om te wissen."), false);
		else
			setStatus(tr("De gekozen frames verhuizen naar de map Foute frames in de bronmap. Het bestand blijft daar staan. Klik nogmaals om te verplaatsen."), false);
		return;
	}
	confirmKind = ConfirmNone;
	armTimer->stop();
	paintButtons();
	moveToFaultFolder(names);
}

void FrameSnedeWindow::moveToFaultFolder(const QStringList &names)
{
	if(names.isEmpty() || jobActive || inputDir.isEmpty())
		return;
	QJsonArray arr;
	for(int i = 0; i < names.size(); ++i)
		arr.append(names.at(i));
	QJsonObject body;
	body.insert("names", arr);
	body.insert("folder", QString("Foute frames"));
	send("POST", "/api/frame/remove", QJsonDocument(body).toJson(QJsonDocument::Compact),
			[this](const QJsonObject &result) { applyMoved(result); },
			[this](const QString &message) { setStatus(message, true); });
}

void FrameSnedeWindow::applyMoved(const QJsonObject &result)
{
	frames.clear();
	const QJsonArray arr = result.value("frames").toArray();
	for(int i = 0; i < arr.size(); ++i)
		frames.append(arr.at(i).toString());
	QSet<QString> present;
	for(int i = 0; i < frames.size(); ++i)
		present.insert(frames.at(i));
	QStringList nextNames;
	QStringList nextMessages;
	for(int i = 0; i < duplicateNames.size() && i < duplicateMessages.size(); ++i)
	{
		if(present.contains(duplicateNames.at(i)))
		{
			nextNames.append(duplicateNames.at(i));
			nextMessages.append(duplicateMessages.at(i));
		}
	}
	duplicateNames = nextNames;
	duplicateMessages = nextMessages;
	rebuildDuplicates();
	QHash<QString, QString> nextFaults;
	QHash<QString, QString>::const_iterator it = faults.constBegin();
	while(it != faults.constEnd())
	{
		if(present.contains(it.key()))
			nextFaults.insert(it.key(), it.value());
		++it;
	}
	faults = nextFaults;
	QHash<QString, QString> nextKept;
	it = kept.constBegin();
	while(it != kept.constEnd())
	{
		if(present.contains(it.key()))
			nextKept.insert(it.key(), it.value());
		++it;
	}
	kept = nextKept;
	index = result.value("index").toInt(0);
	if(frames.isEmpty())
		index = 0;
	else if(index >= frames.size())
		index = frames.size() - 1;
	if(skippedOnly)
	{
		if(faults.isEmpty())
		{
			skippedOnly = false;
			setBrowseChecked(false);
		}
		else if(!faults.contains(frames.value(index)))
		{
			const int first = firstFaultIndex();
			if(first >= 0)
				index = first;
		}
	}
	countLabel->setText(frames.size() == 1
			? tr("1 beeld")
			: tr("%1 beelden").arg(frames.size()));
	rebuildFaults();
	paintButtons();
	const QString message = result.value("message").toString();
	setStatus(message, false);
	if(frames.isEmpty())
	{
		view->clearImage();
		updateTransport();
		return;
	}
	loadFrame(index);
	if(result.contains("renamed") && !message.isEmpty())
		heldActionStatus = message;
}

bool FrameSnedeWindow::waitForJson(const QString &method, const QString &path, const QByteArray &body,
		QJsonObject *out, QString *error)
{
	if(baseUrl.isEmpty())
	{
		if(error)
			*error = tr("FrameSnede is nog niet gestart.");
		return false;
	}
	QNetworkRequest request(QUrl(baseUrl + path));
	request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
	QNetworkReply *reply = 0;
	if(method == "POST")
		reply = net->post(request, body.isEmpty() ? QByteArray("{}") : body);
	else
		reply = net->get(request);
	QEventLoop loop;
	QTimer timer;
	timer.setSingleShot(true);
	connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
	connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
	timer.start(8000);
	loop.exec();
	if(!timer.isActive())
	{
		reply->abort();
		reply->deleteLater();
		if(error)
			*error = tr("FrameSnede antwoordt niet.");
		return false;
	}
	timer.stop();
	const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
	const QByteArray raw = reply->readAll();
	reply->deleteLater();
	const QJsonObject obj = QJsonDocument::fromJson(raw).object();
	if(status == 0 || status >= 400)
	{
		const QString message = obj.value("error").toString();
		if(error)
			*error = message.isEmpty() ? QString::fromUtf8(raw) : message;
		return false;
	}
	if(out)
		*out = obj;
	return true;
}

void FrameSnedeWindow::send(const QString &method, const QString &path, const QByteArray &body,
		const std::function<void(const QJsonObject &)> &ok,
		const std::function<void(const QString &)> &fail)
{
	if(baseUrl.isEmpty())
	{
		fail(tr("FrameSnede is nog niet gestart."));
		return;
	}
	QNetworkRequest request(QUrl(baseUrl + path));
	request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
	QNetworkReply *reply = 0;
	if(method == "POST")
		reply = net->post(request, body.isEmpty() ? QByteArray("{}") : body);
	else
		reply = net->get(request);
	connect(reply, &QNetworkReply::finished, this, [reply, ok, fail]() {
		reply->deleteLater();
		const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
		const QByteArray raw = reply->readAll();
		if(status == 0)
		{
			fail(QObject::tr("FrameSnede antwoordt niet."));
			return;
		}
		const QJsonObject obj = QJsonDocument::fromJson(raw).object();
		if(status >= 400)
		{
			const QString message = obj.value("error").toString();
			fail(message.isEmpty() ? QString::fromUtf8(raw) : message);
			return;
		}
		ok(obj);
	});
}
