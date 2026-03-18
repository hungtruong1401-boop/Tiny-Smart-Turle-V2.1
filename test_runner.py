#!/usr/bin/env python3
import sys
sys.path.insert(0, r'd:\Tiny-Smart-Turle-V2-master (1)\Tiny-Smart-Turle-V2-master')

from enum import IntEnum

class SmoothAction(IntEnum):
    SM_BEGIN = 0
    SM_STOP = 1
    SM_STR_F = 2
    SM_STR_H = 3
    SM_TURN_RS = 4
    SM_TURN_LS = 5
    SM_SPIN_R = 6
    SM_SPIN_L = 7
    SM_SPIN_180 = 8

def action_name(a):
    names = ["BEGIN", "STOP", "STR_F", "STR_H", "TURN_RS", "TURN_LS", "SPIN_R", "SPIN_L", "SPIN_180"]
    return names[a] if a <= 8 else "???"

def maze_make_smooth_path(raw_path):
    segs = []
    n = 0
    pf = 0
    sm = False
    
    for i, c in enumerate(raw_path):
        if c == 'B':
            segs.append({'action': SmoothAction.SM_BEGIN, 'count': 1})
            n += 1
            continue
        
        if c == 'S':
            if sm:
                if pf >= 1:
                    segs.append({'action': SmoothAction.SM_STR_H, 'count': 1})
                    n += 1
                    if pf > 1:
                        segs.append({'action': SmoothAction.SM_STR_F, 'count': pf - 1})
                        n += 1
            else:
                if pf > 0:
                    segs.append({'action': SmoothAction.SM_STR_F, 'count': pf})
                    n += 1
            segs.append({'action': SmoothAction.SM_STOP, 'count': 1})
            n += 1
            break
        
        if c == 'F':
            pf += 1
            continue
        
        if c == 'R' or c == 'L':
            can_smooth = (pf >= 1) and (i + 1 < len(raw_path) and raw_path[i + 1] == 'F')
            
            if can_smooth:
                if not sm:
                    if pf > 1:
                        segs.append({'action': SmoothAction.SM_STR_F, 'count': pf - 1})
                        n += 1
                    segs.append({'action': SmoothAction.SM_STR_H, 'count': 1})
                    n += 1
                else:
                    if pf >= 2:
                        segs.append({'action': SmoothAction.SM_STR_H, 'count': 1})
                        n += 1
                        if pf > 2:
                            segs.append({'action': SmoothAction.SM_STR_F, 'count': pf - 2})
                            n += 1
                        segs.append({'action': SmoothAction.SM_STR_H, 'count': 1})
                        n += 1
                
                segs.append({'action': SmoothAction.SM_TURN_RS if c == 'R' else SmoothAction.SM_TURN_LS, 'count': 1})
                n += 1
                pf = 0
                sm = True
            else:
                if sm:
                    if pf >= 1:
                        segs.append({'action': SmoothAction.SM_STR_H, 'count': 1})
                        n += 1
                        if pf > 1:
                            segs.append({'action': SmoothAction.SM_STR_F, 'count': pf - 1})
                            n += 1
                else:
                    if pf > 0:
                        segs.append({'action': SmoothAction.SM_STR_F, 'count': pf})
                        n += 1
                pf = 0
                sm = False
                segs.append({'action': SmoothAction.SM_SPIN_R if c == 'R' else SmoothAction.SM_SPIN_L, 'count': 1})
                n += 1
            continue
        
        if c == 'A':
            if sm:
                if pf >= 1:
                    segs.append({'action': SmoothAction.SM_STR_H, 'count': 1})
                    n += 1
                    if pf > 1:
                        segs.append({'action': SmoothAction.SM_STR_F, 'count': pf - 1})
                        n += 1
            else:
                if pf > 0:
                    segs.append({'action': SmoothAction.SM_STR_F, 'count': pf})
                    n += 1
            pf = 0
            sm = False
            segs.append({'action': SmoothAction.SM_SPIN_180, 'count': 1})
            n += 1
            pf = 1
            continue
    
    return segs

