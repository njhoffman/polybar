# Download and unpack googletest at configure time {{{
configure_file(
  CMakeLists.txt.in
  ${CMAKE_BINARY_DIR}/googletest-download/CMakeLists.txt
  )
execute_process( COMMAND ${CMAKE_COMMAND} -G "${CMAKE_GENERATOR}" .
  RESULT_VARIABLE result
  WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/googletest-download)

if(result)
  message(FATAL_ERROR "CMake step for googletest failed: ${result}")
endif()

execute_process(COMMAND ${CMAKE_COMMAND} --build .
  RESULT_VARIABLE result
  WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/googletest-download )

if(result)
  message(FATAL_ERROR "Build step for googletest failed: ${result}")
endif()

# Add googletest directly to our build. This defines
# the gtest, gtest_main, gmock and gmock_main targets.
add_subdirectory(${CMAKE_BINARY_DIR}/googletest-src
                 ${CMAKE_BINARY_DIR}/googletest-build
                 EXCLUDE_FROM_ALL)

# }}}

# Compile all unit tests with 'make all_unit_tests'
add_custom_target(all_unit_tests
    COMMENT "Building all unit test")

function(add_unit_test source_file)
  string(REPLACE "/" "_" testname ${source_file})
  set(name "unit_test.${testname}")

  add_executable(${name} unit_tests/${source_file}.cpp)
  get_include_dirs(includes_dir)
  target_include_directories(${name} PRIVATE ${includes_dir} ${CMAKE_CURRENT_LIST_DIR})

  # Link against gmock (this automatically links against gtest)
  target_link_libraries(${name} poly gmock_main)
  add_test(NAME ${name} COMMAND ${name})

  add_dependencies(all_unit_tests ${name})
endfunction()

