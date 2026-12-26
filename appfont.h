#ifndef APPFONT_H
#define APPFONT_H

#include <QString>

class QWidget;

// Larger text for 4K screens. The choice is stored in the application settings.
class AppFont
{
public:
	static int percent();
	static void setPercent(int percent);
	static QString family();
	static void setFamily(const QString &family);
	static void apply(QWidget *root);
	static void applyAll();

private:
	AppFont() = delete;
};

#endif
