#define _CRT_SECURE_NO_WARNINGS
#include <iostream>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <vector>
#include <random>
#include <algorithm>
#include <chrono>
#include <omp.h>
using namespace std;

const int KEY = 15;
const int LINE = 64;
const int BLOCK = 1 << 16;
const int REPEAT = 3;

struct Key { char s[KEY]; };

struct Block {
    int n = 0;
    vector<Key> q = vector<Key>(BLOCK);
    vector<int> idx = vector<int>(BLOCK);
    vector<int> len = vector<int>(BLOCK);
    vector<char> buf = vector<char>((size_t)BLOCK * LINE);
};

struct Times { double read = 0, proc = 0, write = 0, total = 0; };

typedef chrono::steady_clock Clock;

double Ms(Clock::time_point a, Clock::time_point b)
{
    return chrono::duration<double, milli>(b - a).count();
}

void Pause()
{
    printf("\nPress ENTER to continue.\n");
    cin.get();
}

bool Less(const Key& a, const Key& b)
{
    return memcmp(a.s, b.s, KEY) < 0;
}

bool Equal(const Key& a, const Key& b)
{
    return memcmp(a.s, b.s, KEY) == 0;
}

void RandomKey(mt19937& g, char* s)
{
    static const char abc[] = "0123456789"
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";
    for (int i = 0; i < KEY; i++)
        s[i] = abc[g() % 62];
}

int MakeKeys(const char* name, int n)
{
    mt19937 g(1);
    vector<Key> keys(n);
    for (auto& k : keys)
        RandomKey(g, k.s);
    sort(keys.begin(), keys.end(), Less);
    auto last = unique(keys.begin(), keys.end(), Equal);
    keys.erase(last, keys.end());
    FILE* f = fopen(name, "w");
    fprintf(f, "%d\n", (int)keys.size());
    for (auto& k : keys)
        fprintf(f, "%.15s\n", k.s);
    fclose(f);
    return (int)keys.size();
}

void MakeQueries(const char* name, int n, const vector<Key>& keys)
{
    mt19937 g(n);
    FILE* f = fopen(name, "w");
    Key k;
    for (int i = 0; i < n; i++) {
        if (g() % 2)
            k = keys[g() % keys.size()];
        else
            RandomKey(g, k.s);
        fprintf(f, "%.15s\n", k.s);
    }
    fclose(f);
}

vector<Key> LoadKeys(const char* name)
{
    FILE* f = fopen(name, "r");
    char line[LINE];
    fgets(line, LINE, f);
    int n = atoi(line);
    vector<Key> keys(n);
    for (int i = 0; i < n; i++) {
        fgets(line, LINE, f);
        memcpy(keys[i].s, line, KEY);
    }
    fclose(f);
    return keys;
}

int Find(const vector<Key>& keys, const char* k)
{
    int lo = 0, hi = (int)keys.size() - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        int c = memcmp(keys[mid].s, k, KEY);
        if (c == 0)
            return mid;
        if (c < 0)
            lo = mid + 1;
        else
            hi = mid - 1;
    }
    return -1;
}

int Format(char* out, const char* k, int idx)
{
    if (idx >= 0)
        return sprintf(out, "%.15s is found at index %d\n", k,
            idx);
    return sprintf(out, "%.15s is NOT FOUND\n", k);
}

void ProcessSeq(const vector<Key>& keys, Block& b)
{
    for (int i = 0; i < b.n; i++) {
        b.idx[i] = Find(keys, b.q[i].s);
        b.len[i] = Format(&b.buf[(size_t)i * LINE], b.q[i].s,
            b.idx[i]);
    }
}

void ProcessPar(const vector<Key>& keys, Block& b)
{
#pragma omp parallel for
    for (int i = 0; i < b.n; i++) {
        b.idx[i] = Find(keys, b.q[i].s);
        b.len[i] = Format(&b.buf[(size_t)i * LINE], b.q[i].s,
            b.idx[i]);
    }
}

typedef void (*ProcessFun)(const vector<Key>&, Block&);

Times SearchFile(const vector<Key>& keys, const char* in,
    const char* out, ProcessFun process, long long& found)
{
    Times t;
    Block b;
    char line[LINE];
    FILE* fi = fopen(in, "r");
    FILE* fo = fopen(out, "w");
    found = 0;
    do {
        auto t0 = Clock::now();
        b.n = 0;
        while (b.n < BLOCK && fgets(line, LINE, fi))
            memcpy(b.q[b.n++].s, line, KEY);
        auto t1 = Clock::now();
        process(keys, b);
        auto t2 = Clock::now();
        for (int i = 0; i < b.n; i++) {
            fwrite(&b.buf[(size_t)i * LINE], 1, b.len[i], fo);
            found += b.idx[i] >= 0;
        }
        auto t3 = Clock::now();
        t.read += Ms(t0, t1);
        t.proc += Ms(t1, t2);
        t.write += Ms(t2, t3);
    } while (b.n == BLOCK);
    fclose(fi);
    fclose(fo);
    t.total = t.read + t.proc + t.write;
    return t;
}

