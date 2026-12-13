cmake_minimum_required(VERSION 3.24)
project(camping_sleep LANGUAGES C CXX)

set(SHVI_SDK_DIR "$ENV{SHVI_SDK_DIR}" CACHE PATH "Unpacked ScriptHook VI 0.4.0 SDK root")
if(NOT EXISTS "${SHVI_SDK_DIR}/sdk/cmake/ShviMod.cmake")
  message(FATAL_ERROR "Set SHVI_SDK_DIR to the extracted shvi-sdk-0.4.0 directory.")
endif()
include("${SHVI_SDK_DIR}/sdk/cmake/ShviMod.cmake")

enable_testing()

shvi_add_mod(camping-sleep
  SOURCES
    src/main.cpp
  INCLUDES
    src
  SIM_ARGS
    --frames 360
    --bind-all
    --key 30:0x7A
    --key 45:Down
    --key 55:Return
    --key 220:0x7A
    --expect "camping-sleep: menu opened"
    --expect "camping-sleep: menu closed"
    --draw
)

if(WIN32)
  target_link_libraries(camping-sleep PRIVATE gameinput)
  target_link_options(camping-sleep PRIVATE /PDBALTPATH:%_PDB%)
endif()

if(SHVI_BUILD_SIM)
  add_executable(camp_input_test tests/menu_input.cpp)
  target_compile_features(camp_input_test PRIVATE cxx_std_20)
  target_include_directories(camp_input_test PRIVATE src "${SHVI_SDK_DIR}/sdk/include")
  if(MSVC)
    target_compile_options(camp_input_test PRIVATE /utf-8)
    target_compile_definitions(camp_input_test PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
  endif()
  add_test(NAME camp_input_test COMMAND camp_input_test)
endif()
