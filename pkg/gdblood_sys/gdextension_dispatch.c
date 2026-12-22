// Copyright 2026 gdblood authors.
// Minimal C11 dispatch layer over Godot 4.8's gdextension_interface.h.

#include "gdextension_dispatch.h"
#include "gdextension_interface.h"

#include <stdlib.h>
#include <string.h>

// Method hash constants from third_party/godot/4.8-stable/extension_api.json.
#define GDBLOOD_HASH_UTILITY_PRINT 2648703342LL
#define GDBLOOD_HASH_OBJECT_EMIT_SIGNAL 4047867050LL

typedef struct {
    GDExtensionInterfaceGetProcAddress get_proc_address;
    GDExtensionClassLibraryPtr library;

    GDExtensionInterfaceGetGodotVersion2 get_godot_version2;
    GDExtensionInterfacePrintWarning print_warning;
    GDExtensionInterfacePrintError print_error;
    GDExtensionInterfaceMemAlloc2 mem_alloc2;
    GDExtensionInterfaceMemFree2 mem_free2;

    GDExtensionInterfaceStringNewWithUtf8CharsAndLen2 string_new_utf8;
    GDExtensionInterfaceStringToUtf8Chars string_to_utf8;
    GDExtensionInterfaceStringNameNewWithUtf8CharsAndLen string_name_new_utf8;

    GDExtensionInterfaceVariantGetPtrDestructor variant_get_ptr_destructor;
    GDExtensionInterfaceVariantNewNil variant_new_nil;
    GDExtensionInterfaceVariantNewCopy variant_new_copy;
    GDExtensionInterfaceVariantDestroy variant_destroy;
    GDExtensionInterfaceVariantGetType variant_get_type;
    GDExtensionInterfaceGetVariantFromTypeConstructor get_variant_from_type;
    GDExtensionInterfaceGetVariantToTypeConstructor get_variant_to_type;
    GDExtensionInterfaceVariantGetPtrUtilityFunction variant_get_ptr_utility_function;

    GDExtensionInterfaceClassdbConstructObject3 classdb_construct_object3;
    GDExtensionInterfaceClassdbGetMethodBind classdb_get_method_bind;
    GDExtensionInterfaceClassdbRegisterExtensionClass6 classdb_register_class6;
    GDExtensionInterfaceClassdbRegisterExtensionClassMethod classdb_register_method;
    GDExtensionInterfaceClassdbRegisterExtensionClassProperty classdb_register_property;
    GDExtensionInterfaceClassdbRegisterExtensionClassSignal classdb_register_signal;
    GDExtensionInterfaceClassdbUnregisterExtensionClass classdb_unregister_class;

    GDExtensionInterfaceObjectDestroy object_destroy;
    GDExtensionInterfaceObjectSetInstance object_set_instance;
    GDExtensionInterfaceObjectMethodBindPtrcall object_ptrcall;
    GDExtensionInterfaceObjectMethodBindCall object_call;
    GDExtensionInterfaceGlobalGetSingleton global_get_singleton;

    // Cached destructors and variant converters.
    GDExtensionPtrDestructor destroy_string;
    GDExtensionPtrDestructor destroy_string_name;
    GDExtensionVariantFromTypeConstructorFunc from_type[GDEXTENSION_VARIANT_TYPE_VARIANT_MAX];
    GDExtensionTypeFromVariantConstructorFunc to_type[GDEXTENSION_VARIANT_TYPE_VARIANT_MAX];

    // Cached common binds.
    GDExtensionPtrUtilityFunction utility_print;
    GDExtensionMethodBindPtr mb_object_emit_signal;

    // Blood lifecycle & dispatch callbacks.
    gdblood_init_level_fn on_init;
    gdblood_deinit_level_fn on_deinit;
    gdblood_create_instance_fn create_cb;
    gdblood_free_instance_fn free_cb;
    gdblood_set_property_fn set_cb;
    gdblood_get_property_fn get_cb;
    gdblood_get_virtual_fn get_virtual_cb;
    gdblood_notification_fn notification_cb;
    gdblood_method_call_fn method_call_cb;

    GDExtensionGodotVersion2 version;
} gdblood_runtime_t;

static gdblood_runtime_t g_rt;

static void gdblood_load_symbol(void **slot, const char *name) {
    *slot = (void *)g_rt.get_proc_address(name);
}

static char *gdblood_dup_cstr(const uint8_t *bytes, size_t len) {
    char *buf = (char *)malloc(len + 1);
    if (!buf) {
        return NULL;
    }
    if (len > 0 && bytes != NULL) {
        memcpy(buf, bytes, len);
    }
    buf[len] = '\0';
    return buf;
}

static void gdblood_trampoline_init(void *userdata, GDExtensionInitializationLevel level) {
    (void)userdata;
    if (g_rt.on_init) {
        g_rt.on_init((int32_t)level);
    }
}

static void gdblood_trampoline_deinit(void *userdata, GDExtensionInitializationLevel level) {
    (void)userdata;
    if (g_rt.on_deinit) {
        g_rt.on_deinit((int32_t)level);
    }
}

static GDExtensionObjectPtr gdblood_trampoline_create(
    void *class_userdata, GDExtensionBool notify_postinitialize) {
    if (!g_rt.create_cb) {
        return NULL;
    }
    int64_t class_tag = (int64_t)(intptr_t)class_userdata;
    return (GDExtensionObjectPtr)g_rt.create_cb(class_tag, (uint8_t)notify_postinitialize);
}

static void gdblood_trampoline_free(
    void *class_userdata, GDExtensionClassInstancePtr instance) {
    if (!g_rt.free_cb) {
        return;
    }
    int64_t class_tag = (int64_t)(intptr_t)class_userdata;
    g_rt.free_cb(class_tag, (void *)instance);
}

static GDExtensionBool gdblood_trampoline_set(
    GDExtensionClassInstancePtr instance,
    GDExtensionConstStringNamePtr name,
    GDExtensionConstVariantPtr value) {
    if (!g_rt.set_cb) {
        return 0;
    }
    return (GDExtensionBool)g_rt.set_cb((void *)instance, (const void *)name, (const void *)value);
}

static GDExtensionBool gdblood_trampoline_get(
    GDExtensionClassInstancePtr instance,
    GDExtensionConstStringNamePtr name,
    GDExtensionVariantPtr ret) {
    if (!g_rt.get_cb) {
        return 0;
    }
    return (GDExtensionBool)g_rt.get_cb((void *)instance, (const void *)name, (void *)ret);
}

static void gdblood_trampoline_notification(
    GDExtensionClassInstancePtr instance, int32_t what, GDExtensionBool reversed) {
    if (!g_rt.notification_cb) {
        return;
    }
    g_rt.notification_cb((void *)instance, what, (uint8_t)reversed);
}

