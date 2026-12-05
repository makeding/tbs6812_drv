## tbs6812_drv

ISDB-T/ISDB-S/ISDB-S3対応Linux向けTBS6812 a.k.a. PT4Kドライバ

DVB-S/S2の選局は実験的な実装です。周波数は衛星IF (kHz)、シンボルレートはsymbols/sで指定し、LNBの電源・偏波・バンド切替は外部で行ってください。実機でのロックとTS出力の確認が必要です。

スカパー！プレミアムサービス光は衛星のDVB-S2ではなく、地上波入力のJ.83B（`SYS_DVBC_ANNEX_B`、5.6 Msym/s）で受信します。こちらも実験的な実装です。
ISDB-C（`SYS_DVBC_ANNEX_C`）の復調は実験的です。TSMF をそのまま出力し、個別 TS の選択は行いません。受信信号を用いたロック・出力検証が必要です。
DVB-C（`SYS_DVBC_ANNEX_A`、6/7/8 MHz）の復調は実験的で、7/8 MHz のチューナー設定は Sony 同系機種の値を参照しています。受信信号を用いたロック・TS 出力検証が必要です。

カーネルモジュールのビルド環境を構築後、dkmsでインストールします。

```sh
sudo cp -a ./ /usr/src/tbs6812_drv-0.2.0
sudo dkms add tbs6812_drv/0.2.0
sudo dkms autoinstall tbs6812_drv/0.2.0
```

DVBデバイスとして見えるのでdvb-toolsなどを導入するとストリームを得ることができます。

```sh
dvbv5-zap -a 0 -c default-channels.conf defaultTLV -r -P -o defaultTLV.mmts
dvbv5-zap -a 0 -c default-channels.conf defaultTS -r -P -o defaultTS.ts
```

recdvbのfork <https://github.com/otya128/recdvb> を用いるとストリームIDを指定してストリームを得ることができます。

```sh
# デフォルトTLV (ISDB-S3)を受信
recdvb --dev 0 0xb110 - defaultTLV.mmts
# デフォルトTS (ISDB-S)を受信
recdvb --dev 0 0x40f1 - defaultTS.ts
# 地上波の物理26chを受信
recdvb --dev 0 26 - terr-26ch.ts
```

### 仕様

`DELIVERY_SYSTEM = ISDBS`かつ`STREAM_ID`が8未満のときISDB-Sの相対TS番号で選局されます。

`DELIVERY_SYSTEM = ISDBS`かつ`STREAM_ID`の下位16ビット部の上位4ビットが0xbまたは0xcのとき (0xbXXX, 0xcXXX) ISDB-S3のストリームIDで選局、それ以外のときISDB-SのTSIDで選局されます。
