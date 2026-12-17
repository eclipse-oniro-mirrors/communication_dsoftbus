/*
 * Copyright (c) 2026 Huawei Device Co., Ltd.
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include "linkless_msg_util.h"
#include <cstring>
#include <string>
#include "securec.h"
#include "linkless_msg_log.h"
#include "nstackx_struct.h"

namespace TongTu {
namespace LinklessMsg {

constexpr uint8_t MAC_BYTE_HEX_SIZE = 4;
constexpr uint16_t TIME_CONVERSION_UNIT_THOUSAND = 1000;
constexpr size_t MAC_ADDRESS_LENGTH = NSTACKX_MAX_MAC_STRING_LEN - 1;
constexpr int START_POS = 3;
constexpr int END_POS = 10;

size_t GetValidStringLen(const char *str, size_t maxLen)
{
    if (str == nullptr) {
        return maxLen;
    }
    return strnlen(str, maxLen);
}

std::string MacArrayToString(const uint8_t *mac, const uint8_t len)
{
    if (mac == nullptr || len == 0) {
        LMLOGE("invalid mac info, len: %hhu", len);
        return "";
    }

    std::string macStr;
    char buf[MAC_BYTE_HEX_SIZE] {};
    for (uint8_t i = 0; i < len; ++i) {
        if (sprintf_s(buf, sizeof(buf), "%02x", mac[i]) < 0) {
            return "";
        }
        macStr.append(buf);
    }

    return macStr;
}

uint64_t GetCurrTimeMs(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * TIME_CONVERSION_UNIT_THOUSAND +
        ts.tv_nsec / (TIME_CONVERSION_UNIT_THOUSAND * TIME_CONVERSION_UNIT_THOUSAND);
}

std::string GetEncryptAddr(const std::string &addr)
{
    if (addr.empty() || addr.length() != MAC_ADDRESS_LENGTH) {
        LMLOGE("invalid addr");
        return {};
    }
    std::string tmp = "**:**:**:**:**:**";
    std::string out = addr;
    for (int i = START_POS; i <= END_POS; i++) {
        out[i] = tmp[i];
    }
    return out;
}

} // end namespace LinklessMsg
} // end namespace TongTu