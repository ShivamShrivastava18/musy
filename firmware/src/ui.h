// Draws every Musy screen on the 128 x 64 OLED.
#pragma once
#include <U8g2lib.h>

#include "app.h"

// Draws one frame into the buffer (does not send it). Returns true while
// something on screen is moving, so the caller keeps redrawing quickly.
bool drawUi(U8G2& d, const App& app, uint32_t now);
