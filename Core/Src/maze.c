#include "maze.h"
#include <string.h>
#include "stm32f1xx_hal.h"
#include "debug_serial.h"

/* ══════════════════════════════════════════════════════════════
 *  Static data — map
 * ══════════════════════════════════════════════════════════════ */

/*  h_walls[x][y] = 1 nghia la co tuong NGANG phia DUOI hang y,
 *  tai cot x.  Index y chay tu 0 (bien duoi) den MAZE_HEIGHT (bien tren).
 *
 *  v_walls[x][y] = 1 nghia la co tuong DOC phia TRAI cot x,
 *  tai hang y.  Index x chay tu 0 (bien trai) den MAZE_WIDTH (bien phai).
 */
static uint8_t h_walls[MAZE_WIDTH][MAZE_HEIGHT + 1];
static uint8_t v_walls[MAZE_WIDTH + 1][MAZE_HEIGHT];

/* Flood fill values.  -1 = chua tinh / khong toi duoc. */
static int16_t flood[MAZE_WIDTH][MAZE_HEIGHT];

/* 1 = da di qua va da scan tuong. */
static uint8_t visited[MAZE_WIDTH][MAZE_HEIGHT];

/* ══════════════════════════════════════════════════════════════
 *  Static data — mouse state
 * ══════════════════════════════════════════════════════════════ */
static uint8_t mouse_x;
static uint8_t mouse_y;
static Heading mouse_heading;

/* ══════════════════════════════════════════════════════════════
 *  BFS queue (dung cho flood fill)
 * ══════════════════════════════════════════════════════════════ */
typedef struct { uint8_t x; uint8_t y; } Coord;

#define QUEUE_SIZE  (MAZE_WIDTH * MAZE_HEIGHT)   /* 256 entries max */
static Coord    bfs_queue[QUEUE_SIZE];
static uint16_t q_head;
static uint16_t q_tail;
static uint16_t q_count;

static void q_reset(void) { q_head = 0; q_tail = 0; q_count = 0; }
static bool q_empty(void) { return q_count == 0; }

static void q_push(uint8_t x, uint8_t y)
{
    if (q_count >= QUEUE_SIZE) return;
    bfs_queue[q_tail].x = x;
    bfs_queue[q_tail].y = y;
    q_tail = (q_tail + 1) % QUEUE_SIZE;
    q_count++;
}

static Coord q_pop(void)
{
    Coord c = bfs_queue[q_head];
    q_head = (q_head + 1) % QUEUE_SIZE;
    q_count--;
    return c;
}

/* ══════════════════════════════════════════════════════════════
 *  Internal helpers
 * ══════════════════════════════════════════════════════════════ */

/* Ghi gia tri tuong (0 hoac 1) tai canh `dir` cua o (x,y). */
static void set_wall(Heading dir, uint8_t x, uint8_t y, uint8_t val)
{
    switch (dir) {
        case NORTH: h_walls[x][y + 1] = val; break;
        case EAST:  v_walls[x + 1][y] = val; break;
        case SOUTH: h_walls[x][y]     = val; break;
        case WEST:  v_walls[x][y]     = val; break;
    }
}

/* Lay toa do o ke ben theo huong `dir`.
 * Tra ve false neu vuot ra ngoai bien ban do. */
static bool get_neighbor(Heading dir, uint8_t x, uint8_t y,
                         uint8_t *nx, uint8_t *ny)
{
    switch (dir) {
        case NORTH:
            if (y >= MAZE_HEIGHT - 1) return false;
            *nx = x;     *ny = y + 1; return true;
        case EAST:
            if (x >= MAZE_WIDTH - 1)  return false;
            *nx = x + 1; *ny = y;     return true;
        case SOUTH:
            if (y == 0)               return false;
            *nx = x;     *ny = y - 1; return true;
        case WEST:
            if (x == 0)               return false;
            *nx = x - 1; *ny = y;     return true;
    }
    return false;
}

static bool is_goal(uint8_t x, uint8_t y)
{
    return (x >= GOAL_X_MIN && x <= GOAL_X_MAX &&
            y >= GOAL_Y_MIN && y <= GOAL_Y_MAX);
}

/* ══════════════════════════════════════════════════════════════
 *  Initialization
 * ══════════════════════════════════════════════════════════════ */

