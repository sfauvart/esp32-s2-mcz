#include "mcz_protocol.h"

namespace esphome {
namespace mcz_rf_driver {
namespace protocol {

uint16_t crc16_xmodem(const uint8_t *data, size_t len) {
  uint16_t crc = 0x0000;
  for (size_t i = 0; i < len; i++) {
    crc ^= static_cast<uint16_t>(data[i]) << 8;
    for (int bit = 0; bit < 8; bit++) {
      crc = (crc & 0x8000) ? static_cast<uint16_t>((crc << 1) ^ 0x1021) : static_cast<uint16_t>(crc << 1);
    }
  }
  return crc;
}

const char *validate(const MczCommand &cmd) {
  if (cmd.remote_id == 0 || cmd.remote_id > REMOTE_ID_MAX)
    return "identifiant de télécommande hors plage (1 à 16777215)";
  if (cmd.mode < 0 || cmd.mode > MODE_MAX)
    return "mode hors plage (0 à 3)";
  if (cmd.user < 0 || cmd.user > USER_MAX)
    return "user hors plage (0 à 3)";
  if (cmd.power < POWER_MIN || cmd.power > POWER_MAX)
    return "puissance hors plage (1 à 5)";
  if (cmd.fan1 < 0 || cmd.fan1 > FAN1_MAX)
    return "ventilateur 1 hors plage (0 à 6)";
  if (cmd.fan2 < 0 || cmd.fan2 > FAN2_MAX)
    return "ventilateur 2 hors plage (0 à 7)";
  return nullptr;
}

void build_frame(const MczCommand &cmd, uint8_t out[FRAME_BYTES]) {
  out[0] = (cmd.remote_id >> 16) & 0xFF;
  out[1] = (cmd.remote_id >> 8) & 0xFF;
  out[2] = cmd.remote_id & 0xFF;
  // Octet 4 : fan1 (3 bits) | puissance (3 bits) | mode (2 bits)
  out[3] = ((cmd.fan1 & 0x07) << 5) | ((cmd.power & 0x07) << 2) | (cmd.mode & 0x03);
  // Octet 5 : user (2 bits) | fan2 (3 bits) | réservé (3 bits)
  out[4] = ((cmd.user & 0x03) << 6) | ((cmd.fan2 & 0x07) << 3);
  const uint16_t crc = crc16_xmodem(out, 5);
  out[5] = crc >> 8;
  out[6] = crc & 0xFF;
}

static uint8_t parity(uint16_t value) {
  uint8_t p = 0;
  while (value) {
    p ^= value & 1;
    value >>= 1;
  }
  return p;
}

uint16_t encapsulate(uint8_t byte, bool first) {
  const uint16_t inter = (static_cast<uint16_t>(byte) << 1) | (first ? 1 : 0);  // 9 bits
  return (1u << 11) | (inter << 2) | (parity(inter) << 1) | 1u;
}

namespace {

/// Ajoute un niveau en fusionnant avec le précédent s'il est identique
/// (moins de symboles RMT, signal strictement équivalent).
void append_level(std::vector<int32_t> &out, bool high, int32_t duration_us) {
  if (!out.empty() && (out.back() > 0) == high) {
    out.back() += high ? duration_us : -duration_us;
  } else {
    out.push_back(high ? duration_us : -duration_us);
  }
}

void append_manchester_bit(std::vector<int32_t> &out, bool bit) {
  // 1 : haut puis bas, 0 : bas puis haut
  append_level(out, bit, HALF_BIT_US);
  append_level(out, !bit, HALF_BIT_US);
}

}  // namespace

std::vector<int32_t> encode(const MczCommand &cmd, uint8_t repeat) {
  uint8_t frame[FRAME_BYTES];
  build_frame(cmd, frame);

  uint16_t words[FRAME_BYTES];
  for (size_t i = 0; i < FRAME_BYTES; i++)
    words[i] = encapsulate(frame[i], i == 0);

  std::vector<int32_t> out;
  out.reserve(1 + repeat * (FRAME_BYTES * 26 + 1));

  append_level(out, true, START_US);
  for (uint8_t r = 0; r < repeat; r++) {
    for (uint16_t word : words) {
      // Préambule de chaque mot : un bit 0 suivi d'un demi-bit haut supplémentaire
      append_manchester_bit(out, false);
      append_level(out, true, HALF_BIT_US);
      for (int bit = 11; bit >= 0; bit--)
        append_manchester_bit(out, (word >> bit) & 1);
    }
    append_level(out, false, INTER_FRAME_US);
  }
  return out;
}

}  // namespace protocol
}  // namespace mcz_rf_driver
}  // namespace esphome