Times Best(const vector<Key>& keys, const char* in,
    const char* out, ProcessFun process, long long& found)
{
    Times best;
    best.total = 1e30;
    for (int r = 0; r < REPEAT; r++) {
        Times t = SearchFile(keys, in, out, process, found);
        if (t.total < best.total)
            best = t;
    }
    return best;
}

bool SameFiles(const char* a, const char* b)
{
    FILE* fa = fopen(a, "rb");
    FILE* fb = fopen(b, "rb");
    vector<char> x(1 << 20), y(1 << 20);
    bool same = true;
    size_t na, nb;
    do {
        na = fread(x.data(), 1, x.size(), fa);
        nb = fread(y.data(), 1, y.size(), fb);
        same = na == nb && memcmp(x.data(), y.data(), na) == 0;
    } while (same && na > 0);
    fclose(fa);
    fclose(fb);
    return same;
}

void PrintFile(const char* name)
{
    FILE* f = fopen(name, "r");
    char line[LINE * 2];
    while (fgets(line, sizeof line, f))
        printf("  %s", line);
    fclose(f);
}

void PrintTimes(const char* name, const Times& t)
{
    printf("%-10s %9.1f %9.1f %9.1f %9.1f\n", name, t.read,
        t.proc, t.write, t.total);
}

const int N1 = 1000000, N2 = 2000000;
vector<Key> keys;
Times tSeq;

void Task1()
{
    printf("=== Task 1: example from the methodology ===\n");
    const char* k[] = { "123456789012345", "AABBCCDDEEFFGGH",
        "MMNNNNNNNNNNNNN", "MMNNNNNNNNNNNNO", "NNNNNNNNNN12345",
        "NNNNNNNNNN12346", "This is a key22", "aabbCCDDEEFFGGh",
        "mMNNNNNNNNNNNNN", "not the lastkey" };
    const char* q[] = { "MMNNNNNNNNNNNNN", "NOT the lastkey",
        "mMNNNNNNNNNNNNN", "AABBCCDDEEFFGGH", "AABBCCDDEEFFGG0" };
    FILE* f = fopen("ex_keys.txt", "w");
    fprintf(f, "10\n");
    for (auto s : k)
        fprintf(f, "%s\n", s);
    fclose(f);
    f = fopen("ex_find.txt", "w");
    for (auto s : q)
        fprintf(f, "%s\n", s);
    fclose(f);
    vector<Key> ex = LoadKeys("ex_keys.txt");
    long long found;
    SearchFile(ex, "ex_find.txt", "ex_seq.txt", ProcessSeq,
        found);
    SearchFile(ex, "ex_find.txt", "ex_par.txt", ProcessPar,
        found);
    printf("Result file:\n");
    PrintFile("ex_seq.txt");
    printf("Sequential and parallel results equal: %s\n",
        SameFiles("ex_seq.txt", "ex_par.txt") ? "Yes" : "No");
}

void Task2()
{
    printf("=== Task 2: sequential program ===\n");
    auto t0 = Clock::now();
    int n1 = MakeKeys("keys.txt", N1);
    keys = LoadKeys("keys.txt");
    MakeQueries("find.txt", N2, keys);
    auto t1 = Clock::now();
    printf("keys.txt: %d keys, find.txt: %d keys\n", n1, N2);
    printf("Test data generated in %.0f ms\n", Ms(t0, t1));
    t0 = Clock::now();
    keys = LoadKeys("keys.txt");
    t1 = Clock::now();
    printf("Keys loaded in %.1f ms\n", Ms(t0, t1));
    long long found;
    tSeq = Best(keys, "find.txt", "res_seq.txt", ProcessSeq,
        found);
    printf("Found: %lld of %d\n", found, N2);
    printf("%-10s %9s %9s %9s %9s\n", "time, ms", "read",
        "search", "write", "total");
    PrintTimes("sequential", tSeq);
}

void Task3()
{
    printf("=== Task 3: parallel program (%d threads) ===\n",
        omp_get_max_threads());
    long long found;
    Times t = Best(keys, "find.txt", "res_par.txt", ProcessPar,
        found);
    printf("Found: %lld of %d\n", found, N2);
    printf("%-10s %9s %9s %9s %9s\n", "time, ms", "read",
        "search", "write", "total");
    PrintTimes("sequential", tSeq);
    PrintTimes("parallel", t);
    printf("Speedup: search %.2f, total %.2f\n",
        tSeq.proc / t.proc, tSeq.total / t.total);
    printf("Result files equal: %s\n",
        SameFiles("res_seq.txt", "res_par.txt") ? "Yes" : "No");
}

