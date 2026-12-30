# AEO-Light 3.1.189 (fork release)

Het venster heet **Film restauratie** (Engels: **Film restoration**). **AEO-Light** en **Frame crop** zijn de tabbladen bovenaan. Het menu **Frame crop** schakelt naar dat tabblad. De map `framesnede` zit naast `AEO-Light.exe`. Python 3.10 of nieuwer blijft nodig. De setup installeert Python 3.12 als die versie ontbreekt. De handleidingen `Film-restauratie-handleiding.pdf` en `Film-restoration-manual.pdf` staan in dezelfde map.

## Nieuw in 3.1.189
- Automatische uitsnede kiest per frame de rand, de kant en de gevoeligheid. Het kader valt op het filmbeeld, zonder de filmrand links.

## Eerder in 3.1.188
- Na het uitsnijden zoekt Zoek witte band in de doelmap naar frames met een witte verticale band links. Verplaats zet die frames in de map witte band in de doelmap.

## Eerder in 3.1.187
- Op een lichte 16mm-rand vindt Frame crop bij gevoeligheid 50 ook het zwakkere tweede gat. Het kader valt tussen de twee gaten, op één filmbeeld. Het groene vlak blijft op het gat en loopt niet over de lichte filmrand.

## Eerder in 3.1.186
- Kant Automatisch houdt het gat dat bij de scanrand ligt. Twee lichte vlekken in het beeld, op de perforatiesteek, trekken de uitsnede niet meer naar de andere kant.

## Eerder in 3.1.185
- Op een doorzichtige filmrand dekt Frame crop het hele perforatiegat, ook als eerst alleen de heldere kern zichtbaar is. Het anker blijft op de binnenrand, zodat een gaaf frame niet meer verschoven wordt uitgesneden.

## Eerder in 3.1.184
- Een project openen in Frame crop laadt het gekoppelde AEO-Light-project terwijl de AEO-Light-preview verborgen blijft. Het openen stopt niet meer met een melding dat het beeldvenster naar voren moet.

## Eerder in 3.1.183
- Exporteren met audio en video maakt de uitvoermap als die nog ontbreekt. Als het WAV-bestand toch niet kan worden geopend, noemt de melding het pad. Die fout heet niet meer alleen een annulering.

## Eerder in 3.1.182
- Op Beeldverwerking zijn Analyseer huidige frame en Factory Reset zo breed als hun tekst. Analyseer huidige frame is groen, Factory Reset is rood.
- Witbalans, Negatief, Scanframe, Draaien en de frame-schuif staan in het paneel Witbalans & Rotatie. Draaien staat onder Scanframe. De knoppen heten Startpunt en Eindpunt.

## Eerder in 3.1.181
- Op het tabblad Foute frames kan de hele bronmap opnieuw worden genummerd, van Van tot Tot, met een nieuwe voortekst. De knop en de toets werken pas als de foute frames uit de map zijn gehaald. De nummering sluit dan de gaten, zodat een later export de reeks weer aaneengesloten leest.

## Eerder in 3.1.180
- Een map met genummerde beelden laadt de hele reeks. Wisselt de bestandsnaam van drie naar vier of vijf cijfers, of ontbreekt een nummer, dan stopt het laden niet meer bij dat punt. Frame in en Frame uit gaan tot het laatste geladen frame, zodat ook een nummer van vijf cijfers kan worden ingetypt.

## Eerder in 3.1.179
- Frame in en Frame uit kunnen weer met het toetsenbord worden ingetypt. Een klik in het veld selecteert het getal, zodat een nieuw frame het oude vervangt. Frame uit bleef anders op het laatste frame staan, omdat een extra cijfer boven dat maximum werd geweigerd. De tijdcode van Frame in hoort weer bij Frame in.

## Eerder in 3.1.178
- De schuifknoppen op A/V-track hebben de kleur van de lijn die ze verzetten. De schuifbanen zelf zijn grijs, zodat de knoppen beter opvallen.
- Op een hoog paneel, zoals bij 4K, staan de regels van Optisch geluid en Video verder uit elkaar en vullen ze het paneel. Op een lager paneel, zoals bij HD, blijven de regels dichter bij elkaar zodat alles op het beeld past.

## Eerder in 3.1.177
- De export stopt niet meer met "Frame out of range: 2" wanneer de bron maar één frame heeft, of wanneer het exportbereik buiten de geladen frames valt. AEO-Light meldt dan hoeveel frames echt geladen zijn.
- Frame in en Frame uit blijven binnen de geladen bron. Een opgeslagen videobron opent opnieuw als video, ook als het project nog PNG als formaat bewaarde.

## Eerder in 3.1.176
- De eerste video-export wacht tot FFmpeg klaar is met starten. Een trage eerste start stopt de export niet meer met een time-out.
- Bij het exporteren van een video met geluid blijft de resterende tijd meetellen terwijl de video wordt gecodeerd. De gele tijdweergave blijft binnen het venster.

## Eerder in 3.1.175
- Knoppen en tabbladen tonen hun hele tekst. Beeldverwerking, Instellingen importeren en Laatste instellingen laden blijven volledig leesbaar.
- De tab-balk is hoger, zodat de rand van de resterende tijd boven de preview blijft.

## Eerder in 3.1.174
- De tab-balk is hoog genoeg om de resterende tijd volledig te tonen, met de rand van het display erbij.

## Eerder in 3.1.173
- De resterende tijd in de tab-balk is groot en geel. De frametellers zijn groter en houden hun kleuren.
- AEO-Light toont dezelfde grote resterende tijd tijdens exporteren en andere lange bewerkingen.

## Eerder in 3.1.172
- De tweede referentie volgt de rand van het perforatiegat. Dekt het gestreepte vlak het gat niet helemaal, sleep of vergroot het vlak dan tot het gat gedekt is.

## Eerder in 3.1.171
- Bewaar project legt de AEO-Light-instellingen bij het project vast. Open project zet die instellingen terug.
- Het groene perforatievlak blijft binnen het beeld. Zet perforatie terug zoekt het gat opnieuw als het vlak zoek is.

## Eerder in 3.1.170
- Op Perforatie kiest Filmformaat 8mm, Super 8, 16mm, 16mm dubbele perforatie, S16mm, 35mm of 70mm. Staat het tweede referentiegat niet op de juiste plaats, dan zet Frame crop het op de standaardafstand van dat formaat, gelijk aan het eerste vlak.

## Eerder in 3.1.169
- Vindt Frame crop het tweede referentiegat niet, dan blijft Tweede referentie aan. Sleep het gestreepte vlak op dat gat en laat los. De afstand blijft daarna gelden. Vindt een later frame één van de twee gaten, dan blijft de positie behouden.

## Eerder in 3.1.168
- Het overzicht Instellingen op Extract A/V gebruikt de vrije ruimte onder het paneel, zodat er minder gescrold hoeft te worden.
- Beeldverhouding en resolutie zetten dezelfde frame-afmetingen in Frame crop, tabblad Frames. Een aanpassing van Breedte of Hoogte daar past de beeldmaat in AEO-Light meteen aan. De uiteindelijke afmetingen blijven in beide gelijk.
- Een MP4 met optisch geluid toont het optische geluidsspoor niet in het filmbeeld.

## Eerder in 3.1.167
- Een project dat je in AEO-Light of in Frame crop opent, staat meteen in beide programma's klaar om te bewerken.
- Staat dat project al open in AEO-Light, dan laadt Frame crop het zonder AEO-Light opnieuw te openen.

## Eerder in 3.1.166
- Audio output WAV kan aan of uit. Staat WAV uit en Output video aan, dan start de video toch met het geluidsspoor.
- De groene knop heet Exporteren. Daarnaast staan Pauze, Stop en Ga verder. Onderaan Extract A/V staat een overzicht van de instellingen, met Afdrukken.
- In HD wordt het linkerpaneel breder, zodat de knoppen en labels leesbaar blijven.
- De Windows-build van 3.1.165 stopte tijdens het compileren. 3.1.166 bouwt die exportbediening wel.

## Eerder in 3.1.164
- Bij het openen van een project blijft het beeld niet te helder. Een project zonder eigen beeldlook start neutraal, dezelfde stand als Image Proc, Image Presets, Neutraal.
- AEO-Light stabiliseert eerst met de perforatie van Frame crop, volgens kant, rand, gevoeligheid en zoekstrook. Picture-strip blijft de tweede stabilisatiemethode.

