cmake_minimum_required(VERSION 3.24)
project(HasuDesktop VERSION 0.1.0 LANGUAGES CXX)
include(cmake/VERSION.cmake)
include(CTest)
include(FetchContent)
include(GNUInstallDirs)
find_package(Qt6 6.8.2 EXACT REQUIRED COMPONENTS Quick QuickControls2)
qt_standard_project_setup(REQUIRES 6.8)
set(HASU_KERNEL_SOURCE "" CACHE PATH "Local Hasu Kernel checkout")
set(HASU_MOTION_SOURCE "" CACHE PATH "Local Hasu Motion checkout")
include(cmake/Dependencies.cmake)
function(hasu_dependency name local url revision)
    if(local)
        add_subdirectory("${local}" "${CMAKE_BINARY_DIR}/dependencies/${name}")
    else()
        FetchContent_Declare(${name} GIT_REPOSITORY "${url}" GIT_TAG "${revision}")
        FetchContent_MakeAvailable(${name})
    endif()
endfunction()
hasu_dependency(kernel "${HASU_KERNEL_SOURCE}" https://github.com/devinty/hasu-kernel.git "${HASU_KERNEL_REVISION}")
hasu_dependency(motion "${HASU_MOTION_SOURCE}" https://github.com/devinty/hasu-motion.git "${HASU_MOTION_REVISION}")

add_library(study_adapter STATIC
    src/app.cpp
    src/app_settings.cpp
    src/due_reviews.cpp
    src/learning_breakdown.cpp
    src/analytics.cpp
    src/exam.cpp
    src/history.cpp
    src/kernel_client.cpp
    src/kernel_worker.cpp
    src/presentation.cpp
    src/question_bank.cpp
    src/study_collections.cpp
    src/study_sets.cpp
    src/transfer.cpp
    src/workspace.cpp)
target_include_directories(study_adapter PUBLIC src)
target_link_libraries(study_adapter PUBLIC Qt6::Core Qt6::Gui Qt6::Qml Hasu::Kernel)
target_compile_definitions(study_adapter PRIVATE "HASU_DESKTOP_VERSION=\"${HASU_RELEASE}\"")

file(GLOB_RECURSE HASU_QML CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/qml/*.qml"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/qml/*.js")

qt_add_executable(hasu-desktop src/main.cpp)
set_target_properties(hasu-desktop PROPERTIES QT_QML_MODULE_NO_IMPORT_SCAN TRUE)
qt_add_resources(hasu-desktop desktop PREFIX "/" BASE src FILES ${HASU_QML})
target_link_libraries(hasu-desktop PRIVATE study_adapter Hasu::Motion Qt6::Quick Qt6::QuickControls2 update_service)

add_library(update_service STATIC
    src/update_service.cpp)
target_include_directories(update_service PUBLIC src)
target_link_libraries(update_service PRIVATE Qt6::Core Qt6::Network)

install(TARGETS hasu-desktop RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES README.md LICENSE DESTINATION ${CMAKE_INSTALL_DOCDIR})

if(BUILD_TESTING)
    set(HASU_FANCY_REFERENCE "" CACHE PATH "Optional read-only fancy.ai parity oracle")
    if(HASU_FANCY_REFERENCE)
        add_executable(fancy_parity tests/parity.cpp)
        target_link_libraries(fancy_parity PRIVATE Hasu::Kernel Qt6::Qml)
        add_test(NAME fancy_parity COMMAND fancy_parity "${HASU_FANCY_REFERENCE}")
    endif()
    find_package(SQLite3 3.46.1 EXACT REQUIRED)
    find_package(Qt6 6.8.2 EXACT REQUIRED COMPONENTS Test)
    qt_add_executable(desktop_integration tests/integration.cpp)
    set_target_properties(desktop_integration PROPERTIES QT_QML_MODULE_NO_IMPORT_SCAN TRUE)
    qt_add_resources(desktop_integration desktop_test PREFIX "/" BASE src FILES ${HASU_QML})
    target_link_libraries(desktop_integration PRIVATE study_adapter update_service Hasu::Motion Qt6::Quick Qt::QuickControls2 Qt::Test SQLite::SQLite3)

    qt_add_executable(desktop_units tests/units.cpp)
    set_target_properties(desktop_units PROPERTIES QT_QML_MODULE_NO_IMPORT_SCAN TRUE)
    target_link_libraries(desktop_units PRIVATE study_adapter update_service Qt::Test)

    qt_add_executable(desktop_screenshots tests/screenshots.cpp)
    set_target_properties(desktop_screenshots PROPERTIES QT_QML_MODULE_NO_IMPORT_SCAN TRUE)
    qt_add_resources(desktop_screenshots desktop_shots PREFIX "/" BASE src FILES ${HASU_QML})
    target_link_libraries(desktop_screenshots PRIVATE study_adapter update_service Hasu::Motion Qt6::Quick Qt::QuickControls2 Qt::Test)

    add_test(NAME desktop_integration COMMAND desktop_integration)
    add_test(NAME desktop_units COMMAND desktop_units)
    add_test(NAME desktop_screenshots COMMAND desktop_screenshots)
    add_test(NAME desktop_empty_state COMMAND hasu-desktop --smoke)
    set_tests_properties(desktop_empty_state PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software" TIMEOUT 30)
    set_tests_properties(desktop_integration PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software" TIMEOUT 120)
    set_tests_properties(desktop_screenshots PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;HASU_SCREENSHOT_DIR=${CMAKE_BINARY_DIR}/screenshots" TIMEOUT 60)
endif()