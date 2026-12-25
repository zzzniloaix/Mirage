"""Tests of eval/consistency/range_server.py: the Range header, the paths it
serves, and one server answering whole files and ranges on 127.0.0.1."""

import http.client
import os
import sys
import tempfile
import threading
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import range_server as rs  # noqa: E402


class ParseRange(unittest.TestCase):
    def test_absent(self):
        self.assertIsNone(rs.parse_range(None, 100))

    def test_closed_open_and_suffix(self):
        self.assertEqual(rs.parse_range("bytes=10-19", 100), (10, 19))
        self.assertEqual(rs.parse_range("bytes=10-", 100), (10, 99))
        self.assertEqual(rs.parse_range("bytes=-10", 100), (90, 99))
        self.assertEqual(rs.parse_range("bytes=-500", 100), (0, 99))

    def test_last_is_clamped_to_the_file(self):
        self.assertEqual(rs.parse_range("bytes=90-500", 100), (90, 99))

    def test_unsatisfiable_or_not_one_range_of_bytes(self):
        for header in ("bytes=100-", "bytes=20-10", "bytes=-", "bytes=-0", "items=0-1",
                       "bytes=0-1,5-6", "bytes=a-b"):
            self.assertEqual(rs.parse_range(header, 100), "bad", header)
        self.assertEqual(rs.parse_range("bytes=0-", 0), "bad")


class Resolve(unittest.TestCase):
    def test_only_files_under_the_directory(self):
        with tempfile.TemporaryDirectory() as top:
            root = os.path.join(top, "root")
            os.makedirs(os.path.join(root, "v1"))
            open(os.path.join(root, "v1", "a.mp4"), "wb").write(b"x")
            open(os.path.join(top, "outside.txt"), "wb").write(b"y")
            os.symlink(os.path.join(top, "outside.txt"), os.path.join(root, "link.txt"))
            self.assertEqual(rs.resolve(root, "/v1/a.mp4?x=1"),
                             os.path.realpath(os.path.join(root, "v1", "a.mp4")))
            for path in ("/", "/v1", "/v1/", "/../outside.txt", "/v1/../../outside.txt",
                         "/link.txt", "/missing"):
                self.assertIsNone(rs.resolve(root, path), path)


class Served(unittest.TestCase):
    def setUp(self):
        self.dir = tempfile.TemporaryDirectory()
        self.data = bytes(range(256)) * 40
        with open(os.path.join(self.dir.name, "main.mp4"), "wb") as f:
            f.write(self.data)
        handler = type("H", (rs.Handler,), {"root": self.dir.name,
                                            "log_message": lambda *a: None})
        self.server = rs.http.server.ThreadingHTTPServer(("127.0.0.1", 0), handler)
        self.thread = threading.Thread(target=self.server.serve_forever, daemon=True)
        self.thread.start()
        self.conn = http.client.HTTPConnection("127.0.0.1", self.server.server_address[1],
                                               timeout=10)

    def tearDown(self):
        self.conn.close()
        self.server.shutdown()
        self.server.server_close()
        self.dir.cleanup()

    def get(self, path, headers=None, method="GET"):
        self.conn.request(method, path, headers=headers or {})
        r = self.conn.getresponse()
        return r, r.read()

    def test_whole_file_range_and_errors_on_one_connection(self):
        r, body = self.get("/main.mp4")
        self.assertEqual((r.status, body), (200, self.data))
        self.assertEqual(r.getheader("Accept-Ranges"), "bytes")
        r, body = self.get("/main.mp4", {"Range": "bytes=100-299"})
        self.assertEqual((r.status, body), (206, self.data[100:300]))
        self.assertEqual(r.getheader("Content-Range"), f"bytes 100-299/{len(self.data)}")
        r, body = self.get("/main.mp4", {"Range": "bytes=10000-"})
        self.assertEqual((r.status, body), (206, self.data[10000:]))
        r, body = self.get("/main.mp4", {"Range": f"bytes={len(self.data)}-"})
        self.assertEqual((r.status, body), (416, b""))
        r, body = self.get("/main.mp4", method="HEAD")
        self.assertEqual((r.status, body, r.getheader("Content-Length")),
                         (200, b"", str(len(self.data))))
        r, _ = self.get("/../main.mp4")
        self.assertEqual(r.status, 404)

    def test_a_reader_that_resets_its_connection_leaves_no_traceback(self):
        import contextlib
        import io
        import socket
        import struct
        import time
        err = io.StringIO()
        with contextlib.redirect_stderr(err):
            s = socket.create_connection(("127.0.0.1", self.server.server_address[1]))
            s.sendall(b"GET /main.mp4 HTTP/1.1\r\nHost: x\r\nRange: bytes=0-9\r\n\r\n")
            s.recv(4096)
            s.setsockopt(socket.SOL_SOCKET, socket.SO_LINGER, struct.pack("ii", 1, 0))
            s.close()                              # a reset, with the connection kept alive
            time.sleep(0.3)
        self.assertNotIn("Traceback", err.getvalue())


if __name__ == "__main__":
    unittest.main()