## Eerder in 3.1.163
- Het linkerpaneel van AEO-Light toont de instellingen weer. In 3.1.162 bleef dat paneel leeg.

## Eerder in 3.1.162
- AEO-Light heeft links een paneel voor alle instellingen. Dat paneel past zich aan de beschikbare breedte aan, ook in HD.
- Rechts staat het previewpaneel. Onderaan zitten een schuif voor de frames en knoppen met een pijl naar links en naar rechts.

## Eerder in 3.1.161
- Het AEO-Light-paneel stopt aan de rand van de preview. De bediening gebruikt de breedte die links overblijft.

## Eerder in 3.1.160
- Onder **Voorkeuren**, **Standaardmappen**, kiest **Frame crop-projecten** de map voor Frame crop-projecten.
- **Nieuw project** in AEO-Light en in Frame crop bewaart het project in die map en opent daarna de bronmap uit **Bronscans**.

## Eerder in 3.1.159
- De preview krijgt de rechterhelft van het scherm. Het AEO-Light-paneel staat links en blijft leesbaar.
- Groepstitels liggen niet meer over de eerste regels van de bediening.

## Eerder in 3.1.158
- Op HD- en 4K-schermen vult het AEO-Light-paneel de ruimte tot de preview en tot de onderkant van het scherm.
- Subpanelen en knoppen krijgen meer breedte, zodat teksten en velden elkaar niet overlappen en niet rechts worden afgekapt.

## Eerder in 3.1.157
- Bij lettergrootte **Groot** blijven de teksten van AEO-Light leesbaar op een HD-scherm.
- Op HD- en 4K-schermen staat de preview dichter bij de AEO-Light-panelen.
- **Open project** in Frame crop laat de AEO-Light-preview verborgen.

## Eerder in 3.1.156
- **Voorkeuren** toont weer de tabbladen. **Algemeen** opent met thema, lettertype, lettergrootte en vensterlayout. **Sneltoetsen** staat ernaast.

## Eerder in 3.1.155
- De velden **Framesnede** en **Resterende tijd** hebben de hoogte van de tabbladen.
- **Select language** opent de taalkeuze. Dezelfde keuze staat in **Voorkeuren**.
- In **Voorkeuren** staan thema, lettertype, lettergrootte en de sneltoetsen.

## Eerder in 3.1.154
- Onder **Voorkeuren** kan **Vensterlayout** het tweede scherm gebruiken voor een preview op volledig scherm.
- Dezelfde keuze kan AEO-Light op het ene scherm en Frame crop op het andere scherm zetten, zonder volledige preview.
- Op Frame crop blijft de AEO-Light-preview verborgen, zodat die de tabbladen niet meer overlapt.

## Eerder in 3.1.153
- Bij het openen van een project laden AEO-Light en Frame crop allebei. De preview van elk deelprogramma is alleen zichtbaar op het eigen tabblad.

## Eerder in 3.1.152
- Op **Perforatie** snijdt **Snij herstelde frames uit** de goedgekeurde herstelde frames uit en bewaart ze in de doelmap.

## Eerder in 3.1.151
- Op Frame crop staan de scanstatus, de resterende tijd en **Stop** rechts bovenaan, boven de tabbladen.
- Onder **Voorkeuren** kiest **Lettertype** een groter lettertype voor alle teksten. Dat is bedoeld voor 4K-schermen.

## Eerder in 3.1.150
- Op Frame crop staan de kaders **Foute frames**, **Dubbele frames** en **Her-scan** op het tabblad **Foute frames**.

## Eerder in 3.1.149
- **Nieuw project** in AEO-Light blijft open nadat de naam is gekozen.
- Het AEO-Light-project en het Frame crop-project worden in dezelfde map bewaard.

## Eerder in 3.1.148
- In de lijst **Bewaarde projecten** vragen **Delete** en **Wis project** eerst om bevestiging. **Annuleren** laat het project staan.

## Eerder in 3.1.147
- AEO-Light en Frame crop gebruiken één projectnaam.
- **Nieuw project** in AEO-Light maakt meteen ook het Frame crop-project aan.
- De doelmap van Frame crop wordt de bron van AEO-Light zodra daar beelden in staan.
- De AEO-Light-instellingen worden in hetzelfde project bewaard als de uitsnede.

## Eerder in 3.1.146
- **Nieuw project** vraagt een naam. Daarna worden de volgende acties in dat project bewaard.

## Eerder in 3.1.145
- In de lijst **Bewaarde projecten** wist **Delete** het gekozen project. Een tweede druk bevestigt dat. Rechtsklikken geeft **Wis project**, **Hernoemen** en **Rangschikken**. Rangschikken kan op naam, nieuwste eerst, omhoog of omlaag.

## Eerder in 3.1.144
- Vindt Frame crop geen perforatie, dan blijven het kader en het groene vlak op de vorige plaats en volledig binnen het beeld.
- De bewaarde projecten staan in een lijst onder het kader **Project**. Een klik kiest een project. **Open project** leest het gekozen project.

## Eerder in 3.1.143
- Op **Foute frames** kun je elk fout frame eerst corrigeren. **Bewaar correctie** houdt het kader en de perforatie van dat frame. **Plaats gecorrigeerde frames terug** snijdt de gecorrigeerde frames uit met die bewaarde stand en haalt de gelukte frames van de lijst.

## Eerder in 3.1.142
- **Tweede referentie** zet het gestreepte vlak op het andere gat. Het vlak schuift niet meer een gat omhoog of opzij als dat gat aan de zijkant ligt.

## Eerder in 3.1.141
- Op het tabblad **Frames** kun je de breedte en de hoogte van de uitsnede in pixels ingeven. De rand bij de perforatie blijft staan.

## Eerder in 3.1.140
- Een perforatie wordt opnieuw gezocht als de zoekzone smaller is dan het gat, of als een breed licht beeld de donkere rand te licht maakt. Een eerder getoond vlak houdt de zoekkant niet meer vast. Een vlak dat je zelf op een gat zet, blijft de zoekkant bepalen.

## Eerder in 3.1.139
- Elke selectie bewaart het frame, het kader en de perforatie van dat moment. Een klik op de selectie zet die stand terug. **Uitsnijden** gebruikt bij **Alleen de selecties** dat bewaarde frame en die perforatie.

## Eerder in 3.1.138
- Een zwak gat in een lichte filmrand wordt gevonden, ook als de scanrand donkerder is dan de film. Het tweede gat op dezelfde kant wordt meegenomen.
- Ligt een gat tegen de scanrand en is het daardoor afgesneden, dan blijft het kader aan het hele gat op die kant hangen.

## Eerder in 3.1.137
- Een licht gat in een lichte filmrand wordt ook bij hoge gevoeligheid gevonden.
- Zet je het groene perforatievlak met de hand op een gat, dan volgt de kant dat vlak. **Tweede referentie** zoekt daarna het andere gat vanaf dat vlak.

## Eerder in 3.1.136
- Elke selectie bewaart de uitsnede, de filters, de inprint en het watermerk van dat moment. **Uitsnijden** gebruikt bij **Alleen de selecties** die bewaarde instellingen per selectie.
- De lijst toont de filters als afkorting, bijvoorbeeld **kl** voor Color YUV en **zww** voor grijswaarden. Een klik op een selectie zet die instellingen terug.

## Eerder in 3.1.135
- Op het tabblad **Inprint** hebben plaats, transparantie, grootte, omlaag, van frame en tot frame van de tekst elk een schuif. De schuiven van de frames volgen het aantal frames in de map.

## Eerder in 3.1.134
- **Selectie toevoegen** en **Dit frame** zetten frames in een lijst. Met **Alleen de selecties** snijdt **Uitsnijden** al die selecties in één run uit.
- Elke selectie toont wanneer die verwerkt is.

## Eerder in 3.1.133
- Links dubbelklikken op een filter onder **Beschikbaar** zet het onder **Actief**. Links dubbelklikken op een filter onder **Actief** zet het terug.
- In het kader **Uitsnijden** staan **Uitsnijden**, **Pauze**, **Ga verder** en **Stop** bovenaan. **Zet invoer terug** staat tussen **Ongedaan** en **Opnieuw**.

