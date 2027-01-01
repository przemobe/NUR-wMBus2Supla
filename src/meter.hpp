#pragma once

#include <string>
#include <vector>
#include <map>

#include "ICSensor.hpp"
#include <drivers.h>

class Meter
{
protected:
    const uint32_t id;
    Driver *const pDriver;
    std::vector<unsigned char> key;
    typedef std::map<std::string, ICSensor *> Sensors;
    Sensors sensors_;

public:
    Meter(const uint32_t id, Driver *pDriver, const std::string &key);

    void proc_frame(std::vector<unsigned char> &frame, const uint8_t signalStrength);
    void add_sensor(const std::string &type, ICSensor *sensor) { this->sensors_[type] = sensor; };
    ICSensor *get_sensor(const std::string &type)
    {
        Meter::Sensors::iterator msIt = this->sensors_.find(type);
        return ((this->sensors_.end() != msIt) ? msIt->second : nullptr);
    };

    static int char_to_int(char input);
    static bool hex_to_bin(const std::string &src, std::vector<unsigned char> &target)
    {
        return hex_to_bin(src.c_str(), target);
    };
    static bool hex_to_bin(const char *src, std::vector<unsigned char> &target);
};
