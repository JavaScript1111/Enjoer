/* Build-time authenticated asset encryptor. This is a tiny host utility only;
 * the same Monocypher implementation is compiled into the game for decryption. */
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include "third_party/monocypher.h"
#include "src/engine/graphics/asset_pack_key.h"

#define HEADER_SIZE 44u
#define NONCE_SIZE 24u
#define MAC_SIZE 16u
#define MAGIC "C4E1"

static int hex_value(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static int decode_nonce(const char *hex, uint8_t nonce[NONCE_SIZE]) {
    size_t i;
    if (!hex || strlen(hex) != NONCE_SIZE * 2) return 0;
    for (i = 0; i < NONCE_SIZE; i++) {
        int hi = hex_value(hex[i * 2]);
        int lo = hex_value(hex[i * 2 + 1]);
        if (hi < 0 || lo < 0) return 0;
        nonce[i] = (uint8_t)((hi << 4) | lo);
    }
    return 1;
}

static int encrypt_file(const char *input_path, const char *output_path,
                        const char *asset_name, const char *nonce_hex) {
    static const uint8_t key[32] = CB4_ASSET_PACK_KEY_BYTES;
    FILE *in = NULL, *out = NULL;
    long file_size = 0;
    uint8_t nonce[NONCE_SIZE] = {0}, mac[MAC_SIZE] = {0};
    uint8_t *plain = NULL, *cipher = NULL;
    int ok = 0;

    if (!decode_nonce(nonce_hex, nonce)) return 0;
    in = fopen(input_path, "rb");
    if (!in || fseek(in, 0, SEEK_END) != 0 || (file_size = ftell(in)) < 0 ||
        fseek(in, 0, SEEK_SET) != 0) goto done;
    plain = (uint8_t *)malloc(file_size > 0 ? (size_t)file_size : 1);
    cipher = (uint8_t *)malloc(file_size > 0 ? (size_t)file_size : 1);
    if (!plain || !cipher || fread(plain, 1, (size_t)file_size, in) != (size_t)file_size) goto done;

    crypto_aead_lock(cipher, mac, key, nonce,
                     (const uint8_t *)asset_name, strlen(asset_name),
                     plain, (size_t)file_size);
    out = fopen(output_path, "wb");
    if (!out) goto done;
    if (fwrite(MAGIC, 1, 4, out) != 4 ||
        fwrite(nonce, 1, sizeof(nonce), out) != sizeof(nonce) ||
        fwrite(mac, 1, sizeof(mac), out) != sizeof(mac) ||
        fwrite(cipher, 1, (size_t)file_size, out) != (size_t)file_size ||
        fflush(out) != 0) goto done;
    ok = 1;

done:
    if (out && fclose(out) != 0) ok = 0;
    if (in) fclose(in);
    if (plain) { memset(plain, 0, file_size > 0 ? (size_t)file_size : 1); free(plain); }
    if (cipher) { memset(cipher, 0, file_size > 0 ? (size_t)file_size : 1); free(cipher); }
    memset(nonce, 0, sizeof(nonce));
    memset(mac, 0, sizeof(mac));
    if (!ok) remove(output_path);
    return ok;
}

int main(int argc, char **argv) {
    int i;
    if (argc < 5 || (argc - 1) % 4 != 0) {
        fprintf(stderr, "usage: asset_encrypt <input> <temp-output> <asset-name> <nonce-hex> [... ]\n");
        return 2;
    }
    for (i = 1; i < argc; i += 4) {
        if (!encrypt_file(argv[i], argv[i + 1], argv[i + 2], argv[i + 3])) {
            fprintf(stderr, "asset encryption failed: %s\n", argv[i + 2]);
            return 1;
        }
    }
    return 0;
}
