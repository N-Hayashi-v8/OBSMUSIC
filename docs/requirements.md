# 要件メモ

ユーザーの箇条書き（2026-11-19）をそのまま整理したもの。まだ増える予定。

## 困りごと

1. Discord でゲーム配信とBGM共有をするとき、次の設定が全部わかりづらく面倒。簡単にできるようにしたい。
   - モニタースピーカーに空のサウンドデバイスを設定する（音が二重にならないようにするため）
   - 画面をいい感じに切り貼りする
   - プレビュー画面をフルスクリーンで出す
2. 画面に曲名を出すとき、YouTube Music の画面を切り貼りすると横の比率が変わって面倒。

（2026-11-20 追記）1 の「画面の切り貼り」と 2 は、曲名カードを作った時点で困りごとが消えた（利用者の回答）。作らない。

## 前提（回答済み）

- 配信は Discord の Go Live。
- 音が二重になるのは、OBS が拾った音と、同じ音が直接スピーカーから鳴るため。OBS に拾わせる音は仮想デバイスに流す必要がある。
- 空のデバイスは VB-CABLE ではなく Yamaha SYNCROOM Driver。OBS のモニタリングデバイスにこれを指定している（スクリーンショットで確認）。

## 現状の設定（2026-11-19 回答）

- OBS: 設定 → 音声 → モニタリングデバイス = ライン (Yamaha SYNCROOM Driver (WDM))
- 音源「ウィンドウキャプチャ2」: 音声モニタリング有効、トラック1〜6
- Discord: アプリの音声を拾う形
- 現状でおおむね満足。困りごとは、YouTube Music のブラウザアプリを取得できなくなることがある点。

- 「ウィンドウキャプチャ2」は映像と音の両方の取り込みに使っている。
- 取得できなくなったときは、毎回このソースのウィンドウを YouTube Music に選び直している。
- 他の人も使えるように、アプリとして配布したい（ゲーム中の BGM 共有を、他の人にもできるようにしたい）。

## 調べたこと（obs-websocket 公式 protocol.md、2026-11-19）

- あるもの: GetInputList, GetInputSettings, SetInputSettings, GetInputPropertiesListPropertyItems, SetInputAudioMonitorType, OpenSourceProjector, OpenVideoMixProjector。
- ないもの: OBS 全体のモニタリングデバイスを変える要求。ここは自動化できず、利用者が一度手で設定する前提になる。
- 各要求の項目は未読。実装前に該当部分を読む。
- 「取得できなくなる」原因がウィンドウタイトルの変化かどうかは未確認。

## 音声の診断（実装済み、読むだけ）

- `dotnet run -- audio` で、OBS のモニタリングデバイスと各入力のモニタリング設定、Windows の再生デバイスを並べる。モニタリングが既定のデバイスなら、二重に聞こえると知らせる。
- モニタリングデバイスは obs-websocket から読み書きできないので、`%APPDATA%\obs-studio\user.ini` の `ProfileDir` と、そのプロファイルの `basic.ini` の `MonitoringDeviceId` / `MonitoringDeviceName` を読んでいる。OBS 起動中に書いても反映されない見込みなので、書き換えはしない。
- 入力ごとのモニタリング設定（NONE / MONITOR_ONLY / MONITOR_AND_OUTPUT）は obs-websocket で読み書きできる。診断では読むだけ。
- 本人の環境では、ゲームと BGM の入力が MONITOR_AND_OUTPUT、モニタリングデバイスが SYNCROOM。

## モニタリング設定の書き換え（実装済み）

- `dotnet run -- monitor 入力名 none|monitor|both` で、入力のモニタリング設定を変える（monitor はモニターのみ、both はモニターと出力）。すでに同じ値なら何もしない。
- 動作確認は、音のない入力（notion1）で none → monitor → none と往復して行った。none には戻せた。
- 気になる点: monitor を設定した直後の読み戻しが MONITOR_AND_OUTPUT だった（OBS の画面が「有効にする」の1つのチェックになっていることと関係がありそうだが、原因は未確認）。monitor を使う前に確かめる。
- モニタリングデバイスは書き換えない（上の「音声の診断」を参照）。

## 方針転換: OBS プラグインにする（2026-11-20）

