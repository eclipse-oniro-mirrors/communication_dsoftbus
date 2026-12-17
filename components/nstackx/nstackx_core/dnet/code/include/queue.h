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

#ifndef DNET_QUEUE_H
#define DNET_QUEUE_H
#include <stdio.h>

typedef struct DNetQueueNode {
    struct DNetQueueNode *next;
} DNetQueueNode;

typedef struct {
    DNetQueueNode *head;
    DNetQueueNode *tail;
} DNetQueue;

static inline void InitQueue(DNetQueue *queue)
{
    queue->head = NULL;
    queue->tail = NULL;
}

static inline void InitNode(DNetQueueNode *node)
{
    node->next = NULL;
}

static inline void Push(DNetQueue *queue, DNetQueueNode *node)
{
    if (!queue->head) {
        queue->head = node;
        queue->tail = node;
    } else {
        queue->tail->next = node;
        queue->tail = node;
    }
}

static inline DNetQueueNode *Pop(DNetQueue *queue)
{
    DNetQueueNode *node = NULL;
    if (queue->head) {
        node = queue->head;
        queue->head = node->next;
        node->next = NULL;
        if (!queue->head) {
            queue->tail = NULL;
        }
    }

    return node;
}

static inline void Swap(DNetQueue *x, DNetQueue *y)
{
    DNetQueue t;
    t.head = x->head;
    t.tail = x->tail;
    x->head = y->head;
    x->tail = y->tail;
    y->head = t.head;
    y->tail = t.tail;
}

#endif
