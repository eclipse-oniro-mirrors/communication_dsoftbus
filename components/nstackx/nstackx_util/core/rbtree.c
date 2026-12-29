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

#include "rbtree.h"

static inline void RbSetBlack(struct RbNode *n)
{
    n->parentColor |= RB_BLACK;
}

static inline void RbChangeChild(struct RbNode *old, struct RbNode *new,
                                 struct RbNode *p, struct RbRoot *root)
{
    if (p) {
        if (p->left == old) {
            p->left = new;
        } else {
            p->right = new;
        }
    } else {
        root->node = new;
    }
}

static inline void RbRotateSetParents(struct RbNode *old, struct RbNode *new,
                                      struct RbRoot *root, unsigned int color)
{
    struct RbNode *p = RB_PARENT(old);
    new->parentColor = old->parentColor;
    RbSetParentColor(old, new, color);
    RbChangeChild(old, new, p, root);
}

#define INSERT_CASE1(n, p, u, g)    \
    do {        \
        RbSetParentColor(p, g, RB_BLACK);   \
        RbSetParentColor(u, g, RB_BLACK);   \
        n = g;                              \
        p = RB_PARENT(n);                   \
        RbSetParentColor(n, p, RB_RED);     \
    } while (0)

#define INSERT_CASE2(s, p, g, root)    \
    do {        \
        s = (p)->right;                           \
        (g)->left = s;                            \
        (p)->right = g;                           \
        if (s) {                                  \
            RbSetParentColor(s, g, RB_BLACK);     \
        }                                         \
        RbRotateSetParents(g, p, root, RB_RED);   \
    } while (0)

#define INSERT_CASE2_SYM(s, p, g, root)     \
    do {        \
        s = (p)->left;                            \
        (g)->right = s;                           \
        (p)->left = g;                            \
        if (s) {                                  \
            RbSetParentColor(s, g, RB_BLACK);     \
        }                                         \
        RbRotateSetParents(g, p, root, RB_RED);   \
    } while (0)

#define INSERT_CASE3(n, p, g, root)      \
    do {        \
        (p)->right = (n)->left;                         \
        if ((n)->left) {                                \
            RbSetParentColor((n)->left, p, RB_BLACK);   \
        }                                               \
        (n)->left = p;                                  \
        RbSetParent(p, n);                              \
        struct RbNode *gg = RB_PARENT(g);               \
        RbSetParentColor(n, gg, RB_BLACK);              \
        RbChangeChild(g, n, gg, root);                  \
        (g)->left = (n)->right;                         \
        if ((n)->right) {                               \
            RbSetParentColor((n)->right, g, RB_BLACK);  \
        }                                               \
        (n)->right = g;                                 \
        RbSetParentColor(g, n, RB_RED);                 \
    } while (0)

#define INSERT_CASE3_SYM(n, p, g, root)      \
    do {        \
        (p)->left = (n)->right;                         \
        if ((n)->right) {                               \
            RbSetParentColor((n)->right, p, RB_BLACK);  \
        }                                               \
        (n)->right = p;                                 \
        RbSetParent(p, n);                              \
        struct RbNode *gg = RB_PARENT(g);               \
        RbSetParentColor(n, gg, RB_BLACK);              \
        RbChangeChild(g, n, gg, root);                  \
        (g)->right = (n)->left;                         \
        if ((n)->left) {                                \
            RbSetParentColor((n)->left, g, RB_BLACK);   \
        }                                               \
        (n)->left = g;                                  \
        RbSetParentColor(g, n, RB_RED);                 \
    } while (0)

void RbInsertColor(struct RbNode *n, struct RbRoot *root)
{
    struct RbNode *p = NULL;
    struct RbNode *g = NULL;
    struct RbNode *u = NULL;
    struct RbNode *s = NULL;

    p = RB_PARENT(n);
    while (1) {
        if (unlikely(!p)) {
            RbSetParentColor(n, NULL, RB_BLACK);
            break;
        }

        if (RB_IS_BLACK(p)) {
            break;
        }

        g = RB_PARENT(p);
        if (p == g->left) {
            u = g->right;
            if (u && RB_IS_RED(u)) {
                INSERT_CASE1(n, p, u, g);
                continue;
            }

            if (n == p->left) {
                INSERT_CASE2(s, p, g, root);
                break;
            }

            INSERT_CASE3(n, p, g, root);
        } else {
            u = g->left;
            if (u && RB_IS_RED(u)) {
                INSERT_CASE1(n, p, u, g);
                continue;
            }

            if (n == p->right) {
                INSERT_CASE2_SYM(s, p, g, root);
                break;
            }

            INSERT_CASE3_SYM(n, p, g, root);
        }
    }
}