- 理由: 毎回アプリを起動する手間をなくし、OBS を開けば使える形にしたい。配布も、プラグインを入れるだけで済ませたい。
- 目的は C# の習得ではなく、Claude Code を使った学習（利用者の回答）。このため言語は C/C++ に変える。
- 単体アプリ（src/ObsMusic）は試作として残す。曲名表示（SMTC の読み取り）と音声の診断は、プラグインでの作り方を決めるときの参考にする。
- 期待できること（未確認）: プラグインなら、obs-websocket にない「OBS 全体のモニタリングデバイスの変更」ができる可能性がある。libobs の公開関数を調べて確かめる。
- 環境の確認結果: OBS Studio 33.0.1、Visual Studio 2022 Build Tools（MSVC 14.44、CMake、Ninja）が入っている。公式 obs-plugintemplate の Windows 要件は Visual Studio 17 2022 と Windows SDK 10.0.22621。SDK の有無は未確認。
- 公式のビルド手順: `cmake --preset windows-x64` → `cmake --build --preset windows-x64`。設定時に OBS の依存ファイルをダウンロードする（量は未確認）。

## 未確認

- 取得できなくなる原因（ウィンドウタイトルが曲ごとに変わるためか）
- 配布時に空のデバイスをどう用意してもらうか

## プラグインのビルド（2026-11-20）

- `plugin/` に公式 obs-plugintemplate を取得した（.git は外した。取得元は github.com/obsproject/obs-plugintemplate）。
- Windows SDK が 10.0.26100 だけなので、`plugin/CMakePresets.json` の `version=10.0.22621` を `10.0.26100` に変えた。これで設定とビルドが通った。
- 手順（cmake は VS Build Tools 同梱）: `cmake --preset windows-x64` → `cmake --build --preset windows-x64`。設定に約2分かかる（OBS 31.1.1 のソースと依存ファイルを取得してビルドする）。
- 結果: 空のプラグイン `plugin/build_x64/RelWithDebInfo/plugintemplate-for-obs.dll` ができた。OBS への読み込みは未確認。
- 注意: テンプレートの対象は OBS 31.1.1。手元の OBS は 33.0.1。

## プラグインの読み込み確認（2026-11-20）

