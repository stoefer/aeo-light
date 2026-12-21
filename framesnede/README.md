# FrameSnede

Zelfstandig programma om 16mm-scans uit te snijden. Het kader wordt één keer gezet met twee verticale en twee horizontale lijnen. Daarna blijft de afstand van die lijnen tot de rand van de perforatie gelijk, ook als de film tussen de frames verschuift.

Deze versie herkent een **lichte perforatie in een donkere rand**. Andere kleuren en transparante randen zijn bewust nog niet opgenomen.

## Installeren

```bash
cd framesnede
python3 -m venv .venv
source .venv/bin/activate
pip install -r requirements.txt
```

Op Windows pakt de testrelease uit en start je `starten.bat`. Die zoekt Python 3.10 of nieuwer via `py -3`, installeert de bibliotheken en opent de bediening. *Output folder* en *Kies* openen daarna het gewone Windows-mapvenster, ook voor een schijf zoals `D:`. *Output folder* staat onder het pad van de doelmap. Bij de bronmap staan *Kies* en *Open map* naast elkaar onder het pad.

```powershell
cd "D:\pad\naar\framesnede"
.\starten.bat
```

Ontbreekt Python, installeer die dan vanaf [python.org](https://www.python.org/downloads/) en zet **Add python.exe to PATH** aan. Daarna een nieuw PowerShell-venster openen en `starten.bat` opnieuw draaien.

## Bediening

```bash
python -m framesnede
```

De app opent in de browser en draait alleen op deze computer.

1. Kies de map met scans (JPG, PNG, TIFF, BMP of WebP), of gebruik de voorbeeldframes.
2. Controleer het groene kader rond de perforatie. Sleep een rand, of typ hoeveel pixels die rand naar buiten schuift. Het venster kan over het hele beeld, ook als het gat maar voor een stuk in de scan staat. 0 volgt de meting. Die correctie geldt voor elk volgend frame. Vindt de meting geen gat, dan gebruikt de verwerking dit venster. *Venster op de meting* zet ze terug op 0.
3. De vier lijnen staan bij twee perforaties al op het filmbeeld ertussen. Sleep ze bij, of typ de afstand tot de ankerhoek rechtstreeks in het veld. *Zet de maat vast* houdt breedte en hoogte gelijk. Het kader kun je dan nog verschuiven, en het blijft aan de perforatie hangen.
4. Blader een paar frames verder, of typ een framenummer en kies *Ga naar*. De lijnen moeten met de perforatie mee bewegen en hetzelfde beelddeel raken. *Alleen overgeslagen* toont die frames één voor één. De uitsnede verschuif je dan alleen als *Zet de maat vast* aanstaat. De maat blijft gelijk, en het kader blijft aan de perforatie hangen. *Verwijder frame* verhuist het zichtbare beeld naar de map `verwijderd` in de bronmap. *Frame -* en *Frame +* kopiëren een beeld dat je in een ander programma hebt rechtgezet, vlak voor of na het zichtbare frame. *Maak tussenframes* schat de beweging over een bereik van hoogstens 4 frames. *Tussen* is het aantal nieuwe beelden, ook hoogstens 4. Een bereik groter dan 1 verhuist de frames daartussen naar `verwijderd`. Het blijft een benadering.
5. Bij film met perforatie aan één kant: vink *Optisch geluidspoor meenemen* aan. Kies *Aparte uitsnede in de map geluid* en zet de twee oranje lijnen om de strook, of kies *Bij het beeld houden* zodat het spoor in het beeldframe blijft.
6. *Gevoeligheid zwarte rand* staat op 50. Hoger laat een lichtere rand nog als zwart tellen, lager eist een donkerdere rand. *Standaardwaarden* zet de gevoeligheid terug op 50 en de zoekzone op 36%.
7. *Toon foute frames* is rood. De eerste klik vraagt bevestiging, de tweede start de scan. De scan loopt de map na met dezelfde regels als de verwerking, zonder beelden weg te schrijven. De foute frames staan in een tekstlijst, en *Alleen overgeslagen* springt ernaartoe: Vorige en Volgende lopen dan alleen langs die frames. *Her-scan* meet daarna alleen die foute frames opnieuw, bijvoorbeeld na een andere gevoeligheid. *Her-scan de hele map* meet elk beeld opnieuw. Frames die dan goed zijn, vallen uit de lijst. De lijst van vóór die scan blijft bewaard. *Zet vorige foute frames terug* haalt ze terug, in hetzelfde project. *Bewaar project* onthoudt beide lijsten. Ze blijven staan zolang het bestand nog in de bronmap staat. Een volgende scan houdt de vorige lijst eronder, zodat je de nieuwe waarde met de vorige of met de standaardwaarden kunt vergelijken.
8. Kies een andere doelmap en verwerk de map. Input staat in het rode kader, output in het groene. Tijdens het uitsnijden of de scan staat de resterende tijd in het gele kader. **Pauzeren** stopt na het frame dat bezig is en bewaart het project, zodat je later alleen de resterende bestanden doet. **Afbreken** stopt zonder dat project bij te werken. Na afloop kun je de gevoeligheid, de zoekzone of het perforatievenster bijstellen en met *Voeg overgeslagen frames toe* alleen die frames alsnog uitnijden. Frames die al klaar zijn blijven staan.
9. **Inprint** zet tot negen teksten tegelijk op de uitsnede. Elke tekst heeft een plaats (hoek, midden, of midden boven, links, rechts of onder), een kleur, een transparantie, een grootte, een verschuiving omhoog of omlaag, en een bereik van framenummers. De tekst staat in het voorbeeld en wordt in het uitgesneden beeld gebrand.
10. **Project** staat bovenaan. **Bewaar project** onthoudt de bronmap, de doelmap, de lijnen, de foute frames, de vorige foutenlijst, de inprints en welke bestanden al in de doelmap staan. De knop wordt kort **Bewaard** en de bevestiging staat er meteen onder, in het groen. Zonder doelmap verschijnt de fout op diezelfde plek. Zonder naam gebruikt FrameSnede de naam van de bronmap. **Open project** is een groene knop en zet die instellingen terug. **Close project** staat ernaast, is blauw, en sluit het geopende project. Het opgeslagen project blijft staan. **Bewaar project** is rood, **Nieuw** is blauw. Het versienummer staat naast FrameSnede. *Standaardwaarden* en de andere standaardknoppen blijven geel. Knoppen die direct onder elkaar stonden, staan naast elkaar. De projecten staan in de map `.framesnede/projecten` in je gebruikersmap, en een kopie ligt als `framesnede-project.json` in de doelmap. Elk paneel klap je dicht en weer open met de kop.

De bronbestanden blijven staan. *Verwijder frame* verhuist alleen het zichtbare beeld naar de map `verwijderd`, en *Haal ze uit de bronmap* verhuist een dubbele opname naar de map `dubbel`. In de doelmap komt per frame een uitgesneden beeld met dezelfde bestandsnaam, plus `framesnede-rapport.json`. Bij een aparte geluidstrook komt in de submap `geluid` per frame één strook, met dezelfde bestandsnaam en dezelfde hoogte als het beeld. Houd je het spoor bij het beeld, dan loopt het kader tot over de strook en is er geen map `geluid`. Een frame zonder bruikbare perforatie, of met een andere afmeting dan het referentieframe, wordt overgeslagen en staat in dat rapport. Beeld en geluid van dat frame worden dan allebei niet weggeschreven. Een gat dat aan het heldere filmbeeld vastzit, blijft bruikbaar: alleen het heldere gat zelf is het anker. Een oranje randletter naast het gat verbergt de perforatie niet. Een gat dat in een hoge heldere vlek vastzit, blijft ook de perforatie. Zitten twee gaten via de lichte filmrand aan elkaar, dan blijven ze allebei staan en valt het kader ertussen. Een gat op het lichte kaderlijntje, of met een donkere vlek erin, blijft de perforatie. Een dof gat naast een sneeuwbeeld blijft ook de perforatie. Een smal hoog gat in de zwarte rand, ook als het cyan is en hoger dan breed, blijft de perforatie. Een breder licht vlekje in het beeld wist die perforatierij niet, zodat het kader niet buiten de scan valt. Een lichte vlek aan een andere rand verdringt die rij ook niet. Een verschoten gat dat onderaan aan een lichte vlek vastzit, blijft ook de perforatie. *Zoek dubbele opnames* vindt een tweede foto van hetzelfde filmbeeld als de perforatie een stuk hoger of lager staat dan bij de rest. *Verschuiving in pixels* beperkt die zoektocht tot ongeveer dat aantal pixels. *Haal ze uit de bronmap* verhuist die opname naar de map `dubbel`. Overgeslagen frames kun je na een aanpassing van de detectie alsnog toevoegen, zonder de frames die al klaar zijn opnieuw te schrijven.

PNG en TIFF behouden de pixeldiepte van de bron. Een inprint op dat beeld schrijft een gewone kleurversie. JPEG wordt bij het opslaan opnieuw gecomprimeerd.

## Wat vast blijft

Het anker is één hoek van de perforatie:

- perforatie links of rechts: de binnenrand en de bovenrand
- perforatie boven of onder: de linkerrand en de binnenrand

De vier lijnen zijn afstanden tot die hoek. Het kader verschuift dus met de perforatie mee en houdt dezelfde maat. De lijnen mogen links en rechts een deel van de perforatie meenemen. Perforatie opvullen staat aan en kan uit. Elk gat in het kader wordt gevuld met een stuk beeld van ongeveer dezelfde grootte. Links-boven, links-onder, rechts-boven en rechts-onder kun je dat stuk zelf tekenen, elk met een eigen vlak. Zachte rand vervaagt de overgang.

Het standaard filmkader is alleen een beginpunt, afgeleid van de gebruikelijke 16mm-maten. De lijnen die je zelf zet, zijn de maat die voor de hele map geldt.

## Geluidstrack

Film met één perforatierij heeft aan de andere kant een optische geluidstrack. FrameSnede kan die apart uitsnijden, vast aan dezelfde ankerhoek als het beeld, of het spoor in het beeldframe laten zitten.

Kies *Bij het beeld houden* als het spoor in het frame moet blijven. De verste lijn van het beeld schuift dan tot de buitenkant van de strook. Er komt geen aparte uitsnede.

De twee oranje lijnen van een aparte strook bepalen de breedte. Boven en onder vallen samen met het beeld, zodat elke strook bij één frame hoort. Zet je de stroken in volgorde onder elkaar (perforatie links of rechts) of naast elkaar (perforatie boven of onder), dan sluiten ze aan. Die map `geluid` kun je daarna in AEO-Light openen om de geluidsfilm samen te stellen. FrameSnede roept AEO-Light niet aan. In AEO-Light opent het menu **FrameSnede** een venster in het programma zelf. Daar zitten **Ga naar**, **Bewaar project**, **Open project** en **Close project**. **Wis frame** en **Verplaats frame** zetten een beeld in de map `Foute frames` in de bronmap. **Save Project** en **Open Project** in AEO-Light bewaren en openen dat project mee. `python -m framesnede` opent dezelfde motor nog in de browser.

Een gele of oranje strook over de volle hoogte wordt als beginpunt voorgesteld. Randletters, zoals de oranje filmcodes, zijn te kort en worden niet als geluidstrack genomen. De lijnen die je zelf zet, blijven de maat.

## Opdrachtregel

Voorbeeldframes:

```bash
python -m framesnede demo --out voorbeeld
```

Een map verwerken met afstanden die je al gezet hebt (in pixels, zoals in het rapport):

```bash
python -m framesnede batch \
  --input scans \
  --output uitsnede \
  --side left \
  --left 51 --right 892 --top -289 --bottom 324 \
  --sound-left 980 --sound-right 1180
```

`left` is links, `right` rechts, `top` boven, `bottom` onder. `--sound-left` en `--sound-right` zijn de twee geluidslijnen, in dezelfde richting als de ankerhoek: horizontaal bij een perforatie links of rechts, verticaal bij een perforatie boven of onder. Laat ze allebei weg als je geen geluidstrack wilt.
