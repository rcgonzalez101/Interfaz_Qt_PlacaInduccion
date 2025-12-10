cmake_minimum_required(VERSION 3.21)
project(InterfazQt_PlacaInduccion VERSION 1.0.0 LANGUAGES CXX)

# Configuración de C++
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall -Wextra -Wpedantic")

# Opción para mensajes de depuración
option(VERBOSE "Enable verbose debug output" OFF)

# Qt6 es obligatorio
find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

# POSIX threads requerido para message queues
find_package(Threads REQUIRED)

# Configurar directorio de salida de ejecutables
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_SOURCE_DIR}/bin)

# Definir ejecutable
add_executable(${PROJECT_NAME}
    src/main.cpp
    src/mainwindow.cpp
    src/mainwindow.h
    src/messages.cpp
    src/messages.h
    src/posix_mqueue.cpp
    src/posix_mqueue.h
)

# Incluir directorio src
target_include_directories(${PROJECT_NAME} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)

# Linkear librerías
target_link_libraries(${PROJECT_NAME}
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Threads::Threads
    rt  # Necesario para message queues POSIX
)

# Opciones de compilación
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    target_compile_options(${PROJECT_NAME} PRIVATE -g -O0)
else()
    target_compile_options(${PROJECT_NAME} PRIVATE -O2)
endif()

# Activar VERBOSE si está definido
if(VERBOSE)
    target_compile_definitions(${PROJECT_NAME} PRIVATE VERBOSE)
endif()
