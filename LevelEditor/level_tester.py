#!/usr/bin/env python3
"""
Auto Level Tester & Difficulty Rater for 3D Flatformer (.level files).

Usage:
  python level_tester.py                         # tests all assets/data/level/level*.level
  python level_tester.py path/to/level.level ... # tests specific files
"""

from __future__ import annotations

import argparse
import heapq
import math
import re
import time
from dataclasses import dataclass, field
from pathlib import Path
from typing import Callable, Dict, List, Optional, Tuple

# Exact constants from src/game/Player.cpp and src/states/LevelState.cpp
GRAVITY = 1000.0
JUMP_STRENGTH = 600.0
MOVE_SPEED = 300.0
ROT_SPEED = 2.5
MAX_FALL_SPEED = 1500.0
EXACT_SUB_DT = 1.0 / 240.0
SEARCH_SUB_DT = 1.0 / 60.0
SIM_DT = 1.0 / 60.0
DEATH_WORLD_Z = -300.0


@dataclass
class Box:
    x: float
    y: float
    z: float
    sx: float
    sy: float
    sz: float


@dataclass
class MovingBoxSpec:
    x: float
    y: float
    z: float
    sx: float
    sy: float
    sz: float
    tx: float
    ty: float
    tz: float
    speed: float

    def __post_init__(self) -> None:
        self._tlen = math.sqrt(self.tx * self.tx + self.ty * self.ty + self.tz * self.tz)
        self._half_p = (self._tlen / self.speed) if (self._tlen > 0.0 and self.speed > 0.0) else 0.0

    def at(self, t: float) -> Box:
        if self._half_p <= 0.0:
            return Box(self.x, self.y, self.z, self.sx, self.sy, self.sz)
        half_p = self._half_p
        cycle = t % (2.0 * half_p)
        frac = (cycle / half_p) if cycle <= half_p else (2.0 - cycle / half_p)
        return Box(
            self.x + self.tx * frac,
            self.y + self.ty * frac,
            self.z + self.tz * frac,
            self.sx,
            self.sy,
            self.sz,
        )

    def at_into(self, t: float, out: Box) -> None:
        if self._half_p <= 0.0:
            out.x, out.y, out.z = self.x, self.y, self.z
        else:
            half_p = self._half_p
            cycle = t % (2.0 * half_p)
            frac = (cycle / half_p) if cycle <= half_p else (2.0 - cycle / half_p)
            out.x = self.x + self.tx * frac
            out.y = self.y + self.ty * frac
            out.z = self.z + self.tz * frac
        out.sx, out.sy, out.sz = self.sx, self.sy, self.sz


@dataclass
class Level:
    path: Path
    declared_type: str
    player_pos: Tuple[float, float, float]
    player_size: Tuple[float, float]
    cubes: List[Box]
    moving_cubes: List[MovingBoxSpec]
    spikes: List[Box]
    finish: Box
    star_times: Tuple[float, float, float]
    allow_jump: bool = True
    allow_rotate: bool = True

    def __post_init__(self) -> None:
        mc = len(self.moving_cubes)
        self._mnow: List[Box] = [Box(0.0, 0.0, 0.0, 0.0, 0.0, 0.0) for _ in range(mc)]
        self._mnext: List[Box] = [Box(0.0, 0.0, 0.0, 0.0, 0.0, 0.0) for _ in range(mc)]
        self._wason: List[bool] = [False] * mc
        dz = self.finish.z - self.player_size[1] - 10.0
        for c in self.cubes:
            if c.z + c.sz - 10.0 < dz:
                dz = c.z + c.sz - 10.0
        for m in self.moving_cubes:
            mz = m.z + m.sz + min(0.0, m.tz) - 10.0
            if mz < dz:
                dz = mz
        self._dead_z: float = dz


def parse_level(path: Path) -> Level:
    text = path.read_text(encoding="utf-8")
    tokens: List[str] = []
    i = 0
    n = len(text)
    while i < n:
        c = text[i]
        if c.isspace():
            i += 1
        elif c == "#":
            while i < n and text[i] != "\n":
                i += 1
        elif c == '"':
            i += 1
            buf = []
            while i < n and text[i] != '"':
                if text[i] == "\\" and i + 1 < n:
                    buf.append(text[i : i + 2])
                    i += 2
                else:
                    buf.append(text[i])
                    i += 1
            i += 1
            tokens.append("".join(buf))
        else:
            j = i
            while j < n and not text[j].isspace():
                j += 1
            tokens.append(text[i:j])
            i = j

    declared_type = "normal"
    player_pos = (0.0, 0.0, 0.0)
    player_size = (80.0, 80.0)
    cubes: List[Box] = []
    moving: List[MovingBoxSpec] = []
    spikes: List[Box] = []
    finish = Box(0, 0, 0, 100, 100, 100)
    star_times = (15.0, 30.0, 60.0)
    allow_jump = True
    allow_rotate = True

    idx = 0
    while idx < len(tokens):
        name = tokens[idx]
        idx += 1
        if name in ("tutorial", "normal", "hard"):
            declared_type = name
        elif name == "player_position":
            player_pos = (float(tokens[idx]), float(tokens[idx + 1]), float(tokens[idx + 2]))
            idx += 3
        elif name == "player_size":
            player_size = (float(tokens[idx]), float(tokens[idx + 1]))
            idx += 2
        elif name == "star_times":
            star_times = (float(tokens[idx]), float(tokens[idx + 1]), float(tokens[idx + 2]))
            idx += 3
        elif name == "instruction":
            idx += 9
        elif name == "disable_controls":
            while idx < len(tokens) and tokens[idx] in ("jump", "rotate", "camera", "restart"):
                if tokens[idx] == "jump":
                    allow_jump = False
                elif tokens[idx] == "rotate":
                    allow_rotate = False
                idx += 1
        elif name == "cube":
            cubes.append(Box(*(float(tokens[idx + k]) for k in range(6))))
            idx += 6
        elif name == "spike":
            spikes.append(Box(*(float(tokens[idx + k]) for k in range(6))))
            idx += 6
        elif name == "finish":
            finish = Box(*(float(tokens[idx + k]) for k in range(6)))
            idx += 6
        elif name == "moving_cube":
            moving.append(MovingBoxSpec(*(float(tokens[idx + k]) for k in range(10))))
            idx += 10
        else:
            raise ValueError(f"Unknown token {name} in {path}")

    return Level(path, declared_type, player_pos, player_size, cubes, moving, spikes, finish, star_times, allow_jump, allow_rotate)


