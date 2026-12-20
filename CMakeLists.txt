cmake_minimum_required(VERSION 3.29)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if (APPLE)
    if ("${CMAKE_SYSTEM_NAME}" STREQUAL "iOS" OR IOS)
        set(CMAKE_OSX_ARCHITECTURES "arm64")
    else()
        set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64")
    endif()
endif()
set(CMAKE_CXX_VISIBILITY_PRESET hidden)

project(Afterdav VERSION 6.1.2)

file(GLOB_RECURSE SOURCES CONFIGURE_DEPENDS src/*.cpp)

add_library(${PROJECT_NAME} SHARED ${SOURCES})

target_include_directories(${PROJECT_NAME} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)

set_target_properties(${PROJECT_NAME} PROPERTIES CXX_SCAN_FOR_MODULES OFF)

if (CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
    target_compile_options(${PROJECT_NAME} PRIVATE /bigobj /Gy /utf-8 /O2 /Oi /Gw /GF /Zc:inline)
elseif (CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    target_compile_options(${PROJECT_NAME} PRIVATE -O3 -fno-math-errno -fno-stack-protector -fomit-frame-pointer -fvisibility-inlines-hidden -ffunction-sections -fdata-sections)
    if (ANDROID)
        target_compile_options(${PROJECT_NAME} PRIVATE -fno-plt)
    endif()
endif()

if (NOT DEFINED ENV{GEODE_SDK})
    message(FATAL_ERROR "Unable to find Geode SDK! Please define GEODE_SDK environment variable to point to Geode")
else()
    message(STATUS "Found Geode: $ENV{GEODE_SDK}")
endif()

add_subdirectory($ENV{GEODE_SDK} ${CMAKE_CURRENT_BINARY_DIR}/geode)

setup_geode_mod(${PROJECT_NAME})

if (ANDROID)
    target_link_libraries(${PROJECT_NAME} EGL)
    target_link_options(${PROJECT_NAME} PRIVATE -Wl,--gc-sections -Wl,--icf=safe -Wl,-O2)
elseif (APPLE)
    target_link_options(${PROJECT_NAME} PRIVATE -Wl,-dead_strip)
endif()

if (WIN32)
    target_link_libraries(${PROJECT_NAME} winmm opengl32)
endif()

if (APPLE AND NOT IOS AND NOT "${CMAKE_SYSTEM_NAME}" STREQUAL "iOS")
    target_link_libraries(${PROJECT_NAME} "-framework OpenGL")
endif()

if (GEODE_VERSION VERSION_LESS 6.0.0)
    message(STATUS "Afterdav: building against the legacy Geode ${GEODE_VERSION} api")
    target_compile_definitions(${PROJECT_NAME} PRIVATE AFTERDAV_LEGACY_GEODE=1)

    if (TARGET GeodeBindings)
        if (CMAKE_CXX_COMPILER_ID MATCHES "Clang")
            target_compile_options(GeodeBindings PRIVATE
                "SHELL:-Xclang -include -Xclang fmod.hpp")
        else()
            target_compile_options(GeodeBindings PRIVATE "/FI\"fmod.hpp\"")
        endif()
    endif()
endif()

if ("${CMAKE_SYSTEM_NAME}" STREQUAL "iOS" OR IOS)
    add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
        COMMAND codesign --force --sign - "$<TARGET_FILE:${PROJECT_NAME}>"
        VERBATIM
    )
endif()
option(AFTERDAV_PURGE_UNZIPPED "Clear Geode's extracted-mod cache after each build" ON)

if (AFTERDAV_PURGE_UNZIPPED AND WIN32)
    set(AFTERDAV_PURGE_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/tools/purge-unzipped.ps1")
    if (EXISTS "${AFTERDAV_PURGE_SCRIPT}")
        add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
            COMMAND powershell -NoProfile -ExecutionPolicy Bypass
                    -File "${AFTERDAV_PURGE_SCRIPT}"
            COMMENT "Clearing Geode extracted-mod cache (after.dav)"
            VERBATIM
        )
    endif()
endif()
