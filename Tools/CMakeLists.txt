juce_add_console_app(am_analyze PRODUCT_NAME "am_analyze")
target_sources(am_analyze PRIVATE AnalyzeMain.cpp)
am_use_shared(am_analyze FALSE)
target_link_libraries(am_analyze PRIVATE juce::juce_audio_formats juce::juce_dsp juce::juce_gui_basics)

if(AM_BUILD_MIX_APP)
    # am_separate: runs the AI stem separation from the command line (CI smoke test)
    juce_add_console_app(am_separate PRODUCT_NAME "am_separate")
    target_sources(am_separate PRIVATE SeparateMain.cpp ${CMAKE_SOURCE_DIR}/Source/MixApp/StemSeparator.cpp)
    target_include_directories(am_separate PRIVATE ${CMAKE_SOURCE_DIR}/Source/MixApp)
    am_use_shared(am_separate FALSE)
    target_link_libraries(am_separate PRIVATE am_demucs juce::juce_audio_formats juce::juce_dsp juce::juce_gui_basics)

endif()

if(AM_BUILD_MASTER)
    # am_snapshot: renders the UIs to PNG files without opening windows
    juce_add_console_app(am_snapshot PRODUCT_NAME "am_snapshot")
    set(_master ${CMAKE_SOURCE_DIR}/Source/MasterPlugin)
    target_sources(am_snapshot PRIVATE SnapshotMain.cpp
        ${_master}/MasterProcessor.cpp ${_master}/MasterEditor.cpp)
    target_include_directories(am_snapshot PRIVATE ${_master})
    if(AM_BUILD_MIX_APP)
        target_sources(am_snapshot PRIVATE ${AM_MIX_CORE_SOURCES})
        target_include_directories(am_snapshot PRIVATE ${CMAKE_SOURCE_DIR}/Source/MixApp)
        target_compile_definitions(am_snapshot PRIVATE AM_SNAPSHOT_MIX=1)
        target_link_libraries(am_snapshot PRIVATE am_demucs)
    endif()
    am_use_shared(am_snapshot TRUE)
    target_compile_definitions(am_snapshot PRIVATE JucePlugin_Name="Alpha Monster Master")
    target_link_libraries(am_snapshot PRIVATE juce::juce_audio_utils juce::juce_dsp juce::juce_gui_extra)

    # am_master_tests: the plug-in must recover from NaN / Inf instead of staying silent
    juce_add_console_app(am_master_tests PRODUCT_NAME "am_master_tests")
    target_sources(am_master_tests PRIVATE MasterSafetyTest.cpp
        ${_master}/MasterProcessor.cpp ${_master}/MasterEditor.cpp)
    target_include_directories(am_master_tests PRIVATE ${_master} ${CMAKE_CURRENT_SOURCE_DIR})
    am_use_shared(am_master_tests TRUE)
    target_compile_definitions(am_master_tests PRIVATE JucePlugin_Name="Alpha Monster Master" AM_MASTER_TEST_BUILD=1)
    target_link_libraries(am_master_tests PRIVATE juce::juce_audio_utils juce::juce_dsp juce::juce_gui_extra)
endif()
