/*
 * SPDX-FileCopyrightText: 2026 Przemyslaw Bereski
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "WmBusSx1262.hpp"
#include "decode3of6.h"
#include "m_bus_data.h"
#include "mbus.h"
#include "utils_my.h"
#include <cstring>
#include <esp_log.h>
#include <esp_log_buffer.h>

static const char *TAG = "SX1262";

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

    static const size_t numBytesToRead = 128;
    int status = radio.readData(gDataIn.data, numBytesToRead);
    float rssi = getRssiSync();

    ESP_LOGI(TAG, "RX: RSSI=%f", rssi);

    if (RADIOLIB_ERR_NONE == status)
    {
        esphome::wmbus::WMbusFrame wMbusFrame;
        wMbusFrame.frame.clear();
        uint8_t preamble[2];
        if ((0x54 == gDataIn.data[0]) && ((0xCD == gDataIn.data[1]) || (0x3D == gDataIn.data[1])))
        {
            gDataIn.mode = 'C';
            gDataIn.block = ((0xCD == gDataIn.data[1]) ? 'A' : 'B');
            gDataIn.lengthField = gDataIn.data[2];
            const uint16_t len = gDataIn.lengthField;
            const uint16_t frameSize =
                ((('A' == gDataIn.block) && (9 <= len)) ? (12 + (len - 9) + 2 * ((len - 9 + 15) / 16)) : (len + 1));

            // The decoder subtracts the two C1 sync bytes from length, but expects data[0] to contain the L-field.
            if ((('A' == gDataIn.block) && (9 > len)) || (('B' == gDataIn.block) && (12 > len)) ||
                ((numBytesToRead - 2) < frameSize))
            {
                ESP_LOGW(TAG, "RX: invalid or truncated mode=C1, block=%c frame, lengthField=%u", gDataIn.block, len);
            }
            else
            {
                ESP_LOGI(TAG, "RX: mode=C1, block=%c, lengthField=%u, packetSize=%u", gDataIn.block, len, frameSize);

                std::memmove(gDataIn.data, gDataIn.data + 2, frameSize);
                gDataIn.length = frameSize + 2;

                if (esphome::wmbus::mBusDecode(gDataIn, wMbusFrame))
                {
                    cb(wMbusFrame.frame, rssi);
                }
                else
                {
                    ESP_LOGW(TAG, "mBusDecode fail: mode=C1, block=%c, lengthField=%u", gDataIn.block, len);
                    ESP_LOG_BUFFER_HEX_LEVEL(TAG, gDataIn.data, frameSize, ESP_LOG_ERROR);
                }
            }
        }
        else if (esphome::wmbus::decode3OutOf6(gDataIn.data, preamble))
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
                ESP_LOG_BUFFER_HEX_LEVEL(TAG, gDataIn.data, esphome::wmbus::packetSize(gDataIn.lengthField), ESP_LOG_ERROR);
            }
        }
        else
        {
            ESP_LOGI(TAG, "RX: Unsupported frame");
            ESP_LOG_BUFFER_HEX_LEVEL(TAG, gDataIn.data, numBytesToRead, ESP_LOG_ERROR);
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