## Eerder in 3.1.132
- Op het tabblad **Inprint** hebben plaats, transparantie, grootte, logo grootte en omlaag van het watermerk elk een schuif.

## Eerder in 3.1.131
- Automatisch contrast negeert de donkerste en lichtste procent. Een witte inprint of een paar stofjes houden het uitgesneden frame daardoor niet vlak.
- De inprint komt na de filters, net als in het voorbeeld.

## Eerder in 3.1.130
- Elk subpaneel klapt samen als je op de titel klikt. Een tweede klik opent het weer.
- Het tabblad **Lijnen** heet nu **Frames**.

## Eerder in 3.1.129
- Helderheid, contrast, gamma, verzadiging, verscherpen, vervagen, ruisonderdrukking, uitsnede en formaat hebben een schuif naast het getal.

## Eerder in 3.1.128
- **Wissen** wist het opvuldeel en is dof rood.
- **Kopieer van vorig frame** is dof blauw.
- **Zet herstelde frames terug** is bruin. **Zet beschadigde frames terug** is blauw.
- De tekst van **Bronmap** is rood. De tekst van **Doelmap** is groen.

## Eerder in 3.1.127
- De rode knop bij de tekst heet **Verwijder**.
- **Omhoog** en **Omlaag** zijn grijs.
- De gekleurde knoppen hebben een matter uitzicht, zoals op **Exporteren**.

## Eerder in 3.1.126
- **Bewaar formaat**, **Wis logo**, **Weg**, **Wis frame** en **Verwijderen** zijn rood.
- **Teken frame**, **Her-scan de hele map** en **Her-scan dit bereik** zijn blauw.
- **Beschikbaar** is groene tekst. **Actief** is rode tekst.
- **Toevoegen** is groen. **Omhoog** is oranje. **Omlaag** is lichter groen.

## Eerder in 3.1.125
- **Bewaar project** is rood. **Project sluiten** is donkerrood.
- **Kies bronmap** is lichtblauw. **Kies doelmap** is donkerder blauw.
- De zoekknoppen zijn lichter groen. **Pauze** is oranje. **Ga verder** is lichtblauw.
- Invoervelden blijven leesbaar in de donkere modus, ook als ze uit staan.

## Eerder in 3.1.124
- Knoppen en displays hebben weer een vlakke 2D-rand. Elke knop is iets groter dan zijn eigen tekst. De knoppen staan op één hoogte en op dezelfde linkerlijn.
- De tellers van **Bronmap** en **Doelmap** hebben geen gekleurde achtergrond meer. De tekst is vet. Alle tellers en displays hebben datzelfde kader, ook de resterende tijd.
- **Stop** is rood. Knoppen die een actie starten zijn groen. **Pauze** blijft groen.

## Eerder in 3.1.123
- Frame crop opent op **Project**.
- De knoppen zijn smaller en allemaal even groot, naar de langste tekst. Knoppen, invoervelden en displays hebben een 3D-rand.
- Gelijke functies staan samen in een subpaneel.

## Eerder in 3.1.122
- Naast de perforatielijst staat de actieve hoek: **LB**, **LO**, **RB** of **RO**. In het Engels is dat **UL**, **BL**, **UR** of **BR**. Bij **Automatisch** volgt dat veld de hoek die nu getekend wordt.

## Eerder in 3.1.121
- De herstel- en vulknoppen staan op **Perforatie**, onder de perforatie-instellingen. De statusregel en **Stop** blijven onder de tabbladen.
- **Tab** gaat naar het volgende Frame crop-tabblad. **Shift+Tab** gaat terug.
- **F1** opent **AEO-Light**. **F2** opent **Frame crop**.

## Eerder in 3.1.120
- **Teken opvuldeel** loopt drie stappen: uitsnijden, over de perforatie plaatsen, links klikken om te bevestigen. Het gele kader blijft daarbij vast.
- **Automatisch** in de perforatielijst gaat links-boven, links-onder, rechts-boven, rechts-onder. Het actieve vlak heeft een rode rand. Rechts klikken gaat een stap terug.

## Eerder in 3.1.119
- Een vulvlak neemt het beeld ernaast over in dezelfde stand.
- Sleep in het kader om de uitsnede te verplaatsen.
- **Zachte rand** en **Zachte rand vulvlak** beginnen op 20.
- **Verberg maskers** verbergt de lijnen en vlakken. Het vlak van de gekozen optie en de opvullingen blijven zichtbaar.

## Eerder in 3.1.118
- **Rand** heeft **Automatisch**. Tijdens meten en uitsnijden kiest elk frame zelf de donkere of de doorzichtige perforatierand.

## Eerder in 3.1.117
- Een getekend opvuldeel en een vulvlak kun je verslepen en aan de randen groter of kleiner maken.
- **Kopieer van vorig frame** en **Kopieer van volgend frame** zetten een vlak op precies dezelfde plaats. Het herstel komt in **fixed frames**, het origineel in **Beschadigde frames**.
- **Zet herstelde frames terug** zet die frames terug bij de film. **Zet beschadigde frames terug** zet de oude frames terug.

## Eerder in 3.1.116
- **Ongedaan** en Ctrl+Z zetten de vorige bewerking terug. **Opnieuw** en Alt+Z voeren die bewerking weer uit.
- Op **Inprint** zet **Watermerk** tekst, een logo, of allebei op elk uitgesneden frame.
- **Maak MP4** toont de resterende tijd terwijl het bestand geschreven wordt.

## Eerder in 3.1.115
- De lijst bij **Teken opvuldeel** heeft **Links-boven**, **Links-onder**, **Rechts-boven** en **Rechts-onder**.
- Elke hoek houdt haar eigen getekende vlak. Een vlak voor rechts-boven vult rechts-onder niet, en omgekeerd.

## Eerder in 3.1.114
- Een nieuw getekend opvuldeel vervangt het vorige vlak van dezelfde kant. Na het tekenen blijft **Sleep het opvuldeel** aan, zodat je meteen opnieuw kunt slepen.

## Eerder in 3.1.113
- **Teken opvuldeel** werkt voor perforaties boven, onder, links en rechts. Elke kant heeft een eigen getekend vlak.

## Eerder in 3.1.112
- **Perforatie opvullen** kan uit. Elk gat in het kader wordt gevuld met een stuk beeld van ongeveer dezelfde grootte als dat gat.
- **Teken opvuldeel** laat je voor links en rechts zelf het stuk kiezen. **Zachte rand** vervaagt die overgang.

## Eerder in 3.1.111
- **Stop** tijdens **Zoek foute frames** laat de lijnen en het perforatievlak van het huidige frame staan. Een mislukte hermeting zet het groene vlak niet meer tegen de scanrand.

## Eerder in 3.1.110
- Frames die bij het uitsnijden worden overgeslagen, gaan naar de map **overgeslagen** in de bronmap.
- Staat er al een rapport van een eerdere uitsnede, dan gaan die overgeslagen frames bij het openen van de doelmap ook naar die map.

## Eerder in 3.1.109
- Op **Exporteren** maakt **Maak MP4** een MP4 van de uitgesneden frames in de doelmap. **Framesnelheid** staat standaard op 24.
- Op het tabblad **Frame crop** gebruikt Frame crop het hele venster. De AEO-Light-preview blijft op het tabblad **AEO-Light**.

## Eerder in 3.1.108
- `Film-restauratie-Setup.exe` installeert het programma op een andere computer, met een snelkoppeling in het startmenu.
- Ontbreekt Python 3.10 of nieuwer, dan installeert de setup Python 3.12 en de bibliotheken van Frame crop.

## Eerder in 3.1.107
- De uitleg onder **Zachte rand** en **Zachte rand vulvlak** staat direct onder die velden. De tabbladen krijgen de vrijgekomen ruimte.
- De knop **Uitleg** klapt die teksten in en uit.

## Eerder in 3.1.106
- Het tabblad **Bronmap** heet **Exporteren**.
- Het rechterpaneel is zo breed als de tabbladen samen. Het voorbeeld neemt de vrijgekomen plaats in.
- Herstelvak, vulvlak, tussenframes en de bijbehorende tekst staan in het rechterpaneel. Knoppen en velden blijven breed genoeg voor hun tekst.

## Eerder in 3.1.105
- Elk tabblad van Frame crop is breed genoeg voor de hele titel. **Project**, **Bronmap**, **Foute frames** en de andere titels blijven volledig leesbaar.

