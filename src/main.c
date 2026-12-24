#include "winx/event.h"
#include "viking/viking.h"
#include "common.h"
#include "platform.h"
#include "text-renderer.h"
#include "config.h"
#include "../build/assets.c"
#include "shl/shl-defs.h"
#define SHL_STR_IMPLEMENTATION
#include "shl/shl-str.h"
#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"

#define ASTR(name) ((Str) { (char *) name, name##_len })

typedef struct {
  Shell          shell;
  ShellConfig    shell_config;
  StringBuilder  input_sb;
  u32            font_scale;
  Atlas          atlas_r;
  Atlas          atlas_b;
  Atlas          atlas_i;
  Atlas          atlas_bi;
  TextRenderer   tr;
  u32           *buffer;
  Cell          *cells;
  u32            width;
  u32            height;
  u32            cursor;
  u32            filled_rows;
  bool           is_shift_pressed;
  bool           is_ctrl_pressed;
  bool           is_alt_pressed;
} TTWhy;

static Cell default_default_cell = {
  { 0.0, 0.0, 0.0, 1.0 },
  { 1.0, 1.0, 1.0, 1.0 },
  CellFontRegular,
};

static Cell default_cell = {
  { 0.0, 0.0, 0.0, 1.0 },
  { 1.0, 1.0, 1.0, 1.0 },
  CellFontRegular,
};

static void ttw_shift_buffer(TTWhy *ttw) {
  for (u32 i = 1; i < ttw->height; ++i) {
    memcpy(ttw->buffer + (i - 1) * ttw->width,
           ttw->buffer + i * ttw->width,
           ttw->width * sizeof(*ttw->buffer));
    memcpy(ttw->cells + (i - 1) * ttw->width,
           ttw->cells + i * ttw->width,
           ttw->width * sizeof(*ttw->cells));
  }
  for (u32 i = 0; i < ttw->width; ++i) {
    ttw->buffer[(ttw->height - 1) * ttw->width + i] = U' ';
    ttw->cells[(ttw->height - 1) * ttw->width + i] = default_cell;
  }
}

static void ttw_resize_buffer(TTWhy *ttw, WinxWindow *window) {
  u32 space = U' ';
  f32 space_width = tr_measure_text(&ttw->tr, &space, &default_cell, 1);

  u32 new_width = window->width / space_width;
  u32 new_height = window->height / ttw->font_scale;
  u32 *new_buffer = malloc(new_width * new_height * sizeof(*ttw->buffer));
  Cell *new_cells = malloc(new_width * new_height * sizeof(*ttw->cells));

  for (u32 i = new_height; i < ttw->filled_rows; ++i)
    ttw_shift_buffer(ttw);

  u32 min_width = new_width < ttw->width ? new_width : ttw->width;
  u32 min_height = new_height < ttw->height ? new_height : ttw->height;
  for (u32 i = 0; i < min_height; ++i) {
    for (u32 j = 0; j < min_width; ++j) {
      new_buffer[i * new_width + j] = ttw->buffer[i * ttw->width + j];
      new_cells[i * new_width + j] = ttw->cells[i * ttw->width + j];
    }
    for (u32 j = min_width; j < new_width; ++j) {
      new_buffer[i * new_width + j] = U' ';
      new_cells[i * new_width + j] = default_cell;
    }
  }
  for (u32 i = min_height; i < new_height; ++i) {
    for (u32 j = 0; j < new_width; ++j) {
      new_buffer[i * new_width + j] = U' ';
      new_cells[i * new_width + j] = default_cell;
    }
  }

  free(ttw->buffer);
  free(ttw->cells);
  ttw->buffer = new_buffer;
  ttw->cells = new_cells;
  ttw->cursor =
    ttw->cursor / ttw->width * new_width +
    ttw->cursor % ttw->width;
  ttw->width = new_width;
  ttw->height = new_height;
  if (ttw->filled_rows > new_height)
    ttw->filled_rows = new_height;
}

