cmake_minimum_required(VERSION 3.22)
# Run on macOS 12 and newer, not just the macOS version of the Mac that built it
# (the music Mac may be on an older macOS than the coding Mac). Must be set before project().
set(CMAKE_OSX_DEPLOYMENT_TARGET "12.0" CACHE STRING "Minimum macOS version")
project(MAGE VERSION 0.2.0 LANGUAGES C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# Windows: the plugins bring the C++ runtime along, so nobody has to install Microsoft's.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.6
)
FetchContent_MakeAvailable(JUCE)

# One JUCE plugin project generates the VST3, the AAX (Pro Tools) and the standalone app.
# The standalone wrapper also provides the audio-device setup window.
juce_add_plugin(MAGE
    COMPANY_NAME "MAGE Audio"
    PRODUCT_NAME "MAGE"
    ICON_BIG assets/brand/mage_icon.png
    BUNDLE_ID "com.mageaudio.mage"
    PLUGIN_MANUFACTURER_CODE MgAu
    PLUGIN_CODE Mage
    FORMATS VST3 AAX Standalone
    AAX_CATEGORY Harmonic
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    # Standalone app: macOS gives silence from every audio input (interfaces included)
    # unless the app declares why it needs the input.
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "MAGE needs audio input access so you can play your guitar through it."
)

juce_generate_juce_header(MAGE)

target_sources(MAGE PRIVATE
    src/PluginProcessor.cpp
    src/PluginEditor.cpp
    src/CabRoomView.cpp
    src/OrbRoomView.cpp
    src/TunerRoomView.cpp
    src/attuner/AttunerPanel.cpp
    src/orb/OrbView.cpp
    src/PresetManager.cpp
    src/MidiLearn.cpp
    src/ui/Widgets.cpp
)

target_include_directories(MAGE PRIVATE src)

target_compile_definitions(MAGE PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
)

juce_add_binary_data(MageAssets SOURCES
    assets/mage_mark_ink.png assets/mage_mark_glow.png
    assets/mage_wordmark_ink.png assets/mage_wordmark_glow.png
    assets/spell_sigil_ink.png assets/spell_sigil_glow.png
    assets/orb_sigil_ink.png assets/orb_sigil_glow.png
    assets/attuner_sigil_ink.png assets/attuner_sigil_glow.png
    assets/omen_sigil_ink.png assets/omen_sigil_glow.png
    assets/familiar_sigil_ink.png assets/familiar_sigil_glow.png
    assets/familiar_face_ink.png assets/familiar_face_glow.png
    assets/hex_sigil_ink.png assets/hex_sigil_glow.png
    assets/hex_frame_ink.png assets/hex_frame_glow.png)

target_link_libraries(MAGE PRIVATE
    MageAssets
    juce::juce_audio_utils
    juce::juce_dsp
    juce::juce_gui_extra
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags
)

# MAGE Spell: Glitch / Pitch / Swell multi-effect, same suite and shared UI code.
juce_add_plugin(MAGESpell
    COMPANY_NAME "MAGE Audio"
    PRODUCT_NAME "MAGE Spell"
    ICON_BIG assets/brand/spell_icon.png
    BUNDLE_ID "com.mageaudio.spell"
    PLUGIN_MANUFACTURER_CODE MgAu
    PLUGIN_CODE Mspl
    FORMATS VST3 AAX Standalone
    AAX_CATEGORY Effect
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "MAGE Spell needs audio input access so you can play your guitar through it."
)

juce_generate_juce_header(MAGESpell)

target_sources(MAGESpell PRIVATE
    src/spell/SpellProcessor.cpp
    src/spell/SpellEditor.cpp
    src/PresetManager.cpp
    src/MidiLearn.cpp
    src/ui/Widgets.cpp
)

target_include_directories(MAGESpell PRIVATE src)

target_compile_definitions(MAGESpell PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
)

target_link_libraries(MAGESpell PRIVATE
    MageAssets
    juce::juce_audio_utils
    juce::juce_dsp
    juce::juce_gui_extra
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags
)

