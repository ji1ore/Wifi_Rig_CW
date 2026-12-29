Wifi_Rig_CW クライアント  M5Stack ATOM S3 Lite 版  Ver1.44
JI1ORE  2026/12/29
━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━

★ USB でスマホにつなぐには、アプリ Wifi_Rig_CTRL v5.02 以降が必要です。
   v5.00 以前のアプリや BLE で使う方は、Ver1.43 のままお使いください。
   F2A Keyer アプリは、まだ Ver1.44 に対応していません。

━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
●Ver1.44 の変更点
━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
・スマホとの USB 接続を USB MIDI に変えました。iPhone / iPad も USB ケーブルでつながります。
  iPhone / iPad / Android とも同じファームウェアで、USB の方式を選ぶ必要はありません。
・BLE、USB シリアル(CDC)、USB-NCM は廃止しました。必要な方は Ver1.43 を使ってください。
・書き込んだ直後は USB モードで起動します。
・Wifi_Rig_CW 同士を Wi-Fi でつなぐ使い方は、そのまま残しています。
・サーバーのファームウェアに変更はありません(お使いのサーバーをそのまま使えます)。

━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
●書き込み
━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
ファイル: Clie_M5AtomS3Lite_v1.44.bin  (書き込みアドレス 0x0)
M5Stack の WebBurner (https://burner.m5stack.com) か M5Burner で「Wifi_Rig_CW」を検索して書き込みます。

書き込みモードにする方法:
  PC につなぎ、横のリセットボタンを約2秒押して離します(LED が緑に光ります)。
  ※ Ver1.44 は USB シリアルとして見えないので、次に書き込むときも毎回この操作が必要です。
  ※ 書き込むと、保存していた Wi-Fi の設定は消えます。
書き終わったら、USB ケーブルを抜き差ししてください。

━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
●使い方 (USB モード)
━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
1. 縦振れ電鍵(またはエレキーの出力)を G6 と GND につなぎます。
2. USB ケーブルでスマホにつなぎます。LED がオレンジに光り、約10秒後から点滅します(アプリ待ち)。
3. Wifi_Rig_CTRL を開き、リグに接続します。LED が薄い青になれば使えます。
   キーを押している間は明るい青になります。
※ 内蔵キーヤーはありません。パドルを直接つなぐことはできません。
※ キーを3秒以上押し続けると、安全のため自動で OFF になります。
※ アプリの画面に「BLE Keyer」「BLE Delay」と出ることがありますが、USB でつながっています。
※ 最初はダミーロードか最小出力で試してください。

━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
●モードの切り替え (電源を入れてから10秒以内。選んだモードは保存されます)
━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
  ボタン 1秒以上        USB / Wi-Fi の切り替え
  ボタン 短押し         (Wi-Fi モード) Wi-Fi プロファイルの切り替え
  ※ USB モードでアプリとつながった後は切り替えられません。スマホから外し、電源を入れ直して操作します。

Wi-Fi モードの接続先は、初期値では SSID「RemoteKeyer-AP」です。
変える場合は、ソースコードの fallbackProfile を書き換えてビルドしてください。

━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
●つながらないとき
━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
・LED がオレンジの点滅のまま: アプリが v5.02 以降か確認し、挿し直します。
  だめならアプリを起動し直してください。充電専用ケーブルではつながりません。
・LED がオレンジ以外で点滅: Wi-Fi モードです。上の操作で USB モードに戻します。

━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
●ピン配置
━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
  G6   電鍵 (GND に落とすと ON)
  G38  補助キー (GND に落とすと ON)
  G2   外付け LED (WS2812B。Wi-Fi モードで補助キーを使うときだけ点灯)
  G35  本体 LED             G41  本体ボタン

ソースコードは ForM5StackS3Lite/v1.44/ソースコード/Client/ にあります。Visual Studio Code + PlatformIO でビルドしてください。

━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
English
━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
Wifi_Rig_CW client for M5Stack ATOM S3 Lite, Ver1.44

* USB connection to a phone needs the Wifi_Rig_CTRL app v5.02 or later.
  If you use app v5.00 or older, or BLE, stay on Ver1.43.
  The F2A Keyer app does not support Ver1.44 yet.

What's new
- The USB link is now USB MIDI. iPhone and iPad work over a USB cable too.
  One firmware for iPhone, iPad and Android, with no USB type to choose.
- BLE, USB serial (CDC) and USB-NCM have been removed. Use Ver1.43 if you need them.
- Starts in USB mode after flashing.
- Linking two Wifi_Rig_CW units over Wi-Fi still works as before. The Server firmware is unchanged.

Flashing (write to 0x0)
- Connect to the PC, hold the side reset button for about 2 seconds and release it (green LED).
- Do this every time: Ver1.44 does not show up as a serial port.
- Flashing erases the saved Wi-Fi settings. Unplug and replug USB afterwards.

Using it (USB mode)
1. Connect a straight key (or the output of an electronic keyer) between G6 and GND.
2. Connect to the phone. The LED turns orange and starts blinking after about 10 seconds (waiting for the app).
3. Open Wifi_Rig_CTRL and connect to the rig. Dim blue = ready, bright blue = key down.
There is no built-in keyer, so a paddle cannot be connected directly.
The key is released automatically after 3 seconds of continuous key-down.

Changing mode (within 10 seconds of power-on, saved)
- Button, 1 second or longer: toggle USB / Wi-Fi
- Button, short press (Wi-Fi mode): next Wi-Fi profile

Notes
- The app may show "BLE Keyer" or "BLE Delay" even though the link is USB.
- Please start with a dummy load or minimum power.
- The default Wi-Fi mode SSID is RemoteKeyer-AP. To change it, edit fallbackProfile in the source and rebuild.
