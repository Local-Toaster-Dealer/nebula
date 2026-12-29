// SPDX-License-Identifier: GPL-3.0-only
// The CPU tier decision (host/cpu_level_x86.h): nebula_choose_tier over simulated NebulaCpuFeatures and simulated CPUID
// leaves. Every combination of the 17 feature bits is checked against an independent statement of the rules, plus the
// named cases: AVX2 bits with OSXSAVE off or XCR0 without XMM/YMM, v2-only, missing SSSE3/SSE4.1/SSE4.2/POPCNT, baseline
// only, and refused (no SSE2 or no long mode). On an x86-64 machine this CPU's answer is checked too: when it says
// x86-64-v3, an instruction of each feature runs.
#include "../host/cpu_level_x86.h"

#include <stdio.h>

#if NEBULA_CPU_LEVEL_X86
#include <immintrin.h>
#endif

namespace {
    int sFailures = 0;

    void expect(bool ok, const char* pWhat) {
        if (!ok) {
            printf("FAIL: %s\n", pWhat);
            sFailures++;
        }
    }

    constexpr uint32_t kV2Bits = (1u << 9) | (1u << 19) | (1u << 20) | (1u << 23);  // SSSE3, SSE4.1, SSE4.2, POPCNT
    constexpr uint32_t kLeaf1Others = (1u << 0) | kV2Bits | (1u << 25);

    // CPUID leaves for a CPU with every x86-64-v3 feature, and the baseline's SSE2 and long mode, with OSXSAVE on and
    // XCR0 saving XMM and YMM (0x6).
    constexpr NebulaCpuidLeaves kFullLeaves = {
        0x16u,
        kLeaf1Others | (1u << 12) | (1u << 22) | (1u << 27) | (1u << 28) | (1u << 29),
        (1u << 3) | (1u << 5) | (1u << 8),  // leaf 7 EBX: BMI1, AVX2, BMI2
        0x80000008u,
        (1u << 0) | (1u << 5) | (1u << 8),
        0x7u,
        1u << 25,  // leaf 1 EDX: SSE2
        1u << 29,  // leaf 0x80000001 EDX: long mode
    };

    // x86-64-v2 only: SSSE3, SSE4.1, SSE4.2, POPCNT, no AVX, FMA, BMI or the like.
    constexpr NebulaCpuidLeaves kV2Leaves = {
        0x16u,
        kLeaf1Others,
        0u,
        0x80000008u,
        0u,
        0u,
        1u << 25,
        1u << 29,
    };

    // Baseline only: SSE2 and long mode, no SSE3 or later.
    constexpr NebulaCpuidLeaves kBaselineLeaves = {
        0x16u,
        (1u << 0) | (1u << 25),
        0u,
        0x80000008u,
        0u,
        0u,
        1u << 25,
        1u << 29,
    };

    NebulaCpuFeatures features(bool sse2, bool long_mode, bool ssse3, bool sse4_1, bool sse4_2, bool popcnt, bool fma,
                               bool movbe, bool osxsave, bool avx, bool f16c, bool bmi1, bool avx2, bool bmi2, bool lzcnt,
                               bool os_saves_xmm, bool os_saves_ymm) {
        NebulaCpuFeatures f{};
        f.sse2 = sse2;
        f.long_mode = long_mode;
        f.ssse3 = ssse3;
        f.sse4_1 = sse4_1;
        f.sse4_2 = sse4_2;
        f.popcnt = popcnt;
        f.fma = fma;
        f.movbe = movbe;
        f.osxsave = osxsave;
        f.avx = avx;
        f.f16c = f16c;
        f.bmi1 = bmi1;
        f.avx2 = avx2;
        f.bmi2 = bmi2;
        f.lzcnt = lzcnt;
        f.os_saves_xmm = os_saves_xmm;
        f.os_saves_ymm = os_saves_ymm;
        return f;
    }

    const NebulaCpuFeatures kFull = features(true, true, true, true, true, true, true, true, true, true, true, true, true, true, true, true, true);
    const NebulaCpuFeatures kV2Only = features(true, true, true, true, true, true, false, false, false, false, false, false, false, false, false, false, false);
    const NebulaCpuFeatures kBaselineOnly = features(true, true, false, false, false, false, false, false, false, false, false, false, false, false, false, false, false);

    const char* name(NebulaCpuLevel level) {
        switch (level) {
            case NebulaCpuLevel::kV3: return "x86-64-v3";
            case NebulaCpuLevel::kV2: return "x86-64-v2";
            case NebulaCpuLevel::kBaseline: return "x86-64";
            case NebulaCpuLevel::kUnsupported: return "refused";
        }
        return "?";
    }

