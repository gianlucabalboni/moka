#ifndef MOKA_RUNTIME_H
#define MOKA_RUNTIME_H

#ifdef __APPLE__
#ifndef _DARWIN_C_SOURCE
#define _DARWIN_C_SOURCE 1
#endif
#endif
#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#ifdef _WIN32
#ifndef __USE_MINGW_ANSI_STDIO
#define __USE_MINGW_ANSI_STDIO 1
#endif
#endif

#include <errno.h>
#include <math.h>
#include <pthread.h>
#include <setjmp.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/types.h>
#include <unistd.h>
#endif

/* =========================================================================
 * Mark-and-Sweep Garbage Collector with Shadow Stack
 * ========================================================================= */

typedef enum
{
    OBJ_INSTANCE = 0,
    OBJ_VAL_ARRAY = 1,  /* Primitive elements (int, byte, boolean) */
    OBJ_REF_ARRAY = 2,  /* Reference elements (Obj*) */
    OBJ_IFACE_ARRAY = 3 /* Interface fat-pointer elements { void* obj; void* vtable; } */
} ObjType;

typedef struct RtTypeInfo
{
    const char *name;
    int32_t ptr_count;
    const size_t *ptr_offsets;
    const void *vtable;
    const struct RtTypeInfo *super;
    int32_t iface_count;
    const struct RtTypeInfo *const *interfaces;
    const void *const *iface_vtables;
} RtTypeInfo;

typedef struct Obj
{
    ObjType type;
    bool marked;
    bool has_monitor;
    size_t alloc_size;
    const RtTypeInfo *type_info;
    struct Obj *next;
} Obj;

typedef struct RtArray
{
    Obj header;
    int32_t length;
    int32_t elem_size;
    uint8_t data[];
} RtArray;

typedef struct RtShadowFrame
{
    struct RtShadowFrame *prev;
    int32_t count;
    void **slots;
} RtShadowFrame;

typedef struct RtExceptionFrame
{
    jmp_buf env;
    struct RtExceptionFrame *prev;
    RtShadowFrame *saved_shadow_stack;
    size_t saved_temp_top;
    void *exception;
} RtExceptionFrame;

typedef struct RtThreadLaunch
{
    void *obj;
    void (*run_fn)(void *);
    struct RtThreadLaunch *next;
} RtThreadLaunch;

typedef struct RtThreadNode
{
    RtShadowFrame *volatile *shadow_stack_ptr;
    RtExceptionFrame *volatile *exc_top_ptr;
    Obj **volatile *temp_roots_ptr;
    volatile size_t *temp_top_ptr;
    volatile int32_t in_native_wait;
    struct RtThreadNode *next;
} RtThreadNode;

/* Optional runtime exception factories registered by Codegen in main() */
typedef void *(*RtExcFactory)(const char *msg);
static RtExcFactory rt_npe_factory = NULL;
static RtExcFactory rt_oob_factory = NULL;
static RtExcFactory rt_cce_factory = NULL;
static RtExcFactory rt_iae_factory = NULL;

/* Global & thread-local GC & runtime state */
static Obj *rt_all_objects = NULL;
static _Thread_local RtShadowFrame *rt_shadow_stack = NULL;
static _Thread_local RtExceptionFrame *rt_exc_top = NULL;
static _Thread_local Obj **rt_temp_roots = NULL;
static _Thread_local size_t rt_temp_top = 0;
static _Thread_local size_t rt_temp_cap = 0;
static _Thread_local RtThreadNode *rt_current_thread_node = NULL;
static RtThreadNode *rt_thread_list = NULL;
static RtThreadLaunch *rt_pending_launches = NULL;
static pthread_mutex_t rt_gc_mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t rt_stw_mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t rt_stw_cond = PTHREAD_COND_INITIALIZER;
static atomic_int rt_stw_requested = 0;
static int rt_stw_paused_count = 0;

static atomic_size_t rt_num_objects = 0;
static atomic_size_t rt_bytes_allocated = 0;
static size_t rt_gc_threshold = 1024;
static size_t rt_gc_byte_threshold = 4 * 1024 * 1024;
static size_t rt_total_collections = 0;
static size_t rt_total_freed = 0;
static Obj **rt_gc_worklist = NULL;
static size_t rt_gc_worklist_cap = 0;
static int rt_cli_argc = 0;
static char **rt_cli_argv = NULL;
static void **rt_static_roots = NULL;
static size_t rt_static_root_count = 0;
static size_t rt_static_root_cap = 0;

static inline void rt_monitor_destroy_for(void *obj);
static inline void rt_monitor_shutdown(void);
static inline void rt_mutex_shutdown(void);
static inline void rt_throw(void *exc);

static inline void rt_throw_or_die(RtExcFactory factory, const char *fallback_kind, const char *msg)
{
    if (factory != NULL)
    {
        void *exc = factory(msg);
        rt_throw(exc);
    }
    fprintf(stderr, "moka runtime error: %s: %s\n", fallback_kind, msg);
    exit(1);
}

static inline void rt_thread_register(RtThreadNode *node)
{
    node->shadow_stack_ptr = (RtShadowFrame *volatile *)&rt_shadow_stack;
    node->exc_top_ptr = (RtExceptionFrame *volatile *)&rt_exc_top;
    node->temp_roots_ptr = (Obj **volatile *)&rt_temp_roots;
    node->temp_top_ptr = (volatile size_t *)&rt_temp_top;
    node->in_native_wait = 0;
    pthread_mutex_lock(&rt_gc_mutex);
    node->next = rt_thread_list;
    rt_thread_list = node;
    pthread_mutex_unlock(&rt_gc_mutex);
    rt_current_thread_node = node;
}

static inline void rt_thread_unregister(RtThreadNode *node)
{
    pthread_mutex_lock(&rt_stw_mutex);
    pthread_mutex_lock(&rt_gc_mutex);
    RtThreadNode **cur = &rt_thread_list;
    while (*cur != NULL)
    {
        if (*cur == node)
        {
            *cur = node->next;
            break;
        }
        cur = &(*cur)->next;
    }
    pthread_mutex_unlock(&rt_gc_mutex);
    if (rt_temp_roots != NULL)
    {
        free(rt_temp_roots);
        rt_temp_roots = NULL;
        rt_temp_top = 0;
        rt_temp_cap = 0;
    }
    rt_current_thread_node = NULL;
    pthread_cond_broadcast(&rt_stw_cond);
    pthread_mutex_unlock(&rt_stw_mutex);
}

static inline void rt_gc_enter_blocking(void)
{
    if (!rt_current_thread_node)
        return;
    pthread_mutex_lock(&rt_stw_mutex);
    rt_current_thread_node->in_native_wait = 1;
    pthread_cond_broadcast(&rt_stw_cond);
    pthread_mutex_unlock(&rt_stw_mutex);
}

static inline void rt_gc_leave_blocking(void)
{
    if (!rt_current_thread_node)
        return;
    pthread_mutex_lock(&rt_stw_mutex);
    while (atomic_load(&rt_stw_requested))
    {
        pthread_cond_wait(&rt_stw_cond, &rt_stw_mutex);
    }
    rt_current_thread_node->in_native_wait = 0;
    pthread_mutex_unlock(&rt_stw_mutex);
}

static inline void rt_init(int argc, char **argv)
{
    static RtThreadNode main_node;
    rt_all_objects = NULL;
    rt_shadow_stack = NULL;
    rt_exc_top = NULL;
    atomic_store(&rt_num_objects, 0);
    atomic_store(&rt_bytes_allocated, 0);
    rt_gc_threshold = 1024;
    rt_gc_byte_threshold = 4 * 1024 * 1024;
    rt_total_collections = 0;
    rt_total_freed = 0;
    rt_cli_argc = argc;
    rt_cli_argv = argv;
    rt_static_roots = NULL;
    rt_static_root_count = 0;
    rt_static_root_cap = 0;
    rt_thread_list = NULL;
    rt_pending_launches = NULL;
    rt_thread_register(&main_node);
}

