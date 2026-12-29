/*
 * SPDX-FileCopyrightText: 2026 Przemyslaw Bereski
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "TelegramCodec.hpp"

#include <crc.h>
#include <esp_log.h>
#include <utils_my.h>

static const char *TAG = "TelegramCodec";

bool decrypt_telegram(std::vector<unsigned char> &telegram, std::vector<unsigned char> &key)
{
    const uint8_t ci_field = telegram[10];
    switch (ci_field)
    {
        case 0x8D:
        {
            static const uint8_t offset = 17;
            static const uint8_t crcLen = 2;

            if (telegram.size() >= crcLen + offset)
            {
                ESP_LOGW(TAG, "Telegram length = %u to short!", telegram.size());
                return false;
            }

            if (!esphome::wmbus::decrypt_ELL_AES_CTR(telegram, key))
            {
                ESP_LOGW(TAG, "Decrypting ELL AES CTR failed!");
                return false;
            }

            const uint8_t payloadLen = telegram.size() - crcLen - offset;
            if (!esphome::wmbus::crcValid((esphome::wmbus::safeButUnsafeVectorPtr(telegram) + offset), 0, payloadLen))
            {
                ESP_LOGW(TAG, "CRC for ELL payload validation failed!");
                return false;
            }
        }
        break;

        default:
        {
            if (!esphome::wmbus::decrypt_TPL_AES_CBC_IV(telegram, key))
            {
                ESP_LOGW(TAG, "Decrypting TPL AES CBC IV failed!");
                return false;
            }
        }
        break;
    }
    return true;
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
