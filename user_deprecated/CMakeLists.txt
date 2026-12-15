cmake_minimum_required(VERSION 3.5)
project("kpatch")

option(KP_BUILD_ANDROID_USERSPACE "Build Android init and SU-manager integration" OFF)

# Prefer the userspace UAPI compatibility types over the kernel's
# freestanding internal ktypes.h. Android NDK headers already define libc
# types such as uid_t; including kernel-internal typedefs causes conflicts.
include_directories(BEFORE "${CMAKE_CURRENT_SOURCE_DIR}/uapi")
include_directories(${CMAKE_CURRENT_BINARY_DIR})

set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -std=c++11")
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -std=c11")

if(KP_BUILD_ANDROID_USERSPACE)
    add_compile_definitions(ANDROID)
    # Android bionic does not provide glibc's <error.h>; the legacy CLI uses
    # only error(), so provide a small compatible implementation for NDK builds.
    include_directories("${CMAKE_CURRENT_SOURCE_DIR}/android/compat")
endif()

set(SRCS 
    kpatch.c
    kpm.c
    su.c
)

if(KP_BUILD_ANDROID_USERSPACE)
    file(GLOB ANDROID_SRCS "android/*.c")
    list(APPEND SRCS ${ANDROID_SRCS})
endif()


add_library(kp STATIC ${SRCS})

add_executable(kpatch ${SRCS} main.c)

if(ANDROID)
add_library(
    apjni 
    SHARED
    android/apjni.cpp
)
find_library(lib-log log)
target_link_libraries(apjni ${lib-log})
endif()