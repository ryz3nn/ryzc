#ifndef INCLUDE_RL_GUI_H
#define INCLUDE_RL_GUI_H

/// Vendoring
#include <SDL3/SDL.h>
#include <GLES2/gl2.h>
#include "stb_truetype.h"

/// Header
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

/// Define
#define MAX_COMMANDS 1024
#define MAX_QUADS 2048 // Max: 16384
#define MAX_VERTICES (MAX_QUADS * 4)
#define MAX_INDICES (MAX_QUADS * 6)
  // Text rendering
#define ATLAS_SIZE 1024
#define MAX_FONTS_COUNT 4
#define MAX_PATH_BYTES 1024
#define UTF8_REPLACEMENT 0xFFFD

///  Declaration
typedef enum {
  RLGUI_STATUS_OK = 0,
  RLGUI_STATUS_ERR = 1,
} rlgui_Status;

// Font
typedef struct {
  uint8_t* ttf_data;  
  size_t ttf_size;
  int is_dymanic_font;
  stbtt_fontinfo font_info; 
  int ascent;
  int descent;
  int line_gap;
} rlgui_FontSlot;

typedef struct {
  rlgui_FontSlot fonts[MAX_FONTS_COUNT];
  int count;
} rlgui_FontBank;

typedef struct {
  int font_index;
  int glyph_index;
  int found;
} rlgui_FontGlyphLookup;


// Context
typedef struct {
  float x, y;
} rlgui_Vec2;

typedef struct {
  float x, y, w, h;
} rlgui_Rect;

typedef struct {
  uint8_t r, g, b, a;
} rlgui_Color;

typedef struct {
  float x, y;
  float u, v;
  uint8_t r, g, b, a;
} rlgui_Vertex;

typedef enum {
  RLGUI_COMMAND_RECT = 1,
} rlgui_CommandType;

typedef struct {
  rlgui_CommandType type;
  // Data required to draw
  rlgui_Rect rect;
  rlgui_Color color;
} rlgui_Command;

typedef struct {
  int screen_w;
  int screen_h;

  rlgui_Command commands[MAX_COMMANDS];
  int command_count;
} rlgui_Context;

// Device
typedef struct {
  SDL_Window *window;
  SDL_GLContext context;

  GLuint program;
  GLuint vbo;
  GLuint ebo;
  rlgui_Vertex vertices_array[MAX_VERTICES];
  int vertex_count;
  GLuint atlas_tex;
  rlgui_FontBank font_bank;

  GLint loc_projection;
  GLint loc_position;
  GLint loc_uv;
  GLint loc_color;
  GLint loc_atlas;
} rlgui_DeviceData;

// Public API
int rlgui_init(rlgui_DeviceData *dd, const char *title, int width, int height);
void rlgui_render(rlgui_DeviceData *dd, rlgui_Context *ctx);
void rlgui_destroy(rlgui_DeviceData *dd);

void rlgui_begin(rlgui_Context *ctx, int width, int height);
rlgui_Rect rlgui_rect(float x, float y, float w, float h);
rlgui_Color rlgui_color(uint8_t r, uint8_t g,uint8_t b,uint8_t a);
void rlgui_draw_rect(rlgui_Context *ctx, rlgui_Rect rect, rlgui_Color color);

#endif // INCLUDE_RL_GUI_H

///  Implementaion
#ifdef RL_GUI_IMPL
#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"
// Helper
static GLuint rlgui__load_shader(GLenum type, const char *src);
static rlgui_Command *rlgui__ctx_push_cmd(rlgui_Context *ctx, rlgui_CommandType type);
static void rlgui__draw_flush_batch(rlgui_DeviceData *dd);
static int rlgui__font_bank_init(rlgui_FontBank *font_bank);
static void rlgui__font_bank_destroy(rlgui_FontBank *font_bank);
static int rlgui__font_bank_load_file(rlgui_FontBank *font_bank, const char *path, int collection_index);
static int rlgui__font_bank_load_static(rlgui_FontBank *font_bank, uint8_t *data_ptr, int data_size, int collection_index);
static void rlgui__font_find_exact_glyph(rlgui_FontBank *font_bank, int codepoint, int *ok, int* font_index, int *glyph_index);
static void rlgui__font_find_glyph(rlgui_FontBank *font_bank, int codepoint, rlgui_FontGlyphLookup *glyph);
static int rlgui__utf8_is_cont_byte(uint8_t byte);
static uint32_t rlgui__utf8_decoder_next(const char **cursor, const char *end);
static uint32_t rlgui__utf8_decoder_next_cstr(const char **cursor);
static int rlgui__utf8_decoder_prev_offset(const char *buffer, int offset);


