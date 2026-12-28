#!/bin/sh
# Redraws docs/hero.png: the readme-banner skill's banner, then the app icon beside the name tab.
cd "$(dirname "$0")/../.." || exit 1
uv run --quiet --with pillow python3 "$HOME/.claude/skills/readme-banner/scripts/make-banner.py" docs/hero/hero.json docs/hero.png
magick docs/hero.png \( -background none docs/icon.png -resize 104x104 \) -geometry +430+26 -composite docs/hero.png
