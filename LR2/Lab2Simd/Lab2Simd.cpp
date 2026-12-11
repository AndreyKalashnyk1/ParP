#include <iostream>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <cstring>
#include <cmath>
#include <random>
#include <chrono>
#include <functional>
#include <limits>
#include <type_traits>
#include <algorithm>
#include <intrin.h>
#include <immintrin.h>

using namespace std;

const int N = 4096 * 4096;
const int REPEAT = 5;
mt19937_64 gen(2026);

bool hasAvx2 = false;
bool hasAvx512 = false;

double Measure(const function<void()>& f, int repeat)
{
    double best = 1e30;
    for (int r = 0; r < repeat; r++) {
        auto t0 = chrono::steady_clock::now();
        f();
        auto t1 = chrono::steady_clock::now();
        best = min(best,
            chrono::duration<double, milli>(t1 - t0).count());
    }
    return best;
}

void Pause()
{
    printf("\nPress ENTER to continue.\n");
    cin.get();
}

template <class T>
T* Alloc(int n)
{
    T* p = (T*)_mm_malloc((size_t)n * sizeof(T), 64);
    memset(p, 0, (size_t)n * sizeof(T));
    return p;
}

template <class T>
void FillReal(T* a, int n, double lo, double hi)
{
    uniform_real_distribution<double> d(lo, hi);
    for (int i = 0; i < n; i++)
        a[i] = (T)d(gen);
}

template <class T>
void Fill(T* a, int n, true_type)
{
    long long lim = numeric_limits<T>::max() / 2;
    uniform_int_distribution<long long> d(-lim, lim);
    for (int i = 0; i < n; i++)
        a[i] = (T)d(gen);
}

template <class T>
void Fill(T* a, int n, false_type)
{
    FillReal(a, n, -1000, 1000);
}

template <class T>
bool Equal(const T* a, const T* b, int n, true_type)
{
    return memcmp(a, b, (size_t)n * sizeof(T)) == 0;
}

template <class T>
bool Equal(const T* a, const T* b, int n, false_type)
{
    for (int i = 0; i < n; i++)
        if (fabs(a[i] - b[i]) > 1e-5 * max(1.0, fabs(a[i] * 1.0)))
            return false;
    return true;
}

template <class T>
bool Equal(const T* a, const T* b, int n)
{
    return Equal(a, b, n, is_integral<T>());
}

void PrintTime(double t)
{
    if (t < 0)
        printf(" %10s", "-");
    else
        printf(" %10.3f", t);
}

void PrintHeader(const char* first)
{
    printf("%-8s %10s %10s %10s %10s %7s\n", first,
        "scalar", "compiler", "AVX2", "AVX-512", "check");
}

bool Bit(int value, int bit)
{
    return (((unsigned)value) >> bit) & 1;
}

void PrintFlag(const char* name, bool value)
{
    printf("  %-12s %s\n", name, value ? "yes" : "no");
}

