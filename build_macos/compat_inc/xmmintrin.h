#ifndef COMPAT_XMMINTRIN_H
#define COMPAT_XMMINTRIN_H

#if defined(__aarch64__) || defined(__arm64__)
#include <arm_neon.h>
#include <stdint.h>
#include <string.h>
#include <math.h>

typedef float32x4_t __m128;
typedef int32x4_t   __m128i;
typedef float64x2_t __m128d;
typedef int32x2_t   __m64;

#ifndef _MM_SHUFFLE
#define _MM_SHUFFLE(fp3, fp2, fp1, fp0) (((fp3) << 6) | ((fp2) << 4) | ((fp1) << 2) | (fp0))
#endif

#ifndef _MM_HINT_T0
#define _MM_HINT_T0 1
#define _MM_HINT_T1 2
#define _MM_HINT_T2 3
#define _MM_HINT_NTA 0
#endif

static inline void _mm_prefetch(const void *p, int i) { (void)i; __builtin_prefetch(p); }
static inline void _mm_pause(void) { __asm__ __volatile__("yield"); }
static inline void _mm_empty(void) {}
static inline void _mm_sfence(void) { __sync_synchronize(); }
static inline void _mm_lfence(void) { __sync_synchronize(); }
static inline void _mm_mfence(void) { __sync_synchronize(); }

static inline __m128 _mm_setzero_ps(void) { return vdupq_n_f32(0.0f); }
static inline __m128i _mm_setzero_si128(void) { return vdupq_n_s32(0); }
static inline __m64 _mm_setzero_si64(void) { return vdup_n_s32(0); }

static inline __m128 _mm_set1_ps(float w) { return vdupq_n_f32(w); }
static inline __m128 _mm_set_ps1(float w) { return vdupq_n_f32(w); }
static inline __m128 _mm_set_ss(float w) { return vsetq_lane_f32(w, vdupq_n_f32(0.0f), 0); }
static inline __m128 _mm_set_ps(float z, float y, float x, float w) { return (float32x4_t){w, x, y, z}; }
static inline __m128 _mm_setr_ps(float w, float x, float y, float z) { return (float32x4_t){w, x, y, z}; }

static inline __m128 _mm_load_ps(const float *p) { return vld1q_f32(p); }
static inline __m128 _mm_loadu_ps(const float *p) { return vld1q_f32(p); }
static inline __m128 _mm_load1_ps(const float *p) { return vld1q_dup_f32(p); }
static inline __m128 _mm_load_ps1(const float *p) { return vld1q_dup_f32(p); }
static inline __m128 _mm_load_ss(const float *p) { return vsetq_lane_f32(*p, vdupq_n_f32(0.0f), 0); }

static inline void _mm_store_ps(float *p, __m128 a) { vst1q_f32(p, a); }
static inline void _mm_storeu_ps(float *p, __m128 a) { vst1q_f32(p, a); }
static inline void _mm_store_ss(float *p, __m128 a) { *p = vgetq_lane_f32(a, 0); }
static inline float _mm_cvtss_f32(__m128 a) { return vgetq_lane_f32(a, 0); }

static inline __m128 _mm_add_ps(__m128 a, __m128 b) { return vaddq_f32(a, b); }
static inline __m128 _mm_sub_ps(__m128 a, __m128 b) { return vsubq_f32(a, b); }
static inline __m128 _mm_mul_ps(__m128 a, __m128 b) { return vmulq_f32(a, b); }
static inline __m128 _mm_div_ps(__m128 a, __m128 b) { return vdivq_f32(a, b); }
static inline __m128 _mm_min_ps(__m128 a, __m128 b) { return vminq_f32(a, b); }
static inline __m128 _mm_max_ps(__m128 a, __m128 b) { return vmaxq_f32(a, b); }
static inline __m128 _mm_sqrt_ps(__m128 a) { return vsqrtq_f32(a); }

