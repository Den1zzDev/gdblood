// Copyright 2026 gdblood authors.
// Standalone C11 unit test harness for gdextension_dispatch.c using a mock
// Godot 4.8 GDExtensionInterfaceGetProcAddress table, including cache growth,
// C11 worker-thread TSS cleanup, extended/lifecycle callbacks, and all 39 types.

#include "gdextension_dispatch.h"
#include "gdextension_interface.h"

#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <threads.h>

static _Atomic int g_live_strings = 0;
static _Atomic int g_live_string_names = 0;
static _Atomic int g_live_variants = 0;
static mtx_t g_sn_mtx;
static once_flag g_sn_once = ONCE_FLAG_INIT;
#define MOCK_SN_CAP 4096
static char g_sn_table[MOCK_SN_CAP][256];
static int g_sn_count = 0;
static void mock_sn_init(void) { (void)mtx_init(&g_sn_mtx, mtx_plain); }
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
    call_once(&g_sn_once, mock_sn_init);
    mtx_lock(&g_sn_mtx);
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
    mtx_unlock(&g_sn_mtx);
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
static GDExtensionPtrBuiltInMethod mock_get_builtin_method(
    GDExtensionVariantType t, GDExtensionConstStringNamePtr m, GDExtensionInt hash) {
    (void)hash;
    const char *name = NULL; memcpy(&name, m, sizeof(name));
    if (t == GDEXTENSION_VARIANT_TYPE_PACKED_BYTE_ARRAY && name) {
        if (strcmp(name, "size") == 0) return mock_pba_size;
        if (strcmp(name, "resize") == 0) return mock_pba_resize;
        if (strcmp(name, "clear") == 0) return mock_pba_clear;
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
static GDExtensionPtrUtilityFunction mock_get_util(GDExtensionConstStringNamePtr p_name, GDExtensionInt hash) {
    (void)hash;
    const char *name = NULL; memcpy(&name, p_name, sizeof(name));
    if (name && strcmp(name, "sin") == 0) return mock_util_sin;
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
    }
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
    // Worker exits WITHOUT calling gdblood_sys_reset_thread_caches() — C11 TSS must clean up!
    return 0;
}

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

    // Worker-thread automatic C11 TSS cleanup test (no manual reset on worker).
    thrd_t thr;
    assert(thrd_create(&thr, worker_thread_fn, NULL) == thrd_success);
    int res = 0;
    assert(thrd_join(thr, &res) == thrd_success && res == 0);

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
    uint8_t copy_in[6] = {1, 2, 3, 4, 5, 6};
    uint8_t copy_out[6] = {0};
    gdblood_sys_slot_copy_in(raw_buf, 5, copy_in, 6);
    gdblood_sys_slot_copy_out(raw_buf, 5, copy_out, 6);
    assert(memcmp(copy_in, copy_out, 6) == 0);

    // Reset main thread caches and verify zero leaked Variants, Strings, or StringNames.
    gdblood_sys_reset_thread_caches();
    assert(g_live_variants == 0);
    assert(g_live_strings == 0);
    assert(g_live_string_names == 0);

    puts("ok: gdextension_dispatch mock tests passed");
    return 0;
}