static GLuint rlgui__load_shader(GLenum type, const char *src) {
  GLint compiled;
  GLuint shader = glCreateShader(type);
  if (shader == 0) {
    fprintf(stderr, "Load shader failed\n");
    return 0;
  }

  glShaderSource(shader, 1, &src, NULL);
  glCompileShader(shader);
  glGetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
  if (!compiled) {
    char log[512];
    glGetShaderInfoLog(shader, sizeof(log), NULL, log);
    fprintf(stderr, "Compile shader failed: %s\n", log);
    glDeleteShader(shader);
    return 0;
  }
  return shader;
}


static void rlgui__draw_flush_batch(rlgui_DeviceData *dd) {
  if (dd->vertex_count == 0 ) {
    return;
  }
  glBufferData(GL_ARRAY_BUFFER, (dd->vertex_count) * sizeof(rlgui_Vertex), dd->vertices_array, GL_STREAM_DRAW);
  int quad = (dd->vertex_count) / 4;
  glDrawElements(GL_TRIANGLES, quad * 6, GL_UNSIGNED_SHORT, 0);
  dd->vertex_count = 0;
}

static int rlgui__font_bank_init(rlgui_FontBank *font_bank) {
  if (font_bank == NULL) {
    return 0;
  }

  font_bank->count = 0;
  for (int i = 0; i < MAX_FONTS_COUNT; i++) {
    rlgui_FontSlot *slot = &font_bank->fonts[i];
    slot->ttf_data = NULL;
    slot->ttf_size = 0;
    slot->is_dymanic_font = 0;
    slot->ascent = 0;
    slot->descent = 0;
    slot->line_gap = 0;
  }
  return 1;
}

static void rlgui__font_bank_destroy(rlgui_FontBank *font_bank) {
  if (font_bank == NULL) return;
   
  for (int i = 0; i < MAX_FONTS_COUNT; i++) {
    rlgui_FontSlot *slot = &font_bank->fonts[i];
    if (slot->is_dymanic_font != 0 && slot->ttf_data != NULL) {
      SDL_free(slot->ttf_data);
    }
    slot->ttf_data = NULL;
    slot->ttf_size = 0;
    slot->is_dymanic_font = 0;
    slot->ascent = 0;
    slot->descent = 0;
    slot->line_gap = 0;
  }
  font_bank->count = 0;
}

static int rlgui__font_bank_load_file(rlgui_FontBank *font_bank, const char *relative_path, int collection_index) {
  if (font_bank == NULL || relative_path == NULL) {
    fprintf(stderr, "Font bank or Path is NULL\n");
    return 0;
  }
  if (font_bank->count >= MAX_FONTS_COUNT) {
    fprintf(stderr, "Font bank is full\n");
    return 0;
  }
  const char *base_path = SDL_GetBasePath();
  if (base_path == NULL) {
    fprintf(stderr, "Base path not found\n");
    return 0;
  }
  char full_path[MAX_PATH_BYTES];
  int written = snprintf(full_path, MAX_PATH_BYTES, "%s%s", base_path, relative_path);
  if (written < 0 || written > MAX_PATH_BYTES - 1) {
    fprintf(stderr, "File path is too long or wrong format\n");
    return 0;
  }
  size_t file_size = 0; 
  uint8_t *raw_data = SDL_LoadFile(full_path, &file_size);
  if (raw_data == NULL) {
    fprintf(stderr, "SDL_LoadFile failed: %s\n", SDL_GetError());
    return 0;
  }
  if (file_size == 0) {
    SDL_free(raw_data);
    fprintf(stderr, "Font file is empty: %s\n", full_path);
    return 0;
  }
  rlgui_FontSlot *slot = &font_bank->fonts[font_bank->count];
  int offset = stbtt_GetFontOffsetForIndex(raw_data, collection_index);
  if (offset < 0 ) {
    SDL_free(raw_data);
    fprintf(stderr, "Invalid offset\n");
    return 0;
  }
  int init_ok = stbtt_InitFont(&slot->font_info, raw_data, offset);
  if (init_ok == 0) {
    SDL_free(raw_data);
    fprintf(stderr, "stbtt_InitFont failed\n");
    return 0;
  }
  slot->ttf_data = raw_data;
  slot->ttf_size = file_size;
  slot->is_dymanic_font = 1;
  stbtt_GetFontVMetrics(&slot->font_info, &slot->ascent, &slot->descent, &slot->line_gap);

  font_bank->count += 1;
  return 1;
}

