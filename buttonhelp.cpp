#include "buttonhelp.h"

#include <QAbstractButton>
#include <QApplication>
#include <QCoreApplication>
#include <QEvent>
#include <QHash>
#include <QLatin1String>
#include <QSettings>
#include <QWidget>

namespace {

bool helpOn = true;

struct HelpRow {
	const char *key;
	const char *text;
};

const HelpRow kHelp[] = {
	{ "sourceButton", "Start een nieuw project en kies de bronbeelden." },
	{ "loadprojectButton", "Open een bewaard project." },
	{ "saveprojectButton", "Bewaar het huidige project." },
	{ "loadSettingsButton", "Neem instellingen over uit een bestand." },
	{ "loadLastSettingsButton", "Zet de laatst gebruikte instellingen terug." },
	{ "extractGLButton", "Snijd het geluid uit en schrijf het resultaat weg." },
	{ "testRunExportButton", "Maak een korte proef van de uitvoer." },
	{ "enqueueButton", "Zet deze taak in de wachtrij." },
	{ "extractDefaultsButton", "Bewaar deze waarden als beginwaarden voor een nieuw project." },
	{ "extractResetButton", "Zet dit onderdeel terug op de beginwaarden." },
	{ "audioOutputBrowseButton", "Kies waar het geluidsbestand komt." },
	{ "videoOutputBrowseButton", "Kies waar het videobestand komt." },
	{ "videoExportTestFfmpegButton", "Controleer of FFmpeg gevonden wordt." },
	{ "outputVideoOrientationPresetButton", "Neem de oriëntatie van het voorbeeld over." },
	{ "autoOptimizeAnalyzeButton", "Meet helderheid en contrast van het huidige frame." },
	{ "imageDefaultsButton", "Bewaar de beeldinstellingen als beginwaarden." },
	{ "imageResetButton", "Zet de beeldinstellingen terug." },
	{ "soundtrackDefaultsButton", "Bewaar de geluidsinstellingen als beginwaarden." },
	{ "soundtrackResetButton", "Zet de geluidsinstellingen terug." },
	{ "HeightCalculateBtn", "Zet de hoogte vast op de huidige meting." },
	{ "CalBtn", "IJk de meting op dit beeld." },
	{ "markinButton", "Zet het eerste frame van het bereik." },
	{ "markoutButton", "Zet het laatste frame van het bereik." },
	{ "queueExtractButton", "Verwerk alle taken in de wachtrij." },
	{ "queuePauseResumeButton", "Pauzeer de wachtrij, of ga verder." },
	{ "queueSkipCurrentButton", "Sla de huidige taak over." },
	{ "queueRetryFailedButton", "Probeer de mislukte taken opnieuw." },
	{ "queueSavePresetButton", "Bewaar de wachtrij onder een naam." },
	{ "queueLoadPresetButton", "Open een bewaarde wachtrij." },
	{ "queueDeletePresetButton", "Wis de gekozen wachtrij." },
	{ "queueImportVFBClipsButton", "Neem clips over uit de frameweergave." },
	{ "Kies bronmap", "Kies de map met de gescande frames." },
	{ "Kies doelmap", "Kies de map voor de uitgesneden frames." },
	{ "Uitsnijden", "Snijd alle frames uit met de huidige lijnen." },
	{ "Toon foute frames", "Toon de frames die bij de laatste meting fout waren." },
	{ "Zoek foute frames", "Meet de map en verzamel de frames die niet lukken." },
	{ "Her-scan foute frames", "Meet de foute frames opnieuw." },
	{ "Her-scan de hele map", "Meet alle frames opnieuw." },
	{ "Her-scan dit bereik", "Meet alleen de frames van Van tot en met Tot." },
	{ "Zet vorige foute frames terug", "Zet de vorige lijst met foute frames terug." },
	{ "Zet lijnen op het voorstel", "Zet de lijnen terug op het eerste voorstel." },
	{ "Teken frame", "Sleep een rechthoek. Die rechthoek wordt het kader." },
	{ "Stop", "Stop de lopende taak." },
	{ "Zet invoer terug", "Zet de invoer terug. Bronmap en doelmap blijven staan." },
	{ "Vorige", "Ga naar het vorige frame." },
	{ "Volgende", "Ga naar het volgende frame." },
	{ "Ga naar", "Ga naar het gekozen framenummer." },
	{ "Hernummer frames", "Geef alle frames in de map een nieuwe voortekst en een gesloten nummering van Van tot Tot." },
	{ "Wis frame", "Haal dit frame uit de reeks." },
	{ "Verplaats frame", "Zet dit frame in de map Foute frames." },
	{ "Nieuw project", "Kies een naam. De volgende acties worden in dat project bewaard." },
	{ "Bewaar project", "Bewaar bronmap, doelmap, lijnen en foute frames." },
	{ "Open project", "Open een bewaard Frame crop-project." },
	{ "Close project", "Sluit het project. De mappen blijven tot je een nieuwe bron kiest." },
	{ "Zoek identieke frames", "Zoek frames die op elkaar lijken." },
	{ "Verplaats naar dubbel", "Zet de gevonden dubbele frames apart." },
	{ "Automatische uitsnede", "Kies per frame zelf de instelling en de uitsnede." },
	{ "Zoek witte band", "Zoek uitgesneden frames met een witte verticale band links." },
	{ "Verplaats naar witte band", "Zet de gevonden frames in de map witte band." },
	{ "Bewaar formaat", "Bewaar de huidige maat en perforatie onder een naam." },
	{ "Gebruik formaat", "Neem het gekozen formaat over." },
	{ "Wis formaat", "Wis het gekozen formaat." },
	{ "Pauze", "Pauzeer de lopende taak." },
	{ "Ga verder", "Ga verder met de gepauzeerde taak." },
	{ "Maak tussenframes", "Maak tussenframes tussen dit frame en het volgende." },
	{ "Teken herstelvak", "Teken eerst de hoek die weg moet, daarna de uitsnede die die hoek vult." },
	{ "Perforatie opvullen", "Zet het opvullen van de perforatie aan of uit." },
	{ "Teken opvuldeel", "Sleep het stuk beeld dat de gekozen perforatie vult." },
	{ "Vervang opvuldeel", "Sleep een nieuw vlak. Dat vlak vervangt het vorige opvuldeel van deze kant." },
	{ "Wissen", "Wis het getekende opvuldeel van de gekozen kant." },
	{ "Wis herstelvak", "Wis de herstelvakken in de hoeken." },
	{ "Teken vulvlak", "Sleep een rechthoek op een vrije plaats. Dat vlak wordt gevuld met het beeld ernaast." },
	{ "Wis vulvlak", "Wis de vrije vulvlakken." },
	{ "Uitleg", "Toon of verberg de uitleg bij het herstelvak en het vulvlak." },
	{ "Verberg maskers", "Verberg de lijnen en vlakken op het frame. Het vlak van de gekozen optie blijft zichtbaar. De opvullingen blijven staan." },
	{ "Maak MP4", "Maak een MP4 van de uitgesneden frames in de doelmap. Tijdens het maken zie je de resterende tijd." },
	{ "Ongedaan", "Maak de vorige bewerking ongedaan. Ctrl+Z doet hetzelfde." },
	{ "Opnieuw", "Voer de ongedaan gemaakte bewerking opnieuw uit. Alt+Z doet hetzelfde." },
	{ "Kies logo", "Kies een afbeelding als logo voor het watermerk." },
	{ "Wis logo", "Haal het logo van het watermerk weg." },
	{ "Kopieer van vorig frame", "Kopieer een vlak van het vorige frame naar dezelfde plaats." },
	{ "Kopieer van volgend frame", "Kopieer een vlak van het volgende frame naar dezelfde plaats." },
	{ "Zet herstelde frames terug", "Zet de herstelde frames terug bij de andere filmframes." },
	{ "Zet beschadigde frames terug", "Zet de oude beschadigde frames terug bij de andere filmframes." },
	{ "Snij herstelde frames uit", "Snij de goedgekeurde herstelde frames uit en bewaar ze in de doelmap." },
	{ "Tekst toevoegen", "Voeg een tekstregel toe op het uitgesneden frame." },
	{ "Verwijder", "Haal de gekozen tekstregel weg." },
	{ "Toevoegen", "Zet het gekozen filter in de keten." },
	{ "Verwijderen", "Haal het gekozen filter uit de keten." },
	{ "Selectie toevoegen", "Zet het bereik van Van tot Tot bij de selecties, met de instellingen van dat moment." },
	{ "Dit frame", "Zet het frame dat je bekijkt bij de selecties, met de instellingen van dat moment." },
	{ "Omhoog", "Zet het gekozen filter een plaats hoger." },
	{ "Omlaag", "Zet het gekozen filter een plaats lager." },
	{ "Reset", "Zet deze schuif terug." },
	{ "Browse", "Kies een map of bestand." },
	{ "Load Settings", "Laad de instellingen van deze rij." },
	{ "Update Settings", "Bewaar de huidige instellingen in deze rij." },
	{ "Delete", "Haal deze rij uit de wachtrij." },
	{ "Dup", "Maak een kopie van deze rij." },
	{ "Factory Reset", "Zet dit onderdeel terug op de fabriekswaarden." },
	{ "#ffffff", "Kies de kleur van de tekst." },
};

QString prefixHelp(const QString &name)
{
	if(name.startsWith(QLatin1String("queueLoad"))
			&& name != QLatin1String("queueLoadPresetButton"))
		return QString("Laad de instellingen van deze rij.");
	if(name.startsWith(QLatin1String("queueDelete"))
			&& name != QLatin1String("queueDeletePresetButton"))
		return QString("Haal deze rij uit de wachtrij.");
	if(name.startsWith(QLatin1String("queueUpdate")))
		return QString("Bewaar de huidige instellingen in deze rij.");
	if(name.startsWith(QLatin1String("queueDuplicate")))
		return QString("Maak een kopie van deze rij.");
	if(name.startsWith(QLatin1String("queueUp")))
		return QString("Zet deze rij een plaats hoger.");
	if(name.startsWith(QLatin1String("queueDown")))
		return QString("Zet deze rij een plaats lager.");
	if(name.startsWith(QLatin1String("loadSample")))
		return QString("Laad dit geluidsvoorbeeld.");
	if(name.startsWith(QLatin1String("playSample")))
		return QString("Speel dit geluidsvoorbeeld.");
	if(name.endsWith(QLatin1String("resetButton")) || name.endsWith(QLatin1String("_resetButton")))
		return QString("Zet deze waarde terug.");
	return QString();
}

QHash<QString, QString> helpIndex()
{
	QHash<QString, QString> index;
	const int count = int(sizeof(kHelp) / sizeof(kHelp[0]));
	for(int i = 0; i < count; ++i)
		index.insert(QString::fromUtf8(kHelp[i].key), QString::fromUtf8(kHelp[i].text));
	return index;
}

QString translated(const QString &source)
{
	const QString text = QCoreApplication::translate("QDialog", source.toUtf8().constData());
	return text.isEmpty() ? source : text;
}

class HelpFilter : public QObject
{
public:
	explicit HelpFilter(QObject *parent) : QObject(parent) {}

