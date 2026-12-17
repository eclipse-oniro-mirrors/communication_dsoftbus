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

#ifndef DNET_BIDIRECT_LIST_H
#define DNET_BIDIRECT_LIST_H
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct BiDirList_ {
    struct BiDirList_ *prev;
    struct BiDirList_ *next;
} BiDirList;

static inline void BiDirListInitHead(BiDirList *head)
{
    head->next = head;
    head->prev = head;
}

static inline void BiDirListAdd(BiDirList *obj, BiDirList *prev, BiDirList *next)
{
    prev->next = obj;
    obj->prev = prev;
    next->prev = obj;
    obj->next = next;
}

static inline void BiDirListAddHead(BiDirList *obj, BiDirList *head)
{
    BiDirListAdd(obj, head->prev, head);
}

static inline void BiDirListAddTail(BiDirList *obj, BiDirList *head)
{
    BiDirListAdd(obj, head, head->next);
}

static inline void BiDirListDel(BiDirList *obj)
{
    if (obj == NULL) {
        return;
    }
    obj->next->prev = obj->prev;
    obj->prev->next = obj->next;
    obj->next = NULL;
    obj->prev = NULL;
}

static inline bool BiDirListIsEmpty(const BiDirList *head)
{
    return (head->next == head);
}

#ifndef offsetof
#define offsetof(type, member) __builtin_offsetof(type, member)
#endif

#define container_of(ptr, type, member) ({  \
    void *__mptr = (void *)(ptr);  \
    (type *)((char *)__mptr - offsetof(type, member));  \
})

#define BIDIR_LIST_ENTRY(ptr, type, member) container_of(ptr, type, member)

#define BIDIR_LIST_HEAD(name) \
    BiDirList name = { &(name), &(name) }

#define BIDIR_LIST_FIRST_ENTRY(head, type, member) \
    BIDIR_LIST_ENTRY((head)->next, type, member)

#define BIDIR_LIST_FOR_EACH_ENTRY(pos, head, member) \
    for ((pos) = BIDIR_LIST_ENTRY((head)->next, typeof(*(pos)), member); \
         &(pos)->member != (head); \
         (pos) = BIDIR_LIST_ENTRY((pos)->member.next, typeof(*(pos)), member))

#define BIDIR_LIST_FOR_EACH_ENTRY_SAFE(pos, n, head, member) \
    for ((pos) = BIDIR_LIST_ENTRY((head)->next, typeof(*(pos)), member), \
         (n) = BIDIR_LIST_ENTRY((pos)->member.next, typeof(*(pos)), member); \
         &(pos)->member != (head); \
         (pos) = (n), (n) = BIDIR_LIST_ENTRY((n)->member.next, typeof(*(n)), member))

#define BIDIR_LIST_AT_TAIL(pos, head, member) \
    ((pos)->member.next == (head))

#define BIDIR_LIST_AT_HEAD(pos, head, member) \
    ((pos)->member.prev == (head))

#ifdef __cplusplus
}
#endif

#endif /* DNET_BIDIRECT_LIST_H */
