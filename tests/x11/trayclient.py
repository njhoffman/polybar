#!/usr/bin/env python3
"""trayclient.py gtk NAME | raw UNMAP_AFTER: tray icons for tests/x11/tray_clients.sh.

gtk: a Gtk.StatusIcon (XEmbed, as most legacy tray apps), until killed.
raw: a bare XEmbed client that docks, unmaps itself after UNMAP_AFTER seconds
(as some Wine apps do while still XEMBED_MAPPED), then prints "remapped" or
"unmapped" 2 s later, depending on whether the tray mapped it again.
"""
import sys
import time

if sys.argv[1] == "gtk":
    import gi
    gi.require_version("Gtk", "3.0")
    from gi.repository import Gtk
    icon = Gtk.StatusIcon.new_from_icon_name("dialog-information")
    icon.set_title(sys.argv[2])
    Gtk.main()
    sys.exit(0)

from Xlib import X, Xatom, display
from Xlib.protocol import event

d = display.Display()
s = d.screen()
owner = d.get_selection_owner(d.intern_atom("_NET_SYSTEM_TRAY_S0"))
if owner in (0, X.NONE):
    print("no tray", flush=True)
    sys.exit(1)
w = s.root.create_window(0, 0, 16, 16, 0, s.root_depth, X.InputOutput, X.CopyFromParent,
                         background_pixel=s.white_pixel, event_mask=X.StructureNotifyMask)
w.change_property(d.intern_atom("_XEMBED_INFO"), d.intern_atom("_XEMBED_INFO"), 32, [0, 1])
w.change_property(Xatom.WM_NAME, Xatom.STRING, 8, b"raw-xembed")
opcode = d.intern_atom("_NET_SYSTEM_TRAY_OPCODE")
owner.send_event(event.ClientMessage(window=owner, client_type=opcode, data=(32, [X.CurrentTime, 0, w.id, 0, 0])),
                 event_mask=X.NoEventMask)
d.sync()
time.sleep(float(sys.argv[2]))
w.unmap()
d.sync()
time.sleep(2)
state = w.get_attributes().map_state
print("remapped" if state != X.IsUnmapped else "unmapped", flush=True)
while True:
    time.sleep(1)