static inline void rt_gc_add_static_root(void *slot)
{
    if (rt_static_root_count >= rt_static_root_cap)
    {
        size_t new_cap = rt_static_root_cap == 0 ? 16 : rt_static_root_cap * 2;
        void **nr = (void **)realloc(rt_static_roots, new_cap * sizeof(void *));
        if (!nr)
        {
            fprintf(stderr, "moka runtime error: out of memory\n");
            exit(1);
        }
        rt_static_roots = nr;
        rt_static_root_cap = new_cap;
    }
    rt_static_roots[rt_static_root_count++] = slot;
}

static inline void rt_gc_worklist_push(Obj *obj, size_t *top)
{
    if (!obj || obj->marked)
    {
        return;
    }
    obj->marked = true;
    if (*top >= rt_gc_worklist_cap)
    {
        size_t new_cap = rt_gc_worklist_cap == 0 ? 1024 : rt_gc_worklist_cap * 2;
        Obj **nw = (Obj **)realloc(rt_gc_worklist, new_cap * sizeof(Obj *));
        if (!nw)
        {
            fprintf(stderr, "moka runtime error: out of memory in GC mark worklist\n");
            exit(1);
        }
        rt_gc_worklist = nw;
        rt_gc_worklist_cap = new_cap;
    }
    rt_gc_worklist[(*top)++] = obj;
}

static inline void rt_gc_drain_worklist(size_t top)
{
    while (top > 0)
    {
        Obj *obj = rt_gc_worklist[--top];
        if (obj->type == OBJ_INSTANCE && obj->type_info)
        {
            for (int32_t i = 0; i < obj->type_info->ptr_count; i++)
            {
                size_t off = obj->type_info->ptr_offsets[i];
                Obj *child = NULL;
                memcpy(&child, (const uint8_t *)obj + off, sizeof(Obj *));
                rt_gc_worklist_push(child, &top);
            }
        }
        else if (obj->type == OBJ_REF_ARRAY)
        {
            RtArray *arr = (RtArray *)obj;
            for (int32_t i = 0; i < arr->length; i++)
            {
                Obj *child = NULL;
                memcpy(&child, arr->data + (size_t)i * sizeof(Obj *), sizeof(Obj *));
                rt_gc_worklist_push(child, &top);
            }
        }
        else if (obj->type == OBJ_IFACE_ARRAY)
        {
            RtArray *arr = (RtArray *)obj;
            for (int32_t i = 0; i < arr->length; i++)
            {
                Obj *child = NULL;
                memcpy(&child, arr->data + (size_t)i * (size_t)arr->elem_size, sizeof(Obj *));
                rt_gc_worklist_push(child, &top);
            }
        }
    }
}

static inline void rt_gc_mark_roots(void)
{
    size_t work_top = 0;
    for (RtThreadNode *tn = rt_thread_list; tn != NULL; tn = tn->next)
    {
        for (RtShadowFrame *f = *tn->shadow_stack_ptr; f != NULL; f = f->prev)
        {
            for (int32_t i = 0; i < f->count; i++)
            {
                if (f->slots[i] != NULL)
                {
                    Obj *obj = NULL;
                    memcpy(&obj, f->slots[i], sizeof(Obj *));
                    rt_gc_worklist_push(obj, &work_top);
                }
            }
        }
        for (RtExceptionFrame *ef = *tn->exc_top_ptr; ef != NULL; ef = ef->prev)
        {
            if (ef->exception != NULL)
            {
                rt_gc_worklist_push((Obj *)ef->exception, &work_top);
            }
        }
        if (tn->temp_roots_ptr != NULL && tn->temp_top_ptr != NULL)
        {
            Obj **troots = *tn->temp_roots_ptr;
            size_t ttop = *tn->temp_top_ptr;
            for (size_t ti = 0; ti < ttop; ti++)
            {
                rt_gc_worklist_push(troots[ti], &work_top);
            }
        }
    }
    for (RtThreadLaunch *pl = rt_pending_launches; pl != NULL; pl = pl->next)
    {
        if (pl->obj != NULL)
        {
            rt_gc_worklist_push((Obj *)pl->obj, &work_top);
        }
    }
    for (size_t i = 0; i < rt_static_root_count; i++)
    {
        if (rt_static_roots[i] != NULL)
        {
            Obj *obj = NULL;
            memcpy(&obj, rt_static_roots[i], sizeof(Obj *));
            rt_gc_worklist_push(obj, &work_top);
        }
    }
    rt_gc_drain_worklist(work_top);
}

static inline void rt_gc_sweep(void)
{
    Obj **cur = &rt_all_objects;
    while (*cur != NULL)
    {
        Obj *obj = *cur;
        if (!obj->marked)
        {
            *cur = obj->next;
            if (obj->has_monitor)
            {
                rt_monitor_destroy_for(obj);
            }
            atomic_fetch_sub(&rt_bytes_allocated, obj->alloc_size);
            free(obj);
            atomic_fetch_sub(&rt_num_objects, 1);
            rt_total_freed++;
        }
        else
        {
            obj->marked = false;
            cur = &obj->next;
        }
    }
}

static inline void rt_gc_safepoint_park_locked(void)
{
    rt_stw_paused_count++;
    pthread_cond_broadcast(&rt_stw_cond);
    while (atomic_load(&rt_stw_requested))
    {
        pthread_cond_wait(&rt_stw_cond, &rt_stw_mutex);
    }
    rt_stw_paused_count--;
}

static inline void rt_gc_collect(void)
{
    pthread_mutex_lock(&rt_stw_mutex);
    if (atomic_load(&rt_stw_requested))
    {
        rt_gc_safepoint_park_locked();
        pthread_mutex_unlock(&rt_stw_mutex);
        return;
    }
    atomic_store(&rt_stw_requested, 1);
    while (1)
    {
        int other_running = 0;
        pthread_mutex_lock(&rt_gc_mutex);
        for (RtThreadNode *tn = rt_thread_list; tn != NULL; tn = tn->next)
        {
            if (tn != rt_current_thread_node && !tn->in_native_wait)
            {
                other_running++;
            }
        }
        pthread_mutex_unlock(&rt_gc_mutex);
        if (rt_stw_paused_count >= other_running)
        {
            break;
        }
        pthread_cond_wait(&rt_stw_cond, &rt_stw_mutex);
    }

    pthread_mutex_lock(&rt_gc_mutex);
    rt_gc_mark_roots();
    rt_gc_sweep();
    rt_total_collections++;
    size_t live = atomic_load(&rt_num_objects);
    rt_gc_threshold = live * 2;
    if (rt_gc_threshold < 256)
    {
        rt_gc_threshold = 256;
    }
    size_t live_bytes = atomic_load(&rt_bytes_allocated);
    rt_gc_byte_threshold = live_bytes * 2;
    if (rt_gc_byte_threshold < 1024 * 1024)
    {
        rt_gc_byte_threshold = 1024 * 1024;
    }
    pthread_mutex_unlock(&rt_gc_mutex);

    atomic_store(&rt_stw_requested, 0);
    pthread_cond_broadcast(&rt_stw_cond);
    pthread_mutex_unlock(&rt_stw_mutex);
}

static inline void rt_gc_maybe_collect(void)
{
    if (atomic_load(&rt_stw_requested))
    {
        pthread_mutex_lock(&rt_stw_mutex);
        if (atomic_load(&rt_stw_requested))
        {
            rt_gc_safepoint_park_locked();
        }
        pthread_mutex_unlock(&rt_stw_mutex);
    }
    if (atomic_load(&rt_num_objects) >= rt_gc_threshold ||
        atomic_load(&rt_bytes_allocated) >= rt_gc_byte_threshold)
    {
        rt_gc_collect();
    }
}

static inline int32_t rt_gc_live_objects(void)
{
    return (int32_t)atomic_load(&rt_num_objects);
}

static inline int32_t rt_gc_collections(void)
{
    return (int32_t)rt_total_collections;
}

static inline int32_t rt_gc_freed_objects(void)
{
    return (int32_t)rt_total_freed;
}

