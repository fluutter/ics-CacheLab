#include "solver.h"

#define MAX_SETS 512
#define MAX_E    16
#define SEQ_LEN  4000

static int g_b;                      /* 块偏移位数 */
static const int kE[] = {1, 2, 3, 4, 5, 6, 8, 12, 16};

static uint32_t blk_addr(int n)
{
    return (uint32_t)n << g_b;
}

/*
 * try_se - 判定 (s, E) 是否为真实参数。
 * 返回 1 表示通过。
 */
static int try_se(int s, int E)
{
    int S = 1 << s;
    int i, cnt;

    /* 检查1：E 个同组块应当全部保留 */
    cache_flush();
    for (i = 0; i < E; i++)
        cache_load(blk_addr(i * S));
    cnt = 0;
    for (i = 0; i < E; i++)
        if (cache_load(blk_addr(i * S)))
            cnt++;
    if (cnt != E)
        return 0;                    /* 装不下，说明实际 E 更小 */

    /* 检查2：再装入第 E+1 个块，必然挤掉前面 E 个中的一个 */
    cache_flush();
    for (i = 0; i <= E; i++)
        cache_load(blk_addr(i * S));
    cnt = 0;
    for (i = 0; i < E; i++)
        if (cache_load(blk_addr(i * S)))
            cnt++;
    if (cnt == E)
        return 0;                    /* 全都还在，说明实际 E 更大 */

    return 1;
}

/*
 * find_S - 已知相联度 E，求组数 S。
 * 若块 0 与块 d 同组，则块 d, 2d, ..., E*d 都会挤进同一组，
 * E+1 个块放不下，探测时必然有一个已经不在。从小到大找这个 d，即为 S。
 */
static int find_S(int E)
{
    int d, i, cnt;

    for (d = 1; d <= MAX_SETS; d <<= 1) {
        cache_flush();
        for (i = 0; i <= E; i++)
            cache_load(blk_addr(i * d));
        cnt = 0;
        for (i = 0; i <= E; i++)
            if (cache_load(blk_addr(i * d)))
                cnt++;
        if (cnt < E + 1)
            return d;
    }
    return 1;
}

/*
 * simulate - 在本地模拟 LRU 或 FIFO，返回命中位串。
 *   seq 中每个元素是一个块号，它的组号 = seq % S。
 */
static void simulate(int S, int E, const int *seq, int n, int is_fifo, char *hit)
{
    static int slot[MAX_SETS][MAX_E];
    static int order[MAX_SETS][MAX_E];
    int clk = 0, i, k, x, y;

    for (x = 0; x < S; x++)
        for (y = 0; y < E; y++)
            slot[x][y] = -1;

    for (i = 0; i < n; i++) {
        int set = seq[i] % S;
        int tag = seq[i];
        int found = -1, free_slot = -1, victim = 0;

        for (k = 0; k < E; k++) {
            if (slot[set][k] == tag) { found = k; break; }
            if (slot[set][k] < 0 && free_slot < 0) free_slot = k;
        }

        if (found >= 0) {
            hit[i] = 1;
            if (!is_fifo)
                order[set][found] = ++clk;
            continue;
        }

        hit[i] = 0;
        if (free_slot >= 0) {
            slot[set][free_slot] = tag;
            order[set][free_slot] = ++clk;
        } else {
            for (k = 1; k < E; k++)
                if (order[set][k] < order[set][victim])
                    victim = k;
            slot[set][victim] = tag;
            order[set][victim] = ++clk;
        }
    }
}

/* 观察真实缓存在同一序列上的命中情况 */
static void observe(int S, int E, const int *seq, int n, char *hit)
{
    int i;
    (void)E;
    cache_flush();
    for (i = 0; i < n; i++)
        hit[i] = (char)cache_load(blk_addr(seq[i]));
}

static int same(const char *a, const char *b, int n)
{
    int i;
    for (i = 0; i < n; i++)
        if (a[i] != b[i])
            return 0;
    return 1;
}

void solve(void)
{
    int b = 0, s, e, ai, S, E;
    int best_s = 1, best_E = 1, found = 0;
    int wa, policy;
    static int seq[SEQ_LEN];
    static char real[SEQ_LEN], lru[SEQ_LEN], fifo[SEQ_LEN];
    unsigned seed = 12345u;

    /* ---------- 1. 块偏移位数 ---------- */
    cache_flush();
    cache_load(0);
    while (b < 31 && cache_load(1u << b))
        b++;
    g_b = b;

    /* ---------- 2. 组数 s 与相联度 E ---------- */
    /* 取通过组合中 s 最大的那个，(s-1, 2E) 这类容量相同的伪解会被排除 */
    for (s = 1; s <= 9; s++)
        for (ai = 0; ai < (int)(sizeof(kE) / sizeof(kE[0])); ai++) {
            e = kE[ai];
            if (!try_se(s, e))
                continue;
            if (!found || s > best_s) {
                best_s = s;
                best_E = e;
                found = 1;
            }
        }
    /* 上面的 s 仍可能偏大（S 的任意整数倍都能通过），用块间距法定出真正的 S */
    {
        int E0 = best_E;
        int S0 = find_S(E0);
        int s0 = 0;
        while ((1 << s0) < S0 && s0 < 31)
            s0++;
        best_s = s0;
        best_E = E0;
    }
    S = 1 << best_s;
    E = best_E;

    /* ---------- 3. 写分配 ---------- */
    cache_flush();
    cache_store(blk_addr(0));                 /* 写缺失 */
    wa = cache_load(blk_addr(0)) ? 1 : 0;     /* 命中说明写分配 */

    /* ---------- 4. 替换策略 ---------- */
    if (E <= 1) {
        policy = POLICY_LRU;                  /* E=1 时不评分 */
    } else {
        /* 只在前若干组里反复访问，每组放 E+3 个不同块：
           标题号 = k，组号 = id，块号 = k*S + id，
           这样每组都有 E+3 > E 个块，必然触发替换，三种策略才会表现出差异 */
        int i;
        int ns = S < 8 ? S : 8;
        int ksp = E + 3;
        for (i = 0; i < SEQ_LEN; i++) {
            seed = seed * 1103515245u + 12345u;
            seq[i] = (int)((seed >> 16) % (unsigned)ksp) * S;
            seed = seed * 1103515245u + 12345u;
            seq[i] += (int)((seed >> 16) % (unsigned)ns);
        }
        observe(S, E, seq, SEQ_LEN, real);
        simulate(S, E, seq, SEQ_LEN, 0, lru);
        simulate(S, E, seq, SEQ_LEN, 1, fifo);

        if (same(real, lru, SEQ_LEN))
            policy = POLICY_LRU;
        else if (same(real, fifo, SEQ_LEN))
            policy = POLICY_FIFO;
        else
            policy = POLICY_RANDOM;
    }

    report(b, best_s, best_E, policy, wa);
}
