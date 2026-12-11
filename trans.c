/*
 * trans.c - Matrix transpose B = A^T
 *
 * Each transpose function must have a prototype of the form:
 * void trans(int M, int N, int A[N][M], int B[M][N]);
 *
 * A transpose function is evaluated by counting the number of misses
 * on a 1KB direct mapped cache with a block size of 32 bytes.
 */
#include <stdio.h>
#include "cachelab.h"

int is_transpose(int M, int N, int A[N][M], int B[M][N]);

/*
 * transpose_submit - This is the solution transpose function that you
 *     will be graded on for Part B of the assignment. Do not change
 *     the description string "Transpose submission", as the driver
 *     searches for that string to identify the transpose function to
 *     be graded.
 */
char transpose_submit_desc[] = "Transpose submission";
void transpose_submit(int M, int N, int A[N][M], int B[M][N])
{
    int i, j, k, t;
    //int v[8]; 
    int a[8], b[4];         /* 8 个 int，占 8 个局部变量名额 */

    if (M == 32 && N == 32) {
        for (i = 0; i < 32; i += 8)
            for (j = 0; j < 32; j += 8)
                for (k = i; k < i + 8; k++) {
                    for (t = 0; t < 8; t++)
                        a[t] = A[k][j + t];
                    for (t = 0; t < 8; t++)
                        B[j + t][k] = a[t];
                }
    }
    else if (M == 64 && N == 64) {
    for (i = 0; i < 64; i += 8)
        for (j = 0; j < 64; j += 8) {
            /* 阶段 1：A 的上 4 行，右半暂存到 B 的右上 */
            for (k = 0; k < 4; k++) {
                for (t = 0; t < 8; t++) a[t] = A[i + k][j + t];
                for (t = 0; t < 4; t++) B[j + t][i + k] = a[t];
                for (t = 0; t < 4; t++) B[j + t][i + k + 4] = a[4 + t];
            }
            /* 阶段 2：读回暂存，与 A 的左下交换位置 */
            for (k = 0; k < 4; k++) {
                for (t = 0; t < 4; t++) b[t] = B[j + k][i + 4 + t];   /* 先读回 */
                for (t = 0; t < 4; t++) a[t] = A[i + 4 + t][j + k];
                for (t = 0; t < 4; t++) B[j + k][i + 4 + t] = a[t];    /* 覆盖暂存区 */
                for (t = 0; t < 4; t++) B[j + 4 + k][i + t] = b[t];    /* 暂存值归位 */
            }
            /* 阶段 3：A 的右下 → B 的右下 */
            for (k = 0; k < 4; k++) {
                for (t = 0; t < 4; t++) a[t] = A[i + 4 + t][j + 4 + k];
                for (t = 0; t < 4; t++) B[j + 4 + k][i + 4 + t] = a[t];
            }
        }
    } 
    else {
        /* 61x67：不规则尺寸，行方向 16、列方向 8，带边界检查 */
        for (i = 0; i < N; i += 16)
            for (j = 0; j < M; j += 8) {
                int hi = (i + 16 < N) ? i + 16 : N;
                int wi = (j + 8 < M) ? j + 8 : M;
                for (k = i; k < hi; k++) {
                    for (t = j; t < wi; t++)
                        a[t - j] = A[k][t];
                    for (t = j; t < wi; t++)
                        B[t][k] = a[t - j];
                }
            }
    }
}

/*
 * You can define additional transpose functions below. We've defined
 * a simple one below to help you get started.
 */

/*
 * trans - A simple baseline transpose function, not optimized for the cache.
 */
char trans_desc[] = "Simple row-wise scan transpose";
void trans(int M, int N, int A[N][M], int B[M][N])
{
    int i, j, tmp;

    for (i = 0; i < N; i++) {
        for (j = 0; j < M; j++) {
            tmp = A[i][j];
            B[j][i] = tmp;
        }
    }

}

/*
 * registerFunctions - This function registers your transpose
 *     functions with the driver.  At runtime, the driver will
 *     evaluate each of the registered functions and summarize their
 *     performance. This is a handy way to experiment with different
 *     transpose strategies.
 */
void registerFunctions()
{
    /* Register your solution function */
    registerTransFunction(transpose_submit, transpose_submit_desc);

    /* Register any additional transpose functions */
    registerTransFunction(trans, trans_desc);

}

/*
 * is_transpose - This helper function checks if B is the transpose of
 *     A. You can check the correctness of your transpose by calling
 *     it before returning from the transpose function.
 */
int is_transpose(int M, int N, int A[N][M], int B[M][N])
{
    int i, j;

    for (i = 0; i < N; i++) {
        for (j = 0; j < M; ++j) {
            if (A[i][j] != B[j][i]) {
                return 0;
            }
        }
    }
    return 1;
}

