import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import text_sensor
from esphome.const import CONF_DISPLAY, CONF_STATUS, ENTITY_CATEGORY_DIAGNOSTIC

from . import CONF_ALZA_ET1_ID, AlzaET1Component

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(CONF_ALZA_ET1_ID): cv.use_id(AlzaET1Component),
        # what the 7 segment display of the panel shows, e.g. "76.5" or "---"
        cv.Optional(CONF_DISPLAY): text_sensor.text_sensor_schema(
            icon="mdi:numeric", entity_category=ENTITY_CATEGORY_DIAGNOSTIC
        ),
        # result of the last action started from Home Assistant
        cv.Optional(CONF_STATUS): text_sensor.text_sensor_schema(
            icon="mdi:information-outline", entity_category=ENTITY_CATEGORY_DIAGNOSTIC
        ),
    }
)


async def to_code(config):
    parent = await cg.get_variable(config[CONF_ALZA_ET1_ID])
    if CONF_DISPLAY in config:
        sens = await text_sensor.new_text_sensor(config[CONF_DISPLAY])
        cg.add(parent.set_display_sensor(sens))
    if CONF_STATUS in config:
        sens = await text_sensor.new_text_sensor(config[CONF_STATUS])
        cg.add(parent.set_status_sensor(sens))
