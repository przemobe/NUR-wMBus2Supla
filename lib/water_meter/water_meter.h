#pragma once

#include <Arduino.h>
#include <supla/channel_element.h>
#include <optional>

namespace Supla
{
namespace Sensor
{
class WaterMeter : public ChannelElement
{
public:
    WaterMeter(const uint32_t chType, const uint32_t chDefaultFunction, uint32_t impulsesPerUnitIn, const char *unitStrIn,
        const std::string &meterType, const std::string &meterId, const uint8_t subDeviceId)
    {
        channel.setType(chType);
        channel.setDefaultFunction(chDefaultFunction);
        channel.setInitialCaption((meterType + std::string(" ") + meterId).c_str());
        channel.setSubDeviceId(subDeviceId);

        lastReadTime = 0;
        value.reset();
        signalStrength = 255;
        impulsesPerUnit = impulsesPerUnitIn;
        strncpy(customUnit, unitStrIn, sizeof(customUnit) - 1);
        customUnit[sizeof(customUnit) - 1] = 0;
    }

    void iterateAlways() override
    {
        const unsigned long currentTime = millis();
        if (currentTime - lastReadTime > 10000)
        {
            lastReadTime = currentTime;
            if (value.has_value())
            {
                channel.setNewValue(value.value());
                channel.setBridgeSignalStrength(signalStrength);
                value.reset();
            }
        }
    }

    void update(const double valueIn, const uint8_t signalStrengthIn = 255)
    {
        value = static_cast<uint64_t>(valueIn * impulsesPerUnit);
        signalStrength = signalStrengthIn;
    }

    void fillChannelConfig(void *channelConfig, int *size, uint8_t configType) override
    {
        if (size && channelConfig)
        {
            if (configType != SUPLA_CONFIG_TYPE_DEFAULT)
            {
                *size = 0;
                return;
            }
            // init default impulse counter config
            *size = sizeof(TChannelConfig_ImpulseCounter);
            TChannelConfig_ImpulseCounter *config = reinterpret_cast<TChannelConfig_ImpulseCounter *>(channelConfig);
            memset(config, 0, sizeof(TChannelConfig_ImpulseCounter));

            config->ImpulsesPerUnit = impulsesPerUnit;

            strncpy(config->CustomUnit, customUnit, sizeof(config->CustomUnit) - 1);
        }
    }

protected:
    unsigned long lastReadTime;
    std::optional<uint64_t> value;
    uint8_t signalStrength;
    uint32_t impulsesPerUnit;
    char customUnit[9];  // UTF8 including the terminating null byte ('\0')
};

};  // namespace Sensor
};  // namespace Supla
