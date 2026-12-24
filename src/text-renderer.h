#ifndef TEXT_RENDERER_H
#define TEXT_RENDERER_H

#include "winx/winx.h"
#include "viking/viking.h"
#include "stb_truetype.h"
#include "common.h"
#include "config.h"

typedef struct {
  u32 _char;
  f32 x_inner_offset;
  f32 x_offset;
  f32 y_offset;
  f32 w, h;
} Glyph;

typedef Da(Glyph) Glyphs;

typedef struct {
  u32 _char;
  f32 tl_u, tl_v;
  f32 br_u, br_v;
} GlyphMapping;

typedef Da(GlyphMapping) GlyphMappings;

typedef struct {
  stbtt_fontinfo  font;
  Glyphs          glyphs_cache[MAX_FONT_SCALE - MIN_FONT_SCALE + 1];
  GlyphMappings   glyph_mappings_cache;
  u8             *data;
  u32             cursor_x;
  VikInstance    *instance;
  VikImage       *image;
  u64             image_generation;
  bool            is_glyphs_cache_dirty;
} Atlas;

typedef struct {
  f32 screen_width;
  f32 screen_height;
} TextUBO;

typedef struct {
  f32 x, y;
  f32 w, h;
  f32 tl_u, tl_v;
  f32 br_u, br_v;
  f32 r, g, b;
  u32 font;
} TextSSBOEntry;

typedef Da(TextSSBOEntry) TextSSBO;

typedef struct {
  Atlas          *atlas_r;
  Atlas          *atlas_b;
  Atlas          *atlas_i;
  Atlas          *atlas_bi;
  u64             last_atlas_r_image_generation;
  u64             last_atlas_b_image_generation;
  u64             last_atlas_i_image_generation;
  u64             last_atlas_bi_image_generation;
  TextUBO         ubo_data;
  TextSSBO        text_ssbo_data;
  u32             max_text_ssbo_data_len;
  WinxWindow     *window;
  VikInstance    *instance;
  VikExecutor    *executor;
  VikBuffer      *ubo;
  VikBuffer      *text_ssbo;
  VikPipeline    *text_pipeline;
  VikMesh        *mesh;
  u32             scale;
  bool            is_glyphs_cache_dirty;
  bool            is_ubo_data_dirty;
} TextRenderer;

Atlas atlas_make(VikInstance *instance, Str font);
void  atlas_ensure_is_actual(Atlas *atlas);
void  atlas_delete(Atlas *atlas);

TextRenderer tr_make(WinxWindow *window,
                     VikInstance *instance,
                     VikExecutor *executor,
                     Atlas *atlas_r,
                     Atlas *atlas_b,
                     Atlas *atlas_i,
                     Atlas *atlas_bi,
                     Str text_vert_bc,
                     Str text_frag_bc);
void         tr_resize(TextRenderer *tr, f32 width, f32 height);
void         tr_begin_frame(TextRenderer *tr, u32 scale);
f32          tr_measure_text(TextRenderer *tr, u32 *text, Cell *cells, u32 text_len);
void         tr_draw_text(TextRenderer *tr, u32 *text, Cell *cells,
                          u32 text_len, f32 x, f32 y);
void         tr_end_frame(TextRenderer *tr);
void         tr_delete(TextRenderer *tr);

#endif // TEXT_RENDERER_H
