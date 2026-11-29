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

#define TEST_CHECK_EQ(actual, expected, msg)                                   \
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

static int file_exists_in_base(const char *relative_path) {
  const char *base_path = SDL_GetBasePath();
  if (base_path == NULL) {
    return 0;
  }

  char full_path[MAX_PATH_BYTES];
  int written = snprintf(full_path, MAX_PATH_BYTES, "%s%s", base_path,
                         relative_path);
  if (written < 0 || written >= MAX_PATH_BYTES) {
    return 0;
  }

  SDL_PathInfo info;
  if (!SDL_GetPathInfo(full_path, &info)) {
    return 0;
  }
  return info.type == SDL_PATHTYPE_FILE;
}

static void test_init_and_destroy_safety(void) {
  rlgui_FontBank bank;

  TEST_CHECK_EQ(rlgui__font_bank_init(NULL), 0,
                "rlgui__font_bank_init(NULL) must fail");
  rlgui__font_bank_destroy(NULL);

  TEST_CHECK_EQ(rlgui__font_bank_init(&bank), 1,
                "rlgui__font_bank_init(&bank) must succeed");
  TEST_CHECK_EQ(bank.count, 0, "initial font_bank.count must be 0");

  for (int i = 0; i < MAX_FONTS_COUNT; i++) {
    TEST_CHECK(bank.fonts[i].ttf_data == NULL,
               "initialized slot ttf_data must be NULL");
    TEST_CHECK_EQ(bank.fonts[i].ttf_size, 0,
                  "initialized slot ttf_size must be 0");
    TEST_CHECK_EQ(bank.fonts[i].is_dymanic_font, 0,
                  "initialized slot is_dymanic_font must be 0");
  }

  rlgui__font_bank_destroy(&bank);
  rlgui__font_bank_destroy(&bank);
  TEST_CHECK_EQ(bank.count, 0, "count must remain 0 after double destroy");
}

static void test_error_paths_without_assets(void) {
  rlgui_FontBank bank;
  rlgui_FontGlyphLookup lookup;
  uint8_t garbage[8] = {0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88};
  char long_path[MAX_PATH_BYTES + 32];

  TEST_CHECK_EQ(rlgui__font_bank_init(&bank), 1, "init bank for error tests");

  TEST_CHECK_EQ(rlgui__font_bank_load_file(NULL, "assets/FreeSans.ttf", 0),
                0, "load_file(NULL, ...) must fail");
  TEST_CHECK_EQ(rlgui__font_bank_load_file(&bank, NULL, 0), 0,
                "load_file(&bank, NULL, 0) must fail");
  TEST_CHECK_EQ(
      rlgui__font_bank_load_file(&bank, "assets/does_not_exist_123.ttf", 0), 0,
      "missing file must fail");

  memset(long_path, 'a', sizeof(long_path) - 1);
  long_path[sizeof(long_path) - 1] = '\0';
  TEST_CHECK_EQ(rlgui__font_bank_load_file(&bank, long_path, 0), 0,
                "oversized path must fail");

  TEST_CHECK_EQ(rlgui__font_bank_load_static(NULL, garbage, sizeof(garbage), 0),
                0, "load_static(NULL, ...) must fail");
  TEST_CHECK_EQ(rlgui__font_bank_load_static(&bank, NULL, 10, 0), 0,
                "load_static with NULL data must fail");
  TEST_CHECK_EQ(rlgui__font_bank_load_static(&bank, garbage, 0, 0), 0,
                "load_static with zero size must fail");
  TEST_CHECK_EQ(
      rlgui__font_bank_load_static(&bank, garbage, sizeof(garbage), 0), 0,
      "load_static with invalid font bytes must fail");
  TEST_CHECK_EQ(bank.count, 0, "failed loads must not increment bank.count");

  lookup.font_index = 99;
  lookup.glyph_index = 99;
  lookup.found = 99;
  rlgui__font_find_glyph(&bank, 0x0041, &lookup);
  TEST_CHECK_EQ(lookup.font_index, 99,
                "empty bank lookup should not report a valid font");

  rlgui__font_bank_destroy(&bank);
}

