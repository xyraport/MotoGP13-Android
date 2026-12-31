#include <cmath>
#include <atomic>
#include <cstdint>

#include <vector>
#include <algorithm>
#include <map>
#include <string>
#include <mutex>
#include <dirent.h>
#include <sys/stat.h>
#include <cstring>
#include <strings.h>
#include <ppc_recomp_shared.h>
#include "title.h"
#include "guest.h"
#include "log.h"
#include "heap_trace.h"
#include "gpu/gpu.h"
#include <cstdint>
// CheckArenaWaitDeadlock now in gpu/d3d_hooks.cpp
unsigned heaptrace::Snapshot(heaptrace::Entry*, unsigned) { return 0; }













GUEST_HOOK(827341A8) { static const int add[42] = {32,20,16,16,0,16,16,0,0,0,12,0,20,24,0,24,24,0,0,4,8,0,0,0,0,0,0,0,8,0,0,0,4,16,0,12,4,0,0,0,8,-1}; uint32_t idx = ctx.r4.u32 - 84; ctx.r3.u64 = ((ctx.r5.u32 + 11) << 2) & 0xFFFFFFFCu; if (idx <= 41) { if (add[idx] < 0) ctx.r3.u64 += (ctx.r6.u32 << 2) & 0xFFFFFFFCu; else ctx.r3.u64 += add[idx]; } LOGI("gate167 827341A8 r4 %08X -> %08X", ctx.r4.u32, ctx.r3.u32); }


static void mgp13LogGuestString(const char* tag, uint32_t addr) {
    char out[256]; int n = 0;
    if (addr) {
        for (; n < 240; n++) {
            uint8_t c = *GuestPtr<uint8_t>(addr + n);
            if (!c) break;
            out[n] = (c >= 32 && c < 127) ? char(c) : '.';
        }
    }
    out[n] = 0;
}
GUEST_HOOK(8291A450) { mgp13LogGuestString("fatal", ctx.r3.u32); GUEST_ORIG(8291A450)(ctx, base); }

















































































































extern "C" {
#include <mspack.h>
#include <lzx.h>
}
namespace { struct MR{const uint8_t*d;const uint8_t*e;int sz=0;int pad=0;}; struct MW{uint8_t*d;size_t sz;}; int MRF(mspack_file*f,void*b,int n){auto*s=(MR*)f;if(s->sz==0){if(s->pad){s->pad=0;if(n<1)return 0;*(uint8_t*)b=0;return 1;}if(s->d+2>s->e)return 0;uint16_t z=uint16_t((s->d[0]<<8)|s->d[1]);s->d+=2;if((z&0xFF00)==0xFF00){if(s->d+3>s->e)return 0;s->d+=1;z=uint16_t((s->d[0]<<8)|s->d[1]);s->d+=2;}s->sz=z;s->pad=z&1;}int m=std::min(std::min(s->sz,n),int(s->e-s->d));if(m<=0)return 0;memcpy(b,s->d,m);s->d+=m;s->sz-=m;return m;} int MWF(mspack_file*f,void*b,int n){auto*s=(MW*)f;size_t m=std::min(s->sz,size_t(n));memcpy(s->d,b,m);s->d+=m;s->sz-=m;return int(m);} void*MA(mspack_system*,size_t n){return operator new(n);} void MF(void*p){operator delete(p);} void MC(void*a,void*b,size_t n){memcpy(b,a,n);} mspack_system MS={nullptr,nullptr,MRF,MWF,nullptr,nullptr,nullptr,MA,MF,MC}; int MDec(const uint8_t*src,size_t sl,uint8_t*dst,size_t dl){MR r{src,src+sl};MW w{dst,dl};auto*z=lzxd_init(&MS,(mspack_file*)&r,(mspack_file*)&w,17,0,int(std::min(sl,size_t(0x10000))),(off_t)dl,0);if(!z)return -1;int rc=lzxd_decompress(z,(off_t)dl);lzxd_free(z);return rc;} }



extern "C" {
#include <mspack.h>
#include <lzx.h>
}



extern "C" {
#include <mspack.h>
#include <lzx.h>
}



extern "C" {
#include <mspack.h>
#include <lzx.h>
}



extern "C" {
#include <mspack.h>
#include <lzx.h>
}



extern "C" {
#include <mspack.h>
#include <lzx.h>
}



extern "C" {
#include <mspack.h>
#include <lzx.h>
}



extern "C" {
#include <mspack.h>
#include <lzx.h>
}



