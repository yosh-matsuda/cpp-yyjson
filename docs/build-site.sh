#!/bin/sh
set -eu

cd "$(dirname "$0")/.."
mkdir -p docs/site/benchmark/images docs/site-ja/benchmark/images
cp docs/benchmark/images/*.svg docs/site/benchmark/images/
cp docs/benchmark/images/*_throughput.svg docs/site-ja/benchmark/images/

zensical build --clean --strict
zensical build --clean --strict -f zensical.ja.toml
