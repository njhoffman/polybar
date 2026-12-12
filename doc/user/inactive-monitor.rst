Inactive monitors and background gradients
==========================================

With a bar on each monitor, the bars of the monitors that do not show the
current desktop (i3's focused workspace) can be styled apart, so the active
one stands out (this fork, 3.7.2-nh.41; gradients and
``inactive-background-opacity`` since 3.7.2-nh.55):

.. code-block:: ini

   [bar/top]
   background = #040f19
   ; the bar's color at both ends, fading to nothing in the middle
   inactive-background-0 = #040f19
   inactive-background-1 = #00040f19
   inactive-background-2 = #040f19
   inactive-background-gradient = horizontal
   ; the alpha of the inactive background, every stop included (0.0-1.0)
   inactive-background-opacity = 0.8

A bar switches as soon as its monitor stops or starts showing the current
desktop, and back. It reads that from the root window's
``_NET_CURRENT_DESKTOP`` and ``_NET_DESKTOP_VIEWPORT``, which i3 and most EWMH
window managers set; without them every bar stays active. Transparency needs a
compositor (picom): without one, transparent parts show black.

The keys
--------

``inactive-background``
   One color for an inactive bar's background, ``#AARRGGBB`` for its
   opacity.

``inactive-background-0``, ``inactive-background-1``, ...
   Gradient stops for an inactive bar. They win over ``inactive-background``
   and replace the active background's stops outright, however many it has.
   A single stop is a solid color.

``inactive-background-gradient``
   ``vertical`` (top to bottom) or ``horizontal`` (left to right): the
   direction of the inactive stops. By default, that of the active ones.

``inactive-background-opacity``
   0.0 to 1.0 (default 1.0): multiplies the alpha of the inactive background,
   whichever it is. Set alone, it fades the bar's own background and leaves
   the modules as they are.

``inactive-opacity``
   0.0 to 1.0 (default 1.0): the opacity of the whole bar window, modules
   included (``_NET_WM_WINDOW_OPACITY``). It combines with ``dim-value``.

Without any of the ``inactive-background`` keys an inactive bar keeps its
background.

Gradient direction
------------------

``background-0``, ``background-1``, ... draw a gradient from top to bottom;
``background-gradient = horizontal`` draws it from left to right, across the
whole bar under the modules. A single ``background-0`` is a solid color.

Module backgrounds
------------------

Text drawn in the bar's own background color shows the bar's background, so a
module or separator that should let an inactive bar's gradient show through
uses ``%{B-}`` (or no background at all), not the bar's color written out:
``%{B#040f19}`` on a bar whose ``background`` is ``#040f19`` is drawn as that
color on an inactive bar too.
