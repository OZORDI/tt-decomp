#!/usr/bin/env python3
"""Two consoles without a game use a running server through the functions that the game calls.

    client_test.py path/to/tt-server path/to/client_console
"""

import http.server
import json
import os
import socket
import subprocess
import sys
import tempfile
import threading
import time
import unittest
import urllib.error
import urllib.request
from pathlib import Path

CONSOLE = sys.argv.pop(2)
SERVER = sys.argv.pop(1)
PASSWORD = "correct horse"

# XSESSION_CREATE_*
HOST, PRESENCE, STATS, MATCHMAKING, ARBITRATION, PEER_NETWORK, NO_JOIN_IN_PROGRESS = 1, 2, 4, 8, 0x10, 0x20, 0x400
ONLINE = PRESENCE | STATS | MATCHMAKING | PEER_NETWORK
RANKED = ONLINE | ARBITRATION | NO_JOIN_IN_PROGRESS

LOCAL, LIVE = 1, 2                          # eXUserSigninState
SIGNIN_CHANGED, MUTES_CHANGED, INVITE_ACCEPTED, FRIENDS_CHANGED = 0x0A, 0x11, 0x02000002, 0x04000001
TYPE, MODE = "800a", "800b"
WINS_OF_WEEK, WINS, LOSSES, PERCENTAGE, QUIT = 5, "20000019", "20000018", "2000001f", "20000020"
RATING, SKILL_VIEW, SCORE, TEAM = 0xFFFE, "ffff0000", "1000800a", "1000800b"
EXHIBITION_SKILL = "ffff0001"
ROUNDS = "10000007"                         # one of the properties that a session has
VIBRATION = "10040003"
PORT = 1000
LOCALHOST = 0x7F000001


def get_free_port():
    with socket.socket() as probe:
        probe.bind(("127.0.0.1", 0))
        return probe.getsockname()[1]


class Server:
    def __init__(self, folder):
        self.port = get_free_port()
        self.url = f"http://127.0.0.1:{self.port}"
        self.folder = folder
        self.start()

    def start(self):
        self.process = subprocess.Popen(
            [SERVER, "--listen", "127.0.0.1", "--port", str(self.port), "--data-dir", self.folder],
            stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True)
        assert "is online at" in self.process.stdout.readline()

    def stop(self):
        self.process.terminate()
        self.process.wait()
        self.process.stdout.close()

    def send(self, path, body=None, token=None):
        """What the web page does."""
        request = urllib.request.Request(f"{self.url}/api/v1/{path}", json.dumps(body or {}).encode(), method="POST")
        if token:
            request.add_header("Authorization", "Bearer " + token)
        with urllib.request.urlopen(request, timeout=10) as response:
            return json.load(response)


class Console:
    def __init__(self, server, gamertag, folder, is_new=True):
        self.server = server
        self.folder = folder
        environment = {**os.environ, "TT_CACHE_PATH": folder}
        if is_new:
            server.send("accounts", {"gamertag": gamertag, "password": PASSWORD})
            environment |= {"TT_SERVER": f"127.0.0.1:{server.port}", "TT_GAMERTAG": gamertag, "TT_PASSWORD": PASSWORD}
        self.log = open(Path(folder) / "log.txt", "a")
        self.process = subprocess.Popen([CONSOLE], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=self.log,
                                        text=True, env=environment)
        self.call("news")

    def call(self, *words):
        print(*words, file=self.process.stdin, flush=True)
        line = self.process.stdout.readline()
        if not line:
            raise AssertionError(f"the console has ended at {words}: {(Path(self.folder) / 'log.txt').read_text()}")
        return json.loads(line)

    def do(self, *words):
        """As call, for what has to succeed."""
        answer = self.call(*words)
        assert answer["error"] == 0, f"{words[0]}: {answer}"
        return answer

    def wait_for(self, command, is_right, seconds=15):
        end = time.monotonic() + seconds
        while True:
            answer = self.call(*command.split())
            if is_right(answer):
                return answer
            assert time.monotonic() < end, f"{command}: {answer}"
            time.sleep(0.05)

    def wait_for_news(self, news):
        return self.wait_for("news", lambda answer: any(entry[0] == news for entry in answer["news"]))

    def wait_until_online(self):
        state = self.wait_for("state", lambda answer: answer["state"] == LIVE)
        self.xuid = state["xuid"]
        self.name = state["name"]
        return self

    def get_page_token(self):
        login = self.server.send("sign-in", {"gamertag": self.name, "password": PASSWORD})
        answer = self.server.send("token", {"refresh_token": login["refresh_token"]})
        return answer["access_token"]

    def stop(self):
        self.process.stdin.close()
        self.process.wait()
        self.process.stdout.close()
        self.log.close()
        if os.environ.get("SHOW_LOGS"):
            print(self.folder, (Path(self.folder) / "log.txt").read_text(), file=sys.stderr)


