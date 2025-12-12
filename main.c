#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <SDL2/SDL.h>

#define main SDL_main
#define NUM_COLS 400
#define NUM_ROWS 300
#define DEAD 0
#define ALIVE 1
#define WINDOW_WIDTH 1000
#define WINDOW_HEIGHT 720
#define MIN_CELL_SIZE 2
#define MAX_CELL_SIZE 12
#define TPS 10 // Ticks Per Second
#define FPS 60 // Frames Per Second
#define MS_PER_TICK (1000/TPS)
#define MS_PER_FRAME (1000/FPS)
#define MAX_SIM_UPDATES_PER_LOOP 30

typedef uint8_t Cell;

typedef enum {
    QUIT, // Quits the program
    MINIMIZED, // Stops simulation and rendering, slows down the main loop
    PAUSED, // Stops simulation
    RUNNING // Default state
} GameState;

typedef enum {
    NONE,
    DRAW,
    DRAG
} MouseAction;

typedef struct {
    int c; // Column
    int r; // Row
} CellPosition;

typedef struct {
    int x;
    int y;
    MouseAction action;
} MouseState;

typedef struct {
    int cell_size; // Includes left grid line (true cell size is cell_size - 1)
    int grid_width;
    int grid_height;
    int x_offset;
    int y_offset;
    int max_x_offset;
    int min_x_offset;
    int max_y_offset;
    int min_y_offset;
} RenderSettings;

typedef Cell State[NUM_ROWS][NUM_COLS];
typedef Cell StateRowBuffer[NUM_COLS];

void calculate_next_state(State state, StateRowBuffer *buffer1, StateRowBuffer *buffer2);
Cell calculate_next_cell_state(Cell state, int alive_neighbors);
int count_alive_neighbors(State state, StateRowBuffer buffer1, StateRowBuffer buffer2, int c, int r);
void update_cell_state(State state, int c, int r, Cell cell_state);
Cell get_cell_state(State grid, int c, int r);
Cell get_buffer_cell_state(StateRowBuffer buffer, int r);
void clear_buffer(StateRowBuffer buffer);
void set_clicked_cell(CellPosition *cc, int x, int y);
void offset_render_by(int x, int y);
void zoom_render_by(int scroll);
void draw_grid(SDL_Renderer *renderer);
void draw_cells(SDL_Renderer *renderer, State state);
void clear_window(SDL_Renderer *renderer);

RenderSettings render_state = {
    6,
    NUM_COLS * 6,
    NUM_ROWS * 6,
    0,
    0,
    abs(WINDOW_WIDTH - NUM_COLS * 6) + 400,
    -400,
    abs(WINDOW_HEIGHT - NUM_ROWS * 6) + 400,
    -400
};

MouseState mouse_state = {
    0,
    0,
    NONE
};

