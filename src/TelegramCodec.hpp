/*
 * SPDX-FileCopyrightText: 2026 Przemyslaw Bereski
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <stdint.h>
#include <vector>

bool decrypt_telegram(std::vector<unsigned char> &telegram, std::vector<unsigned char> &key);
uint8_t rssi2signalStrength(int8_t rssiDbm);