static GDExtensionClassCallVirtual gdblood_trampoline_get_virtual(
    void *class_userdata, GDExtensionConstStringNamePtr name, uint32_t hash) {
    if (!g_rt.get_virtual_cb) {
        return NULL;
    }
    int64_t class_tag = (int64_t)(intptr_t)class_userdata;
    return (GDExtensionClassCallVirtual)g_rt.get_virtual_cb(class_tag, (const void *)name, hash);
}

static void gdblood_trampoline_method_call(
    void *method_userdata,
    GDExtensionClassInstancePtr instance,
    const GDExtensionConstVariantPtr *args,
    GDExtensionInt arg_count,
    GDExtensionVariantPtr r_return,
    GDExtensionCallError *r_error) {
    if (!g_rt.method_call_cb) {
        if (r_error) {
            r_error->error = GDEXTENSION_CALL_ERROR_INVALID_METHOD;
            r_error->argument = 0;
            r_error->expected = 0;
        }
        return;
    }
    int64_t method_tag = (int64_t)(intptr_t)method_userdata;
    int32_t err = g_rt.method_call_cb(
        method_tag, (void *)instance, (const void *const *)args, (int64_t)arg_count, (void *)r_return);
    if (r_error) {
        r_error->error = (GDExtensionCallErrorType)err;
        r_error->argument = 0;
        r_error->expected = 0;
    }
}

uint8_t gdblood_sys_init(
    void *get_proc_address,
    void *library,
    void *r_initialization,
    int32_t min_level,
    gdblood_init_level_fn on_init,
    gdblood_deinit_level_fn on_deinit) {
    if (!get_proc_address || !r_initialization) {
        return 0;
    }

    memset(&g_rt, 0, sizeof(g_rt));
    g_rt.get_proc_address = (GDExtensionInterfaceGetProcAddress)get_proc_address;
    g_rt.library = (GDExtensionClassLibraryPtr)library;
    g_rt.on_init = on_init;
    g_rt.on_deinit = on_deinit;

    gdblood_load_symbol((void **)&g_rt.get_godot_version2, "get_godot_version2");
    gdblood_load_symbol((void **)&g_rt.print_warning, "print_warning");
    gdblood_load_symbol((void **)&g_rt.print_error, "print_error");
    gdblood_load_symbol((void **)&g_rt.mem_alloc2, "mem_alloc2");
    gdblood_load_symbol((void **)&g_rt.mem_free2, "mem_free2");

    gdblood_load_symbol((void **)&g_rt.string_new_utf8, "string_new_with_utf8_chars_and_len2");
    gdblood_load_symbol((void **)&g_rt.string_to_utf8, "string_to_utf8_chars");
    gdblood_load_symbol((void **)&g_rt.string_name_new_utf8, "string_name_new_with_utf8_chars_and_len");

    gdblood_load_symbol((void **)&g_rt.variant_get_ptr_destructor, "variant_get_ptr_destructor");
    gdblood_load_symbol((void **)&g_rt.variant_new_nil, "variant_new_nil");
    gdblood_load_symbol((void **)&g_rt.variant_new_copy, "variant_new_copy");
    gdblood_load_symbol((void **)&g_rt.variant_destroy, "variant_destroy");
    gdblood_load_symbol((void **)&g_rt.variant_get_type, "variant_get_type");
    gdblood_load_symbol((void **)&g_rt.get_variant_from_type, "get_variant_from_type_constructor");
    gdblood_load_symbol((void **)&g_rt.get_variant_to_type, "get_variant_to_type_constructor");
    gdblood_load_symbol((void **)&g_rt.variant_get_ptr_utility_function, "variant_get_ptr_utility_function");

    gdblood_load_symbol((void **)&g_rt.classdb_construct_object3, "classdb_construct_object3");
    gdblood_load_symbol((void **)&g_rt.classdb_get_method_bind, "classdb_get_method_bind");
    gdblood_load_symbol((void **)&g_rt.classdb_register_class6, "classdb_register_extension_class6");
    gdblood_load_symbol((void **)&g_rt.classdb_register_method, "classdb_register_extension_class_method");
    gdblood_load_symbol((void **)&g_rt.classdb_register_property, "classdb_register_extension_class_property");
    gdblood_load_symbol((void **)&g_rt.classdb_register_signal, "classdb_register_extension_class_signal");
    gdblood_load_symbol((void **)&g_rt.classdb_unregister_class, "classdb_unregister_extension_class");

    gdblood_load_symbol((void **)&g_rt.object_destroy, "object_destroy");
    gdblood_load_symbol((void **)&g_rt.object_set_instance, "object_set_instance");
    gdblood_load_symbol((void **)&g_rt.object_ptrcall, "object_method_bind_ptrcall");
    gdblood_load_symbol((void **)&g_rt.object_call, "object_method_bind_call");
    gdblood_load_symbol((void **)&g_rt.global_get_singleton, "global_get_singleton");

    if (!g_rt.get_godot_version2 || !g_rt.string_new_utf8 || !g_rt.string_name_new_utf8 ||
        !g_rt.variant_get_ptr_destructor || !g_rt.variant_new_nil || !g_rt.variant_destroy ||
        !g_rt.classdb_register_class6 || !g_rt.classdb_construct_object3 ||
        !g_rt.object_set_instance) {
        return 0;
    }

    g_rt.get_godot_version2(&g_rt.version);
    g_rt.destroy_string = g_rt.variant_get_ptr_destructor(GDEXTENSION_VARIANT_TYPE_STRING);
    g_rt.destroy_string_name = g_rt.variant_get_ptr_destructor(GDEXTENSION_VARIANT_TYPE_STRING_NAME);

    for (int i = 1; i < GDEXTENSION_VARIANT_TYPE_VARIANT_MAX; ++i) {
        g_rt.from_type[i] = g_rt.get_variant_from_type((GDExtensionVariantType)i);
        g_rt.to_type[i] = g_rt.get_variant_to_type((GDExtensionVariantType)i);
    }

    if (g_rt.variant_get_ptr_utility_function) {
        gdblood_string_name_t print_sn = {{0}};
        g_rt.string_name_new_utf8(&print_sn, "print", 5);
        g_rt.utility_print = g_rt.variant_get_ptr_utility_function(&print_sn, GDBLOOD_HASH_UTILITY_PRINT);
        g_rt.destroy_string_name(&print_sn);
    }

    if (g_rt.classdb_get_method_bind) {
        gdblood_string_name_t obj_sn = {{0}};
        gdblood_string_name_t emit_sn = {{0}};
        g_rt.string_name_new_utf8(&obj_sn, "Object", 6);
        g_rt.string_name_new_utf8(&emit_sn, "emit_signal", 11);
        g_rt.mb_object_emit_signal = g_rt.classdb_get_method_bind(
            &obj_sn, &emit_sn, GDBLOOD_HASH_OBJECT_EMIT_SIGNAL);
        g_rt.destroy_string_name(&obj_sn);
        g_rt.destroy_string_name(&emit_sn);
    }

    GDExtensionInitialization *init = (GDExtensionInitialization *)r_initialization;
    init->minimum_initialization_level = (GDExtensionInitializationLevel)min_level;
    init->userdata = NULL;
    init->initialize = gdblood_trampoline_init;
    init->deinitialize = gdblood_trampoline_deinit;
    return 1;
}