int main(int argc, char **argv) {
    SDL_Window *window;
    SDL_Renderer *renderer;
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        printf("Could not init SDL");
        return 1;
    }
    window = SDL_CreateWindow(
        "Conway's Game of Life", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        WINDOW_WIDTH, WINDOW_HEIGHT, 0
    );
    renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);

    // The state of the last clicked cell
    // Used for line drawing
    Cell clicked_on_state = DEAD;

    // Current of cells and row buffers for updating the state
    State state = {DEAD};
    StateRowBuffer row_buffer_1 = {DEAD};
    StateRowBuffer row_buffer_2 = {DEAD};

    uint32_t frame_tick = SDL_GetTicks();
    uint32_t tick_tick = SDL_GetTicks();
    uint32_t current_tick = SDL_GetTicks();

    // Keeps the coordinates of the clicked cell
    CellPosition cc = {
        0,
        0,
    };

    GameState game_state = RUNNING;

    SDL_RenderPresent(renderer);

    SDL_Event event;
    while (game_state != QUIT) {
        current_tick = SDL_GetTicks();
        while (SDL_PollEvent(&event)) {
            switch (event.type) {
            case SDL_MOUSEBUTTONDOWN:
                if (event.button.button == SDL_BUTTON_LEFT) {
                    set_clicked_cell(&cc, event.button.x, event.button.y);
                    // hacky way of inverting the state of the cell because we know DEAD == 0 and ALIVE == 1
                    clicked_on_state = get_cell_state(state, cc.c, cc.r) ^ 1;
                    update_cell_state(state, cc.c, cc.r, clicked_on_state);
                    mouse_state.action = DRAW;
                } else if (event.button.button == SDL_BUTTON_RIGHT) {
                    mouse_state.action = DRAG;
                }
            break;

            case SDL_MOUSEBUTTONUP:
                // Stop drawing or moving grid
                mouse_state.action = NONE;
            break;

            case SDL_MOUSEMOTION:
                mouse_state.x = event.motion.x;
                mouse_state.y = event.motion.y;
                if (mouse_state.action == DRAW) {
                    set_clicked_cell(&cc, event.motion.x, event.motion.y);
                    update_cell_state(state, cc.c, cc.r, clicked_on_state);
                } else if (mouse_state.action == DRAG) {
                    offset_render_by(event.motion.xrel, event.motion.yrel);
                }
            break;

            case SDL_MOUSEWHEEL:
                zoom_render_by(event.wheel.y);
            break;

            case SDL_KEYDOWN:
                if (event.key.keysym.scancode == SDL_SCANCODE_SPACE) {
                    if (game_state == RUNNING) {
                        game_state = PAUSED;
                    } else if (game_state == PAUSED) {
                        game_state = RUNNING;
                    }
                }
            break;

            case SDL_WINDOWEVENT:
                if (event.window.event == SDL_WINDOWEVENT_MINIMIZED) {
                    game_state = MINIMIZED;
                } else if (event.window.event == SDL_WINDOWEVENT_MAXIMIZED || event.window.event == SDL_WINDOWEVENT_RESTORED) {
                    game_state = RUNNING;
                }
            break;

            case SDL_QUIT:
                game_state = QUIT;
            break;

            default:
            break;
            }
        }
        if (game_state == MINIMIZED) {
            frame_tick = current_tick;
            tick_tick = current_tick;
            SDL_Delay(20);
            continue;
        }

        int simulation_updates = 0;
        while (current_tick - tick_tick > MS_PER_TICK && simulation_updates < MAX_SIM_UPDATES_PER_LOOP) {
            if (game_state != PAUSED) {
                simulation_updates++;
                calculate_next_state(state, &row_buffer_1, &row_buffer_2);
                clear_buffer(row_buffer_1);
                clear_buffer(row_buffer_2);
            }
            tick_tick += MS_PER_TICK;
        }

        while (current_tick - frame_tick > MS_PER_FRAME) {
            clear_window(renderer);
            draw_grid(renderer);
            draw_cells(renderer, state);
            SDL_RenderPresent(renderer);
            frame_tick += MS_PER_FRAME;
        }
    }
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    return 0;
}

void calculate_next_state(State state, StateRowBuffer *buffer1, StateRowBuffer *buffer2) {
    // buffer1 keeps track of the previous state of the row above the current row
    // buffer2 keeps track of the previous state of the current row
    // they get swapped after a row is updated
    for (int r = 0; r < NUM_ROWS; r++) {
        for (int c = 0; c < NUM_COLS; c++) {
            (*buffer2)[c] = state[r][c];
            int alive_neighbors = count_alive_neighbors(state, *buffer1, *buffer2, c, r);
            if (state[r][c] == ALIVE) {
                state[r][c] = alive_neighbors >= 2 && alive_neighbors <= 3 ? ALIVE : DEAD;
            } else if (state[r][c] == DEAD) {
                state[r][c] = alive_neighbors == 3 ? ALIVE : DEAD;
            }
        }
        StateRowBuffer *tmp = buffer1;
        buffer1 = buffer2;
        buffer2 = tmp;
    }
}

int count_alive_neighbors(State state, StateRowBuffer buffer1, StateRowBuffer buffer2, int c, int r) {
    int count = 0;
    if (c < 0 || r < 0 || c >= NUM_COLS || r >= NUM_ROWS) {
        return count;
    }
    // neighbors above the cell
    count += get_buffer_cell_state(buffer1, c - 1);
    count += get_buffer_cell_state(buffer1, c);
    count += get_buffer_cell_state(buffer1, c + 1);
    // neighbors left and right of cell
    count += get_buffer_cell_state(buffer2, c - 1);
    count += get_cell_state(state, c + 1, r);
    // neighbors cell below cell
    count += get_cell_state(state, c - 1, r + 1);
    count += get_cell_state(state, c, r + 1);
    count += get_cell_state(state, c + 1, r + 1);
    return count;
}

void update_cell_state(State state, int c, int r, Cell cell_state) {
    if (c < 0 || r < 0 || c >= NUM_COLS || r >= NUM_ROWS) {
        return;
    }
    state[r][c] = cell_state;
}

