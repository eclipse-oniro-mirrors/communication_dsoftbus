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

#include "parameter_mock.h"

ParameterMock *ParameterMock::parameterMock = nullptr;

ParameterMock::ParameterMock()
{
    ParameterMock::parameterMock = this;
}

ParameterMock::~ParameterMock()
{
    ParameterMock::parameterMock = nullptr;
}

ParameterMock *ParameterMock::GetMock()
{
    return parameterMock;
}

const char *GetProductModel()
{
    ParameterMock *mock = ParameterMock::GetMock();
    if (mock == nullptr) {
        return "";
    }
    return mock->GetProductModel();
}

const char* ParameterMock::ActionOfGetProductModelSPN()
{
    return "SPN-w29";
}

const char* ParameterMock::ActionOfGetProductModelSZY()
{
    return "SZY-100";
}

const char* ParameterMock::ActionOfGetProductModelOther()
{
    return "ABC";
}

const char* ParameterMock::ActionOfGetProductModelFail()
{
    return "";
}

const char* ParameterMock::ActionOfGetProductModelNull()
{
    return nullptr;
}

const char* ParameterMock::ActionOfGetProductModelSPNExact()
{
    return "SPN";
}

const char* ParameterMock::ActionOfGetProductModelSZYExact()
{
    return "SZY";
}

const char* ParameterMock::ActionOfGetProductModelShort()
{
    return "SP";
}

const char* ParameterMock::ActionOfGetProductModelLowercase()
{
    return "spn-w29";
}

const char* ParameterMock::ActionOfGetProductModelPrefixMismatch()
{
    return "SPX-999";
}
