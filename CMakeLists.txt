cmake_minimum_required(VERSION 3.10)
project(turbotty VERSION 1.0.0 LANGUAGES C)

if(NOT UNIX)
  message(FATAL_ERROR "turboTTY supports Unix systems only")
endif()

get_property(is_multi_config GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
if(NOT is_multi_config AND NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(TURBOTTY_STATIC "Link the executable statically when the platform allows it" ON)
option(TURBOTTY_SANITIZE "Build with address and undefined behaviour sanitizers" OFF)
option(TURBOTTY_TESTS "Build the test suite" ON)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

add_library(turbotty_core STATIC
  src/core/clock.c
  src/core/event.c
  src/platform/capabilities.c
  src/platform/input.c
  src/platform/terminal.c
  src/render/canvas.c
  src/render/font.c
  src/render/presenter.c
  src/render/sprite.c
  src/game/championship.c
  src/game/controls.c
  src/game/race.c
  src/game/records.c
  src/game/track.c
  src/view/hud.c
  src/view/road_view.c
  src/view/screens.c
  src/app/app.c)

target_include_directories(turbotty_core PUBLIC src)
target_compile_definitions(turbotty_core PUBLIC
  _DEFAULT_SOURCE _DARWIN_C_SOURCE _XOPEN_SOURCE=700
  TURBOTTY_VERSION="${PROJECT_VERSION}")
target_compile_options(turbotty_core PUBLIC -Wall -Wextra -Wpedantic -Wshadow -Wstrict-prototypes)
target_link_libraries(turbotty_core PUBLIC m)

if(TURBOTTY_SANITIZE)
  target_compile_options(turbotty_core PUBLIC -fsanitize=address,undefined -fno-omit-frame-pointer)
  target_link_libraries(turbotty_core PUBLIC -fsanitize=address,undefined)
endif()

add_executable(turbotty src/main.c)
target_link_libraries(turbotty PRIVATE turbotty_core)

set(output_dir "${CMAKE_SOURCE_DIR}/bin")
set_target_properties(turbotty PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${output_dir}")
foreach(config ${CMAKE_CONFIGURATION_TYPES})
  string(TOUPPER "${config}" config_upper)
  set_target_properties(turbotty PROPERTIES RUNTIME_OUTPUT_DIRECTORY_${config_upper} "${output_dir}")
endforeach()

# macOS has no static libSystem; there the binary depends on that library alone.
if(TURBOTTY_STATIC AND NOT APPLE AND NOT TURBOTTY_SANITIZE)
  include(CheckCSourceCompiles)
  set(CMAKE_REQUIRED_FLAGS "-static")
  set(CMAKE_REQUIRED_LIBRARIES m)
  check_c_source_compiles(
    "#include <math.h>\n#include <stdio.h>\nint main(int c, char **v) { (void)v; return printf(\"%f\", sin(c)) < 0; }"
    TURBOTTY_CAN_LINK_STATIC)
  unset(CMAKE_REQUIRED_FLAGS)
  unset(CMAKE_REQUIRED_LIBRARIES)
  if(TURBOTTY_CAN_LINK_STATIC)
    target_link_libraries(turbotty PRIVATE -static)
  else()
    message(STATUS "Static libc not available, linking dynamically")
  endif()
endif()

install(TARGETS turbotty RUNTIME DESTINATION bin)

if(TURBOTTY_TESTS)
  enable_testing()
  add_executable(turbotty_tests tests/test_main.c)
  target_link_libraries(turbotty_tests PRIVATE turbotty_core)
  add_test(NAME turbotty_tests COMMAND turbotty_tests)
endif()
