#!/usr/bin/env python3
"""Serves the files of one directory over HTTP on this machine alone, with byte ranges.

For runs of eval/consistency/run_delta.sh on copies of a stream (docs/DECISIONS.md
P-110): a playlist with EXT-X-BYTERANGE is read with Range requests, which
python3 -m http.server does not answer. Read-only; it listens on 127.0.0.1 and
on no other address, and serves nothing outside the directory it is given.

usage: python3 -I -B eval/consistency/range_server.py <directory> [--port N]

It prints "serving <N> files on http://127.0.0.1:<port>/" when it is ready, and
one line per request to stderr. Stop it with an interrupt.
"""

import argparse
import http.server
import os
import re
import sys

TYPES = {".m3u8": "application/vnd.apple.mpegurl", ".mp4": "video/mp4",
         ".m4s": "video/iso.segment", ".ts": "video/mp2t"}
CHUNK = 1 << 20


def parse_range(header, size):
    """(first, last) of a Range header for a file of `size` bytes: None when the
    header is absent, "bad" when it cannot be satisfied or is not a single range
    of bytes. `last` is inclusive and never beyond the file."""
    if header is None:
        return None
    m = re.fullmatch(r"bytes=(\d*)-(\d*)", header.strip())
    if not m or (m.group(1) == "" and m.group(2) == ""):
        return "bad"
    if m.group(1) == "":                       # the last N bytes
        n = int(m.group(2))
        if n == 0 or size == 0:
            return "bad"
        return (max(size - n, 0), size - 1)
    first = int(m.group(1))
    last = int(m.group(2)) if m.group(2) != "" else size - 1
    if first >= size or last < first:
        return "bad"
    return (first, min(last, size - 1))


def resolve(root, url_path):
    """The file under `root` that a request path names, or None: no query, no
    path that leaves the directory, no directory listing."""
    path = url_path.split("?", 1)[0].split("#", 1)[0]
    parts = [p for p in path.split("/") if p not in ("", ".")]
    if not parts or any(p == ".." or "\\" in p or "\0" in p for p in parts):
        return None
    full = os.path.realpath(os.path.join(root, *parts))
    if not full.startswith(os.path.realpath(root) + os.sep) or not os.path.isfile(full):
        return None
    return full


class Handler(http.server.BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"
    root = "."

    def answer(self, body):
        full = resolve(self.root, self.path)
        if full is None:
            self.send_error(404)
            return
        size = os.path.getsize(full)
        rng = parse_range(self.headers.get("Range"), size)
        if rng == "bad":
            self.send_response(416)
            self.send_header("Content-Range", f"bytes */{size}")
            self.send_header("Content-Length", "0")
            self.end_headers()
            return
        first, last = rng if rng else (0, size - 1)
        length = last - first + 1 if size else 0
        self.send_response(206 if rng else 200)
        self.send_header("Content-Type",
                         TYPES.get(os.path.splitext(full)[1], "application/octet-stream"))
        self.send_header("Accept-Ranges", "bytes")
        self.send_header("Content-Length", str(length))
        if rng:
            self.send_header("Content-Range", f"bytes {first}-{last}/{size}")
        self.end_headers()
        if not body:
            return
        try:
            with open(full, "rb") as f:
                f.seek(first)
                left = length
                while left > 0:
                    data = f.read(min(CHUNK, left))
                    if not data:
                        break
                    self.wfile.write(data)
                    left -= len(data)
        except (BrokenPipeError, ConnectionResetError):
            self.close_connection = True       # the reader closed first: its choice

    def handle(self):
        try:
            super().handle()
        except (BrokenPipeError, ConnectionResetError):
            pass                               # a reader that drops a kept-alive connection

    def do_GET(self):
        self.answer(True)

    def do_HEAD(self):
        self.answer(False)


def main(argv):
    p = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    p.add_argument("directory")
    p.add_argument("--port", type=int, default=8717)
    args = p.parse_args(argv)
    if not os.path.isdir(args.directory):
        print(f"range_server: {args.directory} is not a directory", file=sys.stderr)
        return 2
    Handler.root = args.directory
    server = http.server.ThreadingHTTPServer(("127.0.0.1", args.port), Handler)
    count = sum(len(files) for _, _, files in os.walk(args.directory))
    print(f"serving {count} files on http://127.0.0.1:{server.server_address[1]}/", flush=True)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
