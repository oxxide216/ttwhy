#ifndef COMMON_H
#define COMMON_H

#include "shl/shl-defs.h"

typedef struct {
  f32 r, g, b, a;
} Color;

typedef struct {
  Color bg, fg;
} Cell;

#endif // COMMON_H
