/* Perceptual image hash — blockhash.c from
 * github.com/commonsmachinery/blockhash
 * Copyright 2014 Commons Machinery (commonsmachinery.se)
 * MIT license.
 *
 * Library surface only: MagickWand CLI from upstream is not vendored.
 */
#ifndef TRIPPLANNER_BLOCKHASH_H
#define TRIPPLANNER_BLOCKHASH_H

#ifdef __cplusplus
extern "C" {
#endif

void blockhash_quick(int bits, unsigned char *data, int width, int height, int **hash);
void blockhash(int bits, unsigned char *data, int width, int height, int **hash);

#ifdef __cplusplus
}
#endif

#endif
