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

#include <QAbstractItemView>
#include <QCheckBox>
#include <QComboBox>
#include <QDateTime>
#include <QDir>
#include <QEvent>
#include <QEventLoop>
#include <QFileDialog>
#include <QFont>
#include <QFontMetrics>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMouseEvent>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPainter>
#include <QPaintEvent>
#include <QPen>
#include <QProcess>
#include <QProcessEnvironment>
#include <QPushButton>
#include <QSet>
#include <QSignalBlocker>
#include <QSlider>
#include <QSpinBox>
#include <QSplitter>
#include <QStandardPaths>
#include <QTabBar>
#include <QTabWidget>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>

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

void paintButton(QPushButton *button, const QString &fill, const QString &ink, const QString &pressed, const QString &disabled)
{
	button->setStyleSheet(QString(
			"QPushButton { background: %1; color: %2; padding: 6px 10px; font-weight: 500; }"
			"QPushButton:hover { background: %1; }"
			"QPushButton:pressed, QPushButton[held=\"true\"] { background: %3; }"
			"QPushButton:disabled { background: %4; color: #c8c0b0; }")
			.arg(fill, ink, pressed, disabled));
}

void paintDanger(QPushButton *button)
{
	paintButton(button, "#e15b4c", "#2a0906", "#c44738", "#6a4a44");
}

void paintGold(QPushButton *button)
{
	paintButton(button, "#f0c14a", "#2a2208", "#c99a28", "#6a6248");
}

void paintOpen(QPushButton *button)
{
	paintButton(button, "#6fce8c", "#14281c", "#52b374", "#4a6a58");
}

void paintFresh(QPushButton *button)
{
	paintButton(button, "#8eb6ff", "#1a2744", "#6d97e6", "#4a5670");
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

void keepTabTextWhole(QTabWidget *tabs)
{
	QFont font = tabs->tabBar()->font();
	font.setBold(false);
	font.setWeight(QFont::Normal);
	tabs->tabBar()->setFont(font);
	QFont measure = font;
	measure.setBold(true);
	const QFontMetrics metrics(measure);
	int widest = 0;
	for(int i = 0; i < tabs->count(); ++i)
		widest = qMax(widest, metrics.boundingRect(tabs->tabText(i)).width());
	tabs->tabBar()->setExpanding(false);
	tabs->tabBar()->setElideMode(Qt::ElideNone);
	tabs->tabBar()->setUsesScrollButtons(true);
	tabs->tabBar()->setStyleSheet(QString(
			"QTabBar::tab { background: #363636; color: #e8e8e8; padding: 8px 18px;"
			" margin-right: 2px; border: 1px solid #555555; border-bottom: none;"
			" font-weight: 500; min-width: %1px; }"
			"QTabBar::tab:selected { background: #4f8cc9; color: #ffffff;"
			" border-color: #74a6d8; font-weight: 500; }"
			"QTabBar::tab:hover:!selected { background: #454545; }")
			.arg(widest + 48));
}

void paintCount(QLabel *label, bool large)
{
	label->setAlignment(Qt::AlignCenter);
	label->setWordWrap(true);
	label->setStyleSheet(large
			? QString("QLabel { background: #1f1f1f; color: #f0f0f0; border: 1px solid #555555; padding: 10px 8px; font-size: 15px; }")
			: QString("QLabel { background: #1a1a1a; color: #d8d8d8; border: 1px solid #444444; padding: 4px 6px; font-size: 11px; }"));
}

void paintEta(QLabel *label)
{
	label->setWordWrap(true);
	label->setStyleSheet("QLabel { color: #f0c14a; font-size: 12px; }");
	label->setText(QObject::tr("Resterende tijd: -"));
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
	return env;
}

} // namespace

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
		DragMoveY
	};

	std::function<void(int, int, int, int)> onOffsets;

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

protected:
	void paintEvent(QPaintEvent *)
	{
		QPainter painter(this);
		painter.fillRect(rect(), QColor(20, 20, 20));
		const QRectF dest = fitted();
		if(!image.isNull() && !dest.isNull())
		{
			painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
			painter.drawImage(dest, image);
		}
		if(showHole && !hole.isNull())
		{
			painter.setPen(QPen(QColor("#6fce8c"), 2));
			painter.setBrush(QColor(111, 206, 140, 48));
			painter.drawRect(fullToWidget(hole.x(), hole.y(), hole.x() + hole.width(), hole.y() + hole.height()));
		}
		if(haveCrop)
		{
			painter.setPen(QPen(QColor("#f0c14a"), 2));
			painter.setBrush(Qt::NoBrush);
			painter.drawRect(fullToWidget(
					anchorX + left, anchorY + top, anchorX + right, anchorY + bottom));
		}
	}

	void mousePressEvent(QMouseEvent *event)
	{
		if(event->button() != Qt::LeftButton)
			return;
		drag = hit(event->pos());
		if(drag == DragNone)
			return;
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
		drag = DragNone;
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
		if(moveCrop && box.contains(pos))
			return DragMove;
		return DragNone;
	}

	void updateCursor(const QPoint &pos)
	{
		const DragKind kind = hit(pos);
		if(kind == DragLeft || kind == DragRight || kind == DragMoveX)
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
	bool haveCrop = false;
	bool resizeEdges = false;
	bool moveCrop = false;
	DragKind drag = DragNone;
};

