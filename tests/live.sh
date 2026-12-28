#!/bin/sh
# Runs test_core --live: a real `opencode serve`, with its own throw-away
# profile, talking to tests/fake_model.py. Needs opencode on PATH and python3.
set -e
top=$(cd "$(dirname "$0")/.." && pwd)
tmp=$(mktemp -d)
trap 'kill $model 2>/dev/null; rm -rf "$tmp"' EXIT
port=$(python3 -c 'import socket; s=socket.socket(); s.bind(("127.0.0.1",0)); print(s.getsockname()[1])')
python3 "$top/tests/fake_model.py" "$port" "$tmp/model.log" &
model=$!
mkdir -p "$tmp/config/opencode" "$tmp/proj"
sed "s/@PORT@/$port/" "$top/tests/opencode.json.in" > "$tmp/config/opencode/opencode.json"
export XDG_CONFIG_HOME="$tmp/config" XDG_DATA_HOME="$tmp/data" XDG_CACHE_HOME="$tmp/cache" \
	XDG_STATE_HOME="$tmp/state" FAKE_API_KEY=test OPENCODE_DISABLE_AUTOUPDATE=1 \
	OPENCODE_DISABLE_MODELS_FETCH=1
cd "$tmp/proj"
"$top/obj/test_core" "$top/tests/data" --live
grep -q "hello live" "$tmp/model.log"
