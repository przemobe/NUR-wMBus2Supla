#pragma once

#include <stdint.h>
#include <vector>
#include <algorithm>

namespace esphome {
namespace wmbus {

typedef struct WMbusData {
  uint16_t length;
  uint8_t lengthField;
  uint8_t data[500];
  char mode;
  char block;

  void init() {
    std::fill(std::begin(data), std::end(data), 0);
    length = 0;
    lengthField = 0;
    mode = 'X';
    block = 'X';
  }
} WMbusData;

typedef struct WMbusFrame {
  std::vector<unsigned char> frame{};
  char mode;
  char block;
  int8_t rssi;
  uint8_t lqi;
} WMbusFrame;

} // namespace wmbus
} // namespace esphome
