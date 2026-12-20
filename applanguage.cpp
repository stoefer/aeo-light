#include "applanguage.h"

#include <QApplication>
#include <QHash>
#include <QLocale>
#include <QSettings>
#include <QTranslator>

namespace {

struct Phrase {
	const char *source;
	const char *en;
	const char *nl;
};

#include "applanguage_phrases.inc"

class PhraseTranslator : public QTranslator
{
public:
	PhraseTranslator()
	{
		for(int i = 0; i < kPhraseCount; ++i)
			index.insert(QString::fromUtf8(kPhrases[i].source), i);
	}

	void setDutch(bool on) { dutch = on; }

	QString translate(const char *context, const char *sourceText,
			const char *disambiguation, int n) const override
	{
		Q_UNUSED(context);
		Q_UNUSED(disambiguation);
		Q_UNUSED(n);
		if(!sourceText)
			return QString();
		const QHash<QString, int>::const_iterator found =
				index.constFind(QString::fromUtf8(sourceText));
		if(found == index.cend())
			return QString();
		const char *chosen = dutch ? kPhrases[found.value()].nl : kPhrases[found.value()].en;
		if(!chosen || !chosen[0])
			return QString();
		return QString::fromUtf8(chosen);
	}

	bool isEmpty() const override { return false; }

private:
	QHash<QString, int> index;
	bool dutch = false;
};

PhraseTranslator *translator = 0;
QString currentCode = QString("en");

QString normalized(const QString &code)
{
	return code == QLatin1String("nl") ? QString("nl") : QString("en");
}

}

void AppLanguage::install(QApplication *app)
{
	QSettings settings;
	QString code = settings.value(QString("ui/language")).toString();
	if(code != QLatin1String("en") && code != QLatin1String("nl"))
		code = QLocale::system().language() == QLocale::Dutch ? QString("nl") : QString("en");
	currentCode = normalized(code);
	translator = new PhraseTranslator;
	translator->setDutch(currentCode == QLatin1String("nl"));
	app->installTranslator(translator);
}

QString AppLanguage::code()
{
	return currentCode;
}

bool AppLanguage::isDutch()
{
	return currentCode == QLatin1String("nl");
}

void AppLanguage::setCode(const QString &code)
{
	const QString next = normalized(code);
	if(!translator || next == currentCode)
		return;
	currentCode = next;
	QSettings settings;
	settings.setValue(QString("ui/language"), currentCode);
	QCoreApplication *app = QCoreApplication::instance();
	app->removeTranslator(translator);
	translator->setDutch(currentCode == QLatin1String("nl"));
	app->installTranslator(translator);
}

QString AppLanguage::appName()
{
	return QCoreApplication::translate("MainWindow", "Film restoration");
}
