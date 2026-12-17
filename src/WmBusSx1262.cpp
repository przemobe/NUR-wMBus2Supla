/*
 * SPDX-FileCopyrightText: 2026 Przemyslaw Bereski
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "WmBusSx1262.hpp"
#include <esp_log.h>
#include <esp_log_buffer.h>
#include "m_bus_data.h"
#include "decode3of6.h"
#include "utils_my.h"
#include "mbus.h"

static const char *TAG = "WmBusSx1262";

bool WmBusSx1262::rxFlag = false;

WmBusSx1262::WmBusSx1262(SPIClass &rSpi, CallbackFun cb) :
    pRadioModule(new Module(RADIO_CS_PIN, RADIO_DIO1_PIN, RADIO_RST_PIN, RADIO_BUSY_PIN, rSpi)),
    radio(pRadioModule),
    cb(cb)
{
}

bool WmBusSx1262::init()
{
    static uint8_t syncWord[] = {0x54, 0x3D};

    int status = radio.beginFSK(868.95, 100.0, 50.0, 234.3, 14, 32, 1.8);
    if (RADIOLIB_ERR_NONE != status)
    {
        ESP_LOGE(TAG, "radio.beginFSK error=%d", status);
        return false;
    }

    status = radio.setDio2AsRfSwitch(true);
    if (RADIOLIB_ERR_NONE != status)
    {
        ESP_LOGE(TAG, "radio.setDio2AsRfSwitch error=%d", status);
        return false;
    }

    status = radio.setRxBoostedGainMode(true);
    if (RADIOLIB_ERR_NONE != status)
    {
        ESP_LOGE(TAG, "radio.setRxBoostedGainMode error=%d", status);
        return false;
    }

    status = radio.setSyncWord(syncWord, sizeof(syncWord));
    if (RADIOLIB_ERR_NONE != status)
    {
        ESP_LOGE(TAG, "radio.setSyncWord error=%d", status);
        return false;
    }

    status = radio.fixedPacketLengthMode(255);
    if (RADIOLIB_ERR_NONE != status)
    {
        ESP_LOGE(TAG, "radio.setSyncWord error=%d", status);
        return false;
    }

    if (radio.setCRC(0) == RADIOLIB_ERR_INVALID_CRC_CONFIGURATION)
    {
        ESP_LOGE(TAG, "radio.setCRC error=RADIOLIB_ERR_INVALID_CRC_CONFIGURATION");
        return false;
    }

    status = radio.setDataShaping(RADIOLIB_SHAPING_0_5);
    if (RADIOLIB_ERR_NONE != status)
    {
        ESP_LOGE(TAG, "radio.setDataShaping error=%d", status);
        return false;
    }

    radio.setPacketReceivedAction(setRxFlag);

    ESP_LOGI(TAG, "Radio starting to receive...");

    status = radio.startReceive(RADIOLIB_SX126X_RX_TIMEOUT_INF);
    if (RADIOLIB_ERR_NONE != status)
    {
        ESP_LOGE(TAG, "radio.startReceive error=%d", status);
        return false;
    }

    return true;
}

void WmBusSx1262::loop()
{
    if (!rxFlag)
    {
        return;
    }
    rxFlag = false;

    esphome::wmbus::WMbusData gDataIn;
    gDataIn.init();

    int status = radio.readData(gDataIn.data, 128);
    float rssi = getRssiSync();

    ESP_LOGI(TAG, "RX: RSSI=%f", rssi);

    if (RADIOLIB_ERR_NONE == status)
    {
        esphome::wmbus::WMbusFrame wMbusFrame;
        wMbusFrame.frame.clear();
        uint8_t preamble[2];
        if (esphome::wmbus::decode3OutOf6(gDataIn.data, preamble))
        {
            gDataIn.lengthField = preamble[0];
            gDataIn.mode = 'T';
            gDataIn.block = 'A';

            ESP_LOGI(TAG, "RX: mode=T1, block=A, lengthField=%u, packetSize=%u", gDataIn.lengthField,
                esphome::wmbus::packetSize(gDataIn.lengthField));

            if (esphome::wmbus::mBusDecode(gDataIn, wMbusFrame))
            {
                cb(wMbusFrame.frame, rssi);
            }
            else
            {
                ESP_LOGW(TAG, "mBusDecode fail: mode=T1, block=A, lengthField=%u, packetSize=%u", gDataIn.lengthField,
                    esphome::wmbus::packetSize(gDataIn.lengthField));
                ESP_LOG_BUFFER_HEX_LEVEL(TAG, gDataIn.data, esphome::wmbus::packetSize(gDataIn.lengthField), ESP_LOG_DEBUG);
            }
        }
        else if (0x54 == gDataIn.data[0])
        {
            gDataIn.lengthField = gDataIn.data[2];
            gDataIn.mode = 'C';

            switch (gDataIn.data[1])
            {
                case 0x54:
                    gDataIn.block = 'A';
                    break;

                case 0x3D:
                    gDataIn.block = 'B';
                    break;

                default:
                    gDataIn.block = 'X';
            }

            ESP_LOGI(TAG, "RX: mode=C1, format=%c, L=%u", gDataIn.block, gDataIn.lengthField);

            if (esphome::wmbus::mBusDecode(gDataIn, wMbusFrame))
            {
                cb(wMbusFrame.frame, rssi);
            }
            else
            {
                ESP_LOGW(TAG, "mBusDecode fail: mode=C1, format=%c, L=%u", gDataIn.block, gDataIn.lengthField);
                ESP_LOG_BUFFER_HEX_LEVEL(TAG, gDataIn.data, esphome::wmbus::packetSize(gDataIn.lengthField), ESP_LOG_DEBUG);
            }
        }
        else
        {
            ESP_LOGI(TAG, "RX: unsupported %02X%02X%02X%02X%02X%02X%02X%02X...", gDataIn.data[0], gDataIn.data[1],
                gDataIn.data[2], gDataIn.data[3], gDataIn.data[4], gDataIn.data[5], gDataIn.data[6], gDataIn.data[7]);
        }
    }

    radio.startReceive(RADIOLIB_SX126X_RX_TIMEOUT_INF);
}

float WmBusSx1262::getRssiSync()
{
    uint8_t packetStatus[3];
    pRadioModule->SPIreadStream(RADIOLIB_SX126X_CMD_GET_PACKET_STATUS, packetStatus, sizeof(packetStatus));
    return (-1.0 * packetStatus[1] / 2.0);
}
