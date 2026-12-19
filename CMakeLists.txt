cmake_minimum_required(VERSION 3.14)
project(ShatteredReaches3D C)

set(CMAKE_C_STANDARD 99)

add_executable(${PROJECT_NAME}
    src/main.c
    src/world.c
    src/gfx3d.c
)

target_link_libraries(${PROJECT_NAME} PRIVATE
    pspgu
    pspgum
    pspdisplay
    pspge
    pspctrl
    pspkernel
    m
)

if(PSP)
    create_pbp_file(
        TARGET ${PROJECT_NAME}
        ICON_PATH NULL
        BACKGROUND_PATH NULL
        PREVIEW_PATH NULL
        TITLE "Shattered Reaches 3D"
        VERSION 02.00
    )
endif()
