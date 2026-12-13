#!/usr/bin/env python3
"""
server.py - a small web interface for the Sukhan compiler.

Run from the project folder (after `make`):

    python3 gui/server.py

then open http://localhost:8080 in a browser. The page lets you write or load
a Sukhan program, compile it, and look at the output of every compiler phase
in its own tab, then see what the compiled program printed.

The server only uses the Python standard library. It calls the real `sukhanc`
binary, so what you see is exactly what the command-line compiler produces.
It listens on 127.0.0.1 only, because it runs programs that are sent to it.
"""

import json
import os
import re
import subprocess
import sys
import tempfile
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
COMPILER = os.path.join(ROOT, "sukhanc")
EXAMPLES = os.path.join(ROOT, "examples")
INDEX = os.path.join(ROOT, "gui", "index.html")
PORT = int(os.environ.get("PORT", "8080"))
RUN_TIMEOUT = 5  # seconds a compiled program may run

# The compiler prints "==================== Phase 3: Semantic ... ====================".
BANNER = re.compile(r"^=+ Phase (\d): .*? =+$", re.MULTILINE)
PHASE_KEYS = {"1": "tokens", "2": "ast", "3": "symbols", "4": "tac", "5": "opt", "6": "asm"}


def split_phases(stdout):
    """Splits the compiler's combined output into one string per phase."""
    phases = {}
    matches = list(BANNER.finditer(stdout))
    for i, m in enumerate(matches):
        end = matches[i + 1].start() if i + 1 < len(matches) else len(stdout)
        phases[PHASE_KEYS[m.group(1)]] = stdout[m.end():end].strip("\n")
    return phases


def compile_and_run(code, optimize, stdin_text):
    with tempfile.TemporaryDirectory() as tmp:
        src = os.path.join(tmp, "program.skn")
        exe = os.path.join(tmp, "program")
        with open(src, "w") as f:
            f.write(code)

        cmd = [COMPILER, src, "--all", "-o", exe]
        if not optimize:
            cmd.append("-O0")
        comp = subprocess.run(cmd, capture_output=True, text=True, timeout=30)

        result = {
            "phases": split_phases(comp.stdout),
            "diagnostics": comp.stderr.replace(tmp + "/", ""),
            "compiled": comp.returncode == 0,
            "output": "",
            "exitCode": None,
        }
        if comp.returncode != 0:
            return result

        try:
            run = subprocess.run([exe], input=stdin_text, capture_output=True,
                                 text=True, timeout=RUN_TIMEOUT)
            result["output"] = run.stdout + run.stderr
            result["exitCode"] = run.returncode
        except subprocess.TimeoutExpired:
            result["output"] = "(stopped: program ran longer than %d seconds)" % RUN_TIMEOUT
        return result


class Handler(BaseHTTPRequestHandler):
    def send(self, status, body, content_type):
        data = body.encode() if isinstance(body, str) else body
        self.send_response(status)
        self.send_header("Content-Type", content_type)
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        self.wfile.write(data)

    def do_GET(self):
        if self.path in ("/", "/index.html"):
            with open(INDEX, "rb") as f:
                self.send(200, f.read(), "text/html; charset=utf-8")
        elif self.path == "/examples":
            examples = {}
            for name in sorted(os.listdir(EXAMPLES)):
                if name.endswith(".skn"):
                    with open(os.path.join(EXAMPLES, name)) as f:
                        examples[name] = f.read()
            self.send(200, json.dumps(examples), "application/json")
        else:
            self.send(404, "not found", "text/plain")

    def do_POST(self):
        if self.path != "/compile":
            self.send(404, "not found", "text/plain")
            return
        length = int(self.headers.get("Content-Length", 0))
        req = json.loads(self.rfile.read(length) or b"{}")
        try:
            res = compile_and_run(req.get("code", ""), req.get("optimize", True),
                                  req.get("stdin", ""))
        except Exception as e:  # report problems to the page instead of crashing
            res = {"phases": {}, "diagnostics": "server error: %s" % e,
                   "compiled": False, "output": "", "exitCode": None}
        self.send(200, json.dumps(res), "application/json")

    def log_message(self, fmt, *args):
        sys.stderr.write("[sukhan-gui] " + fmt % args + "\n")


def main():
    if not os.path.exists(COMPILER):
        sys.exit("sukhanc not found. Run `make` in %s first." % ROOT)
    server = ThreadingHTTPServer(("127.0.0.1", PORT), Handler)
    print("Sukhan GUI running at http://localhost:%d  (Ctrl+C to stop)" % PORT)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass


if __name__ == "__main__":
    main()
