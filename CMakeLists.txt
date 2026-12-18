cmake_minimum_required(VERSION 3.14)
project(ShatteredReaches C)

set(CMAKE_C_STANDARD 99)

find_package(SDL2 REQUIRED)

add_executable(${PROJECT_NAME}
    src/main.c
    src/world.c
    src/audio.c
    src/models.c
)

target_link_libraries(${PROJECT_NAME} PRIVATE
    SDL2::SDL2
    m
)

if(PSP)
    create_pbp_file(
        TARGET ${PROJECT_NAME}
        ICON_PATH NULL
        BACKGROUND_PATH NULL
        PREVIEW_PATH NULL
        TITLE "The Shattered Reaches"
        VERSION 01.00
    )
endif()