int main(void) {
  Winx *winx = winx_init();
  WinxWindow *window = winx_init_window(winx, STR_LIT("TTWhy"),
                                        800, 600,
                                        WinxGraphicsModeVulkan,
                                        NULL);
  window->target_fps = winx_get_refresh_rate(window);

  VikInstance *instance = vik_make_instance(window, VikRequestFlagsNone, false);
  VikExecutor *executor = vik_make_executor(instance);

  TTWhy ttw = {0};
  ttw.font_scale = DEFAULT_FONT_SCALE;
  ttw.atlas_r = atlas_make(instance, ASTR(fonts_JetBrainsMono_Medium_ttf));
  ttw.atlas_b = atlas_make(instance, ASTR(fonts_JetBrainsMono_Bold_ttf));
  ttw.atlas_i = atlas_make(instance, ASTR(fonts_JetBrainsMono_Italic_ttf));
  ttw.atlas_bi = atlas_make(instance, ASTR(fonts_JetBrainsMono_BoldItalic_ttf));
  ttw.tr = tr_make(window, instance, executor,
                   &ttw.atlas_r, &ttw.atlas_b,
                   &ttw.atlas_i, &ttw.atlas_bi,
                   ASTR(build_shaders_text_vert_spv),
                   ASTR(build_shaders_text_frag_spv));
  tr_resize(&ttw.tr, window->width, window->height);
  ttw.tr.scale = ttw.font_scale;

  u32 space = U' ';
  f32 space_width = tr_measure_text(&ttw.tr, &space, &default_cell, 1);
  ttw.width = window->width / space_width;
  ttw.height = window->height / ttw.font_scale;
  ttw.buffer = malloc(ttw.width * ttw.height * sizeof(*ttw.buffer));
  ttw.cells = malloc(ttw.width * ttw.height * sizeof(*ttw.cells));
  for (u32 i = 0; i < ttw.width * ttw.height; ++i) {
    ttw.buffer[i] = U' ';
    ttw.cells[i] = default_cell;
  }

  ttw.shell = shell_make(ttw.width, ttw.height);

  bool is_running = true;

  while (is_running) {
    ttw.shell_config = shell_get_config(&ttw.shell);

    ShellEvent shell_event;
    while ((shell_event = shell_get_event(&ttw.shell)).kind != ShellEventKindNone) {
      switch (shell_event.kind) {
      case ShellEventKindNone: break;

      case ShellEventKindText: {
        for (u32 i = 0; i < shell_event.as.text.len; ++i) {
          if (shell_event.as.text.ptr[i] == '\n') {
            if (ttw.cursor >= ttw.width * (ttw.height - 1)) {
              ttw_shift_buffer(&ttw);
              ttw.cursor = ttw.cursor / ttw.width * ttw.width;
            } else {
              ttw.cursor = (ttw.cursor / ttw.width + 1) * ttw.width;
              ++ttw.filled_rows;
            }
          } else {
            if (ttw.cursor >= ttw.width * ttw.height) {
              ttw_shift_buffer(&ttw);
              ttw.cursor = (ttw.height - 1) * ttw.width;
            } else if ((ttw.cursor + 1) % ttw.width == 0) {
              ++ttw.filled_rows;
            }
            ttw.buffer[ttw.cursor] = shell_event.as.text.ptr[i];
            ttw.cells[ttw.cursor] = default_cell;
            ++ttw.cursor;
          }
        }
      } break;

      case ShellEventKindEraseDisplayFromCursor: {
        for (u32 i = ttw.cursor; i < ttw.width * ttw.height; ++i) {
          ttw.buffer[i] = U' ';
          ttw.cells[i] = default_cell;
        }
      } break;

      case ShellEventKindEraseDisplayToCursor: {
        for (u32 i = 0; i < ttw.cursor; ++i) {
          ttw.buffer[i] = U' ';
          ttw.cells[i] = default_cell;
        }
      } break;

      case ShellEventKindEraseDisplay: {
        for (u32 i = 0; i < ttw.width * ttw.height; ++i) {
          ttw.buffer[i] = U' ';
          ttw.cells[i] = default_cell;
        }
      } break;

      case ShellEventKindEraseLineFromCursor: {
        for (u32 i = ttw.cursor; i == ttw.cursor || i % ttw.width != 0; ++i) {
          ttw.buffer[i] = U' ';
          ttw.cells[i] = default_cell;
        }
      } break;

      case ShellEventKindEraseLineToCursor: {
        u32 start = ttw.cursor / ttw.width * ttw.width;
        for (u32 i = start; i < ttw.cursor; ++i) {
          ttw.buffer[i] = U' ';
          ttw.cells[i] = default_cell;
        }
      } break;

      case ShellEventKindEraseLine: {
        u32 start = ttw.cursor / ttw.width * ttw.width;
        for (u32 i = start; i == start || i % ttw.width != 0; ++i) {
          ttw.buffer[i] = U' ';
          ttw.cells[i] = default_cell;
        }
      } break;

      case ShellEventKindReset: {
        default_cell = default_default_cell;
      } break;

      case ShellEventKindBold: {
        switch (ttw.cells[ttw.cursor].font) {
        case CellFontRegular:
        case CellFontBold: {
          default_cell.font = CellFontBold;
        } break;

        case CellFontItalic:
        case CellFontBoldItalic: {
          default_cell.font = CellFontBoldItalic;
        } break;
        }
      } break;

      case ShellEventKindResetBold: {
        switch (ttw.cells[ttw.cursor].font) {
        case CellFontRegular:
        case CellFontBold: {
          default_cell.font = CellFontRegular;
          default_cell.font = CellFontRegular;
        } break;

        case CellFontItalic:
        case CellFontBoldItalic: {
          default_cell.font = CellFontItalic;
        } break;
        }
      } break;

      case ShellEventKindItalic: {
        switch (ttw.cells[ttw.cursor].font) {
        case CellFontRegular: {
          default_cell.font = CellFontItalic;
        } break;

        case CellFontBold: {
          default_cell.font = CellFontBoldItalic;
        } break;

        case CellFontItalic: {
          default_cell.font = CellFontItalic;
        } break;

        case CellFontBoldItalic: {
          default_cell.font = CellFontBoldItalic;
        } break;
        }
      } break;

      case ShellEventKindResetItalic: {
        switch (ttw.cells[ttw.cursor].font) {
        case CellFontRegular: {
          default_cell.font = CellFontRegular;
        } break;

        case CellFontBold: {
          default_cell.font = CellFontBold;
        } break;

        case CellFontItalic: {
          default_cell.font = CellFontRegular;
        } break;

        case CellFontBoldItalic: {
          default_cell.font = CellFontBold;
        } break;
        }
      } break;

      case ShellEventKindResetUnderline: break;

      case ShellEventKindInverse:
      case ShellEventKindResetInverse: {
        Color bg = default_cell.bg;
        default_cell.bg = default_cell.fg;
        default_cell.fg = bg;
      } break;

      case ShellEventKindBG: {
        default_cell.bg = shell_event.as.bg;
      } break;

      case ShellEventKindFG: {
        default_cell.fg = shell_event.as.fg;
      } break;

      case ShellEventKindResetBG: {
        default_cell.bg = default_default_cell.bg;
      } break;

      case ShellEventKindResetFG: {
        default_cell.fg = default_default_cell.fg;
      } break;
      }
    }

    WinxEvent event;
    while ((event = winx_get_event(window, false)).kind != WinxEventKindNone) {
      is_running = event.kind != WinxEventKindQuit;
      if (!is_running)
        break;

      switch (event.kind) {
      case WinxEventKindResize: {
        tr_resize(&ttw.tr, event.as.resize.width, event.as.resize.height);
        ttw_resize_buffer(&ttw, window);
        shell_resize(&ttw.shell, ttw.width, ttw.height);
      } break;

      case WinxEventKindChar: {
        if (!ttw.is_ctrl_pressed && !ttw.is_alt_pressed) {
          if (ttw.shell_config.echo) {
            if (ttw.cursor >= ttw.width * ttw.height) {
              ttw_shift_buffer(&ttw);
              ttw.cursor = (ttw.height - 1) * ttw.width;
            } else if ((ttw.cursor + 1) % ttw.width == 0) {
              ++ttw.filled_rows;
            }
            ttw.buffer[ttw.cursor] = event.as._char._char;
            ttw.cells[ttw.cursor] = default_cell;
            ++ttw.cursor;
          }

          if (ttw.shell_config.canonical_mode) {
            for (u32 i = 0; i < sizeof(u32); ++i)
              if (((char *) &event.as._char._char)[i])
                sb_push_char(&ttw.input_sb,
                             ((char *) &event.as._char._char)[i]);
          } else {
            for (u32 i = 0; i < sizeof(u32); ++i)
              if (((char *) &event.as._char._char)[i])
                shell_write(&ttw.shell,
                            &((char *) &event.as._char._char)[i],
                            1);
          }
        }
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
          if (ttw.is_ctrl_pressed && ttw.font_scale < MAX_FONT_SCALE) {
            ++ttw.font_scale;
            ttw_resize_buffer(&ttw, window);
            shell_resize(&ttw.shell, ttw.width, ttw.height);
          }
        } else if (event.as.key.key_code == WinxKeyCodeMinus) {
          if (ttw.is_ctrl_pressed && ttw.font_scale > MIN_FONT_SCALE) {
            --ttw.font_scale;
            ttw_resize_buffer(&ttw, window);
            shell_resize(&ttw.shell, ttw.width, ttw.height);
          }
        } else if (event.as.key.key_code == WinxKeyCodeEnter) {
          if (ttw.shell_config.echo) {
            if (ttw.cursor >= ttw.width * (ttw.height - 1)) {
              ttw_shift_buffer(&ttw);
              ttw.cursor = ttw.cursor / ttw.width * ttw.width;
            } else {
              ttw.cursor = (ttw.cursor / ttw.width + 1) * ttw.width;
              ++ttw.filled_rows;
            }
          }

          if (ttw.shell_config.canonical_mode) {
            sb_push_char(&ttw.input_sb, '\n');
            shell_write(&ttw.shell, ttw.input_sb.buffer, ttw.input_sb.len);
            ttw.input_sb.len = 0;
          } else {
            char new_line = '\n';
            shell_write(&ttw.shell, &new_line, 1);
          }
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

    for (u32 i = 0; i < ttw.height; ++i)
      tr_draw_text(&ttw.tr, ttw.buffer + i * ttw.width,
                   ttw.cells + i * ttw.width, ttw.width,
                   0.0, i * ttw.font_scale);

    atlas_ensure_is_actual(&ttw.atlas_r);
    atlas_ensure_is_actual(&ttw.atlas_b);
    atlas_ensure_is_actual(&ttw.atlas_i);
    atlas_ensure_is_actual(&ttw.atlas_bi);
    tr_end_frame(&ttw.tr);
    vik_end_frame(executor);

    winx_draw(window);
  }

  free(ttw.input_sb.buffer);

  shell_delete(&ttw.shell);

  tr_delete(&ttw.tr);
  atlas_delete(&ttw.atlas_r);
  atlas_delete(&ttw.atlas_b);
  atlas_delete(&ttw.atlas_i);
  atlas_delete(&ttw.atlas_bi);

  vik_delete_executor(executor);
  vik_delete_instance(instance);

  winx_destroy_window(window);
  winx_cleanup(winx);

  return 0;
}