static int rlgui__font_bank_load_static(rlgui_FontBank *font_bank, uint8_t *data_ptr, int data_size, int collection_index) {
  if (font_bank == NULL || data_ptr == NULL) {
    fprintf(stderr, "Font bank or data pointer is NULL\n");
    return 0;
  }
  if (data_size <= 0) {
    fprintf(stderr, "data size must greater than 0\n");
    return 0;
  }
  if (font_bank->count >= MAX_FONTS_COUNT) {
    fprintf(stderr, "Font bank is full\n");
    return 0;
  }
  rlgui_FontSlot *slot = &font_bank->fonts[font_bank->count];
  int offset = stbtt_GetFontOffsetForIndex(data_ptr, collection_index);
  if (offset < 0 ) {
    fprintf(stderr, "Invalid offset\n");
    return 0;
  }
  int init_ok = stbtt_InitFont(&slot->font_info, data_ptr, offset);
  if (init_ok == 0) {
    fprintf(stderr, "stbtt_InitFont failed\n");
    return 0;
  }
  slot->ttf_data = data_ptr;
  slot->ttf_size = data_size;
  slot->is_dymanic_font = 0;
  stbtt_GetFontVMetrics(&slot->font_info, &slot->ascent, &slot->descent, &slot->line_gap);

  font_bank->count += 1;
  return 1;
}

static void rlgui__font_find_exact_glyph(rlgui_FontBank *font_bank, int codepoint, int *ok, int* font_index, int *glyph_index) {
  for (int i = 0; i < font_bank->count; i++) {
    rlgui_FontSlot *slot = &font_bank->fonts[i];
    int g = stbtt_FindGlyphIndex(&slot->font_info, codepoint);
    if (g != 0) {
      *ok = 1;
      *font_index = i;
      *glyph_index = g;
      return;
    }
  }
  *ok = 0;
  *font_index = -1;
  *glyph_index = 0;
  return;
}

static void rlgui__font_find_glyph(rlgui_FontBank *font_bank, int codepoint, rlgui_FontGlyphLookup *glyph) {
  int ok = 0;
  int f_idx = 0;
  int g_idx = 0;
  if (font_bank == NULL || font_bank->count <= 0) {
    fprintf(stderr, "Font bank is not available\n");
    return;
  }

  rlgui__font_find_exact_glyph(font_bank, codepoint, &ok, &f_idx, &g_idx);
  if (ok != 0) {
    glyph->found = 1;
    glyph->font_index = f_idx;
    glyph->glyph_index = g_idx;
    return;
  }

  rlgui__font_find_exact_glyph(font_bank, 0xFFFD, &ok, &f_idx, &g_idx);
  if (ok != 0) {
    glyph->found = 0;
    glyph->font_index = f_idx;
    glyph->glyph_index = g_idx;
    return;
  }

  rlgui__font_find_exact_glyph(font_bank, 0x003F, &ok, &f_idx, &g_idx);
  if (ok != 0) {
    glyph->found = 0;
    glyph->font_index = f_idx;
    glyph->glyph_index = g_idx;
    return;
  }

  glyph->found = 0;
  glyph->font_index = 0;
  glyph->glyph_index = 0;
  return;
}

