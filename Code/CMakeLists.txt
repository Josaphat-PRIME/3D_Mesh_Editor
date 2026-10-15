cmake_minimum_required(VERSION 3.16)

project(OpenGL_Project
    VERSION 1.0
    LANGUAGES C CXX #car GLAD est ecrit en C++
)

# Use C++17
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Find OpenGL and GLFW
find_package(OpenGL REQUIRED)
find_package(glfw3 REQUIRED)

# Build GLAD as a separate library
add_library(glad STATIC
    external/glad/src/gl.c
)

target_include_directories(glad PUBLIC
    external/glad/include
)

# creation de l'appli
add_executable(opengl_app
    src/main.cpp
)

# include des fichiers
target_include_directories(opengl_app PRIVATE
    include
)

# Prevent GLFW from including the system OpenGL header
target_compile_definitions(opengl_app PRIVATE
    GLFW_INCLUDE_NONE
)

# Link libraries
target_link_libraries(opengl_app PRIVATE
    glad
    glfw
    OpenGL::GL
    ${CMAKE_DL_LIBS}
)