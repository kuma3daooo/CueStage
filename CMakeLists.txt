cmake_minimum_required(VERSION 3.22)

project(CueStage VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 9.0.0
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(JUCE)

juce_add_gui_app(CueStage
    PRODUCT_NAME "CueStage"
    COMPANY_NAME "CueStage Project"
    VERSION ${PROJECT_VERSION}
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/Assets/CueStageLogo_1024.png"
    ICON_SMALL "${CMAKE_CURRENT_SOURCE_DIR}/Assets/CueStageLogo_1024.png"
)

juce_generate_juce_header(CueStage)

target_sources(CueStage PRIVATE
    Source/Main.cpp
    Source/Utf8Text.h
    Source/AppLookAndFeel.h
    Source/MainComponent.h
    Source/MainComponent.cpp
    Source/Cue.h
    Source/Cue.cpp
    Source/CueList.h
    Source/CueList.cpp
    Source/AudioEngine.h
    Source/AudioEngine.cpp
    Source/LoudnessAnalyzer.h
    Source/LoudnessAnalyzer.cpp
    Source/CuePlaybackVoice.h
    Source/CuePlaybackVoice.cpp
    Source/AudioFileDrop.h
    Source/AudioMetadata.h
    Source/AudioMetadata.cpp
    Source/CueListComponent.h
    Source/CueListComponent.cpp
    Source/CueEditorPanel.h
    Source/CueEditorPanel.cpp
    Source/WaveformDisplay.h
    Source/WaveformDisplay.cpp
    Source/OpusAudioFormat.h
    Source/OpusAudioFormat.cpp
    Source/AudioSettingsDialog.h
    Source/AudioSettingsDialog.cpp
    Source/AppSettingsDialog.h
    Source/AppSettingsDialog.cpp
    Source/ProjectFile.h
    Source/ProjectFile.cpp
    Source/InterruptSettingsDialog.h
    Source/InterruptSettingsDialog.cpp
    Source/NetworkProtocol.h
    Source/NetworkProtocol.cpp
    Source/QrCodeGenerator.h
    Source/QrCodeGenerator.cpp
    Source/RemoteWebUi.h
    Source/RemoteWebUi.cpp
    Source/NetworkSyncManager.h
    Source/NetworkSyncManager.cpp
    Source/NetworkSyncDialog.h
    Source/NetworkSyncDialog.cpp
)

if(WIN32)
    target_sources(CueStage PRIVATE
        Source/WindowsMediaFoundationAudioFormat.h
        Source/WindowsMediaFoundationAudioFormat.cpp
    )
endif()

target_compile_definitions(CueStage PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_STRICT_REFCOUNTEDPOINTER=1
    # MP3ファイルを読み込めるようにする(JUCE組み込みのソフトウェアデコーダを使用)。
    # MP3の特許は2017年に失効済みだが、JUCEの流儀としてこのフラグは明示的な
    # オプトインが必要になっている。
    JUCE_USE_MP3AUDIOFORMAT=1
)

# ソースコード中の日本語文字列をMSVCが正しく解釈できるよう、
# ソースファイルの文字コード・実行文字セットともにUTF-8として扱う
if(MSVC)
    target_compile_options(CueStage PRIVATE /utf-8)

    # VC++ランタイムを静的リンクし、VC++再頒布可能パッケージが入っていないPCでも
    # exe単体で動作するようにする
    set_property(TARGET CueStage PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

# --- ASIO対応(任意) ---
# Steinberg社のライセンス規約により、ASIO SDKをこのリポジトリに同梱することはできません。
# ASIO経由でReaper等のDAWと音声デバイスを共有したい場合は、以下の手順が必要です。
#   1. https://www.steinberg.net/developers/ からASIO SDKをダウンロードして展開する
#   2. CMake実行時に -DCUESTAGE_ASIO_SDK_PATH="展開したフォルダのパス" を指定する
# 指定しない場合、ASIOなし(WASAPI/DirectSoundのみ)でビルドされます。
set(CUESTAGE_ASIO_SDK_PATH "" CACHE PATH "Steinberg ASIO SDKを展開したフォルダのパス")

if(CUESTAGE_ASIO_SDK_PATH)
    message(STATUS "CueStage: ASIO SDKが見つかりました (${CUESTAGE_ASIO_SDK_PATH})。ASIO対応でビルドします。")
    target_compile_definitions(CueStage PRIVATE JUCE_ASIO=1)
    target_include_directories(CueStage PRIVATE "${CUESTAGE_ASIO_SDK_PATH}/common")
else()
    message(STATUS "CueStage: CUESTAGE_ASIO_SDK_PATHが未指定のため、ASIOなし(WASAPI/DirectSoundのみ)でビルドします。")
    target_compile_definitions(CueStage PRIVATE JUCE_ASIO=0)
endif()

# .opus 読み込み用。JUCE には Opus デコーダがないため、libogg / libopus / libopusfile を同梱する。
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(BUILD_TESTING OFF CACHE BOOL "" FORCE)
set(OPUS_BUILD_SHARED_LIBRARY OFF CACHE BOOL "" FORCE)
set(OPUS_BUILD_TESTING OFF CACHE BOOL "" FORCE)
set(OPUS_BUILD_PROGRAMS OFF CACHE BOOL "" FORCE)
set(INSTALL_DOCS OFF CACHE BOOL "" FORCE)
set(INSTALL_PKG_CONFIG_MODULE OFF CACHE BOOL "" FORCE)
set(INSTALL_CMAKE_PACKAGE_MODULE OFF CACHE BOOL "" FORCE)

# libogg 1.3.5 の CMake 要件が古く、新しい CMake ではそのままでは構成できない。
set(CMAKE_POLICY_VERSION_MINIMUM 3.5)

FetchContent_Declare(
    ogg
    GIT_REPOSITORY https://github.com/xiph/ogg.git
    GIT_TAG v1.3.5
    GIT_SHALLOW TRUE
)
FetchContent_Declare(
    opus
    GIT_REPOSITORY https://github.com/xiph/opus.git
    GIT_TAG v1.5.2
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(ogg opus)

FetchContent_Declare(
    opusfile
    GIT_REPOSITORY https://github.com/xiph/opusfile.git
    GIT_TAG v0.12
    GIT_SHALLOW TRUE
)
FetchContent_GetProperties(opusfile)
if(NOT opusfile_POPULATED)
    FetchContent_Populate(opusfile)
endif()

add_library(cue_opusfile STATIC
    ${opusfile_SOURCE_DIR}/src/info.c
    ${opusfile_SOURCE_DIR}/src/internal.c
    ${opusfile_SOURCE_DIR}/src/opusfile.c
    ${opusfile_SOURCE_DIR}/src/stream.c
)
target_include_directories(cue_opusfile PUBLIC "${opusfile_SOURCE_DIR}/include")
target_compile_definitions(cue_opusfile PRIVATE OP_DISABLE_HTTP)
target_link_libraries(cue_opusfile PUBLIC ogg opus)

if(MSVC)
    set_property(TARGET ogg opus cue_opusfile PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    target_compile_options(cue_opusfile PRIVATE /wd4244 /wd4267 /wd4018)
endif()

target_link_libraries(CueStage PRIVATE
    juce::juce_audio_utils
    juce::juce_audio_devices
    juce::juce_audio_formats
    juce::juce_audio_processors
    juce::juce_gui_extra
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags
    cue_opusfile
)

# M4A/MP4/AAC読み込み用のWindows Media Foundation APIおよびメタデータ読み取り用Shell Property APIが必要とするライブラリ
if(WIN32)
    target_link_libraries(CueStage PRIVATE
        mfplat
        mfreadwrite
        mfuuid
        ole32
        propsys
        shell32
        iphlpapi
    )
endif()