extern "C" {
#include <mspack.h>
#include <lzx.h>
}



extern "C" {
#include <mspack.h>
#include <lzx.h>
}



extern "C" {
#include <mspack.h>
#include <lzx.h>
}



extern "C" {
#include <mspack.h>
#include <lzx.h>
}



extern "C" {
#include <mspack.h>
#include <lzx.h>
}



extern "C" {
#include <mspack.h>
#include <lzx.h>
}



extern "C" {
#include <mspack.h>
#include <lzx.h>
}



extern "C" {
#include <mspack.h>
#include <lzx.h>
}



extern "C" {
#include <mspack.h>
#include <lzx.h>
}



extern "C" {
#include <mspack.h>
#include <lzx.h>
}



extern "C" {
#include <mspack.h>
#include <lzx.h>
}



extern "C" {
#include <mspack.h>
#include <lzx.h>
}



extern "C" {
#include <mspack.h>
#include <lzx.h>
}



extern "C" {
#include <mspack.h>
#include <lzx.h>
}



extern "C" {
#include <mspack.h>
#include <lzx.h>
}



extern "C" {
#include <mspack.h>
#include <lzx.h>
}



extern "C" {
#include <mspack.h>
#include <lzx.h>
}



extern "C" {
#include <mspack.h>
#include <lzx.h>
}



extern "C" {
#include <mspack.h>
#include <lzx.h>
}



extern "C" {
#include <mspack.h>
#include <lzx.h>
}



extern "C" {
#include <mspack.h>
#include <lzx.h>
}



extern "C" {
#include <mspack.h>
#include <lzx.h>
}



extern "C" {
#include <mspack.h>
#include <lzx.h>
}



extern "C" {
#include <mspack.h>
#include <lzx.h>
}



extern "C" {
#include <mspack.h>
#include <lzx.h>
}



extern "C" {
#include <mspack.h>
#include <lzx.h>
}



extern "C" {
#include <mspack.h>
#include <lzx.h>
}



extern "C" {
#include <mspack.h>
#include <lzx.h>
}
namespace { std::map<std::string,std::vector<uint8_t>>& MixCache249(){ static std::map<std::string,std::vector<uint8_t>> c; return c; } std::mutex& MixMutex249(){ static std::mutex m; return m; } }



extern "C" {
#include <mspack.h>
#include <lzx.h>
}
namespace { std::map<std::string,std::vector<uint8_t>>& MixCache250(){ static std::map<std::string,std::vector<uint8_t>> c; return c; } std::mutex& MixMutex250(){ static std::mutex m; return m; } }



extern "C" {
#include <mspack.h>
#include <lzx.h>
}



extern "C" {
#include <mspack.h>
#include <lzx.h>
}



extern "C" {
#include <mspack.h>
#include <lzx.h>
}
namespace { std::map<std::string,std::vector<uint8_t>>& MixCache251(){ static std::map<std::string,std::vector<uint8_t>> c; return c; } std::mutex& MixMutex251(){ static std::mutex m; return m; } }



extern "C" {
#include <mspack.h>
#include <lzx.h>
}
namespace { std::map<std::string,std::vector<uint8_t>>& MixCache252(){ static std::map<std::string,std::vector<uint8_t>> c; return c; } std::mutex& MixMutex252(){ static std::mutex m; return m; } }



extern "C" {
#include <mspack.h>
#include <lzx.h>
}
namespace { std::map<std::string,std::vector<uint8_t>>& MixCache253(){ static std::map<std::string,std::vector<uint8_t>> c; return c; } std::mutex& MixMutex253(){ static std::mutex m; return m; } }



extern "C" {
#include <mspack.h>
#include <lzx.h>
}



extern "C" {
#include <mspack.h>
#include <lzx.h>
}
namespace { std::map<std::string,std::vector<uint8_t>>& MixCache254(){ static std::map<std::string,std::vector<uint8_t>> c; return c; } std::mutex& MixMutex254(){ static std::mutex m; return m; } }



extern "C" {
#include <mspack.h>
#include <lzx.h>
}
namespace { std::map<std::string,std::vector<uint8_t>>& MixCache255(){ static std::map<std::string,std::vector<uint8_t>> c; return c; } std::mutex& MixMutex255(){ static std::mutex m; return m; } }



extern "C" {
#include <mspack.h>
#include <lzx.h>
}
namespace { std::map<std::string,std::vector<uint8_t>>& MixCache256(){ static std::map<std::string,std::vector<uint8_t>> c; return c; } std::mutex& MixMutex256(){ static std::mutex m; return m; } }