void maze_init(void)
{
    memset(h_walls, 0, sizeof(h_walls));
    memset(v_walls, 0, sizeof(v_walls));
    memset(flood,   0, sizeof(flood));
    memset(visited, 0, sizeof(visited));

    /* Dat tuong bien */
    for (uint8_t x = 0; x < MAZE_WIDTH; x++) {
        h_walls[x][0]           = 1;    /* bien duoi  (South) */
        h_walls[x][MAZE_HEIGHT] = 1;    /* bien tren  (North) */
    }
    for (uint8_t y = 0; y < MAZE_HEIGHT; y++) {
        v_walls[0][y]          = 1;     /* bien trai  (West)  */
        v_walls[MAZE_WIDTH][y] = 1;     /* bien phai  (East)  */
    }

    /* Vi tri va huong khoi tao */
    mouse_x       = STARTING_X;
    mouse_y       = STARTING_Y;
    mouse_heading = NORTH;
}

/* ══════════════════════════════════════════════════════════════
 *  Wall operations
 * ══════════════════════════════════════════════════════════════ */

void maze_update_walls(bool front, bool left, bool right)
{
    Heading front_dir = mouse_heading;
    Heading left_dir  = (Heading)((mouse_heading + 3) % 4);
    Heading right_dir = (Heading)((mouse_heading + 1) % 4);

    set_wall(front_dir, mouse_x, mouse_y, front ? 1 : 0);
    set_wall(left_dir,  mouse_x, mouse_y, left  ? 1 : 0);
    set_wall(right_dir, mouse_x, mouse_y, right ? 1 : 0);

    visited[mouse_x][mouse_y] = 1;
}

bool maze_has_wall(Heading dir, uint8_t x, uint8_t y)
{
    switch (dir) {
        case NORTH: return h_walls[x][y + 1] != 0;
        case EAST:  return v_walls[x + 1][y] != 0;
        case SOUTH: return h_walls[x][y]     != 0;
        case WEST:  return v_walls[x][y]     != 0;
    }
    return true;    /* mac dinh: coi nhu co tuong (an toan) */
}

/* ══════════════════════════════════════════════════════════════
 *  Mouse state updates
 * ══════════════════════════════════════════════════════════════ */

void maze_turn_left(void)
{
    mouse_heading = (Heading)((mouse_heading + 3) % 4);
}

void maze_turn_right(void)
{
    mouse_heading = (Heading)((mouse_heading + 1) % 4);
}

void maze_turn_around(void)
{
    mouse_heading = (Heading)((mouse_heading + 2) % 4);
}

void maze_step_forward(void)
{
    switch (mouse_heading) {
        case NORTH: if (mouse_y < MAZE_HEIGHT - 1) mouse_y++; break;
        case EAST:  if (mouse_x < MAZE_WIDTH  - 1) mouse_x++; break;
        case SOUTH: if (mouse_y > 0)               mouse_y--; break;
        case WEST:  if (mouse_x > 0)               mouse_x--; break;
    }
}

/* ══════════════════════════════════════════════════════════════
 *  Mouse state queries
 * ══════════════════════════════════════════════════════════════ */

uint8_t maze_get_x(void)       { return mouse_x; }
uint8_t maze_get_y(void)       { return mouse_y; }
Heading maze_get_heading(void) { return mouse_heading; }

/* ══════════════════════════════════════════════════════════════
 *  Position queries
 * ══════════════════════════════════════════════════════════════ */

bool maze_at_goal(void)
{
    return is_goal(mouse_x, mouse_y);
}

bool maze_at_start(void)
{
    return (mouse_x == STARTING_X && mouse_y == STARTING_Y);
}

bool maze_cell_visited(uint8_t x, uint8_t y)
{
    if (x >= MAZE_WIDTH || y >= MAZE_HEIGHT) return false;
    return visited[x][y] != 0;
}

/* ══════════════════════════════════════════════════════════════
 *  Flood fill  (BFS — moi o co cost = 1)
 * ══════════════════════════════════════════════════════════════ */

