# Changelog

## 0.5.2 - 2027-01-02
- De kaart op een klein scherm: de cijfers en hun pijltjes krijgen de maat die binnen de ring past, de pillen worden
  alleen de tijd in plaats van hem af te kappen, en de overslaan-toets wordt zijn icoon als de rij smal is, zodat
  leesbaar blijft wanneer hij afgaat.
- De kaart op een groot liggend scherm: de ring zo hoog als de kaart, met de pillen, dagen en schakelaar ernaast.
- Een kleine nachtklok toont een wekker die dagen weg is als "zo 08:30" in plaats van alleen de tijd; op een pagina van
  10 inch zijn de woorden groter.
- Tekst en iconen op de toetsen, de dagen (ook de overgeslagen dag) en een wekker die uit staat in inkt, leesbaar in
  de lichte look.

## 0.5.1 - 2026-12-26
- 0.5.0 bouwde niet op een scherm (een typefout in de holle zon); nu wel.

## 0.5.0 - 2026-12-26
- **Sla de volgende over**: een toets naast de schakelaar laat de eerstvolgende keer van een wekker één keer vallen,
  zijn dagen blijven. De dag wordt een ring van amber, de zon hol, en de rij zegt wanneer hij daarna afgaat; **Toch
  wel** draait het terug. Het vervalt vanzelf als die tijd voorbij is, of als de tijd, de dagen of de schakelaar van de
  wekker veranderen. De nachtklok toont "Morgen uitslapen".
- Twee nieuwe schakelaars, `switch.<scherm>_alarm_1_skip_next` en `_alarm_2_skip_next`, zodat een automatisering een
  dag kan overslaan; de tegel van een ander scherm slaat er ook mee over (twee nieuwe opties, gevuld door Fill from a
  device).
- Het item in de bovenbalk en de sensoren van elke wekker zeggen wanneer hij echt afgaat: voorbij een overgeslagen keer.

## 0.4.2 - 2026-12-26
- De zon blijft onder je vinger als je hem over de ring sleept, en de rest van de kaart staat intussen stil. Met dank
  aan @slarti42.
- Portugees (Brazilië): de teksten van de plugin op het scherm en in de app. Met dank aan @fabiobrolo.
- **Volgende wekker 1** en **Volgende wekker 2** voor de bovenbalk van een pagina: wanneer die wekker de volgende keer
  afgaat ("Morgen 07:00"), amber in het laatste uur, de bel terwijl hij afgaat; niets terwijl hij uit staat.
- Twee nieuwe sensoren, `sensor.<scherm>_alarm_1_next` en `_alarm_2_next`: dezelfde woorden, voor een dashboard.

## 0.4.1 - 2026-12-04
- De kaart op een liggend scherm dat er te laag voor is (de Guition 4,3-inch in landscape): de ring links, de pillen,
  de dagen in twee rijen en de schakelaar ernaast, zodat er onderaan niets meer afvalt. Overal past de ring zich nu
  aan de ruimte van de kaart aan.
- Tekst onder de schakelaar die niet past wordt kleiner, en anders alleen de dag en de tijd.
- Een nachtklok van één kolom en twee rijen houdt zijn ring binnen de tegel.

## 0.4.0 - 2026-12-04
- Een nieuwe tegel, **Wekker van een ander scherm**: de nachtklok van een ander scherm met deze plugin (Fill from a
  device), waarvan de kaart de wekkers van dat scherm via Home Assistant instelt. Een tik terwijl dat scherm afgaat
  stopt hem.
- De kaart: sleep de zon over de ring om de tijd in te stellen (per vijf minuten; de pijltjes blijven om precies af te
  stellen), de ring loopt van nu tot de wekker in plaats van vast acht uur, en een tik op de gekozen pil zet zijn wekker
  aan of uit.
- De dubbele punt tussen uren en minuten is twee stippen, zodat hij in elk lettertype staat (op sommige schermen was
  het een vierkantje).
- De pillen lopen op een smal scherm niet meer door elkaar: de naam wordt zijn nummer.
- Vijf wekkergeluiden (Piepjes, Klokjes, Marimba, Zacht, Vogels) en je eigen `sounds/own.wav`, te kiezen met
  **Alarm tone**; **Alarm volume** laat hem harder afgaan dan het scherm staat en zet het volume daarna terug.
- De grote nachtklok gebruikt de grote cijfers van de klok.
- Vraagt Tessera 0.4.111 of later (plugin-API 0.29).

## 0.3.0 - 2026-11-14
- De tegel is een nachtklok: de tijd in een ring die volloopt naar de zon van de wekker, hoe lang je nog mag slapen,
  paars 's nachts en amber in het laatste uur. Hij kan een hele pagina vullen.
- De kaart stelt de tijd in binnen een ring van de dag, met amber dagtoetsen; de popup is een opkomende zon met een
  begroeting.
- Vraagt Tessera's dev-branch (plugin-API 0.25) tot de volgende release.

## 0.2.0 - 2026-11-14
- Een nieuw uiterlijk: de tijd met pijltjes omhoog en omlaag, ronde dagtoetsen, een schakelaar die zegt wanneer de
  wekker afgaat, en beide wekkers op een tegel van 2x1 of groter.
- Elke wekker heeft een eigen sensor die aan is terwijl hij afgaat, voor automatiseringen; de popup noemt de wekker.
- De mediaspeler is uit de plugin: speel elk geluid op elke speaker vanuit een automatisering op de sensor (zie de
  README). Haal het bestand onder Mijn media weg als je dat had neergezet.

## 0.1.3 - 2026-11-14
- Het wekkergeluid voor de mediaspeler is één piepcyclus (een paar kB, geen tien minuten), elke drie seconden
  opnieuw gespeeld zolang de wekker afgaat, op elke mediaspeler. Upload de nieuwe `media/tessera-alarm-clock.mp3`
  onder Mijn media.

## 0.1.2 - 2026-11-14
- Het wekkergeluid voor de mediaspeler komt uit de eigen mediamap van Home Assistant, niet van internet: upload
  `media/tessera-alarm-clock.mp3` één keer onder Mijn media.

## 0.1.1 - 2026-11-14
- Een gekozen mediaspeler speelt nu de eigen piepjes van de wekker als **Af te spelen media** leeg is; eerst speelde
  hij dan niets. Het log van het scherm zegt wat het verstuurde.

## 0.1.0 - 2026-11-14
- Eerste versie: twee wekkers die je op het scherm instelt, elk met een tijd, zijn dagen en een aan/uit-toets.
- Een popup met Sluimeren en Stop als een wekker afgaat; een geluid op een scherm met een speaker, en op een
  mediaspeler van Home Assistant als je er een kiest.
- Elke wekker is een entiteit van het scherm in Home Assistant, met een sensor voor de volgende wekker en een die aan
  is terwijl hij afgaat.
