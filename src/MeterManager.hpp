/*
 * SPDX-FileCopyrightText: 2026 Przemyslaw Bereski
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <map>
#include <string>
#include <stdint.h>

#include "meter.hpp"

namespace Supla
{
class Config;
}

Meter *findMeter(const uint32_t meter_id);
void addMeterFromConfig(const uint8_t subDevId, Supla::Config *cfg);
