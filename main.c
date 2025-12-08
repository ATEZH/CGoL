#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <SDL2/SDL.h>

#define main SDL_main
#define NUM_ROWS 110
#define NUM_COLS 240
#define TPS 10 // Ticks Per Second
#define FPS 60 // Frames Per Second
#define MS_PER_TICK (1000/TPS)
#define MS_PER_FRAME (1000/FPS)

typedef struct {
    int16_t x;
    int16_t y;
    int16_t x_offset;
    int16_t y_offset;
} ClickCell;

typedef enum {
    DEAD,
    ALIVE
} Cell;

typedef Cell State[NUM_ROWS][NUM_COLS];

void calculate_next_state(State current_state, State next_state);
Cell calculate_next_cell_state(Cell state, uint8_t alive_neighbors);
uint8_t count_alive_neighbors(State state, int16_t x, int16_t y);
void update_cell_state(State state, int16_t x, int16_t y, Cell cell_state);
Cell get_cell_state(State grid, int16_t x, int16_t y);
void draw_grid(SDL_Renderer *renderer, int16_t x_offset, int16_t y_offset);
void draw_cells(SDL_Renderer *renderer, State state, int16_t x_offset, int16_t y_offset);
void clear_window(SDL_Renderer *renderer);

uint8_t CELL_SIZE = 6;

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
    State current_state = {DEAD};
    State next_state = {DEAD};

    State *cs = &current_state;
    State *ns = &next_state;

    uint64_t frame_tick = SDL_GetTicks64();
    uint64_t tick_tick = SDL_GetTicks64();
    uint64_t current_tick = SDL_GetTicks64();

    ClickCell cc = {0, 0, 0, 0};

    int16_t x_offset = 0;
    int16_t y_offset = 0;
    int16_t max_x_offset = 500;
    int16_t min_x_offset = 0;
    int16_t max_y_offset = 500;
    int16_t min_y_offset = 0;

    bool drawing_cells = false;
    bool moving_grid = false;
    bool simulation_paused = false;

    SDL_RenderPresent(renderer);

    SDL_Event event;
    bool close = false;
    while (!close) {
        current_tick = SDL_GetTicks();
        while (SDL_PollEvent(&event)) {
            switch (event.type) {
            case SDL_MOUSEBUTTONDOWN:
                if (event.button.button == SDL_BUTTON_LEFT) {
                    cc.x = (event.button.x + cc.x_offset) / CELL_SIZE;
                    cc.y = (event.button.y + cc.y_offset) / CELL_SIZE;
                    clicked_on_state = get_cell_state(*cs, cc.x, cc.y) ^ 1;
                    update_cell_state(*cs, cc.x, cc.y, clicked_on_state);
                    drawing_cells = true;
                } else if (event.button.button == SDL_BUTTON_RIGHT) {
                    moving_grid = true;
                }
            break;

            case SDL_MOUSEBUTTONUP:
                if (event.button.button == SDL_BUTTON_LEFT) {
                    drawing_cells = false;
                } else if (event.button.button == SDL_BUTTON_RIGHT) {
                    moving_grid = false;
                }
            break;

            case SDL_MOUSEMOTION:
                if (drawing_cells) {
                    cc.x = (event.motion.x + cc.x_offset) / CELL_SIZE;
                    cc.y = (event.motion.y + cc.y_offset) / CELL_SIZE;
                    update_cell_state(*cs, cc.x, cc.y, clicked_on_state);
                } else if (moving_grid) {
                    cc.x_offset -= event.motion.xrel;
                    cc.y_offset -= event.motion.yrel;
                    if (cc.x_offset > max_x_offset) {
                        cc.x_offset = max_x_offset;
                    }
                    if (cc.x_offset < min_x_offset) {
                        cc.x_offset = min_x_offset;
                    }
                    if (cc.y_offset > max_y_offset) {
                        cc.y_offset = max_y_offset;
                    }
                    if (cc.y_offset < min_y_offset) {
                        cc.y_offset = min_y_offset;
                    }
                }
            break;

            case SDL_MOUSEWHEEL:
                
            break;

            case SDL_KEYDOWN:
                if (event.key.keysym.scancode == SDL_SCANCODE_SPACE) {
                    simulation_paused = !simulation_paused;
                }
            break;

            case SDL_QUIT:
                close = true;
            break;

            default:
            break;
            }
        }

        while (current_tick - frame_tick > MS_PER_FRAME) {
            clear_window(renderer);
            draw_grid(renderer, cc.x_offset, cc.y_offset);
            draw_cells(renderer, *cs, cc.x_offset, cc.y_offset);
            SDL_RenderPresent(renderer);
            frame_tick += MS_PER_FRAME;
        }

        while (current_tick - tick_tick > MS_PER_TICK) {
            if (!simulation_paused) {
                calculate_next_state(*cs, *ns);
                State *tmp = cs;
                cs = ns;
                ns = tmp;
            }
            tick_tick += MS_PER_TICK;
        }
    }
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    return 0;
}

