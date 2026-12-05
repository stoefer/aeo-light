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

Op Windows: `py -m venv .venv` en daarna `.venv\Scripts\activate`.

## Bediening

```bash
python -m framesnede
```

De app opent in de browser en draait alleen op deze computer.

1. Kies de map met scans (JPG, PNG, TIFF, BMP of WebP), of gebruik de voorbeeldframes.
2. Controleer het groene kader rond de perforatie.
3. Sleep de vier lijnen tot het filmbeeld goed zit. De getallen ernaast zijn de afstand tot de ankerhoek van de perforatie.
4. Blader een paar frames verder. De lijnen moeten met de perforatie mee bewegen en hetzelfde beelddeel raken.
5. Kies een andere doelmap en verwerk de hele map.

De bronbestanden blijven staan. In de doelmap komt per frame een uitgesneden beeld met dezelfde bestandsnaam, plus `framesnede-rapport.json`. Een frame zonder bruikbare perforatie, of met een andere afmeting dan het referentieframe, wordt overgeslagen en staat in dat rapport.

PNG en TIFF behouden de pixeldiepte van de bron. JPEG wordt bij het opslaan opnieuw gecomprimeerd.

## Wat vast blijft

Het anker is één hoek van de perforatie:

- perforatie links of rechts: de binnenrand en de bovenrand
- perforatie boven of onder: de linkerrand en de binnenrand

De vier lijnen zijn afstanden tot die hoek. Het kader verschuift dus met de perforatie mee en houdt dezelfde maat.

Het standaard filmkader is alleen een beginpunt, afgeleid van de gebruikelijke 16mm-maten. De lijnen die je zelf zet, zijn de maat die voor de hele map geldt.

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
  --left 51 --right 892 --top -289 --bottom 324
```

`left` is links, `right` rechts, `top` boven, `bottom` onder.
