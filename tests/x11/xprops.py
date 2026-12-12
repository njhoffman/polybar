#!/usr/bin/env python3
"""xprops.py supported | active WIN | mask WIN | pixmaps WIN | bar [NAME] | window TITLE [X Y] | wallpaper | pixel X Y | desktop N | viewports X Y... | opacity WIN"""
import sys
import time
from Xlib import X, Xatom, display

d = display.Display()
root = d.screen().root
cmd = sys.argv[1]
if cmd == "supported":
    hints = ["_NET_ACTIVE_WINDOW", "_NET_CURRENT_DESKTOP", "_NET_DESKTOP_VIEWPORT", "_NET_CLIENT_LIST"]
    root.change_property(d.intern_atom("_NET_SUPPORTED"), Xatom.ATOM, 32, [d.intern_atom(h) for h in hints])
elif cmd == "desktop":
    root.change_property(d.intern_atom("_NET_CURRENT_DESKTOP"), Xatom.CARDINAL, 32, [int(sys.argv[2])])
elif cmd == "viewports":
    # one x y pair per desktop, as i3 sets them (the origin of its output)
    root.change_property(d.intern_atom("_NET_DESKTOP_VIEWPORT"), Xatom.CARDINAL, 32, [int(v) for v in sys.argv[2:]])
elif cmd == "opacity":
    prop = d.create_resource_object("window", int(sys.argv[2], 0)).get_full_property(
        d.intern_atom("_NET_WM_WINDOW_OPACITY"), Xatom.CARDINAL)
    print(f"{prop.value[0] / 0xFFFFFFFF:.2f}" if prop else "unset")
elif cmd == "active":
    root.change_property(d.intern_atom("_NET_ACTIVE_WINDOW"), Xatom.WINDOW, 32, [int(sys.argv[2], 0)])
elif cmd == "mask":
    m = d.create_resource_object("window", int(sys.argv[2], 0)).get_attributes().all_event_masks
    names = [n for n in ("ButtonPress", "ButtonRelease", "EnterWindow", "LeaveWindow", "PointerMotion",
                         "Exposure", "StructureNotify", "PropertyChange") if m & getattr(X, n + "Mask")]
    print(" ".join(names) or "(none)")
elif cmd == "pixmaps":
    # pixmaps held by the client that owns WIN (X-Resource extension)
    win = int(sys.argv[2], 0)
    counts = {d.get_atom_name(t.resource_type): t.count for t in d.res_query_client_resources(win).types}
    size = d.res_query_client_pixmap_bytes(win).bytes
    print(counts.get("PIXMAP", 0), size)
elif cmd == "bar":
    # the first bar window, or bar NAME's (its title is polybar-NAME_MONITOR)
    name = sys.argv[2] if len(sys.argv) > 2 else None
    for w in root.query_tree().children:
        cls = w.get_wm_class()
        title = w.get_wm_name() or ""
        if isinstance(title, bytes):
            title = title.decode(errors="replace")
        if cls and "polybar" in cls and (name is None or title.startswith("polybar-" + name + "_")):
            print(hex(w.id))
            break
elif cmd == "wallpaper":
    # a new root pixmap, announced the way wallpaper setters do (feh, nitrogen)
    sw, sh = d.screen().width_in_pixels, d.screen().height_in_pixels
    pm = root.create_pixmap(sw, sh, d.screen().root_depth)
    gc = root.create_gc(foreground=d.screen().black_pixel)
    pm.fill_rectangle(gc, 0, 0, sw, sh)
    for name in ("_XROOTPMAP_ID", "ESETROOT_PMAP_ID"):
        root.change_property(d.intern_atom(name), Xatom.PIXMAP, 32, [pm.id])
    d.set_close_down_mode(X.RetainPermanent)
elif cmd == "pixel":
    # the root window's color at X Y, as rrggbb (24-bit visual)
    img = root.get_image(int(sys.argv[2]), int(sys.argv[3]), 1, 1, X.ZPixmap, 0xFFFFFFFF)
    b, g, r = img.data[0], img.data[1], img.data[2]
    print(f"{r:02x}{g:02x}{b:02x}")
elif cmd == "window":
    # map a window titled TITLE (_NET_WM_NAME and WM_NAME), print its id, keep it until killed
    x, y = (int(sys.argv[3]), int(sys.argv[4])) if len(sys.argv) > 4 else (500, 300)
    w = root.create_window(x, y, 100, 100, 0, d.screen().root_depth, X.InputOutput, X.CopyFromParent)
    title = sys.argv[2].encode()
    w.change_property(d.intern_atom("_NET_WM_NAME"), d.intern_atom("UTF8_STRING"), 8, title)
    w.change_property(Xatom.WM_NAME, Xatom.STRING, 8, title)
    w.map()
    d.sync()
    print(hex(w.id), flush=True)
    while True:
        time.sleep(1)
d.sync()
