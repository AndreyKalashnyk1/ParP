#include <windows.h>
#include <intrin.h>
#include <omp.h>
#include <time.h>
#include <float.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <chrono>

using namespace std::chrono;

const int COUNT_STEP = 5;
const int CALLS = 1000000;

volatile double sink;
double TscFreq;

void Pause()
{
    printf("Press ENTER to continue.\n");
    getchar();
}

void PrintCpu()
{
    int r[4];
    char brand[49] = { 0 };
    for (int i = 0; i < 3; i++) {
        __cpuid(r, 0x80000002 + i);
        memcpy(brand + i * 16, r, 16);
    }
    printf("CPU: %s\n", brand);
    printf("Processors: %d\n", omp_get_num_procs());
}

void PrintDate(const char* title, long long t)
{
    ULONGLONG ll = (ULONGLONG)(t * 10000000LL
        + 116444736000000000LL);
    FILETIME ft;
    ft.dwLowDateTime = (DWORD)ll;
    ft.dwHighDateTime = (DWORD)(ll >> 32);
    SYSTEMTIME st;
    FileTimeToSystemTime(&ft, &st);
    printf("%s %11lld -> %02d.%02d.%04d %02d:%02d:%02d UTC\n",
        title, t, st.wDay, st.wMonth, st.wYear,
        st.wHour, st.wMinute, st.wSecond);
}

void Task1()
{
    printf("=== Task 1: last date of 32-bit time ===\n");
    __time32_t t32 = 0x7FFFFFFF;
    PrintDate("time_t 0x7FFFFFFF:", t32);
    t32 = (__time32_t)((unsigned)t32 + 1);
    PrintDate("next second      :", t32);
}

template <class T, class F>
void Precision(const char* name, F fun, double unit)
{
    LARGE_INTEGER f, s, e;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&s);
    for (int i = 0; i < CALLS; i++)
        sink = (double)fun();
    QueryPerformanceCounter(&e);
    double callNs = (double)(e.QuadPart - s.QuadPart)
        / f.QuadPart / CALLS * 1e9;

    T minStep = 0, maxStep = 0;
    for (int i = 0; i < COUNT_STEP; i++) {
        T t0 = fun(), t1;
        do t1 = fun(); while (t1 == t0);
        t0 = t1;
        do t1 = fun(); while (t1 == t0);
        T step = t1 - t0;
        if (i == 0 || step < minStep) minStep = step;
        if (i == 0 || step > maxStep) maxStep = step;
    }
    printf("%-30s %12.6g %12.6g %14.4f %8.1f\n", name,
        (double)minStep, (double)maxStep,
        minStep * unit * 1e6, callNs);
}

ULONGLONG FileTimeToULL(FILETIME ft)
{
    return ((ULONGLONG)ft.dwHighDateTime << 32)
        | ft.dwLowDateTime;
}

void MeasureTscFreq()
{
    LARGE_INTEGER f, s, e;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&s);
    unsigned __int64 t0 = __rdtsc();
    do QueryPerformanceCounter(&e);
    while (e.QuadPart - s.QuadPart < f.QuadPart / 2);
    unsigned __int64 t1 = __rdtsc();
    TscFreq = (double)(t1 - t0) * f.QuadPart
        / (e.QuadPart - s.QuadPart);
}

void Task2()
{
    printf("=== Task 2: precision of time functions ===\n");
    LARGE_INTEGER f;
    QueryPerformanceFrequency(&f);
    MeasureTscFreq();
    printf("QueryPerformanceFrequency: %lld Hz\n",
        (long long)f.QuadPart);
    printf("TSC frequency: %.0f MHz\n", TscFreq / 1e6);
    printf("omp_get_wtick: %.3e s\n", omp_get_wtick());
    printf("CLOCKS_PER_SEC: %ld\n\n", (long)CLOCKS_PER_SEC);
    printf("%-30s %12s %12s %14s %8s\n", "Function",
        "min step", "max step", "min step, us", "call, ns");

    Precision<long long>("time",
        [] { return (long long)time(NULL); }, 1.0);
    Precision<long long>("clock",
        [] { return (long long)clock(); },
        1.0 / CLOCKS_PER_SEC);
    Precision<ULONGLONG>("GetSystemTimeAsFileTime",
        [] { FILETIME ft; GetSystemTimeAsFileTime(&ft);
             return FileTimeToULL(ft); }, 1e-7);
    Precision<ULONGLONG>("GetSystemTimePreciseAsFileTime",
        [] { FILETIME ft;
             GetSystemTimePreciseAsFileTime(&ft);
             return FileTimeToULL(ft); }, 1e-7);
    Precision<long long>("GetTickCount",
        [] { return (long long)GetTickCount(); }, 1e-3);
    Precision<unsigned __int64>("__rdtsc",
        [] { return __rdtsc(); }, 1.0 / TscFreq);
    Precision<long long>("QueryPerformanceCounter",
        [] { LARGE_INTEGER c; QueryPerformanceCounter(&c);
             return (long long)c.QuadPart; },
        1.0 / f.QuadPart);
    Precision<long long>("chrono::high_resolution_clock",
        [] { return (long long)high_resolution_clock::now()
             .time_since_epoch().count(); },
        (double)high_resolution_clock::period::num
            / high_resolution_clock::period::den);
    Precision<long long>("chrono::system_clock",
        [] { return (long long)system_clock::now()
             .time_since_epoch().count(); },
        (double)system_clock::period::num
            / system_clock::period::den);
    Precision<double>("omp_get_wtime",
        [] { return omp_get_wtime(); }, 1.0);
}