extern "C" {
#include <mspack.h>
#include <lzx.h>
}
namespace { std::map<std::string,std::vector<uint8_t>>& MixCache257(){ static std::map<std::string,std::vector<uint8_t>> c; return c; } std::mutex& MixMutex257(){ static std::mutex m; return m; } }



extern "C" {
#include <mspack.h>
#include <lzx.h>
}
namespace { std::map<std::string,std::vector<uint8_t>>& MixCache258(){ static std::map<std::string,std::vector<uint8_t>> c; return c; } std::mutex& MixMutex258(){ static std::mutex m; return m; } }



extern "C" {
#include <mspack.h>
#include <lzx.h>
}
namespace { std::map<std::string,std::vector<uint8_t>>& MixCache259(){ static std::map<std::string,std::vector<uint8_t>> c; return c; } std::mutex& MixMutex259(){ static std::mutex m; return m; } }



GUEST_HOOK(825EF040) { char b[512]; snprintf(b,sizeof b,"[i] RAW261 xcompress r3 %08X r4 %08X r5 %08X r6 %08X r7 %08X r8 %08X lr %08X",ctx.r3.u32,ctx.r4.u32,ctx.r5.u32,ctx.r6.u32,ctx.r7.u32,ctx.r8.u32,(uint32_t)ctx.lr); mgp13log::RawLine(105,b); GUEST_ORIG(825EF040)(ctx, base); snprintf(b,sizeof b,"[i] RAW261 xcompress -> %08X",ctx.r3.u32); mgp13log::RawLine(105,b); }
GUEST_HOOK(825EFA98) { char b[512]; snprintf(b,sizeof b,"[i] RAW261 dispatch r3 %08X r4 %08X r5 %08X r6 %08X r7 %08X r8 %08X lr %08X",ctx.r3.u32,ctx.r4.u32,ctx.r5.u32,ctx.r6.u32,ctx.r7.u32,ctx.r8.u32,(uint32_t)ctx.lr); mgp13log::RawLine(105,b); GUEST_ORIG(825EFA98)(ctx, base); snprintf(b,sizeof b,"[i] RAW261 dispatch -> %08X",ctx.r3.u32); mgp13log::RawLine(105,b); }
GUEST_HOOK(82DF5990) { char b[256]; snprintf(b,sizeof b,"[i] RAW261 ctor obj %08X r4 %08X r5 %08X flag %08X lr %08X",ctx.r3.u32,ctx.r4.u32,ctx.r5.u32,ctx.r6.u32,(uint32_t)ctx.lr); mgp13log::RawLine(105,b); GUEST_ORIG(82DF5990)(ctx, base); snprintf(b,sizeof b,"[i] RAW261 ctor -> %08X inner %08X",ctx.r3.u32,(uint32_t)*GuestPtr<be32>(ctx.r3.u32+356)); mgp13log::RawLine(105,b); }
GUEST_HOOK(82DF50F0) { uint32_t obj=ctx.r3.u32; uint32_t inner=(uint32_t)*GuestPtr<be32>(obj+356); uint32_t vt=inner?(uint32_t)*GuestPtr<be32>(inner):0; char b[768]; snprintf(b,sizeof b,"[i] RAW261 validate obj %08X inner %08X vt %08X lr %08X f4 %08X f8 %08X f12 %08X f16 %08X f20 %08X f24 %08X f28 %08X f32 %08X f36 %08X f40 %08X f44 %08X f48 %08X f52 %08X f56 %08X f60 %08X f64 %08X s8 %08X s20 %08X s36 %08X",obj,inner,vt,(uint32_t)ctx.lr,(uint32_t)*GuestPtr<be32>(inner+4),(uint32_t)*GuestPtr<be32>(inner+8),(uint32_t)*GuestPtr<be32>(inner+12),(uint32_t)*GuestPtr<be32>(inner+16),(uint32_t)*GuestPtr<be32>(inner+20),(uint32_t)*GuestPtr<be32>(inner+24),(uint32_t)*GuestPtr<be32>(inner+28),(uint32_t)*GuestPtr<be32>(inner+32),(uint32_t)*GuestPtr<be32>(inner+36),(uint32_t)*GuestPtr<be32>(inner+40),(uint32_t)*GuestPtr<be32>(inner+44),(uint32_t)*GuestPtr<be32>(inner+48),(uint32_t)*GuestPtr<be32>(inner+52),(uint32_t)*GuestPtr<be32>(inner+56),(uint32_t)*GuestPtr<be32>(inner+60),(uint32_t)*GuestPtr<be32>(inner+64),(uint32_t)*GuestPtr<be32>(vt+8),(uint32_t)*GuestPtr<be32>(vt+20),(uint32_t)*GuestPtr<be32>(vt+36)); mgp13log::RawLine(105,b); GUEST_ORIG(82DF50F0)(ctx, base); snprintf(b,sizeof b,"[i] RAW261 validate -> %08X innerf44 %08X f12 %08X f24 %08X",ctx.r3.u32,(uint32_t)*GuestPtr<be32>(inner+44),(uint32_t)*GuestPtr<be32>(inner+12),(uint32_t)*GuestPtr<be32>(inner+24)); mgp13log::RawLine(105,b); }
extern "C" {
#include <mspack.h>
#include <lzx.h>
}
#include <list>
namespace mix261 {
    static const char* kRoot = "/storage/emulated/0/Android/data/com.motogp13.recomp/files/game";
    struct Info { std::string path; uint32_t fs = 0; bool packed = false; size_t start0 = 0; std::vector<uint32_t> len; std::vector<uint64_t> off; uint64_t total = 0; };
    struct Block { const Info* file; size_t k; std::vector<uint8_t> data; };
    static void Say(const char* text) { mgp13log::RawLine(105, text); }
    static uint32_t Be32(const uint8_t* p) { return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | p[3]; }