void maze_flood_fill(uint8_t target_mode)
{
    /* 1. Reset tat ca o ve FLOOD_NOT_SET */
    for (uint8_t x = 0; x < MAZE_WIDTH; x++)
        for (uint8_t y = 0; y < MAZE_HEIGHT; y++)
            flood[x][y] = FLOOD_NOT_SET;

    q_reset();

    /* 2. Dat seed cells */
    if (target_mode == 1) {
        /* Flood ve GOAL (dung khi tim duong tu start -> goal) */
        for (uint8_t x = GOAL_X_MIN; x <= GOAL_X_MAX; x++)
            for (uint8_t y = GOAL_Y_MIN; y <= GOAL_Y_MAX; y++) {
                flood[x][y] = 0;
                q_push(x, y);
            }
    } else {
        /* Flood ve START (dung khi quay ve nha) */
        flood[STARTING_X][STARTING_Y] = 0;
        q_push(STARTING_X, STARTING_Y);
    }

    /* 3. BFS mo rong */
    while (!q_empty()) {
        Coord c = q_pop();
        int16_t cur_val = flood[c.x][c.y];

        for (uint8_t d = 0; d < 4; d++) {
            Heading dir = (Heading)d;

            /* Co tuong -> khong di duoc */
            if (maze_has_wall(dir, c.x, c.y))
                continue;

            /* Lay toa do o ke ben */
            uint8_t nx, ny;
            if (!get_neighbor(dir, c.x, c.y, &nx, &ny))
                continue;

            /* Chua tinh -> gan gia tri */
            if (flood[nx][ny] == FLOOD_NOT_SET) {
                flood[nx][ny] = cur_val + 1;
                q_push(nx, ny);
            }
        }
    }
}

int16_t maze_get_flood(uint8_t x, uint8_t y)
{
    if (x >= MAZE_WIDTH || y >= MAZE_HEIGHT) return FLOOD_NOT_SET;
    return flood[x][y];
}

/* ══════════════════════════════════════════════════════════════
 *  Decision making
 * ══════════════════════════════════════════════════════════════ */

Heading maze_best_direction(void)
{
    /* Thu tu uu tien: di thang > re trai > re phai > quay dau.
     * Khi flood value bang nhau, huong co uu tien cao hon thang. */
    Heading priority[4];
    priority[0] = mouse_heading;                         /* straight */
    priority[1] = (Heading)((mouse_heading + 3) % 4);   /* left     */
    priority[2] = (Heading)((mouse_heading + 1) % 4);   /* right    */
    priority[3] = (Heading)((mouse_heading + 2) % 4);   /* back     */

    int16_t best_val = FLOOD_NOT_SET;
    Heading best_dir = priority[3];     /* fallback: quay dau */

    for (uint8_t i = 0; i < 4; i++) {
        Heading dir = priority[i];

        if (maze_has_wall(dir, mouse_x, mouse_y))
            continue;

        uint8_t nx, ny;
        if (!get_neighbor(dir, mouse_x, mouse_y, &nx, &ny))
            continue;

        int16_t val = flood[nx][ny];
        if (val == FLOOD_NOT_SET)
            continue;

        if (best_val == FLOOD_NOT_SET || val < best_val) {
            best_val = val;
            best_dir = dir;
        }
    }

    return best_dir;
}

uint8_t maze_relative_turn(Heading target)
{
    /* 0 = straight, 1 = right, 2 = back (180), 3 = left */
    return (uint8_t)((target - mouse_heading + 4) % 4);
}

/* ══════════════════════════════════════════════════════════════
 *  Map printing (ASCII art via debug serial)
 * ══════════════════════════════════════════════════════════════ */

/*  Output format (compact 1-char cells):
 *
 *  +-+-+-+-+       '+' = post
 *  |*|.  |.|       '-' = horizontal wall
 *  + +-+ + +       '|' = vertical wall
 *  |. .|. .|       ' ' = opening (no wall)
 *  +-+-+-+-+       '*' or '^>v<' = mouse + heading
 *                  '.' = visited cell
 *  33 chars per line for 16x16 maze.
 */

/* ── State machine for non-blocking print ── */
typedef enum {
    MP_IDLE,
    MP_HEADER,
    MP_HWALL,     /* sending horizontal wall line for _mp_y */
    MP_CELL,      /* sending cell body line for _mp_y       */
    MP_FOOTER
} MapPrintStep;

static MapPrintStep _mp_step;
static int          _mp_y;
static uint32_t     _mp_last_tick;

#define MP_INTERVAL_MS  50

