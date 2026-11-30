import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import sensor
from esphome.const import (
    CONF_HEIGHT,
    DEVICE_CLASS_DISTANCE,
    STATE_CLASS_MEASUREMENT,
    UNIT_CENTIMETER,
)

from . import CONF_ALZA_ET1_ID, AlzaET1Component

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(CONF_ALZA_ET1_ID): cv.use_id(AlzaET1Component),
        cv.Required(CONF_HEIGHT): sensor.sensor_schema(
            unit_of_measurement=UNIT_CENTIMETER,
            accuracy_decimals=1,
            device_class=DEVICE_CLASS_DISTANCE,
            state_class=STATE_CLASS_MEASUREMENT,
            icon="mdi:human-male-height-variant",
        ),
    }
)


async def to_code(config):
    parent = await cg.get_variable(config[CONF_ALZA_ET1_ID])
    sens = await sensor.new_sensor(config[CONF_HEIGHT])
    cg.add(parent.set_height_sensor(sens))
