#include <Arduino.h>

#include <SuplaDevice.h>
#include <supla/control/action_trigger.h>
#include <supla/control/button.h>
#include <supla/device/register_device.h>
#include <supla/device/status_led.h>
#include <supla/device/supla_ca_cert.h>
#include <supla/events.h>
#include <supla/network/esp_web_server.h>
#include <supla/network/html/button_update.h>
#include <supla/network/html/device_info.h>
#include <supla/network/html/protocol_parameters.h>
#include <supla/network/html/status_led_parameters.h>
#include <supla/network/html/wifi_parameters.h>
#include <supla/storage/littlefs_config.h>
#include <supla/storage/eeprom.h>
#include <supla/network/esp_wifi.h>

// wMBus lib
#include <wmbus_parameters.h>
#include <crc.h>
#include <drivers.h>
#include <meter.h>
#include <utils_my.h>
#include <format_hex.h>
#include <water_meter.h>

#include "WmBusSx1262.hpp"

#include <esp_log.h>

#include <map>
#include <iostream>
#include <sstream>

#ifndef STATUS_LED_GPIO
#define STATUS_LED_GPIO 37
#endif
#ifndef BUTTON_CFG
#define BUTTON_CFG 0
#endif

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

void procFrame(std::vector<unsigned char> &frame, int8_t rssi);

std::map<std::string, Driver *> gDriverMap{};
std::map<uint32_t, Meter *> gMetersMap{};

SPIClass spi;
WmBusSx1262 wmb(spi, procFrame);

Supla::ESPWifi wifi;
Supla::LittleFsConfig configSupla(2048);
Supla::Control::Button cfgButton(BUTTON_CFG, true, true);
Supla::EspWebServer suplaServer;

void addDriver(Driver *pDriver)
{
    if (nullptr == pDriver)
    {
        return;
    }
    gDriverMap[pDriver->get_name()] = pDriver;
}

Driver *getDriverByTypeName(const std::string &rTypeName)
{
    std::map<std::string, Driver *>::iterator driversIt = gDriverMap.find(rTypeName);
    return (gDriverMap.end() == driversIt) ? nullptr : driversIt->second;
}

std::vector<std::string> getAllDriverTypeNames()
{
    std::vector<std::string> allTypeNames;
    allTypeNames.reserve(gDriverMap.size());
    for (const std::map<std::string, Driver *>::value_type &kv : gDriverMap)
    {
        allTypeNames.emplace_back(kv.first);
    }
    return allTypeNames;
}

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

void addDrivers()
{
    addDriver(new Amiplus());
    addDriver(new Apator08());
    addDriver(new Apator162());
    addDriver(new ApatorEITN());
    addDriver(new Bmeters());
    addDriver(new C5isf());
    addDriver(new Compact5());
    addDriver(new Dme07());
    addDriver(new Elf());
    addDriver(new Evo868());
    addDriver(new FhkvdataIII());
    addDriver(new Flowiq2200());
    addDriver(new Hydrocalm3());
    addDriver(new Hydrus());
    addDriver(new Hydrodigit());
    addDriver(new Iperl());
    addDriver(new Itron());
    addDriver(new Izar());
    addDriver(new Kamheat());
    addDriver(new Mkradio3());
    addDriver(new Mkradio4());
    addDriver(new Mkradio4a());
    addDriver(new Multical21());
    addDriver(new Qheat());
    addDriver(new Qwater());
    addDriver(new Rfmtx1());
    addDriver(new Sharky774());
    addDriver(new TopasESKR());
    addDriver(new Ultrimis());
    addDriver(new Unismart());
    addDriver(new Vario451());
}

bool decrypt_telegram(std::vector<unsigned char> &telegram, std::vector<unsigned char> &key)
{
    bool ret_val = true;
    int ci_field = telegram[10];
    switch (ci_field)
    {
        case 0x8D:
        {
            if (esphome::wmbus::decrypt_ELL_AES_CTR(telegram, key))
            {
                static const uint8_t offset{17};
                uint8_t payload_len = telegram.size() - 2 - offset;  // telegramFrameSize - CRC - offset
                ESP_LOGV(TAG, "Validating CRC for ELL payload");
                if (!esphome::wmbus::crcValid((esphome::wmbus::safeButUnsafeVectorPtr(telegram) + offset), 0, payload_len))
                {
                    ret_val = false;
                }
            }
            else
            {
                ESP_LOGVV(TAG, "Decrypting ELL AES CTR failed!");
                ret_val = false;
            }
        }
        break;

        default:
        {
            if (!esphome::wmbus::decrypt_TPL_AES_CBC_IV(telegram, key))
            {
                ESP_LOGVV(TAG, "Decrypting TPL AES CBC IV failed!");
                ret_val = false;
            }
        }
        break;
    }
    return ret_val;
}

void addMeterFromConfig(const uint8_t subDevId, Supla::Config *cfg)
{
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

    Name2SensorInfoMap::const_iterator infoIt = gAllMeterSensorsInfo.find(meter_sensor);
    if (gAllMeterSensorsInfo.end() == infoIt)
    {
        printf("brak opisu dla typu danych='%s'!\n", meter_sensor);
        return;
    }

    const SensorInfo &info = infoIt->second;
    Supla::Sensor::WaterMeter *miernik = new Supla::Sensor::WaterMeter(SUPLA_CHANNELTYPE_IMPULSE_COUNTER,
        info.chDefaultFunction, info.impulsesPerUnit, info.customUnit, meter_sensor, str_meter_id, subDevId);

    std::map<uint32_t, Meter *>::iterator metersIt = gMetersMap.find(meter_id);
    if (gMetersMap.end() == metersIt)
    {
        metersIt = gMetersMap.insert({meter_id, new Meter(meter_id, meter_type, meter_key)}).first;
    }

    metersIt->second->add_sensor(meter_sensor, miernik);
}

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

uint8_t rssi2signalStrength(int8_t rssiDbm)
{
    static const int RSSI_MIN = -110.0;
    static const int RSSI_MAX = -50.0;

    if (rssiDbm <= RSSI_MIN)
    {
        return 0;
    }
    if (rssiDbm >= RSSI_MAX)
    {
        return 100;
    }

    return (uint8_t)((100.0 * ((int)rssiDbm - RSSI_MIN) / (RSSI_MAX - RSSI_MIN)));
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

    std::map<uint32_t, Meter *>::iterator metersIt = gMetersMap.find(meter_id);
    if (gMetersMap.end() == metersIt)
    {
        return;
    }

    Meter *meter = metersIt->second;
    if (nullptr == meter)
    {
        printf("nullptr meter ID [0x%08X]!\n", meter_id);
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
