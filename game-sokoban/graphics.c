#include "graphics.h"

// Matrix font data
const unsigned char FONT_MAP[37][7] = {
    {0x0E,0x11,0x13,0x15,0x19,0x11,0x0E}, {0x04,0x0C,0x04,0x04,0x04,0x04,0x0E},
    {0x0E,0x11,0x01,0x02,0x04,0x08,0x1F}, {0x1F,0x02,0x04,0x02,0x01,0x11,0x0E},
    {0x02,0x06,0x0A,0x12,0x1F,0x02,0x02}, {0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E},
    {0x0E,0x11,0x10,0x1E,0x11,0x11,0x0E}, {0x1F,0x11,0x02,0x04,0x08,0x08,0x08},
    {0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E}, {0x0E,0x11,0x11,0x0F,0x01,0x11,0x0E},
    {0x00,0x04,0x00,0x00,0x00,0x04,0x00}, {0x0E,0x11,0x11,0x1F,0x11,0x11,0x11},
    {0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E}, {0x0E,0x11,0x10,0x10,0x10,0x11,0x0E},
    {0x1E,0x11,0x11,0x11,0x11,0x11,0x1E}, {0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F},
    {0x1F,0x10,0x10,0x1E,0x10,0x10,0x10}, {0x0E,0x11,0x10,0x17,0x11,0x11,0x0E},
    {0x11,0x11,0x11,0x1F,0x11,0x11,0x11}, {0x0E,0x04,0x04,0x04,0x04,0x04,0x0E},
    {0x01,0x01,0x01,0x01,0x01,0x11,0x0E}, {0x11,0x12,0x14,0x18,0x14,0x12,0x11},
    {0x10,0x10,0x10,0x10,0x10,0x10,0x1F}, {0x11,0x1B,0x15,0x11,0x11,0x11,0x11},
    {0x11,0x19,0x15,0x13,0x11,0x11,0x11}, {0x0E,0x11,0x11,0x11,0x11,0x11,0x0E},
    {0x1E,0x11,0x11,0x1E,0x10,0x10,0x10}, {0x0E,0x11,0x11,0x15,0x13,0x12,0x0D},
    {0x1E,0x11,0x11,0x1E,0x14,0x12,0x11}, {0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E},
    {0x1F,0x04,0x04,0x04,0x04,0x04,0x04}, {0x11,0x11,0x11,0x11,0x11,0x11,0x0E},
    {0x11,0x11,0x11,0x11,0x11,0x0A,0x04}, {0x11,0x11,0x11,0x15,0x15,0x1B,0x11},
    {0x11,0x11,0x0A,0x04,0x0A,0x11,0x11}, {0x11,0x11,0x0A,0x04,0x04,0x04,0x04},
    {0x1F,0x01,0x02,0x04,0x08,0x10,0x1F}
};

void FillCircle(SDL_Renderer *renderer, float cx, float cy, float radius) {
    if (radius < 0.5f) return;
    for (float dy = -radius; dy <= radius; dy += 1.0f) {
        float dx = sqrtf(radius * radius - dy * dy);
        SDL_RenderLine(renderer, cx - dx, cy + dy, cx + dx, cy + dy);
    }
}

void DrawMatrixText(SDL_Renderer *renderer, const char *txt, float x, float y, float scale) {
    if (!txt) return;
    for (int i = 0; txt[i]; i++) {
        int idx = -1;
        char c = txt[i];
        if (c >= 'a' && c <= 'z') c -= 32;
        if (c >= '0' && c <= '9') idx = c - '0';
        else if (c == ':') idx = 10;
        else if (c >= 'A' && c <= 'Z') idx = 11 + (c - 'A');
        else if (c == ' ') continue;
        
        if (idx != -1 && idx < 37) {
            for (int r = 0; r < 7; r++) {
                for (int col = 0; col < 5; col++) {
                    if ((FONT_MAP[idx][r] >> (4 - col)) & 1) {
                        SDL_FRect p = {x + (i * 6 * scale) + (col * scale), y + (r * scale), scale, scale};
                        SDL_RenderFillRect(renderer, &p);
                    }
                }
            }
        }
    }
}

void SpawnParticle(Game *game, float x, float y, Uint8 r, Uint8 g, Uint8 b) {
    for (int i = 0; i < MAX_PARTICLES; i++) {
        if (game->particles[i].life <= 0.0f) {
            game->particles[i].x = x;
            game->particles[i].y = y;
            float angle = (float)(rand() % 360) * M_PI / 180.0f;
            float speed = 1.0f + (float)(rand() % 30) / 10.0f;
            game->particles[i].vx = cosf(angle) * speed;
            game->particles[i].vy = sinf(angle) * speed;
            game->particles[i].life = 1.5f + (float)(rand() % 100) / 100.0f;
            game->particles[i].size = 2.0f + (float)(rand() % 3);
            game->particles[i].r = r; game->particles[i].g = g; game->particles[i].b = b;
            break;
        }
    }
}

void DrawSpaceBackground(Game *game, bool paused) {
    for (int i = 0; i < game->window_height; i += 4) {
        float f = (float)i / (float)game->window_height;
        SDL_SetRenderDrawColor(game->renderer, (Uint8)(30 + f * 15), (Uint8)(25 + f * 10), (Uint8)(20 + f * 5), 255);
        SDL_FRect r = {0, (float)i, (float)game->window_width, 4};
        SDL_RenderFillRect(game->renderer, &r);
    }
    for (int i = 0; i < MAX_PARTICLES; i++) {
        if (game->particles[i].life > 0) {
            if (!paused) {
                game->particles[i].x += game->particles[i].vx * 0.3f;
                game->particles[i].y += game->particles[i].vy * 0.3f;
                game->particles[i].life -= 0.008f;
                game->particles[i].vx *= 0.98f; game->particles[i].vy *= 0.98f;
            }
            SDL_SetRenderDrawBlendMode(game->renderer, SDL_BLENDMODE_BLEND);
            Uint8 alpha = (Uint8)(game->particles[i].life * 200);
            SDL_SetRenderDrawColor(game->renderer, game->particles[i].r, game->particles[i].g, game->particles[i].b, alpha);
            FillCircle(game->renderer, game->particles[i].x, game->particles[i].y, game->particles[i].size);
        }
    }
    if (!game->stars_init) {
        for (int i = 0; i < 100; i++) {
            game->stars[i][0] = rand() % game->window_width;
            game->stars[i][1] = rand() % game->window_height;
        }
        game->stars_init = true;
    }
    SDL_SetRenderDrawBlendMode(game->renderer, SDL_BLENDMODE_BLEND);
    for (int i = 0; i < 100; i++) {
        Uint8 brightness = 80 + (rand() % 100);
        Uint8 r = (Uint8)(brightness * 1.2f), g = (Uint8)(brightness * 0.9f), b = (Uint8)(brightness * 0.7f);
        SDL_SetRenderDrawColor(game->renderer, r, g, b, 120);
        SDL_FRect dot = {(float)game->stars[i][0], (float)game->stars[i][1], 2, 2};
        SDL_RenderFillRect(game->renderer, &dot);
    }
}


