Minimum width
=============

``label-minlen`` pads a label to a number of characters, which keeps it steady
only while every character has the same width. A format that mixes fonts,
icons or proportional text still changes width as its text changes, and moves
the modules after it. ``format-minwidth`` pads the whole format, measured as
it is drawn, to at least a width in pixels or points (this fork,
3.7.2-nh.53):

.. code-block:: ini

   [module/cpu]
   type = internal/cpu
   format = <label> <ramp-coreload>
   ; at least 120 px wide; wider contents are not cut
   format-minwidth = 120px
   ; where the contents sit in that width: left (padding after, the default),
   ; center or right (padding before)
   format-minwidth-align = right

The width covers the format inside its margins: its padding, prefix, label
and suffix. The padding takes the format's background, underline and
overline. Like the other ``format-*`` keys it can be set per format
(``format-warn-minwidth``) and as a default in ``[settings]``.

Clickable areas move with the contents they belong to.

The formatting tag
------------------

``format-minwidth`` writes a tag pair that scripts can print themselves::

   %{W120px:r}text%{W-}

``%{W<width>[:l|c|r]}`` opens a region (``l`` by default), ``%{W-}`` closes the
innermost one; regions nest, and one left open ends with the text. A region
ends when the alignment changes (``%{l}``, ``%{c}``, ``%{r}``) without being
padded.
