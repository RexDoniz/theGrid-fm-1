#!/bin/sh
# SPDX-License-Identifier: MPL-2.0
# Build THE GRID's GitHub Pages site (tools/make_pages.py) and push it to the gh-pages branch.
#   tools/publish_pages.sh 0.1.0          (after ./build.sh --release 0.1.0)
set -e
cd "$(dirname "$0")/.."
V="${1:?usage: tools/publish_pages.sh VERSION}"
PKG="app/build/tron-$V.fwsc"
[ -f "$PKG" ] || { echo "no $PKG: run ./build.sh --release $V first"; exit 1; }
sh build.sh --web --release "$V"
"${PYTHON:-python3}" tools/make_pages.py --pkg "$PKG" --version "$V" --out app/build/pages
REMOTE="$(git remote get-url origin)"
SHA="$(git rev-parse --short HEAD)"
cd app/build/pages
rm -rf .git
git init -q -b gh-pages
git add -A
git commit -q -m "Site for THE GRID v$V (from $SHA)"
git push -q -f "$REMOTE" gh-pages
rm -rf .git
REPO="$(printf %s "$REMOTE" | sed -E 's#(git@github.com:|https://github.com/)##; s#\.git$##')"
gh api -X POST "repos/$REPO/pages/builds" >/dev/null 2>&1 || echo "(could not ask GitHub Pages to build: check the repository's Pages settings)"
echo "pushed the site for v$V to gh-pages"