void Task1()
{
    printf("=== Task 1: processor and SIMD support ===\n");
    int a[4];
    char vendor[13] = {};
    __cpuid(a, 0);
    int maxFun = a[0];
    memcpy(vendor, &a[1], 4);
    memcpy(vendor + 4, &a[3], 4);
    memcpy(vendor + 8, &a[2], 4);

    char name[49] = {};
    __cpuid(a, 0x80000000);
    unsigned maxExt = (unsigned)a[0];
    if (maxExt >= 0x80000004)
        for (int k = 0; k < 3; k++) {
            __cpuid(a, 0x80000002 + k);
            memcpy(name + 16 * k, a, 16);
        }
    int e1[4] = {};
    if (maxExt >= 0x80000001)
        __cpuid(e1, 0x80000001);

    int f1[4];
    __cpuid(f1, 1);
    int f7[4] = {};
    if (maxFun >= 7)
        __cpuidex(f7, 7, 0);

    bool osAvx = false, osAvx512 = false;
    if (Bit(f1[2], 27)) {
        unsigned long long xcr = _xgetbv(0);
        osAvx = (xcr & 0x6) == 0x6;
        osAvx512 = (xcr & 0xE6) == 0xE6;
    }
    bool avx = Bit(f1[2], 28) && osAvx;
    bool avx2 = Bit(f7[1], 5) && osAvx;
    bool avx512f = Bit(f7[1], 16) && osAvx512;
    bool avx512bw = Bit(f7[1], 30) && osAvx512;

    printf("Vendor: %s\n", vendor);
    printf("Name: %s\n", name);
    printf("Max function: %d\n", maxFun);
    printf("Cache line: %d bytes\n", ((f1[1] >> 8) & 0xFF) * 8);
    printf("Max logical processors: %d\n",
        (f1[1] >> 16) & 0xFF);
    printf("Supported instructions:\n");
    PrintFlag("MMX", Bit(f1[3], 23));
    PrintFlag("SSE", Bit(f1[3], 25));
    PrintFlag("SSE2", Bit(f1[3], 26));
    PrintFlag("SSE3", Bit(f1[2], 0));
    PrintFlag("SSSE3", Bit(f1[2], 9));
    PrintFlag("SSE4.1", Bit(f1[2], 19));
    PrintFlag("SSE4.2", Bit(f1[2], 20));
    PrintFlag("SSE4A", Bit(e1[2], 6));
    PrintFlag("FMA", Bit(f1[2], 12) && osAvx);
    PrintFlag("AVX", avx);
    PrintFlag("AVX2", avx2);
    PrintFlag("AVX-512F", avx512f);
    PrintFlag("AVX-512DQ", Bit(f7[1], 17) && osAvx512);
    PrintFlag("AVX-512BW", avx512bw);
    PrintFlag("AVX-512VL", Bit(f7[1], 31) && osAvx512);
    PrintFlag("3DNow!", Bit(e1[3], 31));
    PrintFlag("3DNow!2", Bit(e1[3], 30));
    PrintFlag("HTT", Bit(f1[3], 28));

    hasAvx2 = avx2;
    hasAvx512 = avx512f && avx512bw;
    printf("Widest SIMD: %s\n", hasAvx512 ? "AVX-512 (512 bit)"
        : hasAvx2 ? "AVX2 (256 bit)" : "SSE2 (128 bit)");
}

template <class T>
void SumAbs(const T* y, const T* z, T* x, int n)
{
#pragma loop(no_vector)
    for (int i = 0; i < n; i++)
        x[i] = (T)(abs(y[i]) + abs(z[i]));
}

template <class T>
void SumAbsAuto(const T* y, const T* z, T* x, int n)
{
    for (int i = 0; i < n; i++)
        x[i] = (T)(abs(y[i]) + abs(z[i]));
}

template <class T>
__m256i Load256(const T* p)
{
    return _mm256_load_si256((const __m256i*)p);
}

template <class T>
void Store256(T* p, __m256i v)
{
    _mm256_store_si256((__m256i*)p, v);
}

inline void SumAbs256(const int8_t* y, const int8_t* z,
    int8_t* x)
{
    __m256i a = _mm256_abs_epi8(Load256(y));
    __m256i b = _mm256_abs_epi8(Load256(z));
    Store256(x, _mm256_add_epi8(a, b));
}

inline void SumAbs256(const int16_t* y, const int16_t* z,
    int16_t* x)
{
    __m256i a = _mm256_abs_epi16(Load256(y));
    __m256i b = _mm256_abs_epi16(Load256(z));
    Store256(x, _mm256_add_epi16(a, b));
}

inline void SumAbs256(const int32_t* y, const int32_t* z,
    int32_t* x)
{
    __m256i a = _mm256_abs_epi32(Load256(y));
    __m256i b = _mm256_abs_epi32(Load256(z));
    Store256(x, _mm256_add_epi32(a, b));
}

inline __m256i Abs64(__m256i v)
{
    __m256i s = _mm256_cmpgt_epi64(_mm256_setzero_si256(), v);
    return _mm256_sub_epi64(_mm256_xor_si256(v, s), s);
}

inline void SumAbs256(const int64_t* y, const int64_t* z,
    int64_t* x)
{
    __m256i a = Abs64(Load256(y));
    __m256i b = Abs64(Load256(z));
    Store256(x, _mm256_add_epi64(a, b));
}