Cell get_cell_state(State state, int c, int r) {
    if (c < 0 || r < 0 || c >= NUM_COLS || r >= NUM_ROWS) {
        return DEAD;
    }
    return state[r][c];
}

Cell get_buffer_cell_state(StateRowBuffer buffer, int c) {
    if (c < 0 || c >= NUM_COLS) {
        return DEAD;
    }
    return buffer[c];
}

void clear_buffer(StateRowBuffer buffer) {
    for (int c = 0; c < NUM_COLS; c++) {
        buffer[c] = DEAD;
    }
}

void draw_grid(SDL_Renderer *renderer) {
    unsigned int shade_of_grey = (70 / MAX_CELL_SIZE) * (render_state.cell_size + 1);
    SDL_SetRenderDrawColor(renderer, shade_of_grey, shade_of_grey, shade_of_grey, 255);
    // draw horizontal lines
    for (int r = 0; r <= NUM_ROWS; r++) {
        SDL_RenderDrawLine(renderer,
                           -render_state.x_offset,
                           r * render_state.cell_size - render_state.y_offset,
                           NUM_COLS * render_state.cell_size - render_state.x_offset,
                           r * render_state.cell_size - render_state.y_offset);
    }
    // draw vertical lines
    for (int c = 0; c <= NUM_COLS; c++) {
        SDL_RenderDrawLine(renderer,
                           c * render_state.cell_size - render_state.x_offset,
                           -render_state.y_offset,
                           c * render_state.cell_size - render_state.x_offset,
                           NUM_ROWS * render_state.cell_size - render_state.y_offset);
    }
}

void draw_cells(SDL_Renderer *renderer, State state) {
    // remove one pixel from cells width and height because of grid lines
    SDL_Rect cell = {0, 0, render_state.cell_size - 1, render_state.cell_size - 1};
    SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
    for (int r = 0; r < NUM_ROWS; r++) {
        for (int c = 0; c < NUM_COLS; c++) {
            cell.x = c * render_state.cell_size + 1 - render_state.x_offset;
            cell.y = r * render_state.cell_size + 1 - render_state.y_offset;
            if (state[r][c] == ALIVE) {
                SDL_RenderFillRect(renderer, &cell);
            }
        }
    }
}

void set_clicked_cell(CellPosition *cc, int x, int y) {
    cc->c = (render_state.x_offset + x) / render_state.cell_size;
    cc->r = (render_state.y_offset + y) / render_state.cell_size;
}

void offset_render_by(int x, int y) {
    render_state.x_offset -= x;
    render_state.y_offset -= y;
    if (render_state.x_offset > render_state.max_x_offset) {
        render_state.x_offset = render_state.max_x_offset;
    }
    if (render_state.x_offset < render_state.min_x_offset) {
        render_state.x_offset = render_state.min_x_offset;
    }
    if (render_state.y_offset > render_state.max_y_offset) {
        render_state.y_offset = render_state.max_y_offset;
    }
    if (render_state.y_offset < render_state.min_y_offset) {
        render_state.y_offset = render_state.min_y_offset;
    }
}

void zoom_render_by(int scroll) {
    int old_cell_size = render_state.cell_size;
    render_state.cell_size += scroll;
    if (render_state.cell_size < MIN_CELL_SIZE) {
        render_state.cell_size = MIN_CELL_SIZE;
    }
    if (render_state.cell_size > MAX_CELL_SIZE) {
        render_state.cell_size = MAX_CELL_SIZE;
    }
    if (old_cell_size == render_state.cell_size) {
        return;
    }
    render_state.grid_width = NUM_COLS * render_state.cell_size;
    render_state.grid_height = NUM_ROWS * render_state.cell_size;

    // the idea is to keep the same number of cells above and to the left of the cursor after zooming in or out
    // this allows to zoom on the cell the cursor is pointing to
    render_state.x_offset += scroll * (mouse_state.x + render_state.x_offset) / old_cell_size;
    render_state.y_offset += scroll * (mouse_state.y + render_state.y_offset) / old_cell_size;
    
    render_state.max_x_offset = render_state.grid_width - WINDOW_WIDTH + 400;
    render_state.max_y_offset = render_state.grid_height - WINDOW_HEIGHT + 400;
    offset_render_by(0, 0);
}

void clear_window(SDL_Renderer *renderer) {
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);
}