#define ERASE_CASE1(c1, s, p, root)       \
    do {        \
        c1 = (s)->left;                             \
        (p)->right = c1;                            \
        (s)->left = p;                              \
        RbSetParentColor(c1, p, RB_BLACK);          \
        RbRotateSetParents(p, s, root, RB_RED);     \
        s = c1;                                     \
    } while (0)

#define ERASE_CASE1_SYM(c1, s, p, root)       \
    do {        \
        c1 = (s)->right;                        \
        (p)->left = c1;                         \
        (s)->right = p;                         \
        RbSetParentColor(c1, p, RB_BLACK);      \
        RbRotateSetParents(p, s, root, RB_RED); \
        s = c1;                                 \
    } while (0)

#define ERASE_CASE2(n, s, p)       \
    do {        \
        RbSetParentColor(s, p, RB_RED);         \
        if (RB_IS_RED(p)) {                     \
            RbSetBlack(p);                      \
        } else {                                \
            n = p;                              \
            p = RB_PARENT(n);                   \
            if (p) {                            \
                goto L_S;                       \
            }                                   \
        }                                       \
    } while (0)

#define ERASE_CASE2_SYM(n, s, p)    \
    do {        \
        RbSetParentColor(s, p, RB_RED);         \
        if (RB_IS_RED(p)) {                     \
            RbSetBlack(p);                      \
        } else {                                \
            n = p;                              \
            p = RB_PARENT(n);                   \
            if (p) {                            \
                goto L_S;                       \
            }                                   \
        }                                       \
    } while (0)

#define ERASE_CASE3(c1, c2, s, p)       \
    do {        \
        c1 = (c2)->right;                           \
        (s)->left = c1;                             \
        (c2)->right = s;                            \
        (p)->right = c2;                            \
        if (c1) {                                   \
            RbSetParentColor(c1, s, RB_BLACK);      \
        }                                           \
        (c1) = (s);                                 \
        s = c2;                                     \
    } while (0)

#define ERASE_CASE3_SYM(c1, c2, s, p)       \
    do {        \
        c1 = (c2)->left;                            \
        (s)->right = c1;                            \
        (c2)->left = s;                             \
        (p)->left = c2;                             \
        if (c1) {                                   \
            RbSetParentColor(c1, s, RB_BLACK);      \
        }                                           \
        (c1) = (s);                                 \
        s = c2;                                     \
    } while (0)

#define ERASE_CASE4(c1, c2, s, p, root)       \
    do {        \
        c2 = (s)->left;                             \
        (p)->right = c2;                            \
        (s)->left = p;                              \
        RbSetParentColor(c1, s, RB_BLACK);          \
        if (c2) {                                   \
            RbSetParent(c2, p);                     \
        }                                           \
        RbRotateSetParents(p, s, root, RB_BLACK);   \
    } while (0)

#define ERASE_CASE4_SYM(c1, c2, s, p, root)       \
    do {        \
        c2 = (s)->right;                            \
        (p)->left = c2;                             \
        (s)->right = p;                             \
        RbSetParentColor(c1, s, RB_BLACK);          \
        if (c2) {                                   \
            RbSetParent(c2, p);                     \
        }                                           \
        RbRotateSetParents(p, s, root, RB_BLACK);   \
    } while (0)

static void RbEraseColor(struct RbNode *p, struct RbRoot *root)
{
    struct RbNode *n = NULL;
    struct RbNode *s = NULL;
    struct RbNode *c1 = NULL;
    struct RbNode *c2 = NULL;

    while (1) {
L_S:
        s = p->right;
        if (n != s) {
            if (RB_IS_RED(s)) {
                ERASE_CASE1(c1, s, p, root);
            }
            c1 = s->right;
            if (!c1 || RB_IS_BLACK(c1)) {
                c2 = s->left;
                if (!c2 || RB_IS_BLACK(c2)) {
                    ERASE_CASE2(n, s, p);
                    break;
                }
                ERASE_CASE3(c1, c2, s, p);
            }
            ERASE_CASE4(c1, c2, s, p, root);
            break;
        } else {
            s = p->left;
            if (RB_IS_RED(s)) {
                ERASE_CASE1_SYM(c1, s, p, root);
            }
            c1 = s->left;
            if (!c1 || RB_IS_BLACK(c1)) {
                c2 = s->right;
                if (!c2 || RB_IS_BLACK(c2)) {
                    ERASE_CASE2_SYM(n, s, p);
                    break;
                }
                ERASE_CASE3_SYM(c1, c2, s, p);
            }
            ERASE_CASE4_SYM(c1, c2, s, p, root);
            break;
        }
    }
}

