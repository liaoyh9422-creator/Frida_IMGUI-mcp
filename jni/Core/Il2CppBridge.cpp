#include "Il2CppBridge.h"

#include <cstring>
#include <string>

namespace Il2Cpp {

namespace {

// frida-il2cpp-bridge v0.14.0 compiled bundle
static const char kBundle[] = R"I2CJS("use strict";
var __decorate = (this && this.__decorate) || function (decorators, target, key, desc) {
    var c = arguments.length, r = c < 3 ? target : desc === null ? desc = Object.getOwnPropertyDescriptor(target, key) : desc, d;
    if (typeof Reflect === "object" && typeof Reflect.decorate === "function") r = Reflect.decorate(decorators, target, key, desc);
    else for (var i = decorators.length - 1; i >= 0; i--) if (d = decorators[i]) r = (c < 3 ? d(r) : c > 3 ? d(target, key, r) : d(target, key)) || r;
    return c > 3 && r && Object.defineProperty(target, key, r), r;
};
var Il2Cpp;
(function (Il2Cpp) {
    /** */
    Il2Cpp.application = {
        /**
         * Gets the data path name of the current application, e.g.
         * `/data/emulated/0/Android/data/com.example.application/files`
         * on Android.
         *
         * **This information is not guaranteed to exist.**
         *
         * ```ts
         * Il2Cpp.perform(() => {
         *     // prints /data/emulated/0/Android/data/com.example.application/files
         *     console.log(Il2Cpp.application.dataPath);
         * });
         * ```
         */
        get dataPath() {
            return unityEngineCall("get_persistentDataPath");
        },
        /**
         * Gets the identifier name of the current application, e.g.
         * `com.example.application` on Android.
         *
         * In case the identifier cannot be retrieved, the main module name is
         * returned instead, which typically is the process name.
         *
         * ```ts
         * Il2Cpp.perform(() => {
         *     // prints com.example.application
         *     console.log(Il2Cpp.application.identifier);
         * });
         * ```
         */
        get identifier() {
            return unityEngineCall("get_identifier") ?? unityEngineCall("get_bundleIdentifier") ?? Process.mainModule.name;
        },
        /**
         * Gets the version name of the current application, e.g. `4.12.8`.
         *
         * In case the version cannot be retrieved, an hash of the IL2CPP
         * module is returned instead.
         *
         * ```ts
         * Il2Cpp.perform(() => {
         *     // prints 4.12.8
         *     console.log(Il2Cpp.application.version);
         * });
         * ```
         */
        get version() {
            return (unityEngineCall("get_version") ??
                Il2Cpp.module
                    .enumerateSections()
                    .reduce((checksum, section) => {
                    return [".text", "__text"].includes(section.name) ? checksum.update(ArrayBuffer.wrap(section.address, section.size)) : checksum;
                }, new Checksum("md5"))
                    .getString());
        }
    };
    // prettier-ignore
    getter(Il2Cpp, "unityVersion", () => {
        try {
            const unityVersion = Il2Cpp.$config.unityVersion ?? unityEngineCall("get_unityVersion");
            if (unityVersion != null) {
                return unityVersion;
            }
        }
        catch (_) {
        }
        const rangeProvider = function* () {
            yield* Il2Cpp.module.enumerateSections()
                .filter(_ => _.name == ".rodata" || _.name == ".rdata" || _.name == "__TEXT")
                .map(_ => ({ base: _.address, size: _.size }));
            yield* Il2Cpp.module.enumerateRanges("r--");
            yield* Process.enumerateRanges("r--").filter(_ => _.file != undefined && _.file.path != Il2Cpp.module.path);
        };
        for (const range of rangeProvider()) {
            let matches;
            try {
                matches = Memory.scanSync(range.base, range.size, "69 6c 32 63 70 70");
            }
            catch (_) {
                continue;
            }
            for (let { address } of matches) {
                while (address.readU8() != 0) {
                    address = address.sub(1);
                }
                const match = UnityVersion.find(address.add(1).readCString());
                if (match != undefined) {
                    return match;
                }
            }
        }
        raise("couldn't determine the Unity version, please specify it manually");
    }, lazy);
    function unityEngineCall(method) {
        const icallHandle = Il2Cpp.exports.resolveInternalCall(Memory.allocUtf8String("UnityEngine.Application::" + method));
        return ((icallHandle.isNull()
            ? Il2Cpp.domain.tryAssembly("UnityEngine.CoreModule")?.image?.tryClass("UnityEngine.Application")?.tryMethod(method)?.invoke()
            : new Il2Cpp.String(new NativeFunction(icallHandle, "pointer", [])()))?.asNullable()?.content ?? null);
    }
})(Il2Cpp || (Il2Cpp = {}));
var Il2Cpp;
(function (Il2Cpp) {
    /** Create a boxed primitive */
    function boxed(value, type) {
        const mapping = {
            int8: "System.SByte",
            uint8: "System.Byte",
            int16: "System.Int16",
            uint16: "System.UInt16",
            int32: "System.Int32",
            uint32: "System.UInt32",
            int64: "System.Int64",
            uint64: "System.UInt64",
            char: "System.Char",
            intptr: "System.IntPtr",
            uintptr: "System.UIntPtr"
        };
        const className = typeof value == "boolean"
            ? "System.Boolean"
            : typeof value == "number"
                ? mapping[type ?? "int32"]
                : value instanceof Int64
                    ? "System.Int64"
                    : value instanceof UInt64
                        ? "System.UInt64"
                        : value instanceof NativePointer
                            ? mapping[type ?? "intptr"]
                            : raise(`Cannot create boxed primitive using value of type '${typeof value}'`);
        const object = Il2Cpp.corlib.class(className ?? raise(`Unknown primitive type name '${type}'`)).alloc();
        (object.tryField("m_value") ?? object.tryField("_pointer") ?? raise(`Could not find primitive field in class '${className}'`)).value = value;
        return object;
    }
    Il2Cpp.boxed = boxed;
})(Il2Cpp || (Il2Cpp = {}));
var Il2Cpp;
(function (Il2Cpp) {
    /**
     * Set of configurations users can override. It is for advanced use cases,
     * when certain values cannot be detected automatically. \
     * For reference, see:
     * - {@link Il2Cpp.module};
     * - {@link Il2Cpp.unityVersion};
     * - {@link Il2Cpp.exports};
     */
    Il2Cpp.$config = {
        moduleName: undefined,
        unityVersion: undefined,
        exports: undefined
    };
})(Il2Cpp || (Il2Cpp = {}));
var Il2Cpp;
(function (Il2Cpp) {
    /**
     * Installs a listener to track any thrown (unrecoverable) C# exception. \
     * This may be useful when incurring in `abort was called` errors.
     *
     * By default, it only tracks exceptions that were thrown by the *caller*
     * thread.
     *
     * **It may not work for every platform.**
     *
     * ```ts
     * Il2Cpp.perform(() => {
     *     Il2Cpp.installExceptionListener("all");
     *
     *     // rest of the code
     * });
     * ```
     *
     * For instance, it may print something along:
     * ```
     * System.NullReferenceException: Object reference not set to an instance of an object.
     *   at AddressableLoadWrapper+<LoadGameObject>d__3[T].MoveNext () [0x00000] in <00000000000000000000000000000000>:0
     *   at UnityEngine.SetupCoroutine.InvokeMoveNext (System.Collections.IEnumerator enumerator, System.IntPtr returnValueAddress) [0x00000] in <00000000000000000000000000000000>:0
     * ```
     */
    function installExceptionListener(targetThread = "current") {
        const currentThread = Il2Cpp.exports.threadGetCurrent();
        return Interceptor.attach(Il2Cpp.module.getExportByName("__cxa_throw"), function (args) {
            if (targetThread == "current" && !Il2Cpp.exports.threadGetCurrent().equals(currentThread)) {
                return;
            }
            inform(new Il2Cpp.Object(args[0].readPointer()));
        });
    }
    Il2Cpp.installExceptionListener = installExceptionListener;
})(Il2Cpp || (Il2Cpp = {}));
var Il2Cpp;
(function (Il2Cpp) {
    /**
     * The **core** object where all the necessary IL2CPP native functions are
     * held. \
     * `frida-il2cpp-bridge` is built around this object by providing an
     * easy-to-use abstraction layer: the user isn't expected to use it directly,
     * but it can in case of advanced use cases.
     *
     * The exports depends on the Unity version, hence some of them may be
     * unavailable; moreover, they are searched by **name** (e.g.
     * `il2cpp_class_from_name`) hence they might get stripped, hidden or
     * renamed by a nasty obfuscator.
     *
     * However, it is possible to override or set the handle of any of the
     * exports using {@link Il2Cpp.$config.exports}:
     * ```ts
     * Il2Cpp.$config.exports = {
     *     il2cpp_image_get_class: () => Il2Cpp.module.base.add(0x1204c),
     *     il2cpp_class_get_parent: () => {
     *         return Memory.scanSync(Il2Cpp.module.base, Il2Cpp.module.size, "2f 10 ee 10 34 a8")[0].address;
     *     },
     * };
     *
     * Il2Cpp.perform(() => {
     *     // ...
     * });
     * ```
     */
    Il2Cpp.exports = {
        get alloc() {
            return r("il2cpp_alloc", "pointer", ["size_t"]);
        },
        get arrayGetLength() {
            return r("il2cpp_array_length", "uint32", ["pointer"]);
        },
        get arrayNew() {
            return r("il2cpp_array_new", "pointer", ["pointer", "uint32"]);
        },
        get assemblyGetImage() {
            return r("il2cpp_assembly_get_image", "pointer", ["pointer"]);
        },
        get classForEach() {
            return r("il2cpp_class_for_each", "void", ["pointer", "pointer"]);
        },
        get classFromName() {
            return r("il2cpp_class_from_name", "pointer", ["pointer", "pointer", "pointer"]);
        },
        get classFromObject() {
            return r("il2cpp_class_from_system_type", "pointer", ["pointer"]);
        },
        get classGetArrayClass() {
            return r("il2cpp_array_class_get", "pointer", ["pointer", "uint32"]);
        },
        get classGetArrayElementSize() {
            return r("il2cpp_class_array_element_size", "int", ["pointer"]);
        },
        get classGetAssemblyName() {
            return r("il2cpp_class_get_assemblyname", "pointer", ["pointer"]);
        },
        get classGetBaseType() {
            return r("il2cpp_class_enum_basetype", "pointer", ["pointer"]);
        },
        get classGetDeclaringType() {
            return r("il2cpp_class_get_declaring_type", "pointer", ["pointer"]);
        },
        get classGetElementClass() {
            return r("il2cpp_class_get_element_class", "pointer", ["pointer"]);
        },
        get classGetFieldFromName() {
            return r("il2cpp_class_get_field_from_name", "pointer", ["pointer", "pointer"]);
        },
        get classGetFields() {
            return r("il2cpp_class_get_fields", "pointer", ["pointer", "pointer"]);
        },
        get classGetFlags() {
            return r("il2cpp_class_get_flags", "int", ["pointer"]);
        },
        get classGetImage() {
            return r("il2cpp_class_get_image", "pointer", ["pointer"]);
        },
        get classGetInstanceSize() {
            return r("il2cpp_class_instance_size", "int32", ["pointer"]);
        },
        get classGetInterfaces() {
            return r("il2cpp_class_get_interfaces", "pointer", ["pointer", "pointer"]);
        },
        get classGetMethodFromName() {
            return r("il2cpp_class_get_method_from_name", "pointer", ["pointer", "pointer", "int"]);
        },
        get classGetMethods() {
            return r("il2cpp_class_get_methods", "pointer", ["pointer", "pointer"]);
        },
        get classGetName() {
            return r("il2cpp_class_get_name", "pointer", ["pointer"]);
        },
        get classGetNamespace() {
            return r("il2cpp_class_get_namespace", "pointer", ["pointer"]);
        },
        get classGetNestedClasses() {
            return r("il2cpp_class_get_nested_types", "pointer", ["pointer", "pointer"]);
        },
        get classGetParent() {
            return r("il2cpp_class_get_parent", "pointer", ["pointer"]);
        },
        get classGetStaticFieldData() {
            return r("il2cpp_class_get_static_field_data", "pointer", ["pointer"]);
        },
        get classGetValueTypeSize() {
            return r("il2cpp_class_value_size", "int32", ["pointer", "pointer"]);
        },
        get classGetType() {
            return r("il2cpp_class_get_type", "pointer", ["pointer"]);
        },
        get classHasReferences() {
            return r("il2cpp_class_has_references", "bool", ["pointer"]);
        },
        get classInitialize() {
            return r("il2cpp_runtime_class_init", "void", ["pointer"]);
        },
        get classIsAbstract() {
            return r("il2cpp_class_is_abstract", "bool", ["pointer"]);
        },
        get classIsAssignableFrom() {
            return r("il2cpp_class_is_assignable_from", "bool", ["pointer", "pointer"]);
        },
        get classIsBlittable() {
            return r("il2cpp_class_is_blittable", "bool", ["pointer"]);
        },
        get classIsEnum() {
            return r("il2cpp_class_is_enum", "bool", ["pointer"]);
        },
        get classIsGeneric() {
            return r("il2cpp_class_is_generic", "bool", ["pointer"]);
        },
        get classIsInflated() {
            return r("il2cpp_class_is_inflated", "bool", ["pointer"]);
        },
        get classIsInterface() {
            return r("il2cpp_class_is_interface", "bool", ["pointer"]);
        },
        get classIsSubclassOf() {
            return r("il2cpp_class_is_subclass_of", "bool", ["pointer", "pointer", "bool"]);
        },
        get classIsValueType() {
            return r("il2cpp_class_is_valuetype", "bool", ["pointer"]);
        },
        get domainGetAssemblyFromName() {
            return r("il2cpp_domain_assembly_open", "pointer", ["pointer", "pointer"]);
        },
        get domainGet() {
            return r("il2cpp_domain_get", "pointer", []);
        },
        get domainGetAssemblies() {
            return r("il2cpp_domain_get_assemblies", "pointer", ["pointer", "pointer"]);
        },
        get fieldGetClass() {
            return r("il2cpp_field_get_parent", "pointer", ["pointer"]);
        },
        get fieldGetFlags() {
            return r("il2cpp_field_get_flags", "int", ["pointer"]);
        },
        get fieldGetName() {
            return r("il2cpp_field_get_name", "pointer", ["pointer"]);
        },
        get fieldGetOffset() {
            return r("il2cpp_field_get_offset", "int32", ["pointer"]);
        },
        get fieldGetStaticValue() {
            return r("il2cpp_field_static_get_value", "void", ["pointer", "pointer"]);
        },
        get fieldGetType() {
            return r("il2cpp_field_get_type", "pointer", ["pointer"]);
        },
        get fieldSetStaticValue() {
            return r("il2cpp_field_static_set_value", "void", ["pointer", "pointer"]);
        },
        get free() {
            return r("il2cpp_free", "void", ["pointer"]);
        },
        get gcCollect() {
            return r("il2cpp_gc_collect", "void", ["int"]);
        },
        get gcCollectALittle() {
            return r("il2cpp_gc_collect_a_little", "void", []);
        },
        get gcDisable() {
            return r("il2cpp_gc_disable", "void", []);
        },
        get gcEnable() {
            return r("il2cpp_gc_enable", "void", []);
        },
        get gcForEachHeap() {
            return r("il2cpp_gc_foreach_heap", "void", ["pointer", "pointer"]);
        },
        get gcGetHeapSize() {
            return r("il2cpp_gc_get_heap_size", "int64", []);
        },
        get gcGetMaxTimeSlice() {
            return r("il2cpp_gc_get_max_time_slice_ns", "int64", []);
        },
        get gcGetUsedSize() {
            return r("il2cpp_gc_get_used_size", "int64", []);
        },
        get gcHandleGetTarget() {
            return r("il2cpp_gchandle_get_target", "pointer", ["uint32"]);
        },
        get gcHandleFree() {
            return r("il2cpp_gchandle_free", "void", ["uint32"]);
        },
        get gcHandleNew() {
            return r("il2cpp_gchandle_new", "uint32", ["pointer", "bool"]);
        },
        get gcHandleNewWeakRef() {
            return r("il2cpp_gchandle_new_weakref", "uint32", ["pointer", "bool"]);
        },
        get gcIsDisabled() {
            return r("il2cpp_gc_is_disabled", "bool", []);
        },
        get gcIsIncremental() {
            return r("il2cpp_gc_is_incremental", "bool", []);
        },
        get gcSetMaxTimeSlice() {
            return r("il2cpp_gc_set_max_time_slice_ns", "void", ["int64"]);
        },
        get gcStartIncrementalCollection() {
            return r("il2cpp_gc_start_incremental_collection", "void", []);
        },
        get gcStartWorld() {
            return r("il2cpp_start_gc_world", "void", []);
        },
        get gcStopWorld() {
            return r("il2cpp_stop_gc_world", "void", []);
        },
        get getCorlib() {
            return r("il2cpp_get_corlib", "pointer", []);
        },
        get imageGetAssembly() {
            return r("il2cpp_image_get_assembly", "pointer", ["pointer"]);
        },
        get imageGetClass() {
            return r("il2cpp_image_get_class", "pointer", ["pointer", "uint"]);
        },
        get imageGetClassCount() {
            return r("il2cpp_image_get_class_count", "uint32", ["pointer"]);
        },
        get imageGetName() {
            return r("il2cpp_image_get_name", "pointer", ["pointer"]);
        },
        get initialize() {
            return r("il2cpp_init", "void", ["pointer"]);
        },
        get livenessAllocateStruct() {
            return r("il2cpp_unity_liveness_allocate_struct", "pointer", ["pointer", "int", "pointer", "pointer", "pointer"]);
        },
        get livenessCalculationBegin() {
            return r("il2cpp_unity_liveness_calculation_begin", "pointer", ["pointer", "int", "pointer", "pointer", "pointer", "pointer"]);
        },
        get livenessCalculationEnd() {
            return r("il2cpp_unity_liveness_calculation_end", "void", ["pointer"]);
        },
        get livenessCalculationFromStatics() {
            return r("il2cpp_unity_liveness_calculation_from_statics", "void", ["pointer"]);
        },
        get livenessFinalize() {
            return r("il2cpp_unity_liveness_finalize", "void", ["pointer"]);
        },
        get livenessFreeStruct() {
            return r("il2cpp_unity_liveness_free_struct", "void", ["pointer"]);
        },
        get memorySnapshotCapture() {
            return r("il2cpp_capture_memory_snapshot", "pointer", []);
        },
        get memorySnapshotFree() {
            return r("il2cpp_free_captured_memory_snapshot", "void", ["pointer"]);
        },
        get memorySnapshotGetClasses() {
            return r("il2cpp_memory_snapshot_get_classes", "pointer", ["pointer", "pointer"]);
        },
        get memorySnapshotGetObjects() {
            return r("il2cpp_memory_snapshot_get_objects", "pointer", ["pointer", "pointer"]);
        },
        get methodGetClass() {
            return r("il2cpp_method_get_class", "pointer", ["pointer"]);
        },
        get methodGetFlags() {
            return r("il2cpp_method_get_flags", "uint32", ["pointer", "pointer"]);
        },
        get methodGetName() {
            return r("il2cpp_method_get_name", "pointer", ["pointer"]);
        },
        get methodGetObject() {
            return r("il2cpp_method_get_object", "pointer", ["pointer", "pointer"]);
        },
        get methodGetParameterCount() {
            return r("il2cpp_method_get_param_count", "uint8", ["pointer"]);
        },
        get methodGetParameterName() {
            return r("il2cpp_method_get_param_name", "pointer", ["pointer", "uint32"]);
        },
        get methodGetParameters() {
            return r("il2cpp_method_get_parameters", "pointer", ["pointer", "pointer"]);
        },
        get methodGetParameterType() {
            return r("il2cpp_method_get_param", "pointer", ["pointer", "uint32"]);
        },
        get methodGetReturnType() {
            return r("il2cpp_method_get_return_type", "pointer", ["pointer"]);
        },
        get methodIsGeneric() {
            return r("il2cpp_method_is_generic", "bool", ["pointer"]);
        },
        get methodIsInflated() {
            return r("il2cpp_method_is_inflated", "bool", ["pointer"]);
        },
        get methodIsInstance() {
            return r("il2cpp_method_is_instance", "bool", ["pointer"]);
        },
        get monitorEnter() {
            return r("il2cpp_monitor_enter", "void", ["pointer"]);
        },
        get monitorExit() {
            return r("il2cpp_monitor_exit", "void", ["pointer"]);
        },
        get monitorPulse() {
            return r("il2cpp_monitor_pulse", "void", ["pointer"]);
        },
        get monitorPulseAll() {
            return r("il2cpp_monitor_pulse_all", "void", ["pointer"]);
        },
        get monitorTryEnter() {
            return r("il2cpp_monitor_try_enter", "bool", ["pointer", "uint32"]);
        },
        get monitorTryWait() {
            return r("il2cpp_monitor_try_wait", "bool", ["pointer", "uint32"]);
        },
        get monitorWait() {
            return r("il2cpp_monitor_wait", "void", ["pointer"]);
        },
        get objectGetClass() {
            return r("il2cpp_object_get_class", "pointer", ["pointer"]);
        },
        get objectGetVirtualMethod() {
            return r("il2cpp_object_get_virtual_method", "pointer", ["pointer", "pointer"]);
        },
        get objectInitialize() {
            return r("il2cpp_runtime_object_init_exception", "void", ["pointer", "pointer"]);
        },
        get objectNew() {
            return r("il2cpp_object_new", "pointer", ["pointer"]);
        },
        get objectGetSize() {
            return r("il2cpp_object_get_size", "uint32", ["pointer"]);
        },
        get objectUnbox() {
            return r("il2cpp_object_unbox", "pointer", ["pointer"]);
        },
        get resolveInternalCall() {
            return r("il2cpp_resolve_icall", "pointer", ["pointer"]);
        },
        get stringGetChars() {
            return r("il2cpp_string_chars", "pointer", ["pointer"]);
        },
        get stringGetLength() {
            return r("il2cpp_string_length", "int32", ["pointer"]);
        },
        get stringNew() {
            return r("il2cpp_string_new", "pointer", ["pointer"]);
        },
        get valueTypeBox() {
            return r("il2cpp_value_box", "pointer", ["pointer", "pointer"]);
        },
        get threadAttach() {
            return r("il2cpp_thread_attach", "pointer", ["pointer"]);
        },
        get threadDetach() {
            return r("il2cpp_thread_detach", "void", ["pointer"]);
        },
        get threadGetAttachedThreads() {
            return r("il2cpp_thread_get_all_attached_threads", "pointer", ["pointer"]);
        },
        get threadGetCurrent() {
            return r("il2cpp_thread_current", "pointer", []);
        },
        get threadIsVm() {
            return r("il2cpp_is_vm_thread", "bool", ["pointer"]);
        },
        get typeEquals() {
            return r("il2cpp_type_equals", "bool", ["pointer", "pointer"]);
        },
        get typeGetClass() {
            return r("il2cpp_class_from_type", "pointer", ["pointer"]);
        },
        get typeGetName() {
            return r("il2cpp_type_get_name", "pointer", ["pointer"]);
        },
        get typeGetObject() {
            return r("il2cpp_type_get_object", "pointer", ["pointer"]);
        },
        get typeGetTypeEnum() {
            return r("il2cpp_type_get_type", "int", ["pointer"]);
        }
    };
    decorate(Il2Cpp.exports, lazy);
    getter(Il2Cpp, "memorySnapshotExports", () => new CModule("#include <stdint.h>\n#include <string.h>\n\ntypedef struct Il2CppManagedMemorySnapshot Il2CppManagedMemorySnapshot;\ntypedef struct Il2CppMetadataType Il2CppMetadataType;\n\nstruct Il2CppManagedMemorySnapshot\n{\n  struct Il2CppManagedHeap\n  {\n    uint32_t section_count;\n    void * sections;\n  } heap;\n  struct Il2CppStacks\n  {\n    uint32_t stack_count;\n    void * stacks;\n  } stacks;\n  struct Il2CppMetadataSnapshot\n  {\n    uint32_t type_count;\n    Il2CppMetadataType * types;\n  } metadata_snapshot;\n  struct Il2CppGCHandles\n  {\n    uint32_t tracked_object_count;\n    void ** pointers_to_objects;\n  } gc_handles;\n  struct Il2CppRuntimeInformation\n  {\n    uint32_t pointer_size;\n    uint32_t object_header_size;\n    uint32_t array_header_size;\n    uint32_t array_bounds_offset_in_header;\n    uint32_t array_size_offset_in_header;\n    uint32_t allocation_granularity;\n  } runtime_information;\n  void * additional_user_information;\n};\n\nstruct Il2CppMetadataType\n{\n  uint32_t flags;\n  void * fields;\n  uint32_t field_count;\n  uint32_t statics_size;\n  uint8_t * statics;\n  uint32_t base_or_element_type_index;\n  char * name;\n  const char * assembly_name;\n  uint64_t type_info_address;\n  uint32_t size;\n};\n\nuintptr_t\nil2cpp_memory_snapshot_get_classes (\n    const Il2CppManagedMemorySnapshot * snapshot, Il2CppMetadataType ** iter)\n{\n  const int zero = 0;\n  const void * null = 0;\n\n  if (iter != NULL && snapshot->metadata_snapshot.type_count > zero)\n  {\n    if (*iter == null)\n    {\n      *iter = snapshot->metadata_snapshot.types;\n      return (uintptr_t) (*iter)->type_info_address;\n    }\n    else\n    {\n      Il2CppMetadataType * metadata_type = *iter + 1;\n\n      if (metadata_type < snapshot->metadata_snapshot.types +\n                              snapshot->metadata_snapshot.type_count)\n      {\n        *iter = metadata_type;\n        return (uintptr_t) (*iter)->type_info_address;\n      }\n    }\n  }\n  return 0;\n}\n\nvoid **\nil2cpp_memory_snapshot_get_objects (\n    const Il2CppManagedMemorySnapshot * snapshot, uint32_t * size)\n{\n  *size = snapshot->gc_handles.tracked_object_count;\n  return snapshot->gc_handles.pointers_to_objects;\n}\n"), lazy);
    function r(exportName, retType, argTypes) {
        const handle = Il2Cpp.$config.exports?.[exportName]?.() ?? Il2Cpp.module.findExportByName(exportName) ?? Il2Cpp.memorySnapshotExports[exportName];
        const target = new NativeFunction(handle ?? NULL, retType, argTypes);
        return target.isNull()
            ? new Proxy(target, {
                get(value, name) {
                    const property = value[name];
                    return typeof property === "function" ? property.bind(value) : property;
                },
                apply() {
                    if (handle == null) {
                        raise(`couldn't resolve export ${exportName}`);
                    }
                    else if (handle.isNull()) {
                        raise(`export ${exportName} points to NULL IL2CPP library has likely been stripped, obfuscated, or customized`);
                    }
                }
            })
            : target;
    }
})(Il2Cpp || (Il2Cpp = {}));
var Il2Cpp;
(function (Il2Cpp) {
    /**
     * Creates a filter to include elements whose type can be assigned to a
     * variable of the given class. \
     * It relies on {@link Il2Cpp.Class.isAssignableFrom}.
     *
     * ```ts
     * const IComparable = Il2Cpp.corlib.class("System.IComparable");
     *
     * const objects = [
     *     Il2Cpp.corlib.class("System.Object").new(),
     *     Il2Cpp.corlib.class("System.String").new()
     * ];
     *
     * const comparables = objects.filter(Il2Cpp.is(IComparable));
     * ```
     */
    function is(klass) {
        return (element) => {
            if (element instanceof Il2Cpp.Class) {
                return klass.isAssignableFrom(element);
            }
            else {
                return klass.isAssignableFrom(element.class);
            }
        };
    }
    Il2Cpp.is = is;
    /**
     * Creates a filter to include elements whose type can be corresponds to
     * the given class. \
     * It compares the native handle of the element classes.
     *
     * ```ts
     * const String = Il2Cpp.corlib.class("System.String");
     *
     * const objects = [
     *     Il2Cpp.corlib.class("System.Object").new(),
     *     Il2Cpp.corlib.class("System.String").new()
     * ];
     *
     * const strings = objects.filter(Il2Cpp.isExactly(String));
     * ```
     */
    function isExactly(klass) {
        return (element) => {
            if (element instanceof Il2Cpp.Class) {
                return element.equals(klass);
            }
            else {
                return element.class.equals(klass);
            }
        };
    }
    Il2Cpp.isExactly = isExactly;
})(Il2Cpp || (Il2Cpp = {}));
var Il2Cpp;
(function (Il2Cpp) {
    /**
     * The object literal to interacts with the garbage collector.
     */
    Il2Cpp.gc = {
        /**
         * Gets the allocated heap sections managed by IL2CPP.
         */
        get heapSections() {
            const ranges = [];
            Il2Cpp.exports.gcForEachHeap(new NativeCallback((data, _) => {
                /**
                 * struct Il2CppManagedMemorySection
                 * {
                 *     uint64_t sectionStartAddress;
                 *     uint32_t sectionSize;
                 *     uint8_t* sectionBytes;
                 * };
                 */
                ranges.push({
                    base: data.readPointer(),
                    size: data.add(Process.pointerSize).readU32()
                });
            }, "void", ["pointer", "pointer"]), NULL);
            return ranges;
        },
        /**
         * Gets the heap size in bytes.
         */
        get heapSize() {
            return Il2Cpp.exports.gcGetHeapSize();
        },
        /**
         * Determines whether the garbage collector is enabled.
         */
        get isEnabled() {
            return !Il2Cpp.exports.gcIsDisabled();
        },
        /**
         * Determines whether the garbage collector is incremental
         * ([source](https://docs.unity3d.com/Manual/performance-incremental-garbage-collection.html)).
         */
        get isIncremental() {
            return !!Il2Cpp.exports.gcIsIncremental();
        },
        /**
         * Gets the number of nanoseconds the garbage collector can spend in a
         * collection step.
         */
        get maxTimeSlice() {
            return Il2Cpp.exports.gcGetMaxTimeSlice();
        },
        /**
         * Gets the used heap size in bytes.
         */
        get usedHeapSize() {
            return Il2Cpp.exports.gcGetUsedSize();
        },
        /**
         * Enables or disables the garbage collector.
         */
        set isEnabled(value) {
            value ? Il2Cpp.exports.gcEnable() : Il2Cpp.exports.gcDisable();
        },
        /**
         *  Sets the number of nanoseconds the garbage collector can spend in
         * a collection step.
         */
        set maxTimeSlice(nanoseconds) {
            Il2Cpp.exports.gcSetMaxTimeSlice(nanoseconds);
        },
        /**
         * Returns the heap allocated objects of the specified class. \
         * This variant reads GC descriptors.
         */
        choose(klass) {
            const matches = [];
            const callback = (objects, size) => {
                for (let i = 0; i < size; i++) {
                    matches.push(new Il2Cpp.Object(objects.add(i * Process.pointerSize).readPointer()));
                }
            };
            const chooseCallback = new NativeCallback(callback, "void", ["pointer", "int", "pointer"]);
            if (!Il2Cpp.exports.livenessCalculationBegin.isNull()) {
                const onWorld = new NativeCallback(() => { }, "void", []);
                const state = Il2Cpp.exports.livenessCalculationBegin(klass, 0, chooseCallback, NULL, onWorld, onWorld);
                Il2Cpp.exports.livenessCalculationFromStatics(state);
                Il2Cpp.exports.livenessCalculationEnd(state);
            }
            else {
                const realloc = (handle, size) => {
                    if (!handle.isNull() && size.compare(0) == 0) {
                        Il2Cpp.free(handle);
                        return NULL;
                    }
                    else {
                        return Il2Cpp.alloc(size);
                    }
                };
                const reallocCallback = new NativeCallback(realloc, "pointer", ["pointer", "size_t", "pointer"]);
                this.stopWorld();
                const state = Il2Cpp.exports.livenessAllocateStruct(klass, 0, chooseCallback, NULL, reallocCallback);
                Il2Cpp.exports.livenessCalculationFromStatics(state);
                Il2Cpp.exports.livenessFinalize(state);
                this.startWorld();
                Il2Cpp.exports.livenessFreeStruct(state);
            }
            return matches;
        },
        /**
         * Forces a garbage collection of the specified generation.
         */
        collect(generation) {
            Il2Cpp.exports.gcCollect(generation < 0 ? 0 : generation > 2 ? 2 : generation);
        },
        /**
         * Forces a garbage collection.
         */
        collectALittle() {
            Il2Cpp.exports.gcCollectALittle();
        },
        /**
         *  Resumes all the previously stopped threads.
         */
        startWorld() {
            return Il2Cpp.exports.gcStartWorld();
        },
        /**
         * Performs an incremental garbage collection.
         */
        startIncrementalCollection() {
            return Il2Cpp.exports.gcStartIncrementalCollection();
        },
        /**
         * Stops all threads which may access the garbage collected heap, other
         * than the caller.
         */
        stopWorld() {
            return Il2Cpp.exports.gcStopWorld();
        }
    };
})(Il2Cpp || (Il2Cpp = {}));
/** @internal */
var Android;
(function (Android) {
    // prettier-ignore
    getter(Android, "apiLevel", () => {
        const value = getProperty("ro.build.version.sdk");
        return value ? parseInt(value) : null;
    }, lazy);
    function getProperty(name) {
        const handle = Process.findModuleByName("libc.so")?.findExportByName("__system_property_get");
        if (handle) {
            const __system_property_get = new NativeFunction(handle, "void", ["pointer", "pointer"]);
            const value = Memory.alloc(92).writePointer(NULL);
            __system_property_get(Memory.allocUtf8String(name), value);
            return value.readCString() ?? undefined;
        }
    }
})(Android || (Android = {}));
/** @internal */
function raise(message) {
    const error = new Error(message);
    // in the stack message, it is only used by V8 - qjs ignores it
    error.name = "Il2CppError";
    error.stack = error.stack
        // reset style and replace "(Il2Cpp)?Error" with custom tag
        ?.replace(/^(Il2Cpp)?Error/, "\x1b[0m\x1b[38;5;9mil2cpp\x1b[0m")
        // replace the (unhelpful) first line of the stack ("at raise ...") and
        // add style to the stack lines
        ?.replace(/\n    at (.+) \((.+):(.+)\)/, "\x1b[3m\x1b[2m")
        // reset style
        ?.concat("\x1B[0m");
    throw error;
}
/** @internal */
function warn(message) {
    globalThis.console.log(`\x1b[38;5;11mil2cpp\x1b[0m: ${message}`);
}
/** @internal */
function ok(message) {
    globalThis.console.log(`\x1b[38;5;10mil2cpp\x1b[0m: ${message}`);
}
/** @internal */
function inform(message) {
    globalThis.console.log(`\x1b[38;5;12mil2cpp\x1b[0m: ${message}`);
}
/** @internal */
function decorate(target, decorator, descriptors = Object.getOwnPropertyDescriptors(target)) {
    for (const key in descriptors) {
        descriptors[key] = decorator(target, key, descriptors[key]);
    }
    Object.defineProperties(target, descriptors);
    return target;
}
/** @internal */
function getter(target, key, get, decorator) {
    globalThis.Object.defineProperty(target, key, decorator?.(target, key, { get, configurable: true }) ?? { get, configurable: true });
}
/** @internal */
function lazy(_, propertyKey, descriptor) {
    const getter = descriptor.get;
    if (!getter) {
        throw new Error("@lazy can only be applied to getter accessors");
    }
    descriptor.get = function () {
        const value = getter.call(this);
        Object.defineProperty(this, propertyKey, {
            value,
            configurable: descriptor.configurable,
            enumerable: descriptor.enumerable,
            writable: false
        });
        return value;
    };
    return descriptor;
}
/** Scaffold class. */
class NativeStruct {
    handle;
    constructor(handleOrWrapper) {
        if (handleOrWrapper instanceof NativePointer) {
            this.handle = handleOrWrapper;
        }
        else {
            this.handle = handleOrWrapper.handle;
        }
    }
    equals(other) {
        return this.handle.equals(other.handle);
    }
    isNull() {
        return this.handle.isNull();
    }
    asNullable() {
        return this.isNull() ? null : this;
    }
}
/** @internal */
function addFlippedEntries(obj) {
    return Object.keys(obj).reduce((obj, key) => ((obj[obj[key]] = key), obj), obj);
}
NativePointer.prototype.offsetOf = function (condition, depth) {
    depth ??= 512;
    for (let i = 0; depth > 0 ? i < depth : i < -depth; i++) {
        if (condition(depth > 0 ? this.add(i) : this.sub(i))) {
            return i;
        }
    }
    return null;
};
/** @internal */
function readNativeIterator(block) {
    const array = [];
    const iterator = Memory.alloc(Process.pointerSize);
    let handle = block(iterator);
    while (!handle.isNull()) {
        array.push(handle);
        handle = block(iterator);
    }
    return array;
}
/** @internal */
function readNativeList(block) {
    const lengthPointer = Memory.alloc(Process.pointerSize);
    const startPointer = block(lengthPointer);
    if (startPointer.isNull()) {
        return [];
    }
    const array = new Array(lengthPointer.readInt());
    for (let i = 0; i < array.length; i++) {
        array[i] = startPointer.add(i * Process.pointerSize).readPointer();
    }
    return array;
}
/** @internal */
function recycle(Class) {
    return new Proxy(Class, {
        cache: new Map(),
        construct(Target, argArray) {
            const handle = argArray[0].toUInt32();
            if (!this.cache.has(handle)) {
                this.cache.set(handle, new Target(argArray[0]));
            }
            return this.cache.get(handle);
        }
    });
}
/** @internal */
var UnityVersion;
(function (UnityVersion) {
    const pattern = /(6\d{3}|20\d{2}|\d)\.(\d)\.(\d{1,2})(?:[abcfp]|rc){0,2}\d?/;
    function find(string) {
        return string?.match(pattern)?.[0];
    }
    UnityVersion.find = find;
    function gte(a, b) {
        return compare(a, b) >= 0;
    }
    UnityVersion.gte = gte;
    function lt(a, b) {
        return compare(a, b) < 0;
    }
    UnityVersion.lt = lt;
    function compare(a, b) {
        const aMatches = a.match(pattern);
        const bMatches = b.match(pattern);
        for (let i = 1; i <= 3; i++) {
            const a = Number(aMatches?.[i] ?? -1);
            const b = Number(bMatches?.[i] ?? -1);
            if (a > b)
                return 1;
            else if (a < b)
                return -1;
        }
        return 0;
    }
})(UnityVersion || (UnityVersion = {}));
var Il2Cpp;
(function (Il2Cpp) {
    /**
     * Allocates the given amount of bytes - it's equivalent to C's `malloc`. \
     * The allocated memory should be freed manually.
     */
    function alloc(size = Process.pointerSize) {
        return Il2Cpp.exports.alloc(size);
    }
    Il2Cpp.alloc = alloc;
    /**
     * Frees a previously allocated memory using {@link Il2Cpp.alloc} - it's
     *  equivalent to C's `free`..
     *
     * ```ts
     * const handle = Il2Cpp.alloc(64);
     *
     * // ...
     *
     * Il2Cpp.free(handle);
     * ```
     */
    function free(pointer) {
        return Il2Cpp.exports.free(pointer);
    }
    Il2Cpp.free = free;
    /** @internal */
    function read(pointer, type) {
        switch (type.enumValue) {
            case Il2Cpp.Type.Enum.BOOLEAN:
                return !!pointer.readS8();
            case Il2Cpp.Type.Enum.BYTE:
                return pointer.readS8();
            case Il2Cpp.Type.Enum.UBYTE:
                return pointer.readU8();
            case Il2Cpp.Type.Enum.SHORT:
                return pointer.readS16();
            case Il2Cpp.Type.Enum.USHORT:
                return pointer.readU16();
            case Il2Cpp.Type.Enum.INT:
                return pointer.readS32();
            case Il2Cpp.Type.Enum.UINT:
                return pointer.readU32();
            case Il2Cpp.Type.Enum.CHAR:
                return pointer.readU16();
            case Il2Cpp.Type.Enum.LONG:
                return pointer.readS64();
            case Il2Cpp.Type.Enum.ULONG:
                return pointer.readU64();
            case Il2Cpp.Type.Enum.FLOAT:
                return pointer.readFloat();
            case Il2Cpp.Type.Enum.DOUBLE:
                return pointer.readDouble();
            case Il2Cpp.Type.Enum.NINT:
            case Il2Cpp.Type.Enum.NUINT:
                return pointer.readPointer();
            case Il2Cpp.Type.Enum.POINTER:
                return new Il2Cpp.Pointer(pointer.readPointer(), type.class.baseType);
            case Il2Cpp.Type.Enum.VALUE_TYPE:
                return new Il2Cpp.ValueType(pointer, type);
            case Il2Cpp.Type.Enum.OBJECT:
            case Il2Cpp.Type.Enum.CLASS:
                return new Il2Cpp.Object(pointer.readPointer());
            case Il2Cpp.Type.Enum.GENERIC_INSTANCE:
                return type.class.isValueType ? new Il2Cpp.ValueType(pointer, type) : new Il2Cpp.Object(pointer.readPointer());
            case Il2Cpp.Type.Enum.STRING:
                return new Il2Cpp.String(pointer.readPointer());
            case Il2Cpp.Type.Enum.ARRAY:
            case Il2Cpp.Type.Enum.NARRAY:
                return new Il2Cpp.Array(pointer.readPointer());
        }
        raise(`couldn't read the value from ${pointer} using an unhandled or unknown type ${type.name} (${type.enumValue}), please file an issue`);
    }
    Il2Cpp.read = read;
    /** @internal */
    function write(pointer, value, type) {
        switch (type.enumValue) {
            case Il2Cpp.Type.Enum.BOOLEAN:
                return pointer.writeS8(+value);
            case Il2Cpp.Type.Enum.BYTE:
                return pointer.writeS8(value);
            case Il2Cpp.Type.Enum.UBYTE:
                return pointer.writeU8(value);
            case Il2Cpp.Type.Enum.SHORT:
                return pointer.writeS16(value);
            case Il2Cpp.Type.Enum.USHORT:
                return pointer.writeU16(value);
            case Il2Cpp.Type.Enum.INT:
                return pointer.writeS32(value);
            case Il2Cpp.Type.Enum.UINT:
                return pointer.writeU32(value);
            case Il2Cpp.Type.Enum.CHAR:
                return pointer.writeU16(value);
            case Il2Cpp.Type.Enum.LONG:
                return pointer.writeS64(value);
            case Il2Cpp.Type.Enum.ULONG:
                return pointer.writeU64(value);
            case Il2Cpp.Type.Enum.FLOAT:
                return pointer.writeFloat(value);
            case Il2Cpp.Type.Enum.DOUBLE:
                return pointer.writeDouble(value);
            case Il2Cpp.Type.Enum.NINT:
            case Il2Cpp.Type.Enum.NUINT:
            case Il2Cpp.Type.Enum.POINTER:
            case Il2Cpp.Type.Enum.STRING:
            case Il2Cpp.Type.Enum.ARRAY:
            case Il2Cpp.Type.Enum.NARRAY:
                return pointer.writePointer(value);
            case Il2Cpp.Type.Enum.VALUE_TYPE:
                return Memory.copy(pointer, value, type.class.valueTypeSize), pointer;
            case Il2Cpp.Type.Enum.OBJECT:
            case Il2Cpp.Type.Enum.CLASS:
            case Il2Cpp.Type.Enum.GENERIC_INSTANCE:
                return value instanceof Il2Cpp.ValueType ? (Memory.copy(pointer, value, type.class.valueTypeSize), pointer) : pointer.writePointer(value);
        }
        raise(`couldn't write value ${value} to ${pointer} using an unhandled or unknown type ${type.name} (${type.enumValue}), please file an issue`);
    }
    Il2Cpp.write = write;
    /** @internal */
    function fromFridaValue(value, type) {
        if (globalThis.Array.isArray(value)) {
            const handle = Memory.alloc(type.class.valueTypeSize);
            const fields = type.class.fields.filter(_ => !_.isStatic);
            for (let i = 0; i < fields.length; i++) {
                const convertedValue = fromFridaValue(value[i], fields[i].type);
                write(handle.add(fields[i].offset).sub(Il2Cpp.Object.headerSize), convertedValue, fields[i].type);
            }
            return new Il2Cpp.ValueType(handle, type);
        }
        else if (value instanceof NativePointer) {
            if (type.isByReference) {
                return new Il2Cpp.Reference(value, type);
            }
            switch (type.enumValue) {
                case Il2Cpp.Type.Enum.POINTER:
                    return new Il2Cpp.Pointer(value, type.class.baseType);
                case Il2Cpp.Type.Enum.STRING:
                    return new Il2Cpp.String(value);
                case Il2Cpp.Type.Enum.CLASS:
                case Il2Cpp.Type.Enum.GENERIC_INSTANCE:
                case Il2Cpp.Type.Enum.OBJECT:
                    return new Il2Cpp.Object(value);
                case Il2Cpp.Type.Enum.ARRAY:
                case Il2Cpp.Type.Enum.NARRAY:
                    return new Il2Cpp.Array(value);
                default:
                    return value;
            }
        }
        else if (type.enumValue == Il2Cpp.Type.Enum.BOOLEAN) {
            return !!value;
        }
        else if (type.enumValue == Il2Cpp.Type.Enum.VALUE_TYPE && type.class.isEnum) {
            return fromFridaValue([value], type);
        }
        else {
            return value;
        }
    }
    Il2Cpp.fromFridaValue = fromFridaValue;
    /** @internal */
    function toFridaValue(value) {
        if (typeof value == "boolean") {
            return +value;
        }
        else if (value instanceof Il2Cpp.ValueType) {
            if (value.type.class.isEnum) {
                return value.field("value__").value;
            }
            else {
                const _ = value.type.class.fields.filter(_ => !_.isStatic).map(_ => toFridaValue(_.bind(value).value));
                return _.length == 0 ? [0] : _;
            }
        }
        else {
            return value;
        }
    }
    Il2Cpp.toFridaValue = toFridaValue;
})(Il2Cpp || (Il2Cpp = {}));
var Il2Cpp;
(function (Il2Cpp) {
    getter(Il2Cpp, "module", () => {
        return tryModule() ?? raise("Could not find IL2CPP module");
    });
    /**
     * @internal
     * Waits for the IL2CPP native library to be loaded and initialized.
     */
    async function initialize(blocking = false) {
        const module = tryModule() ??
            (await new Promise(resolve => {
                const [moduleName, fallbackModuleName] = getExpectedModuleNames();
                const timeout = setTimeout(() => {
                    warn(`after 10 seconds, IL2CPP module '${moduleName}' has not been loaded yet, is the app running?`);
                }, 10000);
                const moduleObserver = Process.attachModuleObserver({
                    onAdded(module) {
                        if (module.name == moduleName || (fallbackModuleName && module.name == fallbackModuleName)) {
                            clearTimeout(timeout);
                            setImmediate(() => {
                                resolve(module);
                                moduleObserver.detach();
                            });
                        }
                    }
                });
            }));
        Reflect.defineProperty(Il2Cpp, "module", { value: module });
        // At this point, the IL2CPP native library has been loaded, but we
        // cannot interact with IL2CPP until `il2cpp_init` is done.
        // It looks like `il2cpp_get_corlib` returns NULL only when the
        // initialization is not completed yet.
        if (Il2Cpp.exports.getCorlib().isNull()) {
            return await new Promise(resolve => {
                const timeout = setTimeout(() => {
                    if (!Il2Cpp.exports.getCorlib().isNull()) {
                        warn(`resuming execution despite IL2CPP initialization not being captured in time, please open an issue as this is suboptimal`);
                        interceptor.detach();
                        resolve(false);
                    }
                }, 1000);
                const interceptor = Interceptor.attach(Il2Cpp.exports.initialize, {
                    onEnter() {
                        clearTimeout(timeout);
                    },
                    onLeave() {
                        interceptor.detach();
                        blocking ? resolve(true) : setImmediate(() => resolve(false));
                    }
                });
            });
        }
        return false;
    }
    Il2Cpp.initialize = initialize;
    function tryModule() {
        const [moduleName, fallback] = getExpectedModuleNames();
        return (Process.findModuleByName(moduleName) ??
            Process.findModuleByName(fallback ?? moduleName) ??
            (Process.platform == "darwin" ? Process.findModuleByAddress(DebugSymbol.fromName("il2cpp_init").address) : undefined) ??
            undefined);
    }
    function getExpectedModuleNames() {
        if (Il2Cpp.$config.moduleName) {
            return [Il2Cpp.$config.moduleName];
        }
        switch (Process.platform) {
            case "linux":
                return [Android.apiLevel ? "libil2cpp.so" : "GameAssembly.so"];
            case "windows":
                return ["GameAssembly.dll"];
            case "darwin":
                return ["UnityFramework", "GameAssembly.dylib"];
        }
        raise(`${Process.platform} is not supported yet`);
    }
})(Il2Cpp || (Il2Cpp = {}));
var Il2Cpp;
(function (Il2Cpp) {
    function nullable(valueOrNull, klass) {
        const actualClass = typeof valueOrNull == "boolean"
            ? Il2Cpp.corlib.class("System.Boolean")
            : typeof valueOrNull == "number"
                ? (klass ?? Il2Cpp.corlib.class("System.Int32"))
                : valueOrNull instanceof Int64
                    ? Il2Cpp.corlib.class("System.Int64")
                    : valueOrNull instanceof UInt64
                        ? Il2Cpp.corlib.class("System.UInt64")
                        : valueOrNull instanceof NativePointer
                            ? (klass ?? Il2Cpp.corlib.class("System.IntPtr"))
                            : valueOrNull instanceof Il2Cpp.ValueType
                                ? valueOrNull.type.class
                                : (klass ?? raise(`A class must be specified when constructing a nullable for value '${valueOrNull}'`));
        if (actualClass.isValueType == false) {
            raise(`Cannot create nullable value type out of a reference type '${actualClass.type.name}'`);
        }
        const inflatedClass = Il2Cpp.corlib.class("System.Nullable`1").inflate(actualClass);
        const struct = new Il2Cpp.ValueType(Memory.alloc(inflatedClass.valueTypeSize), inflatedClass.type);
        (struct.tryField("hasValue") ?? struct.field("has_value")).value = valueOrNull != null;
        if (valueOrNull != null) {
            struct.field("value").value = valueOrNull;
        }
        return struct;
    }
    Il2Cpp.nullable = nullable;
})(Il2Cpp || (Il2Cpp = {}));
var Il2Cpp;
(function (Il2Cpp) {
    /** Attaches the caller thread to Il2Cpp domain and executes the given block.  */
    async function perform(block, flag = "bind") {
        let attachedThread = null;
        try {
            const isInMainThread = await Il2Cpp.initialize(flag == "main");
            if (flag == "main" && !isInMainThread) {
                return perform(() => Il2Cpp.mainThread.schedule(block), "free");
            }
            if (Il2Cpp.currentThread == null) {
                attachedThread = Il2Cpp.domain.attach();
            }
            if (flag == "bind" && attachedThread != null) {
                Script.bindWeak(globalThis, () => attachedThread?.detach());
            }
            const result = block();
            return result instanceof Promise ? await result : result;
        }
        catch (error) {
            Script.nextTick(_ => { throw _; }, error); // prettier-ignore
            return Promise.reject(error);
        }
        finally {
            if (flag == "free" && attachedThread != null) {
                attachedThread.detach();
            }
        }
    }
    Il2Cpp.perform = perform;
})(Il2Cpp || (Il2Cpp = {}));
var Il2Cpp;
(function (Il2Cpp) {
    class Tracer {
        /** @internal */
        #state = {
            depth: 0,
            buffer: [],
            history: new Set(),
            flush: () => {
                if (this.#state.depth == 0) {
                    const message = `\n${this.#state.buffer.join("\n")}\n`;
                    if (this.#verbose) {
                        inform(message);
                    }
                    else {
                        const hash = Checksum.compute("md5", message);
                        if (!this.#state.history.has(hash)) {
                            this.#state.history.add(hash);
                            inform(message);
                        }
                    }
                    this.#state.buffer.length = 0;
                }
            }
        };
        /** @internal */
        #threadId = Il2Cpp.mainThread.id;
        /** @internal */
        #verbose = false;
        /** @internal */
        #applier;
        /** @internal */
        #targets = [];
        /** @internal */
        #domain;
        /** @internal */
        #assemblies;
        /** @internal */
        #classes;
        /** @internal */
        #methods;
        /** @internal */
        #assemblyFilter;
        /** @internal */
        #classFilter;
        /** @internal */
        #methodFilter;
        /** @internal */
        #parameterFilter;
        constructor(applier) {
            this.#applier = applier;
        }
        /** */
        thread(thread) {
            this.#threadId = thread.id;
            return this;
        }
        /** Determines whether print duplicate logs. */
        verbose(value) {
            this.#verbose = value;
            return this;
        }
        /** Sets the application domain as the place where to find the target methods. */
        domain() {
            this.#domain = Il2Cpp.domain;
            return this;
        }
        /** Sets the passed `assemblies` as the place where to find the target methods. */
        assemblies(...assemblies) {
            this.#assemblies = assemblies;
            return this;
        }
        /** Sets the passed `classes` as the place where to find the target methods. */
        classes(...classes) {
            this.#classes = classes;
            return this;
        }
        /** Sets the passed `methods` as the target methods. */
        methods(...methods) {
            this.#methods = methods;
            return this;
        }
        /** Filters the assemblies where to find the target methods. */
        filterAssemblies(filter) {
            this.#assemblyFilter = filter;
            return this;
        }
        /** Filters the classes where to find the target methods. */
        filterClasses(filter) {
            this.#classFilter = filter;
            return this;
        }
        /** Filters the target methods. */
        filterMethods(filter) {
            this.#methodFilter = filter;
            return this;
        }
        /** Filters the target methods. */
        filterParameters(filter) {
            this.#parameterFilter = filter;
            return this;
        }
        /** Commits the current changes by finding the target methods. */
        and() {
            const filterMethod = (method) => {
                if (this.#parameterFilter == undefined) {
                    this.#targets.push(method);
                    return;
                }
                for (const parameter of method.parameters) {
                    if (this.#parameterFilter(parameter)) {
                        this.#targets.push(method);
                        break;
                    }
                }
            };
            const filterMethods = (values) => {
                for (const method of values) {
                    filterMethod(method);
                }
            };
            const filterClass = (klass) => {
                if (this.#methodFilter == undefined) {
                    filterMethods(klass.methods);
                    return;
                }
                for (const method of klass.methods) {
                    if (this.#methodFilter(method)) {
                        filterMethod(method);
                    }
                }
            };
            const filterClasses = (values) => {
                for (const klass of values) {
                    filterClass(klass);
                }
            };
            const filterAssembly = (assembly) => {
                if (this.#classFilter == undefined) {
                    filterClasses(assembly.image.classes);
                    return;
                }
                for (const klass of assembly.image.classes) {
                    if (this.#classFilter(klass)) {
                        filterClass(klass);
                    }
                }
            };
            const filterAssemblies = (assemblies) => {
                for (const assembly of assemblies) {
                    filterAssembly(assembly);
                }
            };
            const filterDomain = (domain) => {
                if (this.#assemblyFilter == undefined) {
                    filterAssemblies(domain.assemblies);
                    return;
                }
                for (const assembly of domain.assemblies) {
                    if (this.#assemblyFilter(assembly)) {
                        filterAssembly(assembly);
                    }
                }
            };
            this.#methods
                ? filterMethods(this.#methods)
                : this.#classes
                    ? filterClasses(this.#classes)
                    : this.#assemblies
                        ? filterAssemblies(this.#assemblies)
                        : this.#domain
                            ? filterDomain(this.#domain)
                            : undefined;
            this.#assemblies = undefined;
            this.#classes = undefined;
            this.#methods = undefined;
            this.#assemblyFilter = undefined;
            this.#classFilter = undefined;
            this.#methodFilter = undefined;
            this.#parameterFilter = undefined;
            return this;
        }
        /** Starts tracing. */
        attach() {
            for (const target of this.#targets) {
                if (!target.virtualAddress.isNull()) {
                    try {
                        this.#applier(target, this.#state, this.#threadId);
                    }
                    catch (e) {
                        switch (e.message) {
                            case /unable to intercept function at \w+; please file a bug/.exec(e.message)?.input:
                            case "already replaced this function":
                                break;
                            default:
                                throw e;
                        }
                    }
                }
            }
        }
    }
    Il2Cpp.Tracer = Tracer;
    /** */
    function trace(parameters = false) {
        const applier = () => (method, state, threadId) => {
            const paddedVirtualAddress = method.relativeVirtualAddress.toString(16).padStart(8, "0");
            Interceptor.attach(method.virtualAddress, {
                onEnter() {
                    if (this.threadId == threadId) {
                        // prettier-ignore
                        state.buffer.push(`\x1b[2m0x${paddedVirtualAddress}\x1b[0m ${`│ `.repeat(state.depth++)}┌─\x1b[35m${method.class.type.name}::\x1b[1m${method.name}\x1b[0m\x1b[0m`);
                    }
                },
                onLeave() {
                    if (this.threadId == threadId) {
                        // prettier-ignore
                        state.buffer.push(`\x1b[2m0x${paddedVirtualAddress}\x1b[0m ${`│ `.repeat(--state.depth)}└─\x1b[33m${method.class.type.name}::\x1b[1m${method.name}\x1b[0m\x1b[0m`);
                        state.flush();
                    }
                }
            });
        };
        const applierWithParameters = () => (method, state, threadId) => {
            const paddedVirtualAddress = method.relativeVirtualAddress.toString(16).padStart(8, "0");
            const parameterStartIndex = +method.nativeSignatureHasInstanceSlot;
            const callback = function (...args) {
                if (this.threadId == threadId) {
                    const thisParameter = method.isStatic ? undefined : new Il2Cpp.Parameter("this", -1, method.class.type);
                    const parameters = thisParameter ? [thisParameter].concat(method.parameters) : method.parameters;
                    // prettier-ignore
                    state.buffer.push(`\x1b[2m0x${paddedVirtualAddress}\x1b[0m ${`│ `.repeat(state.depth++)}┌─\x1b[35m${method.class.type.name}::\x1b[1m${method.name}\x1b[0m\x1b[0m(${parameters.map(e => `\x1b[32m${e.name}\x1b[0m = \x1b[31m${Il2Cpp.fromFridaValue(args[e.position + parameterStartIndex], e.type)}\x1b[0m`).join(", ")})`);
                }
                const returnValue = method.nativeFunction(...args);
                if (this.threadId == threadId) {
                    // prettier-ignore
                    state.buffer.push(`\x1b[2m0x${paddedVirtualAddress}\x1b[0m ${`│ `.repeat(--state.depth)}└─\x1b[33m${method.class.type.name}::\x1b[1m${method.name}\x1b[0m\x1b[0m${returnValue == undefined ? "" : ` = \x1b[36m${Il2Cpp.fromFridaValue(returnValue, method.returnType)}`}\x1b[0m`);
                    state.flush();
                }
                return returnValue;
            };
            method.revert();
            const nativeCallback = new NativeCallback(callback, method.returnType.fridaAlias, method.fridaSignature);
            Interceptor.replace(method.virtualAddress, nativeCallback);
        };
        return new Il2Cpp.Tracer(parameters ? applierWithParameters() : applier());
    }
    Il2Cpp.trace = trace;
    /** */
    function backtrace(mode) {
        const methods = Il2Cpp.domain.assemblies
            .flatMap(_ => _.image.classes.flatMap(_ => _.methods.filter(_ => !_.virtualAddress.isNull())))
            .sort((_, __) => _.virtualAddress.compare(__.virtualAddress));
        const searchInsert = (target) => {
            let left = 0;
            let right = methods.length - 1;
            while (left <= right) {
                const pivot = Math.floor((left + right) / 2);
                const comparison = methods[pivot].virtualAddress.compare(target);
                if (comparison == 0) {
                    return methods[pivot];
                }
                else if (comparison > 0) {
                    right = pivot - 1;
                }
                else {
                    left = pivot + 1;
                }
            }
            return methods[right];
        };
        const applier = () => (method, state, threadId) => {
            Interceptor.attach(method.virtualAddress, function () {
                if (this.threadId == threadId) {
                    const handles = globalThis.Thread.backtrace(this.context, mode);
                    handles.unshift(method.virtualAddress);
                    for (const handle of handles) {
                        if (handle.compare(Il2Cpp.module.base) > 0 && handle.compare(Il2Cpp.module.base.add(Il2Cpp.module.size)) < 0) {
                            const method = searchInsert(handle);
                            if (method) {
                                const offset = handle.sub(method.virtualAddress);
                                if (offset.compare(0xfff) < 0) {
                                    // prettier-ignore
                                    state.buffer.push(`\x1b[2m0x${method.relativeVirtualAddress.toString(16).padStart(8, "0")}\x1b[0m\x1b[2m+0x${offset.toString(16).padStart(3, `0`)}\x1b[0m ${method.class.type.name}::\x1b[1m${method.name}\x1b[0m`);
                                }
                            }
                        }
                    }
                    state.flush();
                }
            });
        };
        return new Il2Cpp.Tracer(applier());
    }
    Il2Cpp.backtrace = backtrace;
})(Il2Cpp || (Il2Cpp = {}));
var Il2Cpp;
(function (Il2Cpp) {
    class Array extends NativeStruct {
        /** Gets the Il2CppArray struct size, possibly equal to `Process.pointerSize * 4`. */
        static get headerSize() {
            return Il2Cpp.corlib.class("System.Array").instanceSize;
        }
        /** @internal Gets a pointer to the first element of the current array. */
        get elements() {
            // We previosly obtained an array whose content is known by calling
            // 'System.String::Split(NULL)' on a known string. However, that
            // method invocation somehow blows things up in Unity 2018.3.0f1.
            //
            // See https://github.com/vfsfitvnm/frida-il2cpp-bridge/pull/717
            const array = Il2Cpp.string("vfsfitvnm").object.method("ToCharArray", 0).invoke();
            // prettier-ignore
            const offset = Memory.scanSync(array.handle, 0xff, "76 00 66 00 73 00 66 00 69 00 74 00 76 00 6e 00 6d 00")[0]?.address?.sub(array.handle)
                ?? raise("couldn't find the elements offset in the native array struct");
            // prettier-ignore
            getter(Il2Cpp.Array.prototype, "elements", function () {
                return new Il2Cpp.Pointer(this.handle.add(offset), this.elementType);
            }, lazy);
            return this.elements;
        }
        /** Gets the size of the object encompassed by the current array. */
        get elementSize() {
            return this.elementType.class.arrayElementSize;
        }
        /** Gets the type of the object encompassed by the current array. */
        get elementType() {
            return this.object.class.type.class.baseType;
        }
        /** Gets the total number of elements in all the dimensions of the current array. */
        get length() {
            return Il2Cpp.exports.arrayGetLength(this);
        }
        /** Gets the encompassing object of the current array. */
        get object() {
            return new Il2Cpp.Object(this);
        }
        /** Gets the element at the specified index of the current array. */
        get(index) {
            if (index < 0 || index >= this.length) {
                raise(`cannot get element at index ${index} as the array length is ${this.length}`);
            }
            return this.elements.get(index);
        }
        /** Sets the element at the specified index of the current array. */
        set(index, value) {
            if (index < 0 || index >= this.length) {
                raise(`cannot set element at index ${index} as the array length is ${this.length}`);
            }
            this.elements.set(index, value);
        }
        /** */
        toString() {
            return this.isNull() ? "null" : `[${this.elements.read(this.length, 0)}]`;
        }
        /** Iterable. */
        *[Symbol.iterator]() {
            for (let i = 0; i < this.length; i++) {
                yield this.elements.get(i);
            }
        }
    }
    __decorate([
        lazy
    ], Array.prototype, "elementSize", null);
    __decorate([
        lazy
    ], Array.prototype, "elementType", null);
    __decorate([
        lazy
    ], Array.prototype, "length", null);
    __decorate([
        lazy
    ], Array.prototype, "object", null);
    __decorate([
        lazy
    ], Array, "headerSize", null);
    Il2Cpp.Array = Array;
    /** @internal */
    function array(klass, lengthOrElements) {
        const length = typeof lengthOrElements == "number" ? lengthOrElements : lengthOrElements.length;
        const array = new Il2Cpp.Array(Il2Cpp.exports.arrayNew(klass, length));
        if (globalThis.Array.isArray(lengthOrElements)) {
            array.elements.write(lengthOrElements);
        }
        return array;
    }
    Il2Cpp.array = array;
})(Il2Cpp || (Il2Cpp = {}));
var Il2Cpp;
(function (Il2Cpp) {
    let Assembly = class Assembly extends NativeStruct {
        /** Gets the image of this assembly. */
        get image() {
            if (Il2Cpp.exports.assemblyGetImage.isNull()) {
                // We need to get the System.Reflection.Module of the current assembly;
                // System.Reflection.Assembly::GetModulesInternal, for some reason,
                // throws a NullReferenceExceptionin Unity 5.3.8f1, so we must rely on
                // System.Type::get_Module instead.
                // Now we need to get any System.Type of this assembly.
                // We cannot use System.Reflection.Assembly::GetTypes because it may
                // return an empty array; hence we use System.Reflection.Assembly::GetType
                // to retrieve <Module>, a class/type that seems to be always present
                // (despite being excluded from System.Reflection.Assembly::GetTypes).
                const runtimeModule = this.object
                    .tryMethod("GetType", 1)
                    ?.invoke(Il2Cpp.string("<Module>"))
                    ?.asNullable()
                    ?.tryMethod("get_Module")
                    ?.invoke() ??
                    this.object.tryMethod("GetModules", 1)?.invoke(false)?.get(0) ??
                    raise(`couldn't find the runtime module object of assembly ${this.name}`);
                return new Il2Cpp.Image(runtimeModule.field("_impl").value);
            }
            return new Il2Cpp.Image(Il2Cpp.exports.assemblyGetImage(this));
        }
        /** Gets the name of this assembly. */
        get name() {
            return this.image.name.replace(".dll", "");
        }
        /** Gets the encompassing object of the current assembly. */
        get object() {
            for (const _ of Il2Cpp.domain.object.method("GetAssemblies", 1).invoke(false)) {
                if (_.field("_mono_assembly").value.equals(this)) {
                    return _;
                }
            }
            raise("couldn't find the object of the native assembly struct");
        }
    };
    __decorate([
        lazy
    ], Assembly.prototype, "name", null);
    __decorate([
        lazy
    ], Assembly.prototype, "object", null);
    Assembly = __decorate([
        recycle
    ], Assembly);
    Il2Cpp.Assembly = Assembly;
})(Il2Cpp || (Il2Cpp = {}));
var Il2Cpp;
(function (Il2Cpp) {
    let Class = class Class extends NativeStruct {
        /** Gets the actual size of the instance of the current class. */
        get actualInstanceSize() {
            const SystemString = Il2Cpp.corlib.class("System.String");
            // prettier-ignore
            const offset = SystemString.handle.offsetOf(_ => _.readInt() == SystemString.instanceSize - 2)
                ?? raise("couldn't find the actual instance size offset in the native class struct");
            // prettier-ignore
            getter(Il2Cpp.Class.prototype, "actualInstanceSize", function () {
                return this.handle.add(offset).readS32();
            }, lazy);
            return this.actualInstanceSize;
        }
        /** Gets the array class which encompass the current class. */
        get arrayClass() {
            return new Il2Cpp.Class(Il2Cpp.exports.classGetArrayClass(this, 1));
        }
        /** Gets the size of the object encompassed by the current array class. */
        get arrayElementSize() {
            return Il2Cpp.exports.classGetArrayElementSize(this);
        }
        /** Gets the name of the assembly in which the current class is defined. */
        get assemblyName() {
            return Il2Cpp.exports.classGetAssemblyName(this).readUtf8String().replace(".dll", "");
        }
        /** Gets the class that declares the current nested class. */
        get declaringClass() {
            return new Il2Cpp.Class(Il2Cpp.exports.classGetDeclaringType(this)).asNullable();
        }
        /** Gets the encompassed type of this array, reference, pointer or enum type. */
        get baseType() {
            return new Il2Cpp.Type(Il2Cpp.exports.classGetBaseType(this)).asNullable();
        }
        /** Gets the class of the object encompassed or referred to by the current array, pointer or reference class. */
        get elementClass() {
            return new Il2Cpp.Class(Il2Cpp.exports.classGetElementClass(this)).asNullable();
        }
        /** Gets the fields of the current class. */
        get fields() {
            return readNativeIterator(_ => Il2Cpp.exports.classGetFields(this, _)).map(_ => new Il2Cpp.Field(_));
        }
        /** Gets the flags of the current class. */
        get flags() {
            return Il2Cpp.exports.classGetFlags(this);
        }
        /** Gets the full name (namespace + name) of the current class. */
        get fullName() {
            return this.namespace ? `${this.namespace}.${this.name}` : this.name;
        }
        /** Gets the generic class of the current class if the current class is inflated. */
        get genericClass() {
            // We leverage two things here:
            // 1) inflated classes belong to the same assembly of the generic
            // class;
            // 2) inflated classes have the generic class name as their name,
            // e.g. type name is Foo<Bar>, but class name is Foo`1.
            const klass = this.image.tryClass(this.fullName)?.asNullable();
            return klass?.equals(this) ? null : klass ?? null;
        }
        /** Gets the generics parameters of this generic class. */
        get generics() {
            if (!this.isGeneric && !this.isInflated) {
                return [];
            }
            const types = this.type.object.method("GetGenericArguments").invoke();
            return globalThis.Array.from(types).map(_ => new Il2Cpp.Class(Il2Cpp.exports.classFromObject(_)));
        }
        /** Determines whether the GC has tracking references to the current class instances. */
        get hasReferences() {
            return !!Il2Cpp.exports.classHasReferences(this);
        }
        /** Determines whether ther current class has a valid static constructor. */
        get hasStaticConstructor() {
            const staticConstructor = this.tryMethod(".cctor");
            return staticConstructor != null && !staticConstructor.virtualAddress.isNull();
        }
        /** Gets the image in which the current class is defined. */
        get image() {
            return new Il2Cpp.Image(Il2Cpp.exports.classGetImage(this));
        }
        /** Gets the size of the instance of the current class. */
        get instanceSize() {
            return Il2Cpp.exports.classGetInstanceSize(this);
        }
        /** Determines whether the current class is abstract. */
        get isAbstract() {
            return !!Il2Cpp.exports.classIsAbstract(this);
        }
        /** Determines whether the current class is blittable. */
        get isBlittable() {
            return !!Il2Cpp.exports.classIsBlittable(this);
        }
        /** Determines whether the current class is an enumeration. */
        get isEnum() {
            return !!Il2Cpp.exports.classIsEnum(this);
        }
        /** Determines whether the current class is a generic one. */
        get isGeneric() {
            return !!Il2Cpp.exports.classIsGeneric(this);
        }
        /** Determines whether the current class is inflated. */
        get isInflated() {
            return !!Il2Cpp.exports.classIsInflated(this);
        }
        /** Determines whether the current class is an interface. */
        get isInterface() {
            return !!Il2Cpp.exports.classIsInterface(this);
        }
        /** Determines whether the current class is a struct. */
        get isStruct() {
            return this.isValueType && !this.isEnum;
        }
        /** Determines whether the current class is a value type. */
        get isValueType() {
            return !!Il2Cpp.exports.classIsValueType(this);
        }
        /** Gets the interfaces implemented or inherited by the current class. */
        get interfaces() {
            return readNativeIterator(_ => Il2Cpp.exports.classGetInterfaces(this, _)).map(_ => new Il2Cpp.Class(_));
        }
        /** Gets the methods implemented by the current class. */
        get methods() {
            return readNativeIterator(_ => Il2Cpp.exports.classGetMethods(this, _)).map(_ => new Il2Cpp.Method(_));
        }
        /** Gets the name of the current class. */
        get name() {
            return Il2Cpp.exports.classGetName(this).readUtf8String();
        }
        /** Gets the namespace of the current class. */
        get namespace() {
            return Il2Cpp.exports.classGetNamespace(this).readUtf8String() || undefined;
        }
        /** Gets the classes nested inside the current class. */
        get nestedClasses() {
            return readNativeIterator(_ => Il2Cpp.exports.classGetNestedClasses(this, _)).map(_ => new Il2Cpp.Class(_));
        }
        /** Gets the class from which the current class directly inherits. */
        get parent() {
            return new Il2Cpp.Class(Il2Cpp.exports.classGetParent(this)).asNullable();
        }
        /** Gets the pointer class of the current class. */
        get pointerClass() {
            return new Il2Cpp.Class(Il2Cpp.exports.classFromObject(this.type.object.method("MakePointerType").invoke()));
        }
        /** Gets the rank (number of dimensions) of the current array class. */
        get rank() {
            let rank = 0;
            const name = this.name;
            for (let i = this.name.length - 1; i > 0; i--) {
                const c = name[i];
                if (c == "]")
                    rank++;
                else if (c == "[" || rank == 0)
                    break;
                else if (c == ",")
                    rank++;
                else
                    break;
            }
            return rank;
        }
        /** Gets a pointer to the static fields of the current class. */
        get staticFieldsData() {
            return Il2Cpp.exports.classGetStaticFieldData(this);
        }
        /** Gets the size of the instance - as a value type - of the current class. */
        get valueTypeSize() {
            return Il2Cpp.exports.classGetValueTypeSize(this, NULL);
        }
        /** Gets the type of the current class. */
        get type() {
            return new Il2Cpp.Type(Il2Cpp.exports.classGetType(this));
        }
        /** Allocates a new object of the current class. */
        alloc() {
            return new Il2Cpp.Object(Il2Cpp.exports.objectNew(this));
        }
        /** Gets the field identified by the given name. */
        field(name) {
            return this.tryField(name) ?? raise(`couldn't find field ${name} in class ${this.type.name}`);
        }
        /** Gets the hierarchy of the current class. */
        *hierarchy(options) {
            let klass = options?.includeCurrent ?? true ? this : this.parent;
            while (klass) {
                yield klass;
                klass = klass.parent;
            }
        }
        /** Builds a generic instance of the current generic class. */
        inflate(...classes) {
            if (!this.isGeneric) {
                raise(`cannot inflate class ${this.type.name} as it has no generic parameters`);
            }
            if (this.generics.length != classes.length) {
                raise(`cannot inflate class ${this.type.name} as it needs ${this.generics.length} generic parameter(s), not ${classes.length}`);
            }
            const types = classes.map(_ => _.type.object);
            const typeArray = Il2Cpp.array(Il2Cpp.corlib.class("System.Type"), types);
            const inflatedType = this.type.object.method("MakeGenericType", 1).invoke(typeArray);
            return new Il2Cpp.Class(Il2Cpp.exports.classFromObject(inflatedType));
        }
        /** Calls the static constructor of the current class. */
        initialize() {
            Il2Cpp.exports.classInitialize(this);
            return this;
        }
        /** Determines whether an instance of `other` class can be assigned to a variable of the current type. */
        isAssignableFrom(other) {
            return !!Il2Cpp.exports.classIsAssignableFrom(this, other);
        }
        /** Determines whether the current class derives from `other` class. */
        isSubclassOf(other, checkInterfaces) {
            return !!Il2Cpp.exports.classIsSubclassOf(this, other, +checkInterfaces);
        }
        /** Gets the method identified by the given name and parameter count. */
        method(name, parameterCount = -1) {
            return this.tryMethod(name, parameterCount) ?? raise(`couldn't find method ${name} in class ${this.type.name}`);
        }
        /** Gets the nested class with the given name. */
        nested(name) {
            return this.tryNested(name) ?? raise(`couldn't find nested class ${name} in class ${this.type.name}`);
        }
        /** Allocates a new object of the current class and calls its default constructor. */
        new() {
            const object = this.alloc();
            const exceptionArray = Memory.alloc(Process.pointerSize);
            Il2Cpp.exports.objectInitialize(object, exceptionArray);
            const exception = exceptionArray.readPointer();
            if (!exception.isNull()) {
                raise(new Il2Cpp.Object(exception).toString());
            }
            return object;
        }
        /** Gets the field with the given name. */
        tryField(name) {
            return new Il2Cpp.Field(Il2Cpp.exports.classGetFieldFromName(this, Memory.allocUtf8String(name))).asNullable();
        }
        /** Gets the method with the given name and parameter count. */
        tryMethod(name, parameterCount = -1) {
            return new Il2Cpp.Method(Il2Cpp.exports.classGetMethodFromName(this, Memory.allocUtf8String(name), parameterCount)).asNullable();
        }
        /** Gets the nested class with the given name. */
        tryNested(name) {
            return this.nestedClasses.find(_ => _.name == name);
        }
        /** */
        toString() {
            const inherited = [this.parent].concat(this.interfaces);
            return `\
// ${this.assemblyName}
${this.isEnum ? `enum` : this.isStruct ? `struct` : this.isInterface ? `interface` : `class`} \
${this.type.name}\
${inherited ? ` : ${inherited.map(_ => _?.type.name).join(`, `)}` : ``}
{
    ${this.fields.join(`\n    `)}
    ${this.methods.join(`\n    `)}
}`;
        }
        /** Executes a callback for every defined class. */
        static enumerate(block) {
            const callback = new NativeCallback(_ => block(new Il2Cpp.Class(_)), "void", ["pointer", "pointer"]);
            return Il2Cpp.exports.classForEach(callback, NULL);
        }
    };
    __decorate([
        lazy
    ], Class.prototype, "arrayClass", null);
    __decorate([
        lazy
    ], Class.prototype, "arrayElementSize", null);
    __decorate([
        lazy
    ], Class.prototype, "assemblyName", null);
    __decorate([
        lazy
    ], Class.prototype, "declaringClass", null);
    __decorate([
        lazy
    ], Class.prototype, "baseType", null);
    __decorate([
        lazy
    ], Class.prototype, "elementClass", null);
    __decorate([
        lazy
    ], Class.prototype, "fields", null);
    __decorate([
        lazy
    ], Class.prototype, "flags", null);
    __decorate([
        lazy
    ], Class.prototype, "fullName", null);
    __decorate([
        lazy
    ], Class.prototype, "generics", null);
    __decorate([
        lazy
    ], Class.prototype, "hasReferences", null);
    __decorate([
        lazy
    ], Class.prototype, "hasStaticConstructor", null);
    __decorate([
        lazy
    ], Class.prototype, "image", null);
    __decorate([
        lazy
    ], Class.prototype, "instanceSize", null);
    __decorate([
        lazy
    ], Class.prototype, "isAbstract", null);
    __decorate([
        lazy
    ], Class.prototype, "isBlittable", null);
    __decorate([
        lazy
    ], Class.prototype, "isEnum", null);
    __decorate([
        lazy
    ], Class.prototype, "isGeneric", null);
    __decorate([
        lazy
    ], Class.prototype, "isInflated", null);
    __decorate([
        lazy
    ], Class.prototype, "isInterface", null);
    __decorate([
        lazy
    ], Class.prototype, "isValueType", null);
    __decorate([
        lazy
    ], Class.prototype, "interfaces", null);
    __decorate([
        lazy
    ], Class.prototype, "methods", null);
    __decorate([
        lazy
    ], Class.prototype, "name", null);
    __decorate([
        lazy
    ], Class.prototype, "namespace", null);
    __decorate([
        lazy
    ], Class.prototype, "nestedClasses", null);
    __decorate([
        lazy
    ], Class.prototype, "parent", null);
    __decorate([
        lazy
    ], Class.prototype, "pointerClass", null);
    __decorate([
        lazy
    ], Class.prototype, "rank", null);
    __decorate([
        lazy
    ], Class.prototype, "staticFieldsData", null);
    __decorate([
        lazy
    ], Class.prototype, "valueTypeSize", null);
    __decorate([
        lazy
    ], Class.prototype, "type", null);
    Class = __decorate([
        recycle
    ], Class);
    Il2Cpp.Class = Class;
})(Il2Cpp || (Il2Cpp = {}));
var Il2Cpp;
(function (Il2Cpp) {
    /** Creates a delegate object of the given delegate class. */
    function delegate(klass, block) {
        const SystemDelegate = Il2Cpp.corlib.class("System.Delegate");
        const SystemMulticastDelegate = Il2Cpp.corlib.class("System.MulticastDelegate");
        if (!SystemDelegate.isAssignableFrom(klass)) {
            raise(`cannot create a delegate for ${klass.type.name} as it's a non-delegate class`);
        }
        if (klass.equals(SystemDelegate) || klass.equals(SystemMulticastDelegate)) {
            raise(`cannot create a delegate for neither ${SystemDelegate.type.name} nor ${SystemMulticastDelegate.type.name}, use a subclass instead`);
        }
        const delegate = klass.alloc();
        const key = delegate.handle.toString();
        const Invoke = delegate.tryMethod("Invoke") ?? raise(`cannot create a delegate for ${klass.type.name}, there is no Invoke method`);
        delegate.method(".ctor").invoke(delegate, Invoke.handle);
        const callback = Invoke.wrap(block);
        delegate.field("method_ptr").value = callback;
        delegate.field("invoke_impl").value = callback;
        Il2Cpp._callbacksToKeepAlive[key] = callback;
        return delegate;
    }
    Il2Cpp.delegate = delegate;
    /** @internal Used to prevent eager garbage collection against NativeCallbacks. */
    Il2Cpp._callbacksToKeepAlive = {};
})(Il2Cpp || (Il2Cpp = {}));
var Il2Cpp;
(function (Il2Cpp) {
    let Domain = class Domain extends NativeStruct {
        /** Gets the assemblies that have been loaded into the execution context of the application domain. */
        get assemblies() {
            let handles = readNativeList(_ => Il2Cpp.exports.domainGetAssemblies(this, _));
            if (handles.length == 0) {
                const assemblyObjects = this.object.method("GetAssemblies").overload().invoke();
                handles = globalThis.Array.from(assemblyObjects).map(_ => _.field("_mono_assembly").value);
            }
            return handles.map(_ => new Il2Cpp.Assembly(_));
        }
        /** Gets the encompassing object of the application domain. */
        get object() {
            return Il2Cpp.corlib.class("System.AppDomain").method("get_CurrentDomain").invoke();
        }
        /** Opens and loads the assembly with the given name. */
        assembly(name) {
            return this.tryAssembly(name) ?? raise(`couldn't find assembly ${name}`);
        }
        /** Attached a new thread to the application domain. */
        attach() {
            return new Il2Cpp.Thread(Il2Cpp.exports.threadAttach(this));
        }
        /** Opens and loads the assembly with the given name. */
        tryAssembly(name) {
            return new Il2Cpp.Assembly(Il2Cpp.exports.domainGetAssemblyFromName(this, Memory.allocUtf8String(name))).asNullable();
        }
    };
    __decorate([
        lazy
    ], Domain.prototype, "assemblies", null);
    __decorate([
        lazy
    ], Domain.prototype, "object", null);
    Domain = __decorate([
        recycle
    ], Domain);
    Il2Cpp.Domain = Domain;
    // prettier-ignore
    getter(Il2Cpp, "domain", () => {
        return new Il2Cpp.Domain(Il2Cpp.exports.domainGet());
    }, lazy);
})(Il2Cpp || (Il2Cpp = {}));
var Il2Cpp;
(function (Il2Cpp) {
    class Field extends NativeStruct {
        /** Gets the class in which this field is defined. */
        get class() {
            return new Il2Cpp.Class(Il2Cpp.exports.fieldGetClass(this));
        }
        /** Gets the flags of the current field. */
        get flags() {
            return Il2Cpp.exports.fieldGetFlags(this);
        }
        /** Determines whether this field value is known at compile time. */
        get isLiteral() {
            return (this.flags & 64 /* Il2Cpp.Field.Attributes.Literal */) != 0;
        }
        /** Determines whether this field is static. */
        get isStatic() {
            return (this.flags & 16 /* Il2Cpp.Field.Attributes.Static */) != 0;
        }
        /** Determines whether this field is thread static. */
        get isThreadStatic() {
            const offset = Il2Cpp.corlib.class("System.AppDomain").field("type_resolve_in_progress").offset;
            // prettier-ignore
            getter(Il2Cpp.Field.prototype, "isThreadStatic", function () {
                return this.offset == offset;
            }, lazy);
            return this.isThreadStatic;
        }
        /** Gets the access modifier of this field. */
        get modifier() {
            switch (this.flags & 7 /* Il2Cpp.Field.Attributes.FieldAccessMask */) {
                case 1 /* Il2Cpp.Field.Attributes.Private */:
                    return "private";
                case 2 /* Il2Cpp.Field.Attributes.FamilyAndAssembly */:
                    return "private protected";
                case 3 /* Il2Cpp.Field.Attributes.Assembly */:
                    return "internal";
                case 4 /* Il2Cpp.Field.Attributes.Family */:
                    return "protected";
                case 5 /* Il2Cpp.Field.Attributes.FamilyOrAssembly */:
                    return "protected internal";
                case 6 /* Il2Cpp.Field.Attributes.Public */:
                    return "public";
            }
        }
        /** Gets the name of this field. */
        get name() {
            return Il2Cpp.exports.fieldGetName(this).readUtf8String();
        }
        /** Gets the offset of this field, calculated as the difference with its owner virtual address. */
        get offset() {
            return Il2Cpp.exports.fieldGetOffset(this);
        }
        /** Gets the type of this field. */
        get type() {
            return new Il2Cpp.Type(Il2Cpp.exports.fieldGetType(this));
        }
        /** Gets the value of this field. */
        get value() {
            if (!this.isStatic) {
                raise(`cannot access instance field ${this.class.type.name}::${this.name} from a class, use an object instead`);
            }
            const handle = Memory.alloc(Process.pointerSize);
            Il2Cpp.exports.fieldGetStaticValue(this.handle, handle);
            return Il2Cpp.read(handle, this.type);
        }
        /** Sets the value of this field. Thread static or literal values cannot be altered yet. */
        set value(value) {
            if (!this.isStatic) {
                raise(`cannot access instance field ${this.class.type.name}::${this.name} from a class, use an object instead`);
            }
            if (this.isThreadStatic || this.isLiteral) {
                raise(`cannot write the value of field ${this.name} as it's thread static or literal`);
            }
            const handle = 
            // pointer-like values should be passed as-is, but boxed
            // value types (primitives included) must be unboxed first
            value instanceof Il2Cpp.Object && this.type.class.isValueType
                ? value.unbox()
                : value instanceof NativeStruct
                    ? value.handle
                    : value instanceof NativePointer
                        ? value
                        : Il2Cpp.write(Memory.alloc(this.type.class.valueTypeSize), value, this.type);
            Il2Cpp.exports.fieldSetStaticValue(this.handle, handle);
        }
        /** */
        toString() {
            return `\
${this.isThreadStatic ? `[ThreadStatic] ` : ``}\
${this.isStatic ? `static ` : ``}\
${this.type.name} \
${this.name}\
${this.isLiteral ? ` = ${this.type.class.isEnum ? Il2Cpp.read(this.value.handle, this.type.class.baseType) : this.value}` : ``};\
${this.isThreadStatic || this.isLiteral ? `` : ` // 0x${this.offset.toString(16)}`}`;
        }
        /**
         * @internal
         * Binds the current field to a {@link Il2Cpp.Object} or a
         * {@link Il2Cpp.ValueType} (also known as *instances*), so that it is
         * possible to retrieve its value - see {@link Il2Cpp.Field.value} for
         * details. \
         * Binding a static field is forbidden.
         */
        bind(instance) {
            if (this.isStatic) {
                raise(`cannot bind static field ${this.class.type.name}::${this.name} to an instance`);
            }
            const offset = this.offset - (instance instanceof Il2Cpp.ValueType ? Il2Cpp.Object.headerSize : 0);
            return new Proxy(this, {
                get(target, property) {
                    if (property == "value") {
                        return Il2Cpp.read(instance.handle.add(offset), target.type);
                    }
                    return Reflect.get(target, property);
                },
                set(target, property, value) {
                    if (property == "value") {
                        Il2Cpp.write(instance.handle.add(offset), value, target.type);
                        return true;
                    }
                    return Reflect.set(target, property, value);
                }
            });
        }
    }
    __decorate([
        lazy
    ], Field.prototype, "class", null);
    __decorate([
        lazy
    ], Field.prototype, "flags", null);
    __decorate([
        lazy
    ], Field.prototype, "isLiteral", null);
    __decorate([
        lazy
    ], Field.prototype, "isStatic", null);
    __decorate([
        lazy
    ], Field.prototype, "isThreadStatic", null);
    __decorate([
        lazy
    ], Field.prototype, "modifier", null);
    __decorate([
        lazy
    ], Field.prototype, "name", null);
    __decorate([
        lazy
    ], Field.prototype, "offset", null);
    __decorate([
        lazy
    ], Field.prototype, "type", null);
    Il2Cpp.Field = Field;
})(Il2Cpp || (Il2Cpp = {}));
var Il2Cpp;
(function (Il2Cpp) {
    class GCHandle {
        handle;
        /** @internal */
        constructor(handle) {
            this.handle = handle;
        }
        /** Gets the object associated to this handle. */
        get target() {
            return new Il2Cpp.Object(Il2Cpp.exports.gcHandleGetTarget(this.handle)).asNullable();
        }
        /** Frees this handle. */
        free() {
            return Il2Cpp.exports.gcHandleFree(this.handle);
        }
    }
    Il2Cpp.GCHandle = GCHandle;
})(Il2Cpp || (Il2Cpp = {}));
var Il2Cpp;
(function (Il2Cpp) {
    let Image = class Image extends NativeStruct {
        /** Gets the assembly in which the current image is defined. */
        get assembly() {
            return new Il2Cpp.Assembly(Il2Cpp.exports.imageGetAssembly(this));
        }
        /** Gets the amount of classes defined in this image. */
        get classCount() {
            if (Il2Cpp.exports.imageGetClassCount.isNull()) {
                return this.classes.length;
            }
            else {
                return Il2Cpp.exports.imageGetClassCount(this);
            }
        }
        /** Gets the classes defined in this image. */
        get classes() {
            if (Il2Cpp.exports.imageGetClass.isNull()) {
                const types = this.assembly.object.method("GetTypes").invoke(false);
                // In Unity 5.3.8f1, getting System.Reflection.Emit.OpCodes type name
                // without iterating all the classes first somehow blows things up at
                // app startup, hence the `Array.from`.
                const classes = globalThis.Array.from(types, _ => new Il2Cpp.Class(Il2Cpp.exports.classFromObject(_)));
                // <Module> class does not always exist
                // https://github.com/vfsfitvnm/frida-il2cpp-bridge/issues/627
                const Module = this.tryClass("<Module>");
                if (Module) {
                    classes.unshift(Module);
                }
                return classes;
            }
            else {
                return globalThis.Array.from(globalThis.Array(this.classCount), (_, i) => new Il2Cpp.Class(Il2Cpp.exports.imageGetClass(this, i)));
            }
        }
        /** Gets the name of this image. */
        get name() {
            return Il2Cpp.exports.imageGetName(this).readUtf8String();
        }
        /** Gets the class with the specified name defined in this image. */
        class(name) {
            return this.tryClass(name) ?? raise(`couldn't find class ${name} in assembly ${this.name}`);
        }
        /** Gets the class with the specified name defined in this image. */
        tryClass(name) {
            const dotIndex = name.lastIndexOf(".");
            const classNamespace = Memory.allocUtf8String(dotIndex == -1 ? "" : name.slice(0, dotIndex));
            const className = Memory.allocUtf8String(name.slice(dotIndex + 1));
            return new Il2Cpp.Class(Il2Cpp.exports.classFromName(this, classNamespace, className)).asNullable();
        }
    };
    __decorate([
        lazy
    ], Image.prototype, "assembly", null);
    __decorate([
        lazy
    ], Image.prototype, "classCount", null);
    __decorate([
        lazy
    ], Image.prototype, "classes", null);
    __decorate([
        lazy
    ], Image.prototype, "name", null);
    Image = __decorate([
        recycle
    ], Image);
    Il2Cpp.Image = Image;
    // prettier-ignore
    getter(Il2Cpp, "corlib", () => {
        return new Il2Cpp.Image(Il2Cpp.exports.getCorlib());
    }, lazy);
})(Il2Cpp || (Il2Cpp = {}));
var Il2Cpp;
(function (Il2Cpp) {
    class MemorySnapshot extends NativeStruct {
        /** Captures a memory snapshot. */
        static capture() {
            return new Il2Cpp.MemorySnapshot();
        }
        /** Creates a memory snapshot with the given handle. */
        constructor(handle = Il2Cpp.exports.memorySnapshotCapture()) {
            super(handle);
        }
        /** Gets any initialized class. */
        get classes() {
            return readNativeIterator(_ => Il2Cpp.exports.memorySnapshotGetClasses(this, _)).map(_ => new Il2Cpp.Class(_));
        }
        /** Gets the objects tracked by this memory snapshot. */
        get objects() {
            // prettier-ignore
            return readNativeList(_ => Il2Cpp.exports.memorySnapshotGetObjects(this, _)).filter(_ => !_.isNull()).map(_ => new Il2Cpp.Object(_));
        }
        /** Frees this memory snapshot. */
        free() {
            Il2Cpp.exports.memorySnapshotFree(this);
        }
    }
    __decorate([
        lazy
    ], MemorySnapshot.prototype, "classes", null);
    __decorate([
        lazy
    ], MemorySnapshot.prototype, "objects", null);
    Il2Cpp.MemorySnapshot = MemorySnapshot;
    /** */
    function memorySnapshot(block) {
        const memorySnapshot = Il2Cpp.MemorySnapshot.capture();
        const result = block(memorySnapshot);
        memorySnapshot.free();
        return result;
    }
    Il2Cpp.memorySnapshot = memorySnapshot;
})(Il2Cpp || (Il2Cpp = {}));
var Il2Cpp;
(function (Il2Cpp) {
    class Method extends NativeStruct {
        /** Gets the class in which this method is defined. */
        get class() {
            return new Il2Cpp.Class(Il2Cpp.exports.methodGetClass(this));
        }
        /** Gets the flags of the current method. */
        get flags() {
            return Il2Cpp.exports.methodGetFlags(this, NULL);
        }
        /** Gets the implementation flags of the current method. */
        get implementationFlags() {
            const implementationFlagsPointer = Memory.alloc(Process.pointerSize);
            Il2Cpp.exports.methodGetFlags(this, implementationFlagsPointer);
            return implementationFlagsPointer.readU32();
        }
        /** */
        get fridaSignature() {
            const types = [];
            for (const parameter of this.parameters) {
                types.push(parameter.type.fridaAlias);
            }
            if (this.nativeSignatureHasInstanceSlot) {
                types.unshift("pointer");
            }
            if (this.isInflated) {
                types.push("pointer");
            }
            return types;
        }
        /** Gets the generic parameters of this generic method. */
        get generics() {
            if (!this.isGeneric) {
                return [];
            }
            const types = this.object.method("GetGenericArguments").invoke();
            return globalThis.Array.from(types).map(_ => new Il2Cpp.Class(Il2Cpp.exports.classFromObject(_)));
        }
        /** Determines whether this method is external. */
        get isExternal() {
            return (this.implementationFlags & 4096 /* Il2Cpp.Method.ImplementationAttribute.InternalCall */) != 0;
        }
        /** Determines whether this method is generic. */
        get isGeneric() {
            return !!Il2Cpp.exports.methodIsGeneric(this);
        }
        /** Determines whether this method is inflated (generic with a concrete type parameter). */
        get isInflated() {
            return !!Il2Cpp.exports.methodIsInflated(this);
        }
        /** Determines whether this method is static. */
        get isStatic() {
            return !Il2Cpp.exports.methodIsInstance(this);
        }
        /** Determines whether this method is synchronized. */
        get isSynchronized() {
            return (this.implementationFlags & 32 /* Il2Cpp.Method.ImplementationAttribute.Synchronized */) != 0;
        }
        /** Gets the access modifier of this method. */
        get modifier() {
            switch (this.flags & 7 /* Il2Cpp.Method.Attributes.MemberAccessMask */) {
                case 1 /* Il2Cpp.Method.Attributes.Private */:
                    return "private";
                case 2 /* Il2Cpp.Method.Attributes.FamilyAndAssembly */:
                    return "private protected";
                case 3 /* Il2Cpp.Method.Attributes.Assembly */:
                    return "internal";
                case 4 /* Il2Cpp.Method.Attributes.Family */:
                    return "protected";
                case 5 /* Il2Cpp.Method.Attributes.FamilyOrAssembly */:
                    return "protected internal";
                case 6 /* Il2Cpp.Method.Attributes.Public */:
                    return "public";
            }
        }
        /** Gets the name of this method. */
        get name() {
            return Il2Cpp.exports.methodGetName(this).readUtf8String();
        }
        /** @internal */
        get nativeFunction() {
            return new NativeFunction(this.virtualAddress, this.returnType.fridaAlias, this.fridaSignature);
        }
        /** @internal */
        get nativeSignatureHasInstanceSlot() {
            return !this.isStatic || staticMethodsRequireInstanceParam();
        }
        /** Gets the encompassing object of the current method. */
        get object() {
            return new Il2Cpp.Object(Il2Cpp.exports.methodGetObject(this, NULL));
        }
        /** Gets the amount of parameters of this method. */
        get parameterCount() {
            return Il2Cpp.exports.methodGetParameterCount(this);
        }
        /** Gets the parameters of this method. */
        get parameters() {
            return globalThis.Array.from(globalThis.Array(this.parameterCount), (_, i) => {
                const parameterName = Il2Cpp.exports.methodGetParameterName(this, i).readUtf8String();
                const parameterType = Il2Cpp.exports.methodGetParameterType(this, i);
                return new Il2Cpp.Parameter(parameterName, i, new Il2Cpp.Type(parameterType));
            });
        }
        /** Gets the relative virtual address (RVA) of this method. */
        get relativeVirtualAddress() {
            return this.virtualAddress.sub(Il2Cpp.module.base);
        }
        /** Gets the return type of this method. */
        get returnType() {
            return new Il2Cpp.Type(Il2Cpp.exports.methodGetReturnType(this));
        }
        /** Gets the virtual address (VA) of this method. */
        get virtualAddress() {
            const offset = virtualAddressOffset();
            // prettier-ignore
            getter(Il2Cpp.Method.prototype, "virtualAddress", function () {
                return this.handle.add(offset).readPointer();
            }, lazy);
            // In Unity 2017.4.40f1 (don't know about others),
            // `Il2Cpp.Class::initialize` somehow triggers a nasty bug during
            // early instrumentation, so that we aren't able to obtain the
            // offset to get the virtual address of a method when the script
            // is reloaded. A workaround consists in manually re-invoking the
            // static constructor.
            Il2Cpp.corlib.class("System.Reflection.Module").method(".cctor").invoke();
            return this.virtualAddress;
        }
        /** Replaces the body of this method. */
        set implementation(block) {
            try {
                Interceptor.replace(this.virtualAddress, this.wrap(block));
            }
            catch (e) {
                switch (e.message) {
                    case "access violation accessing 0x0":
                        raise(`couldn't set implementation for method ${this.name} as it has a NULL virtual address`);
                    case /unable to intercept function at \w+; please file a bug/.exec(e.message)?.input:
                        warn(`couldn't set implementation for method ${this.name} as it may be a thunk`);
                        break;
                    case "already replaced this function":
                        warn(`couldn't set implementation for method ${this.name} as it has already been replaced by a thunk`);
                        break;
                    default:
                        throw e;
                }
            }
        }
        /** Creates a generic instance of the current generic method. */
        inflate(...classes) {
            if (!this.isGeneric || this.generics.length != classes.length) {
                for (const method of this.overloads()) {
                    if (method.isGeneric && method.generics.length == classes.length) {
                        return method.inflate(...classes);
                    }
                }
                raise(`could not find inflatable signature of method ${this.name} with ${classes.length} generic parameter(s)`);
            }
            const types = classes.map(_ => _.type.object);
            const typeArray = Il2Cpp.array(Il2Cpp.corlib.class("System.Type"), types);
            const inflatedMethodObject = this.object.method("MakeGenericMethod", 1).invoke(typeArray);
            return new Il2Cpp.Method(inflatedMethodObject.field("mhandle").value);
        }
        /** Invokes this method. */
        invoke(...parameters) {
            if (!this.isStatic) {
                raise(`cannot invoke non-static method ${this.name} as it must be invoked throught a Il2Cpp.Object, not a Il2Cpp.Class`);
            }
            return this.invokeRaw(NULL, ...parameters);
        }
        /** @internal */
        invokeRaw(instance, ...parameters) {
            const allocatedParameters = parameters.map(Il2Cpp.toFridaValue);
            if (this.nativeSignatureHasInstanceSlot) {
                allocatedParameters.unshift(instance);
            }
            if (this.isInflated) {
                allocatedParameters.push(this.handle);
            }
            try {
                const returnValue = this.nativeFunction(...allocatedParameters);
                return Il2Cpp.fromFridaValue(returnValue, this.returnType);
            }
            catch (e) {
                if (e == null) {
                    raise("an unexpected native invocation exception occurred, this is due to parameter types mismatch");
                }
                switch (e.message) {
                    case "bad argument count":
                        raise(`couldn't invoke method ${this.name} as it needs ${this.parameterCount} parameter(s), not ${parameters.length}`);
                    case "expected a pointer":
                    case "expected number":
                    case "expected array with fields":
                        raise(`couldn't invoke method ${this.name} using incorrect parameter types`);
                }
                throw e;
            }
        }
        /** Gets the overloaded method with the given parameter types. */
        overload(...typeNamesOrClasses) {
            const method = this.tryOverload(...typeNamesOrClasses);
            return (method ?? raise(`couldn't find overloaded method ${this.name}(${typeNamesOrClasses.map(_ => (_ instanceof Il2Cpp.Class ? _.type.name : _))})`));
        }
        /** @internal */
        *overloads() {
            for (const klass of this.class.hierarchy()) {
                for (const method of klass.methods) {
                    if (this.name == method.name) {
                        yield method;
                    }
                }
            }
        }
        /** Gets the parameter with the given name. */
        parameter(name) {
            return this.tryParameter(name) ?? raise(`couldn't find parameter ${name} in method ${this.name}`);
        }
        /** Restore the original method implementation. */
        revert() {
            Interceptor.revert(this.virtualAddress);
            Interceptor.flush();
        }
        /** Gets the overloaded method with the given parameter types. */
        tryOverload(...typeNamesOrClasses) {
            const minScore = typeNamesOrClasses.length * 1;
            const maxScore = typeNamesOrClasses.length * 2;
            let candidate = undefined;
            loop: for (const method of this.overloads()) {
                if (method.parameterCount != typeNamesOrClasses.length)
                    continue;
                let score = 0;
                let i = 0;
                for (const parameter of method.parameters) {
                    const desiredTypeNameOrClass = typeNamesOrClasses[i];
                    if (desiredTypeNameOrClass instanceof Il2Cpp.Class) {
                        if (parameter.type.is(desiredTypeNameOrClass.type)) {
                            score += 2;
                        }
                        else if (parameter.type.class.isAssignableFrom(desiredTypeNameOrClass)) {
                            score += 1;
                        }
                        else {
                            continue loop;
                        }
                    }
                    else if (parameter.type.name == desiredTypeNameOrClass) {
                        score += 2;
                    }
                    else {
                        continue loop;
                    }
                    i++;
                }
                if (score < minScore) {
                    continue;
                }
                else if (score == maxScore) {
                    return method;
                }
                else if (candidate == undefined || score > candidate[0]) {
                    candidate = [score, method];
                }
                else if (score == candidate[0]) {
                    // ```cs
                    // class Parent {}
                    // class Child0 extends Parent {}
                    // class Child1 extends Parent {}
                    // class Child11 extends Child1 {}
                    //
                    // class Methods {
                    //   void Foo(obj: Parent) {}
                    //   void Foo(obj: Child1) {}
                    //}
                    // ```
                    // in this scenario, Foo(Parent) and Foo(Child1) have
                    // the same score when looking for Foo(Child11) -
                    // we must compare the two candidates to determine the
                    // one that is "closer" to Foo(Child11)
                    let i = 0;
                    for (const parameter of candidate[1].parameters) {
                        // in this case, Foo(Parent) is the candidate
                        // overload: let's compare the parameter types - if
                        // any of the candidate ones is a parent, then the
                        // candidate method is not the closest overload
                        if (parameter.type.class.isAssignableFrom(method.parameters[i].type.class)) {
                            candidate = [score, method];
                            continue loop;
                        }
                        i++;
                    }
                }
            }
            return candidate?.[1];
        }
        /** Gets the parameter with the given name. */
        tryParameter(name) {
            return this.parameters.find(_ => _.name == name);
        }
        /** */
        toString() {
            return `\
${this.isStatic ? `static ` : ``}\
${this.returnType.name} \
${this.name}\
${this.generics.length > 0 ? `<${this.generics.map(_ => _.type.name).join(",")}>` : ""}\
(${this.parameters.join(`, `)});\
${this.virtualAddress.isNull() ? `` : ` // 0x${this.relativeVirtualAddress.toString(16).padStart(8, `0`)}`}`;
        }
        /**
         * @internal
         * Binds the current method to a {@link Il2Cpp.Object} or a
         * {@link Il2Cpp.ValueType} (also known as *instances*), so that it is
         * possible to invoke it - see {@link Il2Cpp.Method.invoke} for
         * details. \
         * Binding a static method is forbidden.
         */
        bind(instance) {
            if (this.isStatic) {
                raise(`cannot bind static method ${this.class.type.name}::${this.name} to an instance`);
            }
            return new Proxy(this, {
                get(target, property, receiver) {
                    switch (property) {
                        case "invoke":
                            // In Unity 5.3.5f1 and >= 2021.2.0f1, value types
                            // methods may assume their `this` parameter is a
                            // pointer to raw data (that is how value types are
                            // layed out in memory) instead of a pointer to an
                            // object (that is object header + raw data).
                            // In any case, they also don't use whatever there
                            // is in the object header, so we can safely "skip"
                            // the object header by adding the object header
                            // size to the object (a boxed value type) handle.
                            const handle = instance instanceof Il2Cpp.ValueType
                                ? target.class.isValueType
                                    ? instance.handle.sub(structMethodsRequireObjectInstances() ? Il2Cpp.Object.headerSize : 0)
                                    : raise(`cannot invoke method ${target.class.type.name}::${target.name} against a value type, you must box it first`)
                                : target.class.isValueType
                                    ? instance.handle.add(structMethodsRequireObjectInstances() ? 0 : Il2Cpp.Object.headerSize)
                                    : instance.handle;
                            return target.invokeRaw.bind(target, handle);
                        case "overloads":
                            return function* () {
                                for (const method of target[property]()) {
                                    if (!method.isStatic) {
                                        yield method;
                                    }
                                }
                            };
                        case "inflate":
                        case "overload":
                        case "tryOverload":
                            const member = Reflect.get(target, property).bind(receiver);
                            return function (...args) {
                                return member(...args)?.bind(instance);
                            };
                    }
                    return Reflect.get(target, property);
                }
            });
        }
        /** @internal */
        wrap(block) {
            const parameterStartIndex = +this.nativeSignatureHasInstanceSlot;
            return new NativeCallback((...args) => {
                const thisObject = this.isStatic
                    ? this.class
                    : this.class.isValueType
                        ? new Il2Cpp.ValueType(args[0].add(structMethodsRequireObjectInstances() ? Il2Cpp.Object.headerSize : 0), this.class.type)
                        : new Il2Cpp.Object(args[0]);
                const parameters = this.parameters.map((_, i) => Il2Cpp.fromFridaValue(args[i + parameterStartIndex], _.type));
                const result = block.call(thisObject, ...parameters);
                return Il2Cpp.toFridaValue(result);
            }, this.returnType.fridaAlias, this.fridaSignature);
        }
        /**
         * Attempts to find a {@link Il2Cpp.Method} given its virtual address, that is, the native
         * function's first instruction address.
         *
         * Please note that different generic methods (or methods belonging to generic classes) may
         * share the same virtual address due to IL2CPP generic sharing: as a consequence, an
         * unexpected `Il2Cpp.Method` might be returned. However, such shared virtual addresses are
         * not actually invocable, so any address taken from runtime execution (e.g. from tracing)
         * is not affected.
         *
         * To resolve a method from any address within the native function body, use
         * {@link Il2Cpp.Method.fromAnyAddress}.
         * ```ts
         * const virtualAddress: NativePointer = ...;
         * Il2Cpp.Method.fromVirtualAddress(virtualAddress);
         * ```
         */
        static fromVirtualAddress(virtualAddress) {
            return this.tryFromVirtualAddress(virtualAddress) ?? raise(`couldn't find method at virtual address ${virtualAddress}`);
        }
        /**
         * Just like {@link Il2Cpp.Method.fromVirtualAddress}, but returns `undefined` if no method
         * is found.
         * ```ts
         * const virtualAddress: NativePointer = ...;
         * Il2Cpp.Method.tryFromVirtualAddress(virtualAddress);
         * ```
         */
        static tryFromVirtualAddress(virtualAddress) {
            if (virtualAddress.isNull()) {
                raise("method virtual address cannot be null");
            }
            const rangeProvider = function* () {
                yield* rangesHavingMethodDefinitionsCache.values();
                yield* Process.enumerateRanges("rw-").filter(_ => _.file == undefined);
            };
            for (const range of rangeProvider()) {
                let matches;
                try {
                    // TODO: replace with Memory.findPointers once it's stable
                    matches = Memory.scanSync(range.base, range.size, virtualAddress.toMatchPattern());
                }
                catch (_) {
                    continue;
                }
                // method definitions (`MethodInfo` aka `Il2Cpp.Method`) hold their native function
                // virtual address two times at most (methodPointer and virtualMethodPointer):
                // ```cpp
                // typedef struct MethodInfo
                // {
                //     Il2CppMethodPointer methodPointer;
                //     Il2CppMethodPointer virtualMethodPointer;
                //     InvokerMethod invoker_method;
                //     const char* name;
                //     Il2CppClass *klass;
                // ...
                // ```
                // if the number of matches is not 2, it means that the given virtual address
                // belongs to generic sharing
                for (const { address } of matches) {
                    const method = new Il2Cpp.Method(address.sub(virtualAddressOffset()));
                    try {
                        // make sure this is an actual struct
                        if (method.name == null) {
                            continue;
                        }
                    }
                    catch (_) {
                        continue;
                    }
                    // update cache in case of new or resized range
                    const currentRange = rangesHavingMethodDefinitionsCache.get(range.base.toInt32());
                    if (currentRange == undefined || currentRange.size != range.size) {
                        rangesHavingMethodDefinitionsCache.set(range.base.toInt32(), range);
                    }
                    return method;
                }
            }
        }
        /**
         * Attempts to find a {@link Il2Cpp.Method} given its relative virtual address, that is,
         * the native function's first instruction offset from the IL2CPP module base.
         * ```ts
         * Il2Cpp.Method.fromRelativeVirtualAddress("0x004ac1e");
         * ```
         */
        static fromRelativeVirtualAddress(relativeVirtualAddress) {
            return (this.tryFromRelativeVirtualAddress(relativeVirtualAddress) ?? raise(`couldn't find method with RVA 0x${relativeVirtualAddress.toString(16)}`));
        }
        /**
         * Just like {@link Il2Cpp.Method.fromRelativeVirtualAddress}, but returns `undefined`
         * if no method is found.
         * ```ts
         * Il2Cpp.Method.tryFromVirtualAddress("0x004ac1e");
         * ```
         */
        static tryFromRelativeVirtualAddress(relativeVirtualAddress) {
            return this.tryFromVirtualAddress(Il2Cpp.module.base.add(ptr(relativeVirtualAddress)));
        }
        /**
         * Attempts to find the {@link Il2Cpp.Method} whose native function contains the given
         * address.
         * Unlike {@link Il2Cpp.Method.fromVirtualAddress}, this accepts any address within the
         * native function body, not only its first instruction address.
         *
         * This combines {@link Process.findFunctionRange} and
         * {@link Il2Cpp.Method.fromVirtualAddress}.
         * ```ts
         * const address: NativePointer = ...;
         * Il2Cpp.Method.fromAnyAddress(address);
         * ```
         */
        static fromAnyAddress(address) {
            return this.tryFromAnyAddress(address) ?? raise(`couldn't find method containing address ${address}`);
        }
        /**
         * Just like {@link Il2Cpp.Method.fromAnyAddress}, but returns `undefined` if no method
         * is found.
         * ```ts
         * const address: NativePointer = ...;
         * Il2Cpp.Method.tryFromAnyAddress(address);
         * ```
         */
        static tryFromAnyAddress(address) {
            const range = Process.findFunctionRange(address);
            return range == null ? undefined : this.tryFromVirtualAddress(range.base);
        }
    }
    __decorate([
        lazy
    ], Method.prototype, "class", null);
    __decorate([
        lazy
    ], Method.prototype, "flags", null);
    __decorate([
        lazy
    ], Method.prototype, "implementationFlags", null);
    __decorate([
        lazy
    ], Method.prototype, "fridaSignature", null);
    __decorate([
        lazy
    ], Method.prototype, "generics", null);
    __decorate([
        lazy
    ], Method.prototype, "isExternal", null);
    __decorate([
        lazy
    ], Method.prototype, "isGeneric", null);
    __decorate([
        lazy
    ], Method.prototype, "isInflated", null);
    __decorate([
        lazy
    ], Method.prototype, "isStatic", null);
    __decorate([
        lazy
    ], Method.prototype, "isSynchronized", null);
    __decorate([
        lazy
    ], Method.prototype, "modifier", null);
    __decorate([
        lazy
    ], Method.prototype, "name", null);
    __decorate([
        lazy
    ], Method.prototype, "nativeFunction", null);
    __decorate([
        lazy
    ], Method.prototype, "object", null);
    __decorate([
        lazy
    ], Method.prototype, "parameterCount", null);
    __decorate([
        lazy
    ], Method.prototype, "parameters", null);
    __decorate([
        lazy
    ], Method.prototype, "relativeVirtualAddress", null);
    __decorate([
        lazy
    ], Method.prototype, "returnType", null);
    Il2Cpp.Method = Method;
    // in Unity < 2018.3.0, there is no difference between static and instance method native
    // signatures: both have "this" as first parameter - of course, static methods "this" parameter
    // can be NULL
    //
    // this runtime check avoids depending on the Unity version: retrieving it can either fail or
    // can depend on static methods invocations (causing a mutual dependency that leads to stack
    // overflow)
    let staticMethodsRequireInstanceParam = () => {
        const SystemObject = Il2Cpp.corlib.class("System.Object");
        // static System.Boolean Equals(System.Object objA, System.Object objB);
        const Equals = new NativeFunction(SystemObject.method("Equals", 2).virtualAddress, "bool", ["pointer", "pointer"]);
        const sentinel = SystemObject.new();
        // if static methods require "this", the following equality check is false: the second
        // object to compare with would be the third argument, which we are not passing
        const equality = Equals(sentinel, sentinel);
        const result = !equality;
        return (staticMethodsRequireInstanceParam = () => result)();
    };
    let structMethodsRequireObjectInstances = () => {
        const object = Il2Cpp.corlib.class("System.Int64").alloc();
        object.field("m_value").value = 0xdeadbeef;
        // Here we check where the sentinel value is
        // if it's not where it is supposed to be, it means struct methods
        // assume they are receiving value types (that is a pointer to raw data)
        // hence, we must "skip" the object header when invoking such methods.
        const result = object.method("Equals", 1).overload(object.class).invokeRaw(object, 0xdeadbeef);
        return (structMethodsRequireObjectInstances = () => result)();
    };
    let virtualAddressOffset = () => {
        const FilterTypeName = Il2Cpp.corlib.class("System.Reflection.Module").initialize().field("FilterTypeName").value;
        const FilterTypeNameMethodPointer = FilterTypeName.field("method_ptr").value;
        const FilterTypeNameMethod = FilterTypeName.field("method").value;
        const offset = FilterTypeNameMethod.offsetOf(_ => _.readPointer().equals(FilterTypeNameMethodPointer)) ??
            raise("couldn't find the virtual address offset in the native method struct");
        return (virtualAddressOffset = () => offset)();
    };
    const rangesHavingMethodDefinitionsCache = new Map();
})(Il2Cpp || (Il2Cpp = {}));
var Il2Cpp;
(function (Il2Cpp) {
    class Object extends NativeStruct {
        /** Gets the Il2CppObject struct size, possibly equal to `Process.pointerSize * 2`. */
        static get headerSize() {
            return Il2Cpp.corlib.class("System.Object").instanceSize;
        }
        /**
         * Returns the same object, but having its parent class as class.
         * It basically is the C# `base` keyword, so that parent members can be
         * accessed.
         *
         * **Example** \
         * Consider the following classes:
         * ```csharp
         * class Foo
         * {
         *     int foo()
         *     {
         *          return 1;
         *     }
         * }
         * class Bar : Foo
         * {
         *     new int foo()
         *     {
         *          return 2;
         *     }
         * }
         * ```
         * then:
         * ```ts
         * const Bar: Il2Cpp.Class = ...;
         * const bar = Bar.new();
         *
         * console.log(bar.foo()); // 2
         * console.log(bar.base.foo()); // 1
         * ```
         */
        get base() {
            if (this.class.parent == null) {
                raise(`class ${this.class.type.name} has no parent`);
            }
            return new Proxy(this, {
                get(target, property, receiver) {
                    if (property == "class") {
                        return Reflect.get(target, property).parent;
                    }
                    else if (property == "base") {
                        return Reflect.getOwnPropertyDescriptor(Il2Cpp.Object.prototype, property).get.bind(receiver)();
                    }
                    return Reflect.get(target, property);
                }
            });
        }
        /** Gets the class of this object. */
        get class() {
            return new Il2Cpp.Class(Il2Cpp.exports.objectGetClass(this));
        }
        /** Returns a monitor for this object. */
        get monitor() {
            return new Il2Cpp.Object.Monitor(this);
        }
        /** Gets the size of the current object. */
        get size() {
            return Il2Cpp.exports.objectGetSize(this);
        }
        /** Gets the non-static field with the given name of the current class hierarchy. */
        field(name) {
            return this.tryField(name) ?? raise(`couldn't find non-static field ${name} in hierarchy of class ${this.class.type.name}`);
        }
        /** Gets the non-static method with the given name (and optionally parameter count) of the current class hierarchy. */
        method(name, parameterCount = -1) {
            return this.tryMethod(name, parameterCount) ?? raise(`couldn't find non-static method ${name} in hierarchy of class ${this.class.type.name}`);
        }
        /** Creates a reference to this object. */
        ref(pin) {
            return new Il2Cpp.GCHandle(Il2Cpp.exports.gcHandleNew(this, +pin));
        }
        /** Gets the correct virtual method from the given virtual method. */
        virtualMethod(method) {
            return new Il2Cpp.Method(Il2Cpp.exports.objectGetVirtualMethod(this, method)).bind(this);
        }
        /** Gets the non-static field with the given name of the current class hierarchy, if it exists. */
        tryField(name) {
            const field = this.class.tryField(name);
            if (field?.isStatic) {
                // classes cannot have static and non-static fields with the
                // same name, hence we can immediately check the parent
                for (const klass of this.class.hierarchy({ includeCurrent: false })) {
                    for (const field of klass.fields) {
                        if (field.name == name && !field.isStatic) {
                            return field.bind(this);
                        }
                    }
                }
                return undefined;
            }
            return field?.bind(this);
        }
        /** Gets the non-static method with the given name (and optionally parameter count) of the current class hierarchy, if it exists. */
        tryMethod(name, parameterCount = -1) {
            const method = this.class.tryMethod(name, parameterCount);
            if (method?.isStatic) {
                for (const klass of this.class.hierarchy()) {
                    for (const method of klass.methods) {
                        if (method.name == name && !method.isStatic && (parameterCount < 0 || method.parameterCount == parameterCount)) {
                            return method.bind(this);
                        }
                    }
                }
                return undefined;
            }
            return method?.bind(this);
        }
        /** */
        toString() {
            return this.isNull() ? "null" : this.method("ToString", 0).invoke().content ?? "null";
        }
        /** Unboxes the value type (either a primitive, a struct or an enum) out of this object. */
        unbox() {
            return this.class.isValueType
                ? new Il2Cpp.ValueType(Il2Cpp.exports.objectUnbox(this), this.class.type)
                : raise(`couldn't unbox instances of ${this.class.type.name} as they are not value types`);
        }
        /** Creates a weak reference to this object. */
        weakRef(trackResurrection) {
            return new Il2Cpp.GCHandle(Il2Cpp.exports.gcHandleNewWeakRef(this, +trackResurrection));
        }
    }
    __decorate([
        lazy
    ], Object.prototype, "class", null);
    __decorate([
        lazy
    ], Object.prototype, "size", null);
    __decorate([
        lazy
    ], Object, "headerSize", null);
    Il2Cpp.Object = Object;
    (function (Object) {
        class Monitor {
            handle;
            /** @internal */
            constructor(/** @internal */ handle) {
                this.handle = handle;
            }
            /** Acquires an exclusive lock on the current object. */
            enter() {
                return Il2Cpp.exports.monitorEnter(this.handle);
            }
            /** Release an exclusive lock on the current object. */
            exit() {
                return Il2Cpp.exports.monitorExit(this.handle);
            }
            /** Notifies a thread in the waiting queue of a change in the locked object's state. */
            pulse() {
                return Il2Cpp.exports.monitorPulse(this.handle);
            }
            /** Notifies all waiting threads of a change in the object's state. */
            pulseAll() {
                return Il2Cpp.exports.monitorPulseAll(this.handle);
            }
            /** Attempts to acquire an exclusive lock on the current object. */
            tryEnter(timeout) {
                return !!Il2Cpp.exports.monitorTryEnter(this.handle, timeout);
            }
            /** Releases the lock on an object and attempts to block the current thread until it reacquires the lock. */
            tryWait(timeout) {
                return !!Il2Cpp.exports.monitorTryWait(this.handle, timeout);
            }
            /** Releases the lock on an object and blocks the current thread until it reacquires the lock. */
            wait() {
                return Il2Cpp.exports.monitorWait(this.handle);
            }
        }
        Object.Monitor = Monitor;
    })(Object = Il2Cpp.Object || (Il2Cpp.Object = {}));
})(Il2Cpp || (Il2Cpp = {}));
var Il2Cpp;
(function (Il2Cpp) {
    class Parameter {
        /** Name of this parameter. */
        name;
        /** Position of this parameter. */
        position;
        /** Type of this parameter. */
        type;
        constructor(name, position, type) {
            this.name = name;
            this.position = position;
            this.type = type;
        }
        /** */
        toString() {
            return `${this.type.name} ${this.name}`;
        }
    }
    Il2Cpp.Parameter = Parameter;
})(Il2Cpp || (Il2Cpp = {}));
var Il2Cpp;
(function (Il2Cpp) {
    class Pointer extends NativeStruct {
        type;
        constructor(handle, type) {
            super(handle);
            this.type = type;
        }
        /** Gets the element at the given index. */
        get(index) {
            return Il2Cpp.read(this.handle.add(index * this.type.class.arrayElementSize), this.type);
        }
        /** Reads the given amount of elements starting at the given offset. */
        read(length, offset = 0) {
            const values = new globalThis.Array(length);
            for (let i = 0; i < length; i++) {
                values[i] = this.get(i + offset);
            }
            return values;
        }
        /** Sets the given element at the given index */
        set(index, value) {
            Il2Cpp.write(this.handle.add(index * this.type.class.arrayElementSize), value, this.type);
        }
        /** */
        toString() {
            return this.handle.toString();
        }
        /** Writes the given elements starting at the given index. */
        write(values, offset = 0) {
            for (let i = 0; i < values.length; i++) {
                this.set(i + offset, values[i]);
            }
        }
    }
    Il2Cpp.Pointer = Pointer;
})(Il2Cpp || (Il2Cpp = {}));
var Il2Cpp;
(function (Il2Cpp) {
    class Reference extends NativeStruct {
        type;
        constructor(handle, type) {
            super(handle);
            this.type = type;
        }
        /** Gets the element referenced by the current reference. */
        get value() {
            return Il2Cpp.read(this.handle, this.type);
        }
        /** Sets the element referenced by the current reference. */
        set value(value) {
            Il2Cpp.write(this.handle, value, this.type);
        }
        /** */
        toString() {
            return this.isNull() ? "null" : `->${this.value}`;
        }
    }
    Il2Cpp.Reference = Reference;
    /** Creates a reference to the specified value. */
    function reference(value, type) {
        const handle = Memory.alloc(Process.pointerSize);
        switch (typeof value) {
            case "boolean":
                return new Il2Cpp.Reference(handle.writeS8(+value), Il2Cpp.corlib.class("System.Boolean").type);
            case "number":
                switch (type?.enumValue) {
                    case Il2Cpp.Type.Enum.UBYTE:
                        return new Il2Cpp.Reference(handle.writeU8(value), type);
                    case Il2Cpp.Type.Enum.BYTE:
                        return new Il2Cpp.Reference(handle.writeS8(value), type);
                    case Il2Cpp.Type.Enum.CHAR:
                    case Il2Cpp.Type.Enum.USHORT:
                        return new Il2Cpp.Reference(handle.writeU16(value), type);
                    case Il2Cpp.Type.Enum.SHORT:
                        return new Il2Cpp.Reference(handle.writeS16(value), type);
                    case Il2Cpp.Type.Enum.UINT:
                        return new Il2Cpp.Reference(handle.writeU32(value), type);
                    case Il2Cpp.Type.Enum.INT:
                        return new Il2Cpp.Reference(handle.writeS32(value), type);
                    case Il2Cpp.Type.Enum.ULONG:
                        return new Il2Cpp.Reference(handle.writeU64(value), type);
                    case Il2Cpp.Type.Enum.LONG:
                        return new Il2Cpp.Reference(handle.writeS64(value), type);
                    case Il2Cpp.Type.Enum.FLOAT:
                        return new Il2Cpp.Reference(handle.writeFloat(value), type);
                    case Il2Cpp.Type.Enum.DOUBLE:
                        return new Il2Cpp.Reference(handle.writeDouble(value), type);
                }
            case "object":
                if (value instanceof Il2Cpp.ValueType || value instanceof Il2Cpp.Pointer) {
                    return new Il2Cpp.Reference(value.handle, value.type);
                }
                else if (value instanceof Il2Cpp.Object) {
                    return new Il2Cpp.Reference(handle.writePointer(value), value.class.type);
                }
                else if (value instanceof Il2Cpp.String || value instanceof Il2Cpp.Array) {
                    return new Il2Cpp.Reference(handle.writePointer(value), value.object.class.type);
                }
                else if (value instanceof NativePointer) {
                    switch (type?.enumValue) {
                        case Il2Cpp.Type.Enum.NUINT:
                        case Il2Cpp.Type.Enum.NINT:
                            return new Il2Cpp.Reference(handle.writePointer(value), type);
                    }
                }
                else if (value instanceof Int64) {
                    return new Il2Cpp.Reference(handle.writeS64(value), Il2Cpp.corlib.class("System.Int64").type);
                }
                else if (value instanceof UInt64) {
                    return new Il2Cpp.Reference(handle.writeU64(value), Il2Cpp.corlib.class("System.UInt64").type);
                }
            default:
                raise(`couldn't create a reference to ${value} using an unhandled type ${type?.name}`);
        }
    }
    Il2Cpp.reference = reference;
})(Il2Cpp || (Il2Cpp = {}));
var Il2Cpp;
(function (Il2Cpp) {
    class String extends NativeStruct {
        /** Gets the content of this string. */
        get content() {
            return Il2Cpp.exports.stringGetChars(this).readUtf16String(this.length);
        }
        /** @unsafe Sets the content of this string - it may write out of bounds! */
        set content(value) {
            // prettier-ignore
            const offset = Il2Cpp.string("vfsfitvnm").handle.offsetOf(_ => _.readInt() == 9)
                ?? raise("couldn't find the length offset in the native string struct");
            globalThis.Object.defineProperty(Il2Cpp.String.prototype, "content", {
                set(value) {
                    Il2Cpp.exports.stringGetChars(this).writeUtf16String(value ?? "");
                    this.handle.add(offset).writeS32(value?.length ?? 0);
                }
            });
            this.content = value;
        }
        /** Gets the length of this string. */
        get length() {
            return Il2Cpp.exports.stringGetLength(this);
        }
        /** Gets the encompassing object of the current string. */
        get object() {
            return new Il2Cpp.Object(this);
        }
        /** */
        toString() {
            return this.isNull() ? "null" : `"${this.content}"`;
        }
    }
    Il2Cpp.String = String;
    /** Creates a new string with the specified content. */
    function string(content) {
        return new Il2Cpp.String(Il2Cpp.exports.stringNew(Memory.allocUtf8String(content ?? "")));
    }
    Il2Cpp.string = string;
})(Il2Cpp || (Il2Cpp = {}));
var Il2Cpp;
(function (Il2Cpp) {
    class Thread extends NativeStruct {
        /**
         * Gets the managed thread associated with the given native thread id (if any).
         *
         * This is an alternative to {@link Il2Cpp.attachedThreads}:
         * ```ts
         * async function findAllThreads() {
         *     const promises = Process.enumerateThreads().map(thread => Il2Cpp.Thread.fromId(thread.id));
         *     return (await Promise.all(promises)).filter(thread => thread != null);
         * }
         * ```
         */
        static fromId(threadId) {
            return Process.runOnThread(threadId, () => Il2Cpp.currentThread);
        }
        /**
         * Gets the native (operative system) thread id of this thread, or a negative number if
         * it's not available.
         */
        get id() {
            let get = function () {
                return this.internal.field("thread_id").value.toNumber();
            };
            // On POSIX, thread_id is the value from pthread_self, not the actual thread id
            // https://github.com/mono/mono/blob/0f53e9e151d92944cacab3e24ac359410c606df6/mono/utils/mono-threads.h#L650-L658
            if (Process.platform != "windows") {
                const currentThreadId = Process.getCurrentThreadId();
                const currentPosixThread = ptr(get.apply(Il2Cpp.currentThread));
                const offset = currentPosixThread.offsetOf(_ => _.readS32() == currentThreadId, 1024) ??
                    raise(`couldn't find the offset for determining the kernel id of a posix thread`);
                const getPosixThreadHandle = get;
                get = function () {
                    const handle = ptr(getPosixThreadHandle.apply(this));
                    // I observed that thread_id can still be NULL
                    if (handle.isNull()) {
                        warn(`couldn't find thread id for ${this.handle}; returning a negative number, expect breakage`);
                        return -1;
                    }
                    return handle.add(offset).readS32();
                };
            }
            getter(Il2Cpp.Thread.prototype, "id", get, lazy);
            return this.id;
        }
        /**
         * Gets the internal managed thread (`System.Threading.InternalThread`) of this thread - actually a
         * [`MonoInternalThread`](https://github.com/mono/mono/blob/0f53e9e151d92944cacab3e24ac359410c606df6/mono/metadata/object-internals.h#L575).
         */
        get internal() {
            return (this.object.tryField("internal_thread")?.value ??
                // in older Unity versions, `System.Threading.Thread` already was a `MonoInternalThread`
                this.object);
        }
        /** Determines whether the current thread is the garbage collector finalizer one. */
        get isFinalizer() {
            return !Il2Cpp.exports.threadIsVm(this);
        }
        /** Gets the managed id of the current thread. */
        get managedId() {
            return this.object.method("get_ManagedThreadId").invoke();
        }
        /** Gets the encompassing object of the current thread. */
        get object() {
            return new Il2Cpp.Object(this);
        }
        /** @internal */
        get staticData() {
            return this.internal.field("static_data").value;
        }
        /** @internal */
        get synchronizationContext() {
            const get_ExecutionContext = this.object.tryMethod("GetMutableExecutionContext") ?? this.object.method("get_ExecutionContext");
            const executionContext = get_ExecutionContext.invoke();
            // From what I observed, only the main thread is supposed to have a
            // synchronization context; however there are two cases where it is
            // not available at all:
            // 1) during early instrumentation;
            // 2) it was dead code has it was stripped out.
            const synchronizationContext = executionContext.tryField("_syncContext")?.value ??
                executionContext.tryMethod("get_SynchronizationContext")?.invoke() ??
                this.tryLocalValue(Il2Cpp.corlib.class("System.Threading.SynchronizationContext"));
            return synchronizationContext?.asNullable() ?? null;
        }
        /** Detaches the thread from the application domain. */
        detach() {
            return Il2Cpp.exports.threadDetach(this);
        }
        /** Schedules a callback on the current thread. */
        schedule(block) {
            const Post = this.synchronizationContext?.tryMethod("Post");
            if (Post == null) {
                return Process.runOnThread(this.id, block);
            }
            return new Promise(resolve => {
                const delegate = Il2Cpp.delegate(Il2Cpp.corlib.class("System.Threading.SendOrPostCallback"), () => {
                    const result = block();
                    setImmediate(() => resolve(result));
                });
                // This is to replace pending scheduled callbacks when the script is about to get unlaoded.
                // If we skip this cleanup, Frida's native callbacks will point to invalid memory, making
                // the application crash as soon as the IL2CPP runtime tries to execute such callbacks.
                // For instance, without the following code, this is how you can trigger a crash:
                // 1) unfocus the application;
                // 2) schedule a callback;
                // 3) reload the script;
                // 4) focus application.
                //
                // The "proper" solution consists in removing our delegates from the Unity synchroniztion
                // context, but the interface is not consisent across Unity versions - e.g. 2017.4.40f1 uses
                // a queue instead of a list, whereas newer versions do not allow null work requests.
                // The following solution, which basically redirects the invocation to a native function that
                // survives the script reloading, is much simpler, honestly.
                Script.bindWeak(globalThis, () => {
                    delegate.field("method_ptr").value = delegate.field("invoke_impl").value = Il2Cpp.exports.domainGet;
                });
                Post.invoke(delegate, NULL);
            });
        }
        /** @internal */
        tryLocalValue(klass) {
            for (let i = 0; i < 16; i++) {
                const base = this.staticData.add(i * Process.pointerSize).readPointer();
                if (!base.isNull()) {
                    const object = new Il2Cpp.Object(base.readPointer()).asNullable();
                    if (object?.class?.isSubclassOf(klass, false)) {
                        return object;
                    }
                }
            }
        }
    }
    __decorate([
        lazy
    ], Thread.prototype, "internal", null);
    __decorate([
        lazy
    ], Thread.prototype, "isFinalizer", null);
    __decorate([
        lazy
    ], Thread.prototype, "managedId", null);
    __decorate([
        lazy
    ], Thread.prototype, "object", null);
    __decorate([
        lazy
    ], Thread.prototype, "staticData", null);
    __decorate([
        lazy
    ], Thread.prototype, "synchronizationContext", null);
    Il2Cpp.Thread = Thread;
    getter(Il2Cpp, "attachedThreads", () => {
        if (Il2Cpp.exports.threadGetAttachedThreads.isNull()) {
            // attached threads are stored in s_AttachedThreads (a std::vector in libil2cpp/vm/Thread.cpp)
            // in case il2cpp_thread_get_all_attached_threads is not available, we can scan the
            // memory to look for the current thread pointer, so that we get where s_AttachedThreads
            // is contiguously storing its values (pointers to threads)
            const currentThread = Il2Cpp.currentThread ?? raise("current thread is not attached to IL2CPP");
            const pattern = currentThread.handle.toMatchPattern();
            // s_AttachedThreads is initialized at runtime (il2cpp_init) and it is managed by IL2CPP GC
            const rangeProvider = function* () {
                // ranges allocated by IL2CPP garbage collector
                try {
                    yield* Il2Cpp.gc.heapSections;
                }
                catch (_) { } // ignore missing export or native exceptions
                // ranges where other static data allocated during il2cpp_init is
                yield Process.getRangeByAddress(Il2Cpp.corlib.assembly.object);
                yield Process.getRangeByAddress(Il2Cpp.corlib.class("System.Threading.Thread").staticFieldsData);
                // last resort: every range in the whole process that is likely to be heap allocated
                yield* Process.enumerateRanges("rw-").filter(_ => _.file == undefined);
            };
            for (const range of rangeProvider()) {
                let matches = [];
                try {
                    // TODO: replace with Memory.findPointers once it's stable
                    matches = Memory.scanSync(range.base, range.size, pattern);
                }
                catch (_) { } // ignore access violation errors (https://github.com/vfsfitvnm/frida-il2cpp-bridge/issues/742)
                if (matches.length == 1) {
                    const threads = [];
                    const iter = (index) => {
                        const handle = matches[0].address.add(index * Process.pointerSize).readPointer();
                        // reject obvious non-pointers
                        if (!handle.isNull() && Process.findRangeByAddress(handle) != null) {
                            // try interpret the handle as an actual thread - Il2CppThread is a
                            // Il2CppObject, so class addresses should match
                            const thread = new Il2Cpp.Thread(handle);
                            if (thread.object.class.equals(currentThread.object.class)) {
                                return threads.push(thread);
                            }
                        }
                    };
                    for (let i = 0; iter(i); i--)
                        ; // find previous threads
                    threads.reverse();
                    for (let i = 1; iter(i); i++)
                        ; // find next threads
                    return threads;
                }
            }
            raise("couldn't collect attached threads");
        }
        return readNativeList(Il2Cpp.exports.threadGetAttachedThreads).map(_ => new Il2Cpp.Thread(_));
    });
    getter(Il2Cpp, "currentThread", () => {
        return new Il2Cpp.Thread(Il2Cpp.exports.threadGetCurrent()).asNullable();
    });
    getter(Il2Cpp, "mainThread", () => {
        // I'm not sure if this is always the case. Typically, the main
        // thread managed id is 1, but this isn't always true: spawning
        // an Android application with Unity 5.3.8f1 will cause the Frida
        // thread to have the managed id equal to 1, whereas the main thread
        // managed id is 2.
        return Il2Cpp.attachedThreads[0];
    });
})(Il2Cpp || (Il2Cpp = {}));
var Il2Cpp;
(function (Il2Cpp) {
    let Type = class Type extends NativeStruct {
        /** */
        static get Enum() {
            const _ = (_, block = (_) => _) => block(Il2Cpp.corlib.class(_)).type.enumValue;
            const initial = {
                VOID: _("System.Void"),
                BOOLEAN: _("System.Boolean"),
                CHAR: _("System.Char"),
                BYTE: _("System.SByte"),
                UBYTE: _("System.Byte"),
                SHORT: _("System.Int16"),
                USHORT: _("System.UInt16"),
                INT: _("System.Int32"),
                UINT: _("System.UInt32"),
                LONG: _("System.Int64"),
                ULONG: _("System.UInt64"),
                NINT: _("System.IntPtr"),
                NUINT: _("System.UIntPtr"),
                FLOAT: _("System.Single"),
                DOUBLE: _("System.Double"),
                POINTER: _("System.IntPtr", _ => _.field("m_value")),
                VALUE_TYPE: _("System.Decimal"),
                OBJECT: _("System.Object"),
                STRING: _("System.String"),
                CLASS: _("System.Array"),
                ARRAY: _("System.Void", _ => _.arrayClass),
                NARRAY: _("System.Void", _ => new Il2Cpp.Class(Il2Cpp.exports.classGetArrayClass(_, 2))),
                GENERIC_INSTANCE: _("System.Int32", _ => _.interfaces.find(_ => _.name.endsWith("`1")))
            };
            // VAR and MVAR require the rest of the values to be initialized;
            // this is to avoid "Maximum call stack size exceeded"
            Reflect.defineProperty(this, "Enum", { value: initial });
            return addFlippedEntries({
                ...initial,
                VAR: _("System.Action`1", _ => _.generics[0]),
                MVAR: _("System.Array", _ => _.method("AsReadOnly", 1).generics[0])
            });
        }
        /** Gets the class of this type. */
        get class() {
            return new Il2Cpp.Class(Il2Cpp.exports.typeGetClass(this));
        }
        /** */
        get fridaAlias() {
            function getValueTypeFields(type) {
                const instanceFields = type.class.fields.filter(_ => !_.isStatic);
                return instanceFields.length == 0 ? ["char"] : instanceFields.map(_ => _.type.fridaAlias);
            }
            if (this.isByReference) {
                return "pointer";
            }
            switch (this.enumValue) {
                case Il2Cpp.Type.Enum.VOID:
                    return "void";
                case Il2Cpp.Type.Enum.BOOLEAN:
                    return "bool";
                case Il2Cpp.Type.Enum.CHAR:
                    return "uchar";
                case Il2Cpp.Type.Enum.BYTE:
                    return "int8";
                case Il2Cpp.Type.Enum.UBYTE:
                    return "uint8";
                case Il2Cpp.Type.Enum.SHORT:
                    return "int16";
                case Il2Cpp.Type.Enum.USHORT:
                    return "uint16";
                case Il2Cpp.Type.Enum.INT:
                    return "int32";
                case Il2Cpp.Type.Enum.UINT:
                    return "uint32";
                case Il2Cpp.Type.Enum.LONG:
                    return "int64";
                case Il2Cpp.Type.Enum.ULONG:
                    return "uint64";
                case Il2Cpp.Type.Enum.FLOAT:
                    return "float";
                case Il2Cpp.Type.Enum.DOUBLE:
                    return "double";
                case Il2Cpp.Type.Enum.NINT:
                case Il2Cpp.Type.Enum.NUINT:
                case Il2Cpp.Type.Enum.POINTER:
                case Il2Cpp.Type.Enum.STRING:
                case Il2Cpp.Type.Enum.ARRAY:
                case Il2Cpp.Type.Enum.NARRAY:
                    return "pointer";
                case Il2Cpp.Type.Enum.VALUE_TYPE:
                    return this.class.isEnum ? this.class.baseType.fridaAlias : getValueTypeFields(this);
                case Il2Cpp.Type.Enum.CLASS:
                case Il2Cpp.Type.Enum.OBJECT:
                case Il2Cpp.Type.Enum.GENERIC_INSTANCE:
                    return this.class.isStruct ? getValueTypeFields(this) : this.class.isEnum ? this.class.baseType.fridaAlias : "pointer";
                default:
                    return "pointer";
            }
        }
        /** Determines whether this type is passed by reference. */
        get isByReference() {
            return this.name.endsWith("&");
        }
        /** Determines whether this type is primitive. */
        get isPrimitive() {
            switch (this.enumValue) {
                case Il2Cpp.Type.Enum.BOOLEAN:
                case Il2Cpp.Type.Enum.CHAR:
                case Il2Cpp.Type.Enum.BYTE:
                case Il2Cpp.Type.Enum.UBYTE:
                case Il2Cpp.Type.Enum.SHORT:
                case Il2Cpp.Type.Enum.USHORT:
                case Il2Cpp.Type.Enum.INT:
                case Il2Cpp.Type.Enum.UINT:
                case Il2Cpp.Type.Enum.LONG:
                case Il2Cpp.Type.Enum.ULONG:
                case Il2Cpp.Type.Enum.FLOAT:
                case Il2Cpp.Type.Enum.DOUBLE:
                case Il2Cpp.Type.Enum.NINT:
                case Il2Cpp.Type.Enum.NUINT:
                    return true;
                default:
                    return false;
            }
        }
        /** Gets the name of this type. */
        get name() {
            const handle = Il2Cpp.exports.typeGetName(this);
            try {
                return handle.readUtf8String();
            }
            finally {
                Il2Cpp.free(handle);
            }
        }
        /** Gets the encompassing object of the current type. */
        get object() {
            return new Il2Cpp.Object(Il2Cpp.exports.typeGetObject(this));
        }
        /** Gets the {@link Il2Cpp.Type.Enum} value of the current type. */
        get enumValue() {
            return Il2Cpp.exports.typeGetTypeEnum(this);
        }
        is(other) {
            if (Il2Cpp.exports.typeEquals.isNull()) {
                return this.object.method("Equals").invoke(other.object);
            }
            return !!Il2Cpp.exports.typeEquals(this, other);
        }
        /** */
        toString() {
            return this.name;
        }
    };
    __decorate([
        lazy
    ], Type.prototype, "class", null);
    __decorate([
        lazy
    ], Type.prototype, "fridaAlias", null);
    __decorate([
        lazy
    ], Type.prototype, "isByReference", null);
    __decorate([
        lazy
    ], Type.prototype, "isPrimitive", null);
    __decorate([
        lazy
    ], Type.prototype, "name", null);
    __decorate([
        lazy
    ], Type.prototype, "object", null);
    __decorate([
        lazy
    ], Type.prototype, "enumValue", null);
    __decorate([
        lazy
    ], Type, "Enum", null);
    Type = __decorate([
        recycle
    ], Type);
    Il2Cpp.Type = Type;
})(Il2Cpp || (Il2Cpp = {}));
var Il2Cpp;
(function (Il2Cpp) {
    class ValueType extends NativeStruct {
        type;
        constructor(handle, type) {
            super(handle);
            this.type = type;
        }
        /** Boxes the current value type in a object. */
        box() {
            return new Il2Cpp.Object(Il2Cpp.exports.valueTypeBox(this.type.class, this));
        }
        /** Gets the non-static field with the given name of the current class hierarchy. */
        field(name) {
            return this.tryField(name) ?? raise(`couldn't find non-static field ${name} in hierarchy of class ${this.type.name}`);
        }
        /** Gets the non-static method with the given name (and optionally parameter count) of the current class hierarchy. */
        method(name, parameterCount = -1) {
            return this.tryMethod(name, parameterCount) ?? raise(`couldn't find non-static method ${name} in hierarchy of class ${this.type.name}`);
        }
        /** Gets the non-static field with the given name of the current class hierarchy, if it exists. */
        tryField(name) {
            const field = this.type.class.tryField(name);
            if (field?.isStatic) {
                for (const klass of this.type.class.hierarchy()) {
                    for (const field of klass.fields) {
                        if (field.name == name && !field.isStatic) {
                            return field.bind(this);
                        }
                    }
                }
                return undefined;
            }
            return field?.bind(this);
        }
        /** Gets the non-static method with the given name (and optionally parameter count) of the current class hierarchy, if it exists. */
        tryMethod(name, parameterCount = -1) {
            const method = this.type.class.tryMethod(name, parameterCount);
            if (method?.isStatic) {
                for (const klass of this.type.class.hierarchy()) {
                    for (const method of klass.methods) {
                        if (method.name == name && !method.isStatic && (parameterCount < 0 || method.parameterCount == parameterCount)) {
                            return method.bind(this);
                        }
                    }
                }
                return undefined;
            }
            return method?.bind(this);
        }
        /** */
        toString() {
            const ToString = this.method("ToString", 0);
            return this.isNull()
                ? "null"
                : // If ToString is defined within a value type class, we can
                    // avoid a boxing operation.
                    ToString.class.isValueType
                        ? ToString.invoke().content ?? "null"
                        : this.box().toString() ?? "null";
        }
    }
    Il2Cpp.ValueType = ValueType;
})(Il2Cpp || (Il2Cpp = {}));
/// <reference path="./utils/android.ts">/>
/// <reference path="./utils/console.ts">/>
/// <reference path="./utils/decorate.ts">/>
/// <reference path="./utils/getter.ts">/>
/// <reference path="./utils/lazy.ts">/>
/// <reference path="./utils/native-struct.ts">/>
/// <reference path="./utils/object.ts">/>
/// <reference path="./utils/offset-of.ts">/>
/// <reference path="./utils/read-native-iterator.ts">/>
/// <reference path="./utils/read-native-list.ts">/>
/// <reference path="./utils/recycle.ts">/>
/// <reference path="./utils/unity-version.ts">/>
/// <reference path="./application.ts">/>
/// <reference path="./boxed.ts">/>
/// <reference path="./config.ts">/>
/// <reference path="./exception-listener.ts">/>
/// <reference path="./exports.ts">/>
/// <reference path="./filters.ts">/>
/// <reference path="./gc.ts">/>
/// <reference path="./memory.ts">/>
/// <reference path="./module.ts">/>
/// <reference path="./nullable.ts">/>
/// <reference path="./perform.ts">/>
/// <reference path="./tracer.ts">/>
/// <reference path="./structs/array.ts">/>
/// <reference path="./structs/assembly.ts">/>
/// <reference path="./structs/class.ts">/>
/// <reference path="./structs/delegate.ts">/>
/// <reference path="./structs/domain.ts">/>
/// <reference path="./structs/field.ts">/>
/// <reference path="./structs/gc-handle.ts">/>
/// <reference path="./structs/image.ts">/>
/// <reference path="./structs/memory-snapshot.ts">/>
/// <reference path="./structs/method.ts">/>
/// <reference path="./structs/object.ts">/>
/// <reference path="./structs/parameter.ts">/>
/// <reference path="./structs/pointer.ts">/>
/// <reference path="./structs/reference.ts">/>
/// <reference path="./structs/string.ts">/>
/// <reference path="./structs/thread.ts">/>
/// <reference path="./structs/type.ts">/>
/// <reference path="./structs/value-type.ts">/>
globalThis.Il2Cpp = Il2Cpp;
//# sourceMappingURL=index.js.map)I2CJS";

constexpr size_t kBundleLen = sizeof(kBundle) - 1;

} // namespace

bool NeedsBundle(const std::string& userCode) {
    if (userCode.find("Il2Cpp") == std::string::npos) return false;
    if (userCode.find("globalThis.Il2Cpp = Il2Cpp") != std::string::npos) return false;
    return true;
}

std::string WrapScript(const std::string& userCode) {
    if (!NeedsBundle(userCode)) return userCode;

    std::string full;
    full.reserve(kBundleLen + userCode.size() + 32);
    full.append(kBundle, kBundleLen);
    full += '\n';
    full += userCode;
    return full;
}

bool IsReady() {
    static bool s_ready = false;
    if (!s_ready) { s_ready = true; }
    return s_ready;
}


// ============================================================
// 通用工具箱（JS 侧）
// 提供 U.build / U.findClass / U.findSingletons / U.read / U.writeRaw
// 零硬编码：全部走路径表达式，换游戏只改路径
// ============================================================
static const char kToolkit[] = R"UJSKIT(/**
 * 通用 Unity IL2CPP 工具箱（JS 侧）
 *
 * 不依赖任何具体游戏。核心是四个通用算子：
 *   findClass / findByField / resolve / read / write / call
 *
 * 路径语法：
 *   Class                     类
 *   Class.staticField         静态字段
 *   Class.staticField.member  逐级下钻
 *   [n]                       数组下标
 *   .method()                 调用无参方法
 *
 * 示例：
 *   GameManager.BHFKHPKFDPP.mUserData.gold
 *   UserData.<gold>k__BackingField
 */

// ============================================================
// 全局索引：第一次调用时建立，之后复用
// ============================================================
// 跨脚本共享的状态（Hook 表、扫描结果必须存活于脚本切换）
globalThis.__SHARED = globalThis.__SHARED || {
    hooks: [],          // [{id, tag, path, addr, detach}]
    scanHits: [],       // [{address, read}]
    hookSeq: 0,

    // 结构化结果：记录本次脚本执行期间的读写调用
    trace: [],          // [{op, path, value?, ok, error?, at}]
    traceOn: true,
};

// 类索引也跨脚本复用 —— 每次重建要遍历 1.8 万个类，太慢
globalThis.__U = globalThis.__SHARED.index || {
    built: false,
    classes: [],
    byName: {},
    byFull: {},
};
globalThis.__SHARED.index = globalThis.__U;

function __uBuild() {
    if (__U.built) return;
    var asms = Il2Cpp.domain.assemblies;
    for (var i = 0; i < asms.length; i++) {
        var a = asms[i], cs;
        try { cs = a.image.classes; } catch (e) { continue; }
        for (var j = 0; j < cs.length; j++) {
            var c;
            try { c = cs[j]; } catch (e) { continue; }
            var n = '';
            try { n = c.name; } catch (e) { continue; }
            if (!n || n === '<Module>') continue;
            var ns = '';
            try { ns = c.namespace || ''; } catch (e) { }
            var full = (ns ? ns + '.' : '') + n;
            var idx = __U.classes.length;
            __U.classes.push({ name: n, fullName: full, ns: ns, assembly: a.name, cls: c });
            (__U.byName[n] = __U.byName[n] || []).push(idx);
            if (!(full in __U.byFull)) __U.byFull[full] = idx;
        }
    }
    __U.built = true;
    __U.count = __U.classes.length;
}

// ============================================================
// 查找
// ============================================================
function __uFindClass(name) {
    __uBuild();
    if (__U.byFull[name] !== undefined) return __U.classes[__U.byFull[name]];
    if (__U.byName[name] && __U.byName[name].length) {
        return __U.classes[__U.byName[name][0]];
    }
    return null;
}

function __uFindClassesByField(fieldName, typeHint) {
    __uBuild();
    var out = [];
    for (var i = 0; i < __U.classes.length; i++) {
        var e = __U.classes[i], fs;
        try { fs = e.cls.fields; } catch (err) { continue; }
        for (var k = 0; k < fs.length; k++) {
            var fn = '';
            try { fn = fs[k].name; } catch (err) { continue; }
            if (fn !== fieldName) continue;
            var tn = '';
            try { tn = fs[k].type.name; } catch (err) { }
            if (typeHint && tn.indexOf(typeHint) < 0) continue;
            out.push({ cls: e.name, fullName: e.fullName, assembly: e.assembly,
                       field: fn, type: tn });
        }
    }
    return out;
}

// ============================================================
// Obscured 类型支持
// 已确认算法：真实值 = hiddenValue ^ currentCryptoKey
// 结构：+0 hidden (UInt64)  +8 key (UInt64)
// ============================================================
function __uIsObscured(typeName) {
    return typeName && typeName.indexOf('Obscured') >= 0;
}

function __uReadObscured(ptr, is64) {
    try {
        if (is64) {
            var h = ptr.readU64();
            var k = ptr.add(8).readU64();
            return h.xor(k).toString();
        } else {
            var h32 = ptr.readU32();
            var k32 = ptr.add(4).readU32();
            return (h32 ^ k32).toString();
        }
    } catch (e) {
        return '<err:' + e.message + '>';
    }
}

function __uWriteObscured(ptr, is64, value) {
    try {
        if (is64) {
            var k = ptr.add(8).readU64();
            var v = uint64(String(value));
            ptr.writeU64(k.xor(v));
            return true;
        } else {
            var k32 = ptr.add(4).readU32();
            var v32 = parseInt(value) >>> 0;
            ptr.writeU32((k32 ^ v32) >>> 0);
            return true;
        }
    } catch (e) {
        return false;
    }
}

// ============================================================
// 路径解析：返回 { value, ptr, type }
// ============================================================

// ============================================================
// 辅助：路径切分 / 值解包 / 简单写入
// ============================================================


// ============================================================
// 内存扫描辅助
// ============================================================
function __uPatternOf(type, value) {
    if (type === 'i64' || type === 'u64') {
        // 8 字节小端
        var v = (typeof value === 'string') ? value : String(value);
        var hi = uint64(v).shr(32).and(0xFFFFFFFF).toString(16);
        var lo = uint64(v).and(0xFFFFFFFF).toString(16);
        function pad(x) { while (x.length < 8) x = '0' + x; return x; }
        var h = pad(lo), g = pad(hi);
        return h.match(/../g).reverse().join('') + g.match(/../g).reverse().join('');
    }
    if (type === 'i8') {
        var b = (parseInt(value) & 0xFF).toString(16);
        if (b.length < 2) b = '0' + b;
        return b;
    }
    if (type === 'f32') {
        var buf = Memory.alloc(4);
        buf.writeFloat(parseFloat(value));
        return buf.readByteArray(4).toUpperCase().split('').map(function(c){
            return c.charCodeAt(0).toString(16);
        }).join('');
    }
    if (type === 'f64') {
        var buf8 = Memory.alloc(8);
        buf8.writeDouble(parseFloat(value));
        return buf8.readByteArray(8).toUpperCase().split('').map(function(c){
            return c.charCodeAt(0).toString(16);
        }).join('');
    }
    // i32 / u32
    var n = parseInt(value) >>> 0;
    var hex = n.toString(16);
    while (hex.length < 8) hex = '0' + hex;
    return hex.match(/../g).reverse().join('');
}

function __uReadAt(a, type) {
    try {
        switch (type) {
            case 'i8':  return a.readS8();
            case 'i32': return a.readS32();
            case 'u32': return a.readU32();
            case 'i64': return a.readS64().toString();
            case 'u64': return a.readU64().toString();
            case 'f32': return a.readFloat();
            case 'f64': return a.readDouble();
        }
    } catch (e) { return '<err>'; }
    return null;
}

function __uWriteAt(a, value, type) {
    switch (type) {
        case 'i8':  a.writeS8(parseInt(value)); break;
        case 'i32': a.writeS32(parseInt(value)); break;
        case 'u32': a.writeU32(parseInt(value) >>> 0); break;
        case 'i64': a.writeS64(int64(String(value))); break;
        case 'u64': a.writeU64(uint64(String(value))); break;
        case 'f32': a.writeFloat(parseFloat(value)); break;
        case 'f64': a.writeDouble(parseFloat(value)); break;
        default: throw new Error('bad type: ' + type);
    }
}

/** 把 'A.b.c' 切成 { parent:'A.b', field:'c' }，正确处理 <x>k__BackingField */
function __uSplitPath(path) {
    if (!path || path.indexOf('.') < 0) return null;
    var depth = 0;
    var lastDot = -1;
    for (var i = 0; i < path.length; i++) {
        var ch = path[i];
        if (ch === '<') depth++;
        else if (ch === '>') depth--;
        else if (ch === '.' && depth === 0) lastDot = i;
    }
    if (lastDot <= 0 || lastDot >= path.length - 1) return null;
    return { parent: path.substring(0, lastDot), field: path.substring(lastDot + 1) };
}

/** 把 bridge 返回值转成可序列化的 JS 值 */
function __uUnwrap(v, typeName) {
    if (v === null || v === undefined) return null;

    // Obscured：解密
    if (__uIsObscured(typeName)) {
        try {
            var is64 = typeName.indexOf('Long') >= 0;
            return __uReadObscured(v.handle, is64);
        } catch (e) {
            return '<err:' + e.message + '>';
        }
    }

    // 基本类型
    if (typeof v !== 'object') return v;

    // Unity 字符串
    if (typeName === 'System.String' || typeName === 'String') {
        try { return v.value; } catch (e) { }
    }

    // 数组
    if (typeName.indexOf('[]') >= 0 || typeName.indexOf('List') >= 0) {
        try {
            var els = v.elements;
            var out = [];
            for (var i = 0; i < els.length && i < 500; i++) {
                var et = __uTypeOf(els[i]);
                out.push(__uUnwrap(els[i], et));
            }
            return { __array: true, length: els.length, items: out };
        } catch (e) { }
    }

    // 枚举 / 值类型
    if (v.value !== undefined) {
        try { return v.value; } catch (e) { }
    }

    // 对象：返回句柄
    try { return { __object: true, type: typeName, handle: v.handle.toString() }; } catch (e) { }

    return null;
}

/** 非 Obscured 类型的内存直写 */
function __uWriteSimple(fobj, typeName, value) {
    var p = fobj.handle;
    if (typeName === 'System.Int32' || typeName === 'System.UInt32') p.writeS32(parseInt(value));
    else if (typeName === 'System.Int64') p.writeS64(int64(String(value)));
    else if (typeName === 'System.UInt64') p.writeU64(uint64(String(value)));
    else if (typeName === 'System.Single') p.writeFloat(parseFloat(value));
    else if (typeName === 'System.Double') p.writeDouble(parseFloat(value));
    else if (typeName === 'System.Boolean') p.writeU8(value ? 1 : 0);
    else if (typeName === 'System.Byte') p.writeU8(parseInt(value) & 0xFF);
    else throw new Error('unsupported type: ' + typeName);
}

/** 按字段类型直接写内存 */
// ============================================================
// 原生对象操作：指针 ↔ 可读对象
// ============================================================

/** 把裸指针包装成 il2cpp 对象 */
function __uObj(handle) {
    if (handle === null || handle === undefined) return null;
    try {
        var p = (typeof handle === 'string') ? ptr(handle) : handle;
        return new Il2Cpp.Object(p);
    } catch (e) {
        return null;
    }
}

// ============================================================
// 地址 → 方法名（用于 backtrace 符号化）
// ============================================================

/** 把绝对地址转成 Class.Method 或模块+偏移 */
function __uAddrToName(addr) {
    try {
        var p = (typeof addr === 'string') ? ptr(addr) : addr;

        // 1) Frida 符号
        try {
            var ds = DebugSymbol.fromAddress(p);
            if (ds && ds.name) return ds.name + (ds.moduleName ? ' @' + ds.moduleName : '');
        } catch (e) { }

        // 2) 模块
        var mod = Process.findModuleByAddress(p);
        if (!mod) return p.toString();

        // 3) il2cpp RVA 索引（首次构建，之后 O(log n) 查找）
        if (mod.name.indexOf('libil2cpp') >= 0 && typeof __U !== 'undefined' && __U.classes) {
            if (!__SHARED.rvaIndex) {
                // 构建 RVA → 方法名 的排序索引
                var idx = [];
                for (var i = 0; i < __U.classes.length; i++) {
                    var e = __U.classes[i];
                    var ms;
                    try { ms = e.cls.methods; } catch (x) { continue; }
                    for (var k = 0; k < ms.length; k++) {
                        var mr = 0;
                        try { mr = ms[k].relativeVirtualAddress >>> 0; } catch (x) { continue; }
                        if (mr === 0) continue;
                        var cn = '', mn = '';
                        try { cn = e.name; } catch (x) { }
                        try { mn = ms[k].name; } catch (x) { }
                        idx.push([mr, cn + '.' + mn]);
                    }
                }
                idx.sort(function (a, b) { return a[0] - b[0]; });
                __SHARED.rvaIndex = idx;
            }

            var arr = __SHARED.rvaIndex;
            var rva = p.sub(mod.base).toNumber();

            // 二分找 <= rva 的最后一个
            var lo = 0, hi = arr.length - 1, best = -1;
            while (lo <= hi) {
                var mid = (lo + hi) >> 1;
                if (arr[mid][0] <= rva) { best = mid; lo = mid + 1; }
                else hi = mid - 1;
            }

            if (best >= 0) {
                var delta = rva - arr[best][0];
                if (delta < 0x1000) {   // 方法体内
                    return arr[best][1] + (delta ? '+0x' + delta.toString(16) : '');
                }
            }
        }

        // 4) 退化
        return mod.name.replace(/^.*\//, '') + '+0x' + p.sub(mod.base).toString(16);
    } catch (e) {
        return String(addr);
    }
}

/** 把 handle 包装成 Il2Cpp.Array */
function __uArr(handle) {
    if (handle === null || handle === undefined) return null;
    try {
        var p = (typeof handle === 'string') ? ptr(handle) : handle;
        return new Il2Cpp.Array(p);
    } catch (e) {
        return null;
    }
}

/** 找元素类型对应的 Il2Cpp.Class */
function __uElemClass(typeName) {
    var prim = {
        'System.Int32': 'System.Int32', 'int': 'System.Int32',
        'System.Int64': 'System.Int64', 'long': 'System.Int64',
        'System.Single': 'System.Single', 'float': 'System.Single',
        'System.Double': 'System.Double', 'double': 'System.Double',
        'System.Boolean': 'System.Boolean', 'bool': 'System.Boolean',
        'System.Byte': 'System.Byte', 'byte': 'System.Byte',
        'System.String': 'System.String', 'string': 'System.String'
    };
    var full = prim[typeName] || typeName;

    // 统一走 __U 索引（含 mscorlib/System 等全部程序集）
    if (typeof __uBuild === 'function') __uBuild();

    // 1) 全名精确
    var e = __uFindClass(full);
    if (e && e.cls) return e.cls;

    // 2) 短名精确（System.Int32 → Int32）
    var shortName = full.indexOf('.') >= 0 ? full.substring(full.lastIndexOf('.') + 1) : full;
    e = __uFindClass(shortName);
    if (e && e.cls) return e.cls;

    return null;
}

/** 造 managed string（调用 System.String 参数时必需） */
function __uStr(text) {
    return Il2Cpp.string(String(text));
}

/** 值类型包装 */
function __uVal(handle, cls) {
    try {
        var p = (typeof handle === 'string') ? ptr(handle) : handle;
        return new Il2Cpp.ValueType(p, cls);
    } catch (e) {
        return null;
    }
}

/** 从「对象 + 字段偏移」直接读值（最可靠，不依赖 ValueType.handle） */
function __uReadByOffset(pobj, fieldName) {
    var fld = pobj.field(fieldName);
    var ftype = '';
    try { ftype = fld.type.name; } catch (e) { }
    var foff = -1;
    try { foff = fld.offset; } catch (e) { }

    if (foff < 0) {
        // 退化：直接用 bridge 的 value
        var v = fld.value;
        return { value: (v && v.value !== undefined) ? v.value : v, type: ftype };
    }

    var dataPtr = pobj.handle.add(foff);

    if (__uIsObscured(ftype)) {
        var is64 = ftype.indexOf('Long') >= 0;
        return { value: __uReadObscured(dataPtr, is64), type: ftype };
    }

    var raw = null;
    var t = ftype;
    try {
        if (t === 'System.Int32') raw = dataPtr.readS32();
        else if (t === 'System.UInt32') raw = dataPtr.readU32();
        else if (t === 'System.Int64') raw = dataPtr.readS64().toString();
        else if (t === 'System.UInt64') raw = dataPtr.readU64().toString();
        else if (t === 'System.Int16') raw = dataPtr.readS16();
        else if (t === 'System.UInt16') raw = dataPtr.readU16();
        else if (t === 'System.Byte' || t === 'System.SByte') raw = dataPtr.readU8();
        else if (t === 'System.Single') raw = dataPtr.readFloat();
        else if (t === 'System.Double') raw = dataPtr.readDouble();
        else if (t === 'System.Boolean') raw = dataPtr.readU8() !== 0;
    } catch (e) { }

    if (raw !== null) return { value: raw, type: ftype };

    // 引用类型：返回句柄描述
    try {
        var ov = pobj.field(fieldName).value;
        return { value: __uUnwrap(ov, ftype), type: ftype };
    } catch (e) {
        return { value: '<err>', type: ftype };
    }
}

/** 通过 Java 主线程调度执行方法调用 */
function __uCallOnMainThread(m, args, name) {
    var result = { done: false, value: null, error: null };

    try {
        var Runnable = Java.use('java.lang.Runnable');
        var r = Java.registerClass({
            name: 'fmcp.CallRunnable' + Date.now(),
            implements: [Runnable],
            methods: {
                run: function () {
                    try {
                        var v;
                        if (args.length === 0) v = m.invoke();
                        else v = m.invoke.apply(m, args);
                        result.value = (v === undefined || v === null) ? null : String(v);
                    } catch (e) {
                        result.error = e.message;
                    }
                    result.done = true;
                }
            }
        });

        var Looper = Java.use('android.os.Looper');
        var Handler = Java.use('android.os.Handler');
        var main = Looper.getMainLooper();
        var h = Handler.$new(main);
        h.post(r.$new());

        // 等最多 3 秒
        var t0 = Date.now();
        while (!result.done && Date.now() - t0 < 3000) {
            // 让出
        }
    } catch (e) {
        return { onMainThread: true, error: e.message };
    }

    return { onMainThread: true, done: result.done,
             value: result.value, error: result.error };
}

function __uWriteSimplePtr(p, typeName, value) {
    var t = typeName || '';
    if (t === 'System.Int32' || t === 'System.UInt32') p.writeS32(parseInt(value));
    else if (t === 'System.Int64') p.writeS64(int64(String(value)));
    else if (t === 'System.UInt64') p.writeU64(uint64(String(value)));
    else if (t === 'System.Int16') p.writeS16(parseInt(value));
    else if (t === 'System.UInt16') p.writeU16(parseInt(value));
    else if (t === 'System.Byte' || t === 'System.SByte') p.writeU8(parseInt(value) & 0xFF);
    else if (t === 'System.Single') p.writeFloat(parseFloat(value));
    else if (t === 'System.Double') p.writeDouble(parseFloat(value));
    else if (t === 'System.Boolean') p.writeU8(value ? 1 : 0);
    else if (t === 'System.IntPtr' || t === 'System.UIntPtr') p.writePointer(ptr(String(value)));
    else throw new Error('unsupported type: ' + t);
}

function __uTypeOf(v) {
    try { if (v && v.class && v.class.name) return v.class.name; } catch (e) { }
    try { if (v && v.type && v.type.name) return v.type.name; } catch (e) { }
    return '';
}

function __uClsOf(v) {
    try { if (v && v.class) return v.class; } catch (e) { }
    return null;
}

// ============================================================
// 宽松路径匹配：让 AI 不用记混淆名和后缀
// ============================================================

/** 从一组字段名里找最匹配的（忽略 <x>k__BackingField 包装） */
function __uMatchField(candidates, want) {
    if (!candidates || !candidates.length) return null;
    var w = String(want || '').toLowerCase();

    // 1) 精确
    for (var i = 0; i < candidates.length; i++) {
        if (candidates[i] === want) return candidates[i];
    }
    // 2) 包一层 <x>k__BackingField
    var backed = '<' + want + '>k__BackingField';
    for (var i = 0; i < candidates.length; i++) {
        if (candidates[i] === backed) return candidates[i];
    }
    // 3) 忽略大小写
    for (var i = 0; i < candidates.length; i++) {
        if (String(candidates[i]).toLowerCase() === w) return candidates[i];
    }
    // 4) 去掉 <>/k__BackingField 后比较
    var norm = function (x) {
        return String(x).replace(/^</, '').replace(/>k__BackingField$/, '').toLowerCase();
    };
    for (var i = 0; i < candidates.length; i++) {
        if (norm(candidates[i]) === w) return candidates[i];
    }
    // 5) 子串
    for (var i = 0; i < candidates.length; i++) {
        if (norm(candidates[i]).indexOf(w) >= 0) return candidates[i];
    }
    return null;
}

/** 取某个类的所有字段名 */
function __uFieldNames(cls) {
    var out = [];
    try {
        var fs = cls.fields;
        for (var i = 0; i < fs.length; i++) {
            try { out.push(fs[i].name); } catch (e) { }
        }
    } catch (e) { }
    return out;
}

/** 取某个类的所有方法名 */
function __uMethodNames(cls) {
    var out = [];
    try {
        var ms = cls.methods;
        for (var i = 0; i < ms.length; i++) {
            try { out.push(ms[i].name); } catch (e) { }
        }
    } catch (e) { }
    return out;
}

/** 找静态单例字段：类型名 == 类名的 static 字段 */
function __uFindSingletonField(cls, clsName) {
    try {
        var fs = cls.fields;
        for (var i = 0; i < fs.length; i++) {
            var st = false, tn = '';
            try { st = fs[i].isStatic; } catch (e) { continue; }
            if (!st) continue;
            try { tn = fs[i].type.name; } catch (e) { continue; }
            if (tn === clsName) return fs[i].name;
        }
    } catch (e) { }
    return null;
}

/** 生成候选提示，最多 12 个 */
function __uHint(list, limit) {
    if (!list || !list.length) return '';
    var n = Math.min(list.length, limit || 12);
    var out = [];
    for (var i = 0; i < n; i++) out.push(list[i]);
    return out.join(', ') + (list.length > n ? ' ...（共 ' + list.length + '）' : '');
}

/** 内部：强制按 Obscured 结构写入 */
function __uWriteRawImpl(path, value) {
    var loc = __uSplitPath(path);
    if (!loc) throw new Error('need Class.field syntax');
    var parent = __uResolve(loc.parent);
    if (!parent || parent.isClass) throw new Error('parent not writable');

    var pobj = parent.value;
    if (!pobj || !pobj.handle) throw new Error('parent has no handle');

    var clsOfP = __uClsOf(pobj);
    var availNames = clsOfP ? __uFieldNames(clsOfP) : [];
    var realField = __uMatchField(availNames, loc.field);
    if (!realField) throw new Error('field ' + loc.field + ' not found');

    var fld = pobj.field(realField);
    var ftype = '';
    try { ftype = fld.type.name; } catch (e) { }
    var foff = -1;
    try { foff = fld.offset; } catch (e) { }
    if (foff < 0) throw new Error('cannot get field offset');

    var is64 = ftype.indexOf('Long') >= 0;
    return __uWriteObscured(pobj.handle.add(foff), is64, value);
}

/** 记录一次操作到结构化追踪 */
function __uTrace(op, path, extra) {
    if (!__SHARED.traceOn) return;
    var e = { op: op, path: path };
    if (extra) {
        for (var k in extra) {
            if (extra.hasOwnProperty(k)) e[k] = extra[k];
        }
    }
    __SHARED.trace.push(e);
    if (__SHARED.trace.length > 500) __SHARED.trace.shift();
}

/** 取出并清空追踪记录 */
function __uTakeTrace() {
    var t = __SHARED.trace.slice();
    __SHARED.trace.length = 0;
    return t;
}

function __uResolve(path, opts) {
    __uBuild();
    opts = opts || {};

    var parts = [];
    var cur = '';
    var depth = 0;
    for (var i = 0; i < path.length; i++) {
        var ch = path[i];
        if (ch === '<') depth++;
        else if (ch === '>') depth--;
        if (ch === '.' && depth === 0 && cur !== '') { parts.push(cur); cur = ''; }
        else if (ch === '.' && depth === 0) { /* 跳过连续点 */ }
        else cur += ch;
    }
    if (cur) parts.push(cur);
    if (!parts.length) throw new Error('empty path');

    // ---- 类 ----
    var entry = __uFindClass(parts[0]);
    if (!entry) {
        var hint = [];
        var q = String(parts[0]).toLowerCase();
        for (var i = 0; i < __U.classes.length && hint.length < 12; i++) {
            if (__U.classes[i].name.toLowerCase().indexOf(q) >= 0) hint.push(__U.classes[i].name);
        }
        throw new Error('class not found: ' + parts[0] +
                        (hint.length ? ' | 候选: ' + __uHint(hint) : ''));
    }

    var node = { value: null, type: entry.fullName, isClass: true, cls: entry.cls };

    for (var pi = 1; pi < parts.length; pi++) {
        var seg = parts[pi];
        if (!seg) continue;

        // ---- 数组下标 ----
        var mArr = seg.match(/^\[(\d+)\]$/);
        if (mArr) {
            if (node.isClass) throw new Error('cannot index a class: ' + path);
            var idx = parseInt(mArr[1]);
            var elem = null;
            try { elem = node.value.elements[idx]; } catch (e) { }
            if (!elem) throw new Error('array index ' + idx + ' out of range');
            node = { value: elem, type: __uTypeOf(elem), isClass: false, cls: __uClsOf(elem) };
            continue;
        }

        // ---- 方法调用 ----
        var mCall = seg.match(/^(\w+)\(\)$/);
        if (mCall && !node.isClass) {
            var mname = mCall[1];
            var mn = __uMethodNames(node.cls || node.value.class);
            var realM = mname;
            if (mn.indexOf(mname) < 0) {
                var mm = __uMatchField(mn, mname);
                if (mm) realM = mm;
            }
            try {
                var v = node.value.method(realM).invoke();
                node = { value: v, type: __uTypeOf(v), isClass: false, cls: __uClsOf(v) };
            } catch (e) {
                throw new Error('call ' + mname + ' failed: ' + e.message +
                                (mn.length ? ' | 可用方法: ' + __uHint(mn) : ''));
            }
            continue;
        }

        // ---- 字段 ----
        var fieldName = seg;

        if (node.isClass) {
            // 静态字段解析
            var names = __uFieldNames(node.cls);

            // 1) 先按静态字段名匹配
            var real = null;
            for (var si = 0; si < names.length; si++) {
                var fobj = null;
                try { fobj = node.cls.field(names[si]); } catch (e) { continue; }
                var isStatic = false;
                try { isStatic = fobj.isStatic; } catch (e) { }
                if (!isStatic) continue;
                if (__uMatchField([names[si]], fieldName)) { real = names[si]; break; }
            }

            var fv = null;
            if (real) {
                try { fv = node.cls.field(real).value; } catch (e) { fv = null; }
                node = { value: fv, type: __uTypeOf(fv), isClass: false, cls: __uClsOf(fv) };
                continue;
            }

            // 2) 静态字段里没有 → 自动取单例实例，在实例上找
            var singletonName = __uFindSingletonField(node.cls, node.type);
            if (!singletonName) singletonName = __uFindSingletonField(node.cls, node.cls.name);

            if (singletonName) {
                var inst = null;
                try { inst = node.cls.field(singletonName).value; } catch (e) { inst = null; }
                if (inst) {
                    var instCls = __uClsOf(inst) || node.cls;
                    var instNames = __uFieldNames(instCls);
                    var realInst = __uMatchField(instNames, fieldName);
                    if (realInst) {
                        var iv = null;
                        try { iv = inst.field(realInst).value; } catch (e) { iv = null; }
                        node = { value: iv, type: __uTypeOf(iv), isClass: false, cls: __uClsOf(iv) };
                        continue;
                    }
                    // 实例上也没有 → 报错（给出实例字段）
                    throw new Error('field ' + fieldName + ' not found on ' + node.type +
                                    ' (通过单例 ' + singletonName + ')' +
                                    (instNames.length ? ' | 字段: ' + __uHint(instNames) : ''));
                }
            }

            throw new Error('static field ' + fieldName + ' not found on ' + node.type +
                            (names.length ? ' | 静态字段: ' + __uHint(names) : ''));
        } else {
            if (!node.value) throw new Error('null object before .' + fieldName);

            var cls2 = node.cls || (function () { try { return node.value.class; } catch (e) { return null; } })();
            var names2 = cls2 ? __uFieldNames(cls2) : [];
            var real2 = __uMatchField(names2, fieldName);

            var raw = null;
            if (real2) {
                try { raw = node.value.field(real2).value; } catch (e) {
                    throw new Error('field ' + real2 + ' read failed: ' + e.message);
                }
            } else {
                throw new Error('field ' + fieldName + ' not found' +
                                (node.type ? ' on ' + node.type : '') +
                                (names2.length ? ' | 字段: ' + __uHint(names2) : ''));
            }
            node = { value: raw, type: __uTypeOf(raw), isClass: false, cls: __uClsOf(raw) };
        }
    }
    return node;
}

// ============================================================
// 对外 API
// ============================================================
globalThis.U = {
    build: function () { __uBuild(); return { classes: __U.count }; },

    findClass: function (name) {
        var e = __uFindClass(name);
        if (!e) return null;
        return { name: e.name, fullName: e.fullName, ns: e.ns, assembly: e.assembly };
    },

    findClasses: function (query, limit) {
        __uBuild();
        var q = (query || '').toLowerCase();
        var out = [];
        for (var i = 0; i < __U.classes.length && out.length < (limit || 100); i++) {
            var e = __U.classes[i];
            if (q && e.fullName.toLowerCase().indexOf(q) < 0) continue;
            out.push({ name: e.name, fullName: e.fullName, assembly: e.assembly });
        }
        return out;
    },

    findFields: function (fieldName, typeHint) {
        return __uFindClassesByField(fieldName, typeHint);
    },

    /** 找单例：静态字段类型 == 自身类名 */
    findSingletons: function (filter) {
        __uBuild();
        var out = [];
        var q = (filter || '').toLowerCase();
        for (var i = 0; i < __U.classes.length; i++) {
            var e = __U.classes[i];
            if (q && e.name.toLowerCase().indexOf(q) < 0) continue;
            var fs;
            try { fs = e.cls.fields; } catch (err) { continue; }
            for (var k = 0; k < fs.length; k++) {
                var st = false, tn = '', fn = '';
                try { st = fs[k].isStatic; } catch (err) { }
                if (!st) continue;
                try { tn = fs[k].type.name; } catch (err) { }
                if (tn !== e.name) continue;
                try { fn = fs[k].name; } catch (err) { }
                out.push({ cls: e.name, fullName: e.fullName, field: fn });
            }
        }
        return out;
    },

    /** 读任意路径（Obscured 自动解密，结果进结构化追踪） */
    read: function (path) {
        try {
            var loc = __uSplitPath(path);

            // 有父对象 → 走偏移直读（最稳）
            if (loc) {
                try {
                    var parent = __uResolve(loc.parent);
                    if (parent && !parent.isClass && parent.value && parent.value.handle) {
                        var r = __uReadByOffset(parent.value, loc.field);
                        __uTrace('read', path, { value: r.value, type: r.type });
                        return r.value;
                    }
                } catch (e) { }
            }

            // 退化：整路径解析
            var node = __uResolve(path);
            if (!node || node.value === null || node.value === undefined) {
                __uTrace('read', path, { value: null, error: 'null' });
                return null;
            }
            var v = __uUnwrap(node.value, node.type);
            __uTrace('read', path, { value: v, type: node.type });
            return v;
        } catch (e) {
            __uTrace('read', path, { error: e.message });
            throw e;
        }
    },

    write: function (path, value) {
        try {
            return __uWriteImpl(path, value);
        } catch (e) {
            __uTrace('write', path, { value: value, ok: false, error: e.message });
            throw e;
        }
    },

    writeRaw: function (path, value) {
        var r = __uWriteRawImpl(path, value);
        __uTrace('writeRaw', path, { value: value, ok: r });
        return r;
    },

    __uWriteImpl: function (path, value, directObj) {
        var loc = __uSplitPath(path);
        if (!loc) throw new Error('need Class.field syntax');

        // 走「父对象 + 字段偏移」，这是唯一稳定的路径：
        // Il2Cpp.ValueType 包装的 handle 不是值类型数据本身
        var pobj;
        if (directObj) {
            pobj = directObj;
        } else {
            var parent = __uResolve(loc.parent);
            if (!parent || parent.isClass) throw new Error('parent not writable (static?)');
            pobj = parent.value;
        }
        if (!pobj || !pobj.handle) throw new Error('parent has no handle');

        // 取字段描述（含 offset / type）—— 宽松匹配字段名
        var clsOfP = __uClsOf(pobj);
        var availNames = clsOfP ? __uFieldNames(clsOfP) : [];
        var realField = __uMatchField(availNames, loc.field);
        if (!realField) {
            throw new Error('field ' + loc.field + ' not found' +
                            (availNames.length ? ' | 字段: ' + __uHint(availNames) : ''));
        }
        var fld = null;
        try { fld = pobj.field(realField); } catch (e) {
            throw new Error('field ' + realField + ' not found');
        }

        var ftype = '';
        try { ftype = fld.type.name; } catch (e) { }
        var foff = -1;
        try { foff = fld.offset; } catch (e) { }
        if (foff < 0) throw new Error('cannot get field offset');

        var dataPtr = pobj.handle.add(foff);

        // Obscured：重算 XOR
        if (__uIsObscured(ftype)) {
            var is64 = ftype.indexOf('Long') >= 0;
            if (__uWriteObscured(dataPtr, is64, value)) {
                return { ok: true, mode: 'obscured', type: ftype, offset: foff };
            }
            return { ok: false, mode: 'obscured', type: ftype, error: 'write failed' };
        }

        // 普通类型：按 size 直写
        var okRaw = false, rawErr = '';
        try { __uWriteSimplePtr(dataPtr, ftype, value); okRaw = true; }
        catch (e) { rawErr = e.message; }

        if (okRaw) return { ok: true, mode: 'raw', type: ftype, offset: foff };

        // 兜底：bridge setter
        try {
            pobj.field(realField).value = value;
            return { ok: true, mode: 'bridge', type: ftype, offset: foff };
        } catch (e2) {
            return { ok: false, mode: 'none', type: ftype, error: rawErr + ' | ' + e2.message };
        }
    },

/**
     * 调用方法
     * path 形如 'Class.staticField.mObj.methodName'
     * args 是 JS 值数组
     */
    /**
     * 调用方法
     * @param path  Class.singleton.method 或 Class.staticMethod
     * @param args  参数数组
     * @param opts  { onMainThread: true } 走 Java 主线程调度
     */
    call: function (path, args, opts) {
        var loc = __uSplitPath(path);
        if (!loc) throw new Error('need ...method syntax');

        args = args || [];
        opts = opts || {};

        var parent = __uResolve(loc.parent);
        if (!parent) throw new Error('parent not resolvable');

        var target = parent.isClass ? parent.cls : parent.value;
        var m = target.method(loc.field);

        if (opts.onMainThread) {
            return __uCallOnMainThread(m, args, loc.field);
        }

        var ret;
        if (args.length === 0) ret = m.invoke();
        else ret = m.invoke.apply(m, args);

        return __uUnwrap(ret, __uTypeOf(ret));
    },

    /**
     * 按模块偏移直接调 Native 函数（不走 il2cpp 反射）
     * @param opts {
     *   module:    模块名，默认 libil2cpp.so
     *   offset:    模块内偏移，如 0x1234
     *   address:   绝对地址（优先于 offset）
     *   retType:   返回类型，默认 void
     *   argTypes:  参数类型数组，如 ["int","pointer"]
     *   argValues: 参数值数组
     *   callCount: 调用次数，默认 1
     *   interval:  间隔 ms，默认 0
     * }
     */
    nativeCall: function (opts) {
        opts = opts || {};
        var modName = opts.module || 'libil2cpp.so';
        var retType = opts.retType || 'void';
        var argTypes = opts.argTypes || [];
        var argValues = opts.argValues || [];
        var callCount = opts.callCount || 1;
        var interval = opts.interval || 0;

        var addr;
        if (opts.address) {
            addr = ptr(opts.address);
        } else {
            if (opts.offset === undefined || opts.offset === null) {
                throw new Error('need address or offset');
            }
            var mod = Process.findModuleByName(modName);
            if (!mod) throw new Error('module not found: ' + modName);
            addr = mod.base.add(ptr(opts.offset));
        }

        // 参数值转换
        var conv = [];
        for (var i = 0; i < argValues.length; i++) {
            var t = argTypes[i] || 'pointer';
            var v = argValues[i];
            if (t === 'pointer' || t === 'void*') conv.push(ptr(String(v)));
            else if (t === 'int') conv.push(parseInt(v));
            else if (t === 'uint') conv.push(parseInt(v) >>> 0);
            else if (t === 'long') conv.push(int64(String(v)));
            else if (t === 'float') conv.push(parseFloat(v));
            else if (t === 'double') conv.push(parseFloat(v));
            else conv.push(ptr(String(v)));
        }

        var fn;
        try {
            fn = new NativeFunction(addr, retType, argTypes);
        } catch (e) {
            throw new Error('NativeFunction failed: ' + e.message);
        }

        var results = [];
        for (var n = 0; n < callCount; n++) {
            try {
                var r = fn.apply(null, conv);
                results.push({ n: n + 1, ok: true,
                               ret: (r === undefined) ? null : r.toString() });
            } catch (e) {
                results.push({ n: n + 1, ok: false, error: e.message });
                break;
            }
            if (interval > 0 && n < callCount - 1) {
                // 同步等待（Frida 里用忙等，简单可靠）
                var t0 = Date.now();
                while (Date.now() - t0 < interval) { }
            }
        }

        return { address: addr.toString(), calls: results };
    },

    /** 列出某个类的全部方法签名 */
    methods: function (className) {
        var e = __uFindClass(className);
        if (!e) return null;
        var ms;
        try { ms = e.cls.methods; } catch (err) { return []; }
        var out = [];
        for (var i = 0; i < ms.length; i++) {
            var o = { name: '' };
            try { o.name = ms[i].name; } catch (err) { continue; }
            try { o.static = ms[i].isStatic; } catch (err) { }
            try { o.params = ms[i].parameterCount; } catch (err) { }
            try { o.returnType = ms[i].returnType.name; } catch (err) { }
            try { o.rva = ms[i].relativeVirtualAddress; } catch (err) { }
            out.push(o);
        }
        return out;
    },

    // ============================================================
    // Hook：拦截方法调用，抓参数
    // 状态存在 globalThis.__SHARED，跨脚本存活
    // ============================================================
    get hooks() { return __SHARED.hooks; },

    /**
     * 挂 Hook
     * @param path      'Class.method' 或 'Class.singleton.method'
     * @param opts      { onEnter: 'params'|'backtrace'|'none', onLeave: bool, keep: bool }
     * @param tag       日志标签
     * @returns { ok, id, addr, tag }
     */
    hook: function (path, opts, tag) {
        opts = opts || {};
        tag = tag || ('hook_' + (U.hooks.length + 1));

        var loc = __uSplitPath(path);
        if (!loc) throw new Error('need Class.method syntax');

        var entry = __uFindClass(loc.parent);
        if (!entry) throw new Error('class not found: ' + loc.parent);

        var m;
        try { m = entry.cls.method(loc.field); } catch (e) {
            throw new Error('method ' + loc.field + ' not found on ' + loc.parent);
        }

        var addr = m.virtualAddress;
        var id = ++__SHARED.hookSeq;

        var listener = Interceptor.attach(addr, {
            onEnter: function (args) {
                var line = '[' + tag + '] enter';
                try {
                    var pc = 0;
                    try { pc = m.parameterCount; } catch (e) { }
                    var pieces = [];
                    for (var i = 0; i < pc && i < 8; i++) {
                        var v;
                        try {
                            // 指针参数尝试解成对象信息
                            if (typeof opts.resolvePtr === 'function') {
                                v = opts.resolvePtr(args[i], i) || args[i].toString();
                            } else {
                                v = args[i].toString();
                            }
                        } catch (e) { v = '?'; }
                        pieces.push('a' + i + '=' + v);
                    }
                    line += ' @' + this.returnAddress + ' ' + pieces.join(' ');

                    // 调用栈回溯
                    if (opts.backtrace) {
                        var depth = typeof opts.backtrace === 'number' ? opts.backtrace : 6;
                        try {
                            var bt = Thread.backtrace(this.context, Backtracer.ACCURATE);
                            var frames = [];
                            for (var k = 0; k < bt.length && k < depth; k++) {
                                var nm = '';
                                try { nm = __uAddrToName(bt[k]); }
                                catch (e4) { nm = bt[k].toString() + '(sym-err)'; }
                                frames.push(nm);
                            }
                            line += '\n    <- ' + frames.join('\n    <- ');
                        } catch (e3) {
                            line += ' [backtrace failed: ' + (e3 && e3.message ? e3.message : String(e3)) + ']';
                        }
                    }
                } catch (e) {
                    line += ' <' + e.message + '>';
                }
                console.log(line);
                this.__t = tag;
            },
            onLeave: function (retval) {
                if (opts.onLeave === false) return;
                var v = '?';
                try { v = retval.toString(); } catch (e) { }
                console.log('[' + tag + '] leave ret=' + v);
            }
        });

        var rec = { id: id, tag: tag, path: path, addr: addr.toString(), listener: listener,
                    detach: function () { try { listener.detach(); } catch (e) { } } };
        __SHARED.hooks.push(rec);
        return { ok: true, id: id, addr: addr.toString(), tag: tag,
                 params: (function () { try { return m.parameterCount; } catch (e) { return -1; } })() };
    },

    /** 移除 Hook */
    unhook: function (id) {
        if (id === 0 || id === undefined) {
            var n = __SHARED.hooks.length;
            while (__SHARED.hooks.length) __SHARED.hooks.pop().detach();
            return { ok: true, removed: 'all', count: n };
        }
        for (var i = 0; i < __SHARED.hooks.length; i++) {
            if (__SHARED.hooks[i].id === id) {
                __SHARED.hooks[i].detach();
                __SHARED.hooks.splice(i, 1);
                return { ok: true, removed: id };
            }
        }
        return { ok: false, error: 'no such hook: ' + id };
    },

    /** 列出所有 Hook */
    listHooks: function () {
        var out = [];
        for (var i = 0; i < __SHARED.hooks.length; i++) {
            var h = __SHARED.hooks[i];
            out.push({ id: h.id, tag: h.tag, path: h.path, addr: h.addr });
        }
        return out;
    },

    // ============================================================
    // 内存扫描
    // ============================================================

    /** 扫描结果缓存（跨脚本存活） */
    get scanHits() { return __SHARED.scanHits; },
    set scanHits(v) { __SHARED.scanHits = v; },

    /**
     * 按值扫描内存
     * @param value      目标值（字符串形式）
     * @param opts       { type: 'i32'|'i64'|'f32'|'f64'|'u32'|'u64', max: 200, ranges: 'rw'|'all' }
     */
    scan: function (value, opts) {
        opts = opts || {};
        var type = opts.type || 'i32';
        var max = opts.max || 200;

        var pattern;
        var sv = String(value);
        switch (type) {
            case 'i8':  pattern = Math.abs(parseInt(sv)) & 0xFF; break;
            case 'i32': case 'u32': pattern = parseInt(sv); break;
            case 'i64': case 'u64': pattern = sv; break;
            case 'f32': pattern = parseFloat(sv); break;
            case 'f64': pattern = parseFloat(sv); break;
            default: throw new Error('bad type: ' + type);
        }

        var ranges = [];
        var all = Process.enumerateRanges('r--');
        for (var i = 0; i < all.length; i++) {
            var r = all[i];
            if (r.protection !== 'rw-' && r.protection !== 'rwx') continue;
            ranges.push(r);
        }

        var hits = [];
        for (var i = 0; i < ranges.length && hits.length < max; i++) {
            try {
                var found = Memory.scanSync(ranges[i].base, ranges[i].size, __uPatternOf(type, pattern));
                for (var k = 0; k < found.length && hits.length < max; k++) {
                    var a = found[k].address;
                    hits.push({ address: a.toString(),
                                read: __uReadAt(a, type) });
                }
            } catch (e) { }
        }
        __SHARED.scanHits = hits;
        return { count: hits.length, type: type, value: sv, hits: hits.slice(0, 50) };
    },

    /** 再次过滤已扫描到的结果（数值变化后缩小范围） */
    refine: function (value, opts) {
        opts = opts || {};
        var type = opts.type || 'i32';
        var out = [];
        var prev = __SHARED.scanHits;
        for (var i = 0; i < prev.length; i++) {
            var h = prev[i];
            var a = ptr(h.address);
            var cur = __uReadAt(a, type);
            if (String(cur) === String(value)) out.push({ address: h.address, read: cur });
        }
        __SHARED.scanHits = out;
        return { count: out.length, type: type, hits: out.slice(0, 50) };
    },

    /** 列出缓存中的扫描结果 */
    hits: function () {
        var h = __SHARED.scanHits;
        return { count: h.length, hits: h.slice(0, 100) };
    },

    /** 写内存地址 */
    poke: function (address, value, type) {
        var a = ptr(address);
        __uWriteAt(a, value, type || 'i32');
        return { ok: true, address: address, value: String(value), type: type || 'i32' };
    },

    // ============================================================
    // 原生对象与字符串
    // ============================================================

    /** 把裸指针包装成可读对象 */
    obj: function (handle) { return __uObj(handle); },

    /** 造 managed string（调用 System.String 参数时用） */
    str: function (text) { return __uStr(text); },

    /** 值类型包装 */
    val: function (handle, cls) { return __uVal(handle, cls); },

    /**
     * 从裸指针直接读字段
     * @param handle 对象指针
     * @param field  字段名（宽松匹配）
     */
    readAt: function (handle, field) {
        try {
            var o = __uObj(handle);
            if (!o) throw new Error('cannot wrap handle: ' + handle);
            var cls = null;
            try { cls = o.class; } catch (e) { }
            var names = cls ? __uFieldNames(cls) : [];
            var real = __uMatchField(names, field);
            if (!real) {
                throw new Error('field ' + field + ' not found' +
                                (names.length ? ' | 字段: ' + __uHint(names) : ''));
            }
            var r = __uReadByOffset(o, real);
            __uTrace('readAt', String(handle) + '.' + field, { value: r.value, type: r.type });
            return r.value;
        } catch (e) {
            __uTrace('readAt', String(handle) + '.' + field, { error: e.message });
            throw e;
        }
    },

    /**
     * 从裸指针直接写字段
     */
    writeAt: function (handle, field, value) {
        try {
            var o = __uObj(handle);
            if (!o) throw new Error('cannot wrap handle: ' + handle);
            var cls = null;
            try { cls = o.class; } catch (e) { }
            var names = cls ? __uFieldNames(cls) : [];
            var real = __uMatchField(names, field);
            if (!real) throw new Error('field ' + field + ' not found');
            // 复用 write 的偏移写入逻辑
            return __uWriteImpl(field, value, o);
        } catch (e) {
            __uTrace('writeAt', String(handle) + '.' + field, { error: e.message });
            throw e;
        }
    },

    /**
     * 枚举某个类的所有实例（扫描 GC 堆）
     * 注意：frida-il2cpp-bridge 0.14 没有 instances，
     * 这里走 Il2Cpp.gc.choose / 单例兜底。
     */
    instances: function (className, limit) {
        limit = limit || 50;
        var e = __uFindClass(className);
        if (!e) throw new Error('class not found: ' + className);

        // 1) 先找单例
        var single = __uFindSingletonField(e.cls, e.name);
        if (single) {
            var inst = null;
            try { inst = e.cls.field(single).value; } catch (x) { }
            if (inst) {
                return { source: 'singleton:' + single, count: 1,
                         items: [{ handle: inst.handle.toString() }] };
            }
        }

        // 2) 扫 GC
        var gcErr = '';
        try {
            if (Il2Cpp.gc && typeof Il2Cpp.gc.choose === 'function') {
                var out = [];
                var it = Il2Cpp.gc.choose(e.cls);
                it.forEach(function (o) {
                    if (out.length < limit) {
                        var h = '';
                        try { h = o.handle.toString(); } catch (x) { }
                        if (h) out.push({ handle: h });
                    }
                });
                if (out.length > 0) {
                    return { source: 'gc', count: out.length, items: out };
                }
            } else {
                gcErr = 'Il2Cpp.gc.choose 不可用';
            }
        } catch (x) {
            gcErr = x.message;
        }

        // 3) 兜底：从已知单例的字段里找该类型的引用
        try {
            var found = [];
            var seen = {};
            for (var i = 0; i < __U.classes.length && found.length < limit; i++) {
                var ce = __U.classes[i];
                var singleField = __uFindSingletonField(ce.cls, ce.name);
                if (!singleField) continue;
                var holder = null;
                try { holder = ce.cls.field(singleField).value; } catch (x) { continue; }
                if (!holder) continue;

                var hcls = __uClsOf(holder);
                var hnames = hcls ? __uFieldNames(hcls) : [];
                for (var k = 0; k < hnames.length; k++) {
                    var v = null;
                    try { v = holder.field(hnames[k]).value; } catch (x) { continue; }
                    if (!v) continue;
                    var tn = __uTypeOf(v);
                    if (tn !== e.name && tn !== e.fullName) continue;
                    var hh = '';
                    try { hh = v.handle.toString(); } catch (x) { continue; }
                    if (!hh || seen[hh]) continue;
                    seen[hh] = 1;
                    found.push({ handle: hh, via: ce.name + '.' + hnames[k] });
                    if (found.length >= limit) break;
                }
            }
            if (found.length > 0) {
                return { source: 'field-scan', count: found.length, items: found };
            }
        } catch (x) { }

        return { source: 'none', count: 0, items: [],
                 note: '无单例、GC 扫描为空' + (gcErr ? '（' + gcErr + '）' : '') };
    },

    // ============================================================
    // 数组操作
    // ============================================================

    arr: {
        /** 数组长度 */
        len: function (handle) {
            var a = __uArr(handle);
            if (!a) throw new Error('cannot wrap array: ' + handle);
            return a.length;
        },

        /** 读第 i 个元素（自动解包 Obscured） */
        get: function (handle, index) {
            var a = __uArr(handle);
            if (!a) throw new Error('cannot wrap array: ' + handle);
            var v = a.get(index);
            var t = '';
            try { t = a.elementType.name; } catch (e) { }
            return __uUnwrap(v, t);
        },

        /** 写第 i 个元素 */
        set: function (handle, index, value) {
            var a = __uArr(handle);
            if (!a) throw new Error('cannot wrap array: ' + handle);
            a.set(index, value);
            return true;
        },

        /** 全部元素（最多 limit 个） */
        all: function (handle, limit) {
            var a = __uArr(handle);
            if (!a) throw new Error('cannot wrap array: ' + handle);
            limit = limit || 100;
            var out = [];
            var n = Math.min(a.length, limit);
            var t = '';
            try { t = a.elementType.name; } catch (e) { }
            for (var i = 0; i < n; i++) out.push(__uUnwrap(a.get(i), t));
            return { length: a.length, items: out };
        },

        /**
         * 创建新数组
         * @param type 元素类型名，如 'System.Int32'
         * @param init 初始值数组（可空，只给长度）
         */
        create: function (type, init) {
            var cls = __uElemClass(type);
            if (!cls) throw new Error('element class not found: ' + type);
            var v = (typeof init === 'number') ? init : (init || []);
            var a = Il2Cpp.array(cls, v);
            return a.handle.toString();
        }
    },

    // ============================================================
    // 装箱 / 委托
    // ============================================================

    /**
     * 装箱：把 JS 值包成 object
     * @param value 值
     * @param type  类型名，如 'System.Int32'
     */
    boxed: function (value, type) {
        var t = type || 'int32';

        // bridge 的 Il2Cpp.boxed(value, fridaType) 接受的是 Frida 类型名，
        // 不是 .NET 类型名。这里做双向映射。
        var toFrida = {
            'System.SByte': 'int8',   'sbyte': 'int8',   'int8': 'int8',
            'System.Byte': 'uint8',   'byte': 'uint8',   'uint8': 'uint8',
            'System.Int16': 'int16',  'short': 'int16',  'int16': 'int16',
            'System.UInt16': 'uint16','ushort': 'uint16','uint16': 'uint16',
            'System.Int32': 'int32',  'int': 'int32',    'int32': 'int32',
            'System.UInt32': 'uint32','uint': 'uint32',  'uint32': 'uint32',
            'System.Int64': 'int64',  'long': 'int64',   'int64': 'int64',
            'System.UInt64': 'uint64','ulong': 'uint64', 'uint64': 'uint64',
            'System.Char': 'char',    'char': 'char',
            'System.IntPtr': 'intptr','intptr': 'intptr',
            'System.UIntPtr': 'uintptr','uintptr': 'uintptr',
            'System.Single': 'float', 'float': 'float',
            'System.Double': 'double','double': 'double',
            'System.Boolean': 'bool', 'bool': 'bool'
        };

        var ft = toFrida[t];
        if (!ft) {
            // 不是基元类型 → 尝试按对象类型装箱（bridge 也支持 object 类）
            throw new Error('boxed 只支持基元类型，收到: ' + t +
                            ' | 可用: ' + Object.keys(toFrida).filter(function(k){
                                return k.indexOf('System.') === 0; }).join(', '));
        }

        // 值转换
        var v = value;
        if (ft === 'float' || ft === 'double') {
            v = parseFloat(String(value));
            if (isNaN(v)) throw new Error('cannot convert to ' + ft + ': ' + value);
        } else if (ft === 'bool') {
            var sv = String(value).toLowerCase();
            v = (sv === 'true' || sv === '1');
        } else if (ft === 'int64' || ft === 'uint64') {
            v = ft === 'int64' ? int64(String(value)) : uint64(String(value));
        } else if (ft === 'intptr' || ft === 'uintptr') {
            v = ptr(String(value));
        } else if (ft === 'char') {
            v = String(value).charCodeAt(0);
        } else {
            v = parseInt(String(value), 10);
            if (isNaN(v)) throw new Error('cannot convert to ' + ft + ': ' + value);
        }

        var b = Il2Cpp.boxed(v, ft);
        return b.handle ? b.handle.toString() : String(b);
    },

    /**
     * 从 native 函数地址造委托
     * @param addr          函数地址（字符串或指针）
     * @param delegateClass 委托类型名，如 'System.Action'
     */
    delegate: function (addr, delegateClass) {
        var cls = __uElemClass(delegateClass);
        if (!cls) throw new Error('delegate class not found: ' + delegateClass);
        var fn = NativeFunction ?
            new NativeFunction(ptr(String(addr)), 'void', []) : null;
        if (!fn) throw new Error('NativeFunction unavailable');
        var d = Il2Cpp.delegate(fn, cls);
        return d.handle ? d.handle.toString() : d;
    },

    // ============================================================
    // 类详情（增强版 dump）
    // ============================================================

    /**
     * 详细类信息：父类链、接口、字段、方法、属性
     * @param className  类名
     * @param opts       { fields:true, methods:true, parents:true, interfaces:true }
     */
    describe: function (className, opts) {
        opts = opts || {};
        var wantFields = opts.fields !== false;
        var wantMethods = opts.methods !== false;
        var wantParents = opts.parents !== false;
        var wantIfaces = opts.interfaces !== false;

        try {
            var e = __uFindClass(className);
            if (!e) throw new Error('class not found: ' + className);

            var out = {
                name: e.fullName,
                assembly: e.assembly,
                namespace: e.ns || ''
            };

            // ---- 父类链 ----
            if (wantParents) {
                var chain = [];
                var cur = e.cls;
                var guard = 0;
                while (cur && guard++ < 20) {
                    var pn = '';
                    try { pn = cur.name; } catch (x) { break; }
                    chain.push(pn);
                    try { cur = cur.parent; } catch (x) { break; }
                    if (cur && cur.handle.isNull()) break;
                }
                out.parents = chain;
            }

            // ---- 接口 ----
            if (wantIfaces) {
                var ifaces = [];
                try {
                    var ic = e.cls.interfaces;
                    for (var i = 0; i < ic.length; i++) {
                        var iname = '';
                        try { iname = ic[i].name; } catch (x) { continue; }
                        ifaces.push(iname);
                    }
                } catch (x) { }
                out.interfaces = ifaces;
            }

            // ---- 类型标志 ----
            try { out.isEnum = e.cls.isEnum; } catch (x) { }
            try { out.isValueType = e.cls.isValueType; } catch (x) { }
            try { out.isAbstract = e.cls.isAbstract; } catch (x) { }
            try { out.instanceSize = e.cls.instanceSize; } catch (x) { }

            // ---- 字段 ----
            if (wantFields) {
                var fs = __uFieldNames(e.cls);
                var fdetail = [];
                for (var k = 0; k < fs.length; k++) {
                    var fd = { name: fs[k] };
                    try {
                        var fo = e.cls.field(fs[k]);
                        try { fd.type = fo.type.name; } catch (x) { }
                        try { fd.offset = fo.offset; } catch (x) { }
                        try { fd.isStatic = fo.isStatic; } catch (x) { }
                    } catch (x) { }
                    fdetail.push(fd);
                }
                out.fieldCount = fdetail.length;
                out.fields = fdetail;
            }

            // ---- 方法 ----
            if (wantMethods) {
                var ms = [];
                try { ms = e.cls.methods; } catch (x) { }
                var mdetail = [];
                for (var j = 0; j < ms.length; j++) {
                    var md = { name: '' };
                    try { md.name = ms[j].name; } catch (x) { continue; }
                    try { md.params = ms[j].parameterCount; } catch (x) { }
                    try { md.rva = '0x' + (ms[j].relativeVirtualAddress >>> 0).toString(16); } catch (x) { }
                    try { md.isStatic = ms[j].isStatic; } catch (x) { }
                    try { md.returnType = ms[j].returnType.name; } catch (x) { }
                    mdetail.push(md);
                }
                out.methodCount = mdetail.length;
                out.methods = mdetail;
            }

            return out;
        } catch (e) {
            return { error: e.message };
        }
    },

    // ============================================================
    // 交叉引用（找谁调用了某个方法）
    // ============================================================

    /**
     * 扫描 .text 中的 BL 指令，找出调用目标方法的位置
     *
     * ARM64 BL 编码：
     *   31..26 = 100101
     *   25..0  = imm26 (偏移 / 4，符号扩展到 28 位)
     *
     * @param path      目标方法路径 Class.Method
     * @param method    'il2cpp'（只扫 libil2cpp.so）或 true（全进程）
     * @param limit     最多返回多少条
     */
    xref: function (path, limit) {
        limit = limit || 50;
        try {
            // ---- 1) 解析目标方法地址 ----
            var loc = __uSplitPath(path);
            if (!loc) throw new Error('need Class.Method');

            var entry = __uFindClass(loc.parent);
            if (!entry) throw new Error('class not found: ' + loc.parent);

            var m = null;
            try { m = entry.cls.method(loc.field); } catch (e) {
                throw new Error('method not found: ' + loc.field);
            }

            var targetAddr = m.virtualAddress;
            // 解跳板
            if (targetAddr.readU32() === 0x58000051) {
                targetAddr = targetAddr.add(8).readPointer();
            }

            // ---- 2) 扫模块的 .text ----
            var mod = Process.findModuleByAddress(targetAddr);
            if (!mod) throw new Error('module not found');

            var modStart = mod.base;
            var modEnd = mod.base.add(mod.size);

            var hits = [];
            var scanned = 0;

            // 逐 4 字节扫（ARM64 指令对齐）
            var cur = modStart;
            while (cur.compare(modEnd) < 0 && hits.length < limit) {
                var insn;
                try { insn = cur.readU32(); } catch (e) {
                    // 不可读页，跳过 4KB
                    cur = cur.add(4096);
                    continue;
                }
                scanned++;

                // BL: 0x94000000 掩码
                if ((insn & 0xFC000000) === 0x94000000) {
                    var imm26 = insn & 0x03FFFFFF;
                    // 符号扩展 26 位 -> 28 位，左移 2
                    if (imm26 & 0x02000000) imm26 = imm26 - 0x04000000;
                    var tgt = cur.add(imm26 * 4);

                    if (tgt.equals(targetAddr)) {
                        var off = cur.sub(mod.base);
                        hits.push({
                            addr: cur.toString(),
                            module: mod.name,
                            rva: '0x' + off.toString(16)
                        });
                    }
                }

                cur = cur.add(4);
                if (scanned > 8000000) break;   // 防止卡死（~32MB）
            }

            return {
                target: targetAddr.toString(),
                module: mod.name,
                scannedInstr: scanned,
                count: hits.length,
                hits: hits
            };
        } catch (e) {
            return { error: e.message };
        }
    },

    // ============================================================
    // 场景对象枚举（GameObject / Transform / 任意类）
    // ============================================================

    /**
     * 枚举场景对象
     * @param className  类名，默认 UnityEngine.GameObject
     * @param withPos    是否附带世界坐标（仅 GameObject/Transform 有效）
     * @param limit      最大返回数量
     */
    scene: function (className, withPos, limit) {
        className = className || 'UnityEngine.GameObject';
        limit = limit || 100;

        try {
            var entry = __uFindClass(className);
            if (!entry) throw new Error('class not found: ' + className);

            // 三级查找：单例 → liveness API → GC
            var objects = [];

            // 1) 尝试 il2cpp liveness calculation（最完整）
            try {
                if (typeof Il2Cpp.exports === 'object' &&
                    Il2Cpp.exports.unityLivenessCalculationBegin) {
                    var arr = [];
                    Il2Cpp.exports.unityLivenessCalculationBegin(
                        entry.cls, 0,
                        new NativeCallback(function (ptr, size, ud) {
                            // ptr 是 Il2CppObject** 数组
                        }, 'void', ['pointer', 'int', 'pointer']),
                        ptr(0), ptr(0), ptr(0));
                }
            } catch (e) { }

            // 2) GC 扫描（可靠）
            try {
                if (Il2Cpp.gc && typeof Il2Cpp.gc.choose === 'function') {
                    var it = Il2Cpp.gc.choose(entry.cls);
                    it.forEach(function (o) {
                        if (objects.length < limit) objects.push(o);
                    });
                }
            } catch (e) { }

            var out = [];
            for (var i = 0; i < objects.length; i++) {
                var o = objects[i];
                var item = { handle: '' };
                try { item.handle = o.handle.toString(); } catch (e) { continue; }

                // 取名字
                try {
                    var n = o.method('get_name').invoke();
                    item.name = n ? String(n) : '';
                } catch (e) { }

                // 取坐标
                if (withPos) {
                    try {
                        var tf = o.method('get_transform').invoke();
                        if (tf) {
                            var pos = tf.method('get_position').invoke();
                            if (pos) {
                                var p = pos.handle ? pos.handle : pos;
                                item.pos = {
                                    x: p.readFloat(),
                                    y: p.add(4).readFloat(),
                                    z: p.add(8).readFloat()
                                };
                            }
                        }
                    } catch (e) { }
                }

                out.push(item);
            }

            return { source: 'gc', count: out.length, items: out };
        } catch (e) {
            return { error: e.message };
        }
    },

    // ============================================================
    // 世界坐标 → 屏幕坐标
    // ============================================================

    /**
     * 世界坐标转屏幕坐标
     * @param wx, wy, wz  世界坐标
     * @returns { x, y, z, onScreen }  z>0 表示在相机前方
     */
    w2s: function (wx, wy, wz, camHandle) {
        try {
            // ---- 1) 准备（只做一次）----
            if (!__SHARED.w2s) {
                // 找相机
                var cam = null;
                try {
                    var it = Il2Cpp.gc.choose(__uFindClass('UnityEngine.Camera').cls);
                    it.forEach(function (o) { if (!cam) cam = o; });
                } catch (e) { }
                if (!cam) throw new Error('no camera available');

                // 找 WorldToScreenPoint(Vector3, Eye)
                var ms = cam.class.methods;
                var m = null;
                for (var i = 0; i < ms.length; i++) {
                    var n = ''; try { n = ms[i].name; } catch (e) { continue; }
                    if (n !== 'WorldToScreenPoint') continue;
                    var pc = 0; try { pc = ms[i].parameterCount; } catch (e) { }
                    if (pc === 2) { m = ms[i]; break; }
                }
                if (!m) throw new Error('WorldToScreenPoint(Vector3,Eye) not found');

                var addr = m.virtualAddress;
                if (addr.readU32() === 0x58000051) addr = addr.add(8).readPointer();

                var FN = new NativeFunction(addr, 'void',
                        ['pointer', 'float', 'float', 'float', 'int']);

                // 长期 hook：每次调用后把 Vector3 返回值存到共享区
                var slot = { x: 0, y: 0, z: 0, has: false };
                var listener = Interceptor.attach(addr, {
                    onLeave: function (r) {
                        try {
                            slot.x = this.context.s0;
                            slot.y = this.context.s1;
                            slot.z = this.context.s2;
                            slot.has = true;
                        } catch (e) { }
                    }
                });

                __SHARED.w2s = { fn: FN, cam: cam, slot: slot, listener: listener };
            }

            var W = __SHARED.w2s;

            // 允许临时换相机
            var target = camHandle ? __uObj(camHandle) : W.cam;
            if (!target) throw new Error('camera unavailable');

            // ---- 2) 调用 ----
            W.slot.has = false;
            W.fn(target.handle, wx, wy, wz, 0);

            if (!W.slot.has) {
                return { error: '返回值未捕获（hook 未触发）' };
            }

            return {
                x: W.slot.x,
                y: W.slot.y,
                z: W.slot.z,
                onScreen: W.slot.z < 0,      // Unity: 负 z 表示在相机前方
                cam: target.handle ? target.handle.toString() : '?'
            };
        } catch (e) {
            return { error: e.message };
        }
    },

    // ============================================================
    // 运行时辅助
    // ============================================================

    /** 手动触发 GC（清理创建的临时 string/array） */
    gc: function () {
        var errs = [];
        // 尝试多种签名
        try { Il2Cpp.gc.collect(0); return { ok: true, mode: 'collect(0)' }; }
        catch (e) { errs.push('collect(0): ' + e.message); }
        try { Il2Cpp.gc.collect(); return { ok: true, mode: 'collect()' }; }
        catch (e) { errs.push('collect(): ' + e.message); }
        try { Il2Cpp.exports.gc_collect(function () {}); return { ok: true, mode: 'exports' }; }
        catch (e) { errs.push('exports: ' + e.message); }
        return { ok: false, errors: errs };
    },

    /** 当前主线程信息 */
    mainThread: function () {
        try {
            var t = Il2Cpp.mainThread;
            return { threadId: t.threadId, handle: String(t.handle) };
        } catch (e) {
            return { error: e.message };
        }
    },

    /** 打开异常监听，捕获 Unity 侧 C# 异常 */
    attachException: function (tag) {
        tag = tag || 'exception';
        try {
            if (globalThis.__EXC_HOOKED) return { ok: true, note: 'already attached' };
            Il2Cpp.installExceptionListener(function (e) {
                var msg = '';
                try { msg = e.message; } catch (x) { msg = String(e); }
                console.log('[' + tag + '] ' + msg);
            });
            globalThis.__EXC_HOOKED = true;
            return { ok: true };
        } catch (e) {
            return { ok: false, error: e.message };
        }
    },

    /** 取出本次执行的读写追踪（调用后清空） */
    trace: function () { return __uTakeTrace(); },

    /** 开启/关闭追踪 */
    setTrace: function (on) { __SHARED.traceOn = !!on; return __SHARED.traceOn; },

    /** 列出某个类的全部字段 */
    fields: function (className) {
        var e = __uFindClass(className);
        if (!e) return null;
        var fs;
        try { fs = e.cls.fields; } catch (err) { return []; }
        var out = [];
        for (var i = 0; i < fs.length; i++) {
            var o = { name: '', type: '', offset: -1, static: false };
            try { o.name = fs[i].name; } catch (err) { continue; }
            try { o.type = fs[i].type.name; } catch (err) { }
            try { o.offset = fs[i].offset; } catch (err) { }
            try { o.static = fs[i].isStatic; } catch (err) { }
            out.push(o);
        }
        return out;
    }
};

// 兼容短名
globalThis.IL2CPP_U = globalThis.U;
)UJSKIT";

const char* ToolkitSource() { return kToolkit; }


// ============================================================
// AI 辅助工具箱（SDK 快照 / 模板 / 试运行 / 提示）
// ============================================================
static const char kAiHelper[] = R"AIHLP(/**
 * AI 辅助工具箱
 *
 * 目标：降低 AI 写脚本的试探成本
 *
 * 提供：
 *   1. W.sdk()       —— 结构化 SDK 快照（分页）
 *   2. W.template()  —— 脚本模板库
 *   3. W.dryRun()    —— 静态检查（路径/方法是否可解析）
 *   4. W.hint()      —— 给定模糊名称，返回最佳匹配
 *
 * 依赖 toolkit.js 的 __U 索引与解析器
 */
(function () {
    'use strict';

    // 诊断：把初始化异常暴露到全局，避免静默失败
    try { __aihelperInit(); } catch (e) {
        globalThis.__AIHELPER_ERR = (e && e.message) ? e.message : String(e);
        if (typeof console !== 'undefined') {
            console.log('[AIHELPER] init failed: ' + globalThis.__AIHELPER_ERR);
        }
        return;
    }
    globalThis.__AIHELPER_ERR = null;

    function __aihelperInit() {

    // ============================================================
    // 1. SDK 快照
    // ============================================================

    /**
     * 导出结构化 SDK
     * @param opts {
     *   assembly: 只导该程序集，可空
     *   className: 只导该类，可空
     *   offset:   起始索引（分页）
     *   limit:    每页类数，默认 50
     *   withMethods: 是否含方法，默认 true
     * }
     */
    function sdk(opts) {
        opts = opts || {};
        if (typeof __uBuild === 'function') __uBuild();
        if (typeof __U === 'undefined' || !__U.classes) {
            return { error: 'toolkit not loaded' };
        }

        var asmFilter = String(opts.assembly || '').toLowerCase();
        var clsFilter = String(opts.className || '').toLowerCase();
        var start = opts.offset || 0;
        var limit = opts.limit || 50;
        var withMethods = opts.withMethods !== false;

        var out = {};
        var scanned = 0, emitted = 0, nextOffset = -1;

        for (var i = start; i < __U.classes.length; i++) {
            var e = __U.classes[i];
            scanned++;

            if (asmFilter && String(e.assembly || '').toLowerCase().indexOf(asmFilter) < 0) continue;
            if (clsFilter && e.name.toLowerCase().indexOf(clsFilter) < 0) continue;

            var item = { a: e.assembly, n: e.fullName, f: {}, m: {} };

            // 字段
            try {
                var fs = e.cls.fields;
                for (var k = 0; k < fs.length; k++) {
                    var fn = '', ft = '', fo = -1, fst = false;
                    try { fn = fs[k].name; } catch (x) { continue; }
                    try { ft = fs[k].type.name; } catch (x) { }
                    try { fo = fs[k].offset; } catch (x) { }
                    try { fst = fs[k].isStatic; } catch (x) { }
                    item.f[fn] = ft + '@' + fo + (fst ? ':s' : '');
                }
            } catch (x) { }

            // 方法
            if (withMethods) {
                try {
                    var ms = e.cls.methods;
                    for (var k2 = 0; k2 < ms.length; k2++) {
                        var mn = '', mr = '', mp = 0, mst = false;
                        try { mn = ms[k2].name; } catch (x) { continue; }
                        try { mr = (ms[k2].relativeVirtualAddress >>> 0).toString(16); } catch (x) { }
                        try { mp = ms[k2].parameterCount; } catch (x) { }
                        try { mst = ms[k2].isStatic; } catch (x) { }
                        item.m[mn] = '0x' + mr + '/' + mp + (mst ? ':s' : '');
                    }
                } catch (x) { }
            }

            out[e.name] = item;
            emitted++;

            if (emitted >= limit) {
                nextOffset = i + 1;
                break;
            }
        }

        return {
            totalClasses: __U.classes.length,
            scanned: scanned,
            emitted: emitted,
            nextOffset: nextOffset,
            data: out
        };
    }

    // ============================================================
    // 2. 脚本模板库
    // ============================================================

    var TEMPLATES = {
        'read_field': {
            desc: '读取字段值，打印到日志',
            params: ['path'],
            code: function (p) {
                return "Il2Cpp.perform(function(){\n" +
                       "  var v = U.read(" + JSON.stringify(p.path) + ");\n" +
                       "  console.log('value = ' + v);\n" +
                       "});";
            }
        },
        'write_field': {
            desc: '写入字段值',
            params: ['path', 'value'],
            code: function (p) {
                return "Il2Cpp.perform(function(){\n" +
                       "  var r = U.write(" + JSON.stringify(p.path) + "," +
                       JSON.stringify(String(p.value)) + ");\n" +
                       "  console.log(JSON.stringify(r));\n" +
                       "});";
            }
        },
        'freeze_field': {
            desc: '定时把字段冻结在某值（每 500ms 写一次）',
            params: ['path', 'value'],
            code: function (p) {
                var path = JSON.stringify(p.path);
                var val = JSON.stringify(String(p.value));
                return "Il2Cpp.perform(function(){\n" +
                       "  var timer = setInterval(function(){\n" +
                       "    try { U.write(" + path + "," + val + "); } catch(e) {}\n" +
                       "  }, 500);\n" +
                       "  console.log('frozen: ' + " + path + ");\n" +
                       "});";
            }
        },
        'watch_field': {
            desc: '监听字段变化并打印',
            params: ['path'],
            code: function (p) {
                var path = JSON.stringify(p.path);
                return "Il2Cpp.perform(function(){\n" +
                       "  var last = null;\n" +
                       "  setInterval(function(){\n" +
                       "    try {\n" +
                       "      var v = U.read(" + path + ");\n" +
                       "      if (v !== last) { console.log('changed: ' + v); last = v; }\n" +
                       "    } catch(e) {}\n" +
                       "  }, 300);\n" +
                       "  console.log('watching: ' + " + path + ");\n" +
                       "});";
            }
        },
        'hook_method': {
            desc: 'Hook 方法抓参数',
            params: ['path', 'tag'],
            code: function (p) {
                var path = JSON.stringify(p.path);
                var tag = JSON.stringify(p.tag || 'hook');
                return "Il2Cpp.perform(function(){\n" +
                       "  var r = U.hook(" + path + ", {}, " + tag + ");\n" +
                       "  console.log(JSON.stringify(r));\n" +
                       "});";
            }
        },
        'call_method': {
            desc: '调用方法，可选主线程',
            params: ['path', 'args', 'onMainThread'],
            code: function (p) {
                var path = JSON.stringify(p.path);
                var args = p.args || '[]';
                var main = p.onMainThread ? 'true' : 'false';
                return "Il2Cpp.perform(function(){\n" +
                       "  var r = U.call(" + path + ", " + args + ", {onMainThread:" + main + "});\n" +
                       "  console.log('result = ' + JSON.stringify(r));\n" +
                       "});";
            }
        },
        'list_classes': {
            desc: '按名称搜索类',
            params: ['query'],
            code: function (p) {
                return "Il2Cpp.perform(function(){\n" +
                       "  var cs = U.findClasses(" + JSON.stringify(p.query || '') + ", 50);\n" +
                       "  console.log('found: ' + cs.length);\n" +
                       "  for (var i = 0; i < cs.length; i++)\n" +
                       "    console.log('  ' + cs[i].fullName + ' (' + cs[i].assembly + ')');\n" +
                       "});";
            }
        },
        'dump_class': {
            desc: '打印一个类的字段和方法',
            params: ['className'],
            code: function (p) {
                var cn = JSON.stringify(p.className);
                return "Il2Cpp.perform(function(){\n" +
                       "  var fs = U.fields(" + cn + ") || [];\n" +
                       "  console.log('=== fields (' + fs.length + ') ===');\n" +
                       "  for (var i = 0; i < fs.length; i++)\n" +
                       "    console.log('  ' + fs[i].name + ' : ' + fs[i].type + ' @' + fs[i].offset);\n" +
                       "  var ms = U.methods(" + cn + ") || [];\n" +
                       "  console.log('=== methods (' + ms.length + ') ===');\n" +
                       "  for (var j = 0; j < ms.length; j++)\n" +
                       "    console.log('  ' + ms[j].name + ' params=' + ms[j].params);\n" +
                       "});";
            }
        },
        'scan_value': {
            desc: '按值扫内存',
            params: ['value', 'type'],
            code: function (p) {
                var v = JSON.stringify(String(p.value));
                var t = JSON.stringify(p.type || 'i32');
                return "Il2Cpp.perform(function(){\n" +
                       "  var r = U.scan(" + v + ", {type:" + t + ", max:50});\n" +
                       "  console.log('hits: ' + r.count);\n" +
                       "  for (var i = 0; i < r.hits.length; i++)\n" +
                       "    console.log('  ' + r.hits[i].address + ' => ' + r.hits[i].read);\n" +
                       "});";
            }
        },
        'native_call': {
            desc: '按偏移调原生函数',
            params: ['module', 'offset', 'retType', 'argTypes', 'argValues'],
            code: function (p) {
                return "Il2Cpp.perform(function(){\n" +
                       "  var r = U.nativeCall({\n" +
                       "    module: " + JSON.stringify(p.module || 'libil2cpp.so') + ",\n" +
                       "    offset: " + JSON.stringify(p.offset || '0x0') + ",\n" +
                       "    retType: " + JSON.stringify(p.retType || 'void') + ",\n" +
                       "    argTypes: " + (p.argTypes || '[]') + ",\n" +
                       "    argValues: " + (p.argValues || '[]') + "\n" +
                       "  });\n" +
                       "  console.log(JSON.stringify(r));\n" +
                       "});";
            }
        }
    };

    function listTemplates() {
        var out = [];
        for (var k in TEMPLATES) {
            if (!TEMPLATES.hasOwnProperty(k)) continue;
            out.push({ name: k, desc: TEMPLATES[k].desc, params: TEMPLATES[k].params });
        }
        return out;
    }

    function template(name, params) {
        var t = TEMPLATES[name];
        if (!t) throw new Error('template not found: ' + name);
        return t.code(params || {});
    }

    // ============================================================
    // 3. 试运行（静态检查）
    // ============================================================
    function dryRun(code) {
        var issues = [];

        if (!code || !code.trim()) {
            return { ok: false, issues: [{ line: 0, error: 'empty script' }] };
        }

        // ---- A. 语法检查 ----
        try {
            new Function(code);
        } catch (e) {
            issues.push({ line: 0, type: 'syntax', error: e.message });
            return { ok: false, issues: issues };
        }

        // ---- B. 提取字符串里的路径并验证 ----
        if (typeof __uResolve === 'function' && typeof __uBuild === 'function') {
            __uBuild();

            // 匹配 U.read('...') / U.write('...') / U.call('...') / U.hook('...')
            var re = /U\.(read|write|writeRaw|call|hook|methods|fields)\s*\(\s*(['"])((?:[^'"\\]|\\.)*)\2/g;
            var m;
            var lines = code.split('\n');

            while ((m = re.exec(code)) !== null) {
                var fn = m[1];
                var arg = m[3];

                // fields/methods 参数是类名
                if (fn === 'fields' || fn === 'methods') {
                    if (typeof __uFindClass === 'function' && !__uFindClass(arg)) {
                        issues.push({
                            line: lineOf(code, m.index, lines),
                            type: 'path',
                            error: 'class not found: ' + arg,
                            suggest: suggestClass(arg)
                        });
                    }
                    continue;
                }

                // read/write/call/hook 的参数是路径
                var checkPath = arg;
                if (fn === 'call' || fn === 'hook') {
                    // 去掉末尾方法名再验证父路径
                    var dot = checkPath.lastIndexOf('.');
                    if (dot > 0) checkPath = checkPath.substring(0, dot);
                }

                if (!checkPath) continue;

                try {
                    __uResolve(checkPath);
                } catch (e) {
                    issues.push({
                        line: lineOf(code, m.index, lines),
                        type: 'path',
                        error: e.message,
                        path: checkPath,
                        suggest: suggestPath(checkPath)
                    });
                }
            }
        }

        return { ok: issues.length === 0, issues: issues };
    }

    function lineOf(code, index, lines) {
        var n = 0;
        for (var i = 0; i < index && i < code.length; i++) {
            if (code[i] === '\n') n++;
        }
        return n + 1;
    }

    function suggestClass(name) {
        if (typeof __U === 'undefined' || !__U.classes) return [];
        var q = String(name).toLowerCase();
        var out = [];
        for (var i = 0; i < __U.classes.length && out.length < 8; i++) {
            if (__U.classes[i].name.toLowerCase().indexOf(q) >= 0) {
                out.push(__U.classes[i].name);
            }
        }
        return out;
    }

    function suggestPath(path) {
        // 返回同层级字段候选
        if (typeof __uSplitPath !== 'function') return [];
        var loc = __uSplitPath(path);
        if (!loc) return [];
        try {
            var parent = __uResolve(loc.parent);
            if (parent && parent.cls && typeof __uFieldNames === 'function') {
                var names = __uFieldNames(parent.cls);
                var out = [];
                for (var i = 0; i < names.length && out.length < 10; i++) {
                    out.push(loc.parent + '.' + names[i]);
                }
                return out;
            }
        } catch (e) { }
        return [];
    }

    // ============================================================
    // 4. 模糊名称提示
    // ============================================================
    function hint(query, limit) {
        limit = limit || 20;
        if (typeof __uBuild === 'function') __uBuild();

        var q = String(query || '').toLowerCase();
        var out = { classes: [], fields: [], methods: [] };

        if (typeof __U === 'undefined' || !__U.classes) return out;

        for (var i = 0; i < __U.classes.length && out.classes.length < limit; i++) {
            var e = __U.classes[i];
            if (e.name.toLowerCase().indexOf(q) >= 0) {
                out.classes.push({ name: e.name, fullName: e.fullName, assembly: e.assembly });
            }
        }

        if (typeof __uFindClassesByField === 'function') {
            var fs = __uFindClassesByField(query);
            for (var k = 0; k < fs.length && k < limit; k++) out.fields.push(fs[k]);
        }

        return out;
    }

    // ============================================================
    // 导出
    // ============================================================
    globalThis.W = {
        sdk: sdk,
        templates: listTemplates,
        template: template,
        dryRun: dryRun,
        hint: hint
    };
    }   // __aihelperInit
})();
)AIHLP";

const char* AiHelperSource() { return kAiHelper; }

} // namespace Il2Cpp
