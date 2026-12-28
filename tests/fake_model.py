#!/usr/bin/env python3
"""A fake OpenAI-compatible model for tests: fake_model.py PORT LOG.

Streams a fixed reply to every chat completion, echoing the last user line, so
OpenCode's real server can be driven end to end without an account. Each
request is logged as one line: REQUEST <path> <last user text>.
"""
import json, sys, time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

PORT, LOG = int(sys.argv[1]), sys.argv[2]


def log(line):
    with open(LOG, "a") as f:
        f.write(line + "\n")


def last_user_text(body):
    for m in reversed(body.get("messages", [])):
        if m.get("role") == "user":
            c = m.get("content")
            if isinstance(c, list):
                c = " ".join(p.get("text", "") for p in c if isinstance(p, dict))
            return (c or "").strip().splitlines()[-1] if c and c.strip() else ""
    return ""


class H(BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def log_message(self, *a):
        pass

    def _json(self, obj):
        b = json.dumps(obj).encode()
        self.send_response(200)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(b)))
        self.end_headers()
        self.wfile.write(b)

    def do_GET(self):
        log("REQUEST " + self.path)
        self._json({"object": "list", "data": [{"id": "fake-1", "object": "model", "owned_by": "test"}]})

    def do_POST(self):
        n = int(self.headers.get("Content-Length") or 0)
        body = json.loads(self.rfile.read(n) or b"{}")
        text = last_user_text(body)
        msgs = body.get("messages", [])
        tool_result = msgs[-1].get("content") if msgs and msgs[-1].get("role") == "tool" else None
        if isinstance(tool_result, list):
            tool_result = " ".join(p.get("text", "") for p in tool_result if isinstance(p, dict))
        log("REQUEST %s %s" % (self.path, "TOOL_RESULT " + (tool_result or "").strip()[:200]
                               if tool_result is not None else text))
        reply = "Fake model reply to: " + text
        if tool_result is not None:
            reply = "The command printed: " + (tool_result or "").strip()[:200]
        elif text.startswith("run ") and body.get("stream") and body.get("tools"):
            return self._tool_call(text[4:])
        if not body.get("stream"):
            return self._json({"id": "c1", "object": "chat.completion", "model": "fake-1",
                               "choices": [{"index": 0, "finish_reason": "stop",
                                            "message": {"role": "assistant", "content": reply}}],
                               "usage": {"prompt_tokens": 10, "completion_tokens": 5, "total_tokens": 15}})
        self.send_response(200)
        self.send_header("Content-Type", "text/event-stream")
        self.send_header("Connection", "close")
        self.end_headers()

        def chunk(delta, finish=None, usage=None):
            c = {"id": "c1", "object": "chat.completion.chunk", "model": "fake-1",
                 "choices": [{"index": 0, "delta": delta, "finish_reason": finish}]}
            if usage:
                c["usage"] = usage
            self.wfile.write(b"data: " + json.dumps(c).encode() + b"\n\n")
            self.wfile.flush()

        chunk({"role": "assistant", "content": ""})
        for word in reply.split(" "):
            chunk({"content": word + " "})
            time.sleep(0.02)
        chunk({}, "stop", {"prompt_tokens": 10, "completion_tokens": 5, "total_tokens": 15})
        self.wfile.write(b"data: [DONE]\n\n")
        self.wfile.flush()
        self.close_connection = True


    def _tool_call(self, command):
        """Asks OpenCode to run a shell command through its shell tool."""
        self.send_response(200)
        self.send_header("Content-Type", "text/event-stream")
        self.send_header("Connection", "close")
        self.end_headers()
        args = json.dumps({"command": command, "description": "Run " + command})
        for delta, finish in (
                ({"role": "assistant", "tool_calls": [{"index": 0, "id": "call_1", "type": "function",
                                                       "function": {"name": "shell", "arguments": ""}}]}, None),
                ({"tool_calls": [{"index": 0, "function": {"arguments": args}}]}, None),
                ({}, "tool_calls")):
            c = {"id": "c1", "object": "chat.completion.chunk", "model": "fake-1",
                 "choices": [{"index": 0, "delta": delta, "finish_reason": finish}]}
            self.wfile.write(b"data: " + json.dumps(c).encode() + b"\n\n")
        self.wfile.write(b"data: [DONE]\n\n")
        self.wfile.flush()
        self.close_connection = True


ThreadingHTTPServer(("0.0.0.0", PORT), H).serve_forever()
