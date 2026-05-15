cmake_minimum_required(VERSION 3.16)

# Single source of truth for the app version.
# Bump this number when releasing a new build, then rebuild.
project(FlowRecClient VERSION 1.0.2 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Generate .qmlls.ini so the QML language server can resolve module imports in the IDE
set(QT_QML_GENERATE_QMLLS_INI ON)

find_package(Qt6 6.8 REQUIRED COMPONENTS Quick Network QuickControls2 Widgets)
find_package(Qt6 REQUIRED COMPONENTS LinguistTools)

qt_standard_project_setup(REQUIRES 6.8)

# ── FFmpeg (vendored in third_part/) ─────────────────────────────────────────
set(FFMPEG_ROOT "${CMAKE_SOURCE_DIR}/third_part/ffmpeg-8.1-full_build-shared")

if(NOT EXISTS "${FFMPEG_ROOT}/include/libavcodec/avcodec.h")
    message(FATAL_ERROR "FFmpeg not found at ${FFMPEG_ROOT}")
endif()

# Build an IMPORTED SHARED target for every FFmpeg module we use.
# The DLL name carries a soversion suffix (e.g. avcodec-62.dll) that changes
# with FFmpeg major versions, so GLOB discovers the actual filename on disk.
foreach(mod IN ITEMS avcodec avformat avutil avdevice avfilter swscale swresample)
    file(GLOB _dll "${FFMPEG_ROOT}/bin/${mod}-*.dll")
    list(LENGTH _dll _dll_count)
    if(_dll_count EQUAL 0)
        message(FATAL_ERROR "Cannot find DLL for ${mod} under ${FFMPEG_ROOT}/bin")
    endif()
    list(GET _dll 0 _dll)

    add_library(FFmpeg::${mod} SHARED IMPORTED)
    set_target_properties(FFmpeg::${mod} PROPERTIES
        IMPORTED_LOCATION             "${_dll}"
        IMPORTED_IMPLIB               "${FFMPEG_ROOT}/lib/${mod}.lib"
        INTERFACE_INCLUDE_DIRECTORIES "${FFMPEG_ROOT}/include"
    )
endforeach()

# ── Executable ────────────────────────────────────────────────────────────────
qt_add_executable(appFlowRecClient
    main.cpp
    AuthManager.h
    AuthManager.cpp
    UpdateManager.h
    UpdateManager.cpp
    RecordingManager.h
    RecordingManager.cpp
    SettingsManager.h
    SettingsManager.cpp
    VideoLibrary.h
    VideoLibrary.cpp
    WindowPicker.h
    WindowPicker.cpp
    TrayManager.h
    TrayManager.cpp
    GlobalShortcut.h
    GlobalShortcut.cpp
    recording/FFmpegUtils.h
    recording/FFmpegUtils.cpp
    recording/DxgiCapture.h
    recording/DxgiCapture.cpp
    recording/ScreenCapture.h
    recording/ScreenCapture.cpp
    recording/AudioCapture.h
    recording/AudioCapture.cpp
    recording/CameraCapture.h
    recording/CameraCapture.cpp
    recording/Muxer.h
    recording/Muxer.cpp
    recording/Recorder.h
    recording/Recorder.cpp
    recording/WasapiCapture.h
    recording/WasapiCapture.cpp
)

qt_add_translations(appFlowRecClient TS_FILES FlowRecClient_zh_CN.ts)

qt_add_qml_module(appFlowRecClient
    URI FlowRecClient
    VERSION 1.0
    QML_FILES
        Main.qml
        AuthDialog.qml
        SettingsDialog.qml
        RegionSelector.qml
    SOURCES
        AuthManager.h
        AuthManager.cpp
        UpdateManager.h
        UpdateManager.cpp
        RecordingManager.h
        RecordingManager.cpp
        SettingsManager.h
        SettingsManager.cpp
        VideoLibrary.h
        VideoLibrary.cpp
        WindowPicker.h
        WindowPicker.cpp
        TrayManager.h
        TrayManager.cpp
        GlobalShortcut.h
        GlobalShortcut.cpp
    RESOURCES
        resources/full_screen_record.png
        resources/area_record.png
        resources/game_record.png
        resources/app_window_record.png
        resources/speaker_record.png
        resources/speaker_mute.png
        resources/microphone_record.png
        resources/microphone_mute.png
        resources/record_normal.png
        resources/recording.png
        resources/record_pause.png
        resources/login_no.png
        resources/login_ok.png
)

set_target_properties(appFlowRecClient PROPERTIES
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
    MACOSX_BUNDLE TRUE
    WIN32_EXECUTABLE TRUE
)

target_include_directories(appFlowRecClient PRIVATE
    ${CMAKE_SOURCE_DIR}/recording
)

target_link_libraries(appFlowRecClient
    PRIVATE
        Qt6::Quick Qt6::Network Qt6::QuickControls2 Qt6::Widgets
        FFmpeg::avformat FFmpeg::avcodec FFmpeg::avutil
        FFmpeg::avdevice FFmpeg::swscale  FFmpeg::swresample
        FFmpeg::avfilter
        ole32 uuid user32 dwmapi d3d11 dxgi
)

# Expose the CMake project version to C++ as a compile-time macro.
target_compile_definitions(appFlowRecClient PRIVATE
    FLOWREC_VERSION="${PROJECT_VERSION}"
)

# ── Copy FFmpeg DLLs next to the exe so it runs from the IDE ─────────────────
# Use a stamp file so ninja treats this as a real output and never skips it
# between clean builds. Copying is per-file to avoid re-copying unchanged DLLs.
file(GLOB FFMPEG_RUNTIME_DLLS "${FFMPEG_ROOT}/bin/*.dll")
foreach(_dll IN LISTS FFMPEG_RUNTIME_DLLS)
    get_filename_component(_name "${_dll}" NAME)
    add_custom_command(TARGET appFlowRecClient POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${_dll}"
                "$<TARGET_FILE_DIR:appFlowRecClient>/${_name}"
        VERBATIM
    )
endforeach()

include(GNUInstallDirs)
install(TARGETS appFlowRecClient
    BUNDLE DESTINATION .
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

# Also ship FFmpeg DLLs next to the installed executable.
install(DIRECTORY "${FFMPEG_ROOT}/bin/"
        DESTINATION ${CMAKE_INSTALL_BINDIR}
        FILES_MATCHING PATTERN "*.dll")