uint32_t gdblood_sys_godot_version_major(void) { return g_rt.version.major; }
uint32_t gdblood_sys_godot_version_minor(void) { return g_rt.version.minor; }
uint32_t gdblood_sys_godot_version_patch(void) { return g_rt.version.patch; }

void gdblood_sys_print(const uint8_t *utf8, size_t len) {
    if (!g_rt.utility_print) {
        return;
    }
    gdblood_string_t msg = {{0}};
    gdblood_variant_t arg = {{0}};
    g_rt.string_new_utf8(&msg, (const char *)utf8, (GDExtensionInt)len);
    g_rt.from_type[GDEXTENSION_VARIANT_TYPE_STRING](&arg, &msg);
    GDExtensionConstTypePtr args[1] = {&arg};
    g_rt.utility_print(NULL, args, 1);
    g_rt.variant_destroy(&arg);
    g_rt.destroy_string(&msg);
}

void gdblood_sys_print_warning(
    const uint8_t *desc, size_t desc_len,
    const uint8_t *func, size_t func_len,
    const uint8_t *file, size_t file_len,
    int32_t line) {
    if (!g_rt.print_warning) {
        return;
    }
    char *c_desc = gdblood_dup_cstr(desc, desc_len);
    char *c_func = gdblood_dup_cstr(func, func_len);
    char *c_file = gdblood_dup_cstr(file, file_len);
    if (c_desc && c_func && c_file) {
        g_rt.print_warning(c_desc, c_func, c_file, line, 0);
    }
    free(c_desc);
    free(c_func);
    free(c_file);
}

void gdblood_sys_print_error(
    const uint8_t *desc, size_t desc_len,
    const uint8_t *func, size_t func_len,
    const uint8_t *file, size_t file_len,
    int32_t line) {
    if (!g_rt.print_error) {
        return;
    }
    char *c_desc = gdblood_dup_cstr(desc, desc_len);
    char *c_func = gdblood_dup_cstr(func, func_len);
    char *c_file = gdblood_dup_cstr(file, file_len);
    if (c_desc && c_func && c_file) {
        g_rt.print_error(c_desc, c_func, c_file, line, 0);
    }
    free(c_desc);
    free(c_func);
    free(c_file);
}

void *gdblood_sys_mem_alloc(size_t bytes) {
    return g_rt.mem_alloc2 ? g_rt.mem_alloc2(bytes, 0) : NULL;
}

void gdblood_sys_mem_free(void *ptr) {
    if (g_rt.mem_free2 && ptr) {
        g_rt.mem_free2(ptr, 0);
    }
}

void gdblood_sys_string_new_utf8(void *out_string, const uint8_t *utf8, size_t len) {
    g_rt.string_new_utf8(out_string, (const char *)utf8, (GDExtensionInt)len);
}

void gdblood_sys_string_destroy(void *string_ptr) {
    g_rt.destroy_string(string_ptr);
}

int64_t gdblood_sys_string_to_utf8_len(const void *string_ptr) {
    return (int64_t)g_rt.string_to_utf8(string_ptr, NULL, 0);
}

int64_t gdblood_sys_string_to_utf8_copy(const void *string_ptr, uint8_t *out_buf, size_t max_len) {
    return (int64_t)g_rt.string_to_utf8(string_ptr, (char *)out_buf, (GDExtensionInt)max_len);
}

void gdblood_sys_string_name_new_utf8(void *out_sn, const uint8_t *utf8, size_t len) {
    g_rt.string_name_new_utf8(out_sn, (const char *)utf8, (GDExtensionInt)len);
}

void gdblood_sys_string_name_destroy(void *sn_ptr) {
    g_rt.destroy_string_name(sn_ptr);
}

int64_t gdblood_sys_string_name_to_utf8_len(const void *sn_ptr) {
    gdblood_variant_t var = {{0}};
    gdblood_string_t str = {{0}};
    g_rt.from_type[GDEXTENSION_VARIANT_TYPE_STRING_NAME](&var, (GDExtensionTypePtr)sn_ptr);
    g_rt.to_type[GDEXTENSION_VARIANT_TYPE_STRING](&str, &var);
    int64_t len = (int64_t)g_rt.string_to_utf8(&str, NULL, 0);
    g_rt.destroy_string(&str);
    g_rt.variant_destroy(&var);
    return len;
}

int64_t gdblood_sys_string_name_to_utf8_copy(const void *sn_ptr, uint8_t *out_buf, size_t max_len) {
    gdblood_variant_t var = {{0}};
    gdblood_string_t str = {{0}};
    g_rt.from_type[GDEXTENSION_VARIANT_TYPE_STRING_NAME](&var, (GDExtensionTypePtr)sn_ptr);
    g_rt.to_type[GDEXTENSION_VARIANT_TYPE_STRING](&str, &var);
    int64_t written = (int64_t)g_rt.string_to_utf8(&str, (char *)out_buf, (GDExtensionInt)max_len);
    g_rt.destroy_string(&str);
    g_rt.variant_destroy(&var);
    return written;
}

void gdblood_sys_variant_new_nil(void *out_var) {
    g_rt.variant_new_nil(out_var);
}

void gdblood_sys_variant_new_copy(void *out_var, const void *src_var) {
    g_rt.variant_new_copy(out_var, src_var);
}

void gdblood_sys_variant_destroy(void *var_ptr) {
    g_rt.variant_destroy(var_ptr);
}

int32_t gdblood_sys_variant_get_type(const void *var_ptr) {
    return (int32_t)g_rt.variant_get_type(var_ptr);
}

void gdblood_sys_variant_from_bool(void *out_var, uint8_t value) {
    GDExtensionBool v = value ? 1 : 0;
    g_rt.from_type[GDEXTENSION_VARIANT_TYPE_BOOL](out_var, &v);
}

uint8_t gdblood_sys_variant_to_bool(const void *var_ptr) {
    GDExtensionBool v = 0;
    g_rt.to_type[GDEXTENSION_VARIANT_TYPE_BOOL](&v, (GDExtensionVariantPtr)var_ptr);
    return (uint8_t)v;
}

void gdblood_sys_variant_from_i64(void *out_var, int64_t value) {
    g_rt.from_type[GDEXTENSION_VARIANT_TYPE_INT](out_var, &value);
}

