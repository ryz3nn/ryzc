#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define RL_GUI_IMPL
#include "rl/rl_gui.h"

static int g_tests_run = 0;
static int g_tests_failed = 0;

#define TEST_CHECK(cond, msg)                                                  \
  do {                                                                         \
    g_tests_run += 1;                                                          \
    if (!(cond)) {                                                             \
      g_tests_failed += 1;                                                     \
      fprintf(stderr, "[FAIL] %s:%d: %s\n", __FILE__, __LINE__, (msg));        \
    }                                                                          \
  } while (0)

#define TEST_CHECK_EQ_I(actual, expected, msg)                                 \
  do {                                                                         \
    int actual_val = (int)(actual);                                            \
    int expected_val = (int)(expected);                                        \
    g_tests_run += 1;                                                          \
    if (actual_val != expected_val) {                                          \
      g_tests_failed += 1;                                                     \
      fprintf(stderr, "[FAIL] %s:%d: %s (expected %d, got %d)\n", __FILE__,    \
              __LINE__, (msg), expected_val, actual_val);                      \
    }                                                                          \
  } while (0)

#define TEST_CHECK_EQ_U32(actual, expected, msg)                               \
  do {                                                                         \
    uint32_t actual_val = (uint32_t)(actual);                                  \
    uint32_t expected_val = (uint32_t)(expected);                              \
    g_tests_run += 1;                                                          \
    if (actual_val != expected_val) {                                          \
      g_tests_failed += 1;                                                     \
      fprintf(stderr, "[FAIL] %s:%d: %s (expected U+%04lX, got U+%04lX)\n",   \
              __FILE__, __LINE__, (msg), (unsigned long)expected_val,          \
              (unsigned long)actual_val);                                      \
    }                                                                          \
  } while (0)

static void test_utf8_mixed_viet_cjk(void) {
  // "Xin chào Việt Nam 漢字 ひらがな 한글 😀"
  const char *sample =
      "Xin ch\xC3\xA0o Vi\xE1\xBB\x87t Nam "
      "\xE6\xBC\xA2\xE5\xAD\x97 "
      "\xE3\x81\xB2\xE3\x82\x89\xE3\x81\x8C\xE3\x81\xAA "
      "\xED\x95\x9C\xEA\xB8\x80 "
      "\xF0\x9F\x98\x80";
  const uint32_t expected[] = {
      0x0058U, 0x0069U, 0x006EU, 0x0020U,          // "Xin "
      0x0063U, 0x0068U, 0x00E0U, 0x006FU, 0x0020U, // "chào "
      0x0056U, 0x0069U, 0x1EC7U, 0x0074U, 0x0020U, // "Việt "
      0x004EU, 0x0061U, 0x006DU, 0x0020U,          // "Nam "
      0x6F22U, 0x5B57U, 0x0020U,                   // "漢字 "
      0x3072U, 0x3089U, 0x304CU, 0x306AU, 0x0020U, // "ひらがな "
      0xD55CU, 0xAE00U, 0x0020U,                   // "한글 "
      0x1F600U                                     // "😀"
  };
  const int expected_count = (int)(sizeof(expected) / sizeof(expected[0]));

  // Bounded decoder
  {
    const char *p = sample;
    const char *end = sample + strlen(sample);
    int idx = 0;

    while (p < end) {
      uint32_t cp = rlgui__utf8_decoder_next(&p, end);
      TEST_CHECK(idx < expected_count, "decoded count within expected");
      if (idx < expected_count) {
        TEST_CHECK_EQ_U32(cp, expected[idx], "bounded mixed codepoint");
      }
      idx += 1;
    }
    TEST_CHECK_EQ_I(idx, expected_count, "bounded total decoded count");
    TEST_CHECK(p == end, "bounded cursor must reach exact end");
  }

  // C-string decoder
  {
    const char *p = sample;
    int idx = 0;

    while (*p != '\0') {
      uint32_t cp = rlgui__utf8_decoder_next_cstr(&p);
      TEST_CHECK(idx < expected_count, "cstr decoded count within expected");
      if (idx < expected_count) {
        TEST_CHECK_EQ_U32(cp, expected[idx], "cstr mixed codepoint");
      }
      idx += 1;
    }
    TEST_CHECK_EQ_I(idx, expected_count, "cstr total decoded count");
    TEST_CHECK_EQ_U32(rlgui__utf8_decoder_next_cstr(&p), 0U,
                      "cstr at NUL must return 0");
  }
}

