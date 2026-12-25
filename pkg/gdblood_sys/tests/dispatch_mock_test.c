// Copyright 2026 gdblood authors.
// Standalone C11 unit test harness for gdextension_dispatch.c using a mock
// Godot 4.8 GDExtensionInterfaceGetProcAddress table, including cache growth,
// C11 worker-thread TSS cleanup, extended/lifecycle callbacks, and all 39 types.

#if defined(_WIN32) && !defined(_CRT_SECURE_NO_WARNINGS)
#define _CRT_SECURE_NO_WARNINGS 1
#endif

#include "gdextension_dispatch.h"
#include "gdextension_interface.h"

#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(__STDC_VERSION__) && __STDC_VERSION__ >= 201112L && !defined(__STDC_NO_THREADS__)
#include <threads.h>
#define MOCK_THREAD_MODE 1
#elif defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#define MOCK_THREAD_MODE 3
#else
#include <pthread.h>
#define MOCK_THREAD_MODE 2
#endif

static _Atomic int g_live_strings = 0;
static _Atomic int g_live_string_names = 0;
static _Atomic int g_live_variants = 0;
#if MOCK_THREAD_MODE == 1
static mtx_t g_sn_mtx;
static once_flag g_sn_once = ONCE_FLAG_INIT;
static void mock_sn_init(void) { (void)mtx_init(&g_sn_mtx, mtx_plain); }
static void mock_sn_lock(void) { call_once(&g_sn_once, mock_sn_init); mtx_lock(&g_sn_mtx); }
static void mock_sn_unlock(void) { mtx_unlock(&g_sn_mtx); }
#elif MOCK_THREAD_MODE == 3
static INIT_ONCE g_sn_once = INIT_ONCE_STATIC_INIT;
static CRITICAL_SECTION g_sn_cs;
static BOOL CALLBACK mock_sn_init_win(PINIT_ONCE o, PVOID p, PVOID *c) {
    (void)o; (void)p; (void)c;
    InitializeCriticalSection(&g_sn_cs);
    return TRUE;
}
static void mock_sn_lock(void) {
    InitOnceExecuteOnce(&g_sn_once, mock_sn_init_win, NULL, NULL);
    EnterCriticalSection(&g_sn_cs);
}
static void mock_sn_unlock(void) { LeaveCriticalSection(&g_sn_cs); }
#else
static pthread_mutex_t g_sn_mtx = PTHREAD_MUTEX_INITIALIZER;
static void mock_sn_lock(void) { pthread_mutex_lock(&g_sn_mtx); }
static void mock_sn_unlock(void) { pthread_mutex_unlock(&g_sn_mtx); }
#endif
#define MOCK_SN_CAP 4096
static char g_sn_table[MOCK_SN_CAP][256];
static int g_sn_count = 0;
static int g_get_method_bind_calls = 0;
static int g_register_class_calls = 0;
static int g_register_prop_calls = 0;
static int g_register_signal_calls = 0;
static int g_editor_plugins = 0;
static int g_ptrcall_cb_invocations = 0;
static int g_error_reports = 0;
static GDExtensionClassCreateInstance3 g_last_create_fn = NULL;
static GDExtensionClassRecreateInstance g_last_recreate_fn = NULL;
static GDExtensionClassMethodCall g_last_method_call_fn = NULL;
static GDExtensionClassMethodPtrCall g_last_method_ptrcall_fn = NULL;
static GDExtensionClassMethodArgumentMetadata g_last_ret_meta = GDEXTENSION_METHOD_ARGUMENT_METADATA_NONE;
static GDExtensionClassMethodArgumentMetadata g_last_arg_meta = GDEXTENSION_METHOD_ARGUMENT_METADATA_NONE;
static uint32_t g_last_default_arg_count = 0;
static char g_last_prop_class[64];
static void *g_last_binding = NULL;
static int g_util_void0_calls = 0;
static int64_t g_util_last_i64 = 0;
static int g_array_push_calls = 0;
static int32_t g_array_last_type = 0;
static int64_t g_array_last_i64 = 0;
static double g_array_last_f64 = 0.0;
static char g_array_last_str[64];
static char g_last_arg_string[64];
static double g_last_arg_sum = 0.0;
static uintptr_t g_last_arg_ptr_sum = 0;

typedef struct {
    int32_t type;
    union {
        GDExtensionBool b;
        int64_t i64;
        double f64;
        uint64_t rid;
        float v[4];
        void *obj;
        char *str;
    } data;
} mock_variant_t;

typedef struct {
    mock_variant_t *items;
    int64_t count;
} mock_array_t;

typedef struct {
    uint8_t *bytes;
    int64_t len;
} mock_pba_t;

static void mock_get_godot_version2(GDExtensionGodotVersion2 *r_ver) {
    r_ver->major = 4; r_ver->minor = 8; r_ver->patch = 0; r_ver->hex = 0x040800;
    r_ver->status = "stable"; r_ver->build = "mock"; r_ver->hash = "0000000";
    r_ver->timestamp = 0; r_ver->string = "Godot Engine v4.8.0.mock";
}
static void mock_print_error(
    const char *p_desc, const char *p_func, const char *p_file, int32_t p_line, GDExtensionBool p_notify) {
    (void)p_desc; (void)p_func; (void)p_file; (void)p_line; (void)p_notify;
    g_error_reports++;
}
static void mock_print_warning(
    const char *p_desc, const char *p_func, const char *p_file, int32_t p_line, GDExtensionBool p_notify) {
    (void)p_desc; (void)p_func; (void)p_file; (void)p_line; (void)p_notify;
}
static void *mock_mem_alloc2(size_t p_bytes, GDExtensionBool p_pad_align) {
    (void)p_pad_align; return calloc(1, p_bytes);
}
static void mock_mem_free2(void *p_ptr, GDExtensionBool p_pad_align) {
    (void)p_pad_align; free(p_ptr);
}

static GDExtensionInt mock_string_new_utf8(
    GDExtensionUninitializedStringPtr r_dest, const char *p_contents, GDExtensionInt p_size) {
    char *copy = (char *)malloc((size_t)p_size + 1);
    assert(copy != NULL);
    if (p_size > 0 && p_contents) { memcpy(copy, p_contents, (size_t)p_size); }
    copy[p_size] = '\0';
    memcpy(r_dest, &copy, sizeof(copy));
    g_live_strings++;
    return 0;
}
static void mock_destroy_string(GDExtensionTypePtr p_self) {
    char *s = NULL; memcpy(&s, p_self, sizeof(s));
    if (s) { free(s); s = NULL; memcpy(p_self, &s, sizeof(s)); g_live_strings--; }
}
static GDExtensionInt mock_string_to_utf8(
    GDExtensionConstStringPtr p_self, char *r_text, GDExtensionInt p_max_len) {
    const char *s = NULL; memcpy(&s, p_self, sizeof(s));
    if (!s) { return 0; }
    size_t len = strlen(s);
    if (r_text && p_max_len > 0) {
        size_t n = len < (size_t)p_max_len ? len : (size_t)p_max_len;
        memcpy(r_text, s, n);
        return (GDExtensionInt)n;
    }
    return (GDExtensionInt)len;
}

static void mock_string_name_new_utf8(
    GDExtensionUninitializedStringNamePtr r_dest, const char *p_contents, GDExtensionInt p_size) {
    mock_sn_lock();
    size_t n = p_size < 255 ? (size_t)p_size : 255;
    char *entry = NULL;
    for (int i = 0; i < g_sn_count; ++i) {
        if (strlen(g_sn_table[i]) == n && (n == 0 || memcmp(g_sn_table[i], p_contents, n) == 0)) {
            entry = g_sn_table[i];
            break;
        }
    }
    if (!entry) {
        assert(g_sn_count < MOCK_SN_CAP);
        entry = g_sn_table[g_sn_count++];
        if (n > 0 && p_contents) memcpy(entry, p_contents, n);
        entry[n] = '\0';
    }
    mock_sn_unlock();
    memcpy(r_dest, &entry, sizeof(entry));
    g_live_string_names++;
}
static void mock_destroy_string_name(GDExtensionTypePtr p_self) {
    void *p = NULL; memcpy(&p, p_self, sizeof(p));
    if (p) { p = NULL; memcpy(p_self, &p, sizeof(p)); g_live_string_names--; }
}