int64_t gdblood_sys_variant_to_i64(const void *var_ptr) {
    int64_t v = 0;
    g_rt.to_type[GDEXTENSION_VARIANT_TYPE_INT](&v, (GDExtensionVariantPtr)var_ptr);
    return v;
}

void gdblood_sys_variant_from_f64(void *out_var, double value) {
    g_rt.from_type[GDEXTENSION_VARIANT_TYPE_FLOAT](out_var, &value);
}

double gdblood_sys_variant_to_f64(const void *var_ptr) {
    double v = 0.0;
    g_rt.to_type[GDEXTENSION_VARIANT_TYPE_FLOAT](&v, (GDExtensionVariantPtr)var_ptr);
    return v;
}

void gdblood_sys_variant_from_string(void *out_var, const void *string_ptr) {
    g_rt.from_type[GDEXTENSION_VARIANT_TYPE_STRING](out_var, (GDExtensionTypePtr)string_ptr);
}

void gdblood_sys_variant_to_string(const void *var_ptr, void *out_string) {
    g_rt.to_type[GDEXTENSION_VARIANT_TYPE_STRING](out_string, (GDExtensionVariantPtr)var_ptr);
}

void gdblood_sys_variant_from_string_name(void *out_var, const void *sn_ptr) {
    g_rt.from_type[GDEXTENSION_VARIANT_TYPE_STRING_NAME](out_var, (GDExtensionTypePtr)sn_ptr);
}

void gdblood_sys_variant_to_string_name(const void *var_ptr, void *out_sn) {
    g_rt.to_type[GDEXTENSION_VARIANT_TYPE_STRING_NAME](out_sn, (GDExtensionVariantPtr)var_ptr);
}

typedef struct {
    float x;
    float y;
} gdblood_vec2_t;

typedef struct {
    float x;
    float y;
    float z;
} gdblood_vec3_t;

void gdblood_sys_variant_from_vector2(void *out_var, float x, float y) {
    gdblood_vec2_t v = {x, y};
    g_rt.from_type[GDEXTENSION_VARIANT_TYPE_VECTOR2](out_var, &v);
}

void gdblood_sys_variant_to_vector2(const void *var_ptr, float *out_x, float *out_y) {
    gdblood_vec2_t v = {0.0f, 0.0f};
    g_rt.to_type[GDEXTENSION_VARIANT_TYPE_VECTOR2](&v, (GDExtensionVariantPtr)var_ptr);
    if (out_x) { *out_x = v.x; }
    if (out_y) { *out_y = v.y; }
}

void gdblood_sys_variant_from_object(void *out_var, void *object_ptr) {
    g_rt.from_type[GDEXTENSION_VARIANT_TYPE_OBJECT](out_var, &object_ptr);
}

void *gdblood_sys_variant_to_object(const void *var_ptr) {
    void *obj = NULL;
    g_rt.to_type[GDEXTENSION_VARIANT_TYPE_OBJECT](&obj, (GDExtensionVariantPtr)var_ptr);
    return obj;
}

void *gdblood_sys_get_singleton(const uint8_t *name, size_t name_len) {
    gdblood_string_name_t sn = {{0}};
    g_rt.string_name_new_utf8(&sn, (const char *)name, (GDExtensionInt)name_len);
    void *obj = g_rt.global_get_singleton(&sn);
    g_rt.destroy_string_name(&sn);
    return obj;
}

void *gdblood_sys_get_method_bind(
    const uint8_t *class_name, size_t class_len,
    const uint8_t *method_name, size_t method_len,
    int64_t hash) {
    gdblood_string_name_t cls_sn = {{0}};
    gdblood_string_name_t mth_sn = {{0}};
    g_rt.string_name_new_utf8(&cls_sn, (const char *)class_name, (GDExtensionInt)class_len);
    g_rt.string_name_new_utf8(&mth_sn, (const char *)method_name, (GDExtensionInt)method_len);
    void *mb = (void *)g_rt.classdb_get_method_bind(&cls_sn, &mth_sn, (GDExtensionInt)hash);
    g_rt.destroy_string_name(&cls_sn);
    g_rt.destroy_string_name(&mth_sn);
    return mb;
}

void *gdblood_sys_construct_object(const uint8_t *class_name, size_t class_len) {
    gdblood_string_name_t cls_sn = {{0}};
    g_rt.string_name_new_utf8(&cls_sn, (const char *)class_name, (GDExtensionInt)class_len);
    void *obj = g_rt.classdb_construct_object3(&cls_sn);
    g_rt.destroy_string_name(&cls_sn);
    return obj;
}

void gdblood_sys_object_destroy(void *object_ptr) {
    if (g_rt.object_destroy && object_ptr) {
        g_rt.object_destroy(object_ptr);
    }
}

void gdblood_sys_object_set_instance(
    void *object_ptr,
    const uint8_t *class_name, size_t class_len,
    void *instance) {
    gdblood_string_name_t cls_sn = {{0}};
    g_rt.string_name_new_utf8(&cls_sn, (const char *)class_name, (GDExtensionInt)class_len);
    g_rt.object_set_instance(object_ptr, &cls_sn, instance);
    g_rt.destroy_string_name(&cls_sn);
}

void gdblood_sys_ptrcall_void_0(void *method_bind, void *object_ptr) {
    g_rt.object_ptrcall(method_bind, object_ptr, NULL, NULL);
}

void gdblood_sys_ptrcall_void_f64(void *method_bind, void *object_ptr, double value) {
    GDExtensionConstTypePtr args[1] = {&value};
    g_rt.object_ptrcall(method_bind, object_ptr, args, NULL);
}

double gdblood_sys_ptrcall_f64_0(void *method_bind, void *object_ptr) {
    double ret = 0.0;
    g_rt.object_ptrcall(method_bind, object_ptr, NULL, &ret);
    return ret;
}

void gdblood_sys_ptrcall_void_i64(void *method_bind, void *object_ptr, int64_t value) {
    GDExtensionConstTypePtr args[1] = {&value};
    g_rt.object_ptrcall(method_bind, object_ptr, args, NULL);
}

int64_t gdblood_sys_ptrcall_i64_0(void *method_bind, void *object_ptr) {
    int64_t ret = 0;
    g_rt.object_ptrcall(method_bind, object_ptr, NULL, &ret);
    return ret;
}

void gdblood_sys_ptrcall_void_bool(void *method_bind, void *object_ptr, uint8_t value) {
    GDExtensionBool v = value ? 1 : 0;
    GDExtensionConstTypePtr args[1] = {&v};
    g_rt.object_ptrcall(method_bind, object_ptr, args, NULL);
}

uint8_t gdblood_sys_ptrcall_bool_0(void *method_bind, void *object_ptr) {
    GDExtensionBool ret = 0;
    g_rt.object_ptrcall(method_bind, object_ptr, NULL, &ret);
    return (uint8_t)ret;
}

