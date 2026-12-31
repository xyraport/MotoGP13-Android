// Diagnostik hang MotoGP 13: sampling stack thread yang macet di 824BBBE8.
#include "log.h"
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <dlfcn.h>
#include <pthread.h>
#include <signal.h>
#include <sys/syscall.h>
#include <thread>
#include <ucontext.h>
#include <unistd.h>

namespace
{
    constexpr int kMaxFrames = 48;
    uintptr_t g_frames[kMaxFrames];
    std::atomic<int> g_count{ -1 };
    std::atomic<bool> g_inside{ false };

    // Hanya baca register + rantai frame pointer (MGP_FRAME_POINTER=ON).
    void OnSample(int, siginfo_t*, void* context)
    {
        const auto& mc = static_cast<ucontext_t*>(context)->uc_mcontext;
        int n = 0;
        g_frames[n++] = mc.pc;
        g_frames[n++] = mc.regs[30];   // bisa dobel dengan frame 2; berguna di fungsi leaf
        uintptr_t fp = mc.regs[29];
        while (n < kMaxFrames && fp && !(fp & 15))
        {
            const uintptr_t* rec = reinterpret_cast<const uintptr_t*>(fp);
            if (!rec[1]) break;
            g_frames[n++] = rec[1];
            if (rec[0] <= fp || rec[0] - fp > (1u << 20)) break;
            fp = rec[0];
        }
        g_count.store(n, std::memory_order_release);
    }

    void Raw(const char* text) { mgp13log::RawLine('i', text); }   // lewati dedup

    void ThreadState(pid_t tid, int sample)
    {
        char path[64], stat[512] = {}, line[256];
        std::snprintf(path, sizeof path, "/proc/self/task/%d/stat", int(tid));
        std::FILE* f = std::fopen(path, "r");
        if (!f) return;
        const size_t got = std::fread(stat, 1, sizeof stat - 1, f);
        std::fclose(f);
        stat[got] = 0;
        const char* p = std::strrchr(stat, ')');
        char state = '?';
        unsigned long utime = 0, stime = 0;
        if (p) std::sscanf(p + 2, "%c %*d %*d %*d %*d %*d %*u %*u %*u %*u %*u %lu %lu", &state, &utime, &stime);
        std::snprintf(line, sizeof line, "[i] HANG s=%d state=%c utime=%lu stime=%lu", sample, state, utime, stime);
        Raw(line);
    }

    void Watch(pthread_t target, pid_t tid)
    {
        for (int sample = 0; sample < 12; sample++)
        {
            sleep(sample == 0 ? 5 : 2);
            if (!g_inside.load()) return;
            ThreadState(tid, sample);
            g_count.store(-1);
            if (pthread_kill(target, SIGRTMIN + 6) != 0) return;
            for (int i = 0; i < 100 && g_count.load(std::memory_order_acquire) < 0; i++) usleep(1000);
            const int n = g_count.load(std::memory_order_acquire);
            if (n < 0) { Raw("[i] HANG sinyal tidak dijawab"); continue; }
            for (int i = 0; i < n; i++)
            {
                Dl_info info{};
                char line[512];
                const uintptr_t a = g_frames[i];
                if (dladdr(reinterpret_cast<void*>(a), &info) && info.dli_fname)
                {
                    const char* slash = std::strrchr(info.dli_fname, '/');
                    std::snprintf(line, sizeof line, "[i] HANG s=%d #%d %s+0x%lx %s+0x%lx", sample, i,
                                  slash ? slash + 1 : info.dli_fname,
                                  (unsigned long)(a - uintptr_t(info.dli_fbase)),
                                  info.dli_sname ? info.dli_sname : "?",
                                  (unsigned long)(info.dli_saddr ? a - uintptr_t(info.dli_saddr) : 0));
                }
                else std::snprintf(line, sizeof line, "[i] HANG s=%d #%d %lx", sample, i, (unsigned long)a);
                Raw(line);
            }
        }
    }
}

void mgp13HangBegin()
{
    struct sigaction action{};
    action.sa_sigaction = OnSample;
    action.sa_flags = SA_SIGINFO | SA_RESTART;
    sigemptyset(&action.sa_mask);
    sigaction(SIGRTMIN + 6, &action, nullptr);
    g_inside.store(true);
    std::thread(Watch, pthread_self(), pid_t(syscall(SYS_gettid))).detach();
    Raw("[i] HANG sampler aktif");
}

void mgp13HangEnd() { g_inside.store(false); }
