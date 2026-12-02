"""Alarm clock: two alarms set on the glass, a popup with Snooze and Stop when one goes off.

The alarms live in ESPHome entities of plugin.yaml (a time, a switch and a text of days for each), so they are kept on
the screen, and Home Assistant reads and sets the same values the card on the glass does. alarm_clock.cpp watches the
screen's clock, rings, and draws the tile, the card and the popup. register_plugin() takes the id, version, tile memory
and the screen's texts from the manifest and translations/ beside this folder.

On a screen with a speaker the part parts/sound.yaml hands it over as `speaker`, with its switch `sound_on`: an alarm
then rings with sounds/alarm.wav, built in by smart_display.sound() and played by the core's sound player.
"""
from pathlib import Path

import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import binary_sensor, datetime, number, select, smart_display, speaker, switch, text, text_sensor
from esphome.const import CONF_ID

DEPENDENCIES = ["smart_display", "binary_sensor", "datetime", "number", "select", "switch", "text", "text_sensor"]

CONF_RINGING = "ringing"
CONF_NEXT = "next"
CONF_SNOOZE = "snooze"
CONF_SNOOZE_MINUTES = "snooze_minutes"
CONF_RING_MINUTES = "ring_minutes"
CONF_WORKDAY_ENTITY = "workday_entity"
CONF_WORKDAY = "workday"
CONF_ALARMS = "alarms"
CONF_TIME = "time"
CONF_ENABLED = "enabled"
CONF_DAYS = "days"
CONF_SPEAKER = "speaker"
CONF_SOUND_ON = "sound_on"
ALARM = Path(__file__).parent / "sounds" / "alarm.wav"

alarm_clock_ns = cg.esphome_ns.namespace("alarm_clock")
AlarmClock = alarm_clock_ns.class_("AlarmClock", cg.Component)


def check_sound(config):
    if CONF_SPEAKER in config:
        smart_display.read_sound(ALARM)
    return config


ALARM_SCHEMA = cv.Schema(
    {
        cv.Required(CONF_TIME): cv.use_id(datetime.TimeEntity),
        cv.Required(CONF_ENABLED): cv.use_id(switch.Switch),
        cv.Required(CONF_DAYS): cv.use_id(text.Text),
        cv.Required(CONF_RINGING): cv.use_id(binary_sensor.BinarySensor),
        cv.Optional(CONF_WORKDAY): cv.use_id(select.Select),
        cv.Optional(CONF_NEXT): cv.use_id(text_sensor.TextSensor),
    }
)

CONFIG_SCHEMA = cv.All(
    cv.Schema(
        {
            cv.GenerateID(): cv.declare_id(AlarmClock),
            cv.Required(CONF_RINGING): cv.use_id(binary_sensor.BinarySensor),
            cv.Required(CONF_NEXT): cv.use_id(text_sensor.TextSensor),
            cv.Required(CONF_SNOOZE): cv.use_id(switch.Switch),
            cv.Required(CONF_SNOOZE_MINUTES): cv.use_id(number.Number),
            cv.Required(CONF_RING_MINUTES): cv.use_id(number.Number),
            cv.Optional(CONF_WORKDAY_ENTITY): cv.use_id(text.Text),
            cv.Required(CONF_ALARMS): cv.All(cv.ensure_list(ALARM_SCHEMA), cv.Length(min=2, max=2)),
            cv.Optional(CONF_SPEAKER): cv.use_id(speaker.Speaker),
            cv.Optional(CONF_SOUND_ON): cv.use_id(switch.Switch),
        }
    ).extend(cv.COMPONENT_SCHEMA),
    check_sound,
)


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    await smart_display.register_plugin(var, __file__)
    cg.add(var.set_ringing(await cg.get_variable(config[CONF_RINGING])))
    cg.add(var.set_next(await cg.get_variable(config[CONF_NEXT])))
    cg.add(var.set_snooze(await cg.get_variable(config[CONF_SNOOZE])))
    cg.add(var.set_snooze_minutes(await cg.get_variable(config[CONF_SNOOZE_MINUTES])))
    cg.add(var.set_ring_minutes(await cg.get_variable(config[CONF_RING_MINUTES])))
    if CONF_WORKDAY_ENTITY in config:
        cg.add(var.set_workday_entity(await cg.get_variable(config[CONF_WORKDAY_ENTITY])))
    for index, alarm in enumerate(config[CONF_ALARMS]):
        cg.add(
            var.set_alarm(
                index,
                await cg.get_variable(alarm[CONF_TIME]),
                await cg.get_variable(alarm[CONF_ENABLED]),
                await cg.get_variable(alarm[CONF_DAYS]),
                await cg.get_variable(alarm[CONF_RINGING]),
            )
        )
        if CONF_WORKDAY in alarm:
            cg.add(var.set_alarm_workday(index, await cg.get_variable(alarm[CONF_WORKDAY])))
        if CONF_NEXT in alarm:
            cg.add(var.set_alarm_next(index, await cg.get_variable(alarm[CONF_NEXT])))
    if CONF_SPEAKER in config:
        cg.add(var.set_speaker(await cg.get_variable(config[CONF_SPEAKER])))
        cg.add(var.set_sound(smart_display.sound(config[CONF_ID], "alarm", ALARM)))
        if CONF_SOUND_ON in config:
            cg.add(var.set_sound_on(await cg.get_variable(config[CONF_SOUND_ON])))
