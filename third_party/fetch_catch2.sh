#!/usr/bin/env bash
set -euo pipefail

mkdir -p third_party/catch2
curl -fSL -o third_party/catch2/catch.hpp \
  https://raw.githubusercontent.com/catchorg/Catch2/v2.13.10/single_include/catch2/catch.hpp

echo "Fetched Catch2 single header to third_party/catch2/catch.hpp"

echo "Now run: bazel test //tests:limit_order_book_tests"