## Eerder in 3.1.104
- De tabbladen van Frame crop zijn smaller. Elk tabblad is zo breed als zijn eigen tekst, zodat **Foute frames** en **Filters** leesbaar blijven.
- De perforatievulling komt links en rechts een beetje voorbij de binnenrand van het gat. De onderrand blijft gelijk.

## Eerder in 3.1.103
- Het venster heet **Film restauratie**, in het Engels **Film restoration**.
- **Help** rechts bovenaan zet een korte uitleg bij de knoppen aan of uit. Het menu **Help** opent de handleiding.
- De handleiding staat in het zip-bestand, in het Nederlands en in het Engels.

## Eerder in 3.1.102
- **Teken vulvlak** zet een rechthoek op een vrije plaats in het kader. Dat vlak wordt gevuld met het beeld ernaast.
- **Vulbereik** bepaalt van welk frame tot welk frame die vulling geldt. **Zachte rand vulvlak** vervaagt de overgang.

## Eerder in 3.1.101
- **Tweede perforatievlak** tekent, als je het aanvinkt, een tweede groen vlak op de gekozen kant: links, rechts, boven of onder.
- Sleep een zijde van dat vlak om de rand te zetten. Links en rechts volgt de vulling van de perforatiestrook die rand.

## Eerder in 3.1.100
- De perforatiestrook wordt ook links gevuld als die rand iets lichter is dan de andere kant.
- De gekozen gevoeligheid blijft gelden voor het anker. Alleen de overkant zoekt verder als die rand net te licht is.

## Eerder in 3.1.99
- De uitsnedelijnen mogen links en rechts een deel van de perforatie meenemen.
- Die strook wordt over de volle hoogte gevuld met het beeld ernaast. **Zachte rand** vervaagt de overgang.

## Eerder in 3.1.98
- Tabblad **Filters** heeft **Color YUV**, met vlaggen Y, U en V, **AutoWhite**, **AutoGain**, clip naar het TV-bereik en Levels.
- Helderheid, contrast en gamma hebben **Automatisch**. Color YUV zet AutoWhite en AutoGain standaard aan.

## Eerder in 3.1.97
- Tabblad **Filters** past een keten toe op alle frames bij het uitsnijden.
- Beschikbaar zijn onder meer uitsnede, formaat, draaien, spiegelen, grijswaarden, helderheid, contrast, gamma, verzadiging, verscherpen, vervagen, ruisonderdrukking en omkeren.
- **Toon filters op het beeld** laat het resultaat in het kader zien.

## Eerder in 3.1.96
- Onder het voorbeeldvenster staat een schuif om door de frames te gaan.
- **Teken herstelvak** is oranje. Eerst sleep je de grootte in een hoek van het kader, daarna de uitsnede die die hoek vult. Dat kan in de vier hoeken tegelijk.

## Eerder in 3.1.95
- **Stop** staat in Bronmap, naast **Zet invoer terug**. Die reset zet de invoer weer op de beginwaarden. Bronmap en doelmap blijven staan.
- **Zichtbaar beeld als referentie** gebruikt de lijnen en de perforatie van het beeld in beeld. Kies **Alle frames** of **Dit bereik**.

## Eerder in 3.1.94
- **Foute frames** staat links naast **Zoek foute frames**. **Dubbele frames** staat links naast **Zoek identieke frames**. Beide tellers zijn kleiner.
- De her-scan staat onderaan, onder de resterende tijd van het zoeken naar identieke frames.

## Eerder in 3.1.93
- **Uitsnijden**, **Zoek foute frames**, **Her-scan de hele map**, **Her-scan dit bereik** en **Zoek identieke frames** hebben **Pauze** en **Ga verder**.
- Op Bronmap staat **Zoek foute frames** boven de her-scan. Die knop zoekt de foute frames in de hele map.
- **Her-scan dit bereik** is oranje.

## Eerder in 3.1.91
- De app heette **Film Transfer**, in het Nederlands **Filmoverdracht**.
- Kies **English** of **Nederlands** rechts bovenaan, naast de tabbladen, of bij Voorkeuren. De keuze blijft bewaard.

## Eerder in 3.1.90
- Een bewaard AEO-Light-project en een Frame crop-project blijven aan elkaar gekoppeld. Open je het ene, dan opent het andere mee.

## Eerder in 3.1.89
- **Tweede referentie** gebruikt de andere perforatie als het gekozen gat ontbreekt of te zwak is. Het kader blijft op dezelfde plek.
- De schakelaar staat bij de perforatie, met **Wisselgevoeligheid**. 0 wisselt alleen als een gat ontbreekt. Hoger wisselt ook bij een zwakke meting.
- De lijnen en beide perforatievierkanten moeten aan elkaar vastzitten. Zet je de referentie aan, dan gaat **Fixeer afmetingen** mee aan. Zet je die vastzetting uit, dan gaat de tweede referentie uit.

## Eerder in 3.1.88
- Het tabblad, het menu en de venstertitel heten **Frame crop**.

## Eerder in 3.1.87
- **Zachte rand** bij het herstelvak laat de overgang vervagen. 0 houdt een harde lijn. Dezelfde waarde gaat mee bij het uitsnijden.

## Eerder in 3.1.86
- **Uitsnijden**, **Her-scan** en **Zoek identieke frames** werken zodra de bronmap open is en de lijnen vaststaan, ook als Automatisch op dit frame geen gat meet.
- Bewaar project gebruikt diezelfde lijnen.

## Eerder in 3.1.85
- Het groene vlak dekt de perforatie tot de rand, niet alleen de heldere kern.
- Sleep een zijde van dat vlak, of gebruik **Groene rand links/rechts/boven/onder**, om de rand bij te stellen. Het kader volgt die hoek.

## Eerder in 3.1.84
- **Teken frame** zet het kader met een rechthoek op het beeld.
- Het groene perforatievenster kun je verschuiven en van rand veranderen. Het kader blijft aan die hoek hangen, ook op de volgende frames.

## Eerder in 3.1.83
- **Rand** in FrameSnede: **Doorzichtige rand** zoekt een gat dat helderder is dan de gekleurde film. **Donkere rand** blijft het lichte gat in het zwart. De uitsnede hangt aan dezelfde hoek.

## Eerder in 3.1.82
- Bovenaan staan de tabbladen **AEO-Light** en **FrameSnede**. FrameSnede opent in hetzelfde venster.

## Eerder in 3.1.81
- **Inprint** laat meteen tekst typen. De tekst verschijnt op het voorbeeld en gaat mee bij het uitsnijden.
- **Teken herstelvak** zet een rechthoek over het wit van de perforatie en het zwart erboven of eronder. Dat stuk wordt vervangen door het beeld er vlak naast.

## Eerder in 3.1.80
- **Uitsnijden** is groen.
- De bronmap-telling is rood, de doelmap-telling groen. Foute frames en dubbele frames zijn donkerrood met lichte tekst.
- **Van** en **Tot** zijn grijze displays. **Her-scan dit bereik** staat eronder.

## Eerder in 3.1.79
- **Fixeer afmetingen** vervangt *Zet de maat vast* en staat in een gouden kader.
- **Bewaar formaat** onthoudt de afmetingen en de perforatie. De lijst laat een formaat opnieuw gebruiken of wissen.
- **Her-scan de hele map** en **Her-scan dit bereik** staan bij Bronmap en bij Foute frames.
- **Inprint** zet tot negen teksten op de uitsnede. **Maak tussenframes** schat de beweging over hoogstens 4 frames.

## Eerder in 3.1.78
- **Zoek identieke frames** staat weer onder Bronmap. **Verplaats naar dubbel** zet de afwijkende opname in de map `dubbel`.
- Onder Bronmap staan het aantal frames in de bronmap en in de doelmap. Daaronder, kleiner, het aantal foute frames en het aantal dubbele frames.
- Scan, her-scan, uitsnijden en het zoeken naar identieke frames tonen de resterende tijd.

## Eerder in 3.1.77
- Een aangeklikte tab houdt de volledige naam, ook **Project**, **Bronmap** en **Foute frames**.
- Knoppen op Project en Foute frames worden even donkerder als je ze aanklikt.
- **Alleen door foute frames** staat bij de lijst en onder het beeld. Vorige en Volgende lopen dan alleen langs die frames.
- **Vorige**, **Volgende** en **Ga naar** zijn goud.