# ------------------------------------------------------------- Exact Physics


def horiz_overlaps_xy(pw: float, dx: float, dy: float, ox: float, oy: float, box: Box, touch: bool) -> bool:
    s0, s1 = -1e18, 1e18
    if -1e-6 < dx < 1e-6:
        if ox < box.x or ox > box.x + box.sx:
            return False
    else:
        a = (box.x - ox) / dx
        b = (box.x + box.sx - ox) / dx
        if a > b:
            a, b = b, a
        if a > s0: s0 = a
        if b < s1: s1 = b
    if -1e-6 < dy < 1e-6:
        if oy < box.y or oy > box.y + box.sy:
            return False
    else:
        a = (box.y - oy) / dy
        b = (box.y + box.sy - oy) / dy
        if a > b:
            a, b = b, a
        if a > s0: s0 = a
        if b < s1: s1 = b
    if s0 > s1:
        return False
    return (s1 >= 0.0 and s0 <= pw) if touch else (s0 < s1 and s1 > 0.0 and s0 < pw)


def horiz_overlaps(psize: Tuple[float, float], angle: float, pos: Tuple[float, float, float], box: Box, touch: bool) -> bool:
    return horiz_overlaps_xy(psize[0], math.cos(angle), math.sin(angle), pos[0], pos[1], box, touch)


def overlaps_scalar(pw: float, ph: float, dx: float, dy: float, ox: float, oy: float, oz: float, box: Box, htouch: bool, vtouch: bool) -> bool:
    pt = oz + ph
    cb = box.z
    ct = cb + box.sz
    if (pt < cb or oz > ct) if vtouch else (pt <= cb or oz >= ct):
        return False
    return horiz_overlaps_xy(pw, dx, dy, ox, oy, box, htouch)


def overlaps(psize: Tuple[float, float], angle: float, pos: Tuple[float, float, float], box: Box, htouch: bool, vtouch: bool) -> bool:
    return overlaps_scalar(psize[0], psize[1], math.cos(angle), math.sin(angle), pos[0], pos[1], pos[2], box, htouch, vtouch)


def overlaps_cube_list(pw: float, ph: float, dx: float, dy: float, ox: float, oy: float, oz: float, cubes: List[Box]) -> bool:
    pt = oz + ph
    abs_dx = -dx if dx < 0.0 else dx
    abs_dy = -dy if dy < 0.0 else dy
    for c in cubes:
        if pt <= c.z or oz >= c.z + c.sz:
            continue
        s0, s1 = -1e18, 1e18
        if abs_dx < 1e-6:
            if ox < c.x or ox > c.x + c.sx:
                continue
        else:
            a = (c.x - ox) / dx
            b = (c.x + c.sx - ox) / dx
            if a > b:
                a, b = b, a
            if a > s0: s0 = a
            if b < s1: s1 = b
        if abs_dy < 1e-6:
            if oy < c.y or oy > c.y + c.sy:
                continue
        else:
            a = (c.y - oy) / dy
            b = (c.y + c.sy - oy) / dy
            if a > b:
                a, b = b, a
            if a > s0: s0 = a
            if b < s1: s1 = b
        if s0 < s1 and s1 > 0.0 and s0 < pw:
            return True
    return False


def overlaps_any_2(pw: float, ph: float, dx: float, dy: float, ox: float, oy: float, oz: float, static_cubes: List[Box], mboxes: Optional[List[Box]]) -> bool:
    if overlaps_cube_list(pw, ph, dx, dy, ox, oy, oz, static_cubes):
        return True
    if mboxes and overlaps_cube_list(pw, ph, dx, dy, ox, oy, oz, mboxes):
        return True
    return False


def overlaps_any(psize: Tuple[float, float], angle: float, pos: Tuple[float, float, float], cubes: List[Box]) -> bool:
    return overlaps_cube_list(psize[0], psize[1], math.cos(angle), math.sin(angle), pos[0], pos[1], pos[2], cubes)


@dataclass
class SimState:
    x: float
    y: float
    z: float
    angle: float
    t: float
    up: float = 0.0
    on_ground: bool = True

    def pos(self) -> Tuple[float, float, float]:
        return (self.x, self.y, self.z)

    def copy(self) -> "SimState":
        return SimState(self.x, self.y, self.z, self.angle, self.t, self.up, self.on_ground)