# MAGE Attuner: guitar/bass tuner. The standalone app adds a floating desktop strip.
juce_add_plugin(MAGEAttuner
    COMPANY_NAME "MAGE Audio"
    PRODUCT_NAME "MAGE Attuner"
    BUNDLE_ID "com.mageaudio.attuner"
    PLUGIN_MANUFACTURER_CODE MgAu
    PLUGIN_CODE Matn
    FORMATS VST3 AAX Standalone
    AAX_CATEGORY None
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    ICON_BIG assets/brand/attuner_icon.png
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "MAGE Attuner listens to your instrument to tune it."
)

juce_generate_juce_header(MAGEAttuner)

target_sources(MAGEAttuner PRIVATE
    src/attuner/AttunerProcessor.cpp
    src/attuner/AttunerEditor.cpp
    src/attuner/AttunerPanel.cpp
    src/attuner/DesktopStrip.cpp
    src/attuner/DesktopNative.cpp
    src/ui/Widgets.cpp
)
if(APPLE)
    target_sources(MAGEAttuner PRIVATE src/attuner/DesktopNative.mm)
    target_link_libraries(MAGEAttuner PRIVATE "-framework Carbon")
endif()

target_include_directories(MAGEAttuner PRIVATE src)

target_compile_definitions(MAGEAttuner PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_COREGRAPHICS_RENDER_WITH_MULTIPLE_PAINT_CALLS=1    # the needle moves all the time: redraw only that
)

target_link_libraries(MAGEAttuner PRIVATE
    MageAssets
    juce::juce_audio_utils
    juce::juce_gui_extra
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags
)

# MAGE Orb: the amp's 7-band graphic EQ as its own plugin, same shared Orb code.
juce_add_plugin(MAGEOrb
    COMPANY_NAME "MAGE Audio"
    PRODUCT_NAME "MAGE Orb"
    ICON_BIG assets/brand/orb_icon.png
    BUNDLE_ID "com.mageaudio.orb"
    PLUGIN_MANUFACTURER_CODE MgAu
    PLUGIN_CODE Morb
    FORMATS VST3 AAX Standalone
    AAX_CATEGORY EQ
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "MAGE Orb needs audio input access so you can play your guitar through it."
)

juce_generate_juce_header(MAGEOrb)

target_sources(MAGEOrb PRIVATE
    src/orb/OrbProcessor.cpp
    src/orb/OrbEditor.cpp
    src/orb/OrbView.cpp
    src/PresetManager.cpp
    src/MidiLearn.cpp
    src/ui/Widgets.cpp
)

target_include_directories(MAGEOrb PRIVATE src)

target_compile_definitions(MAGEOrb PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
)

target_link_libraries(MAGEOrb PRIVATE
    MageAssets
    juce::juce_audio_utils
    juce::juce_dsp
    juce::juce_gui_extra
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags
)

# MAGE Omen: cinematic FX instrument (risers, drops, impacts, atmospheres, arps, braams, machines, your own audio), played from
# pads or MIDI notes. The suite's only instrument: no audio input.
juce_add_plugin(MAGEOmen
    COMPANY_NAME "MAGE Audio"
    PRODUCT_NAME "MAGE Omen"
    ICON_BIG assets/brand/omen_icon.png
    BUNDLE_ID "com.mageaudio.omen"
    PLUGIN_MANUFACTURER_CODE MgAu
    PLUGIN_CODE Momn
    FORMATS VST3 AAX Standalone
    VST3_CATEGORIES Instrument Synth
    AAX_CATEGORY SWGenerators
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
)

juce_generate_juce_header(MAGEOmen)

target_sources(MAGEOmen PRIVATE
    src/omen/OmenProcessor.cpp
    src/omen/OmenEditor.cpp
    src/PresetManager.cpp
    src/MidiLearn.cpp
    src/ui/Widgets.cpp
)

target_include_directories(MAGEOmen PRIVATE src)

target_compile_definitions(MAGEOmen PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
)

target_link_libraries(MAGEOmen PRIVATE
    MageAssets
    juce::juce_audio_utils
    juce::juce_dsp
    juce::juce_gui_extra
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags
)

