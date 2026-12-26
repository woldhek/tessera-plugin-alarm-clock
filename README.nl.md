# Wekker

> Nieuw. Vraagt Tessera 0.4.111 of later (plugin-API 0.29). Versie 0.4.0 heeft nog niet op een echt scherm gedraaid:
> zie Goed om te weten.

Een nachtklok en twee wekkers voor een Tessera-scherm, die je op het scherm zelf instelt: geen telefoon en geen Home
Assistant nodig om een wektijd te veranderen. De tegel is een klok in een ring die in de twaalf uur voor de wekker
volloopt naar een zon bovenaan, en zegt hoe lang je nog mag slapen. In het laatste uur kleurt hij van het paars van de
nacht naar het amber van de ochtend. Gaat een wekker af, dan komt er een zon op in een popup met **Sluimeren** en
**Stop**, en een scherm met een speaker laat geluid horen.

Elke wekker is ook een entiteit van het scherm in Home Assistant: een automatisering kan een wekker instellen en iets
doen als hij afgaat, met elke speaker en elk geluid dat je wilt. En een ander scherm kan de wekkers van dit scherm
tonen en instellen, met de tegel **Wekker van een ander scherm**.

![De plugin op de 10-inch, de 4-inch en de CYD](store.png)

## Instellen

1. Open in Tessera Plugins, kies **Add with a link** en plak
   `https://github.com/woldhek/tessera-plugin-alarm-clock`.
2. Vink het scherm aan en pas toe. Het scherm bouwt één keer.
3. Zet in Layout de tegel **Nachtklok** uit de groep Plugins op een pagina, in elke maat van 1x1 tot 2x2, of als hele
   pagina.
4. Tik op het scherm op de tegel. Kies **Wekker 1** of **Wekker 2**, stel de tijd in met de pijltjes, tik de dagen
   aan en zet de schakelaar aan.

## Op het scherm

- **De nachtklok (tegel).** De tijd van nu in een ring. De ring staat voor de twaalf uur voor de volgende wekker: hij
  loopt vol naar de zon bovenaan, met een wit stipje waar het nu is, en onder de klok "nog 8 u 20 slapen" en de tijd
  van de wekker. In het laatste uur kleuren de ring en het icoon amber. Een wekker die meer dan twaalf uur weg is: de
  ring is leeg en de tekst zegt wanneer hij afgaat. Van 1x1 (de ring naast de tekst, waar nodig korter) tot 2x2, of een
  hele pagina naast het bed. Een tik opent de kaart.
- **De kaart.** Bovenaan de twee wekkers als pillen, elk met zijn tijd; de gekozen wekker licht op. Daaronder de tijd
  van de gekozen wekker in een ring van de dag: middernacht bovenaan, een stipje voor nu, de zon op de wektijd, en de
  tijd van nu tot dan in paars. **Sleep de zon** over de ring om de tijd grof in te stellen (per vijf minuten); de
  pijltjes boven en onder de uren en minuten stellen hem precies in. Een tik op de pil die al gekozen is zet die wekker
  aan of uit. Dan de dagen als ronde toetsen, maandag eerst, amber als ze gekozen zijn, en een schakelaar die zegt
  wanneer hij afgaat: "Gaat af over 9 u 30 min", of een dag en een tijd. Elke verandering wordt meteen bewaard: er is
  niets om op te slaan.
