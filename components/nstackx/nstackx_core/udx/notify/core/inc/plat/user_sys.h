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
#ifndef _USER_SYS_H_
#define _USER_SYS_H_

// lock
#include <pthread.h>
// log
#include <stdio.h>
// pid
#include <unistd.h>
#include <sys/types.h>
// memory
#include <stdlib.h>
#include <errno.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef pthread_rwlock_t udx_notify_rwlock_t;
#define udx_notify_rwlock_init(lock) pthread_rwlock_init(lock, NULL)
#define udx_notify_rdlock(lock) pthread_rwlock_rdlock(lock)
#define udx_notify_wrlock(lock) pthread_rwlock_wrlock(lock)
#define udx_notify_rdunlock(lock) pthread_rwlock_unlock(lock)
#define udx_notify_wrunlock(lock) pthread_rwlock_unlock(lock)
#define udx_notify_rwlock_deinit(lock) pthread_rwlock_destroy(lock)

#define udx_notify_print(fmt, args...)     \
    do {                                 \
        printf("[notify]" fmt, ##args); \
    } while (0)

#ifdef __cplusplus
}
#endif

#endif