- 結果: OBS 33.0.1 のログに `plugin loaded successfully (version 1.0.0)` が出た。テンプレート（31.1.1 対象）のまま 33.0.1 で読み込める。
- 置き場所: Windows でユーザーが入れるプラグインは `C:\ProgramData\obs-studio\plugins\<名前>\bin\64bit\<名前>.dll`（データは同じ階層の `data\`）。`%APPDATA%\obs-studio\plugins` は探されない（OBS 31.1.1 のソース OBSBasic.cpp で確認）。
- 気になる点: ログに `Failed to load 'en-US' text for module` が出る。ロケールの置き場所の問題と思われるが、原因は未確認（動作には影響しない）。

## プラグインで曲名を読む（2026-11-20）

- `plugin/src/nowplaying.cpp`: 別スレッドで 2 秒ごとに SMTC を読み、曲が変わると OBS のログに `now playing: 曲名 / アーティスト` を出す。C++/WinRT（Windows SDK 同梱）で書き、新しい依存は入れていない。`CMakeLists.txt` に `windowsapp` のリンクを足した。
- 確認: OBS 33.0.1 で、YouTube Music の曲が変わるたびにログへ出た（日本語も文字化けなし）。
- 制限: 「現在のセッション」1つだけを見る（試作と同じ）。
- 次: 読んだ曲を OBS の画面に出す。案は、プラグインが小さな HTTP サーバを持ち、試作の index.html をそのまま配って、OBS のブラウザソースで開く。決めてから作る。
- 更新手順: OBS が dll を使用中だと上書きできない。OBS を閉じてから、ビルドした dll を `C:\ProgramData\obs-studio\plugins\obsmusic\bin\64bit\` に入れる（名前の変更前は plugintemplate-for-obs だった）。

## 曲名を描くソース（2026-11-20）

- 表示の方式は、プラグインが専用のソース「OBSMUSIC 曲名」（id: obsmusic_card）を登録し、自分で描く形に決めた（利用者の選択。サーバを使わず OBS の中で完結させるため）。
- `plugin/src/card.cpp`: 曲が変わったときだけ Direct2D と DirectWrite で 720×112 の絵（角丸の半透明の背景、曲名 28px 太字、アーティスト 20px、フォントは Yu Gothic UI）を描き、テクスチャで OBS に渡す。再生中でなければ透明。リンクに d2d1、dwrite、windowscodecs を足した（どれも Windows 標準）。
- 確認: OBS 33.0.1 で、ソースを追加すると表示された（利用者が確認）。
- 幅の自動調整（2026-11-20）: プロパティ「幅を曲名の長さに合わせる」（既定でオン）。DirectWrite で曲名とアーティストの幅を測り、長いほうに合わせる。「幅」は上限で、超える曲名は「…」で切れる。曲ごとにソースの幅が変わるので、右寄せや中央寄せで置くと左端がずれる。OBS で確認した（利用者）。
- プロパティ画面（2026-11-20）: フォント（書体・太字・斜体・大きさ）、幅、文字の色、背景の色（どちらも透明度つき）。大きさは曲名の文字で、アーティスト名・ジャケット・余白・高さは曲名 28 のときの寸法に比例させる。描画はソースごとの設定で、曲かプロパティが変わったときに std::async の別スレッドで行い、描画スレッドは受け取るだけ。OBS で変更が反映されることを確認した（利用者）。
- 見直しで見つけた2点（読み取りが一度の失敗で止まる、OBS の描画スレッドの中で絵を描いている）は直した。失敗はその回だけ飛ばし、絵は読み取りスレッドで描いて、ソースは受け取るだけにした。
- ジャケット: 試作と同じ寸法（余白 12、96×96、角丸 8、文字との間 16）で左に描く。正方形に中央で切り抜く。カードは 720×120 になった。OBS で表示を確認した（利用者）。当初は曲名が変わったときに1回だけ読んでいたが、2026-12-25 に毎回読むように直した（末尾の節）。
- C# の試作アプリのプロセスは止めた（利用者の了承）。
- 配布前に決めること: ライセンス（テンプレートは GPL-2.0）。
- 調べたい案: obs-browser のイベント送信を使えば、サーバなしで HTML/CSS の見た目にできるかもしれない（未確認）。

## プラグイン名の変更（2026-11-20）

- `plugin/buildspec.json` の name を `obsmusic`、displayName を `OBSMUSIC` にした。dll は `obsmusic.dll`、入れる先は `C:\ProgramData\obs-studio\plugins\obsmusic\`。
- author、website、email はテンプレートのまま（配布前に決める）。
- 古い `plugintemplate-for-obs` のフォルダは、同じソースが2つ登録されるのを避けるため消した。
- 確認: 名前の変更後も、シーンに置いたままの「OBSMUSIC 曲名」ソースが表示された（ソースの id は obsmusic_card のまま）。

## プラグインの音声の診断（2026-11-20）

- 調べたこと: libobs に `obs_set_audio_monitoring_device` / `obs_get_audio_monitoring_device` / `obs_enum_audio_monitoring_devices` がある。OBS の設定画面も内部でこれを使う。ただし保存は画面側がプロファイルの設定（Audio の MonitoringDeviceId / MonitoringDeviceName）に書いている。プラグインから保存するには obs-frontend-api の `obs_frontend_get_profile_config` を使う（未実装）。
- `plugin/CMakePresets.json` で `ENABLE_FRONTEND_API` をオンにした（OBS 付属の部品で、新しい外部の依存ではない）。
- `plugin/src/audio.cpp`: 「ツール → OBSMUSIC 音声の診断」。モニタリングデバイスと、音声のある入力ごとのモニタリング設定をメッセージボックスで出す。既定のデバイスでモニタリングしている入力があれば、二重に聞こえると注意する。読むだけ。
- 確認: 本人の OBS で、SYNCROOM と各入力の設定が出た（YouTubeMusic、デュエプレ、ワンピシム がモニターと出力）。
- 次: 空のデバイスを選んで設定・保存する画面。選ぶ画面には OBS 付属の Qt を使う見込み。配布先の人に空のデバイスをどう用意してもらうかは未定。

## モニタリングデバイスの設定画面（2026-11-20）

- 「ツール → OBSMUSIC モニタリングデバイスの設定」。`obs_enum_audio_monitoring_devices` の一覧（先頭に「既定」、id は default）から選ぶ。OK で `obs_set_audio_monitoring_device` で反映し、`obs_frontend_get_profile_config` の Audio / MonitoringDeviceName・MonitoringDeviceId に書いて `config_save_safe` で保存する（OBS の設定画面と同じ場所）。
- `plugin/CMakePresets.json` で `ENABLE_QT` をオンにした（OBS 付属の Qt。画面は QDialog と QComboBox）。
- 確認（利用者）: 既定に変えると二重に聞こえ、SYNCROOM に戻すと消えた。OBS の設定画面にも反映され、再起動後も残った。

## 空のデバイスなしで済ませる案の検証（2026-11-20）

- 仮想デバイスをプラグインから作るのは不可（オーディオドライバと、その署名が要る）。
- 試した案: モニタリングを既定のデバイスにし、Windows の音量ミキサーで OBS だけを音量 0 またはミュートにする。
- 結果（利用者が Go Live で確認）: どちらでも、受け取る側に BGM は聞こえなかった。Discord はミキサーで下げた後の音を拾うと考えられる。この案は使えない。
- 結論: 音の出ないデバイスは必要。配布先の人には、案内（VB-CABLE など）を出す方向で考える。
- 決定（利用者）: 案内は設定画面には入れず、配布ページで推奨する。設定画面は今のまま（一覧から選ぶだけ）。

## VB-CABLE で試した結果（2026-11-20）

- 配布ページで勧める VB-CABLE を、本人の PC に入れて試した。
- 公式: https://vb-audio.com/Cable/ （寄付制で、使うだけなら無料）。手順は、VBCABLE_Driver_Pack46.zip を展開し、セットアップを管理者として実行し、再起動する。
- 入れると再生デバイスに「CABLE Input」が増える。「ツール → OBSMUSIC モニタリングデバイスの設定」でこれを選び、OBS で問題なく動くことを確認した（利用者）。
- Discord の Go Live でも、受け取る側に BGM が届いた（利用者が確認）。VB-CABLE で配布先の人も同じ使い方ができる。
- 配布ページに書くこと（案）: VB-CABLE の入手先と入れ方、OBS で選ぶデバイス名「CABLE Input」、既定の再生デバイスが切り替わったら戻すこと。

## 配布の準備（2026-11-20）

- ライセンス: GPL-2.0 以降。libobs と obs-frontend-api は GPL2 以降で例外条項がない、という OBS フォーラムの回答による（公式の方針ページは見つからなかった）。ルートに LICENSE を置いた。
- 公開: 今のリポジトリ（N-Hayashi-v8/OBSMUSIC）を公開し、Releases に zip を置く（利用者の決定）。コミット履歴の作者情報（本名とメール）も公開されることは説明済み。
- 作者名は N-Hayashi-v8。`plugin/buildspec.json` の version を 0.1.0、website をリポジトリの URL、email を空にした。dll のバージョン情報に反映される。
- 配布ページはルートの README.md。入れ方、VB-CABLE の推奨、使い方、制限、ビルド方法、ライセンスを書いた。
- 配布物: `plugin/release/obsmusic-0.1.0-windows-x64.zip`（`obsmusic/bin/64bit/obsmusic.dll`、`obsmusic/data/locale/en-US.ini`、`obsmusic/LICENSE`）。zip は git に入れない。

## 公開（2026-11-20）

- リポジトリ N-Hayashi-v8/OBSMUSIC を公開にした（利用者の了承）。説明文も設定した。
- Release v0.1.0 を作り、`obsmusic-0.1.0-windows-x64.zip` を置いた: https://github.com/N-Hayashi-v8/OBSMUSIC/releases/tag/v0.1.0
- Release のページで、Assets がリリースノートの下にあることを確かめた。Assets には GitHub が自動で付ける「Source code」の zip と tar.gz も並ぶ。
- README は、IT や GitHub に慣れていない人向けに推敲し、Go Live、ダウンロードの手順、ProgramData の開き方を足した。説明していないままの語: OBS の「ソース」、zip の展開、既定の再生デバイスの変え方、GPL。

## 1つ前の曲のジャケットが出る不具合（2026-12-25）

- 症状: 曲が変わっても、1つ前の曲のジャケットが表示される（利用者の報告、v0.1.0）。
- 原因: 曲名が先に変わり、ジャケットが遅れて差し替わる。ジャケットは曲名が変わったときに1回だけ読んでいたので、古い画像のままになっていた。直した版のログで、同じ曲名のままジャケットだけが 2 秒後に差し替わった例（16673 → 24558 バイト）を確かめた。
- 直し方: 2 秒ごとにジャケットも読み、曲名が同じでも画像が変わっていれば描き直す。曲が変わった直後は、数秒だけ前のジャケットが出ることがある。
- ログの「now playing」にジャケットのバイト数を足した。同じ曲名の行が続けて出れば、ジャケットが遅れて届いたとわかる。
- ビルドして本人の PC に入れた。OBS でジャケットが合うことを確認した（利用者）。
- 修正版を Release v0.1.1 として公開した（利用者の了承）: https://github.com/N-Hayashi-v8/OBSMUSIC/releases/tag/v0.1.1