    // Named cases with the expected answer.
    void testNamedCases() {
        expect(nebula_choose_tier(kFull) == NebulaCpuLevel::kV3, "all v3 features + OSXSAVE + XCR0 0x6 -> AVX2 tier");

        NebulaCpuFeatures f = kFull;
        f.osxsave = false;
        f.os_saves_xmm = false;
        f.os_saves_ymm = false;
        expect(nebula_choose_tier(f) == NebulaCpuLevel::kV2, "AVX2 bits, OSXSAVE off -> x86-64-v2, not AVX2");
        f = kFull;
        f.os_saves_ymm = false;
        expect(nebula_choose_tier(f) == NebulaCpuLevel::kV2, "AVX2 bits, XCR0 lacks bit 1 (YMM) -> x86-64-v2, not AVX2");
        f = kFull;
        f.os_saves_xmm = false;
        expect(nebula_choose_tier(f) == NebulaCpuLevel::kV2, "AVX2 bits, XCR0 lacks bit 0 (XMM) -> x86-64-v2, not AVX2");
        f = kFull;
        f.avx2 = false;
        expect(nebula_choose_tier(f) == NebulaCpuLevel::kV2, "AVX2 bits otherwise complete, no AVX2 bit -> x86-64-v2");

        expect(nebula_choose_tier(kV2Only) == NebulaCpuLevel::kV2, "SSSE3+SSE4.1+SSE4.2+POPCNT, no AVX -> x86-64-v2");
        struct MissingV2 {
            bool NebulaCpuFeatures::* mField;
            const char* mName;
        };
        const MissingV2 missingV2[] = {
            {&NebulaCpuFeatures::popcnt, "POPCNT"},
            {&NebulaCpuFeatures::ssse3, "SSSE3"},
            {&NebulaCpuFeatures::sse4_1, "SSE4.1"},
            {&NebulaCpuFeatures::sse4_2, "SSE4.2"},
        };
        for (const MissingV2& rMissing : missingV2) {
            NebulaCpuFeatures missing = kV2Only;
            missing.*rMissing.mField = false;
            char what[160];
            snprintf(what, sizeof(what), "v2 CPU without %s -> x86-64 baseline", rMissing.mName);
            expect(nebula_choose_tier(missing) == NebulaCpuLevel::kBaseline, what);
        }
        NebulaCpuFeatures noXmm = kV2Only;
        noXmm.osxsave = false;
        noXmm.os_saves_xmm = false;
        noXmm.os_saves_ymm = false;
        expect(nebula_choose_tier(noXmm) == NebulaCpuLevel::kV2, "v2 CPU with OSXSAVE off -> x86-64-v2 (no XSAVE needed)");

        expect(nebula_choose_tier(kBaselineOnly) == NebulaCpuLevel::kBaseline, "SSE2 + long mode only -> x86-64 baseline");
        NebulaCpuFeatures noSse2 = kBaselineOnly;
        noSse2.sse2 = false;
        expect(nebula_choose_tier(noSse2) == NebulaCpuLevel::kUnsupported, "no SSE2 -> refused, not baseline");
        NebulaCpuFeatures noLong = kBaselineOnly;
        noLong.long_mode = false;
        expect(nebula_choose_tier(noLong) == NebulaCpuLevel::kUnsupported, "no long mode -> refused, not baseline");
        NebulaCpuFeatures neither = kBaselineOnly;
        neither.sse2 = false;
        neither.long_mode = false;
        expect(nebula_choose_tier(neither) == NebulaCpuLevel::kUnsupported, "no SSE2 and no long mode -> refused");
        NebulaCpuFeatures fullNoSse2 = kFull;
        fullNoSse2.sse2 = false;
        expect(nebula_choose_tier(fullNoSse2) == NebulaCpuLevel::kUnsupported, "v3 features but no SSE2 -> refused");
        NebulaCpuFeatures fullNoLong = kFull;
        fullNoLong.long_mode = false;
        expect(nebula_choose_tier(fullNoLong) == NebulaCpuLevel::kUnsupported, "v3 features but no long mode -> refused");
    }

