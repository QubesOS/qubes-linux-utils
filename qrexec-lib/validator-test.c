#include <stdio.h>
#include <inttypes.h>
#include <stdlib.h>
#include <errno.h>
#include <string.h>
#include <limits.h>

#include "pure.h"
#include <unicode/utf8.h>
#ifdef NDEBUG
// without assertions this test program would not test anything
# error "String validation test program does not work without assertions."
#endif
#include <assert.h>

static void character_must_be_allowed(UChar32 c)
{
    char buf[5];
    int32_t off = 0;
    UBool e = false;
    U8_APPEND((uint8_t *)buf, off, 4, c, e);
    assert(!e && off <= 4);
    buf[off] = 0;
    if (!qubes_pure_code_point_safe_for_display(c) ||
        !qubes_pure_string_safe_for_display(buf, 0))
    {
        fprintf(stderr, "BUG: cannot handle file name %s (codepoint U+%" PRIx32 ")\n", buf, (int32_t)c);
        abort();
    }
}

static void character_must_be_forbidden(UChar32 c)
{
    uint8_t buf[128];
    int32_t off = 0;
    if (qubes_pure_code_point_safe_for_display(c)) {
        fprintf(stderr, "BUG: allowed codepoint U+%" PRIx32 "\n", (int32_t)c);
        abort();
    } else if (c < 0) {
        return; // cannot be encoded sensibly
    } else if (c < (1 << 7)) {
        buf[off++] = c;
    } else if (c < (1 << 11)) {
        buf[off++] = (0xC0 | (c >> 6));
        buf[off++] = (0x80 | (c & 0x3F));
    } else if (c < (1L << 16)) {
        buf[off++] = (0xE0 | (c >> 12));
        buf[off++] = (0x80 | ((c >> 6) & 0x3F));
        buf[off++] = (0x80 | (c & 0x3F));
    } else if (c < 0x140000) {
        buf[off++] = (0xF0 | (c >> 18));
        buf[off++] = (0x80 | ((c >> 12) & 0x3F));
        buf[off++] = (0x80 | ((c >> 6) & 0x3F));
        buf[off++] = (0x80 | (c & 0x3F));
    } else {
        return; // trivially rejected
    }
    if (c < 0x110000 && !U_IS_SURROGATE(c)) {
        UChar32 compare_c;
        U8_GET(buf, 0, 0, off, compare_c);
        assert(compare_c >= 0);
        assert(compare_c == c);
    }

    buf[off++] = 0;
    if (qubes_pure_string_safe_for_display((const char *)buf, 0))
    {
        fprintf(stderr, "BUG: allowed string with codepoint U+%" PRIx32 "\n", (int32_t)c);
        abort();
    }
}
struct symlink_test {
    const char *const path, *const target, *const file;
    int const line, flags;
    bool const allowed;
};

// returns 0 on success and nonzero on failure
static int symlink_test(const struct symlink_test symlink_checks[], size_t size)
{
    bool failed = false;
    for (size_t i = 0; i < size; ++i) {
        const struct symlink_test *p = symlink_checks + i;
        if ((qubes_pure_validate_symbolic_link_v2((const unsigned char *)p->path,
                        (const unsigned char *)p->target,
                        p->flags) == 0) != p->allowed) {
            failed = true;
            fprintf(stderr, "%s:%d:Test failure\n", p->file, p->line);
        }
    }
    return (int)failed;
}