void calculate_next_state(State current_state, State next_state) {
    for (int16_t r = 0; r < NUM_ROWS; r++) {
        for (int16_t c = 0; c < NUM_COLS; c++) {
            uint8_t alive_neighbors = count_alive_neighbors(current_state, c, r);
            if (current_state[r][c] == ALIVE) {
                next_state[r][c] = alive_neighbors >= 2 && alive_neighbors <= 3 ? ALIVE : DEAD;
            } else if (current_state[r][c] == DEAD) {
                next_state[r][c] = alive_neighbors == 3 ? ALIVE : DEAD;
            }
        }
    }
}

uint8_t count_alive_neighbors(State state, int16_t x, int16_t y) {
    int8_t count = 0;
    if (x < 0 || y < 0 || x >= NUM_COLS || y >= NUM_ROWS) {
        return count;
    }
    for (int32_t ny = y - 1; ny <= y + 1; ny++) {
        for (int32_t nx = x - 1; nx <= x + 1; nx++) {
            if (nx < 0 || nx >= NUM_COLS || ny < 0 || ny >= NUM_ROWS || (nx == x && ny == y)) continue;
            count += get_cell_state(state, nx, ny);
        }
    }
    return count;
}

void update_cell_state(State state, int16_t x, int16_t y, Cell cell_state) {
    if (x < 0 || y < 0 || x >= NUM_COLS || y >= NUM_ROWS) {
        return;
    }
    state[y][x] = cell_state;
}

Cell get_cell_state(State state, int16_t x, int16_t y) {
    if (x < 0 || y < 0 || x >= NUM_COLS || y >= NUM_ROWS) {
        return DEAD;
    }
    return state[y][x];
}

void draw_grid(SDL_Renderer *renderer, int16_t x_offset, int16_t y_offset) {
    x_offset %= CELL_SIZE;
    y_offset %= CELL_SIZE;
    SDL_SetRenderDrawColor(renderer, 55, 55, 55, 255);
    // draw horizontal lines
    for (int16_t r = 0; r <= NUM_ROWS; r++) {
        SDL_RenderDrawLine(renderer, 0, r * CELL_SIZE - y_offset, NUM_COLS * CELL_SIZE, r * CELL_SIZE - y_offset);
    }
    // draw vertical lines
    for (int16_t c = 0; c <= NUM_COLS; c++) {
        SDL_RenderDrawLine(renderer, c * CELL_SIZE - x_offset, 0, c * CELL_SIZE - x_offset, NUM_COLS * CELL_SIZE);
    }
}

void draw_cells(SDL_Renderer *renderer, State state, int16_t x_offset, int16_t y_offset) {
    SDL_Rect cell = {0, 0, CELL_SIZE - 1, CELL_SIZE - 1};
    SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
    for (int16_t r = 0; r < NUM_ROWS; r++) {
        for (int16_t c = 0; c < NUM_COLS; c++) {
            cell.x = c * CELL_SIZE + 1 - x_offset;
            cell.y = r * CELL_SIZE + 1 - y_offset;
            if (state[r][c] == ALIVE) {
                SDL_RenderFillRect(renderer, &cell);
            }
        }
    }
}

void clear_window(SDL_Renderer *renderer) {
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);
}