FrameSnedeWindow::FrameSnedeWindow(const QString &folder, QWidget *parent)
	: QDialog(parent), appFolder(folder)
{
	setWindowFlags(Qt::Window
			| Qt::WindowTitleHint
			| Qt::WindowSystemMenuHint
			| Qt::WindowMinimizeButtonHint
			| Qt::WindowMaximizeButtonHint
			| Qt::WindowCloseButtonHint);
	setWindowTitle(tr("FrameSnede"));
	resize(1180, 740);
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
	buildUi();
	startEngine();
}

void FrameSnedeWindow::buildUi()
{
	view = new FrameSnedeView(this);
	view->onOffsets = [this](int l, int r, int t, int b) {
		applyOffsets(l, r, t, b, true);
	};

	sourceEdit = new QLineEdit(this);
	sourceEdit->setReadOnly(true);
	outputEdit = new QLineEdit(this);
	outputEdit->setReadOnly(true);
	countLabel = new QLabel(tr("Geen bronmap"), this);
	processSummary = new QLabel(this);
	processSummary->setWordWrap(true);
	chooseSourceButton = new QPushButton(tr("Kies bronmap"), this);
	chooseOutputButton = new QPushButton(tr("Kies doelmap"), this);
	processButton = new QPushButton(tr("Snijd de map uit"), this);
	scanButton = new QPushButton(tr("Toon foute frames"), this);
	rescanButton = new QPushButton(tr("Her-scan foute frames"), this);
	folderButton = new QPushButton(tr("Her-scan de hele map"), this);
	restoreButton = new QPushButton(tr("Zet vorige foute frames terug"), this);
	resetButton = new QPushButton(tr("Zet lijnen op het voorstel"), this);
	stopButton = new QPushButton(tr("Stop"), this);
	prevButton = new QPushButton(tr("Vorige"), this);
	nextButton = new QPushButton(tr("Volgende"), this);
	gotoSpin = new QSpinBox(this);
	gotoSpin->setRange(1, 1);
	gotoButton = new QPushButton(tr("Ga naar"), this);
	wipeButton = new QPushButton(tr("Wis frame"), this);
	moveButton = new QPushButton(tr("Verplaats frame"), this);
	saveProjectButton = new QPushButton(tr("Bewaar project"), this);
	openProjectButton = new QPushButton(tr("Open project"), this);
	closeProjectButton = new QPushButton(tr("Close project"), this);
	projectNameEdit = new QLineEdit(this);
	projectList = new QComboBox(this);
	paintDanger(scanButton);
	paintDanger(folderButton);
	paintDanger(wipeButton);
	paintGold(rescanButton);
	paintGold(restoreButton);
	paintGold(moveButton);
	paintDanger(saveProjectButton);
	paintOpen(openProjectButton);
	paintFresh(closeProjectButton);
	paintGold(prevButton);
	paintGold(nextButton);
	paintGold(gotoButton);
	findDupButton = new QPushButton(tr("Zoek identieke frames"), this);
	extractDupButton = new QPushButton(tr("Verplaats naar dubbel"), this);
	paintDanger(findDupButton);
	paintGold(extractDupButton);
	shiftSpin = new QSpinBox(this);
	shiftSpin->setRange(0, 4000);
	shiftSpin->setSpecialValueText(tr("automatisch"));
	shiftSpin->setValue(0);
	inputCountDisplay = new QLabel(tr("Bronmap: geen map"), this);
	outputCountDisplay = new QLabel(tr("Doelmap: niet gekozen"), this);
	faultCountDisplay = new QLabel(tr("Foute frames: 0"), this);
	dupCountDisplay = new QLabel(tr("Dubbele frames: 0"), this);
	processEta = new QLabel(this);
	scanEta = new QLabel(this);
	dupEta = new QLabel(this);
	statusEta = new QLabel(this);
	dupSummary = new QLabel(this);
	dupSummary->setWordWrap(true);
	dupList = new QListWidget(this);
	dupList->setMaximumHeight(96);
	paintCount(inputCountDisplay, true);
	paintCount(outputCountDisplay, true);
	paintCount(faultCountDisplay, false);
	paintCount(dupCountDisplay, false);
	paintEta(processEta);
	paintEta(scanEta);
	paintEta(dupEta);
	paintEta(statusEta);

	sideBox = new QComboBox(this);
	sideBox->addItem(tr("Automatisch"), QString("auto"));
	sideBox->addItem(tr("Links"), QString("left"));
	sideBox->addItem(tr("Rechts"), QString("right"));
	sideBox->addItem(tr("Boven"), QString("top"));
	sideBox->addItem(tr("Onder"), QString("bottom"));
	sensitivitySlider = new QSlider(Qt::Horizontal, this);
	sensitivitySlider->setRange(0, 100);
	sensitivitySlider->setValue(sensitivity);
	sensitivityLabel = new QLabel(QString::number(sensitivity), this);
	bandSlider = new QSlider(Qt::Horizontal, this);
	bandSlider->setRange(8, 50);
	bandSlider->setValue(36);
	bandLabel = new QLabel("36%", this);
	perfLabel = new QLabel(tr("Open een bronmap. FrameSnede zoekt een licht gat in een donkere rand."), this);
	perfLabel->setWordWrap(true);

	spinLeft = new QSpinBox(this);
	spinRight = new QSpinBox(this);
	spinTop = new QSpinBox(this);
	spinBottom = new QSpinBox(this);
	spinLeft->setRange(-20000, 20000);
	spinRight->setRange(-20000, 20000);
	spinTop->setRange(-20000, 20000);
	spinBottom->setRange(-20000, 20000);
	lockBox = new QCheckBox(tr("Zet de maat vast"), this);
	cropSize = new QLabel(tr("Nog geen kader"), this);
	lineHint = new QLabel(this);
	lineHint->setWordWrap(true);
	scanSummary = new QLabel(this);
	scanSummary->setWordWrap(true);
	faultList = new QListWidget(this);
	faultList->setSelectionMode(QAbstractItemView::ExtendedSelection);
	frameLabel = new QLabel(tr("Geen frame"), this);
	frameLabel->setWordWrap(true);
	skippedBox = new QCheckBox(tr("Alleen door foute frames"), this);
	faultBrowseBox = new QCheckBox(tr("Alleen door foute frames"), this);
	statusLabel = new QLabel(this);
	statusLabel->setWordWrap(true);
	statusLabel->setMinimumHeight(36);

	QWidget *projectTab = new QWidget(this);
	QVBoxLayout *projectLayout = new QVBoxLayout(projectTab);
	QLabel *projectHint = new QLabel(
			tr("Bewaar de bronmap, de doelmap, de lijnen en de foute frames onder een naam. Zonder naam gebruikt FrameSnede de naam van de bronmap. Bewaar project en Open project in AEO-Light doen hetzelfde voor dit venster."),
			this);
	projectHint->setWordWrap(true);
	projectLayout->addWidget(projectHint);
	projectLayout->addWidget(projectNameEdit);
	projectLayout->addWidget(saveProjectButton);
	projectLayout->addWidget(projectList);
	QHBoxLayout *projectButtons = new QHBoxLayout();
	projectButtons->addWidget(openProjectButton);
	projectButtons->addWidget(closeProjectButton);
	projectLayout->addLayout(projectButtons);
	projectLayout->addStretch(1);

	QWidget *sourceTab = new QWidget(this);
	QVBoxLayout *sourceLayout = new QVBoxLayout(sourceTab);
	QHBoxLayout *sourceRow = new QHBoxLayout();
	sourceRow->addWidget(sourceEdit, 1);
	sourceRow->addWidget(chooseSourceButton);
	QHBoxLayout *outputRow = new QHBoxLayout();
	outputRow->addWidget(outputEdit, 1);
	outputRow->addWidget(chooseOutputButton);
	sourceLayout->addLayout(sourceRow);
	QHBoxLayout *bigCounts = new QHBoxLayout();
	bigCounts->addWidget(inputCountDisplay, 1);
	bigCounts->addWidget(outputCountDisplay, 1);
	sourceLayout->addLayout(bigCounts);
	QHBoxLayout *smallCounts = new QHBoxLayout();
	smallCounts->addWidget(faultCountDisplay, 1);
	smallCounts->addWidget(dupCountDisplay, 1);
	sourceLayout->addLayout(smallCounts);
	sourceLayout->addLayout(outputRow);
	sourceLayout->addWidget(processButton);
	sourceLayout->addWidget(processEta);
	sourceLayout->addWidget(processSummary);
	QLabel *dupHint = new QLabel(
			tr("Zoek identieke frames vergelijkt opeenvolgende opnames. De afwijkende opname gaat naar de map dubbel in de bronmap. De andere blijft staan."),
			this);
	dupHint->setWordWrap(true);
	sourceLayout->addWidget(dupHint);
	QHBoxLayout *shiftRow = new QHBoxLayout();
	shiftRow->addWidget(new QLabel(tr("Verschuiving in pixels"), this));
	shiftRow->addWidget(shiftSpin, 1);
	sourceLayout->addLayout(shiftRow);
	sourceLayout->addWidget(findDupButton);
	sourceLayout->addWidget(dupEta);
	sourceLayout->addWidget(dupSummary);
	sourceLayout->addWidget(dupList);
	sourceLayout->addWidget(extractDupButton);
	sourceLayout->addStretch(1);

	QWidget *perfTab = new QWidget(this);
	QFormLayout *perfForm = new QFormLayout(perfTab);
	perfForm->addRow(tr("Kant"), sideBox);
	QHBoxLayout *sensRow = new QHBoxLayout();
	sensRow->addWidget(sensitivitySlider, 1);
	sensRow->addWidget(sensitivityLabel);
	perfForm->addRow(tr("Gevoeligheid"), sensRow);
	QHBoxLayout *bandRow = new QHBoxLayout();
	bandRow->addWidget(bandSlider, 1);
	bandRow->addWidget(bandLabel);
	perfForm->addRow(tr("Zoekzone"), bandRow);
	perfForm->addRow(perfLabel);

	QWidget *lineTab = new QWidget(this);
	QFormLayout *lineForm = new QFormLayout(lineTab);
	lineForm->addRow(tr("Links"), spinLeft);
	lineForm->addRow(tr("Rechts"), spinRight);
	lineForm->addRow(tr("Boven"), spinTop);
	lineForm->addRow(tr("Onder"), spinBottom);
	lineForm->addRow(cropSize);
	lineForm->addRow(lockBox);
	lineForm->addRow(lineHint);
	lineForm->addRow(resetButton);

	QWidget *faultTab = new QWidget(this);
	QVBoxLayout *faultLayout = new QVBoxLayout(faultTab);
	faultLayout->addWidget(faultBrowseBox);
	faultLayout->addWidget(scanButton);
	faultLayout->addWidget(rescanButton);
	faultLayout->addWidget(folderButton);
	faultLayout->addWidget(restoreButton);
	faultLayout->addWidget(scanEta);
	faultLayout->addWidget(scanSummary);
	QLabel *moveHint = new QLabel(
			tr("Wis frame en Verplaats frame zetten het beeld in de map Foute frames in de bronmap. Het bestand blijft daar staan."),
			this);
	moveHint->setWordWrap(true);
	faultLayout->addWidget(moveHint);
	QHBoxLayout *moveRow = new QHBoxLayout();
	moveRow->addWidget(wipeButton);
	moveRow->addWidget(moveButton);
	faultLayout->addLayout(moveRow);
	faultLayout->addWidget(faultList, 1);

	tabs = new QTabWidget(this);
	tabs->setMinimumWidth(420);
	tabs->addTab(projectTab, tr("Project"));
	tabs->addTab(sourceTab, tr("Bronmap"));
	tabs->addTab(perfTab, tr("Perforatie"));
	tabs->addTab(lineTab, tr("Lijnen"));
	tabs->addTab(faultTab, tr("Foute frames"));
	tabs->setCurrentIndex(1);
	keepTabTextWhole(tabs);

	QHBoxLayout *transport = new QHBoxLayout();
	transport->addWidget(prevButton);
	transport->addWidget(nextButton);
	transport->addWidget(gotoSpin);
	transport->addWidget(gotoButton);
	transport->addWidget(frameLabel, 1);
	QVBoxLayout *transportCol = new QVBoxLayout();
	transportCol->addLayout(transport);
	transportCol->addWidget(skippedBox);

	QWidget *left = new QWidget(this);
	QVBoxLayout *leftLayout = new QVBoxLayout(left);
	leftLayout->setContentsMargins(0, 0, 0, 0);
	leftLayout->addWidget(view, 1);
	leftLayout->addLayout(transportCol);

	QSplitter *splitter = new QSplitter(Qt::Horizontal, this);
	splitter->addWidget(left);
	splitter->addWidget(tabs);
	splitter->setStretchFactor(0, 3);
	splitter->setStretchFactor(1, 2);

	QHBoxLayout *statusRow = new QHBoxLayout();
	statusRow->addWidget(statusLabel, 1);
	statusRow->addWidget(statusEta);
	statusRow->addWidget(stopButton);

	QVBoxLayout *root = new QVBoxLayout(this);
	root->addWidget(splitter, 1);
	root->addLayout(statusRow);

	connect(chooseSourceButton, &QPushButton::clicked, this, [this]() { chooseSource(); });
	connect(chooseOutputButton, &QPushButton::clicked, this, [this]() { chooseOutput(); });
	connect(processButton, &QPushButton::clicked, this, [this]() { startProcess(); });
	connect(stopButton, &QPushButton::clicked, this, [this]() { cancelJob(); });
	connect(scanButton, &QPushButton::clicked, this, [this]() { arm(ConfirmScan); });
	connect(rescanButton, &QPushButton::clicked, this, [this]() { arm(ConfirmRescan); });
	connect(folderButton, &QPushButton::clicked, this, [this]() { arm(ConfirmFolder); });
	connect(restoreButton, &QPushButton::clicked, this, [this]() { restoreFaults(); });
	connect(resetButton, &QPushButton::clicked, this, [this]() { resetLines(); });
	connect(prevButton, &QPushButton::clicked, this, [this]() { stepFrame(-1); });
	connect(nextButton, &QPushButton::clicked, this, [this]() { stepFrame(1); });
	connect(gotoButton, &QPushButton::clicked, this, [this]() { goToFrame(); });
	connect(gotoSpin, &QSpinBox::editingFinished, this, [this]() { goToFrame(); });
	connect(wipeButton, &QPushButton::clicked, this, [this]() { armMove(ConfirmWipe); });
	connect(moveButton, &QPushButton::clicked, this, [this]() { armMove(ConfirmMove); });
	connect(saveProjectButton, &QPushButton::clicked, this, [this]() { saveLinkedProject(); });
	connect(openProjectButton, &QPushButton::clicked, this, [this]() {
		openNamedProject(projectList->currentData().toString());
	});
	connect(closeProjectButton, &QPushButton::clicked, this, [this]() { closeLinkedProject(); });
	connect(findDupButton, &QPushButton::clicked, this, [this]() { armDuplicates(); });
	connect(extractDupButton, &QPushButton::clicked, this, [this]() { armExtract(); });
	{
		QList<QPushButton *> pressButtons;
		pressButtons << saveProjectButton << openProjectButton << closeProjectButton
				<< scanButton << rescanButton << folderButton << restoreButton
				<< wipeButton << moveButton << prevButton << nextButton << gotoButton
				<< findDupButton << extractDupButton;
		for(int i = 0; i < pressButtons.size(); ++i)
		{
			QPushButton *button = pressButtons.at(i);
			connect(button, &QPushButton::clicked, button, [button]() { rememberPress(button); });
		}
	}
	connect(lockBox, &QCheckBox::toggled, this, [this](bool checked) {
		cropLocked = checked;
		syncView();
		paintButtons();
	});
	connect(skippedBox, &QCheckBox::toggled, this, [this](bool checked) { applyBrowse(checked); });
	connect(faultBrowseBox, &QCheckBox::toggled, this, [this](bool checked) { applyBrowse(checked); });
	connect(sideBox, static_cast<void (QComboBox::*)(int)>(&QComboBox::currentIndexChanged),
			this, [this](int) {
		if(!applying && !frames.isEmpty())
			loadFrame(index);
	});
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
	connect(spinLeft, static_cast<void (QSpinBox::*)(int)>(&QSpinBox::valueChanged),
			this, [this](int value) { changeOffset(0, value); });
	connect(spinRight, static_cast<void (QSpinBox::*)(int)>(&QSpinBox::valueChanged),
			this, [this](int value) { changeOffset(1, value); });
	connect(spinTop, static_cast<void (QSpinBox::*)(int)>(&QSpinBox::valueChanged),
			this, [this](int value) { changeOffset(2, value); });
	connect(spinBottom, static_cast<void (QSpinBox::*)(int)>(&QSpinBox::valueChanged),
			this, [this](int value) { changeOffset(3, value); });
	connect(faultList, &QListWidget::itemClicked, this, [this](QListWidgetItem *item) {
		if(item)
			loadFrame(item->data(Qt::UserRole).toInt());
	});
	paintButtons();
	syncView();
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

void FrameSnedeWindow::startEngine()
{
#ifdef Q_OS_WIN
	const QString py = QStandardPaths::findExecutable("py");
	if(!py.isEmpty())
	{
		pythonProgram = py;
		pythonPrefix << "-3";
	}
	else
		pythonProgram = QStandardPaths::findExecutable("python");
#else
	pythonProgram = QStandardPaths::findExecutable("python3");
	if(pythonProgram.isEmpty())
		pythonProgram = QStandardPaths::findExecutable("python");
#endif
	if(pythonProgram.isEmpty() || appFolder.isEmpty())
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
			startServer();
			return;
		}
		if(code == 3)
		{
			setStatus(tr("FrameSnede kon niet starten. Python 3.10 of nieuwer is nodig."), true);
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
		setStatus(tr("FrameSnede kon niet starten. Python 3.10 of nieuwer is nodig."), true);
	});
	check->start(pythonProgram, pythonCommand(QStringList()
			<< "-c"
			<< "import sys\n"
			   "if sys.version_info < (3, 10):\n"
			   "    raise SystemExit(3)\n"
			   "import cv2, PIL, numpy\n"));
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
			checkPython();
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
			refreshProjects();
			if(!queuedProject.isEmpty())
			{
				const QString name = queuedProject;
				queuedProject.clear();
				openNamedProject(name);
			}
			return;
		}
		if(attempt >= 20)
		{
			setStatus(tr("FrameSnede antwoordt niet."), true);
			return;
		}
		QTimer::singleShot(250, this, [this, attempt]() { pingEngine(attempt + 1); });
	});
}

