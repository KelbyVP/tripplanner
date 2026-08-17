/* Perceptual image hash. Block Mean Value Based Image Perceptual Hashing
 * by Bian Yang, Fan Gu and Xiamu Niu.
 * Copyright 2014 Commons Machinery. MIT license.
 * Thumbnail-only copy: packed RGBA, no MagickWand, no CLI.
 */

#include "blockhash.h"

#include <stdlib.h>
#include <string.h>

static int cmpint(const void *pa, const void *pb)
{
    const int a = *(const int *)pa;
    const int b = *(const int *)pb;
    return (a < b) ? -1 : (a > b);
}

static int median(int *data, int n)
{
    int *sorted = (int *)malloc((size_t)n * sizeof(int));
    int result;
    memcpy(sorted, data, (size_t)n * sizeof(int));
    qsort(sorted, (size_t)n, sizeof(int), cmpint);
    result = sorted[n / 2];
    free(sorted);
    return result;
}

static void translate_blocks_to_bits(int *blocks, int nblocks, int pixels_per_block)
{
    const int half_block_value = pixels_per_block * 256 * 3 / 2;
    const int bandsize = nblocks / 4;
    int i, j;
    for (i = 0; i < 4; i++) {
        const int m = median(&blocks[i * bandsize], bandsize);
        for (j = i * bandsize; j < (i + 1) * bandsize; j++) {
            const int v = blocks[j];
            blocks[j] = v > m || (abs(v - m) < 1 && m > half_block_value);
        }
    }
}

void blockhash_quick(int bits, unsigned char *data, int width, int height, int **hash)
{
    const int block_width = width / bits;
    const int block_height = height / bits;
    int *blocks;
    int x, y, ix, iy;
    blocks = (int *)calloc((size_t)bits * (size_t)bits, sizeof(int));
    for (y = 0; y < bits; y++) {
        for (x = 0; x < bits; x++) {
            int value = 0;
            for (iy = 0; iy < block_height; iy++) {
                for (ix = 0; ix < block_width; ix++) {
                    const int ii =
                        ((y * block_height + iy) * width + (x * block_width + ix)) * 4;
                    const int alpha = data[ii + 3];
                    if (alpha == 0)
                        value += 765;
                    else
                        value += data[ii] + data[ii + 1] + data[ii + 2];
                }
            }
            blocks[y * bits + x] = value;
        }
    }
    translate_blocks_to_bits(blocks, bits * bits, block_width * block_height);
    *hash = blocks;
}

void blockhash(int bits, unsigned char *data, int width, int height, int **hash)
{
    blockhash_quick(bits, data, width, height, hash);
}
