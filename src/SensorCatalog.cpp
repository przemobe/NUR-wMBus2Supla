/*
 * SPDX-FileCopyrightText: 2026 Przemyslaw Bereski
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "SensorCatalog.hpp"

#include <supla-common/proto.h>

static const Name2SensorInfoMap gAllMeterSensorsInfo{
    {"total_water_m3", {1000, "m3", SUPLA_CHANNELFNC_IC_WATER_METER}},
    {"last_month_total_water_m3", {1000, "m3", SUPLA_CHANNELFNC_IC_WATER_METER}},
    {"current_month_total_water_l", {1, "l", SUPLA_CHANNELFNC_IC_WATER_METER}},
    {"total_energy_consumption_kwh", {1000, "kWh", SUPLA_CHANNELFNC_IC_ELECTRICITY_METER}},
    // "current_power_consumption_kw",
    {"total_energy_production_kwh", {1000, "kWh", SUPLA_CHANNELFNC_IC_ELECTRICITY_METER}},
    // "current_power_production_kw",
    {"current_hca", {1, "HCA", SUPLA_CHANNELFNC_IC_HEAT_METER}},
    {"previous_hca", {1, "HCA", SUPLA_CHANNELFNC_IC_HEAT_METER}},
    // "temp_room_avg_c",
    {"total_heating_kwh", {1000, "kWh", SUPLA_CHANNELFNC_IC_HEAT_METER}},
    {"total_heating_gj", {1000, "GJ", SUPLA_CHANNELFNC_IC_HEAT_METER}},
    {"current_heating_kwh", {1000, "kWh", SUPLA_CHANNELFNC_IC_HEAT_METER}},
    {"previous_heating_kwh", {1000, "kWh", SUPLA_CHANNELFNC_IC_HEAT_METER}},
    {"total_gas_m3", {1000, "m3", SUPLA_CHANNELFNC_IC_GAS_METER}},
    // "flow_temperature_c",
    // "return_temperature_c",
    // "voltage_at_phase_1_v",
    // "voltage_at_phase_2_v",
    // "voltage_at_phase_3_v",
    // "transmit_period_s",
    // "remaining_battery_life_y",
    // "current_alarms",
    // "previous_alarms",
};

const Name2SensorInfoMap &getAllMeterSensorsInfo() { return gAllMeterSensorsInfo; }

std::vector<std::string> getAllMeterSensorStr()
{
    std::vector<std::string> sensorNames;
    sensorNames.reserve(gAllMeterSensorsInfo.size());
    for (const Name2SensorInfoMap::value_type &kv : gAllMeterSensorsInfo)
    {
        sensorNames.emplace_back(kv.first);
    }
    return sensorNames;
}
