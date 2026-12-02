#pragma once
#include <climits>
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
// Per-alarm Home Assistant Workday sync mode (matches select options order: Manual, Workday, Non-workday).
constexpr int WORKDAY_MANUAL = 0, WORKDAY_ON = 1, WORKDAY_OFF = 2;
// Days ahead checked via Home Assistant's workday.check_date (covers long holiday stretches).
constexpr int WORKDAY_SPAN = 14;

// The plugin: it holds no alarm itself. Each alarm is ESPHome entities of plugin.yaml (a time, a switch, a text of days,
// a workday sync select, a binary sensor that is on while it rings, and a next-alarm text sensor), kept on the screen
// and shown in Home Assistant, so the card on the glass and an automation set the same thing. The plugin watches the
// screen's clock, rings, and draws the tile, the card, the top bar items and the popup. What a speaker of Home
// Assistant plays is Home Assistant's to decide, from the ringing sensors.
class AlarmClock : public Component, public tessera::Plugin {
 public:
  void setup() override;
  float get_setup_priority() const override { return setup_priority::DATA; }
  void on_interval(uint32_t now_ms) override;
  void on_message(JsonObjectConst message) override;
  bool settings(tessera::SettingsPage &page) override;
  void before_update() override { stop(); }
#ifdef USE_SPEAKER
  // The part parts/sound.yaml, on a screen with a speaker: an alarm rings on it.
  void loop() override { sounds_.loop(); }
  void set_speaker(speaker::Speaker *s) { sounds_.set_speaker(s); }
  void set_sound(tessera::Sound s) { sound_ = s; }
  void set_sound_on(switch_::Switch *s) { sound_on_ = s; }
#endif

  void set_ringing(binary_sensor::BinarySensor *s) { ringing_sensor_ = s; }
  void set_next(text_sensor::TextSensor *s) { next_sensor_ = s; }
  void set_snooze(switch_::Switch *s) { snooze_switch_ = s; }
  void set_snooze_minutes(number::Number *n) { snooze_minutes_ = n; }
  void set_ring_minutes(number::Number *n) { ring_minutes_ = n; }
  void set_workday_entity(text::Text *entity) { workday_entity_ = entity; }
  void set_alarm(int index, datetime::TimeEntity *time, switch_::Switch *enabled, text::Text *days,
                 binary_sensor::BinarySensor *ringing) {
    if (index < 0 || index >= ALARMS) return;
    time_[index] = time;
    enabled_[index] = enabled;
    days_[index] = days;
    alarm_ringing_[index] = ringing;
  }
  void set_alarm_workday(int index, select::Select *workday) {
    if (index < 0 || index >= ALARMS) return;
    workday_[index] = workday;
  }
  void set_alarm_next(int index, text_sensor::TextSensor *next) {
    if (index < 0 || index >= ALARMS) return;
    alarm_next_[index] = next;
  }

  // An alarm as its entities say it is now, and a change from the glass.
  int hour(int alarm) const { return time_[alarm]->hour; }
  int minute(int alarm) const { return time_[alarm]->minute; }
  bool enabled(int alarm) const { return enabled_[alarm]->state; }
  uint8_t days(int alarm) const;
  bool has_workday() const;
  int workday_mode(int alarm) const;
  uint8_t effective_days(int alarm, uint32_t now) const;
  void set_time(int alarm, int hour, int minute);
  void set_enabled(int alarm, bool on);
  void set_days(int alarm, uint8_t days);
  void set_workday_mode(int alarm, int mode);
  void set_workday_entity_value(const char *entity);
  void update_workday_live(const char *state, uint8_t fallback_days);
  void sync_workday_now();
  bool workday_syncing() const { return workday_asked_ != 0 || workday_manual_sync_; }

  // What goes on now. ring_alarm(): the alarm that rings or is snoozed, -1 for a test.
  bool ringing() const { return ringing_; }
  bool snoozed() const { return !ringing_ && snooze_until_ != 0; }
  int ring_alarm() const { return ring_alarm_; }
  uint32_t snooze_until() const { return snooze_until_; }
  bool snooze_on() const { return snooze_switch_ != nullptr && snooze_switch_->state; }
  int snooze_minutes() const { return minutes_(snooze_minutes_, 5); }
  // When an alarm goes off next (0 when it is off or the clock is not set), and the next of all (a snooze counts).
  uint32_t next_of(int alarm, uint32_t now) const;
  uint32_t next_alarm(uint32_t now) const;
  // Compact day and time for page headers and per-alarm sensors ("Tomorrow 07:00", "Mon 07:00").
  std::string next_short(uint32_t at) const;
  // Words for the glass: an alarm's days ("Mon–Fri", "Weekend", "Once"), and when it rings ("Rings in 9 h 30 min").
  std::string days_words(uint8_t days) const;
  std::string until_words(uint32_t at, uint32_t now) const;
  // "8 h 20 min left to sleep" (brief: "8 h 20 left"), and a greeting for the time of day ("Good morning").
  std::string sleep_words(uint32_t seconds, bool brief = false) const;
  std::string greeting(uint32_t now) const;
  // A screen that shows 12 hours writes 13:00 without a 13.
  bool twelve_hours() const;

  // Stop the alarm that rings or is snoozed; snooze the one that rings; ring now (a test, a key of Home Assistant).
  void stop();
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
  bool is_workday_(uint32_t now, int offset) const;
  bool matches_day_(int alarm, uint32_t now, int offset) const;
  void sync_workday_(uint32_t now);
  void apply_workday_days_(uint32_t now);
  std::string workday_id_() const;
  int workday_selected_(int alarm) const;
  bool workday_ok_ = false;  // a workday.check_date answered: the integration exists
  tessera::BarItem bar_item_(int alarm) const;

  datetime::TimeEntity *time_[ALARMS]{};
  switch_::Switch *enabled_[ALARMS]{};
  text::Text *days_[ALARMS]{};
  select::Select *workday_[ALARMS]{};
  binary_sensor::BinarySensor *alarm_ringing_[ALARMS]{};
  text_sensor::TextSensor *alarm_next_[ALARMS]{};
  binary_sensor::BinarySensor *ringing_sensor_{};
  text_sensor::TextSensor *next_sensor_{};
  switch_::Switch *snooze_switch_{};
  number::Number *snooze_minutes_{}, *ring_minutes_{};
  text::Text *workday_entity_{};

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
  uint32_t alarm_next_told_[ALARMS]{1, 1};
  int32_t alarm_next_day_ = INT32_MIN;

  // Cached Home Assistant Workday schedule for today + 0..WORKDAY_SPAN-1 days.
  int32_t workday_base_day_ = INT32_MIN;
  uint16_t workday_mask_ = 0;
  uint16_t workday_known_ = 0;
  uint32_t workday_asked_ = 0;
  int8_t workday_asked_offset_ = -1;
  int8_t workday_sync_next_ = 0;
  uint32_t workday_asked_at_ = 0;
  uint32_t workday_synced_at_ = 0;
  uint32_t workday_retry_at_ = 0;
  bool workday_denied_ = false;
  bool workday_manual_sync_ = false;
  bool workday_probe_failed_ = false;
  int32_t workday_live_day_ = INT32_MIN;
  bool workday_live_today_ = false;
  uint8_t workday_fallback_days_ = WEEKDAYS;
#ifdef USE_SPEAKER
  tessera::Sound sound_;
  tessera::SoundPlayer sounds_;
  switch_::Switch *sound_on_{};
#endif
};

}  // namespace esphome::alarm_clock
