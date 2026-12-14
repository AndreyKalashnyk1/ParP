#define _CRT_SECURE_NO_WARNINGS
#include <iostream>
#include <cstdio>
#include <cmath>
#include <complex>
#include <chrono>
#include <functional>
#include <algorithm>
#include <vector>
#include <omp.h>
using namespace std;

const int MAX_ITER = 1000;
const double X_MIN = -2.2, X_MAX = 1.0, Y_MAX = 1.2;
const int REPEAT = 3;
unsigned char pal[256][3];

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

void MakePalette()
{
    for (int k = 0; k < 256; k++) {
        double t = sqrt((k + 1) / 257.0), u = 1 - t;
        pal[k][0] = (unsigned char)(9 * u * t * t * t * 255);
        pal[k][1] = (unsigned char)(15 * u * u * t * t * 255);
        pal[k][2] = (unsigned char)(8.5 * u * u * u * t * 255);
    }
}

void SaveBmp(const char* name, const vector<int>& it,
    int w, int h)
{
    int pad = (4 - w * 3 % 4) % 4, size = (w * 3 + pad) * h;
    int head[13] = { 54 + size, 0, 54, 40, w, h, 1 | 24 << 16,
        0, size, 2835, 2835, 0, 0 };
    FILE* f = fopen(name, "wb");
    fwrite("BM", 1, 2, f);
    fwrite(head, 4, 13, f);
    vector<unsigned char> line(w * 3 + pad, 0);
    for (int j = h - 1; j >= 0; j--) {
        for (int i = 0; i < w; i++) {
            int k = it[j * w + i];
            unsigned char* p = &line[i * 3];
            for (int c = 0; c < 3; c++)
                p[c] = k == MAX_ITER ? 0 : pal[k % 256][2 - c];
        }
        fwrite(line.data(), 1, line.size(), f);
    }
    fclose(f);
}

void MandelNaive(vector<int>& it, int w, int h)
{
    double dx = (X_MAX - X_MIN) / w, dy = 2 * Y_MAX / h;
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++) {
            complex<double> c(X_MIN + (i + 0.5) * dx,
                (h / 2 - j - 0.5) * dy);
            complex<double> z = c;
            int k = 0;
            while (k < MAX_ITER && abs(z) <= 2) {
                z = z * z + c;
                k++;
            }
            it[j * w + i] = k;
        }
}

inline int Iter(double cx, double cy)
{
    double x = cx, y = cy, x2 = x * x, y2 = y * y;
    int k = 0;
    while (k < MAX_ITER && x2 + y2 <= 4) {
        y = 2 * x * y + cy;
        x = x2 - y2 + cx;
        x2 = x * x;
        y2 = y * y;
        k++;
    }
    return k;
}

void Row(int* row, int j, int w, int h)
{
    double dx = (X_MAX - X_MIN) / w, dy = 2 * Y_MAX / h;
    double cy = (h / 2 - j - 0.5) * dy, y2 = cy * cy;
    for (int i = 0; i < w; i++) {
        double cx = X_MIN + (i + 0.5) * dx;
        double q = (cx - 0.25) * (cx - 0.25) + y2;
        if (q * (q + cx - 0.25) <= 0.25 * y2 ||
            (cx + 1) * (cx + 1) + y2 <= 0.0625)
            row[i] = MAX_ITER;
        else
            row[i] = Iter(cx, cy);
    }
}

void Mirror(vector<int>& it, int w, int h)
{
    for (int j = 0; j < h / 2; j++)
        copy(&it[j * w], &it[j * w] + w, &it[(h - 1 - j) * w]);
}

void MandelOpt(vector<int>& it, int w, int h)
{
    for (int j = 0; j < h / 2; j++)
        Row(&it[j * w], j, w, h);
    Mirror(it, w, h);
}

void MandelStatic(vector<int>& it, int w, int h)
{
#pragma omp parallel for schedule(static)
    for (int j = 0; j < h / 2; j++)
        Row(&it[j * w], j, w, h);
    Mirror(it, w, h);
}

void MandelDynamic(vector<int>& it, int w, int h)
{
#pragma omp parallel for schedule(dynamic, 1)
    for (int j = 0; j < h / 2; j++)
        Row(&it[j * w], j, w, h);
    Mirror(it, w, h);
}

int Diff(const vector<int>& a, const vector<int>& b)
{
    int n = 0;
    for (size_t i = 0; i < a.size(); i++)
        n += a[i] != b[i];
    return n;
}

const int W = 1920, H = 1440;
vector<int> itNaive(W* H), itOpt(W* H);
double tNaive, tOpt;
long long totalNaive = 0;

void Task1()
{
    printf("=== Task 1: sequential program ===\n");
    tNaive = Measure([&] { MandelNaive(itNaive, W, H); }, REPEAT);
    long long total = 0, inside = 0;
    for (int k : itNaive) {
        total += k;
        inside += k == MAX_ITER;
    }
    MakePalette();
    SaveBmp("mandelbrot.bmp", itNaive, W, H);
    printf("Image %dx%d, max iterations %d\n", W, H, MAX_ITER);
    printf("Inside points: %lld of %d\n", inside, W * H);
    printf("Total iterations: %lld\n", total);
    printf("Time: %.1f ms\n", tNaive);
    totalNaive = total;
    printf("Saved to mandelbrot.bmp\n");
}