void FrameSnedeWindow::setStatus(const QString &text, bool error)
{
	statusLabel->setText(text);
	statusLabel->setStyleSheet(error ? QString("color: #e15b4c;") : QString());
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
	const bool showFolder = engineReady && !inputDir.isEmpty() && haveOffsets && anchorModeHole
			&& (count > 0 || !kept.isEmpty() || haveScanned);
	folderButton->setVisible(showFolder);
	folderButton->setEnabled(canRun);
	restoreButton->setVisible(previous);
	restoreButton->setEnabled(!jobActive && previous);
	processButton->setEnabled(canRun && !outputDir.trimmed().isEmpty());
	stopButton->setEnabled(jobActive);
	chooseSourceButton->setEnabled(engineReady && !jobActive);
	chooseOutputButton->setEnabled(!jobActive);
	sideBox->setEnabled(!frames.isEmpty() && !jobActive);
	sensitivitySlider->setEnabled(!frames.isEmpty() && !jobActive);
	bandSlider->setEnabled(!frames.isEmpty() && !jobActive);
	const bool hold = skippedOnly && !cropLocked;
	const bool lines = haveOffsets && !hold && !jobActive;
	spinLeft->setEnabled(lines);
	spinRight->setEnabled(lines);
	spinTop->setEnabled(lines);
	spinBottom->setEnabled(lines);
	lockBox->setEnabled(haveOffsets && !jobActive);
	resetButton->setEnabled(realPerf && boxOk(lastSuggestion) && !hold && !jobActive);
	skippedBox->setEnabled(!faults.isEmpty());
	faultBrowseBox->setEnabled(!faults.isEmpty());
	const bool canShift = engineReady && !frames.isEmpty() && !jobActive;
	wipeButton->setEnabled(canShift);
	moveButton->setEnabled(canShift);
	gotoButton->setEnabled(canShift);
	findDupButton->setEnabled(canRun);
	extractDupButton->setEnabled(!jobActive && !duplicateNames.isEmpty());
	extractDupButton->setVisible(!duplicateNames.isEmpty());
	dupList->setVisible(!duplicateNames.isEmpty());
	shiftSpin->setEnabled(!jobActive && !frames.isEmpty());
	saveProjectButton->setEnabled(engineReady && !jobActive && !inputDir.isEmpty());
	openProjectButton->setEnabled(engineReady && !jobActive && projectList->count() > 0);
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
		scanButton->setText(tr("Toon foute frames"));
	else
		scanButton->setText(tr("Ja, scan"));
	if(confirmKind != ConfirmRescan)
	{
		rescanButton->setText(count == 1
				? tr("Her-scan het foute frame")
				: tr("Her-scan %1 foute frames").arg(count));
	}
	else
		rescanButton->setText(tr("Ja, her-scan"));
	if(confirmKind != ConfirmFolder)
		folderButton->setText(tr("Her-scan de hele map"));
	else
		folderButton->setText(tr("Ja, hele map"));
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
	const int keptCount = kept.size();
	restoreButton->setText(keptCount == 1
			? tr("Zet het vorige foute frame terug")
			: tr("Zet %1 vorige foute frames terug").arg(keptCount));
	if(hold)
	{
		lineHint->setText(tr("Alleen door foute frames houdt de lijnen vast. Zet de maat vast om het kader te verplaatsen."));
	}
	else if(cropLocked)
	{
		lineHint->setText(tr("De lijnen schuiven niet meer los van elkaar. Sleep het kader om het te verplaatsen. De maat blijft gelijk, en het kader blijft aan de perforatie hangen."));
	}
	else
	{
		lineHint->setText(tr("Positief is rechts of omlaag vanaf de ankerhoek. Sleep een lijn om hem te zetten."));
	}
}

