#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <SDL2/SDL.h>

#define main SDL_main
#define NUM_COLS 400
#define NUM_ROWS 300
#define WINDOW_WIDTH 1000
#define WINDOW_HEIGHT 720
#define MIN_CELL_SIZE 2
#define MAX_CELL_SIZE 12
#define TPS 10 // Ticks Per Second
#define FPS 60 // Frames Per Second
#define MS_PER_TICK (1000/TPS)
#define MS_PER_FRAME (1000/FPS)
#define MAX_SIM_UPDATES_PER_LOOP 30

typedef enum {
    DEAD = 0,
    ALIVE = 1
} Cell;

typedef enum {
    NONE,
    DRAW,
    DRAG
} MouseAction;

typedef struct {
    int32_t x;
    int32_t y;
} ClickedCell;

typedef struct {
    ClickedCell last_clicked_cell; // lcc
    Cell state_of_lcc;
    MouseAction mouse_action;
} MouseState;

typedef struct {
    uint8_t cell_size;
    uint32_t grid_width;
    uint32_t grid_height;
    int32_t x_offset;
    int32_t y_offset;
    int32_t max_x_offset;
    int32_t min_x_offset;
    int32_t max_y_offset;
    int32_t min_y_offset;
} RenderSettings;

typedef Cell State[NUM_ROWS][NUM_COLS];
typedef Cell StateRowBuffer[NUM_COLS];

void calculate_next_state(State state, StateRowBuffer *buffer1, StateRowBuffer *buffer2);
Cell calculate_next_cell_state(Cell state, uint8_t alive_neighbors);
uint8_t count_alive_neighbors(State state, StateRowBuffer buffer1, StateRowBuffer buffer2, int16_t x, int16_t y);
void update_cell_state(State state, int16_t x, int16_t y, Cell cell_state);
Cell get_cell_state(State grid, int16_t x, int16_t y);
Cell get_buffer_cell_state(StateRowBuffer buffer, int16_t x);
void clear_buffer(StateRowBuffer buffer);
void set_clicked_cell(ClickedCell *cc, int32_t x, int32_t y);
void offset_render_by(int32_t x, int32_t y);
void zoom_render_by(int32_t scroll);
void draw_grid(SDL_Renderer *renderer);
void draw_cells(SDL_Renderer *renderer, State state);
void clear_window(SDL_Renderer *renderer);