__declspec(noinline) long long Sum(const int* a, int n)
{
    long long s = 0;
    for (int i = 0; i < n; i++)
        s += a[i];
    return s;
}

int* NewArray(int n)
{
    int* a = new int[n];
    for (int i = 0; i < n; i++)
        a[i] = rand() % 100;
    return a;
}

void Task3()
{
    printf("=== Task 3: __rdtsc and QPC ===\n");
    const int N = 1000, COUNT = 10;
    int* a = NewArray(N);

    unsigned __int64 MinTicks = ULLONG_MAX;
    for (int i = 0; i < COUNT; i++) {
        unsigned __int64 StartTime = __rdtsc();
        sink = (double)Sum(a, N);
        unsigned __int64 EndTime = __rdtsc();
        unsigned __int64 CurTime = EndTime - StartTime;
        if (CurTime < MinTicks)
            MinTicks = CurTime;
    }

    LARGE_INTEGER f, StartTime, EndTime;
    QueryPerformanceFrequency(&f);
    LONGLONG MinCounts = LLONG_MAX;
    for (int i = 0; i < COUNT; i++) {
        QueryPerformanceCounter(&StartTime);
        sink = (double)Sum(a, N);
        QueryPerformanceCounter(&EndTime);
        LONGLONG CurTime = EndTime.QuadPart
            - StartTime.QuadPart;
        if (CurTime < MinCounts)
            MinCounts = CurTime;
    }

    printf("N = %d, sum = %lld\n", N, Sum(a, N));
    printf("__rdtsc:                 %8llu ticks = %10.1f ns\n",
        MinTicks, MinTicks / TscFreq * 1e9);
    printf("QueryPerformanceCounter: %8lld counts = %9.1f ns\n",
        (long long)MinCounts,
        (double)MinCounts / f.QuadPart * 1e9);
    delete[] a;
}

void Task4()
{
    printf("=== Task 4: absolute and relative time ===\n");
    const int COUNT = 10;
    const int sizes[3] = { 100000, 200000, 300000 };
    double T[3];
    long long Cnt[3];

    for (int k = 0; k < 3; k++) {
        int n = sizes[k];
        int* a = NewArray(n);

        double MinTime = DBL_MAX;
        for (int i = 0; i < COUNT; i++) {
            double StartTime = omp_get_wtime();
            sink = (double)Sum(a, n);
            double EndTime = omp_get_wtime();
            double CurTime = EndTime - StartTime;
            if (CurTime < MinTime)
                MinTime = CurTime;
        }
        T[k] = MinTime;

        Cnt[k] = 0;
        DWORD Start = GetTickCount();
        while (GetTickCount() - Start < 2000) {
            sink = (double)Sum(a, n);
            Cnt[k]++;
        }
        delete[] a;
    }

    printf("%8s %14s %10s %12s %10s\n", "N",
        "T (omp), us", "T/T(1e5)", "loops in 2 s",
        "C(1e5)/C");
    for (int k = 0; k < 3; k++)
        printf("%8d %14.2f %10.2f %12lld %10.2f\n",
            sizes[k], T[k] * 1e6, T[k] / T[0], Cnt[k],
            (double)Cnt[0] / Cnt[k]);
}

int main()
{
    PrintCpu();
    Task1();
    Pause();
    Task2();
    Pause();
    Task3();
    Pause();
    Task4();
    Pause();
    return 0;
}
