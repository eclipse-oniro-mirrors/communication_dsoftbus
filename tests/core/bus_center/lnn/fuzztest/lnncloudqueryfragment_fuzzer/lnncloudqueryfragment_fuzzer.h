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

#ifndef LNNCLOUDQUERYFRAGMENT_FUZZER_H
#define LNNCLOUDQUERYFRAGMENT_FUZZER_H

#include <cstdint>
#include "g_enhance_lnn_func.h"
#include "lnn_cloud_query_fragment.h"
#include "lnn_conversation_query.h"
#include "lnn_device_cloud_convergence_struct.h"
#include "lnn_fragment_recv.h"
#include "softbus_common.h"

#define FUZZ_PROJECT_NAME "lnncloudqueryfragment_fuzzer"

#define MAX_FUZZ_DATA_LEN 4096
#define MAX_FUZZ_STR_LEN 64
#define FUZZ_FAR_FIELD_MAGIC 0xBABEFACE
#define FUZZ_BYTE_SHIFT_24 24
#define FUZZ_BYTE_SHIFT_16 16
#define FUZZ_BYTE_SHIFT_8 8
#define FUZZ_BYTE_MASK 0xFF
#define FUZZ_BYTE_IDX_2 2
#define FUZZ_BYTE_IDX_3 3
#define FUZZ_BYTE_IDX_4 4
#define FUZZ_BYTE_IDX_5 5
#define FUZZ_BYTE_IDX_6 6
#define FUZZ_BYTE_IDX_7 7

namespace OHOS {
class TestEnv {
public:
    TestEnv()
    {
        DataFragmentInit();
        FragmentRecvInit();
        InitConversationQuery();
        LnnEnhanceFuncList *list = LnnEnhanceFuncListGet();
        if (list != nullptr) {
            list->farfieldParseModuleType = MockFarfieldParseModuleType;
        }
        isInited_ = true;
    }

    ~TestEnv()
    {
        LnnEnhanceFuncList *list = LnnEnhanceFuncListGet();
        if (list != nullptr) {
            list->farfieldParseModuleType = nullptr;
        }
        DeinitConversationQuery();
        FragmentRecvDeinit();
        isInited_ = false;
    }

    bool IsInited(void)
    {
        return isInited_;
    }

private:
    static bool MockFarfieldParseModuleType(const uint8_t *data, uint32_t dataLen, uint32_t *moduleType)
    {
        if (data == nullptr || moduleType == nullptr || dataLen < FAR_FIELD_PKT_HEAD_SIZE) {
            return false;
        }
        uint32_t magic = (static_cast<uint32_t>(data[0]) << FUZZ_BYTE_SHIFT_24) |
            (static_cast<uint32_t>(data[1]) << FUZZ_BYTE_SHIFT_16) |
            (static_cast<uint32_t>(data[FUZZ_BYTE_IDX_2]) << FUZZ_BYTE_SHIFT_8) |
            static_cast<uint32_t>(data[FUZZ_BYTE_IDX_3]);
        if (magic != FUZZ_FAR_FIELD_MAGIC) {
            return false;
        }
        *moduleType = (static_cast<uint32_t>(data[FUZZ_BYTE_IDX_4]) << FUZZ_BYTE_SHIFT_24) |
            (static_cast<uint32_t>(data[FUZZ_BYTE_IDX_5]) << FUZZ_BYTE_SHIFT_16) |
            (static_cast<uint32_t>(data[FUZZ_BYTE_IDX_6]) << FUZZ_BYTE_SHIFT_8) |
            static_cast<uint32_t>(data[FUZZ_BYTE_IDX_7]);
        return true;
    }

    volatile bool isInited_;
};
} // namespace OHOS
#endif // LNNCLOUDQUERYFRAGMENT_FUZZER_H
