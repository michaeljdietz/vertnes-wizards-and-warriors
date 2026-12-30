#ifndef WW_SHA1_H
#define WW_SHA1_H
#include <stdint.h>
#include <stddef.h>

void ww_sha1(const uint8_t *data, size_t len, uint8_t out_digest[20]);
void ww_sha1_hex(const uint8_t digest[20], char out_hex[41]);
#endif
