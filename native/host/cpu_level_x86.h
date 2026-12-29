// SPDX-FileCopyrightText: 2026 keepvaibin
// SPDX-License-Identifier: GPL-3.0-only
// Which build of Nebula this CPU runs:
//   x86-64-v3: AVX, AVX2, FMA3, F16C, MOVBE, BMI1, BMI2, LZCNT, with the OS saving the XMM and YMM registers.
//   x86-64-v2: SSSE3, SSE4.1, SSE4.2, POPCNT.
//   x86-64:    the baseline (SSE2 and long mode).
//   unsupported: no SSE2 or no long mode (a 32-bit-only processor): no build runs, and Setup refuses it.
// One pure decision, nebula_choose_tier(features), is the only place the rules live. Every CPUID reader in the
// installer and host turns its leaves into NebulaCpuFeatures with nebula_features_from_cpuid and asks that function,
// so the programs, the starter, the renderer checks and Setup cannot disagree about a CPU.
// The host loads the game module built for the CPU's level (Windows: x86-64-v2\\smg_game.dll or x86-64\\smg_game.dll;
// Linux: x86-64-v2/libsmg_game.so). Static: each program (host_entry_win32.cpp, built without code past the baseline,
// and host_main.cpp, built for the host's level) keeps its own copy, so the linker never gives an entry point a build
// for a higher level.
#pragma once

#include <stdint.h>

// The CPUID registers and XCR0 the decision reads: leaf 0's highest leaf, leaf 1's ECX and EDX, leaf 7 subleaf 0's
// EBX, leaf 0x80000000's highest extended leaf, leaf 0x80000001's ECX and EDX, and XCR0 (0 when leaf 1 says the OS has
// no XSAVE).
struct NebulaCpuidLeaves {
    uint32_t max_leaf;
    uint32_t leaf1_ecx;
    uint32_t leaf7_ebx;
    uint32_t max_extended_leaf;
    uint32_t extended1_ecx;
    uint64_t xcr0;
    uint32_t leaf1_edx;
    uint32_t extended1_edx;
};

// The features the tier decision reads, as booleans: the CPUID test results and whether the OS saves the XMM and YMM
// registers (XCR0 bits 0 and 1, read only when CPUID leaf 1 reports OSXSAVE).
struct NebulaCpuFeatures {
    bool sse2;
    bool long_mode;
    bool ssse3;
    bool sse4_1;
    bool sse4_2;
    bool popcnt;
    bool fma;
    bool movbe;
    bool osxsave;
    bool avx;
    bool f16c;
    bool bmi1;
    bool avx2;
    bool bmi2;
    bool lzcnt;
    bool os_saves_xmm;
    bool os_saves_ymm;
};

enum class NebulaCpuLevel {
    kUnsupported = -1,
    kBaseline = 0,
    kV2 = 1,
    kV3 = 2,
};

// The CPUID leaves as features. Feature bits outside a leaf that exists read as absent (leaf 1 needs max_leaf >= 1,
// leaf 7 needs max_leaf >= 7, leaf 0x80000001 needs max_extended_leaf >= 0x80000001).
static inline NebulaCpuFeatures nebula_features_from_cpuid(const NebulaCpuidLeaves& c) {
    const bool leaf1 = c.max_leaf >= 1u;
    const bool leaf7 = c.max_leaf >= 7u;
    const bool extended1 = c.max_extended_leaf >= 0x80000001u;
    NebulaCpuFeatures f{};
    f.sse2 = leaf1 && (c.leaf1_edx & (1u << 25)) != 0u;
    f.long_mode = extended1 && (c.extended1_edx & (1u << 29)) != 0u;
    f.ssse3 = leaf1 && (c.leaf1_ecx & (1u << 9)) != 0u;
    f.sse4_1 = leaf1 && (c.leaf1_ecx & (1u << 19)) != 0u;
    f.sse4_2 = leaf1 && (c.leaf1_ecx & (1u << 20)) != 0u;
    f.popcnt = leaf1 && (c.leaf1_ecx & (1u << 23)) != 0u;
    f.fma = leaf1 && (c.leaf1_ecx & (1u << 12)) != 0u;
    f.movbe = leaf1 && (c.leaf1_ecx & (1u << 22)) != 0u;
    f.osxsave = leaf1 && (c.leaf1_ecx & (1u << 27)) != 0u;
    f.avx = leaf1 && (c.leaf1_ecx & (1u << 28)) != 0u;
    f.f16c = leaf1 && (c.leaf1_ecx & (1u << 29)) != 0u;
    f.bmi1 = leaf7 && (c.leaf7_ebx & (1u << 3)) != 0u;
    f.avx2 = leaf7 && (c.leaf7_ebx & (1u << 5)) != 0u;
    f.bmi2 = leaf7 && (c.leaf7_ebx & (1u << 8)) != 0u;
    f.lzcnt = extended1 && (c.extended1_ecx & (1u << 5)) != 0u;
    // XGETBV is run only where OSXSAVE is set; without it XCR0 is 0 and neither state is saved.
    f.os_saves_xmm = f.osxsave && (c.xcr0 & 0x1u) != 0u;
    f.os_saves_ymm = f.osxsave && (c.xcr0 & 0x2u) != 0u;
    return f;
}

