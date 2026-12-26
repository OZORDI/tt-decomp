#!/usr/bin/env python3
"""Two players and a stranger use a running server as the game and the web page do.

    service_test.py path/to/tt-server
"""

import json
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

PROGRAM = sys.argv.pop(1) if len(sys.argv) > 1 else "tt-server"
TITLE = "545407df"
PASSWORD = "correct horse"

# XSESSION_CREATE_*
PRESENCE, STATS, MATCHMAKING, ARBITRATION, NO_JOIN_IN_PROGRESS = 0x2, 0x4, 0x8, 0x10, 0x400
RANKED = PRESENCE | STATS | MATCHMAKING | ARBITRATION | NO_JOIN_IN_PROGRESS
STANDARD = PRESENCE | STATS | MATCHMAKING

TYPE, MODE = "800a", "800b"
SKILL_VIEW, SCORE, TEAM = 0xFFFF0000, "1000800a", "1000800b"
WINS_OF_WEEK = 5


class Failure(Exception):
    def __init__(self, status, body):
        super().__init__(f"{status} {body}")
        self.status = status
        self.code = body.get("error")


class Client:
    def __init__(self, url):
        self.url = url
        self.token = None

    def send(self, method, path, body=None, timeout=40):
        data = json.dumps(body).encode() if body is not None else None
        request = urllib.request.Request(f"{self.url}/api/v1/{path}", data, method=method)
        if self.token:
            request.add_header("Authorization", "Bearer " + self.token)
        try:
            with urllib.request.urlopen(request, timeout=timeout) as response:
                return json.load(response)
        except urllib.error.HTTPError as error:
            raise Failure(error.code, json.load(error)) from None

    def get(self, path):
        return self.send("GET", path)

    def post(self, path, body=None):
        return self.send("POST", path, body or {})


class Player(Client):
    """A console with a player who is signed in."""

    def __init__(self, url, gamertag, machine):
        super().__init__(url)
        self.gamertag = gamertag
        self.machine = machine
        self.refresh = self.post("accounts", {"gamertag": gamertag, "password": PASSWORD})["refresh_token"]
        self.last_event = 0
        self.connect()

    def connect(self, **more):
        login = self.post("token", {"refresh_token": self.refresh, "machine": self.machine,
                                    "title_id": TITLE, **more})
        self.token = login["access_token"]
        self.xuid = login["xuid"]
        self.address = login["address"]
        self.relay = login["relay"]
        return login

    def events(self, wait_ms=0):
        events = self.get(f"events?after={self.last_event}&wait_ms={wait_ms}")["events"]
        if events:
            self.last_event = events[-1]["id"]
        return events

    def create(self, flags, contexts, public=2, private=0):
        return self.post("sessions", {"flags": flags, "public_slots": public, "private_slots": private,
                                      "contexts": contexts})

    def act(self, session, action, **body):
        return self.post(f"sessions/{session['id']}/{action}", body)

    def join(self, session, *players):
        return self.act(session, "join", players=[{"xuid": player.xuid} for player in players])


class Server:
    def __init__(self, directory, *options):
        with socket.socket() as probe:
            probe.bind(("127.0.0.1", 0))
            self.port = probe.getsockname()[1]
        self.url = f"http://127.0.0.1:{self.port}"
        self.process = subprocess.Popen(
            [PROGRAM, "--listen", "127.0.0.1", "--port", str(self.port), "--data-dir", str(directory), *options],
            stdout=subprocess.PIPE, text=True)
        if "online" not in self.process.stdout.readline():
            raise RuntimeError("the server did not start")

    def stop(self):
        self.process.terminate()
        code = self.process.wait(timeout=15)
        self.process.stdout.close()
        return code