## Eerder in 3.1.76
- De tab heet **Foute frames** en blijft helemaal leesbaar.
- **Wis frame** en **Verplaats frame** zetten het beeld in de map `Foute frames` in de bronmap. Het bestand blijft daar staan. Beide vragen een tweede klik.
- **Ga naar** springt naar een framenummer. **Bewaar project**, **Open project** en **Close project** zitten in het venster en in het menu FrameSnede.
- **Save Project** en **Open Project** in AEO-Light bewaren en openen het FrameSnede-project mee.

## Eerder in 3.1.75
- **Start FrameSnede** opent een venster: bronmap, perforatie, lijnen, uitsnijden, foute frames en her-scan.
- Het groene gat blijft staan. De gouden lijnen hangen aan de ankerhoek. **Zet de maat vast** verschuift het kader zonder de maat te veranderen.
- Her-scan meet alleen de foute frames, of de hele map. De lijst van voor die scan kun je terugzetten.
- Een scan of her-scan vraagt een tweede klik (`Ja, scan`, `Ja, her-scan`, `Ja, hele map`).

## Eerder in 3.1.74
Het menu FrameSnede startte de bediening nog in de browser.

## Nieuw in 3.1.74
- Menu **FrameSnede** met **Start FrameSnede**.
- Op Windows opent dat `starten.bat`. Op andere systemen start `python3 -m framesnede`.
- De Windows-release neemt de map `framesnede` mee.

## Eerder in 3.1.73

Deze 3.1.73 patchrelease bewaart de Image Proc-instellingen in het projectbestand.

## Nieuw in 3.1.73
- Desaturatie, contrast, helderheid en schaduwbalans worden opgeslagen, apart voor Optisch geluid en voor Beeld.
- Bij het openen komt de gekozen stand terug, ook als automatisch kleur op frames aanstaat.
- Ook de export-, video- en rotatie-instellingen die eerder alleen als programma-standaard werden onthouden, zitten nu in het project.

## Eerder toegevoegd in 3.1.72
- De waarschuwing bij te weinig schijfruimte heeft een knop **Andere schijf voor tijdelijke bestanden**.
- Na het kiezen van een map wordt de controle opnieuw gedaan. Audio en video blijven op de gekozen exportlocatie.
- De gekozen map wordt onthouden en ook gebruikt door de wachtrij, de test-run en het uitpakken van een videobron.

## Eerder toegevoegd in 3.1.71
- De gekleurde sliderbalk is een lijn van 2 px, dezelfde dikte als Video stabilisatie en Horizontale stabilisatie.
- De kleur van elke lijn blijft gelijk.

## Eerder toegevoegd in 3.1.70
- Soundtrack links is magenta, rechts is rood. Picture Strip is geel. Het zoekgebied is lichtblauw.
- Frame Pitch Start is wit, Frame Pitch End is paars. Search Size is een lichtere paars, want die zet de breedte van die band.
- Video Frame Top is cyaan, Video Frame Bottom is oranje.

## Eerder toegevoegd in 3.1.69
- **Wit aanwijzen** zet de kleurbalans op een lichte plek die wit of grijs hoort te zijn.
- **Schaduw aanwijzen** haalt paars (of een andere zweem) uit de donkere delen, zonder de lichte delen opnieuw te kleuren.
- De kleurbalans-sliders lopen nu van 0.25 tot 4.00, zodat een sterke zweem niet meer op 2.00 blijft hangen.

## Eerder toegevoegd in 3.1.68
- **Regeling voor** staat bovenaan Image Proc: **Optisch geluid** of **Beeld**.
- Optisch geluid blijft het geluidsspoor regelen. Beeld regelt het gebied tussen de Picture Strip-lijnen.
- Bij het omschakelen worden de sliders van de huidige stand bewaard en daarna de andere stand geladen.

## Eerder toegevoegd in 3.1.67
- **Helderheid** en **Contrast** staan direct onder B balance, in dezelfde sliderlijst, zonder apart vak.
- Negative, Desaturate en Calibrate sluiten direct aan op die lijst.
- **Set as Default**, **Reset Section** en **Factory Reset** staan helemaal onderaan Image Proc.

## Eerder toegevoegd in 3.1.66
- **Helderheid** en **Contrast** werken in de preview en in de gerenderde exportframes.
- **Image Proc presets**: vaste correcties voor rode, gele, groene en blauwe zweem, plus helderder, donkerder en meer of minder contrast. **Opslaan** bewaart de huidige Image Proc-waarden als persoonlijke preset.
- **Automatische kleur/contrast/helderheid** staat onderaan Image Proc, boven de drie knoppen.
- Auto kleur en auto contrast zijn apart aan of uit te zetten.
- **Kleurniveau** en **Contrastniveau** (0-100%) bepalen hoe sterk het gekozen profiel ingrijpt. 100% is de volle sterkte van Conservatief, Standaard of Sterk.

## Eerder toegevoegd in 3.1.65
- Scan Frame, de afspeelslider, Set In/Out en Rotate staan op **Image Proc**.

## Eerder toegevoegd in 3.1.64
- Het voltooiingsvenster na extractie blijft boven het hoofdvenster en de preview.
- **OK** en **View Log** sluiten dat venster. De exportmap opent pas daarna, zodat die het venster niet bedekt.

## Eerder toegevoegd in 3.1.63
- **Extract A/V**: View options blijven volledig leesbaar. De afspeelslider houdt een normale breedte en staat onder de tabs, niet meer over de view-opties.
- Sampleknoppen en **Auto Load Settings** blijven helemaal zichtbaar onder View options.
- **Queue**: Import, Stop en de presetknoppen staan op een eerste regel, Pause/Skip/Retry/Extract op een tweede. Lange labels gebruiken twee regels tekst en een iets kleiner lettertype.

## Eerder toegevoegd in 3.1.62
- Opstartcrash opgelost: de view-opties worden verplaatst naar **Extract A/V** zonder de bestaande layout te verwijderen.

## Eerder toegevoegd in 3.1.61
- Gestapelde sliders en invoervelden in **Soundtrack + Picture Strip**, **Frame Pitch** en **Video** krijgen een vaste minimale rijhoogte, zodat tekst en sliders niet meer over elkaar vallen.
- Het A/V-blok groeit mee met die rijen. **Set as Default**, **Reset Section** en **Factory Reset** blijven direct eronder.
- **View options** staan nu in de tab **Extract A/V**.
- Sampleknoppen en **Auto Load Settings** staan nu ook in **Extract A/V**.
- Horizontale breedtes blijven ongewijzigd.

## Eerder toegevoegd in 3.1.60
- Verdere HD-layout finetuning voor de A/V-track tab:
  - extra verticale ruimte voor Optical Audio, Frame Pitch en Video blokken
  - grotere verticale spacing en binnenmarges tussen labels, sliders en invoervelden
  - actieknoppen onderaan de sectie schuiven netjes mee naar beneden
- Horizontale uitlijning/breedtes blijven ongewijzigd.

## Eerder toegevoegd in 3.1.59
- Buildfix voor Windows release pipeline:
  - compilefout opgelost (`std::max(int, unsigned int)`) in de nieuwe linker-zoekzone code.
  - gevolg: release-workflow kan opnieuw succesvol bouwen en publiceren.

## Eerder toegevoegd in 3.1.58
- **Linker lijn zoekgebied** toont nu ook de effectieve zoekbreedte (`w`) naast de px-waarde.
- In de preview wordt de linker zoekzone nu subtiel visueel aangeduid, met zichtbare begin/eindgrenzen.
- **Set as Default** geeft nu directe bevestiging:
  - korte statusmelding in de statusbalk
  - knopfeedback (`Saved`) met visuele highlight
  - extra guard als A/V-track defaults zonder geladen bron worden opgeslagen.

## Eerder toegevoegd in 3.1.57
- Nieuwe optie in **Picture Strip**: **Linker lijn zoekgebied** (px).
  - bepaalt hoe breed rond de linker gele lijn gezocht wordt.
- Nieuwe perforatie-bewuste stabilisatie in **Video**:
  - **Perforatie-bewust** (aan/uit)
  - **Polarity**: Auto / White on Black / Black on White
  - **Verticale perforatie lock** + **Max Y shift**
