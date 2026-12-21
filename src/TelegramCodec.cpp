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