class Proxy(http.server.ThreadingHTTPServer):
    """A server in front of another one that answers some requests itself. `answer` gets the last word of the path and the
    headers. It returns the text of an answer, a status, or None if the other server has to answer."""

    def __init__(self, url, answer):
        class Handler(http.server.BaseHTTPRequestHandler):
            def do_POST(self):
                sent = self.rfile.read(int(self.headers.get("Content-Length", 0)))
                body, status = answer(self.path.split("?")[0].rsplit("/", 1)[1], self.headers), 200
                if isinstance(body, int):
                    body, status = b'{"error": "none", "message": "none"}', body
                elif body is None:
                    headers = {"Authorization": self.headers.get("Authorization", ""), "Content-Type": "application/json"}
                    request = urllib.request.Request(url + self.path, sent or None, headers, method=self.command)
                    try:
                        with urllib.request.urlopen(request, timeout=30) as response:
                            body = response.read()
                    except urllib.error.HTTPError as error:
                        body, status = error.read(), error.code
                self.send_response(status)
                self.send_header("Content-Length", str(len(body)))
                self.end_headers()
                self.wfile.write(body)

            do_GET = do_PUT = do_PATCH = do_DELETE = do_POST

            def log_message(self, *arguments):
                pass

        super().__init__(("127.0.0.1", 0), Handler)

    def handle_error(self, request, address):
        pass                            # the console has given up


