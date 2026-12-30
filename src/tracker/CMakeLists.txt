#
#  src/tracker/CMakeLists.txt
#
#  Copyright 2016 Dale Whinham
#
#  This file is part of MilkyTracker.
#
#  MilkyTracker is free software: you can redistribute it and/or modify
#  it under the terms of the GNU General Public License as published by
#  the Free Software Foundation, either version 3 of the License, or
#  (at your option) any later version.
#
#  MilkyTracker is distributed in the hope that it will be useful,
#  but WITHOUT ANY WARRANTY; without even the implied warranty of
#  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
#  GNU General Public License for more details.
#
#  You should have received a copy of the GNU General Public License
#  along with MilkyTracker.  If not, see <http://www.gnu.org/licenses/>.
#

# Create a library for shared functionality
add_library(commandlib STATIC
    # Core services
    ModuleServices.cpp
    SongLengthEstimator.cpp
    TrackerSettingsDatabase.cpp
    
    # WAV functionality
    wav/WAVExporter.cpp
    wav/WAVExportArgs.cpp
    wav/WAVUtils.cpp
    
    # CLI functionality
    ${PROJECT_SOURCE_DIR}/src/cli/CLIParser.cpp
)

target_include_directories(commandlib
    PUBLIC
        # PPUI is needed for BasicTypes.h and other fundamentals
        ${PROJECT_SOURCE_DIR}/src/ppui
        ${PROJECT_SOURCE_DIR}/src/ppui/osinterface
        ${PROJECT_SOURCE_DIR}/src/tracker
        ${PROJECT_SOURCE_DIR}/src/cli
        ${CMAKE_CURRENT_SOURCE_DIR}/wav
)

if(WIN32)
    target_include_directories(commandlib PUBLIC
        ${PROJECT_SOURCE_DIR}/src/ppui/osinterface/win32
    )
else()
    target_include_directories(commandlib PUBLIC
        ${PROJECT_SOURCE_DIR}/src/ppui/osinterface/posix
    )
endif()

target_link_libraries(commandlib
    PUBLIC
        milkyplay
        ppui
)