- Stabilisatie gebruikt nu perforatiecontrast als extra anker voor rustiger X en Y correctie op moeilijk materiaal.
- Nieuwe perforatie-instellingen worden opgeslagen in defaults, queue-presets en `.aeo` projectbestanden.

## Eerder toegevoegd in 3.1.56
- Nieuwe kleurcorrectie in **Image Processing**:
  - **R balance**
  - **G balance**
  - **B balance**
- Bereik per kanaal: **0.00 - 2.00** (standaard **1.00**).
- Praktisch voor oude film met rode kleurzweem:
  - rood onderdrukken via lagere R balance
  - groen/blauw subtiel versterken via hogere G/B balance
- Correctie wordt toegepast in zowel **preview** als **video-export**.
- RGB-balancewaarden worden opgeslagen in defaults, queue-presets en `.aeo` projectbestanden.

## Eerder toegevoegd in 3.1.55
- Nieuwe optie in **Video instellingen**: **Beeldverhouding (DAR)**.
- Ondersteunt zowel standaard als filmische/anamorfische presets, o.a.:
  - 1:1, 4:3, 16:9, 16:10, 5:4
  - 1.37, 1.66, 1.85, 2.00, 2.20
  - 2.35, 2.39 (**Anamorphic Scope**), 2.40, 2.55, 2.66, 2.76
- MP4/MOV/MKV export past de gekozen verhouding toe via `setdar` in de FFmpeg-filterchain.
- DAR-keuze wordt onthouden in settings en zichtbaar in export summary + TXT/JSON exportrapport.

## Eerder toegevoegd in 3.1.54
- JPG/PNG bronframes worden nu geladen via een interne mapping van **framenummer -> exact bestandspad** (`resolvedFramePathByNumber`).
- Hierdoor is het laden niet meer afhankelijk van gereconstrueerde pattern-bestandsnamen bij probleemgevallen.
- Voorkomt extra “Cannot open ... File not found” scenario’s bij afwijkende naam-/padpatronen.

## Eerder toegevoegd in 3.1.53
- Extra single-frame fallback: JPG/PNG worden bij 1-frame bron nu geladen via het exacte originele bronpad (zonder afhankelijkheid van afgeleid sequence-pattern).
- Dit voorkomt “File not found” door pattern-opbouw bij specifieke bestandsnamen of padstructuren.

## Eerder toegevoegd in 3.1.52
- Source sequence-detectie herschreven met Qt-bestandslisting voor robuustere verwerking van scanner-JPG reeksen.
- Verbeterde UTF-8 padafhandeling voor JPG/PNG source-open.
- Veiliger opbouw van interne source-pattern strings (`name/path/fnbuf`), inclusief escape van `%` in bestandsnamen.
- Uitgebreide parserdiagnose bij laadfouten: popup toont nu onderliggende redenen per bronparser (DPX/TIFF/JPG/PNG/WAV/Video).

## Eerder toegevoegd in 3.1.51
- Betere bron-auto-detectie: als gekozen filefilter niet exact matcht, probeert AEO-Light nu automatisch alternatieve bronparsers i.p.v. direct te falen.
- MP4 fallback in builds zonder ingebouwde libav: video wordt via `ffmpeg` naar tijdelijke PNG-frames gedecodeerd en daarna geladen.
- Extra robuustheid voor pad/encoding bij bronopenen (UTF-8 overdracht).
- Tijdelijke frame-mappen uit video-fallback worden automatisch opgeruimd.

## Eerder toegevoegd in 3.1.50
- Fix: JPG-bronnen met niet-strikte sequence-naam worden nu veilig geaccepteerd als single-frame bron in plaats van geweigerd.
- Fix: sequence-scan voor beeldreeksen vergelijkt extensies nu case-insensitive (`.jpg`/`.JPG` mix werkt).
- Fix: wanneer geen geldige sequence kan worden afgeleid, valt AEO-Light automatisch terug op een single-frame source.

## Eerder toegevoegd in 3.1.49
- Fix: JPG/PNG import herkent nu het echte beeldformaat op basis van bestandsinhoud i.p.v. enkel extensie.
- Hierdoor worden scannerbestanden met afwijkende/extensie-onzekere naming voortaan correct geaccepteerd als de inhoud geldig is.
- Duidelijkere foutmelding wanneer een bestand wel `.jpg`/`.png` heet maar inhoudelijk geen geldig JPEG/PNG is.

## Eerder toegevoegd in 3.1.48
- Layout-tuning voor tab/paneelverhoudingen op kleinere en grotere schermen (HD/FHD/4K).
- Handmatige override in Preferences:
  - **UI-layout resolutieprofiel** = **Auto / HD / FHD / 4K-UHD**.
- Nieuwe statusbalk-badge met actief profiel:
  - **Layout: Auto->FHD** of **Layout: 4K (forced)**.
- Nieuwe mini-optie in Preferences om de layoutprofiel-badge te tonen/verbergen.
- Tabs beter leesbaar gemaakt in het sub-paneel:
  - full-width tabverdeling
  - kortere labels zonder afkapping waar mogelijk.

## Eerder toegevoegd in 3.1.47
- **Project relink-flow** bij ontbrekende bron:
  - kies direct een vervangend bestand, of selecteer een map om automatisch te zoeken (incl. submappen)
  - herlink gebeurt veilig, met tip om project opnieuw op te slaan
- **Autosave + herstel na onverwachte afsluiting**:
  - periodieke snapshot van sessie-instellingen
  - bij onclean vorige sessie verschijnt prompt om de vorige sessie te herstellen
- **Factory Reset** toegevoegd naast **Reset Section** voor:
  - Soundtrack / Frame Pitch / Video-crop
  - Image Processing
  - Extract / Audio / Output
- Nieuwe File-menu acties:
  - **Project Health Check** (bron/output/ffmpeg/schijfruimte)
  - **Herstel standaard vensterlayout**

## Eerder toegevoegd in 3.1.46
- Crashfix: laden van een `.aeo` project faalt nu veilig wanneer de bronbestanden ontbreken of verplaatst zijn.
- Bij ontbrekende bron verschijnt nu een duidelijke foutmelding i.p.v. app-crash.
- Projectinstellingen worden niet meer verder toegepast als de bron niet succesvol kan worden geopend.
- Extra null-guards toegevoegd in de project-load flow om dereference-crashes te voorkomen.

## Eerder toegevoegd in 3.1.45
- Fix: **Reset Section** laadt nu opnieuw de opgeslagen defaults uit **Set as Default** i.p.v. harde fabriekswaarden.
- Geldt voor:
  - Soundtrack / Frame Pitch / Video-crop sectie
  - Image Processing sectie
  - Extract / Audio / Output sectie
- Resultaat: “Set as Default” en “Reset Section” werken nu logisch samen zoals verwacht.

## Eerder toegevoegd in 3.1.44
- Preferences vergroot nu automatisch extra in hoogte wanneer de General-opties niet volledig in beeld passen.
- Save/Discard-zone en tabgebied schalen daarbij consistent mee.
- Resultaat: de opties kunnen doorlopen tot aan de onderrand van het subpaneel (geen onnodige verticale slider als schermruimte volstaat).

## Eerder toegevoegd in 3.1.43
- Embedded preview-dock krijgt nu automatisch een betere breedte op basis van bronverhouding.
- Nieuwe voorkeur in **Preferences**: **Lock preview aspect strictly (embedded preview)**.
- Met strict lock actief blijft de embedded previewbreedte hard vergrendeld op een ratio-veilige waarde.
- Zonder strict lock blijft een veilige minimum-breedte actief zodat de preview niet tot een smalle strook inzakt.
- Aspect-bescherming wordt ook opnieuw toegepast bij hoofdvenster-resize en na aanpassen van Preferences.

## Eerder toegevoegd in 3.1.42
- Hotfix: Preferences forceert nu een bruikbare minimumhoogte, ook wanneer een oudere (te kleine) opgeslagen venstergrootte wordt hersteld.
- Onderpaneel met Save/Discard en het tabgebied schalen nu consequent mee met de effectieve dialoghoogte.
- Resultaat: geen afgedekte instellingen meer onderaan in de General-tab.

## Eerder toegevoegd in 3.1.41
- Fix: General-instellingen raken niet meer verborgen achter het subpanel-kader.
- General-tab gebruikt nu een scrollbare inhoud zodat extra opties altijd bereikbaar blijven.
- Preferences opent standaard hoger voor betere zichtbaarheid van opties.
- Preferences onthoudt nu de laatst gebruikte venstergrootte en -positie.