inline void SumAbs256(const float* y, const float* z, float* x)
{
    __m256 m = _mm256_set1_ps(-0.0f);
    __m256 a = _mm256_andnot_ps(m, _mm256_load_ps(y));
    __m256 b = _mm256_andnot_ps(m, _mm256_load_ps(z));
    _mm256_store_ps(x, _mm256_add_ps(a, b));
}

inline void SumAbs256(const double* y, const double* z,
    double* x)
{
    __m256d m = _mm256_set1_pd(-0.0);
    __m256d a = _mm256_andnot_pd(m, _mm256_load_pd(y));
    __m256d b = _mm256_andnot_pd(m, _mm256_load_pd(z));
    _mm256_store_pd(x, _mm256_add_pd(a, b));
}

template <class T>
void SumAbsAvx2(const T* y, const T* z, T* x, int n)
{
    const int step = 32 / sizeof(T);
    int i = 0;
    for (; i + step <= n; i += step)
        SumAbs256(y + i, z + i, x + i);
    for (; i < n; i++)
        x[i] = (T)(abs(y[i]) + abs(z[i]));
}

template <class T>
__m512i Load512(const T* p)
{
    return _mm512_load_si512((const void*)p);
}

template <class T>
void Store512(T* p, __m512i v)
{
    _mm512_store_si512((void*)p, v);
}

inline void SumAbs512(const int8_t* y, const int8_t* z,
    int8_t* x)
{
    __m512i a = _mm512_abs_epi8(Load512(y));
    __m512i b = _mm512_abs_epi8(Load512(z));
    Store512(x, _mm512_add_epi8(a, b));
}

inline void SumAbs512(const int16_t* y, const int16_t* z,
    int16_t* x)
{
    __m512i a = _mm512_abs_epi16(Load512(y));
    __m512i b = _mm512_abs_epi16(Load512(z));
    Store512(x, _mm512_add_epi16(a, b));
}

inline void SumAbs512(const int32_t* y, const int32_t* z,
    int32_t* x)
{
    __m512i a = _mm512_abs_epi32(Load512(y));
    __m512i b = _mm512_abs_epi32(Load512(z));
    Store512(x, _mm512_add_epi32(a, b));
}

inline void SumAbs512(const int64_t* y, const int64_t* z,
    int64_t* x)
{
    __m512i a = _mm512_abs_epi64(Load512(y));
    __m512i b = _mm512_abs_epi64(Load512(z));
    Store512(x, _mm512_add_epi64(a, b));
}

inline void SumAbs512(const float* y, const float* z, float* x)
{
    __m512 a = _mm512_abs_ps(_mm512_load_ps(y));
    __m512 b = _mm512_abs_ps(_mm512_load_ps(z));
    _mm512_store_ps(x, _mm512_add_ps(a, b));
}

inline void SumAbs512(const double* y, const double* z,
    double* x)
{
    __m512d a = _mm512_abs_pd(_mm512_load_pd(y));
    __m512d b = _mm512_abs_pd(_mm512_load_pd(z));
    _mm512_store_pd(x, _mm512_add_pd(a, b));
}

template <class T>
void SumAbsAvx512(const T* y, const T* z, T* x, int n)
{
    const int step = 64 / sizeof(T);
    int i = 0;
    for (; i + step <= n; i += step)
        SumAbs512(y + i, z + i, x + i);
    for (; i < n; i++)
        x[i] = (T)(abs(y[i]) + abs(z[i]));
}

template <class T>
void RunSumAbs(const char* name)
{
    T* y = Alloc<T>(N);
    T* z = Alloc<T>(N);
    T* ref = Alloc<T>(N);
    T* x = Alloc<T>(N);
    Fill(y, N, is_integral<T>());
    Fill(z, N, is_integral<T>());

    bool ok = true;
    auto run = [&](void (*f)(const T*, const T*, T*, int)) {
        memset(x, 0, (size_t)N * sizeof(T));
        double t = Measure([&] { f(y, z, x, N); }, REPEAT);
        if (!Equal(ref, x, N))
            ok = false;
        return t;
    };
    double t0 = Measure([&] { SumAbs(y, z, ref, N); }, REPEAT);
    double t1 = run(SumAbsAuto<T>);
    double t2 = hasAvx2 ? run(SumAbsAvx2<T>) : -1;
    double t3 = hasAvx512 ? run(SumAbsAvx512<T>) : -1;

    printf("%-8s", name);
    PrintTime(t0);
    PrintTime(t1);
    PrintTime(t2);
    PrintTime(t3);
    printf(" %7s\n", ok ? "OK" : "ERROR");

    _mm_free(y);
    _mm_free(z);
    _mm_free(ref);
    _mm_free(x);
}

