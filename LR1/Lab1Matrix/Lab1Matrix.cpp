#include <omp.h>
#include <float.h>
#include <stdio.h>
#include <stdlib.h>
#include <vector>

void Pause()
{
    printf("Press ENTER to continue.\n");
    getchar();
}

template <class T>
void MatMul(const T* a, const T* b, T* c, int n)
{
    for (int i = 0; i < n; i++)
        for (int j = 0; j < n; j++) {
            T s = 0;
            for (int k = 0; k < n; k++)
                s += a[i * n + k] * b[k * n + j];
            c[i * n + j] = s;
        }
}

class Matrix
{
    int n;
    std::vector<double> data;
public:
    Matrix(int n) : n(n), data((size_t)n * n) {}
    int Size() const { return n; }
    double& operator()(int i, int j)
    {
        return data[(size_t)i * n + j];
    }
    double operator()(int i, int j) const
    {
        return data[(size_t)i * n + j];
    }
    Matrix operator*(const Matrix& b) const
    {
        Matrix c(n);
        for (int i = 0; i < n; i++)
            for (int j = 0; j < n; j++) {
                double s = 0;
                for (int k = 0; k < n; k++)
                    s += (*this)(i, k) * b(k, j);
                c(i, j) = s;
            }
        return c;
    }
};

double TimePlain(int n, int count, double* res)
{
    double* a = new double[n * n];
    double* b = new double[n * n];
    double* c = new double[n * n];
    for (int i = 0; i < n * n; i++) {
        a[i] = rand() % 10;
        b[i] = rand() % 10;
    }
    double MinTime = DBL_MAX;
    for (int i = 0; i < count; i++) {
        double StartTime = omp_get_wtime();
        MatMul(a, b, c, n);
        double EndTime = omp_get_wtime();
        if (EndTime - StartTime < MinTime)
            MinTime = EndTime - StartTime;
    }
    *res = c[n * n - 1];
    delete[] a;
    delete[] b;
    delete[] c;
    return MinTime;
}

double TimeObject(int n, int count, double* res)
{
    Matrix a(n), b(n);
    for (int i = 0; i < n; i++)
        for (int j = 0; j < n; j++) {
            a(i, j) = rand() % 10;
            b(i, j) = rand() % 10;
        }
    double MinTime = DBL_MAX;
    Matrix c(n);
    for (int i = 0; i < count; i++) {
        double StartTime = omp_get_wtime();
        c = a * b;
        double EndTime = omp_get_wtime();
        if (EndTime - StartTime < MinTime)
            MinTime = EndTime - StartTime;
    }
    *res = c(n - 1, n - 1);
    return MinTime;
}

void Step1()
{
    printf("=== Step 1: matrix multiplication, O(n^3) ===\n");
    const int sizes[4] = { 256, 512, 1024, 2048 };
    double prevPlain = 0, prevObj = 0;
    printf("%6s %10s %7s %8s %10s %7s %8s %4s\n", "n",
        "plain, s", "ratio", "ns/op", "object, s", "ratio",
        "ns/op", "eq");
    for (int k = 0; k < 4; k++) {
        int n = sizes[k];
        int count = n <= 512 ? 5 : 1;
        double r1, r2;
        srand(1);
        double tp = TimePlain(n, count, &r1);
        srand(1);
        double to = TimeObject(n, count, &r2);
        double ops = (double)n * n * n;
        printf("%6d %10.4f %7.2f %8.3f %10.4f %7.2f %8.3f %4s\n",
            n, tp, prevPlain ? tp / prevPlain : 0, tp / ops * 1e9,
            to, prevObj ? to / prevObj : 0, to / ops * 1e9,
            r1 == r2 ? "Yes" : "No");
        prevPlain = tp;
        prevObj = to;
    }
}

template <class T>
void TimeType(const char* name, int n)
{
    T* a = new T[n * n];
    T* b = new T[n * n];
    T* c = new T[n * n];
    for (int i = 0; i < n * n; i++) {
        a[i] = (T)(rand() % 10);
        b[i] = (T)(rand() % 10);
    }
    double MinTime = DBL_MAX;
    for (int i = 0; i < 3; i++) {
        double StartTime = omp_get_wtime();
        MatMul(a, b, c, n);
        double EndTime = omp_get_wtime();
        if (EndTime - StartTime < MinTime)
            MinTime = EndTime - StartTime;
    }
    printf("%-10s %6d %12.4f %10.3f\n", name, (int)sizeof(T),
        MinTime, MinTime / ((double)n * n * n) * 1e9);
    delete[] a;
    delete[] b;
    delete[] c;
}

void Step2()
{
    printf("=== Step 2: data types, n = 1024 ===\n");
    const int n = 1024;
    printf("%-10s %6s %12s %10s\n", "type", "bytes", "time, s",
        "ns/op");
    TimeType<__int8>("__int8", n);
    TimeType<__int16>("__int16", n);
    TimeType<__int32>("__int32", n);
    TimeType<__int64>("__int64", n);
    TimeType<float>("float", n);
    TimeType<double>("double", n);
}

int main()
{
#ifdef _DEBUG
    printf("Configuration: Debug\n");
#else
    printf("Configuration: Release\n");
#endif
    Step1();
    Pause();
    Step2();
    Pause();
    return 0;
}
