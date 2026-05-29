#ifndef GRAPHICS_H
#define GRAPHICS_H

#include "game.h"

// Matrix font data - 37 characters (0-9, :, A-Z)
extern const unsigned char FONT_MAP[37][7];

// Graphics functions
void FillCircle(SDL_Renderer *renderer, float cx, float cy, float radius);
void DrawMatrixText(SDL_Renderer *renderer, const char *txt, float x, float y, float scale);
void SpawnParticle(Game *game, float x, float y, Uint8 r, Uint8 g, Uint8 b);
void DrawSpaceBackground(Game *game, bool paused);

#endif // GRAPHICS_H


