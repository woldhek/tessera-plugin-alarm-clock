#include "alarm_clock.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace esphome::alarm_clock {

using tessera::Font;
namespace ui = tessera::ui;

static const char *const DAY_NAMES[7] = {"mon", "tue", "wed", "thu", "fri", "sat", "sun"};
static const char *const DAY_KEYS[7] = {"day_mon", "day_tue", "day_wed", "day_thu", "day_fri", "day_sat", "day_sun"};
// Icons of Tessera's set: the alarm clock, the bell that rings, the arrows of the time, sleep for a snooze.
static constexpr uint32_t ICON_ALARM = 0xF0020, ICON_RING = 0xF009E, ICON_UP = 0xF0143, ICON_DOWN = 0xF0140,
                          ICON_SLEEP = 0xF04B2, ICON_SKIP = 0xF04AD, ICON_UNDO = 0xF17B3;
// An alarm that nobody stops is snoozed again and again for at most this long after it first went off.
static constexpr uint32_t GIVE_UP_S = 3600;

// ---- Days and moments ----

// The days in a text of Home Assistant or of the glass: "mon,wed,fri", or daily, weekdays, weekend.
static uint8_t parse_days(const std::string &text) {
  std::string s = text;
  for (char &c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  if (s.find("daily") != std::string::npos) return EVERY_DAY;
  if (s.find("weekdays") != std::string::npos) return WEEKDAYS;
  if (s.find("weekend") != std::string::npos) return WEEKEND;
  uint8_t days = 0;
  for (int i = 0; i < 7; ++i)
    if (s.find(DAY_NAMES[i]) != std::string::npos) days |= static_cast<uint8_t>(1 << i);
  return days;
}

static std::string days_text(uint8_t days) {
  std::string s;
  for (int i = 0; i < 7; ++i) {
    if (!(days & (1 << i))) continue;
    if (!s.empty()) s += ',';
    s += DAY_NAMES[i];
  }
  return s;
}

// Monday 0 to Sunday 6, from the screen's 1 Sunday to 7 Saturday.
static int day_index(const tessera::LocalTime &t) { return (t.weekday + 5) % 7; }

// The moment of `hour`:`minute` on the screen's own clock, `days` after today. A day with a change of summer time is
// an hour longer or shorter: the second look puts the moment right.
static uint32_t moment(uint32_t now, int days, int hour, int minute) {
  const tessera::LocalTime t = tessera::local_time(now);
  int64_t at = static_cast<int64_t>(now) - (t.hour * 3600 + t.minute * 60 + t.second) + static_cast<int64_t>(days) * 86400 +
               hour * 3600 + minute * 60;
  const tessera::LocalTime c = tessera::local_time(static_cast<uint32_t>(at));
  int off = (hour * 60 + minute) - (c.hour * 60 + c.minute);
  if (off > 720) off -= 1440;
  if (off < -720) off += 1440;
  return static_cast<uint32_t>(at + off * 60);
}

// A moment as Home Assistant reads a timestamp: "2026-11-16T06:00:00+00:00" (Howard Hinnant's civil_from_days).
static std::string iso_utc(uint32_t epoch) {
  const long z = static_cast<long>(epoch / 86400) + 719468;
  const long era = z / 146097;
  const unsigned doe = static_cast<unsigned>(z - era * 146097);
  const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  const unsigned mp = (5 * doy + 2) / 153;
  const unsigned d = doy - (153 * mp + 2) / 5 + 1;
  const unsigned m = mp < 10 ? mp + 3 : mp - 9;
  const long y = static_cast<long>(yoe) + era * 400 + (m <= 2 ? 1 : 0);
  const unsigned s = epoch % 86400;
  char text[32];
  snprintf(text, sizeof text, "%04ld-%02u-%02uT%02u:%02u:%02u+00:00", y, m, d, s / 3600, s / 60 % 60, s % 60);
  return text;
}

// The other way: seconds since 1970 of "2026-11-16T06:00:00+00:00" (any offset, or Z; Howard Hinnant's
// days_from_civil). 0 for anything else.
static uint32_t parse_iso(const char *t) {
  int y, mo, d, h, mi, se;
  if (t == nullptr || sscanf(t, "%4d-%2d-%2dT%2d:%2d:%2d", &y, &mo, &d, &h, &mi, &se) != 6) return 0;
  const char *zone = t + 19;
  while (*zone == '.' || std::isdigit(static_cast<unsigned char>(*zone))) ++zone;
  int offset = 0;
  if (*zone == '+' || *zone == '-') {
    int oh = 0, om = 0;
    if (sscanf(zone + 1, "%2d:%2d", &oh, &om) < 1) return 0;
    offset = (oh * 60 + om) * 60 * (*zone == '-' ? -1 : 1);
  }
  y -= mo <= 2;
  const long era = (y >= 0 ? y : y - 399) / 400;
  const unsigned yoe = static_cast<unsigned>(y - era * 400);
  const unsigned doy = (153 * (mo + (mo > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  const long days = era * 146097 + static_cast<long>(doe) - 719468;
  const long long at = static_cast<long long>(days) * 86400 + h * 3600 + mi * 60 + se - offset;
  return at > 0 ? static_cast<uint32_t>(at) : 0;
}

// ---- Drawing helpers ----
// The look: the night in the purple of Tessera's mark, the morning in its amber. Text stays ink: amber is a fill and an
// icon only, since it is too light to read on a light card. Words on amber are SCRIM, dark in both looks.

static constexpr uint32_t ICON_MOON = 0xF0594, ICON_SUN = 0xF0599;
static constexpr uint32_t TWELVE_HOURS = 12 * 3600, LAST_HOUR = 3600;

// A place a finger can tap, in the pixels of its card.
struct Box {
  int x = 0, y = 0, w = 0, h = 0;
  bool has(const tessera::Point &p) const { return p.x >= x && p.x < x + w && p.y >= y && p.y < y + h; }
};

static lv_obj_t *placed(lv_obj_t *obj, int x, int y, int w, int h) {
  lv_obj_set_pos(obj, x, y);
  lv_obj_set_size(obj, w, h);
  return obj;
}

static void hide(lv_obj_t *obj, bool hidden) {
  if (hidden) lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_remove_flag(obj, LV_OBJ_FLAG_HIDDEN);
}

// A disc of `size` with its middle at cx, cy.
static lv_obj_t *disc(lv_obj_t *parent, theme::Role fill, int cx, int cy, int size) {
  lv_obj_t *d = placed(ui::block(parent, fill), cx - size / 2, cy - size / 2, size, size);
  lv_obj_set_style_radius(d, LV_RADIUS_CIRCLE, 0);
  return d;
}

// Its size as set, not as laid out: right after the card opens LVGL has not laid it out yet and says 0.
static void move_disc(lv_obj_t *d, int cx, int cy) {
  const int w = lv_obj_get_style_width(d, LV_PART_MAIN), h = lv_obj_get_style_height(d, LV_PART_MAIN);
  lv_obj_set_pos(d, cx - w / 2, cy - h / 2);
}

// A label whose line is centred in a box of `w` by `h` at x, y.
static lv_obj_t *centred(lv_obj_t *parent, Font font, theme::Role role, int x, int y, int w, int h) {
  lv_obj_t *l = ui::label(parent, font, role);
  lv_obj_set_pos(l, x, y + (h - ui::line_height(font)) / 2);
  lv_obj_set_width(l, w);
  lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
  return l;
}

// The largest of `fonts` whose line is at most `height` and in which `text` is at most `width`; the last when none is.
static Font fitting(const std::string &text, int width, int height, std::initializer_list<Font> fonts) {
  Font face = Font::BODY;
  for (Font f : fonts) {
    face = f;
    if (ui::line_height(f) <= height && ui::text_width(text, f) <= width) break;
  }
  return face;
}

// A point on a circle round cx, cy: `degrees` clockwise from the top.
static void on_circle(int cx, int cy, int radius, float degrees, int &x, int &y) {
  const float a = degrees * 3.14159265f / 180.0f;
  x = cx + static_cast<int>(lroundf(radius * sinf(a)));
  y = cy - static_cast<int>(lroundf(radius * cosf(a)));
}

// A ring: a faint whole circle in the night's purple and a stretch of it drawn full (from `from` to `to` degrees,
// clockwise from the top), with optional dots for the hours round it.
struct Ring {
  lv_obj_t *arc{};
  int cx = 0, cy = 0, size = 0, width = 0;
  void make(lv_obj_t *parent, int at_cx, int at_cy, int diameter, int thickness, int hour_dots) {
    cx = at_cx;
    cy = at_cy;
    size = diameter;
    width = thickness;
    // The hour dots first, so the ring lies over them.
    if (hour_dots > 0) {
      const int dot = std::max(2, width / 3), radius = size / 2 + width;
      for (int i = 0; i < hour_dots; ++i) {
        int x, y;
        on_circle(cx, cy, radius, 360.0f * i / hour_dots, x, y);
        lv_obj_t *d = disc(parent, theme::MARK_PURPLE, x, y, dot);
        lv_obj_set_style_bg_opa(d, LV_OPA_50, 0);
      }
    }
    arc = lv_arc_create(parent);
    lv_obj_remove_style_all(arc);
    placed(arc, cx - size / 2, cy - size / 2, size, size);
    lv_obj_remove_flag(arc, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_arc_width(arc, width, LV_PART_MAIN);
    lv_obj_set_style_arc_width(arc, width, LV_PART_INDICATOR);
    lv_obj_set_style_arc_rounded(arc, true, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(arc, ui::color(theme::MARK_PURPLE), LV_PART_MAIN);
    lv_obj_set_style_arc_opa(arc, LV_OPA_20, LV_PART_MAIN);
    lv_obj_set_style_arc_opa(arc, LV_OPA_COVER, LV_PART_INDICATOR);
    lv_arc_set_rotation(arc, 270);
    lv_arc_set_bg_angles(arc, 0, 360);
    span(0, 0, theme::MARK_PURPLE);
  }
  // The middle of the ring's band at `degrees`.
  void point(float degrees, int &x, int &y) const { on_circle(cx, cy, (size - width) / 2, degrees, x, y); }
  void span(int from, int to, theme::Role colour) {
    lv_obj_set_style_arc_color(arc, ui::color(colour), LV_PART_INDICATOR);
    // LVGL draws nothing for a stretch of no length; a whole turn needs 0 to 360.
    if (to <= from) lv_obj_set_style_arc_opa(arc, LV_OPA_TRANSP, LV_PART_INDICATOR);
    else lv_obj_set_style_arc_opa(arc, LV_OPA_COVER, LV_PART_INDICATOR);
    lv_arc_set_angles(arc, ((from % 360) + 360) % 360, to - from >= 360 ? (from % 360 + 360) % 360 + 360 : ((to % 360) + 360) % 360);
  }
};

// A key: a pill or a disc with its words, or an icon and words side by side, in the middle.
struct Key {
  lv_obj_t *block{}, *icon{}, *label{};
  Box box;
  int label_x = 0, label_y = 0;
  void make(lv_obj_t *parent, const Box &at, Font font, uint32_t icon_code = 0) {
    box = at;
    block = placed(ui::block(parent, theme::BUTTON), at.x, at.y, at.w, at.h);
    lv_obj_set_style_radius(block, LV_RADIUS_CIRCLE, 0);
    label = centred(block, font, theme::INK, 0, 0, at.w, at.h);
    label_y = (at.h - ui::line_height(font)) / 2;
    if (icon_code) {
      icon = ui::label(block, Font::ICON_SMALL, theme::INK);
      ui::set_text(icon, ui::icon(icon_code));
    }
  }
  // An icon beside the words: the two together in the middle of the key.
  void set(const std::string &words) {
    ui::set_text(label, words);
    if (!icon) return;
    const int iw = ui::line_height(Font::ICON_SMALL), gap = words.empty() ? 0 : ui::px(6);
    const int ww = ui::text_width(words, Font::BODY_LARGE);
    const int x = (box.w - iw - gap - ww) / 2;
    lv_obj_set_pos(icon, x, (box.h - iw) / 2);
    lv_obj_set_width(icon, iw);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_LEFT, 0);
    label_x = x + iw + gap;
    lv_obj_set_x(label, label_x);
    lv_obj_set_width(label, ww + 2);
  }
  // A filled key (`fill`, its words in `ink`), or a quiet one: no fill, a hairline round it.
  void paint(theme::Role fill, theme::Role ink, bool filled = true) {
    ui::set_fill(block, tessera::Tone::NORMAL, fill);
    lv_obj_set_style_bg_opa(block, filled ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
    // A hairline moves the block's children in by its width: the words stay where they were laid out.
    const int line = filled ? 0 : 1;
    lv_obj_set_style_border_width(block, line, 0);
    lv_obj_set_style_border_color(block, ui::color(theme::LINE), 0);
    lv_obj_set_pos(label, label_x - line, label_y - line);
    ui::set_color(label, ink);
    if (icon) ui::set_color(icon, ink);
  }
};

// A colon as two dots, so it stands in any font: the digits fonts of the screen have no colon (DIGITS) or only some
// (DIGITS_LARGE, DIGITS_PAGE). `digit_h` is the line of the digits beside it.
struct Colon {
  lv_obj_t *dots[2]{};
  int width = 0;
  void make(lv_obj_t *parent) {
    for (lv_obj_t *&d : dots) {
      d = ui::block(parent, theme::MUTED);
      lv_obj_set_style_radius(d, LV_RADIUS_CIRCLE, 0);
    }
  }
  static int width_for(int digit_h) { return std::max(4, digit_h / 9) + std::max(4, digit_h / 7); }
  // In a box at x, y, `digit_h` high: the dots at a third and two thirds of the digits' height.
  void place(int x, int y, int digit_h) {
    const int dot = std::max(4, digit_h / 9);
    width = width_for(digit_h);
    const int cx = x + width / 2;
    const int top = y + digit_h * 32 / 100, bottom = y + digit_h * 78 / 100;
    placed(dots[0], cx - dot / 2, top - dot / 2, dot, dot);
    placed(dots[1], cx - dot / 2, bottom - dot / 2, dot, dot);
  }
  void show(bool on) {
    for (lv_obj_t *d : dots) hide(d, !on);
  }
  void paint(theme::Role role) {
    for (lv_obj_t *d : dots) ui::set_fill(d, tessera::Tone::NORMAL, role);
  }
};

// Where in a line of Roboto the digits stand: they are 0.731 of the font's size tall, their tops 0.197 of it under the
// line's top, and a line is 1.172 of the size (the screen's fonts keep the face's own ascent and descent).
static int digits_top(Font face) { return ui::line_height(face) * 17 / 100; }
static int digits_height(Font face) { return ui::line_height(face) * 62 / 100; }

// The time as a large hh:mm with a soft colon of two dots (a 12-hour clock as one label: 7:00 AM).
struct BigTime {
  lv_obj_t *hours{}, *minutes{};
  Colon colon;
  int cx = 0, y = 0, left = -1;   // left >= 0: the time starts there instead of standing round cx
  Font font = Font::VALUE;
  void make(lv_obj_t *parent, Font face, int at_cx, int at_y) {
    font = face;
    cx = at_cx;
    y = at_y;
    hours = ui::label(parent, font, theme::INK);
    colon.make(parent);
    minutes = ui::label(parent, font, theme::INK);
  }
  int height() const { return ui::line_height(font); }
  void show(const std::string &text, theme::Role ink) {
    const size_t at = text.find(':');
    const std::string h = at == std::string::npos ? text : text.substr(0, at), m = at == std::string::npos ? "" : text.substr(at + 1);
    // The digits font has digits and a few signs only: a 12-hour clock's AM steps down to VALUE.
    const bool split = at != std::string::npos && !h.empty() && ui::covers(h + m, font);
    const Font face = split || ui::covers(text, font) ? font : Font::VALUE;
    ui::set_font(hours, face);
    ui::set_font(minutes, face);
    const std::string left_part = split ? h : text, right_part = split ? m : "";
    const int dh = digits_height(face);
    const int hw = ui::text_width(left_part, face), cw = split ? Colon::width_for(dh) + ui::px(6) : 0,
              mw = split ? ui::text_width(right_part, face) : 0;
    const int x = left >= 0 ? left : cx - (hw + cw + mw) / 2, top = y + (height() - ui::line_height(face)) / 2;
    placed(hours, x, top, hw + 2, ui::line_height(face));
    placed(minutes, x + hw + cw, top, mw + 2, ui::line_height(face));
    const int digits_y = top + digits_top(face);
    colon.place(x + hw + ui::px(3), digits_y, dh);
    colon.show(split);
    ui::set_text(hours, left_part);
    ui::set_text(minutes, right_part);
    ui::set_color(hours, ink);
    ui::set_color(minutes, ink);
    colon.paint(theme::MUTED);
  }
};

// The largest digits font whose 88:88 fits `width` and whose line fits `height`.
static Font digits_for(int width, int height) {
  for (Font f : {Font::DIGITS_PAGE, Font::DIGITS_LARGE, Font::DIGITS, Font::VALUE, Font::HEADLINE, Font::TITLE}) {
    const int w = ui::text_width("8888", f) + Colon::width_for(digits_height(f)) + ui::px(6);
    if (ui::line_height(f) <= height && w <= width) return f;
  }
  return Font::BODY;
}

// ---- Another screen's alarms ----
// The tile "Alarm of another screen" reads the alarm entities of another screen with this plugin, chosen in its settings
// (Fill from a device), and sets them through Home Assistant's actions. Nothing rings here: that screen rings.
// The entity options of that tile, in the order of the ids the plugin keeps for its card.
static const char *const REMOTE_OPTIONS[AlarmClock::REMOTE_IDS] = {"time_1", "time_2", "on_1",  "on_2",   "days_1", "days_2",
                                                                   "ringing", "next",  "stop", "skip_1", "skip_2"};
enum Remote : uint8_t { R_TIME = 0, R_ON = 2, R_DAYS = 4, R_RINGING = 6, R_NEXT = 7, R_STOP = 8, R_SKIP = 9 };

class RemoteAlarms : public Alarms {
 public:
  void set_ids(const tessera::Text *ids) {
    for (int i = 0; i < AlarmClock::REMOTE_IDS; ++i) ids_[i] = roomy::plain(ids[i]);
  }
  void set_ids(const std::string *ids) {
    for (int i = 0; i < AlarmClock::REMOTE_IDS; ++i) ids_[i] = ids[i];
  }
  bool chosen() const { return !ids_[R_TIME].empty(); }
  bool known() const override { return seen_; }
  bool can_stop() const { return !ids_[R_STOP].empty(); }

  // A tile's data, or its card's: {"entities": {"time_1": {"state": "07:00:00"}, "on_1": {"state": "on"}, ...}}.
  void take(JsonObjectConst data) {
    JsonObjectConst entities = data["entities"];
    if (entities.isNull()) return;
    for (int a = 0; a < ALARMS; ++a) {
      const char *time = entities[REMOTE_OPTIONS[R_TIME + a]]["state"] | "";
      int h, m;
      if (sscanf(time, "%d:%d", &h, &m) == 2 && h >= 0 && h < 24 && m >= 0 && m < 60) {
        hour_[a] = h;
        minute_[a] = m;
        if (a == 0) seen_ = true;
      }
      const char *on = entities[REMOTE_OPTIONS[R_ON + a]]["state"] | "";
      if (!strcmp(on, "on") || !strcmp(on, "off")) on_[a] = !strcmp(on, "on");
      const char *skip = entities[REMOTE_OPTIONS[R_SKIP + a]]["state"] | "";
      if (!strcmp(skip, "on") || !strcmp(skip, "off")) skip_[a] = !strcmp(skip, "on");
      JsonVariantConst days = entities[REMOTE_OPTIONS[R_DAYS + a]]["state"];
      if (days.is<const char *>() && strcmp(days.as<const char *>(), "unavailable") && strcmp(days.as<const char *>(), "unknown"))
        days_[a] = parse_days(days.as<const char *>());
    }
    ringing_ = !strcmp(entities[REMOTE_OPTIONS[R_RINGING]]["state"] | "", "on");
    next_ = parse_iso(entities[REMOTE_OPTIONS[R_NEXT]]["state"] | "");
    has_next_ = !entities[REMOTE_OPTIONS[R_NEXT]].isNull();
  }

  int hour(int a) const override { return hour_[a]; }
  int minute(int a) const override { return minute_[a]; }
  bool enabled(int a) const override { return on_[a]; }
  uint8_t days(int a) const override { return days_[a]; }
  bool ringing() const override { return ringing_; }
  bool can_skip() const override { return !ids_[R_SKIP].empty() && !ids_[R_SKIP + 1].empty(); }
  bool skipped(int a) const override { return skip_[a] && on_[a]; }
  void set_skipped(int a, bool on) override {
    skip_[a] = on;
    send_(on ? "switch.turn_on" : "switch.turn_off", ids_[R_SKIP + a], JsonDocument());
    has_next_ = false;
  }
  // That screen says when it rings next (a snooze counts); without its sensor, worked out from the alarms.
  uint32_t next_alarm(uint32_t now) const override {
    if (!has_next_) return Alarms::next_alarm(now);
    return next_ > now ? next_ : 0;
  }

  // A change shows at once; Home Assistant's report puts it right a moment later.
  void set_time(int a, int h, int m) override {
    hour_[a] = h;
    minute_[a] = m;
    char text[12];
    snprintf(text, sizeof text, "%02d:%02d:00", h, m);
    JsonDocument fields;
    fields["time"] = text;
    send_("time.set_value", ids_[R_TIME + a], fields);
    next_ = 0;
    has_next_ = false;
  }
  void set_enabled(int a, bool on) override {
    on_[a] = on;
    send_(on ? "switch.turn_on" : "switch.turn_off", ids_[R_ON + a], JsonDocument());
    has_next_ = false;
  }
  void set_days(int a, uint8_t d) override {
    days_[a] = d & EVERY_DAY;
    JsonDocument fields;
    fields["value"] = days_text(days_[a]);
    send_("text.set_value", ids_[R_DAYS + a], fields);
    has_next_ = false;
  }
  void stop() override {
    ringing_ = false;
    send_("button.press", ids_[R_STOP], JsonDocument());
  }

 private:
  static void send_(const char *service, const std::string &entity, const JsonDocument &fields) {
    if (entity.empty()) return;
    tessera::action(service, entity, fields.isNull() ? JsonVariantConst() : fields.as<JsonVariantConst>());
  }
  std::string ids_[AlarmClock::REMOTE_IDS];
  int hour_[ALARMS] = {7, 8}, minute_[ALARMS] = {0, 0};
  bool on_[ALARMS] = {false, false}, skip_[ALARMS] = {false, false};
  uint8_t days_[ALARMS] = {WEEKDAYS, WEEKEND};
  bool ringing_ = false, seen_ = false, has_next_ = false;
  uint32_t next_ = 0;
};

// ---- The tile: a night clock ----
// The time now, in a ring that fills in the twelve hours before the next alarm, towards the sun at its top. The ring
// and the icon turn from the night's purple to the morning's amber in the last hour. Under the time: how long there is
// left to sleep, and the alarm's time. On a small tile the ring stands beside the words; on a large one, and over a
// whole page, the words stand inside it. The same tile shows another screen's alarms (`remote`).
class NightTile : public tessera::Tile {
 public:
  NightTile(AlarmClock *plugin, bool remote) : plugin_(plugin), remote_(remote) {}

  void create(const tessera::TileContext &c) override {
    tile_ = c.tile;
    if (remote_) {
      std::string ids[AlarmClock::REMOTE_IDS];
      for (int i = 0; i < AlarmClock::REMOTE_IDS; ++i) ids[i] = c.options[REMOTE_OPTIONS[i]] | "";
      other_.set_ids(ids);
      plugin_->keep_remote(c.tile, ids);
    }
    const int w = c.width, h = c.height;
    inside_ = c.full || std::min(w, h) >= ui::px(170);
    if (inside_) {
      // The ring as large as the tile, with room for its hour dots round it.
      const int thick = std::max(ui::px(6), std::min(w, h) / 34);
      const int size = std::min(w, h) - 4 * thick;
      ring_.make(c.parent, w / 2, h / 2, size, thick, 12);
      const int inner = size - 2 * thick;
      // A ring as large as a page is read from across the room: its words larger too.
      words_ = inner >= ui::px(400) ? Font::BODY_LARGE : Font::BODY;
      const int line = ui::line_height(words_), icon_h = ui::line_height(Font::ICON_SMALL);
      const Font face = digits_for(inner * 7 / 10, inner - 2 * (icon_h + 2 * line));
      const int stack = icon_h + ui::line_height(face) + 2 * line + ui::px(6);
      int y = h / 2 - stack / 2;
      icon_ = centred(c.parent, Font::ICON_SMALL, theme::MARK_PURPLE, 0, y, w, icon_h);
      y += icon_h;
      time_.make(c.parent, face, w / 2, y);
      y += time_.height() + ui::px(6);
      first_ = centred(c.parent, words_, theme::MARK_PURPLE, (w - inner) / 2, y, inner, line);
      room_ = inner * 9 / 10;
      second_ = centred(c.parent, words_, theme::MUTED, (w - inner) / 2, y + line, inner, line);
    } else {
      // A small ring at the left with the icon in it, the words beside: as tall as the tile, but never more than two
      // fifths of its width (a tall tile of one column).
      words_ = Font::BODY;
      const int across = std::min(h, w * 2 / 5);
      const int thick = std::max(ui::px(5), across / 18);
      const int size = across - 2 * thick;
      ring_.make(c.parent, size / 2 + thick, h / 2, size, thick, 0);
      // The icon inside the ring: the large one only where it has room in it.
      const Font glyph = ui::line_height(Font::ICON) * 10 <= (size - 2 * thick) * 8 ? Font::ICON : Font::ICON_SMALL;
      icon_ = centred(c.parent, glyph, theme::MARK_PURPLE, ring_.cx - size / 2, h / 2 - ui::line_height(glyph) / 2,
                      size, ui::line_height(glyph));
      const int x = size + 2 * thick + ui::px(10), room = std::max(1, w - x);
      const int line = ui::line_height(Font::BODY);
      // Two lines of words under the time; on a tile too low for them (a cell of the CYD) one, so the time stays large.
      Font face = digits_for(room, h - 2 * line);
      one_line_ = face == Font::BODY;
      if (one_line_) face = digits_for(room, h - line);
      const int stack = ui::line_height(face) + (one_line_ ? 1 : 2) * line;
      int y = (h - stack) / 2;
      time_.make(c.parent, face, x + room / 2, y);
      time_.left = x;
      first_ = centred(c.parent, Font::BODY, theme::MARK_PURPLE, x, y + ui::line_height(face), room, line);
      second_ = centred(c.parent, Font::BODY, theme::MUTED, x, y + ui::line_height(face) + line, room, line);
      room_ = room;
      lv_obj_set_style_text_align(first_, LV_TEXT_ALIGN_LEFT, 0);
      lv_obj_set_style_text_align(second_, LV_TEXT_ALIGN_LEFT, 0);
    }
    const int sun = ring_.width * 5 / 2;
    int sx, sy;
    ring_.point(0, sx, sy);
    sun_ = disc(c.parent, theme::MARK_AMBER, sx, sy, sun);
    now_ = disc(c.parent, theme::ON_ACCENT, sx, sy, std::max(4, ring_.width));
  }

  void on_state(JsonObjectConst data) override {
    if (!remote_) return;
    other_.take(data);
    on_tick(tessera::epoch());
  }

  void on_tick(uint32_t epoch) override {
    const Alarms &alarms = source();
    const std::string now_text = epoch ? tessera::clock_text(epoch) : "";
    // The time: in the ring's middle, or at the left of the words beside a small ring.
    time_.show(now_text, theme::INK);
    std::string first, second;
    theme::Role tint = theme::MARK_PURPLE;
    uint32_t icon = ICON_MOON;
    int filled = 0;
    bool sun = false, dot = false, hollow = false;
    if (remote_ && !other_.known()) {
      // Nothing chosen yet, or that screen has not been heard from.
      first = plugin_->text(other_.chosen() ? "remote_wait" : "remote_choose");
      if (ui::text_width(first, words_) > room_) first = plugin_->text(other_.chosen() ? "remote_wait_short" : "remote_choose_short");
      tint = theme::MUTED;
    } else if (alarms.ringing()) {
      icon = ICON_RING;
      tint = theme::MARK_AMBER;
      first = plugin_->text("ring_now");
      filled = 360;
      sun = true;
    } else if (alarms.snoozed()) {
      icon = ICON_SLEEP;
      tint = theme::MARK_AMBER;
      first = tessera::fill(plugin_->text("snoozed_until"), "time", tessera::clock_text(alarms.snooze_until()));
      filled = 360;
      sun = true;
    } else if (const uint32_t skip = skipped_first(alarms, epoch)) {
      // The next time is one that is skipped: a lie-in. An empty ring, the sun hollow, and when it rings after.
      icon = ICON_SKIP;
      hollow = sun = true;
      const int32_t days = tessera::days_from_today(skip);
      first = days == 0   ? std::string(plugin_->text("sleep_in_today"))
              : days == 1 ? std::string(plugin_->text("sleep_in_tomorrow"))
                          : tessera::fill(plugin_->text("sleep_in_day"), "day", plugin_->day_name(skip));
      if (ui::text_width(first, words_) > room_) first = plugin_->text("sleep_in");
      if (const uint32_t then = alarms.next_alarm(epoch)) {
        second = tessera::fill(plugin_->text("then_at"), "when", plugin_->next_short(then));
        if (ui::text_width(second, words_) > room_)
          second = tessera::fill(plugin_->text("until_time"), "time", tessera::clock_text(then));
      }
    } else if (const uint32_t at = epoch ? alarms.next_alarm(epoch) : 0) {
      const uint32_t left = at - epoch;
      sun = true;
      if (left <= LAST_HOUR) {
        tint = theme::MARK_AMBER;
        icon = ICON_SUN;
      }
      if (left < TWELVE_HOURS) {
        filled = static_cast<int>(360 - left * 360 / TWELVE_HOURS);
        dot = filled > 0 && filled < 360;
        first = plugin_->sleep_words(left);
        second = tessera::fill(plugin_->text("alarm_at"), "time", tessera::clock_text(at));
        // Beside a small ring: the short words when the long ones do not fit.
        if (ui::text_width(first, words_) > room_) first = plugin_->sleep_words(left, true);
        if (ui::text_width(second, words_) > room_)
          second = tessera::fill(plugin_->text("until_time"), "time", tessera::clock_text(at));
        // One line: the time it rings, since the ring already shows how long is left.
        if (one_line_) first = second;
      } else {
        const int32_t days = tessera::days_from_today(at);
        const std::string day = days == 0 ? std::string(plugin_->text("today")) : days == 1 ? tessera::days_text(1) : tessera::date_text(at);
        first = tessera::fill(tessera::fill(plugin_->text("next_on"), "day", day).c_str(), "time", tessera::clock_text(at));
        // A small tile: the day and the time alone ("Mon 07:00"), else the time.
        if (ui::text_width(first, words_) > room_) first = plugin_->next_short(at);
        // Then the day's short name and the time ("Su 08:30"), then the time alone.
        if (ui::text_width(first, words_) > room_) first = plugin_->day_name(at) + " " + tessera::clock_text(at);
        if (ui::text_width(first, words_) > room_) first = tessera::clock_text(at);
      }
    } else if (epoch) {
      first = plugin_->text("no_alarm");
      if (ui::text_width(first, words_) > room_) first = plugin_->text("off");
      tint = theme::MUTED;
    }
    if (one_line_) second.clear();
    ring_.span(0, filled, tint);
    hide(sun_, !sun);
    lv_obj_set_style_bg_opa(sun_, hollow ? LV_OPA_TRANSP : LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(sun_, hollow ? std::max<int32_t>(2, lv_obj_get_style_width(sun_, LV_PART_MAIN) / 6) : 0, 0);
    lv_obj_set_style_border_color(sun_, ui::color(theme::MARK_AMBER), 0);
    hide(now_, !dot);
    if (dot) {
      int x, y;
      ring_.point(filled, x, y);
      move_disc(now_, x, y);
    }
    ui::set_text(icon_, ui::icon(icon));
    ui::set_color(icon_, tint);
    ui::set_text(first_, first);
    // Words stay readable: purple at night, ink in the morning (amber is too light for words on a light card).
    ui::set_color(first_, tint == theme::MARK_PURPLE ? theme::MARK_PURPLE : tint == theme::MUTED ? theme::MUTED : theme::INK);
    ui::set_text(second_, second);
  }

  void on_theme() override { on_tick(tessera::epoch()); }
  // A tap opens the card that sets the alarms; on another screen's alarm that rings, it stops it there.
  void on_tap() override {
    if (remote_ && other_.ringing() && other_.can_stop()) {
      other_.stop();
      on_tick(tessera::epoch());
      return;
    }
    tessera::open_card(plugin_->plugin_id(), "alarm", "", tile_);
  }

 private:
  const Alarms &source() const { return remote_ ? static_cast<const Alarms &>(other_) : *plugin_; }

  // The earliest time an alarm skips, when that comes before every alarm that rings; else 0.
  static uint32_t skipped_first(const Alarms &alarms, uint32_t now) {
    if (!now) return 0;
    uint32_t first = 0;
    for (int a = 0; a < ALARMS; ++a) {
      const uint32_t at = alarms.skips_at(a, now);
      if (at && (!first || at < first)) first = at;
    }
    const uint32_t rings = alarms.next_alarm(now);
    return first && (!rings || first < rings) ? first : 0;
  }

  AlarmClock *plugin_;
  bool remote_;
  RemoteAlarms other_;
  int tile_ = -1, room_ = 0;
  bool inside_ = false, one_line_ = false;
  Font words_ = Font::BODY;
  Ring ring_;
  BigTime time_;
  lv_obj_t *icon_{}, *first_{}, *second_{}, *sun_{}, *now_{};
};

// ---- The card: set the alarms ----
// From the top: the two alarms as pills (a tap on the chosen one turns it on or off); the chosen one's time inside a
// ring of the day, its sun on the alarm's time and the night from now until then in purple. Drag the sun round the ring
// for the time in steps of five minutes, or tap the arrows above and below the hours and the minutes. Then its days as
// round keys, and a switch that says when it rings. Every change writes the alarm's entity at once: there is nothing to
// save. Opened from a tile of another screen's alarms, the card sets that screen's entities through Home Assistant.
class AlarmCard : public tessera::Card {
 public:
  explicit AlarmCard(AlarmClock *plugin) : plugin_(plugin) {}

  void open(const tessera::CardContext &c) override {
    if (const tessera::Text *ids = plugin_->remote_ids(c.tile)) {
      remote_ = true;
      other_.set_ids(ids);
    }
    const int gap = ui::px(12), small = ui::px(6);
    twelve_ = plugin_->twelve_hours();
    // Standing, or wherever it fits: the pills, the ring under them, the days in a row, the switch. On a lying card too
    // low for a ring of 4 cm between them: the ring at the left as tall as the card, and beside it the pills, the days
    // in two rows (Monday to Thursday, Friday to Sunday) and the switch, so nothing has to give way at the bottom.
    {
      const int w0 = std::min(c.width, ui::px(560));
      const int row0 = std::max(1, std::min(ui::mm(11), c.height / 8));
      const int day0 = std::max(1, std::min(ui::mm(10), (w0 - 6 * small) / 7));
      const int stacked = c.height - (row0 + gap) - (gap + day0 + gap + row0);
      // Also on a large lying card (a 7- or 10-inch screen), where a ring as tall as the card is larger than one between
      // the rows, with room beside it: at least 1.4 times as wide as the standing column.
      wide_ = c.width * 10 >= c.height * 13 && (stacked < ui::mm(40) || c.width * 10 >= w0 * 14);
    }
    int side_x, side_w, row, day, size, thick, ring_cx, ring_cy, pills_y, days_y, power_y;
    if (!wide_) {
      side_w = std::min(c.width, ui::px(560));
      side_x = (c.width - side_w) / 2;
      row = std::max(1, std::min(ui::mm(11), c.height / 8));
      day = std::max(1, std::min(ui::mm(10), (side_w - 6 * small) / 7));
      pills_y = 0;
      const int room = std::max(1, c.height - (row + gap) - (gap + day + gap + row));
      thick = std::max(ui::px(6), std::min(side_w, room) / 30);
      // The sun stands out over the ring's band by one and a quarter of its width: room for that at either side.
      size = std::max(1, std::min(side_w - 3 * thick, room));
      ring_cx = side_x + side_w / 2;
      ring_cy = row + gap + size / 2;
      days_y = row + gap + size + gap;
      power_y = days_y + day + gap;
    } else {
      const int column = std::min(c.height, c.width * 45 / 100);
      thick = std::max(ui::px(6), column / 30);
      size = std::max(1, column - 3 * thick);
      side_w = std::min(c.width - column - 2 * gap, ui::px(520));
      const int x0 = (c.width - column - 2 * gap - side_w) / 2;
      ring_cx = x0 + column / 2;
      ring_cy = c.height / 2;
      side_x = x0 + column + 2 * gap;
      row = std::max(1, std::min(ui::mm(11), c.height / 6));
      day = std::max(1, std::min({ui::mm(10), (side_w - 3 * small) / 4, (c.height - 2 * row - 2 * gap - small) / 2}));
      const int block = row + gap + 2 * day + small + gap + row;
      pills_y = std::max(0, (c.height - block) / 2);
      days_y = pills_y + row + gap;
      power_y = days_y + 2 * day + small + gap;
    }

    // The two alarms: a pill each, a sun and its name on the left, its time on the right.
    const int pill = (side_w - small) / ALARMS;
    pad_ = row / 2;
    icon_w_ = ui::line_height(Font::ICON_SMALL);
    for (int i = 0; i < ALARMS; ++i) {
      Pill &p = pills_[i];
      p.box = {side_x + i * (pill + small), pills_y, pill, row};
      p.block = placed(ui::block(c.parent, theme::BUTTON), p.box.x, p.box.y, p.box.w, p.box.h);
      lv_obj_set_style_radius(p.block, LV_RADIUS_CIRCLE, 0);
      p.icon = ui::label(p.block, Font::ICON_SMALL, theme::MARK_AMBER);
      lv_obj_set_pos(p.icon, pad_ - ui::px(4), (row - icon_w_) / 2);
      lv_obj_set_width(p.icon, icon_w_);
      ui::set_text(p.icon, ui::icon(ICON_SUN));
      p.name = ui::label(p.block, Font::BODY, theme::INK);
      lv_obj_set_pos(p.name, pad_ + icon_w_, (row - ui::line_height(Font::BODY)) / 2);
      p.time = ui::label(p.block, Font::TITLE, theme::INK);
      lv_obj_set_style_text_align(p.time, LV_TEXT_ALIGN_RIGHT, 0);
    }

    // The ring of the day.
    ring_.make(c.parent, ring_cx, ring_cy, size, thick, 0);
    const int inner = size - 2 * thick;
    now_ = disc(c.parent, theme::INK, ring_.cx, ring_cy - size / 2, std::max(4, thick * 2 / 3));
    sun_ = disc(c.parent, theme::MARK_AMBER, ring_.cx, ring_cy - size / 2, thick * 5 / 2);
    // Inside it: arrows, the time, arrows, the largest that fits. Their corners stay inside the circle the dial leaves to
    // taps (3 ring widths in from the edge, below), so the digits and the arrows never touch or cross the ring.
    const int reach = std::max(1, size / 2 - 3 * thick - ui::px(2));
    Font face = Font::BODY;
    int arrow = 1, digit_w = 1, colon_w = 1;
    bool fits = false;
    for (Font f : {Font::DIGITS_PAGE, Font::DIGITS_LARGE, Font::DIGITS, Font::VALUE, Font::HEADLINE, Font::TITLE, Font::BODY}) {
      const int a0 = std::min(ui::mm(10), std::max(ui::px(22), inner / 5));
      for (int a : {a0, std::max(ui::px(22), a0 * 3 / 4), ui::px(22)}) {
        const int dw = ui::text_width("88", f) + ui::px(8), cw = Colon::width_for(digits_height(f)) + 2 * small;
        const int half_w = (2 * dw + cw) / 2, half_h = (2 * a + ui::line_height(f) + 2 * small) / 2;
        face = f, arrow = a, digit_w = dw, colon_w = cw;
        if (half_w * half_w + half_h * half_h <= reach * reach) {
          fits = true;
          break;
        }
      }
      if (fits) break;
    }
    const int digit_h = ui::line_height(face);
    const int stack = 2 * arrow + digit_h + 2 * small;
    const int top = ring_.cy - stack / 2, middle = top + arrow + small;
    const int x0 = ring_.cx - (2 * digit_w + colon_w) / 2;
    for (int i = 0; i < 2; ++i) {
      const int x = x0 + i * (digit_w + colon_w);
      ups_[i].make(c.parent, {x, top, digit_w, arrow}, Font::ICON_SMALL);
      ui::set_text(ups_[i].label, ui::icon(ICON_UP));
      downs_[i].make(c.parent, {x, middle + digit_h + small, digit_w, arrow}, Font::ICON_SMALL);
      ui::set_text(downs_[i].label, ui::icon(ICON_DOWN));
    }
    hours_ = centred(c.parent, face, theme::INK, x0, middle, digit_w, digit_h);
    colon_.make(c.parent);
    colon_.place(x0 + digit_w + small, middle + digits_top(face), digits_height(face));
    minutes_ = centred(c.parent, face, theme::INK, x0 + digit_w + colon_w, middle, digit_w, digit_h);
    half_ = centred(c.parent, Font::BODY, theme::MUTED, ring_.cx - inner / 4, middle + digit_h - ui::px(2), inner / 2,
                    ui::line_height(Font::BODY));
    hide(half_, !twelve_);
    // Over the ring a dial a finger turns: LVGL's arc, unseen, that takes a press on the ring's band only (its middle
    // lets taps through to the arrows) and keeps its drag. Its value is the time in steps of five minutes.
    const int band = 3 * thick, dial = size;
    dial_ = lv_arc_create(c.parent);
    lv_obj_remove_style_all(dial_);
    placed(dial_, ring_.cx - dial / 2, ring_.cy - dial / 2, dial, dial);
    lv_obj_add_flag(dial_, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(dial_, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_set_ext_click_area(dial_, std::min(ui::px(10), thick));
    lv_obj_set_style_arc_width(dial_, band, LV_PART_MAIN);
    lv_obj_set_style_arc_width(dial_, band, LV_PART_INDICATOR);
    lv_obj_set_style_arc_opa(dial_, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_style_arc_opa(dial_, LV_OPA_TRANSP, LV_PART_INDICATOR);
    lv_arc_set_rotation(dial_, 270);
    lv_arc_set_bg_angles(dial_, 0, 360);
    lv_arc_set_range(dial_, 0, STEPS - 1);
    // The sun stays under the finger however fast it moves (LVGL's own limit is 720 degrees a second).
    lv_arc_set_change_rate(dial_, 10000);
    lv_obj_add_event_cb(dial_, &AlarmCard::dialled, LV_EVENT_ALL, this);

    // Its days, Monday first, as round keys: in one row, or lying in two.
    for (int i = 0; i < 7; ++i) {
      const int x = wide_ ? side_x + (i % 4) * (side_w - day) / 3 : side_x + i * (side_w - day) / 6;
      const int y = wide_ ? days_y + (i / 4) * (day + small) : days_y;
      days_[i].make(c.parent, {x, y, day, day}, Font::BODY);
      ui::set_text(days_[i].label, plugin_->text(DAY_KEYS[i]));
    }

    // A switch and when it rings; while it is snoozed, the same row stops it.
    const int left = side_x, w = side_w, y = power_y;
    power_ = {left, y, w, row};
    const int knob = std::max(ui::px(16), row - 2 * ui::px(10));
    const int track_w = 2 * knob + ui::px(12);
    track_ = placed(ui::block(c.parent, theme::BUTTON), left, y + (row - knob - ui::px(6)) / 2, track_w, knob + ui::px(6));
    lv_obj_set_style_radius(track_, LV_RADIUS_CIRCLE, 0);
    knob_ = disc(track_, theme::ON_ACCENT, ui::px(3) + knob / 2, ui::px(3) + knob / 2, knob);
    knob_travel_ = track_w - knob - 2 * ui::px(3);
    status_ = ui::label(c.parent, Font::BODY_LARGE, theme::INK);
    lv_obj_set_pos(status_, left + track_w + gap, y + (row - ui::line_height(Font::BODY_LARGE)) / 2);
    status_w_ = std::max(1, w - track_w - gap);
    lv_obj_set_width(status_, status_w_);
    // At the row's right end: skip the next time once, or ring after all. As wide as the longer of its two words.
    // Where that leaves too little for when it rings ("Wed 07:00"), the key is its icon alone.
    const int skip_h = std::max(1, row * 4 / 5);
    int skip_w = std::min(w / 2, ui::line_height(Font::ICON_SMALL) + ui::px(6) + 2 * ui::px(14) +
                                     std::max(ui::text_width(plugin_->text("skip"), Font::BODY_LARGE),
                                              ui::text_width(plugin_->text("skip_undo"), Font::BODY_LARGE)));
    skip_words_ = status_w_ - skip_w - gap >= ui::text_width("000 00:00", Font::BODY) + ui::px(8);
    if (!skip_words_) skip_w = std::max(skip_h, ui::line_height(Font::ICON_SMALL) + 2 * ui::px(10));
    skip_.make(c.parent, {left + w - skip_w, y + (row - skip_h) / 2, skip_w, skip_h}, Font::BODY_LARGE, ICON_SKIP);
    status_full_ = status_w_;
    status_short_ = std::max(1, status_w_ - skip_w - gap);
    paint();
  }

  void on_state(JsonObjectConst data) override {
    if (!remote_) return;
    other_.take(data);
    paint();
  }
  // Not while a finger turns the dial: a paint would set the dial to the alarm's time again and the sun would jump.
  void on_tick(uint32_t) override {
    if (!dragging_) paint();
  }
  void on_theme() override { paint(); }

  void on_tap() override {
    const tessera::Point p = tessera::tap_point();
    if (p.x < 0) return;
    Alarms &alarms = source();
    const int a = chosen_;
    // A pill chooses its alarm; a tap on the one already chosen turns it on or off.
    for (int i = 0; i < ALARMS; ++i) {
      if (!pills_[i].box.has(p)) continue;
      if (i == a) alarms.set_enabled(i, !alarms.enabled(i));
      chosen_ = i;
      paint();
      return;
    }
    if (skip_shown_ && skip_.box.has(p)) {
      alarms.set_skipped(a, !alarms.skipped(a));
      paint();
      return;
    }
    const int h = alarms.hour(a), m = alarms.minute(a);
    if (ups_[0].box.has(p)) alarms.set_time(a, (h + 1) % 24, m);
    else if (downs_[0].box.has(p)) alarms.set_time(a, (h + 23) % 24, m);
    // The minutes go in fives: 07:03 goes up to 07:05 and down to 07:00.
    else if (ups_[1].box.has(p)) alarms.set_time(a, h, (m - m % 5 + 5) % 60);
    else if (downs_[1].box.has(p)) alarms.set_time(a, h, m % 5 ? m - m % 5 : (m + 55) % 60);
    for (int i = 0; i < 7; ++i)
      if (days_[i].box.has(p)) alarms.set_days(a, alarms.days(a) ^ static_cast<uint8_t>(1 << i));
    if (power_.has(p)) {
      if (alarms.snoozed() && alarms.ring_alarm() == a) alarms.stop();
      else alarms.set_enabled(a, !alarms.enabled(a));
    }
    paint();
  }

 private:
  static constexpr int STEPS = 24 * 60 / 5;   // the dial's steps: five minutes each
  struct Pill {
    lv_obj_t *block{}, *icon{}, *name{}, *time{};
    Box box;
  };

  Alarms &source() { return remote_ ? static_cast<Alarms &>(other_) : *plugin_; }

  // The dial: while a finger turns it the time follows it, and it is written when the finger lets go.
  // While it turns only the dial, the time in it and the chosen pill follow (paint_dial); everything when it lets go.
  static void dialled(lv_event_t *e) {
    auto *card = static_cast<AlarmCard *>(lv_event_get_user_data(e));
    const lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_VALUE_CHANGED) {
      card->dragging_ = true;
      card->dragged_ = lv_arc_get_value(card->dial_) * 5;
      card->paint_dial();
    } else if ((code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) && card->dragging_) {
      card->dragging_ = false;
      card->source().set_time(card->chosen_, card->dragged_ / 60, card->dragged_ % 60);
      card->paint();
    }
  }

  std::string time_of(int h, int m) const {
    char text[16];
    if (twelve_) snprintf(text, sizeof text, "%d:%02d", h % 12 ? h % 12 : 12, m);
    else snprintf(text, sizeof text, "%02d:%02d", h, m);
    return text;
  }

  // A pill's name and time side by side, in the first of these that fits: the name ("Alarm 1"), its number, the time a
  // size smaller, no name, no sun, the smallest time. On no pill does one run into the other or lose its end.
  void fit_pill(Pill &p, int i, const std::string &time, bool sun) {
    struct Step {
      bool full, name, icon;
      Font face;
    };
    static const Step STEPS[] = {{true, true, true, Font::TITLE},       {false, true, true, Font::TITLE},
                                 {false, true, true, Font::BODY_LARGE}, {false, false, true, Font::BODY_LARGE},
                                 {false, false, false, Font::BODY_LARGE}, {false, false, false, Font::BODY}};
    const int gap = ui::px(6);
    const std::string full = tessera::format(plugin_->text("alarm_n"), i + 1), number = std::to_string(i + 1);
    const Step *use = &STEPS[5];
    int pad = std::max(ui::px(6), std::min(pad_, p.box.h / 2));
    for (const Step &step : STEPS) {
      const int left = pad + (step.icon && sun ? icon_w_ : 0);
      const int name_w = step.name ? ui::text_width(step.full ? full : number, Font::BODY) + gap : 0;
      if (left + name_w + ui::text_width(time, step.face) + pad <= p.box.w) {
        use = &step;
        break;
      }
    }
    if (use == &STEPS[5]) pad = ui::px(6);   // the last step: the ends of the pill give their room too
    const bool icon = use->icon && sun;
    const int left = pad + (icon ? icon_w_ : 0);
    const int tw = std::min(p.box.w - left - pad, ui::text_width(time, use->face) + 2);
    hide(p.icon, !icon);
    hide(p.name, !use->name);
    ui::set_font(p.time, use->face);
    // Without a name the time stands in the middle of what is left; else at the right end.
    const int tx = use->name ? p.box.w - pad - tw : left + (p.box.w - left - pad - tw) / 2;
    placed(p.time, tx, (p.box.h - ui::line_height(use->face)) / 2, tw, ui::line_height(use->face));
    if (use->name) {
      lv_obj_set_x(p.name, left);
      lv_obj_set_width(p.name, std::max(1, tx - left - gap + ui::px(2)));
      ui::set_text(p.name, use->full ? full : number);
    }
    ui::set_text(p.time, time);
  }

  // What a turn of the dial changes: the time in the ring, the ring and its sun, and the chosen pill's time.
  void paint_dial() {
    Alarms &alarms = source();
    const int a = chosen_;
    const uint32_t now = tessera::epoch();
    const int h = dragging_ ? dragged_ / 60 : alarms.hour(a);
    const int m = dragging_ ? dragged_ % 60 : alarms.minute(a);
    const bool on = alarms.enabled(a);

    char text[8];
    if (twelve_) snprintf(text, sizeof text, "%d", h % 12 ? h % 12 : 12);
    else snprintf(text, sizeof text, "%02d", h);
    ui::set_text(hours_, text);

    snprintf(text, sizeof text, "%02d", m);
    ui::set_text(minutes_, text);

    ui::set_text(half_, twelve_ ? plugin_->text(h < 12 ? "am" : "pm") : "");
    ui::set_color(hours_, theme::INK);
    ui::set_color(minutes_, theme::INK);

    // Ring: midnight at the top, alarm time at the sun.
    const int at = (h * 60 + m) * 360 / 1440;
    int from = at - 120;

    if (now) {
      const tessera::LocalTime t = tessera::local_time(now);
      from = (t.hour * 60 + t.minute) * 360 / 1440;
    }

    // A skipped time: no night before it, and its sun hollow.
    const bool skipping = alarms.skipped(a) && !dragging_;
    const int to = skipping ? from : at > from ? at : at + 360;
    ring_.span(from, to, on || dragging_ ? theme::MARK_PURPLE : theme::BUTTON);

    int x, y;
    ring_.point(from, x, y);
    move_disc(now_, x, y);
    hide(now_, !now);
    ui::set_fill(now_, tessera::Tone::NORMAL, theme::INK);

    ring_.point(at, x, y);
    move_disc(sun_, x, y);
    ui::set_fill(sun_, tessera::Tone::NORMAL, on || dragging_ ? theme::MARK_AMBER : theme::BUTTON);
    lv_obj_set_style_bg_opa(sun_, skipping ? LV_OPA_TRANSP : LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(sun_, skipping ? std::max<int32_t>(2, lv_obj_get_style_width(sun_, LV_PART_MAIN) / 8) : 0, 0);
    lv_obj_set_style_border_color(sun_, ui::color(theme::MARK_AMBER), 0);

    if (!dragging_ && !lv_obj_has_state(dial_, LV_STATE_PRESSED))
      lv_arc_set_value(dial_, (h * 60 + m) / 5);
    else if (dragging_)
      fit_pill(pills_[a], a, time_of(h, m), true);
  }
  // Everything.
  void paint() {
    Alarms &alarms = source();
    const int a = chosen_;
    const uint32_t now = tessera::epoch();
    for (int i = 0; i < ALARMS; ++i) {
      Pill &p = pills_[i];
      const bool chosen = i == a, on = alarms.enabled(i);
      // The chosen alarm's pill is lit: amber when it is on, a key's grey when it is off; the other has a hairline.
      ui::set_fill(p.block, tessera::Tone::NORMAL, chosen && on ? theme::MARK_AMBER : theme::BUTTON);
      lv_obj_set_style_bg_opa(p.block, chosen ? (on ? LV_OPA_30 : LV_OPA_COVER) : LV_OPA_TRANSP, 0);
      lv_obj_set_style_border_width(p.block, chosen ? 0 : 1, 0);
      lv_obj_set_style_border_color(p.block, ui::color(theme::LINE), 0);
      ui::set_text(p.icon, ui::icon(alarms.skipped(i) ? ICON_SKIP : ICON_SUN));
      // Ink: amber is too faint both on the lit pill's pale amber and on a key's grey.
      ui::set_color(p.icon, theme::INK);
      // Ink in every state: on a key's grey, the muted grey is too faint to read. "Off" says it is off.
      ui::set_color(p.name, theme::INK);
      ui::set_color(p.time, theme::INK);
      const bool moving = chosen && dragging_;
      fit_pill(p, i, on || moving ? time_of(moving ? dragged_ / 60 : alarms.hour(i), moving ? dragged_ % 60 : alarms.minute(i))
                                  : std::string(plugin_->text("off")), on);
    }
    const bool on = alarms.enabled(a);
    paint_dial();
    colon_.paint(theme::MUTED);
    for (int i = 0; i < 2; ++i) {
      ups_[i].paint(theme::BUTTON, theme::INK, false);
      downs_[i].paint(theme::BUTTON, theme::INK, false);
      lv_obj_set_style_border_width(ups_[i].block, 0, 0);
      lv_obj_set_style_border_width(downs_[i].block, 0, 0);
    }

    const uint8_t days = alarms.days(a);
    for (int i = 0; i < 7; ++i) {
      const bool chosen = days & (1 << i);
      days_[i].paint(chosen ? (on ? theme::MARK_AMBER : theme::BUTTON) : theme::BUTTON,
                     chosen && on ? theme::SCRIM : theme::INK, chosen);
    }
    // The day of the time it skips: a ring of amber round its key instead of the fill.
    if (const uint32_t skips = alarms.skips_at(a, now)) {
      Key &k = days_[day_index(tessera::local_time(skips))];
      k.paint(theme::MARK_AMBER, theme::INK, false);
      lv_obj_set_style_border_width(k.block, 2, 0);
      lv_obj_set_style_border_color(k.block, ui::color(theme::MARK_AMBER), 0);
      lv_obj_set_pos(k.label, k.label_x - 2, k.label_y - 2);
    }

    // The switch and its words.
    const bool asleep = alarms.snoozed() && alarms.ring_alarm() == a;
    ui::set_fill(track_, tessera::Tone::NORMAL, on ? theme::MARK_AMBER : theme::BUTTON);
    lv_obj_set_x(knob_, ui::px(3) + (on ? knob_travel_ : 0));
    std::string words;
    if (remote_ && !other_.known()) words = plugin_->text(other_.chosen() ? "remote_wait" : "remote_choose");
    else if (asleep) words = tessera::fill(plugin_->text("stop_snooze"), "time", tessera::clock_text(alarms.snooze_until()));
    else if (!on) words = plugin_->text("off");
    else if (alarms.skipped(a)) {
      const uint32_t then = alarms.rings_at(a, now);
      words = then ? tessera::fill(plugin_->text("then_at"), "when", plugin_->next_short(then)) : std::string(plugin_->text("skipped"));
    } else if (const uint32_t next = alarms.next_of(a, now)) words = plugin_->until_words(next, now);
    else words = plugin_->text("on");
    if (on && !days && !asleep && !alarms.skipped(a)) words += plugin_->text("once_suffix");
    // The key to skip: for an alarm that is on and has a next time, while it is not snoozed.
    skip_shown_ = alarms.can_skip() && on && !asleep && (!remote_ || other_.known()) && alarms.next_of(a, now) != 0;
    hide(skip_.block, !skip_shown_);
    if (skip_shown_) {
      const bool skipping = alarms.skipped(a);
      ui::set_text(skip_.icon, ui::icon(skipping ? ICON_UNDO : ICON_SKIP));
      skip_.set(skip_words_ ? std::string(plugin_->text(skipping ? "skip_undo" : "skip")) : std::string());
      skip_.paint(skipping ? theme::MARK_AMBER : theme::BUTTON, skipping ? theme::SCRIM : theme::INK);
    }
    status_w_ = skip_shown_ ? status_short_ : status_full_;
    lv_obj_set_width(status_, status_w_);
    // Words too long for the row: a smaller face, then for a day ahead the day and the time alone ("Mon 16 Nov 07:00").
    Font face = Font::BODY_LARGE;
    if (ui::text_width(words, face) > status_w_) face = Font::BODY;
    if (ui::text_width(words, face) > status_w_ && on && !asleep && !alarms.skipped(a) && !(remote_ && !other_.known())) {
      if (const uint32_t next = alarms.next_of(a, now)) {
        if (next - now >= 24 * 3600) {
          const std::string day = tessera::days_from_today(next) == 1 ? tessera::days_text(1) : tessera::date_text(next);
          words = tessera::fill(tessera::fill(plugin_->text("on_day"), "day", day).c_str(), "time", tessera::clock_text(next));
        }
      }
    }
    // Still too long (a narrow card, or the key to skip beside it): when it rings in the fewest words.
    if (ui::text_width(words, face) > status_w_ && on && !asleep && !(remote_ && !other_.known())) {
      if (const uint32_t at = alarms.skipped(a) ? alarms.rings_at(a, now) : alarms.next_of(a, now)) words = plugin_->next_short(at);
      if (ui::text_width(words, face) > status_w_) words = tessera::clock_text(alarms.skipped(a) ? alarms.rings_at(a, now) : alarms.next_of(a, now));
    }
    ui::set_font(status_, face);
    ui::set_text(status_, words);
    ui::set_color(status_, on || asleep ? theme::INK : theme::MUTED);
  }

  AlarmClock *plugin_;
  bool remote_ = false, twelve_ = false, dragging_ = false, wide_ = false;
  RemoteAlarms other_;
  int chosen_ = 0, knob_travel_ = 0, pad_ = 0, icon_w_ = 0, dragged_ = 0, status_w_ = 1, status_full_ = 1, status_short_ = 1;
  bool skip_shown_ = false, skip_words_ = true;
  Key skip_;
  Pill pills_[ALARMS];
  Ring ring_;
  Colon colon_;
  Key ups_[2], downs_[2], days_[7];
  Box power_;
  lv_obj_t *sun_{}, *now_{}, *dial_{}, *hours_{}, *minutes_{}, *half_{}, *track_{}, *knob_{}, *status_{};
};

// ---- The popup: good morning ----
// A sun that rises over the card's top edge and breathes, a greeting for the time of day, the time, and the keys:
// snooze (a moon and its minutes) and Stop in the morning's amber. Stop alone while snoozing is turned off.
class RingPopup : public tessera::Popup {
 public:
  explicit RingPopup(AlarmClock *plugin) : plugin_(plugin) {}

  void open(const tessera::PopupContext &c) override {
    const int w = c.width, gap = ui::px(12);
    // The sun: a disc and its glow, cut off at their middle by a window, so it stands on the horizon.
    const int glow = std::min(w - 2 * c.corner, std::max(ui::px(80), c.key * 2));
    const int sun = glow * 6 / 10;
    lv_obj_t *window = lv_obj_create(c.parent);
    lv_obj_remove_style_all(window);
    lv_obj_remove_flag(window, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(window, LV_OBJ_FLAG_SCROLLABLE);
    placed(window, (w - glow) / 2, 0, glow, glow / 2);
    glow_ = disc(window, theme::MARK_AMBER, glow / 2, glow / 2, glow);
    lv_obj_set_style_bg_opa(glow_, LV_OPA_30, 0);
    disc(window, theme::MARK_AMBER, glow / 2, glow / 2, sun);
    ui::animate(glow_, tessera::Motion::PULSE, 2400);
    int y = glow / 2 + gap;

    const std::string greeting = plugin_->greeting(tessera::epoch());
    const Font face = fitting(greeting, w, ui::line_height(Font::HEADLINE), {Font::HEADLINE, Font::TITLE, Font::BODY_LARGE});
    word_ = centred(c.parent, face, theme::INK, 0, y, w, ui::line_height(face));
    ui::set_text(word_, greeting);
    y += ui::line_height(face);

    const int key_h = std::max(ui::mm(9), std::min(ui::mm(12), c.height / 5));
    const Font big = digits_for(w, c.height - y - key_h - 2 * gap);
    time_.make(c.parent, big, w / 2, y);
    y += time_.height() + gap;
    if (plugin_->snooze_on()) {
      const int half = (w - gap) / 2;
      snooze_.make(c.parent, {0, y, half, key_h}, Font::BODY_LARGE, ICON_SLEEP);
      snooze_.set(tessera::format(plugin_->text("snooze_short"), plugin_->snooze_minutes()));
      stop_.make(c.parent, {half + gap, y, w - half - gap, key_h}, Font::BODY_LARGE);
    } else {
      stop_.make(c.parent, {0, y, w, key_h}, Font::BODY_LARGE);
    }
    ui::set_text(stop_.label, plugin_->text("stop"));
    on_theme();
  }

  void on_tick(uint32_t epoch) override { time_.show(epoch ? tessera::clock_text(epoch) : "", theme::INK); }

  void on_theme() override {
    ui::set_color(word_, theme::INK);
    if (snooze_.block != nullptr) snooze_.paint(theme::BUTTON, theme::INK);
    stop_.paint(theme::MARK_AMBER, theme::SCRIM);
    on_tick(tessera::epoch());
  }

  void on_tap() override {
    const tessera::Point p = tessera::tap_point();
    if (stop_.box.has(p)) plugin_->stop();
    else if (snooze_.block != nullptr && snooze_.box.has(p)) plugin_->snooze();
  }

  void on_dismiss() override { plugin_->dismissed(); }

 private:
  AlarmClock *plugin_;
  lv_obj_t *glow_{}, *word_{};
  BigTime time_;
  Key snooze_, stop_;
};

// ---- The plugin ----

void AlarmClock::setup() {
  add_tile("alarm", [this]() { return new NightTile(this, false); });
  add_tile("remote", [this]() { return new NightTile(this, true); });
  // As wide as the glass: on a large lying screen the ring takes the card's height with the rest beside it.
  add_card("alarm", [this]() { return new AlarmCard(this); }, true);
  add_bar_item("alarm_1", [this]() { return bar_item_(0); });
  add_bar_item("alarm_2", [this]() { return bar_item_(1); });
}

void AlarmClock::keep_remote(int tile, const std::string ids[REMOTE_IDS]) {
  if (tile < 0) return;
  // The tile's own place, else a free one, else the oldest (a layout of more than four such tiles).
  Remote *slot = nullptr;
  for (Remote &r : remotes_)
    if (r.tile == tile) slot = &r;
  for (Remote &r : remotes_)
    if (slot == nullptr && r.tile < 0) slot = &r;
  if (slot == nullptr) slot = &remotes_[tile % REMOTE_TILES];
  slot->tile = tile;
  for (int i = 0; i < REMOTE_IDS; ++i) slot->ids[i] = roomy::text(ids[i]);
}

const tessera::Text *AlarmClock::remote_ids(int tile) const {
  if (tile < 0) return nullptr;
  for (const Remote &r : remotes_)
    if (r.tile == tile) return r.ids;
  return nullptr;
}

uint8_t AlarmClock::days(int alarm) const { return parse_days(days_[alarm]->state); }

void AlarmClock::set_time(int alarm, int hour, int minute) {
  auto call = time_[alarm]->make_call();
  call.set_time(static_cast<uint8_t>(hour), static_cast<uint8_t>(minute), 0);
  call.perform();
}

void AlarmClock::set_enabled(int alarm, bool on) {
  if (on) enabled_[alarm]->turn_on();
  else enabled_[alarm]->turn_off();
  // An alarm turned off no longer comes back from its snooze.
  if (!on && snoozed() && ring_alarm_ == alarm) stop();
}

void AlarmClock::set_skipped(int alarm, bool on) {
  if (skip_[alarm] == nullptr) return;
  if (on) skip_[alarm]->turn_on();
  else skip_[alarm]->turn_off();
}

void AlarmClock::set_days(int alarm, uint8_t days) {
  auto call = days_[alarm]->make_call();
  call.set_value(days_text(days & EVERY_DAY));
  call.perform();
}

int AlarmClock::minutes_(number::Number *n, int fallback) const {
  if (n == nullptr || std::isnan(n->state)) return fallback;
  return std::max(1, static_cast<int>(n->state));
}

bool AlarmClock::twelve_hours() const {
  const uint32_t now = tessera::epoch();
  return now && tessera::clock_text(moment(now, 0, 13, 0)).find("13") == std::string::npos;
}

std::string AlarmClock::days_words(uint8_t days) const {
  if (days == 0) return text("once");
  if (days == EVERY_DAY) return text("daily");
  if (days == WEEKDAYS) return text("weekdays");
  if (days == WEEKEND) return text("weekend");
  // A run of three days or more as "Mon–Thu", else the days one by one.
  int first = -1, last = -1, count = 0;
  bool run = true;
  for (int i = 0; i < 7; ++i) {
    if (!(days & (1 << i))) continue;
    if (first < 0) first = i;
    else if (i != last + 1) run = false;
    last = i;
    ++count;
  }
  if (run && count >= 3) return std::string(text(DAY_KEYS[first])) + "–" + text(DAY_KEYS[last]);
  std::string s;
  for (int i = 0; i < 7; ++i) {
    if (!(days & (1 << i))) continue;
    if (!s.empty()) s += ' ';
    s += text(DAY_KEYS[i]);
  }
  return s;
}

std::string AlarmClock::day_name(uint32_t at) const {
  const int32_t days = tessera::days_from_today(at);
  return days < 7 ? std::string(text(DAY_KEYS[day_index(tessera::local_time(at))])) : tessera::date_text(at);
}

std::string AlarmClock::next_short(uint32_t at) const {
  if (!at) return "";
  const int32_t days = tessera::days_from_today(at);
  std::string day;
  if (days == 0) day = text("today");
  else if (days == 1) day = tessera::days_text(1);
  else if (days < 7) day = text(DAY_KEYS[day_index(tessera::local_time(at))]);
  else day = tessera::date_text(at);
  return tessera::fill(tessera::fill(text("on_day"), "day", day).c_str(), "time", tessera::clock_text(at));
}

// An item for a page's top bar: the bell while this alarm rings, the moon of a snooze till it rings again, else when it
// goes off next; nothing while it is off.
tessera::BarItem AlarmClock::bar_item_(int alarm) const {
  tessera::BarItem item;
  const uint32_t now = tessera::epoch();
  if (!now) return item;
  if (ringing_ && ring_alarm_ == alarm) {
    item.shown = true;
    item.icon = ICON_RING;
    item.text = text("ring_now");
    item.tone = tessera::Tone::ALERT;
    return item;
  }
  const bool asleep = snoozed() && ring_alarm_ == alarm;
  const uint32_t at = asleep ? snooze_until_ : rings_at(alarm, now);
  if (!at) return item;
  item.shown = true;
  item.icon = asleep ? ICON_SLEEP : skipped(alarm) ? ICON_SKIP : ICON_ALARM;
  item.text = next_short(at);
  item.tone = asleep || at <= now + LAST_HOUR ? tessera::Tone::BUSY : tessera::Tone::NORMAL;
  return item;
}

std::string AlarmClock::until_words(uint32_t at, uint32_t now) const {
  const uint32_t minutes = at > now ? (at - now + 59) / 60 : 0;
  if (minutes >= 24 * 60) {
    const int32_t days = tessera::days_from_today(at);
    const std::string day = days == 1 ? tessera::days_text(1) : tessera::date_text(at);
    return tessera::fill(tessera::fill(text("rings_on"), "day", day).c_str(), "time", tessera::clock_text(at));
  }
  char n[8];
  snprintf(n, sizeof n, "%u", static_cast<unsigned>(minutes % 60));
  if (minutes < 60) return tessera::fill(text("rings_in_m"), "m", n);
  const std::string with_m = tessera::fill(text("rings_in_hm"), "m", n);
  snprintf(n, sizeof n, "%u", static_cast<unsigned>(minutes / 60));
  return tessera::fill(with_m.c_str(), "h", n);
}

std::string AlarmClock::sleep_words(uint32_t seconds, bool brief) const {
  const uint32_t minutes = (seconds + 59) / 60;
  char n[8];
  snprintf(n, sizeof n, "%u", static_cast<unsigned>(minutes % 60));
  if (minutes < 60) return tessera::fill(text(brief ? "sleep_m_short" : "sleep_m"), "m", n);
  const std::string with_m = tessera::fill(text(brief ? "sleep_hm_short" : "sleep_hm"), "m", n);
  snprintf(n, sizeof n, "%u", static_cast<unsigned>(minutes / 60));
  return tessera::fill(with_m.c_str(), "h", n);
}

std::string AlarmClock::greeting(uint32_t now) const {
  if (!now) return text("greet_night");
  const int h = tessera::local_time(now).hour;
  return text(h >= 5 && h < 12 ? "greet_morning" : h >= 12 && h < 18 ? "greet_afternoon" : h >= 18 ? "greet_evening" : "greet_night");
}

uint32_t Alarms::next_of(int a, uint32_t now) const {
  if (!now || !enabled(a)) return 0;
  const tessera::LocalTime t = tessera::local_time(now);
  const int today = day_index(t), passed = t.hour * 60 + t.minute;
  const uint8_t on = days(a);
  const int at = hour(a) * 60 + minute(a);
  for (int d = 0; d <= 7; ++d) {
    if (d == 0 && at <= passed) continue;   // today's has gone, or rings this minute
    if (on && !(on & (1 << ((today + d) % 7)))) continue;
    return moment(now, d, hour(a), minute(a));
  }
  return 0;
}

uint32_t Alarms::rings_at(int a, uint32_t now) const {
  const uint32_t at = next_of(a, now);
  if (!at || !skipped(a)) return at;
  return days(a) ? next_of(a, at) : 0;   // the time after the one it skips; an alarm of no days has none
}

uint32_t Alarms::next_alarm(uint32_t now) const {
  if (!now) return 0;
  uint32_t next = snoozed() ? snooze_until() : 0;
  for (int a = 0; a < ALARMS; ++a) {
    const uint32_t when = rings_at(a, now);
    if (when && (!next || when < next)) next = when;
  }
  return next;
}

void AlarmClock::on_interval(uint32_t now_ms) {
  ms_ = now_ms;
  const uint32_t now = tessera::epoch();
  if (ringing_) {
    if (now_ms - rang_ms_ >= static_cast<uint32_t>(minutes_(ring_minutes_, 10)) * 60000u) {
      stop();   // nobody came: it stops by itself
    } else {
      // The popup is the way to stop it: it comes back when something took it away (an alert, a screen put out).
      if (!tessera::popup_shown(this)) show_();
      // And the screen stays lit while it rings.
      if (now_ms - woke_ms_ >= 5000) {
        woke_ms_ = now_ms;
        tessera::wake(this);
      }
    }
  } else if (snooze_until_ && now >= snooze_until_) {
    if (now - first_rang_ > GIVE_UP_S) stop();
    else ring_(ring_alarm_, now, false);
  }
#ifdef USE_SPEAKER
  const bool sounding = ringing_ && (sound_on_ == nullptr || sound_on_->state);
  if (sounding && !sounds_.playing()) {
    loud_(true);
    sounds_.play(tone_());                                        // each tone ends in a pause: again and again
  } else if (!sounding && ringing_ && sounds_.playing()) {
    sounds_.stop();
  }
  if (!ringing_ && raised_ && !sounds_.playing()) loud_(false);
#endif
  if (!now) return;
  // Once in every minute of the clock: is this an alarm's minute?
  const uint32_t minute = now / 60;
  if (minute != checked_minute_) {
    checked_minute_ = minute;
    const tessera::LocalTime t = tessera::local_time(now);
    for (int a = 0; a < ALARMS; ++a) {
      if (!enabled(a) || hour(a) != t.hour || this->minute(a) != t.minute) continue;
      const uint8_t on = days(a);
      if (on && !(on & (1 << day_index(t)))) continue;
      if (!on) enabled_[a]->turn_off();                             // an alarm without days rings once
      if (skipped(a)) {
        set_skipped(a, false);                                      // this was the time it skips: the next one rings
        continue;
      }
      if (!ringing_) ring_(a, now, true);
      break;
    }
  }
  // A skip is for the alarm as it was: a change of its switch, days or time ends it. Not in the first half minute, while
  // the entities come back from what the screen kept.
  for (int a = 0; a < ALARMS; ++a) {
    const int32_t shape = (enabled(a) ? 1 << 20 : 0) | days(a) << 11 | (hour(a) * 60 + this->minute(a));
    if (shape_[a] != shape && shape_[a] >= 0 && now_ms > 30000 && skip_[a] != nullptr && skip_[a]->state)
      set_skipped(a, false);
    shape_[a] = shape;
  }
  // Tell Home Assistant when the next one goes off, when that changed; and each alarm's own words, again at midnight
  // too ("Tomorrow" becomes "Today").
  if (now != looked_) {
    looked_ = now;
    if (next_sensor_ != nullptr) {
      const uint32_t next = next_alarm(now);
      if (next != next_told_) {
        next_told_ = next;
        next_sensor_->publish_state(next ? iso_utc(next) : std::string());
      }
    }
    const int today = tessera::local_time(now).day;
    for (int a = 0; a < ALARMS; ++a) {
      if (alarm_next_[a] == nullptr) continue;
      const uint32_t at = snoozed() && ring_alarm_ == a ? snooze_until_ : rings_at(a, now);
      if (at == alarm_next_told_[a] && (!at || today == alarm_next_day_)) continue;
      alarm_next_told_[a] = at;
      alarm_next_[a]->publish_state(next_short(at));
    }
    alarm_next_day_ = today;
  }
  if (!published_) publish_ringing_(ringing_);
}

#ifdef USE_SPEAKER
// The tone chosen with the select "Alarm tone"; one that is not built in (Own sound without sounds/own.wav) rings the
// first.
const tessera::Sound &AlarmClock::tone_() const {
  int index = 0;
  if (tone_select_ != nullptr) {
    const auto chosen = tone_select_->active_index();
    if (chosen.has_value()) index = static_cast<int>(*chosen);
  }
  if (index < 0 || index >= TONES || tones_[index].length == 0) index = 0;
  return tones_[index];
}

// The speaker at the alarm's own volume while it rings, the screen's own after.
void AlarmClock::loud_(bool on) {
  if (on && volume_ != nullptr && !std::isnan(volume_->state) && volume_->state > 0) {
    raised_ = tessera::audio::raise_volume(this, volume_->state / 100.0f);
  } else if (!on && raised_) {
    tessera::audio::restore_volume(this);
    raised_ = false;
  }
}
#endif

void AlarmClock::publish_ringing_(bool on) {
  published_ = true;
  if (ringing_sensor_ != nullptr) ringing_sensor_->publish_state(on);
  for (int a = 0; a < ALARMS; ++a)
    if (alarm_ringing_[a] != nullptr) alarm_ringing_[a]->publish_state(on && ring_alarm_ == a);
}

void AlarmClock::ring_(int alarm, uint32_t now, bool first) {
  ringing_ = true;
  ring_alarm_ = alarm;
  rang_ms_ = ms_;
  woke_ms_ = ms_;
  snooze_until_ = 0;
  if (first) first_rang_ = now;
  publish_ringing_(true);
  show_();
  tessera::refresh();
}

void AlarmClock::ring_now() {
  if (!ringing_) ring_(-1, tessera::epoch(), true);
}

void AlarmClock::show_() {
  tessera::show_popup(this, [this]() -> tessera::Popup * { return new RingPopup(this); });
}

// The alarm falls silent: its sensors and its sound.
void AlarmClock::quiet_() {
  ringing_ = false;
  publish_ringing_(false);
#ifdef USE_SPEAKER
  sounds_.stop();
#endif
  tessera::refresh();
}

void AlarmClock::stop() {
  if (!ringing_ && !snooze_until_) return;
  snooze_until_ = 0;
  quiet_();
  if (tessera::popup_shown(this)) tessera::close_popup(this);
}

void AlarmClock::snooze_(bool close) {
  if (!ringing_) return;
  const uint32_t now = tessera::epoch();
  // Without a clock there is no later: it stops.
  snooze_until_ = now ? now + static_cast<uint32_t>(snooze_minutes()) * 60u : 0;
  quiet_();
  if (close && tessera::popup_shown(this)) tessera::close_popup(this);
}

void AlarmClock::dismissed() {
  // The popup's close key or a tap beside it snoozes; with snoozing turned off the popup comes back until Stop.
  if (ringing_ && snooze_on()) snooze_(false);
}

bool AlarmClock::settings(tessera::SettingsPage &page) {
  page.icon = "\U000F0020";
  page.card(text("set_open"), "\U000F0020", "alarm");
  page.toggle(text("set_snooze"), [this] { return snooze_on(); },
              [this](bool on) { on ? snooze_switch_->turn_on() : snooze_switch_->turn_off(); });
  page.number(text("set_snooze_minutes"), 1, 30, 1, text("unit_min"), [this] { return snooze_minutes(); },
              [this](int v) { auto call = snooze_minutes_->make_call(); call.set_value(v); call.perform(); });
  page.number(text("set_ring_minutes"), 1, 60, 1, text("unit_min"), [this] { return minutes_(ring_minutes_, 10); },
              [this](int v) { auto call = ring_minutes_->make_call(); call.set_value(v); call.perform(); });
#ifdef USE_SPEAKER
  if (sound_on_ != nullptr)
    page.toggle(text("set_sound"), [this] { return sound_on_->state; },
                [this](bool on) { on ? sound_on_->turn_on() : sound_on_->turn_off(); });
  if (tone_select_ != nullptr) {
    // Only the tones built in: Own sound when sounds/own.wav was there at the build.
    static const char *const NAMES[TONES] = {"tone_beeps", "tone_chime", "tone_wood", "tone_gentle", "tone_birds", "tone_own"};
    std::vector<std::string> names;
    std::vector<int> which;
    for (int i = 0; i < TONES; ++i) {
      if (tones_[i].length == 0) continue;
      names.emplace_back(text(NAMES[i]));
      which.push_back(i);
    }
    page.choice(text("set_tone"), names,
                [this, which] {
                  const auto chosen = tone_select_->active_index();
                  for (size_t i = 0; i < which.size(); ++i)
                    if (chosen.has_value() && static_cast<int>(*chosen) == which[i]) return static_cast<int>(i);
                  return 0;
                },
                [this, which](int v) {
                  if (v < 0 || v >= static_cast<int>(which.size())) return;
                  auto call = tone_select_->make_call();
                  call.set_index(which[v]);
                  call.perform();
                  if (!ringing_) sounds_.play(tones_[which[v]]);   // hear it once
                });
  }
  if (volume_ != nullptr)
    page.number(text("set_volume"), 0, 100, 5, "%", [this] { return std::isnan(volume_->state) ? 70 : static_cast<int>(volume_->state); },
                [this](int v) { auto call = volume_->make_call(); call.set_value(v); call.perform(); });
#endif
  page.action(text("set_test"), "\U000F009E", [this] { ringing_ ? stop() : ring_now(); }, nullptr,
              [this]() -> std::string { return ringing_ ? text("testing") : ""; })
      .active([this] { return ringing_; });
  return true;
}

}  // namespace esphome::alarm_clock
