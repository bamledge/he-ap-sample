# ESP32-C5 HE SoftAP

ESP32-C5を2.4 GHzまたは5 GHzのWi-Fi 6（802.11ax / HE20）SoftAPとして
動作させるESP-IDFプロジェクトです。従来端末との互換性を保つため、2.4 GHzは
`802.11b/g/n/ax`、5 GHzは`802.11a/n/ac/ax`の混在モードです。HE対応端末は
接続時に802.11axを選択します。

ESP32-C5は同時デュアルバンドには対応しません。SoftAPが使用するバンドを
`menuconfig`でどちらか一方に切り替えます。

## 必要なもの

- ESP32-C5搭載ボード
- ESP-IDF v5.5以降

ESP32-C6は802.11axのSTAには対応しますが、802.11ax SoftAPには対応しないため、
このプロジェクトの対象外です。

## ビルドと書き込み

ESP-IDFの環境を有効化してから実行します。

```sh
idf.py set-target esp32c5
idf.py menuconfig
idf.py build
idf.py -p /dev/ttyUSB0 flash monitor
```

バンド、SSID、パスワード、チャンネル、最大接続数は、`menuconfig` の
`HE SoftAP configuration` で変更できます。初期値は次のとおりです。

| 項目 | 初期値 |
|---|---|
| SSID | `ESP32-C5-HE-AP` |
| Password | `he-softap` |
| Band | `5 GHz` |
| Channel | `36` |
| AP address | `192.168.4.1` |

5 GHzを選んだ場合は、SoftAPで使用可能な非DFSチャンネル36、40、44、48から
選択できます。初期値は36です。

起動ログの `11ax=enabled` で、APインターフェースのプロトコルビットマップに
802.11axが設定されたことを確認できます。実際の接続方式は、HE対応クライアント側の
接続情報または無線パケットキャプチャでも確認してください。
