polybar-msg(1)
==============

SYNOPSIS
--------
| **polybar-msg** [*OPTIONS*] **action** *action-string*
| **polybar-msg** [*OPTIONS*] **action** *module* *action* [*data*]
| **polybar-msg** [*OPTIONS*] **cmd** *command*
| **polybar-msg** [*OPTIONS*] **hook** *module* *index*
| **polybar-msg** **help** [*COMMAND* | *TOPIC*]
| **polybar-msg** **--list-pids**
| **polybar-msg** **--list-modules** [*PID*]
| **polybar-msg** **--list-actions** [*PID*]
| **polybar-msg** **--completion** *shell*

DESCRIPTION
-----------
Polybar allows external control through *actions* and *commands*.
Actions control individual modules and commands control the bar itself.

The full IPC documentation is linked at the end of this document.

The available actions depend on the target module.
For actions, the payload is either a single action string or the module name,
the action name, and the optional data string specified separately.

In order for **polybar-msg** being able to send a message to a running
**polybar** process, the bar must have IPC enabled and both **polybar-msg** and
**polybar** must run under the same user.

COMMANDS
--------

**action** *#MODULE.ACTION[.DATA]* | *MODULE* *ACTION* [*DATA*]
  Run an action of a module (**polybar-msg** ``--list-actions`` prints them).

**cmd** ``show`` | ``hide`` | ``toggle`` | ``restart`` | ``quit``
  Show, hide, toggle, restart or quit the bars.

**hook** *MODULE* *INDEX*
  Run hook *INDEX* (counted from 1) of the ipc module *MODULE*. Deprecated:
  use **action** ``#MODULE.hook.N``, with *N* counted from 0.

**help** [*COMMAND* | *TOPIC*]
  Print the help (the same as ``--help``), the help of *COMMAND* (the same as
  *COMMAND* ``--help``), or of *TOPIC*: a **cmd** command or a shell (``zsh``,
  ``bash``, ``fish``), and exit. Neither touches the bars' sockets. An unknown
  command or topic is an error.

OPTIONS
-------

.. program:: polybar-msg

.. option:: -h, --help

   Display help text and exit; after a command, that command's help.

.. option:: -p PID

   Send message only to **polybar** process running under the given process ID.
   If not specified, the message is sent to all running **polybar** processes.
   It must come first.

.. option:: --list-pids

   Print the process IDs of the running bars that accept messages, each
   followed by a tab and its command line, and exit.

.. option:: --list-modules [PID]

   Print the modules the running bars show (only the bar with process ID
   *PID*, when given), one per line, and exit. Each bar's config file and bar
   name come from its command line, and its config is read with that bar's
   environment, so module lists taken from environment variables are found.
   Fails when no running bar could be read.

.. option:: --list-actions [PID]

   Print the actions of those modules as ``NAME.ACTION`` (see **polybar**\(1)
   ``--list-actions``), and exit.

.. option:: --completion SHELL

   Print a completion script for *SHELL* (``zsh``, ``bash`` or ``fish``) and
   exit (``--completion=SHELL`` works too). It completes the commands, the
   **cmd** payloads, process IDs (from **--list-pids**), actions and module
   names (from **--list-actions** and **--list-modules**, for the bar **-p**
   names; from **polybar** ``--list-actions`` and ``--list-modules`` when no
   bar runs) as you type.

EXAMPLES
--------

**polybar-msg** **cmd** *quit*
  Terminate all running **polybar** instances.

**polybar-msg** **action** *mymodule* *module_hide*

**polybar-msg** **action** "*#mymodule.module_hide*"
  Hide the module named *mymodule*.
  The first variant specifies the module and action names separately, the second uses an action string.
  Quote an action string: an unquoted ``#`` starts a comment in most shells.

**polybar-msg** **-p** *4242* **cmd** *restart*
  Restart the bar with process ID 4242 only.

**polybar-msg** **--list-pids**
  List the bars that accept messages.

ENVIRONMENT
-----------

``NO_COLOR``, ``FORCE_COLOR``, ``CLICOLOR_FORCE``, ``FZF_PREVIEW_COLUMNS``, ``COLUMNS``
  As for **polybar**\(1): turn the colors of ``--help`` off or on, and set
  its width.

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

  :manpage:`polybar`\(1),
  :manpage:`polybar`\(5)

  | IPC documentation: <https://polybar.rtfd.org/en/stable/user/ipc.html>


.. only:: not man

  :doc:`polybar.1`,
  :doc:`polybar.5`

  :doc:`/user/ipc`
