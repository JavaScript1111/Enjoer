#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>

#include "src/engine/graphics/asset_crypto.inc"

static uint8_t *read_all(const char *path, size_t *size) {
    FILE *f = fopen(path, "rb");
    long n;
    uint8_t *data;
    if (!f || fseek(f, 0, SEEK_END) != 0 || (n = ftell(f)) < 0 || fseek(f, 0, SEEK_SET) != 0) {
        if (f) fclose(f);
        return NULL;
    }
    data = (uint8_t *)malloc(n > 0 ? (size_t)n : 1);
    if (!data || fread(data, 1, (size_t)n, f) != (size_t)n) {
        free(data);
        fclose(f);
        return NULL;
    }
    fclose(f);
    *size = (size_t)n;
    return data;
}

int main(int argc, char **argv) {
    size_t encrypted_size = 0, expected_size = 0, plain_size = 0;
    uint8_t *encrypted, *expected, *plain = NULL;
    int result;
    if (argc != 4) return 2;
    encrypted = read_all(argv[1], &encrypted_size);
    expected = read_all(argv[3], &expected_size);
    if (!encrypted || !expected) return 3;

    result = cb4_asset_unwrap(argv[2], encrypted, encrypted_size, &plain, &plain_size);
    if (result != 1 || plain_size != expected_size || memcmp(plain, expected, plain_size) != 0) return 4;
    free(plain);
    plain = NULL;

    result = cb4_asset_unwrap("wrong/asset-name", encrypted, encrypted_size, &plain, &plain_size);
    if (result != -1 || plain != NULL) return 5;

    encrypted[encrypted_size - 1] ^= 1;
    result = cb4_asset_unwrap(argv[2], encrypted, encrypted_size, &plain, &plain_size);
    if (result != -1 || plain != NULL) return 6;
    free(encrypted);
    free(expected);
    return 0;
}
