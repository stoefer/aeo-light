#ifndef APPSHORTCUTS_H
#define APPSHORTCUTS_H

#include <QKeySequence>
#include <QString>
#include <QVector>

struct AppShortcut
{
	QString id;
	QString label;
	QString fallback;
};

class AppShortcuts
{
public:
	static QVector<AppShortcut> all();
	static QKeySequence sequence(const QString &id);
	static void setSequence(const QString &id, const QKeySequence &sequence);

private:
	AppShortcuts() = delete;
};

#endif