static int rlgui__utf8_is_cont_byte(uint8_t byte) {
  if ((byte & 0xC0) == 0x80) {
    return 1;
  }
  return 0;
}

static uint32_t rlgui__utf8_decoder_next(const char **cursor, const char *end) {
  if (cursor == NULL || *cursor == NULL || end == NULL || *cursor >= end) {
    return UTF8_REPLACEMENT;
  }
  const uint8_t *p = (const uint8_t*)(*cursor);
  int remain = (int)(end - *cursor);
  uint8_t b[4];
  b[0] = p[0];

  // Case 1: 1 byte ASCII (0xxxxxxx)
  if (b[0] < 0x80) {
    *cursor += 1;
    return (uint32_t)b[0];
  }

  // Case 2: 2 bytes (110xxxxx 10xxxxxx)
  if (b[0] >= 0xC2 && b[0] <= 0xDF) {
    if (remain < 2) {
      *cursor += 1;
      return (uint32_t)UTF8_REPLACEMENT;
    }

    b[1] = p[1];
    if (rlgui__utf8_is_cont_byte(b[1]) == 0) {
      *cursor += 1;
      return (uint32_t)UTF8_REPLACEMENT;
    }

    uint32_t cp = (uint32_t)((b[0] & 0x1F) << 6) | (uint32_t)(b[1] & 0x3F);
    *cursor += 2;
    return cp;
  }

  // Case 3: 3 bytes (1110xxxx 10xxxxxx 10xxxxxx)
  if (b[0] >= 0xE0 && b[0] <= 0xEF) {
    if (remain < 3) {
      *cursor += 1;
      return (uint32_t)UTF8_REPLACEMENT;
    }
    b[1] = p[1];
    b[2] = p[2];
    if (rlgui__utf8_is_cont_byte(b[1]) == 0 || rlgui__utf8_is_cont_byte(b[2]) == 0) {
      *cursor += 1;
      return (uint32_t)UTF8_REPLACEMENT;
    }

    uint32_t cp = (uint32_t)((b[0] & 0x0F) << 12) 
                  | (uint32_t)((b[1] & 0x3F) << 6) 
                  | (uint32_t)(b[2] & 0x3F);
    if (cp < 0x0800 || (cp >= 0xD800 && cp <= 0xDFFF)) {
      *cursor += 1;
      return (uint32_t)UTF8_REPLACEMENT;
    }

    *cursor += 3;
    return cp;

  }

  // Case 4: 4 bytes (11110xxx 10xxxxxx 10xxxxxx 10xxxxxx)
  if (b[0] >= 0xF0 && b[0] <= 0xF4) {
    if (remain < 4) {
      *cursor += 1;
      return (uint32_t)UTF8_REPLACEMENT;
    }

    b[1] = p[1];
    b[2] = p[2];
    b[3] = p[3];
    if (rlgui__utf8_is_cont_byte(b[1]) == 0 
        || rlgui__utf8_is_cont_byte(b[2])  == 0
        || rlgui__utf8_is_cont_byte(b[3]) == 0) {
      *cursor += 1;
      return (uint32_t)UTF8_REPLACEMENT;
    }
  uint32_t cp = (((uint32_t)(b[0] & 0x07)) << 18)
           | (((uint32_t)(b[1] & 0x3F)) << 12)
           | (((uint32_t)(b[2] & 0x3F)) << 6)
           |  ((uint32_t)(b[3] & 0x3F));
  if (cp < 0x10000 || cp > 0x10FFFF) {
      *cursor += 1;
      return (uint32_t)UTF8_REPLACEMENT;
  }

  *cursor += 4;
  return cp;
  }

  *cursor += 1;
  return UTF8_REPLACEMENT;
}

static uint32_t rlgui__utf8_decoder_next_cstr(const char **cursor) {
  if (cursor == NULL || *cursor == NULL || **cursor == '\0') {
    return 0;
  }
  const uint8_t *p = (const uint8_t*)(*cursor);
  int probe_len = 0;
  while (probe_len < 4 && p[probe_len] != 0) {
    probe_len += 1;
  }

  return rlgui__utf8_decoder_next(cursor, *cursor + probe_len);
}
  
