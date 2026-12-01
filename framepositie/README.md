# Framepositie

Testrelease **0.1.34**. Onafhankelijk programma om fout gepositioneerde filmframes uit een map te halen. Het gebruikt geen AEO-Light.

**Overzicht** opent een apart venster. Daarin staan de juiste frames en de foute frames als thumbnails. De breedte begint bij 64 px en loopt tot 512 px; de hoogte volgt de beeldverhouding. Een selectie kan naar de andere map. Sluit de browser een thumbnail vroegtijdig, dan blijft de server stil verder werken.

**Logbestanden** opent een tekstviewer. Die toont `.txt`- en `.log`-bestanden uit de map met juiste frames en uit de map met foute frames, waaronder `framepositie-rapport.txt`. Een zoekveld filtert de regels.

De namen van de sub-panelen hebben elk een eigen kleur, en hun achtergrond is iets lichter dan het hoofdpaneel. **Gebruik dit frame als referentie** is groen. Staat het getoonde frame al als referentie, dan is de knop rood.

De preview vult de vrije hoogte en blijft minstens SD, 720 px breed. De bediening staat in smallere kolommen, zodat knoppen en invoervelden niet uitrekken en de volledige knoptekst blijft staan. Op een HD-scherm past daardoor bijna alles zonder te scrollen. Sleep de scheidingslijn om de verdeling te veranderen. Een dubbelklik zet de compacte breedte terug. De preview gaat daarbij niet onder SD.

Je zet een horizontale lijn op de preview van een goed frame. Die lijn is de referentie, bijvoorbeeld op de framelijn. Per frame wordt gekeken hoe ver datzelfde beeldkenmerk verschoof. Een afwijking tot en met de tolerantie blijft liggen. Alles daarbuiten gaat naar een andere map.

Na afloop zie je twee tellingen:

- **Gevonden startframes** — het aantal frames dat bij de start in de map stond
- **Verplaatste frames** — het aantal bestanden dat echt verplaatst is

## Starten op Windows

Een pad met een spatie moet tussen aanhalingstekens. `python3` is op Windows vaak alleen een alias van de Microsoft Store en vindt geen echte Python.

```powershell
cd "D:\DOWNLOADS\Video tools\framepositie"
.\starten.bat
```

