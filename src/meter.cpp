#include "meter.hpp"
#include <format_hex.h>
#include "TelegramCodec.hpp"

Meter::Meter(const uint32_t id, Driver *pDriver, const std::string &key) : id(id), pDriver(pDriver)
{
    hex_to_bin(key, this->key);
}

void Meter::proc_frame(std::vector<unsigned char> &frame, const uint8_t signalStrength)
{
    if (nullptr == pDriver)
    {
        printf("Meter ID [0x%08X] No driver!\n", id);
        return;
    }

    std::string myKey = format_hex_pretty(key);
    printf("Meter ID [0x%08X] Driver: '%s', Key: '%s'\n", id, pDriver->get_name().c_str(), myKey.c_str());

    if (key.size())
    {
        bool result = decrypt_telegram(frame, key);
        if (false == result)
        {
            printf("Meter ID [0x%08X] Fail to decrypt_telegram!\n", id);
            return;
        }
    }

    auto mapValues = pDriver->get_values(frame);
    if (false == mapValues.has_value())
    {
        return;
    }

    for (const auto &ele : mapValues.value())
    {
        ICSensor *pSensor = get_sensor(ele.first);
        if (nullptr != pSensor)
        {
            printf(" # %s = %.3f ==> update channel #\n", ele.first.c_str(), ele.second);

            pSensor->update(ele.second, signalStrength);
        }
        else
        {
            printf(" # %s = %.3f #\n", ele.first.c_str(), ele.second);
        }
    }
}

bool Meter::hex_to_bin(const char *src, std::vector<unsigned char> &target)
{
    if (!src) return false;
    while (*src && src[1])
    {
        if (*src == ' ' || *src == '#' || *src == '|' || *src == '_')
        {
            // Ignore space and hashes and pipes and underlines.
            src++;
        }
        else
        {
            int hi = char_to_int(*src);
            int lo = char_to_int(src[1]);
            if (hi < 0 || lo < 0) return false;
            target.push_back(hi * 16 + lo);
            src += 2;
        }
    }
    return true;
}

int Meter::char_to_int(char input)
{
    if (input >= '0' && input <= '9')
    {
        return input - '0';
    }
    if (input >= 'A' && input <= 'F')
    {
        return input - 'A' + 10;
    }
    if (input >= 'a' && input <= 'f')
    {
        return input - 'a' + 10;
    }
    return -1;
}
