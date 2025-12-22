#include "mcz_rf_driver.h"
#include "esphome.h"

namespace esphome {
namespace mcz_rf_driver {

#define poly 0x1021               /* crc-ccitt mask */
#define CRC_initial_xmodem 0x0000 /* crc-ccitt initial value for xmodem */
#define CRC_initial_CCITT 0xFFFF  /* crc-ccitt initial value for standard */

// in microseconds
/*************** Temps théoriques *********************/
// #define HALF_BIT        416  /* 833 us/2 */
// #define INTER_TRAME     3702 /* 3,702 ms */
// #define DEBUT_COMMANDE  100000 /* 100ms */

/************ Temps issues mesure télécommande MCZ ****/
#define HALF_BIT 414          /* 829 us/2 */
#define INTER_TRAME 3712      /* 3,712 ms */
#define DEBUT_COMMANDE 103000 /* 100ms */

// Déclaration du verrou (Spinlock) pour la section critique real time
static portMUX_TYPE my_spinlock = portMUX_INITIALIZER_UNLOCKED;

static const char *const TAG = "mcz.rftransmitter";

void MCZRFTransmitter::setup() {
  pinMode(this->pin_, OUTPUT);
  digitalWrite(this->pin_, LOW);
  ESP_LOGD(TAG, "Setup RF complet sur le pin %d", this->pin_);
}

void MCZRFTransmitter::send_command(std::string identifier, int modes, int user,
                                    int power, int fan1, int fan2) {
  ESP_LOGI(TAG, "send_command -> ID:%s, Mode:%d, User:%d, Pwr:%d, F1:%d, F2:%d",
           identifier.c_str(), modes, user, power, fan1, fan2);

  struct s_Octet octets =
      Convert2Databytes(identifier, modes, user, power, fan1, fan2);
  Calcul_Crc(&octets);

  struct s_Packet packet = encapsule(&octets);

  manchester_send_trame(&packet, 5);

  digitalWrite(this->pin_, LOW); // Toujours finir LOW
  ESP_LOGI(TAG, "Fin transmission");
}

void MCZRFTransmitter::update_good_crc(unsigned short ch) {
  unsigned short i, v, xor_flag;

  /*
  Align test bit with leftmost bit of the message byte.
  */
  v = 0x80;

  for (i = 0; i < 8; i++) {
    if (this->good_crc & 0x8000) {
      xor_flag = 1;
    } else {
      xor_flag = 0;
    }
    this->good_crc = this->good_crc << 1;

    if (ch & v) {
      /*
      Append next bit of message to end of CRC if it is not zero.
      The zero bit placed there by the shift above need not be
      changed if the next bit of the message is zero.
      */
      this->good_crc = this->good_crc + 1;
    }

    if (xor_flag) {
      this->good_crc = this->good_crc ^ poly;
    }

    /*
    Align test bit with next bit of the message byte.
    */
    v = v >> 1;
  }
}
void MCZRFTransmitter::augment_message_for_good_crc() {
  unsigned short i, xor_flag;

  for (i = 0; i < 16; i++) {
    if (this->good_crc & 0x8000) {
      xor_flag = 1;
    } else {
      xor_flag = 0;
    }
    this->good_crc = this->good_crc << 1;

    if (xor_flag) {
      this->good_crc = this->good_crc ^ poly;
    }
  }
}
void MCZRFTransmitter::update_bad_crc(unsigned short ch) {
  /* based on code found at
  http://www.programmingparadise.com/utility/crc.html
  */

  unsigned short i, xor_flag;

  /*
  Why are they shifting this byte left by 8 bits??
  How do the low bits of the poly ever see it?
  */
  ch <<= 8;

  for (i = 0; i < 8; i++) {
    if ((this->bad_crc ^ ch) & 0x8000) {
      xor_flag = 1;
    } else {
      xor_flag = 0;
    }
    this->bad_crc = this->bad_crc << 1;
    if (xor_flag) {
      this->bad_crc = this->bad_crc ^ poly;
    }
    ch = ch << 1;
  }
}

s_Octet MCZRFTransmitter::Convert2Databytes(std::string identifier, int modes,
                                            int user, int power, int fan1,
                                            int fan2) {
  struct s_Octet octet = {0};

  int Id = strtol(identifier.c_str(), NULL, 10);

  octet.O_MSB_Id = ((Id & 0xFF0000) >> 16) & 0xFF;
  octet.O_ISB_Id = ((Id & 0xFF00) >> 8) & 0xFF;
  octet.O_LSB_Id = (Id & 0xFF);
  octet.O_Parameter1 = (fan1 << 5 | power << 2 | modes) & 0xFF;
  octet.O_Parameter2 = (user << 6 | fan2 << 3) & 0xFF;

  return octet;
}

void MCZRFTransmitter::Calcul_Crc(struct s_Octet *oct) {
  unsigned short i;
  unsigned short data[6];

  data[0] = oct->O_MSB_Id;
  data[1] = oct->O_ISB_Id;
  data[2] = oct->O_LSB_Id;
  data[3] = oct->O_Parameter1;
  data[4] = oct->O_Parameter2;
  this->good_crc = CRC_initial_xmodem;
  this->bad_crc = 0xffff;
  i = 0;
  this->text_length = 0;
  for (i = 0; i < 5; i++) {
    this->update_good_crc(data[i]);
    this->update_bad_crc(data[i]);
    this->text_length++;
  }
  this->augment_message_for_good_crc();

  ESP_LOGD(TAG, "good_CRC = %04X  Bad_CRC = %04X  Length = %u", good_crc,
           bad_crc, text_length, data);

  oct->O_MSB_CRC = (this->good_crc & 0xFF00) >> 8;
  oct->O_LSB_CRC = this->good_crc & 0xFF;
}

int MCZRFTransmitter::parite_paire(
    unsigned short nombre) { // retourne 0 si paire, 1 si impaire
  unsigned int ret = 0;

  while (nombre) {
    ret ^= nombre & 1;
    nombre >>= 1;
  }
  return ret;
}

s_Packet MCZRFTransmitter::encapsule(struct s_Octet *oct) {
  struct s_Packet packet = {0};

  unsigned short i, par;
  unsigned short data[7];
  unsigned short first = 1;
  int inter;

  data[0] = oct->O_MSB_Id;
  data[1] = oct->O_ISB_Id;
  data[2] = oct->O_LSB_Id;
  data[3] = oct->O_Parameter1;
  data[4] = oct->O_Parameter2;
  data[5] = oct->O_MSB_CRC;
  data[6] = oct->O_LSB_CRC;
  for (i = 0; i < 7; i++) {
    if (first == 1) {
      inter = ((data[i] << 1) | 0x1) & 0x1FF;
      par = this->parite_paire(inter);
      packet.tabPacket[i] =
          ((0x1 << 11) | (inter << 2) | (par << 1) | 0x1) & 0xFFF;
      first = 0;
    } else {
      inter = ((data[i] << 1) | 0x0) & 0x1FF;
      par = this->parite_paire(inter);
      packet.tabPacket[i] =
          ((0x1 << 11) | (inter << 2) | (par << 1) | 0x1) & 0xFFF;
    }
  }
  return packet;
}

void IRAM_ATTR MCZRFTransmitter::manchester_send(uint16_t t) {
  int mask = 0x800;
  this->manchester_send_bit(0); /* bit de preambule */
  ets_delay_us(HALF_BIT);
  for (int i = 0; i < 12; ++i) {
    int bit = !!(t & mask);
    this->manchester_send_bit(bit);
    mask >>= 1;
  }
}

void IRAM_ATTR MCZRFTransmitter::manchester_send_bit(int8_t b) {
  if (b) {
    digitalWrite(this->pin_, HIGH);
    ets_delay_us(HALF_BIT);
    digitalWrite(this->pin_, LOW);
    ets_delay_us(HALF_BIT);
  } else {
    digitalWrite(this->pin_, LOW);
    ets_delay_us(HALF_BIT);
    digitalWrite(this->pin_, HIGH);
    ets_delay_us(HALF_BIT);
  }
}

void MCZRFTransmitter::manchester_send_trame(struct s_Packet *Pack,
                                             int repeat) {

  ESP_LOGD(TAG, "manchester_send:%x %x %x %x %x %x %x", Pack->tabPacket[0],
           Pack->tabPacket[1], Pack->tabPacket[2], Pack->tabPacket[3],
           Pack->tabPacket[4], Pack->tabPacket[5], Pack->tabPacket[6]);

  int i, lenght;

  lenght = repeat;
  digitalWrite(this->pin_, HIGH);
  delayMicroseconds(DEBUT_COMMANDE);
  while (repeat > 0) {
    // --- DÉBUT DE LA ZONE TEMPS RÉEL ---
    // On désactive les interruptions et on prend le contrôle total du CPU
    portENTER_CRITICAL(&my_spinlock);
    for (i = 0; i < 7; i++) {
      this->manchester_send(Pack->tabPacket[i]);
    }
    // On rend la main au système
    portEXIT_CRITICAL(&my_spinlock);
    // --- FIN DE LA ZONE TEMPS RÉEL ---
    delayMicroseconds(INTER_TRAME);
    repeat--;
  }
}

} // namespace mcz_rf_driver
} // namespace esphome
