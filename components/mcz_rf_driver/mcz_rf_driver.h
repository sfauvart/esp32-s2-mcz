#pragma once

#include <string>

#include "esphome/components/remote_base/remote_base.h"
#include "esphome/core/component.h"
#include "mcz_protocol.h"

namespace esphome {
namespace mcz_rf_driver {

/// Envoie des commandes MCZ via un `remote_transmitter` (périphérique RMT).
///
/// Le timing du signal est généré par le matériel : le CPU, les interruptions
/// et le WiFi restent disponibles pendant l'émission.
class MCZRFTransmitter : public Component {
 public:
  void set_transmitter(remote_base::RemoteTransmitterBase *transmitter) { this->transmitter_ = transmitter; }
  void set_repeat(uint8_t repeat) { this->repeat_ = repeat; }

  void dump_config() override;
  float get_setup_priority() const override { return setup_priority::DATA; }

  /// Identifiant sous forme de texte (tel que saisi dans Home Assistant).
  /// Renvoie false si un paramètre est invalide (rien n'est émis).
  bool send_command(const std::string &identifier, int mode, int user, int power, int fan1, int fan2);
  bool send_command(uint32_t remote_id, int mode, int user, int power, int fan1, int fan2);
  bool send_command(const MczCommand &cmd);

 protected:
  remote_base::RemoteTransmitterBase *transmitter_{nullptr};
  uint8_t repeat_{protocol::DEFAULT_REPEAT};
};

}  // namespace mcz_rf_driver
}  // namespace esphome
