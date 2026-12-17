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

#include "worker.h"
#include <sys/eventfd.h>
#include "dlog.h"

#define WAIT_SYNC_DONE 1000
#define EVENT_VALUE 1

static void Wakeup(const Worker *worker)
{
    const uint64_t event = EVENT_VALUE;
    ssize_t n = write(worker->wakeTask.taskFD, &event, sizeof(event));
    if (n != sizeof(event)) {
        DNET_LOGE("write failed");
    }
}

static void HandleRead(void *arg)
{
    EpollTask *task = arg;
    Worker *worker = task->ptr;
    uint64_t event = EVENT_VALUE;
    ssize_t n = read(worker->wakeTask.taskFD, &event, sizeof(event));
    if (n != sizeof(event)) {
        DNET_LOGE("read failed");
    }
}

static void HandleJobs(Worker *worker)
{
    DNetQueue jobs;
    InitQueue(&jobs);
    (void)pthread_mutex_lock(&worker->jobsMutex);
    Swap(&jobs, &worker->jobs);
    (void)pthread_mutex_unlock(&worker->jobsMutex);

    Job *job = (Job *)Pop(&jobs);
    while (job) {
        job->handle(job->arg);
        if (job->async) {
            free(job);
        } else {
            if (job->sem) {
                (void)sem_post(job->sem);
            } else {
                job->done = true;
            }
        }
        job = (Job *)Pop(&jobs);
    }
}

static void *Run(void *arg)
{
    Worker *worker = (Worker *)arg;
    while (worker->run) {
        DnetWaitAndHandleEvent(worker->epollFD, -1);
        HandleJobs(worker);
    }
    return NULL;
}

static bool InitWakeTask(Worker *worker)
{
    DnetInitEpollTask(&worker->wakeTask);
    worker->wakeTask.epollFD = worker->epollFD;
    worker->wakeTask.taskFD = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
    if (worker->wakeTask.taskFD  == INVALID_TASK_FD) {
        DNET_LOGE("eventfd failed");
        return false;
    }

    worker->wakeTask.readHandle = HandleRead;
    worker->wakeTask.ptr = worker;
    if (!DnetRegisterEpollTask(&worker->wakeTask, EPOLLIN)) {
        (void)close(worker->wakeTask.taskFD);
        return false;
    }

    return true;
}

Worker *CreateWorker(void)
{
    DNET_LOGD("Call");
    Worker *worker = malloc(sizeof(Worker));
    if (!worker) {
        DNET_LOGE("malloc failed");
        return NULL;
    }

    worker->epollFD = DnetCreateEpollFD();
    if (worker->epollFD == INVALID_EPOLL_FD) {
        goto BAD_EPOLL_FD;
    }

    if (!InitWakeTask(worker)) {
        goto BAD_WAKE_TASK;
    }

    if (pthread_mutex_init(&worker->jobsMutex, NULL) != 0) {
        DNET_LOGE("MutexInit failed");
        goto MUTEX_INIT_FAILED;
    }

    InitQueue(&worker->jobs);
    worker->run = true;
    if (pthread_create(&worker->thread, NULL, Run, worker) != 0) {
        DNET_LOGE("ThreadCreate failed");
        goto THREAD_CREATE_FAILED;
    }

    return worker;

THREAD_CREATE_FAILED:
    (void)pthread_mutex_destroy(&worker->jobsMutex);
MUTEX_INIT_FAILED:
    (void)DnetDeregisterEpollTask(&worker->wakeTask);
    (void)close(worker->wakeTask.taskFD);
BAD_WAKE_TASK:
    (void)close(worker->epollFD);
BAD_EPOLL_FD:
    free(worker);
    return NULL;
}

void DestroyWorker(Worker *worker)
{
    DNET_LOGD("Call");
    (void)pthread_mutex_destroy(&worker->jobsMutex);
    (void)DnetDeregisterEpollTask(&worker->wakeTask);
    (void)close(worker->wakeTask.taskFD);
    (void)close(worker->epollFD);
    free(worker);
}

void StopWorker(Worker *worker)
{
    DNET_LOGD("Call");
    worker->run = false;
    Wakeup(worker);
    (void)pthread_join(worker->thread, NULL);
    HandleJobs(worker);
}

static void PostJob(Worker *worker, Job *job)
{
    (void)pthread_mutex_lock(&worker->jobsMutex);
    Push(&worker->jobs, &job->node);
    (void)pthread_mutex_unlock(&worker->jobsMutex);
    Wakeup(worker);
}

bool PostAsyncJob(Worker *worker, const JobHandle handle, void *arg)
{
    Job *job = malloc(sizeof(Job));
    if (!job) {
        DNET_LOGE("malloc failed");
        return false;
    }

    InitNode(&job->node);
    job->handle = handle;
    job->arg = arg;
    job->sem = NULL;
    job->async = true;
    job->done = false;
    PostJob(worker, job);
    return true;
}

void PostSyncJob(Worker *worker, const JobHandle handle, void *arg)
{
    sem_t *pSem = NULL;
    sem_t sem;
    if (sem_init(&sem, 0, 0) != 0) {
        DNET_LOGW("SemInit failed");
    } else {
        pSem = &sem;
    }

    Job job;
    InitNode(&job.node);
    job.handle = handle;
    job.arg = arg;
    job.sem = pSem;
    job.async = false;
    job.done = false;
    PostJob(worker, &job);
    if (pSem) {
        (void)sem_wait(pSem);
        (void)sem_destroy(pSem);
    } else {
        while (!job.done) {
            (void)usleep(WAIT_SYNC_DONE);
        }
    }
}
