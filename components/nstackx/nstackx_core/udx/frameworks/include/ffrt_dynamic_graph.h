/*
 * Copyright (c) 2024~2026 Huawei Device Co., Ltd.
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
#ifndef __STUB_FFRT_DYNAMIC_GRAPH_H__
#define __STUB_FFRT_DYNAMIC_GRAPH_H__

enum class DevType {
    none,
    hts,
    ffrt,
    gpu,
    npu,
    tscpu,
    isp,
    dss,
    venc,
    vdec,
    audio,
    senserhub,
    ipp,
    aae,
    dpa,
    dfa,
    cpu,
    aicg,
    aiv,
};

class hcs_task {
public:
    hcs_task(DevType type) : type(type)
    {}
    int get_wait_event()
    {
        if (type == DevType::none) {
            return 0;
        }
        return 0;
    }
    int get_notify_event()
    {
        return 0;
    }

private:
    DevType type;
};

void submit_h(hcs_task task);

namespace ffrt {

void wait();
}
#endif