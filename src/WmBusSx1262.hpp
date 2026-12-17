/*
 * SPDX-FileCopyrightText: 2026 Przemyslaw Bereski
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <Arduino.h>
#include <RadioLib.h>
#include <stdint.h>
#include <vector>

class WmBusSx1262
{
public:
    typedef void (*CallbackFun)(std::vector<unsigned char> &frame, int8_t rssi);
    WmBusSx1262(SPIClass &rSpi, CallbackFun cb);
    bool init();
    void loop();

protected:
    Module *pRadioModule;
    SX1262 radio;
    CallbackFun cb;
    static bool rxFlag;
    static void setRxFlag() { rxFlag = true; };
    float getRssiSync();
};