void gdblood_sys_ptrcall_void_vec2(void *method_bind, void *object_ptr, float x, float y) {
    gdblood_vec2_t v = {x, y};
    GDExtensionConstTypePtr args[1] = {&v};
    g_rt.object_ptrcall(method_bind, object_ptr, args, NULL);
}

void gdblood_sys_ptrcall_vec2_0(void *method_bind, void *object_ptr, float *out_x, float *out_y) {
    gdblood_vec2_t ret = {0.0f, 0.0f};
    g_rt.object_ptrcall(method_bind, object_ptr, NULL, &ret);
    if (out_x) { *out_x = ret.x; }
    if (out_y) { *out_y = ret.y; }
}

void gdblood_sys_ptrcall_void_vec3(void *method_bind, void *object_ptr, float x, float y, float z) {
    gdblood_vec3_t v = {x, y, z};
    GDExtensionConstTypePtr args[1] = {&v};
    g_rt.object_ptrcall(method_bind, object_ptr, args, NULL);
}

void gdblood_sys_ptrcall_vec3_0(
    void *method_bind, void *object_ptr, float *out_x, float *out_y, float *out_z) {
    gdblood_vec3_t ret = {0.0f, 0.0f, 0.0f};
    g_rt.object_ptrcall(method_bind, object_ptr, NULL, &ret);
    if (out_x) { *out_x = ret.x; }
    if (out_y) { *out_y = ret.y; }
    if (out_z) { *out_z = ret.z; }
}

void gdblood_sys_ptrcall_void_string_name(void *method_bind, void *object_ptr, const void *sn_ptr) {
    GDExtensionConstTypePtr args[1] = {sn_ptr};
    g_rt.object_ptrcall(method_bind, object_ptr, args, NULL);
}

void gdblood_sys_ptrcall_string_name_0(void *method_bind, void *object_ptr, void *out_sn) {
    g_rt.object_ptrcall(method_bind, object_ptr, NULL, out_sn);
}

void gdblood_sys_ptrcall_string_0(void *method_bind, void *object_ptr, void *out_string) {
    g_rt.object_ptrcall(method_bind, object_ptr, NULL, out_string);
}

void *gdblood_sys_ptrcall_obj_0(void *method_bind, void *object_ptr) {
    void *ret = NULL;
    g_rt.object_ptrcall(method_bind, object_ptr, NULL, &ret);
    return ret;
}

void gdblood_sys_ptrcall_void_obj(void *method_bind, void *object_ptr, void *arg_object) {
    GDExtensionConstTypePtr args[1] = {&arg_object};
    g_rt.object_ptrcall(method_bind, object_ptr, args, NULL);
}

int32_t gdblood_sys_object_call(
    void *method_bind,
    void *object_ptr,
    const void *const *var_args,
    int64_t arg_count,
    void *ret_var) {
    GDExtensionCallError err;
    memset(&err, 0, sizeof(err));
    g_rt.object_call(
        method_bind, object_ptr, (const GDExtensionConstVariantPtr *)var_args,
        (GDExtensionInt)arg_count, ret_var, &err);
    return (int32_t)err.error;
}

int32_t gdblood_sys_object_emit_signal(
    void *object_ptr,
    const uint8_t *signal_name, size_t signal_len,
    const void *const *var_args,
    int64_t arg_count) {
    if (!g_rt.mb_object_emit_signal || arg_count < 0) {
        return (int32_t)GDEXTENSION_CALL_ERROR_INVALID_METHOD;
    }
    gdblood_string_name_t sig_sn = {{0}};
    gdblood_variant_t sig_var = {{0}};
    gdblood_variant_t ret_var = {{0}};
    g_rt.string_name_new_utf8(&sig_sn, (const char *)signal_name, (GDExtensionInt)signal_len);
    g_rt.from_type[GDEXTENSION_VARIANT_TYPE_STRING_NAME](&sig_var, &sig_sn);
    g_rt.variant_new_nil(&ret_var);

    int64_t total = arg_count + 1;
    const void **packed = (const void **)malloc((size_t)total * sizeof(void *));
    if (!packed) {
        g_rt.variant_destroy(&ret_var);
        g_rt.variant_destroy(&sig_var);
        g_rt.destroy_string_name(&sig_sn);
        return (int32_t)GDEXTENSION_CALL_ERROR_INVALID_ARGUMENT;
    }
    packed[0] = &sig_var;
    for (int64_t i = 0; i < arg_count; ++i) {
        packed[i + 1] = var_args[i];
    }

    GDExtensionCallError err;
    memset(&err, 0, sizeof(err));
    g_rt.object_call(
        g_rt.mb_object_emit_signal, object_ptr,
        (const GDExtensionConstVariantPtr *)packed, (GDExtensionInt)total,
        &ret_var, &err);

    free(packed);
    g_rt.variant_destroy(&ret_var);
    g_rt.variant_destroy(&sig_var);
    g_rt.destroy_string_name(&sig_sn);
    return (int32_t)err.error;
}

void gdblood_sys_set_dispatch_callbacks(
    gdblood_create_instance_fn create_cb,
    gdblood_free_instance_fn free_cb,
    gdblood_set_property_fn set_cb,
    gdblood_get_property_fn get_cb,
    gdblood_get_virtual_fn get_virtual_cb,
    gdblood_notification_fn notification_cb,
    gdblood_method_call_fn method_call_cb) {
    g_rt.create_cb = create_cb;
    g_rt.free_cb = free_cb;
    g_rt.set_cb = set_cb;
    g_rt.get_cb = get_cb;
    g_rt.get_virtual_cb = get_virtual_cb;
    g_rt.notification_cb = notification_cb;
    g_rt.method_call_cb = method_call_cb;
}

void gdblood_sys_register_class(
    const uint8_t *class_name, size_t class_len,
    const uint8_t *parent_name, size_t parent_len,
    int64_t class_tag,
    uint8_t is_virtual,
    uint8_t is_abstract,
    uint8_t is_exposed,
    uint8_t is_runtime) {
    gdblood_string_name_t cls_sn = {{0}};
    gdblood_string_name_t parent_sn = {{0}};
    g_rt.string_name_new_utf8(&cls_sn, (const char *)class_name, (GDExtensionInt)class_len);
    g_rt.string_name_new_utf8(&parent_sn, (const char *)parent_name, (GDExtensionInt)parent_len);

    GDExtensionClassCreationInfo6 info;
    memset(&info, 0, sizeof(info));
    info.is_virtual = is_virtual ? 1 : 0;
    info.is_abstract = is_abstract ? 1 : 0;
    info.is_exposed = is_exposed ? 1 : 0;
    info.is_runtime = is_runtime ? 1 : 0;
    info.set_func = g_rt.set_cb ? gdblood_trampoline_set : NULL;
    info.get_func = g_rt.get_cb ? gdblood_trampoline_get : NULL;
    info.notification_func = g_rt.notification_cb ? gdblood_trampoline_notification : NULL;
    info.create_instance_func = gdblood_trampoline_create;
    info.free_instance_func = gdblood_trampoline_free;
    info.get_virtual_func = g_rt.get_virtual_cb ? gdblood_trampoline_get_virtual : NULL;
    info.class_userdata = (void *)(intptr_t)class_tag;

    g_rt.classdb_register_class6(g_rt.library, &cls_sn, &parent_sn, &info);
    g_rt.destroy_string_name(&cls_sn);
    g_rt.destroy_string_name(&parent_sn);
}