static void test_string_sanitization(void)
{
    char buf[128];
    size_t len;

    // 1. Empty string
    len = qubes_pure_sanitize_string_safe_for_display("", buf, sizeof(buf));
    assert(len == 1);
    assert(buf[0] == '\0');

    // 2. Normal ASCII
    len = qubes_pure_sanitize_string_safe_for_display("Hello", buf, sizeof(buf));
    assert(len == 6);
    assert(strcmp(buf, "Hello") == 0);

    // 3. Safe UTF-8 (Greek Beta: \xCE\xB2)
    len = qubes_pure_sanitize_string_safe_for_display("\xCE\xB2", buf, sizeof(buf));
    assert(len == 3);
    assert(strcmp(buf, "\xCE\xB2") == 0);

    // 4. Unsafe UTF-8
    // \U0001f642 is \xF0\x9F\x99\x82 (4 bytes).
    len = qubes_pure_sanitize_string_safe_for_display("\xF0\x9F\x99\x82", buf, sizeof(buf));
    assert(len == 2);
    assert(strcmp(buf, "_") == 0);

    // 5. Invalid UTF-8 (partial)
    len = qubes_pure_sanitize_string_safe_for_display("\xE0", buf, sizeof(buf));
    assert(len == 2);
    assert(strcmp(buf, "_") == 0);

    // 6. Invalid UTF-8 (bad continuation)
    len = qubes_pure_sanitize_string_safe_for_display("\xE0 ", buf, sizeof(buf));
    assert(len == 3);
    assert(strcmp(buf, "_ ") == 0);

    // 7. Max line length
    len = qubes_pure_sanitize_string_safe_for_display("ABCD", buf, 4);
    assert(len == 4);
    assert(strcmp(buf, "ABC") == 0);

    // 8. Truncation in middle of UTF-8
    // needs 3+1=4, but we have 3
    len = qubes_pure_sanitize_string_safe_for_display("A\xCE\xB2", buf, 3);
    assert(len == 2);
    assert(strcmp(buf, "A") == 0);

    // 9. Unsafe char replacement fits
    // A + Emoji, so 5 bytes but the emoji is replaced with '_' and fits
    len = qubes_pure_sanitize_string_safe_for_display("A\xF0\x9F\x99\x82", buf, 3);
    assert(len == 3);
    assert(strcmp(buf, "A_") == 0);

    // 10. mixed valid invalid
    len = qubes_pure_sanitize_string_safe_for_display("a\x80""b", buf, 10);
    assert(len == 4);
    assert(strcmp(buf, "a_b") == 0);

    // 11. Invalid multi-byte
    len = qubes_pure_sanitize_string_safe_for_display("a\xC0\xAF""b", buf, 10);
    assert(len == 5);
    assert(strcmp(buf, "a__b") == 0);

    // 12. Invalid multi-byte (surrogate)
    len = qubes_pure_sanitize_string_safe_for_display("a\xED\xA0\x80""b", buf, 10);
    assert(len == 4);
    assert(strcmp(buf, "a_b") == 0);

    // 13. Colored ASCII (3-bit SGR)
    len = qubes_pure_sanitize_string_safe_for_display_ext("\x1B[31mred\x1B[0mreset", buf, sizeof(buf), QUBES_PURE_ALLOW_COLOR);
    assert(len == 18);
    assert(strcmp(buf, "\x1B[31mred\x1B[0mreset") == 0);

    // 14. Colored ASCII (3-bit SGR)
    len = qubes_pure_sanitize_string_safe_for_display_ext("\x1B[31;0000;;;000034;43mblueyellow\x1B[;;;;0000mreset", buf, sizeof(buf), QUBES_PURE_ALLOW_COLOR);
    assert(len == 49);
    assert(strcmp(buf, "\x1B[31;0000;;;000034;43mblueyellow\x1B[;;;;0000mreset") == 0);

    // 15. Invalidly and validly colored ASCII (non 3-bit SGR, 3-bit SGR)
    len = qubes_pure_sanitize_string_safe_for_display_ext("\x1B[91;43mbrightredyellow\x1B[36;41mcyanred\x1B[0mreset", buf, sizeof(buf), QUBES_PURE_ALLOW_COLOR);
    assert(len == 48);
    assert(strcmp(buf, "_[91;43mbrightredyellow\x1B[36;41mcyanred\x1B[0mreset") == 0);

    // 16. Invalid use of ANSI escape sequence
    len = qubes_pure_sanitize_string_safe_for_display_ext("\x1BHello", buf, sizeof(buf), QUBES_PURE_ALLOW_COLOR);
    assert(len == 7);
    assert(strcmp(buf, "_Hello") == 0);

    // 17. Valid color code, with no color information input (yy3 case 'm', yy7)
    len = qubes_pure_sanitize_string_safe_for_display_ext("\x1B[m", buf, sizeof(buf), QUBES_PURE_ALLOW_COLOR);
    assert(len == 4);
    assert(strcmp(buf, "\x1B[m") == 0);

    // 18. Invalid color code (yy4 default case, yy5)
    len = qubes_pure_sanitize_string_safe_for_display_ext("\x1B[;52m", buf, sizeof(buf), QUBES_PURE_ALLOW_COLOR);
    assert(len == 7);
    assert(strcmp(buf, "_[;52m") == 0);

    // 19. Invalid color code (yy6 default case, yy5)
    len = qubes_pure_sanitize_string_safe_for_display_ext("\x1B[38m", buf, sizeof(buf), QUBES_PURE_ALLOW_COLOR);
    assert(len == 6);
    assert(strcmp(buf, "_[38m") == 0);

    // 20. Invalid color code (yy8 default case, yy5)
    len = qubes_pure_sanitize_string_safe_for_display_ext("\x1B[372m", buf, sizeof(buf), QUBES_PURE_ALLOW_COLOR);
    assert(len == 7);
    assert(strcmp(buf, "_[372m") == 0);

    // 21. Unallowed colored ASCII (default)
    len = qubes_pure_sanitize_string_safe_for_display("\x1B[31mred\x1B[0mreset", buf, sizeof(buf));
    assert(len == 18);
    assert(strcmp(buf, "_[31mred_[0mreset") == 0);
}