void Task2()
{
    printf("=== Task 2: x[i] = |y[i]| + |z[i]| ===\n");
    printf("n = %d, time in ms\n", N);
    PrintHeader("type");
    RunSumAbs<int8_t>("int8");
    RunSumAbs<int16_t>("int16");
    RunSumAbs<int32_t>("int32");
    RunSumAbs<int64_t>("int64");
    RunSumAbs<float>("float");
    RunSumAbs<double>("double");
}

template <class T>
void Sqrt(const T* y, T* x, int n)
{
#pragma loop(no_vector)
    for (int i = 0; i < n; i++)
        x[i] = sqrt(y[i]);
}

template <class T>
void SqrtAuto(const T* y, T* x, int n)
{
    for (int i = 0; i < n; i++)
        x[i] = sqrt(y[i]);
}

inline void Sqrt256(const float* y, float* x)
{
    _mm256_store_ps(x, _mm256_sqrt_ps(_mm256_load_ps(y)));
}

inline void Sqrt256(const double* y, double* x)
{
    _mm256_store_pd(x, _mm256_sqrt_pd(_mm256_load_pd(y)));
}

inline void Sqrt512(const float* y, float* x)
{
    _mm512_store_ps(x, _mm512_sqrt_ps(_mm512_load_ps(y)));
}

inline void Sqrt512(const double* y, double* x)
{
    _mm512_store_pd(x, _mm512_sqrt_pd(_mm512_load_pd(y)));
}

template <class T>
void SqrtAvx2(const T* y, T* x, int n)
{
    const int step = 32 / sizeof(T);
    int i = 0;
    for (; i + step <= n; i += step)
        Sqrt256(y + i, x + i);
    for (; i < n; i++)
        x[i] = sqrt(y[i]);
}

template <class T>
void SqrtAvx512(const T* y, T* x, int n)
{
    const int step = 64 / sizeof(T);
    int i = 0;
    for (; i + step <= n; i += step)
        Sqrt512(y + i, x + i);
    for (; i < n; i++)
        x[i] = sqrt(y[i]);
}

template <class T>
void RunSqrt(const char* name)
{
    T* y = Alloc<T>(N);
    T* ref = Alloc<T>(N);
    T* x = Alloc<T>(N);
    FillReal(y, N, 0, 1000);

    bool ok = true;
    auto run = [&](void (*f)(const T*, T*, int)) {
        memset(x, 0, (size_t)N * sizeof(T));
        double t = Measure([&] { f(y, x, N); }, REPEAT);
        if (!Equal(ref, x, N))
            ok = false;
        return t;
    };
    double t0 = Measure([&] { Sqrt(y, ref, N); }, REPEAT);
    double t1 = run(SqrtAuto<T>);
    double t2 = hasAvx2 ? run(SqrtAvx2<T>) : -1;
    double t3 = hasAvx512 ? run(SqrtAvx512<T>) : -1;

    printf("%-8s", name);
    PrintTime(t0);
    PrintTime(t1);
    PrintTime(t2);
    PrintTime(t3);
    printf(" %7s\n", ok ? "OK" : "ERROR");

    _mm_free(y);
    _mm_free(ref);
    _mm_free(x);
}

void Task3()
{
    printf("=== Task 3: x[i] = sqrt(y[i]) ===\n");
    printf("n = %d, time in ms\n", N);
    PrintHeader("type");
    RunSqrt<float>("float");
    RunSqrt<double>("double");
}

struct Complex
{
    float re, im;
};

