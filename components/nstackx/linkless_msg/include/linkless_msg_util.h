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

#ifndef LINKLESS_MSG_UTIL_H
#define LINKLESS_MSG_UTIL_H

#include <cstddef>
#include <string>
#include <time.h>

namespace TongTu {
namespace LinklessMsg {

/**
 * @brief 有界校验字符串并返回其有效长度（最多读取 maxLen 字节，不会越界访问）
 * @param str 待校验字符串
 * @param maxLen 允许的最大长度（含结束符）
 * @return 字符串在 maxLen 内遇到 '\0' 时的长度；若 str 为空或 maxLen 内未找到 '\0'，返回 maxLen（非法长度）
 */
size_t GetValidStringLen(const char *str, size_t maxLen);

std::string MacArrayToString(const uint8_t *mac, const uint8_t len);

uint64_t GetCurrTimeMs(void);

std::string GetEncryptAddr(const std::string &addr);

} // end namespace LinklessMsg
} // end namespace TongTu

#endif