def compare_segs(got, expected):
    if len(got) != len(expected):
        return False
    for i in range(len(got)):
        if got[i]['action'] != expected[i]['action'] or got[i]['count'] != expected[i]['count']:
            return False
    return True

def print_segs(segs):
    for seg in segs:
        if seg['action'] == SmoothAction.SM_STR_F:
            print(f"    {action_name(seg['action'])}({seg['count']})", flush=True)
        else:
            print(f"    {action_name(seg['action'])}", flush=True)

def run_test(label, raw, expected):
    segs = maze_make_smooth_path(raw)
    ok = compare_segs(segs, expected)
    status = "PASS" if ok else "FAIL"
    print(f"[{status}] {label}: \"{raw}\"", flush=True)
    if not ok:
        print(f"  Expected ({len(expected)}):", flush=True)
        print_segs(expected)
        print(f"  Got      ({len(segs)}):", flush=True)
        print_segs(segs)
    return ok

def main():
    S = lambda a: {'action': a, 'count': 1}
    SF = lambda c: {'action': SmoothAction.SM_STR_F, 'count': c}
    
    fails = 0
    
    exp = [S(SmoothAction.SM_BEGIN), SF(2), S(SmoothAction.SM_STR_H), S(SmoothAction.SM_TURN_RS), S(SmoothAction.SM_STR_H), SF(2), S(SmoothAction.SM_STOP)]
    if not run_test("3F-R-3F", "BFFFRFFFS", exp): fails += 1
    
    exp = [S(SmoothAction.SM_BEGIN), S(SmoothAction.SM_STR_H), S(SmoothAction.SM_TURN_RS), S(SmoothAction.SM_TURN_LS), S(SmoothAction.SM_STR_H), S(SmoothAction.SM_STOP)]
    if not run_test("Chain FRF-LF", "BFRFLFS", exp): fails += 1
    
    exp = [S(SmoothAction.SM_BEGIN), S(SmoothAction.SM_STR_H), S(SmoothAction.SM_TURN_RS), S(SmoothAction.SM_TURN_RS), S(SmoothAction.SM_STR_H), S(SmoothAction.SM_STOP)]
    if not run_test("Chain FRF-RF", "BFRFRFS", exp): fails += 1
    
    exp = [S(SmoothAction.SM_BEGIN), S(SmoothAction.SM_SPIN_R), SF(1), S(SmoothAction.SM_STOP)]
    if not run_test("No-F-before", "BRFS", exp): fails += 1
    
    exp = [S(SmoothAction.SM_BEGIN), SF(1), S(SmoothAction.SM_SPIN_R), S(SmoothAction.SM_STOP)]
    if not run_test("No-F-after", "BFRS", exp): fails += 1
    
    exp = [S(SmoothAction.SM_BEGIN), SF(3), S(SmoothAction.SM_STOP)]
    if not run_test("Straight", "BFFFS", exp): fails += 1
    
    exp = [S(SmoothAction.SM_BEGIN), S(SmoothAction.SM_STR_H), S(SmoothAction.SM_TURN_RS), S(SmoothAction.SM_STR_H), S(SmoothAction.SM_STOP)]
    if not run_test("Single FRF", "BFRFS", exp): fails += 1
    
    exp = [S(SmoothAction.SM_BEGIN), S(SmoothAction.SM_SPIN_180), SF(2), S(SmoothAction.SM_STOP)]
    if not run_test("180-turn", "BAFS", exp): fails += 1
    
    exp = [S(SmoothAction.SM_BEGIN), S(SmoothAction.SM_STR_H), S(SmoothAction.SM_TURN_RS), S(SmoothAction.SM_STR_H), S(SmoothAction.SM_STR_H), S(SmoothAction.SM_TURN_LS), S(SmoothAction.SM_STR_H), S(SmoothAction.SM_STOP)]
    if not run_test("Gap-2F", "BFRFFLFS", exp): fails += 1
    
    print(f"\n{fails} test(s) failed.", flush=True)
    return fails

if __name__ == "__main__":
    sys.exit(main())
