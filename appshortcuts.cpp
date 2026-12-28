#include "appshortcuts.h"

#include <QSettings>

QVector<AppShortcut> AppShortcuts::all()
{
	QVector<AppShortcut> items;
	items.append({"new-project", QStringLiteral("Nieuw project"), QStringLiteral("Ctrl+N")});
	items.append({"open-project", QStringLiteral("Open project"), QStringLiteral("Ctrl+O")});
	items.append({"save-project", QStringLiteral("Bewaar project"), QStringLiteral("Ctrl+S")});
	items.append({"quit", QStringLiteral("Afsluiten"), QStringLiteral("Ctrl+Q")});
	items.append({"waveform-zoom", QStringLiteral("Waveform Zoom"), QStringLiteral("Ctrl+Alt+W")});
	items.append({"show-overlap", QStringLiteral("Show Overlap"), QStringLiteral("Ctrl+Alt+O")});
	items.append({"soundtrack-only", QStringLiteral("Show Soundtrack Only"), QStringLiteral("Ctrl+Alt+S")});
	items.append({"aeo-tab", QStringLiteral("AEO-Light"), QStringLiteral("F1")});
	items.append({"crop-tab", QStringLiteral("Frame crop"), QStringLiteral("F2")});
	items.append({"extract", QStringLiteral("Extractie"), QStringLiteral("Ctrl+E")});
	items.append({"test-run", QStringLiteral("Test Run"), QStringLiteral("Ctrl+T")});
	items.append({"enqueue", QStringLiteral("Queue"), QStringLiteral("Ctrl+Shift+A")});
	items.append({"last-settings", QStringLiteral("Laatste instellingen"), QStringLiteral("Ctrl+L")});
	items.append({"next-tab", QStringLiteral("Volgend tabblad"), QStringLiteral("Tab")});
	items.append({"prev-tab", QStringLiteral("Vorig tabblad"), QStringLiteral("Shift+Tab")});
	items.append({"undo", QStringLiteral("Ongedaan maken"), QStringLiteral("Ctrl+Z")});
	items.append({"redo", QStringLiteral("Opnieuw"), QStringLiteral("Alt+Z")});
	items.append({"renumber", QStringLiteral("Hernummer frames"), QStringLiteral("Ctrl+Shift+R")});
	return items;
}

QKeySequence AppShortcuts::sequence(const QString &id)
{
	QString fallback;
	const QVector<AppShortcut> items = all();
	for(int i = 0; i < items.size(); ++i)
	{
		if(items.at(i).id == id)
		{
			fallback = items.at(i).fallback;
			break;
		}
	}
	QSettings settings;
	settings.beginGroup("shortcuts");
	const QString stored = settings.value(id, fallback).toString();
	settings.endGroup();
	if(stored.trimmed().isEmpty())
		return QKeySequence(fallback);
	return QKeySequence(stored);
}

void AppShortcuts::setSequence(const QString &id, const QKeySequence &sequence)
{
	QSettings settings;
	settings.beginGroup("shortcuts");
	settings.setValue(id, sequence.toString(QKeySequence::PortableText));
	settings.endGroup();
}
