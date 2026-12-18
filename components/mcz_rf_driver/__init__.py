import esphome.codegen as cg
from esphome.components import remote_transmitter
from esphome.components.remote_base import CONF_TRANSMITTER_ID
import esphome.config_validation as cv
from esphome.const import CONF_ID

DEPENDENCIES = ["remote_transmitter"]

CONF_REPEAT = "repeat"

mcz_rf_ns = cg.esphome_ns.namespace("mcz_rf_driver")
MCZRFTransmitter = mcz_rf_ns.class_("MCZRFTransmitter", cg.Component)

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(): cv.declare_id(MCZRFTransmitter),
        # Le remote_transmitter (RMT) qui émet le signal sur la broche du FS1000A
        cv.GenerateID(CONF_TRANSMITTER_ID): cv.use_id(
            remote_transmitter.RemoteTransmitterComponent
        ),
        # Nombre de trames émises par commande (5 comme la télécommande d'origine)
        cv.Optional(CONF_REPEAT, default=5): cv.int_range(min=1, max=20),
    }
).extend(cv.COMPONENT_SCHEMA)


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)

    transmitter = await cg.get_variable(config[CONF_TRANSMITTER_ID])
    cg.add(var.set_transmitter(transmitter))
    cg.add(var.set_repeat(config[CONF_REPEAT]))