void gdblood_sys_unregister_class(const uint8_t *class_name, size_t class_len) {
    gdblood_string_name_t cls_sn = {{0}};
    g_rt.string_name_new_utf8(&cls_sn, (const char *)class_name, (GDExtensionInt)class_len);
    g_rt.classdb_unregister_class(g_rt.library, &cls_sn);
    g_rt.destroy_string_name(&cls_sn);
}

static void gdblood_init_property_info(
    GDExtensionPropertyInfo *prop,
    gdblood_string_name_t *name_sn,
    gdblood_string_name_t *empty_class_sn,
    gdblood_string_t *hint_str,
    int32_t variant_type,
    const uint8_t *name, size_t name_len,
    uint32_t hint,
    const uint8_t *hint_bytes, size_t hint_len,
    uint32_t usage) {
    g_rt.string_name_new_utf8(name_sn, (const char *)name, (GDExtensionInt)name_len);
    g_rt.string_name_new_utf8(empty_class_sn, "", 0);
    g_rt.string_new_utf8(hint_str, (const char *)(hint_bytes ? hint_bytes : (const uint8_t *)""), (GDExtensionInt)hint_len);
    prop->type = (GDExtensionVariantType)variant_type;
    prop->name = name_sn;
    prop->class_name = empty_class_sn;
    prop->hint = hint;
    prop->hint_string = hint_str;
    prop->usage = usage;
}

static void gdblood_destroy_property_info(
    gdblood_string_name_t *name_sn,
    gdblood_string_name_t *empty_class_sn,
    gdblood_string_t *hint_str) {
    g_rt.destroy_string_name(name_sn);
    g_rt.destroy_string_name(empty_class_sn);
    g_rt.destroy_string(hint_str);
}

// Staging state for non-pointer-array registration & emission from Blood.
#define GDBLOOD_MAX_STAGED_ARGS 16

typedef struct {
    char name[128];
    size_t name_len;
    int32_t variant_type;
} gdblood_staged_arg_t;

typedef struct {
    char class_name[128];
    size_t class_len;
    char member_name[128];
    size_t member_len;
    int64_t tag;
    uint32_t flags;
    uint8_t has_return;
    int32_t return_variant_type;
    uint32_t arg_count;
    gdblood_staged_arg_t args[GDBLOOD_MAX_STAGED_ARGS];
} gdblood_spec_stage_t;

typedef struct {
    void *object_ptr;
    char signal_name[128];
    size_t signal_len;
    int64_t arg_count;
    gdblood_variant_t args[GDBLOOD_MAX_STAGED_ARGS];
} gdblood_emit_stage_t;

static gdblood_spec_stage_t g_method_stage;
static gdblood_spec_stage_t g_signal_stage;
static gdblood_emit_stage_t g_emit_stage;

static size_t gdblood_copy_bounded(char *dst, size_t dst_cap, const uint8_t *src, size_t len) {
    size_t n = len < (dst_cap - 1) ? len : (dst_cap - 1);
    if (n > 0 && src != NULL) {
        memcpy(dst, src, n);
    }
    dst[n] = '\0';
    return n;
}

void gdblood_sys_method_spec_begin(
    const uint8_t *class_name, size_t class_len,
    const uint8_t *method_name, size_t method_len,
    int64_t method_tag,
    uint32_t method_flags,
    uint8_t has_return,
    int32_t return_variant_type) {
    memset(&g_method_stage, 0, sizeof(g_method_stage));
    g_method_stage.class_len = gdblood_copy_bounded(
        g_method_stage.class_name, sizeof(g_method_stage.class_name), class_name, class_len);
    g_method_stage.member_len = gdblood_copy_bounded(
        g_method_stage.member_name, sizeof(g_method_stage.member_name), method_name, method_len);
    g_method_stage.tag = method_tag;
    g_method_stage.flags = method_flags;
    g_method_stage.has_return = has_return;
    g_method_stage.return_variant_type = return_variant_type;
}

void gdblood_sys_method_spec_add_arg(
    const uint8_t *arg_name, size_t arg_len,
    int32_t variant_type) {
    if (g_method_stage.arg_count >= GDBLOOD_MAX_STAGED_ARGS) {
        return;
    }
    gdblood_staged_arg_t *slot = &g_method_stage.args[g_method_stage.arg_count++];
    slot->name_len = gdblood_copy_bounded(slot->name, sizeof(slot->name), arg_name, arg_len);
    slot->variant_type = variant_type;
}

