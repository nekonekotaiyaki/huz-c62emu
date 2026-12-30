# huz-c62emu

Huz on HuC62 chipset Emulation System

## 使命

**HuC62 チップセットを、未来に残す。**
世界中にいる、未来の誰かに預けるために、手元にある資料から、できるだけ当時の設計を復元する。
資料から読み取れたブロック構成・信号・タイミングを、コードの構造と名前に残し、
このコードを読めば、当時のチップセットがどう作られていたかを辿れるようにする。

### 復元の姿勢

- これは**手元にある資料から読み取れた範囲の復元**であり、公式の設計情報ではない。
- 資料で確認できていない部分は推測で補っている。そうした箇所は、コメントに `CAUTION` と書いて区別する。
- 実機での検証は、最後にまとめて行う。確認できた内容は、あとから更新していく。
- 間違いや抜けを見つけた人は、直してほしい。

## 設計方針

### 1. 実機の構造に寄せる

- クラス名は実機の資料の名前に合わせる(例: VD バスセレクタ → `c6261::VdcBusSelector`)。
- 各チップは単体で扱える形にする。例: `c6270`(PC Engine と共通)は、PC-FX 側のバスやセレクタを知らない。
  接続のための部品は、つなぐ側(`c6261`)に置く。
- 公開インターフェースは、実機のそのブロックの「ピン」に対応させる。
- 資料の図のどの信号に当たるかを、コメントに書く。

### 2. 「当時の設計」と「見せるための近道」を分ける

| 層 | 例 | 方針 |
|---|---|---|
| 当時の設計を残す層 | チップ、バス、セレクタ、割り込み線、レジスタ、タイミング | 実機の構造・名前・信号に合わせる。FPGA 化の元になる |
| 見せるための近道の層 | GPU のドットバッファ描画(`SupRasterizer`、`AurRasterizer`、`NtVdcSelector`、`NtVce`) | 表示のための近道。実機のドットクロックごとの動作とは別物と割り切る |

### 3. ディレクトリ構成と依存の向き

エミュレータそのものを、プラットフォームや描画 API から切り離すために、層を分けている。

| ディレクトリ | 役割 |
|---|---|
| `emu/` | エミュレータそのもの。チップのロジックとタイミング。プラットフォームにも描画 API にも依存しない |
| `interface/` | `emu` と他の層をつなぐインターフェース。実行の中身は、ここを通してつなぐ |
| `devices/` | エミュレータのデバイスの実装層。プラットフォームや描画 API を使うため、`emu` から切り離してある |
| `render/` | 描画まわり。現在は Direct3D 12 で作っている |
| `platform/` | エミュレータの実行層(ウィンドウ、入力、音声出力など)。現在は SDL2 を採用 |
| `huz/` | アプリのメイン。最上位のロジックそのもの。各層を組み立てて動かす(`huzApp`)。ここを作り変えれば、`emu` を触らずにロジックを変えられる |

```
huz(アプリのメイン)
  │ 組み立てる
  ▼
emu → interface ← devices
                     │
                     ├→ render   (d3d12)
                     └→ platform (SDL2)
```

- `emu` は、`interface` だけを知る。d3d12 や SDL2 の型は一切知らない。
- `devices` は、`interface` を実装し、`render` と `platform` を使う。
- d3d12 のオブジェクトは `huzApp` が作って、`emu` に渡す(`emu` は d3d12 のオブジェクトを `new` しない)。
- 描画 API や実行環境を差し替えるときは、`emu` を触らずに、`render` / `platform` / `devices` の側だけを変える。

### 4. 命名と役割

- 名前は役割をそのまま表す。同じメソッドを別の意味で使い回さない。
- 似た名前(`Selector` と `Bus` など)で役割が違うものは、読み間違えない名前にする。

### 5. タイミングと定数

- タイミング定数は 1 か所に集める。
- 資料で確認できていない推測は、コメントに `CAUTION` と書く。
- 実機での最終調整は、最後にまとめて行う。

## 映像パイプライン(現状)

```
70A / 70B ─(ドットバッファ 256x240, 9bit)─┐
                                           ├→ VD バスセレクタ → NtVdcSelector(PixelVdc) → VCE → 画面
73(Aurora) ─(ドットバッファ)───────────────┘
```

- ドット = 9bit(bit8: SPB/BGB、bit4-7: バンク、bit0-3: 色。値 0 は透明)。
- `PixelVdc` = 前面(70A) bit0-8 | 背面(70B または 73) bit9-17 | bit31: Aurora フラグ。
- 70B と 73 のどちらを使うかは、`IAuroraSelect::selected()` で決まる。

## ステータス

- 70(PC Engine/SGX VDC): 試験パターン(縦縞)を VCE まで通す作業中。VD バスの構成をこれから実機に合わせて作り直す。
- 73(Aurora): ラスタライザ実装中。
- 未確認の事項は、各所に `CAUTION` で残している。


## Build (Windows / MSYS2 MinGW)

MSYS2のUCRT64のシェルで、gcc / cmake / ninja / SDL2 を用意します。

    pacman -S mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-ninja mingw-w64-ucrt-x86_64-SDL2
    tools/rebuild.sh            # Debug
    tools/rebuild.sh Release    # Release

	詳細
	tools/rebuild.sh -v（Debug で詳細）
	tools/rebuild.sh Release -v

DirectX 12を使うため、Windows専用です。
Windows以外へ移植する場合は、`src/devices/d3d12/` を差し替えてください。

## 使い方

    bin/huz                     # 今のフォルダーの c62emu.cfg を読む
    bin/huz play.cfg            # 設定ファイルを指定する

設定ファイルを2つ用意すれば、遊ぶとき（`bios.bin`）と、開発するとき（`rom.bin` とデバッガ）を、切り替えられます。
設定ファイルに書いた相対パスは、設定ファイルの場所ではなく、`huz` を動かしたフォルダーから数えます。

動かしたままで、ディスクの入れ替えとリセットができます。約束は [`docs/control-protocol.md`](./docs/control-protocol.md)。画面は huz-c62manip にあります。

## License

GNU General Public License v3.0 (GPLv3)。全文は [`LICENSE`](./LICENSE) を参照してください。

(C)2026 Huz Project
