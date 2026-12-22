# 4D Draw

[English](README.md) | 日本語

[4D](https://jp.4d.com)のための描画エディタと描画コマンドです。フォームの上で平面図やラベル、フローチャートを描けます。コードを使えばレコードから図面を作れます。印刷は鮮明で、図面はデータベースに保存できます。

![エディタ](docs/manual/images/editor-ja.png)

```4d
$area:=cs.Draw.Area.new()
$area.rectangle(1; 1; 3; 2).fill("#DCEBFA").stroke("#1F6FB4"; 2)
$area.text("こんにちは"; 1; 1.8; 3).font("Hiragino Sans"; 28; "bold").justify("center")
$area.save(File("/DATA/hello.png"))
$area.close()
```

4D 2004付属の4D Drawプラグインの142コマンドをすべて備えているので、以前のコードが再び動きます。

## インストール

`Draw.bundle`をプロジェクトの`Plugins`フォルダにコピーします。クラスを使う場合は`DrawKit.4dbase`を`Components`にコピーします。4D 21 LTS以降が必要です。

macOS版（AppleシリコンとIntel）はビルドとテストが済んでいます。Windows x64版はコードのみで、**ビルドもテストもまだ行っていません**。[現在の状況](docs/STATUS.md)をご覧ください。

## 使い方を学ぶ

- [チュートリアル](Samples/DrawTutorial/README.md)：実行できる10レッスン（英語）
- [マニュアル](docs/manual/README.md)と[コマンドリファレンス](docs/manual/reference/README.md)（英語）
- 4D Draw 2004からの[移行ガイド](docs/migration/README.md)（英語）
- [製品パンフレット](docs/brochure/4D-Draw-brochure.ja.pdf)

ビルド方法とリリース手順は[英語版](README.md#build-on-macos)をご覧ください。

## ライセンス

[MIT](LICENSE)。Skia、Dear ImGuiなどのライブラリには[それぞれのライセンス](THIRD-PARTY-NOTICES)が適用されます。4Dは4D SASの商標です。
