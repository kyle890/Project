"""Tiny web server: serves index.html and calls the compiled C program."""
import json
import math
import os
import re
import subprocess
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import parse_qs, urlparse

BASE_DIR = os.path.dirname(os.path.abspath(__file__))
BINARY = os.environ.get("CONVERTER_BIN", os.path.join(BASE_DIR, "converter"))
PORT = int(os.environ.get("PORT", "8000"))


def run_converter(amount, from_code, to_code):
    # The C program reads "<amount> <from> <to>" from standard input.
    line = f"{amount} {from_code} {to_code}\n"
    result = subprocess.run([BINARY], input=line, capture_output=True,
                            text=True, timeout=5)
    if result.returncode != 0:
        return None, (result.stdout.strip() or result.stderr.strip() or "conversion failed")
    return json.loads(result.stdout), None


class Handler(BaseHTTPRequestHandler):
    def _send(self, status, body, content_type="application/json"):
        data = body.encode("utf-8") if isinstance(body, str) else body
        self.send_response(status)
        self.send_header("Content-Type", content_type)
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        self.wfile.write(data)

    def _json(self, status, obj):
        self._send(status, json.dumps(obj))

    def do_GET(self):
        url = urlparse(self.path)

        if url.path in ("/", "/index.html"):
            with open(os.path.join(BASE_DIR, "index.html"), "rb") as f:
                self._send(200, f.read(), "text/html; charset=utf-8")
        elif url.path == "/health":
            self._json(200, {"status": "ok"})
        elif url.path == "/api/convert":
            q = parse_qs(url.query)
            try:
                amount = float(q.get("amount", [""])[0])
                if not math.isfinite(amount):
                    raise ValueError
            except ValueError:
                self._json(400, {"error": "amount must be a number"})
                return
            from_code = q.get("from", [""])[0].upper()
            to_code = q.get("to", [""])[0].upper()
            if not re.fullmatch(r"[A-Z]{3}", from_code) or not re.fullmatch(r"[A-Z]{3}", to_code):
                self._json(400, {"error": "currencies must be 3-letter codes"})
                return
            data, err = run_converter(amount, from_code, to_code)
            if err:
                self._json(400, {"error": err})
            else:
                self._json(200, data)
        else:
            self._json(404, {"error": "not found"})


if __name__ == "__main__":
    server = ThreadingHTTPServer(("0.0.0.0", PORT), Handler)
    print(f"Serving on port {PORT}", flush=True)
    server.serve_forever()
