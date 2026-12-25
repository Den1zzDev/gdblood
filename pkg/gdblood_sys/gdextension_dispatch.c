// Copyright 2026 gdblood authors.
// Minimal C11 dispatch layer over Godot 4.8's gdextension_interface.h.

#include "gdextension_dispatch.h"
#include "gdextension_interface.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(__STDC_VERSION__) && __STDC_VERSION__ >= 201112L && !defined(__STDC_NO_THREADS__)
#include <threads.h>
#define GDBLOOD_TLS_MODE 1
#elif defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#define GDBLOOD_TLS_MODE 3
#elif defined(__unix__) || defined(__APPLE__)
#include <pthread.h>
#define GDBLOOD_TLS_MODE 2
#else
#define GDBLOOD_TLS_MODE 0
#endif

#if defined(__GNUC__) || defined(__clang__)
#define GDBLOOD_LIKELY(x) __builtin_expect(!!(x), 1)
#define GDBLOOD_UNLIKELY(x) __builtin_expect(!!(x), 0)
#else
#define GDBLOOD_LIKELY(x) (x)
#define GDBLOOD_UNLIKELY(x) (x)
#endif

// Method hash constants from third_party/godot/4.8-stable/extension_api.json.
#define GDBLOOD_HASH_UTILITY_PRINT 2648703342LL
#define GDBLOOD_HASH_OBJECT_EMIT_SIGNAL 4047867050LL
#define GDBLOOD_HASH_REFCOUNTED_INIT_REF 2240911060LL
#define GDBLOOD_HASH_REFCOUNTED_REFERENCE 2240911060LL
#define GDBLOOD_HASH_REFCOUNTED_UNREFERENCE 2240911060LL
#define GDBLOOD_HASH_REFCOUNTED_GET_REFERENCE_COUNT 3905245786LL
#define GDBLOOD_HASH_CONTAINER_SIZE 3173160232LL
#define GDBLOOD_HASH_CONTAINER_CLEAR 3218959716LL
#define GDBLOOD_HASH_CONTAINER_RESIZE 848867239LL
#define GDBLOOD_HASH_ARRAY_PUSH_BACK 3316032543LL
#define GDBLOOD_HASH_ARRAY_POP_BACK 1321915136LL
#define GDBLOOD_HASH_DICT_HAS 3680194679LL
#define GDBLOOD_HASH_DICT_ERASE 1776646889LL
#define GDBLOOD_HASH_DICT_KEYS 4144163970LL
#define GDBLOOD_HASH_DICT_VALUES 4144163970LL
#define GDBLOOD_HASH_CALLABLE_IS_VALID 3918633141LL
#define GDBLOOD_HASH_CALLABLE_IS_CUSTOM 3918633141LL
#define GDBLOOD_HASH_CALLABLE_GET_OBJECT_ID 3173160232LL
#define GDBLOOD_HASH_CALLABLE_GET_METHOD 1825232092LL
#define GDBLOOD_HASH_CALLABLE_CALL 3643564216LL
#define GDBLOOD_HASH_CALLABLE_CALL_DEFERRED 3286317445LL
#define GDBLOOD_HASH_SIGNAL_IS_NULL 3918633141LL
#define GDBLOOD_HASH_SIGNAL_GET_OBJECT_ID 3173160232LL
#define GDBLOOD_HASH_SIGNAL_GET_NAME 1825232092LL
#define GDBLOOD_HASH_SIGNAL_CONNECT 979702392LL
#define GDBLOOD_HASH_SIGNAL_DISCONNECT 3470848906LL
#define GDBLOOD_HASH_SIGNAL_IS_CONNECTED 4129521963LL

#define GDBLOOD_MAX_STAGED_ARGS 16
#define GDBLOOD_MAX_NAME_BYTES 128
#define GDBLOOD_MB_CACHE_INIT_CAP 1024
#define GDBLOOD_SN_CACHE_INIT_CAP 256
#define GDBLOOD_CACHE_MAX_CAP (1U << 20)
#define GDBLOOD_MAX_SLOTS (1U << 18)
#define GDBLOOD_MAX_RAW_ARG_BYTES 128
#define GDBLOOD_UTF8_STACK_CAP 1024

typedef struct { gdblood_real_t x, y; } gdblood_vec2_t;
typedef struct { gdblood_real_t x, y, z; } gdblood_vec3_t;
typedef struct { gdblood_real_t x, y, z, w; } gdblood_vec4_t;
typedef struct { gdblood_vec2_t position, size; } gdblood_rect2_t;
typedef struct { gdblood_vec2_t x, y, origin; } gdblood_transform2d_t;
typedef struct { gdblood_vec3_t normal; gdblood_real_t d; } gdblood_plane_t;
typedef struct { gdblood_real_t x, y, z, w; } gdblood_quat_t;
typedef struct { gdblood_vec3_t position, size; } gdblood_aabb_t;
typedef struct { gdblood_vec3_t x, y, z; } gdblood_basis_t;
typedef struct { gdblood_basis_t basis; gdblood_vec3_t origin; } gdblood_transform3d_t;
typedef struct { gdblood_vec4_t x, y, z, w; } gdblood_projection_t;
typedef struct { float r, g, b, a; } gdblood_color_t;

// Exact ABI size assertions for both float_64 and double_64 build configs.
_Static_assert(sizeof(void *) == 8, "gdblood requires a 64-bit target (LP64 or LLP64)");
_Static_assert(sizeof(gdblood_string_t) == 8, "String size mismatch");
_Static_assert(sizeof(gdblood_string_name_t) == 8, "StringName size mismatch");
_Static_assert(sizeof(gdblood_node_path_t) == 8, "NodePath size mismatch");
_Static_assert(sizeof(gdblood_array_t) == 8, "Array size mismatch");
_Static_assert(sizeof(gdblood_dictionary_t) == 8, "Dictionary size mismatch");
_Static_assert(sizeof(gdblood_callable_t) == 16, "Callable size mismatch");
_Static_assert(sizeof(gdblood_signal_t) == 16, "Signal size mismatch");
_Static_assert(sizeof(gdblood_packed_array_t) == 16, "Packed*Array size mismatch");
_Static_assert(sizeof(gdblood_color_t) == 16, "Color size mismatch");

#ifdef REAL_T_IS_DOUBLE
_Static_assert(sizeof(gdblood_variant_t) == 40, "Variant size mismatch for double_64 ABI");
_Static_assert(sizeof(gdblood_vec2_t) == 16, "Vector2 size mismatch for double_64 ABI");
_Static_assert(sizeof(gdblood_rect2_t) == 32, "Rect2 size mismatch for double_64 ABI");
_Static_assert(sizeof(gdblood_vec3_t) == 24, "Vector3 size mismatch for double_64 ABI");
_Static_assert(sizeof(gdblood_transform2d_t) == 48, "Transform2D size mismatch for double_64 ABI");
_Static_assert(sizeof(gdblood_vec4_t) == 32, "Vector4 size mismatch for double_64 ABI");
_Static_assert(sizeof(gdblood_plane_t) == 32, "Plane size mismatch for double_64 ABI");
_Static_assert(sizeof(gdblood_quat_t) == 32, "Quaternion size mismatch for double_64 ABI");
_Static_assert(sizeof(gdblood_aabb_t) == 48, "AABB size mismatch for double_64 ABI");
_Static_assert(sizeof(gdblood_basis_t) == 72, "Basis size mismatch for double_64 ABI");
_Static_assert(sizeof(gdblood_transform3d_t) == 96, "Transform3D size mismatch for double_64 ABI");
_Static_assert(sizeof(gdblood_projection_t) == 128, "Projection size mismatch for double_64 ABI");
#else
_Static_assert(sizeof(gdblood_variant_t) == 24, "Variant size mismatch for float_64 ABI");
_Static_assert(sizeof(gdblood_vec2_t) == 8, "Vector2 size mismatch for float_64 ABI");
_Static_assert(sizeof(gdblood_rect2_t) == 16, "Rect2 size mismatch for float_64 ABI");
_Static_assert(sizeof(gdblood_vec3_t) == 12, "Vector3 size mismatch for float_64 ABI");
_Static_assert(sizeof(gdblood_transform2d_t) == 24, "Transform2D size mismatch for float_64 ABI");
_Static_assert(sizeof(gdblood_vec4_t) == 16, "Vector4 size mismatch for float_64 ABI");
_Static_assert(sizeof(gdblood_plane_t) == 16, "Plane size mismatch for float_64 ABI");
_Static_assert(sizeof(gdblood_quat_t) == 16, "Quaternion size mismatch for float_64 ABI");
_Static_assert(sizeof(gdblood_aabb_t) == 24, "AABB size mismatch for float_64 ABI");
_Static_assert(sizeof(gdblood_basis_t) == 36, "Basis size mismatch for float_64 ABI");
_Static_assert(sizeof(gdblood_transform3d_t) == 48, "Transform3D size mismatch for float_64 ABI");
_Static_assert(sizeof(gdblood_projection_t) == 64, "Projection size mismatch for float_64 ABI");
#endif

// Cross-check C header struct sizes, alignments, and every field offsetof
// against pkg/gdblood_sys/gdextension_abi.blood.
_Static_assert(sizeof(GDExtensionCallError) == 12, "GDExtensionCallError size mismatch");
_Static_assert(_Alignof(GDExtensionCallError) == 4, "GDExtensionCallError align mismatch");
_Static_assert(offsetof(GDExtensionCallError, error) == 0, "GDExtensionCallError.error offset");
_Static_assert(offsetof(GDExtensionCallError, argument) == 4, "GDExtensionCallError.argument offset");
_Static_assert(offsetof(GDExtensionCallError, expected) == 8, "GDExtensionCallError.expected offset");

_Static_assert(sizeof(GDExtensionInstanceBindingCallbacks) == 24, "GDExtensionInstanceBindingCallbacks size");
_Static_assert(_Alignof(GDExtensionInstanceBindingCallbacks) == 8, "GDExtensionInstanceBindingCallbacks align");
_Static_assert(offsetof(GDExtensionInstanceBindingCallbacks, create_callback) == 0, "Binding.create offset");
_Static_assert(offsetof(GDExtensionInstanceBindingCallbacks, free_callback) == 8, "Binding.free offset");
_Static_assert(offsetof(GDExtensionInstanceBindingCallbacks, reference_callback) == 16, "Binding.reference offset");

_Static_assert(sizeof(GDExtensionPropertyInfo) == 48, "GDExtensionPropertyInfo size mismatch");
_Static_assert(_Alignof(GDExtensionPropertyInfo) == 8, "GDExtensionPropertyInfo align mismatch");
_Static_assert(offsetof(GDExtensionPropertyInfo, type) == 0, "PropInfo.type offset");
_Static_assert(offsetof(GDExtensionPropertyInfo, name) == 8, "PropInfo.name offset");
_Static_assert(offsetof(GDExtensionPropertyInfo, class_name) == 16, "PropInfo.class_name offset");
_Static_assert(offsetof(GDExtensionPropertyInfo, hint) == 24, "PropInfo.hint offset");
_Static_assert(offsetof(GDExtensionPropertyInfo, hint_string) == 32, "PropInfo.hint_string offset");
_Static_assert(offsetof(GDExtensionPropertyInfo, usage) == 40, "PropInfo.usage offset");

_Static_assert(sizeof(GDExtensionClassCreationInfo6) == 160, "GDExtensionClassCreationInfo6 size");
_Static_assert(_Alignof(GDExtensionClassCreationInfo6) == 8, "GDExtensionClassCreationInfo6 align");
_Static_assert(offsetof(GDExtensionClassCreationInfo6, is_virtual) == 0, "ClassInfo6.is_virtual offset");
_Static_assert(offsetof(GDExtensionClassCreationInfo6, is_abstract) == 1, "ClassInfo6.is_abstract offset");
_Static_assert(offsetof(GDExtensionClassCreationInfo6, is_exposed) == 2, "ClassInfo6.is_exposed offset");
_Static_assert(offsetof(GDExtensionClassCreationInfo6, is_runtime) == 3, "ClassInfo6.is_runtime offset");
_Static_assert(offsetof(GDExtensionClassCreationInfo6, icon_path) == 8, "ClassInfo6.icon_path offset");
_Static_assert(offsetof(GDExtensionClassCreationInfo6, set_func) == 16, "ClassInfo6.set_func offset");
_Static_assert(offsetof(GDExtensionClassCreationInfo6, get_func) == 24, "ClassInfo6.get_func offset");
_Static_assert(offsetof(GDExtensionClassCreationInfo6, get_property_list_func) == 32, "ClassInfo6.get_prop_list");
_Static_assert(offsetof(GDExtensionClassCreationInfo6, free_property_list_func) == 40, "ClassInfo6.free_prop_list");
_Static_assert(offsetof(GDExtensionClassCreationInfo6, property_can_revert_func) == 48, "ClassInfo6.can_revert");
_Static_assert(offsetof(GDExtensionClassCreationInfo6, property_get_revert_func) == 56, "ClassInfo6.get_revert");
_Static_assert(offsetof(GDExtensionClassCreationInfo6, validate_property_func) == 64, "ClassInfo6.validate_prop");
_Static_assert(offsetof(GDExtensionClassCreationInfo6, notification_func) == 72, "ClassInfo6.notification");
_Static_assert(offsetof(GDExtensionClassCreationInfo6, to_string_func) == 80, "ClassInfo6.to_string");
_Static_assert(offsetof(GDExtensionClassCreationInfo6, reference_func) == 88, "ClassInfo6.reference");
_Static_assert(offsetof(GDExtensionClassCreationInfo6, unreference_func) == 96, "ClassInfo6.unreference");
_Static_assert(offsetof(GDExtensionClassCreationInfo6, create_instance_func) == 104, "ClassInfo6.create");
_Static_assert(offsetof(GDExtensionClassCreationInfo6, free_instance_func) == 112, "ClassInfo6.free");
_Static_assert(offsetof(GDExtensionClassCreationInfo6, recreate_instance_func) == 120, "ClassInfo6.recreate");
_Static_assert(offsetof(GDExtensionClassCreationInfo6, get_virtual_func) == 128, "ClassInfo6.get_virtual");
_Static_assert(offsetof(GDExtensionClassCreationInfo6, get_virtual_call_data_func) == 136, "ClassInfo6.get_vcd");
_Static_assert(offsetof(GDExtensionClassCreationInfo6, call_virtual_with_data_func) == 144, "ClassInfo6.call_vcd");
_Static_assert(offsetof(GDExtensionClassCreationInfo6, class_userdata) == 152, "ClassInfo6.userdata");

_Static_assert(sizeof(GDExtensionClassMethodInfo) == 88, "GDExtensionClassMethodInfo size mismatch");
_Static_assert(_Alignof(GDExtensionClassMethodInfo) == 8, "GDExtensionClassMethodInfo align mismatch");
_Static_assert(offsetof(GDExtensionClassMethodInfo, name) == 0, "ClassMethodInfo.name offset");
_Static_assert(offsetof(GDExtensionClassMethodInfo, method_userdata) == 8, "ClassMethodInfo.userdata offset");
_Static_assert(offsetof(GDExtensionClassMethodInfo, call_func) == 16, "ClassMethodInfo.call offset");
_Static_assert(offsetof(GDExtensionClassMethodInfo, ptrcall_func) == 24, "ClassMethodInfo.ptrcall offset");
_Static_assert(offsetof(GDExtensionClassMethodInfo, method_flags) == 32, "ClassMethodInfo.flags offset");
_Static_assert(offsetof(GDExtensionClassMethodInfo, has_return_value) == 36, "ClassMethodInfo.has_ret offset");
_Static_assert(offsetof(GDExtensionClassMethodInfo, return_value_info) == 40, "ClassMethodInfo.ret_info offset");
_Static_assert(offsetof(GDExtensionClassMethodInfo, return_value_metadata) == 48, "ClassMethodInfo.ret_meta offset");
_Static_assert(offsetof(GDExtensionClassMethodInfo, argument_count) == 52, "ClassMethodInfo.arg_count offset");
_Static_assert(offsetof(GDExtensionClassMethodInfo, arguments_info) == 56, "ClassMethodInfo.args_info offset");
_Static_assert(offsetof(GDExtensionClassMethodInfo, arguments_metadata) == 64, "ClassMethodInfo.args_meta offset");
_Static_assert(offsetof(GDExtensionClassMethodInfo, default_argument_count) == 72, "ClassMethodInfo.def_count");
_Static_assert(offsetof(GDExtensionClassMethodInfo, default_arguments) == 80, "ClassMethodInfo.def_args");

_Static_assert(sizeof(GDExtensionMethodInfo) == 96, "GDExtensionMethodInfo size mismatch");
_Static_assert(_Alignof(GDExtensionMethodInfo) == 8, "GDExtensionMethodInfo align mismatch");
_Static_assert(offsetof(GDExtensionMethodInfo, name) == 0, "MethodInfo.name offset");
_Static_assert(offsetof(GDExtensionMethodInfo, return_value) == 8, "MethodInfo.ret offset");
_Static_assert(offsetof(GDExtensionMethodInfo, flags) == 56, "MethodInfo.flags offset");
_Static_assert(offsetof(GDExtensionMethodInfo, id) == 60, "MethodInfo.id offset");
_Static_assert(offsetof(GDExtensionMethodInfo, argument_count) == 64, "MethodInfo.arg_count offset");
_Static_assert(offsetof(GDExtensionMethodInfo, arguments) == 72, "MethodInfo.args offset");
_Static_assert(offsetof(GDExtensionMethodInfo, default_argument_count) == 80, "MethodInfo.def_count offset");
_Static_assert(offsetof(GDExtensionMethodInfo, default_arguments) == 88, "MethodInfo.def_args offset");

_Static_assert(sizeof(GDExtensionInitialization) == 32, "GDExtensionInitialization size mismatch");
_Static_assert(_Alignof(GDExtensionInitialization) == 8, "GDExtensionInitialization align mismatch");
_Static_assert(offsetof(GDExtensionInitialization, minimum_initialization_level) == 0, "Init.min_level offset");
_Static_assert(offsetof(GDExtensionInitialization, userdata) == 8, "Init.userdata offset");
_Static_assert(offsetof(GDExtensionInitialization, initialize) == 16, "Init.initialize offset");
_Static_assert(offsetof(GDExtensionInitialization, deinitialize) == 24, "Init.deinitialize offset");

_Static_assert(sizeof(GDExtensionGodotVersion2) == 56, "GDExtensionGodotVersion2 size mismatch");
_Static_assert(_Alignof(GDExtensionGodotVersion2) == 8, "GDExtensionGodotVersion2 align mismatch");
_Static_assert(offsetof(GDExtensionGodotVersion2, major) == 0, "Ver2.major offset");
_Static_assert(offsetof(GDExtensionGodotVersion2, minor) == 4, "Ver2.minor offset");
_Static_assert(offsetof(GDExtensionGodotVersion2, patch) == 8, "Ver2.patch offset");
_Static_assert(offsetof(GDExtensionGodotVersion2, hex) == 12, "Ver2.hex offset");
_Static_assert(offsetof(GDExtensionGodotVersion2, status) == 16, "Ver2.status offset");
_Static_assert(offsetof(GDExtensionGodotVersion2, build) == 24, "Ver2.build offset");
_Static_assert(offsetof(GDExtensionGodotVersion2, hash) == 32, "Ver2.hash offset");
_Static_assert(offsetof(GDExtensionGodotVersion2, timestamp) == 40, "Ver2.timestamp offset");
_Static_assert(offsetof(GDExtensionGodotVersion2, string) == 48, "Ver2.string offset");

static const uint32_t k_variant_type_sizes[GDEXTENSION_VARIANT_TYPE_VARIANT_MAX] = {
    [GDEXTENSION_VARIANT_TYPE_NIL] = 0,
    [GDEXTENSION_VARIANT_TYPE_BOOL] = sizeof(GDExtensionBool),
    [GDEXTENSION_VARIANT_TYPE_INT] = sizeof(int64_t),
    [GDEXTENSION_VARIANT_TYPE_FLOAT] = sizeof(double),
    [GDEXTENSION_VARIANT_TYPE_STRING] = sizeof(gdblood_string_t),
    [GDEXTENSION_VARIANT_TYPE_VECTOR2] = sizeof(gdblood_vec2_t),
    [GDEXTENSION_VARIANT_TYPE_VECTOR2I] = 8,
    [GDEXTENSION_VARIANT_TYPE_RECT2] = sizeof(gdblood_rect2_t),
    [GDEXTENSION_VARIANT_TYPE_RECT2I] = 16,
    [GDEXTENSION_VARIANT_TYPE_VECTOR3] = sizeof(gdblood_vec3_t),
    [GDEXTENSION_VARIANT_TYPE_VECTOR3I] = 12,
    [GDEXTENSION_VARIANT_TYPE_TRANSFORM2D] = sizeof(gdblood_transform2d_t),
    [GDEXTENSION_VARIANT_TYPE_VECTOR4] = sizeof(gdblood_vec4_t),
    [GDEXTENSION_VARIANT_TYPE_VECTOR4I] = 16,
    [GDEXTENSION_VARIANT_TYPE_PLANE] = sizeof(gdblood_plane_t),
    [GDEXTENSION_VARIANT_TYPE_QUATERNION] = sizeof(gdblood_quat_t),
    [GDEXTENSION_VARIANT_TYPE_AABB] = sizeof(gdblood_aabb_t),
    [GDEXTENSION_VARIANT_TYPE_BASIS] = sizeof(gdblood_basis_t),
    [GDEXTENSION_VARIANT_TYPE_TRANSFORM3D] = sizeof(gdblood_transform3d_t),
    [GDEXTENSION_VARIANT_TYPE_PROJECTION] = sizeof(gdblood_projection_t),
    [GDEXTENSION_VARIANT_TYPE_COLOR] = sizeof(gdblood_color_t),
    [GDEXTENSION_VARIANT_TYPE_STRING_NAME] = sizeof(gdblood_string_name_t),
    [GDEXTENSION_VARIANT_TYPE_NODE_PATH] = sizeof(gdblood_node_path_t),
    [GDEXTENSION_VARIANT_TYPE_RID] = sizeof(uint64_t),
    [GDEXTENSION_VARIANT_TYPE_OBJECT] = sizeof(void *),
    [GDEXTENSION_VARIANT_TYPE_CALLABLE] = sizeof(gdblood_callable_t),
    [GDEXTENSION_VARIANT_TYPE_SIGNAL] = sizeof(gdblood_signal_t),
    [GDEXTENSION_VARIANT_TYPE_DICTIONARY] = sizeof(gdblood_dictionary_t),
    [GDEXTENSION_VARIANT_TYPE_ARRAY] = sizeof(gdblood_array_t),
    [GDEXTENSION_VARIANT_TYPE_PACKED_BYTE_ARRAY] = sizeof(gdblood_packed_array_t),
    [GDEXTENSION_VARIANT_TYPE_PACKED_INT32_ARRAY] = sizeof(gdblood_packed_array_t),
    [GDEXTENSION_VARIANT_TYPE_PACKED_INT64_ARRAY] = sizeof(gdblood_packed_array_t),
    [GDEXTENSION_VARIANT_TYPE_PACKED_FLOAT32_ARRAY] = sizeof(gdblood_packed_array_t),
    [GDEXTENSION_VARIANT_TYPE_PACKED_FLOAT64_ARRAY] = sizeof(gdblood_packed_array_t),
    [GDEXTENSION_VARIANT_TYPE_PACKED_STRING_ARRAY] = sizeof(gdblood_packed_array_t),
    [GDEXTENSION_VARIANT_TYPE_PACKED_VECTOR2_ARRAY] = sizeof(gdblood_packed_array_t),
    [GDEXTENSION_VARIANT_TYPE_PACKED_VECTOR3_ARRAY] = sizeof(gdblood_packed_array_t),
    [GDEXTENSION_VARIANT_TYPE_PACKED_COLOR_ARRAY] = sizeof(gdblood_packed_array_t),
    [GDEXTENSION_VARIANT_TYPE_PACKED_VECTOR4_ARRAY] = sizeof(gdblood_packed_array_t),
};

typedef uint8_t *(*gdblood_packed_idx_fn)(GDExtensionTypePtr, GDExtensionInt);
typedef const uint8_t *(*gdblood_packed_idx_const_fn)(GDExtensionConstTypePtr, GDExtensionInt);

typedef struct {
    GDExtensionInterfaceGetProcAddress get_proc_address;
    GDExtensionClassLibraryPtr library;

    // Core required procs.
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

    // Extended optional procs (null-guarded in wrappers).
    GDExtensionInterfaceClassdbGetClassTag classdb_get_class_tag;
    GDExtensionInterfaceObjectCastTo object_cast_to;
    GDExtensionInterfaceObjectGetInstanceId object_get_instance_id;
    GDExtensionInterfaceObjectGetInstanceFromId object_get_instance_from_id;
    GDExtensionInterfaceObjectGetClassName object_get_class_name;
    GDExtensionInterfaceObjectGetInstanceBinding object_get_instance_binding;
    GDExtensionInterfaceObjectSetInstanceBinding object_set_instance_binding;
    GDExtensionInterfaceObjectFreeInstanceBinding object_free_instance_binding;
    GDExtensionInterfaceRefGetObject ref_get_object;
    GDExtensionInterfaceRefSetObject ref_set_object;
    GDExtensionInterfaceEditorAddPlugin editor_add_plugin;
    GDExtensionInterfaceEditorRemovePlugin editor_remove_plugin;

    GDExtensionInterfaceVariantGetPtrConstructor variant_get_ptr_constructor;
    GDExtensionInterfaceVariantGetPtrBuiltinMethod variant_get_ptr_builtin_method;
    GDExtensionInterfaceVariantGetPtrOperatorEvaluator variant_get_ptr_operator_evaluator;
    GDExtensionInterfaceVariantConstruct variant_construct;
    GDExtensionInterfaceVariantCall variant_call;
    GDExtensionInterfaceVariantCallStatic variant_call_static;
    GDExtensionInterfaceVariantEvaluate variant_evaluate;
    GDExtensionInterfaceVariantHash variant_hash;
    GDExtensionInterfaceVariantBooleanize variant_booleanize;
    GDExtensionInterfaceVariantDuplicate variant_duplicate;
    GDExtensionInterfaceVariantStringify variant_stringify;
    GDExtensionInterfaceVariantGetTypeName variant_get_type_name;
    GDExtensionInterfaceVariantCanConvert variant_can_convert;
    GDExtensionInterfaceVariantCanConvertStrict variant_can_convert_strict;
    GDExtensionInterfaceStringNameNewWithLatin1Chars string_name_new_latin1;

    GDExtensionInterfaceArrayOperatorIndex array_operator_index;
    GDExtensionInterfaceArrayOperatorIndexConst array_operator_index_const;
    GDExtensionInterfaceArrayRef array_ref;
    GDExtensionInterfaceArraySetTyped array_set_typed;
    GDExtensionInterfaceDictionaryOperatorIndex dictionary_operator_index;
    GDExtensionInterfaceDictionaryOperatorIndexConst dictionary_operator_index_const;
    GDExtensionInterfaceDictionarySetTyped dictionary_set_typed;

    GDExtensionInterfaceCallableCustomCreate2 callable_custom_create2;
    GDExtensionInterfaceCallableCustomGetUserData callable_custom_get_userdata;

    gdblood_packed_idx_fn packed_idx[10];
    gdblood_packed_idx_const_fn packed_idx_const[10];

    // Cached destructors, default/copy constructors, and variant converters for all 39 types.
    GDExtensionPtrDestructor destroy_type[GDEXTENSION_VARIANT_TYPE_VARIANT_MAX];
    GDExtensionPtrConstructor ctor_default[GDEXTENSION_VARIANT_TYPE_VARIANT_MAX];
    GDExtensionPtrConstructor ctor_copy[GDEXTENSION_VARIANT_TYPE_VARIANT_MAX];
    GDExtensionVariantFromTypeConstructorFunc from_type[GDEXTENSION_VARIANT_TYPE_VARIANT_MAX];
    GDExtensionTypeFromVariantConstructorFunc to_type[GDEXTENSION_VARIANT_TYPE_VARIANT_MAX];

    // Cached common binds and builtin container methods.
    GDExtensionPtrUtilityFunction utility_print;
    GDExtensionMethodBindPtr mb_object_emit_signal;
    GDExtensionMethodBindPtr mb_ref_init_ref;
    GDExtensionMethodBindPtr mb_ref_reference;
    GDExtensionMethodBindPtr mb_ref_unreference;
    GDExtensionMethodBindPtr mb_ref_get_count;
    GDExtensionPtrBuiltInMethod bm_container_size[GDEXTENSION_VARIANT_TYPE_VARIANT_MAX];
    GDExtensionPtrBuiltInMethod bm_container_clear[GDEXTENSION_VARIANT_TYPE_VARIANT_MAX];
    GDExtensionPtrBuiltInMethod bm_container_resize[GDEXTENSION_VARIANT_TYPE_VARIANT_MAX];
    GDExtensionPtrBuiltInMethod bm_array_push_back;
    GDExtensionPtrBuiltInMethod bm_array_pop_back;
    GDExtensionPtrBuiltInMethod bm_dict_has;
    GDExtensionPtrBuiltInMethod bm_dict_erase;
    GDExtensionPtrBuiltInMethod bm_dict_keys;
    GDExtensionPtrBuiltInMethod bm_dict_values;
    GDExtensionPtrConstructor ctor_callable_obj_sn;
    GDExtensionPtrBuiltInMethod bm_callable_is_valid;
    GDExtensionPtrBuiltInMethod bm_callable_is_custom;
    GDExtensionPtrBuiltInMethod bm_callable_get_object_id;
    GDExtensionPtrBuiltInMethod bm_callable_get_method;
    GDExtensionPtrBuiltInMethod bm_callable_call;
    GDExtensionPtrBuiltInMethod bm_callable_call_deferred;
    GDExtensionPtrConstructor ctor_signal_obj_sn;
    GDExtensionPtrBuiltInMethod bm_signal_is_null;
    GDExtensionPtrBuiltInMethod bm_signal_get_object_id;
    GDExtensionPtrBuiltInMethod bm_signal_get_name;
    GDExtensionPtrBuiltInMethod bm_signal_connect;
    GDExtensionPtrBuiltInMethod bm_signal_disconnect;
    GDExtensionPtrBuiltInMethod bm_signal_is_connected;

    // Blood lifecycle & dispatch callbacks.
    gdblood_init_level_fn on_init;
    gdblood_deinit_level_fn on_deinit;
    gdblood_create_instance_fn create_cb;
    gdblood_free_instance_fn free_cb;
    gdblood_recreate_instance_fn recreate_cb;
    gdblood_set_property_fn set_cb;
    gdblood_get_property_fn get_cb;
    gdblood_property_can_revert_fn can_revert_cb;
    gdblood_property_get_revert_fn get_revert_cb;
    gdblood_get_property_list_fn get_property_list_cb;
    gdblood_free_property_list_fn free_property_list_cb;
    gdblood_validate_property_fn validate_property_cb;
    gdblood_get_virtual_fn get_virtual_cb;
    gdblood_get_virtual_call_data_fn get_virtual_call_data_cb;
    gdblood_call_virtual_with_data_fn call_virtual_with_data_cb;
    gdblood_notification_fn notification_cb;
    gdblood_to_string_fn to_string_cb;
    gdblood_reference_fn reference_cb;
    gdblood_unreference_fn unreference_cb;
    gdblood_method_call_fn method_call_cb;
    gdblood_method_ptrcall_fn method_ptrcall_cb;

    GDExtensionGodotVersion2 version;
    uint64_t epoch;
} gdblood_runtime_t;

static gdblood_runtime_t g_rt;

// Dynamic open-addressed hash table entries.
typedef struct {
    uint8_t occupied;
    uint64_t key_hash;
    char class_name[GDBLOOD_MAX_NAME_BYTES];
    size_t class_len;
    char method_name[GDBLOOD_MAX_NAME_BYTES];
    size_t method_len;
    int64_t hash;
    void *method_bind;
} gdblood_mb_cache_entry_t;

typedef struct {
    uint8_t occupied;
    uint64_t key_hash;
    char text[GDBLOOD_MAX_NAME_BYTES];
    size_t len;
    gdblood_string_name_t sn;
} gdblood_sn_cache_entry_t;

// Staging state structures.
typedef struct {
    char name[GDBLOOD_MAX_NAME_BYTES];
    size_t name_len;
    char class_name[GDBLOOD_MAX_NAME_BYTES];
    size_t class_len;
    char hint_string[GDBLOOD_MAX_NAME_BYTES];
    size_t hint_len;
    int32_t variant_type;
    int32_t metadata;
    uint32_t hint;
    uint32_t usage;
} gdblood_staged_arg_t;

typedef struct {
    char class_name[GDBLOOD_MAX_NAME_BYTES];
    size_t class_len;
    char member_name[GDBLOOD_MAX_NAME_BYTES];
    size_t member_len;
    char return_class_name[GDBLOOD_MAX_NAME_BYTES];
    size_t return_class_len;
    int64_t tag;
    uint32_t flags;
    uint8_t has_return;
    int32_t return_variant_type;
    int32_t return_metadata;
    uint32_t arg_count;
    uint32_t default_arg_count;
    uint8_t overflowed;
    gdblood_staged_arg_t args[GDBLOOD_MAX_STAGED_ARGS];
    gdblood_variant_t default_args[GDBLOOD_MAX_STAGED_ARGS];
} gdblood_spec_stage_t;

typedef struct {
    void *object_ptr;
    void *method_bind;
    char signal_name[GDBLOOD_MAX_NAME_BYTES];
    size_t signal_len;
    int64_t arg_count;
    uint8_t overflowed;
    gdblood_variant_t args[GDBLOOD_MAX_STAGED_ARGS];
} gdblood_var_stage_t;

typedef enum {
    GDBLOOD_CALL_METHOD = 0,
    GDBLOOD_CALL_UTILITY = 1,
    GDBLOOD_CALL_BUILTIN = 2,
} gdblood_call_kind_t;

typedef enum {
    GDBLOOD_PTARG_BOOL = 1,
    GDBLOOD_PTARG_I64 = 2,
    GDBLOOD_PTARG_F64 = 3,
    GDBLOOD_PTARG_VEC2 = 4,
    GDBLOOD_PTARG_VEC3 = 5,
    GDBLOOD_PTARG_COLOR = 6,
    GDBLOOD_PTARG_RID = 7,
    GDBLOOD_PTARG_OBJ = 8,
    GDBLOOD_PTARG_STRING = 9,
    GDBLOOD_PTARG_STRING_NAME = 10,
    GDBLOOD_PTARG_NODE_PATH = 11,
    GDBLOOD_PTARG_VARIANT = 12,
    GDBLOOD_PTARG_BYTES = 13,
} gdblood_ptarg_kind_t;

typedef struct {
    gdblood_ptarg_kind_t kind;
    int32_t variant_type;
    uint8_t owns_destructor;
    union {
        GDExtensionBool b;
        int64_t i64;
        double f64;
        uint64_t rid;
        gdblood_vec2_t v2;
        gdblood_vec3_t v3;
        gdblood_color_t col;
        void *obj;
        gdblood_string_t str;
        gdblood_string_name_t sn;
        gdblood_node_path_t np;
        gdblood_variant_t var;
        _Alignas(8) uint8_t raw[GDBLOOD_MAX_RAW_ARG_BYTES];
    } data;
} gdblood_ptarg_t;

typedef struct {
    gdblood_call_kind_t kind;
    void *target_fn;
    void *object_ptr;
    _Alignas(8) uint8_t self_raw[GDBLOOD_MAX_RAW_ARG_BYTES];
    uint8_t self_owns_copy;
    int32_t self_variant_type;
    int64_t arg_count;
    uint8_t overflowed;
    gdblood_ptarg_t args[GDBLOOD_MAX_STAGED_ARGS];
} gdblood_ptrcall_stage_t;

typedef struct {
    GDExtensionPropertyInfo *infos;
    gdblood_string_name_t *names;
    gdblood_string_name_t *class_names;
    gdblood_string_t *hint_strings;
    uint32_t count;
    uint32_t cap;
} gdblood_prop_list_t;

#define GDBLOOD_RECENT_NAME_SLOTS 32
#define GDBLOOD_RECENT_NAME_MASK (GDBLOOD_RECENT_NAME_SLOTS - 1u)
#define GDBLOOD_RECENT_NAME_TEXT_CAP 48

typedef struct {
    uint64_t raw_bits;
    uint16_t len;
    uint8_t occupied;
    uint8_t pad;
    uint8_t text[GDBLOOD_RECENT_NAME_TEXT_CAP];
} gdblood_recent_name_t;

typedef struct {
    uint64_t epoch;

    // Growable open-addressed hash tables (power-of-2 capacities).
    gdblood_mb_cache_entry_t *mb_entries;
    uint64_t mb_cap;
    uint64_t mb_count;
    uint64_t mb_hits;
    uint64_t mb_slot_hits;

    gdblood_sn_cache_entry_t *sn_entries;
    uint64_t sn_cap;
    uint64_t sn_count;

    // Dense O(1) slot caches.
    void **mb_slots;
    uint32_t mb_slots_cap;
    void **class_tag_slots;
    uint32_t class_tag_slots_cap;
    GDExtensionPtrUtilityFunction *util_slots;
    uint32_t util_slots_cap;
    GDExtensionPtrBuiltInMethod *builtin_slots;
    uint32_t builtin_slots_cap;

    // Staging buffers.
    gdblood_spec_stage_t method_stage;
    gdblood_spec_stage_t signal_stage;
    gdblood_var_stage_t emit_stage;
    gdblood_var_stage_t varcall_stage;
    gdblood_ptrcall_stage_t ptrcall_stage;
    gdblood_prop_list_t prop_list;

    // Direct-mapped O(1) recent-name caches for hot property/name equality & StringName lookups.
    gdblood_recent_name_t recent_by_raw[GDBLOOD_RECENT_NAME_SLOTS];
    gdblood_recent_name_t recent_by_text[GDBLOOD_RECENT_NAME_SLOTS];

    // Return / diagnostic buffers.
    float last_f32[4];
    double last_f64[4];
    uint8_t *last_utf8_heap;
    uint8_t last_utf8_stack[GDBLOOD_UTF8_STACK_CAP];
    size_t last_utf8_len;
    uint8_t last_ptrcall_ok;
    int32_t pending_err_arg;
    int32_t pending_err_expected;
} gdblood_tls_state_t;

