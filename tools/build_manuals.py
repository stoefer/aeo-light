#!/usr/bin/env python3
"""Write the English and Dutch user manuals as PDF files."""

from pathlib import Path

from reportlab.lib.enums import TA_JUSTIFY
from reportlab.lib.pagesizes import A4
from reportlab.lib.styles import ParagraphStyle, getSampleStyleSheet
from reportlab.lib.units import mm
from reportlab.pdfbase import pdfmetrics
from reportlab.pdfbase.ttfonts import TTFont
from reportlab.platypus import ListFlowable, ListItem, Paragraph, SimpleDocTemplate, Spacer

ROOT = Path(__file__).resolve().parents[1]
FONT = "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"
FONT_BOLD = "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"

pdfmetrics.registerFont(TTFont("DejaVu", FONT))
pdfmetrics.registerFont(TTFont("DejaVu-Bold", FONT_BOLD))


def styles():
    base = getSampleStyleSheet()
    return {
        "title": ParagraphStyle(
            "ManualTitle",
            parent=base["Title"],
            fontName="DejaVu-Bold",
            fontSize=20,
            leading=24,
            spaceAfter=8,
        ),
        "h": ParagraphStyle(
            "ManualHead",
            parent=base["Heading2"],
            fontName="DejaVu-Bold",
            fontSize=13,
            leading=16,
            spaceBefore=12,
            spaceAfter=4,
        ),
        "p": ParagraphStyle(
            "ManualBody",
            parent=base["BodyText"],
            fontName="DejaVu",
            fontSize=10,
            leading=14,
            alignment=TA_JUSTIFY,
            spaceAfter=6,
        ),
        "li": ParagraphStyle(
            "ManualItem",
            parent=base["BodyText"],
            fontName="DejaVu",
            fontSize=10,
            leading=13,
        ),
    }


def bullets(items, style):
    return ListFlowable(
        [ListItem(Paragraph(item, style), leftIndent=8) for item in items],
        bulletType="bullet",
        start="•",
        leftIndent=16,
        bulletFontName="DejaVu",
        bulletFontSize=10,
    )


