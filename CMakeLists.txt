cmake_minimum_required(VERSION 3.20)

project (ryzc LANGUAGES C)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

find_package(OpenGL REQUIRED COMPONENTS GLES2)
find_package(SDL3 REQUIRED CONFIG)

add_executable(ryzc 
  src/main.c
)

target_include_directories(ryzc PRIVATE 
  ${CMAKE_CURRENT_SOURCE_DIR}/include
  ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_compile_options(ryzc PRIVATE 
    -Wall 
    -Wextra 
    -pedantic
)

target_link_libraries(ryzc PRIVATE
  OpenGL::GLES2
  SDL3::SDL3
  m
)

enable_testing()

add_executable(test_milestone2
  tests/test_milestone2.c
)

target_include_directories(test_milestone2 PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/include
  ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_compile_options(test_milestone2 PRIVATE
  -Wall
  -Wextra
  -pedantic
)

target_link_libraries(test_milestone2 PRIVATE
  OpenGL::GLES2
  SDL3::SDL3
  m
)

add_test(NAME milestone2 COMMAND test_milestone2)

add_executable(test_font_m3
  tests/test_font_m3.c
)

target_include_directories(test_font_m3 PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/include
  ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_compile_options(test_font_m3 PRIVATE
  -Wall
  -Wextra
  -pedantic
)

target_link_libraries(test_font_m3 PRIVATE
  OpenGL::GLES2
  SDL3::SDL3
  m
)

add_test(NAME font_m3 COMMAND test_font_m3)

if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/assets")
  file(COPY "${CMAKE_CURRENT_SOURCE_DIR}/assets"
       DESTINATION "${CMAKE_CURRENT_BINARY_DIR}")
endif()
