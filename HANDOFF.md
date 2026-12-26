# 引き継ぎメモ

## 目的

ソフトウェアテスト用の組み合わせテストスキルを仕上げる。Linux・Windows版は GitHub Actions の無料 runner でビルドし、公開リポジトリ上で動作確認する。公開リポジトリへの push はユーザーが許可済み。

## 合意済み仕様

- 利用者は開発者。因子・水準・禁則などの自然言語入力を受け付ける。
- 入力が曖昧なら、解釈案を添えて「この理解で合っていますか？」と質問し、回答後に進める。
- 標準は Microsoft PICT によるペアワイズ生成。組み合わせ行そのものを生成 AI に決めさせない。
- PICT と直交表処理の専用 CLI をスキルに同梱し、実行時に追加インストールやダウンロードを必要としない。
- 標準出力ファイルは TSV。CSV または JSON、チャット上の表は依頼された場合に出す。
- PICT 出力を使える条件なら変換を避ける。最終ファイルを読み直し、禁則とペア網羅を検証する。
- 直交表を希望された場合は、同梱 CLI が内蔵表から選び、因子・水準を割り当て、禁則と直交性を検証する。生成 AI は行を決めない。
- 初版の内蔵表は L4、L8、L9、L16、L18、L27。内蔵表はデータとして追加可能にする。
- 因子数・水準数で候補を絞り、行数の少ない順に試す。禁則付き割り当ての探索には上限を設ける。上限到達は「上限内では見つからなかった」と説明する。
- 直交表を適用できない場合、理由を伝え、PICT ペアワイズへの切り替え許可を尋ねる。
- 対象環境は Windows x64、macOS Apple Silicon・Intel、Linux glibc x64・Arm64。

## 現在ある成果物

- スキル本体 `combinatorial-testing/SKILL.md`
- C++17 補助 CLI ソース `combinatorial-testing/src/`
- 直交表データ `combinatorial-testing/assets/orthogonal/`
- macOS arm64・x64 用の PICT 3.7.4 と補助 CLI `combinatorial-testing/bin/`
- PICT の MIT ライセンス表示 `combinatorial-testing/licenses/PICT-MIT.txt`
- GitHub Actions workflow template `combinatorial-testing/build/release-workflow.yml`
- build guide `combinatorial-testing/references/build.md`
- macOS 配布アーカイブ `combinatorial-testing-macos.tar.gz`
- 要件・設計メモ `discussion/001_組み合わせテストスキル.md`
- ルート `.github/workflows/combinatorial-testing.yml` は workflow template を配置済み
- ルート `.gitignore` は macOS 配布アーカイブを除外

## すでに確認したこと

- macOS arm64 と Intel/Rosetta で PICT と helper をビルド・実行済み。
- 実 PICT と独立した総当たり oracle で両アーキテクチャそれぞれ120モデルを照合。
- TSV・CSV・JSON の最終シリアライズを独立に読み戻し、破損など24ケースを拒絶。
- macOS で同時書き出し、既存ファイル保全、直交表6種の均衡を検証。
- Windows/Linux の workflow は未実行。成果物バイナリもまだない。

## GitHub runner でビルドする作業

workflow は `workflow_dispatch` で手動実行する。Windows x64 は `windows-2022`、Linux x64 は `ubuntu-22.04`、Linux Arm64 は `ubuntu-22.04-arm` を指定している。公開リポジトリでは標準 GitHub-hosted runner が無料・無制限と公式資料で確認済み。

次に行うこと

1. Git の書き込みと GitHub 認証が新しい Codex チャットの実行環境でも使えるか確認する。
2. `git status --short --branch`、`git add`、`git commit -m "Add combinatorial testing skill"` を実行する。
3. `gh auth status` と `gh api user --jq .login` を確認する。
4. 公開 GitHub repository を `gh` で作成し、`main` を push する。repository 名が未確定なら `combinatorial-testing-skill` を候補にする。
5. Actions の `Package combinatorial testing skill` を手動実行する。
6. workflow の各 runner で smoke が成功したことを確認し、生成アーカイブを取得する。Windows/Linux の実ビルドが成功するまで、全対象環境対応済みとは扱わない。

## 前チャットで詰まった環境制限

前の Codex 実行環境では `.git` は通常のファイル権限上は owner 書き込み可能だったが、managed sandbox が読み取り専用として扱っていた。`git add` は index lock 作成時に `Operation not permitted` となった。ユーザーが「新規チャットで試す」と言っているので、新チャットでは最初に同じ操作を試す。

また、ユーザーは `gh auth login` を実行したが、前の実行環境で `gh auth status` は account `84q` の token invalid を返し、GitHub API に接続できなかった。新しいチャットの実行環境で再確認する。認証情報や token をファイル・ログ・チャットに出さない。
