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

#include "nstackx_link_seq.h"
#include "nstackx_dfile_session.h"
#include "nstackx_dfile_log.h"
#include "securec.h"
#include "rbtree.h"

#define TAG "nStackXDFile"

#define TYPE_CAST(type, p)         ((type)(void *)(p))

/**
 * link sequence range **[start, start + count)**
 * start: left start point of range
 * count: quantities of sequence
 * bseq: block sequence
 * fid: fileId
 * tid: transId
 */
typedef struct {
    uint32_t start;
    uint32_t count;
    uint32_t bseq;
    uint16_t fid;
    uint16_t tid;
} Entry;

typedef struct {
    LinkStructBase base;
    uint32_t lastSequence;
    Entry *head;
    Entry *tail;
    Entry *end;
} Vector;

#define DEFAULT_VECTOR_SIZE     8U
#define VECTOR_THREE            3
#define VECTOR_TWO              2

typedef struct {
    struct RbNode rbn;
    uint32_t start;
    uint32_t count;
} Node;

typedef struct {
    LinkStructBase base;
    uint32_t numberNode;
    struct RbRoot root;
} Tree;

#ifdef MEM_STATISTICS

#define MEMALLOC_RLIMIT         (SSIZE_MAX - sizeof(size_t))
static atomic_t g_bytes;

static void *MemAlloc(size_t size)
{
    void *p = NULL;

    if (size > MEMALLOC_RLIMIT) {
        return NULL;
    }
    p = malloc(size + sizeof(size_t));
    if (!p) {
        return NULL;
    }
    *(size_t *)p = size;
    DFILE_LOGE(TAG, "current g_bytes %llu", NSTACKX_ATOM_ADD_RETURN(&g_bytes, size));
    return (char *)p + sizeof(size_t);
}

static void *MemCalloc(size_t n, size_t size)
{
    void *p = NULL;

    if (n * size > MEMALLOC_RLIMIT) {
        return NULL;
    }
    p = malloc(n * size + sizeof(size_t));
    if (!p) {
        return NULL;
    }
    (void)memset_s(p, n * size + sizeof(size_t), 0, n * size + sizeof(size_t));
    *(size_t *)p = n * size;
    DFILE_LOGE(TAG, "current g_bytes %llu", NSTACKX_ATOM_ADD_RETURN(&g_bytes, n * size));
    return (char *)p + sizeof(size_t);
}

static inline void MemFree(void *ptr)
{
    size_t *p = (size_t *)ptr - 1;
    size_t size = *p;
    (void)NSTACKX_ATOM_FETCH_SUB(&g_bytes, size);
    DFILE_LOGE(TAG, "current g_bytes %llu", NSTACKX_ATOM_FETCH(&g_bytes));
    free(p);
}
#else
static inline void *MemAlloc(size_t n)
{
    return malloc(n);
}

static inline void *MemCalloc(size_t n, size_t size)
{
    return calloc(n, size);
}

static inline void MemFree(void *p)
{
    free(p);
}
#endif

static inline uint32_t VectorSize(const Vector *v)
{
    return ((size_t)(uintptr_t)v->tail - (size_t)(uintptr_t)v->head) / sizeof(Entry);
}

static inline uint32_t VectorCapacity(const Vector *v)
{
    return ((size_t)(uintptr_t)v->end - (size_t)(uintptr_t)v->head) / sizeof(Entry);
}

static inline bool VectorValidate(const Vector *v, uint32_t i)
{
    return v->head + i < v->tail;
}

static inline Entry *VectorAt(const Vector *v, uint32_t i)
{
    return VectorValidate(v, i) ? &v->head[i] : NULL;
}

static inline Entry *VectorBack(const Vector *v)
{
    Entry *e = v->tail;
    return e ? e - 1 : NULL;
}

static inline Entry *VectorFront(const Vector *v)
{
    return v->head;
}

/**
 * shrink capacity of vector to fit the size
 * new_cap = 1.5 * size
 */
