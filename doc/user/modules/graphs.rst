History graphs
==============

The cpu module's ``<graph-load>`` and the memory module's ``<graph-used>`` and
``<graph-swap-used>`` draw the last few samples side by side, oldest first:
a sparkline of the load. Each sample is drawn with the level of a ramp its
own value falls in, so levels with their own colors color each sample by its
value (this fork, 3.7.2-nh.52).

.. code-block:: ini

   [module/cpu]
   type = internal/cpu
   interval = 1
   format = <graph-load> <label>
   ; samples kept (default 8): one per interval
   graph-load-history = 8
   ; the levels, as a ramp: ramp keys work (-foreground, -font, -weight, ...)
   graph-load-0 = ▁
   graph-load-1 = ▃
   graph-load-2 = ▅
   graph-load-3 = ▇
   graph-load-2-foreground = #f0c674
   graph-load-3-foreground = #f7768e
   ; a slot without a sample yet (optional: without it the graph grows)
   graph-load-empty = ▁
   graph-load-empty-foreground = #555
   ; space between samples (default 0)
   graph-load-spacing = 0

The memory module takes the same keys with ``graph-used`` and
``graph-swap-used``. Samples are percentages: the levels split 0-100 evenly
(weights aside), unlike ``<ramp-load>``, which spreads them up to
``warn-percentage``.
