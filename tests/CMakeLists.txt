# Headless unit tests. Links the plugin's shared-code static library so tests
# exercise exactly the code that ships in the plugin formats.
function(saturator_program name)
    add_executable(${name} ${ARGN})
    # The library links the JUCE modules privately: borrow its include paths and definitions
    target_include_directories(${name} PRIVATE
        "${CMAKE_SOURCE_DIR}/source"
        $<TARGET_PROPERTY:AdvancedSaturator,INCLUDE_DIRECTORIES>)
    target_compile_definitions(${name} PRIVATE
        $<TARGET_PROPERTY:AdvancedSaturator,COMPILE_DEFINITIONS>)
    target_link_libraries(${name} PRIVATE AdvancedSaturator
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
endfunction()

# Not tests: a table of what every style does, and the window for the screenshots
saturator_program(AdvancedSaturatorStyleReport StyleReport.cpp)

saturator_program(AdvancedSaturatorTests TestMain.cpp SaturatorTests.cpp EditorTests.cpp ConformanceTests.cpp)
target_link_libraries(AdvancedSaturatorTests PRIVATE pfs_test)
target_compile_definitions(AdvancedSaturatorTests PRIVATE JUCE_UNIT_TESTS=1)
add_test(NAME AdvancedSaturatorTests COMMAND AdvancedSaturatorTests)
saturator_program(AdvancedSaturatorDocShotHost DocShotHost.cpp)
