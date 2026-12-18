#include "mcz_rf_driver.h"

#include <cinttypes>

#include "esphome/core/log.h"

namespace esphome {
namespace mcz_rf_driver {

static const char *const TAG = "mcz_rf_driver";

/// Convertit un identifiant décimal ("9977346") en entier.
/// Refuse une chaîne vide, un caractère non numérique ou une valeur trop grande.
static bool parse_remote_id(const std::string &text, uint32_t *out) {
  if (text.empty() || text.size() > 8)
    return false;
  uint32_t value = 0;
  for (char c : text) {
    if (c < '0' || c > '9')
      return false;
    value = value * 10 + static_cast<uint32_t>(c - '0');
  }
  *out = value;
  return true;
}

void MCZRFTransmitter::dump_config() {
  ESP_LOGCONFIG(TAG, "MCZ RF transmitter:");
  ESP_LOGCONFIG(TAG, "  Répétitions: %u", this->repeat_);
  if (this->transmitter_ == nullptr)
    ESP_LOGE(TAG, "  Aucun remote_transmitter configuré !");
}

bool MCZRFTransmitter::send_command(const std::string &identifier, int mode, int user, int power, int fan1,
                                    int fan2) {
  uint32_t remote_id;
  if (!parse_remote_id(identifier, &remote_id)) {
    ESP_LOGE(TAG, "Identifiant de télécommande invalide: '%s'", identifier.c_str());
    return false;
  }
  return this->send_command(remote_id, mode, user, power, fan1, fan2);
}

bool MCZRFTransmitter::send_command(uint32_t remote_id, int mode, int user, int power, int fan1, int fan2) {
  return this->send_command(MczCommand{remote_id, mode, user, power, fan1, fan2});
}

bool MCZRFTransmitter::send_command(const MczCommand &cmd) {
  ESP_LOGI(TAG, "Commande -> ID:%" PRIu32 " Mode:%d User:%d Puissance:%d Fan1:%d Fan2:%d", cmd.remote_id, cmd.mode,
           cmd.user, cmd.power, cmd.fan1, cmd.fan2);

  if (const char *error = protocol::validate(cmd)) {
    ESP_LOGE(TAG, "Commande refusée: %s", error);
    return false;
  }
  if (this->transmitter_ == nullptr) {
    ESP_LOGE(TAG, "Aucun remote_transmitter configuré");
    return false;
  }

  uint8_t frame[protocol::FRAME_BYTES];
  protocol::build_frame(cmd, frame);
  ESP_LOGD(TAG, "Trame: %02X %02X %02X %02X %02X | CRC %02X%02X", frame[0], frame[1], frame[2], frame[3], frame[4],
           frame[5], frame[6]);

  auto call = this->transmitter_->transmit();
  call.get_data()->set_data(protocol::encode(cmd, this->repeat_));
  call.perform();
  return true;
}

}  // namespace mcz_rf_driver
}  // namespace esphome
