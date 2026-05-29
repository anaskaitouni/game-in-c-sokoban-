#include "game.h"
#include "graphics.h"
#include "levels.h"

// Initialize SDL3
int initSDL(Game *game) {
    if (SDL_Init(SDL_INIT_VIDEO) < 0) {
        fprintf(stderr, "SDL initialization failed: %s\n", SDL_GetError());
        return 0;
    }

    game->window_width = 800;
    game->window_height = 600;
    
    game->window = SDL_CreateWindow("Sokoban", game->window_width, game->window_height, 0);
    if (!game->window) {
        fprintf(stderr, "Window creation failed: %s\n", SDL_GetError());
        SDL_Quit();
        return 0;
    }

    game->renderer = SDL_CreateRenderer(game->window, NULL);
    if (!game->renderer) {
        fprintf(stderr, "Renderer creation failed: %s\n", SDL_GetError());
        SDL_DestroyWindow(game->window);
        SDL_Quit();
        return 0;
    }

    // Initialize particles
    for (int i = 0; i < MAX_PARTICLES; i++) {
        game->particles[i].life = 0.0f;
    }
    game->stars_init = false;

    return 1;
}

// Cleanup resources
void cleanup(Game *game) {
    if (game->renderer) {
        SDL_DestroyRenderer(game->renderer);
    }
    if (game->window) {
        SDL_DestroyWindow(game->window);
    }
    SDL_Quit();
}

// Calculate level offset to center it on screen, leaving room for legend
void calculateLevelOffset(Game *game) {
    // Calculate scale to make level fill the screen better
    // Use almost full screen width, minimal margins
    int available_width = game->window_width - 20;  // Small margins
    // Leave less space for legend - just 90 pixels
    int available_height = game->window_height - 90;  // Space for legend only
    
    float scale_x = (float)available_width / (game->current_level.width * TILE_SIZE);
    float scale_y = (float)available_height / (game->current_level.height * TILE_SIZE);
    
    // Use the smaller scale to ensure it fits in both dimensions
    game->level_scale = (scale_x < scale_y) ? scale_x : scale_y;
    
    // Scale up small levels to fill screen - increase max scale significantly
    if (game->level_scale > 8.0f) {
        game->level_scale = 8.0f;  // Maximum scale up factor (8x) to fill screen
    }
    // For large levels, scale down but not too much
    if (game->level_scale < 0.8f && game->current_level.width * TILE_SIZE > available_width) {
        game->level_scale = 0.8f;  // For large levels, minimum scale
    }
    
    // Recalculate with scale applied
    int scaled_width = (int)(game->current_level.width * TILE_SIZE * game->level_scale);
    int scaled_height = (int)(game->current_level.height * TILE_SIZE * game->level_scale);
    
    // Center the scaled level vertically, with legend at bottom
    game->level_offset_x = (game->window_width - scaled_width) / 2;
    game->level_offset_y = (available_height - scaled_height) / 2;  // Center in available space
    
    // Make sure it doesn't go negative
    if (game->level_offset_y < 0) {
        game->level_offset_y = 5;
    }
    if (game->level_offset_x < 0) {
        game->level_offset_x = 5;
    }
}

// Load level based on difficulty
void loadLevel(Game *game, Difficulty diff) {
    game->difficulty = diff;
    const char **level_data = NULL;
    int level_rows = 0;

    // Select level data based on difficulty
    switch (diff) {
        case DIFFICULTY_EASY:
            level_data = level_easy;
            level_rows = sizeof(level_easy) / sizeof(level_easy[0]);
            break;
        case DIFFICULTY_MEDIUM:
            level_data = level_medium;
            level_rows = sizeof(level_medium) / sizeof(level_medium[0]);
            break;
        case DIFFICULTY_HARD:
            level_data = level_hard;
            level_rows = sizeof(level_hard) / sizeof(level_hard[0]);
            break;
    }

    // Clear level
    memset(&game->current_level, 0, sizeof(Level));
    
    // Find dimensions
    game->current_level.height = level_rows;
    game->current_level.width = 0;
    for (int i = 0; i < level_rows; i++) {
        int len = strlen(level_data[i]);
        if (len > game->current_level.width) {
            game->current_level.width = len;
        }
    }

    // Parse level data
    game->current_level.total_targets = 0;
    game->current_level.boxes_on_targets = 0;

    for (int y = 0; y < game->current_level.height; y++) {
        const char *row = level_data[y];
        for (int x = 0; x < game->current_level.width; x++) {
            char c = (x < strlen(row)) ? row[x] : ' ';
            
            if (c == '#') {
                game->current_level.tiles[y][x] = TILE_WALL;
            } else if (c == '.') {
                game->current_level.tiles[y][x] = TILE_TARGET;
                game->current_level.total_targets++;
            } else if (c == '$') {
                game->current_level.tiles[y][x] = TILE_BOX;
            } else if (c == '@') {
                game->current_level.tiles[y][x] = TILE_EMPTY;
                game->current_level.player_x = x;
                game->current_level.player_y = y;
            } else {
                game->current_level.tiles[y][x] = TILE_EMPTY;
            }
        }
    }

    // Count boxes on targets
    for (int y = 0; y < game->current_level.height; y++) {
        for (int x = 0; x < game->current_level.width; x++) {
            if ((game->current_level.tiles[y][x] & TILE_BOX) && 
                (game->current_level.tiles[y][x] & TILE_TARGET)) {
                game->current_level.boxes_on_targets++;
            }
        }
    }

    calculateLevelOffset(game);
}

