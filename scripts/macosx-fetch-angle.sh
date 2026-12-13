#!/bin/bash
#
# Downloads the ANGLE libraries (libEGL.dylib, libGLESv2.dylib) built by the
# "ANGLE (macOS)" GitHub Actions workflow (.github/workflows/angle-macos.yml),
# for use with -DENABLE_ANGLE=ON -DANGLE_LIBRARY_DIR=<dir>. See doc/angle.md.
#
# Usage: scripts/macosx-fetch-angle.sh [destination-dir] [owner/repo]
#   destination-dir  defaults to angle-prebuilt
#   owner/repo       defaults to the repository of the "origin" remote
#
# Requires the GitHub CLI (gh), logged in.

set -euo pipefail

DEST=${1:-angle-prebuilt}
REPO=${2:-}
WORKFLOW=angle-macos.yml
ARTIFACT=angle-macos-arm64

if ! command -v gh >/dev/null; then
  echo "This script needs the GitHub CLI: brew install gh" >&2
  exit 1
fi

REPO_ARGS=()
if [ -n "$REPO" ]; then
  REPO_ARGS=(--repo "$REPO")
fi

RUN_ID=$(gh run list "${REPO_ARGS[@]}" --workflow "$WORKFLOW" --status success --limit 1 \
  --json databaseId --jq '.[0].databaseId')
if [ -z "$RUN_ID" ] || [ "$RUN_ID" = "null" ]; then
  echo "No successful run of $WORKFLOW found. Start one with: gh workflow run $WORKFLOW" >&2
  exit 1
fi

TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
gh run download "$RUN_ID" "${REPO_ARGS[@]}" --name "$ARTIFACT" --dir "$TMP"

mkdir -p "$DEST"
cp "$TMP"/libEGL.dylib "$TMP"/libGLESv2.dylib "$TMP"/LICENSE-ANGLE "$TMP"/ANGLE_COMMIT "$DEST"/
echo "ANGLE $(cat "$DEST/ANGLE_COMMIT") (run $RUN_ID) installed in $DEST"
