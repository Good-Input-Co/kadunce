#!/usr/bin/env python3
"""A window out of sight stands whole on the display left (its .sh says why)."""
import json, subprocess, sys, time

first, other = sys.argv[1:]
EFFECT = "kwin4_effect_kadunce"
wrong = 0


def call(service, path, *args):
    return subprocess.run(["qdbus6", service, path, *map(str, args)], capture_output=True, text=True, timeout=20).stdout.strip()


def probe(*a): return call("org.kde.KWin", "/UnloadProbe", *a)
def effects(name): return call("org.kde.KWin", "/Effects", "org.kde.kwin.Effects." + name, EFFECT)
def show(which): call("org.kde.KWin", "/VirtualDesktopManager", "org.kde.KWin.VirtualDesktopManager.current", which); time.sleep(1.5)
def displays(): return json.loads(probe("displays"))
def facts(): return {w["caption"]: w for w in json.loads(probe("windowFacts")) if w["normal"] and len(w["caption"]) == 1}
def plug(on): subprocess.run(["kscreen-doctor", f"output.Virtual-1.{'enable' if on else 'disable'}"], capture_output=True, timeout=20); time.sleep(3)


def look(when, whole=True):
    global wrong
    screens = displays()
    print(f"{when}: " + " ".join(f"{n}@{w['output'][-1:]}:{w['x']:.0f},{w['y']:.0f},{w['width']:.0f}x{w['height']:.0f}/{w['asked'][2]:.0f}x{w['asked'][3]:.0f}" for n, w in sorted(facts().items())), flush=True)
    if not whole: return
    for name, w in sorted(facts().items()):
        x, y, wide, tall = w["x"], w["y"], w["width"], w["height"]
        fits = lambda at, size, edge, room: at >= edge - 2 and (at + size <= edge + room + 2 or size > room and at < edge + 2)
        if not any(fits(x, wide, a, c) and fits(y, tall, b, d) for a, b, c, d in screens.values()):
            print(f"FAIL: out of sight: {when}: {name} at {x:.0f},{y:.0f} {wide:.0f}x{tall:.0f} does not stand whole", flush=True); wrong += 1


effects("loadEffect"); time.sleep(1)
for each in displays(): call("org.kde.KWin", "/Kadunce/Board", "co.goodinput.Kadunce.Board.setBoard", each, "true")
a, b, c, d = displays()["Virtual-1"]
for name, size in {"A": (700, 400), "B": (690, 420), "C": (700, 430), "D": (900, 600)}.items():
    probe("pointer", int(a + c / 2), int(b + d / 2))
    call("co.goodinput.UnloadClient", "/Client", "colouredCompanion", name, "3366aa", *size); time.sleep(.6)
    probe("serverDecorate", probe("windowIdByCaption", name)); time.sleep(.5)
def cards(on): effects("loadEffect" if on else "unloadEffect"); time.sleep(1.5)


look("cards on", False)
# In steps on the display left, smaller than its cards are.
plug(False); cards(False); look("cards off")
cards(True); look("cards on", False)
# Out of sight it is a card of each display, and let go where it stepped to.
show(other); plug(True); look("cards, plugged in", False); plug(False); cards(False); look("cards off out of sight")
show(first); look("in sight")
for again in ("once", "twice"):
    plug(True); look(f"plugged in {again}"); show(other); plug(False); look(f"unplugged out of sight {again}")
    show(first); look(f"in sight {again}")
# Cards on and off trusts no place that does not hold the size with it.
plug(True); cards(True); cards(False); look("cards on and off")
plug(False); look("unplugged after cards")
print(f"{'PASS' if not wrong else 'FAIL'}: out of sight: {wrong} do not stand whole")
sys.exit(bool(wrong))
