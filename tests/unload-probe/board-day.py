#!/usr/bin/env python3
"""A day's ordinary use of two Boards, at random from a seed: every way to
move a window, by touch, mouse and keys, with what must hold after each.

    board-day.py SEED STEPS
"""
import json, random, subprocess, sys, time

seed, steps = int(sys.argv[1]), int(sys.argv[2])
rng = random.Random(seed)
META, SHIFT = 125, 42


def call(service, path, *args):
    done = subprocess.run(["qdbus6", service, path, *map(str, args)], capture_output=True, text=True, timeout=20)
    if done.returncode:
        raise SystemExit(f"FAIL: board day {seed}: {args[0]} got no answer: {done.stderr.strip()}")
    return done.stdout.strip()


def probe(*a): return call("org.kde.KWin", "/UnloadProbe", *a)
def kad(*a): return call("org.kde.KWin", "/Kadunce", *a)
def board(name, *a): return call("org.kde.KWin", "/Kadunce/Board", "co.goodinput.Kadunce.Board." + name, *a)
def client(*a): return call("co.goodinput.UnloadClient", "/Client", *a)


def facts(): return {w["id"]: w for w in json.loads(probe("windowFacts")) if w["normal"] and len(w["caption"]) == 1}
def state(): return {w["id"]: w for w in json.loads(board("boardState"))}


screens = {}
def look():
    screens.clear()
    for d in json.loads(kad("workspaceContext"))["displayContext"]["displays"]:
        g = d["geometry"]
        screens[d["name"]] = (g["x"], g["y"], g["width"], g["height"])


def settle(limit=5):
    """Until nothing moves for a third of a second."""
    was, end = None, time.time() + limit
    while time.time() < end:
        now = {k: (v["drawn"], v["seen"]) for k, v in state().items()}, {k: (v["x"], v["y"], v["width"]) for k, v in facts().items()}
        if now == was: return True
        was = now
        time.sleep(.33)
    return False


def press(on, x, y):
    if on == "Virtual-0": probe("down", 7, int(x), int(y))
    else:
        probe("pointer", int(x), int(y)); time.sleep(.05); probe("button", "true")
def move(on, x, y): probe("motion", 7, int(x), int(y)) if on == "Virtual-0" else probe("pointer", int(x), int(y))
def lift(on): probe("up", 7) if on == "Virtual-0" else probe("button", "false")
def glide(on, points, step=.03):
    for a, b in zip(points, points[1:]):
        for i in range(1, 7):
            move(on, a[0] + (b[0] - a[0]) * i / 6, a[1] + (b[1] - a[1]) * i / 6)
            time.sleep(step)


def keys(code, second=0):
    probe("keyHeld", code, 1, META, second)


def pick(on=None, spread=None):
    found = [w for w in state().values() if not w["behind"] and (on is None or w["output"] == on)]
    found = [w for w in found if w["drawn"][0] + w["drawn"][2] / 2 > screens[w["output"]][0] and w["drawn"][0] + w["drawn"][2] / 2 < screens[w["output"]][0] + screens[w["output"]][2]]
    return rng.choice(found) if found else None


def somewhere(on):
    x, y, w, h = screens[on]
    # Edges and middles more than between, as people aim.
    fx = rng.choice([.01, .06, .25, .5, .5, .75, .94, .99, rng.random()])
    fy = rng.choice([.02, .3, .5, .5, .7, .98, rng.random()])
    return x + w * fx, y + h * fy


def spreads(on): return any(w["spread"] for w in state().values() if w["output"] == on)


count = 0
def open_one():
    global count
    if len(facts()) >= 9: return close_one()
    name = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz"[count % 52]; count += 1
    size = rng.choice([(240, 160), (300, 400), (520, 300), (640, 480), (900, 600)])
    client("titledCompanion", name, *size); time.sleep(.3)
    probe("serverDecorate", probe("windowIdByCaption", name)); return f"open {name} {size}"
def close_one():
    active = [w for w in facts().values() if w["active"]]
    if not active or len(facts()) < 3: return None
    client("closeTitled", active[0]["caption"]); return f"close {active[0]['caption']}"
def use():
    w = rng.choice(list(facts().values())); probe("activateWindowId", w["id"]); return f"call {w['caption']}"
def minimize():
    w = rng.choice(list(facts().values())); probe("minimizeWindow", w["id"], "true"); return f"minimize {w['caption']}"
def tap():
    w = pick()
    if not w: return None
    d = w["drawn"]; press(w["output"], d[0] + d[2] / 2, d[1] + d[3] / 2); time.sleep(.05); lift(w["output"]); return f"tap {w['id'][:4]}"
def key():
    name, code, second = rng.choice([("S", 31, 0), ("B", 48, 0), ("Left", 105, 0), ("Right", 106, 0), ("Up", 103, 0), ("Down", 108, 0),
        ("Tab", 15, 0), ("Shift+S", 31, SHIFT), ("Shift+U", 22, SHIFT), ("Shift+Left", 105, SHIFT), ("Shift+Right", 106, SHIFT),
        ("Shift+Up", 103, SHIFT), ("Shift+Down", 108, SHIFT), ("Shift+PgUp", 104, SHIFT), ("Shift+PgDown", 109, SHIFT), ("[", 26, 0), ("]", 27, 0)])
    keys(code, second); return f"Meta+{name}"