def step_frame(
    st: SimState,
    level: Level,
    move_dir: int,
    turn_dir: int,
    jump: bool,
    dt: float = SIM_DT,
    max_sub_dt: float = SEARCH_SUB_DT,
) -> str:
    pw, ph = level.player_size
    static_cubes = level.cubes
    movers = level.moving_cubes
    m_len = len(movers)
    has_movers = m_len > 0
    steps = max(1, math.ceil(dt / max_sub_dt))
    sub_dt = dt / steps

    t_cur = st.t
    px, py, pz = st.x, st.y, st.z

    m_now = level._mnow if has_movers else None
    m_next = level._mnext if has_movers else None
    was_on = level._wason if has_movers else None
    if has_movers:
        for i in range(m_len):
            movers[i].at_into(t_cur, m_now[i])

    dx = math.cos(st.angle)
    dy = math.sin(st.angle)
    if turn_dir != 0:
        new_angle = st.angle + turn_dir * ROT_SPEED * dt
        ndx = math.cos(new_angle)
        ndy = math.sin(new_angle)
        if not overlaps_any_2(pw, ph, ndx, ndy, px, py, pz, static_cubes, m_now):
            st.angle = new_angle
            dx, dy = ndx, ndy
    if jump and st.on_ground:
        st.up = JUMP_STRENGTH
        st.on_ground = False

    fwd_step = move_dir * MOVE_SPEED * sub_dt
    mx = dx * fwd_step
    my = dy * fwd_step

    for _ in range(steps):
        if has_movers:
            for i in range(m_len):
                old_b = m_now[i]
                ct = old_b.z + old_b.sz
                was_on[i] = (
                    st.on_ground
                    and st.up <= 0.0
                    and abs(pz - ct) <= 0.05
                    and horiz_overlaps_xy(pw, dx, dy, px, py, old_b, False)
                )

            t_cur += sub_dt
            for i in range(m_len):
                movers[i].at_into(t_cur, m_next[i])

            for i in range(m_len):
                if not was_on[i]:
                    continue
                old_b = m_now[i]
                new_b = m_next[i]
                mvx = new_b.x - old_b.x
                mvy = new_b.y - old_b.y
                mvz = new_b.z - old_b.z
                if mvx == 0.0 and mvy == 0.0 and mvz == 0.0:
                    continue
                vc_z = new_b.z + new_b.sz
                if not overlaps_any_2(pw, ph, dx, dy, px, py, vc_z, static_cubes, m_next):
                    pz = vc_z
                if mvx != 0.0 or mvy != 0.0:
                    if not overlaps_any_2(pw, ph, dx, dy, px + mvx, py + mvy, pz, static_cubes, m_next):
                        px += mvx
                        py += mvy
                    elif mvx != 0.0 and not overlaps_any_2(pw, ph, dx, dy, px + mvx, py, pz, static_cubes, m_next):
                        px += mvx
                    elif mvy != 0.0 and not overlaps_any_2(pw, ph, dx, dy, px, py + mvy, pz, static_cubes, m_next):
                        py += mvy

            m_now, m_next = m_next, m_now
        else:
            t_cur += sub_dt

        st.up = max(st.up - GRAVITY * sub_dt, -MAX_FALL_SPEED)
        if mx != 0.0 or my != 0.0:
            if not overlaps_any_2(pw, ph, dx, dy, px + mx, py + my, pz, static_cubes, m_now):
                px += mx
                py += my
            elif mx != 0.0 and not overlaps_any_2(pw, ph, dx, dy, px + mx, py, pz, static_cubes, m_now):
                px += mx
            elif my != 0.0 and not overlaps_any_2(pw, ph, dx, dy, px, py + my, pz, static_cubes, m_now):
                py += my

        cand_z = pz + st.up * sub_dt
        st.on_ground = False
        landing = False
        blocked = False
        lh = 0.0
        for c in static_cubes:
            ct = c.z + c.sz
            if st.up <= 0.0 and pz >= ct and overlaps_scalar(pw, ph, dx, dy, px, py, cand_z, c, True, False):
                lh = max(lh, ct) if landing else ct
                landing = True
            elif overlaps_scalar(pw, ph, dx, dy, px, py, cand_z, c, False, False):
                blocked = True
        if has_movers:
            for c in m_now:
                ct = c.z + c.sz
                if st.up <= 0.0 and pz >= ct and overlaps_scalar(pw, ph, dx, dy, px, py, cand_z, c, True, False):
                    lh = max(lh, ct) if landing else ct
                    landing = True
                elif overlaps_scalar(pw, ph, dx, dy, px, py, cand_z, c, False, False):
                    blocked = True
        if landing:
            pz = lh
            st.up = 0.0
            st.on_ground = True
        elif blocked:
            st.up = 0.0
        else:
            pz = cand_z

    st.x, st.y, st.z = px, py, pz
    st.t = t_cur

    for sp in level.spikes:
        if overlaps_scalar(pw, ph, dx, dy, px, py, pz, sp, True, True):
            return "SPIKE"
    if overlaps_scalar(pw, ph, dx, dy, px, py, pz, level.finish, True, True):
        return "FINISH"
    if pz + ph < DEATH_WORLD_Z:
        return "FALL"
    return "OK"


# ------------------------------------------------------------- Macro Solver


@dataclass
class ActionRecord:
    kind: str  # 'rotate', 'walk', 'jump', 'neo', 'air_rotate_jump', 'wait', 'ride_jump'
    duration: float
    angle_deg: float
    start_pos: Tuple[float, float, float]
    end_pos: Tuple[float, float, float]
    min_spike_dist: float
    on_moving: bool = False
    path_points: List[Tuple[float, float, float]] = field(default_factory=list)
    controls: List[Tuple[float, int, int, bool]] = field(default_factory=list)


def point_to_box_xy_dist(px: float, py: float, b: Box) -> float:
    dx = max(b.x - px, 0.0, px - (b.x + b.sx))
    dy = max(b.y - py, 0.0, py - (b.y + b.sy))
    return math.hypot(dx, dy)


def min_spike_clearance(st: SimState, level: Level) -> float:
    if not level.spikes:
        return 999.0
    best = 999.0
    p0 = (st.x, st.y)
    p1 = (st.x + math.cos(st.angle) * level.player_size[0], st.y + math.sin(st.angle) * level.player_size[0])
    pb, pt = st.z, st.z + level.player_size[1]
    for sp in level.spikes:
        if pt < sp.z - 20.0 or pb > sp.z + sp.sz + 20.0:
            continue
        for k in (0.0, 0.5, 1.0):
            qx = p0[0] + (p1[0] - p0[0]) * k
            qy = p0[1] + (p1[1] - p0[1]) * k
            d = point_to_box_xy_dist(qx, qy, sp)
            if d < best:
                best = d
    return best


def on_moving_cube(st: SimState, level: Level) -> bool:
    if not st.on_ground or not level.moving_cubes:
        return False
    for m in level.moving_cubes:
        b = m.at(st.t)
        if abs(st.z - (b.z + b.sz)) <= 0.1 and horiz_overlaps(level.player_size, st.angle, st.pos(), b, True):
            return True
    return False


def shortest_angle_diff(target: float, current: float) -> float:
    return (target - current + math.pi) % (2.0 * math.pi) - math.pi


