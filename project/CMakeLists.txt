cmake_minimum_required(VERSION 3.16)
project(anchor C)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)

if(MSVC)
  add_compile_options(/W3)
  add_definitions(-D_CRT_SECURE_NO_WARNINGS)
else()
  add_compile_options(-Wall -Wextra -O2)
endif()

set(ANCHOR_SOURCES
  src/models.c
  src/geo.c
  src/rules.c
  src/fusion.c
  src/ops.c
  src/json_io.c
  src/alert_bus.c
  src/scenario.c
  src/http_server.c
  src/main.c
  third_party/cjson/cJSON.c
  third_party/mongoose/mongoose.c
)

add_executable(anchor-server ${ANCHOR_SOURCES})

target_include_directories(anchor-server PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/include
  ${CMAKE_CURRENT_SOURCE_DIR}/third_party/cjson
  ${CMAKE_CURRENT_SOURCE_DIR}/third_party/mongoose
)

if(WIN32)
  target_link_libraries(anchor-server PRIVATE ws2_32)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  # Географічні розрахунки використовують libm у Linux.
  target_link_libraries(anchor-server PRIVATE m)
endif()

# Unit tests (no HTTP)
add_executable(anchor-tests
  tests/test_geo.c
  tests/test_rules.c
  src/models.c
  src/geo.c
  src/rules.c
  src/fusion.c
  src/ops.c
  third_party/cjson/cJSON.c
)
target_include_directories(anchor-tests PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/include
  ${CMAKE_CURRENT_SOURCE_DIR}/third_party/cjson
)

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  target_link_libraries(anchor-tests PRIVATE m)
endif()

enable_testing()
add_test(NAME anchor-tests COMMAND anchor-tests)
