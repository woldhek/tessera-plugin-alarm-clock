#pragma once
#include <cstdint>
#include <string>

#include "esphome/core/component.h"
#include "esphome/core/defines.h"
#include "esphome/components/binary_sensor/binary_sensor.h"
#include "esphome/components/datetime/time_entity.h"
#include "esphome/components/number/number.h"
#include "esphome/components/select/select.h"
#include "esphome/components/switch/switch.h"
#include "esphome/components/text/text.h"
#include "esphome/components/text_sensor/text_sensor.h"
#include "esphome/components/smart_display/plugin_api.h"
#include "esphome/components/smart_display/plugin_sound.h"   // empty on a screen without a speaker

namespace esphome::alarm_clock {

constexpr int ALARMS = 2;
// The days of an alarm as bits: 1 Monday, 2 Tuesday, ... 64 Sunday. 0: it rings once and turns itself off.
constexpr uint8_t EVERY_DAY = 127, WEEKDAYS = 31, WEEKEND = 96;

// Two alarms as the glass shows and sets them: this screen's own (the plugin), or another screen's, through its entities
// in Home Assistant (the tile "Alarm of another screen"). The tile and the card draw either.
class Alarms {
 public:
  virtual ~Alarms() = default;
  virtual bool known() const { return true; }   // false until another screen's alarms have come
  virtual int hour(int alarm) const = 0;
  virtual int minute(int alarm) const = 0;
  virtual bool enabled(int alarm) const = 0;
  virtual uint8_t days(int alarm) const = 0;
  virtual void set_time(int alarm, int hour, int minute) = 0;
  virtual void set_enabled(int alarm, bool on) = 0;
  virtual void set_days(int alarm, uint8_t days) = 0;
  // What goes on now. ring_alarm(): the alarm that rings or is snoozed, -1 for a test or when it is not known.
  virtual bool ringing() const = 0;
  virtual bool snoozed() const { return false; }
  virtual int ring_alarm() const { return -1; }
  virtual uint32_t snooze_until() const { return 0; }
  virtual void stop() = 0;
  // Its next time is skipped: once, its days stay (the switch "Alarm 1 skip next").
  virtual bool can_skip() const { return false; }   // there is a switch to skip with
  virtual bool skipped(int /*alarm*/) const { return false; }
  virtual void set_skipped(int /*alarm*/, bool /*on*/) {}
  // When an alarm's next time is (0 when it is off or the clock is not set), whether it rings then or not.
  uint32_t next_of(int alarm, uint32_t now) const;
  // When it rings next: past a time it skips (0 for an alarm of no days that skips its one time). And the time it skips.
  uint32_t rings_at(int alarm, uint32_t now) const;
  uint32_t skips_at(int alarm, uint32_t now) const { return skipped(alarm) ? next_of(alarm, now) : 0; }
  // When the next alarm of all rings (a snooze counts).
  virtual uint32_t next_alarm(uint32_t now) const;
};

// The plugin: it holds no alarm itself. Each alarm is ESPHome entities of plugin.yaml (a time, a switch, a text of days,
// a binary sensor that is on while it rings), kept on the screen and shown in Home Assistant, so the card on the glass
// and an automation set the same thing. The plugin watches the screen's clock, rings, and draws the tile, the card and
// the popup. What a speaker of Home Assistant plays is Home Assistant's to decide, from the ringing sensors.
class AlarmClock : public Component, public tessera::Plugin, public Alarms {
 public:
  void setup() override;
  float get_setup_priority() const override { return setup_priority::DATA; }
  void on_interval(uint32_t now_ms) override;
  bool settings(tessera::SettingsPage &page) override;
  void before_update() override { stop(); }
#ifdef USE_SPEAKER
  // The part parts/sound.yaml, on a screen with a speaker: an alarm rings on it.
  void loop() override { sounds_.loop(); }
  void set_speaker(speaker::Speaker *s) { sounds_.set_speaker(s); }
  void set_tone(int index, tessera::Sound s) {
    if (index >= 0 && index < TONES) tones_[index] = s;
  }
  void set_sound_on(switch_::Switch *s) { sound_on_ = s; }
  void set_tone_select(select::Select *s) { tone_select_ = s; }
  void set_volume(number::Number *n) { volume_ = n; }
#endif

  void set_ringing(binary_sensor::BinarySensor *s) { ringing_sensor_ = s; }
  void set_next(text_sensor::TextSensor *s) { next_sensor_ = s; }
  void set_snooze(switch_::Switch *s) { snooze_switch_ = s; }
  void set_snooze_minutes(number::Number *n) { snooze_minutes_ = n; }
  void set_ring_minutes(number::Number *n) { ring_minutes_ = n; }
  void set_alarm(int index, datetime::TimeEntity *time, switch_::Switch *enabled, text::Text *days,
                 binary_sensor::BinarySensor *ringing) {
    if (index < 0 || index >= ALARMS) return;
    time_[index] = time;
    enabled_[index] = enabled;
    days_[index] = days;
    alarm_ringing_[index] = ringing;
  }
  // Optional: a text sensor per alarm with its next day and time in words ("Tomorrow 07:00"), empty while it is off.
  void set_alarm_skip(int index, switch_::Switch *skip) {
    if (index >= 0 && index < ALARMS) skip_[index] = skip;
  }
  void set_alarm_next(int index, text_sensor::TextSensor *next) {
    if (index >= 0 && index < ALARMS) alarm_next_[index] = next;
  }