static GDBLOOD_THREAD_LOCAL gdblood_tls_state_t *g_tls;
#if GDBLOOD_TLS_MODE == 1
static once_flag g_tss_once = ONCE_FLAG_INIT;
static tss_t g_tss_key;
static uint8_t g_tss_ready;
#elif GDBLOOD_TLS_MODE == 2
static pthread_once_t g_tss_once = PTHREAD_ONCE_INIT;
static pthread_key_t g_tss_key;
static uint8_t g_tss_ready;
#elif GDBLOOD_TLS_MODE == 3
static INIT_ONCE g_tss_once = INIT_ONCE_STATIC_INIT;
static DWORD g_fls_index = FLS_OUT_OF_INDEXES;
static uint8_t g_tss_ready;
#endif

static inline void gdblood_destroy_variant_local(gdblood_variant_t *v) {
    if (GDBLOOD_LIKELY(g_rt.variant_destroy != NULL)) {
        g_rt.variant_destroy(v);
    }
}

static inline void gdblood_destroy_string_local(gdblood_string_t *s) {
    GDExtensionPtrDestructor d = g_rt.destroy_type[GDEXTENSION_VARIANT_TYPE_STRING];
    if (GDBLOOD_LIKELY(d != NULL)) {
        d(s);
    }
}

static inline void gdblood_destroy_string_name_local(gdblood_string_name_t *sn) {
    GDExtensionPtrDestructor d = g_rt.destroy_type[GDEXTENSION_VARIANT_TYPE_STRING_NAME];
    if (GDBLOOD_LIKELY(d != NULL)) {
        d(sn);
    }
}

static void gdblood_destroy_variant_safe(gdblood_variant_t *v) {
    if (g_rt.variant_destroy && v) {
        g_rt.variant_destroy(v);
    }
    if (v) {
        memset(v, 0, sizeof(*v));
    }
}

static void gdblood_destroy_type_safe(int32_t vt, void *ptr) {
    if (ptr && vt > 0 && vt < GDEXTENSION_VARIANT_TYPE_VARIANT_MAX) {
        if (g_rt.destroy_type[vt]) {
            g_rt.destroy_type[vt](ptr);
        }
        uint32_t sz = k_variant_type_sizes[vt];
        if (sz > 0) {
            memset(ptr, 0, sz);
        }
    }
}

static void gdblood_destroy_string_safe(gdblood_string_t *s) {
    gdblood_destroy_type_safe(GDEXTENSION_VARIANT_TYPE_STRING, s);
}

static void gdblood_destroy_string_name_safe(gdblood_string_name_t *sn) {
    gdblood_destroy_type_safe(GDEXTENSION_VARIANT_TYPE_STRING_NAME, sn);
}

static void gdblood_clear_spec_stage(gdblood_spec_stage_t *stage) {
    for (uint32_t i = 0; i < stage->default_arg_count; ++i) {
        gdblood_destroy_variant_safe(&stage->default_args[i]);
    }
    stage->class_len = 0;
    stage->member_len = 0;
    stage->return_class_len = 0;
    stage->tag = 0;
    stage->flags = 0;
    stage->has_return = 0;
    stage->return_variant_type = 0;
    stage->return_metadata = 0;
    stage->arg_count = 0;
    stage->default_arg_count = 0;
    stage->overflowed = 0;
}

static void gdblood_clear_var_stage(gdblood_var_stage_t *stage) {
    for (int64_t i = 0; i < stage->arg_count; ++i) {
        gdblood_destroy_variant_safe(&stage->args[i]);
    }
    stage->object_ptr = NULL;
    stage->method_bind = NULL;
    stage->signal_len = 0;
    stage->arg_count = 0;
    stage->overflowed = 0;
}

static void gdblood_clear_ptrcall_stage(gdblood_ptrcall_stage_t *stage) {
    if (stage->self_owns_copy) {
        gdblood_destroy_type_safe(stage->self_variant_type, stage->self_raw);
    }
    for (int64_t i = 0; i < stage->arg_count; ++i) {
        gdblood_ptarg_t *arg = &stage->args[i];
        switch (arg->kind) {
            case GDBLOOD_PTARG_STRING:
                gdblood_destroy_string_safe(&arg->data.str);
                break;
            case GDBLOOD_PTARG_STRING_NAME:
                gdblood_destroy_string_name_safe(&arg->data.sn);
                break;
            case GDBLOOD_PTARG_NODE_PATH:
                gdblood_destroy_type_safe(GDEXTENSION_VARIANT_TYPE_NODE_PATH, &arg->data.np);
                break;
            case GDBLOOD_PTARG_VARIANT:
                gdblood_destroy_variant_safe(&arg->data.var);
                break;
            case GDBLOOD_PTARG_BYTES:
                if (arg->owns_destructor) {
                    gdblood_destroy_type_safe(arg->variant_type, arg->data.raw);
                }
                break;
            default:
                break;
        }
    }
    stage->self_owns_copy = 0;
    stage->self_variant_type = 0;
    stage->arg_count = 0;
    stage->overflowed = 0;
    stage->kind = GDBLOOD_CALL_METHOD;
    stage->target_fn = NULL;
    stage->object_ptr = NULL;
}

static void gdblood_clear_prop_list(gdblood_prop_list_t *pl, uint8_t destroy_strings) {
    if (destroy_strings) {
        for (uint32_t i = 0; i < pl->count; ++i) {
            gdblood_destroy_string_name_safe(&pl->names[i]);
            gdblood_destroy_string_name_safe(&pl->class_names[i]);
            gdblood_destroy_string_safe(&pl->hint_strings[i]);
        }
    }
    pl->count = 0;
}

static void gdblood_free_prop_list_buffers(gdblood_prop_list_t *pl, uint8_t destroy_strings) {
    gdblood_clear_prop_list(pl, destroy_strings);
    free(pl->infos);
    free(pl->names);
    free(pl->class_names);
    free(pl->hint_strings);
    memset(pl, 0, sizeof(*pl));
}

static void gdblood_release_tls_contents(gdblood_tls_state_t *tls) {
    uint8_t epoch_alive = (tls->epoch == g_rt.epoch && g_rt.epoch != 0);
    if (epoch_alive) {
        gdblood_clear_spec_stage(&tls->method_stage);
        gdblood_clear_spec_stage(&tls->signal_stage);
        gdblood_clear_var_stage(&tls->emit_stage);
        gdblood_clear_var_stage(&tls->varcall_stage);
        gdblood_clear_ptrcall_stage(&tls->ptrcall_stage);
        if (tls->sn_entries) {
            for (uint64_t i = 0; i < tls->sn_cap; ++i) {
                if (tls->sn_entries[i].occupied) {
                    gdblood_destroy_string_name_safe(&tls->sn_entries[i].sn);
                }
            }
        }
    }
    gdblood_free_prop_list_buffers(&tls->prop_list, epoch_alive);
    free(tls->mb_entries);
    free(tls->sn_entries);
    free(tls->mb_slots);
    free(tls->class_tag_slots);
    free(tls->util_slots);
    free(tls->builtin_slots);
    free(tls->last_utf8_heap);
    memset(tls, 0, sizeof(*tls));
}

static void gdblood_tls_destructor(void *ptr) {
    gdblood_tls_state_t *tls = (gdblood_tls_state_t *)ptr;
    if (!tls) {
        return;
    }
    if (g_tls == tls) {
        g_tls = NULL;
    }
    gdblood_release_tls_contents(tls);
    free(tls);
}

#if GDBLOOD_TLS_MODE == 1
static void gdblood_init_tss_key(void) {
    if (tss_create(&g_tss_key, gdblood_tls_destructor) == thrd_success) {
        g_tss_ready = 1;
    }
}
#elif GDBLOOD_TLS_MODE == 2
static void gdblood_init_tss_key(void) {
    if (pthread_key_create(&g_tss_key, gdblood_tls_destructor) == 0) {
        g_tss_ready = 1;
    }
}
#elif GDBLOOD_TLS_MODE == 3
static void WINAPI gdblood_fls_destructor(void *ptr) {
    gdblood_tls_destructor(ptr);
}
static BOOL CALLBACK gdblood_init_fls_key(PINIT_ONCE once, PVOID param, PVOID *ctx) {
    (void)once; (void)param; (void)ctx;
    DWORD idx = FlsAlloc(gdblood_fls_destructor);
    if (idx != FLS_OUT_OF_INDEXES) {
        g_fls_index = idx;
        g_tss_ready = 1;
    }
    return TRUE;
}
#endif

uint8_t gdblood_sys_tls_cleanup_mode(void) {
    return (uint8_t)GDBLOOD_TLS_MODE;
}

static gdblood_tls_state_t *gdblood_get_tls(void) {
    gdblood_tls_state_t *tls = g_tls;
    if (GDBLOOD_LIKELY(tls != NULL && tls->epoch == g_rt.epoch)) {
        return tls;
    }
    if (!tls) {
        tls = (gdblood_tls_state_t *)calloc(1, sizeof(*tls));
        if (!tls) {
            return NULL;
        }
        g_tls = tls;
#if GDBLOOD_TLS_MODE == 1
        call_once(&g_tss_once, gdblood_init_tss_key);
        if (g_tss_ready) {
            tss_set(g_tss_key, tls);
        }
#elif GDBLOOD_TLS_MODE == 2
        pthread_once(&g_tss_once, gdblood_init_tss_key);
        if (g_tss_ready) {
            pthread_setspecific(g_tss_key, tls);
        }
#elif GDBLOOD_TLS_MODE == 3
        InitOnceExecuteOnce(&g_tss_once, gdblood_init_fls_key, NULL, NULL);
        if (g_tss_ready) {
            FlsSetValue(g_fls_index, tls);
        }
#endif
    } else {
        gdblood_release_tls_contents(tls);
    }
    tls->epoch = g_rt.epoch;
    return tls;
}

static void gdblood_load_symbol(void **slot, const char *name) {
    *slot = (void *)g_rt.get_proc_address(name);
}

static uint64_t gdblood_hash_bytes(const uint8_t *bytes, size_t len, uint64_t seed) {
    // Fast 64-bit chunk hash (FNV-style avalanche, no allocation, alignment-safe).
    uint64_t h = seed ^ (1469598103934665603ULL + ((uint64_t)len * 0x9e3779b97f4a7c15ULL));
    size_t i = 0;
    if (bytes) {
        while (i + 8 <= len) {
            uint64_t k;
            memcpy(&k, bytes + i, sizeof(k));
            k ^= k >> 33;
            k *= 0xff51afd7ed558ccdULL;
            k ^= k >> 33;
            h ^= k;
            h *= 0x9e3779b97f4a7c15ULL;
            h ^= h >> 29;
            i += 8;
        }
    }
    uint64_t tail = 0;
    for (size_t j = 0; i + j < len; ++j) {
        tail |= ((uint64_t)(bytes ? bytes[i + j] : 0)) << (j * 8);
    }
    h ^= tail;
    h *= 0x9e3779b97f4a7c15ULL;
    h ^= h >> 32;
    return h;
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

static void gdblood_report_internal_error(const char *msg, const char *func) {
    if (g_rt.print_error) {
        g_rt.print_error(msg, func, "gdextension_dispatch.c", 0, 0);
    }
}

static size_t gdblood_copy_bounded(
    char *dst, size_t dst_cap, const uint8_t *src, size_t len, uint8_t *overflowed) {
    if (len >= dst_cap) {
        if (overflowed) {
            *overflowed = 1;
        }
        size_t n = dst_cap - 1;
        if (n > 0 && src != NULL) {
            memcpy(dst, src, n);
        }
        dst[n] = '\0';
        return n;
    }
    if (len > 0 && src != NULL) {
        memcpy(dst, src, len);
    }
    dst[len] = '\0';
    return len;
}

static int gdblood_ensure_ptr_slots(void ***slots_ptr, uint32_t *cap_ptr, uint32_t slot) {
    if (slot >= GDBLOOD_MAX_SLOTS) {
        return 0;
    }
    if (GDBLOOD_LIKELY(slot < *cap_ptr)) {
        return 1;
    }
    uint32_t next_cap = *cap_ptr ? *cap_ptr : 256;
    while (next_cap <= slot) {
        if (next_cap > GDBLOOD_MAX_SLOTS / 2) {
            next_cap = GDBLOOD_MAX_SLOTS;
            break;
        }
        next_cap *= 2;
    }
    void **grown = (void **)realloc(*slots_ptr, (size_t)next_cap * sizeof(void *));
    if (!grown) {
        return 0;
    }
    memset(grown + *cap_ptr, 0, (size_t)(next_cap - *cap_ptr) * sizeof(void *));
    *slots_ptr = grown;
    *cap_ptr = next_cap;
    return 1;
}

static int gdblood_mb_cache_grow(gdblood_tls_state_t *tls, uint64_t next_cap) {
    if (next_cap > GDBLOOD_CACHE_MAX_CAP) {
        return 0;
    }
    gdblood_mb_cache_entry_t *entries =
        (gdblood_mb_cache_entry_t *)calloc((size_t)next_cap, sizeof(*entries));
    if (!entries) {
        return 0;
    }
    uint64_t mask = next_cap - 1;
    for (uint64_t i = 0; i < tls->mb_cap; ++i) {
        if (!tls->mb_entries[i].occupied) {
            continue;
        }
        uint64_t idx = tls->mb_entries[i].key_hash & mask;
        while (entries[idx].occupied) {
            idx = (idx + 1) & mask;
        }
        entries[idx] = tls->mb_entries[i];
    }
    free(tls->mb_entries);
    tls->mb_entries = entries;
    tls->mb_cap = next_cap;
    return 1;
}

static int gdblood_sn_cache_grow(gdblood_tls_state_t *tls, uint64_t next_cap) {
    if (next_cap > GDBLOOD_CACHE_MAX_CAP) {
        return 0;
    }
    gdblood_sn_cache_entry_t *entries =
        (gdblood_sn_cache_entry_t *)calloc((size_t)next_cap, sizeof(*entries));
    if (!entries) {
        return 0;
    }
    uint64_t mask = next_cap - 1;
    for (uint64_t i = 0; i < tls->sn_cap; ++i) {
        if (!tls->sn_entries[i].occupied) {
            continue;
        }
        uint64_t idx = tls->sn_entries[i].key_hash & mask;
        while (entries[idx].occupied) {
            idx = (idx + 1) & mask;
        }
        entries[idx] = tls->sn_entries[i];
    }
    free(tls->sn_entries);
    tls->sn_entries = entries;
    tls->sn_cap = next_cap;
    return 1;
}

static const gdblood_string_name_t *gdblood_intern_string_name(const uint8_t *utf8, size_t len) {
    if (len >= GDBLOOD_MAX_NAME_BYTES || !g_rt.string_name_new_utf8) {
        return NULL;
    }
    gdblood_tls_state_t *tls = gdblood_get_tls();
    if (!tls) {
        return NULL;
    }
    if (GDBLOOD_UNLIKELY(tls->sn_cap == 0)) {
        if (!gdblood_sn_cache_grow(tls, GDBLOOD_SN_CACHE_INIT_CAP)) {
            return NULL;
        }
    } else if (GDBLOOD_UNLIKELY((tls->sn_count + 1) * 10 >= tls->sn_cap * 7)) {
        gdblood_sn_cache_grow(tls, tls->sn_cap * 2);
    }
    uint64_t kh = gdblood_hash_bytes(utf8 ? utf8 : (const uint8_t *)"", len, 0);
    uint64_t mask = tls->sn_cap - 1;
    uint64_t idx = kh & mask;
    for (uint64_t probe = 0; probe < tls->sn_cap; ++probe) {
        gdblood_sn_cache_entry_t *e = &tls->sn_entries[(idx + probe) & mask];
        if (!e->occupied) {
            e->occupied = 1;
            e->key_hash = kh;
            e->len = len;
            if (len > 0 && utf8) {
                memcpy(e->text, utf8, len);
            }
            e->text[len] = '\0';
            g_rt.string_name_new_utf8(&e->sn, e->text, (GDExtensionInt)len);
            tls->sn_count++;
            return &e->sn;
        }
        if (e->key_hash == kh && e->len == len && (len == 0 || memcmp(e->text, utf8, len) == 0)) {
            return &e->sn;
        }
    }
    return NULL;
}

static int64_t gdblood_capture_godot_string_utf8(const void *string_ptr) {
    gdblood_tls_state_t *tls = gdblood_get_tls();
    if (!tls) {
        return 0;
    }
    free(tls->last_utf8_heap);
    tls->last_utf8_heap = NULL;
    tls->last_utf8_len = 0;
    if (!string_ptr || !g_rt.string_to_utf8) {
        return 0;
    }
    int64_t len = (int64_t)g_rt.string_to_utf8(string_ptr, NULL, 0);
    if (len <= 0) {
        return 0;
    }
    size_t ulen = (size_t)len;
    uint8_t *dst = tls->last_utf8_stack;
    if (ulen > sizeof(tls->last_utf8_stack)) {
        dst = (uint8_t *)malloc(ulen);
        if (!dst) {
            return 0;
        }
        tls->last_utf8_heap = dst;
    }
    g_rt.string_to_utf8(string_ptr, (char *)dst, (GDExtensionInt)ulen);
    tls->last_utf8_len = ulen;
    return len;
}

static int64_t gdblood_capture_string_name_utf8(const void *sn_ptr) {
    if (!sn_ptr || !g_rt.from_type[GDEXTENSION_VARIANT_TYPE_STRING_NAME] ||
        !g_rt.to_type[GDEXTENSION_VARIANT_TYPE_STRING]) {
        return gdblood_capture_godot_string_utf8(NULL);
    }
    gdblood_variant_t var = {{0}};
    gdblood_string_t str = {{0}};
    g_rt.from_type[GDEXTENSION_VARIANT_TYPE_STRING_NAME](&var, (GDExtensionTypePtr)sn_ptr);
    g_rt.to_type[GDEXTENSION_VARIANT_TYPE_STRING](&str, &var);
    int64_t len = gdblood_capture_godot_string_utf8(&str);
    gdblood_destroy_string_safe(&str);
    gdblood_destroy_variant_safe(&var);
    return len;
}

static int gdblood_packed_slot(int32_t vt) {
    if (vt >= GDEXTENSION_VARIANT_TYPE_PACKED_BYTE_ARRAY &&
        vt <= GDEXTENSION_VARIANT_TYPE_PACKED_VECTOR4_ARRAY) {
        return vt - GDEXTENSION_VARIANT_TYPE_PACKED_BYTE_ARRAY;
    }
    return -1;
}

static size_t gdblood_packed_elem_size(int32_t vt) {
    switch (vt) {
        case GDEXTENSION_VARIANT_TYPE_PACKED_BYTE_ARRAY: return 1;
        case GDEXTENSION_VARIANT_TYPE_PACKED_INT32_ARRAY: return 4;
        case GDEXTENSION_VARIANT_TYPE_PACKED_INT64_ARRAY: return 8;
        case GDEXTENSION_VARIANT_TYPE_PACKED_FLOAT32_ARRAY: return 4;
        case GDEXTENSION_VARIANT_TYPE_PACKED_FLOAT64_ARRAY: return 8;
        case GDEXTENSION_VARIANT_TYPE_PACKED_VECTOR2_ARRAY: return sizeof(gdblood_vec2_t);
        case GDEXTENSION_VARIANT_TYPE_PACKED_VECTOR3_ARRAY: return sizeof(gdblood_vec3_t);
        case GDEXTENSION_VARIANT_TYPE_PACKED_COLOR_ARRAY: return sizeof(gdblood_color_t);
        case GDEXTENSION_VARIANT_TYPE_PACKED_VECTOR4_ARRAY: return sizeof(gdblood_vec4_t);
        default: return 0; // PackedStringArray elements are refcounted Strings, not raw POD bytes.
    }
}

void gdblood_sys_reset_thread_caches(void) {
    if (g_tls) {
        gdblood_release_tls_contents(g_tls);
        g_tls->epoch = g_rt.epoch;
    }
}

void gdblood_sys_set_call_error(int32_t argument, int32_t expected) {
    gdblood_tls_state_t *tls = gdblood_get_tls();
    if (tls) {
        tls->pending_err_arg = argument;
        tls->pending_err_expected = expected;
    }
}

// --- Trampolines ---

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
    if (level == GDEXTENSION_INITIALIZATION_CORE) {
        gdblood_sys_reset_thread_caches();
    }
}

static GDExtensionObjectPtr gdblood_trampoline_create(
    void *class_userdata, GDExtensionBool notify_postinitialize) {
    if (!g_rt.create_cb) {
        return NULL;
    }
    return (GDExtensionObjectPtr)g_rt.create_cb(
        (int64_t)(intptr_t)class_userdata, (uint8_t)notify_postinitialize);
}

static void gdblood_trampoline_free(
    void *class_userdata, GDExtensionClassInstancePtr instance) {
    if (!g_rt.free_cb) {
        return;
    }
    g_rt.free_cb((int64_t)(intptr_t)class_userdata, (void *)instance);
}

