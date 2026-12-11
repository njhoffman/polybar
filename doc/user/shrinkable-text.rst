Shrinkable text
===============

The left modules come first: when they reach the center ones, they push them
aside. A script whose text has no fixed length (a song, a lyric) can let
polybar cut it instead, with a tag pair around the part to cut (this fork,
3.7.2-nh.54)::

   %{F#1db954}icon%{F-} %{S}A long title - the artist%{S-} -3:50

While the left modules fit, nothing changes. Where they would push the center
(or, without center modules, the right ones), the text between ``%{S}`` and
``%{S-}`` is cut at a character, with an ellipsis (``…``), to the width that
fits; here the icon and the time stay whole. Several such parts share the loss
by their width. When cutting all of them is not enough, the center is pushed as
before. Clickable areas move with what they belong to.

``%{S+}`` inside the pair marks a point to keep in view, such as the word
being sung. The part is then cut at its start too, where needed::

   %{S}And in the end the love you %{S+}take is equal to the love you make%{S-}

Outside the left modules the tags do nothing. A part left open runs to the end
of the left modules, and one inside another shrinks with it.

With ``fixed-center = false`` the center modules move freely between the
others, so the left ones are cut only once the center ones have no room left.
