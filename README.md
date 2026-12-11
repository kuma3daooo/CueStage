# CueStage

QLab を参考にした、Windows 向けのオーディオキュー再生・ショーコントロールアプリケーションです。
キューリストを作成して音声ファイルを順番に再生し、ASIO オーディオデバイスを経由して Reaper などの DAW にリアルタイムで音声を送ることを目的としています。

C++ / [JUCE](https://juce.com/) フレームワークで実装されています。

## 主な機能

- オーディオキューリストの作成・編集(キュー番号、名前、カラーラベル)
- キューの再生・フェードイン/フェードアウト・ループ再生・ゲイン調整
- 自動音量揃え(ITU-R BS.1770-4 / EBU R128 準拠のラウドネス解析により各ファイルの聴感上の音量を自動で揃え、音割れ防止のピーク制限 -1.0 dBFS を適用。ツールバーでワンクリック ON/OFF、設定ウィンドウで目標 LUFS 変更が可能)
- 複数キューの同時再生(内部でミキシングして1つの出力にまとめる)
- 自動継続(オートフォロー): キューが最後まで再生し終わったら、次のキューを自動的に再生(BGMのプレイリスト的な連続再生が可能)
- 待機キュー: オーディオファイル未設定の空キューに「待機時間(秒)」を設定すると、その秒数だけ待ってから次のキューへ進む(キューとキューの間に空白時間を作れる)
- ツールバーの再生操作ボタン(Go / 再生 / 停止 / 全停止 / 前の曲 / 次の曲)
- 画面下部に、再生中のキュー番号・名前・ファイル名と、経過時間 / 曲の長さを表示
- キュー一覧での再生状態の表示(再生中のキューが●マークと行の色で分かる)
- カスタマイズ可能なキーボードショートカット(「設定」ウィンドウの「ショートカット」から割り当てを変更でき、設定は自動保存される)
- ファイル・フォルダの選択およびドラッグ&ドロップによるキュー追加（フォルダ直下の音源を重複スキップで追加し、「割り込み」サブフォルダ内の音源を強制割り込み曲として自動設定）、オーディオファイル未設定の空キューの追加
- 対応オーディオ形式: WAV / AIFF / MP3 / M4A・MP4・AAC / FLAC / OGG / OPUS
- 選択中キューの波形表示
- プロジェクトファイル(`.cuestage`、JSON形式)の保存・読込
- オーディオデバイス選択画面(ASIO / WASAPI / DirectSound)

### キーボードショートカット(初期設定)

「設定」ウィンドウの「ショートカット」から、すべての割り当てを自由に変更できます。
変更内容は `%APPDATA%\CueStage\keyMappings.xml` に自動保存され、次回起動時にも引き継がれます。

| キー | 動作 |
| --- | --- |
| Space | 選択中のキューを再生し、次のキューへ選択を進める(Go) |
| Enter | 選択中のキューを再生(選択は移動しない) |
| S | 選択中のキューをフェードアウトして停止 |
| Escape | すべてのキューをフェードアウトしながら停止 |
| Delete / Backspace | 選択中のキューを削除 |
| ↑ / ↓ | 選択キューを前後に移動 |
| ← | 前の曲を再生(ランダム中は再生履歴を戻る) |
| → | 次の曲を再生(ランダム中は別の曲を無作為に再生) |
| Ctrl + N | キュー追加(ファイル選択) |
| Ctrl + Shift + F | フォルダ追加 |
| Ctrl + Shift + N | 空キュー(待機キュー)追加 |
| Ctrl + O | プロジェクトを開く |
| Ctrl + S | プロジェクトを保存 |
| Ctrl + K | ショートカット設定を開く |

## スコープ外(未実装)

以下は今回のバージョンでは対象外です。将来的な拡張候補です。

- MIDI / OSC による外部トリガー
- ビデオキュー、DMX照明制御
- ネットワーク経由の複数機器間キュー同期

## 必要な環境

- Windows 10 / 11
- [Visual Studio 2022](https://visualstudio.microsoft.com/) (「C++によるデスクトップ開発」ワークロード) または Visual Studio 2022 Build Tools
- [CMake](https://cmake.org/) 3.22 以上
- Git
- (任意・ASIO対応時のみ) Steinberg ASIO SDK

> Visual Studio に付属の CMake / Ninja / MSVC を使ってビルドできます(このリポジトリでの動作確認済み)。

## ビルド手順

初回ビルド時、JUCE フレームワーク本体を GitHub から自動的に取得します(インターネット接続が必要です)。

### 1. ASIOを使わない場合(WASAPI / DirectSoundのみ)

```powershell
cd CueStage
cmake -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

ビルドが成功すると `build\CueStage_artefacts\Release\CueStage.exe` が生成されます。

### 2. ASIOを使う場合(Reaperとのオーディオデバイス共有を想定)

JUCE は Steinberg 社のライセンス上、ASIO SDK を同梱できません。以下の手順で自分で用意してください。

1. [Steinberg 3rd Party Developer](https://www.steinberg.net/developers/) から ASIO SDK をダウンロードする(要アカウント登録)
2. 任意のフォルダ(例: `C:\SDKs\asiosdk`)に展開する
3. 以下のように `CUESTAGE_ASIO_SDK_PATH` を指定してビルドする

```powershell
cd CueStage
cmake -B build -G "Visual Studio 17 2022" -A x64 -DCUESTAGE_ASIO_SDK_PATH="C:\SDKs\asiosdk"
cmake --build build --config Release
```

## 使い方

1. `CueStage.exe` を起動する
2. 「キュー追加」ボタン（個別ファイル選択）、「フォルダ追加」ボタン（フォルダ一括取り込み）、またはオーディオファイル・フォルダをキュー一覧にドラッグ&ドロップしてキューを追加する
   - フォルダを指定した場合は、直下の対応音源を現在のキューへ追加（登録済みの同一ファイルは重複スキップ）し、直下に「割り込み」サブフォルダがある場合はその中の対応音源を強制割り込み曲として自動設定する
   - 「空キュー追加」ボタンでは、オーディオファイル未設定の空のキュー(待機キュー)を追加できる。ファイルは後から手順3の「選択...」ボタンで割り当てられる
3. キューを選択し、右側の編集パネルでゲイン・フェード時間・待機時間・自動継続・ループ・カラーラベル・オーディオファイル(「選択...」ボタン)を設定する
4. 「Go」ボタンまたはSpaceキーでキューを再生する。再生中のキューはキュー一覧の左端に緑色の●マークが表示される
   - 「再生」ボタン(Enter)は選択を動かさずに再生、「停止」ボタン(S)は選択中のキューだけを停止する
5. 「保存」「開く」でキューリストをプロジェクトファイル(`.cuestage`)として保存・読込できる

### 自動継続(オートフォロー)と待機キュー

- 各キューの「終了後、次のキューを自動再生」がONの場合、そのキューが**最後まで自然に再生し終わったとき**にリスト上の次のキューが自動的に再生されます(新規キューは初期状態でON。キュー一覧の「自動」列に緑の「→」が表示されます)
- 「停止」「全停止」ボタンなどで手動停止した場合は、自動継続しません
- ループ再生がONのキューは自然終了しないため、自動継続の対象になりません
- オーディオファイル未設定のキューは「待機キュー」として動作し、Goすると「待機時間(秒)」に設定した秒数だけ再生中状態を維持したあと終了します
- 例: 「曲A(自動継続ON)」→「待機3秒(自動継続ON)」→「曲B」と並べると、曲Aの終了後に3秒の空白を挟んで曲Bが自動再生されます

## 他のPCで使う(配布)

### 方法1: インストーラを使う(推奨)

[Inno Setup 6](https://jrsoftware.org/isinfo.php)(`winget install JRSoftware.InnoSetup` で導入可)がインストールされた環境で、以下を実行するとインストーラが作成されます。

```powershell
cd CueStage
.\build_installer.bat
```

成果物は `dist\CueStage-<バージョン>-Setup.exe` です。このファイルを配布すれば、
インストールウィザード(日本語対応)・スタートメニュー登録・デスクトップアイコン(任意)・アンインストーラ付きでセットアップできます。
管理者権限がなくてもユーザー単位でインストールできます。

### 方法2: exeを直接コピーする

ビルド済みの `build\CueStage_artefacts\Release\CueStage.exe` は、VC++ランタイムを静的リンクした単体で動作するexeです。
**このファイル1つをUSBメモリ等でコピーするだけ**で、他のWindows PCでも動作します(追加のDLLやランタイムのインストールは不要)。

移動先のPCで必要な条件・注意点:

- Windows 10 / 11 (64bit)
- M4A/MP4/AACの再生にはWindows Media Foundationを使用します。通常のWindowsには標準搭載ですが、「N」エディションの場合は「メディア機能パック」のインストールが必要です(WAV/AIFF/MP3/FLACは影響なし)
- ASIOで出力したい場合は、移動先のPCにもASIOドライバ(オーディオインターフェース付属のもの、またはASIO4ALL/FlexASIO等)が必要です。ASIOがなくてもWASAPI/DirectSoundでそのまま再生できます
- プロジェクトファイル(`.cuestage`)はオーディオファイルを**絶対パス**で参照しています。プロジェクトごと移動する場合は、オーディオファイルを同じパス構成で配置するか、移動先でキューにファイルを割り当て直してください
- キーボードショートカットの設定(`%APPDATA%\CueStage\keyMappings.xml`)はPCごとに保存されます。同じ割り当てを使いたい場合はこのファイルもコピーしてください
- オーディオデバイスの設定は移動先のPCで改めて「設定」から選択してください

## Reaper へ音声を送る手順(ASIOマルチクライアント方式)

CueStage自体は特別な処理をせず、選択されたASIOオーディオデバイスに通常通り出力します。
Reaperと音声デバイスを同時に共有できるかどうかは、お使いのオーディオインターフェースのASIOドライバの対応状況に依存します。

1. **オーディオインターフェースが公式にASIOマルチクライアントに対応している場合**(RME、一部のFocusrite等)
   - CueStageの「設定」にある「オーディオデバイス」でそのASIOデバイスを選択する
   - Reaper側の `オプション > 環境設定 > デバイス` でも同じASIOデバイスを選択する
   - CueStageの「設定」にある「出力」で使うステレオペアを選ぶ。ReaperがCH5-6のときは **CH3-4** を選ぶと、CueStageはその2チャンネルだけを開いて出力する
   - Reaperのトラックの入力を、CueStageが出力しているチャンネルに設定する
2. **インターフェースがマルチクライアント非対応の場合**
   - [ASIO4ALL](https://asio4all.org/) や [FlexASIO](https://github.com/dechamps/FlexASIO) などの共有(マルチクライアント)ASIOドライバをインストールする
   - CueStageとReaperの両方で、そのASIO4ALL/FlexASIOデバイスを選択する
   - ASIO4ALLの設定パネルで、実際の物理出力へのルーティングを確認する
   - Reaper側のトラック入力を、CueStageの出力チャンネルに合わせる
3. どうしても共有できない場合の代替手段として、[VB-Audio Virtual Cable](https://vb-audio.com/Cable/) 等の仮想オーディオデバイスを使う方法もあります。CueStageの出力先を仮想ケーブルの入力に、Reaperの入力トラックを仮想ケーブルの出力に設定してください。

## GitHubにアップロードする際の注意

- `build/` と `dist/` は `.gitignore` で除外済みです(JUCE本体は初回ビルド時に自動ダウンロードされるため、リポジトリに含める必要はありません)
- **ASIO SDKは絶対にリポジトリに含めないでください**(Steinbergのライセンスで再配布が禁止されています)。SDKは各自でダウンロードし、ビルド時に `-DCUESTAGE_ASIO_SDK_PATH` で指定する運用にしてください
- JUCEはデュアルライセンス(GPLv3 / 商用)です。プライベートリポジトリでの個人利用は問題ありませんが、アプリを公開・販売する場合はJUCEのライセンス条件を確認してください
- インストーラ作成に使用しているInno Setupは、非商用利用は無料です

## プロジェクトファイル形式について

`.cuestage` ファイルはJSON形式のテキストファイルです。各キューのオーディオファイルパスは**絶対パス**で保存されます。
プロジェクトファイルを別のPCに移動する場合は、オーディオファイルも同じパスに配置するか、キューを再登録してください。

## ディレクトリ構成

```
CueStage/
  CMakeLists.txt        # CMakeビルド設定(JUCEをFetchContentで取得)
  build_with_asio.bat   # ASIO対応ビルドを実行するスクリプト
  build_installer.bat   # ビルド+インストーラ作成を実行するスクリプト
  installer/
    CueStage.iss        # Inno Setup用インストーラ定義
  Source/
    Main.cpp             # アプリケーションのエントリーポイント
    AppLookAndFeel.h      # ダークテーマの外観設定
    MainComponent.*       # メイン画面(ツールバー・キーボードショートカット・自動継続制御)
    Cue.*                 # 1キュー分のデータモデル
    CueList.*             # キュー一覧の管理
    AudioEngine.*         # オーディオデバイス管理・複数キュー同時再生
    LoudnessAnalyzer.*    # ITU-R BS.1770-4 準拠のラウドネス解析・バックグラウンドキャッシュ
    CuePlaybackVoice.*    # 1キューの再生・フェード処理
    CueListComponent.*    # キュー一覧テーブルUI
    CueEditorPanel.*      # キュー編集パネルUI
    WaveformDisplay.*     # 波形表示UI
    AudioSettingsDialog.* # オーディオデバイス設定画面
    ProjectFile.*         # プロジェクトファイルの保存・読込
    WindowsMediaFoundationAudioFormat.*
                          # M4A/MP4/AAC読み込み用(Windows Media Foundationを使った独自AudioFormat)
```

## 設計上のメモ

- オーディオコールバック内で例外を投げる設計は避け、エラーはログ出力(`juce::Logger::writeToLog`)とユーザー向けダイアログで通知しています。これはリアルタイムオーディオ処理において例外送出が不安定動作の原因になり得るためです。
- キューの再生・フェード処理は `CuePlaybackVoice` が担当し、`AudioEngine` が `juce::MixerAudioSource` を使って複数の再生ボイスを合成しています。
- ファイル読み込み(特にMP3/M4Aなど圧縮音声のデコード)はリアルタイムのオーディオコールバックスレッドで行わず、`AudioEngine` が保持する専用の先読み用バックグラウンドスレッド(`juce::TimeSliceThread`)上で行っています。
- WAV/AIFF/MP3はJUCE標準機能で読み込んでいますが、M4A/MP4/AACはJUCE標準では読み込めないため、Windows Media Foundation APIを直接呼び出す独自の`WindowsMediaFoundationAudioFormat`を実装して対応しています(Windows専用)。
- `.opus` は libogg / libopus / libopusfile でデコードします。再生サンプルレートは Opus の仕様どおり 48 kHz です。
- MP3の読み込みにはJUCE組み込みのソフトウェアデコーダ(`JUCE_USE_MP3AUDIOFORMAT`)を使用しています。MP3の特許は2017年に失効済みですが、JUCEの流儀として明示的なオプトインが必要になっているため、CMakeLists.txtでこのフラグを有効化しています。
- 自動継続は「自然に再生し終わったかどうか」で判定しています。停止操作(`CuePlaybackVoice::fadeOutAndStop`)で終了した場合はフラグで区別し、次のキューへは進みません。待機キュー(ファイル未設定のキュー)はオーディオ処理を介さず、`AudioEngine`内のタイマーで終了時刻を監視しています。
- キーボードショートカットはJUCEの`ApplicationCommandManager` / `KeyPressMappingSet`で管理し、割り当て変更UIにはJUCE標準の`KeyMappingEditorComponent`を使用しています。割り当ての変更は即座に`%APPDATA%\CueStage\keyMappings.xml`へ保存されます。