EN = {
    "file": "Film-restoration-manual.pdf",
    "title": "Film restoration",
    "subtitle": "User manual",
    "sections": [
        (
            "What this program does",
            [
                "Film restoration has two tabs. AEO-Light extracts the optical soundtrack and can write a video. Frame crop cuts each scanned frame to the picture, using the perforation as the anchor. F1 opens AEO-Light. F2 opens Frame crop. In Preferences, Window layout can put the preview full screen on a second monitor. The same choice can put AEO-Light on one screen and Frame crop on the other, without a full preview. Select language opens the language choice. Preferences also holds the language, the light or dark theme, the font, the font size, and the shortcuts. Under Default folders, Frame crop projects chooses the folder for Frame crop projects. New project saves the project there and then opens the source folder from Source scans. Preferences opens on the General tab, and the other tabs stay visible. A larger font keeps the AEO-Light labels readable. On one screen AEO-Light has a left panel for the settings and a right panel for the preview. The left panel follows the available width, also in HD. Under the preview, a slider moves through the frames, and buttons with a left arrow and a right arrow move one frame. Group titles stay above the first row of controls. Opening a project in Frame crop keeps the AEO-Light preview hidden.",
                "The program file is still named AEO-Light.exe. The window title follows the language: Film restoration in English, and Film restauratie in Dutch.",
            ],
            [],
        ),
        (
            "Install and start",
            [
                "Download Film-restauratie-Setup.exe from the release and run it. The setup installs the program for this user and adds a Start menu shortcut. AEO-Light-Windows-x64.zip remains available: unpack it to a folder such as C:\\AEO-Light\\ and start AEO-Light.exe. Do not start the program from inside the zip file.",
                "Frame crop needs Python 3.10 or newer. If that Python is missing, the setup installs Python 3.12 and the required libraries. The framesnede folder must stay next to AEO-Light.exe. The two PDF manuals sit in that same folder.",
            ],
            [],
        ),
        (
            "Language and button help",
            [
                "Choose English or Nederlands at the top right, next to the tabs. The choice is kept for the next start.",
                "The Help box next to that choice turns button help on or off. When help is on, rest the pointer on a button to read a short explanation. When help is off, those explanations stay hidden. The Help menu also opens this manual.",
            ],
            [],
        ),
        (
            "AEO-Light",
            [
                "New Project chooses the source pictures. Set the soundtrack, the picture and the export, then use Test Run for a short check or Export for the full result. Add to Queue keeps several jobs, and Extract All runs them. Pause, Stop and Continue sit next to Export. Audio output WAV can be switched off. Output video can still start with the soundtrack. The settings summary at the bottom of Extract A/V uses the free space under that panel, so less scrolling is needed, and it can be printed. In HD the left panel is wide enough for the buttons. Aspect ratio and resolution set the same frame size on Frame crop, Frames. A change of Width or Height there updates the AEO-Light picture size at once. The final size stays the same in both. An MP4 with optical sound does not show the optical soundtrack in the picture.",
                "Save Project writes the AEO-Light project. A saved Frame crop project with the same link opens with it. Opening a project in AEO-Light or in Frame crop loads that project in both programs, ready to edit. Opening it from Frame crop also loads the linked AEO-Light project while the AEO-Light preview stays on its own tab. If AEO-Light already has that project open, Frame crop opens it without loading AEO-Light again. The preview of AEO-Light or Frame crop is visible only on that program's own tab. A project without its own picture look opens with the neutral picture, the same look as Image Proc, Image Presets, Neutral.",
                "Stabilization method chooses how AEO-Light steadies the picture. Frame crop perforation is the first choice and follows the Frame crop side, edge, sensitivity and search band. Picture strip is the second choice and keeps the previous stabilization.",
            ],
            [
                "Start point and End point mark the first and last frame of the range. On Image Proc they sit in the White balance & Rotation panel, under Scan frame. Rotate and its value sit under Scan frame.",
                "Pause Batch, Skip Current and Retry Failed control a queue that is running.",
                "Test FFmpeg checks that the video writer can be found. The first video export waits until FFmpeg has started, and tries that check again if the first start is slow.",
                "While a video with sound is exported, the remaining time keeps counting during the picture frames and while the video is encoded. The yellow display stays inside the window.",
                "Export needs at least two loaded frames. If only one frame is loaded, or Frame Out is past the last loaded frame, AEO-Light says how many frames are loaded. Open the first numbered picture of the sequence, or open the video file. A saved video source opens again as video. The sequence continues when a file name gains digits, or when a number is missing.",
                "Export creates the folder for the WAV file and for the video when that folder is missing. If the WAV file still cannot be opened, the message names the path.",
                "On A/V-track, each slider handle has the colour of the line it moves. The slider track itself is gray. On a tall panel, such as a 4K screen, the rows of Optical Audio and Video sit further apart and fill the panel. On a shorter panel, such as HD, the rows stay closer together so everything remains on screen.",
                "Click Frame In or Frame Out and type the frame number. The click selects the current number, so the typed number replaces it. Frame Out can be typed even when it already shows the last loaded frame.",
            ],
        ),
        (
            "Frame crop: folders and project",
            [
                "On Frame crop, the scan status, the remaining time and Stop sit at the top right, above the tabs. In Preferences, Font chooses a larger size for every text. That is meant for 4K screens. Frame crop opens on Project. New project asks for a name. After that, the following actions are saved in that project. AEO-Light and Frame crop use that same project name. New project in AEO-Light also creates the Frame crop project. When the Frame crop output folder contains pictures, it becomes the AEO-Light source. The AEO-Light settings are saved in the same project as the crop. The AEO-Light project file and the Frame crop project file are saved in the same folder. On Export, choose the source folder and the output folder. Save project stores the folders, the lines and the faulty frames. Saved projects are listed under Project. Click a project to choose it. Open project reads the chosen project. Delete and Delete project ask for confirmation. Cancel leaves the project in the list. Right-click offers Delete project, Rename and Arrange. Arrange can sort by name, put the newest first, or move the chosen project up or down. Close project closes the project and leaves the folders until you choose a new source. The same kinds of controls sit together in a framed group. Click the group title to fold that group away, and click it again to open it. The crop lines sit on the Frames tab. Each button is a little wider than its own label. Buttons share one height and line up on the left. Buttons and displays have a flat edge. Stop and Save project are red. Close project is dark red. Choose source folder is light blue. Choose output folder is a darker blue. Search buttons are light green. Pause is orange. Continue is light blue. Draw frame, Rescan the whole folder and Rescan this range are blue. Save format, Clear logo, Remove, Delete frame and Remove on Filters are red. Available is green text. On is red text. Add is green. Up and Down are gray. The coloured buttons have a matte look. Other buttons that start an action are green. Input fields stay readable in the dark theme, including when they are switched off. The folder counts are large and keep their own colours: the source folder is red-brown and the output folder is green. Remaining time is large and yellow in the tab bar at the top. The tab bar is tall enough to show that whole display, with its border above the preview. Buttons and tabs show their full labels, including Image Processing, Import Settings and Load Last Settings. In AEO-Light the same large remaining time appears there during export and other long jobs.",
            ],
            [],
        ),
        (
            "Perforation and crop lines",
            [
                "The green box covers the perforation out to its edge. On a clear edge the box keeps covering the whole hole, even when only the bright core is visible at first. The anchor then stays on the inner edge, and the crop does not slide with it. Drag a side of that box, or use the green edge values. The box stays inside the picture. Reset perforation searches for the hole again if the box is lost. The crop follows that corner. Drag inside the crop to move it. Saving the project also saves the AEO-Light settings. Opening the project restores those settings.",
                "If no perforation is found, the crop and the green box stay on the previous place and fully inside the picture. You can still drag them.",
                "On the Frames tab, Width and Height set the crop in pixels. The edge beside the perforation stays put. Those sizes follow the AEO-Light aspect ratio and resolution, and a change here updates the AEO-Light picture size.",
                "Hide masks hides the lines and areas on the frame. The area of the chosen option stays visible. The fills stay.",
                "Edge chooses a dark edge, a clear edge, or Automatic. Automatic looks at each frame and switches between a dark edge and a clear edge while the frames are measured or cropped.",
                "Second reference uses the other perforation when the chosen hole is missing or weak. The dashed box stays on that other hole. The lines and both perforation boxes must stay locked together. Choose the film format on the Perforation tab: 8mm, Super 8, 16mm, 16mm double perforation, Super 16, 35mm or 70mm. If the second hole is not found in the right place, Frame crop puts the dashed box at the standard distance of that format, lined up with the first box. The second reference uses the edge of the hole. A hole that sticks out a little past the dashed box can still work when the locked edge of the box sits on the hole. If the box does not cover the hole, drag or enlarge the dashed box until the hole is covered and release. The distance then stays fixed for the film. If a later frame finds one of the two holes, the position is kept. If you place the green box on a hole by hand, the second reference looks for the other hole from that box, even when the chosen side was wrong at first.",
                "On a light film edge: set Edge to Clear edge or Automatic, Side to Left or Right, Sensitivity 50, Search area 36. On 16mm both holes are found, even when the upper hole is weaker. The crop then sits between those two holes, on one film frame. The green box stays on the hole and does not run across the light film edge. Side Automatic keeps the hole that lies by the scan edge. Two bright spots in the picture, at the perforation pitch, do not take that side. Place the green box on a complete hole. A hole cut off at the top shifts the corner, because the missing edge lies on the scan edge.",
                "If the search area is narrower than the hole, or a wide light picture makes the dark edge look too light, the hole is still searched. A box that was found earlier does not keep the search on that side. A box you place on a hole yourself still sets the search side.",
                "Second perforation area is optional. Tick it and choose left, right, top or bottom. Drag a side to place that second box.",
                "On Frame crop, Tab moves to the next tab and Shift+Tab moves to the previous tab. The repair and fill controls sit on Perforation, under the perforation settings. The status line and Stop stay under the tabs.",
                "Draw frame lets you drag the crop rectangle on the picture. The crop lines may take part of the perforation on the left and the right. Fill perforation is on by default and can be switched off. Each hole that falls inside the crop is filled with a piece of picture about the same size as that hole. Choose left-top, left-bottom, right-top, right-bottom, or Automatic. Next to that list, UL, BL, UR or BR shows the active corner. Automatic goes left-top, left-bottom, right-top, then right-bottom, and the mark follows the corner being drawn. Draw fill piece runs three steps: cut out the area, place it over the perforation, then left-click to confirm. Moving and resizing stay manual. The yellow crop stays fixed during these steps. The active area has a red edge. Right-click goes one step back. Soft edge fades the join.",
            ],
            [],
        ),
        (
            "Repair, fill and filters",
            [
                "Draw repair rectangle is green. First drag the size in a corner of the crop, then drag the piece of picture that fills that corner. This works in all four corners, up to four at once. Soft edge fades that join too.",
                "Draw fill area places a rectangle anywhere inside the crop, up to eight areas. The area is filled with the picture next to it, in the same direction, only from the first fill-range frame through the last. Soft edge starts at 20. Soft edge of the fill area has its own value. A drawn fill piece or fill area can be dragged, and its edges change the size.",
                "Clear is a dull red button and clears the drawn fill piece. Copy from previous frame is a dull blue button. Copy from previous frame or Copy from next frame copies a dragged area onto exactly the same place. The restored frame is saved under the same name in fixed frames. The original goes to Beschadigde frames. Put restored frames back is brown and returns the restored frames to the film. Put damaged frames back is blue and returns the old frames. Crop restored frames puts the approved frames back with the film and saves the crop in the output folder. The source folder display uses red text. The output folder display uses green text.",
                "The Filters tab applies a chain to every cropped frame. A left double-click on a filter under Available puts it under Active. A left double-click on a filter under Active puts it back under Available. The chain can include crop, size, rotate, mirror, greyscale, brightness, contrast, gamma, saturation, sharpen, blur, denoise, invert and Color YUV. Brightness, contrast, gamma, saturation, sharpen, blur, denoise, crop and size have a slider beside the number. Automatic sets brightness, contrast and gamma from the picture. Automatic contrast ignores the darkest and lightest one percent, so a white imprint or a few dust specks do not keep the picture flat. The imprint is placed after the filters. Show filters on the picture shows the result in the crop.",
            ],
            [],
        ),
        (
            "Faults, duplicates and export",
            [
                "On the Faulty frames tab, Find faulty frames measures the folder. The count sits to the left of that button. The same tab holds Duplicate frames and Rescan. Rescan faulty frames, Rescan the whole folder and Rescan this range measure again. The range button uses From and To. Pause and Continue stop and resume a long job. Stop ends it. The lines and the perforation box on the frame you are looking at stay where they were.",
                "On a faulty frame you can move the crop and the perforation. Save correction keeps that position for this frame only. The list marks a saved frame as Corrected. Correct every faulty frame first. Place corrected frames back then crops those frames with their saved positions and takes the successful ones off the fault list. The crop of the rest of the film stays as it was.",
                "Find identical frames, on the Faulty frames tab, looks for frames that look alike. Move to the duplicate folder puts those frames aside.",
                "Renumber frames, on the Faulty frames tab, gives every frame in the source folder a new prefix and a closed numbering from From to To. The button and the shortcut work only after the faulty frames have been taken out of the folder. The shortcut can be changed in Preferences.",
                "Crop, Pause, Continue and Stop sit at the top of the Crop panel. Undo, Reset inputs and Redo sit on the next row. Crop writes the frames to the output folder. Reset inputs puts the values back, and keeps the source folder and the output folder. Add selection puts a range in the list. This frame puts the frame you are looking at in the list. Each selection keeps the crop settings, filters, imprint, watermark, frame position and perforation from that moment. The list shows the filters as abbreviations, for example kl for Color YUV and zww for greyscale. Click a selection to put those settings back, including the frame and the perforation. Crop then uses that saved frame and perforation for the frames in the selection. Only the selections makes Crop cut every selection in one run, each with its own saved settings. Each selection shows when it was processed.",
                "Frames that the crop skips move to the overgeslagen folder inside the source folder. You can look at them there, correct them, and put them back to crop them again.",
                "Make MP4 writes an MP4 from the cropped frames in the output folder. Frame rate starts at 24. Choose where the file goes. While it writes, the remaining time is shown. Stop ends that export.",
                "On Export, Automatic crop chooses the edge, the side and the sensitivity for each frame. The crop falls on the film picture, without the film margin on the left.",
                "On Export, Find white band looks in the output folder for cropped frames with a white vertical band on the left. Move to the white band folder puts those frames in the white band folder inside the output folder.",
                "Undo takes back the last edit. Ctrl+Z does the same. Redo puts that edit back. Alt+Z does the same. This covers the crop, the perforation, repair, fill, filters, imprint and the watermark.",
                "On the Inprint tab, Watermark puts text, a logo, or both on every cropped frame. Place, transparency, size, logo size and the downward shift each have a slider beside the control. The imprint text has a slider beside place, transparency, size, the downward shift, and the first and last frame. The frame sliders follow the number of frames in the folder.",
            ],
            [],
        ),
    ],
}

