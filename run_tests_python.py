#!/usr/bin/env python3
"""Python implementation of test_smooth_path.c for verification"""

from enum import IntEnum
from dataclasses import dataclass
from typing import List, Tuple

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

@dataclass
class SmoothSegment:
    action: SmoothAction
    count: int = 1
    
    def __eq__(self, other):
        if not isinstance(other, SmoothSegment):
            return False
        return self.action == other.action and self.count == other.count
    
    def __repr__(self):
        return f"({action_name(self.action)}:{self.count})"

def action_name(a: SmoothAction) -> str:
    names = ["BEGIN", "STOP", "STR_F", "STR_H", "TURN_RS", "TURN_LS", "SPIN_R", "SPIN_L", "SPIN_180"]
    return names[a] if a <= SmoothAction.SM_SPIN_180 else "???"

def emit_seg(segs: List[SmoothSegment], idx: int, max_segs: int, act: SmoothAction, cnt: int) -> int:
    if idx < max_segs:
        segs.append(SmoothSegment(act, cnt))
        return idx + 1
    return idx

def flush_straights(segs: List[SmoothSegment], n: int, max_segs: int, pending_f: int, in_smooth: bool) -> int:
    if in_smooth:
        if pending_f >= 1:
            n = emit_seg(segs, n, max_segs, SmoothAction.SM_STR_H, 1)
            if pending_f > 1:
                n = emit_seg(segs, n, max_segs, SmoothAction.SM_STR_F, pending_f - 1)
    else:
        if pending_f > 0:
            n = emit_seg(segs, n, max_segs, SmoothAction.SM_STR_F, pending_f)
    return n

def maze_make_smooth_path(raw_path: str, max_segs: int = 32) -> List[SmoothSegment]:
    segs: List[SmoothSegment] = []
    n = 0
    pf = 0  # pending F's
    sm = False  # in smooth mode
    
    for i, c in enumerate(raw_path):
        if c == 'B':
            n = emit_seg(segs, n, max_segs, SmoothAction.SM_BEGIN, 1)
            continue
        
        if c == 'S':
            n = flush_straights(segs, n, max_segs, pf, sm)
            n = emit_seg(segs, n, max_segs, SmoothAction.SM_STOP, 1)
            break
        
        if c == 'F':
            pf += 1
            continue
        
        if c == 'R' or c == 'L':
            can_smooth = (pf >= 1) and (i + 1 < len(raw_path) and raw_path[i + 1] == 'F')
            
            if can_smooth:
                if not sm:
                    if pf > 1:
                        n = emit_seg(segs, n, max_segs, SmoothAction.SM_STR_F, pf - 1)
                    n = emit_seg(segs, n, max_segs, SmoothAction.SM_STR_H, 1)
                else:
                    if pf == 1:
                        pass  # absorbed
                    elif pf >= 2:
                        n = emit_seg(segs, n, max_segs, SmoothAction.SM_STR_H, 1)
                        if pf > 2:
                            n = emit_seg(segs, n, max_segs, SmoothAction.SM_STR_F, pf - 2)
                        n = emit_seg(segs, n, max_segs, SmoothAction.SM_STR_H, 1)
                
                n = emit_seg(segs, n, max_segs,
                           SmoothAction.SM_TURN_RS if c == 'R' else SmoothAction.SM_TURN_LS, 1)
                pf = 0
                sm = True
            else:
                n = flush_straights(segs, n, max_segs, pf, sm)
                pf = 0
                sm = False
                n = emit_seg(segs, n, max_segs,
                           SmoothAction.SM_SPIN_R if c == 'R' else SmoothAction.SM_SPIN_L, 1)
            continue
        
        if c == 'A':
            n = flush_straights(segs, n, max_segs, pf, sm)
            pf = 0
            sm = False
            n = emit_seg(segs, n, max_segs, SmoothAction.SM_SPIN_180, 1)
            pf = 1
            continue
    
    return segs

def print_segs(segs: List[SmoothSegment]) -> str:
    result = []
    for seg in segs:
        if seg.action == SmoothAction.SM_STR_F:
            result.append(f"  {action_name(seg.action)}({seg.count})")
        else:
            result.append(f"  {action_name(seg.action)}")
    return "\n".join(result)

def run_test(label: str, raw: str, expected: List[SmoothSegment]) -> bool:
    segs = maze_make_smooth_path(raw)
    ok = len(segs) == len(expected)
    if ok:
        for i, seg in enumerate(segs):
            if seg != expected[i]:
                ok = False
                break
    
    status = "PASS" if ok else "FAIL"
    print(f"[{status}] {label}: \"{raw}\"")
    if not ok:
        print(f"  Expected ({len(expected)}):")
        for seg in expected:
            if seg.action == SmoothAction.SM_STR_F:
                print(f"    {action_name(seg.action)}({seg.count})")
            else:
                print(f"    {action_name(seg.action)}")
        print(f"  Got      ({len(segs)}):")
        for seg in segs:
            if seg.action == SmoothAction.SM_STR_F:
                print(f"    {action_name(seg.action)}({seg.count})")
            else:
                print(f"    {action_name(seg.action)}")
    
    return ok

