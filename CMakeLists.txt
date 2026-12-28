cmake_minimum_required(VERSION 3.22)
project(vr_sbs C CXX)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# correção do erro 'malloc' / 'free' no fmt
add_compile_options("SHELL:-include stdlib.h")

include(FetchContent)
FetchContent_Declare(preloader
    GIT_REPOSITORY https://github.com/LiteLDev/preloader-android.git
    GIT_TAG main)
FetchContent_MakeAvailable(preloader)

add_library(vr_sbs SHARED main.cpp)
target_link_libraries(vr_sbs PRIVATE preloader EGL GLESv3 dl)
