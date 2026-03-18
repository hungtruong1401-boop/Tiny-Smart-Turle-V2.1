#ifndef MAZE_H
#define MAZE_H

#include <stdint.h>
#include <stdbool.h>

/* ── Maze dimensions ── */
#define MAZE_WIDTH       16
#define MAZE_HEIGHT      16

/* ── Starting position ── */
#define STARTING_X       0
#define STARTING_Y       0

/* ── Goal area (center of 16x16) ── */
#define GOAL_X_MIN       7
#define GOAL_X_MAX       8
#define GOAL_Y_MIN       7
#define GOAL_Y_MAX       8

/* ── Flood fill sentinel ── */
#define FLOOD_NOT_SET    (-1)

/* ── Heading enum ── 
 *  NORTH = +Y, EAST = +X, SOUTH = -Y, WEST = -X
 *  Turn right : (heading + 1) % 4
 *  Turn left  : (heading + 3) % 4
 *  Turn 180   : (heading + 2) % 4
 */
typedef enum {
    NORTH = 0,
    EAST  = 1,
    SOUTH = 2,
    WEST  = 3
} Heading;

/* ══════════════════════════════════════════════
 *  Initialization
 * ══════════════════════════════════════════════ */

/* Reset all walls, flood, visited. Set boundary walls.
 * Place mouse at (STARTING_X, STARTING_Y) facing NORTH. */
void maze_init(void);

/* ══════════════════════════════════════════════
 *  Wall operations
 * ══════════════════════════════════════════════ */

/* Update walls around the current cell based on sensor readings.
 * Also marks the current cell as visited.
 * Parameters are the raw boolean sensor results:
 *   front = g_front_wall_present
 *   left  = g_left_wall_present
 *   right = g_right_wall_present                                */
void maze_update_walls(bool front, bool left, bool right);

/* Check whether a wall exists on the given side of cell (x,y). */
bool maze_has_wall(Heading dir, uint8_t x, uint8_t y);

/* ══════════════════════════════════════════════
 *  Mouse state updates
 *  (call AFTER the physical motion is complete)
 * ══════════════════════════════════════════════ */
void maze_turn_left(void);
void maze_turn_right(void);
void maze_turn_around(void);
void maze_step_forward(void);

/* ══════════════════════════════════════════════
 *  Mouse state queries
 * ══════════════════════════════════════════════ */
uint8_t maze_get_x(void);
uint8_t maze_get_y(void);
Heading maze_get_heading(void);

/* ══════════════════════════════════════════════
 *  Position queries
 * ══════════════════════════════════════════════ */
bool maze_at_goal(void);
bool maze_at_start(void);
bool maze_cell_visited(uint8_t x, uint8_t y);

/* ══════════════════════════════════════════════
 *  Flood fill
 * ══════════════════════════════════════════════ */

/* Run BFS flood fill.
 *   target_mode = 1 → flood toward GOAL (for searching / speed run)
 *   target_mode = 0 → flood toward START (for returning home)      */
void maze_flood_fill(uint8_t target_mode);

/* Read the flood value of any cell (-1 = unreachable). */
int16_t maze_get_flood(uint8_t x, uint8_t y);

/* ══════════════════════════════════════════════
 *  Decision making
 * ══════════════════════════════════════════════ */

/* Return the absolute heading that leads to the open neighbor
 * with the lowest flood value.
 * Tie-break priority: straight > left > right > back            */
Heading maze_best_direction(void);

/* Convert an absolute target heading to a relative turn:
 *   0 = straight, 1 = right, 2 = back (180), 3 = left          */
uint8_t maze_relative_turn(Heading target);

/* ══════════════════════════════════════════════
 *  Map printing (sends ASCII map via debug serial)
 * ══════════════════════════════════════════════ */

/* Non-blocking map print (state machine).
 * maze_print_map_start() — kick off a new print.
 * maze_print_map_tick()  — call from main loop every iteration.
 *   Sends one line every 50 ms via debug serial.
 *   Returns true when the entire map has been sent. */
void maze_print_map_start(void);
bool maze_print_map_tick(void);

/* ══════════════════════════════════════════════
 *  Flash persistence (last 1KB flash page)
 *  STM32F103C8: page 63 at 0x0800FC00
 *  Call only when robot is STATIONARY (flash write stalls CPU).
 * ══════════════════════════════════════════════ */

/* Check if a valid saved maze exists in flash. */
bool maze_flash_valid(void);

/* Save current walls + visited to flash.
 * Erases page first, then writes ~802 bytes. */
void maze_save_flash(void);

/* Load walls + visited from flash.
 * Resets mouse to (0,0) facing NORTH.
 * Does nothing if no valid data in flash. */
void maze_load_flash(void);

/* Erase the saved maze data (erases flash page). */
void maze_erase_flash(void);

/* ══════════════════════════════════════════════
 *  Speed-run path generation
 * ══════════════════════════════════════════════ */

/* Generate a raw path string from (0,0) to the goal.
 * Prerequisite: call maze_flood_fill(1) first.
 * Path starts with 'B', ends with 'S', null-terminated.
 *   'F' = forward, 'R' = right+forward, 'L' = left+forward, 'A' = 180+forward.
 * Returns string length (excluding null). */
uint8_t maze_make_path(char *path_buf, uint8_t buf_size);

/* ══════════════════════════════════════════════
 *  Smooth-turn path conversion
 * ══════════════════════════════════════════════ */

typedef enum {
    SM_BEGIN = 0,
    SM_STOP,
    SM_STR_F,       /* Straight full cell(s) — count = number of cells   */
    SM_STR_H,       /* Straight half cell    — center↔edge transition    */
    SM_TURN_RS,     /* Smooth right 90° arc  — edge to edge              */
    SM_TURN_LS,     /* Smooth left  90° arc  — edge to edge              */
    SM_SPIN_R,      /* In-place right 90°                                */
    SM_SPIN_L,      /* In-place left  90°                                */
    SM_SPIN_180     /* In-place 180°                                     */
} SmoothAction;

typedef struct {
    SmoothAction action;
    uint8_t      count;   /* SM_STR_F: number of full cells. Others: 1.  */
} SmoothSegment;

/* Convert a raw path string into smooth-turn segments.
 * Returns the number of segments written to segs[]. */
uint8_t maze_make_smooth_path(const char *raw_path,
                              SmoothSegment *segs, uint8_t max_segs);

#endif
