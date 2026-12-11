# CueStage 開発者ガイド

CueStage のビルド環境・ビルド手順・インストーラ作成・ソース構成・設計上のメモをまとめています。

## 目次

- [必要な環境](#必要な環境)
- [ビルド手順](#ビルド手順)
- [インストーラの作成と配布](#インストーラの作成と配布)
- [ディレクトリ構成](#ディレクトリ構成)
- [設計上のメモ](#設計上のメモ)
- [スコープ外（今後の拡張候補）](#スコープ外今後の拡張候補)
- [GitHub 公開・ライセンス上の注意](#github-公開ライセンス上の注意)

---

## 必要な環境

- Windows 10 / 11 (64bit)
- Visual Studio 2022 / Build Tools 以降（「C++ によるデスクトップ開発」ワークロード）
- [CMake](https://cmake.org/) 3.22 以上（Visual Studio 付属の CMake / Ninja でも可）
- Git
- （任意・ASIO 対応時のみ）Steinberg ASIO SDK
- （任意・インストーラ作成時のみ）[Inno Setup 6](https://jrsoftware.org/isinfo.php)（`winget install JRSoftware.InnoSetup` で導入可）

---

## ビルド手順

初回ビルド時、CMake の `FetchContent` が JUCE・libogg・libopus・libopusfile を GitHub から自動取得します（インターネット接続が必要）。

### 1. ASIO を使わない場合（WASAPI / DirectSound のみ）

```powershell
cd CueStage
cmake -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

成果物: `build\CueStage_artefacts\Release\CueStage.exe`

### 2. ASIO を使う場合（Reaper 等とのオーディオデバイス共有を想定）

JUCE は Steinberg 社のライセンス規約により ASIO SDK を同梱できません。各自で用意してください。

1. [Steinberg 3rd Party Developer](https://www.steinberg.net/developers/) から ASIO SDK をダウンロードして展開する（例: `C:\SDKs\ASIOSDK`）
2. `-DCUESTAGE_ASIO_SDK_PATH` を指定してビルドする

```powershell
cd CueStage
cmake -B build -G "Visual Studio 17 2022" -A x64 -DCUESTAGE_ASIO_SDK_PATH="C:\SDKs\ASIOSDK"
cmake --build build --config Release
```

> `C:\SDKs\ASIOSDK` に展開してある環境では、リポジトリ直下の `.\build_with_asio.bat`（Ninja 使用）で一括ビルドできます。

---

## インストーラの作成と配布

### 方法 1: インストーラを作成して配布（推奨）

Inno Setup 6 を導入した環境で以下を実行します。

```powershell
cd CueStage
.\build_installer.bat
```

成果物: `dist\CueStage-<バージョン>-Setup.exe`  
日本語・英語ウィザード、スタートメニュー登録、デスクトップアイコン（任意）、アンインストーラ付きで、管理者権限なしのユーザー単位インストールにも対応しています（定義: `installer/CueStage.iss`）。

### 方法 2: 単体 exe を直接配布

`CMakeLists.txt` で VC++ ランタイムを静的リンク（`MultiThreaded`）しているため、`build\CueStage_artefacts\Release\CueStage.exe` 単体をコピーするだけで他の Windows PC で動作します。

---

## ディレクトリ構成

```text
CueStage/
  CMakeLists.txt            # CMake ビルド設定（JUCE / ogg / opus / opusfile を FetchContent で取得）
  build_with_asio.bat       # ASIO 対応の Release ビルドスクリプト（Ninja）
  build_installer.bat       # ビルド + Inno Setup インストーラ作成スクリプト
  README.md                 # リポジトリ入口（概要と各ガイドへのリンク）
  docs/
    USER_GUIDE.md           # ユーザー向け操作マニュアル
    DEVELOPMENT.md          # 開発者向けガイド（本ファイル）
  Assets/                   # アプリアイコン・ロゴ画像
  installer/
    CueStage.iss            # Inno Setup 用インストーラ定義
  Source/
    Main.cpp                # エントリーポイント・メインウィンドウ
    AppLookAndFeel.h        # ダークテーマ外観設定
    Utf8Text.h              # UTF-8 日本語文字列ヘルパ
    MainComponent.*         # メイン画面（ツールバー・ショートカット・再生/割り込み/ランダム/同期制御）
    Cue.*                   # 1 キュー分のデータモデル・JSON シリアライズ
    CueList.*               # キュー一覧・選択状態・ランダム・割り込み設定管理
    AudioFileDrop.h         # ファイル・フォルダ取り込み（重複スキップ / 「割り込み」フォルダ解析）
    AudioEngine.*           # オーディオデバイス管理・複数キューミキシング再生・待機キュー監視
    CuePlaybackVoice.*      # 1 キューの再生・フェード処理
    LoudnessAnalyzer.*      # ITU-R BS.1770-4 準拠ラウドネス解析・バックグラウンドキャッシュ
    AudioMetadata.*         # オーディオメタデータ（アーティスト名等）読み取り
    OpusAudioFormat.*       # libopusfile による .opus デコーダ（48 kHz 出力）
    WindowsMediaFoundationAudioFormat.*
                            # Windows Media Foundation API による M4A/MP4/AAC デコーダ（Windows 専用）
    CueListComponent.*      # キュー一覧テーブル UI・ドラッグ&ドロップ挿入
    CueEditorPanel.*        # 右側のキュー編集パネル UI
    WaveformDisplay.*       # 選択中キューの波形表示 UI
    AppSettingsDialog.*     # アプリ設定ウィンドウ（出力ペア・自動音量・フェード・各種設定入口）
    AudioSettingsDialog.*   # オーディオデバイス設定ダイアログ
    InterruptSettingsDialog.*
                            # 強制割り込み曲の設定ダイアログ
    ProjectFile.*           # .cuestage プロジェクトファイル（JSON）の保存・読込
    NetworkSyncManager.*    # スマホリモート操作（HTTP/WS）と複数 PC 同期（ホスト/フォロワー）
    NetworkProtocol.*       # ネットワーク同期・リモート操作プロトコル実装
    NetworkSyncDialog.*     # リモート / 同期設定ダイアログ（QR コード表示含む）
    RemoteWebUi.*           # スマートフォン向け内蔵 Web UI
    QrCodeGenerator.*       # 接続 URL 用 QR コード生成
```

---

## 設計上のメモ

- **例外非送出方針**: リアルタイムオーディオ処理の安定性を保つため、オーディオコールバック内で例外を投げない設計としています。エラーは `juce::Logger::writeToLog` への記録とユーザー向けダイアログで通知します。
- **同時再生と先読み**: 各キューの再生・フェードは `CuePlaybackVoice` が担当し、`AudioEngine` が `juce::MixerAudioSource` で合成します。圧縮音声のデコードやファイル読み込みは専用の先読みスレッド（`juce::TimeSliceThread`）で行い、オーディオコールバックスレッドから切り離しています。
- **音声フォーマット対応**:
  - WAV / AIFF / FLAC / OGG / MP3: JUCE 標準デコーダを使用（MP3 は `JUCE_USE_MP3AUDIOFORMAT=1` で有効化）。
  - M4A / MP4 / AAC: JUCE 標準では非対応のため、Windows Media Foundation API を直接呼び出す独自の `WindowsMediaFoundationAudioFormat` で対応（Windows 専用）。
  - OPUS: `libogg` / `libopus` / `libopusfile` を静的リンクし、`OpusAudioFormat` で 48 kHz デコード。
- **自動継続と待機キュー**: 自然終了か手動停止（`CuePlaybackVoice::fadeOutAndStop`）かをフラグで区別し、自然終了時のみ次キューへ進みます。ファイル未設定の待機キューはオーディオ経路を使わず、`AudioEngine` のタイマーで終了時刻を監視します。
- **自動音量揃え**: `LoudnessCache` がバックグラウンドで各ファイルの統合ラウドネス（LUFS）とピークを解析・キャッシュし、再生中ボイスにも滑らかにゲイン補正を反映します。
- **キーボードショートカット**: JUCE の `ApplicationCommandManager` / `KeyPressMappingSet` で管理し、`KeyMappingEditorComponent` で編集した内容は即座に `%APPDATA%\CueStage\keyMappings.xml` へ保存されます。
- **ネットワーク同期 / リモート操作**: `NetworkSyncManager` がすべてのネットワーク I/O を専用バックグラウンドスレッドで処理し、コマンドや同期イベントは必ず JUCE メッセージスレッドへディスパッチします。
- **プロジェクトファイル形式**: `.cuestage` は JSON テキストです。各キューおよび割り込み曲のパスは絶対パスで保存されます。

---

## スコープ外（今後の拡張候補）

- MIDI / OSC による外部トリガー
- ビデオキュー、DMX 照明制御

---

## GitHub 公開・ライセンス上の注意

- `build/` と `dist/` は `.gitignore` で除外済みです（依存ライブラリは `FetchContent` で初回ビルド時に自動取得されます）。
- **Steinberg ASIO SDK は絶対にリポジトリへコミットしないでください**（ライセンスにより再配布禁止）。各自で取得し、`CUESTAGE_ASIO_SDK_PATH` で指定してください。
- JUCE はデュアルライセンス（GPLv3 / 商用）です。公開・配布・商用利用時は JUCE のライセンス条件を確認してください。
- Inno Setup は非商用利用において無料です。