// The tier: the single rule set for every caller. The baseline (SSE2 and long mode) is required first; a CPU without
// it is refused, never treated as baseline. AVX2 needs every x86-64-v3 feature and OSXSAVE with XCR0 saving both XMM
// and YMM. x86-64-v2 is tested on its own (SSSE3, SSE4.1, SSE4.2, POPCNT); lack of AVX2 does not imply v2.
static inline NebulaCpuLevel nebula_choose_tier(const NebulaCpuFeatures& f) {
    if (!f.sse2 || !f.long_mode) return NebulaCpuLevel::kUnsupported;
    const bool v3 = f.fma && f.movbe && f.osxsave && f.avx && f.f16c && f.bmi1 && f.avx2 && f.bmi2 && f.lzcnt &&
                    f.os_saves_xmm && f.os_saves_ymm;
    if (v3) return NebulaCpuLevel::kV3;
    if (f.ssse3 && f.sse4_1 && f.sse4_2 && f.popcnt) return NebulaCpuLevel::kV2;
    return NebulaCpuLevel::kBaseline;
}

static inline NebulaCpuLevel nebula_cpu_level_from_cpuid(const NebulaCpuidLeaves& c) {
    return nebula_choose_tier(nebula_features_from_cpuid(c));
}

#if (defined(_WIN32) && defined(_M_X64)) || (!defined(_WIN32) && defined(__x86_64__))
#define NEBULA_CPU_LEVEL_X86 1
#else
#define NEBULA_CPU_LEVEL_X86 0
#endif

#if NEBULA_CPU_LEVEL_X86
#if defined(_WIN32)
#include <intrin.h>
#else
#include <cpuid.h>
#endif

// This CPU's leaves. XGETBV runs only once leaf 1 says the OS enabled it (OSXSAVE): without it the instruction faults.
#if defined(__clang__) && defined(_WIN32)
__attribute__((target("xsave")))
#endif
static inline NebulaCpuidLeaves nebula_cpuid_leaves() {
    NebulaCpuidLeaves c{};
#if defined(_WIN32)
    int r[4]{};
    __cpuid(r, 0);
    c.max_leaf = static_cast<uint32_t>(r[0]);
    if (c.max_leaf >= 1u) {
        __cpuid(r, 1);
        c.leaf1_ecx = static_cast<uint32_t>(r[2]);
        c.leaf1_edx = static_cast<uint32_t>(r[3]);
    }
    if (c.max_leaf >= 7u) {
        __cpuidex(r, 7, 0);
        c.leaf7_ebx = static_cast<uint32_t>(r[1]);
    }
    __cpuid(r, static_cast<int>(0x80000000u));
    c.max_extended_leaf = static_cast<uint32_t>(r[0]);
    if (c.max_extended_leaf >= 0x80000001u) {
        __cpuid(r, static_cast<int>(0x80000001u));
        c.extended1_ecx = static_cast<uint32_t>(r[2]);
        c.extended1_edx = static_cast<uint32_t>(r[3]);
    }
    if ((c.leaf1_ecx & (1u << 27)) != 0u) {
        c.xcr0 = _xgetbv(0);
    }
#else
    unsigned a = 0, b = 0, cx = 0, d = 0;
    c.max_leaf = __get_cpuid_max(0u, nullptr);
    if (c.max_leaf >= 1u) {
        __cpuid(1u, a, b, cx, d);
        c.leaf1_ecx = cx;
        c.leaf1_edx = d;
    }
    if (c.max_leaf >= 7u) {
        __cpuid_count(7u, 0u, a, b, cx, d);
        c.leaf7_ebx = b;
    }
    c.max_extended_leaf = __get_cpuid_max(0x80000000u, nullptr);
    if (c.max_extended_leaf >= 0x80000001u) {
        __cpuid(0x80000001u, a, b, cx, d);
        c.extended1_ecx = cx;
        c.extended1_edx = d;
    }
    if ((c.leaf1_ecx & (1u << 27)) != 0u) {
        uint32_t low = 0, high = 0;
        __asm__ volatile("xgetbv" : "=a"(low), "=d"(high) : "c"(0u));
        c.xcr0 = (static_cast<uint64_t>(high) << 32) | low;
    }
#endif
    return c;
}

// The tier of this CPU, from CPUID through nebula_choose_tier. kUnsupported means no build runs here.
static inline NebulaCpuLevel cpu_level_x86() {
    return nebula_cpu_level_from_cpuid(nebula_cpuid_leaves());
}

// Convenience predicates, all from the same cpu_level_x86().
static inline bool cpu_runs_x86_64_v3() {
    return cpu_level_x86() == NebulaCpuLevel::kV3;
}

static inline bool cpu_runs_x86_64_v2() {
    return cpu_level_x86() == NebulaCpuLevel::kV2;
}

static inline bool cpu_runs_x86_64_baseline() {
    return cpu_level_x86() != NebulaCpuLevel::kUnsupported;
}
#endif