class ServiceTest(unittest.TestCase):
    count = 0

    @classmethod
    def setUpClass(cls):
        cls.directory = tempfile.TemporaryDirectory()
        # Behind a "proxy", so that each test can come from another address.
        cls.server = Server(Path(cls.directory.name) / "data", "--behind-proxy")

    @classmethod
    def tearDownClass(cls):
        assert cls.server.stop() == 0
        cls.directory.cleanup()

    def setUp(self):
        ServiceTest.count += 1
        self.address = f"10.0.0.{self.count}"
        opener = urllib.request.build_opener()
        opener.addheaders = [("X-Forwarded-For", "1.2.3.4, " + self.address)]
        urllib.request.install_opener(opener)

    def player(self, name):
        number = ServiceTest.count
        return Player(self.server.url, f"{name} {number}", f"0200{number:04x}{sum(name.encode()):04x}")

    def friends(self):
        anna, ben = self.player("Anna"), self.player("Ben")
        anna.post("friends", {"gamertag": ben.gamertag.lower()})
        self.assertEqual(ben.get("friends")["friends"][0]["friend"], "is_asking")
        self.assertEqual(anna.get("friends")["friends"][0]["friend"], "asked")
        self.assertNotIn("presence", anna.get("friends")["friends"][0])
        ben.post("friends", {"xuid": anna.xuid})
        return anna, ben

    def assertFails(self, code, function, *arguments, **named):
        with self.assertRaises(Failure) as caught:
            function(*arguments, **named)
        self.assertEqual(caught.exception.code, code)

    def test_accounts(self):
        client = Client(self.server.url)
        self.assertEqual(client.get("info")["title_id"], "00000000" + TITLE)
        for bad in ("", "1abc", "a" * 16, "two  spaces", "end ", "ümlaut", "<b>"):
            self.assertFails("bad_gamertag", client.post, "accounts", {"gamertag": bad, "password": PASSWORD})

    def test_passwords(self):
        anna = self.player("Anna")
        client = Client(self.server.url)
        self.assertFails("bad_password", client.post, "accounts", {"gamertag": "Short", "password": "1234567"})
        self.assertFails("gamertag_taken", client.post, "accounts",
                         {"gamertag": anna.gamertag.upper(), "password": PASSWORD})
        self.assertFails("wrong_password", client.post, "sign-in",
                         {"gamertag": anna.gamertag, "password": "wrong horse"})
        self.assertFails("wrong_password", client.post, "sign-in", {"gamertag": "Nobody", "password": PASSWORD})
        self.assertFails("wrong_title", client.post, "token",
                         {"refresh_token": anna.refresh, "machine": anna.machine, "title_id": "1"})
        signed_in = client.post("sign-in", {"gamertag": anna.gamertag.lower(), "password": PASSWORD})
        self.assertEqual(signed_in["xuid"], anna.xuid)
        self.assertTrue(anna.xuid.startswith("0009"))
        self.assertFails("not_signed_in", client.get, "friends")
        changed = anna.post("password", {"password": PASSWORD, "new_password": "another horse"})
        self.assertFails("not_signed_in", anna.get, "friends")
        self.assertFails("sign_in_again", anna.connect)
        anna.refresh = changed["refresh_token"]
        anna.connect()

    def test_too_many_attempts(self):
        client = Client(self.server.url)
        wrong = {"gamertag": "Nobody", "password": "wrong horse"}
        for _ in range(10):
            self.assertFails("wrong_password", client.post, "sign-in", wrong)
        self.assertFails("too_many_attempts", client.post, "sign-in", wrong)

    def test_one_console_per_player(self):
        anna = self.player("Anna")
        old_token, address = anna.token, anna.address
        anna.connect(is_renewal=True)
        self.assertNotEqual(anna.token, old_token)
        self.assertEqual(anna.address, address)
        first = anna.machine
        anna.machine = "020000000001"
        anna.connect()
        anna.machine = first
        self.assertFails("signed_in_elsewhere", anna.connect, is_renewal=True)
        stale = Client(self.server.url)
        stale.token = old_token
        self.assertFails("not_signed_in", stale.get, "friends")

    def test_sessions_of_a_killed_game_are_closed(self):
        ann = self.player("Ann")
        ann.connect(run="first")
        for _ in range(8):
            session = ann.create(STANDARD, {})
        self.assertFails("too_many_sessions", ann.create, STANDARD, {})
        ann.connect(run="first")            # the connection was gone for a moment
        ann.act(session, "modify", flags=STANDARD, public_slots=2, private_slots=0)
        ann.connect(run="second")           # the game has started again
        self.assertFails("no_session", ann.act, session, "end")
        ann.create(STANDARD, {})

    def test_web_page(self):
        anna = self.player("Anna")
        page = Client(self.server.url)
        code = anna.post("page-code")["code"]
        page.token = page.post("page-token", {"code": code})["access_token"]
        self.assertFails("sign_in_again", Client(self.server.url).post, "page-token", {"code": code})
        self.assertEqual(page.get(f"players/{anna.xuid}")["gamertag"], anna.gamertag)
        self.assertFails("console_only", page.get, "events?after=0")
        self.assertFails("console_only", page.post, "achievements", {"ids": [1]})
        self.assertFails("console_only", page.post, "sessions", {})
        for path, kind in (("/", "text/html"), ("/guide.js", "text/javascript"), ("/guide.css", "text/css")):
            with urllib.request.urlopen(self.server.url + path) as response:
                self.assertTrue(response.headers["Content-Type"].startswith(kind))
                source = Path(__file__).parent.parent / "web" / (path[1:] or "index.html")
                self.assertEqual(response.read(), source.read_bytes())

    def test_bad_requests(self):
        anna = self.player("Anna")
        self.assertFails("not_found", anna.get, "nothing")
        self.assertFails("bad_request", anna.post, "sessions", {"flags": "x"})
        self.assertFails("bad_request", anna.send, "POST", "friends", [1])
        self.assertFails("no_session", anna.act, {"id": "ae00000000000001"}, "start")
        self.assertFails("no_leaderboard", anna.get, "leaderboards/99999")

    def test_friends_and_presence(self):
        anna, ben = self.friends()
        ben.events()
        waiting = []
        listener = threading.Thread(target=lambda: waiting.extend(ben.events(wait_ms=20000)))
        started = time.monotonic()
        listener.start()
        time.sleep(0.3)
        anna.post("presence", {"contexts": {"8001": 1}, "properties": {}})
        listener.join()
        self.assertLess(time.monotonic() - started, 5)
        self.assertEqual([event["type"] for event in waiting], ["friends"])
        friend = ben.get("friends")["friends"][0]
        self.assertTrue(friend["is_online"])
        self.assertTrue(friend["presence"])
        anna.post("sign-out", {"refresh_token": anna.refresh, "is_console": True})
        self.assertFalse(ben.get("friends")["friends"][0]["is_online"])
        ben.send("DELETE", "friends/" + anna.xuid)
        self.assertEqual(ben.get("friends")["friends"], [])

    def test_waiting_ends(self):
        anna = self.player("Anna")
        started = time.monotonic()
        self.assertEqual(anna.events(wait_ms=700), [])
        self.assertGreater(time.monotonic() - started, 0.5)

    def test_invitations(self):
        anna, ben = self.friends()
        self.assertFails("no_session", anna.post, "invites", {"xuid": ben.xuid})
        session = anna.create(PRESENCE, {TYPE: 1, MODE: 1}, public=0, private=2)
        anna.act(session, "join", players=[{"xuid": anna.xuid, "is_private": True}])
        self.assertTrue(anna.get("friends")["can_invite"])
        self.assertFalse(ben.get("friends")["friends"][0]["is_joinable"])     # private slots need an invitation
        anna.post("invites", {"xuid": ben.xuid})
        anna.post("invites", {"xuid": ben.xuid})
        invites = ben.get("invites")["invites"]
        self.assertEqual([invite["gamertag"] for invite in invites], [anna.gamertag])
        ben.events()
        ben.post(f"invites/{invites[0]['id']}/accept")
        event = ben.events()[-1]
        self.assertEqual((event["type"], event["inviter"]), ("join", anna.xuid))
        self.assertEqual(event["session"], session)
        self.assertEqual(ben.act(session, "attach"), session)
        anna.act(session, "join", players=[{"xuid": ben.xuid, "is_private": True}])
        self.assertFalse(anna.get("friends")["can_invite"])
        self.assertEqual(ben.get("recent")["players"][0]["xuid"], anna.xuid)

    def test_join_a_friend(self):
        anna, ben = self.friends()
        self.assertFails("not_joinable", ben.post, f"friends/{anna.xuid}/join")
        session = anna.create(STANDARD, {TYPE: 1, MODE: 1})
        anna.join(session, anna)
        self.assertTrue(ben.get("friends")["friends"][0]["is_joinable"])
        ben.post(f"friends/{anna.xuid}/join")
        self.assertFalse(ben.events()[-1]["is_invited"])

    def test_mute(self):
        anna, ben = self.player("Anna"), self.player("Ben")
        session = anna.create(STANDARD, {TYPE: 1, MODE: 3})
        anna.join(session, anna)
        search = {"contexts": {TYPE: 1, MODE: 3}}
        self.assertEqual(len(ben.post("sessions/search", search)["sessions"]), 1)
        ben.post("muted/" + anna.xuid)
        self.assertEqual(ben.get("muted")["players"][0]["gamertag"], anna.gamertag)
        self.assertEqual(ben.events()[-1]["type"], "muted")
        self.assertEqual(ben.post("sessions/search", search)["sessions"], [])
        ben.send("DELETE", "muted/" + anna.xuid)
        self.assertEqual(ben.get("muted")["players"], [])

    def test_search(self):
        anna, ben = self.player("Anna"), self.player("Ben")
        session = anna.create(STANDARD, {TYPE: 1, MODE: 2})
        anna.join(session, anna)
        self.assertEqual(anna.post("sessions/search", {"contexts": {MODE: 2}})["sessions"], [])
        self.assertEqual(ben.post("sessions/search", {"contexts": {TYPE: 0, MODE: 2}})["sessions"], [])
        found = ben.post("sessions/search", {"contexts": {TYPE: 1, MODE: 2}})["sessions"][0]
        self.assertEqual((found["id"], found["key"]), (session["id"], session["key"]))
        self.assertEqual((found["filled_public"], found["open_public"]), (1, 1))
        self.assertEqual(found["address"], anna.address)
        self.assertNotIn("nonce", found)
        ben.act(found, "attach")
        anna.join(session, ben)
        carl = self.player("Carl")
        self.assertEqual(carl.post("sessions/search", {"contexts": {TYPE: 1, MODE: 2}})["sessions"], [])
        self.assertFails("not_in_session", carl.act, session, "start")
        self.assertFails("session_full", anna.join, session, carl)
        anna.act(session, "detach")
        self.assertFails("no_host", carl.act, session, "attach")
        ben.act(session, "detach")
        self.assertFails("no_session", carl.act, session, "attach")

    def play(self, anna, ben, flags, contexts, reports):
        session = anna.create(flags, contexts)
        ben.act(session, "attach")
        for player in (anna, ben):
            player.join(session, anna, ben)
        if flags & ARBITRATION:
            self.assertFails("wrong_nonce", ben.act, session, "arbitrate", nonce="1")
            anna.act(session, "arbitrate", nonce=session["nonce"])
            registrants = ben.act(session, "arbitrate", nonce=session["nonce"])["registrants"]
            self.assertEqual({entry["machine"] for entry in registrants}, {anna.machine, ben.machine})
        for player in (anna, ben):
            player.act(session, "start")
        for reporter, winner in reports:
            for player in (anna, ben):
                is_winner = player is winner
                reporter.act(session, "stats", xuid=player.xuid, views=[
                    {"id": WINS_OF_WEEK, "properties": {self.wins: int(is_winner)}},
                    {"id": SKILL_VIEW, "properties": {SCORE: int(is_winner), TEAM: 0 if player is anna else 1}}])
        for player in (anna, ben):
            player.act(session, "end")
            player.act(session, "detach")

    @staticmethod
    def get_wins_property():
        title = json.loads((Path(__file__).parent.parent / "titles/table-tennis.json").read_text())
        return str(next(board for board in title["leaderboards"] if board["id"] == WINS_OF_WEEK)["rating"])

    def wins_of(self, *players):
        rows = players[0].post("leaderboards/read", {"boards": [WINS_OF_WEEK],
                                                     "players": [player.xuid for player in players]})
        return [row["rating"] for row in rows["boards"][0]["rows"]]

    def test_results(self):
        self.wins = self.get_wins_property()
        anna, ben = self.friends()
        contexts = {TYPE: 0, MODE: 1}
        self.play(anna, ben, RANKED, contexts, [(anna, anna), (ben, anna)])
        self.assertEqual(self.wins_of(anna, ben), [1, 0])
        # In a ranked match nobody can say about himself that he has won.
        self.play(anna, ben, RANKED, contexts, [(anna, anna), (ben, ben)])
        self.assertEqual(self.wins_of(anna, ben), [1, 0])
        self.play(anna, ben, STANDARD, {TYPE: 1, MODE: 1}, [(anna, anna), (ben, anna)])
        self.assertEqual(self.wins_of(anna, ben), [2, 0])

        rows = ben.get(f"leaderboards/{WINS_OF_WEEK}?around={ben.xuid}")["rows"]
        self.assertIn(ben.xuid, [row["xuid"] for row in rows])
        rows = ben.get(f"leaderboards/{WINS_OF_WEEK}?friends=1&count=10")["rows"]
        self.assertEqual(rows[0]["gamertag"], anna.gamertag)
        skills = [skill for skill in ben.get(f"players/{anna.xuid}")["skills"] if skill["games"]]
        self.assertEqual([skill["games"] for skill in skills], [2])          # not the standard match

    def test_player_who_leaves(self):
        self.wins = "0"
        anna, ben = self.player("Anna"), self.player("Ben")
        session = anna.create(RANKED, {TYPE: 0, MODE: 1})
        ben.act(session, "attach")
        anna.join(session, anna, ben)
        anna.act(session, "start")
        ben.act(session, "start")
        anna.act(session, "stats", xuid=anna.xuid,
                 views=[{"id": SKILL_VIEW, "properties": {SCORE: 1, TEAM: 0}}])
        anna.act(session, "stats", xuid=ben.xuid,
                 views=[{"id": SKILL_VIEW, "properties": {SCORE: 0, TEAM: 1}}])
        anna.act(session, "end")
        ben.post("sign-out", {"refresh_token": ben.refresh, "is_console": True})
        skills = anna.get(f"players/{anna.xuid}")["skills"]
        self.assertEqual(sum(skill["games"] for skill in skills), 1)
        self.assertFails("not_playing", anna.act, session, "stats", xuid=anna.xuid, views=[])

    def test_rematch(self):
        anna, ben = self.player("Anna"), self.player("Ben")
        session = anna.create(STANDARD, {TYPE: 1, MODE: 4})
        ben.act(session, "attach")
        anna.join(session, anna, ben)
        views = [{"id": WINS_OF_WEEK, "properties": {self.get_wins_property(): 1}}]
        for count in (1, 2):
            for player in (ben, anna):
                player.act(session, "start")
            anna.act(session, "stats", xuid=anna.xuid, views=views)
            anna.act(session, "end")
            self.assertEqual(self.wins_of(anna), [count - 1])
            ben.act(session, "end")
            self.assertEqual(self.wins_of(anna), [count])

    def test_achievements_and_settings(self):
        anna, ben = self.player("Anna"), self.player("Ben")
        known = anna.get(f"players/{anna.xuid}/achievements")["achievements"]
        first = known[0]["id"]
        self.assertEqual(anna.post("achievements", {"ids": [first]})["added"], [first])
        self.assertEqual(anna.post("achievements", {"ids": [first]})["added"], [])
        self.assertFails("no_achievement", anna.post, "achievements", {"ids": [9999]})
        seen = ben.get(f"players/{anna.xuid}/achievements")["achievements"]
        self.assertGreater(seen[0]["achieved"], 0)
        self.assertEqual(ben.get(f"players/{anna.xuid}")["gamerscore"], known[0]["gamerscore"])
        anna.post("settings", {"settings": {"10040002": -3}})
        self.assertEqual(ben.get(f"players/{anna.xuid}/settings")["settings"], {"0000000010040002": -3})

    def test_delete_account(self):
        anna, ben = self.friends()
        self.assertFails("wrong_password", anna.post, "delete-account", {"password": "wrong horse"})
        anna.post("delete-account", {"password": PASSWORD})
        self.assertEqual(ben.get("friends")["friends"], [])
        self.assertFails("no_player", ben.get, "players/" + anna.xuid)