static mock_variant_t *mock_var_alloc(GDExtensionUninitializedVariantPtr r_dest, int32_t type) {
    mock_variant_t *mv = (mock_variant_t *)calloc(1, sizeof(mock_variant_t));
    assert(mv != NULL);
    mv->type = type;
    memcpy(r_dest, &mv, sizeof(mv));
    g_live_variants++;
    return mv;
}
static void mock_variant_new_nil(GDExtensionUninitializedVariantPtr r_dest) {
    (void)mock_var_alloc(r_dest, GDEXTENSION_VARIANT_TYPE_NIL);
}
static void mock_variant_new_copy(GDExtensionUninitializedVariantPtr r_dest, GDExtensionConstVariantPtr p_src) {
    const mock_variant_t *src = NULL; memcpy(&src, p_src, sizeof(src));
    mock_variant_t *dst = mock_var_alloc(r_dest, src ? src->type : GDEXTENSION_VARIANT_TYPE_NIL);
    if (src) {
        dst->data = src->data;
        if ((src->type == GDEXTENSION_VARIANT_TYPE_STRING ||
             src->type == GDEXTENSION_VARIANT_TYPE_STRING_NAME ||
             src->type == GDEXTENSION_VARIANT_TYPE_NODE_PATH) && src->data.str) {
            size_t len = strlen(src->data.str);
            dst->data.str = (char *)malloc(len + 1);
            memcpy(dst->data.str, src->data.str, len + 1);
        }
    }
}
static void mock_variant_destroy(GDExtensionVariantPtr p_self) {
    mock_variant_t *mv = NULL; memcpy(&mv, p_self, sizeof(mv));
    if (mv) {
        if ((mv->type == GDEXTENSION_VARIANT_TYPE_STRING ||
             mv->type == GDEXTENSION_VARIANT_TYPE_STRING_NAME ||
             mv->type == GDEXTENSION_VARIANT_TYPE_NODE_PATH) && mv->data.str) {
            free(mv->data.str);
        }
        free(mv); mv = NULL; memcpy(p_self, &mv, sizeof(mv));
        g_live_variants--;
    }
}
static GDExtensionVariantType mock_variant_get_type(GDExtensionConstVariantPtr p_self) {
    const mock_variant_t *mv = NULL; memcpy(&mv, p_self, sizeof(mv));
    return mv ? (GDExtensionVariantType)mv->type : GDEXTENSION_VARIANT_TYPE_NIL;
}
static void mock_from_bool(GDExtensionUninitializedVariantPtr r, GDExtensionTypePtr p) {
    mock_var_alloc(r, GDEXTENSION_VARIANT_TYPE_BOOL)->data.b = *(const GDExtensionBool *)p;
}
static void mock_to_bool(GDExtensionTypePtr r, GDExtensionVariantPtr p) {
    const mock_variant_t *mv = NULL; memcpy(&mv, p, sizeof(mv));
    *(GDExtensionBool *)r = mv ? mv->data.b : 0;
}
static void mock_from_int(GDExtensionUninitializedVariantPtr r, GDExtensionTypePtr p) {
    mock_var_alloc(r, GDEXTENSION_VARIANT_TYPE_INT)->data.i64 = *(const int64_t *)p;
}
static void mock_to_int(GDExtensionTypePtr r, GDExtensionVariantPtr p) {
    const mock_variant_t *mv = NULL; memcpy(&mv, p, sizeof(mv));
    *(int64_t *)r = mv ? mv->data.i64 : 0;
}
static void mock_from_float(GDExtensionUninitializedVariantPtr r, GDExtensionTypePtr p) {
    mock_var_alloc(r, GDEXTENSION_VARIANT_TYPE_FLOAT)->data.f64 = *(const double *)p;
}
static void mock_to_float(GDExtensionTypePtr r, GDExtensionVariantPtr p) {
    const mock_variant_t *mv = NULL; memcpy(&mv, p, sizeof(mv));
    *(double *)r = mv ? mv->data.f64 : 0.0;
}
static void mock_from_str_kind(int32_t kind, GDExtensionUninitializedVariantPtr r, GDExtensionTypePtr p) {
    mock_variant_t *mv = mock_var_alloc(r, kind);
    const char *s = NULL; memcpy(&s, p, sizeof(s));
    if (s) { size_t n = strlen(s); mv->data.str = (char *)malloc(n + 1); memcpy(mv->data.str, s, n + 1); }
}
static void mock_from_string(GDExtensionUninitializedVariantPtr r, GDExtensionTypePtr p) { mock_from_str_kind(GDEXTENSION_VARIANT_TYPE_STRING, r, p); }
static void mock_from_string_name(GDExtensionUninitializedVariantPtr r, GDExtensionTypePtr p) { mock_from_str_kind(GDEXTENSION_VARIANT_TYPE_STRING_NAME, r, p); }
static void mock_from_node_path(GDExtensionUninitializedVariantPtr r, GDExtensionTypePtr p) { mock_from_str_kind(GDEXTENSION_VARIANT_TYPE_NODE_PATH, r, p); }
static void mock_to_string(GDExtensionTypePtr r, GDExtensionVariantPtr p) {
    const mock_variant_t *mv = NULL; memcpy(&mv, p, sizeof(mv));
    const char *s = (mv && mv->data.str) ? mv->data.str : "";
    mock_string_new_utf8(r, s, (GDExtensionInt)strlen(s));
}
static void mock_to_string_name(GDExtensionTypePtr r, GDExtensionVariantPtr p) {
    const mock_variant_t *mv = NULL; memcpy(&mv, p, sizeof(mv));
    const char *s = (mv && mv->data.str) ? mv->data.str : "";
    mock_string_name_new_utf8(r, s, (GDExtensionInt)strlen(s));
}
static void mock_to_node_path(GDExtensionTypePtr r, GDExtensionVariantPtr p) {
    const mock_variant_t *mv = NULL; memcpy(&mv, p, sizeof(mv));
    const char *s = (mv && mv->data.str) ? mv->data.str : "";
    mock_string_new_utf8(r, s, (GDExtensionInt)strlen(s));
}
static void mock_from_rid(GDExtensionUninitializedVariantPtr r, GDExtensionTypePtr p) {
    mock_var_alloc(r, GDEXTENSION_VARIANT_TYPE_RID)->data.rid = *(const uint64_t *)p;
}
static void mock_to_rid(GDExtensionTypePtr r, GDExtensionVariantPtr p) {
    const mock_variant_t *mv = NULL; memcpy(&mv, p, sizeof(mv));
    *(uint64_t *)r = mv ? mv->data.rid : 0;
}
static void mock_from_vec2(GDExtensionUninitializedVariantPtr r, GDExtensionTypePtr p) { memcpy(mock_var_alloc(r, GDEXTENSION_VARIANT_TYPE_VECTOR2)->data.v, p, 8); }
static void mock_to_vec2(GDExtensionTypePtr r, GDExtensionVariantPtr p) { const mock_variant_t *mv = NULL; memcpy(&mv, p, sizeof(mv)); if (mv) memcpy(r, mv->data.v, 8); }
static void mock_from_vec3(GDExtensionUninitializedVariantPtr r, GDExtensionTypePtr p) { memcpy(mock_var_alloc(r, GDEXTENSION_VARIANT_TYPE_VECTOR3)->data.v, p, 12); }
static void mock_to_vec3(GDExtensionTypePtr r, GDExtensionVariantPtr p) { const mock_variant_t *mv = NULL; memcpy(&mv, p, sizeof(mv)); if (mv) memcpy(r, mv->data.v, 12); }
static void mock_from_color(GDExtensionUninitializedVariantPtr r, GDExtensionTypePtr p) { memcpy(mock_var_alloc(r, GDEXTENSION_VARIANT_TYPE_COLOR)->data.v, p, 16); }
static void mock_to_color(GDExtensionTypePtr r, GDExtensionVariantPtr p) { const mock_variant_t *mv = NULL; memcpy(&mv, p, sizeof(mv)); if (mv) memcpy(r, mv->data.v, 16); }
static void mock_from_object(GDExtensionUninitializedVariantPtr r, GDExtensionTypePtr p) { memcpy(&mock_var_alloc(r, GDEXTENSION_VARIANT_TYPE_OBJECT)->data.obj, p, sizeof(void *)); }
static void mock_to_object(GDExtensionTypePtr r, GDExtensionVariantPtr p) { const mock_variant_t *mv = NULL; memcpy(&mv, p, sizeof(mv)); void *o = mv ? mv->data.obj : NULL; memcpy(r, &o, sizeof(void *)); }

static void mock_pba_ctor0(GDExtensionUninitializedTypePtr r_dest, const GDExtensionConstTypePtr *p_args) {
    (void)p_args;
    mock_pba_t *a = (mock_pba_t *)calloc(1, sizeof(*a));
    memcpy(r_dest, &a, sizeof(a));
}
static void mock_pba_destroy(GDExtensionTypePtr p_self) {
    mock_pba_t *a = NULL; memcpy(&a, p_self, sizeof(a));
    if (a) { free(a->bytes); free(a); a = NULL; memcpy(p_self, &a, sizeof(a)); }
}
static void mock_pba_size(GDExtensionTypePtr p_self, const GDExtensionConstTypePtr *p_args, GDExtensionTypePtr r_ret, int p_count) {
    (void)p_args; (void)p_count;
    mock_pba_t *a = NULL; memcpy(&a, p_self, sizeof(a));
    *(int64_t *)r_ret = a ? a->len : 0;
}
static void mock_pba_resize(GDExtensionTypePtr p_self, const GDExtensionConstTypePtr *p_args, GDExtensionTypePtr r_ret, int p_count) {
    (void)p_count;
    mock_pba_t *a = NULL; memcpy(&a, p_self, sizeof(a));
    int64_t n = *(const int64_t *)p_args[0];
    a->bytes = (uint8_t *)realloc(a->bytes, n > 0 ? (size_t)n : 1);
    a->len = n;
    *(int64_t *)r_ret = 0;
}
static void mock_pba_clear(GDExtensionTypePtr p_self, const GDExtensionConstTypePtr *p_args, GDExtensionTypePtr r_ret, int p_count) {
    (void)p_args; (void)r_ret; (void)p_count;
    mock_pba_t *a = NULL; memcpy(&a, p_self, sizeof(a));
    if (a) { a->len = 0; }
}
static uint8_t *mock_pba_idx(GDExtensionTypePtr p_self, GDExtensionInt idx) {
    mock_pba_t *a = NULL; memcpy(&a, p_self, sizeof(a));
    return (a && a->bytes && idx >= 0 && idx < a->len) ? a->bytes + idx : NULL;
}
static const uint8_t *mock_pba_idx_const(GDExtensionConstTypePtr p_self, GDExtensionInt idx) {
    const mock_pba_t *a = NULL; memcpy(&a, p_self, sizeof(a));
    return (a && a->bytes && idx >= 0 && idx < a->len) ? a->bytes + idx : NULL;
}

static GDExtensionPtrDestructor mock_get_destructor(GDExtensionVariantType t) {
    if (t == GDEXTENSION_VARIANT_TYPE_STRING || t == GDEXTENSION_VARIANT_TYPE_NODE_PATH) return mock_destroy_string;
    if (t == GDEXTENSION_VARIANT_TYPE_STRING_NAME) return mock_destroy_string_name;
    if (t == GDEXTENSION_VARIANT_TYPE_PACKED_BYTE_ARRAY) return mock_pba_destroy;
    return NULL;
}
static GDExtensionPtrConstructor mock_get_ctor(GDExtensionVariantType t, int32_t idx) {
    if (t == GDEXTENSION_VARIANT_TYPE_PACKED_BYTE_ARRAY && idx == 0) return mock_pba_ctor0;
    return NULL;
}
static void mock_builtin_vec2_angle(
    GDExtensionTypePtr p_base, const GDExtensionConstTypePtr *p_args,
    GDExtensionTypePtr r_ret, int p_count) {
    (void)p_base; (void)p_args; (void)p_count;
    double out = 0.5; memcpy(r_ret, &out, sizeof(out));
}
static void mock_builtin_vec2_normalized(
    GDExtensionTypePtr p_base, const GDExtensionConstTypePtr *p_args,
    GDExtensionTypePtr r_ret, int p_count) {
    (void)p_args; (void)p_count;
    float base[2]; memcpy(base, p_base, sizeof(base));
    float out[2] = {base[0] + 1.0f, base[1] + 2.0f};
    memcpy(r_ret, out, sizeof(out));
}
static void mock_builtin_vec2_distance_to(
    GDExtensionTypePtr p_base, const GDExtensionConstTypePtr *p_args,
    GDExtensionTypePtr r_ret, int p_count) {
    float base[2]; memcpy(base, p_base, sizeof(base));
    float other[2] = {0, 0};
    if (p_count > 0 && p_args && p_args[0]) memcpy(other, p_args[0], sizeof(other));
    double out = (double)base[0] + (double)base[1] + (double)other[0] + (double)other[1];
    memcpy(r_ret, &out, sizeof(out));
}
static void mock_builtin_vec2_combine2(
    GDExtensionTypePtr p_base, const GDExtensionConstTypePtr *p_args,
    GDExtensionTypePtr r_ret, int p_count) {
    float base[2]; memcpy(base, p_base, sizeof(base));
    float a[2] = {0, 0}, b[2] = {0, 0};
    if (p_count > 0 && p_args && p_args[0]) memcpy(a, p_args[0], sizeof(a));
    if (p_count > 1 && p_args && p_args[1]) memcpy(b, p_args[1], sizeof(b));
    float out[2] = {base[0] + a[0] - b[0], base[1] + a[1] - b[1]};
    memcpy(r_ret, out, sizeof(out));
}
static void mock_array_push_back(
    GDExtensionTypePtr p_self, const GDExtensionConstTypePtr *p_args,
    GDExtensionTypePtr r_ret, int p_count) {
    (void)p_self; (void)r_ret; (void)p_count;
    mock_variant_t *mv = NULL;
    if (p_args && p_args[0]) memcpy(&mv, p_args[0], sizeof(mv));
    g_array_push_calls++;
    if (mv) {
        g_array_last_type = mv->type;
        if (mv->type == GDEXTENSION_VARIANT_TYPE_INT) g_array_last_i64 = mv->data.i64;
        if (mv->type == GDEXTENSION_VARIANT_TYPE_FLOAT) g_array_last_f64 = mv->data.f64;
        if (mv->type == GDEXTENSION_VARIANT_TYPE_STRING && mv->data.str) {
            strncpy(g_array_last_str, mv->data.str, sizeof(g_array_last_str) - 1);
            g_array_last_str[sizeof(g_array_last_str) - 1] = '\0';
        }
    }
}
static GDExtensionPtrBuiltInMethod mock_get_builtin_method(
    GDExtensionVariantType t, GDExtensionConstStringNamePtr m, GDExtensionInt hash) {
    (void)hash;
    const char *name = NULL; memcpy(&name, m, sizeof(name));
    if (t == GDEXTENSION_VARIANT_TYPE_PACKED_BYTE_ARRAY && name) {
        if (strcmp(name, "size") == 0) return mock_pba_size;
        if (strcmp(name, "resize") == 0) return mock_pba_resize;
        if (strcmp(name, "clear") == 0) return mock_pba_clear;
    }
    if (t == GDEXTENSION_VARIANT_TYPE_ARRAY && name && strcmp(name, "push_back") == 0) {
        return mock_array_push_back;
    }
    if (t == GDEXTENSION_VARIANT_TYPE_VECTOR2 && name) {
        if (strcmp(name, "angle") == 0) return mock_builtin_vec2_angle;
        if (strcmp(name, "normalized") == 0) return mock_builtin_vec2_normalized;
        if (strcmp(name, "distance_to") == 0) return mock_builtin_vec2_distance_to;
        if (strcmp(name, "combine2") == 0) return mock_builtin_vec2_combine2;
    }
    return NULL;
}
static GDExtensionVariantFromTypeConstructorFunc mock_get_from_type(GDExtensionVariantType t) {
    switch (t) {
        case GDEXTENSION_VARIANT_TYPE_BOOL: return mock_from_bool;
        case GDEXTENSION_VARIANT_TYPE_INT: return mock_from_int;
        case GDEXTENSION_VARIANT_TYPE_FLOAT: return mock_from_float;
        case GDEXTENSION_VARIANT_TYPE_STRING: return mock_from_string;
        case GDEXTENSION_VARIANT_TYPE_STRING_NAME: return mock_from_string_name;
        case GDEXTENSION_VARIANT_TYPE_NODE_PATH: return mock_from_node_path;
        case GDEXTENSION_VARIANT_TYPE_RID: return mock_from_rid;
        case GDEXTENSION_VARIANT_TYPE_VECTOR2: return mock_from_vec2;
        case GDEXTENSION_VARIANT_TYPE_VECTOR3: return mock_from_vec3;
        case GDEXTENSION_VARIANT_TYPE_COLOR: return mock_from_color;
        case GDEXTENSION_VARIANT_TYPE_OBJECT: return mock_from_object;
        default: return NULL;
    }
}
static GDExtensionTypeFromVariantConstructorFunc mock_get_to_type(GDExtensionVariantType t) {
    switch (t) {
        case GDEXTENSION_VARIANT_TYPE_BOOL: return mock_to_bool;
        case GDEXTENSION_VARIANT_TYPE_INT: return mock_to_int;
        case GDEXTENSION_VARIANT_TYPE_FLOAT: return mock_to_float;
        case GDEXTENSION_VARIANT_TYPE_STRING: return mock_to_string;
        case GDEXTENSION_VARIANT_TYPE_STRING_NAME: return mock_to_string_name;
        case GDEXTENSION_VARIANT_TYPE_NODE_PATH: return mock_to_node_path;
        case GDEXTENSION_VARIANT_TYPE_RID: return mock_to_rid;
        case GDEXTENSION_VARIANT_TYPE_VECTOR2: return mock_to_vec2;
        case GDEXTENSION_VARIANT_TYPE_VECTOR3: return mock_to_vec3;
        case GDEXTENSION_VARIANT_TYPE_COLOR: return mock_to_color;
        case GDEXTENSION_VARIANT_TYPE_OBJECT: return mock_to_object;
        default: return NULL;
    }
}