## Eerder toegevoegd in 3.1.40
- Nieuwe voorkeur in **Preferences**: **Preview insluiten in hoofdpaneel (beta, herstart aanbevolen)**.
- Embedded preview opent als subpaneel (dock) in het hoofdvenster als deze optie actief is.
- In embedded mode is een subtiele **BETA**-header met tooltip toegevoegd.
- Nieuwe kleurinstelling voor de BETA-badge:
  - **Automatisch op basis van thema**
  - Paars / Blauw / Groen / Oranje / Rood / Grijs
- Badgekleur wordt nu **live** bijgewerkt na themawissel (zonder bron heropenen).
- Eerste opstart blijft HD-vriendelijk met split-workflow als veilige standaard.

## Eerder toegevoegd in 3.1.39
- Stabiliteitsfix voor hulplijnen bij Frame Pitch afregeling:
  - de **paarse lijn** volgt nu voorspelbaar de manuele Frame Pitch End-slider
  - geen onverwachte grote sprongen meer door auto-detect herpositionering
- Nieuwe view-optie:
  - **Show Auto-Detect Line** toont een aparte **groene** auto-detect referentielijn
- Nieuwe mini-legenda in View options met kleurbetekenis:
  - wit = Pitch Start
  - paars = Pitch End
  - groen = Auto-detect
  - cyaan/oranje = Video Top/Bottom

## Eerder toegevoegd in 3.1.38
- CI buildfix voor Windows/Qt5 strict compile:
  - report-schrijfmethodes niet langer `const` zodat intern loggen (`Log()`) geldig compileert
  - lost de CI-fout op (`passing 'const MainWindow' as 'this' argument discards qualifiers`)

## Eerder toegevoegd in 3.1.37
- Qt5-compatibiliteitsfix in `mainwindow.ui`:
  - `contentsMargins`-blok vervangen door expliciete `left/top/right/bottomMargin` properties
  - lost de CI-fout op (`uic: Unexpected element left`) tijdens Windows package-build

## Eerder toegevoegd in 3.1.36
- Queue batch processing:
  - **Pause/Resume** tijdens lopende batch
  - **Skip current** item zonder batch volledig te stoppen
  - veiligere batch-afhandeling met guard tegen dubbel starten en exception-safe reset
- Uitgebreide batchrapportering:
  - status + rapporten met **processed/pending/success/failed/skipped**
  - **min/max/gemiddelde** tijd per item + topsnelheidsindicatie
  - fouttypes met aantallen, gesorteerd op frequentie, inclusief **top failure**
- Veel rijkere batch-resultaten popup:
  - acties voor **retry/requeue** (gefaalde, overgeslagen, of alle niet-gelukte)
  - directe acties: **open laatste rapport**, **open rapportmap**, **kopieer rapportpaden**
  - kopieeracties: **statusregel**, samenvatting, fouttypes, details, JSON en volledig **support-pakket**
- Betere support-output:
  - JSON en tekst bevatten nu rapportpaden + rapportmap
  - runtime metadata toegevoegd: **appversie, Qt-versie, OS**
  - duidelijkere feedback bij queue-limiet (geaccepteerd vs. afgevallen items)

## Eerder toegevoegd in 3.1.35
- Nieuwe voorkeur in **Preferences**: **License agreement na eerste acceptatie niet meer tonen**.
- Nieuwe **Exportprofielen per doel** in Video instellingen:
  - **Snelle review**
  - **Web share**
  - **Archiefkwaliteit**
  - + automatische terugval naar **Aangepast** bij manuele wijzigingen.
- Uitgebreide rapportering:
  - single-export rapporten (**TXT/JSON**) met settings, outputpaden en duur
  - queue-batch rapporten uitgebreid met totale duur + gemiddelde tijd per item
- Queue batch verbeteringen:
  - live voortgang met **% + ETA**
  - eindstatus met **totale duur + gemiddelde tijd/item**
  - per-item detailregels met **framebereik + duur + foutreden**
  - foutpopup met:
    - retry van gefaalde items
    - kopieer details naar klembord
    - bewaar details als tekstbestand
    - samenvatting per fouttype met aantallen
- Extra export-waarschuwingen:
  - ontbrekend video-outputpad
  - container/extensie mismatch
  - FPS-mismatch tussen bronhint en gekozen frame rate

## Eerder toegevoegd in 3.1.34
- Presets/workflow:
  - instellingen-presets opslaan/laden/verwijderen
  - knop voor laatst gebruikte instellingen
  - reset per sectie verbeterd
- Video-export gemak:
  - output bestandsnaam-template met tokens (bv. `{source}_{datetime}`)
  - keuze **automatisch nummeren** of **overschrijven**
  - optie **open map na export**
- Test Run:
  - extra presets (**5 sec / 20 sec / 1 min**)
  - loop test-run met instelbaar aantal herhalingen
  - test zonder definitief wegschrijven (tijdelijke bestanden)
- UI/bruikbaarheid:
  - compacte UI-modus
  - subtiele help-iconen met tooltip
  - zoekveld in Preferences om opties snel te filteren
- Veiligheid/kwaliteit:
  - preflight check op schijfruimte voor export
  - FFmpeg testknop + duidelijke status
  - basis integriteitscheck na export
- Queue:
  - queue-item dupliceren
  - queue-item omhoog/omlaag verplaatsen
  - **stop na huidig item** bij batch-extractie

## Eerder toegevoegd in 3.1.33
- Nieuwe voorkeur in **Preferences**: **Toon helptekst in de app** (geldt app-breed).
- Tabnaam aangepast naar **Audio- & Video-track Settings**.
- Actieve tab heeft nu een duidelijkere highlight-kleur (licht en donker thema).

## Eerder toegevoegd in 3.1.32
- Helptekst bij Audio kwaliteit is subtieler gemaakt (kleiner + grijzer).
- Nieuwe checkbox **Toon helptekst** om de audio-helpregels te verbergen/tonen.
- Voorkeur voor helptekst-zichtbaarheid blijft bewaard na herstart.

## Eerder toegevoegd in 3.1.31
- Ultra-korte push/pull tuningtip onder Frame Pitch / Search Size voor sneller afregelen.

## Eerder toegevoegd in 3.1.30
- Adaptieve hoofd-UI-schaal is teruggezet naar de vaste standaardlayout om leesproblemen te vermijden.
- Previewvenster-layoutinstellingen (single/dual monitor gedrag) blijven behouden.
- Vensterstatus (positie/grootte/maximized/fullscreen) blijft bewaard na herstart.

## Eerder toegevoegd in 3.1.29
- UI-inhoud schaalt nu mee met de effectieve vensterruimte (ook buiten fullscreen), zodat lege ruimte beter benut wordt.
- Tekstgroei werd veiliger gemaakt (sub-lineair, met limiet) om overlap te voorkomen.
- Schaal activeert pas bij zinvolle venstergroei boven de basismaten.

## Eerder toegevoegd in 3.1.28
- Grote UI-schaal wordt nu alleen toegepast in fullscreen-achtige layout-situaties.
- In normale venstermodus blijft de UI op standaardgrootte om overlap van tekst/controls te vermijden.
- Vensterstatus (positie/grootte/maximized/fullscreen) wordt nu bewaard en hersteld na herstart.

## Eerder toegevoegd in 3.1.27
- In split/fullscreen monitor-layouts werd de minimale UI-breedte verhoogd zodat het UI-venster op 4K niet te smal wordt.
- Hierdoor wordt de bestaande tekst- en sliderschaal in de praktijk beter zichtbaar en bruikbaar.

## Eerder toegevoegd in 3.1.26
- In fullscreen monitor-layouts schalen hoofdpanelen in het UI-venster proportioneel mee zodat de beschikbare ruimte beter benut wordt.
- Tekst en slider-controls schalen nu mee in grote vensters voor betere leesbaarheid.
- Schaal wordt direct opnieuw toegepast na aanpassen van vensterlayout-instellingen in Preferences.

## Eerder toegevoegd in 3.1.25
- 1-monitor split gebruikt nu de schermruimte slimmer zodat UI en preview zo veel mogelijk **even hoog** blijven, met behoud van de film-beeldverhouding.
- In 1-monitor split kan de breedte van het UI-venster dynamisch variëren om de preview-verhouding correct te houden.
- Adaptieve UI-schaal toegevoegd: bij groter UI-venster schalen tekst en sliders mee op.