	bool eventFilter(QObject *watched, QEvent *event) override
	{
		if(event->type() == QEvent::ToolTip && !helpOn && qobject_cast<QAbstractButton *>(watched))
			return true;
		return QObject::eventFilter(watched, event);
	}
};

HelpFilter *filter = 0;

}

void ButtonHelp::install(QApplication *app)
{
	QSettings settings;
	helpOn = settings.value(QString("ui/buttonHelp"), true).toBool();
	if(!filter)
	{
		filter = new HelpFilter(app);
		app->installEventFilter(filter);
	}
}

bool ButtonHelp::enabled()
{
	return helpOn;
}

void ButtonHelp::setEnabled(bool on)
{
	helpOn = on;
	QSettings settings;
	settings.setValue(QString("ui/buttonHelp"), helpOn);
}

void ButtonHelp::apply(QWidget *root)
{
	if(!root)
		return;
	static const QHash<QString, QString> index = helpIndex();
	const QList<QAbstractButton *> buttons = root->findChildren<QAbstractButton *>();
	for(int i = 0; i < buttons.size(); ++i)
	{
		QAbstractButton *button = buttons.at(i);
		QString key = button->objectName();
		QString source = index.value(key);
		if(source.isEmpty())
		{
			key = QString::fromUtf8(button->property("i18nSource").toByteArray());
			source = index.value(key);
		}
		if(source.isEmpty())
			source = prefixHelp(button->objectName());
		if(source.isEmpty())
			source = index.value(button->text());
		if(source.isEmpty())
			continue;
		button->setToolTip(translated(source));
	}
}
