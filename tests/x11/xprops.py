#!/usr/bin/env python3
"""xprops.py supported | active WIN | mask WIN | pixmaps WIN | bar"""
import sys
from Xlib import X, Xatom, display

d = display.Display()
root = d.screen().root
cmd = sys.argv[1]
if cmd == "supported":
    root.change_property(d.intern_atom("_NET_SUPPORTED"), Xatom.ATOM, 32, [d.intern_atom("_NET_ACTIVE_WINDOW")])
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
    for w in root.query_tree().children:
        cls = w.get_wm_class()
        if cls and "polybar" in cls:
            print(hex(w.id))
            break
d.sync()
