/* test_smooth_path.c — Desktop verification for maze_make_smooth_path()
 * Compile: gcc -o test_smooth_path test_smooth_path.c -Wall
 * Run:     ./test_smooth_path
 */
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>

/* ── Copy the types from maze.h ── */
typedef enum {
    SM_BEGIN = 0, SM_STOP, SM_STR_F, SM_STR_H,
    SM_TURN_RS, SM_TURN_LS, SM_SPIN_R, SM_SPIN_L, SM_SPIN_180
} SmoothAction;

typedef struct {
    SmoothAction action;
    uint8_t      count;
} SmoothSegment;

/* ── Copy the implementation (standalone, no HAL deps) ── */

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

static uint8_t flush_straights(SmoothSegment *segs, uint8_t n,
                               uint8_t max, uint8_t pending_f,
                               bool in_smooth)
{
    if (in_smooth) {
        if (pending_f >= 1) {
            n = emit_seg(segs, n, max, SM_STR_H, 1);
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
    uint8_t n  = 0;
    uint8_t pf = 0;
    bool    sm = false;

    for (uint8_t i = 0; raw_path[i] != '\0'; i++) {
        char c = raw_path[i];

        if (c == 'B') { n = emit_seg(segs, n, max_segs, SM_BEGIN, 1); continue; }

        if (c == 'S') {
            n = flush_straights(segs, n, max_segs, pf, sm);
            n = emit_seg(segs, n, max_segs, SM_STOP, 1);
            break;
        }

        if (c == 'F') { pf++; continue; }

        if (c == 'R' || c == 'L') {
            bool can_smooth = (pf >= 1) && (raw_path[i + 1] == 'F');

            if (can_smooth) {
                if (!sm) {
                    if (pf > 1) n = emit_seg(segs, n, max_segs, SM_STR_F, pf - 1);
                    n = emit_seg(segs, n, max_segs, SM_STR_H, 1);
                } else {
                    if (pf == 1) { /* absorbed */ }
                    else if (pf >= 2) {
                        n = emit_seg(segs, n, max_segs, SM_STR_H, 1);
                        if (pf > 2) n = emit_seg(segs, n, max_segs, SM_STR_F, pf - 2);
                        n = emit_seg(segs, n, max_segs, SM_STR_H, 1);
                    }
                }
                n = emit_seg(segs, n, max_segs,
                             (c == 'R') ? SM_TURN_RS : SM_TURN_LS, 1);
                pf = 0; sm = true;
            } else {
                n = flush_straights(segs, n, max_segs, pf, sm);
                pf = 0; sm = false;
                n = emit_seg(segs, n, max_segs,
                             (c == 'R') ? SM_SPIN_R : SM_SPIN_L, 1);
            }
            continue;
        }

        if (c == 'A') {
            n = flush_straights(segs, n, max_segs, pf, sm);
            pf = 0; sm = false;
            n = emit_seg(segs, n, max_segs, SM_SPIN_180, 1);
            pf = 1;
            continue;
        }
    }
    return n;
}

/* ── Pretty-print helpers ── */
static const char *action_name(SmoothAction a) {
    static const char *names[] = {
        "BEGIN", "STOP", "STR_F", "STR_H",
        "TURN_RS", "TURN_LS", "SPIN_R", "SPIN_L", "SPIN_180"
    };
    return (a <= SM_SPIN_180) ? names[a] : "???";
}

static void print_segs(const SmoothSegment *segs, uint8_t n) {
    for (uint8_t i = 0; i < n; i++) {
        if (segs[i].action == SM_STR_F)
            printf("  %s(%d)", action_name(segs[i].action), segs[i].count);
        else
            printf("  %s", action_name(segs[i].action));
    }
    printf("\n");
}

static bool seg_eq(SmoothSegment a, SmoothSegment b) {
    return a.action == b.action && a.count == b.count;
}

#define S(act)       { act, 1 }
#define SF(cnt)      { SM_STR_F, cnt }

static int run_test(const char *label, const char *raw,
                    const SmoothSegment *expected, uint8_t exp_n)
{
    SmoothSegment segs[32];
    uint8_t n = maze_make_smooth_path(raw, segs, 32);

    bool ok = (n == exp_n);
    if (ok) {
        for (uint8_t i = 0; i < n; i++) {
            if (!seg_eq(segs[i], expected[i])) { ok = false; break; }
        }
    }

    printf("[%s] %s: \"%s\"\n", ok ? "PASS" : "FAIL", label, raw);
    if (!ok) {
        printf("  Expected (%d):", exp_n);
        print_segs(expected, exp_n);
        printf("  Got      (%d):", n);
        print_segs(segs, n);
    }
    return ok ? 0 : 1;
}

int main(void)
{
    int fails = 0;

    /* 1. BFFFRFFFS → BEGIN, STR_F(2), STR_H, TURN_RS, STR_H, STR_F(2), STOP */
    {
        SmoothSegment exp[] = { S(SM_BEGIN), SF(2), S(SM_STR_H),
            S(SM_TURN_RS), S(SM_STR_H), SF(2), S(SM_STOP) };
        fails += run_test("3F-R-3F", "BFFFRFFFS", exp, 7);
    }

    /* 2. BFRFLFS → BEGIN, STR_H, TURN_RS, TURN_LS, STR_H, STOP (chained) */
    {
        SmoothSegment exp[] = { S(SM_BEGIN), S(SM_STR_H),
            S(SM_TURN_RS), S(SM_TURN_LS), S(SM_STR_H), S(SM_STOP) };
        fails += run_test("Chain FRF-LF", "BFRFLFS", exp, 6);
    }

    /* 3. BFRFRFS → BEGIN, STR_H, TURN_RS, TURN_RS, STR_H, STOP */
    {
        SmoothSegment exp[] = { S(SM_BEGIN), S(SM_STR_H),
            S(SM_TURN_RS), S(SM_TURN_RS), S(SM_STR_H), S(SM_STOP) };
        fails += run_test("Chain FRF-RF", "BFRFRFS", exp, 6);
    }

    /* 4. BRFS → BEGIN, SPIN_R, STR_F(1), STOP (no F before R → fallback) */
    {
        SmoothSegment exp[] = { S(SM_BEGIN), S(SM_SPIN_R), SF(1), S(SM_STOP) };
        fails += run_test("No-F-before", "BRFS", exp, 4);
    }

    /* 5. BFRS → BEGIN, STR_F(1), SPIN_R, STOP (no F after R → fallback) */
    {
        SmoothSegment exp[] = { S(SM_BEGIN), SF(1), S(SM_SPIN_R), S(SM_STOP) };
        fails += run_test("No-F-after", "BFRS", exp, 4);
    }

    /* 6. Simple straight: BFFFS → BEGIN, STR_F(3), STOP */
    {
        SmoothSegment exp[] = { S(SM_BEGIN), SF(3), S(SM_STOP) };
        fails += run_test("Straight", "BFFFS", exp, 3);
    }

    /* 7. Single smooth: BFRFS → BEGIN, STR_H, TURN_RS, STR_H, STOP */
    {
        SmoothSegment exp[] = { S(SM_BEGIN), S(SM_STR_H),
            S(SM_TURN_RS), S(SM_STR_H), S(SM_STOP) };
        fails += run_test("Single FRF", "BFRFS", exp, 5);
    }

    /* 8. 180° turn: BAFS → BEGIN, SPIN_180, STR_F(2), STOP */
    {
        SmoothSegment exp[] = { S(SM_BEGIN), S(SM_SPIN_180), SF(2), S(SM_STOP) };
        fails += run_test("180-turn", "BAFS", exp, 4);
    }

    /* 9. Gap between smooth turns: BFRFFLFS */
    /*    STR_H, TURN_RS, STR_H, STR_H, TURN_LS, STR_H */
    {
        SmoothSegment exp[] = { S(SM_BEGIN), S(SM_STR_H),
            S(SM_TURN_RS), S(SM_STR_H), S(SM_STR_H),
            S(SM_TURN_LS), S(SM_STR_H), S(SM_STOP) };
        fails += run_test("Gap-2F", "BFRFFLFS", exp, 8);
    }

    printf("\n%d test(s) failed.\n", fails);
    return fails;
}
