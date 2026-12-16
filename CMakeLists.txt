cmake_minimum_required(VERSION 3.21)
project(pirate_box VERSION 3.0 LANGUAGES CXX)

include(GNUInstallDirs)
find_package(Qt6 6.2 REQUIRED COMPONENTS Widgets Xml DBus)

qt_standard_project_setup()
qt_add_library(pirate-bluetooth STATIC
    ui/bluetooth-service.h ui/bluetooth-service.cpp
    ui/bluetooth-panel.h ui/bluetooth-panel.cpp)
target_compile_features(pirate-bluetooth PUBLIC cxx_std_17)
target_link_libraries(pirate-bluetooth PUBLIC Qt6::Widgets Qt6::DBus)
qt_add_library(pirate-audio-output STATIC
    ui/audio-output-service.h ui/audio-output-service.cpp
    ui/audio-output-panel.h ui/audio-output-panel.cpp)
target_compile_features(pirate-audio-output PUBLIC cxx_std_17)
target_link_libraries(pirate-audio-output PUBLIC Qt6::Widgets)
qt_add_executable(pirate-box main.cpp ui/app-tile.h ui/navigation.h ui/power-confirmation.h ui/confirmation.h)
set(PIRATE_UI_RESOURCES "${CMAKE_CURRENT_SOURCE_DIR}/resources/pirate-box.qrc")
qt_add_resources(PIRATE_UI_RESOURCE_SOURCES ${PIRATE_UI_RESOURCES})
target_sources(pirate-box PRIVATE ${PIRATE_UI_RESOURCE_SOURCES})
qt_add_executable(pirate-box-setup-kiosk setup-kiosk.cpp)
qt_add_executable(pirate-box-admin admin.cpp)
target_compile_features(pirate-box PRIVATE cxx_std_17)
target_compile_features(pirate-box-setup-kiosk PRIVATE cxx_std_17)
target_compile_features(pirate-box-admin PRIVATE cxx_std_17)
target_compile_definitions(pirate-box PRIVATE
    PIRATE_BOX_ADMIN_HELPER="${CMAKE_INSTALL_FULL_LIBEXECDIR}/pirate-box/pirate-box-admin"
    PIRATE_BOX_DATA_DIR="${CMAKE_INSTALL_FULL_DATADIR}/pirate-box")
target_link_libraries(pirate-box PRIVATE Qt6::Widgets pirate-bluetooth pirate-audio-output)
target_link_libraries(pirate-box-setup-kiosk PRIVATE Qt6::Core Qt6::Xml)
target_link_libraries(pirate-box-admin PRIVATE Qt6::Core)

option(PIRATE_BUILD_UI_TESTS "Build isolated Pirate-Box presentation tests" OFF)
if(PIRATE_BUILD_UI_TESTS)
    enable_testing()
    find_package(Qt6 6.2 REQUIRED COMPONENTS Test)
    qt_add_executable(pirate-ui-tests tests/ui-tests.cpp ui/app-tile.h ui/navigation.h
                      ${PIRATE_UI_RESOURCE_SOURCES})
    target_compile_features(pirate-ui-tests PRIVATE cxx_std_17)
    target_link_libraries(pirate-ui-tests PRIVATE Qt6::Widgets Qt6::Test pirate-bluetooth pirate-audio-output)
    target_include_directories(pirate-ui-tests PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/pirate-box_autogen/include")
    target_compile_definitions(pirate-ui-tests PRIVATE
        PIRATE_BOX_ADMIN_HELPER="${CMAKE_INSTALL_FULL_LIBEXECDIR}/pirate-box/pirate-box-admin"
        PIRATE_BOX_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
        PIRATE_TEST_SCREEN="${CMAKE_CURRENT_SOURCE_DIR}/tests/offscreen.json"
        PIRATE_TEST_DIR="${CMAKE_CURRENT_BINARY_DIR}/test-state")
    add_dependencies(pirate-ui-tests pirate-box_autogen)
    add_test(NAME pirate-ui-tests COMMAND pirate-ui-tests)
    foreach(variant IN ITEMS 100 150 200)
        if(variant EQUAL 100)
            set(test_dpr 1)
        elseif(variant EQUAL 150)
            set(test_dpr 1.5)
        else()
            set(test_dpr 2)
        endif()
        add_test(NAME pirate-ui-4k-${variant} COMMAND pirate-ui-tests)
        set_tests_properties(pirate-ui-4k-${variant} PROPERTIES
            ENVIRONMENT "PIRATE_TEST_VARIANT=4k-${variant};PIRATE_TEST_WIDTH=3840;PIRATE_TEST_HEIGHT=2160;PIRATE_TEST_DPR=${test_dpr}"
            RUN_SERIAL TRUE)
    endforeach()
    find_package(Python3 COMPONENTS Interpreter)
    if(Python3_Interpreter_FOUND)
        # Local historical audit is not exported; translation audit is portable.
        add_test(NAME pirate-ui-i18n
                 COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/check-i18n.py")
    endif()
endif()

configure_file(
    org.piratebox.admin.policy.in
    ${CMAKE_CURRENT_BINARY_DIR}/org.piratebox.admin.policy
    @ONLY)

install(TARGETS pirate-box pirate-box-setup-kiosk RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(TARGETS pirate-box-admin RUNTIME DESTINATION ${CMAKE_INSTALL_LIBEXECDIR}/pirate-box)
install(FILES apps.json DESTINATION ${CMAKE_INSTALL_DATADIR}/pirate-box)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/org.piratebox.admin.policy
    DESTINATION ${CMAKE_INSTALL_DATADIR}/polkit-1/actions)