# MAGE Familiar: a synth that follows the guitar. An insert effect that listens to its own track or a sidechain.
juce_add_plugin(MAGEFamiliar
    COMPANY_NAME "MAGE Audio"
    PRODUCT_NAME "MAGE Familiar"
    ICON_BIG assets/brand/familiar_icon.png
    BUNDLE_ID "com.mageaudio.familiar"
    PLUGIN_MANUFACTURER_CODE MgAu
    PLUGIN_CODE Mfam
    FORMATS VST3 AAX Standalone
    AAX_CATEGORY Harmonic
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "MAGE Familiar needs audio input access so you can play your guitar through it."
)

juce_generate_juce_header(MAGEFamiliar)

target_sources(MAGEFamiliar PRIVATE
    src/familiar/FamiliarProcessor.cpp
    src/familiar/FamiliarEditor.cpp
    src/PresetManager.cpp
    src/MidiLearn.cpp
    src/ui/Widgets.cpp
)

target_include_directories(MAGEFamiliar PRIVATE src)

target_compile_definitions(MAGEFamiliar PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_COREGRAPHICS_RENDER_WITH_MULTIPLE_PAINT_CALLS=1    # the cat and the meters never stop moving: redraw only them
)

target_link_libraries(MAGEFamiliar PRIVATE
    MageAssets
    juce::juce_audio_utils
    juce::juce_dsp
    juce::juce_gui_extra
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags
)

# MAGE Hex: six rhythmic effects, each with its own step pattern.
juce_add_plugin(MAGEHex
    COMPANY_NAME "MAGE Audio"
    PRODUCT_NAME "MAGE Hex"
    ICON_BIG assets/brand/hex_icon.png
    BUNDLE_ID "com.mageaudio.hex"
    PLUGIN_MANUFACTURER_CODE MgAu
    PLUGIN_CODE Mhex
    FORMATS VST3 AAX Standalone
    AAX_CATEGORY Modulation
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "MAGE Hex needs audio input access so you can play your guitar through it."
)

juce_generate_juce_header(MAGEHex)

target_sources(MAGEHex PRIVATE
    src/hex/HexProcessor.cpp
    src/hex/HexEditor.cpp
    src/PresetManager.cpp
    src/MidiLearn.cpp
    src/ui/Widgets.cpp
)

target_include_directories(MAGEHex PRIVATE src)

target_compile_definitions(MAGEHex PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_COREGRAPHICS_RENDER_WITH_MULTIPLE_PAINT_CALLS=1    # the rings never stop moving: redraw only them
)

target_link_libraries(MAGEHex PRIVATE
    MageAssets
    juce::juce_audio_utils
    juce::juce_dsp
    juce::juce_gui_extra
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags
)

# JUCE ad-hoc signs each bundle and only then writes moduleinfo.json into the VST3
# (and touches the standalone app's resources), so the bundles come out with a broken
# signature that macOS and some DAWs reject. Re-sign each one as the very last
# post-build step; these run after JUCE's own steps because they are added later.
if(APPLE)
    set(MAGE_BUNDLES MAGE_VST3 MAGE_AAX MAGE_Standalone
                     MAGESpell_VST3 MAGESpell_AAX MAGESpell_Standalone
                     MAGEAttuner_VST3 MAGEAttuner_AAX MAGEAttuner_Standalone
                     MAGEOrb_VST3 MAGEOrb_AAX MAGEOrb_Standalone
                     MAGEOmen_VST3 MAGEOmen_AAX MAGEOmen_Standalone
                     MAGEFamiliar_VST3 MAGEFamiliar_AAX MAGEFamiliar_Standalone
                     MAGEHex_VST3 MAGEHex_AAX MAGEHex_Standalone)
    foreach(bundle_target IN LISTS MAGE_BUNDLES)
        add_custom_command(TARGET ${bundle_target} POST_BUILD
            COMMAND codesign --force --deep --sign - "$<TARGET_BUNDLE_DIR:${bundle_target}>"
            COMMAND codesign --verify --deep --strict "$<TARGET_BUNDLE_DIR:${bundle_target}>"
            VERBATIM)
    endforeach()

    # POST_BUILD only runs when a bundle's code is relinked. Changing just a resource
    # (an app icon, say) copies it into the bundle without relinking, which breaks the
    # signature with nothing to fix it. This target runs on every build (it's part of
    # the default build; name it with --target when building single targets) and
    # re-signs any bundle whose signature no longer verifies.
    set(bundle_dirs)
    foreach(bundle_target IN LISTS MAGE_BUNDLES)
        list(APPEND bundle_dirs "$<TARGET_BUNDLE_DIR:${bundle_target}>")
    endforeach()
    add_custom_target(sign_bundles ALL
        COMMAND sh "${CMAKE_SOURCE_DIR}/cmake/resign-if-needed.sh" ${bundle_dirs}
        COMMENT "Checking bundle signatures"
        VERBATIM)
    add_dependencies(sign_bundles ${MAGE_BUNDLES})