add_executable(tracker
    # Sources
    AnimatedFXControl.cpp
    ColorExportImport.cpp
    ColorPaletteContainer.cpp
    fx/Convolver.cpp
    DialogHelp.cpp
    DialogChannelSelector.cpp
    DialogEQ.cpp
    DialogGroupSelection.cpp
    DialogHandlers.cpp
    DialogListBox.cpp
    DialogPanning.cpp
    DialogQuickChooseInstrument.cpp
    DialogResample.cpp
    DialogSynth.cpp
    DialogWithValues.cpp
    DialogZap.cpp
    DialogSliders.cpp
    fx/EQConstants.cpp
    EditorBase.cpp
    EnvelopeContainer.cpp
    EnvelopeEditor.cpp
    EnvelopeEditorControl.cpp
    fx/Equalizer.cpp
    FileExtProvider.cpp
    FileIdentificator.cpp
    GlobalColorConfig.cpp
    InputControlListener.cpp
    LogoSmall.cpp
    ModuleEditor.cpp
    PatternEditor.cpp
    PatternEditorClipBoard.cpp
    PatternEditorControl.cpp
    PatternEditorControlEventListener.cpp
    PatternEditorControlKeyboard.cpp
    PatternEditorControlTransposeHandler.cpp
    PatternEditorTools.cpp
    PatternTools.cpp
	Addon.cpp
    PeakLevelControl.cpp
    Piano.cpp
    PianoControl.cpp
    PlayerController.cpp
    PlayerLogic.cpp
    PlayerMaster.cpp
    RecPosProvider.cpp
    RecorderLogic.cpp
    ResamplerHelper.cpp
    VolumeRampHelper.cpp
    SampleEditor.cpp
    SampleEditorControl.cpp
    SampleEditorControlToolHandler.cpp
    SampleEditorResampler.cpp
    SamplePlayer.cpp
    ScopesControl.cpp
    SectionAbout.cpp
    SectionAbstract.cpp
    SectionAdvancedEdit.cpp
    SectionDiskMenu.cpp
    SectionHDRecorder.cpp
    SectionInstruments.cpp
    SectionOptimize.cpp
    SectionQuickOptions.cpp
    SectionSamples.cpp
    SectionSettings.cpp
    SectionSwitcher.cpp
    SectionTranspose.cpp
    SectionUpperLeft.cpp
    SystemMessage.cpp
    fx/Filter.cpp
    TabHeaderControl.cpp
    TabManager.cpp
    TabTitleProvider.cpp
    TitlePageManager.cpp
    ToolInvokeHelper.cpp
    Tracker.cpp
    TrackerConfig.cpp
    TrackerInit.cpp
    TrackerLayout.cpp
    MEDPlayLayout.cpp
    MEDPageLayout.cpp
    MEDPageState.cpp
    MEDScorePrint.cpp
    MEDLiveSynth.cpp
    MEDSampleEditor.cpp
    MEDSampleView.cpp
    MEDSynthView.cpp
    TrackerMED.cpp
    MidiPage.cpp
    DialogMidi.cpp
    DialogInstrumentFields.cpp
    DialogMEDBlock.cpp
    DialogMEDScore.cpp
    PPUIBackend.cpp
    PPUIControlPanel.cpp
    TrackerKeyboard.cpp
    TrackerSettings.cpp
    TrackerSettingsDatabase.cpp
    TrackerShortCuts.cpp
    TrackerShutDown.cpp
    TrackerStartUp.cpp
    TrackerUpdate.cpp
    Undo.cpp
    VRand.cpp
    Zapper.cpp

    # Headers
    ${PROJECT_BINARY_DIR}/src/tracker/version.h
    AnimatedFXControl.h
    ColorExportImport.h
    ColorPaletteContainer.h
    fx/Convolver.h
    ControlIDs.h
    DialogChannelSelector.h
    DialogEQ.h
    DialogGroupSelection.h
    DialogHandlers.h
    DialogListBox.h
    DialogPanning.h
    DialogQuickChooseInstrument.h
    DialogResample.h
    DialogSynth.h
    DialogWithValues.h
    DialogZap.h
    DialogSliders.h
    fx/EQConstants.h
    EditModes.h
    EditorBase.h
    EnvelopeContainer.h
    EnvelopeEditor.h
    EnvelopeEditorControl.h
    fx/Equalizer.h
    FileExtProvider.h
    FileIdentificator.h
    FileTypes.h
    FilterParameters.h
    GlobalColorConfig.h
    InputControlListener.h
    LogoBig.h
    LogoSmall.h
    ModuleEditor.h
    ModuleServices.h
    PatternEditor.h
    PatternEditorControl.h
    PatternEditorTools.h
    PatternTools.h
	Addon.h
    PeakLevelControl.h
    Piano.h
    PianoControl.h
    PlayerController.h
    PlayerCriticalSection.h
    PlayerLogic.h
    PlayerMaster.h
    RecPosProvider.h
    RecorderLogic.h
    ResamplerHelper.h
	VolumeRampHelper.h
    fx/Filter.h
    SIPButtons.h
    SampleEditor.h
    SampleEditorControl.h
    SampleEditorControlLastValues.h
    SampleEditorResampler.h
    SamplePlayer.h
    ScopesControl.h
    SectionAbout.h
    SectionAbstract.h
    SectionAdvancedEdit.h
    SectionDiskMenu.h
    SectionHDRecorder.h
    SectionInstruments.h
    SectionOptimize.h
    SectionQuickOptions.h
    SectionSamples.h
    SectionSettings.h
    SectionSwitcher.h
    SectionTranspose.h
    SectionUpperLeft.h
    SongLengthEstimator.h
    SynthHarmonica.cpp
    SynthHarmonica.h
    SystemMessage.h
    TabHeaderControl.h
    TabManager.h
    TabTitleProvider.h
    TitlePageManager.h
    ToolInvokeHelper.h
    Tracker.h
    TrackerConfig.h
    TrackerSettingsDatabase.h
    Undo.h
    VRand.h
    Zapper.h
)

