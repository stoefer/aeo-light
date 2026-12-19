#ifndef APPLANGUAGE_H
#define APPLANGUAGE_H

#include <QString>

class QApplication;

// English and Dutch for the whole window. The choice is stored in the
// application settings and applied before the first window is built.
class AppLanguage
{
public:
	static void install(QApplication *app);
	static QString code();
	static bool isDutch();
	static void setCode(const QString &code);
	static QString appName();

private:
	AppLanguage() = delete;
};

#endif