static void test_parse_nonneg_ll(void)
{
    static const struct {
        const char *input;
        int ret;
        long long value;
    } cases[] = {
        { "0", 0, 0 },
        { "1", 0, 1 },
        { "4096", 0, 4096 },
        { "00", 0, 0 },
        { "010", 0, 10 },
        { "9223372036854775807", 0, LLONG_MAX },
        { "09223372036854775807", 0, LLONG_MAX },
        { "9223372036854775808", -ERANGE, 0 },
        { "18446744073709551616", -ERANGE, 0 },
        { "99999999999999999999999999999", -ERANGE, 0 },
        { "", -EINVAL, 0 },
        { "-1", -EINVAL, 0 },
        { "-0", -EINVAL, 0 },
        { "+1", -EINVAL, 0 },
        { " 1", -EINVAL, 0 },
        { "1 ", -EINVAL, 0 },
        { "1\n", -EINVAL, 0 },
        { "\t1", -EINVAL, 0 },
        { "abc", -EINVAL, 0 },
        { "12abc", -EINVAL, 0 },
        { "1.5", -EINVAL, 0 },
        { "1e3", -EINVAL, 0 },
        { "0x10", -EINVAL, 0 },
        { "1G", -EINVAL, 0 },
        { "99999999999999999999999999999x", -EINVAL, 0 },
        { "\xd9\xa1", -EINVAL, 0 }, // ARABIC-INDIC DIGIT ONE
    };

    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        long long value = -42;
        errno = 1234;
        int ret = qubes_pure_parse_nonneg_ll(cases[i].input, &value);
        if (ret != cases[i].ret ||
            value != (ret == 0 ? cases[i].value : -42) ||
            errno != 1234) {
            fprintf(stderr, "BUG: qubes_pure_parse_nonneg_ll(\"%s\") "
                    "returned %d (expected %d), value %lld, errno %d\n",
                    cases[i].input, ret, cases[i].ret, value, errno);
            abort();
        }
    }
}