if(SYNTH)
	target_sources(tracker PRIVATE
        Synth.h
        synth/SynthFM.h
        synth/SynthFM.cpp
        DialogInstrumentSynth.cpp
        DialogInstrumentSynth.h
        SynthEditorModel.cpp
        SynthEditorModel.h
        Synth.cpp
        Synths.cpp
    )
endif()


# Set target name for the executable
if(APPLE OR WIN32)
    # OS X and Windows get a mixed-case binary name
    set_target_properties(tracker PROPERTIES OUTPUT_NAME ${PROJECT_NAME})
else()
    # Linux/other UNIX get a lower-case binary name
    set_target_properties(tracker PROPERTIES OUTPUT_NAME ${PROJECT_NAME_LOWER})
endif()

target_include_directories(tracker
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        # Include the CMake-generated version header from the build directory
        ${PROJECT_BINARY_DIR}/src/tracker
)

target_link_libraries(tracker
    fx
    commandlib
    osinterface
)

if(CMAKE_VERSION GREATER_EQUAL 3.12)
    # CMake >=3.12 can just "link" to object libraries and inherit any objects
    # and include paths
    target_link_libraries(tracker compression)
else()
    # Do things the hard way for older CMake
    target_sources(tracker PRIVATE
        $<TARGET_OBJECTS:compression>
    )
    target_include_directories(tracker PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/../compression
    )
endif()

if((APPLE OR CMAKE_SYSTEM_NAME STREQUAL "Linux") AND NOT AMIGA)
    option(DESKTOP_LINK "Enable optional Ableton Link sessions on Linux and macOS" ON)
endif()
if((AMIGAOS3 AND AMIGA_LINK) OR (NOT AMIGA AND DESKTOP_LINK))
    target_compile_definitions(tracker PRIVATE MILKY_LINK)
    target_sources(tracker PRIVATE LinkClock.cpp LinkReceiver.cpp TrackerLink.cpp)
endif()

if(APPLE OR (CMAKE_SYSTEM_NAME STREQUAL "Linux" AND ALSA_FOUND AND NOT AMIGA))
    option(DESKTOP_MIDI "Enable optional bidirectional desktop MIDI ports" ON)
    if(DESKTOP_MIDI)
        find_package(Threads REQUIRED)
        target_compile_definitions(tracker PRIVATE MILKY_DESKTOP_MIDI MILKY_MIDI)
        target_sources(tracker PRIVATE TrackerMIDI.cpp DesktopMIDI.cpp)
        target_link_libraries(tracker Threads::Threads)
        if(APPLE)
            target_sources(tracker PRIVATE cocoa/DesktopMidiCore.cpp)
        else()
            target_sources(tracker PRIVATE DesktopMidiALSA.cpp)
            target_include_directories(tracker PRIVATE ${ALSA_INCLUDE_DIRS})
            target_link_libraries(tracker ${ALSA_LIBRARIES})
        endif()
    endif()
endif()

# Input is opened on demand, independently of the playback driver.
if(AMIGAOS3)
    target_sources(tracker PRIVATE amiga/MEDInputAHI.cpp)
elseif(APPLE)
    target_sources(tracker PRIVATE cocoa/MEDInputCore.cpp)
    target_link_libraries(tracker "-framework AudioToolbox")
elseif(NOT WIN32 AND NOT HAIKU)
    target_sources(tracker PRIVATE sdl/MEDInputSDL.cpp)
else()
    target_compile_definitions(tracker PRIVATE MILKY_NO_SAMPLE_INPUT)
endif()