void FrameSnedeWindow::syncView()
{
	const bool hold = skippedOnly && !cropLocked;
	const bool canResize = haveOffsets && !hold && !cropLocked && !jobActive;
	const bool canMove = haveOffsets && !hold && cropLocked && !jobActive;
	if(realPerf)
		view->setPerforation(true, perfRect);
	else
		view->setPerforation(haveManual, manualRect);
	const int ax = (anchorModeHole && realPerf) ? anchorX : 0;
	const int ay = (anchorModeHole && realPerf) ? anchorY : 0;
	view->setCrop(haveOffsets, ax, ay, offLeft, offRight, offTop, offBottom, canResize, canMove);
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
	if(!haveOffsets)
		cropSize->setText(tr("Nog geen kader"));
	else
	{
		cropSize->setText(tr("%1 x %2 px")
				.arg(offRight - offLeft)
				.arg(offBottom - offTop));
	}
}

bool FrameSnedeWindow::applyOffsets(int left, int right, int top, int bottom, bool fromUser)
{
	if(right - left < 8 || bottom - top < 8)
		return false;
	applying = true;
	offLeft = left;
	offRight = right;
	offTop = top;
	offBottom = bottom;
	haveOffsets = true;
	if(fromUser)
		fallback = false;
	syncView();
	paintButtons();
	applying = false;
	return true;
}

