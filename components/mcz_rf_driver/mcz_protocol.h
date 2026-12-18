#pragma once

// Encodage du protocole RF 433 MHz des poêles MCZ.
//
// Ce fichier ne dépend d'aucun en-tête ESPHome : il peut être compilé et testé
// sur un PC (voir tests/test_protocol.cpp).

#include <cstddef>
#include <cstdint>
#include <vector>

namespace esphome {
namespace mcz_rf_driver {

/// Paramètres d'une commande, tels qu'envoyés par la télécommande d'origine.
struct MczCommand {
  uint32_t remote_id;  ///< Identifiant de la télécommande (24 bits)
  int mode;            ///< 0 OFF | 1 ON | 2 AUTO | 3 ECO
  int user;            ///< 0 à 3 (2 par défaut)
  int power;           ///< Puissance de chauffe, 1 à 5
  int fan1;            ///< Ventilateur 1 : 0 à 5, 6 = auto
  int fan2;            ///< Ventilateur 2 : 0 à 5, 6 = auto, 7 = absent
};

namespace protocol {

// Timings mesurés sur la télécommande MCZ (théorie : 416 µs / 3,702 ms / 100 ms).
static constexpr int32_t HALF_BIT_US = 414;      // demi-période d'un bit Manchester (829 µs / 2)
static constexpr int32_t INTER_FRAME_US = 3712;  // silence entre deux trames
static constexpr int32_t START_US = 103000;      // porteuse émise avant la première trame

static constexpr size_t FRAME_BYTES = 7;    // 3 octets ID + 2 octets paramètres + 2 octets CRC
static constexpr uint8_t DEFAULT_REPEAT = 5;

static constexpr uint32_t REMOTE_ID_MAX = 0xFFFFFF;
static constexpr int MODE_MAX = 3;
static constexpr int USER_MAX = 3;
static constexpr int POWER_MIN = 1;
static constexpr int POWER_MAX = 5;
static constexpr int FAN1_MAX = 6;
static constexpr int FAN2_MAX = 7;

/// CRC-16/XMODEM (polynôme 0x1021, valeur initiale 0x0000).
uint16_t crc16_xmodem(const uint8_t *data, size_t len);

/// Renvoie nullptr si la commande est valide, sinon un message décrivant l'erreur.
const char *validate(const MczCommand &cmd);

/// Construit les 7 octets de la trame (CRC compris). La commande doit être valide.
void build_frame(const MczCommand &cmd, uint8_t out[FRAME_BYTES]);

/// Encapsule un octet dans un mot de 12 bits :
/// start(1) | octet (8 bits, MSB en premier) | début de trame | parité | stop(1)
uint16_t encapsulate(uint8_t byte, bool first);

/// Produit la séquence complète à émettre, au format RemoteTransmitData d'ESPHome :
/// durées en µs, positives = niveau haut (porteuse), négatives = niveau bas.
/// Contient la porteuse initiale puis `repeat` trames séparées par INTER_FRAME_US.
std::vector<int32_t> encode(const MczCommand &cmd, uint8_t repeat = DEFAULT_REPEAT);

}  // namespace protocol
}  // namespace mcz_rf_driver
}  // namespace esphome
