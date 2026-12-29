"""Single-process loopback service. Run behind a TLS reverse proxy."""
from collections import Counter
from http.server import BaseHTTPRequestHandler, HTTPServer
import json
import re
import time

TTL = 60
MAX_SESSIONS = 10000
KEY = re.compile("[0-9a-f]{64}")


class Registry:
    def __init__(self):
        self.sessions = {}

    def expire(self, now):
        for k, v in list(self.sessions.items()):
            if now - v[0] >= TTL:
                del self.sessions[k]

    def beat(self, obj, now):
        if not isinstance(obj, dict) or set(obj) != {"room", "proof", "slot", "session", "query"}:
            raise ValueError
        token, room, slot, proof, query = (obj[k] for k in ("session", "room", "slot", "proof", "query"))
        if not all(type(x) is str for x in (token, room, proof, query)) or type(slot) is not int:
            raise ValueError
        if not KEY.fullmatch(token) or (query and not KEY.fullmatch(query)):
            raise ValueError
        if room:
            if not KEY.fullmatch(room) or not KEY.fullmatch(proof) or not 0 <= slot < 64:
                raise ValueError
        elif slot != -1 or proof:
            raise ValueError
        self.expire(now)
        old = self.sessions.get(token)
        if (old and now - old[0] < 10) or (not old and len(self.sessions) >= MAX_SESSIONS):
            raise BlockingIOError
        self.sessions[token] = (now, room, slot, proof)
        occupied = Counter((r, i) for _, r, i, _ in self.sessions.values() if r)
        total = len(occupied) + sum(not r for _, r, _, _ in self.sessions.values())
        count = sum(r == query for r, _ in occupied)
        # Never resolve a contested slot, even when both clients claim the same proof.
        rows = [(i, p) for _, r, i, p in self.sessions.values()
                if room and room == r and occupied[r, i] == 1]
        return " ".join([str(total), str(count), str(len(rows))] + [f"{i} {p}" for i, p in rows])


class Handler(BaseHTTPRequestHandler):
    timeout = 3

    def log_message(self, *args):
        pass

    def do_POST(self):
        try:
            size = int(self.headers.get("Content-Length", "0"))
            if self.path != "/v1/beat" or not 1 <= size <= 512 or self.headers.get("Transfer-Encoding"):
                raise ValueError
            body = self.server.registry.beat(json.loads(self.rfile.read(size)), time.monotonic()).encode()
        except BlockingIOError:
            self.send_error(429)
            return
        except (ValueError, RecursionError):
            self.send_error(400)
            return
        self.send_response(200)
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Content-Type", "text/plain")
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(body)


class Server(HTTPServer):
    def service_actions(self):
        now = time.monotonic()
        if now >= self.next_cleanup:
            self.registry.expire(now)
            self.next_cleanup = now + 1


if __name__ == "__main__":
    with Server(("127.0.0.1", 8787), Handler) as server:
        server.registry = Registry()
        server.next_cleanup = 0
        server.serve_forever()