void maze_print_map_start(void)
{
    _mp_step      = MP_HEADER;
    _mp_y         = MAZE_HEIGHT - 1;
    _mp_last_tick = HAL_GetTick() - MP_INTERVAL_MS;  /* send immediately */
}

bool maze_print_map_tick(void)
{
    if (_mp_step == MP_IDLE) return true;

    uint32_t now = HAL_GetTick();
    if (now - _mp_last_tick < MP_INTERVAL_MS) return false;
    _mp_last_tick = now;

    static const char hd_char[] = {'^', '>', 'v', '<'};
    char line[40];
    int  len;

    switch (_mp_step) {

    case MP_HEADER:
        debug_log_send("--- MAP ---\n", 12);
        _mp_step = MP_HWALL;
        break;

    case MP_HWALL: {
        int hy = _mp_y + 1;
        len = 0;
        for (int x = 0; x < MAZE_WIDTH; x++) {
            line[len++] = '+';
            line[len++] = h_walls[x][hy] ? '-' : ' ';
        }
        line[len++] = '+';
        line[len++] = '\n';
        debug_log_send(line, (uint16_t)len);

        if (_mp_y < 0)
            _mp_step = MP_FOOTER;   /* bottom boundary done */
        else
            _mp_step = MP_CELL;
        break;
    }

    case MP_CELL: {
        len = 0;
        for (int x = 0; x < MAZE_WIDTH; x++) {
            line[len++] = v_walls[x][_mp_y] ? '|' : ' ';
            if ((uint8_t)x == mouse_x && (uint8_t)_mp_y == mouse_y)
                line[len++] = hd_char[mouse_heading];
            else if (visited[x][_mp_y])
                line[len++] = '.';
            else
                line[len++] = ' ';
        }
        line[len++] = v_walls[MAZE_WIDTH][_mp_y] ? '|' : ' ';
        line[len++] = '\n';
        debug_log_send(line, (uint16_t)len);

        _mp_y--;
        _mp_step = MP_HWALL;
        break;
    }

    case MP_FOOTER:
        debug_log_send("--- END ---\n", 12);
        _mp_step = MP_IDLE;
        break;

    default:
        _mp_step = MP_IDLE;
        break;
    }

    return (_mp_step == MP_IDLE);
}

/* ══════════════════════════════════════════════════════════════
 *  Flash persistence
 *
 *  STM32F103C8 (medium-density): 64KB flash, page size = 1KB.
 *  We reserve the LAST page (page 63, address 0x0800FC00) for
 *  maze data storage.  The linker script must reduce FLASH
 *  length to 63K so program code never overlaps this page.
 *
 *  Layout in flash:
 *    Offset 0x000 : magic   (2 bytes)   0xA5A5
 *    Offset 0x002 : h_walls (272 bytes)
 *    Offset 0x112 : v_walls (272 bytes)
 *    Offset 0x222 : visited (256 bytes)
 *    Total: 802 bytes  (<  1024 page size)
 *
 *  Flash programming on Cortex-M3 stalls the CPU while in
 *  progress (code fetches from the same flash bank are blocked).
 *  Total write time ~20 ms.  Call only when robot is stationary.
 * ══════════════════════════════════════════════════════════════ */

#define MAZE_FLASH_PAGE_ADDR  ((uint32_t)0x0800FC00)
#define MAZE_FLASH_MAGIC      ((uint16_t)0xA5A5)

/* Write an array of bytes to flash as half-words.
 * *addr is advanced by the number of bytes rounded up to even. */
static void flash_write_array(uint32_t *addr,
                              const uint8_t *data, uint16_t len)
{
    for (uint16_t i = 0; i < len; i += 2) {
        uint16_t hw;
        if (i + 1 < len)
            hw = (uint16_t)data[i] | ((uint16_t)data[i + 1] << 8);
        else
            hw = (uint16_t)data[i];          /* last odd byte, pad 0 */
        HAL_FLASH_Program(FLASH_TYPEPROGRAM_HALFWORD, *addr, hw);
        *addr += 2;
    }
}

bool maze_flash_valid(void)
{
    return *(volatile uint16_t *)MAZE_FLASH_PAGE_ADDR == MAZE_FLASH_MAGIC;
}

