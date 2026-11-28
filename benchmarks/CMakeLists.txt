# Download and unpack Google Benchmark at configure time {{{
configure_file(
  CMakeLists.txt.in
  ${CMAKE_BINARY_DIR}/googlebenchmark-download/CMakeLists.txt
  )
execute_process(COMMAND ${CMAKE_COMMAND} -G "${CMAKE_GENERATOR}" .
  RESULT_VARIABLE result
  WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/googlebenchmark-download)
if(result)
  message(FATAL_ERROR "CMake step for Google Benchmark failed: ${result}")
endif()

execute_process(COMMAND ${CMAKE_COMMAND} --build .
  RESULT_VARIABLE result
  WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/googlebenchmark-download)
if(result)
  message(FATAL_ERROR "Build step for Google Benchmark failed: ${result}")
endif()

set(BENCHMARK_ENABLE_TESTING OFF CACHE BOOL "" FORCE)
set(BENCHMARK_ENABLE_GTEST_TESTS OFF CACHE BOOL "" FORCE)
set(BENCHMARK_ENABLE_INSTALL OFF CACHE BOOL "" FORCE)
set(BENCHMARK_ENABLE_WERROR OFF CACHE BOOL "" FORCE)
add_subdirectory(${CMAKE_BINARY_DIR}/googlebenchmark-src
                 ${CMAKE_BINARY_DIR}/googlebenchmark-build
                 EXCLUDE_FROM_ALL)
# }}}

# Build all with 'make all_benchmarks'; bench/run.py runs every bench.* binary
add_custom_target(all_benchmarks
    COMMENT "Building all benchmarks")

function(add_bench source_file)
  string(REPLACE "/" "_" benchname ${source_file})
  set(name "bench.${benchname}")

  add_executable(${name} ${source_file}.cpp)
  get_include_dirs(includes_dir)
  target_include_directories(${name} PRIVATE ${includes_dir})
  target_compile_definitions(${name} PRIVATE BENCH_DATA_DIR="${CMAKE_SOURCE_DIR}")
  target_link_libraries(${name} poly benchmark::benchmark_main)

  add_dependencies(all_benchmarks ${name})
endfunction()

add_bench(tags/parser)
add_bench(components/builder)
add_bench(components/config_parser)
add_bench(utils/string)
add_bench(utils/color)