static void VectorShrink(Vector *v)
{
    size_t size = VectorSize(v);
    size_t cap = VectorCapacity(v);
    size_t new_cap = size * VECTOR_THREE / VECTOR_TWO;
    Entry *newHead = NULL;

    if (new_cap > cap) {
        return;
    }

    if (new_cap == 0) {
        new_cap = DEFAULT_VECTOR_SIZE;
    }

    newHead = MemAlloc(new_cap * sizeof(Entry));
    if (!newHead) {
        DFILE_LOGE(TAG, "malloc failed size %zu", new_cap * sizeof(Entry));
        return;
    }
    if (memmove_s(newHead, new_cap * sizeof(Entry), v->head, size * sizeof(Entry)) != EOK) {
        MemFree(newHead);
        DFILE_LOGE(TAG, "memmove_s failed");
        return;
    }
    MemFree(v->head);
    v->head = newHead;
    v->tail = newHead + size;
    v->end = newHead + new_cap;
}

static inline void VectorClear(Vector *v)
{
    v->tail = v->head;
    VectorShrink(v);
}

static void VectorErase(Vector *v, void *pfirst, const void *plast)
{
    size_t size = (size_t)(uintptr_t)v->tail - (size_t)(uintptr_t)plast;

    if (size > 0 && memmove_s(pfirst, size, plast, size) != EOK) {
        return;
    }
    v->tail = (Entry *)((char *)pfirst + size);
    VectorShrink(v);
}

static void *VectorExpand(Vector *v)
{
    uint32_t oldSize = VectorSize(v);
    uint32_t newSize = oldSize ? (oldSize * VECTOR_TWO) : DEFAULT_VECTOR_SIZE;
    Entry *newHead = MemAlloc(newSize * sizeof(Entry));

    if (!newHead) {
        DFILE_LOGE(TAG, "malloc failed size %zu", newSize * sizeof(Entry));
        return NULL;
    }

    if (v->head) {
        if (memmove_s(newHead, newSize * sizeof(Entry), v->head, oldSize * sizeof(Entry)) != EOK) {
            MemFree(newHead);
            DFILE_LOGE(TAG, "memmove_s failed");
            return NULL;
        }
        MemFree(v->head);
    }
    v->head = newHead;
    v->tail = newHead + oldSize;
    v->end = newHead + newSize;
    return newHead;
}

static int32_t VectorPushBack(Vector *v, uint32_t seq, uint16_t tid, uint16_t fid, uint32_t bseq)
{
    Entry *e = NULL;

    if (v->tail == v->end) {
        if (VectorExpand(v) == NULL) {
            DFILE_LOGE(TAG, "cannot push back due to expand failure");
            return NSTACKX_EFAILED;
        }
    }
    e = v->tail;
    e->start = seq;
    e->count = 1;
    e->tid = tid;
    e->fid = fid;
    e->bseq = bseq;
    v->tail++;
    return NSTACKX_EOK;
}

UNUSED static int32_t VectorInsert(Vector *v, Entry *to, const Entry *new)
{
    uint32_t index = (uint32_t)(((size_t)(uintptr_t)to - (size_t)(uintptr_t)v->head) / sizeof(Entry));
    uint32_t size = VectorSize(v);
    uint32_t num = size - index;
    uint32_t rem;

    if (v->tail == v->end) {
        if (VectorExpand(v) == NULL) {
            DFILE_LOGE(TAG, "cannot insert due to expand failure");
            return NSTACKX_EFAILED;
        }
    }
    rem = VectorCapacity(v) - index - 1;
    to = VectorAt(v, index);
    if (to == NULL) {
        DFILE_LOGE(TAG, "Entry is NULL");
        return NSTACKX_EFAILED;
    }
    if (num > 0 && memmove_s(to + 1, sizeof(Entry) * rem, to, sizeof(Entry) * num) != EOK) {
        DFILE_LOGE(TAG, "memmove_s failed");
        return NSTACKX_EFAILED;
    }

    to->start = new->start;
    to->count = new->count;
    to->bseq = new->bseq;
    to->fid = new->fid;
    to->tid = new->tid;
    v->tail++;
    return NSTACKX_EOK;
}

static Entry *VectorFind(Vector *v, uint32_t seq)
{
    uint32_t start, m;
    Entry *e = NULL;
    uint32_t size = VectorSize(v);
    uint32_t l = 0;
    uint32_t r = size;

    while (l + 1 < r) {
        m = l + ((r - l) >> 1);
        e = VectorAt(v, m);
        if (e == NULL) {
            return NULL;
        }
        start = e->start;
        if (seq < start) {
            r = m;
        } else {
            l = m;
        }
    }

    return VectorAt(v, l);
}

