/*
 * SPDX-FileCopyrightText: 2026 Przemyslaw Bereski
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <map>
#include <string>
#include <vector>
#include <string.h>
#include <stdint.h>

struct SensorInfo
{
    uint32_t impulsesPerUnit;
    const char *customUnit;
    uint32_t chDefaultFunction;
};

struct CStrCmp
{
    bool operator()(const char *lhs, const char *rhs) const { return (lhs && rhs && (0 > strcmp(lhs, rhs))); }
};

typedef std::map<const char *, SensorInfo, CStrCmp> Name2SensorInfoMap;

const Name2SensorInfoMap &getAllMeterSensorsInfo();
std::vector<std::string> getAllMeterSensorStr();
