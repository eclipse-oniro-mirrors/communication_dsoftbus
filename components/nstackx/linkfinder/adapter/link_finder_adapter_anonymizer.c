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

#include "link_finder_adapter_anonymizer.h"
#include "nstackx_error.h"

static LFinderFuncAdapterAnonymizer g_anonymizer = { NULL, NULL };

void LFinderAdapterAnonymizerInit(const LFinderFuncAdapterAnonymizer *anonymizer)
{
    g_anonymizer.anonymize = anonymizer->anonymize;
    g_anonymizer.anonymizeFree = anonymizer->anonymizeFree;
}

void LFinderAdapterAnonymizerDeInit(void)
{
    g_anonymizer.anonymize = NULL;
    g_anonymizer.anonymizeFree = NULL;
}

void LFinderAnonymize(const char *plainStr, char **anonymizedStr)
{
    g_anonymizer.anonymize(plainStr, anonymizedStr);
}

void LFinderAnonymizeFree(char *anonymizedStr)
{
    g_anonymizer.anonymizeFree(anonymizedStr);
}
