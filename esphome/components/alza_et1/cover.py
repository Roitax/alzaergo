import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import cover

from . import CONF_ALZA_ET1_ID, AlzaET1Component, alza_et1_ns

CONF_MIN_HEIGHT = "min_height"
CONF_MAX_HEIGHT = "max_height"

AlzaET1Cover = alza_et1_ns.class_("AlzaET1Cover", cover.Cover, cg.Component)


def _validate(config):
    if config[CONF_MIN_HEIGHT] >= config[CONF_MAX_HEIGHT]:
        raise cv.Invalid("min_height must be lower than max_height")
    return config


CONFIG_SCHEMA = cv.All(
    cover.cover_schema(AlzaET1Cover, icon="mdi:desk")
    .extend(
        {
            cv.GenerateID(CONF_ALZA_ET1_ID): cv.use_id(AlzaET1Component),
            # heights in cm, must match the limits S-1 / S-2 of the desk
            cv.Optional(CONF_MIN_HEIGHT, default=62.0): cv.float_range(min=50, max=140),
            cv.Optional(CONF_MAX_HEIGHT, default=128.0): cv.float_range(min=50, max=140),
        }
    )
    .extend(cv.COMPONENT_SCHEMA),
    _validate,
)


async def to_code(config):
    var = await cover.new_cover(config)
    await cg.register_component(var, config)
    cg.add(var.set_parent(await cg.get_variable(config[CONF_ALZA_ET1_ID])))
    cg.add(var.set_min_height(config[CONF_MIN_HEIGHT]))
    cg.add(var.set_max_height(config[CONF_MAX_HEIGHT]))