static inline void rt_shutdown(void)
{
    rt_monitor_shutdown();
    rt_mutex_shutdown();
    Obj *obj = rt_all_objects;
    while (obj)
    {
        Obj *next = obj->next;
        free(obj);
        obj = next;
    }
    rt_all_objects = NULL;
    rt_shadow_stack = NULL;
    atomic_store(&rt_num_objects, 0);
    atomic_store(&rt_bytes_allocated, 0);
    free(rt_gc_worklist);
    rt_gc_worklist = NULL;
    rt_gc_worklist_cap = 0;
    free(rt_static_roots);
    rt_static_roots = NULL;
    rt_static_root_count = 0;
    rt_static_root_cap = 0;
}

static inline void rt_gc_push_temp(Obj *obj)
{
    if (rt_temp_top >= rt_temp_cap)
    {
        size_t new_cap = rt_temp_cap == 0 ? 256 : rt_temp_cap * 2;
        Obj **nr = (Obj **)realloc(rt_temp_roots, new_cap * sizeof(Obj *));
        if (!nr)
        {
            fprintf(stderr, "moka runtime error: out of memory\n");
            exit(1);
        }
        rt_temp_roots = nr;
        rt_temp_cap = new_cap;
    }
    rt_temp_roots[rt_temp_top++] = obj;
}

static inline void *rt_alloc_instance(size_t size, const RtTypeInfo *type_info)
{
    Obj *obj = (Obj *)calloc(1, size);
    if (!obj)
    {
        fprintf(stderr, "moka runtime error: out of memory allocating %lu bytes\n", (unsigned long)size);
        exit(1);
    }
    obj->type = OBJ_INSTANCE;
    obj->marked = false;
    obj->has_monitor = false;
    obj->alloc_size = size;
    obj->type_info = type_info;
    rt_gc_push_temp(obj);
    pthread_mutex_lock(&rt_gc_mutex);
    obj->next = rt_all_objects;
    rt_all_objects = obj;
    atomic_fetch_add(&rt_num_objects, 1);
    atomic_fetch_add(&rt_bytes_allocated, size);
    pthread_mutex_unlock(&rt_gc_mutex);
    return obj;
}

static inline void *rt_alloc_obj(size_t size, ObjType type)
{
    Obj *obj = (Obj *)calloc(1, size);
    if (!obj)
    {
        fprintf(stderr, "moka runtime error: out of memory allocating %lu bytes\n", (unsigned long)size);
        exit(1);
    }
    obj->type = type;
    obj->marked = false;
    obj->has_monitor = false;
    obj->alloc_size = size;
    obj->type_info = NULL;
    rt_gc_push_temp(obj);
    pthread_mutex_lock(&rt_gc_mutex);
    obj->next = rt_all_objects;
    rt_all_objects = obj;
    atomic_fetch_add(&rt_num_objects, 1);
    atomic_fetch_add(&rt_bytes_allocated, size);
    pthread_mutex_unlock(&rt_gc_mutex);
    return obj;
}

static inline RtArray *rt_array_new(int32_t length, int32_t elem_size, bool is_ref)
{
    if (length < 0)
    {
        char buf[96];
        snprintf(buf, sizeof(buf), "negative array length %d", length);
        rt_throw_or_die(rt_iae_factory, "IllegalArgumentException", buf);
        return NULL;
    }
    size_t data_size = (size_t)length * (size_t)elem_size;
    RtArray *arr = (RtArray *)rt_alloc_obj(
        sizeof(RtArray) + data_size,
        is_ref ? OBJ_REF_ARRAY : OBJ_VAL_ARRAY);
    arr->length = length;
    arr->elem_size = elem_size;
    return arr;
}

static inline RtArray *rt_array_new_iface(int32_t length, int32_t elem_size)
{
    if (length < 0)
    {
        char buf[96];
        snprintf(buf, sizeof(buf), "negative array length %d", length);
        rt_throw_or_die(rt_iae_factory, "IllegalArgumentException", buf);
        return NULL;
    }
    size_t data_size = (size_t)length * (size_t)elem_size;
    RtArray *arr = (RtArray *)rt_alloc_obj(
        sizeof(RtArray) + data_size,
        OBJ_IFACE_ARRAY);
    arr->length = length;
    arr->elem_size = elem_size;
    return arr;
}

static inline RtArray *rt_byte_array_from_literal(const char *str, int32_t len)
{
    RtArray *arr = rt_array_new(len, (int32_t)sizeof(uint8_t), false);
    if (len > 0 && str)
    {
        memcpy(arr->data, str, (size_t)len);
    }
    return arr;
}

static inline int32_t rt_bounds_check(RtArray *arr, int32_t index)
{
    if (!arr)
    {
        rt_throw_or_die(rt_npe_factory, "NullPointerException", "null array dereference");
        return 0;
    }
    if (index < 0 || index >= arr->length)
    {
        char buf[128];
        snprintf(buf, sizeof(buf), "array index %d out of bounds (length %d)", index, arr->length);
        rt_throw_or_die(rt_oob_factory, "IndexOutOfBoundsException", buf);
        return 0;
    }
    return index;
}

static inline void *rt_array_elem_ptr(RtArray *arr, int32_t index)
{
    rt_bounds_check(arr, index);
    return arr->data + (size_t)index * (size_t)arr->elem_size;
}

static inline void *rt_null_check(void *ptr, const char *context)
{
    if (!ptr)
    {
        char buf[256];
        snprintf(buf, sizeof(buf), "null pointer dereference (%s)", context ? context : "unknown");
        rt_throw_or_die(rt_npe_factory, "NullPointerException", buf);
        return NULL;
    }
    return ptr;
}

static inline bool rt_is_instance(const void *ptr, const RtTypeInfo *target)
{
    if (!ptr || !target)
    {
        return false;
    }
    const Obj *obj = (const Obj *)ptr;
    const RtTypeInfo *cur = obj->type_info;
    while (cur != NULL)
    {
        if (cur == target)
        {
            return true;
        }
        for (int32_t i = 0; i < cur->iface_count; i++)
        {
            if (cur->interfaces[i] == target)
            {
                return true;
            }
        }
        cur = cur->super;
    }
    return false;
}

static inline void *rt_cast_class(void *ptr, const RtTypeInfo *target)
{
    if (!ptr)
    {
        return NULL;
    }
    if (!rt_is_instance(ptr, target))
    {
        const Obj *obj = (const Obj *)ptr;
        const char *actual = (obj->type_info && obj->type_info->name) ? obj->type_info->name : "unknown";
        const char *expected = (target && target->name) ? target->name : "unknown";
        char buf[256];
        snprintf(buf, sizeof(buf), "cannot cast '%s' to '%s'", actual, expected);
        rt_throw_or_die(rt_cce_factory, "ClassCastException", buf);
        return NULL;
    }
    return ptr;
}

static inline const void *rt_cast_iface_vtable(void *ptr, const RtTypeInfo *target)
{
    if (!ptr)
    {
        return NULL;
    }
    const Obj *obj = (const Obj *)ptr;
    const RtTypeInfo *cur = obj->type_info;
    while (cur != NULL)
    {
        for (int32_t i = 0; i < cur->iface_count; i++)
        {
            if (cur->interfaces[i] == target)
            {
                return cur->iface_vtables[i];
            }
        }
        cur = cur->super;
    }
    const char *actual = (obj->type_info && obj->type_info->name) ? obj->type_info->name : "unknown";
    const char *expected = (target && target->name) ? target->name : "unknown";
    char buf[256];
    snprintf(buf, sizeof(buf), "cannot cast '%s' to '%s'", actual, expected);
    rt_throw_or_die(rt_cce_factory, "ClassCastException", buf);
    return NULL;
}

/* =========================================================================
 * Minimal Native I/O & System Helpers
 * ========================================================================= */

static inline void rt_print_int(int32_t val)
{
    printf("%d\n", val);
}

static inline void rt_print_bool(bool val)
{
    printf("%s\n", val ? "true" : "false");
}

static inline void rt_print_bytes(RtArray *bytes)
{
    if (!bytes)
    {
        return;
    }
    if (bytes->length > 0)
    {
        fwrite(bytes->data, 1, (size_t)bytes->length, stdout);
    }
}

static inline void rt_println_bytes(RtArray *bytes)
{
    rt_print_bytes(bytes);
    putchar('\n');
}

static inline void rt_eprint_bytes(RtArray *bytes)
{
    if (!bytes)
    {
        return;
    }
    if (bytes->length > 0)
    {
        fwrite(bytes->data, 1, (size_t)bytes->length, stderr);
    }
}