void FrameSnedeWindow::applyInfo(const QJsonObject &info)
{
	fullW = info.value("width").toInt();
	fullH = info.value("height").toInt();
	const QString message = info.value("message").toString();
	const QString anchorText = info.value("anchor_text").toString();
	perfLabel->setText(anchorText.isEmpty() ? message : message + "\n" + anchorText);

	realPerf = info.value("perforation").isObject();
	haveManual = info.value("manual_perforation").isObject();
	manualRect = QRect();
	if(realPerf)
	{
		const QJsonObject perf = info.value("perforation").toObject();
		perfSide = perf.value("side").toString();
		anchorX = perf.value("anchor_x").toInt();
		anchorY = perf.value("anchor_y").toInt();
		perfRect = QRect(perf.value("x").toInt(), perf.value("y").toInt(),
				perf.value("width").toInt(), perf.value("height").toInt());
		lastSuggestion = info.value("suggestion").toObject();
	}
	else
	{
		perfSide.clear();
		anchorX = 0;
		anchorY = 0;
		perfRect = QRect();
		lastSuggestion = QJsonObject();
		if(haveManual)
		{
			const QJsonObject perf = info.value("manual_perforation").toObject();
			manualRect = QRect(perf.value("x").toInt(), perf.value("y").toInt(),
					perf.value("width").toInt(), perf.value("height").toInt());
		}
	}

	const QJsonObject suggestion = info.value("suggestion").toObject();
	if(realPerf && boxOk(suggestion) && (fallback || !haveOffsets))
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
	index = nextIndex;
	const int token = ++loadGeneration;
	updateTransport();
	selectFaultRow();
	view->clearImage();
	const QString path = QString("/api/frame?index=%1&side=%2&band=%3&sensitivity=%4")
			.arg(index)
			.arg(sideBox->currentData().toString())
			.arg(QString::number(band, 'f', 3))
			.arg(sensitivity);
	send("GET", path, QByteArray(),
			[this, token](const QJsonObject &info) {
		if(token != loadGeneration)
			return;
		applyInfo(info);
		loadPreview(info.value("preview_url").toString(), token);
	},
			[this, token](const QString &message) {
		if(token != loadGeneration)
			return;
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
	const QString name = frames.value(index);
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
	if(!gotoSpin->hasFocus())
	{
		QSignalBlocker block(gotoSpin);
		gotoSpin->setRange(1, qMax(1, frames.size()));
		gotoSpin->setValue(frames.isEmpty() ? 1 : index + 1);
	}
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
	skippedOnly = checked;
	setBrowseChecked(checked);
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
		QListWidgetItem *item = new QListWidgetItem(name + " - " + faults.value(name), faultList);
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
	return engineReady && !jobActive && !inputDir.isEmpty() && haveOffsets && anchorModeHole;
}

QString FrameSnedeWindow::jobSide() const
{
	const QString chosen = sideBox->currentData().toString();
	if(chosen != "auto")
		return chosen;
	if(realPerf)
		return perfSide;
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
	else
		startScanJob(false, true);
}

void FrameSnedeWindow::startScanJob(bool subset, bool fullFolder)
{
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
	rememberFaults();
	fullRescan = fullFolder;
	jobKind = QString("scan");
	scanEta->setText(tr("Resterende tijd: berekenen..."));
	statusEta->setText(scanEta->text());
	scanSummary->setText(subset
			? tr("Foute frames opnieuw meten...")
			: (fullFolder ? tr("Hele map opnieuw meten...") : tr("Map scannen...")));
	setStatus(scanSummary->text(), false);
	const QByteArray body = QJsonDocument(jobBody(subset)).toJson(QJsonDocument::Compact);
	send("POST", "/api/scan", body,
			[this](const QJsonObject &) {
		haveScanned = true;
		beginJob();
	},
			[this](const QString &message) {
		fullRescan = false;
		scanSummary->setText(message);
		setStatus(message, true);
	});
}

void FrameSnedeWindow::startProcess()
{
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
	outputBase = qMax(0, outputImages);
	jobKind = QString("process");
	processSummary->setText(tr("Bezig met uitsnijden..."));
	processEta->setText(tr("Resterende tijd: berekenen..."));
	statusEta->setText(processEta->text());
	setStatus(processSummary->text(), false);
	send("POST", "/api/process", QJsonDocument(body).toJson(QJsonDocument::Compact),
			[this](const QJsonObject &) { beginJob(); },
			[this](const QString &message) {
		processSummary->setText(message);
		setStatus(message, true);
	});
}

void FrameSnedeWindow::cancelJob()
{
	if(!jobActive)
		return;
	setStatus(tr("Stoppen..."), false);
	send("POST", "/api/cancel", QByteArray("{}"),
			[this](const QJsonObject &) {},
			[this](const QString &message) { setStatus(message, true); });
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
	pollTimer->stop();
	const QString kind = job.value("kind").toString();
	if(kind == "scan")
		finishScan(job);
	else if(kind == "duplicates")
		finishDuplicates(job);
	else
		finishProcess(job);
	resetEta();
	paintCounts();
	paintButtons();
	syncView();
}

void FrameSnedeWindow::showProgress(const QJsonObject &job)
{
	QString label = tr("Bezig");
	const QString kind = job.value("kind").toString();
	if(kind == "scan")
		label = (job.value("rescan").toBool() || fullRescan) ? tr("Her-scan") : tr("Scannen");
	else if(kind == "duplicates")
		label = tr("Identieke frames");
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
	statusEta->setText(eta);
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
		fullRescan = false;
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

	QHash<QString, QString> next;
	if(rescan)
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

	const QString stopped = job.value("cancelled").toBool() ? tr("Gestopt. ") : QString();
	QString summary;
	if(rescan)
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
	fullRescan = false;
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
		processSummary->setText(error);
		setStatus(error, true);
		return;
	}
	QString summary = tr("%1 frames uitgesneden, %2 overgeslagen.")
			.arg(job.value("succeeded").toInt())
			.arg(job.value("failed").toInt());
	if(job.value("cancelled").toBool())
		summary = tr("Gestopt. ") + summary;
	const QString report = job.value("report_path").toString();
	if(!report.isEmpty())
		summary += tr(" Rapport: %1").arg(report);
	processSummary->setText(summary);
	setStatus(summary, false);
	refreshOutputCount();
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
	statusEta->setText(idle);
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
	const QString side = jobSide();
	if(!readyForJob() || side.isEmpty())
	{
		setStatus(tr("Er is nog geen perforatie gevonden om de opnames te vergelijken."), true);
		return;
	}
	duplicateNames.clear();
	duplicateMessages.clear();
	rebuildDuplicates();
	QJsonObject body = jobBody(false);
	if(shiftSpin->value() > 0)
		body.insert("shift_pixels", shiftSpin->value());
	jobKind = QString("duplicates");
	dupSummary->setText(tr("Identieke frames zoeken..."));
	dupEta->setText(tr("Resterende tijd: berekenen..."));
	statusEta->setText(dupEta->text());
	setStatus(dupSummary->text(), false);
	send("POST", "/api/duplicates", QJsonDocument(body).toJson(QJsonDocument::Compact),
			[this](const QJsonObject &) { beginJob(); },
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
		dupSummary->setText(error);
		setStatus(error, true);
		return;
	}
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
		start = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
	const QString picked = QFileDialog::getExistingDirectory(this, tr("Doelmap kiezen"), start);
	if(picked.isEmpty())
		return;
	outputDir = picked;
	outputEdit->setText(outputDir);
	paintButtons();
	refreshOutputCount();
}

void FrameSnedeWindow::openSource(const QString &path)
{
	if(!engineReady || jobActive)
		return;
	QJsonObject body;
	body.insert("path", path);
	send("POST", "/api/open", QJsonDocument(body).toJson(QJsonDocument::Compact),
			[this](const QJsonObject &result) {
		const QJsonObject restore = pendingRestore;
		const bool restoring = !restore.isEmpty();
		pendingRestore = QJsonObject();
		inputDir = result.value("path").toString();
		sourceEdit->setText(inputDir);
		frames.clear();
		const QJsonArray arr = result.value("frames").toArray();
		for(int i = 0; i < arr.size(); ++i)
			frames.append(arr.at(i).toString());
		faults.clear();
		kept.clear();
		haveOffsets = false;
		fallback = true;
		anchorModeHole = false;
		haveScanned = false;
		fullRescan = false;
		skippedOnly = false;
		realPerf = false;
		haveManual = false;
		refW = 0;
		refH = 0;
		index = 0;
		lastSuggestion = QJsonObject();
		duplicateNames.clear();
		duplicateMessages.clear();
		rebuildDuplicates();
		setBrowseChecked(false);
		if(restoring)
			applyRestore(restore);
		else
		{
			projectName = QDir(inputDir).dirName();
			projectNameEdit->setText(projectName);
			projectSaved = false;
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

void FrameSnedeWindow::resetLines()
{
	if(!realPerf || !boxOk(lastSuggestion))
	{
		setStatus(tr("Er is nog geen perforatie gevonden om de lijnen aan vast te zetten."), true);
		return;
	}
	if(skippedOnly && !cropLocked)
		return;
	anchorModeHole = true;
	fallback = false;
	applyOffsets(
			lastSuggestion.value("left").toInt() - anchorX,
			lastSuggestion.value("right").toInt() - anchorX,
			lastSuggestion.value("top").toInt() - anchorY,
			lastSuggestion.value("bottom").toInt() - anchorY,
			true);
}

void FrameSnedeWindow::changeOffset(int edge, int value)
{
	if(applying)
		return;
	if(skippedOnly && !cropLocked)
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

QString FrameSnedeWindow::linkedProjectName() const
{
	return projectSaved ? projectName : QString();
}

bool FrameSnedeWindow::hasOpenFolder() const
{
	return !inputDir.isEmpty();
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
	const QJsonObject ref = project.value("reference_size").toObject();
	refW = ref.value("width").toInt();
	refH = ref.value("height").toInt();
	QSet<QString> present;
	for(int i = 0; i < frames.size(); ++i)
		present.insert(frames.at(i));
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
}

void FrameSnedeWindow::refreshProjects()
{
	if(!engineReady || baseUrl.isEmpty())
		return;
	send("GET", "/api/projects", QByteArray(),
			[this](const QJsonObject &result) {
		const QString current = projectList->currentData().toString();
		QSignalBlocker block(projectList);
		projectList->clear();
		const QJsonArray items = result.value("projects").toArray();
		for(int i = 0; i < items.size(); ++i)
		{
			const QJsonObject item = items.at(i).toObject();
			const QString name = item.value("name").toString();
			if(!name.isEmpty())
				projectList->addItem(name, name);
		}
		const QString wanted = projectName.isEmpty() ? current : projectName;
		const int pick = projectList->findData(wanted);
		if(pick >= 0)
			projectList->setCurrentIndex(pick);
		paintButtons();
	},
			[this](const QString &) {});
}

void FrameSnedeWindow::openNamedProject(const QString &name)
{
	const QString clean = name.trimmed();
	if(clean.isEmpty())
	{
		setStatus(tr("Er is geen bewaard project."), true);
		return;
	}
	if(!engineReady)
	{
		queuedProject = clean;
		return;
	}
	if(jobActive)
	{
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
			setStatus(tr("Het project heeft geen bronmap."), true);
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
	if(inputDir.isEmpty() || !haveOffsets || jobSide().isEmpty())
	{
		setStatus(tr("Open een bronmap en zet de lijnen vast voor je het project bewaart."), true);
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
	const QString message = saved.value("message").toString();
	setStatus(message.isEmpty() ? tr("Project bewaard.") : message, false);
	refreshProjects();
	return true;
}

void FrameSnedeWindow::closeLinkedProject()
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
	send("POST", "/api/close", QByteArray("{}"),
			[this](const QJsonObject &) {
		inputDir.clear();
		outputDir.clear();
		sourceEdit->clear();
		outputEdit->clear();
		frames.clear();
		faults.clear();
		kept.clear();
		haveOffsets = false;
		fallback = true;
		anchorModeHole = false;
		haveScanned = false;
		fullRescan = false;
		skippedOnly = false;
		realPerf = false;
		haveManual = false;
		refW = 0;
		refH = 0;
		index = 0;
		outputImages = -1;
		outputExists = false;
		duplicateNames.clear();
		duplicateMessages.clear();
		dupSummary->clear();
		projectName.clear();
		projectSaved = false;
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
		setStatus(tr("Project gesloten."), false);
	},
			[this](const QString &message) { setStatus(message, true); });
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
