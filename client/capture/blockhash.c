/* Perceptual image hash calculation based on
 * Block Mean Value Based Image Perceptual Hashing by Bian Yang, Fan Gu and Xiamu Niu
 *
 * Copyright 2014 Commons Machinery (commonsmachinery.se)
 * Distributed under an MIT license, please see LICENSE in the top dir.
 *
 * Vendored from github.com/commonsmachinery/blockhash - algorithm
 * functions only. The MagickWand CLI is omitted (no ImageMagick).
 */

#include "blockhash.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

static int cmpint(const void *pa, const void *pb)
{
    int a = *(const int *)pa;
    int b = *(const int *)pb;
    return (a < b) ? -1 : (a > b);
}

static int cmpfloat(const void *pa, const void *pb)
{
    float a = *(const float *)pa;
    float b = *(const float *)pb;
    return (a < b) ? -1 : (a > b);
}

static float median_int(int *data, int n)
{
    int *sorted;
    float result;

    sorted = (int *)malloc((size_t)n * sizeof(int));
    if (!sorted)
        return 0.f;
    memcpy(sorted, data, (size_t)n * sizeof(int));
    qsort(sorted, (size_t)n, sizeof(int), cmpint);
    if (n % 2 == 0)
        result = (float)(sorted[n / 2 - 1] + sorted[n / 2]) / 2;
    else
        result = (float)sorted[n / 2];
    free(sorted);
    return result;
}

static float median_float(float *data, int n)
{
    float *sorted;
    float result;

    sorted = (float *)malloc((size_t)n * sizeof(float));
    if (!sorted)
        return 0.f;
    memcpy(sorted, data, (size_t)n * sizeof(float));
    qsort(sorted, (size_t)n, sizeof(float), cmpfloat);
    if (n % 2 == 0)
        result = (sorted[n / 2 - 1] + sorted[n / 2]) / 2;
    else
        result = sorted[n / 2];
    free(sorted);
    return result;
}

static void translate_blocks_to_bits(int *blocks, int nblocks, int pixels_per_block)
{
    float half_block_value;
    int bandsize, i, j;
    int m, v;

    half_block_value = (float)pixels_per_block * 256 * 3 / 2;
    bandsize = nblocks / 4;
    for (i = 0; i < 4; i++) {
        m = (int)median_int(&blocks[i * bandsize], bandsize);
        for (j = i * bandsize; j < (i + 1) * bandsize; j++) {
            v = blocks[j];
            blocks[j] = v > m || (abs(v - m) < 1 && m > half_block_value);
        }
    }
}

static void translate_blocks_to_bitsf(float *blocks, int *result, int nblocks,
                                      float pixels_per_block)
{
    float half_block_value;
    int bandsize, i, j;
    float m, v;

    half_block_value = pixels_per_block * 256 * 3 / 2;
    bandsize = nblocks / 4;
    for (i = 0; i < 4; i++) {
        m = median_float(&blocks[i * bandsize], bandsize);
        for (j = i * bandsize; j < (i + 1) * bandsize; j++) {
            v = blocks[j];
            result[j] = v > m || (fabsf(v - m) < 1 && m > half_block_value);
        }
    }
}

void blockhash_quick(int bits, unsigned char *data, int width, int height, int **hash)
{
    int x, y, ix, iy;
    int ii, alpha, value;
    int block_width;
    int block_height;
    int *blocks;

    if (bits <= 0 || width < bits || height < bits || !data || !hash) {
        if (hash)
            *hash = NULL;
        return;
    }

    block_width = width / bits;
    block_height = height / bits;
    blocks = (int *)calloc((size_t)(bits * bits), sizeof(int));
    if (!blocks) {
        *hash = NULL;
        return;
    }

    for (y = 0; y < bits; y++) {
        for (x = 0; x < bits; x++) {
            value = 0;
            for (iy = 0; iy < block_height; iy++) {
                for (ix = 0; ix < block_width; ix++) {
                    ii = ((y * block_height + iy) * width + (x * block_width + ix)) * 4;
                    alpha = data[ii + 3];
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
    float block_width;
    float block_height;
    float y_frac, y_int;
    float x_frac, x_int;
    float x_mod, y_mod;
    float weight_top, weight_bottom, weight_left, weight_right;
    int block_top, block_bottom, block_left, block_right;
    int x, y, ii, alpha;
    float value;
    float *blocks;
    int *result;

    if (bits <= 0 || width <= 0 || height <= 0 || !data || !hash) {
        if (hash)
            *hash = NULL;
        return;
    }

    if (width % bits == 0 && height % bits == 0) {
        blockhash_quick(bits, data, width, height, hash);
        return;
    }

    block_width = (float)width / (float)bits;
    block_height = (float)height / (float)bits;
    blocks = (float *)calloc((size_t)(bits * bits), sizeof(float));
    result = (int *)malloc((size_t)(bits * bits) * sizeof(int));
    if (!blocks || !result) {
        free(blocks);
        free(result);
        *hash = NULL;
        return;
    }

    for (y = 0; y < height; y++) {
        y_mod = fmodf((float)y + 1, block_height);
        y_frac = modff(y_mod, &y_int);
        weight_top = (1 - y_frac);
        weight_bottom = y_frac;
        if (y_int > 0 || (y + 1) == height) {
            block_top = block_bottom = (int)floor((float)y / block_height);
        } else {
            block_top = (int)floor((float)y / block_height);
            block_bottom = (int)ceil((float)y / block_height);
        }

        for (x = 0; x < width; x++) {
            x_mod = fmodf((float)x + 1, block_width);
            x_frac = modff(x_mod, &x_int);
            weight_left = (1 - x_frac);
            weight_right = x_frac;
            if (x_int > 0 || (x + 1) == width) {
                block_left = block_right = (int)floor((float)x / block_width);
            } else {
                block_left = (int)floor((float)x / block_width);
                block_right = (int)ceil((float)x / block_width);
            }

            ii = (y * width + x) * 4;
            alpha = data[ii + 3];
            if (alpha == 0)
                value = 765;
            else
                value = (float)(data[ii] + data[ii + 1] + data[ii + 2]);

            if (block_top >= 0 && block_top < bits && block_left >= 0 && block_left < bits)
                blocks[block_top * bits + block_left] += value * weight_top * weight_left;
            if (block_top >= 0 && block_top < bits && block_right >= 0 && block_right < bits)
                blocks[block_top * bits + block_right] += value * weight_top * weight_right;
            if (block_bottom >= 0 && block_bottom < bits && block_left >= 0 && block_left < bits)
                blocks[block_bottom * bits + block_left] += value * weight_bottom * weight_left;
            if (block_bottom >= 0 && block_bottom < bits && block_right >= 0 && block_right < bits)
                blocks[block_bottom * bits + block_right] += value * weight_bottom * weight_right;
        }
    }

    translate_blocks_to_bitsf(blocks, result, bits * bits, block_width * block_height);
    *hash = result;
    free(blocks);
}