class LifeTest(unittest.TestCase):
    def test_restart_and_signup(self):
        with tempfile.TemporaryDirectory() as directory:
            data = Path(directory) / "data"
            server = Server(data, "--signup-code", "ping", "--behind-proxy")
            client = Client(server.url)
            account = {"gamertag": "Anna", "password": PASSWORD}
            with self.assertRaises(Failure):
                client.post("accounts", account)
            made = client.post("accounts", {**account, "code": "ping"})
            self.assertEqual(server.stop(), 0)
            for file in data.rglob("*"):
                if file.is_file():
                    text = file.read_bytes().decode(errors="replace")
                    self.assertNotIn(PASSWORD, text)
                    self.assertNotIn(made["refresh_token"], text)

            server = Server(data, "--closed")
            client = Client(server.url)
            with self.assertRaises(Failure):
                client.post("accounts", {"gamertag": "Ben", "password": PASSWORD})
            again = client.post("token", {"refresh_token": made["refresh_token"]})
            self.assertEqual(again["xuid"], made["xuid"])
            self.assertEqual(server.stop(), 0)

            result = subprocess.run([PROGRAM, "--data-dir", str(data), "--reset-password", "anna"],
                                    capture_output=True, text=True, check=True)
            server = Server(data)
            client = Client(server.url)
            password = result.stdout.split()[-1]
            self.assertEqual(client.post("sign-in", {"gamertag": "Anna", "password": password})["xuid"], made["xuid"])
            self.assertEqual(server.stop(), 0)


if __name__ == "__main__":
    unittest.main()
