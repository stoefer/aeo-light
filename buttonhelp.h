#ifndef BUTTONHELP_H
#define BUTTONHELP_H

class QApplication;
class QWidget;

// Short button help. When the option is off, button tips stay hidden.
class ButtonHelp
{
public:
	static void install(QApplication *app);
	static bool enabled();
	static void setEnabled(bool on);
	static void apply(QWidget *root);

private:
	ButtonHelp() = delete;
};

#endif