static void mock_util_sin(GDExtensionTypePtr r_ret, const GDExtensionConstTypePtr *p_args, int p_count) {
    if (p_count == 1 && r_ret) {
        double v = sin(*(const double *)p_args[0]);
        memcpy(r_ret, &v, sizeof(v));
    }
}
static void mock_util_is_finite(GDExtensionTypePtr r_ret, const GDExtensionConstTypePtr *p_args, int p_count) {
    if (p_count == 1 && r_ret && p_args) {
        GDExtensionBool v = isfinite(*(const double *)p_args[0]) ? 1 : 0;
        memcpy(r_ret, &v, sizeof(v));
    }
}
static void mock_util_void0(GDExtensionTypePtr r_ret, const GDExtensionConstTypePtr *p_args, int p_count) {
    (void)r_ret; (void)p_args; (void)p_count;
    g_util_void0_calls++;
}
static void mock_util_f64_0(GDExtensionTypePtr r_ret, const GDExtensionConstTypePtr *p_args, int p_count) {
    (void)p_args; (void)p_count;
    if (r_ret) { double v = 12.5; memcpy(r_ret, &v, sizeof(v)); }
}
static void mock_util_i64_0(GDExtensionTypePtr r_ret, const GDExtensionConstTypePtr *p_args, int p_count) {
    (void)p_args; (void)p_count;
    if (r_ret) { int64_t v = 77; memcpy(r_ret, &v, sizeof(v)); }
}
static void mock_util_f64_1_i64(GDExtensionTypePtr r_ret, const GDExtensionConstTypePtr *p_args, int p_count) {
    if (r_ret && p_args && p_count == 1) {
        int64_t v = (int64_t)(*(const double *)p_args[0] * 100.0);
        memcpy(r_ret, &v, sizeof(v));
    }
}
static void mock_util_f64_2(GDExtensionTypePtr r_ret, const GDExtensionConstTypePtr *p_args, int p_count) {
    if (r_ret && p_args && p_count == 2) {
        double v = *(const double *)p_args[0] + *(const double *)p_args[1];
        memcpy(r_ret, &v, sizeof(v));
    }
}
static void mock_util_f64_bool_2(GDExtensionTypePtr r_ret, const GDExtensionConstTypePtr *p_args, int p_count) {
    if (r_ret && p_args && p_count == 2) {
        GDExtensionBool v = *(const double *)p_args[0] < *(const double *)p_args[1] ? 1 : 0;
        memcpy(r_ret, &v, sizeof(v));
    }
}
static void mock_util_f64_3(GDExtensionTypePtr r_ret, const GDExtensionConstTypePtr *p_args, int p_count) {
    if (r_ret && p_args && p_count == 3) {
        double v = *(const double *)p_args[0] + *(const double *)p_args[1] + *(const double *)p_args[2];
        memcpy(r_ret, &v, sizeof(v));
    }
}
static void mock_util_f64_5(GDExtensionTypePtr r_ret, const GDExtensionConstTypePtr *p_args, int p_count) {
    if (r_ret && p_args && p_count == 5) {
        double v = 0.0;
        for (int i = 0; i < 5; ++i) v += *(const double *)p_args[i];
        memcpy(r_ret, &v, sizeof(v));
    }
}
static void mock_util_i64_1_i64(GDExtensionTypePtr r_ret, const GDExtensionConstTypePtr *p_args, int p_count) {
    if (r_ret && p_args && p_count == 1) {
        int64_t v = *(const int64_t *)p_args[0] + 1;
        memcpy(r_ret, &v, sizeof(v));
    }
}
static void mock_util_i64_bool_1(GDExtensionTypePtr r_ret, const GDExtensionConstTypePtr *p_args, int p_count) {
    if (r_ret && p_args && p_count == 1) {
        GDExtensionBool v = *(const int64_t *)p_args[0] > 0 ? 1 : 0;
        memcpy(r_ret, &v, sizeof(v));
    }
}
static void mock_util_void_i64_1(GDExtensionTypePtr r_ret, const GDExtensionConstTypePtr *p_args, int p_count) {
    (void)r_ret;
    if (p_args && p_count == 1) g_util_last_i64 = *(const int64_t *)p_args[0];
}
static void mock_util_i64_i64_2(GDExtensionTypePtr r_ret, const GDExtensionConstTypePtr *p_args, int p_count) {
    if (r_ret && p_args && p_count == 2) {
        int64_t v = *(const int64_t *)p_args[0] + *(const int64_t *)p_args[1];
        memcpy(r_ret, &v, sizeof(v));
    }
}
static void mock_util_i64_i64_i64_3(GDExtensionTypePtr r_ret, const GDExtensionConstTypePtr *p_args, int p_count) {
    if (r_ret && p_args && p_count == 3) {
        int64_t v = *(const int64_t *)p_args[0] + *(const int64_t *)p_args[1] + *(const int64_t *)p_args[2];
        memcpy(r_ret, &v, sizeof(v));
    }
}
static void mock_util_f64_i64_2_i64(GDExtensionTypePtr r_ret, const GDExtensionConstTypePtr *p_args, int p_count) {
    if (r_ret && p_args && p_count == 2) {
        int64_t v = (int64_t)(*(const double *)p_args[0] * 10.0) + *(const int64_t *)p_args[1];
        memcpy(r_ret, &v, sizeof(v));
    }
}
static GDExtensionPtrUtilityFunction mock_get_util(GDExtensionConstStringNamePtr p_name, GDExtensionInt hash) {
    (void)hash;
    const char *name = NULL; memcpy(&name, p_name, sizeof(name));
    if (!name) return NULL;
    if (strcmp(name, "sin") == 0) return mock_util_sin;
    if (strcmp(name, "is_finite") == 0) return mock_util_is_finite;
    if (strcmp(name, "void0") == 0) return mock_util_void0;
    if (strcmp(name, "f640") == 0) return mock_util_f64_0;
    if (strcmp(name, "i640") == 0) return mock_util_i64_0;
    if (strcmp(name, "f641i") == 0) return mock_util_f64_1_i64;
    if (strcmp(name, "f642") == 0) return mock_util_f64_2;
    if (strcmp(name, "f64b2") == 0) return mock_util_f64_bool_2;
    if (strcmp(name, "f643") == 0) return mock_util_f64_3;
    if (strcmp(name, "f645") == 0) return mock_util_f64_5;
    if (strcmp(name, "i641i") == 0) return mock_util_i64_1_i64;
    if (strcmp(name, "i64b1") == 0) return mock_util_i64_bool_1;
    if (strcmp(name, "voidi1") == 0) return mock_util_void_i64_1;
    if (strcmp(name, "i64i2") == 0) return mock_util_i64_i64_2;
    if (strcmp(name, "i64i3") == 0) return mock_util_i64_i64_i64_3;
    if (strcmp(name, "f64i2") == 0) return mock_util_f64_i64_2_i64;
    return NULL;
}

static GDExtensionObjectPtr mock_construct_object3(GDExtensionConstStringNamePtr cls) { (void)cls; return (GDExtensionObjectPtr)(uintptr_t)0x1000; }
static void mock_object_destroy(GDExtensionObjectPtr obj) { (void)obj; }
static GDExtensionMethodBindPtr mock_get_method_bind(
    GDExtensionConstStringNamePtr cls, GDExtensionConstStringNamePtr mth, GDExtensionInt hash) {
    (void)cls; (void)mth;
    g_get_method_bind_calls++;
    return (GDExtensionMethodBindPtr)(uintptr_t)(0x2000 + (uintptr_t)(hash & 0xffff));
}
static void *mock_get_class_tag(GDExtensionConstStringNamePtr cls) {
    const char *name = NULL; memcpy(&name, cls, sizeof(name));
    if (name && strcmp(name, "Node2D") == 0) return (void *)(uintptr_t)0x4001;
    return NULL;
}
static GDExtensionObjectPtr mock_cast_to(GDExtensionConstObjectPtr obj, void *tag) {
    if (tag == (void *)(uintptr_t)0x4001) return (GDExtensionObjectPtr)obj;
    return NULL;
}
static GDObjectInstanceID mock_get_instance_id(GDExtensionConstObjectPtr obj) { return obj ? 777 : 0; }
static GDExtensionObjectPtr mock_get_instance_from_id(GDObjectInstanceID id) { return id == 777 ? (GDExtensionObjectPtr)(uintptr_t)0x1000 : NULL; }
static void mock_set_binding(GDExtensionObjectPtr o, void *tok, void *b, const GDExtensionInstanceBindingCallbacks *cb) {
    (void)o; (void)tok; (void)cb; g_last_binding = b;
}
static void *mock_get_binding(GDExtensionObjectPtr o, void *tok, const GDExtensionInstanceBindingCallbacks *cb) {
    (void)o; (void)tok; (void)cb; return g_last_binding;
}
static void mock_free_binding(GDExtensionObjectPtr o, void *tok) { (void)o; (void)tok; g_last_binding = NULL; }
static void mock_editor_add(GDExtensionConstStringNamePtr cls) { (void)cls; g_editor_plugins++; }
static void mock_editor_remove(GDExtensionConstStringNamePtr cls) { (void)cls; g_editor_plugins--; }

