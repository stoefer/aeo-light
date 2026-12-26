#include "appfont.h"

#include <QApplication>
#include <QFont>
#include <QRegularExpression>
#include <QSettings>
#include <QWidget>
#include <QWidgetList>

namespace {

bool applying = false;
int basePointSize = 0;

int clampPercent(int value)
{
	if(value >= 150)
		return 160;
	if(value >= 120)
		return 130;
	return 100;
}

int scaled(int value, int percent)
{
	if(value <= 0)
		return value;
	return qMax(1, (value * percent + 50) / 100);
}

QString scaledStyle(const QString &style, int percent)
{
	QRegularExpression size(QStringLiteral("font-size:\\s*(\\d+)(px|pt)"));
	QString out;
	int cursor = 0;
	QRegularExpressionMatchIterator it = size.globalMatch(style);
	while(it.hasNext())
	{
		const QRegularExpressionMatch match = it.next();
		out += style.mid(cursor, match.capturedStart() - cursor);
		out += QStringLiteral("font-size: %1%2")
				.arg(scaled(match.captured(1).toInt(), percent))
				.arg(match.captured(2));
		cursor = match.capturedEnd();
	}
	out += style.mid(cursor);
	return out;
}

void rememberBaseFont()
{
	if(basePointSize > 0 || !qApp)
		return;
	basePointSize = qApp->font().pointSize();
	if(basePointSize <= 0)
		basePointSize = 9;
}

void applyWidget(QWidget *widget, int percent)
{
	if(!widget)
		return;
	if(!widget->property("appFontBasePt").isValid())
	{
		const QFont font = widget->font();
		int point = font.pointSize();
		if(point <= 0 && font.pixelSize() > 0)
			point = font.pixelSize();
		if(point <= 0)
			point = basePointSize;
		widget->setProperty("appFontBasePt", point);
		widget->setProperty("appFontBasePx", font.pointSize() <= 0 && font.pixelSize() > 0);
	}
	const int base = widget->property("appFontBasePt").toInt();
	QFont font = widget->font();
	const QString chosen = AppFont::family();
	if(!chosen.isEmpty())
		font.setFamily(chosen);
	if(widget->property("appFontBasePx").toBool())
		font.setPixelSize(scaled(base, percent));
	else
		font.setPointSize(scaled(base, percent));
	widget->setFont(font);

	const QString style = widget->styleSheet();
	if(style.contains(QLatin1String("font-size:")))
	{
		if(!widget->property("appFontBaseStyle").isValid()
				|| widget->property("appFontStylePercent").toInt() != percent)
		{
			QString baseStyle = widget->property("appFontBaseStyle").toString();
			if(baseStyle.isEmpty() || widget->property("appFontAppliedStyle").toString() != style)
				baseStyle = style;
			widget->setProperty("appFontBaseStyle", baseStyle);
			const QString next = scaledStyle(baseStyle, percent);
			widget->setStyleSheet(next);
			widget->setProperty("appFontAppliedStyle", next);
			widget->setProperty("appFontStylePercent", percent);
		}
	}
}

}

int AppFont::percent()
{
	QSettings settings;
	settings.beginGroup("ui");
	const int value = settings.value("font-scale", 100).toInt();
	settings.endGroup();
	return clampPercent(value);
}

void AppFont::setPercent(int value)
{
	QSettings settings;
	settings.beginGroup("ui");
	settings.setValue("font-scale", clampPercent(value));
	settings.endGroup();
	applyAll();
}

QString AppFont::family()
{
	QSettings settings;
	settings.beginGroup("ui");
	const QString value = settings.value("font-family").toString().trimmed();
	settings.endGroup();
	return value;
}

void AppFont::setFamily(const QString &family)
{
	QSettings settings;
	settings.beginGroup("ui");
	settings.setValue("font-family", family.trimmed());
	settings.endGroup();
	applyAll();
}

void AppFont::apply(QWidget *root)
{
	if(!root)
		return;
	rememberBaseFont();
	const int scale = percent();
	applyWidget(root, scale);
	const QList<QWidget *> children = root->findChildren<QWidget *>();
	for(int i = 0; i < children.size(); ++i)
		applyWidget(children.at(i), scale);
}

void AppFont::applyAll()
{
	if(!qApp || applying)
		return;
	applying = true;
	rememberBaseFont();
	QFont font = qApp->font();
	const QString chosen = family();
	if(!chosen.isEmpty())
		font.setFamily(chosen);
	font.setPointSize(scaled(basePointSize, percent()));
	qApp->setFont(font);
	const QWidgetList windows = qApp->topLevelWidgets();
	for(int i = 0; i < windows.size(); ++i)
		apply(windows.at(i));
	applying = false;
}
