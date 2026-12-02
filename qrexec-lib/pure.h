/*
 * The Qubes OS Project, https://www.qubes-os.org
 *
 * Copyright (C) 2023  Demi Marie Obenour  <demi@invisiblethingslab.com>
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.
 */

#ifndef QUBES_UTIL_PURE_H
#define QUBES_UTIL_PURE_H QUBES_UTIL_PURE_H
#ifdef __cplusplus
extern "C" {
#else
#include <stdbool.h> // for bool
#endif
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#if defined QUBES_EXPORT
# error QUBES_EXPORT already defined
#elif defined _WIN32 || defined __CYGWIN__
# ifdef _MSC_VER
#  define QUBES_EXPORT __declspec(dllexport)
#  define QUBES_IMPORT __declspec(dllimport)
# elif defined __GNUC__
#  define QUBES_EXPORT __attribute__(dllexport)
#  define QUBES_EXPORT __attribute__(dllimport)
# else
#  error unknown C compiler for Windows target
# endif
#elif defined __has_attribute
# if __has_attribute(visibility)
#  define QUBES_EXPORT __attribute__((visibility("default")))
#  define QUBES_IMPORT __attribute__((visibility("default")))
# elif defined __clang__
#  error clang always supports visibility
# endif
#elif defined __GNUC__ && __GNUC__ >= 4
# define QUBES_EXPORT __attribute__((visibility("default")))
# define QUBES_IMPORT __attribute__((visibility("default")))
#endif

#ifndef QUBES_EXPORT
# if (defined __clang__) || (defined __GNUC__ && __GNUC__ >= 4) || defined _MSC_VER
#  error This compiler should support visibility but does not
# endif
# define QUBES_EXPORT /* nothing */
# define QUBES_IMPORT /* nothing */
#endif

#ifdef QUBES_PURE_IMPLEMENTATION
# define QUBES_PURE_PUBLIC QUBES_EXPORT
#else
# define QUBES_PURE_PUBLIC QUBES_IMPORT
#endif

/**
 * A counted buffer used by some functions in this library.
 * Equivalent to Rust's &[T].
 */
struct QubesSlice {
    /// Pointer to the data
    const uint8_t *pointer;
    /// Length of the data
    size_t length;
} __attribute__((__may_alias__));

/** A mutable slice.  Equivalent to Rust's &mut [T]. */
struct QubesMutableSlice {
    /// Pointer to the data
    uint8_t *pointer;
    /// Length of the data
    size_t length;
} __attribute__((__may_alias__));

/**
 * Validate that a string is a valid path and will not result in
 * directory traversal if used as such.  Characters that are unsafe for
 * filenames are also rejected, including invalid UTF-8 sequences and
 * all control characters.  The input must be NUL-terminated.
 *
 * \param[in] untrusted_path The path to be checked.
 * \return \true on success and \false on failure.
 *
 * This is equivalent to passing zero for the flags parameter
 * to qubes_pure_validate_file_name_v2() and checking that
 * the result is zero.
 */
QUBES_PURE_PUBLIC bool
qubes_pure_validate_file_name(const uint8_t *untrusted_path);

/**
 * Validate that a string is a valid path and will not result in
 * directory traversal if used as such.  If flags does not include
 * \ref QUBES_PURE_ALLOW_UNSAFE_CHARACTERS, characters that are unsafe for
 * filenames are also rejected, including invalid UTF-8 sequences and
 * all control characters.  The input must be NUL-terminated.
 *
 * \param[in] untrusted_path The path to be checked.
 * \param flags 0 or QUBES_PURE_ALLOW_UNSAFE_CHARACTERS.
 * \return 0 on success, negative errno value on failure.
 */
QUBES_PURE_PUBLIC int
qubes_pure_validate_file_name_v2(const uint8_t *const untrusted_path,
                                 const uint32_t flags);

/**
 * Validate that `untrusted_name` is a valid symbolic link name
 * and that creating a symbolic link with that name and target
 * `untrusted_target` is also safe.  Characters that are unsafe for
 * filenames are also rejected, including invalid UTF-8
 * sequences and all control characters.  The input must be
 * NUL-terminated.
 *
 * Returns true on success and false on failure.
 *
 * This is equivalent to passing zero for the flags parameter
 * to qubes_pure_validate_symbolic_link_v2() and checking that
 * the result is zero.
 */
QUBES_PURE_PUBLIC bool
qubes_pure_validate_symbolic_link(const uint8_t *untrusted_name,
                                  const uint8_t *untrusted_target);

/**
 * Validate that `untrusted_path` is a valid symbolic link name
 * and that creating a symbolic link with that name and target
 * `untrusted_target` is also safe.  If flags does not include
 * \ref QUBES_PURE_ALLOW_UNSAFE_CHARACTERS, characters that are unsafe for
 * filenames are also rejected, including invalid UTF-8 sequences and
 * all control characters.  The input must be NUL-terminated.
 *
 * \param[in] untrusted_path The path to be checked.
 * \param[in] untrusted_target The proposed target for the symbolic link.
 * \param flags 0 or QUBES_PURE_ALLOW_UNSAFE_CHARACTERS.
 * \return 0 on success, negative errno value on failure.
 */
QUBES_PURE_PUBLIC int
qubes_pure_validate_symbolic_link_v2(const uint8_t *untrusted_path,
                                     const uint8_t *untrusted_target,
                                     uint32_t flags);


/**
 * Validate that `code_point` is safe to display.  To be considered safe to
 * display, a code point must be valid and not be a control character.
 * Additionally, the code point must not be a character that is complex
 * to render and thus significantly increases the attack surface of text
 * rendering libraries such as Fribidi, Harfbuzz, or Pango.  The set of
 * characters that are considered complex to render is implementation
 * dependent and may change in future versions of this library.  Currenty,
 * it includes the following:
 *
 * - Characters that have a character direction property other than
 *   WHITE_SPACE_NEUTRAL, OTHRE_NEUTRAL, EUROPEAN_NUMBER_TERMINATOR,
 *   EUROPEAN_NUMBER_SEPARATOR, COMMON_NUMBER_SEPARATOR, or LEFT_TO_RIGHT.
 *
 * - Characters that are part of scripts that are not recommended for use
 *   in identifiers.  This includes limited-use scripts.
 *
 * - Characters with scripts that are not INHERITED, CYRILLIC, GREEK, LATIN,
 *   BRAILLE, SIMPLIFIED_HAN, TRADITIONAL_HAN, HAN, HAN_WITH_BOPOMOFO, JAMO,
 *   HANGUL, BOPOMOFO, KATAKANA_OR_HIRAGANA, HIRIGANA, KATAKANA, JAPANESE,
 *   KOREAN, or COMMON.
 *
 * This is implemented as an allowlist, not as a blocklist, so unknown code
 * points are considered _unsafe_ for display.
 *
 * @param code_point The code point to check for being safe to display.
 *
 * This API does _not_ require that @p code_point is a valid Unicode code point.
 * Invalid code points are simply considered to be unsafe for display.
 * Therefore, this function has defined behavior for _all_ inputs.
 */
QUBES_PURE_PUBLIC bool
qubes_pure_code_point_safe_for_display(uint32_t code_point);

/**
 * Flags to define sanitization behavior for color code sequences in logging
 * output.
 */
enum QubesColorValidationFlags {
    // Do not allow for colored logging by default.
    QUBES_PURE_COLOR_DEFAULT = 0,
    // Allow valid color code sequences for colored logging.
    QUBES_PURE_ALLOW_COLOR = (1 << 0),
};

/**
 * Wrapper for qubes_pure_string_safe_for_display_ext. A call to
 * qubes_pure_string_safe_for_display passes QUBES_PURE_COLOR_DEFAULT
 * to the flags argument of qubes_pure_string_safe_for_display_ext.
 */
QUBES_PURE_PUBLIC bool
qubes_pure_string_safe_for_display(const char *untrusted_str,
                                   size_t line_length);
/**
 * Validate that `untrusted_str` is safe to display.  To be considered safe to
 * display, a string must be valid UTF-8 and contain no control characters
 * except perhaps newline.  The string must also contain no characters that
 * are considered unsafe for display by qubes_pure_code_point_safe_for_display().
 * If `(flags & QUBES_PURE_ALLOW_COLOR) != 0`, considers strings safe for display
 * that contain ANSI escape sequences in valid color code sequences to allow for
 * colored logging.
 */
QUBES_PURE_PUBLIC bool
qubes_pure_string_safe_for_display_ext(const char *untrusted_str,
                                       size_t line_length,
                                       int flags);

/**
 * Wrapper for qubes_pure_sanitize_string_safe_for_display_ext. A call to
 * qubes_pure_sanitize_string_safe_for_display passes QUBES_PURE_COLOR_DEFAULT
 * to the flags argument of qubes_pure_sanitize_string_safe_for_display_ext.
 */
QUBES_PURE_PUBLIC size_t
qubes_pure_sanitize_string_safe_for_display(const char *untrusted_str,
                                            char *result,
                                            size_t max_line_length);
/**
 * Implements filtering and replaces non-printable/non-safe characters with `_`.
 *
 * @param str Input string (read-only)
 * @param result Buffer to store the sanitized output (must be max_line_length)
 * @param max_line_length Maximum length of the input string to process
 * @param flags If `(flags & QUBES_PURE_ALLOW_COLOR) != 0`, does not sanitize ANSI
 * escape sequences in valid color code sequences to allow for colored logging
 * @return The length of the sanitized string written to result (including null
 * terminator)
 */
QUBES_PURE_PUBLIC size_t
qubes_pure_sanitize_string_safe_for_display_ext(const char *untrusted_str,
                                                char *result,
                                                size_t max_line_length,
                                                int flags);

/** Initialize a QubesSlice from a nul-terminated string. */
static inline struct QubesSlice
qubes_pure_buffer_init_from_nul_terminated_string(const char *str)
{
    if (str == NULL)
        abort();
    return (struct QubesSlice) {
        .pointer = (const uint8_t *)str,
        .length = strlen(str),
    };
}

/** Minimum length of a Qube name */
#define QUBES_PURE_MIN_QUBE_NAME_LEN 1

/** Maximum length of a Qube name */
#define QUBES_PURE_MAX_QUBE_NAME_LEN 31

/**
 * Errors that can occur when validating a qube name.
 */
enum QubeNameValidationError {
    /// Qube name is OK (not an error).
    QUBE_NAME_OK = 0,
    /// Name is empty.
    QUBE_NAME_EMPTY = -1,
    /// Name is more than QUBES_PURE_MAX_QUBE_NAME_LEN bytes.
    QUBE_NAME_TOO_LONG = -2,
    /// Name does not start with an ASCII letter.
    QUBE_NAME_INVALID_FIRST_CHARACTER = -3,
    /// Invalid character in name.
    QUBE_NAME_INVALID_SUBSEQUENT_CHARACTER = -4,
    /// Name is `none`, `default`, `Domain-0`, or ends in `-dm`.
    /// These names are reserved.
    QUBE_NAME_RESERVED = -6,
};

/**
 * Validate that `untrusted_str` is a valid qube name.  A valid qube name
 * must:
 *
 * - Have a length between 1 and 31 bytes (inclusive).
 * - Consist only of characters matching the glob pattern [A-Za-z0-9_.-].
 * - Begin with an uppercase or lowercase ASCII letter.
 * - Not end with the 3 bytes `-dm`, to avoid confusing with device-model
 *   stubdomains.
 * - Not be `none` or `default`, which are reserved for the admin API.
 * - Not be `Domain-0`, which is used by libvirt and libxl to refer to dom0.
 *
 * Returns QUBE_NAME_OK (0) on success and something else on failure.
 */
QUBES_PURE_PUBLIC enum QubeNameValidationError
qubes_pure_is_valid_qube_name(const struct QubesSlice untrusted_str);

/**
 * Parse `untrusted_str` as a non-negative decimal integer.
 *
 * The whole string must consist of one or more ASCII digits (0-9);
 * anything else is rejected.
 * Leading zeros are allowed.
 * The input must be NUL-terminated.
 *
 * This function does not use or modify errno.
 *
 * \param[in] untrusted_str The string to parse.  Must not be NULL.
 * \param[out] out Where to store the result on success.  Must not be NULL.
 *                 Not modified on failure.
 * \return 0 on success, -ERANGE if the value is larger than LLONG_MAX,
 *         or -EINVAL if the string is not a valid non-negative decimal
 *         integer.
 */
QUBES_PURE_PUBLIC int
qubes_pure_parse_nonneg_ll(const char *untrusted_str, long long *out);

/// Flags for pathname validation functions.
enum QubesFilenameValidationFlags {
    /// Disable Unicode charset restrictions and UTF-8 validity checks.
    QUBES_PURE_ALLOW_UNSAFE_CHARACTERS = (1 << 0),
    /// Allow non-canonical symbolic links.  Paths are still checked
    /// to be canonial, as they are assumed to come from a filesystem
    /// traversal, which will always produce canonical paths.
    QUBES_PURE_ALLOW_NON_CANONICAL_SYMLINKS = (1 << 1),
    /// Do not check symbolic links at all.
    QUBES_PURE_ALLOW_UNSAFE_SYMLINKS = (1 << 2),
    /// Allow all paths to be non-canonical, including symlinks.
    QUBES_PURE_ALLOW_NON_CANONICAL_PATHS = (1 << 3),
    /// Allow trailing slash.
    QUBES_PURE_ALLOW_TRAILING_SLASH = (1 << 4),
};

#ifdef __cplusplus
}
#endif
#endif // !defined QUBES_UTIL_PURE_H