- **Sla de volgende over.** Naast de schakelaar laat **Sla over** de eerstvolgende keer van de wekker één keer
  vallen, voor een vrije dag of om uit te slapen, zonder zijn dagen te veranderen. De toets van die dag krijgt een ring
  van amber in plaats van zijn vulling, de zon wordt hol, en de rij zegt wanneer hij daarna afgaat ("Daarna di
  07:00"); **Toch wel** draait het terug. Is die tijd voorbij, dan gaat de wekker weer gewoon af. Verander je de tijd,
  de dagen of de schakelaar, dan vervalt het overslaan. De nachtklok toont tot dan "Morgen uitslapen" met een lege
  ring.
- **Wekker van een ander scherm (tegel).** De nachtklok van een ander scherm met deze plugin, voor een scherm in een
  andere kamer: zet de tegel in Indeling, open zijn instellingen en kies dat scherm bij **Fill from a device** (Vul in
  vanuit een apparaat). Een tik opent dezelfde kaart, en elke verandering gaat via Home Assistant naar dat scherm. Op
  dit scherm gaat niets af; terwijl dat scherm afgaat, stopt een tik op de tegel hem. (Elke optie kan ook met de hand:
  de entiteiten *Alarm 1 time*, *Alarm 1*, *Alarm 1 days*, *Alarm 1 skip next* van dat scherm, hetzelfde voor wekker 2, *Alarm ringing*,
  *Next alarm* en *Stop alarm*.)
- **In de bovenbalk van een pagina** (Layout, de bovenbalk van de pagina, From plugins: *Volgende wekker 1* of *2*):
  wanneer die wekker de volgende keer afgaat ("Morgen 07:00", "ma 07:00"), amber in het laatste uur, een maan en de
  tijd terwijl hij sluimert, de bel terwijl hij afgaat. Niets terwijl de wekker uit staat.
- **Geen dagen gekozen**: de wekker gaat één keer af, op zijn eerstvolgende tijd, en zet zichzelf uit.
- **Als een wekker afgaat** gaat het scherm aan, ook vanuit stand-by en 's nachts: een zon komt op boven de rand van
  de popup en ademt, met "Goedemorgen" (of middag, avond) en de tijd. **Stop** beëindigt hem. De sluimertoets (een maan
  en de minuten) laat hem later opnieuw afgaan; de sluittoets van de popup en een tik naast de popup sluimeren ook.
  Terwijl hij sluimert zegt de nachtklok tot wanneer, en stopt de rij van de schakelaar op de kaart hem.
- **Niemand in de buurt**: een wekker stopt vanzelf na tien minuten (een instelling), en een wekker die steeds weer
  sluimert geeft het op een uur nadat hij voor het eerst afging.

![De nachtklok, de kaart en de popup op de Guition 4-inch](renders/guition-4inch.png)

![De kaart, de zon slepen, de tegel van een ander scherm en de hele pagina op een staand 4,3-inch scherm](renders/guition-4.3inch-portrait.png)

## Instellingen

Op het scherm: houd de bovenbalk vast, Settings, Plugins, Wekker. In Tessera: het tabblad Plugins van het scherm, de
details van de plugin, **Settings**. Dezelfde waarden zijn entiteiten van het scherm in Home Assistant.

- **Sluimeren**: toon de sluimertoets als een wekker afgaat (standaard aan). Uit: de popup heeft alleen Stop en komt
  terug tot iemand op Stop tikt.
- **Sluimertijd**: 1 tot 30 minuten, standaard 5.
- **Stopt vanzelf na**: 1 tot 60 minuten, standaard 10.
- **Wekkergeluid**: afgaan op de eigen speaker van het scherm (hieronder).
- **Wekkertoon** (Alarm tone): Piepjes, Klokjes, Marimba, Zacht, Vogels, of je eigen geluid (hieronder). Op het scherm
  speelt een geluid één keer als je het kiest.
- **Wekkervolume**: hoe hard hij afgaat, 0 tot 100 % op de volumeschaal van het scherm, standaard 70 %. Nooit zachter
  dan het scherm al staat; 0 gaat af op het volume van het scherm zelf. Als de wekker stopt komt het volume van het
  scherm terug.
- **Wekker testen**: laat het scherm nu afgaan.

## Geluid

Op een scherm met een speaker, van het bord zelf (de Guition P4-panelen bijvoorbeeld) of van een andere plugin, staat
het onderdeel **Afgaan op de speaker van het scherm** standaard aan: het gekozen geluid steeds opnieuw, op het
wekkervolume, tot de wekker stopt. Er komen vijf geluiden mee, allemaal gemaakt door `tools/make_sounds.py` in deze
repository (niets gedownload).

**Je eigen geluid.** Zet een WAV-bestand met de naam `own.wav` (16 bit, mono, liefst 16 kHz, hooguit zo'n 12 seconden,
met aan het eind de pauze die je wilt voor hij opnieuw speelt) in de map `components/alarm_clock/sounds/` van de plugin,
bouw het scherm en kies **Eigen geluid**. Dat werkt met een kopie van de plugin in de map `tessera-plugins/alarm_clock/`
van Home Assistant (via de netwerkshare); een installatie via de link haalt de bestanden van GitHub en heeft geen
`own.wav`. Zonder het bestand speelt Eigen geluid de piepjes. Elk willekeurig geluidsbestand zonder te bouwen: zet
**Wekkergeluid** uit en speel het af met een automatisering op de eigen mediaspeler van het scherm (een Guition
P4-paneel heeft er een) of een andere, zie hieronder.

Op de Guition 4-inch maakt de plugin
[Guition-speaker](https://github.com/woldhek/tessera-plugin-guition-speaker) van zijn speakeruitgang de speaker van
het scherm. Een scherm zonder speaker toont de popup zonder geluid.

Elk ander geluid, op elke speaker, regel je in Home Assistant: zie de automatisering hieronder.

## In Home Assistant

Het apparaat van het scherm krijgt deze entiteiten (`<scherm>` is de naam van het scherm):

| Entiteit | Wat |
|---|---|
| `time.<scherm>_alarm_1_time`, `time.<scherm>_alarm_2_time` | De tijd van de wekker. Stel hem in met de actie `time.set_value`. |
| `switch.<scherm>_alarm_1`, `switch.<scherm>_alarm_2` | De wekker aan of uit. |
| `text.<scherm>_alarm_1_days`, `text.<scherm>_alarm_2_days` | De dagen: een of meer van `mon,tue,wed,thu,fri,sat,sun` met komma's ertussen, of `daily`, `weekdays`, `weekend`. Leeg: hij gaat één keer af. |
| `binary_sensor.<scherm>_alarm_ringing` | Aan terwijl een wekker afgaat (ook een test), uit terwijl hij sluimert en als hij stopt. |
| `binary_sensor.<scherm>_alarm_1_ringing`, `binary_sensor.<scherm>_alarm_2_ringing` | Hetzelfde voor elke wekker apart. |
| `sensor.<scherm>_next_alarm` | Wanneer de volgende wekker afgaat, als tijdstip. |
| `sensor.<scherm>_alarm_1_next`, `sensor.<scherm>_alarm_2_next` | Wanneer die wekker de volgende keer afgaat, in woorden voor een dashboard ("Morgen 07:00", "ma 07:00"); leeg terwijl hij uit staat. |
| `button.<scherm>_stop_alarm`, `button.<scherm>_snooze_alarm` | Stop of sluimer de wekker die afgaat. |
| `button.<scherm>_ring_alarm` | Laat het scherm nu afgaan. |
| `switch.<scherm>_alarm_1_skip_next`, `switch.<scherm>_alarm_2_skip_next` | Aan: de eerstvolgende keer van de wekker wordt overgeslagen, zijn dagen blijven. Gaat vanzelf uit als die tijd voorbij is, of als de tijd, de dagen of de schakelaar van de wekker veranderen. Zo kan een automatisering een feestdag overslaan. |

Een geluid op een speaker in de kamer terwijl de wekker afgaat, en een notificatie. De sensor gaat uit bij Stop en
Sluimeren, en weer aan als het sluimeren voorbij is, dus de speaker volgt:

```yaml
alias: Wekker slaapkamer
mode: restart
triggers:
  - trigger: state
    entity_id: binary_sensor.slaapkamer_alarm_ringing
    to: "on"
    id: afgaan
  - trigger: state
    entity_id: binary_sensor.slaapkamer_alarm_ringing
    to: "off"
    id: stoppen
actions:
  - choose:
      - conditions:
          - condition: trigger
            id: afgaan
        sequence:
          - action: media_player.play_media
            target: { entity_id: media_player.slaapkamer }
            data:
              media_content_id: media-source://media_source/local/wekker.mp3
              media_content_type: music
          - action: notify.mobile_app_mijn_telefoon
            data: { message: "De wekker in de slaapkamer gaat af." }
    default:
      - action: media_player.media_stop
        target: { entity_id: media_player.slaapkamer }
```

Een andere integratie zet de wektijd:

```yaml
actions:
  - action: time.set_value
    target: { entity_id: time.slaapkamer_alarm_1_time }
    data: { time: "06:45:00" }
  - action: switch.turn_on
    target: { entity_id: switch.slaapkamer_alarm_1 }
```

## Goed om te weten

- De wekkers staan op het scherm en gaan af zonder Home Assistant, zolang het scherm zijn klok heeft. Home Assistant
  zet die klok na een start: een scherm dat start terwijl Home Assistant weg is, laat niets afgaan tot het terug is.
- Een wekker gaat af in de minuut van zijn tijd. Een scherm dat precies in die minuut herstart, mist hem.
- Elk scherm heeft zijn eigen twee wekkers; een ander scherm toont en stelt ze in met de tegel Wekker van een ander scherm.
- Een plugin kan de kaart niet op slot zetten: iedereen bij het scherm kan een wekker veranderen.
- 0.3.0 draaide op echte schermen. 0.4.0 is gecontroleerd met `check.py` van de plugins-repository en een compile
  tegen de headers van Tessera's dev, en getekend op een kleine testopstelling, niet op Tessera's preview-bench; het
  slepen over de ring, de geluiden en de tegel van een ander scherm hebben nog niet op een echt scherm gedraaid.
