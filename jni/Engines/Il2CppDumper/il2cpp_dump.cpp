//
// Enhanced Il2CppDumper Engine (Ported & Upgraded from Perfare's Zygisk-Il2CppDumper)
//

#include "il2cpp_dump.h"
#include <dlfcn.h>
#include <cstdlib>
#include <cstring>
#include <cinttypes>
#include <string>
#include <vector>
#include <sstream>
#include <fstream>
#include <unistd.h>
#include <sys/stat.h>
#include <chrono>
#include "xdl.h"
#include "log.h"
#include "il2cpp-tabledefs.h"
#include "il2cpp-class.h"

#define DO_API(r, n, p) r (*n) p

#include "il2cpp-api-functions.h"

#undef DO_API

static uint64_t il2cpp_base = 0;
static bool s_api_initialized = false;

struct ScriptMethodItem {
    uint64_t address;
    std::string name;
    std::string signature;
};

void init_il2cpp_api(void *handle) {
    void* native_dl_handle = dlopen("libil2cpp.so", RTLD_NOLOAD);
    if (!native_dl_handle) native_dl_handle = RTLD_DEFAULT;

#define DO_API(r, n, p) {                                      \
    n = (r (*) p)xdl_sym(handle, #n, nullptr);                 \
    if (!n) {                                                  \
        n = (r (*) p)dlsym(native_dl_handle, #n);              \
    }                                                          \
    if (!n) {                                                  \
        LOGW("api not found: %s", #n);                         \
    }                                                          \
}

#include "il2cpp-api-functions.h"

#undef DO_API

    if (native_dl_handle && native_dl_handle != RTLD_DEFAULT) {
        dlclose(native_dl_handle);
    }

    s_api_initialized = (il2cpp_domain_get != nullptr && il2cpp_domain_get_assemblies != nullptr);
}

static uint64_t resolve_base_address(void* handle) {
    uint64_t base = 0;
    if (handle) {
        xdl_info_t info;
        if (xdl_info(handle, XDL_DI_DLINFO, &info) == 0 && info.dli_fbase) {
            base = reinterpret_cast<uint64_t>(info.dli_fbase);
        }
    }
    if (base == 0 && il2cpp_domain_get_assemblies) {
        Dl_info dlInfo;
        if (dladdr((void *) il2cpp_domain_get_assemblies, &dlInfo) && dlInfo.dli_fbase) {
            base = reinterpret_cast<uint64_t>(dlInfo.dli_fbase);
        }
    }
    if (base == 0) {
        FILE* fp = fopen("/proc/self/maps", "r");
        if (fp) {
            char line[512];
            while (fgets(line, sizeof(line), fp)) {
                if (strstr(line, "libil2cpp.so")) {
                    base = strtoull(line, nullptr, 16);
                    break;
                }
            }
            fclose(fp);
        }
    }
    return base;
}

bool il2cpp_api_init_safe(void *handle) {
    if (!handle) {
        handle = xdl_open("libil2cpp.so", 0);
        if (!handle) handle = dlopen("libil2cpp.so", RTLD_NOLOAD);
        if (!handle) handle = dlopen("libil2cpp.so", RTLD_NOW);
    }
    if (!handle) {
        LOGE("libil2cpp.so handle is null");
        return false;
    }
    init_il2cpp_api(handle);
    il2cpp_base = resolve_base_address(handle);
    LOGI("il2cpp_base resolved: 0x%" PRIx64, il2cpp_base);

    if (!il2cpp_domain_get) {
        LOGE("il2cpp_domain_get symbol not found");
        return false;
    }

    auto domain = il2cpp_domain_get();
    if (!domain) {
        LOGW("il2cpp_domain_get returned null (VM not yet initialized)");
        return false;
    }

    if (il2cpp_thread_attach) {
        il2cpp_thread_attach(domain);
    }
    return true;
}

uint64_t il2cpp_get_base_address() {
    return il2cpp_base;
}

bool il2cpp_is_ready() {
    if (!s_api_initialized || !il2cpp_domain_get) return false;
    return il2cpp_domain_get() != nullptr;
}

std::string get_method_modifier(uint32_t flags) {
    std::stringstream outPut;
    auto access = flags & METHOD_ATTRIBUTE_MEMBER_ACCESS_MASK;
    switch (access) {
        case METHOD_ATTRIBUTE_PRIVATE:
            outPut << "private ";
            break;
        case METHOD_ATTRIBUTE_PUBLIC:
            outPut << "public ";
            break;
        case METHOD_ATTRIBUTE_FAMILY:
            outPut << "protected ";
            break;
        case METHOD_ATTRIBUTE_ASSEM:
        case METHOD_ATTRIBUTE_FAM_AND_ASSEM:
            outPut << "internal ";
            break;
        case METHOD_ATTRIBUTE_FAM_OR_ASSEM:
            outPut << "protected internal ";
            break;
    }
    if (flags & METHOD_ATTRIBUTE_STATIC) {
        outPut << "static ";
    }
    if (flags & METHOD_ATTRIBUTE_ABSTRACT) {
        outPut << "abstract ";
        if ((flags & METHOD_ATTRIBUTE_VTABLE_LAYOUT_MASK) == METHOD_ATTRIBUTE_REUSE_SLOT) {
            outPut << "override ";
        }
    } else if (flags & METHOD_ATTRIBUTE_FINAL) {
        if ((flags & METHOD_ATTRIBUTE_VTABLE_LAYOUT_MASK) == METHOD_ATTRIBUTE_REUSE_SLOT) {
            outPut << "sealed override ";
        }
    } else if (flags & METHOD_ATTRIBUTE_VIRTUAL) {
        if ((flags & METHOD_ATTRIBUTE_VTABLE_LAYOUT_MASK) == METHOD_ATTRIBUTE_NEW_SLOT) {
            outPut << "virtual ";
        } else {
            outPut << "override ";
        }
    }
    if (flags & METHOD_ATTRIBUTE_PINVOKE_IMPL) {
        outPut << "extern ";
    }
    return outPut.str();
}

bool _il2cpp_type_is_byref(const Il2CppType *type) {
    auto byref = type->byref;
    if (il2cpp_type_is_byref) {
        byref = il2cpp_type_is_byref(type);
    }
    return byref;
}

std::string dump_method(Il2CppClass *klass, std::vector<ScriptMethodItem>* script_methods = nullptr, size_t* method_count = nullptr) {
    std::stringstream outPut;
    outPut << "\n\t// Methods\n";
    void *iter = nullptr;
    while (auto method = il2cpp_class_get_methods(klass, &iter)) {
        if (method_count) (*method_count)++;
        if (method->methodPointer) {
            uint64_t rva = (uint64_t) method->methodPointer - il2cpp_base;
            outPut << "\t// RVA: 0x" << std::hex << rva << " VA: 0x" << (uint64_t) method->methodPointer;
            if (script_methods) {
                std::string fullName;
                const char* ns = il2cpp_class_get_namespace(klass);
                if (ns && strlen(ns) > 0) {
                    fullName = std::string(ns) + ".";
                }
                const char* cname = il2cpp_class_get_name(klass);
                if (cname) fullName += cname;
                fullName += "$$";
                const char* mname = il2cpp_method_get_name(method);
                if (mname) fullName += mname;
                script_methods->push_back({rva, fullName, ""});
            }
        } else {
            outPut << "\t// RVA: 0x VA: 0x0";
        }
        outPut << "\n\t";
        uint32_t iflags = 0;
        auto flags = il2cpp_method_get_flags(method, &iflags);
        outPut << get_method_modifier(flags);
        auto return_type = il2cpp_method_get_return_type(method);
        if (_il2cpp_type_is_byref(return_type)) {
            outPut << "ref ";
        }
        auto return_class = il2cpp_class_from_type(return_type);
        outPut << (return_class ? il2cpp_class_get_name(return_class) : "void") << " " 
               << (il2cpp_method_get_name(method) ? il2cpp_method_get_name(method) : "UnnamedMethod")
               << "(";
        auto param_count = il2cpp_method_get_param_count(method);
        for (int i = 0; i < param_count; ++i) {
            auto param = il2cpp_method_get_param(method, i);
            auto attrs = param->attrs;
            if (_il2cpp_type_is_byref(param)) {
                if (attrs & PARAM_ATTRIBUTE_OUT && !(attrs & PARAM_ATTRIBUTE_IN)) {
                    outPut << "out ";
                } else if (attrs & PARAM_ATTRIBUTE_IN && !(attrs & PARAM_ATTRIBUTE_OUT)) {
                    outPut << "in ";
                } else {
                    outPut << "ref ";
                }
            } else {
                if (attrs & PARAM_ATTRIBUTE_IN) {
                    outPut << "[In] ";
                }
                if (attrs & PARAM_ATTRIBUTE_OUT) {
                    outPut << "[Out] ";
                }
            }
            auto parameter_class = il2cpp_class_from_type(param);
            outPut << (parameter_class ? il2cpp_class_get_name(parameter_class) : "object") << " "
                   << (il2cpp_method_get_param_name(method, i) ? il2cpp_method_get_param_name(method, i) : "param");
            outPut << ", ";
        }
        if (param_count > 0) {
            outPut.seekp(-2, outPut.cur);
        }
        outPut << ") { }\n";
    }
    return outPut.str();
}

std::string dump_property(Il2CppClass *klass) {
    std::stringstream outPut;
    outPut << "\n\t// Properties\n";
    void *iter = nullptr;
    while (auto prop_const = il2cpp_class_get_properties(klass, &iter)) {
        auto prop = const_cast<PropertyInfo *>(prop_const);
        auto get = il2cpp_property_get_get_method(prop);
        auto set = il2cpp_property_get_set_method(prop);
        auto prop_name = il2cpp_property_get_name(prop);
        outPut << "\t";
        Il2CppClass *prop_class = nullptr;
        uint32_t iflags = 0;
        if (get) {
            outPut << get_method_modifier(il2cpp_method_get_flags(get, &iflags));
            prop_class = il2cpp_class_from_type(il2cpp_method_get_return_type(get));
        } else if (set) {
            outPut << get_method_modifier(il2cpp_method_get_flags(set, &iflags));
            auto param = il2cpp_method_get_param(set, 0);
            prop_class = il2cpp_class_from_type(param);
        }
        if (prop_class) {
            outPut << il2cpp_class_get_name(prop_class) << " " << (prop_name ? prop_name : "UnnamedProp") << " { ";
            if (get) {
                outPut << "get; ";
            }
            if (set) {
                outPut << "set; ";
            }
            outPut << "}\n";
        } else {
            if (prop_name) {
                outPut << " // unknown property " << prop_name << "\n";
            }
        }
    }
    return outPut.str();
}

std::string dump_field(Il2CppClass *klass) {
    std::stringstream outPut;
    outPut << "\n\t// Fields\n";
    auto is_enum = il2cpp_class_is_enum(klass);
    void *iter = nullptr;
    while (auto field = il2cpp_class_get_fields(klass, &iter)) {
        outPut << "\t";
        auto attrs = il2cpp_field_get_flags(field);
        auto access = attrs & FIELD_ATTRIBUTE_FIELD_ACCESS_MASK;
        switch (access) {
            case FIELD_ATTRIBUTE_PRIVATE:
                outPut << "private ";
                break;
            case FIELD_ATTRIBUTE_PUBLIC:
                outPut << "public ";
                break;
            case FIELD_ATTRIBUTE_FAMILY:
                outPut << "protected ";
                break;
            case FIELD_ATTRIBUTE_ASSEMBLY:
            case FIELD_ATTRIBUTE_FAM_AND_ASSEM:
                outPut << "internal ";
                break;
            case FIELD_ATTRIBUTE_FAM_OR_ASSEM:
                outPut << "protected internal ";
                break;
        }
        if (attrs & FIELD_ATTRIBUTE_LITERAL) {
            outPut << "const ";
        } else {
            if (attrs & FIELD_ATTRIBUTE_STATIC) {
                outPut << "static ";
            }
            if (attrs & FIELD_ATTRIBUTE_INIT_ONLY) {
                outPut << "readonly ";
            }
        }
        auto field_type = il2cpp_field_get_type(field);
        auto field_class = il2cpp_class_from_type(field_type);
        outPut << (field_class ? il2cpp_class_get_name(field_class) : "object") << " " 
               << (il2cpp_field_get_name(field) ? il2cpp_field_get_name(field) : "UnnamedField");
        if (attrs & FIELD_ATTRIBUTE_LITERAL && is_enum && il2cpp_field_static_get_value) {
            uint64_t val = 0;
            il2cpp_field_static_get_value(field, &val);
            outPut << " = " << std::dec << val;
        }
        outPut << "; // 0x" << std::hex << il2cpp_field_get_offset(field) << "\n";
    }
    return outPut.str();
}

std::string dump_type(const Il2CppType *type, std::vector<ScriptMethodItem>* script_methods = nullptr, size_t* method_count = nullptr) {
    std::stringstream outPut;
    auto *klass = il2cpp_class_from_type(type);
    if (!klass) return "";
    const char* ns = il2cpp_class_get_namespace(klass);
    outPut << "\n// Namespace: " << (ns ? ns : "") << "\n";
    auto flags = il2cpp_class_get_flags(klass);
    if (flags & TYPE_ATTRIBUTE_SERIALIZABLE) {
        outPut << "[Serializable]\n";
    }
    auto is_valuetype = il2cpp_class_is_valuetype(klass);
    auto is_enum = il2cpp_class_is_enum(klass);
    auto visibility = flags & TYPE_ATTRIBUTE_VISIBILITY_MASK;
    switch (visibility) {
        case TYPE_ATTRIBUTE_PUBLIC:
        case TYPE_ATTRIBUTE_NESTED_PUBLIC:
            outPut << "public ";
            break;
        case TYPE_ATTRIBUTE_NOT_PUBLIC:
        case TYPE_ATTRIBUTE_NESTED_FAM_AND_ASSEM:
        case TYPE_ATTRIBUTE_NESTED_ASSEMBLY:
            outPut << "internal ";
            break;
        case TYPE_ATTRIBUTE_NESTED_PRIVATE:
            outPut << "private ";
            break;
        case TYPE_ATTRIBUTE_NESTED_FAMILY:
            outPut << "protected ";
            break;
        case TYPE_ATTRIBUTE_NESTED_FAM_OR_ASSEM:
            outPut << "protected internal ";
            break;
    }
    if (flags & TYPE_ATTRIBUTE_ABSTRACT && flags & TYPE_ATTRIBUTE_SEALED) {
        outPut << "static ";
    } else if (!(flags & TYPE_ATTRIBUTE_INTERFACE) && flags & TYPE_ATTRIBUTE_ABSTRACT) {
        outPut << "abstract ";
    } else if (!is_valuetype && !is_enum && flags & TYPE_ATTRIBUTE_SEALED) {
        outPut << "sealed ";
    }
    if (flags & TYPE_ATTRIBUTE_INTERFACE) {
        outPut << "interface ";
    } else if (is_enum) {
        outPut << "enum ";
    } else if (is_valuetype) {
        outPut << "struct ";
    } else {
        outPut << "class ";
    }
    outPut << (il2cpp_class_get_name(klass) ? il2cpp_class_get_name(klass) : "UnnamedClass");
    std::vector<std::string> extends;
    auto parent = il2cpp_class_get_parent(klass);
    if (!is_valuetype && !is_enum && parent) {
        auto parent_type = il2cpp_class_get_type(parent);
        if (parent_type && parent_type->type != IL2CPP_TYPE_OBJECT) {
            const char* pname = il2cpp_class_get_name(parent);
            if (pname) extends.emplace_back(pname);
        }
    }
    void *iter = nullptr;
    while (auto itf = il2cpp_class_get_interfaces(klass, &iter)) {
        const char* iname = il2cpp_class_get_name(itf);
        if (iname) extends.emplace_back(iname);
    }
    if (!extends.empty()) {
        outPut << " : " << extends[0];
        for (size_t i = 1; i < extends.size(); ++i) {
            outPut << ", " << extends[i];
        }
    }
    outPut << "\n{";
    outPut << dump_field(klass);
    outPut << dump_property(klass);
    outPut << dump_method(klass, script_methods, method_count);
    outPut << "}\n";
    return outPut.str();
}

static void EnsureParentDirectory(const std::string& path) {
    size_t last_slash = path.find_last_of('/');
    if (last_slash == std::string::npos) return;
    std::string dir = path.substr(0, last_slash);
    std::string current;
    for (size_t i = 0; i < dir.length(); ++i) {
        current += dir[i];
        if (dir[i] == '/' && !current.empty()) {
            mkdir(current.c_str(), 0777);
        }
    }
    mkdir(dir.c_str(), 0777);
}

void il2cpp_api_init(void *handle) {
    il2cpp_api_init_safe(handle);
}

void il2cpp_dump(const char *outDir) {
    size_t asms = 0, cls = 0, mth = 0;
    std::string cs_path, json_path, err;
    il2cpp_dump_to_file(outDir, 0, &asms, &cls, &mth, &cs_path, &json_path, &err, nullptr);
}

static std::string GetAppPackageName() {
    FILE* fp = fopen("/proc/self/cmdline", "r");
    if (!fp) return "unknown_game";
    char buf[256] = {0};
    size_t n = fread(buf, 1, sizeof(buf) - 1, fp);
    fclose(fp);
    if (n > 0) {
        std::string pkg(buf);
        size_t colon = pkg.find(':');
        if (colon != std::string::npos) pkg = pkg.substr(0, colon);
        while (!pkg.empty() && (pkg.back() == '\0' || pkg.back() == '\r' || pkg.back() == '\n' || pkg.back() == ' ')) {
            pkg.pop_back();
        }
        if (!pkg.empty()) return pkg;
    }
    return "unknown_game";
}

bool il2cpp_dump_to_file(const char *target_file_or_dir, int mode,
                         size_t *out_assemblies, size_t *out_classes, size_t *out_methods,
                         std::string *out_cs_path, std::string *out_json_path,
                         std::string *out_error,
                         std::function<void(int, int, const char*)> progress_cb) {
    if (!il2cpp_is_ready()) {
        if (!il2cpp_api_init_safe(nullptr)) {
            if (out_error) *out_error = "Il2Cpp VM 未就绪或 libil2cpp.so 符号未解析";
            return false;
        }
    }

    auto domain = il2cpp_domain_get();
    if (!domain) {
        if (out_error) *out_error = "il2cpp_domain_get 返回空";
        return false;
    }
    if (il2cpp_thread_attach) {
        il2cpp_thread_attach(domain);
    }

    // Determine target output paths (自动按包名新建独立文件夹)
    std::string pkg = GetAppPackageName();
    std::string default_base = (access("/sdcard/Download", W_OK) == 0) ? "/sdcard/Download" : "/sdcard";
    std::string target = (target_file_or_dir && strlen(target_file_or_dir) > 0) 
                         ? target_file_or_dir : (default_base + "/" + pkg + "/dump.cs");
    std::string cs_path;
    std::string dir_path;
    if (target.length() >= 3 && target.substr(target.length() - 3) == ".cs") {
        size_t slash = target.find_last_of('/');
        std::string parent_dir = (slash != std::string::npos) ? target.substr(0, slash) : ".";
        std::string filename = (slash != std::string::npos) ? target.substr(slash + 1) : target;
        if (parent_dir.find(pkg) == std::string::npos) {
            dir_path = parent_dir + "/" + pkg;
        } else {
            dir_path = parent_dir;
        }
        cs_path = dir_path + "/" + filename;
    } else {
        dir_path = target;
        if (!dir_path.empty() && dir_path.back() == '/') dir_path.pop_back();
        if (dir_path.find(pkg) == std::string::npos) {
            dir_path = dir_path + "/" + pkg;
        }
        cs_path = dir_path + "/dump.cs";
    }
    std::string json_path = dir_path + "/script.json";

    EnsureParentDirectory(cs_path);

    size_t asm_count = 0;
    auto assemblies = il2cpp_domain_get_assemblies(domain, &asm_count);
    if (!assemblies || asm_count == 0) {
        if (out_error) *out_error = "il2cpp_domain_get_assemblies 未获取到任何程序集";
        return false;
    }

    std::stringstream imageOutput;
    imageOutput << "// ==========================================================\n";
    imageOutput << "// Dumped by Frida_IMGUI (Powered by Zygisk-Il2CppDumper)\n";
    imageOutput << "// Base Address: 0x" << std::hex << il2cpp_base << std::dec << "\n";
    imageOutput << "// Total Assemblies: " << asm_count << "\n";
    imageOutput << "// Mode: " << (mode == 1 ? "Game Assemblies Only" : "Full Dump") << "\n";
    imageOutput << "// ==========================================================\n\n";

    for (size_t i = 0; i < asm_count; ++i) {
        auto image = il2cpp_assembly_get_image(assemblies[i]);
        if (image) {
            const char* img_name = il2cpp_image_get_name(image);
            imageOutput << "// Image " << i << ": " << (img_name ? img_name : "Unnamed") << "\n";
        }
    }

    std::vector<std::string> outPuts;
    std::vector<ScriptMethodItem> script_methods;
    size_t total_classes_processed = 0;
    size_t total_methods_processed = 0;
    size_t dumped_assemblies = 0;

    if (il2cpp_image_get_class) {
        for (size_t i = 0; i < asm_count; ++i) {
            auto image = il2cpp_assembly_get_image(assemblies[i]);
            if (!image) continue;
            const char* raw_img_name = il2cpp_image_get_name(image);
            std::string img_name = raw_img_name ? raw_img_name : "Unknown";

            // Mode filter: mode == 1 only dumps game assemblies
            if (mode == 1) {
                if (img_name.find("Assembly-CSharp") == std::string::npos &&
                    img_name.find("Game") == std::string::npos &&
                    img_name.find("Logic") == std::string::npos) {
                    continue;
                }
            }

            dumped_assemblies++;
            std::stringstream imageStr;
            imageStr << "\n// Dll : " << img_name << "\n";

            auto classCount = il2cpp_image_get_class_count(image);
            for (size_t j = 0; j < classCount; ++j) {
                auto klass = il2cpp_image_get_class(image, j);
                if (!klass) continue;
                auto type = il2cpp_class_get_type(const_cast<Il2CppClass *>(klass));
                if (!type) continue;

                auto outPut = imageStr.str() + dump_type(type, &script_methods, &total_methods_processed);
                outPuts.push_back(std::move(outPut));
                total_classes_processed++;

                if (progress_cb && (total_classes_processed % 50 == 0)) {
                    progress_cb((int)total_classes_processed, (int)(asm_count * 50), img_name.c_str());
                }
            }
        }
    }

    // Write dump.cs
    LOGI("Writing dump.cs to %s", cs_path.c_str());
    std::ofstream outStream(cs_path);
    if (!outStream.is_open()) {
        if (out_error) *out_error = "无法打开写入目标文件: " + cs_path;
        return false;
    }
    outStream << imageOutput.str();
    for (const auto& chunk : outPuts) {
        outStream << chunk;
    }
    outStream.close();

    // Write script.json
    LOGI("Writing script.json to %s", json_path.c_str());
    std::ofstream jsonStream(json_path);
    if (jsonStream.is_open()) {
        jsonStream << "{\n  \"ScriptMethod\": [\n";
        for (size_t i = 0; i < script_methods.size(); ++i) {
            const auto& m = script_methods[i];
            jsonStream << "    {\n";
            jsonStream << "      \"Address\": " << m.address << ",\n";
            jsonStream << "      \"Name\": \"" << m.name << "\",\n";
            jsonStream << "      \"Signature\": \"\"\n";
            jsonStream << "    }" << (i + 1 < script_methods.size() ? "," : "") << "\n";
        }
        jsonStream << "  ],\n  \"ScriptString\": [],\n  \"ScriptMetadata\": [],\n  \"ScriptMetadataMethod\": []\n}\n";
        jsonStream.close();
    }

    if (out_assemblies) *out_assemblies = dumped_assemblies;
    if (out_classes) *out_classes = total_classes_processed;
    if (out_methods) *out_methods = total_methods_processed;
    if (out_cs_path) *out_cs_path = cs_path;
    if (out_json_path) *out_json_path = json_path;

    if (progress_cb) {
        progress_cb((int)total_classes_processed, (int)total_classes_processed, "Dump Completed");
    }

    LOGI("Dump done! Total classes: %zu, methods: %zu", total_classes_processed, total_methods_processed);
    return true;
}
