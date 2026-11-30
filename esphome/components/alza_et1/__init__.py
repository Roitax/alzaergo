import esphome.codegen as cg
import esphome.config_validation as cv
from esphome import pins
from esphome.components import uart
from esphome.const import CONF_ID

DEPENDENCIES = ["uart"]
AUTO_LOAD = ["sensor", "text_sensor", "cover"]

CONF_ALZA_ET1_ID = "alza_et1_id"
CONF_BOX_UART_ID = "box_uart_id"
CONF_PANEL_UART_ID = "panel_uart_id"
CONF_KEY_PIN = "key_pin"
CONF_PANEL_KEY_PIN = "panel_key_pin"
CONF_MAX_MOVE_TIME = "max_move_time"

alza_et1_ns = cg.esphome_ns.namespace("alza_et1")
AlzaET1Component = alza_et1_ns.class_("AlzaET1Component", cg.Component)

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(): cv.declare_id(AlzaET1Component),
        # UART towards the control box (the desk itself)
        cv.Required(CONF_BOX_UART_ID): cv.use_id(uart.UARTComponent),
        # UART towards the original control panel (optional)
        cv.Optional(CONF_PANEL_UART_ID): cv.use_id(uart.UARTComponent),
        # KEY line towards the control box
        cv.Required(CONF_KEY_PIN): pins.gpio_output_pin_schema,
        # KEY line coming from the original control panel (optional)
        cv.Optional(CONF_PANEL_KEY_PIN): pins.gpio_input_pin_schema,
        cv.Optional(
            CONF_MAX_MOVE_TIME, default="90s"
        ): cv.positive_time_period_milliseconds,
    }
).extend(cv.COMPONENT_SCHEMA)


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    cg.add(var.set_box_uart(await cg.get_variable(config[CONF_BOX_UART_ID])))
    if CONF_PANEL_UART_ID in config:
        cg.add(var.set_panel_uart(await cg.get_variable(config[CONF_PANEL_UART_ID])))
    cg.add(var.set_key_pin(await cg.gpio_pin_expression(config[CONF_KEY_PIN])))
    if CONF_PANEL_KEY_PIN in config:
        cg.add(
            var.set_panel_key_pin(
                await cg.gpio_pin_expression(config[CONF_PANEL_KEY_PIN])
            )
        )
    cg.add(var.set_max_move_time(config[CONF_MAX_MOVE_TIME]))
