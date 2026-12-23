#!/usr/bin/env python3
"""Kadunce's saved layout calls, for scenes: `read` prints the desk's groups as
JSON, one display after another, and `open FILE` arranges the groups kept in
that file and prints what Kadunce answered."""
import json
import sys

import dbus


def plain(value):
    if isinstance(value, dict):
        return {str(key): plain(each) for key, each in value.items()}
    if isinstance(value, (list, tuple)):
        return [plain(each) for each in value]
    if isinstance(value, dbus.Boolean):
        return bool(value)
    if isinstance(value, str):
        return str(value)
    if isinstance(value, float):
        return float(value)
    return int(value)


def typed(value):
    if isinstance(value, list):
        return dbus.Array([str(each) for each in value], signature="s")
    return value


kadunce = dbus.Interface(dbus.SessionBus().get_object("org.kde.KWin", "/Kadunce"), "co.goodinput.Kadunce")
if sys.argv[1] == "read":
    print(json.dumps(plain(kadunce.currentLayout())["everywhere"]))
else:
    groups = json.load(open(sys.argv[2]))
    asked = dbus.Array([dbus.Dictionary({key: typed(each) for key, each in group.items()}, signature="sv") for group in groups],
                       signature="a{sv}")
    print(json.dumps(plain(kadunce.arrangeLayout("scene", asked))))
