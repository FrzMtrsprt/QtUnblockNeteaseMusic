cmake_minimum_required(VERSION 3.22)

project(QtUnblockNeteaseMusic
    VERSION 1.5.3
    DESCRIPTION "A desktop client for UnblockNeteaseMusic, made with Qt."
    HOMEPAGE_URL "https://github.com/FrzMtrsprt/QtUnblockNeteaseMusic"
    LANGUAGES CXX
)
set(PROJECT_AUTHOR "FrzMtrsprt")
configure_file("src/version.h.in" "${CMAKE_CURRENT_BINARY_DIR}/version.h")

set(CMAKE_INCLUDE_CURRENT_DIR ON)

set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets LinguistTools Network)

# SingleApplication
set(QAPPLICATION_CLASS QApplication)
add_subdirectory("third-party/SingleApplication")

add_subdirectory("third-party/QSimpleUpdater")

file(GLOB TS_FILES CONFIGURE_DEPENDS
    "locale/*.ts"
)

file(GLOB APP_SOURCES CONFIGURE_DEPENDS
    "src/*.cpp"
    "src/config/*.cpp"
)
source_group("Source Files" FILES ${APP_SOURCES})

set(PLATFORM_SOURCES
    "src/platform/platform.cpp"
)

if(WIN32)
    list(APPEND PLATFORM_SOURCES "src/platform/windowsplatform.cpp")
endif()
source_group("Source Files" FILES ${PLATFORM_SOURCES})

if(WIN32)
    set(RESOURCES
        "res/QtUnblockNeteaseMusic.rc"
    )
    source_group("Resources" FILES ${RESOURCES})
endif()

qt_add_executable(QtUnblockNeteaseMusic
    MANUAL_FINALIZATION
    ${APP_SOURCES}
    ${PLATFORM_SOURCES}
    ${RESOURCES}
)

qt_add_resources(QtUnblockNeteaseMusic res
    PREFIX "/res"
    BASE "res"
    FILES "res/icon.png"
)

qt_add_resources(QtUnblockNeteaseMusic certs
    PREFIX "/certs"
    BASE "third-party/server"
    FILES "third-party/server/ca.crt"
)

qt_add_translations(QtUnblockNeteaseMusic
    TS_FILES ${TS_FILES}
)

get_filename_component(QT_TRANSLATIONS_DIR "${Qt6Core_DIR}/../../../translations" ABSOLUTE)
if(EXISTS "${QT_TRANSLATIONS_DIR}/qtbase_zh_CN.qm")
    qt_add_resources(QtUnblockNeteaseMusic qt_base_translations
        PREFIX "/i18n"
        BASE "${QT_TRANSLATIONS_DIR}"
        FILES "${QT_TRANSLATIONS_DIR}/qtbase_zh_CN.qm"
    )
endif()

target_link_libraries(QtUnblockNeteaseMusic PRIVATE
    Qt6::Widgets
    Qt6::Network
    SingleApplication::SingleApplication
    QSimpleUpdater
)

if(CMAKE_SYSTEM_NAME STREQUAL "Windows")
    target_link_libraries(QtUnblockNeteaseMusic PRIVATE
        crypt32 shlwapi uxtheme wininet
    )
endif()

set_target_properties(QtUnblockNeteaseMusic PROPERTIES
    MACOSX_BUNDLE TRUE
    WIN32_EXECUTABLE TRUE
)

qt_finalize_executable(QtUnblockNeteaseMusic)