void Task4()
{
    int p = omp_get_max_threads();
    printf("=== Task 4: parallel mode indicators"
        " (%d threads) ===\n", p);
    int sizes[] = { 500000, 1000000, 2000000, 4000000 };
    printf("%8s %9s %9s %6s %6s %8s %6s\n", "N2", "seq, ms",
        "par, ms", "S", "E", "S search", "seq %");
    for (int n : sizes) {
        MakeQueries("find_n.txt", n, keys);
        long long found;
        Times s = Best(keys, "find_n.txt", "res_n_seq.txt",
            ProcessSeq, found);
        Times t = Best(keys, "find_n.txt", "res_n_par.txt",
            ProcessPar, found);
        double S = s.total / t.total;
        printf("%8d %9.1f %9.1f %6.2f %6.2f %8.2f %6.1f\n", n,
            s.total, t.total, S, S / p, s.proc / t.proc,
            100 * (s.read + s.write) / s.total);
    }
}

vector<Key> LoadQueries(const char* name)
{
    vector<Key> q;
    Key k;
    char line[LINE];
    FILE* f = fopen(name, "r");
    while (fgets(line, LINE, f)) {
        memcpy(k.s, line, KEY);
        q.push_back(k);
    }
    fclose(f);
    return q;
}

long long CountSeq(const vector<Key>& keys, const vector<Key>& q)
{
    long long found = 0;
    int n = (int)q.size();
    for (int i = 0; i < n; i++)
        if (Find(keys, q[i].s) >= 0)
            found++;
    return found;
}

long long CountNoSync(const vector<Key>& keys,
    const vector<Key>& q)
{
    long long found = 0;
    int n = (int)q.size();
#pragma omp parallel for
    for (int i = 0; i < n; i++)
        if (Find(keys, q[i].s) >= 0)
            found++;
    return found;
}

long long CountAtomic(const vector<Key>& keys,
    const vector<Key>& q)
{
    long long found = 0;
    int n = (int)q.size();
#pragma omp parallel for
    for (int i = 0; i < n; i++)
        if (Find(keys, q[i].s) >= 0) {
#pragma omp atomic
            found++;
        }
    return found;
}

long long CountCritical(const vector<Key>& keys,
    const vector<Key>& q)
{
    long long found = 0;
    int n = (int)q.size();
#pragma omp parallel for
    for (int i = 0; i < n; i++)
        if (Find(keys, q[i].s) >= 0) {
#pragma omp critical
            found++;
        }
    return found;
}

long long CountLock(const vector<Key>& keys, const vector<Key>& q)
{
    long long found = 0;
    int n = (int)q.size();
    omp_lock_t lock;
    omp_init_lock(&lock);
#pragma omp parallel for
    for (int i = 0; i < n; i++)
        if (Find(keys, q[i].s) >= 0) {
            omp_set_lock(&lock);
            found++;
            omp_unset_lock(&lock);
        }
    omp_destroy_lock(&lock);
    return found;
}

long long CountReduction(const vector<Key>& keys,
    const vector<Key>& q)
{
    long long found = 0;
    int n = (int)q.size();
#pragma omp parallel for reduction(+:found)
    for (int i = 0; i < n; i++)
        if (Find(keys, q[i].s) >= 0)
            found++;
    return found;
}

typedef long long (*CountFun)(const vector<Key>&,
    const vector<Key>&);

void Task5()
{
    printf("=== Task 5: OpenMP synchronization"
        " (%d threads) ===\n", omp_get_max_threads());
    vector<Key> q = LoadQueries("find.txt");
    struct Method { const char* name; CountFun f; };
    Method m[] = { { "sequential", CountSeq },
        { "no sync", CountNoSync }, { "atomic", CountAtomic },
        { "critical", CountCritical }, { "lock", CountLock },
        { "reduction", CountReduction } };
    long long right = CountSeq(keys, q);
    printf("%-11s %9s %9s %8s\n", "method", "time, ms", "found",
        "correct");
    for (auto& x : m) {
        long long found = 0;
        double best = 1e30;
        for (int r = 0; r < REPEAT; r++) {
            auto t0 = Clock::now();
            found = x.f(keys, q);
            best = min(best, Ms(t0, Clock::now()));
        }
        printf("%-11s %9.1f %9lld %8s\n", x.name, best, found,
            found == right ? "Yes" : "No");
    }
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