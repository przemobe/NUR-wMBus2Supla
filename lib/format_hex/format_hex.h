#pragma once

#include <string>
#include <vector>

std::string format_hex(const uint8_t *data, size_t length);
std::string format_hex(const std::vector<uint8_t> &data);
std::string format_hex_pretty(const uint8_t *data, size_t length);
std::string format_hex_pretty(const std::vector<uint8_t> &data);
std::string format_hex_pretty(const uint16_t *data, size_t length);
std::string format_hex_pretty(const std::vector<uint16_t> &data);
