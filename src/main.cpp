/*
 * SPDX-FileCopyrightText: 2026 Przemyslaw Bereski
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <Arduino.h>

#ifdef M5STACK_UNIT_C6L
#include <Wire.h>

#define C6L_IO_ADDRESS        0x43
#define C6L_IO_CONFIG         0x03
#define C6L_IO_OUTPUT         0x05
#define C6L_IO_HIGH_IMPEDANCE 0x07
#define C6L_IO_PULL_ENABLE    0x0B
#define C6L_IO_PULL_SELECT    0x0D
#define C6L_IO_INPUT          0x0F
#define C6L_EXP_SYS_KEY1_PIN  0
#define C6L_EXP_SX_LNA_EN_PIN 5
#define C6L_EXP_SX_ANT_SW_PIN 6
#define C6L_EXP_SX_NRST_PIN   7
#define C6L_LNA_MASK          (1U << C6L_EXP_SX_LNA_EN_PIN)
#define C6L_ANTENNA_MASK      (1U << C6L_EXP_SX_ANT_SW_PIN)
#define C6L_RESET_MASK        (1U << C6L_EXP_SX_NRST_PIN)
#define C6L_RF_MASK           (C6L_LNA_MASK | C6L_ANTENNA_MASK | C6L_RESET_MASK)
#define C6L_OLED_CS_PIN       6
#define C6L_I2C_SDA_PIN       10
#define C6L_I2C_SCL_PIN       8
#define C6L_RESET_DELAY_MS    100

static bool updateC6lExpander(const uint8_t reg, const uint8_t mask, const uint8_t value)
{
    // PI4IOE5V6408 IO expansion chip
    Wire.beginTransmission(C6L_IO_ADDRESS);
    Wire.write(reg);
    if ((Wire.endTransmission(false) != 0) || (Wire.requestFrom(C6L_IO_ADDRESS, 1) != 1))
    {
        return false;
    }
    const uint8_t current = Wire.read();
    Wire.beginTransmission(C6L_IO_ADDRESS);
    Wire.write(reg);
    Wire.write((current & ~mask) | (value & mask));

    return Wire.endTransmission() == 0;
}

static bool initC6lRadioHardware()
{
    pinMode(C6L_OLED_CS_PIN, OUTPUT);
    digitalWrite(C6L_OLED_CS_PIN, HIGH);
    pinMode(RADIO_CS_PIN, OUTPUT);
    digitalWrite(RADIO_CS_PIN, HIGH);
    Wire.begin(C6L_I2C_SDA_PIN, C6L_I2C_SCL_PIN);
    if (!updateC6lExpander(C6L_IO_OUTPUT, C6L_RF_MASK, 0) || !updateC6lExpander(C6L_IO_CONFIG, C6L_RF_MASK, C6L_RF_MASK) ||
        !updateC6lExpander(C6L_IO_HIGH_IMPEDANCE, C6L_RF_MASK, 0))
    {
        return false;
    }
    delay(C6L_RESET_DELAY_MS);

    return updateC6lExpander(C6L_IO_OUTPUT, C6L_RESET_MASK, C6L_RESET_MASK) &&
           updateC6lExpander(C6L_IO_OUTPUT, C6L_ANTENNA_MASK, C6L_ANTENNA_MASK) &&
           updateC6lExpander(C6L_IO_OUTPUT, C6L_LNA_MASK, C6L_LNA_MASK);
}
#endif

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

#ifdef M5STACK_UNIT_C6L
class C6lButtonIo : public Supla::Io::Base
{
public:
    void customPinMode(int, uint8_t pin, uint8_t mode) override
    {
        const uint8_t mask = 1U << pin;
        if (!updateC6lExpander(C6L_IO_CONFIG, mask, 0) || !updateC6lExpander(C6L_IO_PULL_SELECT, mask, mask) ||
            !updateC6lExpander(C6L_IO_PULL_ENABLE, mask, (INPUT_PULLUP == mode) ? mask : 0))
        {
            printf("C6L button expander configuration failed\n");
        }
    }

    int customDigitalRead(int, uint8_t pin) override
    {
        Wire.beginTransmission(C6L_IO_ADDRESS);
        Wire.write(C6L_IO_INPUT);
        if ((0 != Wire.endTransmission(false)) || (1 != Wire.requestFrom(C6L_IO_ADDRESS, 1)))
        {
            return HIGH;
        }
        return (Wire.read() & (1U << pin)) ? HIGH : LOW;
    }
};

static C6lButtonIo c6lButtonIo;
#endif

#ifdef STATUS_LED_RGB
class RgbStatusLedIo : public Supla::Io::Base
{
public:
    static const uint8_t GREEN_VALUE = 255;

    void customPinMode(int, uint8_t pin, uint8_t mode) override { pinMode(pin, mode); }

    void customDigitalWrite(int, uint8_t pin, uint8_t value) override { rgbLedWrite(pin, 0, value ? GREEN_VALUE : 0, 0); }

    int customDigitalRead(int, uint8_t) override { return 0; }
};

static RgbStatusLedIo rgbStatusLedIo;
#endif

#ifndef STATUS_LED_GPIO
#define STATUS_LED_GPIO 37
#endif
#ifndef BUTTON_CFG
#define BUTTON_CFG 0
#endif

void procFrame(std::vector<unsigned char> &frame, int8_t rssi);

#if defined(CONFIG_IDF_TARGET_ESP32C6)
SPIClass spi(0);
#else
SPIClass spi;
#endif
WmBusSx1262 wmb(spi, procFrame);

Supla::ESPWifi wifi;
Supla::LittleFsConfig configSupla(2048);
#ifndef M5STACK_UNIT_C6L
Supla::Control::Button cfgButton(BUTTON_CFG, true, true);
#else
Supla::Control::Button cfgButton(&c6lButtonIo, C6L_EXP_SYS_KEY1_PIN, true, true);
#endif
Supla::EspWebServer suplaServer;

void setup()
{
    Serial.begin(115200);

    delay(5000);

    Supla::Storage::Init();

    esp_log_level_set("*", ESP_LOG_INFO);

    printf("setup() - begin\n");

#ifdef M5STACK_UNIT_C6L
    const bool radioHardwareReady = initC6lRadioHardware();
    printf("setup() - radioHardwareReady %s\n", radioHardwareReady ? "done" : "failed");
#else
    const bool radioHardwareReady = true;
#endif
    spi.begin(RADIO_SCLK_PIN, RADIO_MISO_PIN, RADIO_MOSI_PIN);

    printf("setup() - spi.begin done\n");

    addDrivers();

    printf("setup() - addDrivers done\n");

    cfgButton.configureAsConfigButton(&SuplaDevice);

#ifdef STATUS_LED_RGB
    new Supla::Device::StatusLed(&rgbStatusLedIo, STATUS_LED_GPIO, false);
#else
    new Supla::Device::StatusLed(STATUS_LED_GPIO, false);
#endif

    printf("setup() - Button & LED done\n");

    SuplaDevice.setName("NUR wM-Bus Gateway");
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

    if (radioHardwareReady && wmb.init())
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