endif()

# Test programs (see tests/): -DMAGE_TESTS=ON
option(MAGE_TESTS "Build the test programs" OFF)
if(MAGE_TESTS)
    # Omen's own code: its sounds, files and window.
    juce_add_console_app(OmenCheck PRODUCT_NAME "OmenCheck")
    target_sources(OmenCheck PRIVATE tests/OmenCheck.cpp)
    target_include_directories(OmenCheck PRIVATE src $<TARGET_PROPERTY:MAGEOmen,INCLUDE_DIRECTORIES>)
    target_compile_definitions(OmenCheck PRIVATE $<TARGET_PROPERTY:MAGEOmen,COMPILE_DEFINITIONS>)
    target_link_libraries(OmenCheck PRIVATE MAGEOmen)

    # Draws each plugin's window to a picture, from the plugin's own code.
    foreach(plugin_target MAGE MAGESpell MAGEAttuner MAGEOrb MAGEFamiliar MAGEHex)
        juce_add_console_app(${plugin_target}Snap PRODUCT_NAME "${plugin_target}Snap")
        target_sources(${plugin_target}Snap PRIVATE tests/Snap.cpp)
        target_include_directories(${plugin_target}Snap PRIVATE src $<TARGET_PROPERTY:${plugin_target},INCLUDE_DIRECTORIES>)
        target_compile_definitions(${plugin_target}Snap PRIVATE $<TARGET_PROPERTY:${plugin_target},COMPILE_DEFINITIONS>)
        target_link_libraries(${plugin_target}Snap PRIVATE ${plugin_target})
    endforeach()

    # The lead amp's circuit model, piece by piece.
    juce_add_console_app(TubeAmpCheck PRODUCT_NAME "TubeAmpCheck")
    target_sources(TubeAmpCheck PRIVATE tests/TubeAmpCheck.cpp)
    target_include_directories(TubeAmpCheck PRIVATE src $<TARGET_PROPERTY:MAGE,INCLUDE_DIRECTORIES>)
    target_compile_definitions(TubeAmpCheck PRIVATE $<TARGET_PROPERTY:MAGE,COMPILE_DEFINITIONS>)
    target_link_libraries(TubeAmpCheck PRIVATE MAGE)

    # Plays a DI through the amp's voices into WAVs, for listening side by side.
    juce_add_console_app(AmpRender PRODUCT_NAME "AmpRender")
    target_sources(AmpRender PRIVATE tests/AmpRender.cpp)
    target_include_directories(AmpRender PRIVATE src $<TARGET_PROPERTY:MAGE,INCLUDE_DIRECTORIES>)
    target_compile_definitions(AmpRender PRIVATE $<TARGET_PROPERTY:MAGE,COMPILE_DEFINITIONS>)
    target_link_libraries(AmpRender PRIVATE MAGE)

    # Loads a finished VST3 the way a DAW does.
    juce_add_console_app(HostCheck PRODUCT_NAME "HostCheck")
    juce_generate_juce_header(HostCheck)
    target_sources(HostCheck PRIVATE tests/HostCheck.cpp)
    target_compile_definitions(HostCheck PRIVATE JUCE_PLUGINHOST_VST3=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(HostCheck PRIVATE juce::juce_audio_utils juce::juce_recommended_config_flags)
endif()
