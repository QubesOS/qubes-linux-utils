/* Tests for Crc32_ComputeBuf() of libqubes-rpc-filecopy */
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "libqubes-rpc-filecopy.h"
#ifdef NDEBUG
// without assertions this test program would not test anything
# error "File copy test program does not work without assertions."
#endif
#include <assert.h>

/* Bit-at-a-time CRC-32 (reflected polynomial 0xEDB88320, initial value and
 * final XOR 0xFFFFFFFF, as in gzip and zip).  It works on an unsigned long,
 * like the original byte-at-a-time Crc32_ComputeBuf(), so that it gives the
 * same result for every input, even a previous value wider than 32 bits. */
static unsigned long reference_crc32(unsigned long crc, const unsigned char *buf,
                                     size_t len)
{
    crc ^= 0xFFFFFFFF;
    for (size_t i = 0; i < len; i++) {
        crc ^= buf[i];
        for (int bit = 0; bit < 8; bit++)
            crc = (crc >> 1) ^ (0xEDB88320 & (0UL - (crc & 1)));
    }
    return crc ^ 0xFFFFFFFF;
}

static uint64_t rng_state;

/* splitmix64 with a fixed seed: every run checks the same data */
static uint64_t rng(void)
{
    uint64_t z = (rng_state += UINT64_C(0x9E3779B97F4A7C15));
    z = (z ^ (z >> 30)) * UINT64_C(0xBF58476D1CE4E5B9);
    z = (z ^ (z >> 27)) * UINT64_C(0x94D049BB133111EB);
    return z ^ (z >> 31);
}

static unsigned char *random_buffer(size_t len)
{
    unsigned char *buf = malloc(len ? len : 1);

    assert(buf);
    for (size_t i = 0; i < len; i++)
        buf[i] = (unsigned char)rng();
    return buf;
}

static void expect_crc(const char *what, unsigned long got,
                       unsigned long expected, unsigned long previous,
                       size_t len)
{
    if (got != expected) {
        fprintf(stderr, "BUG: %s: CRC 0x%lx, expected 0x%lx "
                "(previous value 0x%lx, %zu bytes)\n",
                what, got, expected, previous, len);
        abort();
    }
}

static void test_crc_known_values(void)
{
    static const unsigned long previous[] = {
        0, 1, 0xCBF43926, 0xDEADBEEF, 0xFFFFFFFF,
#if ULONG_MAX > 0xFFFFFFFF
        0x100000000, 0xFFFFFFFF00000000, ULONG_MAX,
#endif
    };
    const char check[] = "123456789";

    expect_crc("check value", Crc32_ComputeBuf(0, check, 9), 0xCBF43926, 0, 9);
    /* zero length gives back the previous value and never touches the
     * buffer, which may be NULL */
    for (size_t i = 0; i < sizeof(previous) / sizeof(previous[0]); i++) {
        expect_crc("NULL buffer", Crc32_ComputeBuf(previous[i], NULL, 0),
                   previous[i], previous[i], 0);
        expect_crc("empty buffer", Crc32_ComputeBuf(previous[i], check, 0),
                   previous[i], previous[i], 0);
    }
}

/* With 0xFFFFFFFF as the previous value the CRC register starts at zero, so
 * eight bytes equal to v use entry v of every table of a table-driven
 * implementation, whatever number of bytes it handles per step. */
static void test_crc_every_byte_value(void)
{
    unsigned char buf[8 + 16];

    for (unsigned int v = 0; v < 256; v++) {
        memset(buf, v, sizeof(buf));
        for (size_t align = 0; align < 8; align++) {
            for (size_t len = 0; len <= 16; len++) {
                expect_crc("byte value",
                           Crc32_ComputeBuf(0xFFFFFFFF, buf + align, len),
                           reference_crc32(0xFFFFFFFF, buf + align, len),
                           0xFFFFFFFF, len);
                expect_crc("byte value", Crc32_ComputeBuf(0, buf + align, len),
                           reference_crc32(0, buf + align, len), 0, len);
            }
        }
    }
}