    // One bit of each v3 feature missing from a full CPU still leaves x86-64-v2 (the v2 features are all there).
    void testEachV3FeatureNeeded() {
        struct Missing {
            uint32_t NebulaCpuidLeaves::* mRegister;
            uint32_t mBit;
            const char* mName;
        };
        const Missing missing[] = {
            {&NebulaCpuidLeaves::leaf1_ecx, 12, "FMA"},    {&NebulaCpuidLeaves::leaf1_ecx, 22, "MOVBE"},
            {&NebulaCpuidLeaves::leaf1_ecx, 27, "OSXSAVE"}, {&NebulaCpuidLeaves::leaf1_ecx, 28, "AVX"},
            {&NebulaCpuidLeaves::leaf1_ecx, 29, "F16C"},   {&NebulaCpuidLeaves::leaf7_ebx, 3, "BMI1"},
            {&NebulaCpuidLeaves::leaf7_ebx, 5, "AVX2"},    {&NebulaCpuidLeaves::leaf7_ebx, 8, "BMI2"},
            {&NebulaCpuidLeaves::extended1_ecx, 5, "LZCNT"},
        };
        for (const Missing& rMissing : missing) {
            NebulaCpuidLeaves c = kFullLeaves;
            c.*rMissing.mRegister &= ~(1u << rMissing.mBit);
            char what[160];
            snprintf(what, sizeof(what), "leaves without %s -> x86-64-v2", rMissing.mName);
            expect(nebula_cpu_level_from_cpuid(c) == NebulaCpuLevel::kV2, what);
        }
    }

    // The CPUID leaves to tier path: feature bits come from the right leaves and XCR0 bits.
    void testLeavesToTier() {
        expect(nebula_features_from_cpuid(kFullLeaves).os_saves_xmm && nebula_features_from_cpuid(kFullLeaves).os_saves_ymm,
               "XCR0 0x6 with OSXSAVE reports XMM and YMM saved");
        expect(nebula_features_from_cpuid(kFullLeaves).popcnt && nebula_features_from_cpuid(kFullLeaves).ssse3 &&
                   nebula_features_from_cpuid(kFullLeaves).sse4_1 && nebula_features_from_cpuid(kFullLeaves).sse4_2,
               "leaf 1 ECX bits 9, 19, 20, 23 map to SSSE3, SSE4.1, SSE4.2, POPCNT");
        expect(nebula_cpu_level_from_cpuid(kFullLeaves) == NebulaCpuLevel::kV3, "full leaves -> AVX2 tier");
        expect(nebula_cpu_level_from_cpuid(kV2Leaves) == NebulaCpuLevel::kV2, "v2-only leaves -> x86-64-v2 tier");
        expect(nebula_cpu_level_from_cpuid(kBaselineLeaves) == NebulaCpuLevel::kBaseline, "SSE2 + long mode leaves -> baseline");

        NebulaCpuidLeaves c = kFullLeaves;
        c.leaf1_ecx &= ~(1u << 27);
        expect(nebula_cpu_level_from_cpuid(c) == NebulaCpuLevel::kV2, "AVX2 leaves, OSXSAVE off -> x86-64-v2");
        c = kFullLeaves;
        c.xcr0 = 0x1u;
        expect(nebula_cpu_level_from_cpuid(c) == NebulaCpuLevel::kV2, "AVX2 leaves, XCR0 0x1 lacks YMM (0x6) -> x86-64-v2");
        c = kFullLeaves;
        c.xcr0 = 0x2u;
        expect(nebula_cpu_level_from_cpuid(c) == NebulaCpuLevel::kV2, "AVX2 leaves, XCR0 0x2 lacks XMM (0x6) -> x86-64-v2");
        c = kFullLeaves;
        c.xcr0 = 0x0u;
        expect(nebula_cpu_level_from_cpuid(c) == NebulaCpuLevel::kV2, "AVX2 leaves, XCR0 0x0 lacks XMM and YMM -> x86-64-v2");
        c = kFullLeaves;
        c.xcr0 = 0xE7u;
        expect(nebula_cpu_level_from_cpuid(c) == NebulaCpuLevel::kV3, "AVX2 leaves, XCR0 with more saved state -> AVX2 tier");
        c = kFullLeaves;
        c.max_leaf = 6u;
        expect(nebula_cpu_level_from_cpuid(c) == NebulaCpuLevel::kV2, "no leaf 7 -> x86-64-v2");
        c = kFullLeaves;
        c.max_extended_leaf = 0x80000000u;
        expect(nebula_cpu_level_from_cpuid(c) == NebulaCpuLevel::kUnsupported, "no leaf 0x80000001 (no long mode) -> refused");

        c = kV2Leaves;
        c.leaf1_ecx &= ~(1u << 23);
        expect(nebula_cpu_level_from_cpuid(c) == NebulaCpuLevel::kBaseline, "v2 leaves without POPCNT -> baseline");
        c = kV2Leaves;
        c.leaf1_ecx &= ~(1u << 9);
        expect(nebula_cpu_level_from_cpuid(c) == NebulaCpuLevel::kBaseline, "v2 leaves without SSSE3 -> baseline");
        c = kBaselineLeaves;
        c.leaf1_edx = 0u;
        expect(nebula_cpu_level_from_cpuid(c) == NebulaCpuLevel::kUnsupported, "baseline leaves without SSE2 -> refused");
        c = kBaselineLeaves;
        c.extended1_edx = 0u;
        expect(nebula_cpu_level_from_cpuid(c) == NebulaCpuLevel::kUnsupported, "baseline leaves without long mode -> refused");
        c = kBaselineLeaves;
        c.max_leaf = 0u;
        expect(nebula_cpu_level_from_cpuid(c) == NebulaCpuLevel::kUnsupported, "no leaf 1 (no SSE2) -> refused");
    }

