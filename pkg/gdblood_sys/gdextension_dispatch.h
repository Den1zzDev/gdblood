// Copyright 2026 gdblood authors.
// Minimal C11 dispatch layer over Godot 4.8's gdextension_interface.h.
//
// Responsibilities are intentionally narrow:
//   1. Resolve GDExtension interface function pointers once via get_proc_address.
//   2. Construct GDExtension C structs using Godot's own header definitions so
//      ABI layout, padding, and alignment stay exact.
//   3. Expose flat, non-variadic C-ABI functions callable from Blood's
//      `extern service GdExtensionDispatch`.
//
// No godot-cpp, no C++, and no game or class-binding logic live here.

#ifndef GDBLOOD_SYS_GDEXTENSION_DISPATCH_H_
#define GDBLOOD_SYS_GDEXTENSION_DISPATCH_H_

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Opaque handle sizes guaranteed by Godot 4.8 float_64 build configuration.
typedef struct {
    uint64_t opaque[1];
} gdblood_string_t;

typedef struct {
    uint64_t opaque[1];
} gdblood_string_name_t;

typedef struct {
    uint64_t opaque[3];
} gdblood_variant_t;

// Callback signatures implemented in Blood via @c_fn or @export.
typedef void (*gdblood_init_level_fn)(int32_t level);
typedef void (*gdblood_deinit_level_fn)(int32_t level);
typedef void *(*gdblood_create_instance_fn)(int64_t class_tag, uint8_t notify_postinitialize);
typedef void (*gdblood_free_instance_fn)(int64_t class_tag, void *instance);
typedef uint8_t (*gdblood_set_property_fn)(void *instance, const void *name_sn, const void *value_var);
typedef uint8_t (*gdblood_get_property_fn)(void *instance, const void *name_sn, void *ret_var);
typedef void (*gdblood_notification_fn)(void *instance, int32_t what, uint8_t reversed);
typedef void (*gdblood_call_virtual_fn)(void *instance, const void *const *args, void *ret);
typedef gdblood_call_virtual_fn (*gdblood_get_virtual_fn)(
    int64_t class_tag, const void *name_sn, uint32_t hash);
typedef int32_t (*gdblood_method_call_fn)(
    int64_t method_tag,
    void *instance,
    const void *const *args,
    int64_t arg_count,
    void *ret_var);

// Initialization and diagnostics.
uint8_t gdblood_sys_init(
    void *get_proc_address,
    void *library,
    void *r_initialization,
    int32_t min_level,
    gdblood_init_level_fn on_init,
    gdblood_deinit_level_fn on_deinit);

uint32_t gdblood_sys_godot_version_major(void);
uint32_t gdblood_sys_godot_version_minor(void);
uint32_t gdblood_sys_godot_version_patch(void);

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

// Godot String and StringName (caller owns 8-byte opaque storage).
void gdblood_sys_string_new_utf8(void *out_string, const uint8_t *utf8, size_t len);
void gdblood_sys_string_destroy(void *string_ptr);
int64_t gdblood_sys_string_to_utf8_len(const void *string_ptr);
int64_t gdblood_sys_string_to_utf8_copy(const void *string_ptr, uint8_t *out_buf, size_t max_len);

void gdblood_sys_string_name_new_utf8(void *out_sn, const uint8_t *utf8, size_t len);
void gdblood_sys_string_name_destroy(void *sn_ptr);
int64_t gdblood_sys_string_name_to_utf8_len(const void *sn_ptr);
int64_t gdblood_sys_string_name_to_utf8_copy(const void *sn_ptr, uint8_t *out_buf, size_t max_len);

// Godot Variant (caller owns 24-byte opaque storage).
void gdblood_sys_variant_new_nil(void *out_var);
void gdblood_sys_variant_new_copy(void *out_var, const void *src_var);
void gdblood_sys_variant_destroy(void *var_ptr);
int32_t gdblood_sys_variant_get_type(const void *var_ptr);

void gdblood_sys_variant_from_bool(void *out_var, uint8_t value);
uint8_t gdblood_sys_variant_to_bool(const void *var_ptr);
void gdblood_sys_variant_from_i64(void *out_var, int64_t value);
int64_t gdblood_sys_variant_to_i64(const void *var_ptr);
void gdblood_sys_variant_from_f64(void *out_var, double value);
double gdblood_sys_variant_to_f64(const void *var_ptr);
void gdblood_sys_variant_from_string(void *out_var, const void *string_ptr);
void gdblood_sys_variant_to_string(const void *var_ptr, void *out_string);
void gdblood_sys_variant_from_string_name(void *out_var, const void *sn_ptr);
void gdblood_sys_variant_to_string_name(const void *var_ptr, void *out_sn);
void gdblood_sys_variant_from_vector2(void *out_var, float x, float y);
void gdblood_sys_variant_to_vector2(const void *var_ptr, float *out_x, float *out_y);
void gdblood_sys_variant_from_object(void *out_var, void *object_ptr);
void *gdblood_sys_variant_to_object(const void *var_ptr);

// ClassDB and Object interaction.
void *gdblood_sys_get_singleton(const uint8_t *name, size_t name_len);
void *gdblood_sys_get_method_bind(
    const uint8_t *class_name, size_t class_len,
    const uint8_t *method_name, size_t method_len,
    int64_t hash);