class ClientTest(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.folder = Path(folder.name)
        for name in ("server", "anna", "ben"):
            (self.folder / name).mkdir()
        self.server = Server(str(self.folder / "server"))
        self.addCleanup(lambda: self.server.stop())
        self.anna = Console(self.server, "Anna", str(self.folder / "anna"))
        self.addCleanup(lambda: self.anna.stop())
        self.ben = Console(self.server, "Ben", str(self.folder / "ben"))
        self.addCleanup(lambda: self.ben.stop())
        self.anna.wait_until_online()
        self.ben.wait_until_online()

    def host(self, flags, game_type, mode=1):
        for console in (self.anna, self.ben):
            console.do("context", TYPE, game_type)
            console.do("context", MODE, mode)
        self.anna.do("property", ROUNDS, 77)
        session = self.anna.do("create", f"{flags | HOST:x}", 2, 0)
        self.anna.do("join")
        self.anna.do("listen", session["info"], 1)
        return session

    def join(self, flags, info):
        session = self.ben.do("create", f"{flags:x}", 2, 0, info)
        self.ben.do("join")
        self.anna.do("join_remote", self.ben.xuid)
        self.ben.do("join_remote", self.anna.xuid)
        return session

    def make_friends(self):
        token = self.ben.get_page_token()
        self.server.send("friends", {"xuid": self.anna.xuid}, token)
        self.server.send("friends", {"xuid": self.ben.xuid}, self.anna.get_page_token())
        return token

    def test_signing_in(self):
        self.assertEqual((self.anna.name, self.ben.name), ("Anna", "Ben"))
        self.assertTrue(self.anna.call("state")["can_play"])
        self.anna.wait_for_news(SIGNIN_CHANGED)
        # The console knows the account when it starts again, and the player stays the same without the server.
        self.anna.stop()
        self.server.stop()
        self.anna = Console(self.server, "Anna", str(self.folder / "anna"), is_new=False)
        state = self.anna.call("state")
        self.assertEqual((state["state"], state["name"], state["xuid"]), (LOCAL, "Anna", self.anna.call("state")["xuid"]))
        self.server.start()
        self.anna.wait_until_online()

    def test_finding_a_match(self):
        created = self.host(ONLINE, game_type=1)
        self.assertEqual(self.ben.do("search", 0, 1)["sessions"], [])
        found, = self.ben.do("search", 1, 1)["sessions"]
        self.assertEqual((found["id"], found["host"], found["open"]), (created["id"], "Anna", 1))
        self.assertEqual(found["contexts"], {"0000800a": 1, "0000800b": 1})
        self.assertEqual(found["properties"], {ROUNDS: 77})
        quality = self.ben.do("measure", found["info"])
        self.assertEqual(quality["answers"], 8)
        self.assertLess(quality["time"], 100)
        joined = self.join(ONLINE, found["info"])
        self.assertEqual(joined["nonce"], created["nonce"])
        self.assertEqual(self.ben.do("search", 1, 1)["sessions"], [])       # it is full

        # Both have the same port on this computer, so the second one gets another; the relay does not care.
        self.anna.do("bind", PORT + 2074)
        self.ben.do("bind", PORT + 2074)
        address = self.ben.do("address", found["info"])["ip"]
        self.ben.call("send", address, PORT + 2074, "hello")
        packet = self.anna.call("receive")
        self.assertEqual((packet["text"], packet["port"], packet["is_known"]), ("hello", PORT + 2074, True))
        self.anna.call("send", packet["ip"], packet["port"], "x" * 1300)
        packet = self.ben.call("receive")
        self.assertEqual((packet["text"], packet["ip"]), ("x" * 1300, address))

        self.ben.do("leave")
        self.ben.do("delete")
        self.anna.do("leave_remote", self.ben.xuid)
        self.anna.do("listen", found["info"], 0)
        self.assertEqual(self.ben.do("measure", found["info"])["answers"], 0)
        self.anna.do("close")                                               # the server hears of that as well
        self.ben.wait_for("search 1 1", lambda answer: answer["error"] == 0 and not answer["sessions"])

    def test_ranked_match(self):
        session = self.host(RANKED, game_type=0)
        self.join(RANKED, session["info"])
        self.anna.do("arbitrate", session["nonce"])
        registered = self.ben.do("arbitrate", session["nonce"])["machines"]
        self.assertEqual(sorted(registered), sorted([[self.anna.xuid], [self.ben.xuid]]))
        for console in (self.anna, self.ben):
            console.do("start")
        for console in (self.anna, self.ben):
            for xuid, team in ((self.anna.xuid, 0), (self.ben.xuid, 1)):
                console.do("write_stats", xuid, SKILL_VIEW, SCORE, 2 - team, TEAM, team)
                console.do("write_stats", xuid, f"{WINS_OF_WEEK:x}", WINS, 1 - team, LOSSES, team, PERCENTAGE,
                           100 - 100 * team, QUIT, 0)
        for console in (self.anna, self.ben):
            console.do("end")

        view = f"{WINS_OF_WEEK:x}"
        stats, = self.ben.do("read_stats", view, 2, RATING, 1, self.ben.xuid, self.anna.xuid, "0009000000000001")["views"]
        self.assertEqual([(row["rank"], row["rating"]) for row in stats["rows"]], [(2, 0), (1, 1), (0, 0)])
        self.assertEqual(stats["rows"][1]["columns"], {str(RATING): 1, "1": 0})
        self.assertEqual(stats["rows"][0]["columns"], {str(RATING): 0, "1": 1})
        ranks, = self.ben.do("rank_stats", 1, 10, view, 1, RATING)["items"]
        self.assertEqual([(row["name"], row["rank"]) for row in ranks["rows"]], [("Anna", 1), ("Ben", 2)])
        self.assertEqual(ranks["total"], 2)
        near, = self.ben.do("near_stats", self.ben.xuid, 10, view, 1, RATING)["items"]
        self.assertEqual(len(near["rows"]), 2)
        skill, = self.anna.do("read_stats", EXHIBITION_SKILL, 2, 61, 62, self.anna.xuid, self.ben.xuid)["views"]
        self.assertGreater(skill["rows"][0]["columns"]["61"], skill["rows"][1]["columns"]["61"])
        self.assertEqual(skill["rows"][0]["columns"]["62"], 1)

    def test_invitation(self):
        session = self.host(ONLINE, game_type=1)
        self.assertEqual(self.anna.call("friends")["error"], 18)            # there are none
        token = self.make_friends()
        self.anna.wait_for_news(FRIENDS_CHANGED)
        friend, = self.anna.do("friends")["items"]
        self.assertEqual((friend["name"], friend["xuid"]), ("Ben", self.ben.xuid))
        self.assertEqual(friend["state"] & 1, 1)
        self.server.send(f"friends/{self.anna.xuid}/join", {}, token)       # from the page of Ben
        self.ben.wait_for_news(INVITE_ACCEPTED)
        invite = self.ben.do("invite")
        self.assertEqual((invite["info"], invite["is_invited"]), (session["info"], False))
        self.join(ONLINE, invite["info"])

    def test_profile(self):
        self.anna.do("achieve", 9)
        self.assertEqual(self.anna.do("achievements")["items"], [9])
        value = self.ben.wait_for(f"read_setting {self.anna.xuid} {VIBRATION}", lambda answer: answer["error"] == 0)
        own = self.anna.do("read_setting", self.anna.xuid, VIBRATION)
        self.assertEqual((value["value"], value["source"]), (own["value"], 2))
        self.assertFalse(self.ben.do("is_muted", self.anna.xuid)["is_muted"])
        self.ben.call("news")
        self.server.send(f"muted/{self.anna.xuid}", {}, self.ben.get_page_token())
        self.ben.wait_for_news(MUTES_CHANGED)
        self.ben.wait_for(f"is_muted {self.anna.xuid}", lambda answer: answer["is_muted"])
        # Another console of the same player gets the achievement from the server.
        self.anna.stop()
        (self.folder / "other").mkdir()
        (self.folder / "other" / "saved").mkdir()
        account = (self.folder / "anna" / "saved" / "live.txt").read_text().splitlines()
        account = [line if not line.startswith("machine") else "machine 020000000001" for line in account]
        (self.folder / "other" / "saved" / "live.txt").write_text("\n".join(account) + "\n")
        self.anna = Console(self.server, "Anna", str(self.folder / "other"), is_new=False)
        self.anna.wait_until_online()
        self.anna.wait_for("achievements", lambda answer: answer["items"] == [9])

    def test_server_starts_again(self):
        self.server.stop()
        self.server.start()
        self.anna.wait_for("state", lambda answer: answer["state"] == LOCAL, 30)
        self.anna.wait_until_online()
        self.host(ONLINE, game_type=1)

    def test_system_link(self):
        """Without the server two consoles of a local network still find each other's address."""
        session = self.anna.do("create", f"{HOST | PEER_NETWORK:x}", 2, 0)
        self.assertEqual(session["id"][:2], "00")
        self.ben.do("create", f"{PEER_NETWORK:x}", 2, 0, session["info"])
        self.anna.do("join")
        self.assertEqual(self.ben.do("search", 1, 1)["sessions"], [])

    def start_with_file(self, name, *lines):
        folder = self.folder / name
        (folder / "saved").mkdir(parents=True)
        (folder / "saved" / "sign_in.txt").write_bytes(b"\xef\xbb\xbf" + "\r\n".join(lines).encode())
        console = Console(self.server, name, str(folder), is_new=False)
        self.addCleanup(console.stop)
        return console, folder / "saved" / "sign_in.txt"

    def start_proxy(self, answer, url=None):
        proxy = Proxy(url or self.server.url, answer)
        self.addCleanup(proxy.server_close)
        self.addCleanup(proxy.shutdown)
        threading.Thread(target=proxy.serve_forever, daemon=True).start()
        return f"127.0.0.1:{proxy.server_port}"

    def test_sign_in_file(self):
        address = f"server 127.0.0.1:{self.server.port}"
        console, file = self.start_with_file("Carl", address, "gamertag Carl", f"password {PASSWORD}", "account new")
        console.wait_until_online()
        self.assertEqual(console.name, "Carl")
        self.assertEqual(file.read_text(), f"{address}\ngamertag Carl\n")
        for written in file.parent.parent.rglob("*.txt"):
            self.assertNotIn(PASSWORD, written.read_text())
        # A wrong password is taken out as well. It stays while there is no server.
        console, file = self.start_with_file("Dora", address, "gamertag Carl", "password wrong one")
        console.wait_for("state", lambda answer: "password" not in file.read_text())
        self.assertEqual(console.call("state")["state"], LOCAL)
        console, file = self.start_with_file("Emil", f"server 127.0.0.1:{get_free_port()}", "gamertag Emil", "password secret")
        time.sleep(1)
        self.assertIn("password secret", file.read_text())

    def test_wrong_answers(self):
        """A server that answers with anything at all cannot end the game."""
        texts = [b"[1, 2", b"[" * 100000, b'"text"', b"null", b"\xff\x00", b""]
        values = [5, -1, 1e300, 2**63, "zz", None, True, [], [1], ["a", None, {}], {}, {"a": []}]
        names = ["events", "players", "achievements", "sessions", "boards", "rows", "friends", "items", "settings", "registrants",
                 "id", "nonce", "session", "contexts", "properties", "host_name", "gamertag", "xuid", "columns", "error", "message"]

        count = 0

        def answer(name, headers):
            nonlocal count
            count += 1
            if name in ("info", "sign-in", "accounts", "token"):        # these are needed
                return None
            if count % 4 == 0:
                return texts[count // 4 % len(texts)]
            value = values[count // 4 % len(values)]
            inner = {name: value for name in names}
            return json.dumps(inner if count % 4 == 1 else {name: [inner, value] for name in names}
                              if count % 4 == 2 else {name: inner for name in names}).encode()

        proxy = self.start_proxy(answer)
        console, _ = self.start_with_file("Carl", f"server {proxy}", "gamertag Carl", f"password {PASSWORD}", "account new")
        console.wait_until_online()
        view = f"{WINS_OF_WEEK:x}"
        for _ in range(50):
            console.call("create", f"{RANKED | HOST:x}", 2, 0)
            for command in (["join"], ["arbitrate", "0"], ["search", 1, 1], ["read_stats", view, 2, RATING, 1, console.xuid],
                            ["rank_stats", 1, 10, view, 1, RATING], ["near_stats", console.xuid, 10, view, 1, RATING], ["friends"],
                            ["achievements"], ["read_setting", self.anna.xuid, VIBRATION], ["invite"], ["delete"], ["news"]):
                console.call(*command)
        self.assertGreater(count, 200)

    def sign_in_at(self, proxy, name="Carl"):
        console, _ = self.start_with_file(name, f"server {proxy}", f"gamertag {name}", f"password {PASSWORD}", "account new")
        return console.wait_until_online()

    def test_large_answers(self):
        """Correct JSON can still be too much."""
        texts = [b'{"events": ' + b"[" * 100000 + b"]" * 100000 + b"}", b'{"events": [' + b"{}," * 1300000 + b"{}]}"]
        count = 0

        def answer(name, headers):
            nonlocal count
            if name != "events":
                return None
            count += 1
            return texts[count % 2]

        console = self.sign_in_at(self.start_proxy(answer))
        started = time.monotonic()
        while count < 10:
            console.call("state")
            time.sleep(0.05)
        self.assertLess(time.monotonic() - started, 10)

    def test_fast_answers(self):
        """A server that answers at once, or tells the same thing again and again, does not keep the console busy."""
        counts = {}

        def answer(name, headers):
            counts[name] = counts.get(name, 0) + 1
            if name == "events":
                return json.dumps({"events": [{"id": counts[name] * 100 + i, "type": "muted"} for i in range(100)]}).encode()
            return None

        self.sign_in_at(self.start_proxy(answer))
        counts.clear()
        time.sleep(2)
        self.assertLess(counts["events"], 40)
        self.assertLess(counts["muted"], 40)
        self.assertGreater(counts["muted"], 5)

    def test_arbitration_of_many(self):
        players = 4

        def answer(name, headers):
            if name != "arbitrate":
                return None
            return json.dumps({"registrants": [{"machine": f"{i:016x}", "players": [f"{i:08x}{k:08x}" for k in range(players)]}
                                               for i in range(1, 5)]}).encode()

        console = self.sign_in_at(self.start_proxy(answer))
        console.do("create", f"{RANKED | HOST:x}", 2, 0)
        console.do("join")
        result = console.do("arbitrate", 0)
        self.assertEqual(result["players"], [f"{i:08x}{k:08x}" for i in range(1, 5) for k in range(4)])
        players = 8
        self.assertNotEqual(console.call("arbitrate", 0)["error"], 0)

    def test_slow_server(self):
        """The game does not wait where it has no use for the answer."""
        def answer(name, headers):
            if name == "modify":
                time.sleep(3)

        console = self.sign_in_at(self.start_proxy(answer))
        console.do("create", f"{ONLINE | HOST:x}", 2, 0)
        started = time.monotonic()
        console.do("modify_and_go_on", f"{ONLINE | HOST:x}", 2, 0)
        self.assertLess(time.monotonic() - started, 1)

    def test_key_of_another_server(self):
        """The player gets an account of a second server while the console is online at the first one."""
        (self.folder / "second").mkdir()
        second = Server(str(self.folder / "second"))
        self.addCleanup(second.stop)
        given, seen = [], []

        def answer(name, headers):
            if name == "accounts":
                time.sleep(1)           # so that the console is online at the first server by then
            seen.append(headers.get("Authorization"))

        folder = self.folder / "anna" / "saved"
        self.anna.stop()
        proxy = self.start_proxy(answer, second.url)
        (folder / "sign_in.txt").write_text(f"server {proxy}\ngamertag Anna\npassword {PASSWORD}\naccount new\n")
        first = self.start_proxy(lambda name, headers: given.append(headers.get("Authorization")))
        account = (folder / "live.txt").read_text().replace(self.server.url, f"http://{first}")
        (folder / "live.txt").write_text(account)
        self.anna = Console(self.server, "Anna", str(self.folder / "anna"), is_new=False)
        self.anna.wait_until_online()
        end = time.monotonic() + 3
        while time.monotonic() < end:
            self.anna.call("friends")
        keys = {key for key in given if key}
        self.assertTrue(keys and any(seen), (given, seen))
        self.assertFalse(keys & set(seen))

    def test_password_stays(self):
        """Only an answer of the server takes the password out of the file."""
        def answer(name, headers):
            if name == "sign-in":
                return 503

        _, file = self.start_with_file("Carl", f"server {self.start_proxy(answer)}", "gamertag Carl", "password secret")
        # An address that does not look like one of the home network; nothing is sent there without encryption.
        console, number = self.start_with_file("Dora", f"server {LOCALHOST}:{self.server.port}", "gamertag Dora",
                                               f"password {PASSWORD}", "account new")
        time.sleep(2)
        self.assertIn("password secret", file.read_text())
        self.assertIn(PASSWORD, number.read_text())
        self.assertEqual(console.call("state")["state"], LOCAL)
        self.assertIn("no encryption", (Path(console.folder) / "log.txt").read_text())

    def test_end_of_the_game(self):
        token = self.make_friends()
        self.anna.stop()
        request = urllib.request.Request(self.server.url + "/api/v1/friends", headers={"Authorization": "Bearer " + token})
        with urllib.request.urlopen(request, timeout=10) as response:
            self.assertFalse(json.load(response)["friends"][0]["is_online"])

    def test_voice_codec(self):
        self.assertGreater(self.anna.do("codec")["ratio"], 20)


if __name__ == "__main__":
    unittest.main()