static void VectorDestructor(LinkStructBase *p)
{
    Vector *v = TYPE_CAST(Vector *, p);
    MemFree(v->head);
}

static void DestroyNode(struct RbNode *n)
{
    Node *node = container_of(n, Node, rbn);

    if (n->left) {
        DestroyNode(n->left);
    }
    if (n->right) {
        DestroyNode(n->right);
    }
    MemFree(node);
}

static void TreeDestructor(LinkStructBase *p)
{
    Tree *t = TYPE_CAST(Tree *, p);

    if (t->root.node) {
        DestroyNode(t->root.node);
        t->root.node = NULL;
    }
}

static int32_t TreeInit(LinkStructBase *p)
{
    Tree *t = TYPE_CAST(Tree *, p);
    struct RbNode **new = &t->root.node;
    Node *n = MemAlloc(sizeof(Node));
    if (n == NULL) {
        DFILE_LOGE(TAG, "malloc failed");
        return NSTACKX_ENOMEM;
    }

    n->start = 0;
    n->count = 1;
    RbLinkNode(&n->rbn, NULL, new);
    RbInsertColor(&n->rbn, &t->root);
    t->numberNode++;
    return NSTACKX_EOK;
}

LinkStructBase *LinkMapInit(int32_t type)
{
    LinkStructBase *b = NULL;
    size_t sz;

    sz = type == DFILE_SESSION_TYPE_SERVER ? sizeof(Tree) : sizeof(Vector);
    b = MemCalloc(1, sz);
    if (b) {
        if (type == DFILE_SESSION_TYPE_CLIENT) {
            Vector *v = TYPE_CAST(Vector *, b);
            v->lastSequence = 1;
            b->destructor = VectorDestructor;
        } else {
            if (TreeInit(b) != NSTACKX_EOK) {
                MemFree(b);
                return NULL;
            }
            b->destructor = TreeDestructor;
        }
        if (PthreadMutexInit(&b->mutex, NULL)) {
            MemFree(b);
            b = NULL;
        }
    }
    return b;
}

void LinkMapClean(LinkStructBase *b)
{
    if (PthreadMutexLock(&b->mutex)) {
        DFILE_LOGE(TAG, "PthreadMutexLock failed");
        return;
    }
    b->destructor(b);
    if (PthreadMutexUnlock(&b->mutex)) {
        DFILE_LOGE(TAG, "PthreadMutexUnlock failed");
        return;
    }
    PthreadMutexDestroy(&b->mutex);
    MemFree(b);
}

static void EraseEntry(Vector *v, Entry *victim)
{
    Entry *next = victim + 1;
    size_t size = (size_t)(uintptr_t)v->tail - (size_t)(uintptr_t)next;

    if (size > 0 && memmove_s(victim, size + sizeof(Entry), next, size) != EOK) {
        return;
    }
    v->tail--;
}

UNUSED static void TryMerge(Vector *v, Entry *e)
{
    Entry *next = e + 1;

    if (e == VectorBack(v)) {
        return;
    }

    if (e->tid == next->tid && e->fid == next->fid) {
        if (e->start + e->count < next->start || e->bseq + e->count != next->bseq) {
            return;
        }
        e->count += next->count;
        EraseEntry(v, next);
    }
}

uint32_t LinkAddSeqOne(LinkStructBase *p, uint16_t tid, uint16_t fid, uint32_t bseq)
{
    Vector *v = TYPE_CAST(Vector *, p);
    Entry *e = NULL;
    uint32_t end, bend, seq;
    int32_t err = NSTACKX_EOK;

    if (PthreadMutexLock(&v->base.mutex)) {
        DFILE_LOGE(TAG, "PthreadMutexLock failed");
        return 0;
    }
    seq = v->lastSequence;
    e = VectorBack(v);
    if (e) {
        end = e->start + e->count;
        bend = e->bseq + e->count;
        if (e->tid == tid && e->fid == fid && end == seq && bend == bseq) {
            e->count++;
            goto L_OUT;
        }
    }

    err = VectorPushBack(v, seq, tid, fid, bseq);

L_OUT:
    if (err == NSTACKX_EOK) {
        v->lastSequence = seq + 1;
    }
    if (PthreadMutexUnlock(&v->base.mutex)) {
        DFILE_LOGE(TAG, "PthreadMutexUnlock failed");
    }
    return err == NSTACKX_EOK ? seq : 0;
}

