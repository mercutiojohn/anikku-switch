cmake_minimum_required(VERSION 3.13)

# borealis (UI in stile Switch) viene scaricato da scripts/setup.sh in library/borealis
set(BOREALIS_DIR ${CMAKE_CURRENT_SOURCE_DIR}/library/borealis)
set(BOREALIS_LIBRARY ${BOREALIS_DIR}/library)
if (NOT EXISTS ${BOREALIS_LIBRARY}/CMakeLists.txt)
    message(FATAL_ERROR "borealis mancante: esegui prima scripts/setup.sh")
endif ()

include(${BOREALIS_LIBRARY}/cmake/commonOption.cmake)
include(${BOREALIS_LIBRARY}/cmake/toolchain.cmake)

project(anikku-switch)
# 版本从环境变量 APP_VERSION_STRING 读取（CI 由 git tag 注入），本地构建默认 0.1.0
if (DEFINED ENV{APP_VERSION_STRING} AND NOT "$ENV{APP_VERSION_STRING}" STREQUAL "")
    set(APP_VERSION_STRING "$ENV{APP_VERSION_STRING}")
else ()
    set(APP_VERSION_STRING "0.1.0")
endif ()
string(REPLACE "." ";" _ver_parts "${APP_VERSION_STRING}")
while (list(LENGTH _ver_parts) LESS 3)
    list(APPEND _ver_parts "0")
endwhile ()
list(GET _ver_parts 0 VERSION_MAJOR)
list(GET _ver_parts 1 VERSION_MINOR)
list(GET _ver_parts 2 VERSION_ALTER)
set(PROJECT_AUTHOR "AnikkuNX contributors")
set(PROJECT_ICON ${CMAKE_CURRENT_SOURCE_DIR}/resources/icon/icon.jpg)
set(PROJECT_RESOURCES ${CMAKE_CURRENT_SOURCE_DIR}/resources)

add_subdirectory(${BOREALIS_LIBRARY} borealis)

find_package(Threads REQUIRED)
list(APPEND APP_PLATFORM_LIB ${CMAKE_THREAD_LIBS_INIT})

# ---- libmpv + libcurl
if (PLATFORM_SWITCH)
    find_package(PkgConfig REQUIRED)
    pkg_search_module(MPV REQUIRED mpv)
    pkg_search_module(CURL REQUIRED libcurl)
    list(APPEND APP_PLATFORM_INCLUDE ${MPV_INCLUDE_DIRS} ${CURL_INCLUDE_DIRS})
    list(APPEND APP_PLATFORM_LIB ${MPV_STATIC_LIBRARIES} ${CURL_STATIC_LIBRARIES})
    link_directories(${MPV_LIBRARY_DIRS} ${CURL_LIBRARY_DIRS})
    # copertine WebP (AnimeSaturn & co.)
    pkg_search_module(WEBP libwebp)
    if (WEBP_FOUND)
        list(APPEND APP_PLATFORM_INCLUDE ${WEBP_INCLUDE_DIRS})
        list(APPEND APP_PLATFORM_LIB ${WEBP_STATIC_LIBRARIES})
        list(APPEND APP_PLATFORM_OPTION -DHAVE_WEBP)
    endif ()
else ()
    # build desktop (Linux/macOS/Windows) utile per provare l'interfaccia sul PC
    find_package(PkgConfig REQUIRED)
    pkg_search_module(MPV REQUIRED mpv)
    find_package(CURL REQUIRED)
    list(APPEND APP_PLATFORM_INCLUDE ${MPV_INCLUDE_DIRS})
    list(APPEND APP_PLATFORM_LIB ${MPV_LINK_LIBRARIES} CURL::libcurl)
endif ()