add_unit_test(cairo/utils)
add_unit_test(utils/actions)
add_unit_test(utils/action_router)
add_unit_test(utils/cli_help)
add_unit_test(utils/color)
add_unit_test(utils/command)
add_unit_test(utils/env)
add_unit_test(utils/math)
add_unit_test(utils/scope)
add_unit_test(utils/string)
add_unit_test(utils/file)
add_unit_test(utils/process)
add_unit_test(utils/units)
add_unit_test(components/builder)
add_unit_test(components/cli)
add_unit_test(components/command_line)
add_unit_test(components/bar_background)
add_unit_test(components/font_slots)
add_unit_test(components/module_actions)
target_compile_definitions(unit_test.components_module_actions PRIVATE POLYBAR_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
target_compile_definitions(unit_test.components_cli PRIVATE POLYBAR_SOURCE_DIR="${PROJECT_SOURCE_DIR}")

# the help of both programs: same text for help SUB and SUB --help, unknown
# topics fail, each run timed (help-format v1: a warning above 300 ms, a
# failure above 2 s); needs the polybar and polybar-msg targets built
add_test(NAME help
  COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/scripts/help.sh $<TARGET_FILE:polybar> $<TARGET_FILE:polybar-msg>)
set_tests_properties(help PROPERTIES TIMEOUT 120 PASS_REGULAR_EXPRESSION "(^|\n)ok\n" LABELS help)
add_dependencies(all_unit_tests polybar polybar-msg)
add_unit_test(components/config)
add_unit_test(components/config_parser)
add_unit_test(drawtypes/label)
add_unit_test(drawtypes/ramp)
add_unit_test(drawtypes/graph)
add_unit_test(drawtypes/animation_ticker)
add_unit_test(drawtypes/iconset)
add_unit_test(drawtypes/layouticonset)
add_unit_test(modules/meta/formatter)
add_unit_test(ipc/decoder)
add_unit_test(ipc/encoder)
add_unit_test(ipc/util)
add_unit_test(tags/parser)
add_unit_test(tags/dispatch)
add_unit_test(tags/action_context)
add_unit_test(tags/shrink)
add_unit_test(modules/battery)
add_unit_test(modules/cpu)
add_unit_test(modules/format)
add_unit_test(modules/fs)
add_unit_test(modules/memory)
add_unit_test(modules/timer)
add_unit_test(adapters/net)
add_unit_test(x11/randr)

# Run make check to build and run all unit tests
add_custom_target(check
  COMMAND GTEST_COLOR=1 ctest --output-on-failure
  DEPENDS all_unit_tests
  )

# X11 checks {{{
#
# The scripts in tests/x11 run a real bar on Xvfb and print ok or FAIL. With
# -DBUILD_X11_TESTS=ON they are registered under the label x11, so that
# `ctest -L x11` runs them and `ctest -LE x11` leaves them out; a check whose
# tools are missing is registered but disabled (ctest lists it as Not Run).
# They run one at a time: each starts its own Xvfb and measures timing. Build
# polybar and polybar-msg first (`make all_x11_tests`).
#
# Left out: pulseaudio_reconnect.sh restarts the user's real sound server and
# pulseaudio_wakeups.sh sets its volume, and
# module_races.sh and mpd_races.sh need a -fsanitize=thread build.
if(BUILD_X11_TESTS)
  find_program(X11_TEST_XVFB Xvfb)
  find_program(X11_TEST_XDOTOOL xdotool)
  find_program(X11_TEST_XRANDR xrandr)
  find_program(X11_TEST_PYTHON3 python3)
  set(X11_TEST_XLIB OFF)
  set(X11_TEST_GTK OFF)
  if(X11_TEST_PYTHON3)
    execute_process(COMMAND ${X11_TEST_PYTHON3} -c "import Xlib" RESULT_VARIABLE result OUTPUT_QUIET ERROR_QUIET)
    if(result EQUAL 0)
      set(X11_TEST_XLIB ON)
    endif()
    execute_process(COMMAND ${X11_TEST_PYTHON3} -c "import gi; gi.require_version('Gtk', '3.0'); from gi.repository import Gtk"
      RESULT_VARIABLE result OUTPUT_QUIET ERROR_QUIET)
    if(result EQUAL 0)
      set(X11_TEST_GTK ON)
    endif()
  endif()

  add_custom_target(all_x11_tests)
  add_dependencies(all_x11_tests polybar polybar-msg)

  # add_x11_test(SCRIPT NEEDS need... ARGS arg...): needs are xdotool, xrandr, xlib (python3-xlib), gtk (python3-gi)
  function(add_x11_test script)
    cmake_parse_arguments(X "" "" "NEEDS;ARGS" ${ARGN})
    set(missing "")
    if(NOT X11_TEST_XVFB OR NOT X11_TEST_PYTHON3)
      list(APPEND missing Xvfb/python3)
    endif()
    foreach(need ${X_NEEDS})
      if(need STREQUAL "xdotool" AND NOT X11_TEST_XDOTOOL)
        list(APPEND missing xdotool)
      elseif(need STREQUAL "xrandr" AND NOT X11_TEST_XRANDR)
        list(APPEND missing xrandr)
      elseif(need STREQUAL "xlib" AND NOT X11_TEST_XLIB)
        list(APPEND missing python3-xlib)
      elseif(need STREQUAL "gtk" AND NOT X11_TEST_GTK)
        list(APPEND missing python3-gi)
      endif()
    endforeach()

    string(REPLACE ".sh" "" name "x11.${script}")
    add_test(NAME ${name}
      COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/x11/${script} ${X_ARGS}
      WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(${name} PROPERTIES
      LABELS x11
      RUN_SERIAL TRUE
      TIMEOUT 120
      PASS_REGULAR_EXPRESSION "(^|\n)ok\n")
    if(missing)
      message(STATUS "x11 check ${script} disabled, missing: ${missing}")
      set_tests_properties(${name} PROPERTIES DISABLED TRUE)
    endif()
  endfunction()

  set(polybar_bin $<TARGET_FILE:polybar>)
  set(polybar_msg_bin $<TARGET_FILE:polybar-msg>)
  add_x11_test(xwindow_event_mask.sh NEEDS xlib ARGS ${polybar_bin})
  add_x11_test(script_pixmap_leak.sh NEEDS xdotool xlib ARGS ${polybar_bin} 10)
  add_x11_test(xwindow_title_tags.sh NEEDS xdotool xlib ARGS ${polybar_bin})
  add_x11_test(tray_clients.sh NEEDS xlib gtk ARGS ${polybar_bin})
  add_x11_test(ipc_hook_hang.sh ARGS ${polybar_bin} ${polybar_msg_bin} 10)
  add_x11_test(script_fd_leak.sh ARGS ${polybar_bin})
  add_x11_test(reload_clicks.sh NEEDS xdotool xrandr ARGS ${polybar_bin} 2)
  add_x11_test(alignment_reentry.sh NEEDS xdotool xlib ARGS ${polybar_bin})
  add_x11_test(network_missing_iface.sh ARGS ${polybar_bin})
  add_x11_test(active_monitor.sh NEEDS xrandr xlib ARGS ${polybar_bin})
  add_x11_test(background_gradient.sh NEEDS xlib ARGS ${polybar_bin})
  add_x11_test(font_fallback.sh ARGS ${polybar_bin})
  add_x11_test(font_named.sh ARGS ${polybar_bin})
  add_x11_test(graph_history.sh ARGS ${polybar_bin})
  add_x11_test(format_minwidth.sh ARGS ${polybar_bin})
  add_x11_test(text_shrink.sh NEEDS xdotool xlib ARGS ${polybar_bin})
endif()
# }}}