def rotate_to(st: SimState, level: Level, target_rad: float, max_time: float = 1.6) -> Tuple[str, float, float, List[Tuple[float, int, int, bool]]]:
    min_sp = min_spike_clearance(st, level)
    elapsed = 0.0
    ctrls: List[Tuple[float, int, int, bool]] = []
    while elapsed < max_time:
        diff = shortest_angle_diff(target_rad, st.angle)
        if abs(diff) <= 1e-4:
            return ("OK", elapsed, min_sp, ctrls)
        tdir = 1 if diff > 0 else -1
        step_dt = min(SIM_DT, abs(diff) / ROT_SPEED)
        prev_ang = st.angle
        res = step_frame(st, level, 0, tdir, False, step_dt, SEARCH_SUB_DT)
        ctrls.append((step_dt, 0, tdir, False))
        elapsed += step_dt
        min_sp = min(min_sp, min_spike_clearance(st, level))
        if res != "OK":
            return (res, elapsed, min_sp, ctrls)
        if abs(st.angle - prev_ang) < 1e-6:
            return ("BLOCKED", elapsed, min_sp, ctrls)
    return ("TIMEOUT", elapsed, min_sp, ctrls)


def near_any_moving_cube(st: SimState, level: Level) -> bool:
    if not level.moving_cubes:
        return False
    for m in level.moving_cubes:
        # Bounding box of entire travel path expanded by 420u
        minx = min(m.x, m.x + m.tx) - 420.0
        maxx = max(m.x, m.x + m.tx) + m.sx + 420.0
        miny = min(m.y, m.y + m.ty) - 420.0
        maxy = max(m.y, m.y + m.ty) + m.sy + 420.0
        minz = min(m.z, m.z + m.tz) - 240.0
        maxz = max(m.z, m.z + m.tz) + m.sz + 240.0
        if minx <= st.x <= maxx and miny <= st.y <= maxy and minz <= st.z <= maxz:
            return True
    return False


def mover_ready_wait_times(st: SimState, level: Level) -> List[float]:
    """Compute smart wait durations until nearby moving platforms align with player or reach extremes."""
    wait_times: List[float] = []
    on_mover = None
    for m in level.moving_cubes:
        b = m.at(st.t)
        if abs(st.z - (b.z + b.sz)) <= 0.15 and horiz_overlaps(level.player_size, st.angle, st.pos(), b, True):
            on_mover = m
            break

    if on_mover is not None:
        tlen = math.sqrt(on_mover.tx * on_mover.tx + on_mover.ty * on_mover.ty + on_mover.tz * on_mover.tz)
        if on_mover.speed > 0.0 and tlen > 0.0:
            half_p = tlen / on_mover.speed
            # Wait until start extreme, end extreme, and key intermediate heights (e.g. matching static cube tops)
            targets_frac = [0.0, 1.0]
            if abs(on_mover.tz) > 10.0:
                for c in level.cubes:
                    frac = ((c.z + c.sz) - (on_mover.z + on_mover.sz)) / on_mover.tz
                    if 0.05 < frac < 0.95:
                        targets_frac.append(frac)
            k0 = max(0, int(st.t / (2.0 * half_p)))
            for frac in targets_frac:
                for k in range(k0, k0 + 3):
                    for candidate_t in (k * 2.0 * half_p + frac * half_p, (k + 1) * 2.0 * half_p - frac * half_p):
                        dt = candidate_t - st.t
                        if 0.15 <= dt <= 16.0:
                            wait_times.append(dt)
            # Also sample every ~1.2s up to half_p for horizontal alignment with hurdles/platforms
            for step_t in (0.9, 1.8, 2.7, 3.6):
                if step_t <= half_p + 0.3:
                    wait_times.append(step_t)
    else:
        for m in level.moving_cubes:
            minx = min(m.x, m.x + m.tx) - 420.0
            maxx = max(m.x, m.x + m.tx) + m.sx + 420.0
            miny = min(m.y, m.y + m.ty) - 420.0
            maxy = max(m.y, m.y + m.ty) + m.sy + 420.0
            if not (minx <= st.x <= maxx and miny <= st.y <= maxy):
                continue
            tlen = math.sqrt(m.tx * m.tx + m.ty * m.ty + m.tz * m.tz)
            if m.speed <= 0.0 or tlen <= 0.0:
                continue
            half_p = tlen / m.speed
            # Find fraction along m's path closest to (st.x, st.y, st.z)
            denom = m.tx * m.tx + m.ty * m.ty + m.tz * m.tz
            cx0, cy0, cz0 = m.x + m.sx * 0.5, m.y + m.sy * 0.5, m.z + m.sz
            best_frac = ((st.x - cx0) * m.tx + (st.y - cy0) * m.ty + (st.z - cz0) * m.tz) / denom
            best_frac = max(0.0, min(1.0, best_frac))
            k0 = max(0, int(st.t / (2.0 * half_p)))
            for frac in (best_frac, 0.0, 1.0):
                for k in range(k0, k0 + 3):
                    for candidate_t in (k * 2.0 * half_p + frac * half_p, (k + 1) * 2.0 * half_p - frac * half_p):
                        dt = candidate_t - st.t
                        if 0.15 <= dt <= 18.5:
                            wait_times.append(dt)

    # Deduplicate within 0.45s
    wait_times.sort()
    unique: List[float] = []
    for w in wait_times:
        if not unique or w - unique[-1] > 0.45:
            unique.append(w)
    return unique[:5]


