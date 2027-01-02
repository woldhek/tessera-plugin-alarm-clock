# Changelog

## 0.5.2 - 2027-01-02
- The card on a small screen: the digits and their arrows take the size that fits inside the ring, the pills step down
  to the time alone rather than cut it, and the key to skip becomes its icon when the row is narrow, so when it rings
  stays readable.
- The card on a large lying screen: the ring as tall as the card, with the pills, days and switch beside it.
- A small night clock shows an alarm days away as "Su 08:30" instead of the time alone; on a 10-inch page its words
  are larger.
- Words and icons on the keys, the days (the skipped day too) and an alarm that is off in ink, readable on the light
  look.

## 0.5.1 - 2026-12-26
- 0.5.0 did not build on a screen (a type mix-up in the hollow sun); it does now.

## 0.5.0 - 2026-12-26
- **Skip the next one**: a key beside the switch leaves out an alarm's next time once, its days stay. The day turns to a
  ring of amber, the sun hollow, and the row says when it rings after; **Undo** takes it back. It ends by itself once
  that time has gone, or when the alarm's time, days or switch change. The night clock shows "Lie-in tomorrow".
- Two new switches, `switch.<screen>_alarm_1_skip_next` and `_alarm_2_skip_next`, so an automation can skip a day; the
  tile of another screen's alarm skips through them too (two new options, filled by Fill from a device).
- The top bar item and the sensors of each alarm say when it really rings: past a time it skips.

## 0.4.2 - 2026-12-26
- The sun stays under the finger while you drag it round the ring, and the rest of the card holds still meanwhile.
  Thanks to @slarti42.
- Portuguese (Brazil): the plugin's texts on the screen and in the app. Thanks to @fabiobrolo.
- **Next alarm 1** and **Next alarm 2** for a page's top bar: when that alarm goes off next ("Tomorrow 07:00"), amber
  in its last hour, the bell while it rings; nothing while it is off.
- Two new sensors, `sensor.<screen>_alarm_1_next` and `_alarm_2_next`: the same words, for a dashboard.

## 0.4.1 - 2026-12-04
- The card on a lying screen too low for it (the Guition 4.3-inch in landscape): the ring at the left, the pills, the
  days in two rows and the switch beside it, so nothing is cut off at the bottom. Everywhere the ring now gives way to
  the room the card has.
- Words under the switch that do not fit step down to a smaller face, then to the day and the time alone.
- A night clock of one column and two rows keeps its ring within the tile.

## 0.4.0 - 2026-12-04
- A new tile, **Alarm of another screen**: the night clock of another screen with this plugin (Fill from a device),
  whose card sets that screen's alarms through Home Assistant. A tap while that screen rings stops it.
- The card: drag the sun round the ring to set the time (steps of five minutes; the arrows stay for fine-tuning), the
  ring runs from now to the alarm instead of a fixed eight hours, and a tap on the chosen pill turns its alarm on or off.
- The colon between the hours and the minutes is two dots, so it shows in every font (it was a box on some screens).
- The pills no longer run into each other on a narrow screen: the name steps down to its number.
- Five alarm tones (Beeps, Chime, Marimba, Gentle, Birds) and your own `sounds/own.wav`, chosen with **Alarm tone**;
  **Alarm volume** rings louder than the screen and puts its volume back after.
- The large night clock takes the clock's own large digits.
- Needs Tessera 0.4.111 or later (plugin API 0.29).

## 0.3.0 - 2026-11-14
- The tile is a night clock: the time in a ring that fills in towards the alarm's sun, how long there is left to
  sleep, purple at night and amber in the last hour. It can take a whole page.
- The card sets the time inside a ring of the day, with amber day keys; the popup is a rising sun with a greeting.
- Needs Tessera's dev branch (plugin API 0.25) until its next release.

## 0.2.0 - 2026-11-14
- A new look: the time with arrows up and down, round day keys, a switch that says when the alarm rings, and both
  alarms on a tile of 2x1 or larger.
- Each alarm has its own sensor that is on while it rings, for automations; the popup names the alarm.
- The media player is gone from the plugin: play any sound on any speaker from an automation on the ringing sensor
  (see the README). Remove the input **Media player** and the file under My media if you set them up.

## 0.1.3 - 2026-11-14
- The media player's alarm is one cycle of beeps (a few kB, not ten minutes), played again every three seconds
  while the alarm rings, on any media player. Upload the new `media/tessera-alarm-clock.mp3` under My media.

## 0.1.2 - 2026-11-14
- The media player's alarm comes from Home Assistant's own media folder, not from the internet: upload
  `media/tessera-alarm-clock.mp3` under My media once.

## 0.1.1 - 2026-11-14
- A media player chosen for the screen now plays the alarm's own beeps when **Media to play** is empty; before, it
  played nothing. The screen's log says what it sent.

## 0.1.0 - 2026-11-14
- First version: two alarms set on the screen, each with a time, its days and an on/off key.
- A popup with Snooze and Stop when an alarm goes off; a sound on a screen with a speaker, and on a media player
  of Home Assistant when you choose one.
- Every alarm is an entity of the screen in Home Assistant, with a sensor for the next alarm and one that is on while
  it rings.
