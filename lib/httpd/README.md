# lib/httpd — lwIP httpd を Windows 上で開発するためのホストビルド

Pico SDK に同梱された lwIP のソースをそのまま使い、HTTP サーバー
（`src/httpd.cpp` の CGI/SSI ハンドラと `content/` のページ）を **PC 上で** ビルド・実行するための環境です。
Pico に書き込まずに WebUI を高速にイテレーションできます。

パケットは lwip-contrib の win32 `pcapif` ポート（WinPcap/Npcap）を通して
**Microsoft KM-TEST ループバックアダプタ**（PC 内だけの仮想セグメント）に流れます。
物理 LAN には一切出ないため、サーバーには **この PC からしかアクセスできません**
（＝ localhost 限定）。DHCP サーバーが無いセグメントなので、両側とも静的 IP を使います。

## 仕組み

- **lwIP 本体**: `${PICO_SDK_PATH}/lib/lwip`（Pico の firmware ビルドと同一ソース）
- **SDK の場所解決**: プロジェクトルートの `pico_sdk_import.cmake` を再利用（`PICO_PLATFORM=host` でネイティブビルド）
- **ネットワーク**: lwip-contrib `ports/win32/pcapif.c`
- **fsdata**: `makefsdata`（lwIP 付属ツール）を自前ビルドし、`content/` から `fsdata_content.c` を生成
- **ハンドラ共有**: `src/httpd.cpp` / `src/httpd.h` を Pico ビルドと共有

## 前提

### 1. WpdPack（開発用ヘッダ + import ライブラリ）

`third_party/WpdPack` に置きます。**存在しなければ configure 時に自動でダウンロード・展開されます**
（`WpdPack_4_1_2.zip`）。`third_party/` は git 管理外なので、別マシンでも初回ビルドで自動セットアップされます。

### 2. Npcap ランタイム（実行時に必須・別途インストール）

WpdPack はビルド用の import ライブラリだけを提供します。**実行**には `wpcap.dll` / `packet.dll` の
本体が必要で、これは [Npcap](https://npcap.com/)（または旧 WinPcap）をインストールすると入ります。

- Npcap インストール時に **「WinPcap API 互換モード」** を有効にすること。
- パケットキャプチャのため **管理者権限** で実行すること。

未インストールだと起動時に `packet.dll: cannot open shared object file` で落ちます。

### 3. KM-TEST ループバックアダプタ（サーバーを載せる仮想 NIC）

デバイスマネージャー →「操作」→「レガシ ハードウェアの追加」→
「ネットワーク アダプター」→ Microsoft →「Microsoft KM-TEST Loopback Adapter」で作成します。

作成したら、その仮想アダプタに **ゲートウェイと同じ静的 IP** を割り当てます（管理者 PowerShell）。
`lib/httpd/lwipcfg.h` の `HTTPD_HOST_GW`（既定 `192.168.7.1`）に一致させること。

```powershell
# アダプタ名/ifIndex は Get-NetAdapter で確認（例では "イーサネット 8" / ifIndex 55）
New-NetIPAddress -InterfaceIndex 55 -IPAddress 192.168.7.1 -PrefixLength 24
```

これで Windows は `192.168.7.0/24` をこの仮想アダプタ経由でルーティングし、
サーバー（`192.168.7.2`）へ到達できます。

## ビルド

```sh
cd lib/httpd
cmake -S . -B build -G Ninja
cmake --build build
```

生成物:

- `build/httpd_host.exe` — HTTP サーバー本体
- `build/makefsdata.exe` — fsdata 生成ツール（ビルド中に自動実行）

## 実行

```sh
./build/httpd_host.exe      # 管理者権限で
```

1. 起動時に利用可能なネットワークアダプタが番号付きで一覧表示されます。
2. `Microsoft KM-TEST Loopback Adapter` の番号を [lwipcfg.h](lwipcfg.h) の
   `PACKET_LIB_ADAPTER_NR` に設定（既定 `7`。順番が違えば合わせる）。
3. 再ビルド・再実行すると `netif up: http://192.168.7.2/` を表示。
4. **この PC の** ブラウザで `http://192.168.7.2/` にアクセス。

## 設定ファイル

- [lwipopts.h](lwipopts.h) — ホスト向け lwIP 設定（`NO_SYS=1`、DHCP 無効、httpd の CGI/SSI 有効。Pico 用の `../../opts/lwipopts.h` とは別物）
- [lwipcfg.h](lwipcfg.h) — 使用アダプタ番号 / 静的 IP（`HTTPD_HOST_IP` / `_NETMASK` / `_GW`）/ 仮想 netif の MAC アドレス

## 制限・メモ

- 現状は **プレーン HTTP のみ**。HTTPS（mbedTLS）は無効化しています。
- ホストコンパイラは Pico SDK が選ぶネイティブ Clang。lwIP 側は `-Werror` を警告に降格しています
  （win32 ポートの `#pragma pack` が Clang の `-Wpragma-pack` に触れるため）。
