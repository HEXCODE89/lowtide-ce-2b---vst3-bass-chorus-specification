#!/usr/bin/env bash
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$REPO_ROOT"

INSTALL=0
JUCE_DIR=""

while [[ $# -gt 0 ]]; do
  case "$1" in
    --install) INSTALL=1; shift ;;
    --juce-dir) JUCE_DIR="$2"; shift 2 ;;
    *) echo "Unknown option: $1"; exit 1 ;;
  esac
done

OS="$(uname -s)"
if [[ "$OS" == "Darwin" ]]; then
  PRESET="macos-universal-release"
  BUILD_SUBDIR="build/macos-universal"
  VST3_DEST="$HOME/Library/Audio/Plug-Ins/VST3"
else
  PRESET="linux-ninja-release"
  BUILD_SUBDIR="build/linux-ninja"
  VST3_DEST="$HOME/.vst3"
fi

EXTRA_ARGS=()
if [[ -n "$JUCE_DIR" ]]; then
  EXTRA_ARGS+=("-DJUCE_DIR=$JUCE_DIR")
fi

echo "==> Configuring LowTide CE-2B ($PRESET)..."
cmake --preset "$PRESET" "${EXTRA_ARGS[@]}"

echo "==> Building VST3, Standalone, and DSP QA Tests..."
cmake --build --preset "$PRESET" --parallel

echo "==> Running DSP QA Test Suite (QA-01..QA-04)..."
ctest --preset "$PRESET" --output-on-failure

VST3_BUNDLE="$REPO_ROOT/$BUILD_SUBDIR/LowTideCE2B_artefacts/Release/VST3/LowTide CE-2B.vst3"
echo ""
echo "Build succeeded! VST3 bundle:"
echo "  $VST3_BUNDLE"

if [[ "$INSTALL" -eq 1 ]]; then
  mkdir -p "$VST3_DEST"
  rm -rf "$VST3_DEST/LowTide CE-2B.vst3"
  cp -R "$VST3_BUNDLE" "$VST3_DEST/"
  echo "Installed to $VST3_DEST/LowTide CE-2B.vst3"
fi
