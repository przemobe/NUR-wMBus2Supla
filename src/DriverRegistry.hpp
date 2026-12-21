/*
 * SPDX-FileCopyrightText: 2026 Przemyslaw Bereski
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <map>
#include <string>
#include <vector>

#include <drivers.h>

void addDriver(Driver *pDriver);
Driver *getDriverByTypeName(const std::string &rTypeName);
std::vector<std::string> getAllDriverTypeNames();
void addDrivers();