void Task2()
{
    printf("=== Task 2: optimized sequential program ===\n");
    tOpt = Measure([&] { MandelOpt(itOpt, W, H); }, REPEAT);
    printf("Naive time:     %.1f ms\n", tNaive);
    printf("Optimized time: %.1f ms\n", tOpt);
    printf("Speedup: %.2f\n", tNaive / tOpt);
    printf("Different pixels: %d\n", Diff(itNaive, itOpt));
}

void Task3()
{
    printf("=== Task 3: parallel program (%d threads) ===\n",
        omp_get_max_threads());
    vector<int> s(W * H), d(W * H);
    double tS = Measure([&] { MandelStatic(s, W, H); }, REPEAT);
    double tD = Measure([&] { MandelDynamic(d, W, H); }, REPEAT);
    printf("%-10s %10s %8s %6s\n", "schedule", "time, ms",
        "speedup", "equal");
    printf("%-10s %10.1f %8.2f %6s\n", "static", tS, tOpt / tS,
        Diff(s, itOpt) == 0 ? "Yes" : "No");
    printf("%-10s %10.1f %8.2f %6s\n", "dynamic", tD, tOpt / tD,
        Diff(d, itOpt) == 0 ? "Yes" : "No");
}

void Task4()
{
    int p = omp_get_max_threads();
    printf("=== Task 4: sequential vs parallel"
        " (%d threads) ===\n", p);
    int sizes[3][2] = { {1280, 960}, {2560, 1920},
        {5120, 3840} };
    printf("%11s %9s %9s %9s %7s %7s %6s\n", "size", "seq, ms",
        "stat, ms", "dyn, ms", "S stat", "S dyn", "E dyn");
    for (auto& sz : sizes) {
        int w = sz[0], h = sz[1];
        vector<int> a(w * h), b(w * h), c(w * h);
        double t1 = Measure([&] { MandelOpt(a, w, h); }, REPEAT);
        double t2 = Measure([&] { MandelStatic(b, w, h); },
            REPEAT);
        double t3 = Measure([&] { MandelDynamic(c, w, h); },
            REPEAT);
        printf("%5dx%-5d %9.1f %9.1f %9.1f %7.2f %7.2f"
            " %6.2f\n", w, h, t1, t2, t3, t1 / t2, t1 / t3,
            t1 / t3 / p);
    }
}

long long RowWork(int j, int w, int h, long long& skip,
    long long& inside)
{
    double dx = (X_MAX - X_MIN) / w, dy = 2 * Y_MAX / h;
    double cy = (h / 2 - j - 0.5) * dy, y2 = cy * cy;
    long long work = 0;
    for (int i = 0; i < w; i++) {
        double cx = X_MIN + (i + 0.5) * dx;
        double q = (cx - 0.25) * (cx - 0.25) + y2;
        if (q * (q + cx - 0.25) <= 0.25 * y2 ||
            (cx + 1) * (cx + 1) + y2 <= 0.0625) {
            skip++;
            continue;
        }
        int k = Iter(cx, cy);
        work += k;
        inside += k == MAX_ITER;
    }
    return work;
}

void Task5()
{
    int p = omp_get_max_threads(), rows = H / 2;
    int chunk = (rows + p - 1) / p;
    printf("=== Task 5: work analysis (%dx%d) ===\n", W, H);
    long long skip = 0, inside = 0, total = 0;
    vector<long long> block(p, 0);
    for (int j = 0; j < rows; j++) {
        long long r = RowWork(j, W, H, skip, inside);
        block[j / chunk] += r;
        total += r;
    }
    printf("Upper half pixels: %d\n", W * rows);
    printf("Inside points: %lld, skipped by check: %lld"
        " (%.1f%%)\n", skip + inside, skip,
        100.0 * skip / (skip + inside));
    printf("Iterations: naive %lld, optimized %lld,"
        " ratio %.2f\n", totalNaive, total,
        (double)totalNaive / total);
    printf("Iterations in inside points: %lld (%.1f%%)\n",
        inside * MAX_ITER, 100.0 * inside * MAX_ITER / total);
    printf("Static blocks (%d rows each):\n", chunk);
    long long mx = 0;
    for (int b = 0; b < p; b++) {
        printf("  rows %3d-%3d  y %5.2f..%5.2f  %5.1f%%\n",
            b * chunk, b * chunk + chunk - 1,
            (rows - b * chunk) * 2 * Y_MAX / H,
            (rows - b * chunk - chunk) * 2 * Y_MAX / H,
            100.0 * block[b] / total);
        mx = max(mx, block[b]);
    }
    printf("Ideal static speedup: %.2f\n", (double)total / mx);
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