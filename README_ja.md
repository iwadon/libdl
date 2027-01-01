# libdl - Human68k 用の動的リンクライブラリ

[English](README.md) | **日本語**

Human68k のオブジェクトファイル (`*.o`) とアーカイブ (`*.a`) を実行時に読み込み、リンクして呼び出すための C ライブラリです。
リンカと同じように、オブジェクトファイルの中の命令列を解釈してメモリ上にコードとデータを作ります。

この文書は UTF-8 です。Human68k で読むときは、[u8tosj](https://github.com/kg68k/u8tosj) などで Shift_JIS に変換してください。

## 使い方

```c
#include <stdio.h>
#include "dl.h"

int main(void)
{
    dl_handle h;
    int (*add)(int, int);

    h = dl_open("plugin.o", 0);
    if (h == NULL) {
        printf("%s\n", dl_error());
        return 1;
    }
    add = (int (*)(int, int))dl_sym(h, "_add");
    if (add != NULL)
        printf("%d\n", add(3, 4));
    dl_close(h);
    return 0;
}
```

シンボル名は、オブジェクトファイルに入っている名前をそのまま書きます。
ライブラリが `_` を足したり外したりすることはありません。
C の関数 `add()` は `"_add"`、アセンブラのラベル `start` は `"start"` です。

本体の関数や変数をモジュールから使わせるには、`dl_open` より前に登録します。
`printf` などのライブラリ関数も、モジュールから呼ぶなら登録が必要です。

```c
static const dl_export exports[] = {
    { "_host_print", (void *)host_print },
    { NULL, NULL }
};

dl_add_exports(exports);
```

動く例が `sample/` にあります。

## 関数

| 関数 | 働き | 失敗したとき |
|---|---|---|
| `dl_open(path, flags)` | `.o` か `.a` を読み込む。`.a` は全メンバを読み込む | `NULL` |
| `dl_open_files(paths, flags)` | 複数のファイルをまとめてリンクする。`paths` は `NULL` で終わる | `NULL` |
| `dl_open_mem(image, size, flags)` | メモリ上の `.o` か `.a` を読み込む。戻った後は元のメモリを解放してよい | `NULL` |
| `dl_sym(handle, name)` | シンボルのアドレスを返す | `NULL` |
| `dl_close(handle)` | 閉じる | `-1` |
| `dl_add_exports(table)` | 本体のシンボルを登録する | `-1` |
| `dl_error()` | 最後に起きたエラーの説明を返す | |

`flags` に `DL_FIRST_WINS` を指定すると、同じ名前の定義が複数あるときに先のものを使います。指定しなければエラーです。

## リンクの規則

- 参照は、同時に読み込んだモジュール、本体の登録表、先に開いたモジュールの順に探します。
- 先に開いたモジュールを使っている間は、それを `dl_close` してもメモリは残ります。使う側がなくなった時点で解放します。
- C の初期値のない変数 (コモン) は、名前ごとに 1 つにまとめ、最大のサイズで確保して 0 で初期化します。同じ名前の定義が本体や先に開いたモジュールにあれば、それを共有します。共有したくない変数は `static` にしてください。
- 初期化関数を自動で呼ぶことはありません。必要なら `dl_sym` で探して呼んでください。

## 制限

- 相対セクション (`.rdata` など) と相対コモン、`.stack` セクションには対応していません。使っていればエラーになります。
- 絶対ショートアドレスや 16 ビットの PC 相対で本体の関数を参照すると、届かずにエラーになることがあります。`jsr` の絶対ロングを使ってください。
- `.request` で指定されたファイルは読み込みません。
- XC 形式のライブラリ (`*.L`) は読み込めません。
- 割り込み処理の中からは使えません。

## ビルド

Human68k 上で、GNU make、`gcc.x`、`has060.x`、`oar.x`、`hlkx.r` を使います。

```
make            libdl.a を作る
make sample     サンプルを作る
make test       テストを実行する
```

環境変数 `include` と `lib` に、ヘッダとライブラリのディレクトリを設定しておいてください。
アセンブラに `has060x.x` を使うときは、環境変数 `GCC_AS` に `has060x` を設定し、`make AS=has060x` としてください。

LIBC でも XC でも使えます。XC でテストするときは、次のようにライブラリを指定します。

```
make test LIBS="CLIB.L DOSLIB.L IOCSLIB.L FLOATFNC.L -lgnu"
```

自分のプログラムで使うときは、`src/dl.h` をインクルードし、`libdl.a` をリンクします。

動作はエミュレータ上の Human68k 3.02 で、68000 と 68030 (キャッシュ有効) について確かめています。
実機では確かめていません。
読み込んだ後に命令キャッシュを無効化しますが、使ったエミュレータはキャッシュの中身を再現しないため、その効果は未確認です。

## 資料とライセンス

参照した資料は [REFERENCES.md](REFERENCES.md) にあります。
ライセンスは [MIT-0](LICENSE) です。
