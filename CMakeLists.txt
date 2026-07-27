cmake_minimum_required(VERSION 3.20)

project(Shining3DStudio VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(SCAN3D_BUILD_EDITOR "Build the OpenGL editor" ON)
option(SCAN3D_BUILD_TESTS "Build core tests" ON)

add_library(scan3d_core
    src/Mesh.cpp
    src/ModelIO.cpp
    src/Scene.cpp
    src/SceneIO.cpp
    src/Voxel.cpp
)
target_include_directories(scan3d_core PUBLIC include)
target_compile_options(scan3d_core PRIVATE
    $<$<CXX_COMPILER_ID:GNU>:-Wall -Wextra -Wpedantic>
    $<$<CXX_COMPILER_ID:MSVC>:/W4>
)

add_executable(scan_reconstruct tools/scan_reconstruct.cpp)
target_link_libraries(scan_reconstruct PRIVATE scan3d_core)

if(SCAN3D_BUILD_EDITOR)
    find_package(OpenGL REQUIRED)
    find_package(GLUT REQUIRED)

    add_executable(Shining3DStudio
        src/main.cpp
        src/Camera.cpp
        src/EditorApp.cpp
        src/Renderer.cpp
        src/Texture.cpp
    )
    target_link_libraries(Shining3DStudio PRIVATE scan3d_core)

    if(TARGET GLUT::GLUT)
        target_link_libraries(Shining3DStudio PRIVATE GLUT::GLUT)
    else()
        target_include_directories(Shining3DStudio PRIVATE ${GLUT_INCLUDE_DIR})
        target_link_libraries(Shining3DStudio PRIVATE ${GLUT_LIBRARIES})
    endif()

    if(TARGET OpenGL::GL)
        target_link_libraries(Shining3DStudio PRIVATE OpenGL::GL)
    else()
        target_link_libraries(Shining3DStudio PRIVATE ${OPENGL_gl_LIBRARY})
    endif()

    if(TARGET OpenGL::GLU)
        target_link_libraries(Shining3DStudio PRIVATE OpenGL::GLU)
    elseif(OPENGL_glu_LIBRARY)
        target_link_libraries(Shining3DStudio PRIVATE ${OPENGL_glu_LIBRARY})
    endif()

    if(MINGW AND EXISTS "C:/msys64/ucrt64/bin/libfreeglut.dll")
        add_custom_command(TARGET Shining3DStudio POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "C:/msys64/ucrt64/bin/libfreeglut.dll"
            $<TARGET_FILE_DIR:Shining3DStudio>
        )
    endif()
endif()

if(SCAN3D_BUILD_TESTS)
    enable_testing()
    add_executable(scan3d_tests tests/core_tests.cpp)
    target_link_libraries(scan3d_tests PRIVATE scan3d_core)
    add_test(NAME scan3d_core_tests COMMAND scan3d_tests)
endif()

