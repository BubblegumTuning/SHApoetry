cmake_minimum_required(VERSION 3.16)
project(shapoetry C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
  add_compile_options(-Wall -Wextra -Werror -pedantic)
endif()

# The 16 MB generated table unit is compiled once at -O0; all data lives
# in rodata.
add_library(gen_tables OBJECT src/gen_tables.c)
target_compile_options(gen_tables PRIVATE -O0)

set(HDJ_SOURCES src/main.c src/gen.c src/check.c src/sha256.c)

# --- CLI ---------------------------------------------------------------------
add_executable(hdj ${HDJ_SOURCES} $<TARGET_OBJECTS:gen_tables>)

# -O0 twin used for the -O2/-O0 determinism check.
add_executable(hdj-O0 ${HDJ_SOURCES} $<TARGET_OBJECTS:gen_tables>)
target_compile_options(hdj-O0 PRIVATE -O0)

option(SHAPOETRY_SANITIZE "Also build hdj-san with ASan+UBSan" OFF)
if(SHAPOETRY_SANITIZE)
  add_executable(hdj-san ${HDJ_SOURCES} $<TARGET_OBJECTS:gen_tables>)
  target_compile_options(hdj-san PRIVATE -O1 -g -fsanitize=address,undefined
                                         -fno-sanitize-recover=all)
  target_link_options(hdj-san PRIVATE -fsanitize=address,undefined
                        -fno-sanitize-recover=all)
endif()

enable_testing()
add_test(NAME regression COMMAND sh ${CMAKE_SOURCE_DIR}/tests/run_tests.sh)
set_tests_properties(regression PROPERTIES
  WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
  ENVIRONMENT "HDJ=$<TARGET_FILE:hdj>")