static void test_crc_lengths_and_alignments(void)
{
    const size_t max_len = 4200, max_align = 64;
    unsigned char *buf = random_buffer(max_align + max_len);

    /* every length up to 4200 at every alignment up to 64 */
    for (size_t align = 0; align <= max_align; align++) {
        unsigned long previous = (uint32_t)rng();
        unsigned long expected = previous;

        for (size_t len = 0; len <= max_len; len++) {
            expect_crc("length and alignment",
                       Crc32_ComputeBuf(previous, buf + align, len),
                       expected, previous, len);
            if (len < max_len)
                expected = reference_crc32(expected, buf + align + len, 1);
        }
    }
    free(buf);

    /* exact-size buffers, so that AddressSanitizer sees any read past the end */
    for (size_t len = 1; len <= 300; len++) {
        unsigned long previous = (uint32_t)rng();

        buf = random_buffer(len);
        expect_crc("exact-size buffer", Crc32_ComputeBuf(previous, buf, len),
                   reference_crc32(previous, buf, len), previous, len);
        free(buf);
    }
}

/* Callers only pass back 32-bit values, but on 64-bit systems the result for
 * a wider previous value must not change either. */
static void test_crc_wide_previous_value(void)
{
#if ULONG_MAX > 0xFFFFFFFF
    unsigned char *buf = random_buffer(8 + 4096);

    for (int i = 0; i < 200; i++) {
        unsigned long previous = (unsigned long)rng() | 0x100000000;
        size_t align = rng() % 8, len = rng() % 4097;

        expect_crc("previous value wider than 32 bits",
                   Crc32_ComputeBuf(previous, buf + align, len),
                   reference_crc32(previous, buf + align, len), previous, len);
    }
    free(buf);
#endif
}

/* random lengths up to 1 MiB, fed in random pieces, empty ones included */
static void test_crc_random_pieces(void)
{
    const size_t max_len = 1 << 20;
    unsigned char *buf = random_buffer(max_len);

    for (int round = 0; round < 32; round++) {
        size_t len = rng() % (max_len + 1), off = 0, piece;
        unsigned long previous = round ? (uint32_t)rng() : 0;
        unsigned long crc = previous;

        while (off < len) {
            switch (rng() % 3) {
            case 0: piece = rng() % 17; break;
            case 1: piece = rng() % 4098; break;
            default: piece = rng() % 70000; break;
            }
            if (piece > len - off)
                piece = len - off;
            crc = Crc32_ComputeBuf(crc, buf + off, piece);
            off += piece;
        }
        expect_crc("random pieces", crc, reference_crc32(previous, buf, len),
                   previous, len);
    }
    free(buf);
}

/* a longer run in the pieces copy_file() uses (4 KiB before, 64 KiB now),
 * in odd pieces and in one call */
static void test_crc_chained(void)
{
    const size_t len = 3 * 1024 * 1024 + 12345;
    const size_t pieces[] = { 4096, 65536, 65533, 1, len };
    unsigned char *buf = random_buffer(len);
    unsigned long expected = reference_crc32(0, buf, len);

    for (size_t i = 0; i < sizeof(pieces) / sizeof(pieces[0]); i++) {
        unsigned long crc = 0;

        for (size_t off = 0; off < len; off += pieces[i]) {
            size_t n = len - off < pieces[i] ? len - off : pieces[i];

            crc = Crc32_ComputeBuf(crc, buf + off, n);
        }
        expect_crc("chained pieces", crc, expected, 0, len);
    }
    free(buf);
}

int main(void)
{
    test_crc_known_values();
    test_crc_every_byte_value();
    test_crc_lengths_and_alignments();
    test_crc_wide_previous_value();
    test_crc_random_pieces();
    test_crc_chained();
    return 0;
}