def wait_waypoints(
    init_state: SimState,
    level: Level,
) -> Tuple[Optional[SimState], List[Tuple[SimState, ActionRecord]]]:
    """Wait on a moving platform or nearby ledge specifically at aligned phase windows."""
    targets = mover_ready_wait_times(init_state, level)
    if not targets:
        return (None, [])

    st = init_state.copy()
    start_pos = st.pos()
    pts = [start_pos]
    ctrls: List[Tuple[float, int, int, bool]] = []
    min_sp = min_spike_clearance(st, level)
    waypoints: List[Tuple[SimState, ActionRecord]] = []
    on_mover = on_moving_cube(st, level)

    max_wait = targets[-1]
    max_chunk = 0.05 if on_mover else 0.12
    t_local = 0.0
    target_idx = 0
    step_i = 0

    while target_idx < len(targets) and t_local < max_wait - 1e-4:
        next_t = targets[target_idx]
        step_dt = min(max_chunk, max(1e-3, next_t - t_local))
        res = step_frame(st, level, 0, 0, False, step_dt, step_dt)
        ctrls.append((step_dt, 0, 0, False))
        t_local += step_dt
        step_i += 1
        min_sp = min(min_sp, min_spike_clearance(st, level))
        if step_i % 6 == 0 or res == "FINISH":
            pts.append(st.pos())
        if res == "FINISH":
            rec = ActionRecord("wait", t_local, math.degrees(st.angle), start_pos, st.pos(), min_sp, on_mover, list(pts), list(ctrls))
            return (st, [(st, rec)])
        if res != "OK" or not st.on_ground:
            break
        while target_idx < len(targets) and t_local >= targets[target_idx] - 1e-4:
            rec = ActionRecord("wait", t_local, math.degrees(st.angle), start_pos, st.pos(), min_sp, on_mover, list(pts), list(ctrls))
            waypoints.append((st.copy(), rec))
            target_idx += 1
    return (None, waypoints)


def walk_waypoints(
    init_state: SimState,
    level: Level,
    mdir: int,
    max_dur: float = 2.1,
) -> Tuple[Optional[SimState], List[Tuple[SimState, ActionRecord]], bool]:
    """Single walk rollout emitting multiple grounded waypoints; returns whether a hazard/ledge was encountered."""
    st = init_state.copy()
    start_pos = st.pos()
    pts = [start_pos]
    ctrls: List[Tuple[float, int, int, bool]] = []
    min_sp = min_spike_clearance(st, level)
    moving_used = on_moving_cube(st, level)
    waypoints: List[Tuple[SimState, ActionRecord]] = []
    hit_gap_or_hazard = False

    step_dt = (1.0 / 30.0) if level.spikes else 0.05
    step_sub = SEARCH_SUB_DT if level.spikes else step_dt
    steps = max(1, int(round(max_dur / step_dt)))
    last_emit_dist = 0.0
    t_local = 0.0
    for step_i in range(steps):
        prev = st.copy()
        res = step_frame(st, level, mdir, 0, False, step_dt, step_sub)
        ctrls.append((step_dt, mdir, 0, False))
        t_local += step_dt
        min_sp = min(min_sp, min_spike_clearance(st, level))
        if st.on_ground and on_moving_cube(st, level):
            moving_used = True
        if step_i % 3 == 0 or res == "FINISH":
            pts.append(st.pos())

        if res == "FINISH":
            rec = ActionRecord("walk", t_local, math.degrees(st.angle), start_pos, st.pos(), min_sp, moving_used, list(pts), list(ctrls))
            return (st, [(st, rec)], False)

        if res != "OK" or not st.on_ground:
            hit_gap_or_hazard = True
            if math.hypot(prev.x - start_pos[0], prev.y - start_pos[1]) > 12.0:
                rec = ActionRecord("walk", t_local - step_dt, math.degrees(prev.angle), start_pos, prev.pos(), min_sp, moving_used, list(pts), list(ctrls[:-1]))
                waypoints.append((prev, rec))
            break

        dist = math.hypot(st.x - start_pos[0], st.y - start_pos[1])
        moved_step = math.hypot(st.x - prev.x, st.y - prev.y)
        if moved_step < 0.4 * (step_dt / SIM_DT) and not moving_used:
            if dist > 12.0:
                rec = ActionRecord("walk", t_local, math.degrees(st.angle), start_pos, st.pos(), min_sp, moving_used, list(pts), list(ctrls))
                waypoints.append((st.copy(), rec))
            break

        if dist - last_emit_dist >= 140.0:
            last_emit_dist = dist
            rec = ActionRecord("walk", t_local, math.degrees(st.angle), start_pos, st.pos(), min_sp, moving_used, list(pts), list(ctrls))
            waypoints.append((st.copy(), rec))

    else:
        if math.hypot(st.x - start_pos[0], st.y - start_pos[1]) > 15.0:
            rec = ActionRecord("walk", t_local, math.degrees(st.angle), start_pos, st.pos(), min_sp, moving_used, list(pts), list(ctrls))
            waypoints.append((st.copy(), rec))

    return (None, waypoints, hit_gap_or_hazard)


def run_macro(
    init_state: SimState,
    level: Level,
    kind: str,
    max_dur: float,
    ctrl_fn: Callable[[float, SimState], Tuple[int, int, bool]],
    sub_dt: float = SEARCH_SUB_DT,
) -> Tuple[str, SimState, ActionRecord]:
    st = init_state.copy()
    start_pos = st.pos()
    pts = [start_pos]
    ctrls: List[Tuple[float, int, int, bool]] = []
    min_sp = min_spike_clearance(st, level)
    moving_used = on_moving_cube(st, level)
    steps = max(1, int(round(max_dur / SIM_DT)))
    t_local = 0.0

    for step_i in range(steps):
        mdir, tdir, jump = ctrl_fn(t_local, st)
        res = step_frame(st, level, mdir, tdir, jump, SIM_DT, sub_dt)
        ctrls.append((SIM_DT, mdir, tdir, jump))
        t_local += SIM_DT
        min_sp = min(min_sp, min_spike_clearance(st, level))
        if st.on_ground and on_moving_cube(st, level):
            moving_used = True
        if step_i % 6 == 0 or res == "FINISH":
            pts.append(st.pos())
        if res != "OK":
            rec = ActionRecord(kind, t_local, math.degrees(st.angle), start_pos, st.pos(), min_sp, moving_used, pts, ctrls)
            return (res, st, rec)
        if not st.on_ground and st.up <= 0.0 and st.z < level._dead_z:
            rec = ActionRecord(kind, t_local, math.degrees(st.angle), start_pos, st.pos(), min_sp, moving_used, pts, ctrls)
            return ("FALL", st, rec)
        if kind in ("jump", "neo", "air_rotate_jump", "ride_jump") and t_local > 0.15 and st.on_ground:
            pts.append(st.pos())
            rec = ActionRecord(kind, t_local, math.degrees(st.angle), start_pos, st.pos(), min_sp, moving_used, pts, ctrls)
            return ("LANDED", st, rec)

    pts.append(st.pos())
    rec = ActionRecord(kind, t_local, math.degrees(st.angle), start_pos, st.pos(), min_sp, moving_used, pts, ctrls)
    return ("OK", st, rec)


