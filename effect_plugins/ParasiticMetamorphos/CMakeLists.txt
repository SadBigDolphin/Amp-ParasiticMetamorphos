juce_add_plugin(ParasiticMetamorphos
    VERSION 0.1.0
    COMPANY_NAME "Melancholy Dolphin"
    BUNDLE_ID com.melancholydolphin.parasiticmetamorphos
    PLUGIN_MANUFACTURER_CODE Mdph
    PLUGIN_CODE PmDh
    PRODUCT_NAME "Amp-Parasitic Metamorphos"
    FORMATS VST3
    VST3_CATEGORIES Fx Distortion
    COPY_PLUGIN_AFTER_BUILD FALSE)

juce_add_binary_data(ParasiticArt NAMESPACE PMArt HEADER_NAME PMArt.h SOURCES
    Assets/frame.png Assets/amp.png Assets/dial.png Assets/power.png Assets/rectifier.png
    Assets/grille-I.png Assets/grille-II.png Assets/grille-III.png
    Design/grille-IV.png Design/grille-V.png)
target_sources(ParasiticMetamorphos PRIVATE Source/Processor.cpp Source/Engine.cpp Source/Panel.cpp)
target_compile_features(ParasiticMetamorphos PRIVATE cxx_std_20)
target_compile_definitions(ParasiticMetamorphos PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(ParasiticMetamorphos PRIVATE juce::juce_audio_processors juce::juce_dsp ParasiticArt
    PUBLIC juce::juce_recommended_config_flags)

add_executable(ParasiticChecks EXCLUDE_FROM_ALL Tests/Checks.cpp)
target_compile_features(ParasiticChecks PRIVATE cxx_std_20)
target_link_libraries(ParasiticChecks PRIVATE ParasiticMetamorphos)
target_include_directories(ParasiticChecks PRIVATE $<TARGET_PROPERTY:ParasiticMetamorphos,INCLUDE_DIRECTORIES>)
target_compile_definitions(ParasiticChecks PRIVATE $<TARGET_PROPERTY:ParasiticMetamorphos,COMPILE_DEFINITIONS>)

add_executable(ParasiticHost EXCLUDE_FROM_ALL Tests/Host.cpp)
target_compile_features(ParasiticHost PRIVATE cxx_std_20)
target_compile_definitions(ParasiticHost PRIVATE JUCE_PLUGINHOST_VST3=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(ParasiticHost PRIVATE juce::juce_audio_processors juce::juce_recommended_config_flags)

if(MSVC)
    foreach(t ParasiticMetamorphos ParasiticChecks ParasiticHost ParasiticArt)
        target_compile_options(${t} PRIVATE /MP4 /utf-8 /bigobj)
    endforeach()
endif()
