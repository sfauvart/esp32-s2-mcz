// Tests de l'encodage du protocole MCZ, exécutables sur PC (sans ESPHome) :
//
//   g++ -std=c++17 -Wall -Wextra -I components/mcz_rf_driver tests/test_protocol.cpp
//       components/mcz_rf_driver/mcz_protocol.cpp -o /tmp/test_mcz && /tmp/test_mcz
//
// Les trames de référence ont été produites par la première version du driver
// (émission logicielle), validée sur un poêle MCZ Ego 2.0 Air.

#include <cstdio>
#include <cstdlib>

#include "mcz_protocol.h"

using namespace esphome::mcz_rf_driver;

static int failures = 0;

#define CHECK(cond) \
  do { \
    if (!(cond)) { \
      std::printf("ÉCHEC %s:%d : %s\n", __FILE__, __LINE__, #cond); \
      failures++; \
    } \
  } while (0)

static void test_crc() {
  // Valeur de contrôle standard du CRC-16/XMODEM
  const uint8_t check[] = {'1', '2', '3', '4', '5', '6', '7', '8', '9'};
  CHECK(protocol::crc16_xmodem(check, sizeof(check)) == 0x31C3);
}

static void test_reference_frames() {
  struct Case {
    MczCommand cmd;
    uint16_t words[protocol::FRAME_BYTES];
  };
  const Case cases[] = {
      {{9977346, 0, 2, 1, 0, 7}, {0xCC5, 0x9F3, 0x813, 0x823, 0xDC1, 0x971, 0xB19}},
      {{9977346, 1, 2, 5, 6, 7}, {0xCC5, 0x9F3, 0x813, 0xEAB, 0xDC1, 0x843, 0xBAB}},
  };
  for (const auto &c : cases) {
    uint8_t frame[protocol::FRAME_BYTES];
    protocol::build_frame(c.cmd, frame);
    for (size_t i = 0; i < protocol::FRAME_BYTES; i++)
      CHECK(protocol::encapsulate(frame[i], i == 0) == c.words[i]);
  }
}

static void test_validation() {
  const MczCommand ok{9977346, 1, 2, 3, 6, 7};
  CHECK(protocol::validate(ok) == nullptr);

  MczCommand c = ok;
  c.remote_id = 0x1000000;
  CHECK(protocol::validate(c) != nullptr);
  c = ok;
  c.mode = 4;
  CHECK(protocol::validate(c) != nullptr);
  c = ok;
  c.power = 0;
  CHECK(protocol::validate(c) != nullptr);
  c = ok;
  c.power = 6;
  CHECK(protocol::validate(c) != nullptr);
  c = ok;
  c.fan1 = 7;
  CHECK(protocol::validate(c) != nullptr);
  c = ok;
  c.fan2 = -1;
  CHECK(protocol::validate(c) != nullptr);
}

static void test_timings() {
  const auto timings = protocol::encode({9977346, 1, 2, 5, 6, 7}, 5);
  CHECK(!timings.empty());
  CHECK(timings.front() == protocol::START_US);
  CHECK(timings.back() < 0);  // termine au niveau bas

  long total = 0;
  for (size_t i = 0; i < timings.size(); i++) {
    CHECK(timings[i] != 0);
    if (i > 0)
      CHECK((timings[i] > 0) != (timings[i - 1] > 0));  // niveaux alternés
    total += std::labs(timings[i]);
  }
  // Porteuse initiale + 5 × (7 mots × 27 demi-bits + silence inter-trame)
  const long expected = protocol::START_US +
                        5L * (protocol::FRAME_BYTES * 27 * protocol::HALF_BIT_US + protocol::INTER_FRAME_US);
  CHECK(total == expected);
}

int main() {
  test_crc();
  test_reference_frames();
  test_validation();
  test_timings();
  if (failures == 0)
    std::printf("OK : tous les tests passent\n");
  return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
