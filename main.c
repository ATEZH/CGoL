#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <SDL2/SDL.h>

#define main SDL_main
#define CELL_SIZE 8
#define NUM_ROWS 90
#define NUM_COLS 140
#define FPS 20
#define MS_PER_FRAME (1000/FPS)

typedef struct {
    uint16_t x;
    uint16_t y;
} ClickCoordinates;

typedef enum {
    DEAD,
    ALIVE
} Cell;

void update_cell_state(Cell grid[NUM_ROWS][NUM_COLS], uint16_t x, uint16_t y, Cell state);
Cell get_cell_state(Cell grid[NUM_ROWS][NUM_COLS], uint16_t x, uint16_t y);
void draw_grid(SDL_Renderer *renderer);
void draw_cells(SDL_Renderer *renderer, Cell grid[NUM_ROWS][NUM_COLS]);
void clear_window(SDL_Renderer *renderer);

int main(int argc, char **argv) {
    SDL_Window *window;
    SDL_Renderer *renderer;
    if (SDL_Init(SDL_INIT_EVERYTHING) != 0) {
        printf("Could not init SDL");
        return 1;
    }
    window = SDL_CreateWindow(
        "Conway's Game of Life", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        NUM_COLS * CELL_SIZE, NUM_ROWS * CELL_SIZE, 0
    );
    renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);

    Cell clicked_on_state = DEAD;
    Cell current_state[NUM_ROWS][NUM_COLS] = {DEAD};
    Cell next_state[NUM_ROWS][NUM_COLS] = {DEAD};

    uint64_t prev_tick = SDL_GetTicks64();
    uint64_t current_tick = SDL_GetTicks64();

    ClickCoordinates cc = {0, 0};
    bool selection = false;

    draw_grid(renderer);
    SDL_RenderPresent(renderer);

    SDL_Event event;
    bool close = false;
    while (!close) {
        current_tick = SDL_GetTicks();
        while (SDL_PollEvent(&event)) {
            switch (event.type) {
                case SDL_MOUSEBUTTONDOWN:
                    cc.x = event.button.x;
                    cc.y = event.button.y;
                    clicked_on_state = get_cell_state(current_state, cc.x, cc.y) ^ 1;
                    update_cell_state(current_state, cc.x, cc.y, clicked_on_state);
                    selection = true;
                break;

                case SDL_MOUSEBUTTONUP:
                    selection = false;
                break;

                case SDL_MOUSEMOTION:
                    if (!selection) {
                        break;
                    }
                    cc.x = event.motion.x;
                    cc.y = event.motion.y;
                    update_cell_state(current_state, cc.x, cc.y, clicked_on_state);
                break;

                case SDL_QUIT:
                    close = true;
                break;

                default:
                break;
            }
        }

        while (current_tick - prev_tick > MS_PER_FRAME) {
            draw_cells(renderer, current_state);
            SDL_RenderPresent(renderer);
            prev_tick += MS_PER_FRAME;
        }
    }
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    return 0;
}

void update_cell_state(Cell grid[NUM_ROWS][NUM_COLS], uint16_t x, uint16_t y, Cell state) {
    x /= CELL_SIZE;
    y /= CELL_SIZE;
    if (x >= NUM_COLS || y >= NUM_ROWS) {
        return;
    }
    grid[y][x] = state;
}

Cell get_cell_state(Cell grid[NUM_ROWS][NUM_COLS], uint16_t x, uint16_t y) {
    x /= CELL_SIZE;
    y /= CELL_SIZE;
    if (x >= NUM_COLS || y >= NUM_ROWS) {
        return DEAD;
    }
    return grid[y][x];
}

void draw_grid(SDL_Renderer *renderer) {
    SDL_SetRenderDrawColor(renderer, 55, 55, 55, 255);
    for (uint16_t r = 0; r < NUM_ROWS; r++) {
        SDL_RenderDrawLine(renderer, 0, r * CELL_SIZE, NUM_COLS * CELL_SIZE, r * CELL_SIZE);
    }
    for (uint16_t c = 0; c < NUM_COLS; c++) {
        SDL_RenderDrawLine(renderer, c * CELL_SIZE, 0, c * CELL_SIZE, NUM_COLS * CELL_SIZE);
    }
}

void draw_cells(SDL_Renderer *renderer, Cell grid[NUM_ROWS][NUM_COLS]) {
    SDL_Rect cell = {0, 0, CELL_SIZE - 1, CELL_SIZE - 1};
    for (uint16_t r = 0; r < NUM_ROWS; r++) {
        for (uint16_t c = 0; c < NUM_COLS; c++) {
            cell.x = c * CELL_SIZE + 1;
            cell.y = r * CELL_SIZE + 1;
            if (grid[r][c] == ALIVE) {
                SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
            } else {
                SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
            }
            SDL_RenderFillRect(renderer, &cell);
        }
    }
}

void clear_window(SDL_Renderer *renderer) {
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);
}
