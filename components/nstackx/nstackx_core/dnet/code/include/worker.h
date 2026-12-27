/*
 * Copyright (c) 2021~2026 Huawei Device Co., Ltd.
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

#ifndef DNET_WORKER_H
#define DNET_WORKER_H
#include <pthread.h>
#include <semaphore.h>
#include "epoll_task.h"
#include "queue.h"

typedef struct {
    int32_t epollFD;
    EpollTask wakeTask;
    volatile bool run;
    pthread_t thread;
    DNetQueue jobs;
    pthread_mutex_t jobsMutex;
} Worker;

typedef void (*JobHandle)(void *arg);

typedef struct {
    DNetQueueNode node;
    JobHandle handle;
    void *arg;
    sem_t *sem;
    bool async;
    volatile bool done;
} Job;

Worker *CreateWorker(void);
void DestroyWorker(Worker *worker);
void StopWorker(Worker *worker);
bool PostAsyncJob(Worker *worker, const JobHandle handle, void *arg);
void PostSyncJob(Worker *worker, const JobHandle handle, void *arg);

#endif