static GDExtensionClassInstancePtr gdblood_trampoline_recreate(
    void *class_userdata, GDExtensionObjectPtr object_ptr) {
    if (!g_rt.recreate_cb) {
        return NULL;
    }
    return (GDExtensionClassInstancePtr)g_rt.recreate_cb(
        (int64_t)(intptr_t)class_userdata, (void *)object_ptr);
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

static const GDExtensionPropertyInfo *gdblood_trampoline_get_property_list(
    GDExtensionClassInstancePtr instance, uint32_t *r_count) {
    if (r_count) {
        *r_count = 0;
    }
    if (!g_rt.get_property_list_cb) {
        return NULL;
    }
    gdblood_tls_state_t *tls = gdblood_get_tls();
    if (!tls) {
        return NULL;
    }
    gdblood_clear_prop_list(&tls->prop_list, 1);
    uint32_t n = g_rt.get_property_list_cb((void *)instance);
    if (n > tls->prop_list.count) {
        n = tls->prop_list.count;
    }
    if (r_count) {
        *r_count = n;
    }
    return n > 0 ? tls->prop_list.infos : NULL;
}

static void gdblood_trampoline_free_property_list(
    GDExtensionClassInstancePtr instance,
    const GDExtensionPropertyInfo *p_list,
    uint32_t p_count) {
    (void)p_list;
    if (g_rt.free_property_list_cb) {
        g_rt.free_property_list_cb((void *)instance, p_count);
    }
    if (g_tls) {
        gdblood_clear_prop_list(&g_tls->prop_list, g_tls->epoch == g_rt.epoch);
    }
}

static GDExtensionBool gdblood_trampoline_validate_property(
    GDExtensionClassInstancePtr instance, GDExtensionPropertyInfo *p_property) {
    if (!g_rt.validate_property_cb || !p_property) {
        return 0;
    }
    int32_t vt = (int32_t)p_property->type;
    uint32_t hint = p_property->hint;
    uint32_t usage = p_property->usage;
    uint8_t changed = g_rt.validate_property_cb(
        (void *)instance, &vt, (const void *)p_property->name, &hint, (void *)p_property->hint_string, &usage);
    if (changed) {
        p_property->type = (GDExtensionVariantType)vt;
        p_property->hint = hint;
        p_property->usage = usage;
    }
    return changed ? 1 : 0;
}

static GDExtensionBool gdblood_trampoline_property_can_revert(
    GDExtensionClassInstancePtr instance, GDExtensionConstStringNamePtr name) {
    if (!g_rt.can_revert_cb) {
        return 0;
    }
    return (GDExtensionBool)g_rt.can_revert_cb((void *)instance, (const void *)name);
}

static GDExtensionBool gdblood_trampoline_property_get_revert(
    GDExtensionClassInstancePtr instance,
    GDExtensionConstStringNamePtr name,
    GDExtensionVariantPtr ret) {
    if (!g_rt.get_revert_cb) {
        return 0;
    }
    return (GDExtensionBool)g_rt.get_revert_cb((void *)instance, (const void *)name, (void *)ret);
}

static void gdblood_trampoline_notification(
    GDExtensionClassInstancePtr instance, int32_t what, GDExtensionBool reversed) {
    if (g_rt.notification_cb) {
        g_rt.notification_cb((void *)instance, what, (uint8_t)reversed);
    }
}

static void gdblood_trampoline_to_string(
    GDExtensionClassInstancePtr instance,
    GDExtensionBool *r_is_valid,
    GDExtensionStringPtr p_out) {
    if (!g_rt.to_string_cb) {
        if (r_is_valid) {
            *r_is_valid = 0;
        }
        return;
    }
    uint8_t valid = 0;
    g_rt.to_string_cb((void *)instance, &valid, (void *)p_out);
    if (r_is_valid) {
        *r_is_valid = valid ? 1 : 0;
    }
}

static void gdblood_trampoline_reference(GDExtensionClassInstancePtr instance) {
    if (g_rt.reference_cb) {
        g_rt.reference_cb((void *)instance);
    }
}

static void gdblood_trampoline_unreference(GDExtensionClassInstancePtr instance) {
    if (g_rt.unreference_cb) {
        g_rt.unreference_cb((void *)instance);
    }
}

static GDExtensionClassCallVirtual gdblood_trampoline_get_virtual(
    void *class_userdata, GDExtensionConstStringNamePtr name, uint32_t hash) {
    if (!g_rt.get_virtual_cb) {
        return NULL;
    }
    return (GDExtensionClassCallVirtual)g_rt.get_virtual_cb(
        (int64_t)(intptr_t)class_userdata, (const void *)name, hash);
}

static void *gdblood_trampoline_get_virtual_call_data(
    void *class_userdata, GDExtensionConstStringNamePtr name, uint32_t hash) {
    if (!g_rt.get_virtual_call_data_cb) {
        return NULL;
    }
    return g_rt.get_virtual_call_data_cb(
        (int64_t)(intptr_t)class_userdata, (const void *)name, hash);
}

static void gdblood_trampoline_call_virtual_with_data(
    GDExtensionClassInstancePtr instance,
    GDExtensionConstStringNamePtr name,
    void *virtual_call_userdata,
    const GDExtensionConstTypePtr *args,
    GDExtensionTypePtr r_ret) {
    if (!g_rt.call_virtual_with_data_cb) {
        return;
    }
    g_rt.call_virtual_with_data_cb(
        (void *)instance, (const void *)name, virtual_call_userdata,
        (const void *const *)args, (void *)r_ret);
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
    gdblood_tls_state_t *tls = gdblood_get_tls();
    if (tls) {
        tls->pending_err_arg = 0;
        tls->pending_err_expected = 0;
    }
    int32_t err = g_rt.method_call_cb(
        (int64_t)(intptr_t)method_userdata,
        (void *)instance,
        (const void *const *)args,
        (int64_t)arg_count,
        (void *)r_return);
    if (r_error) {
        r_error->error = (GDExtensionCallErrorType)err;
        r_error->argument = tls ? tls->pending_err_arg : 0;
        r_error->expected = tls ? tls->pending_err_expected : 0;
    }
}

static void gdblood_trampoline_method_ptrcall(
    void *method_userdata,
    GDExtensionClassInstancePtr instance,
    const GDExtensionConstTypePtr *args,
    GDExtensionTypePtr r_return) {
    if (!g_rt.method_ptrcall_cb) {
        return;
    }
    g_rt.method_ptrcall_cb(
        (int64_t)(intptr_t)method_userdata,
        (void *)instance,
        (const void *const *)args,
        (void *)r_return);
}

// --- Initialization & diagnostics ---

static void gdblood_cache_container_methods(void) {
    if (!g_rt.variant_get_ptr_builtin_method || !g_rt.string_name_new_utf8) {
        return;
    }
    gdblood_string_name_t size_sn = {{0}};
    gdblood_string_name_t clear_sn = {{0}};
    gdblood_string_name_t resize_sn = {{0}};
    g_rt.string_name_new_utf8(&size_sn, "size", 4);
    g_rt.string_name_new_utf8(&clear_sn, "clear", 5);
    g_rt.string_name_new_utf8(&resize_sn, "resize", 6);

    int types[] = {
        GDEXTENSION_VARIANT_TYPE_ARRAY,
        GDEXTENSION_VARIANT_TYPE_DICTIONARY,
        GDEXTENSION_VARIANT_TYPE_PACKED_BYTE_ARRAY,
        GDEXTENSION_VARIANT_TYPE_PACKED_INT32_ARRAY,
        GDEXTENSION_VARIANT_TYPE_PACKED_INT64_ARRAY,
        GDEXTENSION_VARIANT_TYPE_PACKED_FLOAT32_ARRAY,
        GDEXTENSION_VARIANT_TYPE_PACKED_FLOAT64_ARRAY,
        GDEXTENSION_VARIANT_TYPE_PACKED_STRING_ARRAY,
        GDEXTENSION_VARIANT_TYPE_PACKED_VECTOR2_ARRAY,
        GDEXTENSION_VARIANT_TYPE_PACKED_VECTOR3_ARRAY,
        GDEXTENSION_VARIANT_TYPE_PACKED_COLOR_ARRAY,
        GDEXTENSION_VARIANT_TYPE_PACKED_VECTOR4_ARRAY,
    };
    for (size_t i = 0; i < sizeof(types) / sizeof(types[0]); ++i) {
        int vt = types[i];
        g_rt.bm_container_size[vt] = g_rt.variant_get_ptr_builtin_method(
            (GDExtensionVariantType)vt, &size_sn, GDBLOOD_HASH_CONTAINER_SIZE);
        g_rt.bm_container_clear[vt] = g_rt.variant_get_ptr_builtin_method(
            (GDExtensionVariantType)vt, &clear_sn, GDBLOOD_HASH_CONTAINER_CLEAR);
        if (vt != GDEXTENSION_VARIANT_TYPE_DICTIONARY) {
            g_rt.bm_container_resize[vt] = g_rt.variant_get_ptr_builtin_method(
                (GDExtensionVariantType)vt, &resize_sn, GDBLOOD_HASH_CONTAINER_RESIZE);
        }
    }
    gdblood_string_name_t push_sn = {{0}};
    gdblood_string_name_t pop_sn = {{0}};
    gdblood_string_name_t has_sn = {{0}};
    gdblood_string_name_t erase_sn = {{0}};
    gdblood_string_name_t keys_sn = {{0}};
    gdblood_string_name_t values_sn = {{0}};
    g_rt.string_name_new_utf8(&push_sn, "push_back", 9);
    g_rt.string_name_new_utf8(&pop_sn, "pop_back", 8);
    g_rt.string_name_new_utf8(&has_sn, "has", 3);
    g_rt.string_name_new_utf8(&erase_sn, "erase", 5);
    g_rt.string_name_new_utf8(&keys_sn, "keys", 4);
    g_rt.string_name_new_utf8(&values_sn, "values", 6);
    g_rt.bm_array_push_back = g_rt.variant_get_ptr_builtin_method(
        GDEXTENSION_VARIANT_TYPE_ARRAY, &push_sn, GDBLOOD_HASH_ARRAY_PUSH_BACK);
    g_rt.bm_array_pop_back = g_rt.variant_get_ptr_builtin_method(
        GDEXTENSION_VARIANT_TYPE_ARRAY, &pop_sn, GDBLOOD_HASH_ARRAY_POP_BACK);
    g_rt.bm_dict_has = g_rt.variant_get_ptr_builtin_method(
        GDEXTENSION_VARIANT_TYPE_DICTIONARY, &has_sn, GDBLOOD_HASH_DICT_HAS);
    g_rt.bm_dict_erase = g_rt.variant_get_ptr_builtin_method(
        GDEXTENSION_VARIANT_TYPE_DICTIONARY, &erase_sn, GDBLOOD_HASH_DICT_ERASE);
    g_rt.bm_dict_keys = g_rt.variant_get_ptr_builtin_method(
        GDEXTENSION_VARIANT_TYPE_DICTIONARY, &keys_sn, GDBLOOD_HASH_DICT_KEYS);
    g_rt.bm_dict_values = g_rt.variant_get_ptr_builtin_method(
        GDEXTENSION_VARIANT_TYPE_DICTIONARY, &values_sn, GDBLOOD_HASH_DICT_VALUES);

    gdblood_destroy_string_name_safe(&push_sn);
    gdblood_destroy_string_name_safe(&pop_sn);
    gdblood_destroy_string_name_safe(&has_sn);
    gdblood_destroy_string_name_safe(&erase_sn);
    gdblood_destroy_string_name_safe(&keys_sn);
    gdblood_destroy_string_name_safe(&values_sn);
    gdblood_destroy_string_name_safe(&size_sn);
    gdblood_destroy_string_name_safe(&clear_sn);
    gdblood_destroy_string_name_safe(&resize_sn);

    // Callable & Signal constructors and builtin methods.
    if (g_rt.variant_get_ptr_constructor) {
        g_rt.ctor_callable_obj_sn = g_rt.variant_get_ptr_constructor(
            GDEXTENSION_VARIANT_TYPE_CALLABLE, 2);
        g_rt.ctor_signal_obj_sn = g_rt.variant_get_ptr_constructor(
            GDEXTENSION_VARIANT_TYPE_SIGNAL, 2);
    }
    gdblood_string_name_t m_sn = {{0}};
    g_rt.string_name_new_utf8(&m_sn, "is_valid", 8);
    g_rt.bm_callable_is_valid = g_rt.variant_get_ptr_builtin_method(
        GDEXTENSION_VARIANT_TYPE_CALLABLE, &m_sn, GDBLOOD_HASH_CALLABLE_IS_VALID);
    gdblood_destroy_string_name_safe(&m_sn);
    g_rt.string_name_new_utf8(&m_sn, "is_custom", 9);
    g_rt.bm_callable_is_custom = g_rt.variant_get_ptr_builtin_method(
        GDEXTENSION_VARIANT_TYPE_CALLABLE, &m_sn, GDBLOOD_HASH_CALLABLE_IS_CUSTOM);
    gdblood_destroy_string_name_safe(&m_sn);
    g_rt.string_name_new_utf8(&m_sn, "get_object_id", 13);
    g_rt.bm_callable_get_object_id = g_rt.variant_get_ptr_builtin_method(
        GDEXTENSION_VARIANT_TYPE_CALLABLE, &m_sn, GDBLOOD_HASH_CALLABLE_GET_OBJECT_ID);
    g_rt.bm_signal_get_object_id = g_rt.variant_get_ptr_builtin_method(
        GDEXTENSION_VARIANT_TYPE_SIGNAL, &m_sn, GDBLOOD_HASH_SIGNAL_GET_OBJECT_ID);
    gdblood_destroy_string_name_safe(&m_sn);
    g_rt.string_name_new_utf8(&m_sn, "get_method", 10);
    g_rt.bm_callable_get_method = g_rt.variant_get_ptr_builtin_method(
        GDEXTENSION_VARIANT_TYPE_CALLABLE, &m_sn, GDBLOOD_HASH_CALLABLE_GET_METHOD);
    gdblood_destroy_string_name_safe(&m_sn);
    g_rt.string_name_new_utf8(&m_sn, "call", 4);
    g_rt.bm_callable_call = g_rt.variant_get_ptr_builtin_method(
        GDEXTENSION_VARIANT_TYPE_CALLABLE, &m_sn, GDBLOOD_HASH_CALLABLE_CALL);
    gdblood_destroy_string_name_safe(&m_sn);
    g_rt.string_name_new_utf8(&m_sn, "call_deferred", 13);
    g_rt.bm_callable_call_deferred = g_rt.variant_get_ptr_builtin_method(
        GDEXTENSION_VARIANT_TYPE_CALLABLE, &m_sn, GDBLOOD_HASH_CALLABLE_CALL_DEFERRED);
    gdblood_destroy_string_name_safe(&m_sn);

    g_rt.string_name_new_utf8(&m_sn, "is_null", 7);
    g_rt.bm_signal_is_null = g_rt.variant_get_ptr_builtin_method(
        GDEXTENSION_VARIANT_TYPE_SIGNAL, &m_sn, GDBLOOD_HASH_SIGNAL_IS_NULL);
    gdblood_destroy_string_name_safe(&m_sn);
    g_rt.string_name_new_utf8(&m_sn, "get_name", 8);
    g_rt.bm_signal_get_name = g_rt.variant_get_ptr_builtin_method(
        GDEXTENSION_VARIANT_TYPE_SIGNAL, &m_sn, GDBLOOD_HASH_SIGNAL_GET_NAME);
    gdblood_destroy_string_name_safe(&m_sn);
    g_rt.string_name_new_utf8(&m_sn, "connect", 7);
    g_rt.bm_signal_connect = g_rt.variant_get_ptr_builtin_method(
        GDEXTENSION_VARIANT_TYPE_SIGNAL, &m_sn, GDBLOOD_HASH_SIGNAL_CONNECT);
    gdblood_destroy_string_name_safe(&m_sn);
    g_rt.string_name_new_utf8(&m_sn, "disconnect", 10);
    g_rt.bm_signal_disconnect = g_rt.variant_get_ptr_builtin_method(
        GDEXTENSION_VARIANT_TYPE_SIGNAL, &m_sn, GDBLOOD_HASH_SIGNAL_DISCONNECT);
    gdblood_destroy_string_name_safe(&m_sn);
    g_rt.string_name_new_utf8(&m_sn, "is_connected", 12);
    g_rt.bm_signal_is_connected = g_rt.variant_get_ptr_builtin_method(
        GDEXTENSION_VARIANT_TYPE_SIGNAL, &m_sn, GDBLOOD_HASH_SIGNAL_IS_CONNECTED);
    gdblood_destroy_string_name_safe(&m_sn);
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

    uint64_t next_epoch = g_rt.epoch + 1;
    memset(&g_rt, 0, sizeof(g_rt));
    g_rt.epoch = next_epoch;
    g_rt.get_proc_address = (GDExtensionInterfaceGetProcAddress)get_proc_address;
    g_rt.library = (GDExtensionClassLibraryPtr)library;
    g_rt.on_init = on_init;
    g_rt.on_deinit = on_deinit;

    // Required core procs.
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

    if (!g_rt.get_godot_version2 || !g_rt.mem_alloc2 || !g_rt.mem_free2 ||
        !g_rt.string_new_utf8 || !g_rt.string_to_utf8 || !g_rt.string_name_new_utf8 ||
        !g_rt.variant_get_ptr_destructor || !g_rt.variant_new_nil || !g_rt.variant_new_copy ||
        !g_rt.variant_destroy || !g_rt.variant_get_type ||
        !g_rt.get_variant_from_type || !g_rt.get_variant_to_type ||
        !g_rt.classdb_construct_object3 || !g_rt.classdb_get_method_bind ||
        !g_rt.classdb_register_class6 || !g_rt.classdb_register_method ||
        !g_rt.classdb_register_property || !g_rt.classdb_register_signal ||
        !g_rt.classdb_unregister_class ||
        !g_rt.object_set_instance || !g_rt.object_ptrcall ||
        !g_rt.object_call || !g_rt.global_get_singleton) {
        return 0;
    }

    // Extended optional procs (gracefully null-guarded).
    gdblood_load_symbol((void **)&g_rt.classdb_get_class_tag, "classdb_get_class_tag");
    gdblood_load_symbol((void **)&g_rt.object_cast_to, "object_cast_to");
    gdblood_load_symbol((void **)&g_rt.object_get_instance_id, "object_get_instance_id");
    gdblood_load_symbol((void **)&g_rt.object_get_instance_from_id, "object_get_instance_from_id");
    gdblood_load_symbol((void **)&g_rt.object_get_class_name, "object_get_class_name");
    gdblood_load_symbol((void **)&g_rt.object_get_instance_binding, "object_get_instance_binding");
    gdblood_load_symbol((void **)&g_rt.object_set_instance_binding, "object_set_instance_binding");
    gdblood_load_symbol((void **)&g_rt.object_free_instance_binding, "object_free_instance_binding");
    gdblood_load_symbol((void **)&g_rt.ref_get_object, "ref_get_object");
    gdblood_load_symbol((void **)&g_rt.ref_set_object, "ref_set_object");
    gdblood_load_symbol((void **)&g_rt.editor_add_plugin, "editor_add_plugin");
    gdblood_load_symbol((void **)&g_rt.editor_remove_plugin, "editor_remove_plugin");

    gdblood_load_symbol((void **)&g_rt.variant_get_ptr_constructor, "variant_get_ptr_constructor");
    gdblood_load_symbol((void **)&g_rt.variant_get_ptr_builtin_method, "variant_get_ptr_builtin_method");
    gdblood_load_symbol((void **)&g_rt.variant_get_ptr_operator_evaluator, "variant_get_ptr_operator_evaluator");
    gdblood_load_symbol((void **)&g_rt.variant_construct, "variant_construct");
    gdblood_load_symbol((void **)&g_rt.variant_call, "variant_call");
    gdblood_load_symbol((void **)&g_rt.variant_call_static, "variant_call_static");
    gdblood_load_symbol((void **)&g_rt.variant_evaluate, "variant_evaluate");
    gdblood_load_symbol((void **)&g_rt.variant_hash, "variant_hash");
    gdblood_load_symbol((void **)&g_rt.variant_booleanize, "variant_booleanize");
    gdblood_load_symbol((void **)&g_rt.variant_duplicate, "variant_duplicate");
    gdblood_load_symbol((void **)&g_rt.variant_stringify, "variant_stringify");
    gdblood_load_symbol((void **)&g_rt.variant_get_type_name, "variant_get_type_name");
    gdblood_load_symbol((void **)&g_rt.variant_can_convert, "variant_can_convert");
    gdblood_load_symbol((void **)&g_rt.variant_can_convert_strict, "variant_can_convert_strict");
    gdblood_load_symbol((void **)&g_rt.string_name_new_latin1, "string_name_new_with_latin1_chars");

    gdblood_load_symbol((void **)&g_rt.array_operator_index, "array_operator_index");
    gdblood_load_symbol((void **)&g_rt.array_operator_index_const, "array_operator_index_const");
    gdblood_load_symbol((void **)&g_rt.array_ref, "array_ref");
    gdblood_load_symbol((void **)&g_rt.array_set_typed, "array_set_typed");
    gdblood_load_symbol((void **)&g_rt.dictionary_operator_index, "dictionary_operator_index");
    gdblood_load_symbol((void **)&g_rt.dictionary_operator_index_const, "dictionary_operator_index_const");
    gdblood_load_symbol((void **)&g_rt.dictionary_set_typed, "dictionary_set_typed");
    gdblood_load_symbol((void **)&g_rt.callable_custom_create2, "callable_custom_create2");
    gdblood_load_symbol((void **)&g_rt.callable_custom_get_userdata, "callable_custom_get_userdata");

    static const char *const k_packed_names[10] = {
        "packed_byte_array_operator_index",
        "packed_int32_array_operator_index",
        "packed_int64_array_operator_index",
        "packed_float32_array_operator_index",
        "packed_float64_array_operator_index",
        "packed_string_array_operator_index",
        "packed_vector2_array_operator_index",
        "packed_vector3_array_operator_index",
        "packed_color_array_operator_index",
        "packed_vector4_array_operator_index",
    };
    static const char *const k_packed_const_names[10] = {
        "packed_byte_array_operator_index_const",
        "packed_int32_array_operator_index_const",
        "packed_int64_array_operator_index_const",
        "packed_float32_array_operator_index_const",
        "packed_float64_array_operator_index_const",
        "packed_string_array_operator_index_const",
        "packed_vector2_array_operator_index_const",
        "packed_vector3_array_operator_index_const",
        "packed_color_array_operator_index_const",
        "packed_vector4_array_operator_index_const",
    };
    for (int i = 0; i < 10; ++i) {
        gdblood_load_symbol((void **)&g_rt.packed_idx[i], k_packed_names[i]);
        gdblood_load_symbol((void **)&g_rt.packed_idx_const[i], k_packed_const_names[i]);
    }

    g_rt.get_godot_version2(&g_rt.version);
    for (int i = 1; i < GDEXTENSION_VARIANT_TYPE_VARIANT_MAX; ++i) {
        g_rt.destroy_type[i] = g_rt.variant_get_ptr_destructor((GDExtensionVariantType)i);
        g_rt.from_type[i] = g_rt.get_variant_from_type((GDExtensionVariantType)i);
        g_rt.to_type[i] = g_rt.get_variant_to_type((GDExtensionVariantType)i);
        if (g_rt.variant_get_ptr_constructor) {
            g_rt.ctor_default[i] = g_rt.variant_get_ptr_constructor((GDExtensionVariantType)i, 0);
            g_rt.ctor_copy[i] = g_rt.variant_get_ptr_constructor((GDExtensionVariantType)i, 1);
        }
    }
    if (!g_rt.destroy_type[GDEXTENSION_VARIANT_TYPE_STRING] ||
        !g_rt.destroy_type[GDEXTENSION_VARIANT_TYPE_STRING_NAME]) {
        return 0;
    }

    if (g_rt.variant_get_ptr_utility_function) {
        gdblood_string_name_t print_sn = {{0}};
        g_rt.string_name_new_utf8(&print_sn, "print", 5);
        g_rt.utility_print = g_rt.variant_get_ptr_utility_function(&print_sn, GDBLOOD_HASH_UTILITY_PRINT);
        gdblood_destroy_string_name_safe(&print_sn);
    }

    {
        gdblood_string_name_t obj_sn = {{0}};
        gdblood_string_name_t emit_sn = {{0}};
        g_rt.string_name_new_utf8(&obj_sn, "Object", 6);
        g_rt.string_name_new_utf8(&emit_sn, "emit_signal", 11);
        g_rt.mb_object_emit_signal = g_rt.classdb_get_method_bind(
            &obj_sn, &emit_sn, GDBLOOD_HASH_OBJECT_EMIT_SIGNAL);
        gdblood_destroy_string_name_safe(&obj_sn);
        gdblood_destroy_string_name_safe(&emit_sn);
    }
    {
        gdblood_string_name_t rc_sn = {{0}};
        gdblood_string_name_t m_sn = {{0}};
        g_rt.string_name_new_utf8(&rc_sn, "RefCounted", 10);
        g_rt.string_name_new_utf8(&m_sn, "init_ref", 8);
        g_rt.mb_ref_init_ref = g_rt.classdb_get_method_bind(&rc_sn, &m_sn, GDBLOOD_HASH_REFCOUNTED_INIT_REF);
        gdblood_destroy_string_name_safe(&m_sn);
        g_rt.string_name_new_utf8(&m_sn, "reference", 9);
        g_rt.mb_ref_reference = g_rt.classdb_get_method_bind(&rc_sn, &m_sn, GDBLOOD_HASH_REFCOUNTED_REFERENCE);
        gdblood_destroy_string_name_safe(&m_sn);
        g_rt.string_name_new_utf8(&m_sn, "unreference", 11);
        g_rt.mb_ref_unreference = g_rt.classdb_get_method_bind(&rc_sn, &m_sn, GDBLOOD_HASH_REFCOUNTED_UNREFERENCE);
        gdblood_destroy_string_name_safe(&m_sn);
        g_rt.string_name_new_utf8(&m_sn, "get_reference_count", 19);
        g_rt.mb_ref_get_count = g_rt.classdb_get_method_bind(&rc_sn, &m_sn, GDBLOOD_HASH_REFCOUNTED_GET_REFERENCE_COUNT);
        gdblood_destroy_string_name_safe(&m_sn);
        gdblood_destroy_string_name_safe(&rc_sn);
    }
    gdblood_cache_container_methods();
    (void)gdblood_get_tls();

    GDExtensionInitialization *init = (GDExtensionInitialization *)r_initialization;
    init->minimum_initialization_level = (GDExtensionInitializationLevel)min_level;
    init->userdata = NULL;
    init->initialize = gdblood_trampoline_init;
    init->deinitialize = gdblood_trampoline_deinit;
    return 1;
}

uint8_t gdblood_sys_is_single_precision(void) {
#ifdef REAL_T_IS_DOUBLE
    return 0;
#else
    return 1;
#endif
}

uint32_t gdblood_sys_real_size(void) { return (uint32_t)sizeof(gdblood_real_t); }
uint32_t gdblood_sys_variant_size(void) { return (uint32_t)sizeof(gdblood_variant_t); }
uint32_t gdblood_sys_godot_version_major(void) { return g_rt.version.major; }
uint32_t gdblood_sys_godot_version_minor(void) { return g_rt.version.minor; }
uint32_t gdblood_sys_godot_version_patch(void) { return g_rt.version.patch; }

uint64_t gdblood_sys_method_bind_cache_size(void) {
    gdblood_tls_state_t *tls = gdblood_get_tls();
    return tls ? tls->mb_count : 0;
}
uint64_t gdblood_sys_method_bind_cache_cap(void) {
    gdblood_tls_state_t *tls = gdblood_get_tls();
    return tls ? tls->mb_cap : 0;
}
uint64_t gdblood_sys_method_bind_cache_hits(void) {
    gdblood_tls_state_t *tls = gdblood_get_tls();
    return tls ? tls->mb_hits : 0;
}
uint64_t gdblood_sys_method_bind_slot_hits(void) {
    gdblood_tls_state_t *tls = gdblood_get_tls();
    return tls ? tls->mb_slot_hits : 0;
}
uint64_t gdblood_sys_string_name_cache_size(void) {
    gdblood_tls_state_t *tls = gdblood_get_tls();
    return tls ? tls->sn_count : 0;
}
uint64_t gdblood_sys_string_name_cache_cap(void) {
    gdblood_tls_state_t *tls = gdblood_get_tls();
    return tls ? tls->sn_cap : 0;
}
uint8_t gdblood_sys_last_ptrcall_ok(void) {
    gdblood_tls_state_t *tls = gdblood_get_tls();
    return tls ? tls->last_ptrcall_ok : 0;
}
uint8_t gdblood_sys_has_optional_proc(const uint8_t *name, size_t len) {
    if (!g_rt.get_proc_address || !name) {
        return 0;
    }
    char *c_name = gdblood_dup_cstr(name, len);
    if (!c_name) {
        return 0;
    }
    uint8_t ok = g_rt.get_proc_address(c_name) != NULL ? 1 : 0;
    free(c_name);
    return ok;
}

// --- Logging & Allocator ---

void gdblood_sys_print(const uint8_t *utf8, size_t len) {
    if (!g_rt.utility_print || !g_rt.string_new_utf8 ||
        !g_rt.from_type[GDEXTENSION_VARIANT_TYPE_STRING]) {
        return;
    }
    gdblood_string_t msg = {{0}};
    gdblood_variant_t arg = {{0}};
    g_rt.string_new_utf8(&msg, (const char *)(utf8 ? utf8 : (const uint8_t *)""), (GDExtensionInt)len);
    g_rt.from_type[GDEXTENSION_VARIANT_TYPE_STRING](&arg, &msg);
    GDExtensionConstTypePtr args[1] = {&arg};
    g_rt.utility_print(NULL, args, 1);
    gdblood_destroy_variant_safe(&arg);
    gdblood_destroy_string_safe(&msg);
}

static void gdblood_log_with_stack_cstrs(
    int is_error,
    const uint8_t *desc, size_t desc_len,
    const uint8_t *func, size_t func_len,
    const uint8_t *file, size_t file_len,
    int32_t line) {
    char d_stack[256];
    char f_stack[128];
    char p_stack[256];
    char *c_desc = (desc_len < sizeof(d_stack)) ? d_stack : (char *)malloc(desc_len + 1);
    char *c_func = (func_len < sizeof(f_stack)) ? f_stack : (char *)malloc(func_len + 1);
    char *c_file = (file_len < sizeof(p_stack)) ? p_stack : (char *)malloc(file_len + 1);
    if (c_desc && c_func && c_file) {
        if (desc_len > 0 && desc) { memcpy(c_desc, desc, desc_len); }
        c_desc[desc_len] = '\0';
        if (func_len > 0 && func) { memcpy(c_func, func, func_len); }
        c_func[func_len] = '\0';
        if (file_len > 0 && file) { memcpy(c_file, file, file_len); }
        c_file[file_len] = '\0';
        if (is_error) {
            g_rt.print_error(c_desc, c_func, c_file, line, 0);
        } else {
            g_rt.print_warning(c_desc, c_func, c_file, line, 0);
        }
    }
    if (c_desc != d_stack) { free(c_desc); }
    if (c_func != f_stack) { free(c_func); }
    if (c_file != p_stack) { free(c_file); }
}

void gdblood_sys_print_warning(
    const uint8_t *desc, size_t desc_len,
    const uint8_t *func, size_t func_len,
    const uint8_t *file, size_t file_len,
    int32_t line) {
    if (!g_rt.print_warning) {
        return;
    }
    gdblood_log_with_stack_cstrs(0, desc, desc_len, func, func_len, file, file_len, line);
}

void gdblood_sys_print_error(
    const uint8_t *desc, size_t desc_len,
    const uint8_t *func, size_t func_len,
    const uint8_t *file, size_t file_len,
    int32_t line) {
    if (!g_rt.print_error) {
        return;
    }
    gdblood_log_with_stack_cstrs(1, desc, desc_len, func, func_len, file, file_len, line);
}

void gdblood_sys_report_trap(const char *context, int32_t code, const char *message) {
    if (!g_rt.print_error) {
        return;
    }
    const char *ctx = context ? context : "callback";
    const char *msg = (message && message[0] != '\0') ? message : "unknown Blood trap";
    char buf[256];
    int n = snprintf(buf, sizeof(buf), "gdblood: Blood trap in %s (code=%d): %s", ctx, (int)code, msg);
    if (n < 0) {
        return;
    }
    size_t len = (size_t)n < sizeof(buf) ? (size_t)n : (sizeof(buf) - 1);
    gdblood_log_with_stack_cstrs(
        1,
        (const uint8_t *)buf, len,
        (const uint8_t *)ctx, strlen(ctx),
        (const uint8_t *)"gdblood_callbacks", 17,
        0);
}

void *gdblood_sys_mem_alloc(size_t bytes) {
    return g_rt.mem_alloc2 ? g_rt.mem_alloc2(bytes, 0) : NULL;
}

void gdblood_sys_mem_free(void *ptr) {
    if (g_rt.mem_free2 && ptr) {
        g_rt.mem_free2(ptr, 0);
    }
}

// --- String, StringName, NodePath ---

void gdblood_sys_string_new_utf8(void *out_string, const uint8_t *utf8, size_t len) {
    if (!out_string || !g_rt.string_new_utf8) {
        return;
    }
    g_rt.string_new_utf8(out_string, (const char *)(utf8 ? utf8 : (const uint8_t *)""), (GDExtensionInt)len);
}

void gdblood_sys_string_destroy(void *string_ptr) {
    gdblood_destroy_type_safe(GDEXTENSION_VARIANT_TYPE_STRING, string_ptr);
}

int64_t gdblood_sys_string_to_utf8_len(const void *string_ptr) {
    if (!string_ptr || !g_rt.string_to_utf8) {
        return 0;
    }
    return (int64_t)g_rt.string_to_utf8(string_ptr, NULL, 0);
}

int64_t gdblood_sys_string_to_utf8_copy(const void *string_ptr, uint8_t *out_buf, size_t max_len) {
    if (!string_ptr || !out_buf || !g_rt.string_to_utf8) {
        return 0;
    }
    return (int64_t)g_rt.string_to_utf8(string_ptr, (char *)out_buf, (GDExtensionInt)max_len);
}

void gdblood_sys_string_name_new_utf8(void *out_sn, const uint8_t *utf8, size_t len) {
    if (!out_sn || !g_rt.string_name_new_utf8) {
        return;
    }
    g_rt.string_name_new_utf8(out_sn, (const char *)(utf8 ? utf8 : (const uint8_t *)""), (GDExtensionInt)len);
}

void gdblood_sys_string_name_destroy(void *sn_ptr) {
    gdblood_destroy_type_safe(GDEXTENSION_VARIANT_TYPE_STRING_NAME, sn_ptr);
}

int64_t gdblood_sys_string_name_to_utf8_len(const void *sn_ptr) {
    if (!sn_ptr || !g_rt.string_to_utf8 ||
        !g_rt.from_type[GDEXTENSION_VARIANT_TYPE_STRING_NAME] ||
        !g_rt.to_type[GDEXTENSION_VARIANT_TYPE_STRING]) {
        return 0;
    }
    gdblood_variant_t var = {{0}};
    gdblood_string_t str = {{0}};
    g_rt.from_type[GDEXTENSION_VARIANT_TYPE_STRING_NAME](&var, (GDExtensionTypePtr)sn_ptr);
    g_rt.to_type[GDEXTENSION_VARIANT_TYPE_STRING](&str, &var);
    int64_t len = (int64_t)g_rt.string_to_utf8(&str, NULL, 0);
    gdblood_destroy_string_safe(&str);
    gdblood_destroy_variant_safe(&var);
    return len;
}

int64_t gdblood_sys_string_name_to_utf8_copy(const void *sn_ptr, uint8_t *out_buf, size_t max_len) {
    if (!sn_ptr || !out_buf || !g_rt.string_to_utf8 ||
        !g_rt.from_type[GDEXTENSION_VARIANT_TYPE_STRING_NAME] ||
        !g_rt.to_type[GDEXTENSION_VARIANT_TYPE_STRING]) {
        return 0;
    }
    gdblood_variant_t var = {{0}};
    gdblood_string_t str = {{0}};
    g_rt.from_type[GDEXTENSION_VARIANT_TYPE_STRING_NAME](&var, (GDExtensionTypePtr)sn_ptr);
    g_rt.to_type[GDEXTENSION_VARIANT_TYPE_STRING](&str, &var);
    int64_t written = (int64_t)g_rt.string_to_utf8(&str, (char *)out_buf, (GDExtensionInt)max_len);
    gdblood_destroy_string_safe(&str);
    gdblood_destroy_variant_safe(&var);
    return written;
}

void gdblood_sys_node_path_new_utf8(void *out_np, const uint8_t *utf8, size_t len) {
    if (!out_np || !g_rt.string_new_utf8 ||
        !g_rt.from_type[GDEXTENSION_VARIANT_TYPE_STRING] ||
        !g_rt.to_type[GDEXTENSION_VARIANT_TYPE_NODE_PATH]) {
        return;
    }
    gdblood_string_t str = {{0}};
    gdblood_variant_t var = {{0}};
    g_rt.string_new_utf8(&str, (const char *)(utf8 ? utf8 : (const uint8_t *)""), (GDExtensionInt)len);
    g_rt.from_type[GDEXTENSION_VARIANT_TYPE_STRING](&var, &str);
    g_rt.to_type[GDEXTENSION_VARIANT_TYPE_NODE_PATH](out_np, &var);
    gdblood_destroy_variant_safe(&var);
    gdblood_destroy_string_safe(&str);
}

void gdblood_sys_node_path_destroy(void *np_ptr) {
    gdblood_destroy_type_safe(GDEXTENSION_VARIANT_TYPE_NODE_PATH, np_ptr);
}

int64_t gdblood_sys_node_path_to_utf8_len(const void *np_ptr) {
    if (!np_ptr || !g_rt.string_to_utf8 ||
        !g_rt.from_type[GDEXTENSION_VARIANT_TYPE_NODE_PATH] ||
        !g_rt.to_type[GDEXTENSION_VARIANT_TYPE_STRING]) {
        return 0;
    }
    gdblood_variant_t var = {{0}};
    gdblood_string_t str = {{0}};
    g_rt.from_type[GDEXTENSION_VARIANT_TYPE_NODE_PATH](&var, (GDExtensionTypePtr)np_ptr);
    g_rt.to_type[GDEXTENSION_VARIANT_TYPE_STRING](&str, &var);
    int64_t len = (int64_t)g_rt.string_to_utf8(&str, NULL, 0);
    gdblood_destroy_string_safe(&str);
    gdblood_destroy_variant_safe(&var);
    return len;
}

int64_t gdblood_sys_node_path_to_utf8_copy(const void *np_ptr, uint8_t *out_buf, size_t max_len) {
    if (!np_ptr || !out_buf || !g_rt.string_to_utf8 ||
        !g_rt.from_type[GDEXTENSION_VARIANT_TYPE_NODE_PATH] ||
        !g_rt.to_type[GDEXTENSION_VARIANT_TYPE_STRING]) {
        return 0;
    }
    gdblood_variant_t var = {{0}};
    gdblood_string_t str = {{0}};
    g_rt.from_type[GDEXTENSION_VARIANT_TYPE_NODE_PATH](&var, (GDExtensionTypePtr)np_ptr);
    g_rt.to_type[GDEXTENSION_VARIANT_TYPE_STRING](&str, &var);
    int64_t written = (int64_t)g_rt.string_to_utf8(&str, (char *)out_buf, (GDExtensionInt)max_len);
    gdblood_destroy_string_safe(&str);
    gdblood_destroy_variant_safe(&var);
    return written;
}

// --- Variant core & all-39-type marshaling ---

void gdblood_sys_variant_new_nil(void *out_var) {
    if (out_var && g_rt.variant_new_nil) {
        g_rt.variant_new_nil(out_var);
    }
}

void gdblood_sys_variant_new_copy(void *out_var, const void *src_var) {
    if (out_var && src_var && g_rt.variant_new_copy) {
        g_rt.variant_new_copy(out_var, src_var);
    }
}

void gdblood_sys_variant_destroy(void *var_ptr) {
    if (var_ptr && g_rt.variant_destroy) {
        g_rt.variant_destroy(var_ptr);
    }
}

void gdblood_sys_variant_destroy_type(int32_t variant_type, void *ptr) {
    gdblood_destroy_type_safe(variant_type, ptr);
}

int32_t gdblood_sys_variant_get_type(const void *var_ptr) {
    if (!var_ptr || !g_rt.variant_get_type) {
        return (int32_t)GDEXTENSION_VARIANT_TYPE_NIL;
    }
    return (int32_t)g_rt.variant_get_type(var_ptr);
}

uint32_t gdblood_sys_variant_type_size(int32_t variant_type) {
    if (variant_type < 0 || variant_type >= GDEXTENSION_VARIANT_TYPE_VARIANT_MAX) {
        return 0;
    }
    return k_variant_type_sizes[variant_type];
}

void gdblood_sys_variant_from_bool(void *out_var, uint8_t value) {
    if (!out_var || !g_rt.from_type[GDEXTENSION_VARIANT_TYPE_BOOL]) { return; }
    GDExtensionBool v = value ? 1 : 0;
    g_rt.from_type[GDEXTENSION_VARIANT_TYPE_BOOL](out_var, &v);
}
uint8_t gdblood_sys_variant_to_bool(const void *var_ptr) {
    if (!var_ptr || !g_rt.to_type[GDEXTENSION_VARIANT_TYPE_BOOL]) { return 0; }
    GDExtensionBool v = 0;
    g_rt.to_type[GDEXTENSION_VARIANT_TYPE_BOOL](&v, (GDExtensionVariantPtr)var_ptr);
    return (uint8_t)v;
}
void gdblood_sys_variant_from_i64(void *out_var, int64_t value) {
    if (!out_var || !g_rt.from_type[GDEXTENSION_VARIANT_TYPE_INT]) { return; }
    g_rt.from_type[GDEXTENSION_VARIANT_TYPE_INT](out_var, &value);
}
int64_t gdblood_sys_variant_to_i64(const void *var_ptr) {
    if (!var_ptr || !g_rt.to_type[GDEXTENSION_VARIANT_TYPE_INT]) { return 0; }
    int64_t v = 0;
    g_rt.to_type[GDEXTENSION_VARIANT_TYPE_INT](&v, (GDExtensionVariantPtr)var_ptr);
    return v;
}
void gdblood_sys_variant_from_f64(void *out_var, double value) {
    if (!out_var || !g_rt.from_type[GDEXTENSION_VARIANT_TYPE_FLOAT]) { return; }
    g_rt.from_type[GDEXTENSION_VARIANT_TYPE_FLOAT](out_var, &value);
}
double gdblood_sys_variant_to_f64(const void *var_ptr) {
    if (!var_ptr || !g_rt.to_type[GDEXTENSION_VARIANT_TYPE_FLOAT]) { return 0.0; }
    double v = 0.0;
    g_rt.to_type[GDEXTENSION_VARIANT_TYPE_FLOAT](&v, (GDExtensionVariantPtr)var_ptr);
    return v;
}
void gdblood_sys_variant_from_string(void *out_var, const void *string_ptr) {
    if (!out_var || !string_ptr || !g_rt.from_type[GDEXTENSION_VARIANT_TYPE_STRING]) { return; }
    g_rt.from_type[GDEXTENSION_VARIANT_TYPE_STRING](out_var, (GDExtensionTypePtr)string_ptr);
}
void gdblood_sys_variant_to_string(const void *var_ptr, void *out_string) {
    if (!var_ptr || !out_string || !g_rt.to_type[GDEXTENSION_VARIANT_TYPE_STRING]) { return; }
    g_rt.to_type[GDEXTENSION_VARIANT_TYPE_STRING](out_string, (GDExtensionVariantPtr)var_ptr);
}
int64_t gdblood_sys_variant_to_utf8_len(const void *var_ptr) {
    if (!var_ptr || !g_rt.to_type[GDEXTENSION_VARIANT_TYPE_STRING] || !g_rt.string_to_utf8) { return 0; }
    gdblood_string_t str = {{0}};
    g_rt.to_type[GDEXTENSION_VARIANT_TYPE_STRING](&str, (GDExtensionVariantPtr)var_ptr);
    int64_t len = (int64_t)g_rt.string_to_utf8(&str, NULL, 0);
    gdblood_destroy_string_safe(&str);
    return len;
}
int64_t gdblood_sys_variant_to_utf8_copy(const void *var_ptr, uint8_t *out_buf, size_t max_len) {
    if (!var_ptr || !out_buf || !g_rt.to_type[GDEXTENSION_VARIANT_TYPE_STRING] || !g_rt.string_to_utf8) {
        return 0;
    }
    gdblood_string_t str = {{0}};
    g_rt.to_type[GDEXTENSION_VARIANT_TYPE_STRING](&str, (GDExtensionVariantPtr)var_ptr);
    int64_t written = (int64_t)g_rt.string_to_utf8(&str, (char *)out_buf, (GDExtensionInt)max_len);
    gdblood_destroy_string_safe(&str);
    return written;
}
void gdblood_sys_variant_from_string_name(void *out_var, const void *sn_ptr) {
    if (!out_var || !sn_ptr || !g_rt.from_type[GDEXTENSION_VARIANT_TYPE_STRING_NAME]) { return; }
    g_rt.from_type[GDEXTENSION_VARIANT_TYPE_STRING_NAME](out_var, (GDExtensionTypePtr)sn_ptr);
}
void gdblood_sys_variant_from_string_name_utf8(void *out_var, const uint8_t *utf8, size_t len) {
    if (!out_var || !g_rt.string_name_new_utf8 ||
        !g_rt.from_type[GDEXTENSION_VARIANT_TYPE_STRING_NAME]) {
        return;
    }
    gdblood_string_name_t sn = {{0}};
    g_rt.string_name_new_utf8(&sn, (const char *)(utf8 ? utf8 : (const uint8_t *)""), (GDExtensionInt)len);
    g_rt.from_type[GDEXTENSION_VARIANT_TYPE_STRING_NAME](out_var, &sn);
    gdblood_destroy_string_name_safe(&sn);
}
void gdblood_sys_variant_to_string_name(const void *var_ptr, void *out_sn) {
    if (!var_ptr || !out_sn || !g_rt.to_type[GDEXTENSION_VARIANT_TYPE_STRING_NAME]) { return; }
    g_rt.to_type[GDEXTENSION_VARIANT_TYPE_STRING_NAME](out_sn, (GDExtensionVariantPtr)var_ptr);
}
void gdblood_sys_variant_from_node_path_utf8(void *out_var, const uint8_t *utf8, size_t len) {
    if (!out_var || !g_rt.from_type[GDEXTENSION_VARIANT_TYPE_NODE_PATH]) { return; }
    gdblood_node_path_t np = {{0}};
    gdblood_sys_node_path_new_utf8(&np, utf8, len);
    g_rt.from_type[GDEXTENSION_VARIANT_TYPE_NODE_PATH](out_var, &np);
    gdblood_destroy_type_safe(GDEXTENSION_VARIANT_TYPE_NODE_PATH, &np);
}
void gdblood_sys_variant_from_rid(void *out_var, uint64_t rid) {
    if (!out_var || !g_rt.from_type[GDEXTENSION_VARIANT_TYPE_RID]) { return; }
    g_rt.from_type[GDEXTENSION_VARIANT_TYPE_RID](out_var, &rid);
}
uint64_t gdblood_sys_variant_to_rid(const void *var_ptr) {
    if (!var_ptr || !g_rt.to_type[GDEXTENSION_VARIANT_TYPE_RID]) { return 0; }
    uint64_t rid = 0;
    g_rt.to_type[GDEXTENSION_VARIANT_TYPE_RID](&rid, (GDExtensionVariantPtr)var_ptr);
    return rid;
}
void gdblood_sys_variant_from_vector2(void *out_var, float x, float y) {
    if (!out_var || !g_rt.from_type[GDEXTENSION_VARIANT_TYPE_VECTOR2]) { return; }
    gdblood_vec2_t v = {(gdblood_real_t)x, (gdblood_real_t)y};
    g_rt.from_type[GDEXTENSION_VARIANT_TYPE_VECTOR2](out_var, &v);
}
void gdblood_sys_variant_to_vector2(const void *var_ptr, float *out_x, float *out_y) {
    gdblood_vec2_t v = {0, 0};
    if (var_ptr && g_rt.to_type[GDEXTENSION_VARIANT_TYPE_VECTOR2]) {
        g_rt.to_type[GDEXTENSION_VARIANT_TYPE_VECTOR2](&v, (GDExtensionVariantPtr)var_ptr);
    }
    if (out_x) { *out_x = (float)v.x; }
    if (out_y) { *out_y = (float)v.y; }
}
void gdblood_sys_variant_from_vector3(void *out_var, float x, float y, float z) {
    if (!out_var || !g_rt.from_type[GDEXTENSION_VARIANT_TYPE_VECTOR3]) { return; }
    gdblood_vec3_t v = {(gdblood_real_t)x, (gdblood_real_t)y, (gdblood_real_t)z};
    g_rt.from_type[GDEXTENSION_VARIANT_TYPE_VECTOR3](out_var, &v);
}
void gdblood_sys_variant_to_vector3(const void *var_ptr, float *out_x, float *out_y, float *out_z) {
    gdblood_vec3_t v = {0, 0, 0};
    if (var_ptr && g_rt.to_type[GDEXTENSION_VARIANT_TYPE_VECTOR3]) {
        g_rt.to_type[GDEXTENSION_VARIANT_TYPE_VECTOR3](&v, (GDExtensionVariantPtr)var_ptr);
    }
    if (out_x) { *out_x = (float)v.x; }
    if (out_y) { *out_y = (float)v.y; }
    if (out_z) { *out_z = (float)v.z; }
}
void gdblood_sys_variant_from_color(void *out_var, float r, float g, float b, float a) {
    if (!out_var || !g_rt.from_type[GDEXTENSION_VARIANT_TYPE_COLOR]) { return; }
    gdblood_color_t c = {r, g, b, a};
    g_rt.from_type[GDEXTENSION_VARIANT_TYPE_COLOR](out_var, &c);
}
void gdblood_sys_variant_to_color(
    const void *var_ptr, float *out_r, float *out_g, float *out_b, float *out_a) {
    gdblood_color_t c = {0, 0, 0, 0};
    if (var_ptr && g_rt.to_type[GDEXTENSION_VARIANT_TYPE_COLOR]) {
        g_rt.to_type[GDEXTENSION_VARIANT_TYPE_COLOR](&c, (GDExtensionVariantPtr)var_ptr);
    }
    if (out_r) { *out_r = c.r; }
    if (out_g) { *out_g = c.g; }
    if (out_b) { *out_b = c.b; }
    if (out_a) { *out_a = c.a; }
}
void gdblood_sys_variant_from_object(void *out_var, void *object_ptr) {
    if (!out_var || !g_rt.from_type[GDEXTENSION_VARIANT_TYPE_OBJECT]) { return; }
    g_rt.from_type[GDEXTENSION_VARIANT_TYPE_OBJECT](out_var, &object_ptr);
}
void *gdblood_sys_variant_to_object(const void *var_ptr) {
    if (!var_ptr || !g_rt.to_type[GDEXTENSION_VARIANT_TYPE_OBJECT]) { return NULL; }
    void *obj = NULL;
    g_rt.to_type[GDEXTENSION_VARIANT_TYPE_OBJECT](&obj, (GDExtensionVariantPtr)var_ptr);
    return obj;
}

uint8_t gdblood_sys_variant_from_bytes(
    int32_t variant_type, void *out_var, const uint8_t *src, size_t len) {
    if (!out_var || variant_type < 0 || variant_type >= GDEXTENSION_VARIANT_TYPE_VARIANT_MAX) {
        return 0;
    }
    if (variant_type == GDEXTENSION_VARIANT_TYPE_NIL) {
        gdblood_sys_variant_new_nil(out_var);
        return 1;
    }
    uint32_t sz = k_variant_type_sizes[variant_type];
    if (!src || len < sz || sz > GDBLOOD_MAX_RAW_ARG_BYTES || !g_rt.from_type[variant_type]) {
        return 0;
    }
    _Alignas(8) uint8_t aligned[GDBLOOD_MAX_RAW_ARG_BYTES];
    memcpy(aligned, src, sz);
    g_rt.from_type[variant_type](out_var, aligned);
    return 1;
}

uint8_t gdblood_sys_variant_to_bytes(
    int32_t variant_type, const void *var_ptr, uint8_t *out_buf, size_t len) {
    if (!var_ptr || !out_buf || variant_type <= 0 ||
        variant_type >= GDEXTENSION_VARIANT_TYPE_VARIANT_MAX) {
        return 0;
    }
    uint32_t sz = k_variant_type_sizes[variant_type];
    if (len < sz || sz > GDBLOOD_MAX_RAW_ARG_BYTES || !g_rt.to_type[variant_type]) {
        return 0;
    }
    _Alignas(8) uint8_t aligned[GDBLOOD_MAX_RAW_ARG_BYTES];
    memset(aligned, 0, sz);
    g_rt.to_type[variant_type](aligned, (GDExtensionVariantPtr)var_ptr);
    memcpy(out_buf, aligned, sz);
    return 1;
}

uint8_t gdblood_sys_builtin_construct_default(
    int32_t variant_type, uint8_t *out_buf, size_t len) {
    if (!out_buf || variant_type <= 0 || variant_type >= GDEXTENSION_VARIANT_TYPE_VARIANT_MAX) {
        return 0;
    }
    uint32_t sz = k_variant_type_sizes[variant_type];
    if (len < sz || sz > GDBLOOD_MAX_RAW_ARG_BYTES || !g_rt.ctor_default[variant_type]) {
        return 0;
    }
    _Alignas(8) uint8_t aligned[GDBLOOD_MAX_RAW_ARG_BYTES];
    memset(aligned, 0, sz);
    g_rt.ctor_default[variant_type](aligned, NULL);
    memcpy(out_buf, aligned, sz);
    return 1;
}

uint8_t gdblood_sys_builtin_construct_copy(
    int32_t variant_type, uint8_t *out_buf, const uint8_t *src, size_t len) {
    if (!out_buf || !src || variant_type <= 0 || variant_type >= GDEXTENSION_VARIANT_TYPE_VARIANT_MAX) {
        return 0;
    }
    uint32_t sz = k_variant_type_sizes[variant_type];
    if (len < sz || sz > GDBLOOD_MAX_RAW_ARG_BYTES || !g_rt.ctor_copy[variant_type]) {
        return 0;
    }
    _Alignas(8) uint8_t aligned_src[GDBLOOD_MAX_RAW_ARG_BYTES];
    _Alignas(8) uint8_t aligned_dst[GDBLOOD_MAX_RAW_ARG_BYTES];
    memcpy(aligned_src, src, sz);
    memset(aligned_dst, 0, sz);
    GDExtensionConstTypePtr args[1] = {aligned_src};
    g_rt.ctor_copy[variant_type](aligned_dst, args);
    memcpy(out_buf, aligned_dst, sz);
    return 1;
}

int64_t gdblood_sys_variant_hash(const void *var_ptr) {
    return (var_ptr && g_rt.variant_hash) ? (int64_t)g_rt.variant_hash(var_ptr) : 0;
}
uint8_t gdblood_sys_variant_booleanize(const void *var_ptr) {
    return (var_ptr && g_rt.variant_booleanize) ? (uint8_t)g_rt.variant_booleanize(var_ptr) : 0;
}
void gdblood_sys_variant_duplicate(const void *src_var, void *out_var, uint8_t deep) {
    if (src_var && out_var && g_rt.variant_duplicate) {
        g_rt.variant_duplicate(src_var, out_var, deep ? 1 : 0);
    }
}
int64_t gdblood_sys_variant_stringify_last(const void *var_ptr) {
    if (!var_ptr || !g_rt.variant_stringify) {
        return gdblood_capture_godot_string_utf8(NULL);
    }
    gdblood_string_t str = {{0}};
    g_rt.variant_stringify(var_ptr, &str);
    int64_t len = gdblood_capture_godot_string_utf8(&str);
    gdblood_destroy_string_safe(&str);
    return len;
}
int64_t gdblood_sys_variant_get_type_name_last(int32_t variant_type) {
    if (!g_rt.variant_get_type_name || variant_type < 0 ||
        variant_type >= GDEXTENSION_VARIANT_TYPE_VARIANT_MAX) {
        return gdblood_capture_godot_string_utf8(NULL);
    }
    gdblood_string_t str = {{0}};
    g_rt.variant_get_type_name((GDExtensionVariantType)variant_type, &str);
    int64_t len = gdblood_capture_godot_string_utf8(&str);
    gdblood_destroy_string_safe(&str);
    return len;
}
uint8_t gdblood_sys_variant_can_convert(int32_t from_type, int32_t to_type) {
    if (!g_rt.variant_can_convert) { return 0; }
    return (uint8_t)g_rt.variant_can_convert(
        (GDExtensionVariantType)from_type, (GDExtensionVariantType)to_type);
}
uint8_t gdblood_sys_variant_can_convert_strict(int32_t from_type, int32_t to_type) {
    if (!g_rt.variant_can_convert_strict) { return 0; }
    return (uint8_t)g_rt.variant_can_convert_strict(
        (GDExtensionVariantType)from_type, (GDExtensionVariantType)to_type);
}
uint8_t gdblood_sys_variant_evaluate(
    int32_t op, const void *a_var, const void *b_var, void *out_var) {
    if (!g_rt.variant_evaluate || !a_var || !b_var || !out_var) { return 0; }
    GDExtensionBool valid = 0;
    g_rt.variant_evaluate((GDExtensionVariantOperator)op, a_var, b_var, out_var, &valid);
    return (uint8_t)valid;
}
int32_t gdblood_sys_variant_call_method(
    void *self_var,
    const uint8_t *method_name, size_t method_len,
    const void *const *var_args, int64_t arg_count,
    void *ret_var) {
    if (!g_rt.variant_call || !self_var || !method_name) {
        return (int32_t)GDEXTENSION_CALL_ERROR_INVALID_METHOD;
    }
    const gdblood_string_name_t *sn = gdblood_intern_string_name(method_name, method_len);
    gdblood_string_name_t tmp_sn = {{0}};
    if (!sn) {
        g_rt.string_name_new_utf8(&tmp_sn, (const char *)method_name, (GDExtensionInt)method_len);
        sn = &tmp_sn;
    }
    GDExtensionCallError err;
    memset(&err, 0, sizeof(err));
    g_rt.variant_call(
        self_var, sn, (const GDExtensionConstVariantPtr *)var_args,
        (GDExtensionInt)arg_count, ret_var, &err);
    if (sn == &tmp_sn) {
        gdblood_destroy_string_name_safe(&tmp_sn);
    }
    return (int32_t)err.error;
}

// --- Array, Dictionary, Packed*Array ---

void gdblood_sys_array_new(void *out_array) {
    if (out_array && g_rt.ctor_default[GDEXTENSION_VARIANT_TYPE_ARRAY]) {
        memset(out_array, 0, sizeof(gdblood_array_t));
        g_rt.ctor_default[GDEXTENSION_VARIANT_TYPE_ARRAY](out_array, NULL);
    }
}
void gdblood_sys_array_destroy(void *array_ptr) {
    gdblood_destroy_type_safe(GDEXTENSION_VARIANT_TYPE_ARRAY, array_ptr);
}
int64_t gdblood_sys_array_size(const void *array_ptr) {
    GDExtensionPtrBuiltInMethod fn = g_rt.bm_container_size[GDEXTENSION_VARIANT_TYPE_ARRAY];
    if (!array_ptr || !fn) { return 0; }
    int64_t n = 0;
    fn((GDExtensionTypePtr)array_ptr, NULL, &n, 0);
    return n;
}
void gdblood_sys_array_clear(void *array_ptr) {
    GDExtensionPtrBuiltInMethod fn = g_rt.bm_container_clear[GDEXTENSION_VARIANT_TYPE_ARRAY];
    if (array_ptr && fn) {
        fn(array_ptr, NULL, NULL, 0);
    }
}
int64_t gdblood_sys_array_resize(void *array_ptr, int64_t new_size) {
    GDExtensionPtrBuiltInMethod fn = g_rt.bm_container_resize[GDEXTENSION_VARIANT_TYPE_ARRAY];
    if (!array_ptr || !fn) { return -1; }
    GDExtensionConstTypePtr args[1] = {&new_size};
    int64_t rc = 0;
    fn(array_ptr, args, &rc, 1);
    return rc;
}
uint8_t gdblood_sys_array_get_variant(const void *array_ptr, int64_t index, void *out_var) {
    if (!array_ptr || !out_var || index < 0 || !g_rt.array_operator_index_const) { return 0; }
    if (index >= gdblood_sys_array_size(array_ptr)) { return 0; }
    GDExtensionVariantPtr slot = g_rt.array_operator_index_const(array_ptr, (GDExtensionInt)index);
    if (!slot) { return 0; }
    gdblood_sys_variant_new_copy(out_var, slot);
    return 1;
}
uint8_t gdblood_sys_array_set_variant(void *array_ptr, int64_t index, const void *val_var) {
    if (!array_ptr || !val_var || index < 0 || !g_rt.array_operator_index) { return 0; }
    if (index >= gdblood_sys_array_size(array_ptr)) { return 0; }
    GDExtensionVariantPtr slot = g_rt.array_operator_index(array_ptr, (GDExtensionInt)index);
    if (!slot) { return 0; }
    gdblood_destroy_variant_safe((gdblood_variant_t *)slot);
    gdblood_sys_variant_new_copy(slot, val_var);
    return 1;
}
void gdblood_sys_array_push_variant(void *array_ptr, const void *val_var) {
    if (!array_ptr || !val_var || !g_rt.bm_array_push_back) { return; }
    GDExtensionConstTypePtr args[1] = {val_var};
    g_rt.bm_array_push_back(array_ptr, args, NULL, 1);
}
void gdblood_sys_array_set_typed(
    void *array_ptr, int32_t elem_type,
    const uint8_t *class_name, size_t class_len,
    const void *script_var) {
    if (!array_ptr || !g_rt.array_set_typed) { return; }
    gdblood_string_name_t cls_sn = {{0}};
    g_rt.string_name_new_utf8(
        &cls_sn, (const char *)(class_name ? class_name : (const uint8_t *)""), (GDExtensionInt)class_len);
    gdblood_variant_t nil_var = {{0}};
    const void *script_ptr = script_var;
    if (!script_ptr) {
        g_rt.variant_new_nil(&nil_var);
        script_ptr = &nil_var;
    }
    g_rt.array_set_typed(array_ptr, (GDExtensionVariantType)elem_type, &cls_sn, script_ptr);
    if (script_ptr == &nil_var) {
        gdblood_destroy_variant_safe(&nil_var);
    }
    gdblood_destroy_string_name_safe(&cls_sn);
}
void gdblood_sys_array_ref(void *dst_array, const void *src_array) {
    if (dst_array && src_array && g_rt.array_ref) {
        g_rt.array_ref(dst_array, src_array);
    }
}

void gdblood_sys_dictionary_new(void *out_dict) {
    if (out_dict && g_rt.ctor_default[GDEXTENSION_VARIANT_TYPE_DICTIONARY]) {
        memset(out_dict, 0, sizeof(gdblood_dictionary_t));
        g_rt.ctor_default[GDEXTENSION_VARIANT_TYPE_DICTIONARY](out_dict, NULL);
    }
}
void gdblood_sys_dictionary_destroy(void *dict_ptr) {
    gdblood_destroy_type_safe(GDEXTENSION_VARIANT_TYPE_DICTIONARY, dict_ptr);
}
int64_t gdblood_sys_dictionary_size(const void *dict_ptr) {
    GDExtensionPtrBuiltInMethod fn = g_rt.bm_container_size[GDEXTENSION_VARIANT_TYPE_DICTIONARY];
    if (!dict_ptr || !fn) { return 0; }
    int64_t n = 0;
    fn((GDExtensionTypePtr)dict_ptr, NULL, &n, 0);
    return n;
}
void gdblood_sys_dictionary_clear(void *dict_ptr) {
    GDExtensionPtrBuiltInMethod fn = g_rt.bm_container_clear[GDEXTENSION_VARIANT_TYPE_DICTIONARY];
    if (dict_ptr && fn) {
        fn(dict_ptr, NULL, NULL, 0);
    }
}
uint8_t gdblood_sys_dictionary_has(const void *dict_ptr, const void *key_var) {
    if (!dict_ptr || !key_var || !g_rt.bm_dict_has) { return 0; }
    GDExtensionConstTypePtr args[1] = {key_var};
    GDExtensionBool found = 0;
    g_rt.bm_dict_has((GDExtensionTypePtr)dict_ptr, args, &found, 1);
    return (uint8_t)found;
}
uint8_t gdblood_sys_dictionary_get_variant(const void *dict_ptr, const void *key_var, void *out_var) {
    if (!dict_ptr || !key_var || !out_var || !g_rt.dictionary_operator_index_const) { return 0; }
    if (!gdblood_sys_dictionary_has(dict_ptr, key_var)) { return 0; }
    GDExtensionVariantPtr slot = g_rt.dictionary_operator_index_const(dict_ptr, key_var);
    if (!slot) { return 0; }
    gdblood_sys_variant_new_copy(out_var, slot);
    return 1;
}
uint8_t gdblood_sys_dictionary_set_variant(void *dict_ptr, const void *key_var, const void *val_var) {
    if (!dict_ptr || !key_var || !val_var || !g_rt.dictionary_operator_index) { return 0; }
    GDExtensionVariantPtr slot = g_rt.dictionary_operator_index(dict_ptr, key_var);
    if (!slot) { return 0; }
    gdblood_destroy_variant_safe((gdblood_variant_t *)slot);
    gdblood_sys_variant_new_copy(slot, val_var);
    return 1;
}
void gdblood_sys_dictionary_set_typed(
    void *dict_ptr,
    int32_t key_type, const uint8_t *key_class, size_t key_class_len, const void *key_script,
    int32_t val_type, const uint8_t *val_class, size_t val_class_len, const void *val_script) {
    if (!dict_ptr || !g_rt.dictionary_set_typed) { return; }
    gdblood_string_name_t k_sn = {{0}};
    gdblood_string_name_t v_sn = {{0}};
    g_rt.string_name_new_utf8(&k_sn, (const char *)(key_class ? key_class : (const uint8_t *)""), (GDExtensionInt)key_class_len);
    g_rt.string_name_new_utf8(&v_sn, (const char *)(val_class ? val_class : (const uint8_t *)""), (GDExtensionInt)val_class_len);
    gdblood_variant_t nil_var = {{0}};
    if (!key_script || !val_script) {
        g_rt.variant_new_nil(&nil_var);
    }
    g_rt.dictionary_set_typed(
        dict_ptr,
        (GDExtensionVariantType)key_type, &k_sn, key_script ? key_script : &nil_var,
        (GDExtensionVariantType)val_type, &v_sn, val_script ? val_script : &nil_var);
    if (!key_script || !val_script) {
        gdblood_destroy_variant_safe(&nil_var);
    }
    gdblood_destroy_string_name_safe(&k_sn);
    gdblood_destroy_string_name_safe(&v_sn);
}

uint8_t gdblood_sys_packed_new(int32_t variant_type, void *out_packed) {
    if (!out_packed || gdblood_packed_slot(variant_type) < 0 || !g_rt.ctor_default[variant_type]) {
        return 0;
    }
    memset(out_packed, 0, sizeof(gdblood_packed_array_t));
    g_rt.ctor_default[variant_type](out_packed, NULL);
    return 1;
}
void gdblood_sys_packed_destroy(int32_t variant_type, void *packed_ptr) {
    if (gdblood_packed_slot(variant_type) >= 0) {
        gdblood_destroy_type_safe(variant_type, packed_ptr);
    }
}
int64_t gdblood_sys_packed_size(int32_t variant_type, const void *packed_ptr) {
    if (!packed_ptr || gdblood_packed_slot(variant_type) < 0) { return 0; }
    GDExtensionPtrBuiltInMethod fn = g_rt.bm_container_size[variant_type];
    if (!fn) { return 0; }
    int64_t n = 0;
    fn((GDExtensionTypePtr)packed_ptr, NULL, &n, 0);
    return n;
}
int64_t gdblood_sys_packed_resize(int32_t variant_type, void *packed_ptr, int64_t new_size) {
    if (!packed_ptr || gdblood_packed_slot(variant_type) < 0) { return -1; }
    GDExtensionPtrBuiltInMethod fn = g_rt.bm_container_resize[variant_type];
    if (!fn) { return -1; }
    GDExtensionConstTypePtr args[1] = {&new_size};
    int64_t rc = 0;
    fn(packed_ptr, args, &rc, 1);
    return rc;
}
void gdblood_sys_packed_clear(int32_t variant_type, void *packed_ptr) {
    if (!packed_ptr || gdblood_packed_slot(variant_type) < 0) { return; }
    GDExtensionPtrBuiltInMethod fn = g_rt.bm_container_clear[variant_type];
    if (fn) {
        fn(packed_ptr, NULL, NULL, 0);
    }
}
int64_t gdblood_sys_packed_copy_out(
    int32_t variant_type, const void *packed_ptr, uint8_t *out_buf, size_t max_bytes) {
    int slot = gdblood_packed_slot(variant_type);
    size_t elem_sz = gdblood_packed_elem_size(variant_type);
    if (slot < 0 || elem_sz == 0 || !packed_ptr || !out_buf || !g_rt.packed_idx_const[slot]) {
        return 0;
    }
    int64_t count = gdblood_sys_packed_size(variant_type, packed_ptr);
    if (count <= 0) { return 0; }
    size_t total = (size_t)count * elem_sz;
    size_t n = total < max_bytes ? total : max_bytes;
    if (n > 0) {
        const uint8_t *data = g_rt.packed_idx_const[slot](packed_ptr, 0);
        if (!data) { return 0; }
        memcpy(out_buf, data, n);
    }
    return (int64_t)n;
}
int64_t gdblood_sys_packed_copy_in(
    int32_t variant_type, void *packed_ptr, const uint8_t *src_buf, size_t byte_len) {
    int slot = gdblood_packed_slot(variant_type);
    size_t elem_sz = gdblood_packed_elem_size(variant_type);
    if (slot < 0 || elem_sz == 0 || !packed_ptr || !g_rt.packed_idx[slot]) {
        return -1;
    }
    int64_t count = (int64_t)(byte_len / elem_sz);
    if (gdblood_sys_packed_resize(variant_type, packed_ptr, count) != 0) {
        return -1;
    }
    size_t copy_bytes = (size_t)count * elem_sz;
    if (copy_bytes > 0 && src_buf) {
        uint8_t *data = g_rt.packed_idx[slot](packed_ptr, 0);
        if (!data) { return -1; }
        memcpy(data, src_buf, copy_bytes);
    }
    return count;
}

// --- ClassDB, Object, RefCounted, Instance Binding, Editor ---

void *gdblood_sys_get_singleton(const uint8_t *name, size_t name_len) {
    if (!g_rt.global_get_singleton || !g_rt.string_name_new_utf8) {
        return NULL;
    }
    const gdblood_string_name_t *cached = gdblood_intern_string_name(name, name_len);
    if (cached) {
        return g_rt.global_get_singleton(cached);
    }
    gdblood_string_name_t sn = {{0}};
    g_rt.string_name_new_utf8(&sn, (const char *)(name ? name : (const uint8_t *)""), (GDExtensionInt)name_len);
    void *obj = g_rt.global_get_singleton(&sn);
    gdblood_destroy_string_name_safe(&sn);
    return obj;
}

void *gdblood_sys_get_method_bind(
    const uint8_t *class_name, size_t class_len,
    const uint8_t *method_name, size_t method_len,
    int64_t hash) {
    if (!g_rt.classdb_get_method_bind || !g_rt.string_name_new_utf8 || !class_name || !method_name) {
        return NULL;
    }
    gdblood_tls_state_t *tls = gdblood_get_tls();
    int cacheable = (tls != NULL && class_len < GDBLOOD_MAX_NAME_BYTES && method_len < GDBLOOD_MAX_NAME_BYTES);
    uint64_t kh = 0;
    if (cacheable) {
        if (GDBLOOD_UNLIKELY(tls->mb_cap == 0)) {
            cacheable = gdblood_mb_cache_grow(tls, GDBLOOD_MB_CACHE_INIT_CAP);
        } else if (GDBLOOD_UNLIKELY((tls->mb_count + 1) * 10 >= tls->mb_cap * 7)) {
            gdblood_mb_cache_grow(tls, tls->mb_cap * 2);
        }
    }
    if (cacheable) {
        kh = gdblood_hash_bytes(class_name, class_len, (uint64_t)hash);
        kh = gdblood_hash_bytes(method_name, method_len, kh);
        uint64_t mask = tls->mb_cap - 1;
        uint64_t idx = kh & mask;
        for (uint64_t probe = 0; probe < tls->mb_cap; ++probe) {
            gdblood_mb_cache_entry_t *e = &tls->mb_entries[(idx + probe) & mask];
            if (!e->occupied) {
                break;
            }
            if (e->key_hash == kh && e->hash == hash &&
                e->class_len == class_len && e->method_len == method_len &&
                memcmp(e->class_name, class_name, class_len) == 0 &&
                memcmp(e->method_name, method_name, method_len) == 0) {
                tls->mb_hits++;
                return e->method_bind;
            }
        }
    }

    const gdblood_string_name_t *cls_cached = gdblood_intern_string_name(class_name, class_len);
    const gdblood_string_name_t *mth_cached = gdblood_intern_string_name(method_name, method_len);
    gdblood_string_name_t cls_tmp = {{0}};
    gdblood_string_name_t mth_tmp = {{0}};
    if (!cls_cached) {
        g_rt.string_name_new_utf8(&cls_tmp, (const char *)class_name, (GDExtensionInt)class_len);
        cls_cached = &cls_tmp;
    }
    if (!mth_cached) {
        g_rt.string_name_new_utf8(&mth_tmp, (const char *)method_name, (GDExtensionInt)method_len);
        mth_cached = &mth_tmp;
    }
    void *mb = (void *)g_rt.classdb_get_method_bind(cls_cached, mth_cached, (GDExtensionInt)hash);
    if (cls_cached == &cls_tmp) { gdblood_destroy_string_name_safe(&cls_tmp); }
    if (mth_cached == &mth_tmp) { gdblood_destroy_string_name_safe(&mth_tmp); }

    if (cacheable && mb && tls->mb_cap > 0) {
        uint64_t mask = tls->mb_cap - 1;
        uint64_t idx = kh & mask;
        for (uint64_t probe = 0; probe < tls->mb_cap; ++probe) {
            gdblood_mb_cache_entry_t *e = &tls->mb_entries[(idx + probe) & mask];
            if (!e->occupied) {
                e->occupied = 1;
                e->key_hash = kh;
                e->class_len = class_len;
                e->method_len = method_len;
                memcpy(e->class_name, class_name, class_len);
                e->class_name[class_len] = '\0';
                memcpy(e->method_name, method_name, method_len);
                e->method_name[method_len] = '\0';
                e->hash = hash;
                e->method_bind = mb;
                tls->mb_count++;
                break;
            }
        }
    }
    return mb;
}

void *gdblood_sys_get_method_bind_slot(
    uint32_t slot,
    const uint8_t *class_name, size_t class_len,
    const uint8_t *method_name, size_t method_len,
    int64_t hash) {
    gdblood_tls_state_t *tls = gdblood_get_tls();
    if (GDBLOOD_LIKELY(tls != NULL && slot < tls->mb_slots_cap && tls->mb_slots[slot] != NULL)) {
        tls->mb_slot_hits++;
        return tls->mb_slots[slot];
    }
    void *mb = gdblood_sys_get_method_bind(class_name, class_len, method_name, method_len, hash);
    if (mb && tls && gdblood_ensure_ptr_slots(&tls->mb_slots, &tls->mb_slots_cap, slot)) {
        tls->mb_slots[slot] = mb;
    }
    return mb;
}

void *gdblood_sys_get_class_tag(const uint8_t *class_name, size_t class_len) {
    if (!g_rt.classdb_get_class_tag || !class_name) {
        return NULL;
    }
    const gdblood_string_name_t *cached = gdblood_intern_string_name(class_name, class_len);
    if (cached) {
        return g_rt.classdb_get_class_tag(cached);
    }
    gdblood_string_name_t sn = {{0}};
    g_rt.string_name_new_utf8(&sn, (const char *)class_name, (GDExtensionInt)class_len);
    void *tag = g_rt.classdb_get_class_tag(&sn);
    gdblood_destroy_string_name_safe(&sn);
    return tag;
}

void *gdblood_sys_get_class_tag_slot(uint32_t slot, const uint8_t *class_name, size_t class_len) {
    gdblood_tls_state_t *tls = gdblood_get_tls();
    if (GDBLOOD_LIKELY(tls != NULL && slot < tls->class_tag_slots_cap && tls->class_tag_slots[slot] != NULL)) {
        return tls->class_tag_slots[slot];
    }
    void *tag = gdblood_sys_get_class_tag(class_name, class_len);
    if (tag && tls && gdblood_ensure_ptr_slots(&tls->class_tag_slots, &tls->class_tag_slots_cap, slot)) {
        tls->class_tag_slots[slot] = tag;
    }
    return tag;
}

static GDExtensionPtrUtilityFunction gdblood_get_utility_slot(
    uint32_t slot, const uint8_t *name, size_t name_len, int64_t hash) {
    gdblood_tls_state_t *tls = gdblood_get_tls();
    if (GDBLOOD_LIKELY(tls != NULL && slot < tls->util_slots_cap && tls->util_slots[slot] != NULL)) {
        return tls->util_slots[slot];
    }
    if (!g_rt.variant_get_ptr_utility_function || !name) {
        return NULL;
    }
    const gdblood_string_name_t *cached = gdblood_intern_string_name(name, name_len);
    gdblood_string_name_t tmp = {{0}};
    if (!cached) {
        g_rt.string_name_new_utf8(&tmp, (const char *)name, (GDExtensionInt)name_len);
        cached = &tmp;
    }
    GDExtensionPtrUtilityFunction fn = g_rt.variant_get_ptr_utility_function(cached, (GDExtensionInt)hash);
    if (cached == &tmp) { gdblood_destroy_string_name_safe(&tmp); }
    if (fn && tls && gdblood_ensure_ptr_slots((void ***)&tls->util_slots, &tls->util_slots_cap, slot)) {
        tls->util_slots[slot] = fn;
    }
    return fn;
}

static GDExtensionPtrBuiltInMethod gdblood_get_builtin_method_slot(
    uint32_t slot, int32_t variant_type, const uint8_t *name, size_t name_len, int64_t hash) {
    gdblood_tls_state_t *tls = gdblood_get_tls();
    if (GDBLOOD_LIKELY(tls != NULL && slot < tls->builtin_slots_cap && tls->builtin_slots[slot] != NULL)) {
        return tls->builtin_slots[slot];
    }
    if (!g_rt.variant_get_ptr_builtin_method || !name ||
        variant_type <= 0 || variant_type >= GDEXTENSION_VARIANT_TYPE_VARIANT_MAX) {
        return NULL;
    }
    const gdblood_string_name_t *cached = gdblood_intern_string_name(name, name_len);
    gdblood_string_name_t tmp = {{0}};
    if (!cached) {
        g_rt.string_name_new_utf8(&tmp, (const char *)name, (GDExtensionInt)name_len);
        cached = &tmp;
    }
    GDExtensionPtrBuiltInMethod fn = g_rt.variant_get_ptr_builtin_method(
        (GDExtensionVariantType)variant_type, cached, (GDExtensionInt)hash);
    if (cached == &tmp) { gdblood_destroy_string_name_safe(&tmp); }
    if (fn && tls && gdblood_ensure_ptr_slots((void ***)&tls->builtin_slots, &tls->builtin_slots_cap, slot)) {
        tls->builtin_slots[slot] = fn;
    }
    return fn;
}

void *gdblood_sys_construct_object(const uint8_t *class_name, size_t class_len) {
    if (!g_rt.classdb_construct_object3 || !g_rt.string_name_new_utf8 || !class_name) {
        return NULL;
    }
    const gdblood_string_name_t *cached = gdblood_intern_string_name(class_name, class_len);
    if (cached) {
        return g_rt.classdb_construct_object3(cached);
    }
    gdblood_string_name_t cls_sn = {{0}};
    g_rt.string_name_new_utf8(&cls_sn, (const char *)class_name, (GDExtensionInt)class_len);
    void *obj = g_rt.classdb_construct_object3(&cls_sn);
    gdblood_destroy_string_name_safe(&cls_sn);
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
    if (!g_rt.object_set_instance || !g_rt.string_name_new_utf8 || !object_ptr || !class_name) {
        return;
    }
    const gdblood_string_name_t *cached = gdblood_intern_string_name(class_name, class_len);
    if (cached) {
        g_rt.object_set_instance(object_ptr, cached, instance);
        return;
    }
    gdblood_string_name_t cls_sn = {{0}};
    g_rt.string_name_new_utf8(&cls_sn, (const char *)class_name, (GDExtensionInt)class_len);
    g_rt.object_set_instance(object_ptr, &cls_sn, instance);
    gdblood_destroy_string_name_safe(&cls_sn);
}

void *gdblood_sys_object_cast_to(void *object_ptr, void *class_tag) {
    if (!object_ptr || !class_tag || !g_rt.object_cast_to) {
        return NULL;
    }
    return g_rt.object_cast_to(object_ptr, class_tag);
}

void *gdblood_sys_object_cast_to_class_slot(
    void *object_ptr, uint32_t slot, const uint8_t *class_name, size_t class_len) {
    if (!object_ptr || !g_rt.object_cast_to) {
        return NULL;
    }
    void *tag = gdblood_sys_get_class_tag_slot(slot, class_name, class_len);
    return tag ? g_rt.object_cast_to(object_ptr, tag) : NULL;
}

uint64_t gdblood_sys_object_get_instance_id(const void *object_ptr) {
    return (object_ptr && g_rt.object_get_instance_id)
        ? (uint64_t)g_rt.object_get_instance_id(object_ptr) : 0;
}

void *gdblood_sys_object_get_instance_from_id(uint64_t instance_id) {
    return (instance_id != 0 && g_rt.object_get_instance_from_id)
        ? g_rt.object_get_instance_from_id((GDObjectInstanceID)instance_id) : NULL;
}

int64_t gdblood_sys_object_get_class_name_last(const void *object_ptr) {
    if (!object_ptr || !g_rt.object_get_class_name) {
        return gdblood_capture_godot_string_utf8(NULL);
    }
    gdblood_string_name_t sn = {{0}};
    if (!g_rt.object_get_class_name(object_ptr, g_rt.library, &sn)) {
        return gdblood_capture_godot_string_utf8(NULL);
    }
    int64_t len = gdblood_capture_string_name_utf8(&sn);
    gdblood_destroy_string_name_safe(&sn);
    return len;
}

void *gdblood_sys_object_get_instance_binding(
    void *object_ptr, void *token, const void *callbacks) {
    if (!object_ptr || !g_rt.object_get_instance_binding) { return NULL; }
    return g_rt.object_get_instance_binding(
        object_ptr, token, (const GDExtensionInstanceBindingCallbacks *)callbacks);
}

void gdblood_sys_object_set_instance_binding(
    void *object_ptr, void *token, void *binding, const void *callbacks) {
    if (!object_ptr || !g_rt.object_set_instance_binding) { return; }
    g_rt.object_set_instance_binding(
        object_ptr, token, binding, (const GDExtensionInstanceBindingCallbacks *)callbacks);
}

void gdblood_sys_object_free_instance_binding(void *object_ptr, void *token) {
    if (!object_ptr || !g_rt.object_free_instance_binding) { return; }
    g_rt.object_free_instance_binding(object_ptr, token);
}

void *gdblood_sys_ref_get_object(const void *ref_ptr) {
    return (ref_ptr && g_rt.ref_get_object) ? g_rt.ref_get_object(ref_ptr) : NULL;
}
void gdblood_sys_ref_set_object(void *ref_ptr, void *object_ptr) {
    if (ref_ptr && g_rt.ref_set_object) {
        g_rt.ref_set_object(ref_ptr, object_ptr);
    }
}
static inline uint8_t gdblood_ptrcall_bool_0_raw(const void *method_bind, void *object_ptr) {
    if (GDBLOOD_UNLIKELY(!g_rt.object_ptrcall || !method_bind || !object_ptr)) { return 0; }
    GDExtensionBool ret = 0;
    g_rt.object_ptrcall((GDExtensionMethodBindPtr)method_bind, object_ptr, NULL, &ret);
    return (uint8_t)ret;
}

static inline int64_t gdblood_ptrcall_i64_0_raw(const void *method_bind, void *object_ptr) {
    if (GDBLOOD_UNLIKELY(!g_rt.object_ptrcall || !method_bind || !object_ptr)) { return 0; }
    int64_t ret = 0;
    g_rt.object_ptrcall((GDExtensionMethodBindPtr)method_bind, object_ptr, NULL, &ret);
    return ret;
}

uint8_t gdblood_sys_refcounted_init_ref(void *object_ptr) {
    if (!g_rt.mb_ref_init_ref) {
        g_rt.mb_ref_init_ref = gdblood_sys_get_method_bind(
            (const uint8_t *)"RefCounted", 10, (const uint8_t *)"init_ref", 8, GDBLOOD_HASH_REFCOUNTED_INIT_REF);
    }
    return gdblood_ptrcall_bool_0_raw(g_rt.mb_ref_init_ref, object_ptr);
}
uint8_t gdblood_sys_refcounted_reference(void *object_ptr) {
    if (!g_rt.mb_ref_reference) {
        g_rt.mb_ref_reference = gdblood_sys_get_method_bind(
            (const uint8_t *)"RefCounted", 10, (const uint8_t *)"reference", 9, GDBLOOD_HASH_REFCOUNTED_REFERENCE);
    }
    return gdblood_ptrcall_bool_0_raw(g_rt.mb_ref_reference, object_ptr);
}
uint8_t gdblood_sys_refcounted_unreference(void *object_ptr) {
    if (!g_rt.mb_ref_unreference) {
        g_rt.mb_ref_unreference = gdblood_sys_get_method_bind(
            (const uint8_t *)"RefCounted", 10, (const uint8_t *)"unreference", 11, GDBLOOD_HASH_REFCOUNTED_UNREFERENCE);
    }
    return gdblood_ptrcall_bool_0_raw(g_rt.mb_ref_unreference, object_ptr);
}
int64_t gdblood_sys_refcounted_get_reference_count(void *object_ptr) {
    if (!g_rt.mb_ref_get_count) {
        g_rt.mb_ref_get_count = gdblood_sys_get_method_bind(
            (const uint8_t *)"RefCounted", 10, (const uint8_t *)"get_reference_count", 19, GDBLOOD_HASH_REFCOUNTED_GET_REFERENCE_COUNT);
    }
    return gdblood_ptrcall_i64_0_raw(g_rt.mb_ref_get_count, object_ptr);
}

void gdblood_sys_editor_add_plugin(const uint8_t *class_name, size_t class_len) {
    if (!g_rt.editor_add_plugin || !class_name) { return; }
    gdblood_string_name_t sn = {{0}};
    g_rt.string_name_new_utf8(&sn, (const char *)class_name, (GDExtensionInt)class_len);
    g_rt.editor_add_plugin(&sn);
    gdblood_destroy_string_name_safe(&sn);
}
void gdblood_sys_editor_remove_plugin(const uint8_t *class_name, size_t class_len) {
    if (!g_rt.editor_remove_plugin || !class_name) { return; }
    gdblood_string_name_t sn = {{0}};
    g_rt.string_name_new_utf8(&sn, (const char *)class_name, (GDExtensionInt)class_len);
    g_rt.editor_remove_plugin(&sn);
    gdblood_destroy_string_name_safe(&sn);
}

// --- Slot-indexed ptrcall fast paths ---

static void gdblood_report_null_bind(const uint8_t *cls, size_t cls_len, const uint8_t *mth, size_t mth_len) {
    (void)cls; (void)cls_len; (void)mth; (void)mth_len;
    gdblood_report_internal_error("failed to resolve Godot MethodBind", "gdblood_sys_ptrcall_slot");
}

static inline void *gdblood_resolve_slot(
    uint32_t slot,
    const uint8_t *cls, size_t cls_len,
    const uint8_t *mth, size_t mth_len,
    int64_t hash) {
    gdblood_tls_state_t *tls = g_tls;
    if (GDBLOOD_LIKELY(tls != NULL && tls->epoch == g_rt.epoch &&
                      slot < tls->mb_slots_cap)) {
        void *mb = tls->mb_slots[slot];
        if (GDBLOOD_LIKELY(mb != NULL)) {
            tls->mb_slot_hits++;
            return mb;
        }
    }
    void *mb = gdblood_sys_get_method_bind_slot(slot, cls, cls_len, mth, mth_len, hash);
    if (GDBLOOD_UNLIKELY(!mb)) {
        gdblood_report_null_bind(cls, cls_len, mth, mth_len);
    }
    return mb;
}

static inline void gdblood_ptrcall_raw(
    void *mb, void *object_ptr,
    const GDExtensionConstTypePtr *args, void *ret) {
    g_rt.object_ptrcall((GDExtensionMethodBindPtr)mb, object_ptr, args, ret);
}

void gdblood_sys_ptrcall_slot_void_0(
    uint32_t slot, const uint8_t *cls, size_t cls_len, const uint8_t *mth, size_t mth_len,
    int64_t hash, void *object_ptr) {
    if (GDBLOOD_UNLIKELY(!g_rt.object_ptrcall || !object_ptr)) { return; }
    void *mb = gdblood_resolve_slot(slot, cls, cls_len, mth, mth_len, hash);
    if (GDBLOOD_UNLIKELY(!mb)) { return; }
    gdblood_ptrcall_raw(mb, object_ptr, NULL, NULL);
}
void gdblood_sys_ptrcall_slot_void_f64(
    uint32_t slot, const uint8_t *cls, size_t cls_len, const uint8_t *mth, size_t mth_len,
    int64_t hash, void *object_ptr, double value) {
    if (GDBLOOD_UNLIKELY(!g_rt.object_ptrcall || !object_ptr)) { return; }
    void *mb = gdblood_resolve_slot(slot, cls, cls_len, mth, mth_len, hash);
    if (GDBLOOD_UNLIKELY(!mb)) { return; }
    GDExtensionConstTypePtr args[1] = {&value};
    gdblood_ptrcall_raw(mb, object_ptr, args, NULL);
}
double gdblood_sys_ptrcall_slot_f64_0(
    uint32_t slot, const uint8_t *cls, size_t cls_len, const uint8_t *mth, size_t mth_len,
    int64_t hash, void *object_ptr) {
    if (GDBLOOD_UNLIKELY(!g_rt.object_ptrcall || !object_ptr)) { return 0.0; }
    void *mb = gdblood_resolve_slot(slot, cls, cls_len, mth, mth_len, hash);
    if (GDBLOOD_UNLIKELY(!mb)) { return 0.0; }
    double ret = 0.0;
    gdblood_ptrcall_raw(mb, object_ptr, NULL, &ret);
    return ret;
}
void gdblood_sys_ptrcall_slot_void_i64(
    uint32_t slot, const uint8_t *cls, size_t cls_len, const uint8_t *mth, size_t mth_len,
    int64_t hash, void *object_ptr, int64_t value) {
    if (GDBLOOD_UNLIKELY(!g_rt.object_ptrcall || !object_ptr)) { return; }
    void *mb = gdblood_resolve_slot(slot, cls, cls_len, mth, mth_len, hash);
    if (GDBLOOD_UNLIKELY(!mb)) { return; }
    GDExtensionConstTypePtr args[1] = {&value};
    gdblood_ptrcall_raw(mb, object_ptr, args, NULL);
}
int64_t gdblood_sys_ptrcall_slot_i64_0(
    uint32_t slot, const uint8_t *cls, size_t cls_len, const uint8_t *mth, size_t mth_len,
    int64_t hash, void *object_ptr) {
    if (GDBLOOD_UNLIKELY(!g_rt.object_ptrcall || !object_ptr)) { return 0; }
    void *mb = gdblood_resolve_slot(slot, cls, cls_len, mth, mth_len, hash);
    if (GDBLOOD_UNLIKELY(!mb)) { return 0; }
    int64_t ret = 0;
    gdblood_ptrcall_raw(mb, object_ptr, NULL, &ret);
    return ret;
}
void gdblood_sys_ptrcall_slot_void_bool(
    uint32_t slot, const uint8_t *cls, size_t cls_len, const uint8_t *mth, size_t mth_len,
    int64_t hash, void *object_ptr, uint8_t value) {
    if (GDBLOOD_UNLIKELY(!g_rt.object_ptrcall || !object_ptr)) { return; }
    void *mb = gdblood_resolve_slot(slot, cls, cls_len, mth, mth_len, hash);
    if (GDBLOOD_UNLIKELY(!mb)) { return; }
    GDExtensionBool v = value ? 1 : 0;
    GDExtensionConstTypePtr args[1] = {&v};
    gdblood_ptrcall_raw(mb, object_ptr, args, NULL);
}
uint8_t gdblood_sys_ptrcall_slot_bool_0(
    uint32_t slot, const uint8_t *cls, size_t cls_len, const uint8_t *mth, size_t mth_len,
    int64_t hash, void *object_ptr) {
    if (GDBLOOD_UNLIKELY(!g_rt.object_ptrcall || !object_ptr)) { return 0; }
    void *mb = gdblood_resolve_slot(slot, cls, cls_len, mth, mth_len, hash);
    if (GDBLOOD_UNLIKELY(!mb)) { return 0; }
    GDExtensionBool ret = 0;
    gdblood_ptrcall_raw(mb, object_ptr, NULL, &ret);
    return (uint8_t)ret;
}
void gdblood_sys_ptrcall_slot_void_vec2(
    uint32_t slot, const uint8_t *cls, size_t cls_len, const uint8_t *mth, size_t mth_len,
    int64_t hash, void *object_ptr, float x, float y) {
    if (GDBLOOD_UNLIKELY(!g_rt.object_ptrcall || !object_ptr)) { return; }
    void *mb = gdblood_resolve_slot(slot, cls, cls_len, mth, mth_len, hash);
    if (GDBLOOD_UNLIKELY(!mb)) { return; }
    gdblood_vec2_t v = {(gdblood_real_t)x, (gdblood_real_t)y};
    GDExtensionConstTypePtr args[1] = {&v};
    gdblood_ptrcall_raw(mb, object_ptr, args, NULL);
}
void gdblood_sys_ptrcall_slot_void_vec3(
    uint32_t slot, const uint8_t *cls, size_t cls_len, const uint8_t *mth, size_t mth_len,
    int64_t hash, void *object_ptr, float x, float y, float z) {
    if (GDBLOOD_UNLIKELY(!g_rt.object_ptrcall || !object_ptr)) { return; }
    void *mb = gdblood_resolve_slot(slot, cls, cls_len, mth, mth_len, hash);
    if (GDBLOOD_UNLIKELY(!mb)) { return; }
    gdblood_vec3_t v = {(gdblood_real_t)x, (gdblood_real_t)y, (gdblood_real_t)z};
    GDExtensionConstTypePtr args[1] = {&v};
    gdblood_ptrcall_raw(mb, object_ptr, args, NULL);
}
void gdblood_sys_ptrcall_slot_void_color(
    uint32_t slot, const uint8_t *cls, size_t cls_len, const uint8_t *mth, size_t mth_len,
    int64_t hash, void *object_ptr, float r, float g, float b, float a) {
    if (GDBLOOD_UNLIKELY(!g_rt.object_ptrcall || !object_ptr)) { return; }
    void *mb = gdblood_resolve_slot(slot, cls, cls_len, mth, mth_len, hash);
    if (GDBLOOD_UNLIKELY(!mb)) { return; }
    gdblood_color_t c = {r, g, b, a};
    GDExtensionConstTypePtr args[1] = {&c};
    gdblood_ptrcall_raw(mb, object_ptr, args, NULL);
}
void *gdblood_sys_ptrcall_slot_obj_0(
    uint32_t slot, const uint8_t *cls, size_t cls_len, const uint8_t *mth, size_t mth_len,
    int64_t hash, void *object_ptr) {
    if (GDBLOOD_UNLIKELY(!g_rt.object_ptrcall || !object_ptr)) { return NULL; }
    void *mb = gdblood_resolve_slot(slot, cls, cls_len, mth, mth_len, hash);
    if (GDBLOOD_UNLIKELY(!mb)) { return NULL; }
    void *ret = NULL;
    gdblood_ptrcall_raw(mb, object_ptr, NULL, &ret);
    return ret;
}
void gdblood_sys_ptrcall_slot_void_obj(
    uint32_t slot, const uint8_t *cls, size_t cls_len, const uint8_t *mth, size_t mth_len,
    int64_t hash, void *object_ptr, void *arg_object) {
    if (GDBLOOD_UNLIKELY(!g_rt.object_ptrcall || !object_ptr)) { return; }
    void *mb = gdblood_resolve_slot(slot, cls, cls_len, mth, mth_len, hash);
    if (GDBLOOD_UNLIKELY(!mb)) { return; }
    GDExtensionConstTypePtr args[1] = {&arg_object};
    gdblood_ptrcall_raw(mb, object_ptr, args, NULL);
}

// --- Direct single-call generated-binding fast paths ---

static int32_t gdblood_ret_kind_size(int32_t ret_kind) {
    if (ret_kind < 0) {
        return (int32_t)sizeof(gdblood_variant_t);
    }
    if (ret_kind > 0 && ret_kind < GDEXTENSION_VARIANT_TYPE_VARIANT_MAX) {
        return (int32_t)k_variant_type_sizes[ret_kind];
    }
    return 0;
}

uint64_t gdblood_sys_ptrcall_slot_rid_0_fast(
    uint32_t slot, const uint8_t *cls, size_t cls_len, const uint8_t *mth, size_t mth_len,
    int64_t hash, void *object_ptr) {
    if (GDBLOOD_UNLIKELY(!g_rt.object_ptrcall || !object_ptr)) { return 0; }
    void *mb = gdblood_resolve_slot(slot, cls, cls_len, mth, mth_len, hash);
    if (GDBLOOD_UNLIKELY(!mb)) { return 0; }
    uint64_t ret = 0;
    gdblood_ptrcall_raw(mb, object_ptr, NULL, &ret);
    return ret;
}

uint8_t gdblood_sys_ptrcall_slot_return_0_fast(
    uint32_t slot, const uint8_t *cls, size_t cls_len, const uint8_t *mth, size_t mth_len,
    int64_t hash, void *object_ptr, int32_t ret_kind,
    uint8_t *out_buf, size_t out_cap) {
    int32_t sz = gdblood_ret_kind_size(ret_kind);
    if (GDBLOOD_UNLIKELY(!g_rt.object_ptrcall || !object_ptr || !out_buf ||
                         sz <= 0 || (int32_t)out_cap < sz ||
                         sz > GDBLOOD_MAX_RAW_ARG_BYTES)) {
        return 0;
    }
    void *mb = gdblood_resolve_slot(slot, cls, cls_len, mth, mth_len, hash);
    if (GDBLOOD_UNLIKELY(!mb)) { return 0; }
    _Alignas(8) uint8_t tmp[GDBLOOD_MAX_RAW_ARG_BYTES];
    gdblood_ptrcall_raw(mb, object_ptr, NULL, tmp);
    memcpy(out_buf, tmp, (size_t)sz);
    return 1;
}

static inline uint32_t gdblood_recent_text_slot(const uint8_t *text, size_t len) {
    uint32_t h = (uint32_t)len * 0x9e3779b1u;
    if (len >= 4) {
        uint32_t w0, w1;
        memcpy(&w0, text, 4);
        memcpy(&w1, text + len - 4, 4);
        h ^= w0 * 0x85ebca6bu;
        h ^= w1 * 0xc2b2ae35u;
    } else if (len > 0) {
        h ^= ((uint32_t)text[0] << 16) | ((uint32_t)text[len - 1] << 8);
    }
    return (h ^ (h >> 16)) & GDBLOOD_RECENT_NAME_MASK;
}

static inline uint32_t gdblood_recent_raw_slot(uint64_t raw_bits) {
    uint64_t h = raw_bits * 0x9e3779b97f4a7c15ULL;
    return (uint32_t)((h ^ (h >> 32)) & GDBLOOD_RECENT_NAME_MASK);
}

static inline void gdblood_recent_name_record(
    gdblood_tls_state_t *tls, const void *raw8, const uint8_t *text, size_t len) {
    if (!tls || !raw8 || len > GDBLOOD_RECENT_NAME_TEXT_CAP) { return; }
    uint64_t raw_bits = 0;
    memcpy(&raw_bits, raw8, sizeof(raw_bits));
    const uint8_t *src = text ? text : (const uint8_t *)"";
    gdblood_recent_name_t *er = &tls->recent_by_raw[gdblood_recent_raw_slot(raw_bits)];
    er->raw_bits = raw_bits;
    er->len = (uint16_t)len;
    er->occupied = 1;
    if (len > 0) { memcpy(er->text, src, len); }
    gdblood_recent_name_t *et = &tls->recent_by_text[gdblood_recent_text_slot(src, len)];
    et->raw_bits = raw_bits;
    et->len = (uint16_t)len;
    et->occupied = 1;
    if (len > 0) { memcpy(et->text, src, len); }
}

static inline uint8_t gdblood_recent_name_find_text_bits(
    gdblood_tls_state_t *tls, const uint8_t *text, size_t len, uint64_t *out_bits) {
    if (GDBLOOD_UNLIKELY(!tls || len > GDBLOOD_RECENT_NAME_TEXT_CAP)) { return 0; }
    const uint8_t *src = text ? text : (const uint8_t *)"";
    const gdblood_recent_name_t *e = &tls->recent_by_text[gdblood_recent_text_slot(src, len)];
    if (GDBLOOD_LIKELY(e->occupied && e->len == len &&
                       (len == 0 || memcmp(e->text, src, len) == 0))) {
        *out_bits = e->raw_bits;
        return 1;
    }
    return 0;
}

static inline uint8_t gdblood_construct_string_arg(
    int32_t string_kind, const uint8_t *utf8, size_t len,
    void *out_storage) {
    const uint8_t *text = utf8 ? utf8 : (const uint8_t *)"";
    if (string_kind == 1) {
        gdblood_tls_state_t *tls = g_tls;
        if (GDBLOOD_UNLIKELY(!tls || tls->epoch != g_rt.epoch)) {
            tls = gdblood_get_tls();
        }
        uint64_t recent_bits = 0;
        if (gdblood_recent_name_find_text_bits(tls, text, len, &recent_bits)) {
            memcpy(out_storage, &recent_bits, sizeof(recent_bits));
            return 0;
        }
        const gdblood_string_name_t *cached = gdblood_intern_string_name(text, len);
        if (cached) {
            memcpy(out_storage, cached, 8);
            gdblood_recent_name_record(tls, cached, text, len);
            return 0;
        }
        memset(out_storage, 0, 8);
        if (g_rt.string_name_new_utf8) {
            g_rt.string_name_new_utf8(out_storage, (const char *)text, (GDExtensionInt)len);
        }
        return 1;
    }
    memset(out_storage, 0, 8);
    if (string_kind == 2) {
        gdblood_sys_node_path_new_utf8(out_storage, text, len);
        return 1;
    }
    if (g_rt.string_new_utf8) {
        g_rt.string_new_utf8(out_storage, (const char *)text, (GDExtensionInt)len);
    }
    return 1;
}

static void gdblood_destroy_string_arg(int32_t string_kind, void *storage) {
    if (string_kind == 1) {
        gdblood_destroy_string_name_safe((gdblood_string_name_t *)storage);
    } else if (string_kind == 2) {
        gdblood_destroy_type_safe(GDEXTENSION_VARIANT_TYPE_NODE_PATH, storage);
    } else {
        gdblood_destroy_string_safe((gdblood_string_t *)storage);
    }
}

static int64_t gdblood_copy_godot_string_result_utf8(
    const gdblood_string_t *str, uint8_t *out_buf, size_t out_cap) {
    if (!str || !g_rt.string_to_utf8) { return 0; }
    int64_t total = (int64_t)g_rt.string_to_utf8(str, NULL, 0);
    if (total <= 0) { return 0; }
    if ((size_t)total <= out_cap && out_buf) {
        int64_t written = (int64_t)g_rt.string_to_utf8(str, (char *)out_buf, (GDExtensionInt)out_cap);
        return written > 0 ? written : 0;
    }
    int64_t captured = gdblood_capture_godot_string_utf8(str);
    return captured > 0 ? -1 : 0;
}

int64_t gdblood_sys_ptrcall_slot_string_0_into_fast(
    uint32_t slot, const uint8_t *cls, size_t cls_len, const uint8_t *mth, size_t mth_len,
    int64_t hash, void *object_ptr, int32_t string_kind,
    uint8_t *out_buf, size_t out_cap) {
    if (GDBLOOD_UNLIKELY(!g_rt.object_ptrcall || !object_ptr || !out_buf)) {
        return 0;
    }
    void *mb = gdblood_resolve_slot(slot, cls, cls_len, mth, mth_len, hash);
    if (GDBLOOD_UNLIKELY(!mb)) { return 0; }
    _Alignas(8) uint8_t ret[8] = {0};
    gdblood_ptrcall_raw(mb, object_ptr, NULL, ret);
    int64_t result = 0;
    if (string_kind == 1) {
        gdblood_string_name_t sn;
        memcpy(&sn, ret, sizeof(sn));
        if (g_rt.from_type[GDEXTENSION_VARIANT_TYPE_STRING_NAME] &&
            g_rt.to_type[GDEXTENSION_VARIANT_TYPE_STRING]) {
            gdblood_variant_t var = {{0}};
            gdblood_string_t str = {{0}};
            g_rt.from_type[GDEXTENSION_VARIANT_TYPE_STRING_NAME](&var, &sn);
            g_rt.to_type[GDEXTENSION_VARIANT_TYPE_STRING](&str, &var);
            result = gdblood_copy_godot_string_result_utf8(&str, out_buf, out_cap);
            gdblood_destroy_string_safe(&str);
            gdblood_destroy_variant_safe(&var);
        }
        gdblood_destroy_string_name_safe(&sn);
    } else if (string_kind == 2) {
        gdblood_node_path_t np;
        memcpy(&np, ret, sizeof(np));
        if (g_rt.from_type[GDEXTENSION_VARIANT_TYPE_NODE_PATH] &&
            g_rt.to_type[GDEXTENSION_VARIANT_TYPE_STRING]) {
            gdblood_variant_t var = {{0}};
            gdblood_string_t str = {{0}};
            g_rt.from_type[GDEXTENSION_VARIANT_TYPE_NODE_PATH](&var, &np);
            g_rt.to_type[GDEXTENSION_VARIANT_TYPE_STRING](&str, &var);
            result = gdblood_copy_godot_string_result_utf8(&str, out_buf, out_cap);
            gdblood_destroy_string_safe(&str);
            gdblood_destroy_variant_safe(&var);
        }
        gdblood_destroy_type_safe(GDEXTENSION_VARIANT_TYPE_NODE_PATH, &np);
    } else {
        gdblood_string_t str;
        memcpy(&str, ret, sizeof(str));
        result = gdblood_copy_godot_string_result_utf8(&str, out_buf, out_cap);
        gdblood_destroy_string_safe(&str);
    }
    return result;
}

void gdblood_sys_ptrcall_slot_void_string_utf8_fast(
    uint32_t slot, const uint8_t *cls, size_t cls_len, const uint8_t *mth, size_t mth_len,
    int64_t hash, void *object_ptr, int32_t string_kind,
    const uint8_t *utf8, size_t utf8_len) {
    if (GDBLOOD_UNLIKELY(!g_rt.object_ptrcall || !object_ptr)) { return; }
    void *mb = gdblood_resolve_slot(slot, cls, cls_len, mth, mth_len, hash);
    if (GDBLOOD_UNLIKELY(!mb)) { return; }
    _Alignas(8) uint8_t str[16];
    uint8_t needs_destroy = gdblood_construct_string_arg(string_kind, utf8, utf8_len, str);
    GDExtensionConstTypePtr args[1] = {str};
    gdblood_ptrcall_raw(mb, object_ptr, args, NULL);
    if (needs_destroy) { gdblood_destroy_string_arg(string_kind, str); }
}

uint8_t gdblood_sys_ptrcall_slot_bool_string_utf8_fast(
    uint32_t slot, const uint8_t *cls, size_t cls_len, const uint8_t *mth, size_t mth_len,
    int64_t hash, void *object_ptr, int32_t string_kind,
    const uint8_t *utf8, size_t utf8_len) {
    if (GDBLOOD_UNLIKELY(!g_rt.object_ptrcall || !object_ptr)) { return 0; }
    void *mb = gdblood_resolve_slot(slot, cls, cls_len, mth, mth_len, hash);
    if (GDBLOOD_UNLIKELY(!mb)) { return 0; }
    _Alignas(8) uint8_t str[16];
    uint8_t needs_destroy = gdblood_construct_string_arg(string_kind, utf8, utf8_len, str);
    GDExtensionConstTypePtr args[1] = {str};
    GDExtensionBool ret = 0;
    gdblood_ptrcall_raw(mb, object_ptr, args, &ret);
    if (needs_destroy) { gdblood_destroy_string_arg(string_kind, str); }
    return ret ? 1 : 0;
}

int64_t gdblood_sys_ptrcall_slot_i64_string_utf8_fast(
    uint32_t slot, const uint8_t *cls, size_t cls_len, const uint8_t *mth, size_t mth_len,
    int64_t hash, void *object_ptr, int32_t string_kind,
    const uint8_t *utf8, size_t utf8_len) {
    if (GDBLOOD_UNLIKELY(!g_rt.object_ptrcall || !object_ptr)) { return 0; }
    void *mb = gdblood_resolve_slot(slot, cls, cls_len, mth, mth_len, hash);
    if (GDBLOOD_UNLIKELY(!mb)) { return 0; }
    _Alignas(8) uint8_t str[16];
    uint8_t needs_destroy = gdblood_construct_string_arg(string_kind, utf8, utf8_len, str);
    GDExtensionConstTypePtr args[1] = {str};
    int64_t ret = 0;
    gdblood_ptrcall_raw(mb, object_ptr, args, &ret);
    if (needs_destroy) { gdblood_destroy_string_arg(string_kind, str); }
    return ret;
}

double gdblood_sys_ptrcall_slot_f64_string_utf8_fast(
    uint32_t slot, const uint8_t *cls, size_t cls_len, const uint8_t *mth, size_t mth_len,
    int64_t hash, void *object_ptr, int32_t string_kind,
    const uint8_t *utf8, size_t utf8_len) {
    if (GDBLOOD_UNLIKELY(!g_rt.object_ptrcall || !object_ptr)) { return 0.0; }
    void *mb = gdblood_resolve_slot(slot, cls, cls_len, mth, mth_len, hash);
    if (GDBLOOD_UNLIKELY(!mb)) { return 0.0; }
    _Alignas(8) uint8_t str[16];
    uint8_t needs_destroy = gdblood_construct_string_arg(string_kind, utf8, utf8_len, str);
    GDExtensionConstTypePtr args[1] = {str};
    double ret = 0.0;
    gdblood_ptrcall_raw(mb, object_ptr, args, &ret);
    if (needs_destroy) { gdblood_destroy_string_arg(string_kind, str); }
    return ret;
}

void *gdblood_sys_ptrcall_slot_obj_string_utf8_fast(
    uint32_t slot, const uint8_t *cls, size_t cls_len, const uint8_t *mth, size_t mth_len,
    int64_t hash, void *object_ptr, int32_t string_kind,
    const uint8_t *utf8, size_t utf8_len) {
    if (GDBLOOD_UNLIKELY(!g_rt.object_ptrcall || !object_ptr)) { return NULL; }
    void *mb = gdblood_resolve_slot(slot, cls, cls_len, mth, mth_len, hash);
    if (GDBLOOD_UNLIKELY(!mb)) { return NULL; }
    _Alignas(8) uint8_t str[16];
    uint8_t needs_destroy = gdblood_construct_string_arg(string_kind, utf8, utf8_len, str);
    GDExtensionConstTypePtr args[1] = {str};
    void *ret = NULL;
    gdblood_ptrcall_raw(mb, object_ptr, args, &ret);
    if (needs_destroy) { gdblood_destroy_string_arg(string_kind, str); }
    return ret;
}

uint8_t gdblood_sys_ptrcall_slot_bool_string2_utf8_fast(
    uint32_t slot, const uint8_t *cls, size_t cls_len, const uint8_t *mth, size_t mth_len,
    int64_t hash, void *object_ptr, int32_t string_kind,
    const uint8_t *a, size_t a_len, const uint8_t *b, size_t b_len) {
    if (GDBLOOD_UNLIKELY(!g_rt.object_ptrcall || !object_ptr)) { return 0; }
    void *mb = gdblood_resolve_slot(slot, cls, cls_len, mth, mth_len, hash);
    if (GDBLOOD_UNLIKELY(!mb)) { return 0; }
    _Alignas(8) uint8_t sa[16];
    _Alignas(8) uint8_t sb[16];
    uint8_t destroy_a = gdblood_construct_string_arg(string_kind, a, a_len, sa);
    uint8_t destroy_b = gdblood_construct_string_arg(string_kind, b, b_len, sb);
    GDExtensionConstTypePtr args[2] = {sa, sb};
    GDExtensionBool ret = 0;
    gdblood_ptrcall_raw(mb, object_ptr, args, &ret);
    if (destroy_a) { gdblood_destroy_string_arg(string_kind, sa); }
    if (destroy_b) { gdblood_destroy_string_arg(string_kind, sb); }
    return ret ? 1 : 0;
}

void gdblood_sys_ptrcall_slot_void_raw1_fast(
    uint32_t slot, const uint8_t *cls, size_t cls_len, const uint8_t *mth, size_t mth_len,
    int64_t hash, void *object_ptr, int32_t arg_kind, const uint8_t *arg_bytes) {
    int32_t sz = gdblood_ret_kind_size(arg_kind);
    if (GDBLOOD_UNLIKELY(!g_rt.object_ptrcall || !object_ptr || !arg_bytes ||
                         sz <= 0 || sz > GDBLOOD_MAX_RAW_ARG_BYTES)) {
        return;
    }
    void *mb = gdblood_resolve_slot(slot, cls, cls_len, mth, mth_len, hash);
    if (GDBLOOD_UNLIKELY(!mb)) { return; }
    _Alignas(8) uint8_t aligned[GDBLOOD_MAX_RAW_ARG_BYTES];
    memcpy(aligned, arg_bytes, (size_t)sz);
    GDExtensionConstTypePtr args[1] = {aligned};
    gdblood_ptrcall_raw(mb, object_ptr, args, NULL);
}

uint8_t gdblood_sys_ptrcall_slot_return_raw1_fast(
    uint32_t slot, const uint8_t *cls, size_t cls_len, const uint8_t *mth, size_t mth_len,
    int64_t hash, void *object_ptr, int32_t arg_kind, const uint8_t *arg_bytes,
    int32_t ret_kind, uint8_t *out_buf, size_t out_cap) {
    int32_t asz = gdblood_ret_kind_size(arg_kind);
    int32_t rsz = gdblood_ret_kind_size(ret_kind);
    if (GDBLOOD_UNLIKELY(!g_rt.object_ptrcall || !object_ptr || !arg_bytes || !out_buf ||
                         asz <= 0 || rsz <= 0 || (int32_t)out_cap < rsz ||
                         asz > GDBLOOD_MAX_RAW_ARG_BYTES || rsz > GDBLOOD_MAX_RAW_ARG_BYTES)) {
        return 0;
    }
    void *mb = gdblood_resolve_slot(slot, cls, cls_len, mth, mth_len, hash);
    if (GDBLOOD_UNLIKELY(!mb)) { return 0; }
    _Alignas(8) uint8_t aligned[GDBLOOD_MAX_RAW_ARG_BYTES];
    memcpy(aligned, arg_bytes, (size_t)asz);
    GDExtensionConstTypePtr args[1] = {aligned};
    _Alignas(8) uint8_t ret[GDBLOOD_MAX_RAW_ARG_BYTES];
    gdblood_ptrcall_raw(mb, object_ptr, args, ret);
    memcpy(out_buf, ret, (size_t)rsz);
    return 1;
}

void gdblood_sys_ptrcall_slot_void_i64_bool_fast(
    uint32_t slot, const uint8_t *cls, size_t cls_len, const uint8_t *mth, size_t mth_len,
    int64_t hash, void *object_ptr, int64_t a, uint8_t b) {
    if (GDBLOOD_UNLIKELY(!g_rt.object_ptrcall || !object_ptr)) { return; }
    void *mb = gdblood_resolve_slot(slot, cls, cls_len, mth, mth_len, hash);
    if (GDBLOOD_UNLIKELY(!mb)) { return; }
    GDExtensionBool bb = b ? 1 : 0;
    GDExtensionConstTypePtr args[2] = {&a, &bb};
    gdblood_ptrcall_raw(mb, object_ptr, args, NULL);
}

void gdblood_sys_ptrcall_slot_void_f64_bool_fast(
    uint32_t slot, const uint8_t *cls, size_t cls_len, const uint8_t *mth, size_t mth_len,
    int64_t hash, void *object_ptr, double a, uint8_t b) {
    if (GDBLOOD_UNLIKELY(!g_rt.object_ptrcall || !object_ptr)) { return; }
    void *mb = gdblood_resolve_slot(slot, cls, cls_len, mth, mth_len, hash);
    if (GDBLOOD_UNLIKELY(!mb)) { return; }
    GDExtensionBool bb = b ? 1 : 0;
    GDExtensionConstTypePtr args[2] = {&a, &bb};
    gdblood_ptrcall_raw(mb, object_ptr, args, NULL);
}

void gdblood_sys_ptrcall_slot_void_i64_i64_fast(
    uint32_t slot, const uint8_t *cls, size_t cls_len, const uint8_t *mth, size_t mth_len,
    int64_t hash, void *object_ptr, int64_t a, int64_t b) {
    if (GDBLOOD_UNLIKELY(!g_rt.object_ptrcall || !object_ptr)) { return; }
    void *mb = gdblood_resolve_slot(slot, cls, cls_len, mth, mth_len, hash);
    if (GDBLOOD_UNLIKELY(!mb)) { return; }
    GDExtensionConstTypePtr args[2] = {&a, &b};
    gdblood_ptrcall_raw(mb, object_ptr, args, NULL);
}

void gdblood_sys_ptrcall_slot_void_i64_i64_i64_fast(
    uint32_t slot, const uint8_t *cls, size_t cls_len, const uint8_t *mth, size_t mth_len,
    int64_t hash, void *object_ptr, int64_t a, int64_t b, int64_t c) {
    if (GDBLOOD_UNLIKELY(!g_rt.object_ptrcall || !object_ptr)) { return; }
    void *mb = gdblood_resolve_slot(slot, cls, cls_len, mth, mth_len, hash);
    if (GDBLOOD_UNLIKELY(!mb)) { return; }
    GDExtensionConstTypePtr args[3] = {&a, &b, &c};
    gdblood_ptrcall_raw(mb, object_ptr, args, NULL);
}

void gdblood_sys_ptrcall_slot_void_obj_bool_i64_fast(
    uint32_t slot, const uint8_t *cls, size_t cls_len, const uint8_t *mth, size_t mth_len,
    int64_t hash, void *object_ptr, void *arg_object, uint8_t flag, int64_t value) {
    if (GDBLOOD_UNLIKELY(!g_rt.object_ptrcall || !object_ptr)) { return; }
    void *mb = gdblood_resolve_slot(slot, cls, cls_len, mth, mth_len, hash);
    if (GDBLOOD_UNLIKELY(!mb)) { return; }
    GDExtensionBool bb = flag ? 1 : 0;
    GDExtensionConstTypePtr args[3] = {&arg_object, &bb, &value};
    gdblood_ptrcall_raw(mb, object_ptr, args, NULL);
}

void *gdblood_sys_ptrcall_slot_obj_i64_bool_fast(
    uint32_t slot, const uint8_t *cls, size_t cls_len, const uint8_t *mth, size_t mth_len,
    int64_t hash, void *object_ptr, int64_t value, uint8_t flag) {
    if (GDBLOOD_UNLIKELY(!g_rt.object_ptrcall || !object_ptr)) { return NULL; }
    void *mb = gdblood_resolve_slot(slot, cls, cls_len, mth, mth_len, hash);
    if (GDBLOOD_UNLIKELY(!mb)) { return NULL; }
    GDExtensionBool bb = flag ? 1 : 0;
    GDExtensionConstTypePtr args[2] = {&value, &bb};
    void *ret = NULL;
    gdblood_ptrcall_raw(mb, object_ptr, args, &ret);
    return ret;
}

void gdblood_sys_ptrcall_slot_void_i64_f64_fast(
    uint32_t slot, const uint8_t *cls, size_t cls_len, const uint8_t *mth, size_t mth_len,
    int64_t hash, void *object_ptr, int64_t a, double b) {
    if (GDBLOOD_UNLIKELY(!g_rt.object_ptrcall || !object_ptr)) { return; }
    void *mb = gdblood_resolve_slot(slot, cls, cls_len, mth, mth_len, hash);
    if (GDBLOOD_UNLIKELY(!mb)) { return; }
    GDExtensionConstTypePtr args[2] = {&a, &b};
    gdblood_ptrcall_raw(mb, object_ptr, args, NULL);
}

void *gdblood_sys_ptrcall_slot_return_raw1_obj_fast(
    uint32_t slot, const uint8_t *cls, size_t cls_len, const uint8_t *mth, size_t mth_len,
    int64_t hash, void *object_ptr, int32_t arg_kind, const uint8_t *arg_bytes) {
    int32_t asz = gdblood_ret_kind_size(arg_kind);
    if (GDBLOOD_UNLIKELY(!g_rt.object_ptrcall || !object_ptr || !arg_bytes ||
                         asz <= 0 || asz > GDBLOOD_MAX_RAW_ARG_BYTES)) {
        return NULL;
    }
    void *mb = gdblood_resolve_slot(slot, cls, cls_len, mth, mth_len, hash);
    if (GDBLOOD_UNLIKELY(!mb)) { return NULL; }
    _Alignas(8) uint8_t aligned[GDBLOOD_MAX_RAW_ARG_BYTES];
    memcpy(aligned, arg_bytes, (size_t)asz);
    GDExtensionConstTypePtr args[1] = {aligned};
    void *ret = NULL;
    gdblood_ptrcall_raw(mb, object_ptr, args, &ret);
    return ret;
}

void gdblood_sys_ptrcall_slot_void_obj_bool_fast(
    uint32_t slot, const uint8_t *cls, size_t cls_len, const uint8_t *mth, size_t mth_len,
    int64_t hash, void *object_ptr, void *arg_object, uint8_t flag) {
    if (GDBLOOD_UNLIKELY(!g_rt.object_ptrcall || !object_ptr)) { return; }
    void *mb = gdblood_resolve_slot(slot, cls, cls_len, mth, mth_len, hash);
    if (GDBLOOD_UNLIKELY(!mb)) { return; }
    GDExtensionBool bb = flag ? 1 : 0;
    GDExtensionConstTypePtr args[2] = {&arg_object, &bb};
    gdblood_ptrcall_raw(mb, object_ptr, args, NULL);
}

void gdblood_sys_ptrcall_slot_void_vec2_bool_fast(
    uint32_t slot, const uint8_t *cls, size_t cls_len, const uint8_t *mth, size_t mth_len,
    int64_t hash, void *object_ptr, float x, float y, uint8_t flag) {
    if (GDBLOOD_UNLIKELY(!g_rt.object_ptrcall || !object_ptr)) { return; }
    void *mb = gdblood_resolve_slot(slot, cls, cls_len, mth, mth_len, hash);
    if (GDBLOOD_UNLIKELY(!mb)) { return; }
    gdblood_vec2_t v = {(gdblood_real_t)x, (gdblood_real_t)y};
    GDExtensionBool bb = flag ? 1 : 0;
    GDExtensionConstTypePtr args[2] = {&v, &bb};
    gdblood_ptrcall_raw(mb, object_ptr, args, NULL);
}

void gdblood_sys_ptrcall_slot_void_vec3_f64_fast(
    uint32_t slot, const uint8_t *cls, size_t cls_len, const uint8_t *mth, size_t mth_len,
    int64_t hash, void *object_ptr, float x, float y, float z, double angle) {
    if (GDBLOOD_UNLIKELY(!g_rt.object_ptrcall || !object_ptr)) { return; }
    void *mb = gdblood_resolve_slot(slot, cls, cls_len, mth, mth_len, hash);
    if (GDBLOOD_UNLIKELY(!mb)) { return; }
    gdblood_vec3_t v = {(gdblood_real_t)x, (gdblood_real_t)y, (gdblood_real_t)z};
    GDExtensionConstTypePtr args[2] = {&v, &angle};
    gdblood_ptrcall_raw(mb, object_ptr, args, NULL);
}

// --- Direct container operations ---

void gdblood_sys_array_push_i64(void *array_ptr, int64_t value) {
    if (GDBLOOD_UNLIKELY(!array_ptr || !g_rt.bm_array_push_back ||
                         !g_rt.from_type[GDEXTENSION_VARIANT_TYPE_INT])) { return; }
    gdblood_variant_t v;
    g_rt.from_type[GDEXTENSION_VARIANT_TYPE_INT](&v, &value);
    GDExtensionConstTypePtr args[1] = {&v};
    g_rt.bm_array_push_back(array_ptr, args, NULL, 1);
    gdblood_destroy_variant_local(&v);
}

void gdblood_sys_array_push_f64(void *array_ptr, double value) {
    if (GDBLOOD_UNLIKELY(!array_ptr || !g_rt.bm_array_push_back ||
                         !g_rt.from_type[GDEXTENSION_VARIANT_TYPE_FLOAT])) { return; }
    gdblood_variant_t v;
    g_rt.from_type[GDEXTENSION_VARIANT_TYPE_FLOAT](&v, &value);
    GDExtensionConstTypePtr args[1] = {&v};
    g_rt.bm_array_push_back(array_ptr, args, NULL, 1);
    gdblood_destroy_variant_local(&v);
}

void gdblood_sys_array_push_string_utf8(void *array_ptr, const uint8_t *utf8, size_t len) {
    if (GDBLOOD_UNLIKELY(!array_ptr || !g_rt.bm_array_push_back || !g_rt.string_new_utf8 ||
                         !g_rt.from_type[GDEXTENSION_VARIANT_TYPE_STRING])) { return; }
    gdblood_string_t str;
    gdblood_variant_t v;
    g_rt.string_new_utf8(&str, (const char *)(utf8 ? utf8 : (const uint8_t *)""), (GDExtensionInt)len);
    g_rt.from_type[GDEXTENSION_VARIANT_TYPE_STRING](&v, &str);
    GDExtensionConstTypePtr args[1] = {&v};
    g_rt.bm_array_push_back(array_ptr, args, NULL, 1);
    gdblood_destroy_variant_local(&v);
    gdblood_destroy_string_local(&str);
}

void gdblood_sys_array_push_bool(void *array_ptr, uint8_t value) {
    if (GDBLOOD_UNLIKELY(!array_ptr || !g_rt.bm_array_push_back ||
                         !g_rt.from_type[GDEXTENSION_VARIANT_TYPE_BOOL])) { return; }
    GDExtensionBool b = value ? 1 : 0;
    gdblood_variant_t v;
    g_rt.from_type[GDEXTENSION_VARIANT_TYPE_BOOL](&v, &b);
    GDExtensionConstTypePtr args[1] = {&v};
    g_rt.bm_array_push_back(array_ptr, args, NULL, 1);
    gdblood_destroy_variant_local(&v);
}

void gdblood_sys_array_push_object(void *array_ptr, void *object_ptr) {
    if (GDBLOOD_UNLIKELY(!array_ptr || !g_rt.bm_array_push_back ||
                         !g_rt.from_type[GDEXTENSION_VARIANT_TYPE_OBJECT])) { return; }
    gdblood_variant_t v;
    g_rt.from_type[GDEXTENSION_VARIANT_TYPE_OBJECT](&v, &object_ptr);
    GDExtensionConstTypePtr args[1] = {&v};
    g_rt.bm_array_push_back(array_ptr, args, NULL, 1);
    gdblood_destroy_variant_local(&v);
}

uint8_t gdblood_sys_array_pop_back(void *array_ptr, void *out_var) {
    if (GDBLOOD_UNLIKELY(!array_ptr || !out_var || !g_rt.bm_array_pop_back)) { return 0; }
    if (gdblood_sys_array_size(array_ptr) <= 0) { return 0; }
    memset(out_var, 0, sizeof(gdblood_variant_t));
    g_rt.bm_array_pop_back(array_ptr, NULL, out_var, 0);
    return 1;
}

uint8_t gdblood_sys_dictionary_erase(void *dict_ptr, const void *key_var) {
    if (GDBLOOD_UNLIKELY(!dict_ptr || !key_var || !g_rt.bm_dict_erase)) { return 0; }
    GDExtensionConstTypePtr args[1] = {key_var};
    GDExtensionBool erased = 0;
    g_rt.bm_dict_erase(dict_ptr, args, &erased, 1);
    return (uint8_t)erased;
}

uint8_t gdblood_sys_dictionary_erase_str(void *dict_ptr, const uint8_t *key, size_t key_len) {
    if (GDBLOOD_UNLIKELY(!dict_ptr || !g_rt.bm_dict_erase || !g_rt.string_new_utf8 ||
                         !g_rt.from_type[GDEXTENSION_VARIANT_TYPE_STRING])) { return 0; }
    gdblood_string_t str;
    gdblood_variant_t k;
    g_rt.string_new_utf8(&str, (const char *)(key ? key : (const uint8_t *)""), (GDExtensionInt)key_len);
    g_rt.from_type[GDEXTENSION_VARIANT_TYPE_STRING](&k, &str);
    uint8_t ok = gdblood_sys_dictionary_erase(dict_ptr, &k);
    gdblood_destroy_variant_local(&k);
    gdblood_destroy_string_local(&str);
    return ok;
}

uint8_t gdblood_sys_dictionary_has_str(const void *dict_ptr, const uint8_t *key, size_t key_len) {
    if (GDBLOOD_UNLIKELY(!dict_ptr || !g_rt.bm_dict_has || !g_rt.string_new_utf8 ||
                         !g_rt.from_type[GDEXTENSION_VARIANT_TYPE_STRING])) { return 0; }
    gdblood_string_t str;
    gdblood_variant_t k;
    g_rt.string_new_utf8(&str, (const char *)(key ? key : (const uint8_t *)""), (GDExtensionInt)key_len);
    g_rt.from_type[GDEXTENSION_VARIANT_TYPE_STRING](&k, &str);
    uint8_t found = gdblood_sys_dictionary_has(dict_ptr, &k);
    gdblood_destroy_variant_local(&k);
    gdblood_destroy_string_local(&str);
    return found;
}

void gdblood_sys_dictionary_keys(const void *dict_ptr, void *out_array) {
    if (!out_array) { return; }
    memset(out_array, 0, sizeof(gdblood_array_t));
    if (GDBLOOD_UNLIKELY(!dict_ptr || !g_rt.bm_dict_keys)) {
        gdblood_sys_array_new(out_array);
        return;
    }
    g_rt.bm_dict_keys((GDExtensionTypePtr)dict_ptr, NULL, out_array, 0);
}

void gdblood_sys_dictionary_values(const void *dict_ptr, void *out_array) {
    if (!out_array) { return; }
    memset(out_array, 0, sizeof(gdblood_array_t));
    if (GDBLOOD_UNLIKELY(!dict_ptr || !g_rt.bm_dict_values)) {
        gdblood_sys_array_new(out_array);
        return;
    }
    g_rt.bm_dict_values((GDExtensionTypePtr)dict_ptr, NULL, out_array, 0);
}

uint8_t gdblood_sys_dictionary_set_str_f64(
    void *dict_ptr, const uint8_t *key, size_t key_len, double value) {
    if (GDBLOOD_UNLIKELY(!dict_ptr || !g_rt.dictionary_operator_index || !g_rt.string_new_utf8 ||
                         !g_rt.from_type[GDEXTENSION_VARIANT_TYPE_STRING] ||
                         !g_rt.from_type[GDEXTENSION_VARIANT_TYPE_FLOAT])) { return 0; }
    gdblood_string_t str;
    gdblood_variant_t k;
    gdblood_variant_t v;
    g_rt.string_new_utf8(&str, (const char *)(key ? key : (const uint8_t *)""), (GDExtensionInt)key_len);
    g_rt.from_type[GDEXTENSION_VARIANT_TYPE_STRING](&k, &str);
    g_rt.from_type[GDEXTENSION_VARIANT_TYPE_FLOAT](&v, &value);
    gdblood_variant_t *slot = (gdblood_variant_t *)g_rt.dictionary_operator_index(dict_ptr, &k);
    uint8_t ok = 0;
    if (slot) {
        if (g_rt.variant_destroy) { g_rt.variant_destroy(slot); }
        if (g_rt.variant_new_copy) { g_rt.variant_new_copy(slot, &v); }
        ok = 1;
    }
    gdblood_destroy_variant_local(&v);
    gdblood_destroy_variant_local(&k);
    gdblood_destroy_string_local(&str);
    return ok;
}

uint8_t gdblood_sys_dictionary_set_str_bool(
    void *dict_ptr, const uint8_t *key, size_t key_len, uint8_t value) {
    if (GDBLOOD_UNLIKELY(!dict_ptr || !g_rt.dictionary_operator_index || !g_rt.string_new_utf8 ||
                         !g_rt.from_type[GDEXTENSION_VARIANT_TYPE_STRING] ||
                         !g_rt.from_type[GDEXTENSION_VARIANT_TYPE_BOOL])) { return 0; }
    GDExtensionBool b = value ? 1 : 0;
    gdblood_string_t str;
    gdblood_variant_t k;
    gdblood_variant_t v;
    g_rt.string_new_utf8(&str, (const char *)(key ? key : (const uint8_t *)""), (GDExtensionInt)key_len);
    g_rt.from_type[GDEXTENSION_VARIANT_TYPE_STRING](&k, &str);
    g_rt.from_type[GDEXTENSION_VARIANT_TYPE_BOOL](&v, &b);
    gdblood_variant_t *slot = (gdblood_variant_t *)g_rt.dictionary_operator_index(dict_ptr, &k);
    uint8_t ok = 0;
    if (slot) {
        if (g_rt.variant_destroy) { g_rt.variant_destroy(slot); }
        if (g_rt.variant_new_copy) { g_rt.variant_new_copy(slot, &v); }
        ok = 1;
    }
    gdblood_destroy_variant_local(&v);
    gdblood_destroy_variant_local(&k);
    gdblood_destroy_string_local(&str);
    return ok;
}

uint8_t gdblood_sys_dictionary_set_str_variant(
    void *dict_ptr, const uint8_t *key, size_t key_len, const void *val_var) {
    if (GDBLOOD_UNLIKELY(!dict_ptr || !val_var || !g_rt.dictionary_operator_index || !g_rt.string_new_utf8 ||
                         !g_rt.from_type[GDEXTENSION_VARIANT_TYPE_STRING])) { return 0; }
    gdblood_string_t str;
    gdblood_variant_t k;
    g_rt.string_new_utf8(&str, (const char *)(key ? key : (const uint8_t *)""), (GDExtensionInt)key_len);
    g_rt.from_type[GDEXTENSION_VARIANT_TYPE_STRING](&k, &str);
    uint8_t ok = gdblood_sys_dictionary_set_variant(dict_ptr, &k, val_var);
    gdblood_destroy_variant_local(&k);
    gdblood_destroy_string_local(&str);
    return ok;
}

uint64_t gdblood_sys_packed_elem_size(int32_t variant_type) {
    return (uint64_t)gdblood_packed_elem_size(variant_type);
}

// --- Callable & Signal builtin helpers ---

void gdblood_sys_callable_new_object_method(
    void *out_callable, void *object_ptr, const uint8_t *method_utf8, size_t method_len) {
    if (!out_callable) { return; }
    memset(out_callable, 0, sizeof(gdblood_callable_t));
    if (GDBLOOD_UNLIKELY(!g_rt.ctor_callable_obj_sn || !g_rt.string_name_new_utf8)) { return; }
    gdblood_string_name_t sn = {{0}};
    g_rt.string_name_new_utf8(
        &sn, (const char *)(method_utf8 ? method_utf8 : (const uint8_t *)""), (GDExtensionInt)method_len);
    GDExtensionConstTypePtr args[2] = {&object_ptr, &sn};
    g_rt.ctor_callable_obj_sn(out_callable, args);
    gdblood_destroy_string_name_safe(&sn);
}

void gdblood_sys_callable_destroy(void *callable_ptr) {
    gdblood_destroy_type_safe(GDEXTENSION_VARIANT_TYPE_CALLABLE, callable_ptr);
}

uint8_t gdblood_sys_callable_is_valid(const void *callable_ptr) {
    if (GDBLOOD_UNLIKELY(!callable_ptr || !g_rt.bm_callable_is_valid)) { return 0; }
    GDExtensionBool ok = 0;
    g_rt.bm_callable_is_valid((GDExtensionTypePtr)callable_ptr, NULL, &ok, 0);
    return (uint8_t)ok;
}

uint8_t gdblood_sys_callable_is_custom(const void *callable_ptr) {
    if (GDBLOOD_UNLIKELY(!callable_ptr || !g_rt.bm_callable_is_custom)) { return 0; }
    GDExtensionBool ok = 0;
    g_rt.bm_callable_is_custom((GDExtensionTypePtr)callable_ptr, NULL, &ok, 0);
    return (uint8_t)ok;
}

int64_t gdblood_sys_callable_get_object_id(const void *callable_ptr) {
    if (GDBLOOD_UNLIKELY(!callable_ptr || !g_rt.bm_callable_get_object_id)) { return 0; }
    int64_t id = 0;
    g_rt.bm_callable_get_object_id((GDExtensionTypePtr)callable_ptr, NULL, &id, 0);
    return id;
}

int64_t gdblood_sys_callable_get_method_last(const void *callable_ptr) {
    if (GDBLOOD_UNLIKELY(!callable_ptr || !g_rt.bm_callable_get_method)) { return 0; }
    gdblood_string_name_t sn = {{0}};
    g_rt.bm_callable_get_method((GDExtensionTypePtr)callable_ptr, NULL, &sn, 0);
    int64_t len = gdblood_capture_string_name_utf8(&sn);
    gdblood_destroy_string_name_safe(&sn);
    return len;
}

void gdblood_sys_callable_call_var(
    const void *callable_ptr, const void *const *args, int64_t arg_count, void *out_var) {
    if (!out_var) { return; }
    memset(out_var, 0, sizeof(gdblood_variant_t));
    if (GDBLOOD_UNLIKELY(!callable_ptr || !g_rt.bm_callable_call)) { return; }
    g_rt.bm_callable_call(
        (GDExtensionTypePtr)callable_ptr,
        (const GDExtensionConstTypePtr *)args,
        out_var,
        (GDExtensionInt)arg_count);
}

void gdblood_sys_callable_call_deferred_var(
    const void *callable_ptr, const void *const *args, int64_t arg_count) {
    if (GDBLOOD_UNLIKELY(!callable_ptr || !g_rt.bm_callable_call_deferred)) { return; }
    g_rt.bm_callable_call_deferred(
        (GDExtensionTypePtr)callable_ptr,
        (const GDExtensionConstTypePtr *)args,
        NULL,
        (GDExtensionInt)arg_count);
}

void gdblood_sys_callable_call_0(const void *callable_ptr, void *out_var) {
    gdblood_sys_callable_call_var(callable_ptr, NULL, 0, out_var);
}

void gdblood_sys_callable_call_deferred_0(const void *callable_ptr) {
    gdblood_sys_callable_call_deferred_var(callable_ptr, NULL, 0);
}

void gdblood_sys_signal_new_object_name(
    void *out_signal, void *object_ptr, const uint8_t *signal_utf8, size_t signal_len) {
    if (!out_signal) { return; }
    memset(out_signal, 0, sizeof(gdblood_signal_t));
    if (GDBLOOD_UNLIKELY(!g_rt.ctor_signal_obj_sn || !g_rt.string_name_new_utf8)) { return; }
    gdblood_string_name_t sn = {{0}};
    g_rt.string_name_new_utf8(
        &sn, (const char *)(signal_utf8 ? signal_utf8 : (const uint8_t *)""), (GDExtensionInt)signal_len);
    GDExtensionConstTypePtr args[2] = {&object_ptr, &sn};
    g_rt.ctor_signal_obj_sn(out_signal, args);
    gdblood_destroy_string_name_safe(&sn);
}

void gdblood_sys_signal_destroy(void *signal_ptr) {
    gdblood_destroy_type_safe(GDEXTENSION_VARIANT_TYPE_SIGNAL, signal_ptr);
}

uint8_t gdblood_sys_signal_is_null(const void *signal_ptr) {
    if (GDBLOOD_UNLIKELY(!signal_ptr || !g_rt.bm_signal_is_null)) { return 1; }
    GDExtensionBool is_null = 1;
    g_rt.bm_signal_is_null((GDExtensionTypePtr)signal_ptr, NULL, &is_null, 0);
    return (uint8_t)is_null;
}

int64_t gdblood_sys_signal_get_object_id(const void *signal_ptr) {
    if (GDBLOOD_UNLIKELY(!signal_ptr || !g_rt.bm_signal_get_object_id)) { return 0; }
    int64_t id = 0;
    g_rt.bm_signal_get_object_id((GDExtensionTypePtr)signal_ptr, NULL, &id, 0);
    return id;
}

int64_t gdblood_sys_signal_get_name_last(const void *signal_ptr) {
    if (GDBLOOD_UNLIKELY(!signal_ptr || !g_rt.bm_signal_get_name)) { return 0; }
    gdblood_string_name_t sn = {{0}};
    g_rt.bm_signal_get_name((GDExtensionTypePtr)signal_ptr, NULL, &sn, 0);
    int64_t len = gdblood_capture_string_name_utf8(&sn);
    gdblood_destroy_string_name_safe(&sn);
    return len;
}

int64_t gdblood_sys_signal_connect(
    const void *signal_ptr, const void *callable_ptr, int64_t flags) {
    if (GDBLOOD_UNLIKELY(!signal_ptr || !callable_ptr || !g_rt.bm_signal_connect)) { return -1; }
    GDExtensionConstTypePtr args[2] = {callable_ptr, &flags};
    int64_t rc = -1;
    g_rt.bm_signal_connect((GDExtensionTypePtr)signal_ptr, args, &rc, 2);
    return rc;
}

void gdblood_sys_signal_disconnect(const void *signal_ptr, const void *callable_ptr) {
    if (GDBLOOD_UNLIKELY(!signal_ptr || !callable_ptr || !g_rt.bm_signal_disconnect)) { return; }
    GDExtensionConstTypePtr args[1] = {callable_ptr};
    g_rt.bm_signal_disconnect((GDExtensionTypePtr)signal_ptr, args, NULL, 1);
}

uint8_t gdblood_sys_signal_is_connected(const void *signal_ptr, const void *callable_ptr) {
    if (GDBLOOD_UNLIKELY(!signal_ptr || !callable_ptr || !g_rt.bm_signal_is_connected)) { return 0; }
    GDExtensionConstTypePtr args[1] = {callable_ptr};
    GDExtensionBool connected = 0;
    g_rt.bm_signal_is_connected((GDExtensionTypePtr)signal_ptr, args, &connected, 1);
    return (uint8_t)connected;
}

// Default no-op instance binding callbacks so Blood code can attach raw tagged pointers safely.
static void *gdblood_simple_binding_create(void *p_token, void *p_instance) {
    (void)p_token;
    (void)p_instance;
    return NULL;
}
static void gdblood_simple_binding_free(void *p_token, void *p_instance, void *p_binding) {
    (void)p_token;
    (void)p_instance;
    (void)p_binding;
}
static GDExtensionBool gdblood_simple_binding_reference(
    void *p_token, void *p_binding, GDExtensionBool p_reference) {
    (void)p_token;
    (void)p_binding;
    (void)p_reference;
    return 1;
}
static const GDExtensionInstanceBindingCallbacks g_simple_binding_cbs = {
    gdblood_simple_binding_create,
    gdblood_simple_binding_free,
    gdblood_simple_binding_reference,
};

void gdblood_sys_object_set_instance_binding_simple(
    void *object_ptr, void *token, void *binding) {
    gdblood_sys_object_set_instance_binding(object_ptr, token, binding, &g_simple_binding_cbs);
}

void *gdblood_sys_object_get_instance_binding_simple(void *object_ptr, void *token) {
    return gdblood_sys_object_get_instance_binding(object_ptr, token, &g_simple_binding_cbs);
}

uint8_t gdblood_sys_dictionary_set_str_i64(
    void *dict_ptr, const uint8_t *key, size_t key_len, int64_t value) {
    if (GDBLOOD_UNLIKELY(!dict_ptr || !g_rt.dictionary_operator_index || !g_rt.string_new_utf8 ||
                         !g_rt.from_type[GDEXTENSION_VARIANT_TYPE_STRING] ||
                         !g_rt.from_type[GDEXTENSION_VARIANT_TYPE_INT])) { return 0; }
    gdblood_string_t str;
    gdblood_variant_t k;
    gdblood_variant_t v;
    g_rt.string_new_utf8(&str, (const char *)(key ? key : (const uint8_t *)""), (GDExtensionInt)key_len);
    g_rt.from_type[GDEXTENSION_VARIANT_TYPE_STRING](&k, &str);
    g_rt.from_type[GDEXTENSION_VARIANT_TYPE_INT](&v, &value);
    gdblood_variant_t *slot = (gdblood_variant_t *)g_rt.dictionary_operator_index(dict_ptr, &k);
    uint8_t ok = 0;
    if (slot) {
        if (g_rt.variant_destroy) { g_rt.variant_destroy(slot); }
        if (g_rt.variant_new_copy) { g_rt.variant_new_copy(slot, &v); }
        ok = 1;
    }
    gdblood_destroy_variant_local(&v);
    gdblood_destroy_variant_local(&k);
    gdblood_destroy_string_local(&str);
    return ok;
}

uint8_t gdblood_sys_dictionary_set_str_utf8(
    void *dict_ptr, const uint8_t *key, size_t key_len, const uint8_t *value, size_t value_len) {
    if (GDBLOOD_UNLIKELY(!dict_ptr || !g_rt.dictionary_operator_index || !g_rt.string_new_utf8 ||
                         !g_rt.from_type[GDEXTENSION_VARIANT_TYPE_STRING])) { return 0; }
    gdblood_string_t ks;
    gdblood_string_t vs;
    gdblood_variant_t k;
    gdblood_variant_t v;
    g_rt.string_new_utf8(&ks, (const char *)(key ? key : (const uint8_t *)""), (GDExtensionInt)key_len);
    g_rt.string_new_utf8(&vs, (const char *)(value ? value : (const uint8_t *)""), (GDExtensionInt)value_len);
    g_rt.from_type[GDEXTENSION_VARIANT_TYPE_STRING](&k, &ks);
    g_rt.from_type[GDEXTENSION_VARIANT_TYPE_STRING](&v, &vs);
    gdblood_variant_t *slot = (gdblood_variant_t *)g_rt.dictionary_operator_index(dict_ptr, &k);
    uint8_t ok = 0;
    if (slot) {
        if (g_rt.variant_destroy) { g_rt.variant_destroy(slot); }
        if (g_rt.variant_new_copy) { g_rt.variant_new_copy(slot, &v); }
        ok = 1;
    }
    gdblood_destroy_variant_local(&v);
    gdblood_destroy_variant_local(&k);
    gdblood_destroy_string_local(&vs);
    gdblood_destroy_string_local(&ks);
    return ok;
}

uint8_t gdblood_sys_dictionary_get_str_variant(
    const void *dict_ptr, const uint8_t *key, size_t key_len, void *out_var) {
    if (GDBLOOD_UNLIKELY(!dict_ptr || !out_var || !g_rt.dictionary_operator_index_const ||
                         !g_rt.string_new_utf8 || !g_rt.from_type[GDEXTENSION_VARIANT_TYPE_STRING])) { return 0; }
    gdblood_string_t ks;
    gdblood_variant_t k;
    g_rt.string_new_utf8(&ks, (const char *)(key ? key : (const uint8_t *)""), (GDExtensionInt)key_len);
    g_rt.from_type[GDEXTENSION_VARIANT_TYPE_STRING](&k, &ks);
    gdblood_variant_t *slot =
        (gdblood_variant_t *)g_rt.dictionary_operator_index_const(dict_ptr, &k);
    uint8_t ok = 0;
    if (slot) {
        if (g_rt.variant_new_copy) { g_rt.variant_new_copy(out_var, slot); }
        ok = 1;
    }
    gdblood_destroy_variant_local(&k);
    gdblood_destroy_string_local(&ks);
    return ok;
}

// --- Fused slot <-> Variant conversions ---

void gdblood_sys_variant_store_slot_f64(void *base, size_t offset, const void *var_ptr) {
    if (!base || !var_ptr || !g_rt.to_type[GDEXTENSION_VARIANT_TYPE_FLOAT]) { return; }
    double v = 0.0;
    g_rt.to_type[GDEXTENSION_VARIANT_TYPE_FLOAT](&v, (GDExtensionVariantPtr)var_ptr);
    memcpy((uint8_t *)base + offset, &v, sizeof(v));
}

void gdblood_sys_variant_store_slot_i64(void *base, size_t offset, const void *var_ptr) {
    if (!base || !var_ptr || !g_rt.to_type[GDEXTENSION_VARIANT_TYPE_INT]) { return; }
    int64_t v = 0;
    g_rt.to_type[GDEXTENSION_VARIANT_TYPE_INT](&v, (GDExtensionVariantPtr)var_ptr);
    memcpy((uint8_t *)base + offset, &v, sizeof(v));
}

void gdblood_sys_variant_store_slot_bool(void *base, size_t offset, const void *var_ptr) {
    if (!base || !var_ptr || !g_rt.to_type[GDEXTENSION_VARIANT_TYPE_BOOL]) { return; }
    GDExtensionBool v = 0;
    g_rt.to_type[GDEXTENSION_VARIANT_TYPE_BOOL](&v, (GDExtensionVariantPtr)var_ptr);
    uint8_t out = v ? 1 : 0;
    memcpy((uint8_t *)base + offset, &out, sizeof(out));
}

void gdblood_sys_variant_store_slot_object(void *base, size_t offset, const void *var_ptr) {
    if (!base || !var_ptr || !g_rt.to_type[GDEXTENSION_VARIANT_TYPE_OBJECT]) { return; }
    void *v = NULL;
    g_rt.to_type[GDEXTENSION_VARIANT_TYPE_OBJECT](&v, (GDExtensionVariantPtr)var_ptr);
    memcpy((uint8_t *)base + offset, &v, sizeof(v));
}

void gdblood_sys_variant_load_slot_f64(const void *base, size_t offset, void *out_var) {
    if (!base || !out_var || !g_rt.from_type[GDEXTENSION_VARIANT_TYPE_FLOAT]) { return; }
    double v = 0.0;
    memcpy(&v, (const uint8_t *)base + offset, sizeof(v));
    g_rt.from_type[GDEXTENSION_VARIANT_TYPE_FLOAT](out_var, &v);
}

void gdblood_sys_variant_load_slot_i64(const void *base, size_t offset, void *out_var) {
    if (!base || !out_var || !g_rt.from_type[GDEXTENSION_VARIANT_TYPE_INT]) { return; }
    int64_t v = 0;
    memcpy(&v, (const uint8_t *)base + offset, sizeof(v));
    g_rt.from_type[GDEXTENSION_VARIANT_TYPE_INT](out_var, &v);
}

void gdblood_sys_variant_load_slot_bool(const void *base, size_t offset, void *out_var) {
    if (!base || !out_var || !g_rt.from_type[GDEXTENSION_VARIANT_TYPE_BOOL]) { return; }
    uint8_t raw = 0;
    memcpy(&raw, (const uint8_t *)base + offset, sizeof(raw));
    GDExtensionBool v = raw ? 1 : 0;
    g_rt.from_type[GDEXTENSION_VARIANT_TYPE_BOOL](out_var, &v);
}

void gdblood_sys_variant_load_slot_object(const void *base, size_t offset, void *out_var) {
    if (!base || !out_var || !g_rt.from_type[GDEXTENSION_VARIANT_TYPE_OBJECT]) { return; }
    void *v = NULL;
    memcpy(&v, (const uint8_t *)base + offset, sizeof(v));
    g_rt.from_type[GDEXTENSION_VARIANT_TYPE_OBJECT](out_var, &v);
}

// --- Staged generic ptrcall, utility call, and builtin method call ---

static void gdblood_ptrcall_build_arg_ptrs(
    gdblood_ptrcall_stage_t *st, GDExtensionConstTypePtr out_ptrs[GDBLOOD_MAX_STAGED_ARGS]) {
    for (int64_t i = 0; i < st->arg_count; ++i) {
        gdblood_ptarg_t *arg = &st->args[i];
        switch (arg->kind) {
            case GDBLOOD_PTARG_BOOL: out_ptrs[i] = &arg->data.b; break;
            case GDBLOOD_PTARG_I64: out_ptrs[i] = &arg->data.i64; break;
            case GDBLOOD_PTARG_F64: out_ptrs[i] = &arg->data.f64; break;
            case GDBLOOD_PTARG_VEC2: out_ptrs[i] = &arg->data.v2; break;
            case GDBLOOD_PTARG_VEC3: out_ptrs[i] = &arg->data.v3; break;
            case GDBLOOD_PTARG_COLOR: out_ptrs[i] = &arg->data.col; break;
            case GDBLOOD_PTARG_RID: out_ptrs[i] = &arg->data.rid; break;
            case GDBLOOD_PTARG_OBJ: out_ptrs[i] = &arg->data.obj; break;
            case GDBLOOD_PTARG_STRING: out_ptrs[i] = &arg->data.str; break;
            case GDBLOOD_PTARG_STRING_NAME: out_ptrs[i] = &arg->data.sn; break;
            case GDBLOOD_PTARG_NODE_PATH: out_ptrs[i] = &arg->data.np; break;
            case GDBLOOD_PTARG_VARIANT: out_ptrs[i] = &arg->data.var; break;
            case GDBLOOD_PTARG_BYTES: out_ptrs[i] = arg->data.raw; break;
        }
    }
}

static uint8_t gdblood_ptrcall_dispatch(void *ret_ptr, uint8_t keep_self) {
    gdblood_tls_state_t *tls = gdblood_get_tls();
    if (!tls) { return 0; }
    gdblood_ptrcall_stage_t *st = &tls->ptrcall_stage;
    uint8_t ok = 0;
    if (GDBLOOD_LIKELY(st->target_fn != NULL && !st->overflowed)) {
        GDExtensionConstTypePtr arg_ptrs[GDBLOOD_MAX_STAGED_ARGS];
        if (st->arg_count > 0) {
            gdblood_ptrcall_build_arg_ptrs(st, arg_ptrs);
        }
        const GDExtensionConstTypePtr *args_p = st->arg_count > 0 ? arg_ptrs : NULL;
        if (st->kind == GDBLOOD_CALL_METHOD && g_rt.object_ptrcall) {
            g_rt.object_ptrcall((GDExtensionMethodBindPtr)st->target_fn, st->object_ptr, args_p, ret_ptr);
            ok = 1;
        } else if (st->kind == GDBLOOD_CALL_UTILITY) {
            ((GDExtensionPtrUtilityFunction)st->target_fn)(ret_ptr, args_p, (int32_t)st->arg_count);
            ok = 1;
        } else if (st->kind == GDBLOOD_CALL_BUILTIN) {
            ((GDExtensionPtrBuiltInMethod)st->target_fn)(
                st->object_ptr, args_p, ret_ptr, (int32_t)st->arg_count);
            ok = 1;
        }
    } else if (st->overflowed) {
        gdblood_report_internal_error(
            "staged ptrcall exceeded GDBLOOD_MAX_STAGED_ARGS or ABI size", "gdblood_ptrcall_dispatch");
    } else {
        gdblood_report_internal_error(
            "staged ptrcall target function or MethodBind was NULL", "gdblood_ptrcall_dispatch");
    }
    tls->last_ptrcall_ok = ok;
    if (!keep_self) {
        gdblood_clear_ptrcall_stage(st);
    }
    return ok;
}

void gdblood_sys_ptrcall_begin(void *method_bind, void *object_ptr) {
    gdblood_tls_state_t *tls = gdblood_get_tls();
    if (!tls) { return; }
    gdblood_clear_ptrcall_stage(&tls->ptrcall_stage);
    tls->ptrcall_stage.kind = GDBLOOD_CALL_METHOD;
    tls->ptrcall_stage.target_fn = method_bind;
    tls->ptrcall_stage.object_ptr = object_ptr;
}

void gdblood_sys_ptrcall_begin_slot(
    uint32_t slot, const uint8_t *cls, size_t cls_len, const uint8_t *mth, size_t mth_len,
    int64_t hash, void *object_ptr) {
    void *mb = gdblood_sys_get_method_bind_slot(slot, cls, cls_len, mth, mth_len, hash);
    gdblood_sys_ptrcall_begin(mb, object_ptr);
}

void gdblood_sys_utility_call_begin_slot(
    uint32_t slot, const uint8_t *name, size_t name_len, int64_t hash) {
    gdblood_tls_state_t *tls = gdblood_get_tls();
    if (!tls) { return; }
    gdblood_clear_ptrcall_stage(&tls->ptrcall_stage);
    tls->ptrcall_stage.kind = GDBLOOD_CALL_UTILITY;
    tls->ptrcall_stage.target_fn = (void *)gdblood_get_utility_slot(slot, name, name_len, hash);
}

void gdblood_sys_builtin_call_begin_slot(
    uint32_t slot, int32_t variant_type, const uint8_t *name, size_t name_len,
    int64_t hash, void *self_ptr) {
    gdblood_tls_state_t *tls = gdblood_get_tls();
    if (!tls) { return; }
    gdblood_clear_ptrcall_stage(&tls->ptrcall_stage);
    tls->ptrcall_stage.kind = GDBLOOD_CALL_BUILTIN;
    tls->ptrcall_stage.self_variant_type = variant_type;
    tls->ptrcall_stage.object_ptr = self_ptr;
    tls->ptrcall_stage.target_fn = (void *)gdblood_get_builtin_method_slot(
        slot, variant_type, name, name_len, hash);
}

void gdblood_sys_builtin_call_begin_bytes(
    uint32_t slot, int32_t variant_type, const uint8_t *name, size_t name_len,
    int64_t hash, const uint8_t *self_bytes, size_t self_len) {
    gdblood_tls_state_t *tls = gdblood_get_tls();
    if (!tls) { return; }
    gdblood_clear_ptrcall_stage(&tls->ptrcall_stage);
    gdblood_ptrcall_stage_t *st = &tls->ptrcall_stage;
    st->kind = GDBLOOD_CALL_BUILTIN;
    st->self_variant_type = variant_type;
    st->target_fn = (void *)gdblood_get_builtin_method_slot(
        slot, variant_type, name, name_len, hash);
    if (variant_type <= 0 || variant_type >= GDEXTENSION_VARIANT_TYPE_VARIANT_MAX) {
        st->overflowed = 1;
        return;
    }
    uint32_t sz = k_variant_type_sizes[variant_type];
    if (!self_bytes || self_len < sz || sz > GDBLOOD_MAX_RAW_ARG_BYTES) {
        st->overflowed = 1;
        return;
    }
    if (g_rt.destroy_type[variant_type] && g_rt.ctor_copy[variant_type]) {
        _Alignas(8) uint8_t aligned_src[GDBLOOD_MAX_RAW_ARG_BYTES];
        memcpy(aligned_src, self_bytes, sz);
        GDExtensionConstTypePtr args[1] = {aligned_src};
        g_rt.ctor_copy[variant_type](st->self_raw, args);
        st->self_owns_copy = 1;
    } else {
        memcpy(st->self_raw, self_bytes, sz);
    }
    st->object_ptr = st->self_raw;
}

static gdblood_ptarg_t *gdblood_ptrcall_alloc_slot(void) {
    gdblood_tls_state_t *tls = gdblood_get_tls();
    if (!tls) { return NULL; }
    gdblood_ptrcall_stage_t *st = &tls->ptrcall_stage;
    if (st->arg_count >= GDBLOOD_MAX_STAGED_ARGS) {
        st->overflowed = 1;
        return NULL;
    }
    return &st->args[st->arg_count++];
}

void gdblood_sys_ptrcall_push_bool(uint8_t value) {
    gdblood_ptarg_t *slot = gdblood_ptrcall_alloc_slot();
    if (!slot) { return; }
    slot->kind = GDBLOOD_PTARG_BOOL;
    slot->data.b = value ? 1 : 0;
}
void gdblood_sys_ptrcall_push_i64(int64_t value) {
    gdblood_ptarg_t *slot = gdblood_ptrcall_alloc_slot();
    if (!slot) { return; }
    slot->kind = GDBLOOD_PTARG_I64;
    slot->data.i64 = value;
}
void gdblood_sys_ptrcall_push_f64(double value) {
    gdblood_ptarg_t *slot = gdblood_ptrcall_alloc_slot();
    if (!slot) { return; }
    slot->kind = GDBLOOD_PTARG_F64;
    slot->data.f64 = value;
}
void gdblood_sys_ptrcall_push_vec2(float x, float y) {
    gdblood_ptarg_t *slot = gdblood_ptrcall_alloc_slot();
    if (!slot) { return; }
    slot->kind = GDBLOOD_PTARG_VEC2;
    slot->data.v2.x = (gdblood_real_t)x;
    slot->data.v2.y = (gdblood_real_t)y;
}
void gdblood_sys_ptrcall_push_vec3(float x, float y, float z) {
    gdblood_ptarg_t *slot = gdblood_ptrcall_alloc_slot();
    if (!slot) { return; }
    slot->kind = GDBLOOD_PTARG_VEC3;
    slot->data.v3.x = (gdblood_real_t)x;
    slot->data.v3.y = (gdblood_real_t)y;
    slot->data.v3.z = (gdblood_real_t)z;
}
void gdblood_sys_ptrcall_push_color(float r, float g, float b, float a) {
    gdblood_ptarg_t *slot = gdblood_ptrcall_alloc_slot();
    if (!slot) { return; }
    slot->kind = GDBLOOD_PTARG_COLOR;
    slot->data.col.r = r;
    slot->data.col.g = g;
    slot->data.col.b = b;
    slot->data.col.a = a;
}
void gdblood_sys_ptrcall_push_rid(uint64_t rid) {
    gdblood_ptarg_t *slot = gdblood_ptrcall_alloc_slot();
    if (!slot) { return; }
    slot->kind = GDBLOOD_PTARG_RID;
    slot->data.rid = rid;
}
void gdblood_sys_ptrcall_push_obj(void *object_ptr) {
    gdblood_ptarg_t *slot = gdblood_ptrcall_alloc_slot();
    if (!slot) { return; }
    slot->kind = GDBLOOD_PTARG_OBJ;
    slot->data.obj = object_ptr;
}
void gdblood_sys_ptrcall_push_string_utf8(const uint8_t *utf8, size_t len) {
    gdblood_ptarg_t *slot = gdblood_ptrcall_alloc_slot();
    if (!slot) { return; }
    slot->kind = GDBLOOD_PTARG_STRING;
    memset(&slot->data.str, 0, sizeof(slot->data.str));
    if (g_rt.string_new_utf8) {
        g_rt.string_new_utf8(&slot->data.str, (const char *)(utf8 ? utf8 : (const uint8_t *)""), (GDExtensionInt)len);
    }
}
void gdblood_sys_ptrcall_push_string_name_utf8(const uint8_t *utf8, size_t len) {
    gdblood_ptarg_t *slot = gdblood_ptrcall_alloc_slot();
    if (!slot) { return; }
    slot->kind = GDBLOOD_PTARG_STRING_NAME;
    memset(&slot->data.sn, 0, sizeof(slot->data.sn));
    if (g_rt.string_name_new_utf8) {
        g_rt.string_name_new_utf8(&slot->data.sn, (const char *)(utf8 ? utf8 : (const uint8_t *)""), (GDExtensionInt)len);
    }
}
void gdblood_sys_ptrcall_push_node_path_utf8(const uint8_t *utf8, size_t len) {
    gdblood_ptarg_t *slot = gdblood_ptrcall_alloc_slot();
    if (!slot) { return; }
    slot->kind = GDBLOOD_PTARG_NODE_PATH;
    memset(&slot->data.np, 0, sizeof(slot->data.np));
    gdblood_sys_node_path_new_utf8(&slot->data.np, utf8, len);
}
void gdblood_sys_ptrcall_push_variant(const void *var_ptr) {
    gdblood_ptarg_t *slot = gdblood_ptrcall_alloc_slot();
    if (!slot) { return; }
    slot->kind = GDBLOOD_PTARG_VARIANT;
    memset(&slot->data.var, 0, sizeof(slot->data.var));
    if (var_ptr) {
        gdblood_sys_variant_new_copy(&slot->data.var, var_ptr);
    } else {
        gdblood_sys_variant_new_nil(&slot->data.var);
    }
}
void gdblood_sys_ptrcall_push_bytes(int32_t variant_type, const uint8_t *src, size_t len) {
    gdblood_tls_state_t *tls = gdblood_get_tls();
    if (!tls) { return; }
    if (variant_type <= 0 || variant_type >= GDEXTENSION_VARIANT_TYPE_VARIANT_MAX) {
        tls->ptrcall_stage.overflowed = 1;
        return;
    }
    uint32_t sz = k_variant_type_sizes[variant_type];
    if (!src || len < sz || sz > GDBLOOD_MAX_RAW_ARG_BYTES) {
        tls->ptrcall_stage.overflowed = 1;
        return;
    }
    gdblood_ptarg_t *slot = gdblood_ptrcall_alloc_slot();
    if (!slot) { return; }
    slot->kind = GDBLOOD_PTARG_BYTES;
    slot->variant_type = variant_type;
    slot->owns_destructor = 0;
    if (g_rt.destroy_type[variant_type] && g_rt.ctor_copy[variant_type]) {
        _Alignas(8) uint8_t aligned_src[GDBLOOD_MAX_RAW_ARG_BYTES];
        memcpy(aligned_src, src, sz);
        GDExtensionConstTypePtr args[1] = {aligned_src};
        g_rt.ctor_copy[variant_type](slot->data.raw, args);
        slot->owns_destructor = 1;
    } else {
        memcpy(slot->data.raw, src, sz);
    }
}

uint8_t gdblood_sys_ptrcall_commit_void(void) {
    return gdblood_ptrcall_dispatch(NULL, 0);
}
double gdblood_sys_ptrcall_commit_f64(void) {
    double ret = 0.0;
    gdblood_ptrcall_dispatch(&ret, 0);
    return ret;
}
int64_t gdblood_sys_ptrcall_commit_i64(void) {
    int64_t ret = 0;
    gdblood_ptrcall_dispatch(&ret, 0);
    return ret;
}
uint8_t gdblood_sys_ptrcall_commit_bool(void) {
    GDExtensionBool ret = 0;
    gdblood_ptrcall_dispatch(&ret, 0);
    return (uint8_t)ret;
}
uint64_t gdblood_sys_ptrcall_commit_rid(void) {
    uint64_t ret = 0;
    gdblood_ptrcall_dispatch(&ret, 0);
    return ret;
}
void gdblood_sys_ptrcall_commit_vec2(float *out_x, float *out_y) {
    gdblood_vec2_t ret = {0, 0};
    gdblood_ptrcall_dispatch(&ret, 0);
    if (out_x) { *out_x = (float)ret.x; }
    if (out_y) { *out_y = (float)ret.y; }
}
void gdblood_sys_ptrcall_commit_vec3(float *out_x, float *out_y, float *out_z) {
    gdblood_vec3_t ret = {0, 0, 0};
    gdblood_ptrcall_dispatch(&ret, 0);
    if (out_x) { *out_x = (float)ret.x; }
    if (out_y) { *out_y = (float)ret.y; }
    if (out_z) { *out_z = (float)ret.z; }
}
void gdblood_sys_ptrcall_commit_color(float *out_r, float *out_g, float *out_b, float *out_a) {
    gdblood_color_t ret = {0, 0, 0, 0};
    gdblood_ptrcall_dispatch(&ret, 0);
    if (out_r) { *out_r = ret.r; }
    if (out_g) { *out_g = ret.g; }
    if (out_b) { *out_b = ret.b; }
    if (out_a) { *out_a = ret.a; }
}
void *gdblood_sys_ptrcall_commit_obj(void) {
    void *ret = NULL;
    gdblood_ptrcall_dispatch(&ret, 0);
    return ret;
}
int64_t gdblood_sys_ptrcall_commit_string_utf8(uint8_t *out_buf, size_t max_len) {
    gdblood_string_t ret = {{0}};
    if (!gdblood_ptrcall_dispatch(&ret, 0)) { return 0; }
    int64_t len = gdblood_sys_string_to_utf8_len(&ret);
    if (out_buf && max_len > 0) {
        gdblood_sys_string_to_utf8_copy(&ret, out_buf, max_len);
    }
    gdblood_destroy_string_safe(&ret);
    return len;
}
void gdblood_sys_ptrcall_commit_string_raw(void *out_string) {
    gdblood_ptrcall_dispatch(out_string, 0);
}
void gdblood_sys_ptrcall_commit_string_name_raw(void *out_sn) {
    gdblood_ptrcall_dispatch(out_sn, 0);
}
void gdblood_sys_ptrcall_commit_variant(void *out_var) {
    if (!out_var) {
        gdblood_ptrcall_dispatch(NULL, 0);
        return;
    }
    gdblood_ptrcall_dispatch(out_var, 0);
}
uint8_t gdblood_sys_ptrcall_commit_bytes(int32_t variant_type, uint8_t *out_buf, size_t len) {
    if (!out_buf || variant_type <= 0 || variant_type >= GDEXTENSION_VARIANT_TYPE_VARIANT_MAX) {
        gdblood_ptrcall_dispatch(NULL, 0);
        return 0;
    }
    uint32_t sz = k_variant_type_sizes[variant_type];
    if (len < sz || sz > GDBLOOD_MAX_RAW_ARG_BYTES) {
        gdblood_ptrcall_dispatch(NULL, 0);
        return 0;
    }
    _Alignas(8) uint8_t aligned[GDBLOOD_MAX_RAW_ARG_BYTES];
    memset(aligned, 0, sz);
    uint8_t ok = gdblood_ptrcall_dispatch(aligned, 0);
    if (ok) {
        memcpy(out_buf, aligned, sz);
    }
    return ok;
}
uint8_t gdblood_sys_builtin_call_commit_self(uint8_t *out_self_buf, size_t len) {
    gdblood_tls_state_t *tls = gdblood_get_tls();
    if (!tls) { return 0; }
    int32_t vt = tls->ptrcall_stage.self_variant_type;
    uint8_t ok = gdblood_ptrcall_dispatch(NULL, 1);
    if (ok && out_self_buf && vt > 0 && vt < GDEXTENSION_VARIANT_TYPE_VARIANT_MAX) {
        uint32_t sz = k_variant_type_sizes[vt];
        if (len >= sz) {
            memcpy(out_self_buf, tls->ptrcall_stage.self_raw, sz);
            // Ownership transfers to caller if self_owns_copy was set.
            tls->ptrcall_stage.self_owns_copy = 0;
        }
    }
    gdblood_clear_ptrcall_stage(&tls->ptrcall_stage);
    return ok;
}

// --- Thread-local return accessors ---

float gdblood_sys_last_f32(int32_t index) {
    gdblood_tls_state_t *tls = g_tls;
    return (tls && index >= 0 && index < 4) ? tls->last_f32[index] : 0.0f;
}
double gdblood_sys_last_f64(int32_t index) {
    gdblood_tls_state_t *tls = g_tls;
    return (tls && index >= 0 && index < 4) ? tls->last_f64[index] : 0.0;
}
int64_t gdblood_sys_last_utf8_len(void) {
    gdblood_tls_state_t *tls = g_tls;
    return tls ? (int64_t)tls->last_utf8_len : 0;
}
int64_t gdblood_sys_last_utf8_copy(uint8_t *out_buf, size_t max_len) {
    gdblood_tls_state_t *tls = g_tls;
    if (!tls || !out_buf || max_len == 0 || tls->last_utf8_len == 0) {
        return 0;
    }
    const uint8_t *src = tls->last_utf8_heap ? tls->last_utf8_heap : tls->last_utf8_stack;
    size_t n = tls->last_utf8_len < max_len ? tls->last_utf8_len : max_len;
    memcpy(out_buf, src, n);
    return (int64_t)n;
}

int64_t gdblood_sys_variant_read_utf8(const void *var_ptr) {
    if (!var_ptr || !g_rt.to_type[GDEXTENSION_VARIANT_TYPE_STRING] || !g_rt.string_to_utf8) {
        return gdblood_capture_godot_string_utf8(NULL);
    }
    gdblood_string_t str = {{0}};
    g_rt.to_type[GDEXTENSION_VARIANT_TYPE_STRING](&str, (GDExtensionVariantPtr)var_ptr);
    int64_t len = gdblood_capture_godot_string_utf8(&str);
    gdblood_destroy_string_safe(&str);
    return len;
}
void gdblood_sys_variant_read_vec2(const void *var_ptr) {
    gdblood_tls_state_t *tls = gdblood_get_tls();
    if (!tls) { return; }
    gdblood_vec2_t v = {0, 0};
    if (var_ptr && g_rt.to_type[GDEXTENSION_VARIANT_TYPE_VECTOR2]) {
        g_rt.to_type[GDEXTENSION_VARIANT_TYPE_VECTOR2](&v, (GDExtensionVariantPtr)var_ptr);
    }
    tls->last_f32[0] = (float)v.x; tls->last_f32[1] = (float)v.y; tls->last_f32[2] = 0.0f; tls->last_f32[3] = 0.0f;
    tls->last_f64[0] = (double)v.x; tls->last_f64[1] = (double)v.y; tls->last_f64[2] = 0.0; tls->last_f64[3] = 0.0;
}
void gdblood_sys_variant_read_vec3(const void *var_ptr) {
    gdblood_tls_state_t *tls = gdblood_get_tls();
    if (!tls) { return; }
    gdblood_vec3_t v = {0, 0, 0};
    if (var_ptr && g_rt.to_type[GDEXTENSION_VARIANT_TYPE_VECTOR3]) {
        g_rt.to_type[GDEXTENSION_VARIANT_TYPE_VECTOR3](&v, (GDExtensionVariantPtr)var_ptr);
    }
    tls->last_f32[0] = (float)v.x; tls->last_f32[1] = (float)v.y; tls->last_f32[2] = (float)v.z; tls->last_f32[3] = 0.0f;
    tls->last_f64[0] = (double)v.x; tls->last_f64[1] = (double)v.y; tls->last_f64[2] = (double)v.z; tls->last_f64[3] = 0.0;
}
void gdblood_sys_variant_read_color(const void *var_ptr) {
    gdblood_tls_state_t *tls = gdblood_get_tls();
    if (!tls) { return; }
    gdblood_color_t c = {0, 0, 0, 0};
    if (var_ptr && g_rt.to_type[GDEXTENSION_VARIANT_TYPE_COLOR]) {
        g_rt.to_type[GDEXTENSION_VARIANT_TYPE_COLOR](&c, (GDExtensionVariantPtr)var_ptr);
    }
    tls->last_f32[0] = c.r; tls->last_f32[1] = c.g; tls->last_f32[2] = c.b; tls->last_f32[3] = c.a;
    tls->last_f64[0] = c.r; tls->last_f64[1] = c.g; tls->last_f64[2] = c.b; tls->last_f64[3] = c.a;
}

void gdblood_sys_ptrcall_commit_vec2_last(void) {
    gdblood_tls_state_t *tls = gdblood_get_tls();
    gdblood_vec2_t ret = {0, 0};
    gdblood_ptrcall_dispatch(&ret, 0);
    if (!tls) { return; }
    tls->last_f32[0] = (float)ret.x; tls->last_f32[1] = (float)ret.y; tls->last_f32[2] = 0.0f; tls->last_f32[3] = 0.0f;
    tls->last_f64[0] = (double)ret.x; tls->last_f64[1] = (double)ret.y; tls->last_f64[2] = 0.0; tls->last_f64[3] = 0.0;
}
void gdblood_sys_ptrcall_commit_vec3_last(void) {
    gdblood_tls_state_t *tls = gdblood_get_tls();
    gdblood_vec3_t ret = {0, 0, 0};
    gdblood_ptrcall_dispatch(&ret, 0);
    if (!tls) { return; }
    tls->last_f32[0] = (float)ret.x; tls->last_f32[1] = (float)ret.y; tls->last_f32[2] = (float)ret.z; tls->last_f32[3] = 0.0f;
    tls->last_f64[0] = (double)ret.x; tls->last_f64[1] = (double)ret.y; tls->last_f64[2] = (double)ret.z; tls->last_f64[3] = 0.0;
}
void gdblood_sys_ptrcall_commit_color_last(void) {
    gdblood_tls_state_t *tls = gdblood_get_tls();
    gdblood_color_t ret = {0, 0, 0, 0};
    gdblood_ptrcall_dispatch(&ret, 0);
    if (!tls) { return; }
    tls->last_f32[0] = ret.r; tls->last_f32[1] = ret.g; tls->last_f32[2] = ret.b; tls->last_f32[3] = ret.a;
    tls->last_f64[0] = ret.r; tls->last_f64[1] = ret.g; tls->last_f64[2] = ret.b; tls->last_f64[3] = ret.a;
}
int64_t gdblood_sys_ptrcall_commit_string_last(void) {
    gdblood_string_t ret = {{0}};
    if (!gdblood_ptrcall_dispatch(&ret, 0)) {
        return gdblood_capture_godot_string_utf8(NULL);
    }
    int64_t len = gdblood_capture_godot_string_utf8(&ret);
    gdblood_destroy_string_safe(&ret);
    return len;
}
int64_t gdblood_sys_ptrcall_commit_string_name_last(void) {
    gdblood_string_name_t ret = {{0}};
    if (!gdblood_ptrcall_dispatch(&ret, 0)) {
        return gdblood_capture_godot_string_utf8(NULL);
    }
    int64_t len = gdblood_capture_string_name_utf8(&ret);
    gdblood_destroy_string_name_safe(&ret);
    return len;
}
int64_t gdblood_sys_ptrcall_commit_node_path_last(void) {
    gdblood_node_path_t ret = {{0}};
    if (!gdblood_ptrcall_dispatch(&ret, 0)) {
        return gdblood_capture_godot_string_utf8(NULL);
    }
    int64_t len = 0;
    if (g_rt.from_type[GDEXTENSION_VARIANT_TYPE_NODE_PATH] &&
        g_rt.to_type[GDEXTENSION_VARIANT_TYPE_STRING]) {
        gdblood_variant_t var = {{0}};
        gdblood_string_t str = {{0}};
        g_rt.from_type[GDEXTENSION_VARIANT_TYPE_NODE_PATH](&var, &ret);
        g_rt.to_type[GDEXTENSION_VARIANT_TYPE_STRING](&str, &var);
        len = gdblood_capture_godot_string_utf8(&str);
        gdblood_destroy_string_safe(&str);
        gdblood_destroy_variant_safe(&var);
    }
    gdblood_destroy_type_safe(GDEXTENSION_VARIANT_TYPE_NODE_PATH, &ret);
    return len;
}

// --- Variant calls (varargs & emit_signal) ---

int32_t gdblood_sys_object_call(
    void *method_bind,
    void *object_ptr,
    const void *const *var_args,
    int64_t arg_count,
    void *ret_var) {
    if (!g_rt.object_call || !method_bind || !object_ptr) {
        return (int32_t)GDEXTENSION_CALL_ERROR_INVALID_METHOD;
    }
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
    if (!g_rt.mb_object_emit_signal || !g_rt.object_call || !object_ptr || !signal_name ||
        arg_count < 0 || !g_rt.string_name_new_utf8 ||
        !g_rt.from_type[GDEXTENSION_VARIANT_TYPE_STRING_NAME] || !g_rt.variant_new_nil) {
        return (int32_t)GDEXTENSION_CALL_ERROR_INVALID_METHOD;
    }
    const gdblood_string_name_t *cached_sn = gdblood_intern_string_name(signal_name, signal_len);
    gdblood_string_name_t tmp_sn = {{0}};
    if (!cached_sn) {
        g_rt.string_name_new_utf8(&tmp_sn, (const char *)signal_name, (GDExtensionInt)signal_len);
        cached_sn = &tmp_sn;
    }
    gdblood_variant_t sig_var = {{0}};
    gdblood_variant_t ret_var = {{0}};
    g_rt.from_type[GDEXTENSION_VARIANT_TYPE_STRING_NAME](&sig_var, (GDExtensionTypePtr)cached_sn);
    if (cached_sn == &tmp_sn) { gdblood_destroy_string_name_safe(&tmp_sn); }
    g_rt.variant_new_nil(&ret_var);

    int64_t total = arg_count + 1;
    const void *stack_packed[GDBLOOD_MAX_STAGED_ARGS + 1];
    const void **packed = stack_packed;
    uint8_t heap_allocated = 0;
    if (total > GDBLOOD_MAX_STAGED_ARGS + 1) {
        packed = (const void **)malloc((size_t)total * sizeof(void *));
        if (!packed) {
            gdblood_destroy_variant_safe(&ret_var);
            gdblood_destroy_variant_safe(&sig_var);
            return (int32_t)GDEXTENSION_CALL_ERROR_INVALID_ARGUMENT;
        }
        heap_allocated = 1;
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

    if (heap_allocated) { free(packed); }
    gdblood_destroy_variant_safe(&ret_var);
    gdblood_destroy_variant_safe(&sig_var);
    return (int32_t)err.error;
}

static gdblood_variant_t *gdblood_var_stage_slot(gdblood_var_stage_t *st) {
    if (st->arg_count >= GDBLOOD_MAX_STAGED_ARGS) {
        st->overflowed = 1;
        return NULL;
    }
    return &st->args[st->arg_count++];
}

void gdblood_sys_varcall_begin_slot(
    uint32_t slot, const uint8_t *cls, size_t cls_len, const uint8_t *mth, size_t mth_len,
    int64_t hash, void *object_ptr) {
    gdblood_tls_state_t *tls = gdblood_get_tls();
    if (!tls) { return; }
    gdblood_clear_var_stage(&tls->varcall_stage);
    tls->varcall_stage.object_ptr = object_ptr;
    tls->varcall_stage.method_bind = gdblood_sys_get_method_bind_slot(
        slot, cls, cls_len, mth, mth_len, hash);
}
static void gdblood_stage_variant_bytes(
    gdblood_variant_t *v, uint8_t *overflowed,
    int32_t variant_type, const uint8_t *src, size_t len) {
    if (v && !gdblood_sys_variant_from_bytes(variant_type, v, src, len)) {
        *overflowed = 1;
        gdblood_sys_variant_new_nil(v);
    }
}

static void gdblood_stage_variant_copy(gdblood_variant_t *v, const void *var_ptr) {
    if (!v) { return; }
    if (var_ptr) { gdblood_sys_variant_new_copy(v, var_ptr); }
    else { gdblood_sys_variant_new_nil(v); }
}

void gdblood_sys_varcall_push_nil(void) {
    gdblood_tls_state_t *tls = gdblood_get_tls();
    gdblood_variant_t *v = tls ? gdblood_var_stage_slot(&tls->varcall_stage) : NULL;
    if (v) { gdblood_sys_variant_new_nil(v); }
}
void gdblood_sys_varcall_push_bool(uint8_t value) {
    gdblood_tls_state_t *tls = gdblood_get_tls();
    gdblood_variant_t *v = tls ? gdblood_var_stage_slot(&tls->varcall_stage) : NULL;
    if (v) { gdblood_sys_variant_from_bool(v, value); }
}
void gdblood_sys_varcall_push_i64(int64_t value) {
    gdblood_tls_state_t *tls = gdblood_get_tls();
    gdblood_variant_t *v = tls ? gdblood_var_stage_slot(&tls->varcall_stage) : NULL;
    if (v) { gdblood_sys_variant_from_i64(v, value); }
}
void gdblood_sys_varcall_push_f64(double value) {
    gdblood_tls_state_t *tls = gdblood_get_tls();
    gdblood_variant_t *v = tls ? gdblood_var_stage_slot(&tls->varcall_stage) : NULL;
    if (v) { gdblood_sys_variant_from_f64(v, value); }
}
void gdblood_sys_varcall_push_utf8(const uint8_t *utf8, size_t len) {
    gdblood_tls_state_t *tls = gdblood_get_tls();
    gdblood_variant_t *v = tls ? gdblood_var_stage_slot(&tls->varcall_stage) : NULL;
    if (v) { gdblood_sys_string_set_variant(v, utf8, len); }
}
void gdblood_sys_varcall_push_string_name_utf8(const uint8_t *utf8, size_t len) {
    gdblood_tls_state_t *tls = gdblood_get_tls();
    gdblood_variant_t *v = tls ? gdblood_var_stage_slot(&tls->varcall_stage) : NULL;
    if (v) { gdblood_sys_variant_from_string_name_utf8(v, utf8, len); }
}
void gdblood_sys_varcall_push_node_path_utf8(const uint8_t *utf8, size_t len) {
    gdblood_tls_state_t *tls = gdblood_get_tls();
    gdblood_variant_t *v = tls ? gdblood_var_stage_slot(&tls->varcall_stage) : NULL;
    if (v) { gdblood_sys_variant_from_node_path_utf8(v, utf8, len); }
}
void gdblood_sys_varcall_push_rid(uint64_t rid) {
    gdblood_tls_state_t *tls = gdblood_get_tls();
    gdblood_variant_t *v = tls ? gdblood_var_stage_slot(&tls->varcall_stage) : NULL;
    if (v) { gdblood_sys_variant_from_rid(v, rid); }
}
void gdblood_sys_varcall_push_object(void *object_ptr) {
    gdblood_tls_state_t *tls = gdblood_get_tls();
    gdblood_variant_t *v = tls ? gdblood_var_stage_slot(&tls->varcall_stage) : NULL;
    if (v) { gdblood_sys_variant_from_object(v, object_ptr); }
}
void gdblood_sys_varcall_push_bytes(int32_t variant_type, const uint8_t *src, size_t len) {
    gdblood_tls_state_t *tls = gdblood_get_tls();
    if (!tls) { return; }
    gdblood_stage_variant_bytes(
        gdblood_var_stage_slot(&tls->varcall_stage), &tls->varcall_stage.overflowed,
        variant_type, src, len);
}
void gdblood_sys_varcall_push_variant(const void *var_ptr) {
    gdblood_tls_state_t *tls = gdblood_get_tls();
    if (tls) { gdblood_stage_variant_copy(gdblood_var_stage_slot(&tls->varcall_stage), var_ptr); }
}
int32_t gdblood_sys_varcall_commit(void *ret_var) {
    gdblood_tls_state_t *tls = gdblood_get_tls();
    if (!tls) { return (int32_t)GDEXTENSION_CALL_ERROR_INVALID_METHOD; }
    gdblood_var_stage_t *st = &tls->varcall_stage;
    if (st->overflowed) {
        gdblood_report_internal_error("varcall staging overflowed", "gdblood_sys_varcall_commit");
        gdblood_clear_var_stage(st);
        return (int32_t)GDEXTENSION_CALL_ERROR_TOO_MANY_ARGUMENTS;
    }
    const void *var_ptrs[GDBLOOD_MAX_STAGED_ARGS];
    for (int64_t i = 0; i < st->arg_count; ++i) {
        var_ptrs[i] = &st->args[i];
    }
    gdblood_variant_t sink = {{0}};
    void *ret_p = ret_var;
    if (!ret_p) {
        gdblood_sys_variant_new_nil(&sink);
        ret_p = &sink;
    }
    int32_t rc = gdblood_sys_object_call(
        st->method_bind, st->object_ptr, var_ptrs, st->arg_count, ret_p);
    if (ret_p == &sink) {
        gdblood_destroy_variant_safe(&sink);
    }
    gdblood_clear_var_stage(st);
    return rc;
}

// --- ClassDB extension registration ---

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

void gdblood_sys_set_extended_callbacks(
    gdblood_property_can_revert_fn can_revert_cb,
    gdblood_property_get_revert_fn get_revert_cb,
    gdblood_to_string_fn to_string_cb,
    gdblood_reference_fn reference_cb,
    gdblood_unreference_fn unreference_cb,
    gdblood_method_ptrcall_fn method_ptrcall_cb) {
    g_rt.can_revert_cb = can_revert_cb;
    g_rt.get_revert_cb = get_revert_cb;
    g_rt.to_string_cb = to_string_cb;
    g_rt.reference_cb = reference_cb;
    g_rt.unreference_cb = unreference_cb;
    g_rt.method_ptrcall_cb = method_ptrcall_cb;
}

void gdblood_sys_set_lifecycle_callbacks(
    gdblood_recreate_instance_fn recreate_cb,
    gdblood_get_property_list_fn get_property_list_cb,
    gdblood_free_property_list_fn free_property_list_cb,
    gdblood_validate_property_fn validate_property_cb,
    gdblood_get_virtual_call_data_fn get_virtual_call_data_cb,
    gdblood_call_virtual_with_data_fn call_virtual_with_data_cb) {
    g_rt.recreate_cb = recreate_cb;
    g_rt.get_property_list_cb = get_property_list_cb;
    g_rt.free_property_list_cb = free_property_list_cb;
    g_rt.validate_property_cb = validate_property_cb;
    g_rt.get_virtual_call_data_cb = get_virtual_call_data_cb;
    g_rt.call_virtual_with_data_cb = call_virtual_with_data_cb;
}

void gdblood_sys_register_class_ex(
    const uint8_t *class_name, size_t class_len,
    const uint8_t *parent_name, size_t parent_len,
    int64_t class_tag,
    uint8_t is_virtual,
    uint8_t is_abstract,
    uint8_t is_exposed,
    uint8_t is_runtime,
    const uint8_t *icon_path, size_t icon_len) {
    if (!g_rt.classdb_register_class6 || !g_rt.string_name_new_utf8 || !class_name || !parent_name) {
        return;
    }
    gdblood_string_name_t cls_sn = {{0}};
    gdblood_string_name_t parent_sn = {{0}};
    gdblood_string_t icon_str = {{0}};
    g_rt.string_name_new_utf8(&cls_sn, (const char *)class_name, (GDExtensionInt)class_len);
    g_rt.string_name_new_utf8(&parent_sn, (const char *)parent_name, (GDExtensionInt)parent_len);
    if (icon_path && icon_len > 0) {
        g_rt.string_new_utf8(&icon_str, (const char *)icon_path, (GDExtensionInt)icon_len);
    }

    GDExtensionClassCreationInfo6 info;
    memset(&info, 0, sizeof(info));
    info.is_virtual = is_virtual ? 1 : 0;
    info.is_abstract = is_abstract ? 1 : 0;
    info.is_exposed = is_exposed ? 1 : 0;
    info.is_runtime = is_runtime ? 1 : 0;
    info.icon_path = (icon_path && icon_len > 0) ? &icon_str : NULL;
    info.set_func = g_rt.set_cb ? gdblood_trampoline_set : NULL;
    info.get_func = g_rt.get_cb ? gdblood_trampoline_get : NULL;
    info.get_property_list_func = g_rt.get_property_list_cb ? gdblood_trampoline_get_property_list : NULL;
    info.free_property_list_func = g_rt.get_property_list_cb ? gdblood_trampoline_free_property_list : NULL;
    info.property_can_revert_func = g_rt.can_revert_cb ? gdblood_trampoline_property_can_revert : NULL;
    info.property_get_revert_func = g_rt.get_revert_cb ? gdblood_trampoline_property_get_revert : NULL;
    info.validate_property_func = g_rt.validate_property_cb ? gdblood_trampoline_validate_property : NULL;
    info.notification_func = g_rt.notification_cb ? gdblood_trampoline_notification : NULL;
    info.to_string_func = g_rt.to_string_cb ? gdblood_trampoline_to_string : NULL;
    info.reference_func = g_rt.reference_cb ? gdblood_trampoline_reference : NULL;
    info.unreference_func = g_rt.unreference_cb ? gdblood_trampoline_unreference : NULL;
    info.create_instance_func = (!is_virtual && !is_abstract && g_rt.create_cb) ? gdblood_trampoline_create : NULL;
    info.free_instance_func = g_rt.free_cb ? gdblood_trampoline_free : NULL;
    info.recreate_instance_func = (!is_virtual && !is_abstract && g_rt.recreate_cb) ? gdblood_trampoline_recreate : NULL;
    info.get_virtual_func = g_rt.get_virtual_cb ? gdblood_trampoline_get_virtual : NULL;
    info.get_virtual_call_data_func = g_rt.get_virtual_call_data_cb ? gdblood_trampoline_get_virtual_call_data : NULL;
    info.call_virtual_with_data_func = g_rt.call_virtual_with_data_cb ? gdblood_trampoline_call_virtual_with_data : NULL;
    info.class_userdata = (void *)(intptr_t)class_tag;

    g_rt.classdb_register_class6(g_rt.library, &cls_sn, &parent_sn, &info);
    if (icon_path && icon_len > 0) {
        gdblood_destroy_string_safe(&icon_str);
    }
    gdblood_destroy_string_name_safe(&cls_sn);
    gdblood_destroy_string_name_safe(&parent_sn);
}

void gdblood_sys_register_class(
    const uint8_t *class_name, size_t class_len,
    const uint8_t *parent_name, size_t parent_len,
    int64_t class_tag,
    uint8_t is_virtual,
    uint8_t is_abstract,
    uint8_t is_exposed,
    uint8_t is_runtime) {
    gdblood_sys_register_class_ex(
        class_name, class_len, parent_name, parent_len,
        class_tag, is_virtual, is_abstract, is_exposed, is_runtime, NULL, 0);
}

void gdblood_sys_unregister_class(const uint8_t *class_name, size_t class_len) {
    if (!g_rt.classdb_unregister_class || !g_rt.string_name_new_utf8 || !class_name) {
        return;
    }
    gdblood_string_name_t cls_sn = {{0}};
    g_rt.string_name_new_utf8(&cls_sn, (const char *)class_name, (GDExtensionInt)class_len);
    g_rt.classdb_unregister_class(g_rt.library, &cls_sn);
    gdblood_destroy_string_name_safe(&cls_sn);
}

static void gdblood_init_property_info(
    GDExtensionPropertyInfo *prop,
    gdblood_string_name_t *name_sn,
    gdblood_string_name_t *class_sn,
    gdblood_string_t *hint_str,
    int32_t variant_type,
    const uint8_t *name, size_t name_len,
    const uint8_t *cls_name, size_t cls_len,
    uint32_t hint,
    const uint8_t *hint_bytes, size_t hint_len,
    uint32_t usage) {
    g_rt.string_name_new_utf8(name_sn, (const char *)(name ? name : (const uint8_t *)""), (GDExtensionInt)name_len);
    g_rt.string_name_new_utf8(class_sn, (const char *)(cls_name ? cls_name : (const uint8_t *)""), (GDExtensionInt)cls_len);
    g_rt.string_new_utf8(hint_str, (const char *)(hint_bytes ? hint_bytes : (const uint8_t *)""), (GDExtensionInt)hint_len);
    prop->type = (GDExtensionVariantType)variant_type;
    prop->name = name_sn;
    prop->class_name = class_sn;
    prop->hint = hint;
    prop->hint_string = hint_str;
    prop->usage = usage;
}

static void gdblood_destroy_property_info(
    gdblood_string_name_t *name_sn,
    gdblood_string_name_t *class_sn,
    gdblood_string_t *hint_str) {
    gdblood_destroy_string_name_safe(name_sn);
    gdblood_destroy_string_name_safe(class_sn);
    gdblood_destroy_string_safe(hint_str);
}

void gdblood_sys_prop_list_begin(void) {
    gdblood_tls_state_t *tls = gdblood_get_tls();
    if (tls) {
        gdblood_clear_prop_list(&tls->prop_list, 1);
    }
}

void gdblood_sys_prop_list_add(
    const uint8_t *name, size_t name_len,
    int32_t variant_type,
    const uint8_t *class_name, size_t class_len,
    uint32_t hint,
    const uint8_t *hint_string, size_t hint_len,
    uint32_t usage) {
    gdblood_tls_state_t *tls = gdblood_get_tls();
    if (!tls || !g_rt.string_name_new_utf8 || !g_rt.string_new_utf8) { return; }
    gdblood_prop_list_t *pl = &tls->prop_list;
    if (pl->count == pl->cap) {
        uint32_t next = pl->cap ? pl->cap * 2 : 8;
        GDExtensionPropertyInfo *ni = (GDExtensionPropertyInfo *)realloc(pl->infos, next * sizeof(*ni));
        gdblood_string_name_t *nn = (gdblood_string_name_t *)realloc(pl->names, next * sizeof(*nn));
        gdblood_string_name_t *nc = (gdblood_string_name_t *)realloc(pl->class_names, next * sizeof(*nc));
        gdblood_string_t *nh = (gdblood_string_t *)realloc(pl->hint_strings, next * sizeof(*nh));
        if (!ni || !nn || !nc || !nh) {
            if (ni) { pl->infos = ni; }
            if (nn) { pl->names = nn; }
            if (nc) { pl->class_names = nc; }
            if (nh) { pl->hint_strings = nh; }
            return;
        }
        pl->infos = ni;
        pl->names = nn;
        pl->class_names = nc;
        pl->hint_strings = nh;
        pl->cap = next;
        // Re-point existing entries if realloc moved the backing arrays.
        for (uint32_t i = 0; i < pl->count; ++i) {
            pl->infos[i].name = &pl->names[i];
            pl->infos[i].class_name = &pl->class_names[i];
            pl->infos[i].hint_string = &pl->hint_strings[i];
        }
    }
    uint32_t idx = pl->count++;
    gdblood_init_property_info(
        &pl->infos[idx], &pl->names[idx], &pl->class_names[idx], &pl->hint_strings[idx],
        variant_type, name, name_len, class_name, class_len, hint, hint_string, hint_len, usage);
}

void gdblood_sys_method_spec_begin(
    const uint8_t *class_name, size_t class_len,
    const uint8_t *method_name, size_t method_len,
    int64_t method_tag,
    uint32_t method_flags,
    uint8_t has_return,
    int32_t return_variant_type) {
    gdblood_tls_state_t *tls = gdblood_get_tls();
    if (!tls) { return; }
    gdblood_spec_stage_t *ms = &tls->method_stage;
    gdblood_clear_spec_stage(ms);
    ms->class_len = gdblood_copy_bounded(ms->class_name, sizeof(ms->class_name), class_name, class_len, &ms->overflowed);
    ms->member_len = gdblood_copy_bounded(ms->member_name, sizeof(ms->member_name), method_name, method_len, &ms->overflowed);
    ms->tag = method_tag;
    ms->flags = method_flags;
    ms->has_return = has_return;
    ms->return_variant_type = return_variant_type;
    ms->return_metadata = GDEXTENSION_METHOD_ARGUMENT_METADATA_NONE;
}
void gdblood_sys_method_spec_set_return_class(const uint8_t *class_name, size_t class_len) {
    gdblood_tls_state_t *tls = gdblood_get_tls();
    if (!tls) { return; }
    gdblood_spec_stage_t *ms = &tls->method_stage;
    ms->return_class_len = gdblood_copy_bounded(
        ms->return_class_name, sizeof(ms->return_class_name), class_name, class_len, &ms->overflowed);
}
void gdblood_sys_method_spec_set_return_metadata(int32_t metadata) {
    gdblood_tls_state_t *tls = gdblood_get_tls();
    if (tls) { tls->method_stage.return_metadata = metadata; }
}
void gdblood_sys_method_spec_add_arg_ex(
    const uint8_t *arg_name, size_t arg_len,
    int32_t variant_type,
    const uint8_t *class_name, size_t class_len,
    uint32_t hint,
    const uint8_t *hint_string, size_t hint_len,
    uint32_t usage) {
    gdblood_tls_state_t *tls = gdblood_get_tls();
    if (!tls) { return; }
    gdblood_spec_stage_t *ms = &tls->method_stage;
    if (ms->arg_count >= GDBLOOD_MAX_STAGED_ARGS) {
        ms->overflowed = 1;
        return;
    }
    gdblood_staged_arg_t *slot = &ms->args[ms->arg_count++];
    slot->name_len = gdblood_copy_bounded(slot->name, sizeof(slot->name), arg_name, arg_len, &ms->overflowed);
    slot->class_len = gdblood_copy_bounded(slot->class_name, sizeof(slot->class_name), class_name, class_len, &ms->overflowed);
    slot->hint_len = gdblood_copy_bounded(slot->hint_string, sizeof(slot->hint_string), hint_string, hint_len, &ms->overflowed);
    slot->variant_type = variant_type;
    slot->metadata = GDEXTENSION_METHOD_ARGUMENT_METADATA_NONE;
    slot->hint = hint;
    slot->usage = usage;
}
void gdblood_sys_method_spec_add_arg(
    const uint8_t *arg_name, size_t arg_len, int32_t variant_type) {
    gdblood_sys_method_spec_add_arg_ex(arg_name, arg_len, variant_type, NULL, 0, 0, NULL, 0, 0);
}
void gdblood_sys_method_spec_set_last_arg_metadata(int32_t metadata) {
    gdblood_tls_state_t *tls = gdblood_get_tls();
    if (!tls || tls->method_stage.arg_count == 0) { return; }
    tls->method_stage.args[tls->method_stage.arg_count - 1].metadata = metadata;
}
static gdblood_variant_t *gdblood_method_default_slot(void) {
    gdblood_tls_state_t *tls = gdblood_get_tls();
    if (!tls) { return NULL; }
    gdblood_spec_stage_t *ms = &tls->method_stage;
    if (ms->default_arg_count >= GDBLOOD_MAX_STAGED_ARGS) {
        ms->overflowed = 1;
        return NULL;
    }
    return &ms->default_args[ms->default_arg_count++];
}
void gdblood_sys_method_spec_add_default_nil(void) {
    gdblood_variant_t *v = gdblood_method_default_slot();
    if (v) { gdblood_sys_variant_new_nil(v); }
}
void gdblood_sys_method_spec_add_default_bool(uint8_t value) {
    gdblood_variant_t *v = gdblood_method_default_slot();
    if (v) { gdblood_sys_variant_from_bool(v, value); }
}
void gdblood_sys_method_spec_add_default_i64(int64_t value) {
    gdblood_variant_t *v = gdblood_method_default_slot();
    if (v) { gdblood_sys_variant_from_i64(v, value); }
}
void gdblood_sys_method_spec_add_default_f64(double value) {
    gdblood_variant_t *v = gdblood_method_default_slot();
    if (v) { gdblood_sys_variant_from_f64(v, value); }
}
void gdblood_sys_method_spec_add_default_utf8(const uint8_t *utf8, size_t len) {
    gdblood_variant_t *v = gdblood_method_default_slot();
    if (v) { gdblood_sys_string_set_variant(v, utf8, len); }
}
void gdblood_sys_method_spec_add_default_string_name_utf8(const uint8_t *utf8, size_t len) {
    gdblood_variant_t *v = gdblood_method_default_slot();
    if (v) { gdblood_sys_variant_from_string_name_utf8(v, utf8, len); }
}
void gdblood_sys_method_spec_add_default_bytes(int32_t variant_type, const uint8_t *src, size_t len) {
    gdblood_tls_state_t *tls = gdblood_get_tls();
    if (!tls) { return; }
    gdblood_stage_variant_bytes(
        gdblood_method_default_slot(), &tls->method_stage.overflowed, variant_type, src, len);
}
void gdblood_sys_method_spec_add_default_object(void *object_ptr) {
    gdblood_variant_t *v = gdblood_method_default_slot();
    if (v) { gdblood_sys_variant_from_object(v, object_ptr); }
}
void gdblood_sys_method_spec_add_default_variant(const void *var_ptr) {
    gdblood_stage_variant_copy(gdblood_method_default_slot(), var_ptr);
}

int32_t gdblood_sys_method_spec_commit(void) {
    gdblood_tls_state_t *tls = gdblood_get_tls();
    if (!tls) { return (int32_t)GDEXTENSION_CALL_ERROR_INVALID_METHOD; }
    gdblood_spec_stage_t *ms = &tls->method_stage;
    if (!g_rt.classdb_register_method || !g_rt.string_name_new_utf8) {
        gdblood_clear_spec_stage(ms);
        return (int32_t)GDEXTENSION_CALL_ERROR_INVALID_METHOD;
    }
    if (ms->overflowed) {
        gdblood_report_internal_error(
            "method registration staging overflowed or truncated a name",
            "gdblood_sys_method_spec_commit");
        gdblood_clear_spec_stage(ms);
        return (int32_t)GDEXTENSION_CALL_ERROR_TOO_MANY_ARGUMENTS;
    }

    gdblood_string_name_t cls_sn = {{0}};
    gdblood_string_name_t mth_sn = {{0}};
    g_rt.string_name_new_utf8(&cls_sn, ms->class_name, (GDExtensionInt)ms->class_len);
    g_rt.string_name_new_utf8(&mth_sn, ms->member_name, (GDExtensionInt)ms->member_len);

    GDExtensionPropertyInfo ret_info;
    gdblood_string_name_t ret_name_sn = {{0}};
    gdblood_string_name_t ret_cls_sn = {{0}};
    gdblood_string_t ret_hint_str = {{0}};
    memset(&ret_info, 0, sizeof(ret_info));
    if (ms->has_return) {
        gdblood_init_property_info(
            &ret_info, &ret_name_sn, &ret_cls_sn, &ret_hint_str,
            ms->return_variant_type, (const uint8_t *)"", 0,
            (const uint8_t *)ms->return_class_name, ms->return_class_len,
            0, (const uint8_t *)"", 0, 0);
    }

    uint32_t arg_count = ms->arg_count;
    GDExtensionPropertyInfo args_info[GDBLOOD_MAX_STAGED_ARGS];
    GDExtensionClassMethodArgumentMetadata args_meta[GDBLOOD_MAX_STAGED_ARGS];
    gdblood_string_name_t arg_name_sns[GDBLOOD_MAX_STAGED_ARGS];
    gdblood_string_name_t arg_cls_sns[GDBLOOD_MAX_STAGED_ARGS];
    gdblood_string_t arg_hint_strs[GDBLOOD_MAX_STAGED_ARGS];
    memset(args_info, 0, sizeof(args_info));

    for (uint32_t i = 0; i < arg_count; ++i) {
        gdblood_staged_arg_t *arg = &ms->args[i];
        gdblood_init_property_info(
            &args_info[i], &arg_name_sns[i], &arg_cls_sns[i], &arg_hint_strs[i],
            arg->variant_type, (const uint8_t *)arg->name, arg->name_len,
            (const uint8_t *)arg->class_name, arg->class_len,
            arg->hint, (const uint8_t *)arg->hint_string, arg->hint_len, arg->usage);
        args_meta[i] = (GDExtensionClassMethodArgumentMetadata)arg->metadata;
    }

    uint32_t def_count = ms->default_arg_count;
    GDExtensionVariantPtr def_ptrs[GDBLOOD_MAX_STAGED_ARGS];
    for (uint32_t i = 0; i < def_count; ++i) {
        def_ptrs[i] = &ms->default_args[i];
    }

    GDExtensionClassMethodInfo info;
    memset(&info, 0, sizeof(info));
    info.name = &mth_sn;
    info.method_userdata = (void *)(intptr_t)ms->tag;
    info.call_func = gdblood_trampoline_method_call;
    info.ptrcall_func = g_rt.method_ptrcall_cb ? gdblood_trampoline_method_ptrcall : NULL;
    info.method_flags = ms->flags;
    info.has_return_value = ms->has_return ? 1 : 0;
    info.return_value_info = ms->has_return ? &ret_info : NULL;
    info.return_value_metadata = (GDExtensionClassMethodArgumentMetadata)ms->return_metadata;
    info.argument_count = arg_count;
    info.arguments_info = arg_count > 0 ? args_info : NULL;
    info.arguments_metadata = arg_count > 0 ? args_meta : NULL;
    info.default_argument_count = def_count;
    info.default_arguments = def_count > 0 ? def_ptrs : NULL;

    g_rt.classdb_register_method(g_rt.library, &cls_sn, &info);

    for (uint32_t i = 0; i < arg_count; ++i) {
        gdblood_destroy_property_info(&arg_name_sns[i], &arg_cls_sns[i], &arg_hint_strs[i]);
    }
    if (ms->has_return) {
        gdblood_destroy_property_info(&ret_name_sn, &ret_cls_sn, &ret_hint_str);
    }
    gdblood_destroy_string_name_safe(&cls_sn);
    gdblood_destroy_string_name_safe(&mth_sn);
    gdblood_clear_spec_stage(ms);
    return (int32_t)GDEXTENSION_CALL_OK;
}

void gdblood_sys_register_property_ex(
    const uint8_t *class_name, size_t class_len,
    const uint8_t *prop_name, size_t prop_len,
    int32_t variant_type,
    const uint8_t *prop_class_name, size_t prop_class_len,
    uint32_t hint,
    const uint8_t *hint_string, size_t hint_len,
    uint32_t usage,
    const uint8_t *setter_name, size_t setter_len,
    const uint8_t *getter_name, size_t getter_len) {
    if (!g_rt.classdb_register_property || !g_rt.string_name_new_utf8 || !class_name || !prop_name) {
        return;
    }
    gdblood_string_name_t cls_sn = {{0}};
    gdblood_string_name_t setter_sn = {{0}};
    gdblood_string_name_t getter_sn = {{0}};
    gdblood_string_name_t prop_name_sn = {{0}};
    gdblood_string_name_t prop_cls_sn = {{0}};
    gdblood_string_t prop_hint_str = {{0}};
    GDExtensionPropertyInfo info;
    memset(&info, 0, sizeof(info));

    g_rt.string_name_new_utf8(&cls_sn, (const char *)class_name, (GDExtensionInt)class_len);
    g_rt.string_name_new_utf8(&setter_sn, (const char *)(setter_name ? setter_name : (const uint8_t *)""), (GDExtensionInt)setter_len);
    g_rt.string_name_new_utf8(&getter_sn, (const char *)(getter_name ? getter_name : (const uint8_t *)""), (GDExtensionInt)getter_len);
    gdblood_init_property_info(
        &info, &prop_name_sn, &prop_cls_sn, &prop_hint_str,
        variant_type, prop_name, prop_len, prop_class_name, prop_class_len, hint, hint_string, hint_len, usage);

    g_rt.classdb_register_property(g_rt.library, &cls_sn, &info, &setter_sn, &getter_sn);

    gdblood_destroy_property_info(&prop_name_sn, &prop_cls_sn, &prop_hint_str);
    gdblood_destroy_string_name_safe(&cls_sn);
    gdblood_destroy_string_name_safe(&setter_sn);
    gdblood_destroy_string_name_safe(&getter_sn);
}

void gdblood_sys_signal_spec_begin(
    const uint8_t *class_name, size_t class_len,
    const uint8_t *signal_name, size_t signal_len) {
    gdblood_tls_state_t *tls = gdblood_get_tls();
    if (!tls) { return; }
    gdblood_spec_stage_t *ss = &tls->signal_stage;
    gdblood_clear_spec_stage(ss);
    ss->class_len = gdblood_copy_bounded(ss->class_name, sizeof(ss->class_name), class_name, class_len, &ss->overflowed);
    ss->member_len = gdblood_copy_bounded(ss->member_name, sizeof(ss->member_name), signal_name, signal_len, &ss->overflowed);
}
void gdblood_sys_signal_spec_add_arg_ex(
    const uint8_t *arg_name, size_t arg_len,
    int32_t variant_type,
    const uint8_t *class_name, size_t class_len,
    uint32_t hint,
    const uint8_t *hint_string, size_t hint_len,
    uint32_t usage) {
    gdblood_tls_state_t *tls = gdblood_get_tls();
    if (!tls) { return; }
    gdblood_spec_stage_t *ss = &tls->signal_stage;
    if (ss->arg_count >= GDBLOOD_MAX_STAGED_ARGS) {
        ss->overflowed = 1;
        return;
    }
    gdblood_staged_arg_t *slot = &ss->args[ss->arg_count++];
    slot->name_len = gdblood_copy_bounded(slot->name, sizeof(slot->name), arg_name, arg_len, &ss->overflowed);
    slot->class_len = gdblood_copy_bounded(slot->class_name, sizeof(slot->class_name), class_name, class_len, &ss->overflowed);
    slot->hint_len = gdblood_copy_bounded(slot->hint_string, sizeof(slot->hint_string), hint_string, hint_len, &ss->overflowed);
    slot->variant_type = variant_type;
    slot->hint = hint;
    slot->usage = usage;
}
void gdblood_sys_signal_spec_add_arg(
    const uint8_t *arg_name, size_t arg_len, int32_t variant_type) {
    gdblood_sys_signal_spec_add_arg_ex(arg_name, arg_len, variant_type, NULL, 0, 0, NULL, 0, 0);
}
int32_t gdblood_sys_signal_spec_commit(void) {
    gdblood_tls_state_t *tls = gdblood_get_tls();
    if (!tls) { return (int32_t)GDEXTENSION_CALL_ERROR_INVALID_METHOD; }
    gdblood_spec_stage_t *ss = &tls->signal_stage;
    if (!g_rt.classdb_register_signal || !g_rt.string_name_new_utf8) {
        gdblood_clear_spec_stage(ss);
        return (int32_t)GDEXTENSION_CALL_ERROR_INVALID_METHOD;
    }
    if (ss->overflowed) {
        gdblood_report_internal_error(
            "signal registration staging overflowed or truncated a name",
            "gdblood_sys_signal_spec_commit");
        gdblood_clear_spec_stage(ss);
        return (int32_t)GDEXTENSION_CALL_ERROR_TOO_MANY_ARGUMENTS;
    }

    gdblood_string_name_t cls_sn = {{0}};
    gdblood_string_name_t sig_sn = {{0}};
    g_rt.string_name_new_utf8(&cls_sn, ss->class_name, (GDExtensionInt)ss->class_len);
    g_rt.string_name_new_utf8(&sig_sn, ss->member_name, (GDExtensionInt)ss->member_len);

    uint32_t arg_count = ss->arg_count;
    GDExtensionPropertyInfo args_info[GDBLOOD_MAX_STAGED_ARGS];
    gdblood_string_name_t arg_name_sns[GDBLOOD_MAX_STAGED_ARGS];
    gdblood_string_name_t arg_cls_sns[GDBLOOD_MAX_STAGED_ARGS];
    gdblood_string_t arg_hint_strs[GDBLOOD_MAX_STAGED_ARGS];
    memset(args_info, 0, sizeof(args_info));

    for (uint32_t i = 0; i < arg_count; ++i) {
        gdblood_staged_arg_t *arg = &ss->args[i];
        gdblood_init_property_info(
            &args_info[i], &arg_name_sns[i], &arg_cls_sns[i], &arg_hint_strs[i],
            arg->variant_type, (const uint8_t *)arg->name, arg->name_len,
            (const uint8_t *)arg->class_name, arg->class_len,
            arg->hint, (const uint8_t *)arg->hint_string, arg->hint_len, arg->usage);
    }

    g_rt.classdb_register_signal(
        g_rt.library, &cls_sn, &sig_sn, arg_count > 0 ? args_info : NULL, (GDExtensionInt)arg_count);

    for (uint32_t i = 0; i < arg_count; ++i) {
        gdblood_destroy_property_info(&arg_name_sns[i], &arg_cls_sns[i], &arg_hint_strs[i]);
    }
    gdblood_destroy_string_name_safe(&cls_sn);
    gdblood_destroy_string_name_safe(&sig_sn);
    gdblood_clear_spec_stage(ss);
    return (int32_t)GDEXTENSION_CALL_OK;
}

// --- Staged signal emission ---

void gdblood_sys_emit_signal_begin(
    void *object_ptr, const uint8_t *signal_name, size_t signal_len) {
    gdblood_tls_state_t *tls = gdblood_get_tls();
    if (!tls) { return; }
    gdblood_var_stage_t *es = &tls->emit_stage;
    gdblood_clear_var_stage(es);
    es->object_ptr = object_ptr;
    es->signal_len = gdblood_copy_bounded(
        es->signal_name, sizeof(es->signal_name), signal_name, signal_len, &es->overflowed);
}
void gdblood_sys_emit_signal_push_nil(void) {
    gdblood_tls_state_t *tls = gdblood_get_tls();
    gdblood_variant_t *v = tls ? gdblood_var_stage_slot(&tls->emit_stage) : NULL;
    if (v) { gdblood_sys_variant_new_nil(v); }
}
void gdblood_sys_emit_signal_push_bool(uint8_t value) {
    gdblood_tls_state_t *tls = gdblood_get_tls();
    gdblood_variant_t *v = tls ? gdblood_var_stage_slot(&tls->emit_stage) : NULL;
    if (v) { gdblood_sys_variant_from_bool(v, value); }
}
void gdblood_sys_emit_signal_push_i64(int64_t value) {
    gdblood_tls_state_t *tls = gdblood_get_tls();
    gdblood_variant_t *v = tls ? gdblood_var_stage_slot(&tls->emit_stage) : NULL;
    if (v) { gdblood_sys_variant_from_i64(v, value); }
}
void gdblood_sys_emit_signal_push_f64(double value) {
    gdblood_tls_state_t *tls = gdblood_get_tls();
    gdblood_variant_t *v = tls ? gdblood_var_stage_slot(&tls->emit_stage) : NULL;
    if (v) { gdblood_sys_variant_from_f64(v, value); }
}
void gdblood_sys_emit_signal_push_utf8(const uint8_t *utf8, size_t len) {
    gdblood_tls_state_t *tls = gdblood_get_tls();
    gdblood_variant_t *v = tls ? gdblood_var_stage_slot(&tls->emit_stage) : NULL;
    if (v) { gdblood_sys_string_set_variant(v, utf8, len); }
}
void gdblood_sys_emit_signal_push_string_name_utf8(const uint8_t *utf8, size_t len) {
    gdblood_tls_state_t *tls = gdblood_get_tls();
    gdblood_variant_t *v = tls ? gdblood_var_stage_slot(&tls->emit_stage) : NULL;
    if (v) { gdblood_sys_variant_from_string_name_utf8(v, utf8, len); }
}
void gdblood_sys_emit_signal_push_node_path_utf8(const uint8_t *utf8, size_t len) {
    gdblood_tls_state_t *tls = gdblood_get_tls();
    gdblood_variant_t *v = tls ? gdblood_var_stage_slot(&tls->emit_stage) : NULL;
    if (v) { gdblood_sys_variant_from_node_path_utf8(v, utf8, len); }
}
void gdblood_sys_emit_signal_push_rid(uint64_t rid) {
    gdblood_tls_state_t *tls = gdblood_get_tls();
    gdblood_variant_t *v = tls ? gdblood_var_stage_slot(&tls->emit_stage) : NULL;
    if (v) { gdblood_sys_variant_from_rid(v, rid); }
}
void gdblood_sys_emit_signal_push_vector2(float x, float y) {
    gdblood_tls_state_t *tls = gdblood_get_tls();
    gdblood_variant_t *v = tls ? gdblood_var_stage_slot(&tls->emit_stage) : NULL;
    if (v) { gdblood_sys_variant_from_vector2(v, x, y); }
}
void gdblood_sys_emit_signal_push_vector3(float x, float y, float z) {
    gdblood_tls_state_t *tls = gdblood_get_tls();
    gdblood_variant_t *v = tls ? gdblood_var_stage_slot(&tls->emit_stage) : NULL;
    if (v) { gdblood_sys_variant_from_vector3(v, x, y, z); }
}
void gdblood_sys_emit_signal_push_color(float r, float g, float b, float a) {
    gdblood_tls_state_t *tls = gdblood_get_tls();
    gdblood_variant_t *v = tls ? gdblood_var_stage_slot(&tls->emit_stage) : NULL;
    if (v) { gdblood_sys_variant_from_color(v, r, g, b, a); }
}
void gdblood_sys_emit_signal_push_object(void *object_ptr) {
    gdblood_tls_state_t *tls = gdblood_get_tls();
    gdblood_variant_t *v = tls ? gdblood_var_stage_slot(&tls->emit_stage) : NULL;
    if (v) { gdblood_sys_variant_from_object(v, object_ptr); }
}
void gdblood_sys_emit_signal_push_bytes(int32_t variant_type, const uint8_t *src, size_t len) {
    gdblood_tls_state_t *tls = gdblood_get_tls();
    if (!tls) { return; }
    gdblood_stage_variant_bytes(
        gdblood_var_stage_slot(&tls->emit_stage), &tls->emit_stage.overflowed,
        variant_type, src, len);
}
void gdblood_sys_emit_signal_push_variant(const void *var_ptr) {
    gdblood_tls_state_t *tls = gdblood_get_tls();
    if (tls) { gdblood_stage_variant_copy(gdblood_var_stage_slot(&tls->emit_stage), var_ptr); }
}
int32_t gdblood_sys_emit_signal_commit(void) {
    gdblood_tls_state_t *tls = gdblood_get_tls();
    if (!tls) { return (int32_t)GDEXTENSION_CALL_ERROR_INVALID_METHOD; }
    gdblood_var_stage_t *es = &tls->emit_stage;
    if (es->overflowed) {
        gdblood_report_internal_error(
            "emit_signal staging overflowed or truncated signal name",
            "gdblood_sys_emit_signal_commit");
        gdblood_clear_var_stage(es);
        return (int32_t)GDEXTENSION_CALL_ERROR_TOO_MANY_ARGUMENTS;
    }
    const void *var_ptrs[GDBLOOD_MAX_STAGED_ARGS];
    for (int64_t i = 0; i < es->arg_count; ++i) {
        var_ptrs[i] = &es->args[i];
    }
    int32_t rc = gdblood_sys_object_emit_signal(
        es->object_ptr, (const uint8_t *)es->signal_name, es->signal_len, var_ptrs, es->arg_count);
    gdblood_clear_var_stage(es);
    return rc;
}

// --- Direct raw-handle helpers ---

void gdblood_sys_string_set_variant(void *out_var, const uint8_t *utf8, size_t len) {
    if (!out_var || !g_rt.string_new_utf8 || !g_rt.from_type[GDEXTENSION_VARIANT_TYPE_STRING]) {
        return;
    }
    gdblood_string_t str = {{0}};
    g_rt.string_new_utf8(&str, (const char *)(utf8 ? utf8 : (const uint8_t *)""), (GDExtensionInt)len);
    g_rt.from_type[GDEXTENSION_VARIANT_TYPE_STRING](out_var, &str);
    gdblood_destroy_string_safe(&str);
}

int32_t gdblood_sys_string_name_equals_utf8(const void *sn_ptr, const uint8_t *utf8, size_t len) {
    if (GDBLOOD_UNLIKELY(!sn_ptr || len >= GDBLOOD_MAX_NAME_BYTES)) {
        return 0;
    }
    uint64_t raw_bits = 0;
    memcpy(&raw_bits, sn_ptr, sizeof(raw_bits));
    const uint8_t *text = utf8 ? utf8 : (const uint8_t *)"";
    gdblood_tls_state_t *tls = g_tls;
    if (GDBLOOD_LIKELY(tls != NULL && tls->epoch == g_rt.epoch)) {
        const gdblood_recent_name_t *e = &tls->recent_by_raw[gdblood_recent_raw_slot(raw_bits)];
        if (GDBLOOD_LIKELY(e->occupied && e->raw_bits == raw_bits && e->len == len &&
                           (len == 0 || memcmp(e->text, text, len) == 0))) {
            return 1;
        }
    } else {
        tls = gdblood_get_tls();
    }
    const gdblood_string_name_t *cached = gdblood_intern_string_name(utf8, len);
    if (cached) {
        uint64_t cached_bits = 0;
        memcpy(&cached_bits, cached, sizeof(cached_bits));
        int32_t eq = (raw_bits == cached_bits) ? 1 : 0;
        if (eq && tls) {
            gdblood_recent_name_record(tls, cached, text, len);
        }
        return eq;
    }
    int64_t sn_len = gdblood_sys_string_name_to_utf8_len(sn_ptr);
    if (sn_len < 0 || (size_t)sn_len != len) {
        return 0;
    }
    if (len == 0) {
        return 1;
    }
    uint8_t stack_buf[256];
    uint8_t *buf = stack_buf;
    uint8_t heap = 0;
    if (len > sizeof(stack_buf)) {
        buf = (uint8_t *)malloc(len);
        if (!buf) { return 0; }
        heap = 1;
    }
    gdblood_sys_string_name_to_utf8_copy(sn_ptr, buf, len);
    int32_t eq = (memcmp(buf, text, len) == 0) ? 1 : 0;
    if (heap) { free(buf); }
    return eq;
}

// --- Alignment-safe memory accessors ---
// Kept in C11 because Blood 0.0.22 rejects `std.Unsafe` in external dependencies.

const void *gdblood_sys_ptr_array_get(const void *const *arr, int64_t index) {
    return (arr && index >= 0) ? arr[index] : NULL;
}
double gdblood_sys_ptr_array_read_f64(const void *const *arr, int64_t index) {
    double v = 0.0;
    if (GDBLOOD_LIKELY(arr && index >= 0 && arr[index])) {
        memcpy(&v, arr[index], sizeof(v));
    }
    return v;
}
int64_t gdblood_sys_ptr_array_read_i64(const void *const *arr, int64_t index) {
    int64_t v = 0;
    if (GDBLOOD_LIKELY(arr && index >= 0 && arr[index])) {
        memcpy(&v, arr[index], sizeof(v));
    }
    return v;
}
void *gdblood_sys_ptr_array_read_ptr(const void *const *arr, int64_t index) {
    void *v = NULL;
    if (GDBLOOD_LIKELY(arr && index >= 0 && arr[index])) {
        memcpy(&v, arr[index], sizeof(v));
    }
    return v;
}
double gdblood_sys_deref_f64(const void *ptr) {
    double v = 0.0;
    if (ptr) { memcpy(&v, ptr, sizeof(v)); }
    return v;
}
int64_t gdblood_sys_deref_i64(const void *ptr) {
    int64_t v = 0;
    if (ptr) { memcpy(&v, ptr, sizeof(v)); }
    return v;
}
uint8_t gdblood_sys_deref_u8(const void *ptr) {
    uint8_t v = 0;
    if (ptr) { memcpy(&v, ptr, sizeof(v)); }
    return v;
}
void *gdblood_sys_deref_ptr(const void *ptr) {
    void *v = NULL;
    if (ptr) { memcpy(&v, ptr, sizeof(v)); }
    return v;
}
void gdblood_sys_write_f64(void *ptr, double value) {
    if (ptr) { memcpy(ptr, &value, sizeof(value)); }
}
void gdblood_sys_write_i64(void *ptr, int64_t value) {
    if (ptr) { memcpy(ptr, &value, sizeof(value)); }
}
void gdblood_sys_write_u8(void *ptr, uint8_t value) {
    if (ptr) { memcpy(ptr, &value, sizeof(value)); }
}
void gdblood_sys_write_ptr(void *ptr, void *value) {
    if (ptr) { memcpy(ptr, &value, sizeof(value)); }
}

void *gdblood_sys_slot_read_ptr(const void *base, size_t byte_offset) {
    void *v = NULL;
    if (base) { memcpy(&v, (const uint8_t *)base + byte_offset, sizeof(v)); }
    return v;
}
void gdblood_sys_slot_write_ptr(void *base, size_t byte_offset, void *value) {
    if (base) { memcpy((uint8_t *)base + byte_offset, &value, sizeof(value)); }
}
double gdblood_sys_slot_read_f64(const void *base, size_t byte_offset) {
    double v = 0.0;
    if (base) { memcpy(&v, (const uint8_t *)base + byte_offset, sizeof(v)); }
    return v;
}
void gdblood_sys_slot_write_f64(void *base, size_t byte_offset, double value) {
    if (base) { memcpy((uint8_t *)base + byte_offset, &value, sizeof(value)); }
}
int64_t gdblood_sys_slot_read_i64(const void *base, size_t byte_offset) {
    int64_t v = 0;
    if (base) { memcpy(&v, (const uint8_t *)base + byte_offset, sizeof(v)); }
    return v;
}
void gdblood_sys_slot_write_i64(void *base, size_t byte_offset, int64_t value) {
    if (base) { memcpy((uint8_t *)base + byte_offset, &value, sizeof(value)); }
}
uint8_t gdblood_sys_slot_read_u8(const void *base, size_t byte_offset) {
    uint8_t v = 0;
    if (base) { memcpy(&v, (const uint8_t *)base + byte_offset, sizeof(v)); }
    return v;
}
void gdblood_sys_slot_write_u8(void *base, size_t byte_offset, uint8_t value) {
    if (base) { memcpy((uint8_t *)base + byte_offset, &value, sizeof(value)); }
}
uint32_t gdblood_sys_slot_read_u32(const void *base, size_t byte_offset) {
    uint32_t v = 0;
    if (base) { memcpy(&v, (const uint8_t *)base + byte_offset, sizeof(v)); }
    return v;
}
void gdblood_sys_slot_write_u32(void *base, size_t byte_offset, uint32_t value) {
    if (base) { memcpy((uint8_t *)base + byte_offset, &value, sizeof(value)); }
}
void gdblood_sys_slot_copy_out(
    const void *base, size_t byte_offset, uint8_t *out_buf, size_t len) {
    if (base && out_buf && len > 0) {
        memcpy(out_buf, (const uint8_t *)base + byte_offset, len);
    }
}
void gdblood_sys_slot_copy_in(
    void *base, size_t byte_offset, const uint8_t *src_buf, size_t len) {
    if (base && src_buf && len > 0) {
        memcpy((uint8_t *)base + byte_offset, src_buf, len);
    }
}

static inline GDExtensionPtrBuiltInMethod gdblood_resolve_builtin_fast(
    uint32_t slot, int32_t variant_type,
    const uint8_t *name, size_t name_len, int64_t hash) {
    gdblood_tls_state_t *tls = g_tls;
    if (GDBLOOD_LIKELY(tls != NULL && tls->epoch == g_rt.epoch &&
                      slot < tls->builtin_slots_cap)) {
        GDExtensionPtrBuiltInMethod fn = tls->builtin_slots[slot];
        if (GDBLOOD_LIKELY(fn != NULL)) {
            return fn;
        }
    }
    return gdblood_get_builtin_method_slot(slot, variant_type, name, name_len, hash);
}

static uint8_t gdblood_builtin_raw_execute(
    uint32_t slot, int32_t variant_type,
    const uint8_t *name, size_t name_len, int64_t hash,
    const uint8_t *self_bytes, int32_t argc,
    const int32_t *arg_kinds, const uint8_t *const *arg_bytes,
    int32_t ret_kind, uint8_t *out_buf, size_t out_cap) {
    if (GDBLOOD_UNLIKELY(variant_type <= 0 ||
                         variant_type >= GDEXTENSION_VARIANT_TYPE_VARIANT_MAX ||
                         !self_bytes || !out_buf || argc < 0 || argc > 2)) {
        return 0;
    }
    uint32_t self_size = k_variant_type_sizes[variant_type];
    int32_t ret_size = gdblood_ret_kind_size(ret_kind);
    if (GDBLOOD_UNLIKELY(self_size == 0 || self_size > GDBLOOD_MAX_RAW_ARG_BYTES ||
                         ret_size <= 0 || ret_size > GDBLOOD_MAX_RAW_ARG_BYTES ||
                         (int32_t)out_cap < ret_size)) {
        return 0;
    }
    GDExtensionPtrBuiltInMethod fn =
        gdblood_resolve_builtin_fast(slot, variant_type, name, name_len, hash);
    if (GDBLOOD_UNLIKELY(!fn)) { return 0; }

    _Alignas(8) uint8_t self_local[GDBLOOD_MAX_RAW_ARG_BYTES];
    memcpy(self_local, self_bytes, self_size);
    _Alignas(8) uint8_t arg_local[2][GDBLOOD_MAX_RAW_ARG_BYTES];
    GDExtensionConstTypePtr args[2];
    for (int32_t i = 0; i < argc; ++i) {
        int32_t asz = gdblood_ret_kind_size(arg_kinds[i]);
        if (GDBLOOD_UNLIKELY(asz <= 0 || asz > GDBLOOD_MAX_RAW_ARG_BYTES ||
                             !arg_bytes[i])) {
            return 0;
        }
        memcpy(arg_local[i], arg_bytes[i], (size_t)asz);
        args[i] = arg_local[i];
    }
    _Alignas(8) uint8_t ret_local[GDBLOOD_MAX_RAW_ARG_BYTES];
    fn(self_local, argc > 0 ? args : NULL, ret_local, argc);
    memcpy(out_buf, ret_local, (size_t)ret_size);
    return 1;
}

uint8_t gdblood_sys_builtin_call_raw0_fast(
    uint32_t slot, int32_t variant_type,
    const uint8_t *name, size_t name_len, int64_t hash,
    const uint8_t *self_bytes, int32_t ret_kind,
    uint8_t *out_buf, size_t out_cap) {
    return gdblood_builtin_raw_execute(
        slot, variant_type, name, name_len, hash, self_bytes, 0,
        NULL, NULL, ret_kind, out_buf, out_cap);
}

uint8_t gdblood_sys_builtin_call_raw1_fast(
    uint32_t slot, int32_t variant_type,
    const uint8_t *name, size_t name_len, int64_t hash,
    const uint8_t *self_bytes,
    int32_t arg0_kind, const uint8_t *arg0_bytes,
    int32_t ret_kind, uint8_t *out_buf, size_t out_cap) {
    int32_t kinds[1] = {arg0_kind};
    const uint8_t *bufs[1] = {arg0_bytes};
    return gdblood_builtin_raw_execute(
        slot, variant_type, name, name_len, hash, self_bytes, 1,
        kinds, bufs, ret_kind, out_buf, out_cap);
}

uint8_t gdblood_sys_builtin_call_raw2_fast(
    uint32_t slot, int32_t variant_type,
    const uint8_t *name, size_t name_len, int64_t hash,
    const uint8_t *self_bytes,
    int32_t arg0_kind, const uint8_t *arg0_bytes,
    int32_t arg1_kind, const uint8_t *arg1_bytes,
    int32_t ret_kind, uint8_t *out_buf, size_t out_cap) {
    int32_t kinds[2] = {arg0_kind, arg1_kind};
    const uint8_t *bufs[2] = {arg0_bytes, arg1_bytes};
    return gdblood_builtin_raw_execute(
        slot, variant_type, name, name_len, hash, self_bytes, 2,
        kinds, bufs, ret_kind, out_buf, out_cap);
}

static inline GDExtensionPtrUtilityFunction gdblood_resolve_utility_fast(
    uint32_t slot, const uint8_t *name, size_t name_len, int64_t hash) {
    gdblood_tls_state_t *tls = g_tls;
    if (GDBLOOD_LIKELY(tls != NULL && tls->epoch == g_rt.epoch &&
                      slot < tls->util_slots_cap)) {
        GDExtensionPtrUtilityFunction fn = tls->util_slots[slot];
        if (GDBLOOD_LIKELY(fn != NULL)) {
            return fn;
        }
    }
    return gdblood_get_utility_slot(slot, name, name_len, hash);
}

void gdblood_sys_utility_void_0_fast(
    uint32_t slot, const uint8_t *name, size_t name_len, int64_t hash) {
    GDExtensionPtrUtilityFunction fn = gdblood_resolve_utility_fast(slot, name, name_len, hash);
    if (GDBLOOD_UNLIKELY(!fn)) { return; }
    fn(NULL, NULL, 0);
}

double gdblood_sys_utility_f64_0_fast(
    uint32_t slot, const uint8_t *name, size_t name_len, int64_t hash) {
    GDExtensionPtrUtilityFunction fn = gdblood_resolve_utility_fast(slot, name, name_len, hash);
    if (GDBLOOD_UNLIKELY(!fn)) { return 0.0; }
    double ret = 0.0;
    fn(&ret, NULL, 0);
    return ret;
}

int64_t gdblood_sys_utility_i64_0_fast(
    uint32_t slot, const uint8_t *name, size_t name_len, int64_t hash) {
    GDExtensionPtrUtilityFunction fn = gdblood_resolve_utility_fast(slot, name, name_len, hash);
    if (GDBLOOD_UNLIKELY(!fn)) { return 0; }
    int64_t ret = 0;
    fn(&ret, NULL, 0);
    return ret;
}

double gdblood_sys_utility_f64_1_fast(
    uint32_t slot, const uint8_t *name, size_t name_len, int64_t hash, double a) {
    GDExtensionPtrUtilityFunction fn = gdblood_resolve_utility_fast(slot, name, name_len, hash);
    if (GDBLOOD_UNLIKELY(!fn)) { return 0.0; }
    GDExtensionConstTypePtr args[1] = {&a};
    double ret = 0.0;
    fn(&ret, args, 1);
    return ret;
}

int64_t gdblood_sys_utility_f64_return_i64_1_fast(
    uint32_t slot, const uint8_t *name, size_t name_len, int64_t hash, double a) {
    GDExtensionPtrUtilityFunction fn = gdblood_resolve_utility_fast(slot, name, name_len, hash);
    if (GDBLOOD_UNLIKELY(!fn)) { return 0; }
    GDExtensionConstTypePtr args[1] = {&a};
    int64_t ret = 0;
    fn(&ret, args, 1);
    return ret;
}

uint8_t gdblood_sys_utility_f64_return_bool_1_fast(
    uint32_t slot, const uint8_t *name, size_t name_len, int64_t hash, double a) {
    GDExtensionPtrUtilityFunction fn = gdblood_resolve_utility_fast(slot, name, name_len, hash);
    if (GDBLOOD_UNLIKELY(!fn)) { return 0; }
    GDExtensionConstTypePtr args[1] = {&a};
    GDExtensionBool ret = 0;
    fn(&ret, args, 1);
    return ret ? 1 : 0;
}

double gdblood_sys_utility_f64_2_fast(
    uint32_t slot, const uint8_t *name, size_t name_len, int64_t hash, double a, double b) {
    GDExtensionPtrUtilityFunction fn = gdblood_resolve_utility_fast(slot, name, name_len, hash);
    if (GDBLOOD_UNLIKELY(!fn)) { return 0.0; }
    GDExtensionConstTypePtr args[2] = {&a, &b};
    double ret = 0.0;
    fn(&ret, args, 2);
    return ret;
}

uint8_t gdblood_sys_utility_f64_bool_2_fast(
    uint32_t slot, const uint8_t *name, size_t name_len, int64_t hash, double a, double b) {
    GDExtensionPtrUtilityFunction fn = gdblood_resolve_utility_fast(slot, name, name_len, hash);
    if (GDBLOOD_UNLIKELY(!fn)) { return 0; }
    GDExtensionConstTypePtr args[2] = {&a, &b};
    GDExtensionBool ret = 0;
    fn(&ret, args, 2);
    return ret ? 1 : 0;
}

double gdblood_sys_utility_f64_3_fast(
    uint32_t slot, const uint8_t *name, size_t name_len, int64_t hash,
    double a, double b, double c) {
    GDExtensionPtrUtilityFunction fn = gdblood_resolve_utility_fast(slot, name, name_len, hash);
    if (GDBLOOD_UNLIKELY(!fn)) { return 0.0; }
    GDExtensionConstTypePtr args[3] = {&a, &b, &c};
    double ret = 0.0;
    fn(&ret, args, 3);
    return ret;
}

double gdblood_sys_utility_f64_5_fast(
    uint32_t slot, const uint8_t *name, size_t name_len, int64_t hash,
    double a, double b, double c, double d, double e) {
    GDExtensionPtrUtilityFunction fn = gdblood_resolve_utility_fast(slot, name, name_len, hash);
    if (GDBLOOD_UNLIKELY(!fn)) { return 0.0; }
    GDExtensionConstTypePtr args[5] = {&a, &b, &c, &d, &e};
    double ret = 0.0;
    fn(&ret, args, 5);
    return ret;
}

int64_t gdblood_sys_utility_i64_1_i64_fast(
    uint32_t slot, const uint8_t *name, size_t name_len, int64_t hash, int64_t a) {
    GDExtensionPtrUtilityFunction fn = gdblood_resolve_utility_fast(slot, name, name_len, hash);
    if (GDBLOOD_UNLIKELY(!fn)) { return 0; }
    GDExtensionConstTypePtr args[1] = {&a};
    int64_t ret = 0;
    fn(&ret, args, 1);
    return ret;
}

uint8_t gdblood_sys_utility_i64_bool_1_fast(
    uint32_t slot, const uint8_t *name, size_t name_len, int64_t hash, int64_t a) {
    GDExtensionPtrUtilityFunction fn = gdblood_resolve_utility_fast(slot, name, name_len, hash);
    if (GDBLOOD_UNLIKELY(!fn)) { return 0; }
    GDExtensionConstTypePtr args[1] = {&a};
    GDExtensionBool ret = 0;
    fn(&ret, args, 1);
    return ret ? 1 : 0;
}

void gdblood_sys_utility_void_i64_1_fast(
    uint32_t slot, const uint8_t *name, size_t name_len, int64_t hash, int64_t a) {
    GDExtensionPtrUtilityFunction fn = gdblood_resolve_utility_fast(slot, name, name_len, hash);
    if (GDBLOOD_UNLIKELY(!fn)) { return; }
    GDExtensionConstTypePtr args[1] = {&a};
    fn(NULL, args, 1);
}

int64_t gdblood_sys_utility_i64_i64_2_fast(
    uint32_t slot, const uint8_t *name, size_t name_len, int64_t hash, int64_t a, int64_t b) {
    GDExtensionPtrUtilityFunction fn = gdblood_resolve_utility_fast(slot, name, name_len, hash);
    if (GDBLOOD_UNLIKELY(!fn)) { return 0; }
    GDExtensionConstTypePtr args[2] = {&a, &b};
    int64_t ret = 0;
    fn(&ret, args, 2);
    return ret;
}

int64_t gdblood_sys_utility_i64_i64_i64_3_fast(
    uint32_t slot, const uint8_t *name, size_t name_len, int64_t hash,
    int64_t a, int64_t b, int64_t c) {
    GDExtensionPtrUtilityFunction fn = gdblood_resolve_utility_fast(slot, name, name_len, hash);
    if (GDBLOOD_UNLIKELY(!fn)) { return 0; }
    GDExtensionConstTypePtr args[3] = {&a, &b, &c};
    int64_t ret = 0;
    fn(&ret, args, 3);
    return ret;
}

int64_t gdblood_sys_utility_f64_i64_2_i64_fast(
    uint32_t slot, const uint8_t *name, size_t name_len, int64_t hash, double a, int64_t b) {
    GDExtensionPtrUtilityFunction fn = gdblood_resolve_utility_fast(slot, name, name_len, hash);
    if (GDBLOOD_UNLIKELY(!fn)) { return 0; }
    GDExtensionConstTypePtr args[2] = {&a, &b};
    int64_t ret = 0;
    fn(&ret, args, 2);
    return ret;
}

// --- Direct single-call signal emission ---

static int32_t gdblood_emit_signal_fast_call(
    void *object_ptr, const uint8_t *signal_name, size_t signal_len,
    gdblood_variant_t *values, int64_t value_count) {
    if (GDBLOOD_UNLIKELY(!g_rt.mb_object_emit_signal || !g_rt.object_call || !object_ptr ||
                         !signal_name || !g_rt.string_name_new_utf8 ||
                         !g_rt.from_type[GDEXTENSION_VARIANT_TYPE_STRING_NAME] ||
                         !g_rt.variant_new_nil || value_count < 0 ||
                         value_count > GDBLOOD_MAX_STAGED_ARGS)) {
        return (int32_t)GDEXTENSION_CALL_ERROR_INVALID_METHOD;
    }
    gdblood_tls_state_t *tls = g_tls;
    if (GDBLOOD_UNLIKELY(!tls || tls->epoch != g_rt.epoch)) {
        tls = gdblood_get_tls();
    }
    uint64_t recent_bits = 0;
    gdblood_string_name_t local_sn;
    uint8_t destroy_local_sn = 0;
    if (gdblood_recent_name_find_text_bits(tls, signal_name, signal_len, &recent_bits)) {
        memcpy(&local_sn, &recent_bits, sizeof(local_sn));
    } else {
        const gdblood_string_name_t *cached_sn = gdblood_intern_string_name(signal_name, signal_len);
        if (cached_sn) {
            memcpy(&local_sn, cached_sn, sizeof(local_sn));
            gdblood_recent_name_record(tls, cached_sn, signal_name, signal_len);
        } else {
            memset(&local_sn, 0, sizeof(local_sn));
            g_rt.string_name_new_utf8(&local_sn, (const char *)signal_name, (GDExtensionInt)signal_len);
            destroy_local_sn = 1;
        }
    }
    gdblood_variant_t sig_var;
    gdblood_variant_t ret_var;
    g_rt.from_type[GDEXTENSION_VARIANT_TYPE_STRING_NAME](&sig_var, (GDExtensionTypePtr)&local_sn);
    if (destroy_local_sn) { gdblood_destroy_string_name_local(&local_sn); }
    g_rt.variant_new_nil(&ret_var);

    const void *packed[GDBLOOD_MAX_STAGED_ARGS + 1];
    packed[0] = &sig_var;
    for (int64_t i = 0; i < value_count; ++i) {
        packed[i + 1] = &values[i];
    }
    GDExtensionCallError err = {0, 0, 0};
    g_rt.object_call(
        g_rt.mb_object_emit_signal, object_ptr,
        (const GDExtensionConstVariantPtr *)packed, (GDExtensionInt)(value_count + 1),
        &ret_var, &err);
    gdblood_destroy_variant_local(&ret_var);
    gdblood_destroy_variant_local(&sig_var);
    return (int32_t)err.error;
}

int32_t gdblood_sys_emit_signal_0_fast(
    void *object_ptr, const uint8_t *signal_name, size_t signal_len) {
    return gdblood_emit_signal_fast_call(object_ptr, signal_name, signal_len, NULL, 0);
}

int32_t gdblood_sys_emit_signal_f64_fast(
    void *object_ptr, const uint8_t *signal_name, size_t signal_len, double value) {
    if (GDBLOOD_UNLIKELY(!g_rt.from_type[GDEXTENSION_VARIANT_TYPE_FLOAT])) {
        return (int32_t)GDEXTENSION_CALL_ERROR_INVALID_METHOD;
    }
    gdblood_variant_t v;
    g_rt.from_type[GDEXTENSION_VARIANT_TYPE_FLOAT](&v, &value);
    int32_t rc = gdblood_emit_signal_fast_call(object_ptr, signal_name, signal_len, &v, 1);
    gdblood_destroy_variant_local(&v);
    return rc;
}

int32_t gdblood_sys_emit_signal_f64_i64_fast(
    void *object_ptr, const uint8_t *signal_name, size_t signal_len,
    double a, int64_t b) {
    if (GDBLOOD_UNLIKELY(!g_rt.from_type[GDEXTENSION_VARIANT_TYPE_FLOAT] ||
                         !g_rt.from_type[GDEXTENSION_VARIANT_TYPE_INT])) {
        return (int32_t)GDEXTENSION_CALL_ERROR_INVALID_METHOD;
    }
    gdblood_variant_t v[2];
    g_rt.from_type[GDEXTENSION_VARIANT_TYPE_FLOAT](&v[0], &a);
    g_rt.from_type[GDEXTENSION_VARIANT_TYPE_INT](&v[1], &b);
    int32_t rc = gdblood_emit_signal_fast_call(object_ptr, signal_name, signal_len, v, 2);
    gdblood_destroy_variant_local(&v[1]);
    gdblood_destroy_variant_local(&v[0]);
    return rc;
}
