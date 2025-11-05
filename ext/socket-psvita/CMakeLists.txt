cmake_minimum_required(VERSION 3.5)

project(socket_psvita)

# Source files
set(socket_psvita_sources
    src/socket_psvita.c
    src/socket_psvita_vtap.c
)

# Include directories
set(socket_psvita_includes
    include
)

# Create object library for socket_psvita
add_library(socket_psvita_obj OBJECT ${socket_psvita_sources})

# Set includes for this library
target_include_directories(socket_psvita_obj PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

# Set compile flags
if(DEFINED ZT_FLAGS)
    set_target_properties(socket_psvita_obj PROPERTIES COMPILE_FLAGS "${ZT_FLAGS}")
endif()

message(STATUS "socket_psvita: Configured")
