/* SPDX-License-Identifier: GPL-2.0-or-later */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

extern void memcpy8(void *dst, const void *src, int32_t len);
extern void rmemcpy32(void *dst, const void *src, int32_t len);

static int test_memcpy8(void)
{
    uint8_t src[260], dst[260];
    for (unsigned i = 0; i < sizeof(src); ++i) src[i] = (uint8_t)(i * 37u + 11u);
    memset(dst, 0xA5, sizeof(dst));
    memcpy8(dst, src, 0);
    for (unsigned i = 0; i < sizeof(dst); ++i) if (dst[i] != 0xA5) return 1;
    memcpy8(dst + 1, src + 3, 257);
    for (unsigned i = 0; i < 257; ++i) if (dst[i + 1] != src[i + 3]) return 2;
    if (dst[0] != 0xA5 || dst[258] != 0xA5) return 3;
    memcpy8(dst, src, -1);
    if (dst[0] != 0xA5) return 4;
    return 0;
}

static int test_rmemcpy32(void)
{
    static const int lengths[] = {0, 1, 3, 4, 5, 7, 8, 9, 12, 15, 16};
    uint8_t src[32], dst[32];
    for (unsigned i = 0; i < sizeof(src); ++i) src[i] = (uint8_t)(0x30u + i);
    for (unsigned n = 0; n < sizeof(lengths) / sizeof(lengths[0]); ++n) {
        int len = lengths[n];
        memset(dst, 0xA5, sizeof(dst));
        rmemcpy32(dst, src, len);
        for (int i = 0; i < 32; ++i) {
            int first = len >= 4 ? (len - 4) % 4 : len;
            int copied = len >= 4 && i >= first && i < len;
            if (dst[i] != (copied ? src[i] : 0xA5)) return 10 + (int)n;
        }
    }
    return 0;
}

int main(void)
{
    int rc = test_memcpy8();
    if (rc) { fprintf(stderr, "memcpy8 test failed: %d\\n", rc); return rc; }
    rc = test_rmemcpy32();
    if (rc) { fprintf(stderr, "rmemcpy32 test failed: %d\\n", rc); return rc; }
    puts("ARM32 setup1 copy routines: PASS");
    return 0;
}
