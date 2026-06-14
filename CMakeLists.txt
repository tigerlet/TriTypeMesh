cmake_minimum_required(VERSION 3.16)
project(TriTypeMesh VERSION 1.6 LANGUAGES C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_AUTOMOC ON)

# --- Library ---
add_library(TriTypeMesh STATIC
    TriTypeMesh_lib/ttf_common.h
    TriTypeMesh_lib/ttf_endian.h    TriTypeMesh_lib/ttf_endian.c
    TriTypeMesh_lib/ttf_format.h    TriTypeMesh_lib/ttf_format.c
    TriTypeMesh_lib/ttf_parser.h    TriTypeMesh_lib/ttf_parser.c
    TriTypeMesh_lib/ttf_outline.h   TriTypeMesh_lib/ttf_outline.c
    TriTypeMesh_lib/ttf_mesher.h    TriTypeMesh_lib/ttf_mesher.c
    TriTypeMesh_lib/ttf_api.c
)

target_include_directories(TriTypeMesh PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/TriTypeMesh_lib)
target_compile_definitions(TriTypeMesh PRIVATE TTF_NO_SIGNAL_H)

# --- GUI Application ---
find_package(Qt6 COMPONENTS Widgets OpenGLWidgets OpenGL QUIET)
if(NOT Qt6_FOUND)
    find_package(Qt5 5.15 REQUIRED COMPONENTS Widgets OpenGL)
    set(QT_LIBS Qt5::Widgets Qt5::OpenGL)
    add_definitions(-DTTF_USE_QT5)
else()
    set(QT_LIBS Qt6::Widgets Qt6::OpenGLWidgets)
endif()

add_executable(TriTypeMesh_gui
    TriTypeMesh_gui/main.cpp
    TriTypeMesh_gui/mainwindow.cpp       TriTypeMesh_gui/include/mainwindow.h
    TriTypeMesh_gui/glwidget.cpp         TriTypeMesh_gui/include/glwidget.h
    TriTypeMesh_gui/fontmanager.cpp      TriTypeMesh_gui/include/fontmanager.h
    TriTypeMesh_gui/MeshViewer3D.cpp     TriTypeMesh_gui/include/MeshViewer3D.h
    TriTypeMesh_gui/exportobj.cpp        TriTypeMesh_gui/include/exportobj.h
)

target_link_libraries(TriTypeMesh_gui PRIVATE TriTypeMesh ${QT_LIBS} ${OPENGL_gl_LIBRARY})
target_include_directories(TriTypeMesh_gui PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/TriTypeMesh_gui/include
)