void gdblood_sys_method_spec_commit(void) {
    gdblood_string_name_t cls_sn = {{0}};
    gdblood_string_name_t mth_sn = {{0}};
    g_rt.string_name_new_utf8(&cls_sn, g_method_stage.class_name, (GDExtensionInt)g_method_stage.class_len);
    g_rt.string_name_new_utf8(&mth_sn, g_method_stage.member_name, (GDExtensionInt)g_method_stage.member_len);

    GDExtensionPropertyInfo ret_info;
    gdblood_string_name_t ret_name_sn = {{0}};
    gdblood_string_name_t ret_cls_sn = {{0}};
    gdblood_string_t ret_hint_str = {{0}};
    memset(&ret_info, 0, sizeof(ret_info));
    if (g_method_stage.has_return) {
        gdblood_init_property_info(
            &ret_info, &ret_name_sn, &ret_cls_sn, &ret_hint_str,
            g_method_stage.return_variant_type, (const uint8_t *)"", 0, 0, (const uint8_t *)"", 0, 0);
    }

    uint32_t arg_count = g_method_stage.arg_count;
    GDExtensionPropertyInfo args_info[GDBLOOD_MAX_STAGED_ARGS];
    GDExtensionClassMethodArgumentMetadata args_meta[GDBLOOD_MAX_STAGED_ARGS];
    gdblood_string_name_t arg_name_sns[GDBLOOD_MAX_STAGED_ARGS];
    gdblood_string_name_t arg_cls_sns[GDBLOOD_MAX_STAGED_ARGS];
    gdblood_string_t arg_hint_strs[GDBLOOD_MAX_STAGED_ARGS];
    memset(args_info, 0, sizeof(args_info));

    for (uint32_t i = 0; i < arg_count; ++i) {
        gdblood_staged_arg_t *arg = &g_method_stage.args[i];
        gdblood_init_property_info(
            &args_info[i], &arg_name_sns[i], &arg_cls_sns[i], &arg_hint_strs[i],
            arg->variant_type, (const uint8_t *)arg->name, arg->name_len,
            0, (const uint8_t *)"", 0, 0);
        args_meta[i] = GDEXTENSION_METHOD_ARGUMENT_METADATA_NONE;
    }

    GDExtensionClassMethodInfo info;
    memset(&info, 0, sizeof(info));
    info.name = &mth_sn;
    info.method_userdata = (void *)(intptr_t)g_method_stage.tag;
    info.call_func = gdblood_trampoline_method_call;
    info.ptrcall_func = NULL;
    info.method_flags = g_method_stage.flags;
    info.has_return_value = g_method_stage.has_return ? 1 : 0;
    info.return_value_info = g_method_stage.has_return ? &ret_info : NULL;
    info.return_value_metadata = GDEXTENSION_METHOD_ARGUMENT_METADATA_NONE;
    info.argument_count = arg_count;
    info.arguments_info = arg_count > 0 ? args_info : NULL;
    info.arguments_metadata = arg_count > 0 ? args_meta : NULL;
    info.default_argument_count = 0;
    info.default_arguments = NULL;

    g_rt.classdb_register_method(g_rt.library, &cls_sn, &info);

    for (uint32_t i = 0; i < arg_count; ++i) {
        gdblood_destroy_property_info(&arg_name_sns[i], &arg_cls_sns[i], &arg_hint_strs[i]);
    }
    if (g_method_stage.has_return) {
        gdblood_destroy_property_info(&ret_name_sn, &ret_cls_sn, &ret_hint_str);
    }
    g_rt.destroy_string_name(&cls_sn);
    g_rt.destroy_string_name(&mth_sn);
}

void gdblood_sys_register_property(
    const uint8_t *class_name, size_t class_len,
    const uint8_t *prop_name, size_t prop_len,
    int32_t variant_type,
    uint32_t hint,
    const uint8_t *hint_string, size_t hint_len,
    uint32_t usage,
    const uint8_t *setter_name, size_t setter_len,
    const uint8_t *getter_name, size_t getter_len) {
    gdblood_string_name_t cls_sn = {{0}};
    gdblood_string_name_t setter_sn = {{0}};
    gdblood_string_name_t getter_sn = {{0}};
    gdblood_string_name_t prop_name_sn = {{0}};
    gdblood_string_name_t prop_cls_sn = {{0}};
    gdblood_string_t prop_hint_str = {{0}};
    GDExtensionPropertyInfo info;
    memset(&info, 0, sizeof(info));

    g_rt.string_name_new_utf8(&cls_sn, (const char *)class_name, (GDExtensionInt)class_len);
    g_rt.string_name_new_utf8(&setter_sn, (const char *)setter_name, (GDExtensionInt)setter_len);
    g_rt.string_name_new_utf8(&getter_sn, (const char *)getter_name, (GDExtensionInt)getter_len);
    gdblood_init_property_info(
        &info, &prop_name_sn, &prop_cls_sn, &prop_hint_str,
        variant_type, prop_name, prop_len, hint, hint_string, hint_len, usage);

    g_rt.classdb_register_property(g_rt.library, &cls_sn, &info, &setter_sn, &getter_sn);

    gdblood_destroy_property_info(&prop_name_sn, &prop_cls_sn, &prop_hint_str);
    g_rt.destroy_string_name(&cls_sn);
    g_rt.destroy_string_name(&setter_sn);
    g_rt.destroy_string_name(&getter_sn);
}

void gdblood_sys_signal_spec_begin(
    const uint8_t *class_name, size_t class_len,
    const uint8_t *signal_name, size_t signal_len) {
    memset(&g_signal_stage, 0, sizeof(g_signal_stage));
    g_signal_stage.class_len = gdblood_copy_bounded(
        g_signal_stage.class_name, sizeof(g_signal_stage.class_name), class_name, class_len);
    g_signal_stage.member_len = gdblood_copy_bounded(
        g_signal_stage.member_name, sizeof(g_signal_stage.member_name), signal_name, signal_len);
}

void gdblood_sys_signal_spec_add_arg(
    const uint8_t *arg_name, size_t arg_len,
    int32_t variant_type) {
    if (g_signal_stage.arg_count >= GDBLOOD_MAX_STAGED_ARGS) {
        return;
    }
    gdblood_staged_arg_t *slot = &g_signal_stage.args[g_signal_stage.arg_count++];
    slot->name_len = gdblood_copy_bounded(slot->name, sizeof(slot->name), arg_name, arg_len);
    slot->variant_type = variant_type;
}

void gdblood_sys_signal_spec_commit(void) {
    gdblood_string_name_t cls_sn = {{0}};
    gdblood_string_name_t sig_sn = {{0}};
    g_rt.string_name_new_utf8(&cls_sn, g_signal_stage.class_name, (GDExtensionInt)g_signal_stage.class_len);
    g_rt.string_name_new_utf8(&sig_sn, g_signal_stage.member_name, (GDExtensionInt)g_signal_stage.member_len);

    uint32_t arg_count = g_signal_stage.arg_count;
    GDExtensionPropertyInfo args_info[GDBLOOD_MAX_STAGED_ARGS];
    gdblood_string_name_t arg_name_sns[GDBLOOD_MAX_STAGED_ARGS];
    gdblood_string_name_t arg_cls_sns[GDBLOOD_MAX_STAGED_ARGS];
    gdblood_string_t arg_hint_strs[GDBLOOD_MAX_STAGED_ARGS];
    memset(args_info, 0, sizeof(args_info));

    for (uint32_t i = 0; i < arg_count; ++i) {
        gdblood_staged_arg_t *arg = &g_signal_stage.args[i];
        gdblood_init_property_info(
            &args_info[i], &arg_name_sns[i], &arg_cls_sns[i], &arg_hint_strs[i],
            arg->variant_type, (const uint8_t *)arg->name, arg->name_len,
            0, (const uint8_t *)"", 0, 0);
    }

    g_rt.classdb_register_signal(
        g_rt.library, &cls_sn, &sig_sn, arg_count > 0 ? args_info : NULL, (GDExtensionInt)arg_count);

    for (uint32_t i = 0; i < arg_count; ++i) {
        gdblood_destroy_property_info(&arg_name_sns[i], &arg_cls_sns[i], &arg_hint_strs[i]);
    }
    g_rt.destroy_string_name(&cls_sn);
    g_rt.destroy_string_name(&sig_sn);
}

