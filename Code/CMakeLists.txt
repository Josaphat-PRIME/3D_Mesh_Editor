cmake_minimum_required(VERSION 3.16)

project(MeshEditor VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(OpenGL REQUIRED)
find_package(GLUT REQUIRED)

add_executable(MeshEditor
    src/main.cpp
    src/Mesh.cpp
    src/Renderer.cpp
    src/parsePly.cpp
)

target_include_directories(MeshEditor PRIVATE
    ${PROJECT_SOURCE_DIR}/header
)

target_link_libraries(MeshEditor PRIVATE
    OpenGL::GL
    OpenGL::GLU
    GLUT::GLUT
)

target_compile_options(MeshEditor PRIVATE
    -Wall
    -Wextra
    -Wpedantic
)