def escape():
    probe("key", 1, 0); return "Escape"
def wheel():
    on = "Virtual-1" if "Virtual-1" in screens else "Virtual-0"; x, y = somewhere(on)
    probe("pointer", int(x), int(y)); n = rng.choice([-2, -1, 1, 2]); probe("wheel", n); return f"wheel {n} at {x:.0f},{y:.0f}"
def spread():
    if rng.random() < .5: keys(31); return "Meta+S"
    on = "Virtual-0"; x, y, w, h = screens[on]
    glide_from = (x + w * .5, y + h - 2); probe("down", 7, int(glide_from[0]), int(glide_from[1]))
    glide(on, [glide_from, (x + w * .5, y + h * .45)], .02); lift(on); return "swipe up"
def table():
    kad("toggleTable"); time.sleep(1.2); probe("key", 1, 0); return "Table and back"
def carry():
    w = pick()
    if not w: return None
    on, d = w["output"], w["drawn"]
    if w["spread"]:
        at = (d[0] + d[2] / 2, d[1] + d[3] / 2)
    else:
        bar = json.loads(probe("titleBarOf", w["id"]))
        if not bar or not bar.get("height"): return None
        at = (bar["x"], bar["y"])
    x, y, sw, sh = screens[on]
    if not (x < at[0] < x + sw and y < at[1] < y + sh): return None
    press(on, *at); time.sleep(.5 if on == "Virtual-0" else .1)
    first = (at[0], at[1] + (-24 if w["spread"] else 24)); glide(on, [at, first]); time.sleep(.1)
    points = [first]; carried.add(w["id"])
    for _ in range(rng.choice([1, 1, 2])):
        # A mouse can take it to the other display.
        points.append(somewhere(rng.choice(list(screens)) if on == "Virtual-1" else on))
    glide(on, points); held = rng.choice([.05, .4, 1.6]); time.sleep(held); lift(on)
    return f"carry {w['id'][:4]} on {on}{' in Spread' if w['spread'] else ''} by {[(round(a), round(b)) for a, b in points[1:]]} held {held}"
carried = set()


def pull():
    w = pick()
    if not w or not w["spread"]: return None
    d = w["drawn"]; at = (d[0] + d[2] / 2, d[1] + d[3] / 2); far = rng.choice([.15, .35, -.5]) * screens[w["output"]][3]
    press(w["output"], *at); glide(w["output"], [at, (at[0], at[1] + far)], .012); lift(w["output"]); return f"stroke {far:.0f} on {w['id'][:4]}"
def line():
    """The line between two in a view, or the gutter beside one."""
    w = pick()
    if not w or w["spread"]: return None
    d, on = w["drawn"], w["output"]; at = (d[0] + d[2] + 5, d[1] + d[3] / 2); by = rng.choice([-400, -160, -60, 60, 160, 400])
    x, y, sw, sh = screens[on]
    if at[0] >= x + sw: return None
    press(on, *at); time.sleep(.1); glide(on, [at, (min(max(at[0] + by, x + 1), x + sw - 2), at[1])]); time.sleep(.1); lift(on); return f"line right of {w['id'][:4]} by {by}"
def swipe():
    on = rng.choice(list(screens)); x, y, w, h = screens[on]; across = rng.choice([-1, 1])
    at = (x + w * (.5 - .25 * across), y + h * .5)
    if on == "Virtual-1": probe("pointer", int(at[0]), int(at[1])); time.sleep(.1); probe("fingerSwipe", across * 300, 0, META); return f"Meta touchpad {across} on {on}"
    press(on, *at); glide(on, [at, (at[0] + across * w * .5, at[1])], .015); lift(on); return f"finger across {across} on {on}"
def unplug():
    on = "Virtual-1" in screens
    subprocess.run(["kscreen-doctor", f"output.Virtual-1.{'disable' if on else 'enable'}"], capture_output=True, timeout=20)
    time.sleep(2.5 if on else 3.5); look(); return "unplug" if on else "replug"
def cards():
    for name in ("unloadEffect", "loadEffect"):
        call("org.kde.KWin", "/Effects", "org.kde.kwin.Effects." + name, "kwin4_effect_kadunce"); time.sleep(1.5)
    return "cards off and on"
def sizing():
    on = rng.choice(list(screens)); how = rng.choice(["connected", "solo"]); kad("setDisplaySizing", on, how); return f"{on} opens {how}"


given = set()