static inline RtArray *rt_read_line_bytes(void)
{
    size_t cap = 64;
    size_t len = 0;
    char *buf = (char *)malloc(cap);
    if (!buf)
    {
        fprintf(stderr, "moka runtime error: out of memory\n");
        exit(1);
    }
    int c;
    while ((c = fgetc(stdin)) != EOF)
    {
        if (c == '\n')
        {
            break;
        }
        if (len + 1 >= cap)
        {
            cap *= 2;
            char *nb = (char *)realloc(buf, cap);
            if (!nb)
            {
                free(buf);
                fprintf(stderr, "moka runtime error: out of memory\n");
                exit(1);
            }
            buf = nb;
        }
        buf[len++] = (char)c;
    }
    if (len > 0 && buf[len - 1] == '\r')
    {
        len--;
    }
    RtArray *arr = rt_byte_array_from_literal(buf, (int32_t)len);
    free(buf);
    return arr;
}

static inline int32_t rt_argc(void)
{
    return (int32_t)rt_cli_argc;
}

static inline RtArray *rt_argv_bytes(int32_t index)
{
    if (index < 0 || index >= rt_cli_argc || !rt_cli_argv)
    {
        return rt_array_new(0, (int32_t)sizeof(uint8_t), false);
    }
    const char *s = rt_cli_argv[index];
    int32_t len = (int32_t)strlen(s);
    return rt_byte_array_from_literal(s, len);
}

static inline char *rt_bytes_to_cstr(RtArray *bytes)
{
    if (!bytes)
    {
        fprintf(stderr, "moka runtime error: null path bytes\n");
        exit(1);
    }
    char *cstr = (char *)malloc((size_t)bytes->length + 1);
    if (!cstr)
    {
        fprintf(stderr, "moka runtime error: out of memory\n");
        exit(1);
    }
    if (bytes->length > 0)
    {
        memcpy(cstr, bytes->data, (size_t)bytes->length);
    }
    cstr[bytes->length] = '\0';
    return cstr;
}

static inline RtArray *rt_read_file_bytes(RtArray *path_bytes)
{
    char *path = rt_bytes_to_cstr(path_bytes);
    FILE *f = fopen(path, "rb");
    if (!f)
    {
        free(path);
        return NULL;
    }
    if (fseek(f, 0, SEEK_END) != 0)
    {
        fclose(f);
        free(path);
        return NULL;
    }
    long size = ftell(f);
    if (size < 0)
    {
        fclose(f);
        free(path);
        return NULL;
    }
    rewind(f);

    RtArray *arr = rt_array_new((int32_t)size, (int32_t)sizeof(uint8_t), false);
    if (size > 0)
    {
        size_t nread = fread(arr->data, 1, (size_t)size, f);
        if ((long)nread != size)
        {
            fclose(f);
            free(path);
            return NULL;
        }
    }
    fclose(f);
    free(path);
    return arr;
}

static inline bool rt_write_file_bytes(RtArray *path_bytes, RtArray *data_bytes)
{
    if (!data_bytes)
    {
        return false;
    }
    char *path = rt_bytes_to_cstr(path_bytes);
    FILE *f = fopen(path, "wb");
    if (!f)
    {
        free(path);
        return false;
    }
    bool ok = true;
    if (data_bytes->length > 0)
    {
        size_t written = fwrite(data_bytes->data, 1, (size_t)data_bytes->length, f);
        ok = ((int32_t)written == data_bytes->length);
    }
    fclose(f);
    free(path);
    return ok;
}

static inline void rt_exit(int32_t code)
{
    exit(code);
}

static inline int32_t rt_system(RtArray *cmd_bytes)
{
    char *cmd = rt_bytes_to_cstr(cmd_bytes);
    int rc = system(cmd);
    free(cmd);
    return (int32_t)rc;
}

static inline bool rt_remove_file(RtArray *path_bytes)
{
    char *path = rt_bytes_to_cstr(path_bytes);
    int rc = remove(path);
    free(path);
    return rc == 0;
}

static inline RtArray *rt_long_to_bytes(int64_t v)
{
    char buf[32];
    int n = snprintf(buf, sizeof(buf), "%lld", (long long)v);
    if (n < 0)
        n = 0;
    return rt_byte_array_from_literal(buf, (int32_t)n);
}

static inline RtArray *rt_double_to_bytes(double v)
{
    char buf[64];
    int n = snprintf(buf, sizeof(buf), "%.15g", v);
    if (n < 0)
        n = 0;
    return rt_byte_array_from_literal(buf, (int32_t)n);
}

static inline RtArray *rt_float_to_bytes(float v)
{
    char buf[64];
    int n = snprintf(buf, sizeof(buf), "%.7g", (double)v);
    if (n < 0)
        n = 0;
    return rt_byte_array_from_literal(buf, (int32_t)n);
}

static inline RtArray *rt_char_to_bytes(uint16_t c)
{
    uint8_t buf[3];
    int32_t len = 0;
    if (c < 0x80u)
    {
        buf[0] = (uint8_t)c;
        len = 1;
    }
    else if (c < 0x800u)
    {
        buf[0] = (uint8_t)(0xC0u | (c >> 6));
        buf[1] = (uint8_t)(0x80u | (c & 0x3Fu));
        len = 2;
    }
    else
    {
        buf[0] = (uint8_t)(0xE0u | (c >> 12));
        buf[1] = (uint8_t)(0x80u | ((c >> 6) & 0x3Fu));
        buf[2] = (uint8_t)(0x80u | (c & 0x3Fu));
        len = 3;
    }
    return rt_byte_array_from_literal((const char *)buf, len);
}

static inline void rt_throw(void *exc)
{
    if (!exc)
    {
        rt_throw_or_die(rt_npe_factory, "NullPointerException", "cannot throw null exception");
        return;
    }
    if (!rt_exc_top)
    {
        Obj *obj = (Obj *)exc;
        const char *tname = (obj->type_info && obj->type_info->name) ? obj->type_info->name : "Exception";
        fprintf(stderr, "moka uncaught exception: %s\n", tname);
        exit(1);
    }
    rt_exc_top->exception = exc;
    rt_shadow_stack = rt_exc_top->saved_shadow_stack;
    rt_temp_top = rt_exc_top->saved_temp_top;
    longjmp(rt_exc_top->env, 1);
}

static inline int32_t rt_parse_int(RtArray *bytes, bool *ok)
{
    *ok = false;
    if (!bytes || bytes->length == 0)
    {
        return 0;
    }
    char *s = rt_bytes_to_cstr(bytes);
    if (s[0] == '\0' || s[0] == ' ' || s[0] == '\t' || s[0] == '\n' || s[0] == '\r')
    {
        free(s);
        return 0;
    }
    errno = 0;
    char *end = NULL;
    long val = strtol(s, &end, 10);
    if (errno == ERANGE || end == s || *end != '\0' || val < INT32_MIN || val > INT32_MAX)
    {
        free(s);
        return 0;
    }
    free(s);
    *ok = true;
    return (int32_t)val;
}

static inline int64_t rt_parse_long(RtArray *bytes, bool *ok)
{
    *ok = false;
    if (!bytes || bytes->length == 0)
    {
        return 0;
    }
    char *s = rt_bytes_to_cstr(bytes);
    if (s[0] == '\0' || s[0] == ' ' || s[0] == '\t' || s[0] == '\n' || s[0] == '\r')
    {
        free(s);
        return 0;
    }
    errno = 0;
    char *end = NULL;
    long long val = strtoll(s, &end, 10);
    if (errno == ERANGE || end == s || *end != '\0')
    {
        free(s);
        return 0;
    }
    free(s);
    *ok = true;
    return (int64_t)val;
}

static inline double rt_parse_double(RtArray *bytes, bool *ok)
{
    *ok = false;
    if (!bytes || bytes->length == 0)
    {
        return 0.0;
    }
    char *s = rt_bytes_to_cstr(bytes);
    if (s[0] == '\0' || s[0] == ' ' || s[0] == '\t' || s[0] == '\n' || s[0] == '\r')
    {
        free(s);
        return 0.0;
    }
    errno = 0;
    char *end = NULL;
    double val = strtod(s, &end);
    if (errno == ERANGE || end == s || *end != '\0')
    {
        free(s);
        return 0.0;
    }
    free(s);
    *ok = true;
    return val;
}

