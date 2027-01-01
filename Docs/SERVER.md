# A server of your own

Any player can host over LAN from the menu. A dedicated server is for a world that is always there: nobody has to be the host, and friends join over the internet by typing an address.

## What happens on it

- Everybody who joins is a Director with the same rights. Whoever comes back stands where they left, with their weapons, as long as they use the same name.
- When the last Director has left, the world rests after a minute: no raids, nobody dies, and the processor has almost nothing to do.
- When somebody comes back, the staff's work for the time in between is added: food, water, money, research, finished rooms, new people. How much is up to *OfflineHours*, the same setting as *While you are away* in the menu, and never more than 3 game days at once. From then on the normal simulation runs again.
- The world saves itself every few minutes, when everybody has left and when the server stops. A copy for every day of the week lies in `Saved/Backups`.

## Settings

The first start writes `Saved/Server.ini`. Restart the server after a change.

| Setting | Meaning |
|---|---|
| World | Name of the save file. Another name starts another world |
| Password | Friends type it in the join screen. The first start makes one up. Empty = open to everybody |
| MaxPlayers | How many can be there at the same time |
| TickRate | How often per second the world is computed |
| RestAfter | Seconds without a Director before the world rests |
| WorldDifficulty | Changes the difficulty of the world that is already there: 0 Calm, 1 Normal, 2 Hard, 3 Nightmare. Empty = it stays as it is |
| WorldGrowth, WorldTrollCap | The same for how fast the Trollge multiply (0 to 4) and how many there can be (200 to 6000) |
| RehireTroy | 1 = the colleague who was fired is back the next time the world is loaded. Set it back to 0 afterwards |
| Difficulty, StartTrolls, TrollCap, DayMinutes, OfflineHours, Infection, Sandbox, OriginalNames | Only for a new world, as in the menu |

## A world that is not new

A server can start with a world that has gone on for some days. Play it (or let it run) on a PC, type `tc.fresh Day6` in the console of the editor build, copy `Saved/SaveGames/Day6.sav` to the server as `SaveGames/<World>.sav` while the server is stopped, and start it. The world stands still until the first Director joins.

## Building it (Linux)

The engine from Epic's launcher cannot build servers. The source code of Unreal 5.9 is public, so this works without an account. It needs about 150 GB of disk while building, 3 GB of memory per core, and one to three hours.

1. Get the engine: `git clone --depth 1 --branch 5.9.0-release https://github.com/UnrealEngine/UnrealEngine.git ue`, then `cd ue` and `./Setup.sh`. If it stops because it may not install *build-essential*, run `Engine/Build/BatchFiles/Linux/SetupToolchain.sh` instead; nothing else is missing. If it says that no usable libssl was found, install OpenSSL 3 (`libssl3t64` on Ubuntu).
2. Prepare the game's files on the Windows PC with the normal engine: `UnrealEditor-Cmd.exe TrollgeCivilization.uproject -run=Cook -TargetPlatform=WindowsServer -unversioned -skipeditorcontent -nozenstore -unattended`. They hold no pictures, sounds or shaders and are the same for Linux. A few messages about `/Landmass` are harmless.
3. Copy `TrollgeCivilization.uproject`, `Config`, `Source` and `Content/Data` to the server, and `Saved/Cooked/WindowsServer` to `Saved/Cooked/LinuxServer` there.
4. Build and pack it: see `Tools/Server/build.sh`.

`Tools/Server/trollge.service` starts it with the machine: copy it to `~/.config/systemd/user/`, then `systemctl --user enable --now trollge` (and once `sudo loginctl enable-linger <account>`, so that it runs while nobody is logged in).

Players and server need the same version of the game.

## Letting friends in

The game uses one UDP port, 7777. Friends choose *Join a game* and type the address, for example `play.example.com:7777`, and the password.

- **Own router:** forward UDP port 7777 to the server.
- **Pangolin** (self-hosted), as a raw UDP resource. Pangolin does not check who comes in this way, so keep the password of the game:
  1. In Pangolin's `config/config.yml`: `flags:` / `allow_raw_resources: true`.
  2. In `docker-compose.yml`, service `gerbil`, under `ports`: `- 7777:7777/udp`.
  3. In `config/traefik/traefik_config.yml`, under `entryPoints`: `udp-7777:` with `address: ":7777/udp"`. The name has to look like that.
  4. Open UDP port 7777 in the firewall of the rented server, then restart the stack: `sudo docker compose down` and `sudo docker compose up -d`.
  5. In the dashboard: *Resources > Add Resource > Raw TCP/UDP resource*, protocol UDP, port 7777, and as target the site at home with the address of the game server in the home network and port 7777.