file(GLOB_RECURSE MAIN_SRC ${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp)

# gumbo (parser HTML5 di Google) compilato come C: sostituisce Jsoup delle estensioni
file(GLOB GUMBO_SRC ${CMAKE_CURRENT_SOURCE_DIR}/library/gumbo/*.c)
add_library(gumbo STATIC ${GUMBO_SRC})
set_target_properties(gumbo PROPERTIES C_STANDARD 99 C_EXTENSIONS ON)
target_include_directories(gumbo PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/library/gumbo)
target_compile_options(gumbo PRIVATE -w)
if (PLATFORM_SWITCH)
    list(APPEND MAIN_SRC ${BOREALIS_LIBRARY}/lib/platforms/switch/switch_wrapper.c)
endif ()

program_target(${PROJECT_NAME} "${MAIN_SRC}")
set_target_properties(${PROJECT_NAME} PROPERTIES CXX_STANDARD 17)
target_include_directories(${PROJECT_NAME} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src ${APP_PLATFORM_INCLUDE})
target_compile_options(${PROJECT_NAME} PRIVATE -ffunction-sections -fdata-sections ${APP_PLATFORM_OPTION})
# versione mostrata nelle Impostazioni e repository da cui scaricare gli aggiornamenti
set(UPDATE_REPO "mercutiojohn/anikku-switch" CACHE STRING "Repository GitHub delle release")
target_compile_definitions(${PROJECT_NAME} PRIVATE
    APP_VERSION="${VERSION_MAJOR}.${VERSION_MINOR}.${VERSION_ALTER}" UPDATE_REPO="${UPDATE_REPO}")
# POC-LOCAL: Ryujinx non implementa il servizio audctl e aborta alla richiesta. Attiva solo per le
# build di verifica in emulatore; la build distribuita (opzione OFF) usa il volume di sistema.
option(POC_NO_AUDCTL "Disabilita audctl (verifica in Ryujinx)" OFF)
if (POC_NO_AUDCTL)
    target_compile_definitions(${PROJECT_NAME} PRIVATE POC_NO_AUDCTL)
endif ()
option(POC_NO_LBL "Disabilita la luminosita' di sistema (verifica in Ryujinx)" OFF)
if (POC_NO_LBL)
    target_compile_definitions(${PROJECT_NAME} PRIVATE POC_NO_LBL)
endif ()
# POC-LOCAL: Ryujinx non ha i font di sistema della console, si usa il CJK incluso in romfs
option(POC_ROMFS_FONT "Usa il font CJK da romfs per i sottotitoli (verifica in Ryujinx)" OFF)
if (POC_ROMFS_FONT)
    target_compile_definitions(${PROJECT_NAME} PRIVATE POC_ROMFS_FONT)
endif ()
# POC-LOCAL: cattura schermo dal lato app (glReadPixels -> file su SD) per le prove visive,
# cosi' non serve il permesso di cattura schermo del sistema host
option(POC_SCREENSHOT "Cattura schermo nelle build di verifica" OFF)
if (POC_SCREENSHOT)
    target_compile_definitions(${PROJECT_NAME} PRIVATE POC_SCREENSHOT)
endif ()
target_link_libraries(${PROJECT_NAME} PRIVATE borealis gumbo ${APP_PLATFORM_LIB})
target_link_options(${PROJECT_NAME} PRIVATE ${APP_PLATFORM_LINK_OPTION})

if (PLATFORM_SWITCH)
    # sulla Switch si usa il font di sistema; la build POC per Ryujinx invece lo tiene in romfs
    # (scripts/poc/switch_font.cpp lo carica da li')
    if (POC_ROMFS_FONT)
        set(POC_FONT_CMD "")
    else ()
        set(POC_FONT_CMD COMMAND ${CMAKE_COMMAND} -E remove -f ${CMAKE_BINARY_DIR}/resources/font/switch_font.ttf)
    endif ()
    add_custom_target(${PROJECT_NAME}.nro ALL
        DEPENDS ${PROJECT_NAME}
        COMMAND ${NX_NACPTOOL_EXE} --create "Anikku Switch" "${PROJECT_AUTHOR}"
            "${VERSION_MAJOR}.${VERSION_MINOR}.${VERSION_ALTER}" ${PROJECT_NAME}.nacp
        COMMAND ${CMAKE_COMMAND} -E copy_directory ${PROJECT_RESOURCES} ${CMAKE_BINARY_DIR}/resources
        ${POC_FONT_CMD}
        COMMAND ${NX_ELF2NRO_EXE} ${PROJECT_NAME}.elf ${PROJECT_NAME}.nro --icon=${PROJECT_ICON}
            --nacp=${PROJECT_NAME}.nacp --romfsdir=${CMAKE_BINARY_DIR}/resources
    )
else ()
    add_custom_target(${PROJECT_NAME}.data ALL
        COMMAND ${CMAKE_COMMAND} -E copy_directory ${PROJECT_RESOURCES} ${CMAKE_CURRENT_BINARY_DIR}/resources)
    add_dependencies(${PROJECT_NAME} ${PROJECT_NAME}.data)
endif ()