static void mock_register_class6(
    GDExtensionClassLibraryPtr lib, GDExtensionConstStringNamePtr cls,
    GDExtensionConstStringNamePtr parent, const GDExtensionClassCreationInfo6 *info) {
    (void)lib; (void)cls; (void)parent;
    g_register_class_calls++;
    g_last_create_fn = info->create_instance_func;
    g_last_recreate_fn = info->recreate_instance_func;
}
static void mock_register_method(
    GDExtensionClassLibraryPtr lib, GDExtensionConstStringNamePtr cls,
    const GDExtensionClassMethodInfo *info) {
    (void)lib; (void)cls;
    g_last_method_call_fn = info->call_func;
    g_last_method_ptrcall_fn = info->ptrcall_func;
    g_last_default_arg_count = info->default_argument_count;
    g_last_ret_meta = info->return_value_metadata;
    g_last_arg_meta = info->argument_count > 0 ? info->arguments_metadata[0] : GDEXTENSION_METHOD_ARGUMENT_METADATA_NONE;
}
static void mock_register_property(
    GDExtensionClassLibraryPtr lib, GDExtensionConstStringNamePtr cls,
    const GDExtensionPropertyInfo *info, GDExtensionConstStringNamePtr setter,
    GDExtensionConstStringNamePtr getter) {
    (void)lib; (void)cls; (void)setter; (void)getter;
    g_register_prop_calls++;
    const char *pc = NULL;
    if (info && info->class_name) memcpy(&pc, info->class_name, sizeof(pc));
    strncpy(g_last_prop_class, pc ? pc : "", sizeof(g_last_prop_class) - 1);
}
static void mock_register_signal(
    GDExtensionClassLibraryPtr lib, GDExtensionConstStringNamePtr cls,
    GDExtensionConstStringNamePtr sig, const GDExtensionPropertyInfo *args, GDExtensionInt argc) {
    (void)lib; (void)cls; (void)sig; (void)args; (void)argc;
    g_register_signal_calls++;
}
static void mock_unregister_class(GDExtensionClassLibraryPtr lib, GDExtensionConstStringNamePtr cls) { (void)lib; (void)cls; }
static void mock_object_set_instance(GDExtensionObjectPtr obj, GDExtensionConstStringNamePtr cls, GDExtensionClassInstancePtr inst) { (void)obj; (void)cls; (void)inst; }

static void mock_object_ptrcall(
    GDExtensionMethodBindPtr mb, GDExtensionObjectPtr obj,
    const GDExtensionConstTypePtr *args, GDExtensionTypePtr ret) {
    (void)obj;
    uintptr_t tag = (uintptr_t)mb;
    if (tag == (0x2000 + 0x10) && ret) {
        float v[2] = {3.5f, -7.25f}; memcpy(ret, v, sizeof(v));
    } else if (tag == (0x2000 + 0x11) && ret) {
        float v[3] = {1.0f, 2.0f, 3.0f}; memcpy(ret, v, sizeof(v));
    } else if (tag == (0x2000 + 0x12) && ret) {
        float c[4] = {0.25f, 0.5f, 0.75f, 1.0f}; memcpy(ret, c, sizeof(c));
    } else if (tag == (0x2000 + 0x20) && ret) {
        mock_string_new_utf8(ret, "hello-godot", 11);
    } else if (tag == (0x2000 + 0x21) && ret) {
        mock_string_name_new_utf8(ret, "mock_sn", 7);
    } else if (tag == (0x2000 + 0x30) && args && ret) {
        double sum = *(const double *)args[0] + (double)(*(const int64_t *)args[1]);
        memcpy(ret, &sum, sizeof(sum));
    } else if (tag == (0x2000 + 0x31) && ret) {
        int64_t rc = 7; memcpy(ret, &rc, sizeof(rc));
    } else if (tag == (0x2000 + 0x40) && ret) {
        mock_string_new_utf8(ret, "hello-godot", 11);
    } else if (tag == (0x2000 + 0x41) && ret) {
        mock_string_name_new_utf8(ret, "mock_sn", 7);
    } else if (tag == (0x2000 + 0x50) && args && ret) {
        int64_t rc = *(const int64_t *)args[0] + (*(const GDExtensionBool *)args[1] ? 100 : 0);
        memcpy(ret, &rc, sizeof(rc));
    } else if (tag == (0x2000 + 0x51) && args && ret) {
        double rc = *(const double *)args[0] + (*(const GDExtensionBool *)args[1] ? 100.0 : 0.0);
        memcpy(ret, &rc, sizeof(rc));
    } else if (tag == (0x2000 + 0x60) && ret) {
        void *rc = (void *)(uintptr_t)0x1234; memcpy(ret, &rc, sizeof(rc));
    } else if (tag == (0x2000 + 0x61) && args && ret) {
        int64_t rc = *(const int64_t *)args[0]; memcpy(ret, &rc, sizeof(rc));
    } else if (tag == (0x2000 + 0x70) && args) {
        const char *s = NULL; if (args[0]) memcpy(&s, args[0], sizeof(s));
        g_last_arg_string[0] = '\0';
        if (s) { strncpy(g_last_arg_string, s, sizeof(g_last_arg_string) - 1); g_last_arg_string[sizeof(g_last_arg_string) - 1] = '\0'; }
    } else if (tag == (0x2000 + 0x71) && args && ret) {
        const char *s = NULL; if (args[0]) memcpy(&s, args[0], sizeof(s));
        g_last_arg_string[0] = '\0';
        if (s) { strncpy(g_last_arg_string, s, sizeof(g_last_arg_string) - 1); g_last_arg_string[sizeof(g_last_arg_string) - 1] = '\0'; }
        GDExtensionBool rc = (s && strlen(s) == 3 && memcmp(s, "abc", 3) == 0) ? 1 : 0;
        memcpy(ret, &rc, sizeof(rc));
    } else if (tag == (0x2000 + 0x72) && args && ret) {
        const char *s = NULL; if (args[0]) memcpy(&s, args[0], sizeof(s));
        int64_t rc = s ? (int64_t)strlen(s) : -1;
        memcpy(ret, &rc, sizeof(rc));
    } else if (tag == (0x2000 + 0x73) && args && ret) {
        const char *s = NULL; if (args[0]) memcpy(&s, args[0], sizeof(s));
        double rc = s ? (double)strlen(s) + 0.5 : -1.0;
        memcpy(ret, &rc, sizeof(rc));
    } else if (tag == (0x2000 + 0x74) && args && ret) {
        const char *s = NULL; if (args[0]) memcpy(&s, args[0], sizeof(s));
        void *rc = (void *)(uintptr_t)(0xABC0u + (s ? strlen(s) : 0));
        memcpy(ret, &rc, sizeof(rc));
    } else if (tag == (0x2000 + 0x75) && args && ret) {
        const char *a = NULL, *b = NULL;
        if (args[0]) memcpy(&a, args[0], sizeof(a));
        if (args[1]) memcpy(&b, args[1], sizeof(b));
        GDExtensionBool rc = (a && b && strcmp(a, "left") == 0 && strcmp(b, "right") == 0) ? 1 : 0;
        memcpy(ret, &rc, sizeof(rc));
    } else if (tag == (0x2000 + 0x76) && args) {
        float v[2] = {0, 0}; memcpy(v, args[0], sizeof(v));
        g_last_arg_sum = (double)v[0] + (double)v[1];
    } else if (tag == (0x2000 + 0x77) && args) {
        g_last_arg_sum = (double)(*(const int64_t *)args[0]) + *(const double *)args[1];
    } else if (tag == (0x2000 + 0x78) && args) {
        float v[2] = {0, 0}; memcpy(v, args[0], sizeof(v));
        g_last_arg_sum = (double)v[0] + (double)v[1] + (*(const GDExtensionBool *)args[1] ? 1.0 : 0.0);
    } else if (tag == (0x2000 + 0x79) && args) {
        float v[3] = {0, 0, 0}; memcpy(v, args[0], sizeof(v));
        g_last_arg_sum = (double)v[0] + (double)v[1] + (double)v[2] + *(const double *)args[1];
    } else if (tag == (0x2000 + 0x7a) && args) {
        void *o = NULL; memcpy(&o, args[0], sizeof(o));
        g_last_arg_ptr_sum = (uintptr_t)o + (*(const GDExtensionBool *)args[1] ? 1u : 0u);
    } else if (tag == (0x2000 + 0x7b) && args) {
        g_last_arg_sum = (double)(*(const int64_t *)args[0] + *(const int64_t *)args[1] + *(const int64_t *)args[2]);
    } else if (tag == (0x2000 + 0x7c) && ret) {
        uint64_t rid = 0x5566778899AABBCCULL; memcpy(ret, &rid, sizeof(rid));
    } else if (tag == (0x2000 + 0x7d) && args && ret) {
        int64_t value = *(const int64_t *)args[0];
        uint8_t flag = *(const GDExtensionBool *)args[1];
        void *rc = (void *)(uintptr_t)(value == 9 && flag ? 0x2222 : 0);
        memcpy(ret, &rc, sizeof(rc));
    } else if (tag == (0x2000 + 0x7e) && args) {
        void *o = NULL; memcpy(&o, args[0], sizeof(o));
        uint8_t flag = *(const GDExtensionBool *)args[1];
        int64_t value = *(const int64_t *)args[2];
        g_last_arg_ptr_sum = (uintptr_t)o + (flag ? 1u : 0u) + (uintptr_t)value;
    }
}
typedef struct {
    char key[64];
    gdblood_variant_t val;
    int used;
} mock_dict_entry_t;
typedef struct {
    mock_dict_entry_t entries[4];
    int count;
} mock_dict_t;
static mock_dict_t *mock_dict_from_handle(GDExtensionConstTypePtr p_self) {
    mock_dict_t *d = NULL;
    if (p_self) memcpy(&d, p_self, sizeof(d));
    return d;
}
static const char *mock_dict_key(GDExtensionConstVariantPtr p_key) {
    const mock_variant_t *mv = NULL;
    if (p_key) memcpy(&mv, p_key, sizeof(mv));
    if (!mv || mv->type != GDEXTENSION_VARIANT_TYPE_STRING || !mv->data.str) return NULL;
    return mv->data.str;
}
static GDExtensionVariantPtr mock_dictionary_operator_index(GDExtensionTypePtr p_self, GDExtensionConstVariantPtr p_key) {
    mock_dict_t *d = mock_dict_from_handle(p_self);
    const char *key = mock_dict_key(p_key);
    if (!d || !key) return NULL;
    for (int i = 0; i < d->count; ++i) {
        if (strcmp(d->entries[i].key, key) == 0) return &d->entries[i].val;
    }
    if (d->count >= 4) return NULL;
    mock_dict_entry_t *e = &d->entries[d->count++];
    memset(e, 0, sizeof(*e));
    strncpy(e->key, key, sizeof(e->key) - 1);
    e->used = 1;
    return &e->val;
}
static GDExtensionVariantPtr mock_dictionary_operator_index_const(GDExtensionConstTypePtr p_self, GDExtensionConstVariantPtr p_key) {
    const mock_dict_t *d = mock_dict_from_handle(p_self);
    const char *key = mock_dict_key(p_key);
    if (!d || !key) return NULL;
    for (int i = 0; i < d->count; ++i) {
        if (strcmp(d->entries[i].key, key) == 0) return (GDExtensionVariantPtr)&d->entries[i].val;
    }
    return NULL;
}