    static bool Parse(const std::string& path, Info& info)
    {
        struct stat st;
        if (stat(path.c_str(), &st) || st.st_size <= 0) return false;
        FILE* f = fopen(path.c_str(), "rb");
        if (!f) return false;
        info.path = path; info.fs = uint32_t(st.st_size);
        uint8_t h[16] = {};
        if (fread(h, 1, 16, f) == 16 && h[0] == 0x0F && h[1] == 0xF5 && h[2] == 0x12 && h[3] == 0xED)
        {
            const bool wide = (Be32(h + 12) & 0x400000) != 0;
            const size_t n = (size_t(info.fs) + 0x1FFFF) / 0x20000;
            const size_t bytes = wide ? n * 4 : (n * 20 + 7) / 8;
            std::vector<uint8_t> table(bytes);
            if (fread(table.data(), 1, bytes, f) == bytes)
            {
                for (size_t k = 0; k < n; k++)
                {
                    uint32_t v = 0;
                    if (wide) v = Be32(table.data() + k * 4);
                    else for (int i = 0; i < 20; i++) { const size_t bit = k * 20 + i; v = (v << 1) | ((table[bit / 8] >> (7 - bit % 8)) & 1); }
                    info.off.push_back(info.total);
                    info.len.push_back(v);
                    info.total += v;
                }
                info.start0 = (16 + bytes + 3) & ~size_t(3);
                info.packed = true;
                char b[512];
                snprintf(b, sizeof b, "[i] RAW261 mix %s fs %u chunks %zu tabel %d total %llu", path.c_str(), info.fs, n, wide ? 32 : 20, (unsigned long long)info.total);
                Say(b);
            }
        }
        fclose(f);
        return true;
    }

    static void Scan(const std::string& dir, std::vector<Info>& out, int depth)
    {
        DIR* d = opendir(dir.c_str());
        if (!d) return;
        while (struct dirent* e = readdir(d))
        {
            if (e->d_name[0] == '.') continue;
            const std::string p = dir + "/" + e->d_name;
            struct stat st;
            if (stat(p.c_str(), &st)) continue;
            if (S_ISDIR(st.st_mode)) { if (depth < 2) Scan(p, out, depth + 1); continue; }
            const size_t n = strlen(e->d_name);
            if (n > 4 && !strcasecmp(e->d_name + n - 4, ".mix")) { Info info; if (Parse(p, info)) out.push_back(std::move(info)); }
        }
        closedir(d);
    }

    static const std::vector<Info>& Files()
    {
        static const std::vector<Info> files = [] { std::vector<Info> v; Scan(kRoot, v, 0); return v; }();
        return files;
    }

