#!/bin/sh
# build-bundle.sh — builds OpenCode's server as a Node bundle for Renku OS, on Linux x86_64
# (CI, or by hand). Renku has Node 24 but no Bun, which upstream's own binaries are built
# with, so the release is rebuilt from source with upstream's build-node.ts.
#
#   sh server/build-bundle.sh [WORK]          -> server/dist/{opencode.mjs,assets/,LICENSE}
#
# WORK (default server/.build) keeps the source and Bun between runs. Needs git, curl,
# unzip or python3, and network access. The version and commit are pinned below; the
# patch in server/patches makes the native terminal module load only when a terminal is
# asked for (Renku has none).
set -eu
OPENCODE_VERSION=2.6.7
OPENCODE_COMMIT=e78283a2217c8c7501c5b45a4687ab1781f8e8c2
BUN_VERSION=1.4.4

ROOT=$(cd "$(dirname "$0")/.." && pwd)
WORK=$(mkdir -p "${1:-$ROOT/server/.build}" && cd "${1:-$ROOT/server/.build}" && pwd)
OUT="$ROOT/server/dist"
SRC="$WORK/opencode-$OPENCODE_VERSION"

# 1. Bun, checked against the release's checksums
BUN="$WORK/bun-$BUN_VERSION/bun-linux-x64/bun"
if [ ! -x "$BUN" ]; then
	mkdir -p "$WORK/bun-$BUN_VERSION"
	cd "$WORK/bun-$BUN_VERSION"
	base=https://github.com/oven-sh/bun/releases/download/bun-v$BUN_VERSION
	curl -fsSLO "$base/bun-linux-x64.zip"
	curl -fsSL "$base/SHASUMS256.txt" | grep ' bun-linux-x64.zip$' | sha256sum -c -
	python3 -c 'import zipfile; zipfile.ZipFile("bun-linux-x64.zip").extractall(".")'
	chmod +x "$BUN"
fi
export PATH="$(dirname "$BUN"):$PATH"

# 2. Source at the pinned commit, patched
if [ ! -d "$SRC/.git" ]; then
	git clone -q --depth 1 --branch "v$OPENCODE_VERSION" https://github.com/anomalyco/opencode.git "$SRC"
fi
cd "$SRC"
[ "$(git rev-parse HEAD)" = "$OPENCODE_COMMIT" ] || {
	echo "build-bundle: v$OPENCODE_VERSION is not commit $OPENCODE_COMMIT" >&2; exit 1; }
git checkout -q -- .
for p in "$ROOT"/server/patches/*.patch; do git apply "$p"; done

# 3. Build: the bundle only, without the web interface (PowerAgent is the interface)
bun install --frozen-lockfile --ignore-scripts
cd packages/cli
OPENCODE_VERSION=$OPENCODE_VERSION bun script/build-node.ts --bundle-only --skip-install --skip-web-ui

# 4. The bundle and its portable assets. The native modules are Linux binaries: Renku
#    can't load them, and OpenCode does without them (ripgrep comes from Renku's package).
rm -rf "$OUT"
mkdir -p "$OUT"
cp dist-node/opencode.mjs "$OUT/"
cp "$SRC/LICENSE" "$OUT/LICENSE"
(cd dist-node && find assets -type f) | grep -vE \
	'linux|darwin|win32|/ripgrep/|/opencode-pty/|/@lydell/|/@parcel/|/@ff-labs/|/@yuuang/' \
	| while read -r f; do
		mkdir -p "$OUT/$(dirname "$f")"
		cp "dist-node/$f" "$OUT/$f"
	done
echo "OpenCode $OPENCODE_VERSION bundle: $(du -sh "$OUT" | cut -f1) in $OUT"
