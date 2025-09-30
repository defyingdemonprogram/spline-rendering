#include <stdio.h>
#include <stdbool.h>
#include <stdlib.h>
#include <math.h>
#include <assert.h>
#include <raylib.h>
#include <raymath.h>


#define WIDTH_FACTOR 4
#define HEIGHT_FACTOR 3
#define WINDOWS_FACTOR 200
#define WINDOW_WIDTH (WIDTH_FACTOR*WINDOWS_FACTOR)
#define WINDOW_HEIGHT (HEIGHT_FACTOR*WINDOWS_FACTOR)
#define GRID_FACTOR 20
#define GRID_WIDTH (WIDTH_FACTOR*GRID_FACTOR)
#define GRID_HEIGHT (HEIGHT_FACTOR*GRID_FACTOR)
#define CELL_WIDTH (WINDOW_WIDTH/GRID_WIDTH)
#define CELL_HEIGHT (WINDOW_HEIGHT/GRID_HEIGHT)
#define CELL_SCALE 0.4


#define DA_INIT_CAPACITY 256

/* ------------------------------------------------------------------ */
/*  Dynamic array helper (macro)                                      */
/* ------------------------------------------------------------------ */
#define da_append(da, item)                                                              \
    do {                                                                                 \
        if ((da)->count >= (da)->capacity) {                                             \
            (da)->capacity = (da)->capacity == 0 ? DA_INIT_CAPACITY : (da)->capacity*2;  \
            (da)->items = realloc((da)->items, (da)->capacity*sizeof(*(da)->items));     \
            assert((da)->items != NULL && "Buy more RAM lol");                           \
        }                                                                                \
                                                                                         \
        (da)->items[(da)->count++] = (item);                                             \
    } while (0)

#define da_free(da)                     \
    do {                                \
        free((da)->items);              \
        (da)->items = NULL;             \
        (da)->count = 0;                \
        (da)->capacity = 0;             \
    } while (0)
static bool grid[GRID_HEIGHT][GRID_WIDTH] = {0};

void display_grid(void) {
    for (size_t y = 0; y < GRID_HEIGHT; ++y) {
        for (size_t x = 0; x < GRID_WIDTH; ++x) {
            if (!grid[y][x]) continue;
            Vector2 marker_position = {x*CELL_WIDTH, y*CELL_HEIGHT};
            Vector2 cell_size       = {CELL_WIDTH, CELL_HEIGHT};
            Vector2 marker_size     = Vector2Scale(cell_size, CELL_SCALE);
            marker_position         = Vector2Add(marker_position, Vector2Scale(cell_size, 0.5));
            marker_position         = Vector2Subtract(marker_position, Vector2Scale(marker_size, 0.5));
            DrawRectangleV(marker_position, marker_size, RED);
        }
    }
}

typedef struct {
    Vector2 *items;
    size_t count;
    size_t capacity;
} Spline;

static Spline spline = { 0 };
static int dragging = -1;

