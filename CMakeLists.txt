cmake_minimum_required(VERSION 3.16)

project(WildFireSim VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)


# ================================================
# REQUIRED LIBRARIES
# ================================================

find_package(OpenGL REQUIRED)
find_package(glfw3 REQUIRED)
find_package(glm REQUIRED)

find_path(TINYGLTF_INCLUDE_DIR
    NAMES tiny_gltf.h
    REQUIRED
)

find_library(TINYGLTF_LIBRARY
    NAMES tinygltf
    REQUIRED
)


# ================================================
# MAIN WILDFIRE SIMULATOR
# ================================================

add_executable(WildFireSim
    src/main.cpp
    src/rendering/Model.cpp
)


# ================================================
# HELICOPTER PREVIEW APPLICATION
# ================================================

add_executable(HelicopterPreview
    src/helicopter_preview.cpp
)


# ================================================
# SHARED PROJECT CONFIGURATION
# ================================================

foreach(TARGET_NAME WildFireSim HelicopterPreview)

    target_include_directories(${TARGET_NAME} PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${TINYGLTF_INCLUDE_DIR}
    )

    target_compile_definitions(${TARGET_NAME} PRIVATE
        GL_GLEXT_PROTOTYPES
        WILDFIRE_SHADER_DIR="${CMAKE_CURRENT_SOURCE_DIR}/shaders"
        WILDFIRE_ASSET_DIR="${CMAKE_CURRENT_SOURCE_DIR}/assets"
    )

    target_link_libraries(${TARGET_NAME} PRIVATE
        OpenGL::GL
        glfw
        glm::glm
        ${TINYGLTF_LIBRARY}
    )

    target_compile_options(${TARGET_NAME} PRIVATE
        -Wall
        -Wextra
    )

endforeach()