#include "decode3of6.h"

namespace esphome {
namespace wmbus {

static const char *TAG = "3of6";

// Mapping from 6 bits to 4 bits. "3of6" coding used for Mode T
// 64-entry lookup table (index: 6-bit codeword, value: nibble or 0xFF on error).
// Valid codewords are the 16 patterns with exactly 3 bits set:
// 0x0B 0x0D 0x0E 0x13 0x16 0x19 0x1A 0x1C 0x23 0x25 0x26 0x29 0x2C 0x31 0x32 0x34
static constexpr uint8_t k3of6Lut[0x40] = {
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0x03, 0xFF, 0x01, 0x02, 0xFF,
    0xFF, 0xFF, 0xFF, 0x07, 0xFF, 0xFF, 0x00, 0xFF,
    0xFF, 0x05, 0x06, 0xFF, 0x04, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0x0B, 0xFF, 0x09, 0x0A, 0xFF,
    0xFF, 0x0F, 0xFF, 0xFF, 0x08, 0xFF, 0xFF, 0xFF,
    0xFF, 0x0D, 0x0E, 0xFF, 0x0C, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
};

uint8_t decode3of6(uint8_t t_byte) {
  return k3of6Lut[t_byte & 0x3F]; // 0xFF = Error
}

bool decode3OutOf6(uint8_t *t_encodedData, uint8_t *t_decodedData,
                   bool t_lastByte) {
  uint8_t data[4];

  if (t_lastByte) { // If last byte, ignore postamble sequence
    data[0] = 0x00;
    data[1] = 0x00;
  } else { // Perform decoding on the encoded data
    data[0] = k3of6Lut[*(t_encodedData + 2) & 0x3F];
    data[1] = k3of6Lut[((*(t_encodedData + 2) & 0xC0) >> 6) |
                       ((*(t_encodedData + 1) & 0x0F) << 2)];
  }

  data[2] = k3of6Lut[((*(t_encodedData + 1) & 0xF0) >> 4) |
                     ((*t_encodedData & 0x03) << 4)];
  data[3] = k3of6Lut[(*t_encodedData & 0xFC) >> 2];

  // Check for possible errors
  if ((data[0] == 0xFF) | (data[1] == 0xFF) | (data[2] == 0xFF) |
      (data[3] == 0xFF)) {
    return false;
  }

  // Prepare decoded output
  *t_decodedData = (data[3] << 4) | (data[2]);
  if (!t_lastByte) {
    *(t_decodedData + 1) = (data[1] << 4) | (data[0]);
  }
  return true;
}

bool decode3OutOf6(WMbusData *t_data, uint16_t packetSize) {
  // We can decode "in place"
  uint8_t *encodedData = t_data->data;
  uint8_t *decodedData = t_data->data;

  uint16_t bytesDecoded{0};
  uint16_t bytesRemaining{packetSize};

  // Decode packet
  while (bytesRemaining) {
    // If last byte
    if (bytesRemaining == 1) {
      if (!decode3OutOf6(encodedData, decodedData, true)) {
        ESP_LOGV(TAG, "Decode 3 out of 6 failed.");
        return false;
      }
      bytesRemaining -= 1;
      bytesDecoded += 1;
    } else {
      if (!decode3OutOf6(encodedData, decodedData)) {
        ESP_LOGV(TAG, "Decode 3 out of 6 failed.");
        return false;
      }
      bytesRemaining -= 2;
      bytesDecoded += 2;

      encodedData += 3;
      decodedData += 2;
    }
  }
  t_data->length = bytesDecoded;
  std::fill((std::begin(t_data->data) + t_data->length), std::end(t_data->data),
            0);
  ESP_LOGVV(TAG, "Decode 3 out of 6 OK.");
  return true;
}

} // namespace wmbus
} // namespace esphome