static void test_utf8_viet_diacritics_and_boundaries(void) {
  // 2-byte & 3-byte Vietnamese NFC: à ă ê ô ơ ư đ + ệ ậ ự ử ỗ ắ
  const char *viet =
      "\xC3\xA0\xC4\x83\xC3\xAA\xC3\xB4\xC6\xA1\xC6\xB0\xC4\x91"
      "\xE1\xBB\x87\xE1\xBA\xAD\xE1\xBB\xB1\xE1\xBB\xAD\xE1\xBB\x97\xE1\xBA\xAF";
  const uint32_t expected_viet[] = {
      0x00E0U, 0x0103U, 0x00EAU, 0x00F4U, 0x01A1U, 0x01B0U, 0x0111U,
      0x1EC7U, 0x1EADU, 0x1EF1U, 0x1EEDU, 0x1ED7U, 0x1EAFU};
  const int count = (int)(sizeof(expected_viet) / sizeof(expected_viet[0]));
  const char *p = viet;
  const char *end = viet + strlen(viet);

  for (int i = 0; i < count; i++) {
    uint32_t cp = rlgui__utf8_decoder_next(&p, end);
    TEST_CHECK_EQ_U32(cp, expected_viet[i], "Vietnamese NFC codepoint");
  }
  TEST_CHECK(p == end, "Vietnamese NFC cursor at end");

  // Exact UTF-8 codepoint boundaries + embedded NUL in bounded slice
  const char bounds[] = {
      '\x00',                         // U+0000 (embedded NUL)
      '\x7F',                         // U+007F (max 1-byte)
      '\xC2', '\x80',                 // U+0080 (min 2-byte)
      '\xDF', '\xBF',                 // U+07FF (max 2-byte)
      '\xE0', '\xA0', '\x80',         // U+0800 (min 3-byte)
      '\xED', '\x9F', '\xBF',         // U+D7FF (before surrogates)
      '\xEE', '\x80', '\x80',         // U+E000 (after surrogates)
      '\xEF', '\xBF', '\xBF',         // U+FFFF (max 3-byte)
      '\xF0', '\x90', '\x80', '\x80', // U+10000 (min 4-byte)
      '\xF4', '\x8F', '\xBF', '\xBF'  // U+10FFFF (max Unicode)
  };
  const uint32_t expected_bounds[] = {0x0000U, 0x007FU, 0x0080U,  0x07FFU,
                                      0x0800U, 0xD7FFU, 0xE000U,  0xFFFFU,
                                      0x10000U, 0x10FFFFU};
  const int b_count =
      (int)(sizeof(expected_bounds) / sizeof(expected_bounds[0]));

  p = bounds;
  end = bounds + sizeof(bounds);
  for (int i = 0; i < b_count; i++) {
    uint32_t cp = rlgui__utf8_decoder_next(&p, end);
    TEST_CHECK_EQ_U32(cp, expected_bounds[i], "UTF-8 range boundary codepoint");
  }
  TEST_CHECK(p == end, "boundary cursor reaches exact end");
}