    // Only the chunks a read touches are decoded; 64 MB of them are kept.
    static size_t Read(const Info& info, uint64_t pos, uint8_t* dst, size_t want)
    {
        if (!info.packed)
        {
            FILE* f = fopen(info.path.c_str(), "rb");
            if (!f) return 0;
            size_t got = 0;
            if (pos < info.fs && !fseek(f, long(pos), SEEK_SET)) got = fread(dst, 1, want, f);
            fclose(f);
            return got;
        }
        static std::mutex lock;
        static std::list<Block> cache;
        static size_t held = 0;
        std::lock_guard<std::mutex> guard(lock);
        size_t done = 0;
        while (done < want && pos + done < info.total)
        {
            const uint64_t at = pos + done;
            const size_t k = size_t(std::upper_bound(info.off.begin(), info.off.end(), at) - info.off.begin()) - 1;
            auto it = cache.begin();
            while (it != cache.end() && !(it->file == &info && it->k == k)) ++it;
            if (it == cache.end())
            {
                const size_t sa = k ? k * size_t(0x20000) : info.start0;
                const size_t se = std::min((k + 1) * size_t(0x20000), size_t(info.fs));
                std::vector<uint8_t> packed(se > sa ? se - sa : 0), plain(info.len[k]);
                int rc = -1;
                if (FILE* f = fopen(info.path.c_str(), "rb"))
                {
                    if (!packed.empty() && !fseek(f, long(sa), SEEK_SET) && fread(packed.data(), 1, packed.size(), f) == packed.size())
                        rc = MDec(packed.data(), packed.size(), plain.data(), plain.size());
                    fclose(f);
                }
                if (rc != 0)
                {
                    char b[512];
                    snprintf(b, sizeof b, "[i] RAW261 GAGAL decode %s chunk %zu rc %d len %zu", info.path.c_str(), k, rc, plain.size());
                    Say(b);
                    break;
                }
                held += plain.size();
                cache.push_front(Block{ &info, k, std::move(plain) });
                while (held > 64u * 1024 * 1024 && cache.size() > 1) { held -= cache.back().data.size(); cache.pop_back(); }
                it = cache.begin();
            }
            else cache.splice(cache.begin(), cache, it);
            const size_t inside = size_t(at - info.off[k]);
            const size_t n = std::min(want - done, it->data.size() - inside);
            memcpy(dst + done, it->data.data() + inside, n);
            done += n;
        }
        return done;
    }
}

GUEST_HOOK(82DF1D48)
{
    const uint32_t obj = ctx.r3.u32, buf = ctx.r4.u32, len = ctx.r5.u32;
    const uint32_t sz = (uint32_t)*GuestPtr<be32>(obj + 44);
    for (const mix261::Info& info : mix261::Files())
    {
        if (info.fs != sz && info.fs != sz + 16) continue;
        const uint32_t pos = (uint32_t)*GuestPtr<be32>(obj + 24);
        const uint32_t got = (uint32_t)mix261::Read(info, pos, base + buf, len);
        *GuestPtr<be32>(obj + 24) = pos + got;
        *GuestPtr<be32>(obj + 12) = pos + got;
        ctx.r3.u64 = got;
        return;
    }
    GUEST_ORIG(82DF1D48)(ctx, base);
}
GUEST_HOOK(82F9FF10)
{
    GUEST_ORIG(82F9FF10)(ctx, base);
    for (const mix261::Info& info : mix261::Files())
        if (info.packed && ctx.r3.u32 == info.fs) { ctx.r3.u64 = info.total; break; }
}
GUEST_HOOK(82DEB640) { GUEST_ORIG(82DEB640)(ctx, base); }
GUEST_HOOK(82DF4758) { GUEST_ORIG(82DF4758)(ctx, base); }


#include <cstdio>
extern "C" void raw275_missb(unsigned from, unsigned to)
{
    if (std::FILE* f = std::fopen("/storage/emulated/0/Android/data/com.motogp13.recomp/files/missb.txt", "a"))
    {
        std::fprintf(f, "RAW275 RAW276 RAW294 RAW295 sub_%08X -> %08X\n", from, to);
        std::fclose(f);
    }
}



// ---- RAW345 (measure only): who writes the broken camera position? ----
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <string>
#include <cstring>
#include <ctime>
#include <vector>
#include <algorithm>
#include <map>
#include <unistd.h>
#include <csignal>
#include <dlfcn.h>
#include <sys/mman.h>
#include <ucontext.h>
#include "guest_memory.h"
#include "log.h"

extern "C" { volatile unsigned raw345_on = 0; }
namespace raw345
{
    constexpr int kWatch = 8, kSlots = 64;
    std::atomic<uintptr_t> target[kWatch];   // host address of the 12 bytes
    struct Slot { std::atomic<int> tid; uintptr_t pc, lr, at; };
    Slot slot[kSlots];
    std::atomic<int> pending{ 0 };
    std::atomic<bool> rearm{ false };
    std::atomic<uint32_t> faults{ 0 }, writes{ 0 };
    struct sigaction previous;
    uintptr_t pageSize = 4096;