static int rlgui__utf8_decoder_prev_offset(const char *buffer, int offset) {
  if (buffer == NULL || offset <= 0) {
    return 0;
  }
  const uint8_t *p = (const uint8_t*)buffer;
  int i = offset - 1;
  int step = 0;
  while (i > 0 && step < 3 && rlgui__utf8_is_cont_byte(p[i])) {
    i -= 1;
    step += 1;
  }

  return i;
}


// Backend
int rlgui_init(rlgui_DeviceData *dd, const char *title, int width, int height) {
  SDL_Window *window;
  SDL_GLContext context;
  if (dd == NULL) {
    return RLGUI_STATUS_ERR;
  }
  dd->window = NULL;
  dd->context = NULL;
  dd->program = 0;
  dd->vbo = 0;
  dd->ebo = 0;
  dd->vertex_count = 0;
  dd->atlas_tex = 0;
  rlgui__font_bank_init(&dd->font_bank);

  // Platform init: SDL3
  if (!SDL_Init(SDL_INIT_VIDEO)) {
    fprintf(stderr, "Init SDL failed: %s\n", SDL_GetError());
    return RLGUI_STATUS_ERR;
  }

  SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
  SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);

  window = SDL_CreateWindow(title, width, height, SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE);
  if (!window) {
    fprintf(stderr, "SDL create window failed: %s\n", SDL_GetError());
    return RLGUI_STATUS_ERR;
  }

  context = SDL_GL_CreateContext(window);
  if (!context) {
    fprintf(stderr, "SDL create opengl context failed: %s\n", SDL_GetError());
    return RLGUI_STATUS_ERR;
  }

  SDL_GL_SetSwapInterval(1);
  dd->window = window;
  dd->context = context;

  // Rendering Backend: OpenGL ES 2.0
  GLuint program;
  GLint linked;

  const char *vertex_src = "uniform mat4 u_projection;\n"
                           "attribute vec2 a_position;\n"
                           "attribute vec2 a_uv;\n"
                           "attribute vec4 a_color;\n"
                           "varying vec4 v_color;\n"
                           "varying vec2 v_uv;\n"
                           "void main()\n"
                           "{\n"
                           "gl_Position = u_projection * vec4(a_position.xy, 0.0 , 1.0);\n"
                           "v_color = a_color;\n"
                           "v_uv = a_uv;\n"
                           "}\n";

  const char *fragment_src = "precision mediump float;\n"
                             "uniform sampler2D u_atlas;\n"
                             "varying vec4 v_color;\n"
                             "varying vec2 v_uv;\n"
                             "void main()\n"
                             "{\n"
                             "    float alpha = texture2D(u_atlas, v_uv).a;\n"
                             "    gl_FragColor = vec4(v_color.rgb, v_color.a * alpha);\n"
                             "}\n";

  GLuint vs = rlgui__load_shader(GL_VERTEX_SHADER, vertex_src);
  GLuint fs = rlgui__load_shader(GL_FRAGMENT_SHADER, fragment_src);
  if (!vs || !fs) {
    return RLGUI_STATUS_ERR;
  }

  program = glCreateProgram();
  if (program == 0) {
    fprintf(stderr, "Create program failed:\n");
    return RLGUI_STATUS_ERR;
  }
  glAttachShader(program, vs);
  glAttachShader(program, fs);
  glDeleteShader(vs);
  glDeleteShader(fs);

  glLinkProgram(program);
  glGetProgramiv(program, GL_LINK_STATUS, &linked);
  if (!linked) {
    char log[512];
    glGetProgramInfoLog(program, sizeof(log), NULL, log);
    fprintf(stderr, "Link program failed: %s\n", log);
    glDeleteProgram(program);
    return RLGUI_STATUS_ERR;
  }
  dd->program = program;

  // VBO
  glGenBuffers(1, &dd->vbo);
  glBindBuffer(GL_ARRAY_BUFFER, dd->vbo);

  // Precompute static Index Buffer (EBO)
  GLushort indices[MAX_INDICES];
  for (int i = 0; i < MAX_QUADS; i++) {
    indices[i * 6 + 0] = (GLushort)(i * 4 + 0);
    indices[i * 6 + 1] = (GLushort)(i * 4 + 1);
    indices[i * 6 + 2] = (GLushort)(i * 4 + 2);
    indices[i * 6 + 3] = (GLushort)(i * 4 + 2);
    indices[i * 6 + 4] = (GLushort)(i * 4 + 3);
    indices[i * 6 + 5] = (GLushort)(i * 4 + 0);
  }
  glGenBuffers(1, &dd->ebo);
  glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, dd->ebo);
  glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(indices), indices, GL_STATIC_DRAW);

  // Font atlas texture
    // Prepare atlas pixel array
  size_t atlas_bytes = (size_t)ATLAS_SIZE * (size_t)ATLAS_SIZE;
  uint8_t *atlas_pixels = calloc(atlas_bytes, sizeof(*atlas_pixels));
  if (atlas_pixels == NULL) {
    fprintf(stderr, "Create atlas pixels array failed\n");
    return RLGUI_STATUS_ERR;
  }
  atlas_pixels[0*ATLAS_SIZE + 0] = 255;
  atlas_pixels[0*ATLAS_SIZE + 1] = 255;
  atlas_pixels[1*ATLAS_SIZE + 0] = 255;
  atlas_pixels[1*ATLAS_SIZE + 1] = 255;

    // GLES config
  glGenTextures(1, &dd->atlas_tex);
  glBindTexture(GL_TEXTURE_2D, dd->atlas_tex);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_ALPHA, ATLAS_SIZE, ATLAS_SIZE, 0, GL_ALPHA, GL_UNSIGNED_BYTE, atlas_pixels);  
  free(atlas_pixels);
  glBindTexture(GL_TEXTURE_2D, 0);

  dd->loc_projection = glGetUniformLocation(dd->program, "u_projection");
  dd->loc_atlas = glGetUniformLocation(dd->program, "u_atlas");
  dd->loc_position = glGetAttribLocation(dd->program, "a_position");
  dd->loc_uv = glGetAttribLocation(dd->program, "a_uv");
  dd->loc_color = glGetAttribLocation(dd->program, "a_color");

  return RLGUI_STATUS_OK;
}

