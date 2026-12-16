// Auto Level Tester & Difficulty Rater for 3D Flatformer
// Mirrors src/game/Player.cpp, src/game/MovingCube.cpp, and src/states/LevelState.cpp.

(function () {
  const GRAVITY = 1000.0;
  const JUMP_STRENGTH = 600.0;
  const MOVE_SPEED = 300.0;
  const ROT_SPEED = 2.5;
  const MAX_FALL_SPEED = 1500.0;
  const EXACT_SUB_DT = 1.0 / 240.0;
  const SEARCH_SUB_DT = 1.0 / 60.0;
  const SIM_DT = 1.0 / 60.0;
  const DEATH_WORLD_Z = -300.0;

  function boxFromObj(o) {
    const px = Number(o.position.x) || 0;
    const py = Number(o.position.y) || 0;
    const pz = Number(o.position.z) || 0;
    const sx = Number(o.size.x) || 0;
    const sy = Number(o.size.y) || 0;
    const sz = Number(o.size.z) || 0;
    return {
      x: Math.min(px, px + sx),
      y: Math.min(py, py + sy),
      z: Math.min(pz, pz + sz),
      sx: Math.abs(sx),
      sy: Math.abs(sy),
      sz: Math.abs(sz)
    };
  }

  function movingBoxAt(m, t) {
    const tlen = Math.hypot(m.tx, m.ty, m.tz);
    if (tlen <= 0 || m.speed <= 0) {
      return { x: m.x, y: m.y, z: m.z, sx: m.sx, sy: m.sy, sz: m.sz };
    }
    const halfP = tlen / m.speed;
    const cycle = t % (2.0 * halfP);
    const frac = cycle <= halfP ? (cycle / halfP) : (2.0 - cycle / halfP);
    return {
      x: m.x + m.tx * frac,
      y: m.y + m.ty * frac,
      z: m.z + m.tz * frac,
      sx: m.sx,
      sy: m.sy,
      sz: m.sz
    };
  }

  function normalizeLevel(raw) {
    const disabled = new Set(raw.disabledControls || []);
    const cubes = (raw.cubes || []).map(boxFromObj);
    const spikes = (raw.spikes || []).map(boxFromObj);
    const movingCubes = (raw.movingCubes || []).map(m => {
      const b = boxFromObj(m);
      return {
        ...b,
        tx: Number(m.travel?.x) || 0,
        ty: Number(m.travel?.y) || 0,
        tz: Number(m.travel?.z) || 0,
        speed: Math.max(0, Number(m.speed) || 0)
      };
    });
    const mCount = movingCubes.length;
    const playerSize = [Math.max(1, Number(raw.playerSize.x) || 80), Math.max(1, Number(raw.playerSize.y) || 80)];
    const finish = boxFromObj(raw.finish);
    let deadZ = finish.z - playerSize[1] - 10;
    for (const c of cubes) deadZ = Math.min(deadZ, c.z + c.sz - 10);
    for (const m of movingCubes) deadZ = Math.min(deadZ, m.z + m.sz + Math.min(0, m.tz) - 10);
    return {
      declaredType: raw.type || "normal",
      playerPos: [Number(raw.playerPosition.x) || 0, Number(raw.playerPosition.y) || 0, Number(raw.playerPosition.z) || 0],
      playerSize,
      cubes,
      spikes,
      movingCubes,
      finish,
      starTimes: raw.starTimes || [15, 30, 60],
      allowJump: !disabled.has("jump"),
      allowRotate: !disabled.has("rotate"),
      _deadZ: deadZ,
      _scratch: {
        mNow: Array.from({ length: mCount }, () => ({ x: 0, y: 0, z: 0, sx: 0, sy: 0, sz: 0 })),
        mNext: Array.from({ length: mCount }, () => ({ x: 0, y: 0, z: 0, sx: 0, sy: 0, sz: 0 })),
        wasOn: new Uint8Array(mCount)
      }
    };
  }

  function movingBoxInto(m, t, out) {
    const tlen = Math.hypot(m.tx, m.ty, m.tz);
    if (tlen <= 0 || m.speed <= 0) {
      out.x = m.x; out.y = m.y; out.z = m.z;
    } else {
      const halfP = tlen / m.speed;
      const cycle = t % (2.0 * halfP);
      const frac = cycle <= halfP ? (cycle / halfP) : (2.0 - cycle / halfP);
      out.x = m.x + m.tx * frac;
      out.y = m.y + m.ty * frac;
      out.z = m.z + m.tz * frac;
    }
    out.sx = m.sx; out.sy = m.sy; out.sz = m.sz;
  }

  function horizOverlapsXY(pw, dx, dy, ox, oy, box, touch) {
    let s0 = -1e18, s1 = 1e18;
    if (dx > -1e-6 && dx < 1e-6) {
      if (ox < box.x || ox > box.x + box.sx) return false;
    } else {
      let a = (box.x - ox) / dx, b = (box.x + box.sx - ox) / dx;
      if (a > b) { const tmp = a; a = b; b = tmp; }
      if (a > s0) s0 = a;
      if (b < s1) s1 = b;
    }
    if (dy > -1e-6 && dy < 1e-6) {
      if (oy < box.y || oy > box.y + box.sy) return false;
    } else {
      let a = (box.y - oy) / dy, b = (box.y + box.sy - oy) / dy;
      if (a > b) { const tmp = a; a = b; b = tmp; }
      if (a > s0) s0 = a;
      if (b < s1) s1 = b;
    }
    if (s0 > s1) return false;
    return touch ? (s1 >= 0 && s0 <= pw) : (s0 < s1 && s1 > 0 && s0 < pw);
  }

  function horizOverlaps(psize, angle, pos, box, touch) {
    return horizOverlapsXY(psize[0], Math.cos(angle), Math.sin(angle), pos[0], pos[1], box, touch);
  }

  function overlapsScalar(pw, ph, dx, dy, ox, oy, oz, box, htouch, vtouch) {
    const pt = oz + ph, cb = box.z, ct = box.z + box.sz;
    if (vtouch ? (pt < cb || oz > ct) : (pt <= cb || oz >= ct)) return false;
    return horizOverlapsXY(pw, dx, dy, ox, oy, box, htouch);
  }

  function overlaps(psize, angle, pos, box, htouch, vtouch) {
    return overlapsScalar(psize[0], psize[1], Math.cos(angle), Math.sin(angle), pos[0], pos[1], pos[2], box, htouch, vtouch);
  }

  function overlapsCubeList(pw, ph, dx, dy, ox, oy, oz, cubes) {
    const pt = oz + ph;
    const absDx = dx < 0 ? -dx : dx, absDy = dy < 0 ? -dy : dy;
    for (let i = 0; i < cubes.length; i++) {
      const c = cubes[i];
      if (pt <= c.z || oz >= c.z + c.sz) continue;
      let s0 = -1e18, s1 = 1e18;
      if (absDx < 1e-6) {
        if (ox < c.x || ox > c.x + c.sx) continue;
      } else {
        let a = (c.x - ox) / dx, b = (c.x + c.sx - ox) / dx;
        if (a > b) { const tmp = a; a = b; b = tmp; }
        if (a > s0) s0 = a;
        if (b < s1) s1 = b;
      }
      if (absDy < 1e-6) {
        if (oy < c.y || oy > c.y + c.sy) continue;
      } else {
        let a = (c.y - oy) / dy, b = (c.y + c.sy - oy) / dy;
        if (a > b) { const tmp = a; a = b; b = tmp; }
        if (a > s0) s0 = a;
        if (b < s1) s1 = b;
      }
      if (s0 < s1 && s1 > 0 && s0 < pw) return true;
    }
    return false;
  }

  function overlapsAny2(pw, ph, dx, dy, ox, oy, oz, staticCubes, mboxes) {
    if (overlapsCubeList(pw, ph, dx, dy, ox, oy, oz, staticCubes)) return true;
    if (mboxes && mboxes.length && overlapsCubeList(pw, ph, dx, dy, ox, oy, oz, mboxes)) return true;
    return false;
  }

  function overlapsAny(psize, angle, pos, cubes) {
    return overlapsCubeList(psize[0], psize[1], Math.cos(angle), Math.sin(angle), pos[0], pos[1], pos[2], cubes);
  }

  function cloneState(s) {
    return { x: s.x, y: s.y, z: s.z, angle: s.angle, t: s.t, up: s.up, onGround: s.onGround };
  }

  function stepFrame(st, level, moveDir, turnDir, jump, dt = SIM_DT, maxSubDt = SEARCH_SUB_DT) {
    const pw = level.playerSize[0], ph = level.playerSize[1];
    const staticCubes = level.cubes;
    const movers = level.movingCubes;
    const hasMovers = movers.length > 0;
    const steps = Math.max(1, Math.ceil(dt / maxSubDt));
    const subDt = dt / steps;
    let tCur = st.t;
    let px = st.x, py = st.y, pz = st.z;

    let mNow = null, mNext = null, wasOn = null;
    if (hasMovers) {
      mNow = level._scratch.mNow;
      mNext = level._scratch.mNext;
      wasOn = level._scratch.wasOn;
      for (let i = 0; i < movers.length; i++) movingBoxInto(movers[i], tCur, mNow[i]);
    }

    let dx = Math.cos(st.angle), dy = Math.sin(st.angle);
    if (turnDir !== 0) {
      const newAngle = st.angle + turnDir * ROT_SPEED * dt;
      const ndx = Math.cos(newAngle), ndy = Math.sin(newAngle);
      if (!overlapsAny2(pw, ph, ndx, ndy, px, py, pz, staticCubes, mNow)) {
        st.angle = newAngle;
        dx = ndx; dy = ndy;
      }
    }
    if (jump && st.onGround) {
      st.up = JUMP_STRENGTH;
      st.onGround = false;
    }

    const fwdStep = moveDir * MOVE_SPEED * subDt;
    const mx = dx * fwdStep, my = dy * fwdStep;

    for (let s = 0; s < steps; s++) {
      if (hasMovers) {
        for (let i = 0; i < movers.length; i++) {
          const oldB = mNow[i];
          const ct = oldB.z + oldB.sz;
          wasOn[i] = (st.onGround && st.up <= 0 && Math.abs(pz - ct) <= 0.05 && horizOverlapsXY(pw, dx, dy, px, py, oldB, false)) ? 1 : 0;
        }
        tCur += subDt;
        for (let i = 0; i < movers.length; i++) movingBoxInto(movers[i], tCur, mNext[i]);

        for (let i = 0; i < movers.length; i++) {
          if (!wasOn[i]) continue;
          const oldB = mNow[i], newB = mNext[i];
          const mvx = newB.x - oldB.x, mvy = newB.y - oldB.y, mvz = newB.z - oldB.z;
          if (mvx === 0 && mvy === 0 && mvz === 0) continue;
          if (!overlapsAny2(pw, ph, dx, dy, px, py, newB.z + newB.sz, staticCubes, mNext)) pz = newB.z + newB.sz;
          if (mvx !== 0 || mvy !== 0) {
            if (!overlapsAny2(pw, ph, dx, dy, px + mvx, py + mvy, pz, staticCubes, mNext)) {
              px += mvx; py += mvy;
            } else if (mvx !== 0 && !overlapsAny2(pw, ph, dx, dy, px + mvx, py, pz, staticCubes, mNext)) {
              px += mvx;
            } else if (mvy !== 0 && !overlapsAny2(pw, ph, dx, dy, px, py + mvy, pz, staticCubes, mNext)) {
              py += mvy;
            }
          }
        }
        const tmp = mNow; mNow = mNext; mNext = tmp;
      } else {
        tCur += subDt;
      }

      st.up = Math.max(st.up - GRAVITY * subDt, -MAX_FALL_SPEED);
      if (mx !== 0 || my !== 0) {
        if (!overlapsAny2(pw, ph, dx, dy, px + mx, py + my, pz, staticCubes, mNow)) {
          px += mx; py += my;
        } else if (mx !== 0 && !overlapsAny2(pw, ph, dx, dy, px + mx, py, pz, staticCubes, mNow)) {
          px += mx;
        } else if (my !== 0 && !overlapsAny2(pw, ph, dx, dy, px, py + my, pz, staticCubes, mNow)) {
          py += my;
        }
      }

      const candZ = pz + st.up * subDt;
      st.onGround = false;
      let landing = false, blocked = false, lh = 0;
      for (let i = 0; i < staticCubes.length; i++) {
        const c = staticCubes[i];
        const ct = c.z + c.sz;
        if (st.up <= 0 && pz >= ct && overlapsScalar(pw, ph, dx, dy, px, py, candZ, c, true, false)) {
          lh = landing ? Math.max(lh, ct) : ct;
          landing = true;
        } else if (overlapsScalar(pw, ph, dx, dy, px, py, candZ, c, false, false)) {
          blocked = true;
        }
      }
      if (hasMovers) {
        for (let i = 0; i < movers.length; i++) {
          const c = mNow[i];
          const ct = c.z + c.sz;
          if (st.up <= 0 && pz >= ct && overlapsScalar(pw, ph, dx, dy, px, py, candZ, c, true, false)) {
            lh = landing ? Math.max(lh, ct) : ct;
            landing = true;
          } else if (overlapsScalar(pw, ph, dx, dy, px, py, candZ, c, false, false)) {
            blocked = true;
          }
        }
      }
      if (landing) {
        pz = lh; st.up = 0; st.onGround = true;
      } else if (blocked) {
        st.up = 0;
      } else {
        pz = candZ;
      }
    }

    st.x = px; st.y = py; st.z = pz; st.t = tCur;
    for (let i = 0; i < level.spikes.length; i++) {
      if (overlapsScalar(pw, ph, dx, dy, px, py, pz, level.spikes[i], true, true)) return "SPIKE";
    }
    if (overlapsScalar(pw, ph, dx, dy, px, py, pz, level.finish, true, true)) return "FINISH";
    if (pz + ph < DEATH_WORLD_Z) return "FALL";
    return "OK";
  }

  function pointToBoxXYDist(px, py, b) {
    const dx = Math.max(b.x - px, 0, px - (b.x + b.sx));
    const dy = Math.max(b.y - py, 0, py - (b.y + b.sy));
    return Math.hypot(dx, dy);
  }

  function minSpikeClearance(st, level) {
    if (!level.spikes.length) return 999;
    let best = 999;
    const p0x = st.x, p0y = st.y;
    const p1x = st.x + Math.cos(st.angle) * level.playerSize[0];
    const p1y = st.y + Math.sin(st.angle) * level.playerSize[0];
    const pb = st.z, pt = st.z + level.playerSize[1];
    for (let i = 0; i < level.spikes.length; i++) {
      const sp = level.spikes[i];
      if (pt < sp.z - 20 || pb > sp.z + sp.sz + 20) continue;
      for (const k of [0, 0.5, 1]) {
        const d = pointToBoxXYDist(p0x + (p1x - p0x) * k, p0y + (p1y - p0y) * k, sp);
        if (d < best) best = d;
      }
    }
    return best;
  }

  function onMovingCube(st, level) {
    if (!st.onGround || !level.movingCubes.length) return false;
    const pos = [st.x, st.y, st.z];
    for (let i = 0; i < level.movingCubes.length; i++) {
      const b = movingBoxAt(level.movingCubes[i], st.t);
      if (Math.abs(st.z - (b.z + b.sz)) <= 0.12 && horizOverlaps(level.playerSize, st.angle, pos, b, true)) return true;
    }
    return false;
  }

  function nearAnyMovingCube(st, level) {
    for (const m of level.movingCubes) {
      const minx = Math.min(m.x, m.x + m.tx) - 420;
      const maxx = Math.max(m.x, m.x + m.tx) + m.sx + 420;
      const miny = Math.min(m.y, m.y + m.ty) - 420;
      const maxy = Math.max(m.y, m.y + m.ty) + m.sy + 420;
      const minz = Math.min(m.z, m.z + m.tz) - 240;
      const maxz = Math.max(m.z, m.z + m.tz) + m.sz + 240;
      if (st.x >= minx && st.x <= maxx && st.y >= miny && st.y <= maxy && st.z >= minz && st.z <= maxz) return true;
    }
    return false;
  }

  function shortestAngleDiff(target, current) {
    let d = (target - current + Math.PI) % (2 * Math.PI);
    if (d < 0) d += 2 * Math.PI;
    return d - Math.PI;
  }

  function rotateTo(st, level, targetRad, maxTime = 1.6) {
    let minSp = minSpikeClearance(st, level);
    let elapsed = 0;
    const ctrls = [];
    while (elapsed < maxTime) {
      const diff = shortestAngleDiff(targetRad, st.angle);
      if (Math.abs(diff) <= 1e-4) return { status: "OK", elapsed, minSp, ctrls };
      const tdir = diff > 0 ? 1 : -1;
      const dt = Math.min(SIM_DT, Math.abs(diff) / ROT_SPEED);
      const prevAng = st.angle;
      const res = stepFrame(st, level, 0, tdir, false, dt, SEARCH_SUB_DT);
      ctrls.push([dt, 0, tdir, false]);
      elapsed += dt;
      minSp = Math.min(minSp, minSpikeClearance(st, level));
      if (res !== "OK") return { status: res, elapsed, minSp, ctrls };
      if (Math.abs(st.angle - prevAng) < 1e-6) return { status: "BLOCKED", elapsed, minSp, ctrls };
    }
    return { status: "TIMEOUT", elapsed, minSp, ctrls };
  }

  function moverReadyWaitTimes(st, level) {
    const waitTimes = [];
    let onMover = null;
    const pos = [st.x, st.y, st.z];
    for (const m of level.movingCubes) {
      const b = movingBoxAt(m, st.t);
      if (Math.abs(st.z - (b.z + b.sz)) <= 0.15 && horizOverlaps(level.playerSize, st.angle, pos, b, true)) {
        onMover = m;
        break;
      }
    }

    if (onMover) {
      const tlen = Math.hypot(onMover.tx, onMover.ty, onMover.tz);
      if (onMover.speed > 0 && tlen > 0) {
        const halfP = tlen / onMover.speed;
        const fracs = [0.0, 1.0];
        if (Math.abs(onMover.tz) > 10) {
          for (const c of level.cubes) {
            const frac = ((c.z + c.sz) - (onMover.z + onMover.sz)) / onMover.tz;
            if (frac > 0.05 && frac < 0.95) fracs.push(frac);
          }
        }
        const k0 = Math.max(0, Math.floor(st.t / (2 * halfP)));
        for (const frac of fracs) {
          for (let k = k0; k <= k0 + 2; k++) {
            for (const ct of [k * 2 * halfP + frac * halfP, (k + 1) * 2 * halfP - frac * halfP]) {
              const dt = ct - st.t;
              if (dt >= 0.15 && dt <= 16.0) waitTimes.push(dt);
            }
          }
        }
        for (const stepT of [0.9, 1.8, 2.7, 3.6]) {
          if (stepT <= halfP + 0.3) waitTimes.push(stepT);
        }
      }
    } else {
      for (const m of level.movingCubes) {
        const minx = Math.min(m.x, m.x + m.tx) - 420;
        const maxx = Math.max(m.x, m.x + m.tx) + m.sx + 420;
        const miny = Math.min(m.y, m.y + m.ty) - 420;
        const maxy = Math.max(m.y, m.y + m.ty) + m.sy + 420;
        if (st.x < minx || st.x > maxx || st.y < miny || st.y > maxy) continue;
        const tlen = Math.hypot(m.tx, m.ty, m.tz);
        if (m.speed <= 0 || tlen <= 0) continue;
        const halfP = tlen / m.speed;
        const denom = m.tx * m.tx + m.ty * m.ty + m.tz * m.tz;
        const cx0 = m.x + m.sx * 0.5, cy0 = m.y + m.sy * 0.5, cz0 = m.z + m.sz;
        const bestFrac = Math.max(0, Math.min(1, ((st.x - cx0) * m.tx + (st.y - cy0) * m.ty + (st.z - cz0) * m.tz) / denom));
        const k0 = Math.max(0, Math.floor(st.t / (2 * halfP)));
        for (const frac of [bestFrac, 0.0, 1.0]) {
          for (let k = k0; k <= k0 + 2; k++) {
            for (const ct of [k * 2 * halfP + frac * halfP, (k + 1) * 2 * halfP - frac * halfP]) {
              const dt = ct - st.t;
              if (dt >= 0.15 && dt <= 18.5) waitTimes.push(dt);
            }
          }
        }
      }
    }

    waitTimes.sort((a, b) => a - b);
    const unique = [];
    for (const w of waitTimes) {
      if (!unique.length || w - unique[unique.length - 1] > 0.45) unique.push(w);
    }
    return unique.slice(0, 5);
  }

  function waitWaypoints(initState, level) {
    const targets = moverReadyWaitTimes(initState, level);
    if (!targets.length) return { finish: null, waypoints: [] };
    const st = cloneState(initState);
    const startPos = [st.x, st.y, st.z];
    const pts = [startPos];
    const ctrls = [];
    let minSp = minSpikeClearance(st, level);
    const waypoints = [];
    const onMover = onMovingCube(st, level);
    let tLocal = 0, targetIdx = 0;

    const maxWait = targets[targets.length - 1];
    const maxChunk = onMover ? 0.05 : 0.12;
    let stepIdx = 0;
    while (targetIdx < targets.length && tLocal < maxWait - 1e-4) {
      const nextT = targets[targetIdx];
      const stepDt = Math.min(maxChunk, Math.max(1e-3, nextT - tLocal));
      const res = stepFrame(st, level, 0, 0, false, stepDt, stepDt);
      ctrls.push([stepDt, 0, 0, false]);
      tLocal += stepDt;
      stepIdx++;
      minSp = Math.min(minSp, minSpikeClearance(st, level));
      if (stepIdx % 6 === 0 || res === "FINISH") pts.push([st.x, st.y, st.z]);
      if (res === "FINISH") {
        return {
          finish: st,
          waypoints: [[st, { kind: "wait", duration: tLocal, angleDeg: st.angle * 180 / Math.PI, minSpikeDist: minSp, onMoving: onMover, points: pts.slice(), controls: ctrls.slice() }]]
        };
      }
      if (res !== "OK" || !st.onGround) break;
      while (targetIdx < targets.length && tLocal >= targets[targetIdx] - 1e-4) {
        waypoints.push([cloneState(st), { kind: "wait", duration: tLocal, angleDeg: st.angle * 180 / Math.PI, minSpikeDist: minSp, onMoving: onMover, points: pts.slice(), controls: ctrls.slice() }]);
        targetIdx++;
      }
    }
    return { finish: null, waypoints };
  }

  function walkWaypoints(initState, level, mdir, maxDur = 2.6) {
    const st = cloneState(initState);
    const startPos = [st.x, st.y, st.z];
    const pts = [startPos];
    const ctrls = [];
    let minSp = minSpikeClearance(st, level);
    let movingUsed = onMovingCube(st, level);
    const waypoints = [];
    let hitGapOrHazard = false;

    const stepDt = level.spikes.length ? (1.0 / 30.0) : 0.05;
    const stepSub = level.spikes.length ? SEARCH_SUB_DT : stepDt;
    const steps = Math.max(1, Math.round(maxDur / stepDt));
    let lastEmitDist = 0, tLocal = 0;
    for (let i = 0; i < steps; i++) {
      const prev = cloneState(st);
      const res = stepFrame(st, level, mdir, 0, false, stepDt, stepSub);
      ctrls.push([stepDt, mdir, 0, false]);
      tLocal += stepDt;
      minSp = Math.min(minSp, minSpikeClearance(st, level));
      if (st.onGround && onMovingCube(st, level)) movingUsed = true;
      if (i % 3 === 0 || res === "FINISH") pts.push([st.x, st.y, st.z]);

      if (res === "FINISH") {
        return {
          finish: st,
          waypoints: [[st, { kind: "walk", duration: tLocal, angleDeg: st.angle * 180 / Math.PI, minSpikeDist: minSp, onMoving: movingUsed, points: pts.slice(), controls: ctrls.slice() }]],
          hitGap: false
        };
      }
      if (res !== "OK" || !st.onGround) {
        hitGapOrHazard = true;
        if (Math.hypot(prev.x - startPos[0], prev.y - startPos[1]) > 12) {
          waypoints.push([prev, { kind: "walk", duration: tLocal - stepDt, angleDeg: prev.angle * 180 / Math.PI, minSpikeDist: minSp, onMoving: movingUsed, points: pts.slice(), controls: ctrls.slice(0, -1) }]);
        }
        break;
      }

      const dist = Math.hypot(st.x - startPos[0], st.y - startPos[1]);
      const movedStep = Math.hypot(st.x - prev.x, st.y - prev.y);
      if (movedStep < 0.25 * (stepDt / SIM_DT) && !movingUsed) {
        if (dist > 12) {
          waypoints.push([cloneState(st), { kind: "walk", duration: tLocal, angleDeg: st.angle * 180 / Math.PI, minSpikeDist: minSp, onMoving: movingUsed, points: pts.slice(), controls: ctrls.slice() }]);
        }
        break;
      }
      if (dist - lastEmitDist >= 140) {
        lastEmitDist = dist;
        waypoints.push([cloneState(st), { kind: "walk", duration: tLocal, angleDeg: st.angle * 180 / Math.PI, minSpikeDist: minSp, onMoving: movingUsed, points: pts.slice(), controls: ctrls.slice() }]);
      }
    }
    return { finish: null, waypoints, hitGap: hitGapOrHazard };
  }

  function runMacro(initState, level, kind, maxDur, ctrlFn, subDt = SEARCH_SUB_DT) {
    const st = cloneState(initState);
    const startPos = [st.x, st.y, st.z];
    const pts = [startPos];
    const ctrls = [];
    let minSp = minSpikeClearance(st, level);
    let movingUsed = onMovingCube(st, level);
    const steps = Math.max(1, Math.round(maxDur / SIM_DT));
    let tLocal = 0;

    for (let i = 0; i < steps; i++) {
      const [mdir, tdir, jump] = ctrlFn(tLocal, st);
      const res = stepFrame(st, level, mdir, tdir, jump, SIM_DT, subDt);
      ctrls.push([SIM_DT, mdir, tdir, jump]);
      tLocal += SIM_DT;
      minSp = Math.min(minSp, minSpikeClearance(st, level));
      if (st.onGround && onMovingCube(st, level)) movingUsed = true;
      if (i % 5 === 0 || res === "FINISH") pts.push([st.x, st.y, st.z]);
      if (res !== "OK") {
        return { status: res, state: st, rec: { kind, duration: tLocal, angleDeg: st.angle * 180 / Math.PI, minSpikeDist: minSp, onMoving: movingUsed, points: pts, controls: ctrls } };
      }
      if (!st.onGround && st.up <= 0 && st.z < level._deadZ) {
        return { status: "FALL", state: st, rec: { kind, duration: tLocal, angleDeg: st.angle * 180 / Math.PI, minSpikeDist: minSp, onMoving: movingUsed, points: pts, controls: ctrls } };
      }
      if ((kind === "jump" || kind === "neo" || kind === "air_rotate_jump" || kind === "ride_jump") && tLocal > 0.15 && st.onGround) {
        pts.push([st.x, st.y, st.z]);
        return { status: "LANDED", state: st, rec: { kind, duration: tLocal, angleDeg: st.angle * 180 / Math.PI, minSpikeDist: minSp, onMoving: movingUsed, points: pts, controls: ctrls } };
      }
    }
    pts.push([st.x, st.y, st.z]);
    return { status: "OK", state: st, rec: { kind, duration: tLocal, angleDeg: st.angle * 180 / Math.PI, minSpikeDist: minSp, onMoving: movingUsed, points: pts, controls: ctrls } };
  }

  function verifyExactTrace(level, trace) {
    const st = { x: level.playerPos[0], y: level.playerPos[1], z: level.playerPos[2], angle: 0, t: 0, up: 0, onGround: true };
    for (const rec of trace) {
      for (const [dt, mdir, tdir, jump] of rec.controls) {
        const res = stepFrame(st, level, mdir, tdir, jump, dt, EXACT_SUB_DT);
        if (res === "FINISH") return { ok: true, time: st.t };
        if (res === "SPIKE" || res === "FALL") return { ok: false, time: st.t };
      }
    }
    return { ok: false, time: st.t };
  }

  function candidateAngles(st, level, allowNeo) {
    if (!level.allowRotate) return [st.angle];
    const angles = [st.angle];
    for (let i = 0; i < 4; i++) angles.push(i * Math.PI * 0.5);
    const fcx = level.finish.x + level.finish.sx * 0.5;
    const fcy = level.finish.y + level.finish.sy * 0.5;
    angles.push(Math.atan2(fcy - st.y, fcx - st.x));
    for (const b of level.cubes) {
      const cx = b.x + b.sx * 0.5, cy = b.y + b.sy * 0.5;
      const d = Math.hypot(cx - st.x, cy - st.y);
      if (d > 35 && d < 650) angles.push(Math.atan2(cy - st.y, cx - st.x));
    }
    for (const m of level.movingCubes) {
      const b = movingBoxAt(m, st.t);
      const cx = b.x + b.sx * 0.5, cy = b.y + b.sy * 0.5;
      const d = Math.hypot(cx - st.x, cy - st.y);
      if (d > 35 && d < 650) angles.push(Math.atan2(cy - st.y, cx - st.x));
    }
    if (allowNeo) {
      for (let i = 0; i < 4; i++) angles.push((i * 2 + 1) * Math.PI * 0.25);
      for (const base of [0, Math.PI * 0.5, Math.PI, -Math.PI * 0.5]) {
        angles.push(base + 52 * Math.PI / 180);
        angles.push(base - 52 * Math.PI / 180);
      }
    }
    const unique = [];
    for (const a of angles) {
      let norm = (a + Math.PI) % (2 * Math.PI);
      if (norm < 0) norm += 2 * Math.PI;
      norm -= Math.PI;
      if (unique.every(u => Math.abs(shortestAngleDiff(norm, u)) > 8 * Math.PI / 180)) unique.push(norm);
    }
    return unique;
  }

  function isNearLedge(st, level) {
    const probe = cloneState(st);
    const pdt = 0.037;
    for (let i = 0; i < 10; i++) {
      const res = stepFrame(probe, level, 1, 0, false, pdt, pdt);
      if (!probe.onGround || res === "FALL") return true;
      if (res === "SPIKE") return false;
    }
    return false;
  }

  function hasWallAhead(st, level) {
    const dx = Math.cos(st.angle), dy = Math.sin(st.angle);
    const nx = st.x + dx * 25, ny = st.y + dy * 25;
    let mNow = null;
    if (level.movingCubes.length) {
      mNow = level._scratch.mNow;
      for (let i = 0; i < level.movingCubes.length; i++) movingBoxInto(level.movingCubes[i], st.t, mNow[i]);
    }
    return overlapsAny2(level.playerSize[0], level.playerSize[1], dx, dy, nx, ny, st.z + 5, level.cubes, mNow);
  }

  function nearAnyStaticEdge(st, level, margin = 135) {
    const x = st.x, y = st.y, z = st.z;
    for (let i = 0; i < level.cubes.length; i++) {
      const c = level.cubes[i];
      if (Math.abs(z - (c.z + c.sz)) > 2) continue;
      if (x >= c.x && x <= c.x + c.sx && y >= c.y && y <= c.y + c.sy) {
        if (x - c.x > margin && (c.x + c.sx) - x > margin && y - c.y > margin && (c.y + c.sy) - y > margin) {
          return false;
        }
      }
    }
    return true;
  }

  class MinHeap {
    constructor() { this.a = []; }
    push(x) {
      this.a.push(x);
      let i = this.a.length - 1;
      while (i > 0) {
        const p = (i - 1) >> 1;
        if (this.a[p].f <= this.a[i].f) break;
        const tmp = this.a[p]; this.a[p] = this.a[i]; this.a[i] = tmp; i = p;
      }
    }
    pop() {
      const top = this.a[0], last = this.a.pop();
      if (this.a.length) {
        this.a[0] = last;
        let i = 0;
        const n = this.a.length;
        while (true) {
          let best = i;
          const l = 2 * i + 1, r = 2 * i + 2;
          if (l < n && this.a[l].f < this.a[best].f) best = l;
          if (r < n && this.a[r].f < this.a[best].f) best = r;
          if (best === i) break;
          const tmp = this.a[i]; this.a[i] = this.a[best]; this.a[best] = tmp; i = best;
        }
      }
      return top;
    }
    get length() { return this.a.length; }
  }

  function solveLevel(level, timeBudgetMs = 2500) {
    const t0 = performance.now();
    const start = { x: level.playerPos[0], y: level.playerPos[1], z: level.playerPos[2], angle: 0, t: 0, up: 0, onGround: true };
    const finC = [level.finish.x + level.finish.sx * 0.5, level.finish.y + level.finish.sy * 0.5, level.finish.z + level.finish.sz * 0.5];
    const cell = level.spikes.length ? 48 : 64;
    const AIR_SUB_DT = level.spikes.length ? EXACT_SUB_DT : SEARCH_SUB_DT;
    const pw = level.playerSize[0], ph = level.playerSize[1];
    const hasMovers = level.movingCubes.length > 0;

    function heuristic(st) {
      return Math.hypot(st.x - finC[0], st.y - finC[1], st.z - finC[2]) / MOVE_SPEED;
    }

    function stateKey(st, isWait = false) {
      const phaseBin = (hasMovers && (isWait || onMovingCube(st, level))) ? Math.round((st.t % 20) / 1.6) : 0;
      const angBin = level.allowRotate ? 0 : (Math.round((((st.angle % (2 * Math.PI)) + 2 * Math.PI) % (2 * Math.PI)) / (Math.PI * 0.5)) % 4);
      return `${Math.round(st.x / cell)},${Math.round(st.y / cell)},${Math.round(st.z / 24)},${phaseBin * 4 + angBin}`;
    }

    const pq = new MinHeap();
    pq.push({ f: heuristic(start), g: 0, st: start, trace: [] });
    const bestG = new Map([[stateKey(start), 0]]);
    let explored = 0;
    let bestNearWin = null;

    function tryFinish(trace, clearT) {
      const exact = verifyExactTrace(level, trace);
      const res = {
        solvable: true,
        exactVerified: exact.ok,
        time: exact.ok ? exact.time : clearT,
        trace,
        explored,
        elapsedMs: performance.now() - t0
      };
      if (exact.ok) return res;
      if (!bestNearWin) bestNearWin = res;
      return null;
    }

    while (pq.length > 0 && (performance.now() - t0) < timeBudgetMs) {
      const { st: cur, trace } = pq.pop();
      explored++;

      function pushNext(nxt, rec, subTrace) {
        const k = stateKey(nxt, rec.kind === "wait");
        const ng = nxt.t;
        const prev = bestG.get(k);
        if (prev === undefined || ng + 0.08 < prev) {
          bestG.set(k, ng);
          pq.push({ f: ng * 0.25 + 2.0 * heuristic(nxt), g: ng, st: nxt, trace: subTrace.concat([rec]) });
        }
      }

      const curOnMover = onMovingCube(cur, level);
      const justWaited = trace.length > 0 && trace[trace.length - 1].kind === "wait";
      const justWaitedOnLedge = !curOnMover && justWaited;

      if ((curOnMover || (nearAnyMovingCube(cur, level) && isNearLedge(cur, level))) && !justWaited) {
        const w = waitWaypoints(cur, level);
        if (w.finish) {
          const out = tryFinish(trace.concat([w.waypoints[0][1]]), w.finish.t);
          if (out) return out;
        }
        for (const [wpSt, wpRec] of w.waypoints) pushNext(wpSt, wpRec, trace);

        if (curOnMover && level.allowJump) {
          const rj = runMacro(cur, level, "ride_jump", 1.5, t => [0, 0, t < 0.02], AIR_SUB_DT);
          if (rj.status === "FINISH") {
            const out = tryFinish(trace.concat([rj.rec]), rj.state.t);
            if (out) return out;
          }
          if (rj.status === "LANDED") pushNext(rj.state, rj.rec, trace);
        }
      }

      const allowNeoCands = !justWaitedOnLedge && (curOnMover || nearAnyStaticEdge(cur, level));
      const cands = candidateAngles(cur, level, allowNeoCands);
      cands.sort((a, b) => Math.abs(shortestAngleDiff(a, cur.angle)) - Math.abs(shortestAngleDiff(b, cur.angle)));
      const maxCands = justWaitedOnLedge ? 4 : (allowNeoCands ? 9 : 5);
      let curMboxes = null;
      if (hasMovers) {
        curMboxes = level._scratch.mNow;
        for (let i = 0; i < level.movingCubes.length; i++) movingBoxInto(level.movingCubes[i], cur.t, curMboxes[i]);
      }

      for (let ci = 0; ci < Math.min(maxCands, cands.length); ci++) {
        const targetAng = cands[ci];
        if (overlapsAny2(pw, ph, Math.cos(targetAng), Math.sin(targetAng), cur.x, cur.y, cur.z, level.cubes, curMboxes)) continue;

        const rotSt = cloneState(cur);
        let rotRec = null;
        if (Math.abs(shortestAngleDiff(targetAng, cur.angle)) > 0.03) {
          const rr = rotateTo(rotSt, level, targetAng);
          if (rr.status !== "OK") continue;
          rotRec = { kind: "rotate", duration: rr.elapsed, angleDeg: rotSt.angle * 180 / Math.PI, minSpikeDist: rr.minSp, onMoving: onMovingCube(rotSt, level), points: [[rotSt.x, rotSt.y, rotSt.z]], controls: rr.ctrls };
        }

        const baseTrace = rotRec ? trace.concat([rotRec]) : trace;
        const wallAhead = hasWallAhead(rotSt, level);

        let hitGap = false, wps = [];
        if (!wallAhead && !justWaitedOnLedge) {
          const wk = walkWaypoints(rotSt, level, 1, 2.8);
          if (wk.finish) {
            const out = tryFinish(baseTrace.concat([wk.waypoints[0][1]]), wk.finish.t);
            if (out) return out;
          }
          wps = wk.waypoints;
          hitGap = wk.hitGap;
          for (const [wpSt, wpRec] of wps) pushNext(wpSt, wpRec, baseTrace);
        }

        if (!rotRec && !justWaitedOnLedge) {
          const wb = walkWaypoints(rotSt, level, -1, 0.8);
          if (wb.finish) {
            const out = tryFinish(baseTrace.concat([wb.waypoints[0][1]]), wb.finish.t);
            if (out) return out;
          }
          for (const [wpSt, wpRec] of wb.waypoints) pushNext(wpSt, wpRec, baseTrace);
        }

        if (!level.allowJump || wallAhead) continue;

        let rotNearLedge = null;
        const needLedgeCheck = () => {
          if (rotNearLedge === null) rotNearLedge = isNearLedge(rotSt, level);
          return rotNearLedge;
        };

        if (hitGap || wps.length === 0 || justWaitedOnLedge) {
          for (const bt of [2.3, 0.95]) {
            const jr = runMacro(rotSt, level, "jump", 2.3, t => [t < bt ? 1 : 0, 0, t < 0.02], AIR_SUB_DT);
            if (jr.status === "FINISH") {
              const out = tryFinish(baseTrace.concat([jr.rec]), jr.state.t);
              if (out) return out;
            }
            if (jr.status === "LANDED") pushNext(jr.state, jr.rec, baseTrace);
          }

          const angMod = ((rotSt.angle % (Math.PI * 0.5)) + Math.PI * 0.5) % (Math.PI * 0.5);
          if (level.allowRotate && (angMod < 0.15 || angMod > Math.PI * 0.5 - 0.15) && needLedgeCheck()) {
            for (const td of [-1, 1]) {
              const ar = runMacro(rotSt, level, "air_rotate_jump", 1.55, t => [t < 0.85 ? 1 : 0, (t > 0.5 && t < 1.15) ? td : 0, t < 0.02], EXACT_SUB_DT);
              if (ar.status === "FINISH") {
                const out = tryFinish(baseTrace.concat([ar.rec]), ar.state.t);
                if (out) return out;
              }
              if (ar.status === "LANDED") pushNext(ar.state, ar.rec, baseTrace);
            }
          }
        }

        const angOff = Math.abs((((rotSt.angle % (Math.PI * 0.5)) + Math.PI * 0.5) % (Math.PI * 0.5)) - Math.PI * 0.25);
        if (level.allowRotate && angOff < 0.35 && needLedgeCheck()) {
          for (const td of [-1, 1]) {
            const nr = runMacro(rotSt, level, "neo", 1.55, t => [1, t < 1.08 ? td : 0, t < 0.02], EXACT_SUB_DT);
            if (nr.status === "FINISH") {
              const out = tryFinish(baseTrace.concat([nr.rec]), nr.state.t);
              if (out) return out;
            }
            if (nr.status === "LANDED") pushNext(nr.state, nr.rec, baseTrace);
          }
        }
      }
    }

    if (bestNearWin) return bestNearWin;
    return { solvable: false, exactVerified: false, time: null, trace: [], explored, elapsedMs: performance.now() - t0 };
  }

  function rateDifficulty(level, result) {
    const trace = result.trace || [];
    const minDim = level.cubes.length ? Math.min(...level.cubes.map(c => Math.min(c.sx, c.sy))) : 200;
    const rotations = trace.filter(r => r.kind === "rotate").length;
    const jumps = trace.filter(r => ["jump", "neo", "air_rotate_jump", "ride_jump"].includes(r.kind)).length;
    const neos = trace.filter(r => r.kind === "neo").length;
    const airRotates = trace.filter(r => r.kind === "air_rotate_jump").length;
    const movingRides = trace.filter(r => r.onMoving || r.kind === "wait" || r.kind === "ride_jump").length;
    const minSpDist = trace.length ? Math.min(...trace.map(r => r.minSpikeDist)) : 999;
    const hasNonCardinal = trace.some(r => {
      const a = ((r.angleDeg % 90) + 90) % 90;
      return a > 8 && a < 82;
    });

    let precision = 0;
    if (minDim <= 115) precision += 14;
    else if (minDim <= 150) precision += 9;
    else if (minDim <= 200) precision += 4;
    if (level.spikes.length) {
      if (minSpDist <= 18) precision += 14;
      else if (minSpDist <= 45) precision += 9;
      else if (minSpDist <= 90) precision += 5;
      else precision += 2;
    }
    if (hasNonCardinal) precision += 4;
    precision = Math.min(32, precision);

    let aerial = Math.min(18, neos * 9) + Math.min(10, airRotates * 8) + Math.min(10, rotations * 2) + Math.min(8, jumps * 1.4);
    aerial = Math.min(32, aerial);

    const moving = Math.min(18, level.movingCubes.length * 4.5 + (movingRides > 0 ? 6 : 0));

    let hazards = Math.min(14, level.spikes.length * 2.2);
    const totalArea = level.cubes.reduce((acc, c) => acc + c.sx * c.sy, 0);
    if (totalArea < 250000 && (jumps > 0 || level.movingCubes.length > 0)) hazards += 4;
    hazards = Math.min(18, hazards);

    const score = Math.round(precision + aerial + moving + hazards);
    const tier = score < 24 ? "tutorial" : score < 55 ? "normal" : "hard";

    return {
      score,
      tier,
      breakdown: {
        precision: Math.round(precision),
        aerial: Math.round(aerial),
        moving: Math.round(moving),
        hazards: Math.round(hazards)
      },
      stats: {
        rotations,
        jumps,
        neos,
        airRotates,
        movingCubes: level.movingCubes.length,
        spikes: level.spikes.length,
        minPlatformWidth: Math.round(minDim),
        minSpikeClearance: Math.round(minSpDist * 10) / 10
      }
    };
  }

  window.LevelAnalyzer = {
    analyze(rawLevel, timeBudgetMs = 2500) {
      const level = normalizeLevel(rawLevel);
      const result = solveLevel(level, timeBudgetMs);
      const rating = rateDifficulty(level, result);
      return { level, result, rating };
    }
  };
})();
