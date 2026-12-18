// Turn arrows for the directions view, drawn from lines so any size works.
#pragma once
#include <U8g2lib.h>

#include "model.h"

// Draws the arrow for m inside a size x size box at (x, y), in the given
// draw colour (1 = lit, 0 = dark, for use on an inverted banner).
void drawManeuver(U8G2& d, Maneuver m, uint8_t exitNo, int x, int y, int size, uint8_t color = 1);
