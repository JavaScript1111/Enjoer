/* Authenticated decryption for packaged non-PNG assets.
 * XChaCha20-Poly1305 provides confidentiality and tamper detection; the asset
 * path is authenticated as associated data to prevent swapping files. */
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "third_party/monocypher.h"
#include "engine/graphics/asset_pack_key.h"

#define CB4_ASSET_CRYPT_HEADER_SIZE 44u /* magic + 24-byte nonce + 16-byte MAC */
#define CB4_ASSET_CRYPT_NONCE_SIZE 24u
#define CB4_ASSET_CRYPT_MAC_SIZE 16u
#define CB4_ASSET_CRYPT_MAGIC "C4E1"

static int cb4_asset_unwrap(const char *name, const uint8_t *input, size_t input_size,
                            uint8_t **plain_out, size_t *plain_size_out) {
    static const uint8_t key[32] = CB4_ASSET_PACK_KEY_BYTES;
    size_t text_size;
    uint8_t *plain;

    if (!name || !input || !plain_out || !plain_size_out)
        return -1;
    *plain_out = NULL;
    *plain_size_out = 0;
    if (input_size < CB4_ASSET_CRYPT_HEADER_SIZE ||
        memcmp(input, CB4_ASSET_CRYPT_MAGIC, 4) != 0)
        return 0; /* Loose development assets and public PNGs remain readable. */

    text_size = input_size - CB4_ASSET_CRYPT_HEADER_SIZE;
    plain = (uint8_t *)malloc(text_size ? text_size : 1);
    if (!plain)
        return -1;
    if (crypto_aead_unlock(plain, input + 28, key, input + 4,
                           (const uint8_t *)name, strlen(name),
                           input + CB4_ASSET_CRYPT_HEADER_SIZE, text_size) != 0) {
        memset(plain, 0, text_size);
        free(plain);
        return -1;
    }
    *plain_out = plain;
    *plain_size_out = text_size;
    return 1;
}
