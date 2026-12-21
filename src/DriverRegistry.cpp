/*
 * SPDX-FileCopyrightText: 2026 Przemyslaw Bereski
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "DriverRegistry.hpp"

static std::map<std::string, Driver *> gDriverMap{};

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
