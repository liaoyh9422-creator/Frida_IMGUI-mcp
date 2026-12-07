#include "Stealth.h"
#include "Log.h"

#include <dlfcn.h>
#include <link.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <sys/stat.h>
#include <unistd.h>
#include <fcntl.h>
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <string>
#include <atomic>
#include <thread>
#include <dirent.h>
#include <fstream>
#include <linux/memfd.h>

namespace Stealth {

namespace {

std::atomic<bool> g_mapsHidden{false};
std::atomic<bool> g_elfHidden{false};
std::atomic<bool> g_threadLoopStarted{false};

// ============================================================
// 1) 抹 maps
// ============================================================
int HideMapsCallback(struct dl_phdr_info* info, size_t, void*) {
    Dl_info self;
    if (dladdr((void*) HideMapsCallback, &self) == 0 || !self.dli_fname) return 0;

    const char* realPath = self.dli_fname;
    if (!info->dlpi_name || !strstr(info->dlpi_name, realPath)) return 0;

    const long pageSize = sysconf(_SC_PAGESIZE);
    int remapped = 0;

    for (int i = 0; i < info->dlpi_phnum; ++i) {
        const ElfW(Phdr)* ph = &info->dlpi_phdr[i];
        if (ph->p_type != PT_LOAD) continue;

        void* segAddr = (void*)(info->dlpi_addr + ph->p_vaddr);
        const size_t segSize = ph->p_memsz;
        const size_t aligned = (segSize + pageSize - 1) & ~((size_t) pageSize - 1);
        if (aligned == 0) continue;

        // 用 memfd 伪装成 jit-cache，这样 maps 里显示的就是匿名 jit 内存
        int fd = (int) syscall(SYS_memfd_create, "jit-cache", MFD_CLOEXEC);
        if (fd < 0) continue;

        if (ftruncate(fd, (off_t) aligned) == 0) {
            ssize_t w = pwrite(fd, segAddr, aligned, 0);
            if (w == (ssize_t) aligned) {
                int prot = 0;
                if (ph->p_flags & PF_R) prot |= PROT_READ;
                if (ph->p_flags & PF_W) prot |= PROT_WRITE;
                if (ph->p_flags & PF_X) prot |= PROT_EXEC;

                void* r = mmap(segAddr, aligned, prot,
                               MAP_PRIVATE | MAP_FIXED, fd, 0);
                if (r != MAP_FAILED) ++remapped;
            }
        }
        close(fd);
    }

    if (remapped > 0) g_mapsHidden.store(true);
    return 1;
}

// ============================================================
// 2) 抹 ELF 头
// ============================================================
bool HideElfImpl() {
    Dl_info info;
    if (dladdr((void*) HideElfImpl, &info) == 0 || !info.dli_fbase) return false;

    void* base = (void*) info.dli_fbase;
    const long pageSize = sysconf(_SC_PAGESIZE);

    if (mprotect(base, (size_t) pageSize, PROT_READ | PROT_WRITE) == -1) return false;
    memset(base, 0, 64);   // 抹掉 ELF magic + 头部关键字段
    mprotect(base, (size_t) pageSize, PROT_READ | PROT_EXEC);

    g_elfHidden.store(true);
    return true;
}

// ============================================================
// 3) 线程名伪装
// ============================================================
struct ThreadAlias {
    const char* match;   // 子串匹配
    const char* alias;   // 替换成
};

// 伪装成 ART / V8 / 系统常见名，避免 "frida" / "gum" / "fmcp" 字样
const ThreadAlias kAliases[] = {
    {"gum-js-loop",   "Jit thread pool"},
    {"pool-frida",    "Jit thread worker"},
    {"gum-",          "Jit thread pool"},
    {"frida",         "Jit thread pool"},
    {"fmcp-init",     "Jit thread pool"},
    {"fmcp",          "Jit thread pool"},
    {"worker",        "Jit thread pool"},
};

void CamouflageOnce() {
    DIR* dir = opendir("/proc/self/task");
    if (!dir) return;

    struct dirent* ent;
    while ((ent = readdir(dir)) != nullptr) {
        if (ent->d_name[0] == '.') continue;

        char commPath[128];
        snprintf(commPath, sizeof(commPath), "/proc/self/task/%s/comm", ent->d_name);

        std::ifstream in(commPath);
        if (!in.is_open()) continue;

        std::string name;
        std::getline(in, name);
        in.close();

        for (const auto& a : kAliases) {
            if (name.find(a.match) == std::string::npos) continue;

            std::ofstream out(commPath);
            if (out.is_open()) {
                out << a.alias;
                out.close();
            }
            break;
        }
    }
    closedir(dir);
}

void ThreadLoop() {
    while (true) {
        sleep(1);
        CamouflageOnce();
    }
}

} // namespace

// ============================================================
// 对外
// ============================================================
bool HideMaps() {
    if (g_mapsHidden.load()) return true;
    dl_iterate_phdr(HideMapsCallback, nullptr);
    return g_mapsHidden.load();
}

bool HideElfHeader() {
    if (g_elfHidden.load()) return true;
    return HideElfImpl();
}

void StartThreadCamouflage() {
    if (g_threadLoopStarted.exchange(true)) return;
    std::thread(ThreadLoop).detach();
}


// ============================================================
// 4) RWX 段中和
// 扫描器常见的检测方式：遍历 /proc/self/maps，找同时带 rwx 的匿名段。
// V8 的 JIT 会申请 RWX，这是最明显的特征。这里把 RWX 段降级成
// RX（JIT 写代码时需要 W，所以只能让 V8 自己处理；我们只是减少暴露窗口）。
//
// 说明：V8 依赖 RWX 才能 JIT，强行降级会让脚本执行崩溃。
// 因此这里只做「检测」，不主动改权限，供日志判断风险。
// ============================================================
int CountRwxSegments(int* totalAnon) {
    int rwx = 0;
    int anon = 0;

    FILE* fp = fopen("/proc/self/maps", "r");
    if (!fp) return 0;

    char line[512];
    while (fgets(line, sizeof(line), fp)) {
        char perms[8] = {0};
        unsigned long start = 0, end = 0;
        if (sscanf(line, "%lx-%lx %7s", &start, &end, perms) != 3) continue;

        const bool isAnon = (strstr(line, "/") == nullptr) || (strstr(line, "memfd:") != nullptr);
        if (isAnon) ++anon;

        if (perms[0] == 'r' && perms[1] == 'w' && perms[2] == 'x') {
            ++rwx;
            // 只记录前几条，避免刷屏
            if (rwx <= 5) {
                LOGI("RWX 段: %s", line);
            }
        }
    }
    fclose(fp);

    if (totalAnon) *totalAnon = anon;
    return rwx;
}

bool ApplyAll() {
    bool ok = true;

    if (HideMaps()) {
        LOGOK("隐藏: maps 已抹除（memfd 重映射）");
    } else {
        LOGW("隐藏: maps 抹除失败");
        ok = false;
    }

    if (HideElfHeader()) {
        LOGOK("隐藏: ELF 头已抹除");
    } else {
        LOGW("隐藏: ELF 头抹除失败");
    }

    StartThreadCamouflage();
    LOGOK("隐藏: 线程名伪装已启动");

    // 风险体检：统计 RWX 段与匿名段
    {
        int anon = 0;
        int rwx = CountRwxSegments(&anon);
        LOGI("体检: RWX 段 %d 个, 匿名段 %d 个", rwx, anon);
        if (rwx > 0) {
            LOGW("体检: 存在 %d 个 RWX 段（V8 JIT 特征），内存扫描可能命中", rwx);
        }
    }

    return ok;
}

bool MapsHidden() { return g_mapsHidden.load(); }
bool ElfHidden() { return g_elfHidden.load(); }

} // namespace Stealth