    // Every one of the 2^17 combinations of the feature booleans, against the rules stated separately here.
    void testEveryCombination() {
        constexpr unsigned kBits = 17u;
        unsigned long long checked = 0;
        for (uint32_t mask = 0u; mask < (1u << kBits); ++mask) {
            NebulaCpuFeatures f = features((mask >> 0) & 1u, (mask >> 1) & 1u, (mask >> 2) & 1u, (mask >> 3) & 1u,
                                           (mask >> 4) & 1u, (mask >> 5) & 1u, (mask >> 6) & 1u, (mask >> 7) & 1u,
                                           (mask >> 8) & 1u, (mask >> 9) & 1u, (mask >> 10) & 1u, (mask >> 11) & 1u,
                                           (mask >> 12) & 1u, (mask >> 13) & 1u, (mask >> 14) & 1u, (mask >> 15) & 1u,
                                           (mask >> 16) & 1u);
            NebulaCpuLevel wanted;
            if (!f.sse2 || !f.long_mode) {
                wanted = NebulaCpuLevel::kUnsupported;
            } else if (f.fma && f.movbe && f.osxsave && f.avx && f.f16c && f.bmi1 && f.avx2 && f.bmi2 && f.lzcnt && f.os_saves_xmm &&
                       f.os_saves_ymm) {
                wanted = NebulaCpuLevel::kV3;
            } else if (f.ssse3 && f.sse4_1 && f.sse4_2 && f.popcnt) {
                wanted = NebulaCpuLevel::kV2;
            } else {
                wanted = NebulaCpuLevel::kBaseline;
            }
            const NebulaCpuLevel got = nebula_choose_tier(f);
            if (got != wanted) {
                char what[160];
                snprintf(what, sizeof(what), "combination mask 0x%05x: wanted %s, got %s", mask, name(wanted), name(got));
                expect(false, what);
                if (sFailures > 20) return;
            }
            ++checked;
        }
        expect(checked == (1ull << kBits), "every one of the 131072 feature combinations was checked");
    }

#if NEBULA_CPU_LEVEL_X86
    // One instruction of each x86-64-v3 feature, on values whose answers are known.
    __attribute__((target("avx2,fma,f16c,bmi,bmi2,lzcnt,movbe"))) bool runsLevelInstructions() {
        const __m256i a = _mm256_set1_epi32(3);
        const __m256i sum = _mm256_add_epi32(a, _mm256_set1_epi32(4));  // AVX2
        alignas(32) int sums[8];
        _mm256_store_si256(reinterpret_cast<__m256i*>(sums), sum);
        const __m128 fused = _mm_fmadd_ps(_mm_set1_ps(2.0f), _mm_set1_ps(3.0f), _mm_set1_ps(1.0f));  // FMA3
        const __m128i half = _mm_cvtps_ph(_mm_set1_ps(1.5f), 0);                                     // F16C
        const unsigned trailing = _tzcnt_u32(8u);                                                     // BMI1
        const unsigned deposited = _pdep_u32(0x3u, 0xF0u);                                            // BMI2
        const unsigned leading = _lzcnt_u32(1u);                                                      // LZCNT
        unsigned word = 0x11223344u;
        unsigned swapped = 0;
        __asm__ volatile("movbe %1, %0" : "=r"(swapped) : "m"(word));  // MOVBE
        return sums[7] == 7 && _mm_cvtss_f32(fused) == 7.0f && (_mm_cvtsi128_si32(half) & 0xFFFF) == 0x3E00 && trailing == 3u &&
               deposited == 0x30u && leading == 31u && swapped == 0x44332211u;
    }

    void testThisCpu() {
        const NebulaCpuLevel level = cpu_level_x86();
        printf("this CPU runs the %s build\n", name(level));
        if (level == NebulaCpuLevel::kV3) {
            expect(runsLevelInstructions(), "a CPU said to run x86-64-v3 runs an instruction of each of its features");
        }
    }
#endif
}  // namespace

int main() {
    testNamedCases();
    testEachV3FeatureNeeded();
    testLeavesToTier();
    testEveryCombination();
#if NEBULA_CPU_LEVEL_X86
    testThisCpu();
#endif
    if (sFailures != 0) {
        printf("%d failed\n", sFailures);
        return 1;
    }
    printf("cpu level: all passed (named cases, CPUID leaves, 131072 feature combinations)\n");
    return 0;
}