int32_t LinkQuerySeq(LinkStructBase *p, uint32_t seq, uint16_t *tid, uint16_t *fid, uint32_t *bseq)
{
    Vector *v = TYPE_CAST(Vector *, p);
    Entry *e = NULL;
    uint32_t start;
    int32_t ret = 0;

    if (PthreadMutexLock(&v->base.mutex)) {
        DFILE_LOGE(TAG, "PthreadMutexLock failed");
        return LINK_SEQ_ERROR_MUTEX;
    }
    if (seq >= v->lastSequence) {
        ret = LINK_SEQ_ERROR_TOO_LARGE;
        goto L_OUT;
    }

    e = VectorFind(v, seq);
    if (!e) {
        ret = LINK_SEQ_ERROR_NOT_EXIST;
        goto L_OUT;
    }

    start = e->start;
    if (seq < start || seq >= start + e->count) {
        ret = LINK_SEQ_ERROR_BEYOND_RANGE;
        goto L_OUT;
    }
    *tid = e->tid;
    *fid = e->fid;
    *bseq = e->bseq + seq - start;
L_OUT:
    if (PthreadMutexUnlock(&v->base.mutex)) {
        DFILE_LOGE(TAG, "PthreadMutexUnlock failed");
    }
    return ret;
}

uint32_t LinkQueryLast(LinkStructBase *p, uint16_t *tid, uint16_t *fid, uint32_t *bseq)
{
    Vector *v = TYPE_CAST(Vector *, p);
    uint32_t seq = 1;
    Entry *e = NULL;

    if (PthreadMutexLock(&v->base.mutex)) {
        DFILE_LOGE(TAG, "PthreadMutexLock failed");
        return 0;
    }

    seq = v->lastSequence;
    e = VectorBack(v);
    if (e == NULL) {
        DFILE_LOGE(TAG, "entry is NULL maybe vector is empty");
        goto L_OUT;
    }
    *tid = e->tid;
    *fid = e->fid;
    *bseq = e->bseq + e->count - 1;

L_OUT:
    if (PthreadMutexUnlock(&v->base.mutex)) {
        DFILE_LOGE(TAG, "PthreadMutexUnlock failed");
    }
    return seq - 1;
}

static void DoErase(Vector *v, uint32_t seq)
{
    Entry *e = VectorFind(v, seq);
    Entry *f = VectorFront(v);
    uint32_t end, bseq;

    if (!e) {
        return;
    }
    if (seq <= e->start) {
        return;
    }

    end = e->start + e->count;
    bseq = seq - e->start + e->bseq;
    e->start = seq;
    e->bseq = bseq;
    e->count = end - seq;

    if (e == f) {
        return;
    }
    VectorErase(v, f, e);
}

void LinkEraseSeqUntil(LinkStructBase *p, uint32_t seq)
{
    Vector *v = TYPE_CAST(Vector *, p);

    if (PthreadMutexLock(&v->base.mutex)) {
        DFILE_LOGE(TAG, "PthreadMutexLock failed");
        return;
    }
    if (seq > v->lastSequence) {
        DFILE_LOGE(TAG, "malformed sequence %u lastSequence %u", seq, v->lastSequence);
    } else if (seq == v->lastSequence) {
        VectorClear(v);
    } else {
        DoErase(v, seq);
    }
    if (PthreadMutexUnlock(&v->base.mutex)) {
        DFILE_LOGE(TAG, "PthreadMutexUnlock failed");
    }
}

bool LinkBeyondRange(LinkStructBase *p, uint32_t seq)
{
    Vector *v = TYPE_CAST(Vector *, p);
    bool ret = false;

    if (PthreadMutexLock(&v->base.mutex)) {
        DFILE_LOGE(TAG, "PthreadMutexLock failed");
        return false;
    }
    ret = seq >= v->lastSequence;
    if (PthreadMutexUnlock(&v->base.mutex)) {
        DFILE_LOGE(TAG, "PthreadMutexUnlock failed");
    }
    return ret;
}

bool LinkHaveInterval(LinkStructBase *p)
{
    Tree *t = TYPE_CAST(Tree *, p);
    return t->numberNode > 1;
}

uint32_t LinkNumIntervals(LinkStructBase *p)
{
    Tree *t = TYPE_CAST(Tree *, p);
    return t->numberNode - 1;
}