def verify_exact_trace(level: Level, trace: List[ActionRecord]) -> Tuple[bool, float]:
    """Replays the winning action controls at exact 1/240s substeps."""
    st = SimState(*level.player_pos, angle=0.0, t=0.0, up=0.0, on_ground=True)
    for rec in trace:
        for dt, mdir, tdir, jump in rec.controls:
            res = step_frame(st, level, mdir, tdir, jump, dt, EXACT_SUB_DT)
            if res == "FINISH":
                return (True, st.t)
            if res in ("SPIKE", "FALL"):
                return (False, st.t)
    return (False, st.t)


def candidate_angles(st: SimState, level: Level, allow_neo_angles: bool = True) -> List[float]:
    if not level.allow_rotate:
        return [st.angle]

    angles: List[float] = [st.angle]
    # 4 cardinals first
    for i in range(4):
        angles.append(i * math.pi * 0.5)
    # Bearing to finish
    fcx = level.finish.x + level.finish.sx * 0.5
    fcy = level.finish.y + level.finish.sy * 0.5
    angles.append(math.atan2(fcy - st.y, fcx - st.x))
    # Bearings to nearby platforms / moving cubes
    for b in list(level.cubes) + [m.at(st.t) for m in level.moving_cubes]:
        cx = b.x + b.sx * 0.5
        cy = b.y + b.sy * 0.5
        d = math.hypot(cx - st.x, cy - st.y)
        if 35.0 < d < 650.0:
            angles.append(math.atan2(cy - st.y, cx - st.x))

    # Diagonals & Neo offsets only when near an edge/ledge
    if allow_neo_angles:
        for i in range(4):
            angles.append((i * 2 + 1) * math.pi * 0.25)
        for base in (0.0, math.pi * 0.5, math.pi, -math.pi * 0.5):
            angles.append(base + math.radians(52.0))
            angles.append(base - math.radians(52.0))

    unique: List[float] = []
    for a in angles:
        norm = (a + math.pi) % (2.0 * math.pi) - math.pi
        if all(abs(shortest_angle_diff(norm, u)) > math.radians(8.0) for u in unique):
            unique.append(norm)
    return unique


def is_near_ledge(st: SimState, level: Level) -> bool:
    """Checks if walking forward hits a drop-off within 110u."""
    probe = st.copy()
    pdt = 0.037
    for _ in range(10):  # 0.37s = 111u
        res = step_frame(probe, level, 1, 0, False, pdt, pdt)
        if not probe.on_ground or res == "FALL":
            return True
        if res == "SPIKE":
            return False
    return False


def has_wall_ahead(st: SimState, level: Level) -> bool:
    """Quick check if a solid wall blocks horizontal movement 25u ahead."""
    dx = math.cos(st.angle)
    dy = math.sin(st.angle)
    nx = st.x + dx * 25.0
    ny = st.y + dy * 25.0
    m_now = None
    if level.moving_cubes:
        m_now = level._mnow
        for i, m in enumerate(level.moving_cubes):
            m.at_into(st.t, m_now[i])
    return overlaps_any_2(level.player_size[0], level.player_size[1], dx, dy, nx, ny, st.z + 5.0, level.cubes, m_now)


def near_any_static_edge(st: SimState, level: Level, margin: float = 135.0) -> bool:
    x, y, z = st.x, st.y, st.z
    for c in level.cubes:
        if abs(z - (c.z + c.sz)) > 2.0:
            continue
        if c.x <= x <= c.x + c.sx and c.y <= y <= c.y + c.sy:
            if x - c.x > margin and (c.x + c.sx) - x > margin and y - c.y > margin and (c.y + c.sy) - y > margin:
                return False
    return True