NL = {
    "file": "Film-restauratie-handleiding.pdf",
    "title": "Film restauratie",
    "subtitle": "Handleiding",
    "sections": [
        (
            "Wat dit programma doet",
            [
                "Film restauratie heeft twee tabbladen. AEO-Light haalt het optische geluid uit de film en kan een video schrijven. Frame crop snijdt elk gescand frame uit tot het beeld, met de perforatie als anker. F1 opent AEO-Light. F2 opent Frame crop. Onder Voorkeuren kan Vensterlayout de preview op volledig scherm op een tweede monitor zetten. Dezelfde keuze kan AEO-Light op het ene scherm en Frame crop op het andere scherm zetten, zonder volledige preview. Select language opent de taalkeuze. Voorkeuren bevat ook de taal, het lichte of donkere thema, het lettertype, de lettergrootte en de sneltoetsen. Onder Standaardmappen kiest Frame crop-projecten de map voor Frame crop-projecten. Nieuw project bewaart het project daar en opent daarna de bronmap uit Bronscans. Voorkeuren opent op het tabblad Algemeen, en de andere tabbladen blijven zichtbaar. Een groter lettertype houdt de teksten van AEO-Light leesbaar. Op één scherm heeft AEO-Light links een paneel voor de instellingen en rechts een paneel voor de preview. Het linkerpaneel volgt de beschikbare breedte, ook in HD. Onder de preview schuift een schuif door de frames, en knoppen met een pijl naar links en naar rechts gaan één frame verder. Groepstitels blijven boven de eerste regel van de bediening. Open project in Frame crop laat de AEO-Light-preview verborgen.",
                "Het programmabestand heet nog AEO-Light.exe. De venstertitel volgt de taal: Film restauratie in het Nederlands, en Film restoration in het Engels.",
            ],
            [],
        ),
        (
            "Installeren en starten",
            [
                "Download Film-restauratie-Setup.exe van de release en start het. De installatie zet het programma voor deze gebruiker neer en maakt een snelkoppeling in het startmenu. AEO-Light-Windows-x64.zip blijft beschikbaar: pak het uit naar een map zoals C:\\AEO-Light\\ en start AEO-Light.exe. Start het programma niet vanuit het zip-bestand.",
                "Frame crop heeft Python 3.10 of nieuwer nodig. Ontbreekt die Python, dan installeert de setup Python 3.12 en de nodige bibliotheken. De map framesnede moet naast AEO-Light.exe blijven staan. De twee PDF-handleidingen staan in diezelfde map.",
            ],
            [],
        ),
        (
            "Taal en knophulp",
            [
                "Kies English of Nederlands rechts bovenaan, naast de tabbladen. De keuze blijft bewaard.",
                "Het vak Help naast die keuze zet de knophulp aan of uit. Staat de hulp aan, houd de muis op een knop voor een korte uitleg. Staat de hulp uit, dan blijft die uitleg weg. Het menu Help opent ook deze handleiding.",
            ],
            [],
        ),
        (
            "AEO-Light",
            [
                "Nieuw project kiest de bronbeelden. Stel het geluid, het beeld en de uitvoer in. Proefdraaien maakt een korte proef, Exporteren schrijft het hele resultaat. In de wachtrij bewaart meerdere taken. Pauze, Stop en Ga verder staan naast Exporteren. Audio output WAV kan uit. Output video start dan toch met het geluidsspoor. Onderaan Extract A/V gebruikt het overzicht Instellingen de vrije ruimte onder dat paneel, zodat er minder gescrold hoeft te worden. Het overzicht kan worden afgedrukt. In HD is het linkerpaneel breed genoeg voor de knoppen. Beeldverhouding en resolutie zetten dezelfde frame-afmetingen op Frame crop, tabblad Frames. Een aanpassing van Breedte of Hoogte daar past de beeldmaat in AEO-Light meteen aan. De uiteindelijke afmetingen blijven in beide gelijk. Een MP4 met optisch geluid toont het optische geluidsspoor niet in het filmbeeld.",
                "Project bewaren schrijft het AEO-Light-project. Een gekoppeld Frame crop-project opent mee. Een project dat je in AEO-Light of in Frame crop opent, staat meteen in beide programma's klaar om te bewerken. Openen vanuit Frame crop laadt ook het gekoppelde AEO-Light-project, terwijl de AEO-Light-preview op het eigen tabblad blijft. Staat het project al open in AEO-Light, dan opent Frame crop het zonder AEO-Light opnieuw te laden. De preview van AEO-Light of Frame crop is alleen zichtbaar op het eigen tabblad. Een project zonder eigen beeldlook opent met het neutrale beeld, dezelfde stand als Image Proc, Image Presets, Neutraal.",
                "Stabilisatiemethode kiest hoe AEO-Light het beeld stilzet. Perforatie Frame crop is de eerste keuze en volgt de kant, de rand, de gevoeligheid en de zoekstrook van Frame crop. Picture-strip is de tweede keuze en houdt de vorige stabilisatie.",
            ],
            [
                "Startpunt en Eindpunt markeren het eerste en het laatste frame van het bereik. Op Beeldverwerking staan ze in het paneel Witbalans & Rotatie, onder Scanframe. Draaien en de waarde staan onder Scanframe.",
                "Pause Batch, Skip Current en Retry Failed sturen een wachtrij die loopt.",
                "Test FFmpeg controleert of de videoschrijver gevonden wordt. De eerste video-export wacht tot FFmpeg gestart is, en probeert die controle opnieuw als de eerste start traag is.",
                "Bij het exporteren van een video met geluid blijft de resterende tijd meetellen tijdens de beeldframes en tijdens het coderen van de video. De gele tijdweergave blijft binnen het venster.",
                "De export heeft minstens twee geladen frames nodig. Is er maar één frame geladen, of valt Frame uit voorbij het laatste geladen frame, dan meldt AEO-Light hoeveel frames geladen zijn. Open de eerste genummerde afbeelding van de reeks, of open het videobestand. Een bewaarde videobron opent opnieuw als video. De reeks loopt door als de bestandsnaam meer cijfers krijgt, of als een nummer ontbreekt.",
                "Exporteren maakt de map van het WAV-bestand en van de video als die map nog ontbreekt. Kan het WAV-bestand daarna niet worden geopend, dan noemt de melding het pad.",
                "Op A/V-track heeft elke schuifknop de kleur van de lijn die hij verzet. De schuifbaan zelf is grijs. Op een hoog paneel, zoals bij 4K, staan de regels van Optisch geluid en Video verder uit elkaar en vullen ze het paneel. Op een lager paneel, zoals bij HD, blijven de regels dichter bij elkaar zodat alles op het beeld past.",
                "Klik in Frame in of Frame uit en typ het framenummer. De klik selecteert het huidige getal, zodat het getypte getal het vervangt. Frame uit kan ook getypt worden wanneer het al het laatste geladen frame toont.",
            ],
        ),
        (
            "Frame crop: mappen en project",
            [
                "Op Frame crop staan de scanstatus, de resterende tijd en Stop rechts bovenaan, boven de tabbladen. Onder Voorkeuren kiest Lettertype een groter lettertype voor alle teksten. Dat is bedoeld voor 4K-schermen. Frame crop opent op Project. Nieuw project vraagt een naam. Daarna worden de volgende acties in dat project bewaard. AEO-Light en Frame crop gebruiken dezelfde projectnaam. Nieuw project in AEO-Light maakt ook het Frame crop-project aan. Als de doelmap van Frame crop beelden bevat, wordt die map de bron van AEO-Light. De AEO-Light-instellingen worden in hetzelfde project bewaard als de uitsnede. Het AEO-Light-project en het Frame crop-project worden in dezelfde map bewaard. Kies op Exporteren de bronmap en de doelmap. Bewaar project legt de mappen, de lijnen en de foute frames vast. De bewaarde projecten staan in een lijst onder Project. Een klik kiest een project. Open project leest het gekozen project. Delete en Wis project vragen eerst om bevestiging. Annuleren laat het project staan. Rechtsklikken geeft Wis project, Hernoemen en Rangschikken. Rangschikken kan op naam, nieuwste eerst, of het gekozen project omhoog of omlaag zetten. Project sluiten sluit het project. De mappen blijven staan tot je een nieuwe bron kiest. Gelijke functies staan samen in een kader. Klik op de titel van een kader om het samen te klappen, en klik opnieuw om het te openen. De uitsnedelijnen staan op het tabblad Frames. Elke knop is iets breder dan zijn eigen tekst. De knoppen hebben dezelfde hoogte en staan links op één lijn. Knoppen en displays hebben een vlakke rand. Stop en Bewaar project zijn rood. Project sluiten is donkerrood. Kies bronmap is lichtblauw. Kies doelmap is donkerder blauw. De zoekknoppen zijn lichter groen. Pauze is oranje. Ga verder is lichtblauw. Teken frame, Her-scan de hele map en Her-scan dit bereik zijn blauw. Bewaar formaat, Wis logo, Verwijder, Wis frame en Verwijderen zijn rood. Beschikbaar is groene tekst. Actief is rode tekst. Toevoegen is groen. Omhoog en Omlaag zijn grijs. De gekleurde knoppen hebben een matter uitzicht. Andere knoppen die een actie starten zijn groen. Invoervelden blijven leesbaar in de donkere modus, ook als ze uit staan. De mappentellers staan groot in hun eigen kleur: de bronmap roodbruin, de doelmap groen. De resterende tijd staat groot en geel in de tab-balk bovenaan. De tab-balk is hoog genoeg om dat hele display te tonen, met de rand boven de preview. Knoppen en tabbladen tonen hun hele tekst, ook Beeldverwerking, Instellingen importeren en Laatste instellingen laden. In AEO-Light staat daar dezelfde grote resterende tijd tijdens exporteren en andere lange bewerkingen.",
            ],
            [],
        ),
        (
            "Perforatie en uitsnedelijnen",
            [
                "Het groene vlak dekt de perforatie tot de rand. Op een doorzichtige rand blijft het vlak het hele gat dekken, ook als eerst alleen de heldere kern zichtbaar is. Het anker blijft dan op de binnenrand, en de uitsnede schuift niet mee. Sleep een zijde van dat vlak, of gebruik de groene randwaarden. Het vlak blijft binnen het beeld. Zet perforatie terug zoekt het gat opnieuw als het vlak zoek is. Het kader volgt die hoek. Sleep in het kader om het te verplaatsen. Bewaar project bewaart ook de AEO-Light-instellingen. Open project zet die instellingen terug.",
                "Vindt Frame crop geen perforatie, dan blijven het kader en het groene vlak op de vorige plaats en volledig binnen het beeld. Je kunt ze nog verslepen.",
                "Op het tabblad Frames zetten Breedte en Hoogte de uitsnede in pixels. De rand bij de perforatie blijft staan. Die maten volgen de beeldverhouding en de resolutie van AEO-Light, en een aanpassing hier past de beeldmaat van AEO-Light aan.",
                "Verberg maskers verbergt de lijnen en vlakken op het frame. Het vlak van de gekozen optie blijft zichtbaar. De opvullingen blijven staan.",
                "Rand kiest een donkere rand, een doorzichtige rand, of Automatisch. Automatisch bekijkt elk frame en wisselt tussen een donkere en een doorzichtige rand terwijl de frames gemeten of uitgesneden worden.",
                "Tweede referentie gebruikt de andere perforatie als het gekozen gat ontbreekt of zwak is. Het gestreepte vlak blijft op dat andere gat staan. De lijnen en beide perforatievlakken moeten aan elkaar vast blijven zitten. Kies op Perforatie het filmformaat: 8mm, Super 8, 16mm, 16mm dubbele perforatie, S16mm, 35mm of 70mm. Staat het tweede gat niet op de juiste plaats, dan zet Frame crop het gestreepte vlak op de standaardafstand van dat formaat, gelijk aan het eerste vlak. De tweede referentie gebruikt de rand van het gat. Een gat dat een klein stuk buiten het gestreepte vlak valt, kan nog werken als de vastgelegde rand van het vlak op het gat ligt. Dekt het vlak het gat niet, sleep of vergroot het gestreepte vlak dan tot het gat gedekt is en laat los. De afstand blijft daarna voor de film gelden. Vindt een later frame één van de twee gaten, dan blijft de positie behouden. Staat het groene vlak met de hand op een gat, dan zoekt de tweede referentie het andere gat vanaf dat vlak, ook als de gekozen kant eerst niet klopte.",
                "Op een lichte filmrand: Rand op Doorzichtige rand of Automatisch, Kant op Links of Rechts, Gevoeligheid 50, Zoekzone 36. Bij 16mm worden beide gaten gevonden, ook als het bovenste gat zwakker is. Het kader valt dan tussen die twee gaten, op één filmbeeld. Het groene vlak blijft op het gat en loopt niet over de lichte filmrand. Kant Automatisch houdt het gat dat bij de scanrand ligt. Twee lichte vlekken in het beeld, op de perforatiesteek, nemen die kant niet over. Zet het groene vlak op een heel gat. Een gat dat bovenaan is afgesneden verschuift de hoek, omdat de ontbrekende rand op de scanrand ligt.",
                "Is de zoekzone smaller dan het gat, of maakt een breed licht beeld de donkere rand te licht, dan wordt het gat toch gezocht. Een vlak dat eerder gevonden is, houdt de zoekkant niet vast. Een vlak dat je zelf op een gat zet, bepaalt de zoekkant wel.",
                "Tweede perforatievlak is een optie. Vink het aan en kies links, rechts, boven of onder. Sleep een zijde om dat tweede vlak te zetten.",
                "Op Frame crop gaat Tab naar het volgende tabblad en Shift+Tab naar het vorige. De herstel- en vulknoppen staan op Perforatie, onder de perforatie-instellingen. De statusregel en Stop blijven onder de tabbladen.",
                "Teken frame laat je het kader als rechthoek op het beeld slepen. De uitsnedelijnen mogen links en rechts een deel van de perforatie meenemen. Perforatie opvullen staat aan en kan uit. Elk gat dat in het kader valt, wordt gevuld met een stuk beeld van ongeveer dezelfde grootte als dat gat. Kies links-boven, links-onder, rechts-boven, rechts-onder, of Automatisch. Naast die lijst toont LB, LO, RB of RO de actieve hoek. Automatisch gaat links-boven, links-onder, rechts-boven, dan rechts-onder, en het teken volgt de hoek die getekend wordt. Teken opvuldeel loopt drie stappen: het vlak uitsnijden, het over de perforatie plaatsen, daarna links klikken om te bevestigen. Verplaatsen en aanpassen blijven handmatig. Het gele kader blijft vast tijdens deze stappen. Het actieve vlak heeft een rode rand. Rechts klikken gaat een stap terug. Zachte rand vervaagt de overgang.",
            ],
            [],
        ),
        (
            "Herstel, vulling en filters",
            [
                "Teken herstelvak is groen. Sleep eerst de grootte in een hoek van het kader, daarna het stuk beeld dat die hoek vult. Dat kan in de vier hoeken, tot vier tegelijk. Zachte rand vervaagt ook die overgang.",
                "Teken vulvlak zet een rechthoek op een vrije plaats in het kader, tot acht vlakken. Het vlak wordt gevuld met het beeld ernaast, in dezelfde stand, alleen van het eerste frame van het vulbereik tot en met het laatste. Zachte rand begint op 20. Zachte rand vulvlak heeft een eigen waarde. Een getekend opvuldeel of vulvlak kun je verslepen en aan de randen groter of kleiner maken.",
                "Wissen is een doffe rode knop en wist het getekende opvuldeel. Kopieer van vorig frame is een doffe blauwe knop. Kopieer van vorig frame of Kopieer van volgend frame zet een gesleept vlak op precies dezelfde plaats. Het herstelde frame wordt onder dezelfde naam bewaard in fixed frames. Het origineel gaat naar Beschadigde frames. Zet herstelde frames terug is bruin en zet de herstelde frames terug bij de film. Zet beschadigde frames terug is blauw en zet de oude frames terug. Snij herstelde frames uit zet de goedgekeurde frames terug bij de film en bewaart de uitsnede in de doelmap. De bronmapweergave heeft rode tekst. De doelmapweergave heeft groene tekst.",
                "Het tabblad Filters past een keten toe op elk uitgesneden frame. Links dubbelklikken op een filter onder Beschikbaar zet het onder Actief. Links dubbelklikken op een filter onder Actief zet het terug onder Beschikbaar. De keten kan uitsnede, formaat, draaien, spiegelen, grijswaarden, helderheid, contrast, gamma, verzadiging, verscherpen, vervagen, ruisonderdrukking, omkeren en Color YUV bevatten. Helderheid, contrast, gamma, verzadiging, verscherpen, vervagen, ruisonderdrukking, uitsnede en formaat hebben een schuif naast het getal. Automatisch zet helderheid, contrast en gamma vanuit het beeld. Automatisch contrast laat de donkerste en lichtste procent buiten beschouwing, zodat een witte inprint of een paar stofjes het beeld niet vlak houden. De inprint komt na de filters. Toon filters op het beeld laat het resultaat in het kader zien.",
            ],
            [],
        ),
        (
            "Fouten, dubbele frames en uitvoer",
            [
                "Op het tabblad Foute frames meet Zoek foute frames de map. De teller staat links naast die knop. Op dat tabblad staan ook Dubbele frames en Her-scan. Her-scan foute frames, Her-scan de hele map en Her-scan dit bereik meten opnieuw. De bereikknop gebruikt Van en Tot. Pauze en Ga verder stoppen en hervatten een lange taak. Stop beëindigt die taak. De lijnen en het perforatievlak van het frame dat je bekijkt blijven staan.",
                "Op een fout frame kun je het kader en de perforatie verplaatsen. Bewaar correctie houdt die stand alleen voor dit frame. De lijst zet Gecorrigeerd bij een bewaard frame. Corrigeer eerst elk fout frame. Plaats gecorrigeerde frames terug snijdt die frames daarna uit met hun bewaarde stand en haalt de gelukte frames van de foutenlijst. Het kader van de rest van de film blijft zoals het was.",
                "Zoek identieke frames staat op het tabblad Foute frames en zoekt frames die op elkaar lijken. Verplaats naar dubbel zet die frames apart.",
                "Hernummer frames staat op het tabblad Foute frames en geeft elk frame in de bronmap een nieuwe voortekst en een gesloten nummering van Van tot Tot. De knop en de toets werken pas als de foute frames uit de map zijn gehaald. De toets kan in Voorkeuren worden gewijzigd.",
                "Uitsnijden, Pauze, Ga verder en Stop staan bovenaan het kader Uitsnijden. Ongedaan, Zet invoer terug en Opnieuw staan op de rij daaronder. Uitsnijden schrijft de frames naar de doelmap. Zet invoer terug zet de waarden terug en laat de bronmap en de doelmap staan. Selectie toevoegen zet een bereik in de lijst. Dit frame zet het frame dat je bekijkt in de lijst. Elke selectie bewaart de uitsnede, de filters, de inprint, het watermerk, het frame en de perforatie van dat moment. De lijst toont de filters als afkorting, bijvoorbeeld kl voor Color YUV en zww voor grijswaarden. Klik een selectie om die instellingen terug te zetten, ook het frame en de perforatie. Uitsnijden gebruikt daarna dat bewaarde frame en die perforatie voor de frames in de selectie. Alleen de selecties laat Uitsnijden alle selecties in één run uitsnijden, elk met de eigen bewaarde instellingen. Elke selectie toont wanneer die verwerkt is.",
                "Frames die het uitsnijden overslaat, gaan naar de map overgeslagen in de bronmap. Daar kun je ze bekijken, bijwerken en terugzetten om ze opnieuw uit te snijden.",
                "Maak MP4 schrijft een MP4 van de uitgesneden frames in de doelmap. Framesnelheid begint op 24. Kies waar het bestand komt. Tijdens het maken zie je de resterende tijd. Stop beëindigt die uitvoer.",
                "Op Exporteren kiest Automatische uitsnede per frame de rand, de kant en de gevoeligheid. Het kader valt op het filmbeeld, zonder de filmrand links.",
                "Op Exporteren zoekt Zoek witte band in de doelmap naar uitgesneden frames met een witte verticale band links. Verplaats naar witte band zet die frames in de map witte band in de doelmap.",
                "Ongedaan zet de laatste bewerking terug. Ctrl+Z doet hetzelfde. Opnieuw zet die bewerking weer. Alt+Z doet hetzelfde. Dat geldt voor de uitsnede, de perforatie, herstel, vulling, filters, inprint en het watermerk.",
                "Op het tabblad Inprint zet Watermerk tekst, een logo, of allebei op elk uitgesneden frame. Plaats, transparantie, grootte, logo grootte en omlaag hebben elk een schuif naast het veld. De inprinttekst heeft een schuif naast plaats, transparantie, grootte, omlaag, van frame en tot frame. De schuiven van de frames volgen het aantal frames in de map.",
            ],
            [],
        ),
    ],
}


def build(spec):
    style = styles()
    path = ROOT / spec["file"]
    doc = SimpleDocTemplate(
        str(path),
        pagesize=A4,
        leftMargin=18 * mm,
        rightMargin=18 * mm,
        topMargin=16 * mm,
        bottomMargin=16 * mm,
        title=spec["title"],
        author="Film restoration",
    )
    story = [
        Paragraph(spec["title"], style["title"]),
        Paragraph(spec["subtitle"], style["h"]),
        Spacer(1, 4),
    ]
    for heading, paragraphs, items in spec["sections"]:
        story.append(Paragraph(heading, style["h"]))
        for text in paragraphs:
            story.append(Paragraph(text, style["p"]))
        if items:
            story.append(bullets(items, style["li"]))
            story.append(Spacer(1, 6))
    doc.build(story)
    print(path)


if __name__ == "__main__":
    build(EN)
    build(NL)