void rlgui_render(rlgui_DeviceData *dd, rlgui_Context *ctx) {
  if (ctx == NULL || dd == NULL || ctx->screen_w <= 0 || ctx->screen_h <= 0) {
    return;
  }
  // Render State: alpha, blending, ...
  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  glDisable(GL_SCISSOR_TEST);
  glDisable(GL_CULL_FACE);
  glDisable(GL_DEPTH_TEST);
  glDisable(GL_STENCIL_TEST);
  // Viewport and project matrix
  glViewport(0, 0, ctx->screen_w, ctx->screen_h);
  glClearColor(0.10f, 0.12f, 0.15f, 1.0f);
  glClear(GL_COLOR_BUFFER_BIT);
  // Column-major
  const float projection_matrix[16] = {
      2.0f / ctx->screen_w, 0.0f, 0.0f, 0.0f, 
      0.0f, -2.0f / ctx->screen_h, 0.0f, 0.0f,
      0.0f, 0.0f, -1.0f, 0.0f,
      -1.0f, 1.0f, 0.0f, 1.0f,
  };
  glUseProgram(dd->program);
  glUniformMatrix4fv(dd->loc_projection, 1, GL_FALSE, &projection_matrix[0]);

  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, dd->atlas_tex);
  glUniform1i(dd->loc_atlas, 0);
  // Update VBO, EBO, Texture
  glBindBuffer(GL_ARRAY_BUFFER, dd->vbo);
  glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, dd->ebo);
  glEnableVertexAttribArray(dd->loc_position);
  glVertexAttribPointer(dd->loc_position, 2, GL_FLOAT, GL_FALSE, sizeof(rlgui_Vertex), (const void *)offsetof(rlgui_Vertex, x));
  glEnableVertexAttribArray(dd->loc_uv);
  glVertexAttribPointer(dd->loc_uv, 2, GL_FLOAT, GL_FALSE, sizeof(rlgui_Vertex), (const void *)offsetof(rlgui_Vertex, u));
  glEnableVertexAttribArray(dd->loc_color);
  glVertexAttribPointer(dd->loc_color, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(rlgui_Vertex), (const void *)offsetof(rlgui_Vertex, r));

  // Flush and draw
  for (int i = 0; i < ctx->command_count; i++) {
    const rlgui_Command *cmd = &ctx->commands[i];
    if (dd->vertex_count + 4 > MAX_VERTICES) {
      rlgui__draw_flush_batch(dd);
    }
    
    switch (cmd->type) {
      case RLGUI_COMMAND_RECT: {
        float x = cmd->rect.x;
        float y = cmd->rect.y;
        float w = cmd->rect.w;
        float h = cmd->rect.h;
        float u = 1.0f / (float)ATLAS_SIZE;
        float v = 1.0f / (float)ATLAS_SIZE;
        rlgui_Color c = cmd->color;

        dd->vertices_array[dd->vertex_count + 0] =
            (rlgui_Vertex){.x = x, .y = y, .u = u, .v = v, .r = c.r, .g = c.g, .b = c.b, .a = c.a};
        dd->vertices_array[dd->vertex_count + 1] =
            (rlgui_Vertex){.x = x + w, .y = y, .u = u, .v = v, .r = c.r, .g = c.g, .b = c.b, .a = c.a};
        dd->vertices_array[dd->vertex_count + 2] =
            (rlgui_Vertex){.x = x + w, .y = y + h, .u = u, .v = v, .r = c.r, .g = c.g, .b = c.b, .a = c.a};
        dd->vertices_array[dd->vertex_count + 3] =
            (rlgui_Vertex){.x = x, .y = y + h, .u = u, .v = v, .r = c.r, .g = c.g, .b = c.b, .a = c.a};
        break;
      }
    }
    dd->vertex_count += 4;
  }
  if (dd->vertex_count > 0) {
    rlgui__draw_flush_batch(dd);
  }

  // Clean: disable, unbind, ....
  glDisableVertexAttribArray(dd->loc_position);
  glDisableVertexAttribArray(dd->loc_uv);
  glDisableVertexAttribArray(dd->loc_color);
}