void maze_save_flash(void)
{
    HAL_FLASH_Unlock();

    /* Erase the reserved page */
    FLASH_EraseInitTypeDef erase_cfg;
    erase_cfg.TypeErase   = FLASH_TYPEERASE_PAGES;
    erase_cfg.PageAddress = MAZE_FLASH_PAGE_ADDR;
    erase_cfg.NbPages     = 1;
    uint32_t page_error   = 0;

    if (HAL_FLASHEx_Erase(&erase_cfg, &page_error) != HAL_OK) {
        HAL_FLASH_Lock();
        return;
    }

    uint32_t addr = MAZE_FLASH_PAGE_ADDR;

    /* Magic word */
    HAL_FLASH_Program(FLASH_TYPEPROGRAM_HALFWORD, addr, MAZE_FLASH_MAGIC);
    addr += 2;

    /* Wall data + visited */
    flash_write_array(&addr, (const uint8_t *)h_walls, sizeof(h_walls));
    flash_write_array(&addr, (const uint8_t *)v_walls, sizeof(v_walls));
    flash_write_array(&addr, (const uint8_t *)visited, sizeof(visited));

    HAL_FLASH_Lock();
}

void maze_load_flash(void)
{
    if (!maze_flash_valid()) return;

    /* Flash is memory-mapped — just memcpy */
    const uint8_t *src = (const uint8_t *)(MAZE_FLASH_PAGE_ADDR + 2);

    memcpy(h_walls, src, sizeof(h_walls));
    src += sizeof(h_walls);

    memcpy(v_walls, src, sizeof(v_walls));
    src += sizeof(v_walls);

    memcpy(visited, src, sizeof(visited));

    /* Reset mouse to starting position */
    mouse_x       = STARTING_X;
    mouse_y       = STARTING_Y;
    mouse_heading = NORTH;
}

void maze_erase_flash(void)
{
    HAL_FLASH_Unlock();

    FLASH_EraseInitTypeDef erase_cfg;
    erase_cfg.TypeErase   = FLASH_TYPEERASE_PAGES;
    erase_cfg.PageAddress = MAZE_FLASH_PAGE_ADDR;
    erase_cfg.NbPages     = 1;
    uint32_t page_error   = 0;
    HAL_FLASHEx_Erase(&erase_cfg, &page_error);

    HAL_FLASH_Lock();
}

/* ══════════════════════════════════════════════════════════════
 *  Speed-run path generation
 *
 *  Traces the flood-fill gradient from (0,0) NORTH to the goal.
 *  Does NOT modify the global mouse state.
 * ══════════════════════════════════════════════════════════════ */

uint8_t maze_make_path(char *path_buf, uint8_t buf_size)
{
    if (buf_size < 3) return 0;

    uint8_t px = STARTING_X;
    uint8_t py = STARTING_Y;
    Heading ph = NORTH;
    uint8_t len = 0;

    path_buf[len++] = 'B';

    while (!is_goal(px, py)) {
        if (len >= buf_size - 2) break;       /* room for 'S' + '\0' */

        /* Priority: straight > left > right > back */
        Heading prio[4];
        prio[0] = ph;                                  /* straight */
        prio[1] = (Heading)((ph + 3) % 4);             /* left     */
        prio[2] = (Heading)((ph + 1) % 4);             /* right    */
        prio[3] = (Heading)((ph + 2) % 4);             /* back     */

        int16_t best_val = FLOOD_NOT_SET;
        Heading best_dir = prio[3];

        for (uint8_t i = 0; i < 4; i++) {
            if (maze_has_wall(prio[i], px, py)) continue;
            uint8_t nx, ny;
            if (!get_neighbor(prio[i], px, py, &nx, &ny)) continue;
            int16_t v = flood[nx][ny];
            if (v == FLOOD_NOT_SET) continue;
            if (best_val == FLOOD_NOT_SET || v < best_val) {
                best_val = v;
                best_dir = prio[i];
            }
        }

        /* Relative turn: 0=straight 1=right 2=back 3=left */
        uint8_t rel = (uint8_t)((best_dir - ph + 4) % 4);
        static const char rel_char[4] = { 'F', 'R', 'A', 'L' };
        path_buf[len++] = rel_char[rel];

        /* Advance virtual mouse */
        ph = best_dir;
        uint8_t nx, ny;
        if (get_neighbor(ph, px, py, &nx, &ny)) {
            px = nx;
            py = ny;
        }
    }

    path_buf[len++] = 'S';
    path_buf[len]   = '\0';
    return len;
}

