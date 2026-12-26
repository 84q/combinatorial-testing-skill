# ビルドと配布

## 構成

- 配布するスキル本体は `combinatorial-testing/` です。`SKILL.md`、直交表データ、対象環境ごとの実行ファイル、PICT のライセンス表示を含みます。
- 補助 CLI のソースは `src/`、CMake 設定はリポジトリ直下の `CMakeLists.txt` にあります。
- PICT のコミット固定と smoke check は `build-support/` にあります。
- GitHub Actions の正本は `.github/workflows/combinatorial-testing.yml` です。

配布アーカイブには `combinatorial-testing/` の実行時ファイルだけを含めます。ビルド用ソース、CMake 設定、workflow は含めません。

## 全プラットフォームのビルド

GitHub Actions の **Package combinatorial testing skill** workflow を `workflow_dispatch` で手動実行します。各 runner が実行ファイルをビルドして smoke check を行い、全対象が成功すると `combinatorial-testing.tar.gz` を成果物として組み立てます。個別のプラットフォーム成果物も各 runner からアップロードされます。

workflow は `build-support/pict-revision.txt` に記録された Microsoft PICT の commit を取得し、その commit と同梱ライセンスを検証してからビルドします。ビルド時にはネットワークを使います。完成したスキルの実行時には追加のダウンロードやコンパイラを必要としません。

## ビルド環境

| Target | Build baseline |
| --- | --- |
| `windows-x64` | Visual Studio 2022 x64、C/C++ runtime は static link |
| `macos-arm64` | macOS 11 deployment target、Apple Silicon |
| `macos-x64` | macOS 11 deployment target、Intel |
| `linux-arm64` | Ubuntu 22.04 glibc baseline、Arm64 |
| `linux-x64` | Ubuntu 22.04 glibc baseline、x64 |

runner smoke check は各 runner の OS 上で行います。macOS deployment target と Linux build baseline は、すべての OS patch level や distribution を保証するものではありません。Linux バイナリは glibc 環境で使います。

## ローカルビルド

CMake 3.20 以降、C++17 compiler、および `build-support/pict-revision.txt` に固定された PICT checkout が必要です。プラットフォーム別の configure/build/install 引数と smoke check コマンドは `.github/workflows/combinatorial-testing.yml` にあります。

補助 CLI は root の `CMakeLists.txt` から `src/main.cpp` をビルドします。PICT は pinned source checkout の CMake project から `pict_cli` target をビルドします。PICT の executable を補助 CLI と同じ `combinatorial-testing/bin/<target>/` に配置し、実行権限を保ちます。

Apple Clang を使う macOS では CMake なしでもビルドできます。target architecture は `arm64` または `x86_64`、最低 deployment target は macOS 11.0 です。補助 CLI は `src/main.cpp`、PICT は upstream source の `api/*.cpp` と `cli/*.cpp` を `-Iapi` 付きでコンパイルします。
