/*
 * SPDX-FileCopyrightText: 2026 Przemyslaw Bereski
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "MeterManager.hpp"

#include <Arduino.h>
#include <sstream>

#include <supla/storage/config.h>

#include "SensorCatalog.hpp"
#include "DriverRegistry.hpp"
#include <ICSensor.hpp>

static std::map<uint32_t, Meter *> gMetersMap{};

Meter *findMeter(const uint32_t meter_id)
{
    std::map<uint32_t, Meter *>::iterator metersIt = gMetersMap.find(meter_id);
    return (gMetersMap.end() == metersIt) ? nullptr : metersIt->second;
}

void addMeterFromConfig(const uint8_t subDevId, Supla::Config *cfg)
{
    if (!cfg)
    {
        return;
    }

    std::string meterEna = "meter_enabled_" + std::to_string(subDevId);
    char meter_enabled[10] = {};
    cfg->getString(meterEna.c_str(), meter_enabled, 10);
    printf("setup %s | %s\n", meterEna.c_str(), meter_enabled);
    if (strcmp("on", meter_enabled) != 0)
    {
        return;
    }

    std::string meterId = "meter_id_" + std::to_string(subDevId);
    uint32_t meter_id = 0;
    cfg->getUInt32(meterId.c_str(), &meter_id);
    if (0 == meter_id)
    {
        return;
    }

    std::string meterType = "meter_type_" + std::to_string(subDevId);
    char meter_type[30] = {};
    cfg->getString(meterType.c_str(), meter_type, 30);
    std::string meterSens = "meter_sensor_" + std::to_string(subDevId);
    char meter_sensor[50] = {};
    cfg->getString(meterSens.c_str(), meter_sensor, 30);
    std::string meterKey = "meter_key_" + std::to_string(subDevId);
    char meter_key[33] = {};
    cfg->getString(meterKey.c_str(), meter_key, 33);
    std::ostringstream ss;
    ss << "0x" << std::hex << meter_id;
    std::string str_meter_id = ss.str();
    printf("  setup mamy miernik: %d [0x%08X] %s | %s | %s | %s\n", meter_id, meter_id, str_meter_id.c_str(), meter_type,
        meter_sensor, meter_key);

    Name2SensorInfoMap::const_iterator infoIt = getAllMeterSensorsInfo().find(meter_sensor);
    if (getAllMeterSensorsInfo().end() == infoIt)
    {
        printf("brak opisu dla typu danych='%s'!\n", meter_sensor);
        return;
    }

    const SensorInfo &info = infoIt->second;
    ICSensor *pSensor = new ICSensor(info.chDefaultFunction, info.impulsesPerUnit, meter_sensor, str_meter_id, subDevId);

    std::map<uint32_t, Meter *>::iterator metersIt = gMetersMap.find(meter_id);
    if (gMetersMap.end() == metersIt)
    {
        Driver *pDriver = getDriverByTypeName(meter_type);
        if (nullptr == pDriver)
        {
            printf("brak drivera dla ID [0x%08X] type [%s] w konfiguracji!\n", meter_id, meter_type);
        }
        metersIt = gMetersMap.insert({meter_id, new Meter(meter_id, pDriver, meter_key)}).first;
    }

    metersIt->second->add_sensor(meter_sensor, pSensor);
}
