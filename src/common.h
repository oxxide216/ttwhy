#ifndef COMMON_H
#define COMMON_H

#include "shl/shl-defs.h"

typedef struct {
  f32 r, g, b, a;
} Color;

typedef enum {
  CellFontRegular = 0,
  CellFontBold,
  CellFontItalic,
  CellFontBoldItalic,
} CellFont;

typedef struct {
  Color    bg, fg;
  CellFont font;
} Cell;

#endif // COMMON_H
