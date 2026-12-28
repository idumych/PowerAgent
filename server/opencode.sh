#!/bin/sh
# OpenCode's command for Renku OS: runs the server bundle on Node 24.
# Its files go in Renku's own folders unless the XDG variables say otherwise.
here=$(dirname "$(readlink -f "$0")")
lib=${POWERAGENT_OPENCODE_DIR:-$here/../lib/opencode}
[ -f "$lib/opencode.mjs" ] || lib=$here
cfg=$HOME/config
export XDG_CONFIG_HOME="${XDG_CONFIG_HOME:-$cfg/settings}"
export XDG_DATA_HOME="${XDG_DATA_HOME:-$cfg/non-packaged/data}"
export XDG_CACHE_HOME="${XDG_CACHE_HOME:-$cfg/cache}"
export XDG_STATE_HOME="${XDG_STATE_HOME:-$cfg/var}"
mkdir -p "$XDG_CONFIG_HOME" "$XDG_DATA_HOME" "$XDG_CACHE_HOME" "$XDG_STATE_HOME"
# Upstream's updater would fetch a Linux binary.
export OPENCODE_DISABLE_AUTOUPDATE=1
exec node --disable-warning=ExperimentalWarning "$lib/opencode.mjs" "$@"