static inline __m128 _mm_add_ss(__m128 a, __m128 b) { return vsetq_lane_f32(vgetq_lane_f32(a, 0) + vgetq_lane_f32(b, 0), a, 0); }
static inline __m128 _mm_sub_ss(__m128 a, __m128 b) { return vsetq_lane_f32(vgetq_lane_f32(a, 0) - vgetq_lane_f32(b, 0), a, 0); }
static inline __m128 _mm_mul_ss(__m128 a, __m128 b) { return vsetq_lane_f32(vgetq_lane_f32(a, 0) * vgetq_lane_f32(b, 0), a, 0); }
static inline __m128 _mm_div_ss(__m128 a, __m128 b) { return vsetq_lane_f32(vgetq_lane_f32(a, 0) / vgetq_lane_f32(b, 0), a, 0); }
static inline __m128 _mm_sqrt_ss(__m128 a) { return vsetq_lane_f32(sqrtf(vgetq_lane_f32(a, 0)), a, 0); }
static inline __m128 _mm_min_ss(__m128 a, __m128 b) { float x = vgetq_lane_f32(a,0), y = vgetq_lane_f32(b,0); return vsetq_lane_f32(x < y ? x : y, a, 0); }
static inline __m128 _mm_max_ss(__m128 a, __m128 b) { float x = vgetq_lane_f32(a,0), y = vgetq_lane_f32(b,0); return vsetq_lane_f32(x > y ? x : y, a, 0); }

static inline __m128 _mm_rcp_ps(__m128 a) {
    float32x4_t rec = vrecpeq_f32(a);
    rec = vmulq_f32(vrecpsq_f32(a, rec), rec);
    return rec;
}
static inline __m128 _mm_rcp_ss(__m128 a) { return vsetq_lane_f32(1.0f / vgetq_lane_f32(a, 0), a, 0); }
static inline __m128 _mm_rsqrt_ps(__m128 a) {
    float32x4_t e = vrsqrteq_f32(a);
    e = vmulq_f32(vrsqrtsq_f32(vmulq_f32(a, e), e), e);
    return e;
}
static inline __m128 _mm_rsqrt_ss(__m128 a) {
    return vsetq_lane_f32(1.0f / sqrtf(vgetq_lane_f32(a, 0)), a, 0);
}

static inline __m128 _mm_and_ps(__m128 a, __m128 b) { return vreinterpretq_f32_u32(vandq_u32(vreinterpretq_u32_f32(a), vreinterpretq_u32_f32(b))); }
static inline __m128 _mm_andnot_ps(__m128 a, __m128 b) { return vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(b), vreinterpretq_u32_f32(a))); }
static inline __m128 _mm_or_ps(__m128 a, __m128 b) { return vreinterpretq_f32_u32(vorrq_u32(vreinterpretq_u32_f32(a), vreinterpretq_u32_f32(b))); }
static inline __m128 _mm_xor_ps(__m128 a, __m128 b) { return vreinterpretq_f32_u32(veorq_u32(vreinterpretq_u32_f32(a), vreinterpretq_u32_f32(b))); }

static inline __m128 _mm_cmpeq_ps(__m128 a, __m128 b) { return vreinterpretq_f32_u32(vceqq_f32(a, b)); }
static inline __m128 _mm_cmpneq_ps(__m128 a, __m128 b) { return vreinterpretq_f32_u32(vmvnq_u32(vceqq_f32(a, b))); }
static inline __m128 _mm_cmplt_ps(__m128 a, __m128 b) { return vreinterpretq_f32_u32(vcltq_f32(a, b)); }
static inline __m128 _mm_cmple_ps(__m128 a, __m128 b) { return vreinterpretq_f32_u32(vcleq_f32(a, b)); }
static inline __m128 _mm_cmpgt_ps(__m128 a, __m128 b) { return vreinterpretq_f32_u32(vcgtq_f32(a, b)); }
static inline __m128 _mm_cmpge_ps(__m128 a, __m128 b) { return vreinterpretq_f32_u32(vcgeq_f32(a, b)); }