RenderSettings rs = {
    6,
    NUM_COLS * 6,
    NUM_ROWS * 6,
    0,
    0,
    abs(WINDOW_WIDTH - NUM_COLS * 6) + 200,
    -200,
    abs(WINDOW_HEIGHT - NUM_ROWS * 6) + 200,
    -200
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

    // the state of the last clicked cell
    // used for line drawing
    Cell clicked_on_state = DEAD;

    // current of cells and row buffers for updating the state
    State state = {DEAD};
    StateRowBuffer row_buffer_1 = {DEAD};
    StateRowBuffer row_buffer_2 = {DEAD};

    uint64_t frame_tick = SDL_GetTicks64();
    uint64_t tick_tick = SDL_GetTicks64();
    uint64_t current_tick = SDL_GetTicks64();

    // keeps the coordinates of the clicked cell
    ClickedCell cc = {
        0,
        0,
    };

    // mouse states
    bool drawing_cells = false;
    bool moving_grid = false;

    // simulation state
    bool simulation_paused = false;
    bool minimized = false;

    SDL_RenderPresent(renderer);

    SDL_Event event;
    bool close = false;
    while (!close) {
        current_tick = SDL_GetTicks();
        while (SDL_PollEvent(&event)) {
            switch (event.type) {
            case SDL_MOUSEBUTTONDOWN:
                if (event.button.button == SDL_BUTTON_LEFT) {
                    set_clicked_cell(&cc, event.button.x, event.button.y);
                    // hacky way of inverting the state of the cell because we know DEAD == 0 and ALIVE == 1
                    clicked_on_state = get_cell_state(state, cc.x, cc.y) ^ 1;
                    update_cell_state(state, cc.x, cc.y, clicked_on_state);
                    drawing_cells = true;
                } else if (event.button.button == SDL_BUTTON_RIGHT) {
                    moving_grid = true;
                }
            break;

            case SDL_MOUSEBUTTONUP:
                // stop drawing or moving grid
                if (event.button.button == SDL_BUTTON_LEFT) {
                    drawing_cells = false;
                } else if (event.button.button == SDL_BUTTON_RIGHT) {
                    moving_grid = false;
                }
            break;

            case SDL_MOUSEMOTION:
                if (drawing_cells) {
                    set_clicked_cell(&cc, event.motion.x, event.motion.y);
                    update_cell_state(state, cc.x, cc.y, clicked_on_state);
                } else if (moving_grid) {
                    offset_render_by(event.motion.xrel, event.motion.yrel);
                }
            break;

            case SDL_MOUSEWHEEL:
                zoom_render_by(event.wheel.y);
            break;

            case SDL_KEYDOWN:
                if (event.key.keysym.scancode == SDL_SCANCODE_SPACE) {
                    simulation_paused = !simulation_paused;
                }
            break;

            case SDL_WINDOWEVENT:
                if (event.window.event == SDL_WINDOWEVENT_MINIMIZED) {
                    minimized = true;
                } else if (event.window.event == SDL_WINDOWEVENT_MAXIMIZED || event.window.event == SDL_WINDOWEVENT_RESTORED) {
                    minimized = false;
                }
            break;

            case SDL_QUIT:
                close = true;
            break;

            default:
            break;
            }
        }
        if (minimized) {
            frame_tick = current_tick;
            tick_tick = current_tick;
            SDL_Delay(20);
            continue;
        }

        int simulation_updates = 0;
        while (current_tick - tick_tick > MS_PER_TICK && simulation_updates < MAX_SIM_UPDATES_PER_LOOP) {
            if (!simulation_paused) {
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
    // buffer 1 keeps track of the previous state of the row above the current row
    // buffer 2 keeps track of the previous state of the current row
    // they get swapped after each row
    for (int r = 0; r < NUM_ROWS; r++) {
        for (int c = 0; c < NUM_COLS; c++) {
            (*buffer2)[c] = state[r][c];
            uint8_t alive_neighbors = count_alive_neighbors(state, *buffer1, *buffer2, c, r);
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

uint8_t count_alive_neighbors(State state, StateRowBuffer buffer1, StateRowBuffer buffer2, int16_t x, int16_t y) {
    int8_t count = 0;
    if (x < 0 || y < 0 || x >= NUM_COLS || y >= NUM_ROWS) {
        return count;
    }
    // neighbors above the cell
    count += get_buffer_cell_state(buffer1, x - 1);
    count += get_buffer_cell_state(buffer1, x);
    count += get_buffer_cell_state(buffer1, x + 1);
    // neighbors left and right of cell
    count += get_buffer_cell_state(buffer2, x - 1);
    count += get_cell_state(state, x + 1, y);
    // neighbors cell below cell
    count += get_cell_state(state, x - 1, y + 1);
    count += get_cell_state(state, x, y + 1);
    count += get_cell_state(state, x + 1, y + 1);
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

Cell get_buffer_cell_state(StateRowBuffer buffer, int16_t x) {
    if (x < 0 || x >= NUM_COLS) {
        return DEAD;
    }
    return buffer[x];
}

void clear_buffer(StateRowBuffer buffer) {
    for (int x = 0; x < NUM_COLS; x++) {
        buffer[x] = DEAD;
    }
}

void draw_grid(SDL_Renderer *renderer) {
    uint16_t shade_of_grey = (70 / MAX_CELL_SIZE) * (rs.cell_size + 1);
    SDL_SetRenderDrawColor(renderer, shade_of_grey, shade_of_grey, shade_of_grey, 255);
    // draw horizontal lines
    for (int r = 0; r <= NUM_ROWS; r++) {
        SDL_RenderDrawLine(renderer,
                           -rs.x_offset,
                           r * rs.cell_size - rs.y_offset,
                           NUM_COLS * rs.cell_size - rs.x_offset,
                           r * rs.cell_size - rs.y_offset);
    }
    // draw vertical lines
    for (int c = 0; c <= NUM_COLS; c++) {
        SDL_RenderDrawLine(renderer,
                           c * rs.cell_size - rs.x_offset,
                           -rs.y_offset,
                           c * rs.cell_size - rs.x_offset,
                           NUM_ROWS * rs.cell_size - rs.y_offset);
    }
}

void draw_cells(SDL_Renderer *renderer, State state) {
    SDL_Rect cell = {0, 0, rs.cell_size - 1, rs.cell_size - 1};
    SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
    for (int r = 0; r < NUM_ROWS; r++) {
        for (int c = 0; c < NUM_COLS; c++) {
            cell.x = c * rs.cell_size + 1 - rs.x_offset;
            cell.y = r * rs.cell_size + 1 - rs.y_offset;
            if (state[r][c] == ALIVE) {
                SDL_RenderFillRect(renderer, &cell);
            }
        }
    }
}

void set_clicked_cell(ClickedCell *cc, int32_t x, int32_t y) {
    cc->x = (rs.x_offset + x) / rs.cell_size;
    cc->y = (rs.y_offset + y) / rs.cell_size;
}

void offset_render_by(int32_t x, int32_t y) {
    rs.x_offset -= x;
    rs.y_offset -= y;
    if (rs.x_offset > rs.max_x_offset) {
        rs.x_offset = rs.max_x_offset;
    }
    if (rs.x_offset < rs.min_x_offset) {
        rs.x_offset = rs.min_x_offset;
    }
    if (rs.y_offset > rs.max_y_offset) {
        rs.y_offset = rs.max_y_offset;
    }
    if (rs.y_offset < rs.min_y_offset) {
        rs.y_offset = rs.min_y_offset;
    }
}

void zoom_render_by(int32_t scroll) {
    rs.cell_size += scroll;
    if (rs.cell_size < MIN_CELL_SIZE) {
        rs.cell_size = MIN_CELL_SIZE;
    }
    if (rs.cell_size > MAX_CELL_SIZE) {
        rs.cell_size = MAX_CELL_SIZE;
    }
    rs.grid_width = NUM_COLS * rs.cell_size;
    rs.grid_height = NUM_ROWS * rs.cell_size;
    rs.max_x_offset = rs.grid_width - WINDOW_WIDTH + 200;
    rs.max_y_offset = rs.grid_height - WINDOW_HEIGHT + 200;
    offset_render_by(0, 0);
}

void clear_window(SDL_Renderer *renderer) {
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);
}
