# Test plan: PowerAgent

PowerAgent is a network client: it drives OpenCode's server, which calls a model. The
fixture is a fake OpenAI-compatible model on the host, so the real OpenCode server (the
bundled one on Renku x86_64, the user's `opencode` elsewhere) does the work end to end.

## Fixtures

- **Fake model**, on the host: `python3 tests/fake_model.py 18080 dist/V/evidence/{p}-model.log`.
  It answers every chat with "Fake model reply to: <the last user line>", and a prompt
  starting with `run ` with a `shell` tool call for the rest of the line. Each request is
  one line in the log (`REQUEST /v1/chat/completions <text>`, `... TOOL_RESULT <output>`).
- **OpenCode's config** in the guest points at it: `tests/opencode.json.in` with `@PORT@`
  = 18080 and `127.0.0.1` replaced by the host's address as the guest sees it (QEMU:
  `10.0.2.2`; Xvfb: `127.0.0.1`), plus
  `"permissions":[{"action":"shell","resource":"*","effect":"ask"}]` so the permission
  alert shows. It goes in OpenCode's config folder: Renku and V\OS `~/config/settings/opencode/` (V\OS's desktop sets
  `XDG_CONFIG_HOME` there), Linux `~/.config/opencode/`. Set `FAKE_API_KEY=test` in the environment PowerAgent
  is started from.
- **Renku arm64** has no OpenCode server: run one on the host
  (`OPENCODE_SERVER_PASSWORD=<pw> opencode serve --hostname 127.0.0.1 --port 14097` with the
  same config) and connect to `10.0.2.2:14097` in Settings… (below).
- **V\OS and Linux** need OpenCode itself: upstream's Linux release
  (`opencode-linux-x64.tar.gz` / `opencode-linux-arm64.tar.gz`) unpacked onto the PATH.

## Fresh state

Delete before launch: Renku `~/config/settings/PowerAgent`, `~/config/non-packaged/data/opencode`;
V\OS `~/config/settings/PowerAgent`, `~/config/data/opencode`; Linux
`~/.config/cosmoe/PowerAgent`, `~/.local/share/opencode`.

## Feature checks

**Renku arm64 first connects to the host's server** (it can't start one): PowerAgent >
Settings…; choose "Connect to an OpenCode server"; Address `10.0.2.2:14097`, Password the
server's; Save; wait for "Ready". Then the same two checks.

### chat
Steps: wait for "Ready" in the status line; click the prompt field (below the
conversation); type `hello from {p}`; press Enter.
PASS when: the model log has `REQUEST /v1/chat/completions hello from {p}`, and OCR of the
window shows `Fake model reply to: hello from {p}`.

### tool
Steps: type `run echo tool-{p}` in the prompt field; press Enter; in the alert that says
`OpenCode wants to use "shell"`, click "Allow once".
PASS when: the model log has `TOOL_RESULT tool-{p}`, and OCR of the window shows
`shell: echo tool-{p}`.

