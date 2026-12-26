#!/usr/bin/env python3
"""Every window in reach, with Kadunce loaded or not, whatever is plugged in.

    board-reach.py SEED STEPS OTHER-WORKSPACE

The orders known to have lost windows come first, then others at random. With
Kadunce loaded each window has its place on a Board. Without it each stands
whole on a display with every set of displays Kadunce saw, its title bar in
reach with any other. Plugged in again, a display has its windows back,
loaded or not.
"""
import json, random, subprocess, sys, time

seed, steps = int(sys.argv[1]), int(sys.argv[2])
rng = random.Random(seed)
EFFECT = "kwin4_effect_kadunce"


def call(service, path, *args):
    done = subprocess.run(["qdbus6", service, path, *map(str, args)], capture_output=True, text=True, timeout=20)
    if done.returncode: raise SystemExit(f"FAIL: board reach {seed}: {args[0]} got no answer: {done.stderr.strip()}")
    return done.stdout.strip()


def probe(*a): return call("org.kde.KWin", "/UnloadProbe", *a)
def effects(name): return call("org.kde.KWin", "/Effects", "org.kde.kwin.Effects." + name, EFFECT)
def board(name, *a): return call("org.kde.KWin", "/Kadunce/Board", "co.goodinput.Kadunce.Board." + name, *a)
def desk(name, *a): return call("org.kde.KWin", "/VirtualDesktopManager", "org.kde.KWin.VirtualDesktopManager." + name, *a)
def facts(): return {w["caption"]: w for w in json.loads(probe("windowFacts")) if w["normal"] and len(w["caption"]) == 1}
def displays(): return json.loads(probe("displays"))


loaded, count, seen = True, 0, set()
# By the set of displays: those KWin itself brings back there at the size they
# had. With Kadunce not loaded, one on a workspace not shown as a display comes
# or goes is asked for the size it has with those left, its application answers
# without drawing, and KWin keeps the old size from then on.
kept = {}


def key(): return json.dumps(displays(), sort_keys=True)


def settle(limit=6):
    was, end = None, time.time() + limit
    while time.time() < end:
        now = {k: (w["x"], w["y"], w["width"], w["height"]) for k, w in facts().items()}
        if now == was: return
        was = now; time.sleep(.4)


def open_one(on=None):
    global count
    all_ = displays(); on = on if on in all_ else rng.choice(list(all_))
    if len(facts()) >= 8: return None
    name = "ABCDEFGHIJKLMNOPQRSTUVWXYZ"[count % 26]; count += 1
    x, y, w, h = all_[on]; probe("pointer", int(x + w / 2), int(y + h / 2))
    size = rng.choice([(320, 240), (640, 480), (900, 600), (1100, 1300), (1500, 900)])
    call("co.goodinput.UnloadClient", "/Client", "titledCompanion", name, *size); time.sleep(.5)
    probe("serverDecorate", probe("windowIdByCaption", name)); time.sleep(.5); return f"open {name} {size} on {on}"
def off():
    global loaded
    if not loaded: return None
    seen.add(key()); kept.pop(key(), None); effects("unloadEffect"); loaded = False; time.sleep(1); return "cards off"
def on():
    global loaded
    if loaded: return None
    effects("loadEffect"); loaded = True; kept.pop(key(), None); time.sleep(1.5); return "cards on"
def plug():
    there = "Virtual-1" in displays()
    away = {} if loaded else {n: (w["width"], w["height"]) for n, w in facts().items() if not w["onCurrentDesktop"]}
    subprocess.run(["kscreen-doctor", f"output.Virtual-1.{'disable' if there else 'enable'}"], capture_output=True, timeout=20)
    time.sleep(2 if there else 3)
    if loaded: kept.pop(key(), None)
    # Only those that did come back so: a pixel is the other display's scale.
    now = facts()
    kept.setdefault(key(), set()).update(n for n, size in away.items() if n in now
        and all(abs(a - b) <= 1 for a, b in zip(size, now[n]["asked"][2:])))
    return "unplug" if there else "replug"