void rlgui_destroy(rlgui_DeviceData *dd) {
  if (dd == NULL ) {
    return;
  }
  rlgui__font_bank_destroy(&dd->font_bank);
  glDeleteBuffers(1, &dd->ebo);
  glDeleteBuffers(1, &dd->vbo);
  glDeleteProgram(dd->program);
  glDeleteTextures(1, &dd->atlas_tex);
  SDL_GL_DestroyContext(dd->context);
  SDL_DestroyWindow(dd->window);
  SDL_Quit();
}

// Frontend
rlgui_Rect rlgui_rect(float x, float y, float w, float h) {
  return (rlgui_Rect){.x = x, .y = y, .w = w, .h = h};
}

rlgui_Color rlgui_color(uint8_t r, uint8_t g,uint8_t b,uint8_t a) {
  return (rlgui_Color){.r = r, .g = g, .b = b, .a = a};
}

void rlgui_begin(rlgui_Context *ctx, int width, int height) {
  ctx->screen_w = width;
  ctx->screen_h = height;
  ctx->command_count = 0;
}

static rlgui_Command *rlgui__ctx_push_cmd(rlgui_Context *ctx, rlgui_CommandType type) {
  if (ctx->command_count >= MAX_COMMANDS) {
    return NULL;
  }
  rlgui_Command *cmd = &ctx->commands[ctx->command_count++];
  cmd->type = type;
  return cmd;
}
void rlgui_draw_rect(rlgui_Context *ctx, rlgui_Rect rect, rlgui_Color color) {
  if (rect.w == 0 || rect.h == 0 || color.a == 0) {
    return;
  }
  rlgui_Command *cmd = rlgui__ctx_push_cmd(ctx, RLGUI_COMMAND_RECT);
  if (cmd != NULL) {
    cmd->rect = rect;
    cmd->color = color;
  }
}

#endif // RL_GUI_IMPL
