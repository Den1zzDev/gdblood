// Copyright 2026 gdblood authors.
// Minimal C11 dispatch layer over Godot 4.8's gdextension_interface.h.
//
// Responsibilities are intentionally narrow:
//   1. Resolve GDExtension interface function pointers once via get_proc_address.
//   2. Construct GDExtension C structs using Godot's own header definitions so
//      ABI layout, padding, and alignment stay exact (float_64 and double_64).
//   3. Host thread-local dense slot caches and dynamically growing hash tables
//      with automatic C11 TSS cleanup on worker-thread exit.
//   4. Expose flat, non-variadic C-ABI functions callable from Blood's
//      `extern service GdExtensionDispatch`.
//
// No godot-cpp, no C++, and no game or class-binding logic live here.

#ifndef GDBLOOD_SYS_GDEXTENSION_DISPATCH_H_
#define GDBLOOD_SYS_GDEXTENSION_DISPATCH_H_

#include <stddef.h>
#include <stdint.h>

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

#ifdef __cplusplus
extern "C" {
#endif

// Internal C-ABI symbols are resolved at link time inside the same shared library.
#if defined(__GNUC__) || defined(__clang__)
#define GDBLOOD_SYS_VIS __attribute__((visibility("hidden")))
#else
#define GDBLOOD_SYS_VIS
#endif

#ifdef REAL_T_IS_DOUBLE
typedef double gdblood_real_t;
#define GDBLOOD_VARIANT_WORDS 5
#else
typedef float gdblood_real_t;
#define GDBLOOD_VARIANT_WORDS 3
#endif

// Opaque handle sizes guaranteed by Godot 4.8 (float_64 and double_64 ABIs).
typedef struct { uint64_t opaque[1]; } gdblood_string_t;
typedef struct { uint64_t opaque[1]; } gdblood_string_name_t;
typedef struct { uint64_t opaque[1]; } gdblood_node_path_t;
typedef struct { uint64_t opaque[1]; } gdblood_array_t;
typedef struct { uint64_t opaque[1]; } gdblood_dictionary_t;
typedef struct { uint64_t opaque[2]; } gdblood_callable_t;
typedef struct { uint64_t opaque[2]; } gdblood_signal_t;
typedef struct { uint64_t opaque[2]; } gdblood_packed_array_t;
typedef struct { uint64_t opaque[GDBLOOD_VARIANT_WORDS]; } gdblood_variant_t;

// Callback signatures implemented in Blood via @c_fn or @export.
typedef void (*gdblood_init_level_fn)(int32_t level);
typedef void (*gdblood_deinit_level_fn)(int32_t level);
typedef void *(*gdblood_create_instance_fn)(int64_t class_tag, uint8_t notify_postinitialize);
typedef void (*gdblood_free_instance_fn)(int64_t class_tag, void *instance);
typedef void *(*gdblood_recreate_instance_fn)(int64_t class_tag, void *object_ptr);
typedef uint8_t (*gdblood_set_property_fn)(void *instance, const void *name_sn, const void *value_var);
typedef uint8_t (*gdblood_get_property_fn)(void *instance, const void *name_sn, void *ret_var);
typedef uint8_t (*gdblood_property_can_revert_fn)(void *instance, const void *name_sn);
typedef uint8_t (*gdblood_property_get_revert_fn)(void *instance, const void *name_sn, void *ret_var);
typedef uint32_t (*gdblood_get_property_list_fn)(void *instance);
typedef void (*gdblood_free_property_list_fn)(void *instance, uint32_t count);
typedef uint8_t (*gdblood_validate_property_fn)(
    void *instance,
    int32_t *variant_type,
    const void *name_sn,
    uint32_t *hint,
    void *hint_string,
    uint32_t *usage);
typedef void (*gdblood_notification_fn)(void *instance, int32_t what, uint8_t reversed);
typedef void (*gdblood_to_string_fn)(void *instance, uint8_t *r_is_valid, void *out_string);
typedef void (*gdblood_reference_fn)(void *instance);
typedef void (*gdblood_unreference_fn)(void *instance);
typedef void (*gdblood_call_virtual_fn)(void *instance, const void *const *args, void *ret);
typedef gdblood_call_virtual_fn (*gdblood_get_virtual_fn)(
    int64_t class_tag, const void *name_sn, uint32_t hash);
typedef void *(*gdblood_get_virtual_call_data_fn)(
    int64_t class_tag, const void *name_sn, uint32_t hash);
typedef void (*gdblood_call_virtual_with_data_fn)(
    void *instance, const void *name_sn, void *virtual_userdata,
    const void *const *args, void *ret);
typedef int32_t (*gdblood_method_call_fn)(
    int64_t method_tag,
    void *instance,
    const void *const *args,
    int64_t arg_count,
    void *ret_var);
typedef void (*gdblood_method_ptrcall_fn)(
    int64_t method_tag,
    void *instance,
    const void *const *args,
    void *ret_ptr);

// Initialization and diagnostics.
uint8_t gdblood_sys_init(
    void *get_proc_address,
    void *library,
    void *r_initialization,
    int32_t min_level,
    gdblood_init_level_fn on_init,
    gdblood_deinit_level_fn on_deinit);

uint8_t gdblood_sys_is_single_precision(void);
uint32_t gdblood_sys_real_size(void);
uint32_t gdblood_sys_variant_size(void);
uint32_t gdblood_sys_godot_version_major(void);
uint32_t gdblood_sys_godot_version_minor(void);
uint32_t gdblood_sys_godot_version_patch(void);

// Diagnostics / cache observability (useful for unit tests and profiling).
uint64_t gdblood_sys_method_bind_cache_size(void);
uint64_t gdblood_sys_method_bind_cache_cap(void);
uint64_t gdblood_sys_method_bind_cache_hits(void);
uint64_t gdblood_sys_method_bind_slot_hits(void);
uint64_t gdblood_sys_string_name_cache_size(void);
uint64_t gdblood_sys_string_name_cache_cap(void);
uint8_t gdblood_sys_last_ptrcall_ok(void);
uint8_t gdblood_sys_has_optional_proc(const uint8_t *name, size_t len);
void gdblood_sys_reset_thread_caches(void);
void gdblood_sys_set_call_error(int32_t argument, int32_t expected);

void gdblood_sys_print(const uint8_t *utf8, size_t len);
void gdblood_sys_print_warning(
    const uint8_t *desc, size_t desc_len,
    const uint8_t *func, size_t func_len,
    const uint8_t *file, size_t file_len,
    int32_t line);
void gdblood_sys_print_error(
    const uint8_t *desc, size_t desc_len,
    const uint8_t *func, size_t func_len,
    const uint8_t *file, size_t file_len,
    int32_t line);

// Godot allocator.
void *gdblood_sys_mem_alloc(size_t bytes);
void gdblood_sys_mem_free(void *ptr);

// Godot String, StringName, and NodePath (caller owns 8-byte opaque storage).
void gdblood_sys_string_new_utf8(void *out_string, const uint8_t *utf8, size_t len);
void gdblood_sys_string_destroy(void *string_ptr);
int64_t gdblood_sys_string_to_utf8_len(const void *string_ptr);
int64_t gdblood_sys_string_to_utf8_copy(const void *string_ptr, uint8_t *out_buf, size_t max_len);

void gdblood_sys_string_name_new_utf8(void *out_sn, const uint8_t *utf8, size_t len);
void gdblood_sys_string_name_destroy(void *sn_ptr);
int64_t gdblood_sys_string_name_to_utf8_len(const void *sn_ptr);
int64_t gdblood_sys_string_name_to_utf8_copy(const void *sn_ptr, uint8_t *out_buf, size_t max_len);

void gdblood_sys_node_path_new_utf8(void *out_np, const uint8_t *utf8, size_t len);
void gdblood_sys_node_path_destroy(void *np_ptr);
int64_t gdblood_sys_node_path_to_utf8_len(const void *np_ptr);
int64_t gdblood_sys_node_path_to_utf8_copy(const void *np_ptr, uint8_t *out_buf, size_t max_len);

// Godot Variant (caller owns 24-byte storage on float_64, 40-byte on double_64).
void gdblood_sys_variant_new_nil(void *out_var);
void gdblood_sys_variant_new_copy(void *out_var, const void *src_var);
void gdblood_sys_variant_destroy(void *var_ptr);
void gdblood_sys_variant_destroy_type(int32_t variant_type, void *ptr);
int32_t gdblood_sys_variant_get_type(const void *var_ptr);
uint32_t gdblood_sys_variant_type_size(int32_t variant_type);

void gdblood_sys_variant_from_bool(void *out_var, uint8_t value);
uint8_t gdblood_sys_variant_to_bool(const void *var_ptr);
void gdblood_sys_variant_from_i64(void *out_var, int64_t value);
int64_t gdblood_sys_variant_to_i64(const void *var_ptr);
void gdblood_sys_variant_from_f64(void *out_var, double value);
double gdblood_sys_variant_to_f64(const void *var_ptr);
void gdblood_sys_variant_from_string(void *out_var, const void *string_ptr);
void gdblood_sys_variant_to_string(const void *var_ptr, void *out_string);
int64_t gdblood_sys_variant_to_utf8_len(const void *var_ptr);
int64_t gdblood_sys_variant_to_utf8_copy(const void *var_ptr, uint8_t *out_buf, size_t max_len);
void gdblood_sys_variant_from_string_name(void *out_var, const void *sn_ptr);
void gdblood_sys_variant_from_string_name_utf8(void *out_var, const uint8_t *utf8, size_t len);
void gdblood_sys_variant_to_string_name(const void *var_ptr, void *out_sn);
void gdblood_sys_variant_from_node_path_utf8(void *out_var, const uint8_t *utf8, size_t len);
void gdblood_sys_variant_from_rid(void *out_var, uint64_t rid);
uint64_t gdblood_sys_variant_to_rid(const void *var_ptr);
void gdblood_sys_variant_from_vector2(void *out_var, float x, float y);
void gdblood_sys_variant_to_vector2(const void *var_ptr, float *out_x, float *out_y);
void gdblood_sys_variant_from_vector3(void *out_var, float x, float y, float z);
void gdblood_sys_variant_to_vector3(const void *var_ptr, float *out_x, float *out_y, float *out_z);
void gdblood_sys_variant_from_color(void *out_var, float r, float g, float b, float a);
void gdblood_sys_variant_to_color(
    const void *var_ptr, float *out_r, float *out_g, float *out_b, float *out_a);
void gdblood_sys_variant_from_object(void *out_var, void *object_ptr);
void *gdblood_sys_variant_to_object(const void *var_ptr);

// Generic all-39-type Variant & Builtin byte marshaling (exact ABI size checked).
uint8_t gdblood_sys_variant_from_bytes(
    int32_t variant_type, void *out_var, const uint8_t *src, size_t len);
uint8_t gdblood_sys_variant_to_bytes(
    int32_t variant_type, const void *var_ptr, uint8_t *out_buf, size_t len);
uint8_t gdblood_sys_builtin_construct_default(
    int32_t variant_type, uint8_t *out_buf, size_t len);
uint8_t gdblood_sys_builtin_construct_copy(
    int32_t variant_type, uint8_t *out_buf, const uint8_t *src, size_t len);
int64_t gdblood_sys_variant_hash(const void *var_ptr);
uint8_t gdblood_sys_variant_booleanize(const void *var_ptr);
void gdblood_sys_variant_duplicate(const void *src_var, void *out_var, uint8_t deep);
int64_t gdblood_sys_variant_stringify_last(const void *var_ptr);
int64_t gdblood_sys_variant_get_type_name_last(int32_t variant_type);
uint8_t gdblood_sys_variant_can_convert(int32_t from_type, int32_t to_type);
uint8_t gdblood_sys_variant_can_convert_strict(int32_t from_type, int32_t to_type);
uint8_t gdblood_sys_variant_evaluate(
    int32_t op, const void *a_var, const void *b_var, void *out_var);
int32_t gdblood_sys_variant_call_method(
    void *self_var,
    const uint8_t *method_name, size_t method_len,
    const void *const *var_args, int64_t arg_count,
    void *ret_var);

// Array & Dictionary operations (handles are 8-byte opaque Godot storage).
void gdblood_sys_array_new(void *out_array);
void gdblood_sys_array_destroy(void *array_ptr);
int64_t gdblood_sys_array_size(const void *array_ptr);
void gdblood_sys_array_clear(void *array_ptr);
int64_t gdblood_sys_array_resize(void *array_ptr, int64_t new_size);
uint8_t gdblood_sys_array_get_variant(const void *array_ptr, int64_t index, void *out_var);
uint8_t gdblood_sys_array_set_variant(void *array_ptr, int64_t index, const void *val_var);
void gdblood_sys_array_push_variant(void *array_ptr, const void *val_var);
void gdblood_sys_array_set_typed(
    void *array_ptr, int32_t elem_type,
    const uint8_t *class_name, size_t class_len,
    const void *script_var);
void gdblood_sys_array_ref(void *dst_array, const void *src_array);

void gdblood_sys_dictionary_new(void *out_dict);
void gdblood_sys_dictionary_destroy(void *dict_ptr);
int64_t gdblood_sys_dictionary_size(const void *dict_ptr);
void gdblood_sys_dictionary_clear(void *dict_ptr);
uint8_t gdblood_sys_dictionary_has(const void *dict_ptr, const void *key_var);
uint8_t gdblood_sys_dictionary_get_variant(const void *dict_ptr, const void *key_var, void *out_var);
uint8_t gdblood_sys_dictionary_set_variant(void *dict_ptr, const void *key_var, const void *val_var);
void gdblood_sys_dictionary_set_typed(
    void *dict_ptr,
    int32_t key_type, const uint8_t *key_class, size_t key_class_len, const void *key_script,
    int32_t val_type, const uint8_t *val_class, size_t val_class_len, const void *val_script);

// Packed*Array operations (handles are 16-byte opaque Godot storage).
uint8_t gdblood_sys_packed_new(int32_t variant_type, void *out_packed);
void gdblood_sys_packed_destroy(int32_t variant_type, void *packed_ptr);
int64_t gdblood_sys_packed_size(int32_t variant_type, const void *packed_ptr);
int64_t gdblood_sys_packed_resize(int32_t variant_type, void *packed_ptr, int64_t new_size);
void gdblood_sys_packed_clear(int32_t variant_type, void *packed_ptr);
int64_t gdblood_sys_packed_copy_out(
    int32_t variant_type, const void *packed_ptr, uint8_t *out_buf, size_t max_bytes);
int64_t gdblood_sys_packed_copy_in(
    int32_t variant_type, void *packed_ptr, const uint8_t *src_buf, size_t byte_len);

// ClassDB, Object, RefCounted, Instance Binding, and Editor plugin helpers.
void *gdblood_sys_get_singleton(const uint8_t *name, size_t name_len);
void *gdblood_sys_get_method_bind(
    const uint8_t *class_name, size_t class_len,
    const uint8_t *method_name, size_t method_len,
    int64_t hash);
void *gdblood_sys_get_method_bind_slot(
    uint32_t slot,
    const uint8_t *class_name, size_t class_len,
    const uint8_t *method_name, size_t method_len,
    int64_t hash);
void *gdblood_sys_get_class_tag(const uint8_t *class_name, size_t class_len);
void *gdblood_sys_get_class_tag_slot(uint32_t slot, const uint8_t *class_name, size_t class_len);
void *gdblood_sys_construct_object(const uint8_t *class_name, size_t class_len);
void gdblood_sys_object_destroy(void *object_ptr);
void gdblood_sys_object_set_instance(
    void *object_ptr,
    const uint8_t *class_name, size_t class_len,
    void *instance);
void *gdblood_sys_object_cast_to(void *object_ptr, void *class_tag);
void *gdblood_sys_object_cast_to_class_slot(
    void *object_ptr, uint32_t slot, const uint8_t *class_name, size_t class_len);
uint64_t gdblood_sys_object_get_instance_id(const void *object_ptr);
void *gdblood_sys_object_get_instance_from_id(uint64_t instance_id);
int64_t gdblood_sys_object_get_class_name_last(const void *object_ptr);
void *gdblood_sys_object_get_instance_binding(
    void *object_ptr, void *token, const void *callbacks);
void gdblood_sys_object_set_instance_binding(
    void *object_ptr, void *token, void *binding, const void *callbacks);
void gdblood_sys_object_free_instance_binding(void *object_ptr, void *token);

void *gdblood_sys_ref_get_object(const void *ref_ptr);
void gdblood_sys_ref_set_object(void *ref_ptr, void *object_ptr);
uint8_t gdblood_sys_refcounted_init_ref(void *object_ptr);
uint8_t gdblood_sys_refcounted_reference(void *object_ptr);
uint8_t gdblood_sys_refcounted_unreference(void *object_ptr);
int64_t gdblood_sys_refcounted_get_reference_count(void *object_ptr);

void gdblood_sys_editor_add_plugin(const uint8_t *class_name, size_t class_len);
void gdblood_sys_editor_remove_plugin(const uint8_t *class_name, size_t class_len);

// Typed ptrcall helpers (direct MethodBind*).
void gdblood_sys_ptrcall_void_0(void *method_bind, void *object_ptr);
void gdblood_sys_ptrcall_void_f64(void *method_bind, void *object_ptr, double value);
double gdblood_sys_ptrcall_f64_0(void *method_bind, void *object_ptr);
void gdblood_sys_ptrcall_void_i64(void *method_bind, void *object_ptr, int64_t value);
int64_t gdblood_sys_ptrcall_i64_0(void *method_bind, void *object_ptr);
void gdblood_sys_ptrcall_void_bool(void *method_bind, void *object_ptr, uint8_t value);
uint8_t gdblood_sys_ptrcall_bool_0(void *method_bind, void *object_ptr);
void gdblood_sys_ptrcall_void_vec2(void *method_bind, void *object_ptr, float x, float y);
void gdblood_sys_ptrcall_vec2_0(void *method_bind, void *object_ptr, float *out_x, float *out_y);
void gdblood_sys_ptrcall_void_vec3(void *method_bind, void *object_ptr, float x, float y, float z);
void gdblood_sys_ptrcall_vec3_0(
    void *method_bind, void *object_ptr, float *out_x, float *out_y, float *out_z);
void gdblood_sys_ptrcall_void_color(
    void *method_bind, void *object_ptr, float r, float g, float b, float a);
void gdblood_sys_ptrcall_color_0(
    void *method_bind, void *object_ptr, float *out_r, float *out_g, float *out_b, float *out_a);
void gdblood_sys_ptrcall_void_string_name(void *method_bind, void *object_ptr, const void *sn_ptr);
void gdblood_sys_ptrcall_string_name_0(void *method_bind, void *object_ptr, void *out_sn);
void gdblood_sys_ptrcall_string_0(void *method_bind, void *object_ptr, void *out_string);
void *gdblood_sys_ptrcall_obj_0(void *method_bind, void *object_ptr);
void gdblood_sys_ptrcall_void_obj(void *method_bind, void *object_ptr, void *arg_object);

// Direct single-call fast paths for common generated bindings.
uint64_t gdblood_sys_ptrcall_slot_rid_0_fast(
    uint32_t slot, const uint8_t *cls, size_t cls_len, const uint8_t *mth, size_t mth_len,
    int64_t hash, void *object_ptr);
uint8_t gdblood_sys_ptrcall_slot_return_0_fast(
    uint32_t slot, const uint8_t *cls, size_t cls_len, const uint8_t *mth, size_t mth_len,
    int64_t hash, void *object_ptr, int32_t ret_kind,
    uint8_t *out_buf, size_t out_cap);
int64_t gdblood_sys_ptrcall_slot_string_0_into_fast(
    uint32_t slot, const uint8_t *cls, size_t cls_len, const uint8_t *mth, size_t mth_len,
    int64_t hash, void *object_ptr, int32_t string_kind,
    uint8_t *out_buf, size_t out_cap);
void gdblood_sys_ptrcall_slot_void_string_utf8_fast(
    uint32_t slot, const uint8_t *cls, size_t cls_len, const uint8_t *mth, size_t mth_len,
    int64_t hash, void *object_ptr, int32_t string_kind,
    const uint8_t *utf8, size_t utf8_len);
uint8_t gdblood_sys_ptrcall_slot_bool_string_utf8_fast(
    uint32_t slot, const uint8_t *cls, size_t cls_len, const uint8_t *mth, size_t mth_len,
    int64_t hash, void *object_ptr, int32_t string_kind,
    const uint8_t *utf8, size_t utf8_len);
int64_t gdblood_sys_ptrcall_slot_i64_string_utf8_fast(
    uint32_t slot, const uint8_t *cls, size_t cls_len, const uint8_t *mth, size_t mth_len,
    int64_t hash, void *object_ptr, int32_t string_kind,
    const uint8_t *utf8, size_t utf8_len);
double gdblood_sys_ptrcall_slot_f64_string_utf8_fast(
    uint32_t slot, const uint8_t *cls, size_t cls_len, const uint8_t *mth, size_t mth_len,
    int64_t hash, void *object_ptr, int32_t string_kind,
    const uint8_t *utf8, size_t utf8_len);
void *gdblood_sys_ptrcall_slot_obj_string_utf8_fast(
    uint32_t slot, const uint8_t *cls, size_t cls_len, const uint8_t *mth, size_t mth_len,
    int64_t hash, void *object_ptr, int32_t string_kind,
    const uint8_t *utf8, size_t utf8_len);
uint8_t gdblood_sys_ptrcall_slot_bool_string2_utf8_fast(
    uint32_t slot, const uint8_t *cls, size_t cls_len, const uint8_t *mth, size_t mth_len,
    int64_t hash, void *object_ptr, int32_t string_kind,
    const uint8_t *a, size_t a_len, const uint8_t *b, size_t b_len);
void gdblood_sys_ptrcall_slot_void_raw1_fast(
    uint32_t slot, const uint8_t *cls, size_t cls_len, const uint8_t *mth, size_t mth_len,
    int64_t hash, void *object_ptr, int32_t arg_kind, const uint8_t *arg_bytes);
uint8_t gdblood_sys_ptrcall_slot_return_raw1_fast(
    uint32_t slot, const uint8_t *cls, size_t cls_len, const uint8_t *mth, size_t mth_len,
    int64_t hash, void *object_ptr, int32_t arg_kind, const uint8_t *arg_bytes,
    int32_t ret_kind, uint8_t *out_buf, size_t out_cap);
void gdblood_sys_ptrcall_slot_void_i64_bool_fast(
    uint32_t slot, const uint8_t *cls, size_t cls_len, const uint8_t *mth, size_t mth_len,
    int64_t hash, void *object_ptr, int64_t a, uint8_t b);
void gdblood_sys_ptrcall_slot_void_f64_bool_fast(
    uint32_t slot, const uint8_t *cls, size_t cls_len, const uint8_t *mth, size_t mth_len,
    int64_t hash, void *object_ptr, double a, uint8_t b);
void gdblood_sys_ptrcall_slot_void_i64_i64_fast(
    uint32_t slot, const uint8_t *cls, size_t cls_len, const uint8_t *mth, size_t mth_len,
    int64_t hash, void *object_ptr, int64_t a, int64_t b);
void gdblood_sys_ptrcall_slot_void_i64_i64_i64_fast(
    uint32_t slot, const uint8_t *cls, size_t cls_len, const uint8_t *mth, size_t mth_len,
    int64_t hash, void *object_ptr, int64_t a, int64_t b, int64_t c);
void gdblood_sys_ptrcall_slot_void_obj_bool_fast(
    uint32_t slot, const uint8_t *cls, size_t cls_len, const uint8_t *mth, size_t mth_len,
    int64_t hash, void *object_ptr, void *arg_object, uint8_t flag);
void gdblood_sys_ptrcall_slot_void_vec2_bool_fast(
    uint32_t slot, const uint8_t *cls, size_t cls_len, const uint8_t *mth, size_t mth_len,
    int64_t hash, void *object_ptr, float x, float y, uint8_t flag);
void gdblood_sys_ptrcall_slot_void_obj_bool_i64_fast(
    uint32_t slot, const uint8_t *cls, size_t cls_len, const uint8_t *mth, size_t mth_len,
    int64_t hash, void *object_ptr, void *arg_object, uint8_t flag, int64_t value);
void *gdblood_sys_ptrcall_slot_obj_i64_bool_fast(
    uint32_t slot, const uint8_t *cls, size_t cls_len, const uint8_t *mth, size_t mth_len,
    int64_t hash, void *object_ptr, int64_t value, uint8_t flag);
void gdblood_sys_ptrcall_slot_void_i64_f64_fast(
    uint32_t slot, const uint8_t *cls, size_t cls_len, const uint8_t *mth, size_t mth_len,
    int64_t hash, void *object_ptr, int64_t a, double b);
void *gdblood_sys_ptrcall_slot_return_raw1_obj_fast(
    uint32_t slot, const uint8_t *cls, size_t cls_len, const uint8_t *mth, size_t mth_len,
    int64_t hash, void *object_ptr, int32_t arg_kind, const uint8_t *arg_bytes);
void gdblood_sys_ptrcall_slot_void_vec3_f64_fast(
    uint32_t slot, const uint8_t *cls, size_t cls_len, const uint8_t *mth, size_t mth_len,
    int64_t hash, void *object_ptr, float x, float y, float z, double angle);

// Direct container operations (avoid temporary Variant handles in Blood).
void gdblood_sys_array_push_i64(void *array_ptr, int64_t value);
void gdblood_sys_array_push_f64(void *array_ptr, double value);
void gdblood_sys_array_push_string_utf8(void *array_ptr, const uint8_t *utf8, size_t len);
uint8_t gdblood_sys_dictionary_set_str_i64(
    void *dict_ptr, const uint8_t *key, size_t key_len, int64_t value);
uint8_t gdblood_sys_dictionary_set_str_utf8(
    void *dict_ptr, const uint8_t *key, size_t key_len, const uint8_t *value, size_t value_len);
uint8_t gdblood_sys_dictionary_get_str_variant(
    const void *dict_ptr, const uint8_t *key, size_t key_len, void *out_var);

// Fused slot <-> Variant conversions (one C-ABI crossing per property read/write).
void gdblood_sys_variant_store_slot_f64(void *base, size_t offset, const void *var_ptr);
void gdblood_sys_variant_store_slot_i64(void *base, size_t offset, const void *var_ptr);
void gdblood_sys_variant_store_slot_bool(void *base, size_t offset, const void *var_ptr);
void gdblood_sys_variant_store_slot_object(void *base, size_t offset, const void *var_ptr);
void gdblood_sys_variant_load_slot_f64(const void *base, size_t offset, void *out_var);
void gdblood_sys_variant_load_slot_i64(const void *base, size_t offset, void *out_var);
void gdblood_sys_variant_load_slot_bool(const void *base, size_t offset, void *out_var);
void gdblood_sys_variant_load_slot_object(const void *base, size_t offset, void *out_var);

// Direct single-call builtin-method fast paths (raw math/scalar self, args, and return).
uint8_t gdblood_sys_builtin_call_raw0_fast(
    uint32_t slot, int32_t variant_type,
    const uint8_t *name, size_t name_len, int64_t hash,
    const uint8_t *self_bytes, int32_t ret_kind,
    uint8_t *out_buf, size_t out_cap);
uint8_t gdblood_sys_builtin_call_raw1_fast(
    uint32_t slot, int32_t variant_type,
    const uint8_t *name, size_t name_len, int64_t hash,
    const uint8_t *self_bytes,
    int32_t arg0_kind, const uint8_t *arg0_bytes,
    int32_t ret_kind, uint8_t *out_buf, size_t out_cap);
uint8_t gdblood_sys_builtin_call_raw2_fast(
    uint32_t slot, int32_t variant_type,
    const uint8_t *name, size_t name_len, int64_t hash,
    const uint8_t *self_bytes,
    int32_t arg0_kind, const uint8_t *arg0_bytes,
    int32_t arg1_kind, const uint8_t *arg1_bytes,
    int32_t ret_kind, uint8_t *out_buf, size_t out_cap);

// Direct single-call utility-function fast paths for common scalar signatures.
void gdblood_sys_utility_void_0_fast(
    uint32_t slot, const uint8_t *name, size_t name_len, int64_t hash);
double gdblood_sys_utility_f64_0_fast(
    uint32_t slot, const uint8_t *name, size_t name_len, int64_t hash);
int64_t gdblood_sys_utility_i64_0_fast(
    uint32_t slot, const uint8_t *name, size_t name_len, int64_t hash);
double gdblood_sys_utility_f64_1_fast(
    uint32_t slot, const uint8_t *name, size_t name_len, int64_t hash, double a);
int64_t gdblood_sys_utility_f64_return_i64_1_fast(
    uint32_t slot, const uint8_t *name, size_t name_len, int64_t hash, double a);
uint8_t gdblood_sys_utility_f64_return_bool_1_fast(
    uint32_t slot, const uint8_t *name, size_t name_len, int64_t hash, double a);
double gdblood_sys_utility_f64_2_fast(
    uint32_t slot, const uint8_t *name, size_t name_len, int64_t hash, double a, double b);
uint8_t gdblood_sys_utility_f64_bool_2_fast(
    uint32_t slot, const uint8_t *name, size_t name_len, int64_t hash, double a, double b);
double gdblood_sys_utility_f64_3_fast(
    uint32_t slot, const uint8_t *name, size_t name_len, int64_t hash,
    double a, double b, double c);
double gdblood_sys_utility_f64_5_fast(
    uint32_t slot, const uint8_t *name, size_t name_len, int64_t hash,
    double a, double b, double c, double d, double e);
int64_t gdblood_sys_utility_i64_1_i64_fast(
    uint32_t slot, const uint8_t *name, size_t name_len, int64_t hash, int64_t a);
uint8_t gdblood_sys_utility_i64_bool_1_fast(
    uint32_t slot, const uint8_t *name, size_t name_len, int64_t hash, int64_t a);
void gdblood_sys_utility_void_i64_1_fast(
    uint32_t slot, const uint8_t *name, size_t name_len, int64_t hash, int64_t a);
int64_t gdblood_sys_utility_i64_i64_2_fast(
    uint32_t slot, const uint8_t *name, size_t name_len, int64_t hash, int64_t a, int64_t b);
int64_t gdblood_sys_utility_i64_i64_i64_3_fast(
    uint32_t slot, const uint8_t *name, size_t name_len, int64_t hash,
    int64_t a, int64_t b, int64_t c);
int64_t gdblood_sys_utility_f64_i64_2_i64_fast(
    uint32_t slot, const uint8_t *name, size_t name_len, int64_t hash, double a, int64_t b);

// Single-call signal emission for common exact payloads.
int32_t gdblood_sys_emit_signal_0_fast(
    void *object_ptr, const uint8_t *signal_name, size_t signal_len);
int32_t gdblood_sys_emit_signal_f64_fast(
    void *object_ptr, const uint8_t *signal_name, size_t signal_len, double value);
int32_t gdblood_sys_emit_signal_f64_i64_fast(
    void *object_ptr, const uint8_t *signal_name, size_t signal_len, double a, int64_t b);

// Single-call slot-indexed ptrcall fast paths (1 FFI crossing, O(1) array lookup).
void gdblood_sys_ptrcall_slot_void_0(
    uint32_t slot, const uint8_t *cls, size_t cls_len, const uint8_t *mth, size_t mth_len,
    int64_t hash, void *object_ptr);
void gdblood_sys_ptrcall_slot_void_f64(
    uint32_t slot, const uint8_t *cls, size_t cls_len, const uint8_t *mth, size_t mth_len,
    int64_t hash, void *object_ptr, double value);
double gdblood_sys_ptrcall_slot_f64_0(
    uint32_t slot, const uint8_t *cls, size_t cls_len, const uint8_t *mth, size_t mth_len,
    int64_t hash, void *object_ptr);
void gdblood_sys_ptrcall_slot_void_i64(
    uint32_t slot, const uint8_t *cls, size_t cls_len, const uint8_t *mth, size_t mth_len,
    int64_t hash, void *object_ptr, int64_t value);
int64_t gdblood_sys_ptrcall_slot_i64_0(
    uint32_t slot, const uint8_t *cls, size_t cls_len, const uint8_t *mth, size_t mth_len,
    int64_t hash, void *object_ptr);
void gdblood_sys_ptrcall_slot_void_bool(
    uint32_t slot, const uint8_t *cls, size_t cls_len, const uint8_t *mth, size_t mth_len,
    int64_t hash, void *object_ptr, uint8_t value);
uint8_t gdblood_sys_ptrcall_slot_bool_0(
    uint32_t slot, const uint8_t *cls, size_t cls_len, const uint8_t *mth, size_t mth_len,
    int64_t hash, void *object_ptr);
void gdblood_sys_ptrcall_slot_void_vec2(
    uint32_t slot, const uint8_t *cls, size_t cls_len, const uint8_t *mth, size_t mth_len,
    int64_t hash, void *object_ptr, float x, float y);
void gdblood_sys_ptrcall_slot_void_vec3(
    uint32_t slot, const uint8_t *cls, size_t cls_len, const uint8_t *mth, size_t mth_len,
    int64_t hash, void *object_ptr, float x, float y, float z);
void gdblood_sys_ptrcall_slot_void_color(
    uint32_t slot, const uint8_t *cls, size_t cls_len, const uint8_t *mth, size_t mth_len,
    int64_t hash, void *object_ptr, float r, float g, float b, float a);
void *gdblood_sys_ptrcall_slot_obj_0(
    uint32_t slot, const uint8_t *cls, size_t cls_len, const uint8_t *mth, size_t mth_len,
    int64_t hash, void *object_ptr);
void gdblood_sys_ptrcall_slot_void_obj(
    uint32_t slot, const uint8_t *cls, size_t cls_len, const uint8_t *mth, size_t mth_len,
    int64_t hash, void *object_ptr, void *arg_object);

// Staged return-value accessors (thread-local; avoids raw stack-addr pointers in Blood).
float gdblood_sys_last_f32(int32_t index);
double gdblood_sys_last_f64(int32_t index);
int64_t gdblood_sys_last_utf8_len(void);
int64_t gdblood_sys_last_utf8_copy(uint8_t *out_buf, size_t max_len);

int64_t gdblood_sys_variant_read_utf8(const void *var_ptr);
void gdblood_sys_variant_read_vec2(const void *var_ptr);
void gdblood_sys_variant_read_vec3(const void *var_ptr);
void gdblood_sys_variant_read_color(const void *var_ptr);

void gdblood_sys_ptrcall_commit_vec2_last(void);
void gdblood_sys_ptrcall_commit_vec3_last(void);
void gdblood_sys_ptrcall_commit_color_last(void);
int64_t gdblood_sys_ptrcall_commit_string_last(void);
int64_t gdblood_sys_ptrcall_commit_string_name_last(void);
int64_t gdblood_sys_ptrcall_commit_node_path_last(void);

// Staged generic ptrcall, utility call, and builtin method call.
void gdblood_sys_ptrcall_begin(void *method_bind, void *object_ptr);
void gdblood_sys_ptrcall_begin_slot(
    uint32_t slot, const uint8_t *cls, size_t cls_len, const uint8_t *mth, size_t mth_len,
    int64_t hash, void *object_ptr);
void gdblood_sys_utility_call_begin_slot(
    uint32_t slot, const uint8_t *name, size_t name_len, int64_t hash);
void gdblood_sys_builtin_call_begin_slot(
    uint32_t slot, int32_t variant_type, const uint8_t *name, size_t name_len,
    int64_t hash, void *self_ptr);
void gdblood_sys_builtin_call_begin_bytes(
    uint32_t slot, int32_t variant_type, const uint8_t *name, size_t name_len,
    int64_t hash, const uint8_t *self_bytes, size_t self_len);

void gdblood_sys_ptrcall_push_bool(uint8_t value);
void gdblood_sys_ptrcall_push_i64(int64_t value);
void gdblood_sys_ptrcall_push_f64(double value);
void gdblood_sys_ptrcall_push_vec2(float x, float y);
void gdblood_sys_ptrcall_push_vec3(float x, float y, float z);
void gdblood_sys_ptrcall_push_color(float r, float g, float b, float a);
void gdblood_sys_ptrcall_push_rid(uint64_t rid);
void gdblood_sys_ptrcall_push_obj(void *object_ptr);
void gdblood_sys_ptrcall_push_string_utf8(const uint8_t *utf8, size_t len);
void gdblood_sys_ptrcall_push_string_name_utf8(const uint8_t *utf8, size_t len);
void gdblood_sys_ptrcall_push_node_path_utf8(const uint8_t *utf8, size_t len);
void gdblood_sys_ptrcall_push_variant(const void *var_ptr);
void gdblood_sys_ptrcall_push_bytes(int32_t variant_type, const uint8_t *src, size_t len);

uint8_t gdblood_sys_ptrcall_commit_void(void);
double gdblood_sys_ptrcall_commit_f64(void);
int64_t gdblood_sys_ptrcall_commit_i64(void);
uint8_t gdblood_sys_ptrcall_commit_bool(void);
uint64_t gdblood_sys_ptrcall_commit_rid(void);
void gdblood_sys_ptrcall_commit_vec2(float *out_x, float *out_y);
void gdblood_sys_ptrcall_commit_vec3(float *out_x, float *out_y, float *out_z);
void gdblood_sys_ptrcall_commit_color(float *out_r, float *out_g, float *out_b, float *out_a);
void *gdblood_sys_ptrcall_commit_obj(void);
int64_t gdblood_sys_ptrcall_commit_string_utf8(uint8_t *out_buf, size_t max_len);
void gdblood_sys_ptrcall_commit_string_raw(void *out_string);
void gdblood_sys_ptrcall_commit_string_name_raw(void *out_sn);
void gdblood_sys_ptrcall_commit_variant(void *out_var);
uint8_t gdblood_sys_ptrcall_commit_bytes(int32_t variant_type, uint8_t *out_buf, size_t len);
uint8_t gdblood_sys_builtin_call_commit_self(uint8_t *out_self_buf, size_t len);

// Staged Variant call helpers (supports varargs such as Object.call / emit_signal / call_deferred).
int32_t gdblood_sys_object_call(
    void *method_bind,
    void *object_ptr,
    const void *const *var_args,
    int64_t arg_count,
    void *ret_var);
int32_t gdblood_sys_object_emit_signal(
    void *object_ptr,
    const uint8_t *signal_name, size_t signal_len,
    const void *const *var_args,
    int64_t arg_count);

void gdblood_sys_varcall_begin_slot(
    uint32_t slot, const uint8_t *cls, size_t cls_len, const uint8_t *mth, size_t mth_len,
    int64_t hash, void *object_ptr);
void gdblood_sys_varcall_push_nil(void);
void gdblood_sys_varcall_push_bool(uint8_t value);
void gdblood_sys_varcall_push_i64(int64_t value);
void gdblood_sys_varcall_push_f64(double value);
void gdblood_sys_varcall_push_utf8(const uint8_t *utf8, size_t len);
void gdblood_sys_varcall_push_string_name_utf8(const uint8_t *utf8, size_t len);
void gdblood_sys_varcall_push_node_path_utf8(const uint8_t *utf8, size_t len);
void gdblood_sys_varcall_push_rid(uint64_t rid);
void gdblood_sys_varcall_push_object(void *object_ptr);
void gdblood_sys_varcall_push_bytes(int32_t variant_type, const uint8_t *src, size_t len);
void gdblood_sys_varcall_push_variant(const void *var_ptr);
int32_t gdblood_sys_varcall_commit(void *ret_var);

// ClassDB extension registration (Godot 4.8 GDExtensionClassCreationInfo6).
void gdblood_sys_set_dispatch_callbacks(
    gdblood_create_instance_fn create_cb,
    gdblood_free_instance_fn free_cb,
    gdblood_set_property_fn set_cb,
    gdblood_get_property_fn get_cb,
    gdblood_get_virtual_fn get_virtual_cb,
    gdblood_notification_fn notification_cb,
    gdblood_method_call_fn method_call_cb);

void gdblood_sys_set_extended_callbacks(
    gdblood_property_can_revert_fn can_revert_cb,
    gdblood_property_get_revert_fn get_revert_cb,
    gdblood_to_string_fn to_string_cb,
    gdblood_reference_fn reference_cb,
    gdblood_unreference_fn unreference_cb,
    gdblood_method_ptrcall_fn method_ptrcall_cb);

void gdblood_sys_set_lifecycle_callbacks(
    gdblood_recreate_instance_fn recreate_cb,
    gdblood_get_property_list_fn get_property_list_cb,
    gdblood_free_property_list_fn free_property_list_cb,
    gdblood_validate_property_fn validate_property_cb,
    gdblood_get_virtual_call_data_fn get_virtual_call_data_cb,
    gdblood_call_virtual_with_data_fn call_virtual_with_data_cb);

void gdblood_sys_register_class(
    const uint8_t *class_name, size_t class_len,
    const uint8_t *parent_name, size_t parent_len,
    int64_t class_tag,
    uint8_t is_virtual,
    uint8_t is_abstract,
    uint8_t is_exposed,
    uint8_t is_runtime);

void gdblood_sys_register_class_ex(
    const uint8_t *class_name, size_t class_len,
    const uint8_t *parent_name, size_t parent_len,
    int64_t class_tag,
    uint8_t is_virtual,
    uint8_t is_abstract,
    uint8_t is_exposed,
    uint8_t is_runtime,
    const uint8_t *icon_path, size_t icon_len);

void gdblood_sys_unregister_class(const uint8_t *class_name, size_t class_len);

// Staged property-list builder for get_property_list_func.
void gdblood_sys_prop_list_begin(void);
void gdblood_sys_prop_list_add(
    const uint8_t *name, size_t name_len,
    int32_t variant_type,
    const uint8_t *class_name, size_t class_len,
    uint32_t hint,
    const uint8_t *hint_string, size_t hint_len,
    uint32_t usage);

// Staged method registration (avoids raw pointer arrays in Blood callers).
void gdblood_sys_method_spec_begin(
    const uint8_t *class_name, size_t class_len,
    const uint8_t *method_name, size_t method_len,
    int64_t method_tag,
    uint32_t method_flags,
    uint8_t has_return,
    int32_t return_variant_type);
void gdblood_sys_method_spec_set_return_class(const uint8_t *class_name, size_t class_len);
void gdblood_sys_method_spec_set_return_metadata(int32_t metadata);
void gdblood_sys_method_spec_add_arg(
    const uint8_t *arg_name, size_t arg_len,
    int32_t variant_type);
void gdblood_sys_method_spec_add_arg_ex(
    const uint8_t *arg_name, size_t arg_len,
    int32_t variant_type,
    const uint8_t *class_name, size_t class_len,
    uint32_t hint,
    const uint8_t *hint_string, size_t hint_len,
    uint32_t usage);
void gdblood_sys_method_spec_set_last_arg_metadata(int32_t metadata);
void gdblood_sys_method_spec_add_default_nil(void);
void gdblood_sys_method_spec_add_default_bool(uint8_t value);
void gdblood_sys_method_spec_add_default_i64(int64_t value);
void gdblood_sys_method_spec_add_default_f64(double value);
void gdblood_sys_method_spec_add_default_utf8(const uint8_t *utf8, size_t len);
void gdblood_sys_method_spec_add_default_string_name_utf8(const uint8_t *utf8, size_t len);
void gdblood_sys_method_spec_add_default_bytes(int32_t variant_type, const uint8_t *src, size_t len);
void gdblood_sys_method_spec_add_default_object(void *object_ptr);
void gdblood_sys_method_spec_add_default_variant(const void *var_ptr);
int32_t gdblood_sys_method_spec_commit(void);

void gdblood_sys_register_property(
    const uint8_t *class_name, size_t class_len,
    const uint8_t *prop_name, size_t prop_len,
    int32_t variant_type,
    uint32_t hint,
    const uint8_t *hint_string, size_t hint_len,
    uint32_t usage,
    const uint8_t *setter_name, size_t setter_len,
    const uint8_t *getter_name, size_t getter_len);

void gdblood_sys_register_property_ex(
    const uint8_t *class_name, size_t class_len,
    const uint8_t *prop_name, size_t prop_len,
    int32_t variant_type,
    const uint8_t *prop_class_name, size_t prop_class_len,
    uint32_t hint,
    const uint8_t *hint_string, size_t hint_len,
    uint32_t usage,
    const uint8_t *setter_name, size_t setter_len,
    const uint8_t *getter_name, size_t getter_len);

// Staged signal registration (avoids raw pointer arrays in Blood callers).
void gdblood_sys_signal_spec_begin(
    const uint8_t *class_name, size_t class_len,
    const uint8_t *signal_name, size_t signal_len);
void gdblood_sys_signal_spec_add_arg(
    const uint8_t *arg_name, size_t arg_len,
    int32_t variant_type);
void gdblood_sys_signal_spec_add_arg_ex(
    const uint8_t *arg_name, size_t arg_len,
    int32_t variant_type,
    const uint8_t *class_name, size_t class_len,
    uint32_t hint,
    const uint8_t *hint_string, size_t hint_len,
    uint32_t usage);
int32_t gdblood_sys_signal_spec_commit(void);

// Staged signal emission (avoids raw Variant** pointer arrays in Blood callers).
void gdblood_sys_emit_signal_begin(
    void *object_ptr,
    const uint8_t *signal_name, size_t signal_len);
void gdblood_sys_emit_signal_push_nil(void);
void gdblood_sys_emit_signal_push_bool(uint8_t value);
void gdblood_sys_emit_signal_push_i64(int64_t value);
void gdblood_sys_emit_signal_push_f64(double value);
void gdblood_sys_emit_signal_push_utf8(const uint8_t *utf8, size_t len);
void gdblood_sys_emit_signal_push_string_name_utf8(const uint8_t *utf8, size_t len);
void gdblood_sys_emit_signal_push_node_path_utf8(const uint8_t *utf8, size_t len);
void gdblood_sys_emit_signal_push_rid(uint64_t rid);
void gdblood_sys_emit_signal_push_vector2(float x, float y);
void gdblood_sys_emit_signal_push_vector3(float x, float y, float z);
void gdblood_sys_emit_signal_push_color(float r, float g, float b, float a);
void gdblood_sys_emit_signal_push_object(void *object_ptr);
void gdblood_sys_emit_signal_push_bytes(int32_t variant_type, const uint8_t *src, size_t len);
void gdblood_sys_emit_signal_push_variant(const void *var_ptr);
int32_t gdblood_sys_emit_signal_commit(void);

// Direct raw-handle helpers (for Blood callbacks receiving C Variant/arg arrays).
void gdblood_sys_string_set_variant(void *out_var, const uint8_t *utf8, size_t len);
int32_t gdblood_sys_string_name_equals_utf8(const void *sn_ptr, const uint8_t *utf8, size_t len);

// Alignment-safe helpers for reading/writing raw arguments and slot buffers
// inside Blood callbacks. Kept in C11 because Blood 0.0.22 forbids `std.Unsafe`
// in external dependencies (only std, the compiler, and local `ffi` packages
// may hold `.Unsafe`).
const void *gdblood_sys_ptr_array_get(const void *const *arr, int64_t index);
double gdblood_sys_deref_f64(const void *ptr);
int64_t gdblood_sys_deref_i64(const void *ptr);
uint8_t gdblood_sys_deref_u8(const void *ptr);
void gdblood_sys_write_f64(void *ptr, double value);
void gdblood_sys_write_i64(void *ptr, int64_t value);
void gdblood_sys_write_u8(void *ptr, uint8_t value);
void *gdblood_sys_slot_read_ptr(const void *base, size_t byte_offset);
void gdblood_sys_slot_write_ptr(void *base, size_t byte_offset, void *value);
double gdblood_sys_slot_read_f64(const void *base, size_t byte_offset);
void gdblood_sys_slot_write_f64(void *base, size_t byte_offset, double value);
int64_t gdblood_sys_slot_read_i64(const void *base, size_t byte_offset);
void gdblood_sys_slot_write_i64(void *base, size_t byte_offset, int64_t value);
uint8_t gdblood_sys_slot_read_u8(const void *base, size_t byte_offset);
void gdblood_sys_slot_write_u8(void *base, size_t byte_offset, uint8_t value);
uint32_t gdblood_sys_slot_read_u32(const void *base, size_t byte_offset);
void gdblood_sys_slot_write_u32(void *base, size_t byte_offset, uint32_t value);
void gdblood_sys_slot_copy_out(
    const void *base, size_t byte_offset, uint8_t *out_buf, size_t len);
void gdblood_sys_slot_copy_in(
    void *base, size_t byte_offset, const uint8_t *src_buf, size_t len);

#ifdef __cplusplus
}
#endif

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

#endif  // GDBLOOD_SYS_GDEXTENSION_DISPATCH_H_