static inline bool rt_is_valid_double(RtArray *bytes)
{
    bool ok = false;
    (void)rt_parse_double(bytes, &ok);
    return ok;
}

static inline double rt_parse_double_val(RtArray *bytes)
{
    bool ok = false;
    return rt_parse_double(bytes, &ok);
}

static inline float rt_parse_float(RtArray *bytes, bool *ok)
{
    *ok = false;
    if (!bytes || bytes->length == 0)
    {
        return 0.0f;
    }
    char *s = rt_bytes_to_cstr(bytes);
    if (s[0] == '\0' || s[0] == ' ' || s[0] == '\t' || s[0] == '\n' || s[0] == '\r')
    {
        free(s);
        return 0.0f;
    }
    errno = 0;
    char *end = NULL;
    float val = strtof(s, &end);
    if (errno == ERANGE || end == s || *end != '\0')
    {
        free(s);
        return 0.0f;
    }
    free(s);
    *ok = true;
    return val;
}

static inline bool rt_is_valid_float(RtArray *bytes)
{
    bool ok = false;
    (void)rt_parse_float(bytes, &ok);
    return ok;
}

static inline float rt_parse_float_val(RtArray *bytes)
{
    bool ok = false;
    return rt_parse_float(bytes, &ok);
}

/* =========================================================================
 * Concurrency: Threads, Mutexes & Object Monitors
 * ========================================================================= */

static inline void *rt_thread_entry(void *arg)
{
    RtThreadLaunch *launch = (RtThreadLaunch *)arg;
    void *obj = launch->obj;
    void (*run_fn)(void *) = launch->run_fn;

    RtThreadNode node;
    rt_thread_register(&node);

    void *root_slot = obj;
    void *slots[1] = {&root_slot};
    RtShadowFrame sf = {.prev = NULL, .count = 1, .slots = slots};
    rt_shadow_stack = &sf;

    /* Now that obj is rooted in this thread's shadow stack, unlink launch */
    pthread_mutex_lock(&rt_gc_mutex);
    RtThreadLaunch **cur = &rt_pending_launches;
    while (*cur != NULL)
    {
        if (*cur == launch)
        {
            *cur = launch->next;
            break;
        }
        cur = &(*cur)->next;
    }
    pthread_mutex_unlock(&rt_gc_mutex);
    free(launch);

    run_fn(root_slot);

    rt_shadow_stack = NULL;
    rt_thread_unregister(&node);
    return NULL;
}

static inline int64_t rt_thread_spawn_raw(void *obj, void (*run_fn)(void *))
{
    RtThreadLaunch *launch = (RtThreadLaunch *)malloc(sizeof(RtThreadLaunch));
    if (!launch)
    {
        fprintf(stderr, "moka runtime error: out of memory spawning thread\n");
        exit(1);
    }
    launch->obj = obj;
    launch->run_fn = run_fn;
    pthread_t *th = (pthread_t *)malloc(sizeof(pthread_t));
    if (!th)
    {
        free(launch);
        fprintf(stderr, "moka runtime error: out of memory allocating pthread_t\n");
        exit(1);
    }
    /* Root launch->obj until the new thread registers its own shadow stack */
    pthread_mutex_lock(&rt_gc_mutex);
    launch->next = rt_pending_launches;
    rt_pending_launches = launch;
    pthread_mutex_unlock(&rt_gc_mutex);

    if (pthread_create(th, NULL, rt_thread_entry, launch) != 0)
    {
        pthread_mutex_lock(&rt_gc_mutex);
        RtThreadLaunch **cur = &rt_pending_launches;
        while (*cur != NULL)
        {
            if (*cur == launch)
            {
                *cur = launch->next;
                break;
            }
            cur = &(*cur)->next;
        }
        pthread_mutex_unlock(&rt_gc_mutex);
        free(launch);
        free(th);
        fprintf(stderr, "moka runtime error: pthread_create failed\n");
        exit(1);
    }
    return (int64_t)(intptr_t)th;
}

static inline void rt_thread_join(int64_t h)
{
    if (h == 0)
        return;
    pthread_t *th = (pthread_t *)(intptr_t)h;
    rt_gc_enter_blocking();
    pthread_join(*th, NULL);
    rt_gc_leave_blocking();
    free(th);
}

static inline void rt_thread_sleep(int32_t ms)
{
    if (ms <= 0)
        return;
    struct timespec ts;
    ts.tv_sec = ms / 1000;
    ts.tv_nsec = (long)(ms % 1000) * 1000000L;
    rt_gc_enter_blocking();
    nanosleep(&ts, NULL);
    rt_gc_leave_blocking();
}

typedef struct RtMutexNode
{
    pthread_mutex_t mtx;
    struct RtMutexNode *next;
} RtMutexNode;

static RtMutexNode *rt_mutex_list = NULL;
static pthread_mutex_t rt_mutex_list_mtx = PTHREAD_MUTEX_INITIALIZER;

static inline void rt_mutex_shutdown(void)
{
    pthread_mutex_lock(&rt_mutex_list_mtx);
    RtMutexNode *cur = rt_mutex_list;
    while (cur != NULL)
    {
        RtMutexNode *next = cur->next;
        pthread_mutex_destroy(&cur->mtx);
        free(cur);
        cur = next;
    }
    rt_mutex_list = NULL;
    pthread_mutex_unlock(&rt_mutex_list_mtx);
}

static inline int64_t rt_mutex_create(void)
{
    RtMutexNode *node = (RtMutexNode *)malloc(sizeof(RtMutexNode));
    if (!node)
    {
        fprintf(stderr, "moka runtime error: out of memory creating mutex\n");
        exit(1);
    }
    pthread_mutex_init(&node->mtx, NULL);
    pthread_mutex_lock(&rt_mutex_list_mtx);
    node->next = rt_mutex_list;
    rt_mutex_list = node;
    pthread_mutex_unlock(&rt_mutex_list_mtx);
    return (int64_t)(intptr_t)&node->mtx;
}

static inline void rt_mutex_lock(int64_t h)
{
    if (h == 0)
        return;
    pthread_mutex_t *m = (pthread_mutex_t *)(intptr_t)h;
    rt_gc_enter_blocking();
    pthread_mutex_lock(m);
    rt_gc_leave_blocking();
}

static inline void rt_mutex_unlock(int64_t h)
{
    if (h == 0)
        return;
    pthread_mutex_t *m = (pthread_mutex_t *)(intptr_t)h;
    pthread_mutex_unlock(m);
}

typedef struct RtMonitor
{
    void *obj;
    pthread_mutex_t mtx;
    struct RtMonitor *next;
} RtMonitor;

static RtMonitor *rt_monitor_list = NULL;
static pthread_mutex_t rt_monitor_table_mtx = PTHREAD_MUTEX_INITIALIZER;

static inline RtMonitor *rt_get_monitor(void *obj)
{
    pthread_mutex_lock(&rt_monitor_table_mtx);
    RtMonitor *cur = rt_monitor_list;
    while (cur != NULL)
    {
        if (cur->obj == obj)
        {
            pthread_mutex_unlock(&rt_monitor_table_mtx);
            return cur;
        }
        cur = cur->next;
    }
    RtMonitor *mon = (RtMonitor *)calloc(1, sizeof(RtMonitor));
    if (!mon)
    {
        pthread_mutex_unlock(&rt_monitor_table_mtx);
        fprintf(stderr, "moka runtime error: out of memory allocating monitor\n");
        exit(1);
    }
    mon->obj = obj;
    pthread_mutexattr_t attr;
    pthread_mutexattr_init(&attr);
    pthread_mutexattr_settype(&attr, PTHREAD_MUTEX_RECURSIVE);
    pthread_mutex_init(&mon->mtx, &attr);
    pthread_mutexattr_destroy(&attr);
    mon->next = rt_monitor_list;
    rt_monitor_list = mon;
    ((Obj *)obj)->has_monitor = true;
    pthread_mutex_unlock(&rt_monitor_table_mtx);
    return mon;
}