static void mock_object_call(
    GDExtensionMethodBindPtr mb, GDExtensionObjectPtr obj,
    const GDExtensionConstVariantPtr *args, GDExtensionInt arg_count,
    GDExtensionVariantPtr r_return, GDExtensionCallError *r_error) {
    (void)mb; (void)obj; (void)args; (void)arg_count; (void)r_return;
    if (r_error) { r_error->error = GDEXTENSION_CALL_OK; }
}
static GDExtensionObjectPtr mock_get_singleton(GDExtensionConstStringNamePtr name) { (void)name; return (GDExtensionObjectPtr)(uintptr_t)0x3000; }

#define MOCK_FN(fn) ((GDExtensionInterfaceFunctionPtr)(uintptr_t)(fn))
static GDExtensionInterfaceFunctionPtr mock_get_proc_address(const char *n) {
    if (strcmp(n, "get_godot_version2") == 0) return MOCK_FN(mock_get_godot_version2);
    if (strcmp(n, "print_warning") == 0) return MOCK_FN(mock_print_warning);
    if (strcmp(n, "print_error") == 0) return MOCK_FN(mock_print_error);
    if (strcmp(n, "mem_alloc2") == 0) return MOCK_FN(mock_mem_alloc2);
    if (strcmp(n, "mem_free2") == 0) return MOCK_FN(mock_mem_free2);
    if (strcmp(n, "string_new_with_utf8_chars_and_len2") == 0) return MOCK_FN(mock_string_new_utf8);
    if (strcmp(n, "string_to_utf8_chars") == 0) return MOCK_FN(mock_string_to_utf8);
    if (strcmp(n, "string_name_new_with_utf8_chars_and_len") == 0) return MOCK_FN(mock_string_name_new_utf8);
    if (strcmp(n, "variant_get_ptr_destructor") == 0) return MOCK_FN(mock_get_destructor);
    if (strcmp(n, "variant_get_ptr_constructor") == 0) return MOCK_FN(mock_get_ctor);
    if (strcmp(n, "variant_get_ptr_builtin_method") == 0) return MOCK_FN(mock_get_builtin_method);
    if (strcmp(n, "variant_get_ptr_utility_function") == 0) return MOCK_FN(mock_get_util);
    if (strcmp(n, "variant_new_nil") == 0) return MOCK_FN(mock_variant_new_nil);
    if (strcmp(n, "variant_new_copy") == 0) return MOCK_FN(mock_variant_new_copy);
    if (strcmp(n, "variant_destroy") == 0) return MOCK_FN(mock_variant_destroy);
    if (strcmp(n, "variant_get_type") == 0) return MOCK_FN(mock_variant_get_type);
    if (strcmp(n, "get_variant_from_type_constructor") == 0) return MOCK_FN(mock_get_from_type);
    if (strcmp(n, "get_variant_to_type_constructor") == 0) return MOCK_FN(mock_get_to_type);
    if (strcmp(n, "classdb_construct_object3") == 0) return MOCK_FN(mock_construct_object3);
    if (strcmp(n, "classdb_get_method_bind") == 0) return MOCK_FN(mock_get_method_bind);
    if (strcmp(n, "classdb_get_class_tag") == 0) return MOCK_FN(mock_get_class_tag);
    if (strcmp(n, "classdb_register_extension_class6") == 0) return MOCK_FN(mock_register_class6);
    if (strcmp(n, "classdb_register_extension_class_method") == 0) return MOCK_FN(mock_register_method);
    if (strcmp(n, "classdb_register_extension_class_property") == 0) return MOCK_FN(mock_register_property);
    if (strcmp(n, "classdb_register_extension_class_signal") == 0) return MOCK_FN(mock_register_signal);
    if (strcmp(n, "classdb_unregister_extension_class") == 0) return MOCK_FN(mock_unregister_class);
    if (strcmp(n, "object_destroy") == 0) return MOCK_FN(mock_object_destroy);
    if (strcmp(n, "object_set_instance") == 0) return MOCK_FN(mock_object_set_instance);
    if (strcmp(n, "object_cast_to") == 0) return MOCK_FN(mock_cast_to);
    if (strcmp(n, "object_get_instance_id") == 0) return MOCK_FN(mock_get_instance_id);
    if (strcmp(n, "object_get_instance_from_id") == 0) return MOCK_FN(mock_get_instance_from_id);
    if (strcmp(n, "object_get_instance_binding") == 0) return MOCK_FN(mock_get_binding);
    if (strcmp(n, "object_set_instance_binding") == 0) return MOCK_FN(mock_set_binding);
    if (strcmp(n, "object_free_instance_binding") == 0) return MOCK_FN(mock_free_binding);
    if (strcmp(n, "object_method_bind_ptrcall") == 0) return MOCK_FN(mock_object_ptrcall);
    if (strcmp(n, "object_method_bind_call") == 0) return MOCK_FN(mock_object_call);
    if (strcmp(n, "global_get_singleton") == 0) return MOCK_FN(mock_get_singleton);
    if (strcmp(n, "editor_add_plugin") == 0) return MOCK_FN(mock_editor_add);
    if (strcmp(n, "editor_remove_plugin") == 0) return MOCK_FN(mock_editor_remove);
    if (strcmp(n, "packed_byte_array_operator_index") == 0) return MOCK_FN(mock_pba_idx);
    if (strcmp(n, "packed_byte_array_operator_index_const") == 0) return MOCK_FN(mock_pba_idx_const);
    if (strcmp(n, "dictionary_operator_index") == 0) return MOCK_FN(mock_dictionary_operator_index);
    if (strcmp(n, "dictionary_operator_index_const") == 0) return MOCK_FN(mock_dictionary_operator_index_const);
    return NULL;
}

static GDExtensionInterfaceFunctionPtr incomplete_get_proc_address(const char *p_name) {
    if (strcmp(p_name, "object_method_bind_ptrcall") == 0) return NULL;
    return mock_get_proc_address(p_name);
}

static void *dummy_create(int64_t tag, uint8_t notify) { (void)tag; (void)notify; return NULL; }
static void *dummy_recreate(int64_t tag, void *obj) { (void)tag; return obj; }
static int32_t dummy_method_call(int64_t tag, void *inst, const void *const *args, int64_t argc, void *ret) {
    (void)tag; (void)inst; (void)args; (void)argc; (void)ret;
    gdblood_sys_set_call_error(2, GDEXTENSION_VARIANT_TYPE_FLOAT);
    return (int32_t)GDEXTENSION_CALL_ERROR_INVALID_ARGUMENT;
}
static void dummy_ptrcall(int64_t tag, void *inst, const void *const *args, void *ret) {
    (void)tag; (void)inst; (void)args; (void)ret;
    g_ptrcall_cb_invocations++;
}

static int worker_thread_fn(void *arg) {
    (void)arg;
    char buf[32];
    for (int i = 0; i < 64; ++i) {
        int n = snprintf(buf, sizeof(buf), "worker_m_%d", i);
        (void)gdblood_sys_get_method_bind((const uint8_t *)"Worker", 6, (const uint8_t *)buf, (size_t)n, i + 10000);
    }
    (void)gdblood_sys_get_method_bind_slot(5, (const uint8_t *)"Worker", 6, (const uint8_t *)"tick", 4, 555);
    (void)gdblood_sys_get_class_tag_slot(2, (const uint8_t *)"Node2D", 6);
    gdblood_string_name_t sn = {{0}};
    gdblood_sys_string_name_new_utf8(&sn, (const uint8_t *)"worker_sn", 9);
    assert(gdblood_sys_string_name_equals_utf8(&sn, (const uint8_t *)"worker_sn", 9) == 1);
    gdblood_sys_string_name_destroy(&sn);
    // Worker exits WITHOUT calling gdblood_sys_reset_thread_caches() — TLS destructor must clean up!
    return 0;
}
#if MOCK_THREAD_MODE == 3
static DWORD WINAPI worker_thread_win(LPVOID arg) { return (DWORD)worker_thread_fn(arg); }
#elif MOCK_THREAD_MODE == 2
static void *worker_thread_posix(void *arg) { return worker_thread_fn(arg) == 0 ? NULL : (void *)1; }
#endif

