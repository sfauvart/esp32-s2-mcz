import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.const import CONF_ID, CONF_PIN

# Définition des namespaces correspondant au C++
mcz_rf_ns = cg.esphome_ns.namespace("mcz_rf_driver")
MCZRFTransmitter = mcz_rf_ns.class_("MCZRFTransmitter", cg.Component)

# Schéma de configuration YAML
CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(): cv.declare_id(MCZRFTransmitter),
        cv.Required(CONF_PIN): cv.int_,  # On demande un entier pour le PIN
    }
).extend(cv.COMPONENT_SCHEMA)


async def to_code(config):
    # Création de l'objet C++ : new MCZRFTransmitter(pin)
    var = cg.new_Pvariable(config[CONF_ID], config[CONF_PIN])
    # Enregistrement du composant pour qu'il ait accès à setup() / loop()
    await cg.register_component(var, config)