static inline void rt_monitor_destroy_for(void *obj)
{
    pthread_mutex_lock(&rt_monitor_table_mtx);
    RtMonitor **cur = &rt_monitor_list;
    while (*cur != NULL)
    {
        if ((*cur)->obj == obj)
        {
            RtMonitor *dead = *cur;
            *cur = dead->next;
            pthread_mutex_destroy(&dead->mtx);
            free(dead);
            break;
        }
        cur = &(*cur)->next;
    }
    pthread_mutex_unlock(&rt_monitor_table_mtx);
}

static inline void rt_monitor_shutdown(void)
{
    pthread_mutex_lock(&rt_monitor_table_mtx);
    RtMonitor *cur = rt_monitor_list;
    while (cur != NULL)
    {
        RtMonitor *next = cur->next;
        pthread_mutex_destroy(&cur->mtx);
        free(cur);
        cur = next;
    }
    rt_monitor_list = NULL;
    pthread_mutex_unlock(&rt_monitor_table_mtx);
}

static inline void rt_monitor_enter(void *obj)
{
    if (!obj)
    {
        rt_throw_or_die(rt_npe_factory, "NullPointerException", "synchronized on null");
        return;
    }
    RtMonitor *mon = rt_get_monitor(obj);
    rt_gc_enter_blocking();
    pthread_mutex_lock(&mon->mtx);
    rt_gc_leave_blocking();
}

static inline void rt_monitor_exit(void *obj)
{
    if (!obj)
        return;
    RtMonitor *mon = rt_get_monitor(obj);
    pthread_mutex_unlock(&mon->mtx);
}

/* =========================================================================
 * Math helpers
 * ========================================================================= */

static inline double rt_math_sqrt(double x) { return sqrt(x); }
static inline double rt_math_pow(double a, double b) { return pow(a, b); }
static inline double rt_math_sin(double x) { return sin(x); }
static inline double rt_math_cos(double x) { return cos(x); }
static inline double rt_math_tan(double x) { return tan(x); }
static inline double rt_math_log(double x) { return log(x); }
static inline double rt_math_exp(double x) { return exp(x); }
static inline double rt_math_floor(double x) { return floor(x); }
static inline double rt_math_ceil(double x) { return ceil(x); }
static inline double rt_math_round(double x) { return round(x); }
static inline double rt_math_fabs(double x) { return fabs(x); }

static inline bool rt_is_windows(void) {
#ifdef _WIN32
    return true;
#else
    return false;
#endif
}

static inline RtArray* rt_exe_dir(void) {
#ifdef _WIN32
    char buf[4096];
    DWORD len = GetModuleFileNameA(NULL, buf, (DWORD)sizeof(buf));
    if (len == 0 || len >= (DWORD)sizeof(buf)) {
        return rt_byte_array_from_literal("", 0);
    }
    int32_t last = -1;
    for (DWORD i = 0; i < len; i++) {
        if (buf[i] == '\\' || buf[i] == '/') {
            last = (int32_t)i;
        }
    }
    if (last <= 0) {
        return rt_byte_array_from_literal("", 0);
    }
    return rt_byte_array_from_literal(buf, last);
#else
    return rt_byte_array_from_literal("", 0);
#endif
}

static inline int64_t rt_monotonic_ms(void) {
#ifdef _WIN32
    return (int64_t)GetTickCount64();
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (int64_t)ts.tv_sec * 1000LL + (int64_t)(ts.tv_nsec / 1000000LL);
#endif
}

static inline double rt_math_random(void) {
    static pthread_mutex_t rng_mtx = PTHREAD_MUTEX_INITIALIZER;
    static uint64_t rng_state = 0;
    pthread_mutex_lock(&rng_mtx);
    if (rng_state == 0) {
        uint64_t seed = (uint64_t)time(NULL);
        seed ^= (uint64_t)rt_monotonic_ms() * 0x9E3779B97F4A7C15ULL;
        seed ^= (uint64_t)(uintptr_t)&rng_state * 0xBF58476D1CE4E5B9ULL;
        seed ^= (uint64_t)clock();
        if (seed == 0) seed = 0x9E3779B97F4A7C15ULL;
        rng_state = seed;
    }
    uint64_t x = rng_state;
    x ^= x >> 12;
    x ^= x << 25;
    x ^= x >> 27;
    rng_state = x;
    pthread_mutex_unlock(&rng_mtx);
    uint64_t r = x * 0x2545F4914F6CDD1DULL;
    return (double)(r >> 11) * (1.0 / 9007199254740992.0);
}

/* =========================================================================
 * Network Sockets (POSIX & Winsock2)
 * ========================================================================= */

static _Thread_local char rt_sock_err_buf[256] = {0};
static _Thread_local char rt_sock_peer_host_buf[128] = {0};
static _Thread_local int32_t rt_sock_peer_port_val = 0;

static inline void rt_sock_set_err_msg(const char *msg) {
    if (!msg) msg = "unknown socket error";
    snprintf(rt_sock_err_buf, sizeof(rt_sock_err_buf), "%s", msg);
}

static inline void rt_sock_capture_errno(const char *prefix) {
#ifdef _WIN32
    int code = WSAGetLastError();
    snprintf(rt_sock_err_buf, sizeof(rt_sock_err_buf), "%s (WSA error %d)", prefix, code);
#else
    int code = errno;
    snprintf(rt_sock_err_buf, sizeof(rt_sock_err_buf), "%s: %s", prefix, strerror(code));
#endif
}

static inline RtArray *rt_sock_last_error_bytes(void) {
    return rt_byte_array_from_literal(rt_sock_err_buf, (int32_t)strlen(rt_sock_err_buf));
}

static inline RtArray *rt_sock_last_peer_host_bytes(void) {
    return rt_byte_array_from_literal(rt_sock_peer_host_buf, (int32_t)strlen(rt_sock_peer_host_buf));
}

static inline int32_t rt_sock_last_peer_port(void) {
    return rt_sock_peer_port_val;
}

static inline void rt_sock_ensure_init(void) {
#ifdef _WIN32
    static atomic_int wsa_inited = 0;
    if (atomic_load(&wsa_inited) == 0) {
        static pthread_mutex_t wsa_mtx = PTHREAD_MUTEX_INITIALIZER;
        pthread_mutex_lock(&wsa_mtx);
        if (atomic_load(&wsa_inited) == 0) {
            WSADATA wsa;
            (void)WSAStartup(MAKEWORD(2, 2), &wsa);
            atomic_store(&wsa_inited, 1);
        }
        pthread_mutex_unlock(&wsa_mtx);
    }
#endif
}

static inline int rt_sock_map_af(int32_t af) {
    return (af == 1) ? AF_INET6 : AF_INET;
}

static inline int rt_sock_map_type(int32_t ty) {
    return (ty == 1) ? SOCK_DGRAM : SOCK_STREAM;
}

static inline void rt_sock_extract_addr(const struct sockaddr *sa, char *host_out, size_t host_cap, int32_t *port_out) {
    if (host_cap > 0) host_out[0] = '\0';
    *port_out = 0;
    if (!sa) return;
    if (sa->sa_family == AF_INET) {
        const struct sockaddr_in *sin = (const struct sockaddr_in *)sa;
        inet_ntop(AF_INET, &sin->sin_addr, host_out, (socklen_t)host_cap);
        *port_out = (int32_t)ntohs(sin->sin_port);
    } else if (sa->sa_family == AF_INET6) {
        const struct sockaddr_in6 *sin6 = (const struct sockaddr_in6 *)sa;
        inet_ntop(AF_INET6, &sin6->sin6_addr, host_out, (socklen_t)host_cap);
        *port_out = (int32_t)ntohs(sin6->sin6_port);
    }
}

static inline int64_t rt_sock_create(int32_t af, int32_t ty) {
    rt_sock_ensure_init();
    int caf = rt_sock_map_af(af);
    int cty = rt_sock_map_type(ty);
#ifdef _WIN32
    SOCKET s = socket(caf, cty, 0);
    if (s == INVALID_SOCKET) {
        rt_sock_capture_errno("socket");
        return -1;
    }
    return (int64_t)(uintptr_t)s;
#else
    int fd = socket(caf, cty, 0);
    if (fd < 0) {
        rt_sock_capture_errno("socket");
        return -1;
    }
#ifdef SO_NOSIGPIPE
    int yes = 1;
    (void)setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &yes, (socklen_t)sizeof(yes));
