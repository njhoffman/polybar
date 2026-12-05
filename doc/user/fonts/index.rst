Fonts
=====

.. toctree::
   :maxdepth: 1

   Wiki <https://github.com/polybar/polybar/wiki/Fonts>
   Nerd Fonts <nerd-fonts>

Named fonts
-----------

Besides the numbered ``font-0``, ``font-1``, ... a bar can name fonts::

   [bar/top]
   font-0 = DejaVu Sans:pixelsize=10;2
   font-small = DejaVu Sans:pixelsize=8;3
   font-icons = Symbols Nerd Font:pixelsize=12;3

``%{T:small}`` in a format or a script's output selects the font the bar names
``small``, and so do ``label-font = small`` and ``format-font = small`` in a
module. Named fonts load after the numbered ones, in the order of their names,
so here ``font-icons`` is ``%{T2}`` and ``font-small`` is ``%{T3}``; another
bar with more numbered fonts gives them other indexes, while the names stay
the same. A module shared by several bars can then mean "this bar's small
text" without knowing each bar's font list.

A name has letters, digits, ``_`` and ``-``, and must not be a number. A name
the bar does not define draws in the default font, with a warning (once per
name for ``%{T:name}``). Named fonts take part in the fallback like the
numbered ones: a glyph the selected font lacks is looked for in the others,
in index order. Since polybar 3.7.2-nh.51 (this fork).
