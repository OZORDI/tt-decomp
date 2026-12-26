# tt-server

The online services of *Rockstar Games presents Table Tennis*, for anybody to run: a small stand-in for
what Xbox Live did for this one game. It is one program without a database or other files to install.
It was adapted from the server of LibertyRecomp by the same author.

It restores

- accounts with gamertag and password, friends, presence, invitations, joining a friend, muting;
- quick and custom matches, ranked and player matches, exhibitions and tournaments, spectators;
- the 20 leaderboards of the game (this week, this year, skill), with results that the players of a ranked
  match have to agree on, and the 29 achievements;
- the connection between the players, voice included. Everything goes through the server, so nobody has to
  open a port at home or learns the address of another player;
- a web page in place of the Xbox Guide at the address of the server.

It does not talk to the servers of Microsoft or Rockstar Games, and a real Xbox 360 cannot use it.

## Start it

```sh
cmake -S tools/tt-server -B build-server
cmake --build build-server -j
build-server/tt-server --data-dir ~/tt-server-data
```

It needs CMake, a C++20 compiler and OpenSSL 3. Or with Docker:

```sh
docker build -t tt-server tools/tt-server
docker run -d --name tt-server --restart unless-stopped -p 3074:3074 -p 3074:3074/udp -v tt-server:/data tt-server
```

or, in `tools/tt-server`, `docker compose up -d --build`. Options go behind the name of the image, or into `command` of
`compose.yaml`. Do not change the port with `--port` there, but the first number of `-p`. The accounts are in the volume.
The server has to be stopped while a password is reset:

```sh
docker stop tt-server
docker run --rm -v tt-server:/data tt-server --reset-password PLAYER
docker start tt-server
```

Players need TCP and UDP port 3074 of that computer. In the game, choose to sign in and enter its address,
for example `http://192.168.1.20:3074`, with a gamertag and a password.

| Option | |
|-|-|
| `--listen ADDRESS`, `--port NUMBER` | where it listens: all addresses, port 3074 |
| `--relay-port NUMBER` | UDP port of the relay, if it cannot be the same number |
| `--data-dir DIRECTORY` | accounts and results; back this up |
| `--name TEXT` | name of the server on its web page |
| `--closed`, `--signup-code TEXT` | nobody, or only who knows the code, can make an account |
| `--tls-cert FILE`, `--tls-key FILE` | HTTPS with this certificate |
| `--behind-proxy` | a proxy such as Caddy does HTTPS |
| `--reset-password PLAYER` | gives a player a new password, prints it and ends (stop the server first) |
| `--title FILE` | another title, see `titles/table-tennis.json` |

## On the internet

Use HTTPS there: without it passwords can be read on the way. With [Caddy](https://caddyserver.com), which
gets the certificate by itself:

```
tennis.example.com {
    reverse_proxy 127.0.0.1:3074
}
```

```sh
tt-server --port 3074 --behind-proxy --signup-code "a word for your friends"
```

Block TCP port 3074 in the firewall then, since anybody who reaches it directly could claim any address in
`X-Forwarded-For`, and leave UDP port 3074 open: the relay is not part of HTTPS. Its packets carry what the
players do and say in a match, unencrypted, as between two consoles.

## How it works

| File | |
|-|-|
| `src/service*.cpp` | the requests under `/api/v1`, JSON over HTTP |
| `src/relay.*` | the UDP relay; `relay.h` describes its packets |
| `src/leaderboards.*`, `src/skill.*` | results and the skill rating |
| `src/title.*`, `titles/` | what the server has to know about the game |
| `src/http_runtime.*`, `src/deferred_responses.*`, `src/persistent_state.*` | from LibertyRecomp |
| `web/` | the page |

The game signs in with `/sign-in` or `/accounts` and keeps the refresh token, never the password. `/token`
exchanges it for an access token of one hour, an address from 240.0.0.0 up that stands for the console, and the key
for the relay. `/events` waits until something happens: an invitation, or a friend who comes online. The game's
own client is in `src/xam/live`.

A session ends when nobody has it open any more. A console that says nothing for 75 seconds is gone.
Passwords are stored as scrypt hashes and tokens as SHA-256 hashes.

## Tests

```sh
ctest --test-dir build-server -j 5 --output-on-failure
```

`tests/service_test.py` starts the program and plays the parts of several players.