#endif
    return (int64_t)fd;
#endif
}

static inline void rt_sock_close(int64_t fd) {
    if (fd < 0) return;
#ifdef _WIN32
    closesocket((SOCKET)(uintptr_t)fd);
#else
    close((int)fd);
#endif
}

static inline bool rt_sock_shutdown(int64_t fd, int32_t how) {
    if (fd < 0) {
        rt_sock_set_err_msg("socket is closed");
        return false;
    }
#ifdef _WIN32
    int chow = (how == 0) ? SD_RECEIVE : (how == 1 ? SD_SEND : SD_BOTH);
    if (shutdown((SOCKET)(uintptr_t)fd, chow) != 0) {
        rt_sock_capture_errno("shutdown");
        return false;
    }
#else
    int chow = (how == 0) ? SHUT_RD : (how == 1 ? SHUT_WR : SHUT_RDWR);
    if (shutdown((int)fd, chow) != 0) {
        rt_sock_capture_errno("shutdown");
        return false;
    }
#endif
    return true;
}

static inline bool rt_sock_resolve_addr(RtArray *host_bytes, int32_t port, int32_t af, bool passive,
                                        struct sockaddr_storage *out_ss, socklen_t *out_len) {
    char *host = NULL;
    if (host_bytes && host_bytes->length > 0) {
        host = rt_bytes_to_cstr(host_bytes);
    }
    char port_str[16];
    snprintf(port_str, sizeof(port_str), "%d", (int)port);

    struct addrinfo hints;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = rt_sock_map_af(af);
    hints.ai_socktype = 0;
    if (passive && !host) {
        hints.ai_flags = AI_PASSIVE;
    }

    struct addrinfo *res = NULL;
    rt_gc_enter_blocking();
    int rc = getaddrinfo(host, port_str, &hints, &res);
    rt_gc_leave_blocking();
    if (host) free(host);

    if (rc != 0 || !res) {
        snprintf(rt_sock_err_buf, sizeof(rt_sock_err_buf), "getaddrinfo: %s", gai_strerror(rc));
        return false;
    }
    memset(out_ss, 0, sizeof(*out_ss));
    memcpy(out_ss, res->ai_addr, (size_t)res->ai_addrlen);
    *out_len = (socklen_t)res->ai_addrlen;
    freeaddrinfo(res);
    return true;
}

static inline bool rt_sock_bind(int64_t fd, RtArray *host_bytes, int32_t port, int32_t af) {
    if (fd < 0) {
        rt_sock_set_err_msg("socket is closed");
        return false;
    }
    struct sockaddr_storage ss;
    socklen_t slen = 0;
    if (!rt_sock_resolve_addr(host_bytes, port, af, true, &ss, &slen)) {
        return false;
    }
#ifdef _WIN32
    if (bind((SOCKET)(uintptr_t)fd, (const struct sockaddr *)&ss, (int)slen) != 0) {
        rt_sock_capture_errno("bind");
        return false;
    }
#else
    if (bind((int)fd, (const struct sockaddr *)&ss, slen) != 0) {
        rt_sock_capture_errno("bind");
        return false;
    }
#endif
    return true;
}

static inline bool rt_sock_listen(int64_t fd, int32_t backlog) {
    if (fd < 0) {
        rt_sock_set_err_msg("socket is closed");
        return false;
    }
    if (backlog <= 0) backlog = 128;
#ifdef _WIN32
    if (listen((SOCKET)(uintptr_t)fd, (int)backlog) != 0) {
        rt_sock_capture_errno("listen");
        return false;
    }
#else
    if (listen((int)fd, (int)backlog) != 0) {
        rt_sock_capture_errno("listen");
        return false;
    }
#endif
    return true;
}

static inline int64_t rt_sock_accept_fd(int64_t fd) {
    if (fd < 0) {
        rt_sock_set_err_msg("socket is closed");
        return -1;
    }
    struct sockaddr_storage ss;
    socklen_t slen = (socklen_t)sizeof(ss);
    memset(&ss, 0, sizeof(ss));
    rt_gc_enter_blocking();
#ifdef _WIN32
    int wlen = (int)slen;
    SOCKET c = accept((SOCKET)(uintptr_t)fd, (struct sockaddr *)&ss, &wlen);
    rt_gc_leave_blocking();
    if (c == INVALID_SOCKET) {
        rt_sock_capture_errno("accept");
        return -1;
    }
    rt_sock_extract_addr((const struct sockaddr *)&ss, rt_sock_peer_host_buf,
                         sizeof(rt_sock_peer_host_buf), &rt_sock_peer_port_val);
    return (int64_t)(uintptr_t)c;
#else
    int c = accept((int)fd, (struct sockaddr *)&ss, &slen);
    rt_gc_leave_blocking();
    if (c < 0) {
        rt_sock_capture_errno("accept");
        return -1;
    }
#ifdef SO_NOSIGPIPE
    int yes = 1;
    (void)setsockopt(c, SOL_SOCKET, SO_NOSIGPIPE, &yes, (socklen_t)sizeof(yes));
#endif
    rt_sock_extract_addr((const struct sockaddr *)&ss, rt_sock_peer_host_buf,
                         sizeof(rt_sock_peer_host_buf), &rt_sock_peer_port_val);
    return (int64_t)c;
#endif
}

static inline bool rt_sock_connect(int64_t fd, RtArray *host_bytes, int32_t port, int32_t af) {
    if (fd < 0) {
        rt_sock_set_err_msg("socket is closed");
        return false;
    }
    struct sockaddr_storage ss;
    socklen_t slen = 0;
    if (!rt_sock_resolve_addr(host_bytes, port, af, false, &ss, &slen)) {
        return false;
    }
    rt_gc_enter_blocking();
#ifdef _WIN32
    int rc = connect((SOCKET)(uintptr_t)fd, (const struct sockaddr *)&ss, (int)slen);
    rt_gc_leave_blocking();
    if (rc != 0) {
        rt_sock_capture_errno("connect");
        return false;
    }
#else
    int rc = connect((int)fd, (const struct sockaddr *)&ss, slen);
    rt_gc_leave_blocking();
    if (rc != 0) {
        rt_sock_capture_errno("connect");
        return false;
    }
#endif
    return true;
}

static inline int32_t rt_sock_send(int64_t fd, RtArray *bytes, int32_t off, int32_t len) {
    if (fd < 0) {
        rt_sock_set_err_msg("socket is closed");
        return -1;
    }
    if (!bytes || off < 0 || len < 0 || off + len > bytes->length) {
        rt_sock_set_err_msg("invalid send buffer range");
        return -1;
    }
    if (len == 0) return 0;
    rt_gc_enter_blocking();
#ifdef _WIN32
    int n = send((SOCKET)(uintptr_t)fd, (const char *)(bytes->data + off), (int)len, 0);
#elif defined(__linux__)
    ssize_t n = send((int)fd, (const void *)(bytes->data + off), (size_t)len, MSG_NOSIGNAL);
#else
    ssize_t n = send((int)fd, (const void *)(bytes->data + off), (size_t)len, 0);
#endif
    rt_gc_leave_blocking();
    if (n < 0) {
        rt_sock_capture_errno("send");
        return -1;
    }
    return (int32_t)n;
}

static inline RtArray *rt_sock_recv(int64_t fd, int32_t max_bytes) {
    if (fd < 0) {
        rt_sock_set_err_msg("socket is closed");
        return NULL;
    }
    if (max_bytes <= 0) {
        return rt_array_new(0, (int32_t)sizeof(uint8_t), false);
    }
    char *tmp = (char *)malloc((size_t)max_bytes);
    if (!tmp) {
        rt_sock_set_err_msg("out of memory");
        return NULL;
    }
    rt_gc_enter_blocking();
#ifdef _WIN32
    int n = recv((SOCKET)(uintptr_t)fd, tmp, (int)max_bytes, 0);
#else
    ssize_t n = recv((int)fd, (void *)tmp, (size_t)max_bytes, 0);
#endif
    rt_gc_leave_blocking();
    if (n < 0) {
        rt_sock_capture_errno("recv");
        free(tmp);
        return NULL;
    }
    RtArray *arr = rt_byte_array_from_literal(tmp, (int32_t)n);
    free(tmp);
    return arr;
}

