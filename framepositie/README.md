# Framepositie

Testrelease **0.1.0**. Onafhankelijk programma om fout gepositioneerde filmframes uit een map te halen. Het gebruikt geen AEO-Light.

Je zet een horizontale lijn op de preview van een goed frame. Die lijn is de referentie, bijvoorbeeld op de framelijn. Per frame wordt gekeken hoe ver datzelfde beeldkenmerk verschoof. Een afwijking tot en met de tolerantie blijft liggen. Alles daarbuiten gaat naar een andere map.

Na afloop zie je twee tellingen:

- **Gevonden startframes** — het aantal frames dat bij de start in de map stond
- **Verplaatste frames** — het aantal bestanden dat echt verplaatst is

## Starten

```bash
cd framepositie
python3 -m pip install -r requirements.txt
python3 framepositie.py
```

Open het adres dat in de terminal verschijnt (standaard `http://127.0.0.1:8765`). De server luistert alleen op deze computer en kan bestanden in de mappen die je aanwijst lezen en verplaatsen.

## Werkwijze

1. Kies de map met de scans. Alleen bestanden in die map zelf tellen mee, geen submappen.
2. Zet met **Gebruik dit frame als referentie** een goed gepositioneerd frame vast.
3. Sleep de gouden lijn naar het kenmerk dat op elk frame op dezelfde hoogte hoort te staan. De band eromheen is de tolerantie.
4. Kies de bestemmingsmap. Standaard is dat `fout-gepositioneerd` in de bronmap.
5. Klik **Detecteer en verplaats**.

Een afwijking gelijk aan de tolerantie blijft. Pas een grotere afwijking wordt verplaatst. Een frame dat niet gelezen kan worden, of waarin het kenmerk binnen het zoekbereik niet terug te vinden is, wordt niet verplaatst als het onleesbaar is. Een leesbaar frame zonder geloofwaardige overeenkomst gaat wél weg.

Bestaat de bestandsnaam in de bestemmingsmap al, dan krijgt het verplaatste bestand een nummer (`-1`, `-2`, …). Er wordt niets overschreven. In de bestemmingsmap staat daarna `framepositie-rapport.txt` met dezelfde tellingen en de verplaatste namen.

**Alleen meten:** vink *Frames buiten de tolerantie verplaatsen* uit. Dan blijft **Verplaatste frames** op 0 en zie je hoeveel frames buiten de tolerantie zouden vallen.

## Opdrachtregel

```bash
python3 framepositie.py scan \
  --map /pad/naar/frames \
  --naar /pad/naar/fout-gepositioneerd \
  --referentie frame_0001.tif \
  --lijn 840 \
  --tolerantie 8 \
  --zoekbereik 200
```

`--niet-verplaatsen` meet alleen.

## Bestanden

JPG, JPEG, PNG, TIFF, BMP, WEBP, TGA en DPX. DPX mag 8-bit of 16-bit zijn, of 10-bit RGB. Gedraaide of gecomprimeerde DPX wordt overgeslagen als niet leesbaar.

## Testen

```bash
cd framepositie
python3 -m unittest discover -s tests
```

De voorbeeldknop in de preview maakt twaalf frames waarvan er drie buiten een tolerantie van 8 px vallen.