// Move player and handle box pushing
void movePlayer(Game *game, int dx, int dy) {
    int new_x = game->current_level.player_x + dx;
    int new_y = game->current_level.player_y + dy;

    // Check boundaries
    if (new_x < 0 || new_x >= game->current_level.width ||
        new_y < 0 || new_y >= game->current_level.height) {
        return;
    }

    int current_tile = game->current_level.tiles[new_y][new_x];

    // Check for wall
    if (current_tile & TILE_WALL) {
        return;
    }

    // Check for box
    if (current_tile & TILE_BOX) {
        int box_new_x = new_x + dx;
        int box_new_y = new_y + dy;

        // Check box boundaries
        if (box_new_x < 0 || box_new_x >= game->current_level.width ||
            box_new_y < 0 || box_new_y >= game->current_level.height) {
            return;
        }

        int box_dest_tile = game->current_level.tiles[box_new_y][box_new_x];

        // Check if box destination is valid (not wall, not box)
        if (box_dest_tile & (TILE_WALL | TILE_BOX)) {
            return;
        }

        // Update box destination tile
        int was_on_target = (current_tile & TILE_TARGET) != 0;
        int will_be_on_target = (box_dest_tile & TILE_TARGET) != 0;

        if (was_on_target && !will_be_on_target) {
            game->current_level.boxes_on_targets--;
        } else if (!was_on_target && will_be_on_target) {
            game->current_level.boxes_on_targets++;
        }

        // Move box
        game->current_level.tiles[box_new_y][box_new_x] = box_dest_tile | TILE_BOX;
        game->current_level.tiles[new_y][new_x] = current_tile & ~TILE_BOX;
    }

    // Move player
    game->current_level.player_x = new_x;
    game->current_level.player_y = new_y;
}

// Check if player has won
int checkWin(Game *game) {
    return game->current_level.boxes_on_targets == game->current_level.total_targets;
}

// Handle input
void handleInput(Game *game) {
    SDL_Event event;
    
    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_EVENT_QUIT) {
            game->state = STATE_QUIT;
            return;
        }

        if (event.type == SDL_EVENT_KEY_DOWN) {
            SDL_Keycode key = event.key.key;

            if (game->state == STATE_MENU) {
                if (key == SDLK_UP || key == SDLK_W) {
                    game->menu_selection = (game->menu_selection - 1 + 3) % 3;
                } else if (key == SDLK_DOWN || key == SDLK_S) {
                    game->menu_selection = (game->menu_selection + 1) % 3;
                } else if (key == SDLK_RETURN || key == SDLK_SPACE) {
                    if (game->menu_selection == 0) {
                        loadLevel(game, DIFFICULTY_EASY);
                        game->state = STATE_GAME;
                    } else if (game->menu_selection == 1) {
                        loadLevel(game, DIFFICULTY_MEDIUM);
                        game->state = STATE_GAME;
                    } else if (game->menu_selection == 2) {
                        loadLevel(game, DIFFICULTY_HARD);
                        game->state = STATE_GAME;
                    }
                } else if (key == SDLK_1 || key == SDLK_KP_1) {
                    loadLevel(game, DIFFICULTY_EASY);
                    game->state = STATE_GAME;
                } else if (key == SDLK_2 || key == SDLK_KP_2) {
                    loadLevel(game, DIFFICULTY_MEDIUM);
                    game->state = STATE_GAME;
                } else if (key == SDLK_3 || key == SDLK_KP_3) {
                    loadLevel(game, DIFFICULTY_HARD);
                    game->state = STATE_GAME;
                } else if (key == SDLK_ESCAPE) {
                    game->state = STATE_QUIT;
                }
            } else if (game->state == STATE_GAME) {
                int moved = 0;
                if (key == SDLK_UP || key == SDLK_W) {
                    movePlayer(game, 0, -1);
                    moved = 1;
                } else if (key == SDLK_DOWN || key == SDLK_S) {
                    movePlayer(game, 0, 1);
                    moved = 1;
                } else if (key == SDLK_LEFT || key == SDLK_A) {
                    movePlayer(game, -1, 0);
                    moved = 1;
                } else if (key == SDLK_RIGHT || key == SDLK_D) {
                    movePlayer(game, 1, 0);
                    moved = 1;
                } else if (key == SDLK_ESCAPE) {
                    game->state = STATE_MENU;
                } else if (key == SDLK_R) {
                    loadLevel(game, game->difficulty);
                }

                if (moved && checkWin(game)) {
                    game->state = STATE_WIN;
                }
            } else if (game->state == STATE_WIN) {
                if (key == SDLK_ESCAPE || key == SDLK_RETURN || key == SDLK_SPACE) {
                    game->state = STATE_MENU;
                }
            }
        }
    }
}


