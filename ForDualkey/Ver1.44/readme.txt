Wifi_Rig_CW クライアント  M5Stack Chain DualKey 版  Ver1.44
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
ファイル: Clie_ChainDualKey_v1.44.bin  (書き込みアドレス 0x0)
M5Stack の WebBurner (https://burner.m5stack.com) か M5Burner で「Wifi_Rig_CW」を検索して書き込みます。

書き込みモードにする方法:
  USB ケーブルを抜き、右のキーを押したまま PC につないでから、キーを離します。
  ※ Ver1.44 は USB シリアルとして見えないので、次に書き込むときも毎回この操作が必要です。
  ※ 書き込むと、保存していた Wi-Fi の設定と速度・パドルの左右は消えます。
書き終わったら、USB ケーブルを抜き差ししてください。

━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
●使い方 (USB モード)
━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
1. キーを押さずに、USB ケーブルでスマホにつなぎます。LED がオレンジに点滅します(アプリ待ち)。
2. Wifi_Rig_CTRL を開き、リグに接続します。LED が緑になれば使えます。
3. 左のキーが長点(青)、右のキーが短点(緑)です。待機中は LED が消えます。
   内蔵キーヤーは Iambic Mode A です。速度(5〜99 WPM)と左右の入れ替えはアプリから変えられます。

※ LED が緑になる前に右のキーを押すと、Wi-Fi モードに切り替わります(下の「モードの切り替え」)。
※ アプリの画面に「BLE Keyer」「BLE Delay」と出ることがありますが、USB でつながっています。
※ 最初はダミーロードか最小出力で試してください。

━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
●モードの切り替え (電源を入れてから10秒以内。選んだモードは保存されます)
━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
  左のキー              USB モード
  右のキー              Wi-Fi モード
  本体ボタン 1秒以上    USB / Wi-Fi の切り替え
  本体ボタン 短押し     (Wi-Fi モード) Wi-Fi プロファイルの切り替え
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
  G0   右のキー(短点)      G17  左のキー(長点)
  G41  本体ボタン          G21  LED データ ([0]=左, [1]=右)
  G40  LED 電源 (HIGH=ON)

ソースコードは ソースコード/Ver1.44_DualKey/ にあります。Visual Studio Code + PlatformIO でビルドしてください。

━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
English
━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
Wifi_Rig_CW client for M5Stack Chain DualKey, Ver1.44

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
- Unplug the USB cable, hold the RIGHT key, plug it into the PC, then release the key.
- Do this every time: Ver1.44 does not show up as a serial port.
- Flashing erases the saved Wi-Fi settings, speed and paddle swap. Unplug and replug USB afterwards.

Using it (USB mode)
1. Connect to the phone without pressing any key. The LEDs blink orange (waiting for the app).
2. Open Wifi_Rig_CTRL and connect to the rig. Green LEDs mean it is ready.
3. Left key = dah (blue), right key = dit (green). The LEDs are off while idle.
   Built-in Iambic Mode A keyer. Speed (5-99 WPM) and paddle swap are set in the app.
Pressing the RIGHT key before the LEDs turn green switches to Wi-Fi mode.

Changing mode (within 10 seconds of power-on, saved)
- Left key: USB mode / Right key: Wi-Fi mode
- Main button, 1 second or longer: toggle USB / Wi-Fi
- Main button, short press (Wi-Fi mode): next Wi-Fi profile

Notes
- The app may show "BLE Keyer" or "BLE Delay" even though the link is USB.
- Please start with a dummy load or minimum power.
- The default Wi-Fi mode SSID is RemoteKeyer-AP. To change it, edit fallbackProfile in the source and rebuild.
