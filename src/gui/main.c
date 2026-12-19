#include "shl/shl-defs.h"
#include "winx/event.h"
#include "viking/viking.h"
#include "text-renderer.h"
#include "config.h"
#include "../../build/assets.c"
#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"

#define ASTR(name) ((Str) { (char *) name, name##_len })

typedef struct {
  u32          font_scale;
  Atlas        atlas;
  TextRenderer tr;
  u32          buffer[1024];
  u32          cursor;
  bool         is_shift_pressed;
  bool         is_ctrl_pressed;
  bool         is_alt_pressed;
} TTWhy;

int main(void) {
  Winx *winx = winx_init();
  WinxWindow *window = winx_init_window(winx, STR_LIT("Viking"),
                                        1600, 900,
                                        WinxGraphicsModeVulkan,
                                        NULL);
  window->target_fps = winx_get_refresh_rate(window);

  VikInstance *instance = vik_make_instance(window, VikRequestFlagsNone, false);
  VikExecutor *executor = vik_make_executor(instance);

  TTWhy ttw = {0};
  ttw.font_scale = DEFAULT_FONT_SCALE;
  ttw.atlas = atlas_make(instance, ASTR(fonts_JetBrainsMono_Medium_ttf));
  ttw.tr = tr_make(window, instance, executor,
                   &ttw.atlas,
                   ASTR(build_shaders_text_vert_spv),
                   ASTR(build_shaders_text_frag_spv));
  tr_resize(&ttw.tr, window->width, window->height);

  bool is_running = true;

  while (is_running) {
    WinxEvent event;
    while ((event = winx_get_event(window, false)).kind != WinxEventKindNone) {
      is_running = event.kind != WinxEventKindQuit;
      if (!is_running)
        break;

      switch (event.kind) {
      case WinxEventKindResize: {
        tr_resize(&ttw.tr, event.as.resize.width, event.as.resize.height);
      } break;

      case WinxEventKindChar: {
        if (!ttw.is_ctrl_pressed && !ttw.is_alt_pressed)
          ttw.buffer[ttw.cursor++] = event.as._char._char;
      } break;

      case WinxEventKindKeyPress:
      case WinxEventKindKeyHold: {
        if (event.as.key.key_code == WinxKeyCodeLeftShift) {
          ttw.is_shift_pressed = true;
        } else if (event.as.key.key_code == WinxKeyCodeLeftControl) {
          ttw.is_ctrl_pressed = true;
        } else if (event.as.key.key_code == WinxKeyCodeLeftAlt) {
          ttw.is_alt_pressed = true;
        } else if (event.as.key.key_code == WinxKeyCodeEqual) {
          if (ttw.is_ctrl_pressed && ttw.font_scale < MAX_FONT_SCALE)
            ++ttw.font_scale;
        } else if (event.as.key.key_code == WinxKeyCodeMinus) {
          if (ttw.is_ctrl_pressed && ttw.font_scale > MIN_FONT_SCALE)
            --ttw.font_scale;
        }
      } break;

      case WinxEventKindKeyRelease: {
        if (event.as.key.key_code == WinxKeyCodeLeftShift) {
          ttw.is_shift_pressed = false;
        } else if (event.as.key.key_code == WinxKeyCodeLeftControl) {
          ttw.is_ctrl_pressed = false;
        } else if (event.as.key.key_code == WinxKeyCodeLeftAlt) {
          ttw.is_alt_pressed = false;
        }
      } break;

      default: break;
      }
    }

    if (!vik_begin_frame(executor, 0.0, 0.0, 0.0, 1.0)) {
      winx_draw(window);
      continue;
    }
    tr_begin_frame(&ttw.tr, ttw.font_scale);

    tr_set_fg_color(&ttw.tr, 1.0, 1.0, 1.0);
    tr_draw_text(&ttw.tr, ttw.buffer, ttw.cursor, 0.0, 0.0);

    atlas_ensure_is_actual(&ttw.atlas);
    tr_end_frame(&ttw.tr);
    vik_end_frame(executor);

    winx_draw(window);
  }

  tr_delete(&ttw.tr);
  atlas_delete(&ttw.atlas);

  vik_delete_executor(executor);
  vik_delete_instance(instance);

  winx_destroy_window(window);
  winx_cleanup(winx);

  return 0;
}
