polybar(1)
==========

SYNOPSIS
--------
| **polybar** [*OPTIONS*]... [*BAR*]
| **polybar** **help** [*TOPIC*]

DESCRIPTION
-----------
Polybar aims to help users build beautiful and highly customizable status bars for their desktop environment, without the need of having a black belt in shell scripting.
If the *BAR* argument is not provided and the configuration file only contains one bar definition, polybar will display this bar.

``help`` as the first argument is a command, not a bar: to run a bar named
``help``, write **polybar** ``-- help``.

COMMANDS
--------

**help** [*TOPIC*]
  Print the help (the same as ``--help``), or the help of *TOPIC*: a log
  level (``error``, ``warning``, ``notice``, ``info``, ``trace``) or a shell
  (``zsh``, ``bash``, ``fish``), and exit. An unknown topic is an error.

OPTIONS
-------

An option's value can follow it as the next argument or after ``=``:
``--config FILE`` and ``--config=FILE`` are the same.

.. program:: polybar

.. option:: -h, --help

   Display help text and exit. The help wraps to ``FZF_PREVIEW_COLUMNS``, else
   ``COLUMNS``, else the terminal's width (at most 100 columns; 80 when none is
   known). **polybar** ``help --help`` describes the **help** command.

.. option:: -v, --version

   Display build details and exit
.. option:: -l, --log=LEVEL

   | Set the logging verbosity (default: **notice**)
   | *LEVEL* is one of: error, warning, notice, info, trace
.. option:: -q, --quiet

   Be quiet (will override -l)
.. option:: -c, --config=FILE

   Specify the path to the configuration file. By default, the configuration file is loaded from:

   * ``$XDG_CONFIG_HOME/polybar/config``
   * ``$XDG_CONFIG_HOME/polybar/config.ini``
   * ``$HOME/.config/polybar/config``
   * ``$HOME/.config/polybar/config.ini``
   * ``$XDG_CONFIG_DIRS/polybar/config.ini``
   * ``/etc/xdg/polybar/config.ini`` (only if ``XDG_CONFIG_DIRS`` is not set)
   * ``/etc/polybar/config.ini``

   The first of these that exists and is not a directory is used.
.. option:: -r, --reload

   Reload the application when the config file has been modified
.. option:: -d, --dump=PARAM

   Print the value of the specified parameter *PARAM* in bar section and exit
.. option:: --list-bars

   Print the names of the bars the config file defines, including those in
   files it includes, one per line, and exit. Needs no X server.
.. option:: --list-keys

   Print the keys of *BAR*'s section, inherited ones included, one per line,
   and exit. Without *BAR*, the config's only bar is used. Needs no X server.
.. option:: --list-modules

   Print the modules in *BAR*'s ``modules-left``, ``modules-center`` and
   ``modules-right`` and exit. Without *BAR*, print every ``[module/NAME]``
   section the config defines (bars may take their module lists from the
   environment). Needs no X server.
.. option:: --list-actions

   Print the actions of *BAR*'s modules (of every ``[module/NAME]`` section
   without *BAR*) as ``NAME.ACTION``, one per line, and exit: the actions of
   the module's type, then ``module_toggle``, ``module_show`` and
   ``module_hide``, which every module takes. An action that takes data ends
   with a dot (``i3.focus.``). These are what **polybar-msg**\(1) ``action``
   sends, as ``#NAME.ACTION[.DATA]``. Needs no X server.
.. option:: -m, --list-monitors

   | Print list of available monitors and exit.
   | If some monitors are cloned, this will exclude all but one of them.
   | If polybar was compiled with RandR monitor support, only monitors are listed and not physical outputs.
.. option:: -M, --list-all-monitors

   | Print list of all available monitors and exit.
   | This includes cloned monitors as well as both physical outputs and RandR monitors (if supported).
   | Only the names listed here can be used as monitor names in polybar.
.. option:: -w, --print-wmname

   Print the generated *WM_NAME* and exit
.. option:: -s, --stdout

   Output the data to stdout instead of drawing it to the X window
.. option:: -p, --png=FILE

   Save png snapshot to *FILE* after running for 3 seconds
.. option:: --completion=SHELL

   Print a completion script for *SHELL* (``zsh``, ``bash`` or ``fish``) and
   exit. The scripts complete bar names, the keys ``--dump`` prints and option
   values by calling **polybar** ``--list-bars`` and ``--list-keys`` as you
   type, so included files and ``-c`` are followed. Install them where the
   shell looks, for example::

     polybar --completion zsh > ~/.local/share/zsh/site-functions/_polybar
     polybar --completion bash > ~/.local/share/bash-completion/completions/polybar
     polybar --completion fish > ~/.config/fish/completions/polybar.fish

EXAMPLES
--------

**polybar** *top*
  Run the bar defined in ``[bar/top]`` of the default config file.

**polybar** **-r** **-c** *~/bars.ini* *top*
  Run it from another config file, restarting when that file (or one it
  includes) changes.

**polybar** **-d** *height* *top*
  Print the value of ``height`` in ``[bar/top]``.

**polybar** **--list-bars**
  Print the bars the default config defines.

**polybar** **-s** *top*
  Print the bar's contents to stdout instead of drawing a window.

ENVIRONMENT
-----------

``XDG_CONFIG_HOME``, ``XDG_CONFIG_DIRS``, ``HOME``
  Where the config file is looked for (see ``--config``).

``NO_COLOR``
  When set and not empty, ``--help`` prints no colors.

``FZF_PREVIEW_COLUMNS``, ``COLUMNS``
  The width ``--help`` wraps to, the first that is set (at most 100).

``FORCE_COLOR``, ``CLICOLOR_FORCE``
  When set and neither empty nor ``0``, ``--help`` prints colors even when
  its output is not a terminal.

DIAGNOSTICS
-----------

A character that none of the bar's fonts can draw is logged once as a
warning ("Dropping unmatched character"). A glyph the font selected with
``%{Tn}`` lacks, drawn with another font instead, is logged once at the
notice level, naming both fonts; so is a ``%{Tn}`` beyond the bar's fonts,
and a ``%{T:NAME}`` naming a font the bar does not define (``font-NAME``).

AUTHORS
-------
| Polybar was created by Michael Carlberg and is currently maintained by Patrick Ziegler.
| Contributors can be listed on GitHub.

REPORTING BUGS
--------------
Report issues on GitHub <https://github.com/polybar/polybar>

SEE ALSO
--------
.. only:: man

  :manpage:`polybar-msg`\(1),
  :manpage:`polybar`\(5)


.. only:: not man

  :doc:`polybar-msg.1`,
  :doc:`polybar.5`

| Full documentation at: <https://github.com/polybar/polybar>
| Project wiki: <https://github.com/polybar/polybar/wiki>
