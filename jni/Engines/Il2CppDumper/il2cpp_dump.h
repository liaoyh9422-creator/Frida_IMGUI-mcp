#ifndef ZYGISK_IL2CPPDUMPER_IL2CPP_DUMP_H
#define ZYGISK_IL2CPPDUMPER_IL2CPP_DUMP_H

#include <cstddef>
#include <cstdint>
#include <string>
#include <functional>

// Original API from Perfare Zygisk-Il2CppDumper
void il2cpp_api_init(void *handle);
void il2cpp_dump(const char *outDir);

// Enhanced API
bool il2cpp_api_init_safe(void *handle);
bool il2cpp_is_ready();
uint64_t il2cpp_get_base_address();

bool il2cpp_dump_to_file(const char *target_file_or_dir, int mode,
                         size_t *out_assemblies, size_t *out_classes, size_t *out_methods,
                         std::string *out_cs_path, std::string *out_json_path,
                         std::string *out_error,
                         std::function<void(int, int, const char*)> progress_cb);

#endif //ZYGISK_IL2CPPDUMPER_IL2CPP_DUMP_H
