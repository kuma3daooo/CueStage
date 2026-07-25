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
    Source/CuePlaybackVoice.h
    Source/CuePlaybackVoice.cpp
    Source/CueListComponent.h
    Source/CueListComponent.cpp
    Source/CueEditorPanel.h
    Source/CueEditorPanel.cpp
    Source/WaveformDisplay.h
    Source/WaveformDisplay.cpp
    Source/AudioSettingsDialog.h
    Source/AudioSettingsDialog.cpp
    Source/ProjectFile.h
    Source/ProjectFile.cpp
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

target_link_libraries(CueStage PRIVATE
    juce::juce_audio_utils
    juce::juce_audio_devices
    juce::juce_audio_formats
    juce::juce_audio_processors
    juce::juce_gui_extra
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags
)

# M4A/MP4/AAC読み込み用のWindows Media Foundation APIが必要とするライブラリ
if(WIN32)
    target_link_libraries(CueStage PRIVATE
        mfplat
        mfreadwrite
        mfuuid
        ole32
    )
endif()