  // An alarm as its entities say it is now, and a change from the glass.
  int hour(int alarm) const override { return time_[alarm]->hour; }
  int minute(int alarm) const override { return time_[alarm]->minute; }
  bool enabled(int alarm) const override { return enabled_[alarm]->state; }
  uint8_t days(int alarm) const override;
  void set_time(int alarm, int hour, int minute) override;
  void set_enabled(int alarm, bool on) override;
  void set_days(int alarm, uint8_t days) override;
  bool can_skip() const override { return skip_[0] != nullptr; }
  bool skipped(int alarm) const override {
    return skip_[alarm] != nullptr && skip_[alarm]->state && enabled(alarm);
  }
  void set_skipped(int alarm, bool on) override;

  bool ringing() const override { return ringing_; }
  bool snoozed() const override { return !ringing_ && snooze_until_ != 0; }
  int ring_alarm() const override { return ring_alarm_; }
  uint32_t snooze_until() const override { return snooze_until_; }
  bool snooze_on() const { return snooze_switch_ != nullptr && snooze_switch_->state; }
  int snooze_minutes() const { return minutes_(snooze_minutes_, 5); }

  // The entities of another screen's alarms that a tile "Alarm of another screen" was given, kept by the tile's index in
  // the layout so its card can set them. ids: in the order of REMOTE_OPTIONS (alarm_clock.cpp).
  static constexpr int REMOTE_TILES = 4, REMOTE_IDS = 11;
  void keep_remote(int tile, const std::string ids[REMOTE_IDS]);
  const tessera::Text *remote_ids(int tile) const;
  // Words for the glass: an alarm's days ("Mon–Fri", "Weekend", "Once"), and when it rings ("Rings in 9 h 30 min").
  std::string days_words(uint8_t days) const;
  std::string until_words(uint32_t at, uint32_t now) const;
  // A moment short, for a top bar and the sensors of each alarm: "Today 07:00", "Tomorrow 07:00", "Mo 07:00".
  // An alarm's day in a word: the day of the week within a week, else the date.
  std::string day_name(uint32_t at) const;
  std::string next_short(uint32_t at) const;
  // "8 h 20 min left to sleep" (brief: "8 h 20 left"), and a greeting for the time of day ("Good morning").
  std::string sleep_words(uint32_t seconds, bool brief = false) const;
  std::string greeting(uint32_t now) const;
  // A screen that shows 12 hours writes 13:00 without a 13.
  bool twelve_hours() const;

  // Stop the alarm that rings or is snoozed; snooze the one that rings; ring now (a test, a key of Home Assistant).
  void stop() override;
  void snooze() { snooze_(true); }
  void ring_now();
  // The popup went by itself (its close key, a tap beside it, an alert).
  void dismissed();

 protected:
  void ring_(int alarm, uint32_t now, bool first);
  void snooze_(bool close);
  void show_();
  void quiet_();
  void publish_ringing_(bool on);
  int minutes_(number::Number *n, int fallback) const;
  tessera::BarItem bar_item_(int alarm) const;

  datetime::TimeEntity *time_[ALARMS]{};
  switch_::Switch *enabled_[ALARMS]{};
  text::Text *days_[ALARMS]{};
  binary_sensor::BinarySensor *alarm_ringing_[ALARMS]{};
  binary_sensor::BinarySensor *ringing_sensor_{};
  text_sensor::TextSensor *next_sensor_{};
  text_sensor::TextSensor *alarm_next_[ALARMS]{};
  switch_::Switch *skip_[ALARMS]{};
  int32_t shape_[ALARMS]{-1, -1};   // each alarm's switch, days and time when last looked at: a change ends a skip
  switch_::Switch *snooze_switch_{};
  number::Number *snooze_minutes_{}, *ring_minutes_{};

  bool ringing_ = false, published_ = false;
  int ring_alarm_ = -1;
  uint32_t ms_ = 0;              // millis() of the last interval
  uint32_t rang_ms_ = 0;         // when this ring started
  uint32_t woke_ms_ = 0;         // when the screen was last kept awake for it
  uint32_t first_rang_ = 0;      // the screen's clock when the alarm first went off, across its snoozes
  uint32_t snooze_until_ = 0;    // the screen's clock when it rings again, 0 while not snoozed
  uint32_t checked_minute_ = 0;  // the minute of the clock the alarms were last looked at
  uint32_t looked_ = 0;          // the second the next alarm was last worked out
  uint32_t next_told_ = 1;       // the next alarm Home Assistant was told (1: nothing yet)
  uint32_t alarm_next_told_[ALARMS]{1, 1};  // the same for each alarm's own sensor
  int alarm_next_day_ = -1;      // the day of the month those words were made on ("Tomorrow" changes at midnight)
  struct Remote {
    int tile = -1;
    tessera::Text ids[REMOTE_IDS];
  };
  Remote remotes_[REMOTE_TILES];
#ifdef USE_SPEAKER
  static constexpr int TONES = 6;
  const tessera::Sound &tone_() const;
  void loud_(bool on);
  tessera::Sound tones_[TONES];
  tessera::SoundPlayer sounds_;
  switch_::Switch *sound_on_{};
  select::Select *tone_select_{};
  number::Number *volume_{};
  bool raised_ = false;
#endif
};

}  // namespace esphome::alarm_clock