static void RbEraseNoLeft(struct RbNode *n, struct RbRoot *root)
{
    struct RbNode *p = RB_PARENT(n);
    struct RbNode *c = n->right;

    RbChangeChild(n, c, p, root);
    if (c) {
        c->parentColor = n->parentColor;
    } else {
        if (RB_IS_BLACK(n) && p) {
            RbEraseColor(p, root);
        }
    }
}

static void RbEraseNoRight(struct RbNode *n, struct RbRoot *root)
{
    struct RbNode *p = RB_PARENT(n);
    struct RbNode *c = n->left;

    RbChangeChild(n, c, p, root);
    c->parentColor = n->parentColor;
}

static void RbEraseCase(struct RbNode *n, struct RbRoot *root)
{
    struct RbNode *p = RB_PARENT(n);
    struct RbNode *c = n->right;
    struct RbNode *successor = NULL;
    struct RbNode *child = NULL;
    struct RbNode *parent = NULL;

    if (!c->left) {
        successor = c;
        parent = successor;
        child = successor->right;
    } else {
        successor = c->left;
        parent = c;
        while (successor->left) {
            parent = successor;
            successor = parent->left;
        }
        child = successor->right;
        parent->left = child;
        successor->right = c;
        RbSetParent(c, successor);
    }
    successor->left = n->left;
    RbSetParent(n->left, successor);
    RbChangeChild(n, successor, p, root);
    if (child) {
        successor->parentColor = n->parentColor;
        RbSetParentColor(child, parent, RB_BLACK);
    } else {
        unsigned long pc = successor->parentColor;
        successor->parentColor = n->parentColor;
        if ((RB_COLOR(pc) == RB_BLACK) && parent) {
            RbEraseColor(parent, root);
        }
    }
}

void RbErase(struct RbNode *n, struct RbRoot *root)
{
    if (!n->left) {
        RbEraseNoLeft(n, root);
    } else if (!n->right) {
        RbEraseNoRight(n, root);
    } else {
        RbEraseCase(n, root);
    }
}

struct RbNode *RbFirstInternal(const struct RbRoot *root)
{
    struct RbNode *n = root->node;

    if (!n) {
        return NULL;
    }
    while (n->left) {
        n = n->left;
    }
    return n;
}

struct RbNode *RbLastInternal(const struct RbRoot *root)
{
    struct RbNode *n = root->node;

    if (!n) {
        return NULL;
    }
    while (n->right) {
        n = n->right;
    }
    return n;
}

struct RbNode *RbNextInternal(const struct RbNode *n)
{
    struct RbNode *p = NULL;

    if (n->right) {
        n = n->right;
        while (n->left) {
            n = n->left;
        }
        return (struct RbNode *)n;
    }

    while ((p = RB_PARENT(n)) && n == p->right) {
        n = p;
    }

    return p;
}

struct RbNode *RbPrevInternal(const struct RbNode *n)
{
    struct RbNode *p = NULL;

    if (n->left) {
        n = n->left;
        while (n->right) {
            n = n->right;
        }
        return (struct RbNode *)n;
    }

    while ((p = RB_PARENT(n)) && n == p->left) {
        n = p;
    }

    return p;
}

void RbReplaceNode(struct RbNode *old, struct RbNode *new, struct RbRoot *root)
{
    struct RbNode *p = RB_PARENT(old);

    new->left = old->left;
    new->right = old->right;
    new->parentColor = old->parentColor;

    if (old->left) {
        RbSetParent(old->left, new);
    }
    if (old->right) {
        RbSetParent(old->right, new);
    }

    if (likely(p)) {
        if (p->left == old) {
            p->left = new;
        } else {
            p->right = new;
        }
    } else {
        root->node = new;
    }
}