static inline int _mm_movemask_ps(__m128 a) {
    static const uint32x4_t mask = {1, 2, 4, 8};
    uint32x4_t sign = vreinterpretq_u32_s32(vshrq_n_s32(vreinterpretq_s32_f32(a), 31));
    return (int)vaddvq_u32(vandq_u32(sign, mask));
}

static inline __m128 _mm_movehl_ps(__m128 a, __m128 b) {
    return vcombine_f32(vget_high_f32(b), vget_high_f32(a));
}
static inline __m128 _mm_movelh_ps(__m128 a, __m128 b) {
    return vcombine_f32(vget_low_f32(a), vget_low_f32(b));
}
static inline __m128 _mm_unpacklo_ps(__m128 a, __m128 b) { return vzip1q_f32(a, b); }
static inline __m128 _mm_unpackhi_ps(__m128 a, __m128 b) { return vzip2q_f32(a, b); }

#define _mm_shuffle_ps(a, b, imm) \
    __builtin_shufflevector((float32x4_t)(a), (float32x4_t)(b), \
        ((imm) & 3), (((imm) >> 2) & 3), ((((imm) >> 4) & 3) + 4), ((((imm) >> 6) & 3) + 4))

// MMX / pi32 helpers used by ssemath.h
static inline __m64 _mm_add_pi32(__m64 a, __m64 b) { return vadd_s32(a, b); }
static inline __m64 _mm_sub_pi32(__m64 a, __m64 b) { return vsub_s32(a, b); }
static inline __m64 _mm_cmpeq_pi32(__m64 a, __m64 b) { return vreinterpret_s32_u32(vceq_s32(a, b)); }
static inline __m64 _mm_and_si64(__m64 a, __m64 b) { return vand_s32(a, b); }
static inline __m64 _mm_andnot_si64(__m64 a, __m64 b) { return vbic_s32(b, a); }
static inline __m64 _mm_or_si64(__m64 a, __m64 b) { return vorr_s32(a, b); }
static inline __m64 _mm_xor_si64(__m64 a, __m64 b) { return veor_s32(a, b); }
static inline __m64 _mm_slli_pi32(__m64 a, int count) { return vshl_s32(a, vdup_n_s32(count)); }
static inline __m64 _mm_cvttps_pi32(__m128 a) { return vcvt_s32_f32(vget_low_f32(a)); }
static inline __m128 _mm_cvtpi32x2_ps(__m64 a, __m64 b) { return vcvtq_f32_s32(vcombine_s32(a, b)); }

