# Playing online

The game plays over the internet, and Xbox Live no longer answers it. `tools/tt-server` takes its place: one program that anybody can run, without a database or other services. How to run it is in [its README](../tools/tt-server/README.md). This page is about the side of the game.

## Signing in

"Sign-In Now" in the game opens a screen for the address of a server, a gamertag and a password. The same screen makes a new account, signs out, and opens the page of the server.

- The address can be short, like `192.168.1.20` or `play.example.org`. The game tries https and http at port 3074, for addresses at home http first. Before a password goes unencrypted to an address that is not at home, the screen says so and asks again.
- The password is not stored. `saved/live.txt` has a key that the server takes back when the player signs out.
- The player stays signed in from then on. When the server does not answer, the game goes on without it and tries again after 5, 10, 30 and then every 60 seconds.
- An account can only play on one console at a time. The last one that signs in wins.

### Without a screen

Linux and Windows have no sign-in screen. There the game reads a text file at the start, `saved/sign_in.txt`, in the same folder as `live.txt`:

```
server 192.168.1.20
gamertag Anna
password something you use nowhere else
account new
```

- The last line makes the account. Leave it out when there is one already.
- When the server has said yes or no, the game takes the lines `password` and `account` out of the file, and `live.txt` keeps the key as above. They stay when the server did not answer or the password was not sent, so that the next start tries again. Without a line `password` the file does nothing.
- The password goes through the network as it is unless the server has https. The game refuses that for an address that is not at home; write the address in full, like `http://play.example.org:3074`, if you want it anyway.
- Another password or account: write the file again.

`TT_SERVER`, `TT_GAMERTAG` and `TT_PASSWORD` do the same for one start, for an account that exists, and then the file is not read.

## What works

|Xbox Live|Here|
|-|-|
|standard and ranked matches, tournaments, spectators|sessions of the server; the packets of the game go through its relay, so no router needs to be set up|
|quality of the connection|measured with 8 small packets to the host through the relay|
|TrueSkill, leaderboards|counted by the server from what the consoles report|
|friends, invitations, recent players, muting|the page of the server, which the game opens in the browser instead of the console's guide. An invitation shows up over the game|
|achievements|kept on this computer and on the server, and on Apple's systems also sent to [Game Center](ACHIEVEMENTS.md)|
|settings that other consoles read|sent to the server when they change|
|voice chat|with the microphone of the computer, see below|
|pictures of players|not there|

System link needs no server, but both computers have to be in one network. On iOS, finding a match that way needs an entitlement from Apple (`com.apple.developer.networking.multicast`), which this project does not have.

## Voice chat

The microphone is open only while somebody of another console is in the session; the system asks for permission the first time. Silence is not sent. When the microphone is taken away, or a call comes in on iOS, recording starts again by itself as soon as there is one. The console's codec is not here, so voices are sent as IMA ADPCM with 16000 samples per second, 8 KB per second, inside the game's own packets. A headset is better than loudspeakers: there is no echo cancellation, only a higher threshold while somebody else talks.

## Code

The game itself is unchanged: it still calls the functions of the console, and `src/crt/xapi_session.c` still packs their arguments into messages.

|File in `src/xam/live`|What it does|
|-|-|
|`service.cpp`|the account, the connection, what the server tells|
|`sessions.cpp`|the messages to Xbox Live: sessions, search, arbitration, statistics, achievements|
|`stats.cpp`, `lists.cpp`, `settings.cpp`|leaderboards, friends and achievements as lists, settings of other players|
|`console_network.cpp`, `quality.cpp`|packets through the relay or the local network, XNet addresses, XNetQos|
|`requests.cpp`|work in the background with an XOVERLAPPED|
|`voice_codec.cpp`|the codec; the engine is `src/xam/xhv.cpp`|
|`player_script.cpp`|`TT_PLAYERS`|

An address of a console on the server is made up, from 240.0.0.0 up, which no network uses. `src/xam/network.c` sends what goes there to the relay. Ids of sessions start with 0xAE on the server and with 0 in a system link, as on the console.

## Tests

```bash
cmake -S . -B build && cmake --build build --target client_console
python3 tools/tt-server/tests/client_test.py path/to/tt-server build/client_console
```

`client_console` is `src/xam` without the game. The test starts a server and two of them and lets them find each other, play a ranked match, read the leaderboards, join a friend, sign in with the file, and lose and find the server again. One test puts a server between them that answers with nonsense.