def main():
    fails = 0
    
    # Test 1: 3F-R-3F
    exp = [
        SmoothSegment(SmoothAction.SM_BEGIN),
        SmoothSegment(SmoothAction.SM_STR_F, 2),
        SmoothSegment(SmoothAction.SM_STR_H),
        SmoothSegment(SmoothAction.SM_TURN_RS),
        SmoothSegment(SmoothAction.SM_STR_H),
        SmoothSegment(SmoothAction.SM_STR_F, 2),
        SmoothSegment(SmoothAction.SM_STOP)
    ]
    if not run_test("3F-R-3F", "BFFFRFFFS", exp):
        fails += 1
    
    # Test 2: Chain FRF-LF
    exp = [
        SmoothSegment(SmoothAction.SM_BEGIN),
        SmoothSegment(SmoothAction.SM_STR_H),
        SmoothSegment(SmoothAction.SM_TURN_RS),
        SmoothSegment(SmoothAction.SM_TURN_LS),
        SmoothSegment(SmoothAction.SM_STR_H),
        SmoothSegment(SmoothAction.SM_STOP)
    ]
    if not run_test("Chain FRF-LF", "BFRFLFS", exp):
        fails += 1
    
    # Test 3: Chain FRF-RF
    exp = [
        SmoothSegment(SmoothAction.SM_BEGIN),
        SmoothSegment(SmoothAction.SM_STR_H),
        SmoothSegment(SmoothAction.SM_TURN_RS),
        SmoothSegment(SmoothAction.SM_TURN_RS),
        SmoothSegment(SmoothAction.SM_STR_H),
        SmoothSegment(SmoothAction.SM_STOP)
    ]
    if not run_test("Chain FRF-RF", "BFRFRFS", exp):
        fails += 1
    
    # Test 4: No F before R
    exp = [
        SmoothSegment(SmoothAction.SM_BEGIN),
        SmoothSegment(SmoothAction.SM_SPIN_R),
        SmoothSegment(SmoothAction.SM_STR_F, 1),
        SmoothSegment(SmoothAction.SM_STOP)
    ]
    if not run_test("No-F-before", "BRFS", exp):
        fails += 1
    
    # Test 5: No F after R
    exp = [
        SmoothSegment(SmoothAction.SM_BEGIN),
        SmoothSegment(SmoothAction.SM_STR_F, 1),
        SmoothSegment(SmoothAction.SM_SPIN_R),
        SmoothSegment(SmoothAction.SM_STOP)
    ]
    if not run_test("No-F-after", "BFRS", exp):
        fails += 1
    
    # Test 6: Straight
    exp = [
        SmoothSegment(SmoothAction.SM_BEGIN),
        SmoothSegment(SmoothAction.SM_STR_F, 3),
        SmoothSegment(SmoothAction.SM_STOP)
    ]
    if not run_test("Straight", "BFFFS", exp):
        fails += 1
    
    # Test 7: Single FRF
    exp = [
        SmoothSegment(SmoothAction.SM_BEGIN),
        SmoothSegment(SmoothAction.SM_STR_H),
        SmoothSegment(SmoothAction.SM_TURN_RS),
        SmoothSegment(SmoothAction.SM_STR_H),
        SmoothSegment(SmoothAction.SM_STOP)
    ]
    if not run_test("Single FRF", "BFRFS", exp):
        fails += 1
    
    # Test 8: 180-turn
    exp = [
        SmoothSegment(SmoothAction.SM_BEGIN),
        SmoothSegment(SmoothAction.SM_SPIN_180),
        SmoothSegment(SmoothAction.SM_STR_F, 2),
        SmoothSegment(SmoothAction.SM_STOP)
    ]
    if not run_test("180-turn", "BAFS", exp):
        fails += 1
    
    # Test 9: Gap-2F
    exp = [
        SmoothSegment(SmoothAction.SM_BEGIN),
        SmoothSegment(SmoothAction.SM_STR_H),
        SmoothSegment(SmoothAction.SM_TURN_RS),
        SmoothSegment(SmoothAction.SM_STR_H),
        SmoothSegment(SmoothAction.SM_STR_H),
        SmoothSegment(SmoothAction.SM_TURN_LS),
        SmoothSegment(SmoothAction.SM_STR_H),
        SmoothSegment(SmoothAction.SM_STOP)
    ]
    if not run_test("Gap-2F", "BFRFFLFS", exp):
        fails += 1
    
    print(f"\n{fails} test(s) failed.")
    return fails

if __name__ == "__main__":
    exit(main())