static void test_utf8_malformed_and_null_safety(void) {
  // 1. NULL / empty guards
  {
    const char *empty = "";
    const char *null_cur = NULL;
    TEST_CHECK_EQ_U32(rlgui__utf8_decoder_next(NULL, empty), UTF8_REPLACEMENT,
                      "next(NULL, end) must not crash");
    TEST_CHECK_EQ_U32(rlgui__utf8_decoder_next(&null_cur, empty),
                      UTF8_REPLACEMENT, "next(&NULL, end) must not crash");
    TEST_CHECK_EQ_U32(rlgui__utf8_decoder_next(&empty, NULL), UTF8_REPLACEMENT,
                      "next(&p, NULL) must not crash");
    TEST_CHECK_EQ_U32(rlgui__utf8_decoder_next(&empty, empty), UTF8_REPLACEMENT,
                      "next at cursor == end returns replacement");
    TEST_CHECK_EQ_U32(rlgui__utf8_decoder_next_cstr(NULL), 0U,
                      "next_cstr(NULL) must return 0");
    TEST_CHECK_EQ_U32(rlgui__utf8_decoder_next_cstr(&null_cur), 0U,
                      "next_cstr(&NULL) must return 0");
    TEST_CHECK_EQ_U32(rlgui__utf8_decoder_next_cstr(&empty), 0U,
                      "next_cstr(\"\") must return 0");
  }

  // 2. Lone continuation & invalid lead bytes followed by valid ASCII
  {
    const char buf[] = {'\x80', '\xBF', '\xC0', '\xC1', '\xF5', '\xFF', 'A'};
    const char *p = buf;
    const char *end = buf + sizeof(buf);
    for (int i = 0; i < 6; i++) {
      TEST_CHECK_EQ_U32(rlgui__utf8_decoder_next(&p, end), UTF8_REPLACEMENT,
                        "invalid lead/lone cont yields replacement");
    }
    TEST_CHECK_EQ_U32(rlgui__utf8_decoder_next(&p, end), (uint32_t)'A',
                      "ASCII after invalid bytes must remain intact");
    TEST_CHECK(p == end, "cursor at end after recovery");
  }

  // 3. Truncated sequences at slice end (both bounded and cstr)
  {
    const char trunc2[] = "\xC3";
    const char trunc3[] = "\xE1\xBB";
    const char trunc4[] = "\xF0\x9F\x98";

    const char *p = trunc2;
    TEST_CHECK_EQ_U32(rlgui__utf8_decoder_next(&p, trunc2 + 1),
                      UTF8_REPLACEMENT, "bounded truncated 2-byte");
    TEST_CHECK(p == trunc2 + 1, "truncated 2-byte advances 1");

    p = trunc3;
    TEST_CHECK_EQ_U32(rlgui__utf8_decoder_next(&p, trunc3 + 2),
                      UTF8_REPLACEMENT, "bounded truncated 3-byte step 1");
    TEST_CHECK_EQ_U32(rlgui__utf8_decoder_next(&p, trunc3 + 2),
                      UTF8_REPLACEMENT, "bounded truncated 3-byte step 2");
    TEST_CHECK(p == trunc3 + 2, "truncated 3-byte reaches end");

    p = trunc4;
    for (int i = 0; i < 3; i++) {
      TEST_CHECK_EQ_U32(rlgui__utf8_decoder_next_cstr(&p), UTF8_REPLACEMENT,
                        "cstr truncated 4-byte");
    }
    TEST_CHECK(*p == '\0', "cstr truncated 4-byte stops at NUL");
  }

  // 4. Truncated sequence interrupted by ASCII (must NOT swallow 'Z')
  {
    const char interrupted[] = "\xE1\xBBZ";
    const char *p = interrupted;
    const char *end = interrupted + 3;
    TEST_CHECK_EQ_U32(rlgui__utf8_decoder_next(&p, end), UTF8_REPLACEMENT,
                      "interrupted 3-byte lead");
    TEST_CHECK_EQ_U32(rlgui__utf8_decoder_next(&p, end), UTF8_REPLACEMENT,
                      "interrupted 3-byte cont");
    TEST_CHECK_EQ_U32(rlgui__utf8_decoder_next(&p, end), (uint32_t)'Z',
                      "following ASCII 'Z' preserved");
  }

  // 5. Overlong encodings, UTF-16 surrogates, and > U+10FFFF
  {
    const char bad_seqs[] = {
        '\xC0', '\xAF',                 // Overlong 2-byte '/'
        '\xE0', '\x80', '\xAF',         // Overlong 3-byte '/'
        '\xF0', '\x80', '\x80', '\xAF', // Overlong 4-byte '/'
        '\xED', '\xA0', '\x80',         // Surrogate U+D800
        '\xED', '\xBF', '\xBF',         // Surrogate U+DFFF
        '\xF4', '\x90', '\x80', '\x80'  // Above max U+110000
    };
    const char *p = bad_seqs;
    const char *end = bad_seqs + sizeof(bad_seqs);
    int steps = 0;
    while (p < end) {
      TEST_CHECK_EQ_U32(rlgui__utf8_decoder_next(&p, end), UTF8_REPLACEMENT,
                        "overlong/surrogate/out-of-range yields replacement");
      steps += 1;
    }
    TEST_CHECK_EQ_I(steps, (int)sizeof(bad_seqs),
                    "malformed bytes advance 1 byte per invalid lead");
  }
}

static void test_utf8_prev_offset(void) {
  // "a" (1) + "ệ" (3) + "漢" (3) + "😀" (4) = 11 bytes
  const char *s = "a\xE1\xBB\x87\xE6\xBC\xA2\xF0\x9F\x98\x80";

  TEST_CHECK_EQ_I(rlgui__utf8_decoder_prev_offset(NULL, 5), 0,
                  "prev_offset(NULL) returns 0");
  TEST_CHECK_EQ_I(rlgui__utf8_decoder_prev_offset(s, 0), 0,
                  "prev_offset at 0 returns 0");
  TEST_CHECK_EQ_I(rlgui__utf8_decoder_prev_offset(s, -3), 0,
                  "prev_offset negative returns 0");

  int off = (int)strlen(s);
  TEST_CHECK_EQ_I(off, 11, "sample byte length is 11");

  off = rlgui__utf8_decoder_prev_offset(s, off);
  TEST_CHECK_EQ_I(off, 7, "step back over 4-byte emoji");

  off = rlgui__utf8_decoder_prev_offset(s, off);
  TEST_CHECK_EQ_I(off, 4, "step back over 3-byte Han");

  off = rlgui__utf8_decoder_prev_offset(s, off);
  TEST_CHECK_EQ_I(off, 1, "step back over 3-byte Viet");

  off = rlgui__utf8_decoder_prev_offset(s, off);
  TEST_CHECK_EQ_I(off, 0, "step back over 1-byte ASCII");

  // Long run of invalid continuation bytes must still be bounded (max 3 steps)
  const char bad_cont[] = {'A', '\x80', '\x80', '\x80', '\x80', '\x80'};
  TEST_CHECK_EQ_I(rlgui__utf8_decoder_prev_offset(bad_cont, 6), 2,
                  "prev_offset steps back at most 4 bytes");
}

int main(void) {
  test_utf8_mixed_viet_cjk();
  test_utf8_viet_diacritics_and_boundaries();
  test_utf8_malformed_and_null_safety();
  test_utf8_prev_offset();

  printf("Milestone 3 (font_m3) unit tests: %d run, %d failed\n", g_tests_run,
         g_tests_failed);
  return (g_tests_failed == 0) ? 0 : 1;
}