static inline int32_t rt_sock_sendto(int64_t fd, RtArray *bytes, int32_t off, int32_t len,
                                     RtArray *host_bytes, int32_t port, int32_t af) {
    if (fd < 0) {
        rt_sock_set_err_msg("socket is closed");
        return -1;
    }
    if (!bytes || off < 0 || len < 0 || off + len > bytes->length) {
        rt_sock_set_err_msg("invalid sendTo buffer range");
        return -1;
    }
    struct sockaddr_storage ss;
    socklen_t slen = 0;
    if (!rt_sock_resolve_addr(host_bytes, port, af, false, &ss, &slen)) {
        return -1;
    }
    rt_gc_enter_blocking();
#ifdef _WIN32
    int n = sendto((SOCKET)(uintptr_t)fd, (const char *)(bytes->data + off), (int)len, 0,
                   (const struct sockaddr *)&ss, (int)slen);
#elif defined(__linux__)
    ssize_t n = sendto((int)fd, (const void *)(bytes->data + off), (size_t)len, MSG_NOSIGNAL,
                       (const struct sockaddr *)&ss, slen);
#else
    ssize_t n = sendto((int)fd, (const void *)(bytes->data + off), (size_t)len, 0,
                       (const struct sockaddr *)&ss, slen);
#endif
    rt_gc_leave_blocking();
    if (n < 0) {
        rt_sock_capture_errno("sendto");
        return -1;
    }
    return (int32_t)n;
}

static inline RtArray *rt_sock_recvfrom(int64_t fd, int32_t max_bytes) {
    if (fd < 0) {
        rt_sock_set_err_msg("socket is closed");
        return NULL;
    }
    if (max_bytes <= 0) max_bytes = 1;
    char *tmp = (char *)malloc((size_t)max_bytes);
    if (!tmp) {
        rt_sock_set_err_msg("out of memory");
        return NULL;
    }
    struct sockaddr_storage ss;
    socklen_t slen = (socklen_t)sizeof(ss);
    memset(&ss, 0, sizeof(ss));
    rt_gc_enter_blocking();
#ifdef _WIN32
    int wlen = (int)slen;
    int n = recvfrom((SOCKET)(uintptr_t)fd, tmp, (int)max_bytes, 0, (struct sockaddr *)&ss, &wlen);
#else
    ssize_t n = recvfrom((int)fd, (void *)tmp, (size_t)max_bytes, 0, (struct sockaddr *)&ss, &slen);
#endif
    rt_gc_leave_blocking();
    if (n < 0) {
        rt_sock_capture_errno("recvfrom");
        free(tmp);
        return NULL;
    }
    rt_sock_extract_addr((const struct sockaddr *)&ss, rt_sock_peer_host_buf,
                         sizeof(rt_sock_peer_host_buf), &rt_sock_peer_port_val);
    RtArray *arr = rt_byte_array_from_literal(tmp, (int32_t)n);
    free(tmp);
    return arr;
}

static inline bool rt_sock_setsockopt(int64_t fd, int32_t level, int32_t optname, int32_t val) {
    if (fd < 0) {
        rt_sock_set_err_msg("socket is closed");
        return false;
    }
    int clevel = (level == 0) ? SOL_SOCKET : (int)level;
    int copt = (optname == 0) ? SO_REUSEADDR : (int)optname;
#ifdef _WIN32
    BOOL bval = val ? TRUE : FALSE;
    if (setsockopt((SOCKET)(uintptr_t)fd, clevel, copt, (const char *)&bval, (int)sizeof(bval)) != 0) {
        rt_sock_capture_errno("setsockopt");
        return false;
    }
#else
    int ival = (int)val;
    if (setsockopt((int)fd, clevel, copt, &ival, (socklen_t)sizeof(ival)) != 0) {
        rt_sock_capture_errno("setsockopt");
        return false;
    }
#endif
    return true;
}

static inline bool rt_sock_set_timeout_ms(int64_t fd, int32_t ms) {
    if (fd < 0) {
        rt_sock_set_err_msg("socket is closed");
        return false;
    }
    if (ms < 0) ms = 0;
#ifdef _WIN32
    DWORD dms = (DWORD)ms;
    if (setsockopt((SOCKET)(uintptr_t)fd, SOL_SOCKET, SO_RCVTIMEO, (const char *)&dms, (int)sizeof(dms)) != 0 ||
        setsockopt((SOCKET)(uintptr_t)fd, SOL_SOCKET, SO_SNDTIMEO, (const char *)&dms, (int)sizeof(dms)) != 0) {
        rt_sock_capture_errno("setsockopt(timeout)");
        return false;
    }
#else
    struct timeval tv;
    tv.tv_sec = ms / 1000;
    tv.tv_usec = (ms % 1000) * 1000;
    if (setsockopt((int)fd, SOL_SOCKET, SO_RCVTIMEO, &tv, (socklen_t)sizeof(tv)) != 0 ||
        setsockopt((int)fd, SOL_SOCKET, SO_SNDTIMEO, &tv, (socklen_t)sizeof(tv)) != 0) {
        rt_sock_capture_errno("setsockopt(timeout)");
        return false;
    }
#endif
    return true;
}

static inline bool rt_sock_set_blocking(int64_t fd, bool blocking) {
    if (fd < 0) {
        rt_sock_set_err_msg("socket is closed");
        return false;
    }
#ifdef _WIN32
    u_long mode = blocking ? 0 : 1;
    if (ioctlsocket((SOCKET)(uintptr_t)fd, FIONBIO, &mode) != 0) {
        rt_sock_capture_errno("ioctlsocket");
        return false;
    }
#else
    int flags = fcntl((int)fd, F_GETFL, 0);
    if (flags < 0) {
        rt_sock_capture_errno("fcntl(F_GETFL)");
        return false;
    }
    if (blocking) flags &= ~O_NONBLOCK;
    else flags |= O_NONBLOCK;
    if (fcntl((int)fd, F_SETFL, flags) != 0) {
        rt_sock_capture_errno("fcntl(F_SETFL)");
        return false;
    }
#endif
    return true;
}

static inline int32_t rt_sock_local_port(int64_t fd) {
    if (fd < 0) return -1;
    struct sockaddr_storage ss;
    socklen_t slen = (socklen_t)sizeof(ss);
    memset(&ss, 0, sizeof(ss));
#ifdef _WIN32
    int wlen = (int)slen;
    if (getsockname((SOCKET)(uintptr_t)fd, (struct sockaddr *)&ss, &wlen) != 0) return -1;
#else
    if (getsockname((int)fd, (struct sockaddr *)&ss, &slen) != 0) return -1;
#endif
    char tmp[128];
    int32_t port = 0;
    rt_sock_extract_addr((const struct sockaddr *)&ss, tmp, sizeof(tmp), &port);
    return port;
}

static inline RtArray *rt_sock_gethostbyname_bytes(RtArray *host_bytes) {
    rt_sock_ensure_init();
    if (!host_bytes || host_bytes->length == 0) {
        rt_sock_set_err_msg("empty hostname");
        return NULL;
    }
    struct sockaddr_storage ss;
    socklen_t slen = 0;
    if (!rt_sock_resolve_addr(host_bytes, 0, 0, false, &ss, &slen)) {
        return NULL;
    }
    char buf[128];
    int32_t p = 0;
    rt_sock_extract_addr((const struct sockaddr *)&ss, buf, sizeof(buf), &p);
    return rt_byte_array_from_literal(buf, (int32_t)strlen(buf));
}

static inline RtArray *rt_sock_gethostname_bytes(void) {
    rt_sock_ensure_init();
    char buf[256];
    if (gethostname(buf, sizeof(buf)) != 0) {
        rt_sock_capture_errno("gethostname");
        return NULL;
    }
    buf[sizeof(buf) - 1] = '\0';
    return rt_byte_array_from_literal(buf, (int32_t)strlen(buf));
}

#endif /* MOKA_RUNTIME_H */