static void test_capacity_and_fallback_with_assets(void) {
  const char *viet_rel = "assets/FreeSans.ttf";
  const char *cjk_rel = "assets/unifont.otf";

  if (!file_exists_in_base(viet_rel) || !file_exists_in_base(cjk_rel)) {
    printf("[SKIP] Font asset files not found in executable directory "
           "(%s, %s)\n",
           viet_rel, cjk_rel);
    return;
  }

  // 1. Capacity boundary test (MAX_FONTS_COUNT)
  {
    rlgui_FontBank bank;
    TEST_CHECK_EQ(rlgui__font_bank_init(&bank), 1, "init bank for capacity");

    for (int i = 0; i < MAX_FONTS_COUNT; i++) {
      TEST_CHECK_EQ(rlgui__font_bank_load_file(&bank, viet_rel, 0), 1,
                    "load_file within MAX_FONTS_COUNT must succeed");
    }
    TEST_CHECK_EQ(bank.count, MAX_FONTS_COUNT, "bank must be at capacity");

    TEST_CHECK_EQ(rlgui__font_bank_load_file(&bank, viet_rel, 0), 0,
                  "loading past MAX_FONTS_COUNT must fail");
    TEST_CHECK_EQ(bank.count, MAX_FONTS_COUNT,
                  "count must stay clamped at MAX_FONTS_COUNT");

    rlgui__font_bank_destroy(&bank);
  }

  // 2. Fallback chain test: Primary Viet [0] + CJK [1]
  {
    rlgui_FontBank bank;
    rlgui_FontGlyphLookup lookup;
    const int viet_codepoints[] = {
        0x0041, // 'A'
        0x1EC7, // U+1EC7
        0x1EF1, // U+1EF1
        0x1ED7, // U+1ED7
        0x1EAF, // U+1EAF
        0x1EED  // U+1EED
    };
    const int cjk_codepoints[] = {
        0x6F22, // Han U+6F22
        0x3042, // Hiragana U+3042
        0x30AB, // Katakana U+30AB
        0xD55C  // Hangul U+D55C
    };

    TEST_CHECK_EQ(rlgui__font_bank_init(&bank), 1, "init bank for fallback");
    TEST_CHECK_EQ(rlgui__font_bank_load_file(&bank, viet_rel, 0), 1,
                  "load viet primary font");
    TEST_CHECK_EQ(rlgui__font_bank_load_file(&bank, cjk_rel, 0), 1,
                  "load cjk fallback font");

    TEST_CHECK(bank.fonts[0].ascent > 0, "primary font ascent > 0");
    TEST_CHECK(bank.fonts[0].ascent - bank.fonts[0].descent > 0,
               "primary font vertical range > 0");

    for (int i = 0; i < 6; i++) {
      lookup.font_index = -1;
      lookup.glyph_index = 0;
      lookup.found = 0;
      rlgui__font_find_glyph(&bank, viet_codepoints[i], &lookup);
      TEST_CHECK_EQ(lookup.found, 1, "Vietnamese/ASCII codepoint must be found");
      TEST_CHECK_EQ(lookup.font_index, 0,
                    "Vietnamese/ASCII must resolve to primary font [0]");
      TEST_CHECK(lookup.glyph_index != 0,
                 "Vietnamese/ASCII glyph_index must be non-zero");
    }

    for (int i = 0; i < 4; i++) {
      lookup.font_index = -1;
      lookup.glyph_index = 0;
      lookup.found = 0;
      rlgui__font_find_glyph(&bank, cjk_codepoints[i], &lookup);
      TEST_CHECK_EQ(lookup.found, 1, "CJK codepoint must be found");
      TEST_CHECK_EQ(lookup.font_index, 1,
                    "CJK codepoint must fallback to font [1]");
      TEST_CHECK(lookup.glyph_index != 0,
                 "CJK glyph_index must be non-zero");
    }

    lookup.font_index = -1;
    lookup.glyph_index = 0;
    lookup.found = 1;
    rlgui__font_find_glyph(&bank, 0x1F600, &lookup);
    TEST_CHECK_EQ(lookup.found, 0,
                  "missing emoji must trigger fallback (found == 0)");
    TEST_CHECK(lookup.font_index >= 0 && lookup.font_index < bank.count,
               "fallback font_index must be in valid range");

    rlgui__font_bank_destroy(&bank);
  }
}

int main(void) {
  test_init_and_destroy_safety();
  test_error_paths_without_assets();
  test_capacity_and_fallback_with_assets();

  printf("Milestone 2 unit tests: %d run, %d failed\n", g_tests_run,
         g_tests_failed);
  return (g_tests_failed == 0) ? 0 : 1;
}