def solve_level(level: Level, time_budget: float = 4.0) -> Dict:
    t0 = time.perf_counter()
    start = SimState(*level.player_pos, angle=0.0, t=0.0, up=0.0, on_ground=True)
    fin_c = (level.finish.x + level.finish.sx * 0.5, level.finish.y + level.finish.sy * 0.5, level.finish.z + level.finish.sz * 0.5)
    cell = 48.0 if level.spikes else 64.0
    air_sub_dt = EXACT_SUB_DT if level.spikes else SEARCH_SUB_DT
    pw, ph = level.player_size
    has_movers = bool(level.moving_cubes)

    def heuristic(st: SimState) -> float:
        d = math.sqrt((st.x - fin_c[0]) ** 2 + (st.y - fin_c[1]) ** 2 + (st.z - fin_c[2]) ** 2)
        return d / MOVE_SPEED

    def state_key(st: SimState, is_wait_state: bool = False) -> Tuple[int, int, int, int]:
        phase_bin = round((st.t % 20.0) / 1.6) if (has_movers and (is_wait_state or on_moving_cube(st, level))) else 0
        ang_bin = 0 if level.allow_rotate else (round((st.angle % (2.0 * math.pi)) / (math.pi / 2.0)) % 4)
        return (round(st.x / cell), round(st.y / cell), round(st.z / 24.0), phase_bin * 4 + ang_bin)

    pq: List[Tuple[float, float, int, SimState, List[ActionRecord]]] = []
    counter = 0
    heapq.heappush(pq, (heuristic(start), 0.0, counter, start, []))
    best_g: Dict[Tuple[int, int, int, int], float] = {state_key(start): 0.0}
    explored = 0
    best_near_win: Optional[Dict] = None

    def try_finish(trace: List[ActionRecord], clear_t: float) -> Optional[Dict]:
        nonlocal best_near_win
        exact_ok, exact_t = verify_exact_trace(level, trace)
        res = {
            "solvable": True,
            "exact_verified": exact_ok,
            "time": exact_t if exact_ok else clear_t,
            "trace": trace,
            "explored": explored,
            "elapsed_ms": (time.perf_counter() - t0) * 1000.0,
        }
        if exact_ok:
            return res
        if best_near_win is None:
            best_near_win = res
        return None

    while pq and (time.perf_counter() - t0) < time_budget:
        _, _, _, cur, trace = heapq.heappop(pq)
        explored += 1

        def push_next(nxt: SimState, rec: ActionRecord, sub_trace: List[ActionRecord]) -> None:
            nonlocal counter
            k = state_key(nxt, rec.kind == "wait")
            ng = nxt.t
            if k not in best_g or ng + 0.08 < best_g[k]:
                best_g[k] = ng
                counter += 1
                # Weight spatial distance higher than wait time so waiting for slow elevators isn't starved
                heapq.heappush(pq, (ng * 0.25 + 2.0 * heuristic(nxt), ng, counter, nxt, sub_trace + [rec]))

        # Wait on moving platforms OR on ledges near a moving platform's travel path
        cur_on_mover = on_moving_cube(cur, level)
        just_waited = bool(trace) and trace[-1].kind == "wait"
        just_waited_on_ledge = (not cur_on_mover) and just_waited
        if (cur_on_mover or (near_any_moving_cube(cur, level) and is_near_ledge(cur, level))) and not just_waited:
            fin_w, w_wps = wait_waypoints(cur, level)
            if fin_w is not None:
                out = try_finish(trace + [w_wps[0][1]], fin_w.t)
                if out is not None:
                    return out
            for wp_st, wp_rec in w_wps:
                push_next(wp_st, wp_rec, trace)

            if cur_on_mover and level.allow_jump:
                res, nxt, rec = run_macro(cur, level, "ride_jump", 1.5, lambda t, s: (0, 0, t < 0.02), air_sub_dt)
                if res == "FINISH":
                    out = try_finish(trace + [rec], nxt.t)
                    if out is not None:
                        return out
                if res == "LANDED":
                    push_next(nxt, rec, trace)

        # Check if we have open drops nearby so we only test Neo angles when useful
        allow_neo_cands = (not just_waited_on_ledge) and (cur_on_mover or near_any_static_edge(cur, level))
        cands = candidate_angles(cur, level, allow_neo_angles=allow_neo_cands)
        cands.sort(key=lambda a: abs(shortest_angle_diff(a, cur.angle)))

        max_cands = 4 if just_waited_on_ledge else (9 if allow_neo_cands else 5)
        cur_mboxes = None
        if has_movers:
            cur_mboxes = level._mnow
            for i, m in enumerate(level.moving_cubes):
                m.at_into(cur.t, cur_mboxes[i])
        for target_ang in cands[:max_cands]:
            if overlaps_any_2(pw, ph, math.cos(target_ang), math.sin(target_ang), cur.x, cur.y, cur.z, level.cubes, cur_mboxes):
                continue
            rot_st = cur.copy()
            rot_rec: Optional[ActionRecord] = None
            if abs(shortest_angle_diff(target_ang, cur.angle)) > 0.03:
                rres, rdur, r_sp, r_ctrls = rotate_to(rot_st, level, target_ang)
                if rres != "OK":
                    continue
                rot_rec = ActionRecord("rotate", rdur, math.degrees(rot_st.angle), cur.pos(), rot_st.pos(), r_sp, on_moving_cube(rot_st, level), [rot_st.pos()], r_ctrls)

            base_trace = trace + ([rot_rec] if rot_rec else [])
            wall_right_ahead = has_wall_ahead(rot_st, level)

            hit_gap = False
            wps = []
            if not wall_right_ahead and not just_waited_on_ledge:
                fin_st, wps, hit_gap = walk_waypoints(rot_st, level, 1, 2.8)
                if fin_st is not None:
                    out = try_finish(base_trace + [wps[0][1]], fin_st.t)
                    if out is not None:
                        return out
                for wp_st, wp_rec in wps:
                    push_next(wp_st, wp_rec, base_trace)

            if rot_rec is None and not just_waited_on_ledge:
                fin_b, wps_b, _ = walk_waypoints(rot_st, level, -1, 0.8)
                if fin_b is not None:
                    out = try_finish(base_trace + [wps_b[0][1]], fin_b.t)
                    if out is not None:
                        return out
                for wp_st, wp_rec in wps_b:
                    push_next(wp_st, wp_rec, base_trace)

            if not level.allow_jump or wall_right_ahead:
                continue

            rot_near_ledge: Optional[bool] = None

            def need_ledge_check() -> bool:
                nonlocal rot_near_ledge
                if rot_near_ledge is None:
                    rot_near_ledge = is_near_ledge(rot_st, level)
                return rot_near_ledge

            if hit_gap or wps == [] or just_waited_on_ledge:
                for brake_t in (2.3, 0.95):
                    res, nxt, rec = run_macro(rot_st, level, "jump", 2.3, lambda t, s, bt=brake_t: (1 if t < bt else 0, 0, t < 0.02), air_sub_dt)
                    if res == "FINISH":
                        out = try_finish(base_trace + [rec], nxt.t)
                        if out is not None:
                            return out
                    if res == "LANDED":
                        push_next(nxt, rec, base_trace)

                ang_mod = (rot_st.angle % (math.pi * 0.5))
                if level.allow_rotate and (ang_mod < 0.15 or ang_mod > math.pi * 0.5 - 0.15) and need_ledge_check():
                    for turn_dir in (-1, 1):
                        res, nxt, rec = run_macro(
                            rot_st,
                            level,
                            "air_rotate_jump",
                            1.55,
                            lambda t, s, td=turn_dir: (1 if t < 0.85 else 0, td if 0.50 < t < 1.15 else 0, t < 0.02),
                            EXACT_SUB_DT,
                        )
                        if res == "FINISH":
                            out = try_finish(base_trace + [rec], nxt.t)
                            if out is not None:
                                return out
                        if res == "LANDED":
                            push_next(nxt, rec, base_trace)

            ang_off_cardinal = abs((rot_st.angle % (math.pi * 0.5)) - math.pi * 0.25)
            if level.allow_rotate and ang_off_cardinal < 0.35 and need_ledge_check():
                for turn_dir in (-1, 1):
                    res, nxt, rec = run_macro(
                        rot_st,
                        level,
                        "neo",
                        1.55,
                        lambda t, s, td=turn_dir: (1, td if t < 1.08 else 0, t < 0.02),
                        EXACT_SUB_DT,
                    )
                    if res == "FINISH":
                        out = try_finish(base_trace + [rec], nxt.t)
                        if out is not None:
                            return out
                    if res == "LANDED":
                        push_next(nxt, rec, base_trace)

    if best_near_win is not None:
        return best_near_win
    return {"solvable": False, "exact_verified": False, "time": None, "trace": [], "explored": explored, "elapsed_ms": (time.perf_counter() - t0) * 1000.0}


