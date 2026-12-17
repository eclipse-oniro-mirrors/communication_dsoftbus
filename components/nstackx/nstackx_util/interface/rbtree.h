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

#pragma once

#ifndef NSTACKX_RBTREE_H
#define NSTACKX_RBTREE_H

#include "nstackx_common_header.h"

#ifndef likely
#if defined(__GNUC__) || defined(__clang__)
#define likely(x)  __builtin_expect(!!(x), 1)
#else
#define likely(x)  x
#endif
#endif

#ifndef unlikely
#if defined(__GNUC__) || defined(__clang__)
#define unlikely(x)  __builtin_expect(!!(x), 0)
#else
#define unlikely(x)  x
#endif
#endif

struct RbNode {
    unsigned long parentColor;
    struct RbNode *left;
    struct RbNode *right;
};

struct RbRoot {
    struct RbNode *node;
};

#define RB_RED              0U
#define RB_BLACK            1U
#define RB_COLOR(pc)        ((pc) & 1U)
#define RB_IS_BLACK(n)      (RB_COLOR((n)->parentColor) == RB_BLACK)
#define RB_IS_RED(n)        (!RB_IS_BLACK(n))
#define RB_PARENT(n)        ((struct RbNode *)(uintptr_t)((n)->parentColor & ~3UL))

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Make *p* the parent of *n*.
 *
 * @param n
 *   The RbNode to be the child.
 * @param p
 *   The RbNode to be the parent.
 */
static inline void RbSetParent(struct RbNode *n, struct RbNode *p)
{
    n->parentColor = RB_COLOR(n->parentColor) | (unsigned long)(uintptr_t)p;
}

/**
 * Make *p* the parent of *n* & set color of *n* to *color*.
 *
 * @param n
 *   The RbNode to be the child and to be re-colored.
 * @param p
 *   The RbNode to be the parent.
 * @param color
 *   The color to color *n*
 */
static inline void RbSetParentColor(struct RbNode *n, struct RbNode *p, unsigned int color)
{
    n->parentColor = (unsigned long)(uintptr_t)p | color;
}

/**
 * Insert *n* to the position of *rb_link* and set its parent to *p*.
 *
 * Note that *n* is inserted as a red RbNode.
 *
 * @param n
 *   The RbNode to be linked.
 * @param p
 *   The RbNode to be the parent.
 * @param link
 *   The pointer to which *n* will be linked.
 */
static inline void RbLinkNode(struct RbNode *n, struct RbNode *p, struct RbNode **link)
{
    n->parentColor = (unsigned long)(uintptr_t)p;
    n->left = n->right = NULL;
    *link = n;
}

NSTACKX_EXPORT void RbInsertColor(struct RbNode *node, struct RbRoot *root);

NSTACKX_EXPORT void RbErase(struct RbNode *node, struct RbRoot *root);

NSTACKX_EXPORT void RbReplaceNode(struct RbNode *old, struct RbNode *node, struct RbRoot *root);

NSTACKX_EXPORT struct RbNode *RbNextInternal(const struct RbNode *node);
NSTACKX_EXPORT struct RbNode *RbPrevInternal(const struct RbNode *node);
NSTACKX_EXPORT struct RbNode *RbFirstInternal(const struct RbRoot *root);
NSTACKX_EXPORT struct RbNode *RbLastInternal(const struct RbRoot *root);

static inline struct RbNode *RbNext(const struct RbNode *node)
{
    return node ? RbNextInternal(node) : NULL;
}

static inline struct RbNode *RbPrev(const struct RbNode *node)
{
    return node ? RbPrevInternal(node) : NULL;
}

static inline struct RbNode *RbFirst(const struct RbRoot *root)
{
    return root ? RbFirstInternal(root) : NULL;
}

static inline struct RbNode *RbLast(const struct RbRoot *root)
{
    return root ? RbLastInternal(root) : NULL;
}

#ifdef __cplusplus
}
#endif

#endif // __RBTREE_H__
