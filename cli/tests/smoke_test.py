"""Exercise the documented entry point using only the Python standard library."""

import http.server
import json
import pathlib
import subprocess
import threading
import unittest


class Handler(http.server.BaseHTTPRequestHandler):
    def do_POST(self):
        body = json.loads(self.rfile.read(int(self.headers["Content-Length"])))
        self.server.requests.append((self.path, body))
        payload = b'{"results":[],"time_ms":3}'
        self.send_response(200)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(payload)))
        self.end_headers()
        self.wfile.write(payload)

    def log_message(self, *args):
        pass


class SmokeTest(unittest.TestCase):
    def invoke(self, *args):
        return subprocess.run(
            ["./search", *args], cwd=pathlib.Path(__file__).resolve().parents[1],
            capture_output=True, text=True, timeout=10,
        )

    def test_help_and_usage(self):
        for args in (("--help",), ("-h",), ("--server", "http://127.0.0.1:1", "--help")):
            result = self.invoke(*args)
            self.assertEqual(result.returncode, 0)
            self.assertIn("[--] QUERY", result.stdout)
            self.assertEqual(result.stderr, "")
        result = self.invoke()
        self.assertEqual(result.returncode, 2)
        self.assertEqual(result.stdout, "")
        self.assertIn("[--] QUERY", result.stderr)

    def test_entry_point_posts_hyphen_and_help_queries(self):
        server = http.server.HTTPServer(("127.0.0.1", 0), Handler)
        server.requests = []
        thread = threading.Thread(target=server.serve_forever)
        thread.start()
        try:
            for query in ("-parallel computing", "--help"):
                result = self.invoke("--server", f"http://127.0.0.1:{server.server_port}", "--", query)
                self.assertEqual(result.returncode, 0)
                self.assertEqual(result.stdout, "No documents matched in 3.0 ms\n")
                self.assertEqual(result.stderr, "")
                self.assertEqual(server.requests[-1], ("/api/search", {"query": query, "mode": "keyword"}))
        finally:
            server.shutdown()
            thread.join()
            server.server_close()


if __name__ == "__main__":
    unittest.main()
