#ifndef GAME_H
#define GAME_H

#define SDL_MAIN_HANDLED
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#ifdef _WIN32
#include <windows.h>
#endif

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define TILE_SIZE 30
#define MAX_LEVEL_WIDTH 20
#define MAX_LEVEL_HEIGHT 17
#define MAX_PARTICLES 200

// Game states
typedef enum {
    STATE_MENU,
    STATE_GAME,
    STATE_WIN,
    STATE_QUIT
} GameState;

// Difficulty levels
typedef enum {
    DIFFICULTY_EASY,
    DIFFICULTY_MEDIUM,
    DIFFICULTY_HARD
} Difficulty;

// Tile types
typedef enum {
    TILE_EMPTY = 0,
    TILE_WALL = 1,
    TILE_TARGET = 2,
    TILE_BOX = 4,
    TILE_PLAYER = 8,
    TILE_BOX_ON_TARGET = TILE_BOX | TILE_TARGET
} TileType;

// Level structure
typedef struct {
    int width;
    int height;
    int tiles[MAX_LEVEL_HEIGHT][MAX_LEVEL_WIDTH];
    int player_x;
    int player_y;
    int total_targets;
    int boxes_on_targets;
} Level;

// Particle structure
typedef struct {
    float x, y, vx, vy, life, size;
    Uint8 r, g, b;
} Particle;

// Game structure
typedef struct {
    SDL_Window *window;
    SDL_Renderer *renderer;
    GameState state;
    Difficulty difficulty;
    Level current_level;
    int level_offset_x;
    int level_offset_y;
    float level_scale;
    int window_width;
    int window_height;
    int menu_selection;
    Particle particles[MAX_PARTICLES];
    int stars[100][2];
    bool stars_init;
} Game;

// External level data
extern const char *level_easy[];
extern const char *level_medium[];
extern const char *level_hard[];

// Function declarations
int initSDL(Game *game);
void cleanup(Game *game);
void loadLevel(Game *game, Difficulty diff);
void handleInput(Game *game);
void updateGame(Game *game);
void renderGame(Game *game);
void renderMenu(Game *game);
void renderWin(Game *game);
void movePlayer(Game *game, int dx, int dy);
int checkWin(Game *game);
void calculateLevelOffset(Game *game);

#endif // GAME_H

