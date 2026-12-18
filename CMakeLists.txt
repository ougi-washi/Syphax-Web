cmake_minimum_required(VERSION 3.22)

project(syphax_web VERSION 0.1.0 LANGUAGES C)

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

set(SYPHAX_WEB_INCLUDE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/include")
set(SYPHAX_WEB_SRC_DIR "${CMAKE_CURRENT_SOURCE_DIR}/src")

option(SYPHAX_WEB_BUILD_EXAMPLES "Build syphax-web examples" OFF)
option(SYPHAX_WEB_ENABLE_WARNINGS "Enable compiler warnings" ON)
option(SYPHAX_WEB_ENABLE_TLS "Enable OpenSSL-backed TLS support" OFF)
option(SYPHAX_WEB_ENABLE_CRYPTO "Enable OpenSSL-backed encrypted token support" OFF)
option(SYPHAX_WEB_ENABLE_SQLITE "Enable SQLite database support" OFF)
option(SYPHAX_WEB_ENABLE_POSTGRES "Enable PostgreSQL database support" OFF)

set(SYPHAX_WEB_RUNTIME_OUTPUT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/bin")

function(syphax_web_set_runtime_output target)
    set_target_properties(${target} PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${SYPHAX_WEB_RUNTIME_OUTPUT_DIR}"
    )

    foreach(config Debug Release RelWithDebInfo MinSizeRel)
        string(TOUPPER "${config}" config_upper)
        set_target_properties(${target} PROPERTIES
            "RUNTIME_OUTPUT_DIRECTORY_${config_upper}" "${SYPHAX_WEB_RUNTIME_OUTPUT_DIR}"
        )
    endforeach()
endfunction()

function(syphax_web_enable_target_warnings target)
    if(NOT SYPHAX_WEB_ENABLE_WARNINGS)
        return()
    endif()

    if(MSVC)
        target_compile_options(${target} PRIVATE /W4)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Wshadow)
    endif()
endfunction()

set(SYPHAX_WEB_SOURCES
    ${SYPHAX_WEB_SRC_DIR}/base/json.c
    ${SYPHAX_WEB_SRC_DIR}/base/memory.c
    ${SYPHAX_WEB_SRC_DIR}/base/string.c
    ${SYPHAX_WEB_SRC_DIR}/translator.c
)
set(SYPHAX_WEB_PUBLIC_HEADERS
    ${SYPHAX_WEB_INCLUDE_DIR}/export.h
    ${SYPHAX_WEB_INCLUDE_DIR}/translator.h
    ${SYPHAX_WEB_INCLUDE_DIR}/client.h
)

if(EMSCRIPTEN)
    list(APPEND SYPHAX_WEB_SOURCES
        ${SYPHAX_WEB_SRC_DIR}/client.c
        ${SYPHAX_WEB_SRC_DIR}/rows.c
        ${SYPHAX_WEB_SRC_DIR}/calendar.c
    )
    set(SYPHAX_WEB_BASE_HEADERS
        ${SYPHAX_WEB_INCLUDE_DIR}/base/json.h
        ${SYPHAX_WEB_INCLUDE_DIR}/base/types.h
    )
    set(SYPHAX_WEB_PRIVATE_HEADERS "")
    set(bridge "${SYPHAX_WEB_SRC_DIR}/browser.js")
    set(bridge_dir "${CMAKE_INSTALL_DATADIR}/syphax_web")
    add_library(syphax_web STATIC ${SYPHAX_WEB_SOURCES} ${SYPHAX_WEB_PUBLIC_HEADERS} ${SYPHAX_WEB_BASE_HEADERS})
    target_link_options(syphax_web INTERFACE
        "SHELL:--js-library \"$<BUILD_INTERFACE:${bridge}>$<INSTALL_INTERFACE:$<INSTALL_PREFIX>/${bridge_dir}/browser.js>\""
        -sALLOW_MEMORY_GROWTH=1 -sEXIT_RUNTIME=0)
    set_property(TARGET syphax_web APPEND PROPERTY INTERFACE_LINK_DEPENDS
        "$<BUILD_INTERFACE:${bridge}>" "$<INSTALL_INTERFACE:$<INSTALL_PREFIX>/${bridge_dir}/browser.js>")
    install(FILES ${bridge} DESTINATION ${bridge_dir})
else()
    list(APPEND SYPHAX_WEB_PUBLIC_HEADERS
        ${SYPHAX_WEB_INCLUDE_DIR}/utility.h
        ${SYPHAX_WEB_INCLUDE_DIR}/db.h
        ${SYPHAX_WEB_INCLUDE_DIR}/server.h
    )

    set(SYPHAX_WEB_PRIVATE_HEADERS
        ${SYPHAX_WEB_SRC_DIR}/backend.h
        ${SYPHAX_WEB_SRC_DIR}/db_internal.h
        ${SYPHAX_WEB_SRC_DIR}/internal.h
    )

    set(SYPHAX_WEB_BASE_HEADERS
        ${SYPHAX_WEB_INCLUDE_DIR}/base/array.h
        ${SYPHAX_WEB_INCLUDE_DIR}/base/json.h
        ${SYPHAX_WEB_INCLUDE_DIR}/base/memory.h
        ${SYPHAX_WEB_INCLUDE_DIR}/base/string.h
        ${SYPHAX_WEB_INCLUDE_DIR}/base/thread.h
        ${SYPHAX_WEB_INCLUDE_DIR}/base/types.h
    )

    set(SYPHAX_WEB_TRANSLATIONS_FILE
        ${CMAKE_CURRENT_SOURCE_DIR}/resources/translations.json
    )

    find_package(Threads REQUIRED)
    list(APPEND SYPHAX_WEB_SOURCES
        ${SYPHAX_WEB_SRC_DIR}/base/array.c
        ${SYPHAX_WEB_SRC_DIR}/base/thread.c
        ${SYPHAX_WEB_SRC_DIR}/utility.c
        ${SYPHAX_WEB_SRC_DIR}/db.c
        ${SYPHAX_WEB_SRC_DIR}/db_sqlite.c
        ${SYPHAX_WEB_SRC_DIR}/db_postgres.c
        ${SYPHAX_WEB_SRC_DIR}/server.c
    )

    if(WIN32)
        list(APPEND SYPHAX_WEB_SOURCES ${SYPHAX_WEB_SRC_DIR}/backend_wsapoll.c)
    else()
        list(APPEND SYPHAX_WEB_SOURCES ${SYPHAX_WEB_SRC_DIR}/backend_epoll.c)
    endif()

    add_library(syphax_web ${SYPHAX_WEB_SOURCES} ${SYPHAX_WEB_PUBLIC_HEADERS} ${SYPHAX_WEB_BASE_HEADERS} ${SYPHAX_WEB_PRIVATE_HEADERS})
endif()
add_library(syphax_web::syphax_web ALIAS syphax_web)

target_compile_features(syphax_web PUBLIC c_std_11)

target_include_directories(syphax_web
    PUBLIC
        $<BUILD_INTERFACE:${SYPHAX_WEB_INCLUDE_DIR}>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
    PRIVATE
        ${SYPHAX_WEB_SRC_DIR}
)

target_compile_definitions(syphax_web PRIVATE SYPHAX_WEB_BUILDING_LIBRARY)

if(BUILD_SHARED_LIBS)
    target_compile_definitions(syphax_web PUBLIC SYPHAX_WEB_SHARED_BUILD)
endif()

if(NOT EMSCRIPTEN)
    if(WIN32)
        target_link_libraries(syphax_web PUBLIC ws2_32 bcrypt)
    else()
        target_link_libraries(syphax_web PUBLIC Threads::Threads)
        if(UNIX)
            target_link_libraries(syphax_web PUBLIC m)
        endif()
    endif()

    if(SYPHAX_WEB_ENABLE_TLS)
        set(SYPHAX_WEB_ENABLE_CRYPTO ON)
    endif()

    if(SYPHAX_WEB_ENABLE_CRYPTO)
        find_package(OpenSSL REQUIRED)
        target_link_libraries(syphax_web PUBLIC OpenSSL::Crypto)
        target_compile_definitions(syphax_web PUBLIC SYPHAX_WEB_HAS_CRYPTO)
    endif()

    if(SYPHAX_WEB_ENABLE_TLS)
        target_link_libraries(syphax_web PUBLIC OpenSSL::SSL)
        target_compile_definitions(syphax_web PUBLIC SYPHAX_WEB_HAS_TLS)
    endif()

    if(SYPHAX_WEB_ENABLE_SQLITE)
        find_package(SQLite3 REQUIRED)
        if(TARGET SQLite3::SQLite3)
            target_link_libraries(syphax_web PUBLIC SQLite3::SQLite3)
        else()
            target_link_libraries(syphax_web PUBLIC SQLite::SQLite3)
        endif()
        target_compile_definitions(syphax_web PUBLIC SYPHAX_WEB_HAS_SQLITE)
    endif()

    if(SYPHAX_WEB_ENABLE_POSTGRES)
        find_package(PostgreSQL REQUIRED)
        target_link_libraries(syphax_web PUBLIC PostgreSQL::PostgreSQL)
        target_compile_definitions(syphax_web PUBLIC SYPHAX_WEB_HAS_POSTGRES)
    endif()
endif()

syphax_web_enable_target_warnings(syphax_web)

set_target_properties(syphax_web PROPERTIES
    OUTPUT_NAME syphax_web
    VERSION ${PROJECT_VERSION}
    SOVERSION ${PROJECT_VERSION_MAJOR}
    C_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN YES
)

source_group(TREE "${SYPHAX_WEB_INCLUDE_DIR}" PREFIX "include" FILES ${SYPHAX_WEB_PUBLIC_HEADERS} ${SYPHAX_WEB_BASE_HEADERS})
source_group(TREE "${SYPHAX_WEB_SRC_DIR}" PREFIX "src" FILES ${SYPHAX_WEB_PRIVATE_HEADERS} ${SYPHAX_WEB_SOURCES})

function(syphax_web_add_example name)
    set(source "${CMAKE_CURRENT_SOURCE_DIR}/examples/${name}")
    set(public "${SYPHAX_WEB_RUNTIME_OUTPUT_DIR}/public/${name}")
    set(target example_${name})

    foreach(asset IN LISTS ARGN)
        get_filename_component(filename "${asset}" NAME)
        configure_file("${source}/${asset}" "${public}/${filename}" COPYONLY)
    endforeach()

    if(EMSCRIPTEN)
        add_executable(${target} "${source}/client.c")
        set_target_properties(${target} PROPERTIES OUTPUT_NAME client RUNTIME_OUTPUT_DIRECTORY "${public}")
    else()
        configure_file(examples/shared/style.css "${public}/style.css" COPYONLY)
        add_executable(${target} "${source}/server.c")
        target_compile_definitions(${target} PRIVATE
            SYPHAX_WEB_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
            EXAMPLE_ROOT="${public}")
        set_target_properties(${target} PROPERTIES OUTPUT_NAME ${name})
        syphax_web_set_runtime_output(${target})
    endif()
    target_link_libraries(${target} PRIVATE syphax_web::syphax_web)
    target_include_directories(${target} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/examples")
    syphax_web_enable_target_warnings(${target})
endfunction()

if(SYPHAX_WEB_BUILD_EXAMPLES)
    if(NOT EMSCRIPTEN)
        syphax_web_add_example(01_http index.html)
    endif()
    syphax_web_add_example(02_https index.html)
    syphax_web_add_example(03_static_site index.html report.html ../../resources/translations.json)
    syphax_web_add_example(04_live_queue index.html ../../resources/translations.json)
    syphax_web_add_example(05_folder_app index.html tasks.html app.css)
    syphax_web_add_example(06_session_login login.html dashboard.html)
    if(EMSCRIPTEN OR SYPHAX_WEB_ENABLE_SQLITE OR SYPHAX_WEB_ENABLE_POSTGRES)
        syphax_web_add_example(07_database index.html)
    endif()
    if(EMSCRIPTEN)
        syphax_web_add_example(08_client index.html)
    endif()
endif()

install(TARGETS syphax_web
    EXPORT syphax_webTargets
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

install(FILES ${SYPHAX_WEB_PUBLIC_HEADERS} DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(FILES ${SYPHAX_WEB_BASE_HEADERS} DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/base)
if(NOT EMSCRIPTEN)
    install(FILES ${SYPHAX_WEB_TRANSLATIONS_FILE}
        DESTINATION ${CMAKE_INSTALL_DATADIR}/syphax_web
    )
endif()

configure_package_config_file(
    cmake/syphax_webConfig.cmake.in
    ${CMAKE_CURRENT_BINARY_DIR}/syphax_webConfig.cmake
    INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/syphax_web
)

write_basic_package_version_file(
    ${CMAKE_CURRENT_BINARY_DIR}/syphax_webConfigVersion.cmake
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion
)

install(EXPORT syphax_webTargets
    FILE syphax_webTargets.cmake
    NAMESPACE syphax_web::
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/syphax_web
)

install(FILES
    ${CMAKE_CURRENT_BINARY_DIR}/syphax_webConfig.cmake
    ${CMAKE_CURRENT_BINARY_DIR}/syphax_webConfigVersion.cmake
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/syphax_web
)
