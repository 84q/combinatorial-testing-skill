# Combinatorial Testing Skill

自然言語で指定された因子・水準・禁則から、Microsoft PICT によるペアワイズテストケースを生成し、同梱の直交表 CLI で直交表テストも作成できる Agent Skill です。

## Skill 本体

インストール・配布するディレクトリは [`combinatorial-testing/`](combinatorial-testing/) です。Codex では、このフォルダ全体をプロジェクトの `.agents/skills/combinatorial-testing/` またはユーザーの `~/.agents/skills/combinatorial-testing/` に配置します。スキルの指示は `combinatorial-testing/SKILL.md` にあります。

このフォルダには直交表データ、PICT と補助 CLI の実行ファイル、PICT の MIT ライセンス表示も含まれます。利用者は対応する OS/CPU 用の `bin/<target>/` を選んで実行します。

## 開発者向け

補助 CLI のソースは `src/`、CMake 設定は `CMakeLists.txt`、ビルド補助ファイルは `build-support/` にあります。詳細は [`docs/build.md`](docs/build.md) を参照してください。

GitHub Actions の **Package combinatorial testing skill** workflow は `.github/workflows/combinatorial-testing.yml` で管理しています。GitHub の Actions 画面から workflow を手動実行すると、各プラットフォームの smoke check を通した個別バイナリアーカイブと、全プラットフォームを含む `combinatorial-testing.tar.gz` を生成します。