# Add platform-specific sources and include paths
if(APPLE)
    # Application and document icons
    file(
        GLOB ICONS ${PROJECT_SOURCE_DIR}/resources/pictures/docicons/osx/*.icns
    )
    list(APPEND ICONS ${PROJECT_SOURCE_DIR}/resources/pictures/carton.icns)

    # Ensure icons are copied to the correct bundle location
    set_source_files_properties(
        ${ICONS} PROPERTIES MACOSX_PACKAGE_LOCATION Resources
    )

    target_sources(tracker PRIVATE
        # Sources
        ${ICONS}
        cocoa/AppDelegate.mm
        cocoa/MTKeyTranslator.mm
        cocoa/MTTrackerView.mm
        cocoa/main.mm

        # Headers
        cocoa/AppDelegate.h
        cocoa/MTKeyTranslator.h
        cocoa/MTTrackerView.h
    )

    target_include_directories(tracker PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/cocoa
    )
elseif(WIN32)
    target_sources(tracker PRIVATE
        # Sources
        win32/PreferencesDialog.cpp
        win32/ThreadTimer.cpp
        win32/Win32_main.cpp
        win32/Win32_resources.rc

        # Headers
        win32/PreferencesDialog.h
        win32/ThreadTimer.h
        win32/Win32_resource.h
    )
elseif(AROS OR AMIGA)
	if(AMIGA AND (AMIGA_MUI OR AMIGA_MUI_OCTAMED))
		target_sources(tracker PRIVATE amiga/MUIInterface.cpp amiga/MUITracker.cpp)
		target_compile_definitions(tracker PRIVATE MILKY_MUI)
		if(AMIGA_MUI)
			target_compile_definitions(tracker PRIVATE MILKY_MUI_STANDARD)
		endif()
		if(AMIGA_MUI_OCTAMED)
			target_compile_definitions(tracker PRIVATE MILKY_MUI_OCTAMED)
		endif()
		if(AMIGA_MUI_INCLUDE)
			target_include_directories(tracker PRIVATE ${AMIGA_MUI_INCLUDE})
		endif()
	endif()
	if(AMIGAOS3)
		if(AMIGA_CAMD)
			sfdc(amiga/sfd/camd.sfd)
			target_link_libraries(tracker camd)
			target_compile_definitions(tracker PRIVATE MILKY_CAMD MILKY_MIDI)
			target_sources(tracker PRIVATE TrackerMIDI.cpp amiga/AmigaMIDI.cpp)
		endif()
		if(AMIGA_FRONTEND MATCHES "^SDL")
			if(AMIGA_FRONTEND STREQUAL "SDL12")
				set(_keys sdl-1.2)
			else()
				set(_keys sdl)
			endif()
			target_sources(tracker PRIVATE amiga/SDLDisplay.cpp ${_keys}/SDL_KeyTranslation.cpp)
			target_include_directories(tracker PRIVATE ${_keys} ${SDL_INCLUDE_DIRS} ${AMIGA_SDL2_INLINES})
		elseif(AMIGA_FRONTEND STREQUAL "MUI")
			target_compile_definitions(tracker PRIVATE MILKY_MUI_DEFAULT)
		endif()
		add_amiga_stack_swap(tracker)
		target_sources(tracker PRIVATE
			# Sources
			amiga/Amiga_KeyTranslation.cpp
			amiga/Amiga_Main.cpp
			amiga/AmigaApplication.cpp
	
			# Headers
			amiga/Amiga_KeyTranslation.h
			amiga/AmigaApplication.h
		)
	else()
		target_sources(tracker PRIVATE
			# Sources
			sdl/SDL_KeyTranslation.cpp
			sdl/SDL_Main.cpp

			# Headers
			sdl/SDL_KeyTranslation.h
		)
	endif()

    target_include_directories(tracker PRIVATE
        ${PROJECT_SOURCE_DIR}/include/amiga
    )
elseif(HAIKU)
    target_sources(tracker PRIVATE
        haiku/Haiku_main.cpp
        haiku/Tools.cpp
        haiku/MilkyApplication.cpp
    )

    target_include_directories(tracker
        PRIVATE
        ${PROJECT_SOURCE_DIR}/src/midi/haiku
    )
    target_compile_options(tracker PRIVATE -iquote ${PROJECT_SOURCE_DIR}/src/ppui)


    add_executable(settings
        haiku/MilkySettings/main.cpp
        haiku/MilkySettings/InterfaceSettingsView.cpp
        haiku/MilkySettings/MidiSettingsView.cpp
        haiku/MilkySettings/MilkySettingsApplication.cpp
        haiku/MilkySettings/SettingsWindow.cpp
    )

    set_target_properties(settings PROPERTIES OUTPUT_NAME MilkySettings)
else()
    target_sources(tracker PRIVATE
        # Sources
        sdl/SDL_KeyTranslation.cpp
        sdl/SDL_Main.cpp

        # Headers
        sdl/SDL_KeyTranslation.h
    )
endif()

if(APPLE)
    # Build as an Application Bundle
    set_target_properties(tracker PROPERTIES MACOSX_BUNDLE TRUE)

    # Pass in the Info.plist template, whose variables are defined in the
    # top-level CMakeLists.txt
    set_target_properties(tracker PROPERTIES
        MACOSX_BUNDLE_INFO_PLIST
        ${CMAKE_CURRENT_SOURCE_DIR}/cocoa/resources/Info.plist.in
    )

    # Enable ARC (automatic reference counting) for OS X build
    target_compile_options(tracker PRIVATE -fobjc-arc)

    target_link_libraries(tracker
        midi
        ${CORE_VIDEO_LIBRARY}
        ${OPENGL_LIBRARY}
    )
elseif(WIN32)
    set_target_properties(tracker PROPERTIES WIN32_EXECUTABLE TRUE)

    target_link_libraries(tracker midi)

    if(MINGW)
        set_target_properties(tracker PROPERTIES LINK_FLAGS -static)
    endif()
elseif(AMIGA)
    if(MORPHOS AND NOT WARPOS)
        target_link_libraries(tracker -ldebug)
    endif()
    set_target_properties(tracker PROPERTIES LINK_FLAGS "-Xlinker -Map=milkytracker.map")
elseif(HAIKU)
    target_link_libraries(tracker midi be libtracker.so)

    target_link_libraries(settings midi2 be)
else()
    if(ALSA_FOUND AND RTMIDI_FOUND)
        target_compile_definitions(tracker PRIVATE -DHAVE_LIBRTMIDI)
        target_link_libraries(tracker midi)
    endif()
endif()

if(ZLIB_FOUND)
    target_link_libraries(tracker ${ZLIB_LIBRARIES})
endif()

if(UNIX)
    if(ZZIPLIB_FOUND)
        target_link_libraries(tracker ${ZZIPLIB_LIBRARIES})
    endif()

    if(LHASA_FOUND)
        target_link_libraries(tracker ${LHASA_LIBRARIES})
    endif()
endif()

if(AMIGAOS4 OR MORPHOS OR WARPOS)
    target_include_directories(tracker BEFORE PRIVATE ${PROJECT_SOURCE_DIR}/src/ppui/osinterface/sdl)
endif()
if(AMIGAOS4)
    target_link_options(tracker PRIVATE "-athread=native")
endif()

# OS X and Windows install to the root of the prefix, the others install to bin
if(APPLE OR WIN32 OR AROS OR AMIGA)
    set(INSTALL_DEST .)
else()
    set(INSTALL_DEST ${CMAKE_INSTALL_BINDIR})
endif()

# Big logo only for big platforms
if(NOT AROS AND NOT AMIGA)
    target_sources(tracker PRIVATE
        LogoBig.cpp
    )
endif()

add_custom_command(
    OUTPUT ${PROJECT_BINARY_DIR}/src/tracker/timestamp.h
    COMMAND ${CMAKE_COMMAND}
    -DHEADER_FILE=${PROJECT_BINARY_DIR}/src/tracker/timestamp.h
    -P "${CMAKE_SOURCE_DIR}/cmake/UpdateTimestamp.cmake"
    COMMENT "Generating \"timestamp.h\" header file..."
    WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
    VERBATIM
)

add_custom_command(
    TARGET tracker POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E rm ${PROJECT_BINARY_DIR}/src/tracker/timestamp.h
    VERBATIM
)

add_custom_target(timestamp_h DEPENDS ${PROJECT_BINARY_DIR}/src/tracker/timestamp.h)
add_dependencies(tracker timestamp_h)

install(TARGETS tracker DESTINATION ${INSTALL_DEST})
