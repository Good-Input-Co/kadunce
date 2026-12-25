#!/usr/bin/env python3
"""Two Boards on three workspaces, gone between faster than anything settles."""
import json, random, subprocess, sys, time

rng = random.Random(7)
MANAGER = "org.kde.KWin.VirtualDesktopManager"


def call(service, path, *args):
    done = subprocess.run(["qdbus6", service, path, *map(str, args)], capture_output=True, text=True, timeout=20)
    if done.returncode:
        raise SystemExit(f"FAIL: board workspaces: {args[0]} got no answer: {done.stderr.strip()}")
    return done.stdout.strip()


def probe(*a): return call("org.kde.KWin", "/UnloadProbe", *a)
def kad(*a): return call("org.kde.KWin", "/Kadunce", *a)
def board(name, *a): return call("org.kde.KWin", "/Kadunce/Board", "co.goodinput.Kadunce.Board." + name, *a)
def client(*a): return call("co.goodinput.UnloadClient", "/Client", *a)
def manager(*a): return call("org.kde.KWin", "/VirtualDesktopManager", *a)
def current(): return manager(MANAGER + ".current")
def facts(): return {w["id"]: w for w in json.loads(probe("windowFacts")) if w["normal"] and len(w["caption"]) == 2}


def go(to):
    manager("org.freedesktop.DBus.Properties.Set", MANAGER, "current", spaces[to])


def picture():
    """What stands on the Boards of the workspace shown."""
    here = current()
    names = {i: w["caption"] for i, w in facts().items() if here in w["desktops"]}
    return sorted((names[w["id"]], w["output"], [round(v) for v in w["drawn"]], [round(v) for v in w["frame"]], w["behind"], w["spread"], w["active"])
                  for w in json.loads(board("boardState")) if w["id"] in names)


def stands(w):
    """One in view is drawn where it stands."""
    screen = screens[w[1]]
    in_view = w[2][0] >= screen["x"] and w[2][0] + w[2][2] <= screen["x"] + screen["width"]
    return w[4] or w[5] or not in_view or w[2] == w[3]


def rest(limit=6):
    was, end = None, time.time() + limit
    while time.time() < end:
        now = picture()
        if now == was: return now
        was = now
        time.sleep(.35)
    return was


wrong = 0
def check(name, good, *more):
    global wrong
    print(("ok: " if good else "FAIL: board workspaces: ") + name, *(() if good else more), flush=True)
    wrong += not good


def as_left(name, kept):
    """Every workspace, looked at in turn, against how it was left."""
    for at in range(3):
        go(at); now = rest()
        for w in sorted(kept[at], key=str):
            if w not in now: check(f"{name}: workspace {at + 1} is as it was left", False, w, "now", [n for n in now if n[0] == w[0]])
        check(f"{name}: workspace {at + 1} holds its own", [n[0] for n in now] == [k[0] for k in kept[at]], [n[0] for n in now])
        in_use = [w["caption"] for w in facts().values() if w["active"]]
        check(f"{name}: the keys are with a window there", len(in_use) == 1 and in_use[0][0] == "ABC"[at], in_use)
    wander = {w["caption"]: w["desktops"] for w in facts().values() if w["desktops"] != [spaces["ABC".index(w["caption"][0])]]}
    check(f"{name}: none changed workspace", not wander, wander)
    check(f"{name}: none has two owners", not kad("ownershipViolations"), kad("ownershipViolations"))


for name in ("Two", "Three"): manager(MANAGER + ".createDesktop", 9, name)
listed = subprocess.run("qdbus6 --literal org.kde.KWin /VirtualDesktopManager org.freedesktop.DBus.Properties.Get " + MANAGER
                        + " desktops | grep -oE '[0-9a-f]{8}-[0-9a-f-]{27}'", shell=True, capture_output=True, text=True).stdout.split()
spaces = listed[:3]
screens = {d["name"]: d["geometry"] for d in json.loads(kad("workspaceContext"))["displayContext"]["displays"]}
for at in range(3):
    go(at); time.sleep(1)
    for on in screens: kad("setDisplaySizing", on, "connected")
    n = 0
    for on, g in screens.items():
        probe("pointer", int(g["x"] + g["width"] / 2), int(g["y"] + g["height"] / 2))
        for _ in range(3):
            client("titledCompanion", "ABC"[at] + str(n), 240, 160); n += 1; time.sleep(.6)
kept = {}
for at in (0, 1, 2, 0, 1, 2):
    go(at); kept[at] = rest()
print("left", json.dumps(kept))
check("six windows on each, on two Boards", all(len(k) == 6 and len({w[1] for w in k}) == 2 for k in kept.values()))

# Between them at every pace, from none at all between two to nearly at rest.
for pace in (0, .03, .1, .2, .4):
    at = 2
    for _ in range(24):
        at = max(0, min(2, at + rng.choice((-1, 1)))); go(at); time.sleep(pace)
    as_left(f"{pace} s apart", kept)

# With a row still sliding, opening into Spread and out of it.
for pace in (.02, .12, .25):
    for at in (0, 1, 2, 1, 0):
        go(at); probe("keyHeld", 106, 1, 125, 0); time.sleep(pace)
    for at in (1, 2, 1, 0):
        probe("keyHeld", 31, 1, 125, 0); time.sleep(pace); go(at)
    time.sleep(1.5)
    for at in range(3):
        go(at); now = rest()
        if any(w[5] for w in now): probe("key", 1, 0); now = rest()
        check(f"Spread and rows, {pace} s apart: workspace {at + 1} holds its own", [w[0] for w in now] == [k[0] for k in kept[at]], [w[0] for w in now])
        check(f"Spread and rows, {pace} s apart: {at + 1} rests where it stands", all(map(stands, now)), now)
    check(f"Spread and rows, {pace} s apart: none has two owners", not kad("ownershipViolations"))

# A window that opens as its workspace is left.
go(0); rest(); client("titledCompanion", "AN", 240, 160); go(1); time.sleep(.05); go(2); time.sleep(1.5)
new = [w for w in facts().values() if w["caption"] == "AN"]
check("one opened as its workspace is left is on one workspace", len(new) == 1 and len(new[0]["desktops"]) == 1, new)
go(spaces.index(new[0]["desktops"][0])); check("and on the Board there", "AN" in [w[0] for w in rest()], picture())
check("none has two owners", not kad("ownershipViolations"))

print(f"{'FAIL' if wrong else 'PASS'}: two Boards on three workspaces, gone between at any pace: {wrong} wrong")
sys.exit(bool(wrong))
