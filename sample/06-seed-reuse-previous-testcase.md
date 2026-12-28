# 06 — 以前のテストケースを seed として再利用

**確認する挙動:** 前回の `testcase.tsv` の行を seed にし、新しい因子や水準を加えても既存ケースを保ちながら不足するペアを追加する。

前回の `testcase.tsv` の内容:

```tsv
OS	ブラウザ	データベース	認証
Windows 11	Chrome	PostgreSQL	パスワード
Ubuntu 24.04	Firefox	MySQL	OIDC
Windows 11	Firefox	MySQL	OIDC
Ubuntu 24.04	Chrome	PostgreSQL	パスワード
```

今回のモデルでは、ブラウザに `Edge`、認証に `Passkey`、新しい因子として `表示言語` を追加している。

## 因子・水準を明示した入力

```text
Webアプリの互換性テストを作ってください。次の現在のモデルでペアワイズを生成します。

OS: Windows 11、Ubuntu 24.04
ブラウザ: Chrome、Firefox、Edge
データベース: PostgreSQL、MySQL
認証: パスワード、OIDC、Passkey
表示言語: 日本語、英語

上に示した前回の testcase.tsv を seed として再利用してください。前回から追加した Edge、Passkey、表示言語の組み合わせも含めて、ペアを網羅してください。以前のケースを seed として保持できない場合は、理由を報告してください。TSVで出力してください。
```

## 文章で伝える入力

```text
Webアプリを、Windows 11 と Ubuntu 24.04、Chrome・Firefox・Edge、PostgreSQL・MySQL、パスワード・OIDC・Passkey、日本語・英語の組み合わせでテストしたいです。上に示した4行の前回 testcase.tsv を seed として再利用し、過去の全ケースを残したまま、新しいブラウザ、認証方式、表示言語も含めてペアワイズで補ってください。出力はTSVでお願いします。
```

## 確認ポイント

前回の `testcase.tsv` を seed として再利用する。新しい水準・因子はPICTが補完し、最終結果に以前のケースが保持されたか検証する。