/* ══════════════════════════════════════════════════════════════
 *  Smooth-turn path conversion
 *
 *  Index-marching algorithm with pending_f counter and in_smooth
 *  flag.  Lookahead for chained smooth turns is handled by
 *  tracking the shared 'F' between consecutive FRF / FLF
 *  patterns through the pending_f counter (see explanation at
 *  bottom of this section).
 * ══════════════════════════════════════════════════════════════ */

/* Emit one segment (bounds-checked). Returns new seg_count. */
static uint8_t emit_seg(SmoothSegment *segs, uint8_t idx,
                        uint8_t max, SmoothAction act, uint8_t cnt)
{
    if (idx < max) {
        segs[idx].action = act;
        segs[idx].count  = cnt;
        return idx + 1;
    }
    return idx;
}

/* Flush pending_f straight cells when leaving a smooth chain
 * or reaching end-of-path.  Returns updated seg_count. */
static uint8_t flush_straights(SmoothSegment *segs, uint8_t n,
                               uint8_t max, uint8_t pending_f,
                               bool in_smooth)
{
    if (in_smooth) {
        if (pending_f >= 1) {
            n = emit_seg(segs, n, max, SM_STR_H, 1);       /* exit half */
            if (pending_f > 1)
                n = emit_seg(segs, n, max, SM_STR_F, pending_f - 1);
        }
    } else {
        if (pending_f > 0)
            n = emit_seg(segs, n, max, SM_STR_F, pending_f);
    }
    return n;
}

uint8_t maze_make_smooth_path(const char *raw_path,
                              SmoothSegment *segs, uint8_t max_segs)
{
    uint8_t n  = 0;           /* segment count        */
    uint8_t pf = 0;           /* pending F counter    */
    bool    sm = false;       /* in smooth-turn chain */

    for (uint8_t i = 0; raw_path[i] != '\0'; i++) {
        char c = raw_path[i];

        /* ── Begin ── */
        if (c == 'B') {
            n = emit_seg(segs, n, max_segs, SM_BEGIN, 1);
            continue;
        }

        /* ── Stop ── */
        if (c == 'S') {
            n = flush_straights(segs, n, max_segs, pf, sm);
            n = emit_seg(segs, n, max_segs, SM_STOP, 1);
            break;
        }

        /* ── Forward ── */
        if (c == 'F') {
            pf++;
            continue;
        }

        /* ── Right / Left turn ── */
        if (c == 'R' || c == 'L') {
            bool can_smooth = (pf >= 1) && (raw_path[i + 1] == 'F');

            if (can_smooth) {
                if (!sm) {
                    /* Entering smooth chain from center */
                    if (pf > 1)
                        n = emit_seg(segs, n, max_segs, SM_STR_F, pf - 1);
                    n = emit_seg(segs, n, max_segs, SM_STR_H, 1);  /* entry */
                } else {
                    /* Already in chain — handle gap between arcs */
                    if (pf == 1) {
                        /* Shared F: absorbed (edge → next edge) */
                    } else if (pf >= 2) {
                        n = emit_seg(segs, n, max_segs, SM_STR_H, 1); /* exit */
                        if (pf > 2)
                            n = emit_seg(segs, n, max_segs, SM_STR_F, pf - 2);
                        n = emit_seg(segs, n, max_segs, SM_STR_H, 1); /* entry */
                    }
                }

                /* Emit the smooth arc */
                n = emit_seg(segs, n, max_segs,
                             (c == 'R') ? SM_TURN_RS : SM_TURN_LS, 1);
                pf = 0;
                sm = true;

            } else {
                /* Cannot smooth — fall back to in-place spin */
                n  = flush_straights(segs, n, max_segs, pf, sm);
                pf = 0;
                sm = false;
                n  = emit_seg(segs, n, max_segs,
                              (c == 'R') ? SM_SPIN_R : SM_SPIN_L, 1);
            }
            continue;
        }

        /* ── 180° turn ── */
        if (c == 'A') {
            n  = flush_straights(segs, n, max_segs, pf, sm);
            pf = 0;
            sm = false;
            n  = emit_seg(segs, n, max_segs, SM_SPIN_180, 1);
            pf = 1;   /* 'A' includes one forward step */
            continue;
        }
    }

    return n;
}