`starten.bat` zoekt de Python-launcher `py`, installeert Pillow en opent de preview. Ontbreekt Python, installeer die dan vanaf [python.org](https://www.python.org/downloads/) en zet **Add python.exe to PATH** aan. Daarna een nieuw PowerShell-venster openen en `starten.bat` opnieuw draaien.

Zonder het bat-bestand:

```powershell
py -3 -m pip install -r requirements.txt
py -3 framepositie.py
```

## Starten op macOS en Linux

```bash
cd framepositie
python3 -m pip install -r requirements.txt
python3 framepositie.py
```

Open het adres dat in de terminal verschijnt (standaard `http://127.0.0.1:8765`). De server luistert alleen op deze computer en kan bestanden in de mappen die je aanwijst lezen en verplaatsen.

## Werkwijze

1. Geef het project een naam en kies **Bewaren**. Daarna kies je de map. Het bestand heet `naam.framepositie.json` en bevat alle instellingen: mappen, lijnen, perforatievak, presets, meting en ranges. **Laden** leest zo'n bestand terug. **Nieuw** begint leeg. **Sluiten** maakt het scherm leeg; het bestand blijft staan.
2. Kies de map met de scans. In het keuzescherm staan de schijven (C:, D:, …) bovenaan, zodat je eerst de gewenste schijf kiest. Alleen bestanden in die map zelf tellen mee, geen submappen.
3. Zet met **Gebruik dit frame als referentie** een goed gepositioneerd frame vast.
4. Kies de achtergrond bij de perforaties: **Donker**, **Grijs** of **Transparant**. De pixelafwijking en de gevoeligheid springen meteen naar de waarden die bij die film horen. Daarna kun je ze nog zelf bijstellen. Kies **Gebied tekenen** en sleep op een goed frame een vak rond de perforatie. De breedte kiest de strook, de hoogte de plaats die nog correct is. Een gat binnen dat vak blijft. Een gat daarbuiten gaat weg, ook wanneer de rest van de meting het frame goed zou noemen. Zonder vak blijft de pixelafwijking de grens. **Preset bewaren** onthoudt het vak onder een eigen naam. Een lege naam gebruikt de pixelwaarden. **Bewerken** zet het vak terug om het bij te stellen. Kies een bewaard vak en klik **Laden** om het als begin te gebruiken. Mappen, lijnen, perforaties, meting en ranges klappen in; de kop toont de gekozen waarde. Sleep de gouden lijn aan de ronde greep, op de framelijn van het referentieframe. Die pixelrij blijft staan als je door de frames bladert. Zonder ranges geldt ze voor elk frame in de map. Vul **Pixelafwijking** in. De gouden band tekent diezelfde afwijking: daarbinnen blijft een frame, daarbuiten — ook een sprong omhoog — gaat het frame weg. Zet daarna de blauwe **bovenrand** op de bovenkant van het framekader. Die legt de framehoogte vast. Bij een twijfelachtige framelijn beslist de bovenrand: een foutieve scan laat het stukje van het vorige frame boven het kader nagenoeg verdwijnen. De perforaties zijn de eerste meting, ook bij 16mm waar de gaten in het heldere deel verder naar binnen liggen. Het gat wordt gelezen als de positie van de heldere opening. Een gat telt alleen wanneer de openingen in de strook samen schuiven. Eén opening die verspringt, of een lichtere vlek binnen het gat, laat het frame liggen. De donkere lijn tussen twee frames, de beeldovergang, is de tweede meting. Springt ze verder dan de pixelafwijking, ook naar boven, dan gaat het frame weg. De bovenrand en de framelijn verplaatsen een frame alleen wanneer ze dezelfde sprong aangeven. Wijzen ze een andere kant op, of honderden pixels uit elkaar, dan blijft het frame. Dezelfde bescheiden verschuiving op drie frames na elkaar blijft ook liggen: dat is de meting, niet een schok. Een schok die alleen staat, gaat weg. Een scène die wisselt en waarvan gat en lijn blijven liggen, blijft. Map, beide lijnen, pixelafwijking, referentieframe, gevoeligheid en ranges blijven bewaard onder `.framepositie/settings.json`.
5. Zet **Gevoeligheid** naar weinig contrast bij een fletse scan, en naar hoog contrast als de framelijn een scherpe overgang is.
6. Typ een **startframe** en gebruik **Omhoog** of **Omlaag** om te bladeren. De referentielijn blijft op dezelfde pixelrij.
7. Kies de bestemmingsmap. Standaard is dat `fout-gepositioneerd` in de bronmap. Vink **Vaste map voor verwijderde frames** aan als elke volgende map naar dezelfde plek moet gaan.
8. Klik **Detecteer en verplaats** voor de hele map, of bewaar eerst ranges.
9. Een range, bijvoorbeeld frame 100 tot 200, bewaart de lijn, de pixelafwijking en de gevoeligheid. Vink meerdere ranges aan en kies **Batch uitvoeren**. Elke range houdt zijn eigen instellingen, ook na het sluiten.

Een afwijking gelijk aan de toegestane afwijking blijft. Pas een grotere afwijking wordt verplaatst. De meting volgt de framelijn in het beeld. Een frame dat niet gelezen kan worden blijft liggen. Een leesbaar frame zonder geloofwaardige overeenkomst gaat weg.

**Terugzetten** zet de frames uit de bestemmingsmap terug in de bronmap en verwijdert `framepositie-rapport.txt`, zodat dezelfde map opnieuw kan starten.

Bestaat de bestandsnaam in de bestemmingsmap al, dan krijgt het verplaatste bestand een nummer (`-1`, `-2`, …). Er wordt niets overschreven. In de bestemmingsmap staat daarna `framepositie-rapport.txt` met dezelfde tellingen en de verplaatste namen.

**Alleen meten:** vink *Frames boven de toegestane afwijking verplaatsen* uit. Dan blijft **Verplaatste frames** op 0 en zie je hoeveel frames boven de grens zouden vallen.

## Opdrachtregel

```bash
python3 framepositie.py scan \
  --map /pad/naar/frames \
  --naar /pad/naar/fout-gepositioneerd \
  --referentie frame_0001.tif \
  --lijn 840 \
  --tolerantie 8 \
  --zoekbereik 200 \
  --gevoeligheid 50 \
  --perforaties donker
```

`--perforaties` is `donker`, `grijs` of `transparant`.

`--niet-verplaatsen` meet alleen.

## Bestanden

JPG, JPEG, PNG, TIFF, BMP, WEBP, TGA en DPX. DPX mag 8-bit of 16-bit zijn, of 10-bit RGB. Gedraaide of gecomprimeerde DPX wordt overgeslagen als niet leesbaar.

## Testen

```bash
cd framepositie
python3 -m unittest discover -s tests
```

De voorbeeldknop in de preview maakt twaalf frames waarvan er drie buiten een tolerantie van 8 px vallen.