## Eerder toegevoegd in 3.1.24
- **Exit** toegevoegd in het **File** menu (met **Ctrl+Q**).
- Nieuwe **Vensterlayout**-modus in Preferences:
  - **Standaard (monitor-onafhankelijk)**
  - **1 monitor split (UI + preview)**, ook bruikbaar op systemen met 2 monitoren via **Doelmonitor**
  - **2 monitoren (gescheiden)** met **Swap vensters tussen monitor 1 en 2**
- Eenvoudig terugkeren naar de standaard vrije layout via Preferences.

## Eerder toegevoegd in 3.1.23
- Nieuwe **Resolutie**-keuze in Video instellingen tot en met **4K UHD**.
- Nieuwe vensterindeling-opties in Preferences:
  - bij 2 monitoren: hoofdvenster op scherm 1, preview op scherm 2
  - bij 1 monitor: split-layout die het volledige HD/UHD-scherm benut
- Nieuwe presets voor audiokwaliteit:
  - **Audio kwaliteit** (met video-audio bitrate)
  - **Audio only kwaliteit** (enkel sampling rate + bit depth, los van video)

## Eerder toegevoegd in 3.1.22
- Progress pop-up toont nu **verstreken tijd**, **verwacht totaal** en **resterende tijd** tijdens wegschrijven van WAV en/of MP4.
- Knoppen **Test Run** en **Extract** hebben nu een verschillende kleur zodat de acties direct duidelijk zijn.

## Eerder toegevoegd in 3.1.21
- Bugfix in adaptieve video-crop driftberekening: de uitsnede volgt nu de gedetecteerde frame-separatielijn met correcte richting.
- Minder kans dat een deel van het beeld van het frame erboven/eronder in de output verschijnt bij drift.

## Eerder toegevoegd in 3.1.20
- Tab hernoemd naar **Extract Audio/Video**.
- Opties die voordien in een popup stonden, zitten nu rechtstreeks in deze tab:
  - audio output pad
  - video output aan/uit + video output pad
  - A/V offset-correctie (16mm, 26 frames)
  - video-oriëntatie (Spiegel H/V + rotatie + preset “Oriëntatie zoals preview”)
- Vanuit hetzelfde venster kan je nu meteen audio en/of video exporteren zonder extra popup.
- Deze output-instellingen worden onthouden (laatst gebruikte waarden en paden).

## Eerder toegevoegd in 3.1.19
- Nieuwe tab **Video instellingen** (tussen Image Processing en Extract Audio) voor altijd bereikbare video-opties.
- Compressie/formaat-instellingen in de nieuwe tab:
  - Simple export mode: **Snel / Standaard / Kwaliteit / Ultra kwaliteit**
  - container: **MP4 / MOV / MKV**
  - output-formaat: **H.264 / HEVC / MPEG-4**
  - encoder-preset, video-kwaliteit en audio-bitrate
- Laatst gebruikte video-instellingen worden onthouden tot je ze wijzigt.
- Preview window schaalt nu mee naar ongeveer dezelfde hoogte als de UI, met behoud van beeldverhouding.

## Eerder toegevoegd in 3.1.18
- Preview window wordt op gelijke hoogte naast het hoofdvenster geplaatst.
- Sub-panel titels staan nu vet (bold) in zowel light als dark theme.
- Frame Pitch Start/End fijner af te stellen:
  - verbeterde koppellogica zodat sliders elkaar minder tegenwerken
  - waarden met 3 decimalen voor preciezere feedback
  - extra tiptekst voor exacte uitlijning via pijltjestoetsen

## Eerder toegevoegd in 3.1.17
- Nieuw **Video/Audio venster...** in het extract-scherm met aparte geavanceerde instellingen:
  - container: **MP4 / MOV / MKV**
  - output-formaat: **H.264 / HEVC / MPEG-4**
  - video-kwaliteit, encoder-preset en audio-bitrate
- Nieuwe **Simple export preset: Ultra kwaliteit** (minimum artefacten, groter bestand)

## Eerder toegevoegd in 3.1.16
- Main window/layout vergroot zodat Soundtrack-secties niet meer afgekapt of overlappend staan.
- Extra visuele omkadering in Soundtrack Settings:
  - apart kader voor **Soundtrack + Picture Strip**
  - apart kader voor **Frame Pitch + Search Size**
- Hotfix: overlap opgelost in de Soundtrack Settings-groep.
- Hotfix: License Agreement terug goed leesbaar in dark theme.
- Sterkere stabiliteit bij laden/verwerken van frame-reeksen  
- Betere video-export workflow  
- Progress-bar met geschatte resterende tijd  
- “Simple export mode” met presets: **Snel / Standaard / Kwaliteit / Ultra kwaliteit**
- Veiliger stoppen: bevestigingsdialoog bij annuleren  
- Oriëntatie-opties (spiegelen/roteren) + preset **“Oriëntatie zoals preview”**  
- Optionele audio in MP4 met 16mm-correctie (26 frames), uitschakelbaar  
- Nieuwe **Test Run** export met vrij framebereik  
- Snelle Test Run-presets: **100 / 300 / 500 / 10 sec**  
- Exportbestanden worden niet overschreven (automatische oplopende suffix)  
- Nieuwe thema-switch in Preferences: **Licht / Donker** (wordt onthouden)  

## Installatie (Windows 11)
1. Download `Film-restauratie-Setup.exe` uit de release en start het.
2. De setup installeert het programma voor deze gebruiker. Ontbreekt Python 3.10 of nieuwer, dan wordt Python 3.12 meegeinstalleerd.
3. Start **Film restauratie** vanuit het startmenu.
4. Als SmartScreen waarschuwt: klik **Meer informatie** → **Toch uitvoeren**.

Het zip-bestand `AEO-Light-Windows-x64.zip` blijft beschikbaar. Pak het uit naar een map, bv. `C:\AEO-Light\`, en start `AEO-Light.exe`. Start het programma niet vanuit het zip-bestand.

## Ultra-korte package checklist (5 punten)
- [ ] Release-tag = `v3.1.189`.
- [ ] Asset `AEO-Light-Windows-x64.zip` staat op de release.
- [ ] ZIP uitgepakt naar een lokale map.
- [ ] `AEO-Light.exe` start en toont versie **3.1.189**.
- [ ] Korte **Test Run** slaagt en maakt output aan.

## Package checklist (v3.1.189, Windows x64)
- [ ] Release-tag is `v3.1.189`.
- [ ] Asset `AEO-Light-Windows-x64.zip` is aanwezig op de releasepagina.
- [ ] Asset `Film-restauratie-Setup.exe` is aanwezig op de releasepagina.
- [ ] ZIP uitgepakt naar een lokale map (niet rechtstreeks uit de ZIP starten).
- [ ] In de uitgepakte map staan minimaal:
  - `AEO-Light.exe`
  - `LICENSE.txt`
  - `ffmpeg.exe`
  - `framesnede\starten.bat`
  - `Film-restauratie-handleiding.pdf`
  - `Film-restoration-manual.pdf`
- [ ] App start zonder crash en toont in de titel/over dialoog versie **3.1.189**. De venstertitel is **Film restauratie** of **Film restoration**.
- [ ] Op Frame crop zijn alle tabbladen leesbaar, ook **Exporteren**, **Foute frames** en **Filters**.
- [ ] Menu **Frame crop** opent het tabblad. Een aangeklikte tab blijft volledig leesbaar.
- [ ] **Alleen door foute frames** laat Vorige en Volgende alleen langs die lijst lopen.
- [ ] **Save Project** bewaart het FrameSnede-project mee. **Open Project** opent het weer.
- [ ] Snelle rooktest:
  - bron laden
  - korte **Test Run** uitvoeren
  - outputbestand wordt aangemaakt
- [ ] (Optioneel) checksumcontrole van download:
  - `certutil -hashfile AEO-Light-Windows-x64.zip SHA256`
  - verwacht: waarde op de `v3.1.189` releasepagina

## Snelle start (aanbevolen)
- Container: **MP4**
- Preset: **Standaard**
- FPS: gelijk aan je bronmateriaal
- Bitrate: begin rond **8–12 Mbps** en verhoog alleen indien nodig