void gdblood_sys_emit_signal_begin(
    void *object_ptr,
    const uint8_t *signal_name, size_t signal_len) {
    memset(&g_emit_stage, 0, sizeof(g_emit_stage));
    g_emit_stage.object_ptr = object_ptr;
    g_emit_stage.signal_len = gdblood_copy_bounded(
        g_emit_stage.signal_name, sizeof(g_emit_stage.signal_name), signal_name, signal_len);
}

void gdblood_sys_emit_signal_push_bool(uint8_t value) {
    if (g_emit_stage.arg_count >= GDBLOOD_MAX_STAGED_ARGS) { return; }
    gdblood_sys_variant_from_bool(&g_emit_stage.args[g_emit_stage.arg_count++], value);
}

void gdblood_sys_emit_signal_push_i64(int64_t value) {
    if (g_emit_stage.arg_count >= GDBLOOD_MAX_STAGED_ARGS) { return; }
    gdblood_sys_variant_from_i64(&g_emit_stage.args[g_emit_stage.arg_count++], value);
}

void gdblood_sys_emit_signal_push_f64(double value) {
    if (g_emit_stage.arg_count >= GDBLOOD_MAX_STAGED_ARGS) { return; }
    gdblood_sys_variant_from_f64(&g_emit_stage.args[g_emit_stage.arg_count++], value);
}

void gdblood_sys_emit_signal_push_utf8(const uint8_t *utf8, size_t len) {
    if (g_emit_stage.arg_count >= GDBLOOD_MAX_STAGED_ARGS) { return; }
    gdblood_string_t str = {{0}};
    g_rt.string_new_utf8(&str, (const char *)utf8, (GDExtensionInt)len);
    g_rt.from_type[GDEXTENSION_VARIANT_TYPE_STRING](
        &g_emit_stage.args[g_emit_stage.arg_count++], &str);
    g_rt.destroy_string(&str);
}

void gdblood_sys_emit_signal_push_vector2(float x, float y) {
    if (g_emit_stage.arg_count >= GDBLOOD_MAX_STAGED_ARGS) { return; }
    gdblood_sys_variant_from_vector2(&g_emit_stage.args[g_emit_stage.arg_count++], x, y);
}

int32_t gdblood_sys_emit_signal_commit(void) {
    const void *var_ptrs[GDBLOOD_MAX_STAGED_ARGS];
    for (int64_t i = 0; i < g_emit_stage.arg_count; ++i) {
        var_ptrs[i] = &g_emit_stage.args[i];
    }
    int32_t rc = gdblood_sys_object_emit_signal(
        g_emit_stage.object_ptr,
        (const uint8_t *)g_emit_stage.signal_name, g_emit_stage.signal_len,
        var_ptrs, g_emit_stage.arg_count);
    for (int64_t i = 0; i < g_emit_stage.arg_count; ++i) {
        g_rt.variant_destroy(&g_emit_stage.args[i]);
    }
    g_emit_stage.arg_count = 0;
    return rc;
}

void gdblood_sys_string_set_variant(void *out_var, const uint8_t *utf8, size_t len) {
    gdblood_string_t str = {{0}};
    g_rt.string_new_utf8(&str, (const char *)utf8, (GDExtensionInt)len);
    g_rt.from_type[GDEXTENSION_VARIANT_TYPE_STRING](out_var, &str);
    g_rt.destroy_string(&str);
}

int32_t gdblood_sys_string_name_equals_utf8(const void *sn_ptr, const uint8_t *utf8, size_t len) {
    int64_t sn_len = gdblood_sys_string_name_to_utf8_len(sn_ptr);
    if (sn_len < 0 || (size_t)sn_len != len) {
        return 0;
    }
    if (len == 0) {
        return 1;
    }
    char *buf = (char *)malloc(len + 1);
    if (!buf) {
        return 0;
    }
    gdblood_sys_string_name_to_utf8_copy(sn_ptr, (uint8_t *)buf, len);
    int32_t eq = (memcmp(buf, utf8, len) == 0) ? 1 : 0;
    free(buf);
    return eq;
}

const void *gdblood_sys_ptr_array_get(const void *const *arr, int64_t index) {
    return arr ? arr[index] : NULL;
}

double gdblood_sys_deref_f64(const void *ptr) {
    return ptr ? *(const double *)ptr : 0.0;
}

int64_t gdblood_sys_deref_i64(const void *ptr) {
    return ptr ? *(const int64_t *)ptr : 0;
}

uint8_t gdblood_sys_deref_u8(const void *ptr) {
    return ptr ? *(const uint8_t *)ptr : 0;
}

void gdblood_sys_write_f64(void *ptr, double value) {
    if (ptr) { *(double *)ptr = value; }
}

void gdblood_sys_write_i64(void *ptr, int64_t value) {
    if (ptr) { *(int64_t *)ptr = value; }
}

void gdblood_sys_write_u8(void *ptr, uint8_t value) {
    if (ptr) { *(uint8_t *)ptr = value; }
}

void *gdblood_sys_slot_read_ptr(const void *base, size_t byte_offset) {
    void *value = NULL;
    if (base) {
        memcpy(&value, (const uint8_t *)base + byte_offset, sizeof(value));
    }
    return value;
}

void gdblood_sys_slot_write_ptr(void *base, size_t byte_offset, void *value) {
    if (base) {
        memcpy((uint8_t *)base + byte_offset, &value, sizeof(value));
    }
}

double gdblood_sys_slot_read_f64(const void *base, size_t byte_offset) {
    double value = 0.0;
    if (base) {
        memcpy(&value, (const uint8_t *)base + byte_offset, sizeof(value));
    }
    return value;
}

void gdblood_sys_slot_write_f64(void *base, size_t byte_offset, double value) {
    if (base) {
        memcpy((uint8_t *)base + byte_offset, &value, sizeof(value));
    }
}

int64_t gdblood_sys_slot_read_i64(const void *base, size_t byte_offset) {
    int64_t value = 0;
    if (base) {
        memcpy(&value, (const uint8_t *)base + byte_offset, sizeof(value));
    }
    return value;
}

void gdblood_sys_slot_write_i64(void *base, size_t byte_offset, int64_t value) {
    if (base) {
        memcpy((uint8_t *)base + byte_offset, &value, sizeof(value));
    }
}

uint8_t gdblood_sys_slot_read_u8(const void *base, size_t byte_offset) {
    uint8_t value = 0;
    if (base) {
        memcpy(&value, (const uint8_t *)base + byte_offset, sizeof(value));
    }
    return value;
}

void gdblood_sys_slot_write_u8(void *base, size_t byte_offset, uint8_t value) {
    if (base) {
        memcpy((uint8_t *)base + byte_offset, &value, sizeof(value));
    }
}
