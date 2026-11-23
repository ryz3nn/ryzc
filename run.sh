#!/usr/bin/env bash
set -euo pipefail

BUILD_DIR="build"

build_project() {
  local build_type="$1"
  cmake -B "$BUILD_DIR" -G Ninja -DCMAKE_BUILD_TYPE="$build_type"
  cmake --build "$BUILD_DIR"
}

usage() {
  echo "Usage: $0 [run|debug|release|release-run]"
  echo "  run          Build Debug and run (default)"
  echo "  debug        Only build Debug"
  echo "  release      Only build Release"
  echo "  release-run  Build Release and run"
}

case "${1:-dr}" in
  dr)
    build_project Debug
    ./"$BUILD_DIR"/ryzc
    ;;
  d)
    build_project Debug
    ;;
  r)
    build_project Release
    ;;
  rr)
    build_project Release
    ./"$BUILD_DIR"/ryzc
    ;;
  -h|--help|help)
    usage
    ;;
  *)
    echo "Unknown option: $1" >&2
    usage >&2
    exit 1
    ;;
esac