    inline bool Broken(uint32_t be) { return (__builtin_bswap32(be) & 0x7F800000u) == 0x7F800000u; }
    inline uintptr_t PageOf(uintptr_t p) { return p & ~(pageSize - 1); }

    void Protect(int protection)
    {
        for (auto& t : target)
            if (const uintptr_t a = t.load(std::memory_order_relaxed))
                mprotect(reinterpret_cast<void*>(PageOf(a)), pageSize, protection);
    }

    void OnFault(int sig, siginfo_t* info, void* context)
    {
        const uintptr_t fault = reinterpret_cast<uintptr_t>(info->si_addr);
        bool ours = false;
        uintptr_t hit = 0;
        for (auto& t : target)
        {
            const uintptr_t a = t.load(std::memory_order_relaxed);
            if (!a || PageOf(a) != PageOf(fault)) continue;
            ours = true;
            if (fault + 32 > a && fault < a + 12) hit = a;
        }
        if (!ours || info->si_code != SEGV_ACCERR)
        {
            if (previous.sa_flags & SA_SIGINFO) previous.sa_sigaction(sig, info, context);
            else if (previous.sa_handler != SIG_DFL && previous.sa_handler != SIG_IGN) previous.sa_handler(sig);
            else sigaction(SIGSEGV, &previous, nullptr);
            return;
        }
        mprotect(reinterpret_cast<void*>(PageOf(fault)), pageSize, PROT_READ | PROT_WRITE);
        rearm.store(true, std::memory_order_release);
        faults++;
        if (!hit) return;
        writes++;
        const ucontext_t* uc = static_cast<const ucontext_t*>(context);
#if defined(__aarch64__)
        const uintptr_t pc = uc->uc_mcontext.pc, lr = uc->uc_mcontext.regs[30];
#else
        const uintptr_t pc = uc->uc_mcontext.gregs[REG_RIP], lr = 0;
#endif
        const int tid = int(gettid());
        for (auto& s : slot)
        {
            int expected = 0;
            if (!s.tid.compare_exchange_strong(expected, -1)) continue;
            s.pc = pc; s.lr = lr; s.at = hit;
            s.tid.store(tid, std::memory_order_release);
            pending++;
            break;
        }
    }

    std::string Where(uintptr_t code)
    {
        Dl_info d{};
        char text[320];
        if (!code || !dladdr(reinterpret_cast<void*>(code), &d) || !d.dli_fbase) { std::snprintf(text, sizeof text, "?%llx", (unsigned long long)code); return text; }
        const char* file = d.dli_fname ? std::strrchr(d.dli_fname, '/') : nullptr;
        std::snprintf(text, sizeof text, "%s+0x%llx(%s)", file ? file + 1 : "?", (unsigned long long)(code - uintptr_t(d.dli_fbase)), d.dli_sname ? d.dli_sname : "-");
        return text;
    }
}

extern "C" void raw345_check(const char* name, unsigned long long lr)
{
    using namespace raw345;
    {
        static std::atomic<long> told{ 0 };
        long was = told.load(std::memory_order_relaxed);
        const long now = long(time(nullptr));
        if (now - was >= 5 && told.compare_exchange_strong(was, now))
        {
            char text[160];
            std::snprintf(text, sizeof text, "[w] RAW347 jebakan: %u tulisan di halaman, %u kena alamat", faults.load(), writes.load());
            mgp13log::RawLine('w', text);
        }
    }
    if (pending.load(std::memory_order_acquire))
    {
        static std::atomic<int> reports{ 0 };
        static std::atomic<uintptr_t> known[48];
        const int me = int(gettid());
        for (auto& s : slot)
        {
            if (s.tid.load(std::memory_order_acquire) != me) continue;
            // The trapped store has run by now: this thread reached its next function entry.
            const uintptr_t pc = s.pc, hostLr = s.lr, at = s.at;
            s.tid.store(0, std::memory_order_release);
            pending--;
            uint32_t w[3];
            std::memcpy(w, reinterpret_cast<const void*>(at), 12);
            const uint32_t hx = __builtin_bswap32(w[0]), hy = __builtin_bswap32(w[1]);
            const bool bad = Broken(w[1]) || Broken(w[2]) || (hx != 0 && hx != hy && (hx & hy) == hx);
            static std::atomic<int> times[48];
            int index = -1;
            for (int i = 0; i < 48 && index < 0; i++)
            {
                uintptr_t expected = 0;
                if (known[i].compare_exchange_strong(expected, pc) || expected == pc) index = i;
            }
            // At most two good and four bad lines for one instruction, so one writer cannot fill the log.
            static std::atomic<int> good[48];
            if (index < 0 || (bad ? times[index]++ >= 4 : good[index]++ >= 2) || reports++ >= 200) continue;
            char line[1100];
            std::snprintf(line, sizeof line, "[w] RAW347 PENULIS %s %08X nilai %08X %08X %08X tid %d pc %s dari %s fungsi %s lrTamu %08X",
                          bad ? "RUSAK" : "baik", uint32_t(at - uintptr_t(guest::Base())), __builtin_bswap32(w[0]), __builtin_bswap32(w[1]), __builtin_bswap32(w[2]),
                          me, Where(pc).c_str(), Where(hostLr).c_str(), name, uint32_t(lr));
            mgp13log::RawLine('w', line);
        }
    }
    if (rearm.load(std::memory_order_relaxed) && rearm.exchange(false)) Protect(PROT_READ);
}