bool EqualComplex(const Complex* a, const Complex* b, int n)
{
    for (int i = 0; i < n; i++)
        if (fabs(a[i].re - b[i].re) > 0.01
            || fabs(a[i].im - b[i].im) > 0.01)
            return false;
    return true;
}

void MulComplex(const Complex* y, const Complex* z,
    Complex* x, int n)
{
#pragma loop(no_vector)
    for (int i = 0; i < n; i++) {
        x[i].re = y[i].re * z[i].re - y[i].im * z[i].im;
        x[i].im = y[i].re * z[i].im + y[i].im * z[i].re;
    }
}

void MulComplexAuto(const Complex* y, const Complex* z,
    Complex* x, int n)
{
    for (int i = 0; i < n; i++) {
        x[i].re = y[i].re * z[i].re - y[i].im * z[i].im;
        x[i].im = y[i].re * z[i].im + y[i].im * z[i].re;
    }
}

void MulComplexAvx2(const Complex* y, const Complex* z,
    Complex* x, int n)
{
    int i = 0;
    for (; i + 4 <= n; i += 4) {
        __m256 a = _mm256_load_ps(&y[i].re);
        __m256 b = _mm256_load_ps(&z[i].re);
        __m256 br = _mm256_moveldup_ps(b);
        __m256 bi = _mm256_movehdup_ps(b);
        __m256 as = _mm256_permute_ps(a, 0xB1);
        __m256 r = _mm256_addsub_ps(_mm256_mul_ps(a, br),
            _mm256_mul_ps(as, bi));
        _mm256_store_ps(&x[i].re, r);
    }
    for (; i < n; i++) {
        x[i].re = y[i].re * z[i].re - y[i].im * z[i].im;
        x[i].im = y[i].re * z[i].im + y[i].im * z[i].re;
    }
}

void MulComplexAvx512(const Complex* y, const Complex* z,
    Complex* x, int n)
{
    int i = 0;
    for (; i + 8 <= n; i += 8) {
        __m512 a = _mm512_load_ps(&y[i].re);
        __m512 b = _mm512_load_ps(&z[i].re);
        __m512 br = _mm512_moveldup_ps(b);
        __m512 bi = _mm512_movehdup_ps(b);
        __m512 as = _mm512_permute_ps(a, 0xB1);
        __m512 r = _mm512_fmaddsub_ps(a, br,
            _mm512_mul_ps(as, bi));
        _mm512_store_ps(&x[i].re, r);
    }
    for (; i < n; i++) {
        x[i].re = y[i].re * z[i].re - y[i].im * z[i].im;
        x[i].im = y[i].re * z[i].im + y[i].im * z[i].re;
    }
}

void Task4()
{
    printf("=== Task 4: complex x[i] = y[i] * z[i] ===\n");
    printf("n = %d, time in ms\n", N);
    Complex* y = Alloc<Complex>(N);
    Complex* z = Alloc<Complex>(N);
    Complex* ref = Alloc<Complex>(N);
    Complex* x = Alloc<Complex>(N);
    FillReal((float*)y, 2 * N, -100, 100);
    FillReal((float*)z, 2 * N, -100, 100);

    typedef void (*MulFun)(const Complex*, const Complex*,
        Complex*, int);
    auto run = [&](MulFun f, const char* name, bool on) {
        printf("%-10s", name);
        if (!on) {
            printf(" %10s %7s\n", "-", "-");
            return;
        }
        memset(x, 0, (size_t)N * sizeof(Complex));
        double t = Measure([&] { f(y, z, x, N); }, REPEAT);
        bool ok = EqualComplex(ref, x, N);
        printf(" %10.3f %7s\n", t, ok ? "OK" : "ERROR");
    };
    MulComplex(y, z, ref, N);
    printf("%-10s %10s %7s\n", "function", "time", "check");
    run(MulComplex, "scalar", true);
    run(MulComplexAuto, "compiler", true);
    run(MulComplexAvx2, "AVX2", hasAvx2);
    run(MulComplexAvx512, "AVX-512", hasAvx512);

    _mm_free(y);
    _mm_free(z);
    _mm_free(ref);
    _mm_free(x);
}