uint32_t LinkGetIntervals(LinkStructBase *p, LinkSeqInterval **parr, uint32_t *pnr, uint32_t *plast)
{
    Tree *t = TYPE_CAST(Tree *, p);
    struct RbNode *rbn = NULL;
    struct RbNode *next = NULL;
    uint32_t first, nr;
    Node *node = NULL;
    LinkSeqInterval *arr = NULL;

    rbn = RbFirst(&t->root);
    if (!rbn) {
        return 0;
    }
    node = container_of(rbn, Node, rbn);
    first = node->start + node->count;
    nr = t->numberNode - 1;

    if (plast) {
        struct RbNode *last = RbLast(&t->root);
        if (!last) {
            goto L_END;
        }
        node = container_of(last, Node, rbn);
        *plast = node->start + node->count;
    }

    if (pnr) {
        *pnr = nr;
    }
    if (parr) {
        arr = calloc(nr, sizeof(LinkSeqInterval));
        *parr = arr;
        if (!arr) {
            goto L_END;
        }
        for (next = RbNext(rbn); next; rbn = next, next = RbNext(rbn), arr++) {
            node = container_of(rbn, Node, rbn);
            arr->start = node->start + node->count;
            node = container_of(next, Node, rbn);
            arr->count = node->start - arr->start;
        }
    }

L_END:
    return first;
}

static void MergeNode(Node *node, Tree *t)
{
    uint32_t end = node->start + node->count;
    struct RbNode *rbn = RbNext(&node->rbn);
    Node *next = NULL;

    if (!rbn) {
        return;
    }

    next = container_of(rbn, Node, rbn);
    if (next->start != end) {
        return;
    }

    node->count += next->count;
    RbErase(rbn, &t->root);
    MemFree(next);
    t->numberNode--;
}

int32_t LinkReceiveFrame(LinkStructBase *p, uint32_t seq)
{
    Tree *t = TYPE_CAST(Tree *, p);
    struct RbNode **new = &t->root.node;
    struct RbNode *parent = NULL;
    Node *node = NULL;
    uint32_t start, end;

    while (*new) {
        parent = *new;
        node = container_of(parent, Node, rbn);
        start = node->start;
        end = start + node->count;
        if (seq < start) {
            new = &parent->left;
        } else if (seq > end) {
            new = &parent->right;
        } else if  (seq == end) {
            node->count++;
            MergeNode(node, t);
            return 0;
        } else {
            return LINK_SEQ_ERROR_DUPLICATE;
        }
    }
    node = MemAlloc(sizeof(*node));
    if (!node) {
        DFILE_LOGE(TAG, "malloc failed size %zu", sizeof(*node));
        return LINK_SEQ_ERROR_NO_MEMORY;
    }
    node->start = seq;
    node->count = 1;

    RbLinkNode(&node->rbn, parent, new);
    RbInsertColor(&node->rbn, &t->root);
    t->numberNode++;
    // corner case
    // [1, 2) and [2, 3), if [2, 3) is created first and [1, 2) is created afterwards,
    // these two nodes will not be able to merge
    MergeNode(node, t);
    return 0;
}

void DeleteSeqInRbtree(LinkStructBase *p, uint32_t seq)
{
    Tree *t = TYPE_CAST(Tree *, p);
    struct RbNode **new = &t->root.node;
    struct RbNode *parent = NULL;
    Node *node = NULL;
    uint32_t start, end;
    int32_t ret;

    while (*new) {
        parent = *new;
        node = container_of(parent, Node, rbn);
        start = node->start;
        end = start + node->count;
        if (seq < start) {
            new = &parent->left;
        } else if (seq >= end) {
            new = &parent->right;
        } else {
            break;
        }
    }

    if (*new == NULL) {
        return;
    }

    DFILE_LOGE(TAG, "node count %u node start is %u frame count is %u seq %u",
        t->numberNode, node->start, node->count, seq);

    if (node->count == 1) {
        RbErase(&node->rbn, &(t->root));
        t->numberNode--;
        return;
    }

    if (seq == start) {
        node->start++;
        node->count--;
        return;
    } else if (seq == end - 1) {
        node->count--;
        return;
    }

    node->count = seq - start;
    for (uint32_t index = seq + 1; index < end; index++) {
        ret = LinkReceiveFrame(p, index);
        if (ret != 0) {
            return;
        }
    }

    return;
}