int main(void) {
    GDExtensionInitialization init;
    memset(&init, 0, sizeof(init));

    assert(gdblood_sys_init((void *)incomplete_get_proc_address, NULL, &init, 2, NULL, NULL) == 0);
    assert(gdblood_sys_init((void *)mock_get_proc_address, NULL, &init, 2, NULL, NULL) == 1);
    assert(gdblood_sys_is_single_precision() == 1);
    assert(gdblood_sys_real_size() == 4);
    assert(gdblood_sys_variant_size() == 24);
    assert(gdblood_sys_godot_version_major() == 4);
    assert(gdblood_sys_godot_version_minor() == 8);
    assert(gdblood_sys_godot_version_patch() == 0);

    // Growable MethodBind cache beyond initial 1024 capacity!
    char mname[32];
    for (int i = 0; i < 1500; ++i) {
        int n = snprintf(mname, sizeof(mname), "m_%d", i);
        assert(gdblood_sys_get_method_bind((const uint8_t *)"Node2D", 6, (const uint8_t *)mname, (size_t)n, i + 1) != NULL);
    }
    assert(gdblood_sys_method_bind_cache_size() == 1500);
    assert(gdblood_sys_method_bind_cache_cap() >= 2048);

    // Dense O(1) slot cache hits without re-calling Godot.
    int before_slot = g_get_method_bind_calls;
    void *s1 = gdblood_sys_get_method_bind_slot(42, (const uint8_t *)"Node2D", 6, (const uint8_t *)"fast", 4, 0x31);
    void *s2 = gdblood_sys_get_method_bind_slot(42, (const uint8_t *)"Node2D", 6, (const uint8_t *)"fast", 4, 0x31);
    assert(s1 != NULL && s1 == s2);
    assert(g_get_method_bind_calls == before_slot + 1);
    assert(gdblood_sys_method_bind_slot_hits() >= 1);
    assert(gdblood_sys_ptrcall_slot_i64_0(42, (const uint8_t *)"Node2D", 6, (const uint8_t *)"fast", 4, 0x31, (void *)(uintptr_t)0x1000) == 7);

    // Dynamic StringName cache growth past 256 entries.
    for (int i = 0; i < 300; ++i) {
        int n = snprintf(mname, sizeof(mname), "sn_%d", i);
        gdblood_string_name_t sn = {{0}};
        gdblood_sys_string_name_new_utf8(&sn, (const uint8_t *)mname, (size_t)n);
        gdblood_sys_string_name_destroy(&sn);
    }
    assert(gdblood_sys_string_name_cache_cap() >= 512);

    // Worker-thread automatic TLS cleanup test (C11 TSS, pthread, or Win32 FLS).
#if MOCK_THREAD_MODE == 1
    thrd_t thr;
    assert(thrd_create(&thr, worker_thread_fn, NULL) == thrd_success);
    int res = 0;
    assert(thrd_join(thr, &res) == thrd_success && res == 0);
#elif MOCK_THREAD_MODE == 3
    HANDLE thr = CreateThread(NULL, 0, worker_thread_win, NULL, 0, NULL);
    assert(thr != NULL);
    assert(WaitForSingleObject(thr, INFINITE) == WAIT_OBJECT_0);
    DWORD res = 1;
    assert(GetExitCodeThread(thr, &res) && res == 0);
    CloseHandle(thr);
#else
    pthread_t thr;
    assert(pthread_create(&thr, NULL, worker_thread_posix, NULL) == 0);
    void *res = (void *)1;
    assert(pthread_join(thr, &res) == 0 && res == NULL);
#endif

    // Staged emit_signal cleans up live Variants on abort and errors on overflow.
    gdblood_sys_emit_signal_begin((void *)(uintptr_t)0x1000, (const uint8_t *)"sig", 3);
    gdblood_sys_emit_signal_push_nil();
    gdblood_sys_emit_signal_push_bool(1);
    gdblood_sys_emit_signal_push_i64(99);
    gdblood_sys_emit_signal_push_f64(1.5);
    gdblood_sys_emit_signal_push_utf8((const uint8_t *)"abc", 3);
    gdblood_sys_emit_signal_push_string_name_utf8((const uint8_t *)"sn", 2);
    gdblood_sys_emit_signal_push_node_path_utf8((const uint8_t *)"../A", 4);
    gdblood_sys_emit_signal_push_rid(123);
    gdblood_sys_emit_signal_push_vector2(1.0f, 2.0f);
    gdblood_sys_emit_signal_push_vector3(1.0f, 2.0f, 3.0f);
    gdblood_sys_emit_signal_push_color(0.1f, 0.2f, 0.3f, 1.0f);
    gdblood_sys_emit_signal_push_object((void *)(uintptr_t)0x1000);
    assert(g_live_variants == 12);
    gdblood_sys_emit_signal_begin((void *)(uintptr_t)0x1000, (const uint8_t *)"sig2", 4);
    assert(g_live_variants == 0);
    for (int i = 0; i < 17; ++i) gdblood_sys_emit_signal_push_i64(i);
    assert(gdblood_sys_emit_signal_commit() == (int32_t)GDEXTENSION_CALL_ERROR_TOO_MANY_ARGUMENTS);
    assert(g_error_reports >= 1 && g_live_variants == 0);

    // Abstract vs concrete class registration + lifecycle callbacks + icon_path.
    gdblood_sys_set_dispatch_callbacks(dummy_create, NULL, NULL, NULL, NULL, NULL, dummy_method_call);
    gdblood_sys_set_extended_callbacks(NULL, NULL, NULL, NULL, NULL, dummy_ptrcall);
    gdblood_sys_set_lifecycle_callbacks(dummy_recreate, NULL, NULL, NULL, NULL, NULL);
    gdblood_sys_register_class_ex((const uint8_t *)"Base", 4, (const uint8_t *)"Node", 4, 1, 0, 1, 1, 0, NULL, 0);
    assert(g_last_create_fn == NULL && g_last_recreate_fn == NULL);
    gdblood_sys_register_class_ex((const uint8_t *)"Concrete", 8, (const uint8_t *)"Node", 4, 2, 0, 0, 1, 0, (const uint8_t *)"res://icon.svg", 14);
    assert(g_register_class_calls == 2 && g_last_create_fn != NULL && g_last_recreate_fn != NULL);

    // Method metadata + call_error (argument, expected) propagation + defaults.
    gdblood_sys_method_spec_begin((const uint8_t *)"Concrete", 8, (const uint8_t *)"foo", 3, 7, 1, 1, 3);
    gdblood_sys_method_spec_set_return_class((const uint8_t *)"Node2D", 6);
    gdblood_sys_method_spec_set_return_metadata(10);
    gdblood_sys_method_spec_add_arg_ex((const uint8_t *)"x", 1, 3, NULL, 0, 0, NULL, 0, 0);
    gdblood_sys_method_spec_set_last_arg_metadata(9);
    gdblood_sys_method_spec_add_default_nil();
    gdblood_sys_method_spec_add_default_bool(1);
    gdblood_sys_method_spec_add_default_i64(42);
    gdblood_sys_method_spec_add_default_f64(2.5);
    gdblood_sys_method_spec_add_default_utf8((const uint8_t *)"hi", 2);
    gdblood_sys_method_spec_add_default_string_name_utf8((const uint8_t *)"sn", 2);
    assert(gdblood_sys_method_spec_commit() == 0);
    assert(g_last_default_arg_count == 6 && g_last_ret_meta == 10 && g_last_arg_meta == 9);
    GDExtensionCallError call_err;
    memset(&call_err, 0, sizeof(call_err));
    g_last_method_call_fn((void *)(intptr_t)7, NULL, NULL, 0, NULL, &call_err);
    assert(call_err.error == GDEXTENSION_CALL_ERROR_INVALID_ARGUMENT);
    assert(call_err.argument == 2 && call_err.expected == GDEXTENSION_VARIANT_TYPE_FLOAT);
    g_last_method_ptrcall_fn((void *)(intptr_t)7, NULL, NULL, NULL);
    assert(g_ptrcall_cb_invocations == 1);

    // Typed Object property & signal registration.
    gdblood_sys_register_property_ex(
        (const uint8_t *)"Concrete", 8, (const uint8_t *)"target", 6,
        GDEXTENSION_VARIANT_TYPE_OBJECT, (const uint8_t *)"Node2D", 6,
        0, NULL, 0, 6, NULL, 0, NULL, 0);
    assert(g_register_prop_calls == 1 && strcmp(g_last_prop_class, "Node2D") == 0);
    gdblood_sys_signal_spec_begin((const uint8_t *)"Concrete", 8, (const uint8_t *)"changed", 7);
    gdblood_sys_signal_spec_add_arg_ex((const uint8_t *)"node", 4, GDEXTENSION_VARIANT_TYPE_OBJECT, (const uint8_t *)"Node2D", 6, 0, NULL, 0, 0);
    assert(gdblood_sys_signal_spec_commit() == 0 && g_register_signal_calls == 1);

    // Cast, instance ID, instance binding, editor plugin, singleton, construct/destroy.
    void *obj = gdblood_sys_construct_object((const uint8_t *)"Node2D", 6);
    assert(obj != NULL);
    assert(gdblood_sys_object_cast_to_class_slot(obj, 0, (const uint8_t *)"Node2D", 6) == obj);
    assert(gdblood_sys_object_cast_to_class_slot(obj, 1, (const uint8_t *)"Control", 7) == NULL);
    assert(gdblood_sys_object_get_instance_id(obj) == 777);
    assert(gdblood_sys_object_get_instance_from_id(777) == obj);
    gdblood_sys_object_set_instance_binding(obj, (void *)1, (void *)0xBEEF, NULL);
    assert(gdblood_sys_object_get_instance_binding(obj, (void *)1, NULL) == (void *)0xBEEF);
    gdblood_sys_object_free_instance_binding(obj, (void *)1);
    assert(gdblood_sys_object_get_instance_binding(obj, (void *)1, NULL) == NULL);
    assert(gdblood_sys_get_singleton((const uint8_t *)"Engine", 6) != NULL);
    gdblood_sys_editor_add_plugin((const uint8_t *)"MyPlugin", 8);
    assert(g_editor_plugins == 1);
    gdblood_sys_editor_remove_plugin((const uint8_t *)"MyPlugin", 8);
    assert(g_editor_plugins == 0);
    gdblood_sys_object_destroy(obj);

    // Utility call slot test (sin).
    gdblood_sys_utility_call_begin_slot(0, (const uint8_t *)"sin", 3, 2140049587);
    gdblood_sys_ptrcall_push_f64(0.5);
    assert(fabs(gdblood_sys_ptrcall_commit_f64() - sin(0.5)) < 1e-12);

    // Staged ptrcall return types (vec2, vec3, color, string, string_name, multi-arg).
    gdblood_sys_ptrcall_begin(gdblood_sys_get_method_bind((const uint8_t *)"N", 1, (const uint8_t *)"v2", 2, 0x10), obj);
    gdblood_sys_ptrcall_commit_vec2_last();
    assert(fabsf(gdblood_sys_last_f32(0) - 3.5f) < 1e-6f);
    gdblood_sys_ptrcall_begin(gdblood_sys_get_method_bind((const uint8_t *)"N", 1, (const uint8_t *)"v3", 2, 0x11), obj);
    gdblood_sys_ptrcall_commit_vec3_last();
    assert(fabsf(gdblood_sys_last_f32(2) - 3.0f) < 1e-6f);
    gdblood_sys_ptrcall_begin(gdblood_sys_get_method_bind((const uint8_t *)"N", 1, (const uint8_t *)"c", 1, 0x12), obj);
    gdblood_sys_ptrcall_commit_color_last();
    assert(fabsf(gdblood_sys_last_f32(1) - 0.5f) < 1e-6f);
    gdblood_sys_ptrcall_begin(gdblood_sys_get_method_bind((const uint8_t *)"N", 1, (const uint8_t *)"s", 1, 0x20), obj);
    assert(gdblood_sys_ptrcall_commit_string_last() == 11 && gdblood_sys_last_utf8_len() == 11);
    gdblood_sys_ptrcall_begin(gdblood_sys_get_method_bind((const uint8_t *)"N", 1, (const uint8_t *)"sn", 2, 0x21), obj);
    assert(gdblood_sys_ptrcall_commit_string_name_last() == 7);
    gdblood_sys_ptrcall_begin(gdblood_sys_get_method_bind((const uint8_t *)"N", 1, (const uint8_t *)"sum", 3, 0x30), obj);
    gdblood_sys_ptrcall_push_f64(1.25);
    gdblood_sys_ptrcall_push_i64(4);
    assert(fabs(gdblood_sys_ptrcall_commit_f64() - 5.25) < 1e-9);

    // PackedByteArray bulk copy_in / copy_out / size / clear.
    gdblood_packed_array_t pba = {{0}};
    assert(gdblood_sys_packed_new(GDEXTENSION_VARIANT_TYPE_PACKED_BYTE_ARRAY, &pba) == 1);
    assert(gdblood_sys_packed_copy_in(GDEXTENSION_VARIANT_TYPE_PACKED_BYTE_ARRAY, &pba, (const uint8_t *)"blood!", 6) == 6);
    assert(gdblood_sys_packed_size(GDEXTENSION_VARIANT_TYPE_PACKED_BYTE_ARRAY, &pba) == 6);
    uint8_t pba_out[16] = {0};
    assert(gdblood_sys_packed_copy_out(GDEXTENSION_VARIANT_TYPE_PACKED_BYTE_ARRAY, &pba, pba_out, sizeof(pba_out)) == 6);
    assert(memcmp(pba_out, "blood!", 6) == 0);
    gdblood_sys_packed_clear(GDEXTENSION_VARIANT_TYPE_PACKED_BYTE_ARRAY, &pba);
    assert(gdblood_sys_packed_size(GDEXTENSION_VARIANT_TYPE_PACKED_BYTE_ARRAY, &pba) == 0);
    gdblood_sys_packed_destroy(GDEXTENSION_VARIANT_TYPE_PACKED_BYTE_ARRAY, &pba);

    // Alignment-safe bulk slot_copy_out / slot_copy_in & unaligned scalar access.
    uint8_t raw_buf[32] = {0};
    gdblood_sys_slot_write_f64(raw_buf, 3, 42.5);
    assert(gdblood_sys_slot_read_f64(raw_buf, 3) == 42.5);
    gdblood_sys_write_i64(raw_buf + 11, -987654321LL);
    assert(gdblood_sys_deref_i64(raw_buf + 11) == -987654321LL);
    gdblood_sys_slot_write_u32(raw_buf, 19, 0xdeadbeefU);
    assert(gdblood_sys_slot_read_u32(raw_buf, 19) == 0xdeadbeefU);
    uint8_t copy_in[6] = {1, 2, 3, 4, 5, 6};
    uint8_t copy_out[6] = {0};
    gdblood_sys_slot_copy_in(raw_buf, 5, copy_in, 6);
    gdblood_sys_slot_copy_out(raw_buf, 5, copy_out, 6);
    assert(memcmp(copy_in, copy_out, 6) == 0);

    // Recent-name cache serves repeated and alternating StringName comparisons.
    gdblood_string_name_t speed_sn = {{0}}, target_sn = {{0}};
    gdblood_sys_string_name_new_utf8(&speed_sn, (const uint8_t *)"spin_speed", 10);
    gdblood_sys_string_name_new_utf8(&target_sn, (const uint8_t *)"target_node", 11);
    for (int i = 0; i < 16; ++i) {
        assert(gdblood_sys_string_name_equals_utf8(&speed_sn, (const uint8_t *)"spin_speed", 10) == 1);
        assert(gdblood_sys_string_name_equals_utf8(&target_sn, (const uint8_t *)"target_node", 11) == 1);
        assert(gdblood_sys_string_name_equals_utf8(&target_sn, (const uint8_t *)"spin_speed", 10) == 0);
    }
    gdblood_sys_string_name_destroy(&speed_sn);
    gdblood_sys_string_name_destroy(&target_sn);

    // Direct single-call slot fast paths (returns, strings, raw math, scalar combos, object).
    uint8_t ret_raw[128] = {0};
    assert(gdblood_sys_ptrcall_slot_return_0_fast(
        7, (const uint8_t *)"N", 1, (const uint8_t *)"v2r", 3, 0x10, obj,
        GDEXTENSION_VARIANT_TYPE_VECTOR2, ret_raw, sizeof(ret_raw)) == 1);
    float v2r[2]; memcpy(v2r, ret_raw, sizeof(v2r));
    assert(fabsf(v2r[0] - 3.5f) < 1e-6f && fabsf(v2r[1] + 7.25f) < 1e-6f);
    uint8_t str_buf[64] = {0};
    assert(gdblood_sys_ptrcall_slot_string_0_into_fast(
        8, (const uint8_t *)"N", 1, (const uint8_t *)"s0", 2, 0x20, obj, 0,
        str_buf, sizeof(str_buf)) == 11);
    assert(memcmp(str_buf, "hello-godot", 11) == 0);
    assert(gdblood_sys_ptrcall_slot_string_0_into_fast(
        9, (const uint8_t *)"N", 1, (const uint8_t *)"sn0", 3, 0x21, obj, 1,
        str_buf, sizeof(str_buf)) == 7 && memcmp(str_buf, "mock_sn", 7) == 0);
    uint8_t arg_i64[128] = {0};
    int64_t i64_val = 9;
    memcpy(arg_i64, &i64_val, sizeof(i64_val));
    assert(gdblood_sys_ptrcall_slot_return_raw1_fast(
        10, (const uint8_t *)"N", 1, (const uint8_t *)"rl", 2, 0x61, obj,
        GDEXTENSION_VARIANT_TYPE_INT, arg_i64,
        GDEXTENSION_VARIANT_TYPE_INT, ret_raw, sizeof(ret_raw)) == 1);
    int64_t raw_i64 = 0; memcpy(&raw_i64, ret_raw, sizeof(raw_i64));
    assert(raw_i64 == 9);
    assert(gdblood_sys_ptrcall_slot_return_raw1_obj_fast(
        11, (const uint8_t *)"N", 1, (const uint8_t *)"ro", 2, 0x60, obj,
        GDEXTENSION_VARIANT_TYPE_INT, arg_i64) == (void *)(uintptr_t)0x1234);
    gdblood_sys_ptrcall_slot_void_i64_bool_fast(
        12, (const uint8_t *)"N", 1, (const uint8_t *)"ib", 2, 0x50, obj, 5, 1);
    gdblood_sys_ptrcall_slot_void_f64_bool_fast(
        13, (const uint8_t *)"N", 1, (const uint8_t *)"fb", 2, 0x51, obj, 5.5, 0);
    gdblood_sys_ptrcall_slot_void_i64_i64_fast(
        14, (const uint8_t *)"N", 1, (const uint8_t *)"ii", 2, 0x00, obj, 1, 2);
    gdblood_sys_ptrcall_slot_void_obj_bool_i64_fast(
        15, (const uint8_t *)"N", 1, (const uint8_t *)"obi", 3, 0x00, obj, obj, 1, 3);
    assert(gdblood_sys_ptrcall_slot_obj_i64_bool_fast(
        16, (const uint8_t *)"N", 1, (const uint8_t *)"oib", 3, 0x60, obj, 1, 1)
        == (void *)(uintptr_t)0x1234);

    // Direct utility and builtin fast paths.
    assert(fabs(gdblood_sys_utility_f64_1_fast(
        0, (const uint8_t *)"sin", 3, 2140049587, 0.5) - sin(0.5)) < 1e-12);
    assert(gdblood_sys_utility_f64_return_bool_1_fast(
        1, (const uint8_t *)"is_finite", 9, 0, 0.5) == 1);
    assert(gdblood_sys_utility_f64_return_bool_1_fast(
        2, (const uint8_t *)"is_finite", 9, 0, 0.5) == 1);
    assert(gdblood_sys_builtin_call_raw0_fast(
        0, GDEXTENSION_VARIANT_TYPE_VECTOR2, (const uint8_t *)"angle", 5, 1,
        (const uint8_t *)&(float[2]){1.0f, 2.0f}, GDEXTENSION_VARIANT_TYPE_FLOAT,
        ret_raw, sizeof(ret_raw)) == 1);
    double angle_out = 0.0; memcpy(&angle_out, ret_raw, sizeof(angle_out));
    assert(fabs(angle_out - 0.5) < 1e-12);
    assert(gdblood_sys_builtin_call_raw0_fast(
        1, GDEXTENSION_VARIANT_TYPE_VECTOR2, (const uint8_t *)"normalized", 10, 2,
        (const uint8_t *)&(float[2]){1.0f, 2.0f}, GDEXTENSION_VARIANT_TYPE_VECTOR2,
        ret_raw, sizeof(ret_raw)) == 1);
    float norm_out[2]; memcpy(norm_out, ret_raw, sizeof(norm_out));
    assert(fabsf(norm_out[0] - 2.0f) < 1e-6f && fabsf(norm_out[1] - 4.0f) < 1e-6f);
    float other_v2[2] = {10.0f, 20.0f};
    assert(gdblood_sys_builtin_call_raw1_fast(
        2, GDEXTENSION_VARIANT_TYPE_VECTOR2, (const uint8_t *)"distance_to", 11, 3,
        (const uint8_t *)&(float[2]){1.0f, 2.0f},
        GDEXTENSION_VARIANT_TYPE_VECTOR2, (const uint8_t *)other_v2,
        GDEXTENSION_VARIANT_TYPE_FLOAT, ret_raw, sizeof(ret_raw)) == 1);
    double dist_out = 0.0; memcpy(&dist_out, ret_raw, sizeof(dist_out));
    assert(fabs(dist_out - 33.0) < 1e-12);

    // Fused Variant <-> slot conversions and u32 accessors.
    uint8_t var_buf[64] = {0};
    double slot_f64 = 6.25; int64_t slot_i64 = 1234; uint8_t slot_bool = 1;
    void *slot_obj = (void *)(uintptr_t)0x5678;
    uint8_t slot_mem[64] = {0};
    memcpy(slot_mem + 0, &slot_f64, sizeof(slot_f64));
    memcpy(slot_mem + 8, &slot_i64, sizeof(slot_i64));
    memcpy(slot_mem + 16, &slot_bool, sizeof(slot_bool));
    memcpy(slot_mem + 24, &slot_obj, sizeof(slot_obj));
    gdblood_sys_variant_load_slot_f64(slot_mem, 0, var_buf);
    assert(gdblood_sys_variant_to_f64(var_buf) == 6.25);
    gdblood_sys_variant_destroy(var_buf);
    gdblood_sys_variant_load_slot_i64(slot_mem, 8, var_buf);
    assert(gdblood_sys_variant_to_i64(var_buf) == 1234);
    gdblood_sys_variant_destroy(var_buf);
    gdblood_sys_variant_load_slot_bool(slot_mem, 16, var_buf);
    assert(gdblood_sys_variant_to_bool(var_buf) == 1);
    gdblood_sys_variant_destroy(var_buf);
    gdblood_sys_variant_load_slot_object(slot_mem, 24, var_buf);
    assert(gdblood_sys_variant_to_object(var_buf) == (void *)(uintptr_t)0x5678);
    gdblood_sys_variant_destroy(var_buf);
    gdblood_sys_variant_from_f64(var_buf, -3.5);
    gdblood_sys_variant_store_slot_f64(slot_mem, 32, var_buf);
    double stored_f64 = 0.0; memcpy(&stored_f64, slot_mem + 32, sizeof(stored_f64));
    assert(stored_f64 == -3.5);
    gdblood_sys_variant_destroy(var_buf);

    // Direct single-call signal emission leaves no live Variants behind.
    assert(gdblood_sys_emit_signal_0_fast(obj, (const uint8_t *)"s0", 2) == 0);
    assert(gdblood_sys_emit_signal_f64_fast(obj, (const uint8_t *)"s1", 2, 1.5) == 0);
    assert(gdblood_sys_emit_signal_f64_i64_fast(obj, (const uint8_t *)"s2", 2, 2.5, 7) == 0);
    assert(g_live_variants == 0);

    // String-argument fast paths across String, cached StringName, NodePath, and two strings.
    gdblood_sys_ptrcall_slot_void_string_utf8_fast(
        20, (const uint8_t *)"N", 1, (const uint8_t *)"vs", 2, 0x70, obj, 0,
        (const uint8_t *)"hello", 5);
    assert(strcmp(g_last_arg_string, "hello") == 0);
    gdblood_sys_ptrcall_slot_void_string_utf8_fast(
        20, (const uint8_t *)"N", 1, (const uint8_t *)"vs", 2, 0x70, obj, 1,
        (const uint8_t *)"snarg", 5);
    assert(strcmp(g_last_arg_string, "snarg") == 0);
    gdblood_sys_ptrcall_slot_void_string_utf8_fast(
        20, (const uint8_t *)"N", 1, (const uint8_t *)"vs", 2, 0x70, obj, 1,
        (const uint8_t *)"snarg", 5);
    assert(strcmp(g_last_arg_string, "snarg") == 0);
    gdblood_sys_ptrcall_slot_void_string_utf8_fast(
        20, (const uint8_t *)"N", 1, (const uint8_t *)"vs", 2, 0x70, obj, 2,
        (const uint8_t *)"some/node", 9);
    assert(strcmp(g_last_arg_string, "some/node") == 0);
    assert(gdblood_sys_ptrcall_slot_bool_string_utf8_fast(
        21, (const uint8_t *)"N", 1, (const uint8_t *)"bs", 2, 0x71, obj, 0,
        (const uint8_t *)"abc", 3) == 1);
    assert(strcmp(g_last_arg_string, "abc") == 0);
    assert(gdblood_sys_ptrcall_slot_bool_string_utf8_fast(
        21, (const uint8_t *)"N", 1, (const uint8_t *)"bs", 2, 0x71, obj, 0,
        (const uint8_t *)"abcd", 4) == 0);
    assert(gdblood_sys_ptrcall_slot_i64_string_utf8_fast(
        22, (const uint8_t *)"N", 1, (const uint8_t *)"is", 2, 0x72, obj, 0,
        (const uint8_t *)"xy", 2) == 2);
    assert(fabs(gdblood_sys_ptrcall_slot_f64_string_utf8_fast(
        23, (const uint8_t *)"N", 1, (const uint8_t *)"fs", 2, 0x73, obj, 1,
        (const uint8_t *)"xy", 2) - 2.5) < 1e-12);
    assert(gdblood_sys_ptrcall_slot_obj_string_utf8_fast(
        24, (const uint8_t *)"N", 1, (const uint8_t *)"os", 2, 0x74, obj, 0,
        (const uint8_t *)"abcd", 4) == (void *)(uintptr_t)0xABC4);
    assert(gdblood_sys_ptrcall_slot_bool_string2_utf8_fast(
        25, (const uint8_t *)"N", 1, (const uint8_t *)"bs2", 3, 0x75, obj, 1,
        (const uint8_t *)"left", 4, (const uint8_t *)"right", 5) == 1);

    // Fixed scalar/raw-math ptrcall fast paths and RID/object return helpers.
    float raw_v2[2] = {1.5f, 2.5f};
    gdblood_sys_ptrcall_slot_void_raw1_fast(
        26, (const uint8_t *)"N", 1, (const uint8_t *)"r1", 2, 0x76, obj,
        GDEXTENSION_VARIANT_TYPE_VECTOR2, (const uint8_t *)raw_v2);
    assert(fabs(g_last_arg_sum - 4.0) < 1e-6);
    gdblood_sys_ptrcall_slot_void_i64_f64_fast(
        27, (const uint8_t *)"N", 1, (const uint8_t *)"if", 2, 0x77, obj, 2, 1.5);
    assert(fabs(g_last_arg_sum - 3.5) < 1e-12);
    gdblood_sys_ptrcall_slot_void_vec2_bool_fast(
        28, (const uint8_t *)"N", 1, (const uint8_t *)"vb", 2, 0x78, obj, 1.0f, 2.0f, 1);
    assert(fabs(g_last_arg_sum - 4.0) < 1e-6);
    gdblood_sys_ptrcall_slot_void_vec3_f64_fast(
        29, (const uint8_t *)"N", 1, (const uint8_t *)"vf", 2, 0x79, obj,
        1.0f, 2.0f, 3.0f, 4.0);
    assert(fabs(g_last_arg_sum - 10.0) < 1e-6);
    gdblood_sys_ptrcall_slot_void_obj_bool_fast(
        30, (const uint8_t *)"N", 1, (const uint8_t *)"ob", 2, 0x7a, obj,
        (void *)(uintptr_t)0x5000, 1);
    assert(g_last_arg_ptr_sum == 0x5001u);
    gdblood_sys_ptrcall_slot_void_i64_i64_i64_fast(
        31, (const uint8_t *)"N", 1, (const uint8_t *)"iii", 3, 0x7b, obj, 1, 2, 3);
    assert(fabs(g_last_arg_sum - 6.0) < 1e-12);
    assert(gdblood_sys_ptrcall_slot_rid_0_fast(
        32, (const uint8_t *)"N", 1, (const uint8_t *)"rid", 3, 0x7c, obj) == 0x5566778899AABBCCULL);
    assert(gdblood_sys_ptrcall_slot_obj_i64_bool_fast(
        33, (const uint8_t *)"N", 1, (const uint8_t *)"oib2", 4, 0x7d, obj, 9, 1)
        == (void *)(uintptr_t)0x2222);
    gdblood_sys_ptrcall_slot_void_obj_bool_i64_fast(
        34, (const uint8_t *)"N", 1, (const uint8_t *)"obi", 3, 0x7e, obj,
        (void *)(uintptr_t)0x6000, 1, 5);
    assert(g_last_arg_ptr_sum == 0x6006u);

    // Two-argument builtin raw fast path.
    float combine_self[2] = {1.0f, 2.0f};
    float combine_a[2] = {10.0f, 20.0f};
    float combine_b[2] = {3.0f, 4.0f};
    assert(gdblood_sys_builtin_call_raw2_fast(
        3, GDEXTENSION_VARIANT_TYPE_VECTOR2, (const uint8_t *)"combine2", 8, 4,
        (const uint8_t *)combine_self,
        GDEXTENSION_VARIANT_TYPE_VECTOR2, (const uint8_t *)combine_a,
        GDEXTENSION_VARIANT_TYPE_VECTOR2, (const uint8_t *)combine_b,
        GDEXTENSION_VARIANT_TYPE_VECTOR2, ret_raw, sizeof(ret_raw)) == 1);
    float combine_out[2]; memcpy(combine_out, ret_raw, sizeof(combine_out));
    assert(fabsf(combine_out[0] - 8.0f) < 1e-6f && fabsf(combine_out[1] - 18.0f) < 1e-6f);

    // Direct utility fast paths for void, f64, i64, bool, and mixed scalar signatures.
    gdblood_sys_utility_void_0_fast(100, (const uint8_t *)"void0", 5, 1);
    assert(g_util_void0_calls == 1);
    assert(fabs(gdblood_sys_utility_f64_0_fast(101, (const uint8_t *)"f640", 4, 2) - 12.5) < 1e-12);
    assert(gdblood_sys_utility_i64_0_fast(102, (const uint8_t *)"i640", 4, 3) == 77);
    assert(gdblood_sys_utility_f64_return_i64_1_fast(
        103, (const uint8_t *)"f641i", 5, 4, 1.25) == 125);
    assert(fabs(gdblood_sys_utility_f64_2_fast(
        104, (const uint8_t *)"f642", 4, 5, 1.5, 2.5) - 4.0) < 1e-12);
    assert(gdblood_sys_utility_f64_bool_2_fast(
        105, (const uint8_t *)"f64b2", 5, 6, 1.0, 2.0) == 1);
    assert(gdblood_sys_utility_f64_bool_2_fast(
        105, (const uint8_t *)"f64b2", 5, 6, 3.0, 2.0) == 0);
    assert(fabs(gdblood_sys_utility_f64_3_fast(
        106, (const uint8_t *)"f643", 4, 7, 1.0, 2.0, 3.0) - 6.0) < 1e-12);
    assert(fabs(gdblood_sys_utility_f64_5_fast(
        107, (const uint8_t *)"f645", 4, 8, 1.0, 1.0, 1.0, 1.0, 1.0) - 5.0) < 1e-12);
    assert(gdblood_sys_utility_i64_1_i64_fast(
        108, (const uint8_t *)"i641i", 5, 9, 41) == 42);
    assert(gdblood_sys_utility_i64_bool_1_fast(
        109, (const uint8_t *)"i64b1", 5, 10, 1) == 1);
    assert(gdblood_sys_utility_i64_bool_1_fast(
        109, (const uint8_t *)"i64b1", 5, 10, 0) == 0);
    gdblood_sys_utility_void_i64_1_fast(110, (const uint8_t *)"voidi1", 6, 11, 1234);
    assert(g_util_last_i64 == 1234);
    assert(gdblood_sys_utility_i64_i64_2_fast(
        111, (const uint8_t *)"i64i2", 5, 12, 10, 20) == 30);
    assert(gdblood_sys_utility_i64_i64_i64_3_fast(
        112, (const uint8_t *)"i64i3", 5, 13, 1, 2, 3) == 6);
    assert(gdblood_sys_utility_f64_i64_2_i64_fast(
        113, (const uint8_t *)"f64i2", 5, 14, 1.5, 7) == 22);

    // Direct container ops (array push, dictionary set/get) without temporary handle allocations.
    uint8_t arr_handle[8] = {0};
    gdblood_sys_array_push_i64(arr_handle, 42);
    assert(g_array_push_calls == 1 && g_array_last_type == GDEXTENSION_VARIANT_TYPE_INT && g_array_last_i64 == 42);
    gdblood_sys_array_push_f64(arr_handle, 3.25);
    assert(g_array_push_calls == 2 && g_array_last_type == GDEXTENSION_VARIANT_TYPE_FLOAT
        && fabs(g_array_last_f64 - 3.25) < 1e-12);
    gdblood_sys_array_push_string_utf8(arr_handle, (const uint8_t *)"blood", 5);
    assert(g_array_push_calls == 3 && g_array_last_type == GDEXTENSION_VARIANT_TYPE_STRING
        && strcmp(g_array_last_str, "blood") == 0);
    uint8_t dict_handle[8] = {0};
    mock_dict_t *md = (mock_dict_t *)calloc(1, sizeof(*md));
    assert(md != NULL);
    memcpy(dict_handle, &md, sizeof(md));
    assert(gdblood_sys_dictionary_set_str_i64(dict_handle, (const uint8_t *)"answer", 6, 42) == 1);
    gdblood_variant_t dict_out = {{0}};
    assert(gdblood_sys_dictionary_get_str_variant(dict_handle, (const uint8_t *)"answer", 6, &dict_out) == 1);
    assert(gdblood_sys_variant_to_i64(&dict_out) == 42);
    gdblood_sys_variant_destroy(&dict_out);
    assert(gdblood_sys_dictionary_get_str_variant(dict_handle, (const uint8_t *)"missing", 7, &dict_out) == 0);
    assert(gdblood_sys_dictionary_set_str_utf8(
        dict_handle, (const uint8_t *)"lang", 4, (const uint8_t *)"Blood", 5) == 1);
    assert(gdblood_sys_dictionary_get_str_variant(dict_handle, (const uint8_t *)"lang", 4, &dict_out) == 1);
    uint8_t dict_text[16] = {0};
    assert(gdblood_sys_variant_to_utf8_copy(&dict_out, dict_text, sizeof(dict_text)) == 5);
    assert(memcmp(dict_text, "Blood", 5) == 0);
    gdblood_sys_variant_destroy(&dict_out);
    for (int i = 0; i < md->count; ++i) { mock_variant_destroy(&md->entries[i].val); }
    free(md);

    // Fused Variant -> slot storage for bool/i64/object.
    gdblood_sys_variant_from_i64(var_buf, -99);
    gdblood_sys_variant_store_slot_i64(slot_mem, 48, var_buf);
    int64_t stored_i64 = 0; memcpy(&stored_i64, slot_mem + 48, sizeof(stored_i64));
    assert(stored_i64 == -99);
    gdblood_sys_variant_destroy(var_buf);
    gdblood_sys_variant_from_bool(var_buf, 1);
    gdblood_sys_variant_store_slot_bool(slot_mem, 56, var_buf);
    assert(slot_mem[56] == 1);
    gdblood_sys_variant_destroy(var_buf);
    gdblood_sys_variant_from_object(var_buf, (void *)(uintptr_t)0x7777);
    gdblood_sys_variant_store_slot_object(slot_mem, 24, var_buf);
    void *stored_obj = NULL; memcpy(&stored_obj, slot_mem + 24, sizeof(stored_obj));
    assert(stored_obj == (void *)(uintptr_t)0x7777);
    gdblood_sys_variant_destroy(var_buf);

    // Fused ptr_array_read_* helpers (single C-ABI crossing for callback arguments).
    double arg_d = 3.5;
    int64_t arg_i = -42;
    void *arg_p = (void *)(uintptr_t)0xCAFE;
    const void *fused_args[4] = { &arg_d, &arg_i, &arg_p, NULL };
    assert(gdblood_sys_ptr_array_read_f64(fused_args, 0) == 3.5);
    assert(gdblood_sys_ptr_array_read_i64(fused_args, 1) == -42);
    assert(gdblood_sys_ptr_array_read_ptr(fused_args, 2) == arg_p);
    assert(gdblood_sys_ptr_array_read_f64(fused_args, 3) == 0.0);
    assert(gdblood_sys_ptr_array_read_i64(fused_args, -1) == 0);
    assert(gdblood_sys_ptr_array_read_ptr(NULL, 0) == NULL);

    // TLS cleanup backend & trap reporting helper.
    assert(gdblood_sys_tls_cleanup_mode() != 0);
    gdblood_sys_report_trap("mock_test", 9, "simulated trap");

    // Reset main thread caches and verify zero leaked Variants, Strings, or StringNames.
    gdblood_sys_reset_thread_caches();
    assert(g_live_variants == 0);
    assert(g_live_strings == 0);
    assert(g_live_string_names == 0);

    puts("ok: gdextension_dispatch mock tests passed");
    return 0;
}