const int BLOCKS = 256;
const int PASSES = 100000;

void Shl512(const uint64_t* y, uint64_t* x, int m)
{
    for (int k = 0; k < m; k++, y += 8, x += 8) {
        x[0] = y[0] << 1;
#pragma loop(no_vector)
        for (int j = 1; j < 8; j++)
            x[j] = (y[j] << 1) | (y[j - 1] >> 63);
    }
}

void Shl512Auto(const uint64_t* y, uint64_t* x, int m)
{
    for (int k = 0; k < m; k++, y += 8, x += 8) {
        x[0] = y[0] << 1;
        for (int j = 1; j < 8; j++)
            x[j] = (y[j] << 1) | (y[j - 1] >> 63);
    }
}

void Shl512Avx2(const uint64_t* y, uint64_t* x, int m)
{
    __m256i zero = _mm256_setzero_si256();
    for (int k = 0; k < m; k++, y += 8, x += 8) {
        __m256i lo = Load256(y);
        __m256i hi = Load256(y + 4);
        __m256i clo = _mm256_srli_epi64(lo, 63);
        __m256i chi = _mm256_srli_epi64(hi, 63);
        __m256i top = _mm256_permute4x64_epi64(clo, 0xFF);
        clo = _mm256_permute4x64_epi64(clo, 0x90);
        chi = _mm256_permute4x64_epi64(chi, 0x90);
        clo = _mm256_blend_epi32(clo, zero, 0x03);
        chi = _mm256_blend_epi32(chi, top, 0x03);
        lo = _mm256_or_si256(_mm256_slli_epi64(lo, 1), clo);
        hi = _mm256_or_si256(_mm256_slli_epi64(hi, 1), chi);
        Store256(x, lo);
        Store256(x + 4, hi);
    }
}

void Shl512Avx512(const uint64_t* y, uint64_t* x, int m)
{
    __m512i zero = _mm512_setzero_si512();
    for (int k = 0; k < m; k++, y += 8, x += 8) {
        __m512i v = Load512(y);
        __m512i c = _mm512_alignr_epi64(v, zero, 7);
        v = _mm512_or_si512(_mm512_slli_epi64(v, 1),
            _mm512_srli_epi64(c, 63));
        Store512(x, v);
    }
}

void Task5()
{
    printf("=== Task 5: shift of 512-bit data by 1 bit ===\n");
    printf("blocks = %d, passes = %d\n", BLOCKS, PASSES);
    uint64_t* y = Alloc<uint64_t>(BLOCKS * 8);
    uint64_t* ref = Alloc<uint64_t>(BLOCKS * 8);
    uint64_t* x = Alloc<uint64_t>(BLOCKS * 8);
    for (int i = 0; i < BLOCKS * 8; i++)
        y[i] = gen();

    typedef void (*ShlFun)(const uint64_t*, uint64_t*, int);
    auto run = [&](ShlFun f, const char* name, bool on) {
        printf("%-10s", name);
        if (!on) {
            printf(" %10s %12s %7s\n", "-", "-", "-");
            return;
        }
        memset(x, 0, (size_t)BLOCKS * 64);
        double t = Measure([&] {
            for (int p = 0; p < PASSES; p++)
                f(y, x, BLOCKS); }, REPEAT);
        bool ok = Equal(ref, x, BLOCKS * 8);
        double ns = t * 1e6 / ((double)BLOCKS * PASSES);
        printf(" %10.3f %12.3f %7s\n", t, ns,
            ok ? "OK" : "ERROR");
    };
    Shl512(y, ref, BLOCKS);
    printf("%-10s %10s %12s %7s\n", "function", "time, ms",
        "ns/block", "check");
    run(Shl512, "scalar", true);
    run(Shl512Auto, "compiler", true);
    run(Shl512Avx2, "AVX2", hasAvx2);
    run(Shl512Avx512, "AVX-512", hasAvx512);

    _mm_free(y);
    _mm_free(ref);
    _mm_free(x);
}

int main()
{
    Task1();
    Pause();
    Task2();
    Pause();
    Task3();
    Pause();
    Task4();
    Pause();
    Task5();
    return 0;
}