def faults():
    look(); out = []
    st, fs = state(), facts()
    bad = kad("ownershipViolations")
    if bad: out.append("two owners: " + bad)
    given.intersection_update(i for i, w in fs.items() if i not in st and not w["minimized"])
    for i, w in fs.items():
        if i not in st:
            if w["minimized"]: continue
            # Only one let go at the bottom of a display is given back to the desktop.
            low = any(abs(w["y"] + w["height"] - y - sh) < 120 or w["y"] + 90 > y + sh * .5 for x, y, sw, sh in screens.values())
            if i in carried and low: given.add(i)
            if i not in given: out.append(f"{w['caption']} has no place on a Board")
            if not w["onDisplay"] and not w["output"]: out.append(f"{w['caption']} is on no display")
            x, y, sw, sh = screens.get(w["output"], (0, 0, 0, 0))
            if w["x"] + w["width"] < x + 60 or w["x"] > x + sw - 60 or w["y"] > y + sh - 40 or w["y"] < y - 40:
                out.append(f"{w['caption']} is off the Board and out of reach")
    for on, (x, y, sw, sh) in screens.items():
        here = [w for w in st.values() if w["output"] == on]
        if not here: continue
        if len({w["spread"] for w in here}) > 1: out.append(f"{on}: some in Spread, some not")
        front = [w for w in here if not w["behind"] and not w["asleep"]]
        if here[0]["spread"]: continue
        # Nothing past the view, no rail.
        rail = json.loads(board("rail", on) or '{"columns": [], "runs": [], "offset": 0, "view": 0}')
        starts, n = [], 0
        for run in rail["runs"]:
            starts.append((rail["columns"][n][0], rail["columns"][n + run - 1][0] + rail["columns"][n + run - 1][1])); n += run
        off, view = rail["offset"], rail["view"]
        if starts and not any(abs(off - c[0]) < 3 for c in rail["columns"]) and not any(a - 3 <= off and off + view <= b + 3 or off <= a + 3 and b - 3 <= off + view for a, b in starts):
            out.append(f"{on}: a view cut through: at {off} of {rail['columns']} {rail['runs']}")
        seen = []
        for w in front:
            d, f = w["drawn"], w["frame"]
            if d[0] + d[2] <= x + 12 or d[0] >= x + sw - 12: continue
            seen.append(w)
            if w["fills"]: continue
            # Whatever shows is whole: a view rests on books, never across one.
            if d[0] < x - 3 or d[0] + d[2] > x + sw + 3: out.append(f"{on}: {fs[w['id']]['caption']} is cut by the edge at {d}")
            if max(abs(a - b) for a, b in zip(d, f)) > 2: out.append(f"{fs[w['id']]['caption']} drawn {d} but stands {f}")
        for i, a in enumerate(seen):
            for b in seen[i + 1:]:
                if a["fills"] or b["fills"]: continue
                p, q = a["drawn"], b["drawn"]
                if min(p[0] + p[2], q[0] + q[2]) - max(p[0], q[0]) > 2 and min(p[1] + p[3], q[1] + q[3]) - max(p[1], q[1]) > 2:
                    out.append(f"{fs[a['id']]['caption']} and {fs[b['id']]['caption']} overlap")
        if front and not seen: out.append(f"{on}: nothing in view, {len(front)} on the Board")
        for w in here:
            if w["active"] and w not in seen and not w["asleep"]: out.append(f"{on}: {fs[w['id']]['caption']} has the keys, out of view")
    return out


def picture():
    fs, st = facts(), state(); parts = []
    for on in screens:
        here = sorted((w for w in st.values() if w["output"] == on), key=lambda w: (w["drawn"][0], w["drawn"][1]))
        parts.append(on[-1] + ("s" if any(w["spread"] for w in here) else "") + ":" + " ".join(
            fs.get(w["id"], {"caption": "?"})["caption"] + ("*" if w["active"] else "") + ("z" if w["asleep"] else "") + ("b" if w["behind"] else "") + ("F" if w["fills"] else "")
            + f"{round(w['drawn'][0])}+{round(w['drawn'][2])}" for w in here))
    out = [w["caption"] + ("-" if w["minimized"] else "!") for i, w in fs.items() if i not in st]
    return " | ".join(parts) + (" | off: " + " ".join(out) if out else "")


look()
if "Virtual-1" in screens: kad("setDisplaySizing", "Virtual-1", "connected")
for _ in range(5): print("start", open_one()); time.sleep(1)
settle()
acts = [(open_one, 6), (close_one, 3), (use, 4), (minimize, 3), (tap, 6), (key, 14), (escape, 3), (wheel, 4), (spread, 6), (table, 1),
        (carry, 14), (pull, 5), (line, 5), (swipe, 6), (unplug, 2), (cards, 1), (sizing, 1)]
wrong, before = 0, set()
for step in range(steps):
    act = rng.choices([a for a, _ in acts], [n for _, n in acts])[0]
    did = act()
    if not did: continue
    time.sleep(.5); still = settle()
    found = faults()
    if found:  # once more, for what was only late
        time.sleep(1.2); found = faults()
    new = [f for f in found if f not in before]; before = set(found)
    print(f"{step} {did}\n      {picture()}", flush=True)
    if not still: print(f"FAIL: board day {seed}: step {step} never came to rest"); wrong += 1
    for f in new: print(f"FAIL: board day {seed}: step {step} {did}: {f}", flush=True); wrong += 1
if "Virtual-1" not in screens: unplug()
print(f"{'PASS' if not wrong else 'FAIL'}: board day {seed}: {steps} steps, {wrong} wrong")
sys.exit(bool(wrong))
