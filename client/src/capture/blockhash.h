#pragma once

#ifdef __cplusplus
extern "C" {
#endif

/* MIT blockhash. bits=16 yields 256 bits. data is packed RGBA. */
void blockhash(int bits, unsigned char *data, int width, int height, int **hash);
void blockhash_quick(int bits, unsigned char *data, int width, int height, int **hash);

#ifdef __cplusplus
}
#endif