void *gdblood_sys_construct_object(const uint8_t *class_name, size_t class_len);
void gdblood_sys_object_destroy(void *object_ptr);
void gdblood_sys_object_set_instance(
    void *object_ptr,
    const uint8_t *class_name, size_t class_len,
    void *instance);

// Typed ptrcall helpers for generated bindings (float params are double in GDExtension ptrcall).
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
void gdblood_sys_ptrcall_void_string_name(void *method_bind, void *object_ptr, const void *sn_ptr);
void gdblood_sys_ptrcall_string_name_0(void *method_bind, void *object_ptr, void *out_sn);
void gdblood_sys_ptrcall_string_0(void *method_bind, void *object_ptr, void *out_string);
void *gdblood_sys_ptrcall_obj_0(void *method_bind, void *object_ptr);
void gdblood_sys_ptrcall_void_obj(void *method_bind, void *object_ptr, void *arg_object);

// Variant call helpers (supports varargs such as Object.emit_signal).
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

// ClassDB extension registration (Godot 4.8 GDExtensionClassCreationInfo6).
void gdblood_sys_set_dispatch_callbacks(
    gdblood_create_instance_fn create_cb,
    gdblood_free_instance_fn free_cb,
    gdblood_set_property_fn set_cb,
    gdblood_get_property_fn get_cb,
    gdblood_get_virtual_fn get_virtual_cb,
    gdblood_notification_fn notification_cb,
    gdblood_method_call_fn method_call_cb);

void gdblood_sys_register_class(
    const uint8_t *class_name, size_t class_len,
    const uint8_t *parent_name, size_t parent_len,
    int64_t class_tag,
    uint8_t is_virtual,
    uint8_t is_abstract,
    uint8_t is_exposed,
    uint8_t is_runtime);

void gdblood_sys_unregister_class(const uint8_t *class_name, size_t class_len);

// Staged method registration (avoids raw pointer arrays in Blood callers).
void gdblood_sys_method_spec_begin(
    const uint8_t *class_name, size_t class_len,
    const uint8_t *method_name, size_t method_len,
    int64_t method_tag,
    uint32_t method_flags,
    uint8_t has_return,
    int32_t return_variant_type);
void gdblood_sys_method_spec_add_arg(
    const uint8_t *arg_name, size_t arg_len,
    int32_t variant_type);
void gdblood_sys_method_spec_commit(void);

void gdblood_sys_register_property(
    const uint8_t *class_name, size_t class_len,
    const uint8_t *prop_name, size_t prop_len,
    int32_t variant_type,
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
void gdblood_sys_signal_spec_commit(void);

// Staged signal emission (avoids raw Variant** pointer arrays in Blood callers).
void gdblood_sys_emit_signal_begin(
    void *object_ptr,
    const uint8_t *signal_name, size_t signal_len);
void gdblood_sys_emit_signal_push_bool(uint8_t value);
void gdblood_sys_emit_signal_push_i64(int64_t value);
void gdblood_sys_emit_signal_push_f64(double value);
void gdblood_sys_emit_signal_push_utf8(const uint8_t *utf8, size_t len);
void gdblood_sys_emit_signal_push_vector2(float x, float y);
int32_t gdblood_sys_emit_signal_commit(void);

// Direct raw-handle helpers (for Blood callbacks receiving C Variant/arg arrays).
void gdblood_sys_string_set_variant(void *out_var, const uint8_t *utf8, size_t len);
int32_t gdblood_sys_string_name_equals_utf8(const void *sn_ptr, const uint8_t *utf8, size_t len);

// Helper for reading raw arguments inside Blood virtual/method callbacks.
const void *gdblood_sys_ptr_array_get(const void *const *arr, int64_t index);
double gdblood_sys_deref_f64(const void *ptr);
int64_t gdblood_sys_deref_i64(const void *ptr);
uint8_t gdblood_sys_deref_u8(const void *ptr);
void gdblood_sys_write_f64(void *ptr, double value);
void gdblood_sys_write_i64(void *ptr, int64_t value);
void gdblood_sys_write_u8(void *ptr, uint8_t value);

// Alignment-safe typed slot accessors for instance state buffers allocated via
// gdblood_sys_mem_alloc (avoids `std.Unsafe` in extension Blood code).
void *gdblood_sys_slot_read_ptr(const void *base, size_t byte_offset);
void gdblood_sys_slot_write_ptr(void *base, size_t byte_offset, void *value);
double gdblood_sys_slot_read_f64(const void *base, size_t byte_offset);
void gdblood_sys_slot_write_f64(void *base, size_t byte_offset, double value);
int64_t gdblood_sys_slot_read_i64(const void *base, size_t byte_offset);
void gdblood_sys_slot_write_i64(void *base, size_t byte_offset, int64_t value);
uint8_t gdblood_sys_slot_read_u8(const void *base, size_t byte_offset);
void gdblood_sys_slot_write_u8(void *base, size_t byte_offset, uint8_t value);

#ifdef __cplusplus
}
#endif

#endif  // GDBLOOD_SYS_GDEXTENSION_DISPATCH_H_