void render_spline_into_grid(void) {
    // Clear grid first
    for (size_t y = 0; y < GRID_HEIGHT; ++y) {
        for (size_t x = 0; x < GRID_WIDTH; ++x) {
            grid[y][x] = false;
        }
    }

    if (spline.count < 3) return;  // Need at least 3 points for a spline segment

    for (size_t row = 0; row < GRID_HEIGHT; ++row) {
        
        for (size_t col = 0; col < GRID_WIDTH; ++col) {
            int winding = 0;
            float x = (col + 0.5f)*CELL_WIDTH;
            float y = (row + 0.5f)*CELL_HEIGHT;

            for (size_t i = 0; i < spline.count; ++i) {
                Vector2 p0 = spline.items[i];
                Vector2 p1 = spline.items[(i+1)%spline.count];
                Vector2 p2 = spline.items[(i+2)%spline.count];

                // Quadratic Bezier: B(t) = (1-t)^2*p0 + 2*(1-t)*t*p1 + t^2*p2
                // Expanded: B(t) = p0 + 2*t*(p1-p0) + t^2*(p0-2*p1+p2)
                // By(t) = p0.y + 2*t*(p1.y-p0.y) + t^2*(p0.y-2*p1.y+p2.y)
                // Setting By(t) = y and solving for t:
                // a*t^2 + b*t + c = 0
                float a = p0.y - 2.0f*p1.y + p2.y;
                float b = 2.0f*(p1.y - p0.y);
                float c = p0.y - y;

                if (fabsf(a) < 1e-6f) {
                    // Linear case: b*t + c = 0 -> t = -c/b
                    if (fabsf(b) < 1e-6f) continue;  // Both a and b near zero -> no solution or constant
                    float t = -c / b;
                    if (t >= 0.0f && t <= 1.0f) {
                        float bx = p0.x + 2.0f*t*(p1.x - p0.x) + t*t*(p0.x - 2.0f*p1.x + p2.x);
                        if (bx > x) {
                            if (b > 0.0f) winding++;
                            else if (b < 0.0f) winding--;
                        }
                    }
                    continue;
                }

                float D = b*b - 4.0f*a*c;
                if (D < 0.0f) continue; // No real roots

                float sqrtD = sqrtf(D);
                float t1 = (-b + sqrtD)/(2.0f*a);
                float t2 = (-b - sqrtD)/(2.0f*a);

                for (int j = 0; j < 2; ++j) {
                    float t = (j == 0) ? t1 : t2;
                    if (t < 0.0f || t > 1.0f) continue;  // Intersection is not on this segment
                    float bx = p0.x + 2.0f*t*(p1.x - p0.x) + t*t*(p0.x - 2.0f*p1.x + p2.x);
                    if (bx > x) {
                        // Derivative: B'(t) = 2*(p1-p0) + 2*t*(p0-2*p1+p2)
                        float dydt = 2.0f*(p1.y - p0.y) + 2.0f*t*(p0.y - 2.0f*p1.y + p2.y);
                        if (dydt > 0.0f) { // Convention: Upward crossing increments winding.
                            winding++;
                        } else if (dydt < 0.0f) { // Downward crossing decrements.
                            winding--;
                        }
                    }
                }
            }
            grid[row][col] = (winding != 0);
        }
    }
}

void edit_control_points(void)
{
    Vector2 mouse = GetMousePosition();

    for (size_t i = 0; i < spline.count; ++i) {
        Vector2 size = { 20, 20 };
        Vector2 control_point = spline.items[i];
        Vector2 pos = Vector2Subtract(control_point, Vector2Scale(size, 0.5f));

        bool hovered = CheckCollisionPointRec(mouse, (Rectangle){ pos.x, pos.y, size.x, size.y });

        if (hovered && IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) dragging = (int)i;
        DrawRectangleV(pos, size, hovered ? RED : BLUE);
    }

    if (IsMouseButtonReleased(MOUSE_LEFT_BUTTON)) dragging = -1;

    if (dragging >= 0) {
        spline.items[dragging] = mouse;
        render_spline_into_grid();
    } else if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) {
        da_append(&spline, mouse);
        render_spline_into_grid();
    }
}

int main() {
    InitWindow(WINDOW_WIDTH, WINDOW_HEIGHT, "Splines");
    SetTargetFPS(60);
    while (!WindowShouldClose()) {
        BeginDrawing();
        ClearBackground(GetColor(0x181818FF));
        if (IsKeyPressed(KEY_F2)) {
            da_free(&spline);
            for (size_t y = 0; y < GRID_HEIGHT; ++y) {
                for (size_t x = 0; x < GRID_WIDTH; ++x) {
                    grid[y][x] = false;
                }
            }
        }
        edit_control_points();
        display_grid();
        EndDrawing();
    }
    da_free(&spline);
    CloseWindow();
    return 0;
}