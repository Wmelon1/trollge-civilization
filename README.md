# Trollge Civilization

A first-person apocalypse sandbox for Unreal Engine 5.9. The Trollge have infected the world. The only people left live in office buildings, and you are a Director of the biggest one.

![A Tangled one breaks into the lobby](Docs/Screenshots/14_tangled_in_the_lobby.jpg)

| | |
|---|---|
| ![The office](Docs/Screenshots/02_office.jpg) | ![Night raid seen from the roof](Docs/Screenshots/16_night_raid_roof.jpg) |
| ![Waiting in the bunker](Docs/Screenshots/15_bunker.jpg) | ![The hovership](Docs/Screenshots/12_hovership.jpg) |

More pictures are in `Docs/Screenshots`.

## Start playing

- **Packaged game:** `Packaged/Windows/TrollgeCivilization.exe`
- **In the editor:** open `TrollgeCivilization.uproject` with Unreal Engine 5.9 and press Play.

In the menu choose *Play* for a solo world, *Host a LAN game* to let others in, or *Join a LAN game* to find a host on your network (or type the address shown in the host's pause menu). The first time, Windows or your antivirus program may ask whether the game may use the network: allow it on both computers, otherwise the list stays empty. Worlds save themselves every few minutes and whenever you quit. While a world is closed, the staff keep working: when you come back you get a report of what happened.

## The Trollge

| Phase | Behaviour |
|---|---|
| 1 Docile | Walks and stares. Never attacks by itself. Hurt it, or let the hive call it, and it turns. |
| 2 Hostile | Runs at people, breaks windows, doors and walls. When it dies it folds together and becomes phase 3. |
| 3 Reformed | Slow and calm. Leave it alone, or catch it with the net gun. If it dies again, it becomes phase 4. |
| 4 Tangled | Three times your height, extremely hostile, leaps over walls and onto roofs. Dies for good. |

They start with a few dozen and multiply into the thousands. They wander, migrate in herds, hunt, and gather for planned raids on any office on the map. From the fourth day on, packs also tear reformed ones apart, so Tangled ones appear without your help, and after the first week the hostile ones take more and more bullets.

Research and special weapons change what a death means: fire makes reforming rarer, the Obliterator, the singularity and some technologies erase them for good.

### When they raid

Sirens, red light, civilians run to the bunker, guards and soldiers go to the doors. A small pack stops at the entrance, a big one comes through the walls and uses the stairs.

- **Safe bunkers** in the basement hide people. The blast doors close by themselves when something comes down the corridor. Only a Trollge that saw somebody slip in will hammer at the door, and it loses interest after a while.
- Raiders that find nobody left to hunt leave the building and move on. Engineers then repair doors and walls.
- If you go down you wake up in the infirmary, in the bunker, or, when the office is lost, outside. Survivors keep arriving as long as there are beds and food, so a fallen office can start again.

## What you do

- **Keep the office alive.** Food, water, medicine, materials, ammo, power, money, sanity and the condition of the building itself. Everybody has needs: you, every inhabitant and the building.
- **Lead people.** Walk up to anyone and press **E**. Pick an answer or type what you want in your own words, for example *"make 3 soldiers"*, *"send four guards to the roof"*, *"build a lab"*, *"research lasers"*, *"form a phalanx"*, *"drive us to Northgate"*, *"how is everyone doing?"* or *"dance"*.
- **Let the staff decide, or do it yourself.** On the tablet you choose what they may do alone: give people jobs, build rooms, take in survivors, defend, choose research.
- **Build on the roof and in the yard.** The manipulation gun (**8**) places about 190 different objects: turrets, power, greenhouses, radio towers, furniture, trees, office walls and basic parts in 30 finishes, on a grid or completely free.
- **Grow the building.** Tablet > Office: drag to order rooms, make the building wider, and dig as many basement levels as you like. Above ground there are two floors.
- **Research** 60 projects in seven branches, up to supersoldiers, attack helicopters, the hovership and four superweapons.
- **Command squads.** Gather soldiers and guards, choose phalanx, line, column, wedge, circle or loose order, load them into vehicles, or send them on missions alone.
- **Find the others.** Build a radio tower to reach twelve more offices. Trade, ask for help, send aid, plan joint missions, or drive and fly there. They live their own lives and can fall. Ruins can be searched and reclaimed.

## Controls

| | |
|---|---|
| W A S D, Space, Shift, Ctrl | Move, jump, sprint, crouch |
| Left / right mouse | Fire or place / aim or alternate action |
| R, V, F | Reload (rotate a part), melee (change finish), flashlight |
| 1-9, mouse wheel | Weapons (seats when in a vehicle) |
| E | Use, talk, enter |
| Tab, M | Director's tablet, map |
| Q | Spawn menu |
| G, T, C, X, B | Building: grid on/off, tilt, copy, take apart, loose or frozen |
| Z, H, J, K, L | Squad: follow, go there, next formation, charge, gather soldiers |
| Left Alt, N | Vehicle: next seat, everyone out |
| Space / Ctrl in aircraft | Climb / descend |
| Enter | Chat. People listen too: call somebody by name, or tell your driver where to go. |
| F1, F3, Esc | Controls, performance display, pause |

All keys can be changed in the settings.

## Good first steps

1. Talk to a Civilian Manager: *"What do we need most?"*
2. Take the manipulation gun to the roof, press **Q** and place a Radio Tower.
3. Order a Water Plant or a second lab in the basement.
4. Point the Field Scanner at a docile Trollge to earn research.
5. Gather a squad (**L**) before you go looking for the next office.

## Graphics and speed

Everything solid is Nanite. Lighting is Lumen with virtual shadow maps. If the game is slow, lower *Quality* first, then *Render resolution*; the highest Trollge population can be lowered when you create a world.

## The project folder

| Folder | Content |
|---|---|
| `Source` | The game code in C++ |
| `Content` | Imported models, textures, materials, sounds, maps |
| `SourceArt/Blender` | Scripts that model every asset. `Library/*.blend` are ready to open in Blender. |
| `SourceArt/Scripts` | Terrain, textures, sounds and the Unreal import steps |
| `Docs/DEV_NOTES.md` | Rules and conventions for adding more |

Third-party material: Poly Haven textures and Blender's Human Base Meshes (both CC0, free for any use), plus the character animations from Unreal's own template. Everything else was made for this project.