int main(int argc, char **argv)
{
    (void)argc;
    (void)argv;

    test_string_sanitization();
    test_parse_nonneg_ll();

    assert(qubes_pure_validate_file_name((const uint8_t *)u8"simple_safe_filename.txt"));

    // Directory traversal checks
    assert(!qubes_pure_validate_file_name((const uint8_t *)".."));
    assert(!qubes_pure_validate_file_name((const uint8_t *)"../.."));
    assert(!qubes_pure_validate_file_name((const uint8_t *)"a/.."));
    assert(!qubes_pure_validate_file_name((const uint8_t *)"a/../b"));
    assert(!qubes_pure_validate_file_name((const uint8_t *)"/"));
    assert(!qubes_pure_validate_file_name((const uint8_t *)"//"));
    assert(!qubes_pure_validate_file_name((const uint8_t *)"///"));
    assert(!qubes_pure_validate_file_name((const uint8_t *)"/a"));
    assert(!qubes_pure_validate_file_name((const uint8_t *)"//a"));
    assert(!qubes_pure_validate_file_name((const uint8_t *)"///a"));

    // No repeated slashes
    assert(!qubes_pure_validate_file_name((const uint8_t *)"a//b"));

    // No "." as a path component
    assert(!qubes_pure_validate_file_name((const uint8_t *)"."));
    assert(!qubes_pure_validate_file_name((const uint8_t *)"a/."));
    assert(!qubes_pure_validate_file_name((const uint8_t *)"./a"));
    assert(!qubes_pure_validate_file_name((const uint8_t *)"a/./a"));

    // No ".." as a path component
    assert(!qubes_pure_validate_file_name((const uint8_t *)".."));
    assert(!qubes_pure_validate_file_name((const uint8_t *)"a/.."));
    assert(!qubes_pure_validate_file_name((const uint8_t *)"../a"));
    assert(!qubes_pure_validate_file_name((const uint8_t *)"a/../a"));

    // Looks like "." or ".." but is not
    assert(qubes_pure_validate_file_name((const uint8_t *)".a"));
    assert(qubes_pure_validate_file_name((const uint8_t *)"..a"));

    // Charset validation checks
    for (unsigned int i = 0; i < 256; ++i) {
        // These bytes are forbidden even if Unicode filtering is off.
        bool always_forbidden = i == '/' || i == '.' || i == 0;
        // NUL is not a valid continuation byte, so if Unicode filtering
        // is on, all non-ASCII bytes are forbidden.
        bool bad_unicode = i < 0x20 || i > 0x7E;
        unsigned char buf[2] = { i, 0 };
        assert(qubes_pure_validate_file_name_v2(buf, QUBES_PURE_ALLOW_UNSAFE_CHARACTERS) ==
               (always_forbidden ? -EILSEQ : 0));
        assert(qubes_pure_validate_file_name_v2(buf, 0) ==
               (always_forbidden || bad_unicode ? -EILSEQ : 0));
    }

    const struct symlink_test checks[] = {
#define TEST(path_, target_, flags_, allowed_) \
        { .path = (path_)                      \
        , .target = (target_)                  \
        , .file = __FILE__                     \
        , .line = __LINE__                     \
        , .flags = (flags_)                    \
        , .allowed = (allowed_)                \
        }
        // Symbolic links
        // Top level cannot be symlink
        TEST("a", "b", 0, false),
        TEST("a/b", "../a", 0, false),
        TEST("a", "b", 0, false),
        // Symbolic links cannot escape
        TEST("a/b", "../a", 0, false),
        TEST("a/b", "../a", 0, false),
        TEST("a/b", "../a/b/c", 0, false),
        TEST("a/b", "../a/b/c", 0, false),
        TEST("a/b/c", "../../a", 0, false),
        TEST("a/b/c", "../../a", 0, false),
        TEST("a/b", "a", 0, true),
        TEST("a/b/c", "../a", 0, true),
        // Absolute symlinks are rejected
        TEST("a/b/c", "/a", 0, false),
        TEST("a/b/c", "/a", 0, false),
        // Symlinks may end in "..".
        TEST("a/b/c", "..", 0, true),
        // Symlinks may end in "/".
        TEST("a/b/c", "a/", 0, true),
        // Invalid paths are rejected...
        TEST("..", "a/", 0, false),
        // ...even with QUBES_PURE_ALLOW_UNSAFE_SYMLINKS.
        TEST("..", "a/", QUBES_PURE_ALLOW_UNSAFE_SYMLINKS, false),
        // but QUBES_PURE_ALLOW_UNSAFE_SYMLINKS allows bad symlinks
        TEST("a", "/home/user/.bashrc", QUBES_PURE_ALLOW_UNSAFE_SYMLINKS, true),
        // that are otherwise rejected
        TEST("a", "/home/user/.bashrc", 0, false),
        // QUBES_PURE_ALLOW_NON_CANONICAL_PATHS allows non-canonical symlinks...
        TEST("a/b", "b//c", QUBES_PURE_ALLOW_NON_CANONICAL_PATHS, true),
        // ...and non-canonical paths.
        TEST("a//b", "b//c", QUBES_PURE_ALLOW_NON_CANONICAL_PATHS, true),
        // Symlinks may end in "/"...
        TEST("a/b/c", "a/", QUBES_PURE_ALLOW_TRAILING_SLASH, true),
        // ...even without QUBES_PURE_ALLOW_TRAILING_SLASH.
        TEST("a/b/c", "a/", 0, true),
        // but the path cannot...
        TEST("a/b/c/", "a/", 0, false),
        // ...unless QUBES_PURE_ALLOW_TRAILING_SLASH is passed.
        TEST("a/b/c/", "a/", QUBES_PURE_ALLOW_TRAILING_SLASH, true),
    };
    int failed = 0;
#define SYMLINK_TEST(a) symlink_test(a, sizeof(a)/sizeof(a[0]))
    failed |= SYMLINK_TEST(checks);

    for (int i = 0; i <= QUBES_PURE_ALLOW_NON_CANONICAL_SYMLINKS;
            i += QUBES_PURE_ALLOW_NON_CANONICAL_SYMLINKS) {
        const struct symlink_test canonical_checks[] = {
            // QUBES_PURE_ALLOW_NON_CANONICAL_SYMLINKS allows non-canonical symlinks...
            TEST("a/b", "b//c", i, i != 0),
            TEST("a/b", "b/./c", i, i != 0),
            TEST("a/b", "./c", i, i != 0),
            TEST("a/b", "././c", i, i != 0),
            TEST("a/b", "././", i, i != 0),
            TEST("a/b", "c/./", i, i != 0),
            TEST("b/c", "", i, i != 0),
            TEST("b/c", ".", i, i != 0),
            // ...but not non-canonical paths...
            TEST("a//b", "b", i, false),
            TEST("a/./b", "b", i, false),
            TEST("./b/c", "b", i, false),
            // ...or unsafe symlinks
            TEST("a/b", "..", i, false),
            TEST("a/b", "../b", i, false),
            TEST("a/b", "/c", i, false),
            TEST("b", "c", i, false),
            TEST("b", ".", i, false),
        };
        failed |= SYMLINK_TEST(canonical_checks);
    }
    assert(!failed);

    // Greek letters are safe
    assert(qubes_pure_validate_file_name((uint8_t *)u8"\u03b2.txt"));
    assert(qubes_pure_validate_file_name((uint8_t *)u8"\u03b1.txt"));
    // As are Cyrillic ones
    assert(qubes_pure_validate_file_name((uint8_t *)u8"\u0400.txt"));
    // As are unicode quotation marks
    assert(qubes_pure_validate_file_name((uint8_t *)u8"\u201c"));
    // As are ASCII characters, except DEL and controls
    for (uint32_t i = 0x20; i < 0x7F; ++i)
        character_must_be_allowed(i);
    // And CJK ideographs
    uint32_t cjk_ranges[] = {
        0x03400, 0x04DBF,
        0x04E00, 0x09FFC,
        0x20000, 0x2A6DD,
        0x2A700, 0x2B734,
        0x2B740, 0x2B81D,
        0x2B820, 0x2CEA1,
        0x2CEB0, 0x2EBE0,
        0x30000, 0x3134A,
        0x0,
    };
    for (size_t i = 0; cjk_ranges[i]; i += 2) {
        for (uint32_t v = cjk_ranges[i]; v <= cjk_ranges[i + 1]; ++v) {
            character_must_be_allowed(v);
        }
    }
    // Forbidden ranges
    uint32_t const forbidden[] = {
        // C0 controls and empty string
        0x0, 0x1F,
        // C1 controls
        0x0007F, 0x0009F,
        // Private-use area
        0x0E000, 0x0F8FF,
        // Spaces
        0xA0, 0xA0,
        0x02000, 0x0200A,
        0x0205F, 0x0205F,
        0x0180E, 0x0180E,
        0x01680, 0x01680,
        // Line breaks
        0x202A, 0x202B,
        // Non-characters
        0x0FDD0, 0x0FDEF,
        0x0FFFE, 0x0FFFF,
        0x1FFFE, 0x1FFFF,
        0x2FFFE, 0x2FFFF,
        // Forbidden codepoints
        0x0323B0, 0x10FFFF,
        // Too long
        0x110000, UINT32_MAX - 1,
        0x0,
    };
    for (size_t i = 0; i == 0 || forbidden[i]; i += 2) {
        for (uint32_t v = forbidden[i]; v <= forbidden[i + 1]; ++v) {
            character_must_be_forbidden(v);
        }
    }

    // Flags are too complex to display :(
    assert(!qubes_pure_string_safe_for_display(u8"\U0001f3f3", 0));
    assert(!qubes_pure_string_safe_for_display(u8"\ufe0f", 0));
    assert(!qubes_pure_string_safe_for_display(u8"\u200d", 0));
    assert(!qubes_pure_string_safe_for_display(u8"\u26a0", 0));

    // Emojies are not allowed
    assert(!qubes_pure_string_safe_for_display(u8"\U0001f642", 0));
    // Cuneiform is way too obscure to be worth the risk
    assert(!qubes_pure_string_safe_for_display(u8"\U00012000", 0));
    // Surrogates are forbidden
    for (uint32_t i = 0xD800; i <= 0xDFFF; ++i) {
        uint8_t buf[4] = {
            i >> 12 | 0xE0,
            0x80 | (i >> 6 & 0x3F),
            0x80 | (i & 0x3F),
            0,
        };
        assert(buf[0] == 0xED);
        assert(buf[1] >= 0xA0 && buf[1] <= 0xBF);
        assert(!qubes_pure_string_safe_for_display((char *)buf, 0));
        assert(!qubes_pure_code_point_safe_for_display(i));
    }

    // Invalid codepoints beyond 0x10FFFFF are forbidden
    for (uint32_t i = 0x90; i < 0xC0; ++i) {
        for (uint32_t j = 0x80; j < 0xC0; ++j) {
            for (uint32_t k = 0x80; k < 0xC0; ++k) {
                char buf[5] = { 0xF4, i, j, k, 0 };
                assert(!qubes_pure_string_safe_for_display(buf, 0));
            }
        }
    }

    /* ANSI escape sequence is allowed if colored logs are allowed and color
     * code sequence is valid 3-bit SGR */
    // Colored logs not allowed (default)
    assert(!qubes_pure_string_safe_for_display(u8"\x1B[31mred\x1B[0mreset", 0));
    // Colored logs allowed
    assert(qubes_pure_string_safe_for_display_ext(u8"\x1B[31mred\x1B[0mreset", 0, QUBES_PURE_ALLOW_COLOR));
    assert(qubes_pure_string_safe_for_display_ext(u8"\x1B[31;0000;;;000034;43mblueyellow\x1B[;;;;0000mreset", 0, QUBES_PURE_ALLOW_COLOR));
    // Colored logs allowed, but not 3-bit SGR
    assert(!qubes_pure_string_safe_for_display_ext(u8"\x1B[91;43mbrightredyellow\x1B[36;41mcyanred\x1B[0mreset", 0, QUBES_PURE_ALLOW_COLOR));
    // Colored logs allowed, invalid color code sequence
    assert(!qubes_pure_string_safe_for_display_ext(u8"\x1BHello", 0, QUBES_PURE_ALLOW_COLOR));

    /* Check for code points that cannot be assigned characters */
    for (uint64_t i = 0; i <= UINT32_MAX >> 0; ++i) {
        uint32_t j = (uint32_t)i;
        if (j < 32 || j == 0x7F || !U_IS_UNICODE_CHAR(j)) {
            assert(!qubes_pure_code_point_safe_for_display(j));
        } else {
            assert(j < 0x10FFFFE);
        }
    }
}