// SSE2 helpers often used alongside xmmintrin
static inline __m128i _mm_set1_epi32(int a) { return vdupq_n_s32(a); }
static inline __m128i _mm_set_epi32(int e3, int e2, int e1, int e0) { int32_t a[4] = {e0, e1, e2, e3}; return vld1q_s32(a); }
static inline __m128i _mm_load_si128(const __m128i *p) { return vld1q_s32((const int32_t *)p); }
static inline __m128i _mm_loadu_si128(const __m128i *p) { return vld1q_s32((const int32_t *)p); }
static inline void _mm_store_si128(__m128i *p, __m128i a) { vst1q_s32((int32_t *)p, a); }
static inline void _mm_storeu_si128(__m128i *p, __m128i a) { vst1q_s32((int32_t *)p, a); }
static inline __m128i _mm_loadl_epi64(const __m128i *p) {
    int64_t v = 0;
    memcpy(&v, p, sizeof(v));
    return vreinterpretq_s32_s64(vcombine_s64(vdup_n_s64(v), vdup_n_s64(0)));
}
static inline __m128 _mm_cvtepi32_ps(__m128i a) { return vcvtq_f32_s32(a); }
static inline __m128i _mm_cvttps_epi32(__m128 a) { return vcvtq_s32_f32(a); }
static inline __m128i _mm_cvtps_epi32(__m128 a) { return vcvtnq_s32_f32(a); }
static inline __m128i _mm_unpacklo_epi16(__m128i a, __m128i b) {
    return vreinterpretq_s32_s16(vzip1q_s16(vreinterpretq_s16_s32(a), vreinterpretq_s16_s32(b)));
}
static inline __m128i _mm_unpackhi_epi16(__m128i a, __m128i b) {
    return vreinterpretq_s32_s16(vzip2q_s16(vreinterpretq_s16_s32(a), vreinterpretq_s16_s32(b)));
}
static inline __m128i _mm_unpacklo_epi8(__m128i a, __m128i b) {
    return vreinterpretq_s32_s8(vzip1q_s8(vreinterpretq_s8_s32(a), vreinterpretq_s8_s32(b)));
}
static inline __m128i _mm_unpackhi_epi8(__m128i a, __m128i b) {
    return vreinterpretq_s32_s8(vzip2q_s8(vreinterpretq_s8_s32(a), vreinterpretq_s8_s32(b)));
}
static inline __m128i _mm_add_epi32(__m128i a, __m128i b) { return vaddq_s32(a, b); }
static inline __m128i _mm_sub_epi32(__m128i a, __m128i b) { return vsubq_s32(a, b); }
static inline __m128i _mm_and_si128(__m128i a, __m128i b) { return vandq_s32(a, b); }
static inline __m128i _mm_andnot_si128(__m128i a, __m128i b) { return vbicq_s32(b, a); }
static inline __m128i _mm_or_si128(__m128i a, __m128i b) { return vorrq_s32(a, b); }
static inline __m128i _mm_xor_si128(__m128i a, __m128i b) { return veorq_s32(a, b); }
static inline __m128i _mm_castps_si128(__m128 a) { return vreinterpretq_s32_f32(a); }
static inline __m128 _mm_castsi128_ps(__m128i a) { return vreinterpretq_f32_s32(a); }
static inline int _mm_cvtsi128_si32(__m128i a) { return vgetq_lane_s32(a, 0); }
static inline __m128i _mm_cvtsi32_si128(int a) { return vsetq_lane_s32(a, vdupq_n_s32(0), 0); }
static inline __m128i _mm_slli_epi32(__m128i a, int imm) { return vshlq_s32(a, vdupq_n_s32(imm)); }
static inline __m128i _mm_srli_epi32(__m128i a, int imm) { return vreinterpretq_s32_u32(vshlq_u32(vreinterpretq_u32_s32(a), vdupq_n_s32(-imm))); }
static inline __m128i _mm_srai_epi32(__m128i a, int imm) { return vshlq_s32(a, vdupq_n_s32(-imm)); }
static inline __m128i _mm_cmpeq_epi32(__m128i a, __m128i b) { return vreinterpretq_s32_u32(vceqq_s32(a, b)); }
static inline __m128i _mm_cmpgt_epi32(__m128i a, __m128i b) { return vreinterpretq_s32_u32(vcgtq_s32(a, b)); }
static inline __m128i _mm_cmplt_epi32(__m128i a, __m128i b) { return vreinterpretq_s32_u32(vcltq_s32(a, b)); }

#define _MM_TRANSPOSE4_PS(row0, row1, row2, row3) do { \
    __m128 _tmp3, _tmp2, _tmp1, _tmp0; \
    _tmp0 = _mm_unpacklo_ps((row0), (row1)); \
    _tmp2 = _mm_unpacklo_ps((row2), (row3)); \
    _tmp1 = _mm_unpackhi_ps((row0), (row1)); \
    _tmp3 = _mm_unpackhi_ps((row2), (row3)); \
    (row0) = _mm_movelh_ps(_tmp0, _tmp2); \
    (row1) = _mm_movehl_ps(_tmp2, _tmp0); \
    (row2) = _mm_movelh_ps(_tmp1, _tmp3); \
    (row3) = _mm_movehl_ps(_tmp3, _tmp1); \
} while (0)

#endif
#endif
