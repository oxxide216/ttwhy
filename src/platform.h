#ifndef PLATFORM_H
#define PLATFORM_H

#include "shl/shl-defs.h"
#include "shl/shl-str.h"
#include "common.h"

typedef struct {
  bool canonical_mode;
  bool echo;
} ShellConfig;

typedef struct {
  i32  child_fd;
  i32  master_fd;
  char buffer[4096];
  u32  buffer_cursor;
  u32  buffer_len;
} Shell;

typedef enum {
  ShellEventKindNone = 0,
  ShellEventKindText,
  ShellEventKindEraseDisplayFromCursor,
  ShellEventKindEraseDisplayToCursor,
  ShellEventKindEraseDisplay,
  ShellEventKindEraseLineFromCursor,
  ShellEventKindEraseLineToCursor,
  ShellEventKindEraseLine,
  ShellEventKindReset,
  ShellEventKindBold,
  ShellEventKindResetBold,
  ShellEventKindItalic,
  ShellEventKindResetItalic,
  ShellEventKindResetUnderline,
  ShellEventKindInverse,
  ShellEventKindResetInverse,
  ShellEventKindBG,
  ShellEventKindFG,
  ShellEventKindResetBG,
  ShellEventKindResetFG,
} ShellEventKind;

typedef struct {
  ShellEventKind kind;
  union {
    Str   text;
    Color bg;
    Color fg;
  } as;
} ShellEvent;

Shell       shell_make(u32 width, u32 height);
void        shell_resize(Shell *shell, u32 width, u32 height);
ShellConfig shell_get_config(Shell *shell);
void        shell_write(Shell *shell, char *input, u32 len);
ShellEvent  shell_get_event(Shell *shell);
void        shell_delete(Shell *shell);

#endif // PLATFORM_H
