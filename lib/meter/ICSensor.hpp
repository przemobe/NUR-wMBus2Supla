/*
 * SPDX-FileCopyrightText: 2026 Przemyslaw Bereski
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <supla/sensor/virtual_impulse_counter.h>
#include <string>

class ICSensor : public Supla::Sensor::VirtualImpulseCounter
{
public:
    ICSensor(const uint32_t chDefaultFunction, const uint32_t impulsesPerUnit, const std::string &meterType,
        const std::string &meterId, const uint8_t subDeviceId)
    {
        channel.setDefaultFunction(chDefaultFunction);
        channel.setInitialCaption((meterType + std::string(" ") + meterId).c_str());
        channel.setSubDeviceId(subDeviceId);

        defaultImpulsesPerUnit = impulsesPerUnit;
    }

    void update(const double valueIn, const uint8_t signalStrength = 255)
    {
        counter = static_cast<uint64_t>(valueIn * defaultImpulsesPerUnit);

        channel.setNewValue(counter);
        channel.setBridgeSignalStrength(signalStrength);
    }
};