// Called by the command processor with the three words of a broken camera position (host order).
extern "C" void raw345_scan(uint32_t x, uint32_t y, uint32_t z)
{
    static int scans = 0;
    static time_t last = 0;
    static std::map<uint32_t, int> seenAt;
    const time_t now = time(nullptr);
    if (scans < 20) { scans++; char t[200]; std::snprintf(t, sizeof t, "[w] RAW345 RAW348 kamera masih rusak %08X %08X %08X", x, y, z); mgp13log::RawLine('w', t); }
    return;   // RAW348: the memory trap is retired
    scans++;
    last = now;
    const uint32_t pattern[3] = { __builtin_bswap32(x), __builtin_bswap32(y), __builtin_bswap32(z) };
    const uintptr_t base = reinterpret_cast<uintptr_t>(guest::Base());
    std::vector<uint32_t> hits;
    if (std::FILE* maps = std::fopen("/proc/self/maps", "r"))
    {
        char row[600];
        while (std::fgets(row, sizeof row, maps))
        {
            unsigned long long lo = 0, hi = 0;
            char perms[8] = {};
            if (std::sscanf(row, "%llx-%llx %7s", &lo, &hi, perms) != 3 || perms[0] != 'r' || perms[1] != 'w') continue;
            uintptr_t from = std::max(uintptr_t(lo), base), to = std::min(uintptr_t(hi), uintptr_t(base + 0x100000000ull));
            for (uintptr_t p = from; p + 12 <= to && hits.size() < 100000; p += 4)
            {
                if (*reinterpret_cast<const uint32_t*>(p) != pattern[0] || std::memcmp(reinterpret_cast<const void*>(p), pattern, 12)) continue;
                const uint32_t guest = uint32_t(p - base);
                if (guest >= 0x7FC80000u && guest < 0x7FD00000u) continue;   // GPU registers, not a source
                bool alias = false;
                if (guest >= 0xC0000000u) alias = std::binary_search(hits.begin(), hits.end(), guest - 0x20000000u);
                if (!alias) hits.push_back(guest);
            }
        }
        std::fclose(maps);
    }
    char line[500];
    std::snprintf(line, sizeof line, "[w] RAW345 cari ke-%d nilai %08X %08X %08X ketemu %zu", scans, x, y, z, hits.size());
    mgp13log::RawLine('w', line);
    // A place that holds the current camera position again in a later search is a lasting
    // variable, not one of the throw-away copies made for drawing.
    std::vector<std::pair<int, uint32_t>> stable;
    for (uint32_t a : hits)
    {
        const int n = ++seenAt[a];
        if (n >= 2) stable.push_back({ -n, a });
    }
    std::sort(stable.begin(), stable.end());
    std::snprintf(line, sizeof line, "[w] RAW347 alamat yang berulang: %zu", stable.size());
    mgp13log::RawLine('w', line);
    for (size_t i = 0; i < stable.size() && i < 24; i++)
    {
        const uint32_t a = stable[i].second;
        int used = std::snprintf(line, sizeof line, "[w] RAW347 tetap %08X %dx :", a, -stable[i].first);
        if (a >= 32 && (a & 0xFFF) >= 32 && (a & 0xFFF) <= 0xFC0)
            for (int k = -8; k < 12; k++)
            {
                uint32_t w;
                std::memcpy(&w, guest::Base() + a + k * 4, 4);
                used += std::snprintf(line + used, sizeof line - used, " %08X", __builtin_bswap32(w));
            }
        mgp13log::RawLine('w', line);
    }
    std::vector<uint32_t> pick;
    for (size_t i = 0; i < stable.size() && pick.size() < 8; i++) pick.push_back(stable[i].second);
    if (pick.empty()) return;
    static bool installed = false;
    if (!installed)
    {
        raw345::pageSize = uintptr_t(sysconf(_SC_PAGESIZE));
        struct sigaction action {};
        action.sa_sigaction = raw345::OnFault;
        action.sa_flags = SA_SIGINFO | SA_NODEFER | SA_ONSTACK;
        sigemptyset(&action.sa_mask);
        installed = sigaction(SIGSEGV, &action, &raw345::previous) == 0;
        if (!installed) return;
    }
    raw345::Protect(PROT_READ | PROT_WRITE);
    for (size_t i = 0; i < 8; i++)
    {
        raw345::target[i].store(i < pick.size() ? reinterpret_cast<uintptr_t>(guest::Base()) + pick[i] : 0, std::memory_order_relaxed);
        if (i < pick.size())
        {
            std::snprintf(line, sizeof line, "[w] RAW347 pantau %08X", pick[i]);
            mgp13log::RawLine('w', line);
        }
    }
    raw345::Protect(PROT_READ);
    raw345_on = 1;
}

