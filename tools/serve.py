#!/usr/bin/env python3
"""Dual-stack (IPv6 + IPv4) zero-cache static dev server for ttyworld/web.
Ensures both http://localhost:8046/ (IPv6 ::1) and http://127.0.0.1:8046/ (IPv4)
work reliably in Brave, Chrome, and Firefox with zero stale cache."""

from __future__ import annotations

import functools
import http.server
import socket
import sys
from pathlib import Path

PORT = int(sys.argv[1]) if len(sys.argv) > 1 else 8046
WEB_DIR = str(Path(__file__).resolve().parents[1] / "web")


class NoCacheHandler(http.server.SimpleHTTPRequestHandler):
    def end_headers(self) -> None:
        self.send_header("Cache-Control", "no-store, no-cache, must-revalidate, max-age=0")
        self.send_header("Pragma", "no-cache")
        self.send_header("Expires", "0")
        super().end_headers()

    def log_message(self, format: str, *args: object) -> None:
        pass


class DualStackServer(http.server.ThreadingHTTPServer):
    address_family = socket.AF_INET6
    allow_reuse_address = True

    def server_bind(self) -> None:
        try:
            self.socket.setsockopt(socket.IPPROTO_IPV6, socket.IPV6_V6ONLY, 0)
        except OSError:
            pass
        super().server_bind()


def main() -> int:
    handler = functools.partial(NoCacheHandler, directory=WEB_DIR)
    try:
        httpd = DualStackServer(("::", PORT), handler)
    except OSError:
        httpd = http.server.ThreadingHTTPServer(("0.0.0.0", PORT), handler)
    print(f"Serving {WEB_DIR} on http://localhost:{PORT}/ and http://127.0.0.1:{PORT}/", flush=True)
    try:
        httpd.serve_forever()
    except KeyboardInterrupt:
        pass
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
