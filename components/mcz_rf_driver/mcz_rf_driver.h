#pragma once

#include "esphome.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <string>

namespace esphome {
namespace mcz_rf_driver {

struct s_Octet {
  short int O_MSB_Id;
  short int O_ISB_Id;
  short int O_LSB_Id;
  short int O_Parameter1;
  short int O_Parameter2;
  short int O_MSB_CRC;
  short int O_LSB_CRC;
};

struct s_Packet {
  short int *num_packet;
  int tabPacket[7];
};

class MCZRFTransmitter : public Component {
public:
  MCZRFTransmitter(int pin) { this->pin_ = pin; }

  void setup() override;
  void send_command(std::string identifier, int modes, int user, int power,
                    int fan1, int fan2);

protected:
  int pin_;
  unsigned short good_crc;
  unsigned short bad_crc;
  unsigned short text_length;

private:
  void update_good_crc(unsigned short ch);
  void augment_message_for_good_crc();
  void update_bad_crc(unsigned short ch);
  s_Octet Convert2Databytes(std::string identifier, int modes, int user,
                            int power, int fan1, int fan2);
  void Calcul_Crc(struct s_Octet *oct);
  int parite_paire(unsigned short nombre);
  s_Packet encapsule(struct s_Octet *oct);
  void IRAM_ATTR manchester_send(uint16_t t);
  void IRAM_ATTR manchester_send_bit(int8_t b);
  void manchester_send_trame(struct s_Packet *Pack, int repeat);
};

} // namespace mcz_rf_driver
} // namespace esphome
