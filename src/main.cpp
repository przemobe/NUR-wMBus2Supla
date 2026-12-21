/*
 * SPDX-FileCopyrightText: 2026 Przemyslaw Bereski
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <Arduino.h>

#include <SuplaDevice.h>
#include <supla/control/action_trigger.h>
#include <supla/control/button.h>
#include <supla/device/register_device.h>
#include <supla/device/status_led.h>
#include <supla/device/supla_ca_cert.h>
#include <supla/events.h>
#include <supla/network/esp_web_server.h>
#include <supla/network/esp_wifi.h>
#include <supla/network/html/button_update.h>
#include <supla/network/html/device_info.h>
#include <supla/network/html/protocol_parameters.h>
#include <supla/network/html/status_led_parameters.h>
#include <supla/network/html/wifi_parameters.h>
#include <supla/storage/eeprom.h>
#include <supla/storage/littlefs_config.h>

// wMBus lib
#include <format_hex.h>
#include <meter.h>
#include <wmbus_parameters.h>

#include "DriverRegistry.hpp"
#include "MeterManager.hpp"
#include "SensorCatalog.hpp"
#include "TelegramCodec.hpp"
#include "WmBusSx1262.hpp"

#ifndef STATUS_LED_GPIO
#define STATUS_LED_GPIO 37
#endif
#ifndef BUTTON_CFG
#define BUTTON_CFG 0
#endif

void procFrame(std::vector<unsigned char> &frame, int8_t rssi);

SPIClass spi;
WmBusSx1262 wmb(spi, procFrame);

Supla::ESPWifi wifi;
Supla::LittleFsConfig configSupla(2048);
Supla::Control::Button cfgButton(BUTTON_CFG, true, true);
Supla::EspWebServer suplaServer;

void setup()
{
    Serial.begin(115200);

    delay(5000);

    Supla::Storage::Init();

    esp_log_level_set("*", ESP_LOG_INFO);

    printf("setup() - begin\n");

    spi.begin(RADIO_SCLK_PIN, RADIO_MISO_PIN, RADIO_MOSI_PIN);

    printf("setup() - spi.begin done\n");

    addDrivers();

    printf("setup() - addDrivers done\n");

    cfgButton.configureAsConfigButton(&SuplaDevice);
    new Supla::Device::StatusLed(STATUS_LED_GPIO, false);

    printf("setup() - Button & LED done\n");

    SuplaDevice.setName("wM-Bus SUPLA");
    // SuplaDevice.setSwVersion("25.02-0.0.1");

    SuplaDevice.setSuplaCACert(suplaCACert);
    SuplaDevice.setSupla3rdPartyCACert(supla3rdCACert);
    SuplaDevice.setInitialMode(Supla::InitialMode::StartInCfgMode);

    printf("setup() - SuplaDevice config done\n");

    // Init HTML
    new Supla::Html::DeviceInfo(&SuplaDevice);
    new Supla::Html::WifiParameters;
    new Supla::Html::ProtocolParameters;
    new Supla::Html::StatusLedParameters;
    new Supla::Html::ButtonUpdate(&suplaServer);
    new Supla::Html::WmbusParameters(getAllDriverTypeNames(), getAllMeterSensorStr());

    printf("setup() - Init HTML done\n");

    SuplaDevice.begin(28);

    printf("setup() - SuplaDevice.begin done\n");

    auto cfg = Supla::Storage::ConfigInstance();

    uint32_t first_config = 0;
    cfg->getUInt32("first_config", &first_config);
    if (first_config != 1441)
    {
        cfg->setUInt32("first_config", 1441);
    }

    printf("setup() - first_config(%u) check done\n", first_config);

    if (wmb.init())
    {
        printf("  RF chip initialization OK\n");
    }
    else
    {
        printf("  RF chip initialization failed\n");
    }

    printf("setup() - radio init done\n");

    for (uint8_t subDevId = 1; subDevId <= 8; subDevId++)
    {
        addMeterFromConfig(subDevId, cfg);
    }
    printf("setup() - end\n");
}

void procFrame(std::vector<unsigned char> &frame, int8_t rssi)
{
    std::string telegram = format_hex_pretty(frame);

    telegram.erase(std::remove(telegram.begin(), telegram.end(), '.'), telegram.end());

    const uint32_t meter_id =
        ((uint32_t)frame[7] << 24) | ((uint32_t)frame[6] << 16) | ((uint32_t)frame[5] << 8) | ((uint32_t)frame[4]);

    const uint16_t mField = (frame[2] | (frame[3] << 8));
    const char manStr[4] = {static_cast<char>(((mField >> 10) & 0x1F) + 64), static_cast<char>(((mField >> 5) & 0x1F) + 64),
        static_cast<char>((mField & 0x1F) + 64), 0};

    const uint8_t signalStrength = rssi2signalStrength(rssi);

    printf("Meter ID [0x%08X][%s] RSSI: %d dBm (%u %%) T: %s\n", meter_id, manStr, rssi, signalStrength, telegram.c_str());

    Meter *meter = findMeter(meter_id);
    if (nullptr == meter)
    {
        return;
    }

    std::string myKey = format_hex_pretty(meter->key);
    printf("Key: '%s'\n", myKey.c_str());
    if (meter->key.size())
    {
        bool result = decrypt_telegram(frame, meter->key);
        if (false == result)
        {
            printf("Fail to decrypt_telegram!\n");
            return;
        }
    }

    Driver *selected_driver = getDriverByTypeName(meter->type);
    if (nullptr == selected_driver)
    {
        printf("Brak drivera dla ID [0x%08X] type [%u] w konfiguracji\n", meter_id, meter->type);
        return;
    }

    printf("Using driver '%s' for ID [0x%08X] RSSI: %d dBm T: %s\n", selected_driver->get_name().c_str(), meter_id, rssi,
        telegram.c_str());

    auto mapValues = selected_driver->get_values(frame);
    if (false == mapValues.has_value())
    {
        return;
    }

    for (const auto &ele : mapValues.value())
    {
        Meter::Sensors::iterator msIt = meter->sensors_.find(ele.first);
        if ((meter->sensors_.end() != msIt) && (nullptr != msIt->second))
        {
            printf(" # %s = %.3f ==> update channel #\n", ele.first.c_str(), ele.second);

            Supla::Sensor::WaterMeter &rWM = *msIt->second;
            rWM.update(ele.second, signalStrength);
        }
        else
        {
            printf(" # %s = %.3f #\n", ele.first.c_str(), ele.second);
        }
    }
}

void loop()
{
    SuplaDevice.iterate();

    static bool LOCAL_WEB_SERVER = false;
    if (!LOCAL_WEB_SERVER)
    {
        if (Supla::Network::IsReady())
        {
            LOCAL_WEB_SERVER = true;
            SuplaDevice.handleAction(0, Supla::START_LOCAL_WEB_SERVER);
        }
    }

    wmb.loop();
}