// ---- RAW348: evidence that the repaired vslo128 runs, and with which shift ----
extern "C" void raw348_vslo(const char* name, unsigned shift)
{ return;   // RAW580
    static std::atomic<unsigned long long> calls{ 0 }, shifted{ 0 };
    static std::atomic<const char*> named[16];
    static std::atomic<long> told{ 0 };
    calls++;
    if (!shift) return;
    shifted++;
    for (auto& n : named)
    {
        const char* expected = nullptr;
        if (n.compare_exchange_strong(expected, name))
        {
            char line[200];
            std::snprintf(line, sizeof line, "[w] RAW348 vslo dipakai %s geser %u", name, shift);
            mgp13log::RawLine('w', line);
            break;
        }
        if (expected == name) break;
    }
    long was = told.load(std::memory_order_relaxed);
    const long now = long(time(nullptr));
    if (now - was >= 10 && told.compare_exchange_strong(was, now))
    {
        char line[200];
        std::snprintf(line, sizeof line, "[w] RAW348 jumlah: %llu panggilan, %llu dengan geseran", calls.load(), shifted.load());
        mgp13log::RawLine('w', line);
    }
}


// RAW358: the title waits for the GPU by spinning (D3D BlockOnFence 8260F140 calls 825F6DA8 in a
// loop). The console's db16cyc delay compiles to nothing here, so the wait burns a whole core.
// Short waits still spin; a wait that goes on naps between looks.
#include <time.h>
GUEST_HOOK(825F6DA8)
{
    static thread_local uint32_t spins358 = 0;
    static thread_local uint64_t last358 = 0;
    GUEST_ORIG(825F6DA8)(ctx, base);
    if (ctx.r3.u32 != 1) return;            // done waiting
    const auto now358 = [] { timespec t{}; clock_gettime(CLOCK_MONOTONIC, &t); return uint64_t(t.tv_sec) * 1000000000ull + uint64_t(t.tv_nsec); };
    const uint64_t now = now358();
    if (now - last358 > 1000000ull) spins358 = 0;   // a new wait
    if (++spins358 > 64)
    {
        static bool told358 = false;
        if (!told358) { told358 = true; LOGI("RAW358 tunggu GPU pakai tidur pendek"); }
        const timespec nap{ 0, 50000 };
        nanosleep(&nap, nullptr);
    }
    last358 = now358();
}

// RAW810: the title's flip request (r3: bits 0-7 late threshold in percent, bits 8-11 interval).
// A frame that misses its blank is shown at once only while the scan is below the threshold;
// past it the frame waits for the next blank, so 34 ms became 50. Threshold 100: never wait.
GUEST_HOOK(82609A60)
{
    static bool told810 = false;
    if (!told810) { told810 = true; LOGI("RAW810 flip interval %u ambang %u", (ctx.r3.u32 >> 8) & 15u, ctx.r3.u32 & 255u); }
    ctx.r3.u64 = (ctx.r3.u32 & ~255u) | 100u;
    GUEST_ORIG(82609A60)(ctx, base);
}