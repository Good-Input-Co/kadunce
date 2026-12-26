# menu-do.py WINDOW ACTION [ARGUMENT]: takes the window menu, as Shuffle's own does, and chooses one item of it.
import sys
import dbus
menu = dbus.Interface(dbus.SessionBus().get_object("org.kde.KWin", "/Kadunce/WindowMenu"), "co.goodinput.Kadunce.WindowMenu")
print(menu.claim(), menu.perform(sys.argv[1], sys.argv[2], sys.argv[3] if len(sys.argv) > 3 else ""))