# ------------------------------------------------------------- Difficulty Rater


def rate_difficulty(level: Level, result: Dict) -> Dict:
    trace: List[ActionRecord] = result.get("trace", [])
    cubes = level.cubes
    spikes = level.spikes
    movers = level.moving_cubes

    min_dim = min((min(c.sx, c.sy) for c in cubes), default=200.0)
    rotations = sum(1 for r in trace if r.kind == "rotate")
    jumps = sum(1 for r in trace if r.kind in ("jump", "neo", "air_rotate_jump", "ride_jump"))
    neos = sum(1 for r in trace if r.kind == "neo")
    air_rotates = sum(1 for r in trace if r.kind == "air_rotate_jump")
    moving_rides = sum(1 for r in trace if r.on_moving or r.kind in ("wait", "ride_jump"))
    min_sp_dist = min((r.min_spike_dist for r in trace), default=999.0)

    has_non_cardinal = any(8.0 < (r.angle_deg % 90.0) < 82.0 for r in trace)

    # 1. Precision & Margin (0..32)
    precision_score = 0.0
    if min_dim <= 115:
        precision_score += 14.0
    elif min_dim <= 150:
        precision_score += 9.0
    elif min_dim <= 200:
        precision_score += 4.0

    if spikes:
        if min_sp_dist <= 18.0:
            precision_score += 14.0
        elif min_sp_dist <= 45.0:
            precision_score += 9.0
        elif min_sp_dist <= 90.0:
            precision_score += 5.0
        else:
            precision_score += 2.0
    if has_non_cardinal:
        precision_score += 4.0
    precision_score = min(32.0, precision_score)

    # 2. Aerial & Rotation Complexity (0..32)
    aerial_score = 0.0
    aerial_score += min(18.0, neos * 9.0)
    aerial_score += min(10.0, air_rotates * 8.0)
    aerial_score += min(10.0, rotations * 2.0)
    aerial_score += min(8.0, jumps * 1.4)
    aerial_score = min(32.0, aerial_score)

    # 3. Dynamic / Moving Platforms (0..18)
    dynamic_score = min(18.0, len(movers) * 4.5 + (6.0 if moving_rides > 0 else 0.0))

    # 4. Hazards & Punishment (0..18)
    hazard_score = min(14.0, len(spikes) * 2.2)
    total_area = sum(c.sx * c.sy for c in cubes)
    if total_area < 250_000 and (jumps > 0 or len(movers) > 0):
        hazard_score += 4.0
    hazard_score = min(18.0, hazard_score)

    total = round(precision_score + aerial_score + dynamic_score + hazard_score)
    if total < 24:
        tier = "tutorial"
    elif total < 55:
        tier = "normal"
    else:
        tier = "hard"

    return {
        "score": total,
        "tier": tier,
        "breakdown": {
            "precision": round(precision_score),
            "aerial_rotation": round(aerial_score),
            "moving_platforms": round(dynamic_score),
            "hazards": round(hazard_score),
        },
        "stats": {
            "rotations": rotations,
            "jumps": jumps,
            "neos": neos,
            "air_rotates": air_rotates,
            "moving_cubes": len(movers),
            "spikes": len(spikes),
            "min_platform_width": min_dim,
            "min_spike_clearance": round(min_sp_dist, 1),
        },
    }


def main() -> None:
    parser = argparse.ArgumentParser(description="Auto-test and rate 3D Flatformer .level files.")
    parser.add_argument("files", nargs="*", help="Level files to test (defaults to assets/data/level/level*.level)")
    parser.add_argument("--budget", type=float, default=3.5, help="Max solver seconds per level")
    args = parser.parse_args()

    if args.files:
        paths = [Path(f) for f in args.files]
    else:
        level_dir = Path(__file__).resolve().parent.parent / "assets" / "data" / "level"
        def lvl_num(p: Path) -> int:
            m = re.match(r"level(\d+)$", p.stem)
            return int(m.group(1)) if m else 9999
        paths = sorted(level_dir.glob("*.level"), key=lvl_num)

    print(f"Testing {len(paths)} level(s)...\n")
    print(f"{'Level':<14} {'Declared':<9} {'Status':<11} {'ClearTime':<10} {'Rated':<9} {'Score':<6} {'Breakdown (P/A/M/H)':<22} {'Details'}")
    print("-" * 118)

    for p in paths:
        lvl = parse_level(p)
        res = solve_level(lvl, time_budget=args.budget)
        rating = rate_difficulty(lvl, res)
        status = "SOLVABLE" if res["solvable"] else "TIMEOUT"
        if res["solvable"] and not res["exact_verified"]:
            status = "NEAR-WIN"
        ctime = f"{res['time']:.2f}s" if res["solvable"] else f">{args.budget:.1f}s"
        bd = rating["breakdown"]
        st = rating["stats"]
        bd_str = f"{bd['precision']}/{bd['aerial_rotation']}/{bd['moving_platforms']}/{bd['hazards']}"
        detail = f"rot={st['rotations']} jmp={st['jumps']} neo={st['neos']} mov={st['moving_cubes']} spk={st['spikes']} minW={int(st['min_platform_width'])}"
        print(f"{p.name:<14} {lvl.declared_type:<9} {status:<11} {ctime:<10} {rating['tier']:<9} {rating['score']:<6} {bd_str:<22} {detail}")


if __name__ == "__main__":
    main()
