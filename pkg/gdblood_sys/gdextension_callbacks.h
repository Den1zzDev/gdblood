// Copyright 2026 gdblood authors.
// Canonical callback ABI declarations shared between gdextension_dispatch.h
// and generated extension C11 callback forwarders (--emit-callbacks).

#ifndef GDBLOOD_SYS_GDEXTENSION_CALLBACKS_H_
#define GDBLOOD_SYS_GDEXTENSION_CALLBACKS_H_

#include <stddef.h>
#include <stdint.h>

// BEGIN GDBLOOD_CALLBACK_ABI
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

extern uint8_t gdblood_sys_init(
    void *get_proc_address,
    void *library,
    void *r_initialization,
    int32_t min_level,
    gdblood_init_level_fn on_init,
    gdblood_deinit_level_fn on_deinit);

extern void gdblood_sys_set_dispatch_callbacks(
    gdblood_create_instance_fn create_cb,
    gdblood_free_instance_fn free_cb,
    gdblood_set_property_fn set_cb,
    gdblood_get_property_fn get_cb,
    gdblood_get_virtual_fn get_virtual_cb,
    gdblood_notification_fn notification_cb,
    gdblood_method_call_fn method_call_cb);

extern void gdblood_sys_set_extended_callbacks(
    gdblood_property_can_revert_fn can_revert_cb,
    gdblood_property_get_revert_fn get_revert_cb,
    gdblood_to_string_fn to_string_cb,
    gdblood_reference_fn reference_cb,
    gdblood_unreference_fn unreference_cb,
    gdblood_method_ptrcall_fn method_ptrcall_cb);

extern void gdblood_sys_set_lifecycle_callbacks(
    gdblood_recreate_instance_fn recreate_cb,
    gdblood_get_property_list_fn get_property_list_cb,
    gdblood_free_property_list_fn free_property_list_cb,
    gdblood_validate_property_fn validate_property_cb,
    gdblood_get_virtual_call_data_fn get_virtual_call_data_cb,
    gdblood_call_virtual_with_data_fn call_virtual_with_data_cb);

extern void gdblood_sys_report_trap(
    const char *context, int32_t code, const char *message);
// END GDBLOOD_CALLBACK_ABI

#endif  // GDBLOOD_SYS_GDEXTENSION_CALLBACKS_H_