def use():
    w = rng.choice(list(facts().values())); probe("activateWindowId", w["id"]); time.sleep(.5); return f"call {w['caption']}"
def minimize():
    w = rng.choice(list(facts().values())); probe("minimizeWindow", w["id"], "false" if w["minimized"] else "true"); return f"minimize {w['caption']}"

def faults(did):
    out, screens, now = [], displays(), key()
    for name, w in facts().items():
        x, y, wide, tall = (w["x"], w["y"], w["width"], w["height"]) if w["onCurrentDesktop"] else w["asked"]
        if w["minimized"]: continue
        # One wider than the display it is on is on whichever shows more of it.
        room = screens.get(came.get(name), [0, 0, 0, 0])
        if did == "replug" and wide <= room[2] and came.get(name, w["output"]) != w["output"]: out.append(f"{name} is on {w['output']}, not back on {came[name]}")
        if loaded: continue
        # One no smaller than the display starts at its edge instead.
        fits = lambda at, size, edge, room: at >= edge - 2 and (at + size <= edge + room + 2 or size > room and at < edge + 2)
        whole = any(fits(x, wide, a, c) and fits(y, tall, b, d) for a, b, c, d in screens.values())
        bar = any(y >= b - 2 and y + 30 <= b + d and min(x + wide, a + c) - max(x, a) >= min(100, wide) for a, b, c, d in screens.values())
        where = f"{name} at {x:.0f},{y:.0f} {wide:.0f}x{tall:.0f}"
        # Its old size is excused only where the display it is on has no room for it.
        on_ = screens.get(w["output"], [0, 0, 0, 0])
        excused = name in kept.get(now, ()) and (wide > on_[2] + 2 or tall > on_[3] + 2)
        if now in seen and not whole and not excused: out.append(f"{where} does not stand whole on a display")
        elif not bar: out.append(f"{where} has its title bar out of reach")
    if loaded:
        state = {w["id"] for w in json.loads(board("boardState"))}
        current = desk("current")
        for name, w in facts().items():
            if current in w["desktops"] and not w["minimized"] and w["id"] not in state: out.append(f"{name} has no place on a Board")
    return out


for each in json.loads(probe("displays")): board("setBoard", each, "true")
wrong, before, came = 0, set(), {}
first, other = desk("current"), sys.argv[3]


def step(what, *a):
    global wrong, before, came
    did = what(*a)
    if not did: return
    settle(); found = faults(did)
    if found: time.sleep(1.5); found = faults(did)
    if len(displays()) == 2: came = {n: w["output"] for n, w in facts().items() if not w["minimized"]}
    print(f"{did}: " + " ".join(f"{n}{'-' if w['minimized'] else ''}@{w['output'][-1:]}:{w['x']:.0f},{w['y']:.0f},{w['width']:.0f}x{w['height']:.0f}" for n, w in sorted(facts().items())), flush=True)
    for f in found:
        if f not in before: print(f"FAIL: board reach {seed}: {did}: {f}", flush=True); wrong += 1
    before = set(found)


# Two on the other workspace, and on this one two in view and two out of it.
desk("current", other); time.sleep(.5)
for _ in range(2): step(open_one, "Virtual-1")
desk("current", first); time.sleep(.5)
for _ in range(4): step(open_one, "Virtual-1")
for what in (plug, plug, off, plug, on, plug, off, plug, plug, plug, on, plug, off, plug, plug, on): step(what)
acts = [(open_one, 3), (off, 6), (on, 4), (plug, 9), (use, 2), (minimize, 1)]
for _ in range(steps): step(rng.choices([a for a, _ in acts], [n for _, n in acts])[0])
# As cards go off for the last time, and then with each workspace shown.
step(off)
def enter(): desk("current", other if desk("current") == first else first); time.sleep(1); return "the other workspace"
step(enter); step(enter)
print(f"{'PASS' if not wrong else 'FAIL'}: board reach {seed}: every window in reach, {wrong} wrong")
sys.exit(bool(wrong))
