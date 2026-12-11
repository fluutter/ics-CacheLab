/*
 * mul.c - Matrix multiply C = A * B
 *
 * Each multiply function must have a prototype of the form:
 * void mul(int M, int N, int A[N][M], int B[M][N], int C[N][N]);
 *
 * A multiply function is evaluated by counting the number of misses
 * on a 1KB direct mapped cache with a block size of 32 bytes.
 */
#include <stdio.h>
#include "cachelab.h"

int is_mul(int M, int N, int A[N][M], int B[M][N], int C[N][N]);

/*
 * mul_submit - This is the solution multiply function that you will be
 *     graded on for Part C of the assignment. Do not change the
 *     description string "Multiply submission", as the driver searches
 *     for that string to identify the multiply function to be graded.
 *     C starts out holding garbage, so every element of C must be written.
 */
char mul_submit_desc[] = "Multiply submission";
void mul_submit(int M, int N, int A[N][M], int B[M][N], int C[N][N])
{
    int i, j, k, i0, j0;
    int acc[8];        /* 8 个累加器 */
    int a;             /* 暂存 A[i][k]，共 9 个 int 局部变量 */
    if (M != 32 || N != 32) {
        /* 只有 32x32 参与评分，其他尺寸走朴素实现保证正确 */
        for (i = 0; i < N; i++)
            for (j = 0; j < N; j++) {
                acc[0] = 0;
                for (k = 0; k < M; k++)
                    acc[0] += A[i][k] * B[k][j];
                C[i][j] = acc[0];
            }
        return;
    }
    for (i0 = 0; i0 < 32; i0 += 8)
        for (j0 = 0; j0 < 32; j0 += 8)
            for (i = i0; i < i0 + 8; i++) {
                for (j = 0; j < 8; j++) acc[j] = 0;
                for (k = 0; k < 32; k++) {
                    a = A[i][k];          /* 整块只读一次 A */
                    acc[0] += a * B[k][j0 + 0];
                    acc[1] += a * B[k][j0 + 1];
                    acc[2] += a * B[k][j0 + 2];
                    acc[3] += a * B[k][j0 + 3];
                    acc[4] += a * B[k][j0 + 4];
                    acc[5] += a * B[k][j0 + 5];
                    acc[6] += a * B[k][j0 + 6];
                    acc[7] += a * B[k][j0 + 7];
                }
                for (j = 0; j < 8; j++)
                    C[i][j0 + j] = acc[j];
            }
}

/*
 * mul - A simple baseline multiply function, not optimized for the cache.
 */
char mul_desc[] = "Simple i-j-k multiply";
void mul(int M, int N, int A[N][M], int B[M][N], int C[N][N])
{
    int i, j, k, tmp;

    for (i = 0; i < N; i++) {
        for (j = 0; j < N; j++) {
            tmp = 0;
            for (k = 0; k < M; k++)
                tmp += A[i][k] * B[k][j];
            C[i][j] = tmp;
        }
    }
}

/*
 * registerFunctions - This function registers your multiply functions
 *     with the driver. At runtime, the driver will evaluate each of the
 *     registered functions and summarize their performance. This is a
 *     handy way to experiment with different multiply strategies.
 */
void registerFunctions()
{
    /* Register your solution function */
    registerMulFunction(mul_submit, mul_submit_desc);

    /* Register any additional multiply functions */
    registerMulFunction(mul, mul_desc);
}

/*
 * is_mul - This helper function checks if C is the product of A and B.
 *     You can check the correctness of your multiply by calling it
 *     before returning from the multiply function.
 */
int is_mul(int M, int N, int A[N][M], int B[M][N], int C[N][N])
{
    int i, j, k, num;

    for (i = 0; i < N; i++) {
        for (j = 0; j < N; j++) {
            num = 0;
            for (k = 0; k < M; k++)
                num += A[i][k] * B[k][j];
            if (num != C[i][j])
                return 0;
        }
    }
    return 1;
}