// Render menu screen
void renderMenu(Game *game) {
    // Clear screen with warm brown background
    SDL_SetRenderDrawColor(game->renderer, 30, 25, 20, 255);
    SDL_RenderClear(game->renderer);

    // Draw elegant space background with particles
    DrawSpaceBackground(game, false);
    
    float totalTime = SDL_GetTicks() / 1000.0f;
    float breathe = sinf(totalTime * 1.2f) * 0.15f + 0.85f;
    float gridShift = fmodf(totalTime * 15.0f, 30.0f);
    float pulse = sinf(totalTime * 1.5f) * 0.3f + 0.7f;
    
    // Grid background pattern - warehouse floor tiles
    SDL_SetRenderDrawBlendMode(game->renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(game->renderer, 50, 35, 25, 30);
    for (int x = 0; x < game->window_width; x += 30) {
        float offsetX = x - gridShift;
        if (offsetX >= 0 && offsetX < game->window_width) {
            SDL_RenderLine(game->renderer, offsetX, 0, offsetX, game->window_height);
        }
    }
    for (int y = 0; y < game->window_height; y += 30) {
        SDL_RenderLine(game->renderer, 0, y, game->window_width, y);
    }

    // Draw animated SOKOBAN title using matrix font - warm brown/orange theme
    float titleY = 120;
    float colorWave = sinf(totalTime * 1.5f) * 0.5f + 0.5f;
    const char *titleText = "SOKOBAN";
    float titleWidth = strlen(titleText) * 6 * 6.0f;
    float centerX = game->window_width / 2.0f - titleWidth / 2.0f;
    
    // Title shadow - dark brown
    SDL_SetRenderDrawColor(game->renderer, 15, 10, 5, 220);
    DrawMatrixText(game->renderer, titleText, centerX + 5, titleY + 5, 6.0f);
    
    // Title with warm color wave effect - brown to orange
    Uint8 baseR = (Uint8)(80 + colorWave * 30);
    Uint8 baseG = (Uint8)(60 + colorWave * 20);
    Uint8 baseB = (Uint8)(40 + colorWave * 15);
    SDL_SetRenderDrawColor(game->renderer, baseR, baseG, baseB, 255);
    DrawMatrixText(game->renderer, titleText, centerX, titleY + 2, 6.0f);
    
    Uint8 topR = (Uint8)(180 + colorWave * 40);
    Uint8 topG = (Uint8)(120 + colorWave * 30);
    Uint8 topB = (Uint8)(60 + colorWave * 20);
    SDL_SetRenderDrawColor(game->renderer, topR, topG, topB, 255);
    DrawMatrixText(game->renderer, titleText, centerX, titleY, 6.0f);
    
    float lightIntensity = 160 + (60 * breathe);
    Uint8 lightR = (Uint8)(200 + colorWave * 55);
    Uint8 lightG = (Uint8)(150 + colorWave * 50);
    Uint8 lightB = (Uint8)(80 + colorWave * 40);
    SDL_SetRenderDrawColor(game->renderer, lightR, lightG, lightB, (Uint8)lightIntensity);
    DrawMatrixText(game->renderer, titleText, centerX - 1, titleY - 1, 6.0f);

    // Elegant card-based difficulty selection
    float cardY = 210;
    float cardWidth = 220;
    float cardHeight = 280;
    float spacing = 30;
    float startX = game->window_width / 2.0f - (cardWidth * 3 + spacing * 2) / 2.0f;
    float cornerSize = 20;
    
    // ===== EASY CARD =====
    float easyX = startX;
    int is_selected_easy = (game->menu_selection == 0);
    
    // Background - warm beige/tan
    SDL_SetRenderDrawColor(game->renderer, 45, 38, 32, 240);
    SDL_FRect easyBg = {easyX + cornerSize, cardY, cardWidth - cornerSize*2, cardHeight};
    SDL_RenderFillRect(game->renderer, &easyBg);
    SDL_FRect easyBgV = {easyX, cardY + cornerSize, cornerSize, cardHeight - cornerSize*2};
    SDL_RenderFillRect(game->renderer, &easyBgV);
    SDL_FRect easyBgV2 = {easyX + cardWidth - cornerSize, cardY + cornerSize, cornerSize, cardHeight - cornerSize*2};
    SDL_RenderFillRect(game->renderer, &easyBgV2);
    
    // Border - warm green (target color) with breathing effect
    SDL_SetRenderDrawColor(game->renderer, 120, 200, 120, (Uint8)(220 * (is_selected_easy ? breathe : 1.0f)));
    for (int i = 0; i < 4; i++) {
        SDL_RenderLine(game->renderer, easyX + cornerSize, cardY - i, easyX + cardWidth - cornerSize, cardY - i);
        SDL_RenderLine(game->renderer, easyX + cornerSize, cardY + cardHeight + i, easyX + cardWidth - cornerSize, cardY + cardHeight + i);
        SDL_RenderLine(game->renderer, easyX - i, cardY + cornerSize, easyX - i, cardY + cardHeight - cornerSize);
        SDL_RenderLine(game->renderer, easyX + cardWidth + i, cardY + cornerSize, easyX + cardWidth + i, cardY + cardHeight - cornerSize);
    }
    
    // Pixel-art corners
    for (int i = 0; i < 4; i++) {
        SDL_RenderLine(game->renderer, easyX + cornerSize/2 - i, cardY + cornerSize/2, easyX + cornerSize - i, cardY);
        SDL_RenderLine(game->renderer, easyX + cornerSize/2, cardY + cornerSize/2 - i, easyX, cardY + cornerSize - i);
        SDL_RenderLine(game->renderer, easyX + cardWidth - cornerSize/2 + i, cardY + cornerSize/2, easyX + cardWidth - cornerSize + i, cardY);
        SDL_RenderLine(game->renderer, easyX + cardWidth - cornerSize/2, cardY + cornerSize/2 - i, easyX + cardWidth, cardY + cornerSize - i);
        SDL_RenderLine(game->renderer, easyX + cornerSize/2 - i, cardY + cardHeight - cornerSize/2, easyX + cornerSize - i, cardY + cardHeight);
        SDL_RenderLine(game->renderer, easyX + cornerSize/2, cardY + cardHeight - cornerSize/2 + i, easyX, cardY + cardHeight - cornerSize + i);
        SDL_RenderLine(game->renderer, easyX + cardWidth - cornerSize/2 + i, cardY + cardHeight - cornerSize/2, easyX + cardWidth - cornerSize + i, cardY + cardHeight);
        SDL_RenderLine(game->renderer, easyX + cardWidth - cornerSize/2, cardY + cardHeight - cornerSize/2 + i, easyX + cardWidth, cardY + cardHeight - cornerSize + i);
    }
    
    // Text - cream/light beige
    SDL_SetRenderDrawColor(game->renderer, 240, 230, 200, 255);
    float easyTextWidth = 4 * 6 * 7.0f;
    DrawMatrixText(game->renderer, "EASY", easyX + cardWidth/2.0f - easyTextWidth/2.0f, cardY + 100, 7.0f);
    
    SDL_SetRenderDrawColor(game->renderer, 200, 220, 180, 255);
    const char* easyDesc = "SIMPLE";
    float easyDescWidth = strlen(easyDesc) * 6 * 2.5f;
    DrawMatrixText(game->renderer, easyDesc, easyX + cardWidth/2.0f - easyDescWidth/2.0f, cardY + 200, 2.5f);
    
    // Selection indicator - green (target color)
    if (is_selected_easy) {
        SDL_SetRenderDrawColor(game->renderer, 120, 200, 120, (Uint8)(255 * pulse));
        SDL_FRect indicator = {easyX + cardWidth/2.0f - 8, cardY + 240, 16, 4};
        SDL_RenderFillRect(game->renderer, &indicator);
    }
    
    // ===== MEDIUM CARD =====
    float mediumX = startX + cardWidth + spacing;
    int is_selected_medium = (game->menu_selection == 1);
    
    SDL_SetRenderDrawColor(game->renderer, 45, 38, 32, 240);
    SDL_FRect medBg = {mediumX + cornerSize, cardY, cardWidth - cornerSize*2, cardHeight};
    SDL_RenderFillRect(game->renderer, &medBg);
    SDL_FRect medBgV = {mediumX, cardY + cornerSize, cornerSize, cardHeight - cornerSize*2};
    SDL_RenderFillRect(game->renderer, &medBgV);
    SDL_FRect medBgV2 = {mediumX + cardWidth - cornerSize, cardY + cornerSize, cornerSize, cardHeight - cornerSize*2};
    SDL_RenderFillRect(game->renderer, &medBgV2);
    
    // Border - orange/brown (box color) with breathing effect
    SDL_SetRenderDrawColor(game->renderer, 220, 140, 80, (Uint8)(220 * (is_selected_medium ? breathe : 1.0f)));
    for (int i = 0; i < 4; i++) {
        SDL_RenderLine(game->renderer, mediumX + cornerSize, cardY - i, mediumX + cardWidth - cornerSize, cardY - i);
        SDL_RenderLine(game->renderer, mediumX + cornerSize, cardY + cardHeight + i, mediumX + cardWidth - cornerSize, cardY + cardHeight + i);
        SDL_RenderLine(game->renderer, mediumX - i, cardY + cornerSize, mediumX - i, cardY + cardHeight - cornerSize);
        SDL_RenderLine(game->renderer, mediumX + cardWidth + i, cardY + cornerSize, mediumX + cardWidth + i, cardY + cardHeight - cornerSize);
    }
    
    for (int i = 0; i < 4; i++) {
        SDL_RenderLine(game->renderer, mediumX + cornerSize/2 - i, cardY + cornerSize/2, mediumX + cornerSize - i, cardY);
        SDL_RenderLine(game->renderer, mediumX + cornerSize/2, cardY + cornerSize/2 - i, mediumX, cardY + cornerSize - i);
        SDL_RenderLine(game->renderer, mediumX + cardWidth - cornerSize/2 + i, cardY + cornerSize/2, mediumX + cardWidth - cornerSize + i, cardY);
        SDL_RenderLine(game->renderer, mediumX + cardWidth - cornerSize/2, cardY + cornerSize/2 - i, mediumX + cardWidth, cardY + cornerSize - i);
        SDL_RenderLine(game->renderer, mediumX + cornerSize/2 - i, cardY + cardHeight - cornerSize/2, mediumX + cornerSize - i, cardY + cardHeight);
        SDL_RenderLine(game->renderer, mediumX + cornerSize/2, cardY + cardHeight - cornerSize/2 + i, mediumX, cardY + cardHeight - cornerSize + i);
        SDL_RenderLine(game->renderer, mediumX + cardWidth - cornerSize/2 + i, cardY + cardHeight - cornerSize/2, mediumX + cardWidth - cornerSize + i, cardY + cardHeight);
        SDL_RenderLine(game->renderer, mediumX + cardWidth - cornerSize/2, cardY + cardHeight - cornerSize/2 + i, mediumX + cardWidth, cardY + cardHeight - cornerSize + i);
    }
    
    SDL_SetRenderDrawColor(game->renderer, 250, 230, 200, 255);
    float medTextWidth = 6 * 6 * 5.5f;  // Smaller to fit in box
    DrawMatrixText(game->renderer, "MEDIUM", mediumX + cardWidth/2.0f - medTextWidth/2.0f, cardY + 100, 5.5f);
    
    SDL_SetRenderDrawColor(game->renderer, 240, 200, 160, 255);
    const char* medDesc = "CHALLENGE";
    float medDescWidth = strlen(medDesc) * 6 * 2.2f;
    DrawMatrixText(game->renderer, medDesc, mediumX + cardWidth/2.0f - medDescWidth/2.0f, cardY + 200, 2.2f);
    
    if (is_selected_medium) {
        SDL_SetRenderDrawColor(game->renderer, 220, 140, 80, (Uint8)(255 * pulse));
        SDL_FRect indicator = {mediumX + cardWidth/2.0f - 8, cardY + 240, 16, 4};
        SDL_RenderFillRect(game->renderer, &indicator);
    }
    
    // ===== HARD CARD =====
    float hardX = mediumX + cardWidth + spacing;
    int is_selected_hard = (game->menu_selection == 2);
    
    SDL_SetRenderDrawColor(game->renderer, 45, 38, 32, 240);
    SDL_FRect hardBg = {hardX + cornerSize, cardY, cardWidth - cornerSize*2, cardHeight};
    SDL_RenderFillRect(game->renderer, &hardBg);
    SDL_FRect hardBgV = {hardX, cardY + cornerSize, cornerSize, cardHeight - cornerSize*2};
    SDL_RenderFillRect(game->renderer, &hardBgV);
    SDL_FRect hardBgV2 = {hardX + cardWidth - cornerSize, cardY + cornerSize, cornerSize, cardHeight - cornerSize*2};
    SDL_RenderFillRect(game->renderer, &hardBgV2);
    
    // Border - dark brown/gray (wall color) with breathing effect
    SDL_SetRenderDrawColor(game->renderer, 150, 100, 70, (Uint8)(220 * (is_selected_hard ? breathe : 1.0f)));
    for (int i = 0; i < 4; i++) {
        SDL_RenderLine(game->renderer, hardX + cornerSize, cardY - i, hardX + cardWidth - cornerSize, cardY - i);
        SDL_RenderLine(game->renderer, hardX + cornerSize, cardY + cardHeight + i, hardX + cardWidth - cornerSize, cardY + cardHeight + i);
        SDL_RenderLine(game->renderer, hardX - i, cardY + cornerSize, hardX - i, cardY + cardHeight - cornerSize);
        SDL_RenderLine(game->renderer, hardX + cardWidth + i, cardY + cornerSize, hardX + cardWidth + i, cardY + cardHeight - cornerSize);
    }
    
    for (int i = 0; i < 4; i++) {
        SDL_RenderLine(game->renderer, hardX + cornerSize/2 - i, cardY + cornerSize/2, hardX + cornerSize - i, cardY);
        SDL_RenderLine(game->renderer, hardX + cornerSize/2, cardY + cornerSize/2 - i, hardX, cardY + cornerSize - i);
        SDL_RenderLine(game->renderer, hardX + cardWidth - cornerSize/2 + i, cardY + cornerSize/2, hardX + cardWidth - cornerSize + i, cardY);
        SDL_RenderLine(game->renderer, hardX + cardWidth - cornerSize/2, cardY + cornerSize/2 - i, hardX + cardWidth, cardY + cornerSize - i);
        SDL_RenderLine(game->renderer, hardX + cornerSize/2 - i, cardY + cardHeight - cornerSize/2, hardX + cornerSize - i, cardY + cardHeight);
        SDL_RenderLine(game->renderer, hardX + cornerSize/2, cardY + cardHeight - cornerSize/2 + i, hardX, cardY + cardHeight - cornerSize + i);
        SDL_RenderLine(game->renderer, hardX + cardWidth - cornerSize/2 + i, cardY + cardHeight - cornerSize/2, hardX + cardWidth - cornerSize + i, cardY + cardHeight);
        SDL_RenderLine(game->renderer, hardX + cardWidth - cornerSize/2, cardY + cardHeight - cornerSize/2 + i, hardX + cardWidth, cardY + cardHeight - cornerSize + i);
    }
    
    SDL_SetRenderDrawColor(game->renderer, 245, 220, 200, 255);
    float hardTextWidth = 4 * 6 * 7.0f;
    DrawMatrixText(game->renderer, "HARD", hardX + cardWidth/2.0f - hardTextWidth/2.0f, cardY + 100, 7.0f);
    
    SDL_SetRenderDrawColor(game->renderer, 220, 190, 170, 255);
    const char* hardDesc = "EXTREME";
    float hardDescWidth = strlen(hardDesc) * 6 * 2.5f;
    DrawMatrixText(game->renderer, hardDesc, hardX + cardWidth/2.0f - hardDescWidth/2.0f, cardY + 200, 2.5f);
    
    if (is_selected_hard) {
        SDL_SetRenderDrawColor(game->renderer, 150, 100, 70, (Uint8)(255 * pulse));
        SDL_FRect indicator = {hardX + cardWidth/2.0f - 8, cardY + 240, 16, 4};
        SDL_RenderFillRect(game->renderer, &indicator);
    }

    // Instructions at bottom - warm brown/cream colors
    float instructY = game->window_height - 100;
    SDL_SetRenderDrawColor(game->renderer, 200, 170, 140, (Uint8)(200 * pulse));
    const char* instr = "USE ARROWS/WASD TO SELECT  PRESS ENTER OR 1/2/3 TO START";
    float instrWidth = strlen(instr) * 6 * 2.2f;
    DrawMatrixText(game->renderer, instr, game->window_width/2.0f - instrWidth/2.0f, instructY, 2.2f);
    
    SDL_SetRenderDrawColor(game->renderer, 180, 150, 120, 180);
    const char* esc = "ESC TO QUIT";
    float escWidth = strlen(esc) * 6 * 2.0f;
    DrawMatrixText(game->renderer, esc, game->window_width/2.0f - escWidth/2.0f, instructY + 30, 2.0f);
    
    // Animated dots - warm colors
    for (int i = 0; i < 3; i++) {
        float dotX = game->window_width/2.0f - 20 + i * 20;
        float dotSize = sinf(totalTime * 2.5f + i * 0.8f) * 1.5f + 2.5f;
        SDL_SetRenderDrawColor(game->renderer, 200, 170, 140, (Uint8)(150 * pulse));
        FillCircle(game->renderer, dotX, instructY + 50, dotSize);
    }
    
    // Spawn particles occasionally for visual effect - warm tones (dust/motes)
    if (rand() % 100 < 2) {
        Uint8 r = (Uint8)(180 + rand() % 75);
        Uint8 g = (Uint8)(140 + rand() % 60);
        Uint8 b = (Uint8)(100 + rand() % 50);
        SpawnParticle(game, (float)(rand() % game->window_width), (float)(rand() % game->window_height), r, g, b);
    }

    SDL_RenderPresent(game->renderer);
}

// Render win screen
void renderWin(Game *game) {
    // Clear screen with warm brown background
    SDL_SetRenderDrawColor(game->renderer, 30, 25, 20, 255);
    SDL_RenderClear(game->renderer);
    
    // Draw elegant space background with particles
    DrawSpaceBackground(game, false);
    
    float totalTime = SDL_GetTicks() / 1000.0f;
    float breathe = sinf(totalTime * 1.2f) * 0.15f + 0.85f;
    float gridShift = fmodf(totalTime * 15.0f, 30.0f);
    float pulse = sinf(totalTime * 1.5f) * 0.3f + 0.7f;
    
    // Grid background pattern - warehouse floor tiles
    SDL_SetRenderDrawBlendMode(game->renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(game->renderer, 50, 35, 25, 30);
    for (int x = 0; x < game->window_width; x += 30) {
        float offsetX = x - gridShift;
        if (offsetX >= 0 && offsetX < game->window_width) {
            SDL_RenderLine(game->renderer, offsetX, 0, offsetX, game->window_height);
        }
    }
    for (int y = 0; y < game->window_height; y += 30) {
        SDL_RenderLine(game->renderer, 0, y, game->window_width, y);
    }
    
    // Elegant win card with pixel-art borders
    float cardY = game->window_height / 2.0f - 150;
    float cardWidth = 500;
    float cardHeight = 300;
    float cardX = game->window_width / 2.0f - cardWidth / 2.0f;
    float cornerSize = 25;
    
    // Shadow
    SDL_SetRenderDrawColor(game->renderer, 0, 0, 0, 100);
    SDL_FRect shadow = {cardX + 5, cardY + 5, cardWidth, cardHeight};
    SDL_RenderFillRect(game->renderer, &shadow);
    
    // Background - warm beige/tan
    SDL_SetRenderDrawColor(game->renderer, 45, 38, 32, 240);
    SDL_FRect cardBg = {cardX + cornerSize, cardY, cardWidth - cornerSize*2, cardHeight};
    SDL_RenderFillRect(game->renderer, &cardBg);
    SDL_FRect cardBgV = {cardX, cardY + cornerSize, cornerSize, cardHeight - cornerSize*2};
    SDL_RenderFillRect(game->renderer, &cardBgV);
    SDL_FRect cardBgV2 = {cardX + cardWidth - cornerSize, cardY + cornerSize, cornerSize, cardHeight - cornerSize*2};
    SDL_RenderFillRect(game->renderer, &cardBgV2);
    
    // Border - golden/green (success color) with breathing effect
    SDL_SetRenderDrawColor(game->renderer, 180, 220, 140, (Uint8)(220 * breathe));
    for (int i = 0; i < 5; i++) {
        SDL_RenderLine(game->renderer, cardX + cornerSize, cardY - i, cardX + cardWidth - cornerSize, cardY - i);
        SDL_RenderLine(game->renderer, cardX + cornerSize, cardY + cardHeight + i, cardX + cardWidth - cornerSize, cardY + cardHeight + i);
        SDL_RenderLine(game->renderer, cardX - i, cardY + cornerSize, cardX - i, cardY + cardHeight - cornerSize);
        SDL_RenderLine(game->renderer, cardX + cardWidth + i, cardY + cornerSize, cardX + cardWidth + i, cardY + cardHeight - cornerSize);
    }
    
    // Pixel-art corners
    for (int i = 0; i < 5; i++) {
        SDL_RenderLine(game->renderer, cardX + cornerSize/2 - i, cardY + cornerSize/2, cardX + cornerSize - i, cardY);
        SDL_RenderLine(game->renderer, cardX + cornerSize/2, cardY + cornerSize/2 - i, cardX, cardY + cornerSize - i);
        SDL_RenderLine(game->renderer, cardX + cardWidth - cornerSize/2 + i, cardY + cornerSize/2, cardX + cardWidth - cornerSize + i, cardY);
        SDL_RenderLine(game->renderer, cardX + cardWidth - cornerSize/2, cardY + cornerSize/2 - i, cardX + cardWidth, cardY + cornerSize - i);
        SDL_RenderLine(game->renderer, cardX + cornerSize/2 - i, cardY + cardHeight - cornerSize/2, cardX + cornerSize - i, cardY + cardHeight);
        SDL_RenderLine(game->renderer, cardX + cornerSize/2, cardY + cardHeight - cornerSize/2 + i, cardX, cardY + cardHeight - cornerSize + i);
        SDL_RenderLine(game->renderer, cardX + cardWidth - cornerSize/2 + i, cardY + cardHeight - cornerSize/2, cardX + cardWidth - cornerSize + i, cardY + cardHeight);
        SDL_RenderLine(game->renderer, cardX + cardWidth - cornerSize/2, cardY + cardHeight - cornerSize/2 + i, cardX + cardWidth, cardY + cardHeight - cornerSize + i);
    }
    
    // "YOU WIN!" title with color wave effect
    float titleY = cardY + 60;
    float colorWave = sinf(totalTime * 1.5f) * 0.5f + 0.5f;
    const char *winText = "YOU WIN!";
    float winTextWidth = strlen(winText) * 6 * 5.0f;
    float winCenterX = cardX + cardWidth / 2.0f - winTextWidth / 2.0f;
    
    // Title shadow
    SDL_SetRenderDrawColor(game->renderer, 15, 10, 5, 220);
    DrawMatrixText(game->renderer, winText, winCenterX + 4, titleY + 4, 5.0f);
    
    // Title with warm golden color wave
    Uint8 baseR = (Uint8)(180 + colorWave * 40);
    Uint8 baseG = (Uint8)(200 + colorWave * 55);
    Uint8 baseB = (Uint8)(120 + colorWave * 50);
    SDL_SetRenderDrawColor(game->renderer, baseR, baseG, baseB, 255);
    DrawMatrixText(game->renderer, winText, winCenterX, titleY + 2, 5.0f);
    
    Uint8 topR = (Uint8)(220 + colorWave * 35);
    Uint8 topG = (Uint8)(240 + colorWave * 15);
    Uint8 topB = (Uint8)(160 + colorWave * 40);
    SDL_SetRenderDrawColor(game->renderer, topR, topG, topB, 255);
    DrawMatrixText(game->renderer, winText, winCenterX, titleY, 5.0f);
    
    float lightIntensity = 160 + (60 * breathe);
    Uint8 lightR = (Uint8)(255);
    Uint8 lightG = (Uint8)(255);
    Uint8 lightB = (Uint8)(200 + colorWave * 55);
    SDL_SetRenderDrawColor(game->renderer, lightR, lightG, lightB, (Uint8)lightIntensity);
    DrawMatrixText(game->renderer, winText, winCenterX - 1, titleY - 1, 5.0f);
    
    // Subtitle message
    float subtitleY = cardY + 140;
    SDL_SetRenderDrawColor(game->renderer, 240, 230, 200, 255);
    const char* subtitle = "LEVEL COMPLETE!";
    float subtitleWidth = strlen(subtitle) * 6 * 3.0f;
    DrawMatrixText(game->renderer, subtitle, cardX + cardWidth/2.0f - subtitleWidth/2.0f, subtitleY, 3.0f);
    
    // Instructions
    float instructY = cardY + 200;
    SDL_SetRenderDrawColor(game->renderer, 200, 170, 140, (Uint8)(200 * pulse));
    const char* instr = "PRESS ESC/RETURN TO MENU";
    float instrWidth = strlen(instr) * 6 * 2.2f;
    DrawMatrixText(game->renderer, instr, cardX + cardWidth/2.0f - instrWidth/2.0f, instructY, 2.2f);
    
    // Animated dots
    for (int i = 0; i < 3; i++) {
        float dotX = cardX + cardWidth/2.0f - 20 + i * 20;
        float dotSize = sinf(totalTime * 2.5f + i * 0.8f) * 1.5f + 2.5f;
        SDL_SetRenderDrawColor(game->renderer, 180, 220, 140, (Uint8)(150 * pulse));
        FillCircle(game->renderer, dotX, instructY + 35, dotSize);
    }
    
    // Spawn celebration particles - golden/green
    if (rand() % 30 < 3) {
        Uint8 r = (Uint8)(200 + rand() % 55);
        Uint8 g = (Uint8)(220 + rand() % 35);
        Uint8 b = (Uint8)(140 + rand() % 60);
        SpawnParticle(game, 
                      (float)(cardX + rand() % (int)cardWidth), 
                      (float)(cardY + rand() % (int)cardHeight), 
                      r, g, b);
    }

    SDL_RenderPresent(game->renderer);
}

// Render game
void renderGame(Game *game) {
    // Clear screen with dark background
    SDL_SetRenderDrawColor(game->renderer, 50, 50, 60, 255);
    SDL_RenderClear(game->renderer);

    Level *level = &game->current_level;
    
    // Calculate scaled tile size
    float scaled_tile_size = TILE_SIZE * game->level_scale;

    // Render level tiles
    for (int y = 0; y < level->height; y++) {
        for (int x = 0; x < level->width; x++) {
            int tile = level->tiles[y][x];
            
            SDL_FRect rect = {
                (float)(game->level_offset_x + x * scaled_tile_size),
                (float)(game->level_offset_y + y * scaled_tile_size),
                scaled_tile_size,
                scaled_tile_size
            };

            // Draw floor first (always present unless wall)
            if (!(tile & TILE_WALL)) {
                if (tile & TILE_TARGET) {
                    SDL_SetRenderDrawColor(game->renderer, 60, 100, 60, 255);
                } else {
                    SDL_SetRenderDrawColor(game->renderer, 80, 80, 90, 255);
                }
                SDL_RenderFillRect(game->renderer, &rect);
            }

            // Draw wall
            if (tile & TILE_WALL) {
                SDL_SetRenderDrawColor(game->renderer, 120, 80, 60, 255);
                SDL_RenderFillRect(game->renderer, &rect);
            }

            // Draw target marker - make it very obvious with bright green
            if (tile & TILE_TARGET && !(tile & TILE_BOX)) {
                float padding = 4.0f * game->level_scale;
                // Draw bright green background
                SDL_FRect target_bg = {
                    rect.x + padding,
                    rect.y + padding,
                    scaled_tile_size - padding * 2.0f,
                    scaled_tile_size - padding * 2.0f
                };
                SDL_SetRenderDrawColor(game->renderer, 60, 180, 60, 255);
                SDL_RenderFillRect(game->renderer, &target_bg);
                
                // Draw brighter inner square
                float inner_padding = 8.0f * game->level_scale;
                SDL_FRect target_inner = {
                    rect.x + inner_padding,
                    rect.y + inner_padding,
                    scaled_tile_size - inner_padding * 2.0f,
                    scaled_tile_size - inner_padding * 2.0f
                };
                SDL_SetRenderDrawColor(game->renderer, 100, 255, 100, 255);
                SDL_RenderFillRect(game->renderer, &target_inner);
                
                // Draw X pattern in center for clarity
                float center_x = rect.x + scaled_tile_size / 2.0f;
                float center_y = rect.y + scaled_tile_size / 2.0f;
                float x_size = (scaled_tile_size - 24.0f * game->level_scale) / 2.0f;
                float line_thickness = 3.0f * game->level_scale;
                // Diagonal line 1
                SDL_FRect x_line1 = {center_x - x_size/2, center_y - line_thickness/2, x_size, line_thickness};
                SDL_SetRenderDrawColor(game->renderer, 40, 120, 40, 255);
                SDL_RenderFillRect(game->renderer, &x_line1);
                // Diagonal line 2 (perpendicular)
                SDL_FRect x_line2 = {center_x - line_thickness/2, center_y - x_size/2, line_thickness, x_size};
                SDL_RenderFillRect(game->renderer, &x_line2);
            }

            // Draw box
            if (tile & TILE_BOX) {
                float box_padding = 3.0f * game->level_scale;
                SDL_FRect box_rect = {
                    rect.x + box_padding,
                    rect.y + box_padding,
                    scaled_tile_size - box_padding * 2.0f,
                    scaled_tile_size - box_padding * 2.0f
                };
                if (tile & TILE_TARGET) {
                    // Box on target - bright golden/yellow color
                    SDL_SetRenderDrawColor(game->renderer, 255, 220, 60, 255);
                } else {
                    // Regular box - dark brown/orange
                    SDL_SetRenderDrawColor(game->renderer, 180, 100, 50, 255);
                }
                SDL_RenderFillRect(game->renderer, &box_rect);
                // Draw highlight/border on box
                float highlight_padding = 2.0f * game->level_scale;
                SDL_FRect box_highlight = {
                    box_rect.x + highlight_padding,
                    box_rect.y + highlight_padding,
                    box_rect.w - highlight_padding * 2.0f,
                    box_rect.h - highlight_padding * 2.0f
                };
                if (tile & TILE_TARGET) {
                    SDL_SetRenderDrawColor(game->renderer, 255, 240, 150, 255);
                } else {
                    SDL_SetRenderDrawColor(game->renderer, 220, 140, 70, 255);
                }
                SDL_RenderFillRect(game->renderer, &box_highlight);
            }

            // Draw player
            if (x == level->player_x && y == level->player_y) {
                float player_padding = 4.0f * game->level_scale;
                SDL_FRect player_rect = {
                    rect.x + player_padding,
                    rect.y + player_padding,
                    scaled_tile_size - player_padding * 2.0f,
                    scaled_tile_size - player_padding * 2.0f
                };
                SDL_SetRenderDrawColor(game->renderer, 100, 150, 255, 255);
                SDL_RenderFillRect(game->renderer, &player_rect);
            }
        }
    }

    // Draw goal/legend at bottom of screen
    float legend_y = (float)(game->window_height - 80);
    SDL_FRect legend_bg = {
        10.0f,
        legend_y,
        (float)(game->window_width - 20),
        70.0f
    };
    SDL_SetRenderDrawColor(game->renderer, 30, 30, 40, 200);
    SDL_RenderFillRect(game->renderer, &legend_bg);

    float leg_x = 20.0f;
    float leg_item_size = 30.0f;
    float leg_spacing = 100.0f;
    float leg_center_y = legend_y + 35.0f;

    // Player (blue)
    SDL_FRect leg_player = {leg_x, leg_center_y - leg_item_size / 2.0f, leg_item_size, leg_item_size};
    SDL_SetRenderDrawColor(game->renderer, 100, 150, 255, 255);
    SDL_RenderFillRect(game->renderer, &leg_player);

    // Box (orange)
    SDL_FRect leg_box = {leg_x + leg_spacing, leg_center_y - leg_item_size / 2.0f, leg_item_size, leg_item_size};
    SDL_SetRenderDrawColor(game->renderer, 180, 140, 80, 255);
    SDL_RenderFillRect(game->renderer, &leg_box);

    // Target (green square on green background)
    SDL_FRect leg_target_bg = {leg_x + leg_spacing * 2, leg_center_y - leg_item_size / 2.0f, leg_item_size, leg_item_size};
    SDL_SetRenderDrawColor(game->renderer, 60, 100, 60, 255);
    SDL_RenderFillRect(game->renderer, &leg_target_bg);
    SDL_FRect leg_target = {leg_x + leg_spacing * 2 + 8.0f, leg_center_y - leg_item_size / 2.0f + 8.0f, leg_item_size - 16.0f, leg_item_size - 16.0f};
    SDL_SetRenderDrawColor(game->renderer, 100, 200, 100, 255);
    SDL_RenderFillRect(game->renderer, &leg_target);

    // Goal: Box on Target (golden box on green)
    SDL_FRect leg_goal_bg = {leg_x + leg_spacing * 3, leg_center_y - leg_item_size / 2.0f, leg_item_size, leg_item_size};
    SDL_SetRenderDrawColor(game->renderer, 60, 100, 60, 255);
    SDL_RenderFillRect(game->renderer, &leg_goal_bg);
    SDL_FRect leg_goal = {leg_x + leg_spacing * 3 + 6.0f, leg_center_y - leg_item_size / 2.0f + 6.0f, leg_item_size - 12.0f, leg_item_size - 12.0f};
    SDL_SetRenderDrawColor(game->renderer, 200, 180, 100, 255);
    SDL_RenderFillRect(game->renderer, &leg_goal);

    // Goal indicator arrow or separator
    SDL_FRect separator = {leg_x + leg_spacing * 4, leg_center_y - 2.0f, 40.0f, 4.0f};
    SDL_SetRenderDrawColor(game->renderer, 150, 150, 150, 255);
    SDL_RenderFillRect(game->renderer, &separator);

    // Show goal text area (visual indicator)
    SDL_FRect goal_indicator = {
        leg_x + leg_spacing * 4 + 50.0f,
        leg_center_y - 15.0f,
        200.0f,
        30.0f
    };
    SDL_SetRenderDrawColor(game->renderer, 80, 150, 80, 255);
    SDL_RenderFillRect(game->renderer, &goal_indicator);
    // Inner rectangle to show "goal"
    SDL_FRect goal_inner = {
        goal_indicator.x + 5.0f,
        goal_indicator.y + 5.0f,
        goal_indicator.w - 10.0f,
        goal_indicator.h - 10.0f
    };
    SDL_SetRenderDrawColor(game->renderer, 100, 200, 100, 255);
    SDL_RenderFillRect(game->renderer, &goal_inner);

    SDL_RenderPresent(game->renderer);
}

// Main game loop
int main(int argc, char *argv[]) {
    Game game = {0};
    
    // Initialize random seed
    srand((unsigned int)time(NULL));
    
    // Initialize SDL
    if (!initSDL(&game)) {
        return 1;
    }

    // Initialize game state
    game.state = STATE_MENU;
    game.difficulty = DIFFICULTY_EASY;
    game.menu_selection = 0; // Start with easy selected
    game.level_scale = 1.0f; // Initialize scale factor

    // Main loop
    while (game.state != STATE_QUIT) {
        handleInput(&game);
        updateGame(&game);

        // Render based on current state
        switch (game.state) {
            case STATE_MENU:
                renderMenu(&game);
                break;
            case STATE_GAME:
                renderGame(&game);
                break;
            case STATE_WIN:
                renderWin(&game);
                break;
            default:
                break;
        }

        // Small delay to prevent excessive CPU usage
        SDL_Delay(16); // ~60 FPS
    }

    cleanup(&game);
    return 0;
}

#ifdef _WIN32
// Windows entry point
int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow) {
    (void)hInstance;
    (void)hPrevInstance;
    (void)lpCmdLine;
    (void)nCmdShow;
    
    // Game doesn't use command line arguments, so pass empty args
    return main(0, NULL);
}
#endif