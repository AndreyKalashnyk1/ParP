#include <iostream>
#include <cstdio>
#include <cmath>
#include <chrono>
#include <functional>
#include <algorithm>
#include <vector>
#define NOMINMAX
#include <windows.h>
#include <omp.h>
using namespace std;

const double PI = 3.14159265358979323846;
const int REPEAT = 5;
int cores = 1;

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

void Task1()
{
    printf("=== Task 1: OpenMP mode and number of cores ===\n");
#ifdef _OPENMP
    printf("_OPENMP Defined\n");
    printf("_OPENMP = %d\n", _OPENMP);
#else
    printf("_OPENMP UnDefined\n");
#endif
    SYSTEM_INFO si;
    GetSystemInfo(&si);
    cout << " Windows cores: " << si.dwNumberOfProcessors << endl;
    cores = omp_get_max_threads();
    cout << " omp cpu cores: " << cores << endl;
    printf("Equal: %s\n",
        (int)si.dwNumberOfProcessors == cores ? "Yes" : "No");
}

double PiLeibniz(double eps, long long& n)
{
    double sum = 0, sign = 1;
    long long k = 0;
    for (;; k++) {
        double term = 4.0 / (2 * k + 1);
        if (term < eps)
            break;
        sum += sign * term;
        sign = -sign;
    }
    n = k;
    return sum;
}

double PiIntegral(double eps, long long& n)
{
    n = (long long)ceil(1 / sqrt(12 * eps));
    double h = 1.0 / n, sum = 0;
    for (long long i = 0; i < n; i++) {
        double x = (i + 0.5) * h;
        sum += 4 / (1 + x * x);
    }
    return sum * h;
}

double PiNilakantha(double eps, long long& n)
{
    double sum = 3, sign = 1;
    long long k = 1;
    for (;; k++) {
        double d = 2.0 * k;
        double term = 4 / (d * (d + 1) * (d + 2));
        if (term < eps)
            break;
        sum += sign * term;
        sign = -sign;
    }
    n = k - 1;
    return sum;
}

typedef double (*PiFun)(double, long long&);

void Task2()
{
    printf("=== Task 2: sequential functions for pi ===\n");
    const char* names[] = { "Leibniz", "Integral", "Nilakantha" };
    PiFun funs[] = { PiLeibniz, PiIntegral, PiNilakantha };
    double epsList[] = { 1e-4, 1e-6, 1e-8 };
    printf("%-11s %7s %11s %12s %10s\n", "function", "eps",
        "iterations", "time, us", "error");
    for (int f = 0; f < 3; f++)
        for (double eps : epsList) {
            long long n = 0;
            double pi = 0;
            double t = Measure([&] { pi = funs[f](eps, n); },
                REPEAT);
            printf("%-11s %7.0e %11lld %12.2f %10.2e\n", names[f],
                eps, n, t * 1000, fabs(pi - PI));
        }
}

double NilakanthaPart(long long from, long long to)
{
    double sum = 0;
    for (long long k = from; k < to; k++) {
        double d = 2.0 * k;
        double term = 4 / (d * (d + 1) * (d + 2));
        sum += (k % 2) ? term : -term;
    }
    return sum;
}

double PiSequential(long long n)
{
    return 3 + NilakanthaPart(1, n + 1);
}

long long nMax = 0;

void Task3()
{
    printf("=== Task 3: iterations for maximum precision ===\n");
    printf("%10s %20s %10s %12s\n", "N", "pi", "error",
        "time, ms");
    double best = 1e30;
    for (long long n = 10; n <= 10000000; n *= 10) {
        double pi = 0;
        double t = Measure([&] { pi = PiSequential(n); }, REPEAT);
        double err = fabs(pi - PI);
        printf("%10lld %20.17f %10.2e %12.4f\n", n, pi, err, t);
        if (err < best) {
            best = err;
            nMax = n;
        }
    }
    printf("Maximum precision %.2e at N = %lld\n", best, nMax);
}

struct ThreadData
{
    long long from, to;
    double sum;
};

DWORD WINAPI NilakanthaThread(LPVOID param)
{
    ThreadData* d = (ThreadData*)param;
    d->sum = NilakanthaPart(d->from, d->to);
    return 0;
}

double PiWinThreads(long long n, int threads)
{
    vector<ThreadData> data(threads);
    vector<HANDLE> h(threads);
    long long chunk = n / threads;
    for (int t = 0; t < threads; t++) {
        data[t].from = 1 + t * chunk;
        data[t].to = (t == threads - 1) ? n + 1
            : 1 + (t + 1) * chunk;
        h[t] = CreateThread(NULL, 0, NilakanthaThread, &data[t],
            0, NULL);
    }
    WaitForMultipleObjects(threads, h.data(), TRUE, INFINITE);
    double sum = 3;
    for (int t = 0; t < threads; t++) {
        CloseHandle(h[t]);
        sum += data[t].sum;
    }
    return sum;
}

double PiOmp(long long n)
{
    double sum = 0;
#pragma omp parallel for reduction(+:sum)
    for (long long k = 1; k <= n; k++) {
        double d = 2.0 * k;
        double term = 4 / (d * (d + 1) * (d + 2));
        sum += (k % 2) ? term : -term;
    }
    return 3 + sum;
}

const int SIZES = 4;
long long sizes[SIZES];
double tSeq[SIZES], tWin[SIZES], tOmp[SIZES];
double eSeq[SIZES], eWin[SIZES], eOmp[SIZES];

void Task4()
{
    printf("=== Task 4: Windows threads (%d threads) ===\n",
        cores);
    sizes[0] = nMax;
    sizes[1] = 10000000;
    sizes[2] = 100000000;
    sizes[3] = 1000000000;
    printf("%10s %12s %12s %8s %10s %10s\n", "N", "seq, ms",
        "win, ms", "speedup", "err seq", "err win");
    for (int i = 0; i < SIZES; i++) {
        long long n = sizes[i];
        double ps = 0, pw = 0;
        tSeq[i] = Measure([&] { ps = PiSequential(n); }, REPEAT);
        tWin[i] = Measure([&] { pw = PiWinThreads(n, cores); },
            REPEAT);
        eSeq[i] = fabs(ps - PI);
        eWin[i] = fabs(pw - PI);
        printf("%10lld %12.4f %12.4f %8.2f %10.2e %10.2e\n",
            n, tSeq[i], tWin[i], tSeq[i] / tWin[i], eSeq[i],
            eWin[i]);
    }
}

void Task5()
{
    printf("=== Task 5: OpenMP (%d threads) and speedup ===\n",
        cores);
    printf("%10s %12s %12s %10s\n", "N", "seq, ms", "omp, ms",
        "err omp");
    for (int i = 0; i < SIZES; i++) {
        long long n = sizes[i];
        double po = 0;
        tOmp[i] = Measure([&] { po = PiOmp(n); }, REPEAT);
        eOmp[i] = fabs(po - PI);
        printf("%10lld %12.4f %12.4f %10.2e\n", n, tSeq[i],
            tOmp[i], eOmp[i]);
    }
    printf("\nSpeedup:\n%10s %10s %10s\n", "N", "Windows",
        "OpenMP");
    for (int i = 0; i < SIZES; i++)
        printf("%10lld %10.2f %10.2f\n", sizes[i],
            tSeq[i] / tWin[i], tSeq[i] / tOmp[i]);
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
