cmake_minimum_required(VERSION 3.21)
project(JasonStathamQuotes VERSION 1.1 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
find_package(Qt6 6.5 REQUIRED COMPONENTS Widgets Sql Network)
qt_standard_project_setup()
add_library(quotes_core STATIC
    mainwindow.cpp mainwindow.h quotelabel.h
    quote_delegate.cpp quote_delegate.h quote_store.cpp quote_store.h
    quote_loader.cpp quote_loader.h quote_formats.cpp quote_formats.h
    quote_downloader.cpp quote_downloader.h)
target_sources(quotes_core PRIVATE udp_dialog.cpp udp_dialog.h
    network/udpchat.cpp network/udpchat.h network/protocol.cpp network/protocol.h)
target_include_directories(quotes_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(quotes_core PUBLIC Qt6::Widgets Qt6::Sql Qt6::Network)
if(MSVC)
    target_compile_options(quotes_core PUBLIC /utf-8)
endif()
qt_add_executable(JasonStathamQuotes main.cpp)
target_link_libraries(JasonStathamQuotes PRIVATE quotes_core)
set_target_properties(JasonStathamQuotes PROPERTIES WIN32_EXECUTABLE TRUE
    INSTALL_RPATH "$ORIGIN/../lib")
if(WIN32)
    get_target_property(qmake_path Qt6::qmake IMPORTED_LOCATION)
    get_filename_component(qt_bin "${qmake_path}" DIRECTORY)
    set_target_properties(JasonStathamQuotes PROPERTIES
        VS_DEBUGGER_ENVIRONMENT "PATH=${qt_bin};$ENV{PATH}")
    # Собранный EXE запускается также непосредственно из каталога Visual Studio.
    add_custom_command(TARGET JasonStathamQuotes POST_BUILD
        COMMAND "${qt_bin}/windeployqt.exe" --no-translations --no-compiler-runtime
            "$<TARGET_FILE:JasonStathamQuotes>" VERBATIM)
endif()
include(GNUInstallDirs)
install(TARGETS JasonStathamQuotes RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
qt_generate_deploy_script(TARGET JasonStathamQuotes OUTPUT_SCRIPT deploy_script
    CONTENT "qt_deploy_runtime_dependencies(EXECUTABLE \"$<TARGET_FILE:JasonStathamQuotes>\" GENERATE_QT_CONF)")
install(SCRIPT ${deploy_script})
install(DIRECTORY packaging/licenses DESTINATION .)
install(FILES packaging/THIRD-PARTY-NOTICES.md DESTINATION .)
if(UNIX AND NOT APPLE)
    install(PROGRAMS packaging/run.sh DESTINATION .)
    install(FILES docs/linux-runtime.md DESTINATION . RENAME README.md)
endif()
if(MSVC AND DEFINED ENV{VCToolsRedistDir})
    file(TO_CMAKE_PATH "$ENV{VCToolsRedistDir}" redist_root)
    file(GLOB runtime_dirs "${redist_root}/x64/Microsoft.VC*.CRT")
    foreach(runtime_dir IN LISTS runtime_dirs)
        install(DIRECTORY "${runtime_dir}/" DESTINATION bin FILES_MATCHING PATTERN "*.dll")
    endforeach()
endif()
include(CTest)
if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    qt_add_executable(quotes_tests tests/quotes_tests.cpp)
    target_link_libraries(quotes_tests PRIVATE quotes_core Qt6::Test)
    if(WIN32)
        add_custom_command(TARGET quotes_tests POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "$<TARGET_FILE:Qt6::Test>" "$<TARGET_FILE_DIR:quotes_tests>" VERBATIM)
    endif()
    add_test(NAME quotes_tests COMMAND quotes_tests)
    set_tests_properties(quotes_tests PROPERTIES TIMEOUT 90)
    qt_add_executable(capture_app tests/capture_app.cpp)
    target_link_libraries(capture_app PRIVATE quotes_core)
endif()
