# Trollge Civilization - developer notes

Unreal Engine 5.9 C++ project. The player is a Director of the last human office during the Trollge apocalypse.

## Rules from the owner (do not break)
- Everything modelled in Blender (scripts in `SourceArt/Blender`), highest quality. Trollge are modelled but NOT animated: they just move (glide, leap).
- Phase 1 docile, never attacks. Phase 2 hostile. Phase 2 dies -> reforms as phase 3 (docile, walks slowly). Phase 3 dies -> phase 4: tangled mess, 3x height, extremely hostile, large jump.
- Trollge HEADS MUST BE ALMOST FLAT (owner request): the whole head is a thin slab (about 8 cm thick, 19 cm on phase 4), face on the front, line/teeth relief about 1 cm.
- Large hilly/plains map, HQ = 2-storey office with a large footprint in the centre. Max 2 floors above ground, unlimited rooms/floors below ground, office can be widened.
- Roof = player building space (hundreds of objects). Manipulation gun: spawn + move parts, on a grid or free.
- Vehicles: tank, helicopters, humvee, hovership that stores soldiers, bus and more.
- NPC roles crowd the office (civilians, researchers, doctors, military directors, civilian managers, guards, soldiers...). Player talks to them and gives instructions.
- AI runs the place while players are away and keeps researching. Research: superweapons, supersoldiers and more.
- Manage food, water, health, sanity, protection, population, money.
- Other offices around the map (abandoned / bustling), contacted by radio tower; ask/give resources, plan missions, travel there. AI run, progress naturally, can be overrun.
- Trollge plan group attacks, attack randomly, migrate. Population starts tiny and multiplies into the thousands.
- First person is the default (own arms + weapon; vehicles = seat/cockpit view with modelled interiors). Since 2026-12-29 the owner also wants third person from behind and from the front, on foot and in vehicles (F5).
- Sandbox worlds: double jump = flying (owner). Never in normal worlds.
- Rope gun like in Garry's Mod (owner): ties two places, objects, vehicles, people or Trollge together and really holds them. Model made live in the owner's Blender.
- NVIDIA DLSS and Frame Generation (owner, 2026-12-29), and the game must keep working on every other card.
- NEEDS apply to players, to every AI NPC (food, water, energy, sanity, health; they can starve) AND to the office building (power, water, materials, condition that wears down and needs engineers). Confirmed by the owner.
- LAN co-op. Players choose from their own weapons. Must feel like a grand sandbox.
- Supplies travel by road (owner, 2026-12-29): nothing appears by itself. Soldiers board free vehicles, deliver, and drive back; angry Trollge on the way decide whether they make it. No fixed rate: only when somebody needs something, so some days are empty and some are busy. Usually nobody leaves while hostiles are seen on the way. Every vehicle has a limit: bigger loads need bigger or more vehicles. The other offices supply each other too.
- Every new world has random rooms in all offices (owner, 2026-12-29). The shells and the basement stay as they are, the reception stays at the front, and no room may be shut off or blocked. Office names are random too; the original names are an option when a world is created. Existing worlds keep their names and rooms.
- Supersoldiers are made in the Soldier Lab (owner, 2026-12-30): one per office, basement only, bare room with a pedestal behind a large glass panel, a physical console outside with 40 buttons and data about the civilian. Every procedure is expensive, complex ones far more, at most 10 per person, one civilian at a time, several players together. They leave by rope, "follow me" or a squad, can carry guns, and can beat Tangled ones. The other offices cannot make them.
- All furniture and objects in the offices can be moved with the manipulation gun, the building itself cannot (owner, 2026-12-30).
- Docile Trollge (owner, 2026-12-30): half of the newly born ones wander at random, take breaks of 3-5 s, and go to the closest docile one when nobody is within 100 m; the other half keep the herd behaviour. The other phases stay as they are.
- Soldiers, guards, sentries and gunners fire only with a clear view of the target: walls, floors, closed windows and furniture are in the way. Sentries cannot hit what is right below them. In every office (owner, 2026-12-30).
- Hostile and Tangled ones sprint. The more shooters hit the same one, the less damage it takes, on a slope that loses at most 75 % of a hit, 80 % on Hard and Nightmare; their health stays as it is (owner, 2026-12-30).
- Directors take part in the office (owner, 2026-12-30): shifts, emergencies by hand, treating the wounded, the morning briefing, decisions at the door, walking the floor, a room of their own with trophies. No special roles for Directors. The staff still have to manage everything without any Director.
- The morning briefing (owner, 2026-12-30): the best two civilian managers, military directors, researchers, counselors and engineers sit at the table. Best = most sanity and energy. Many more chairs at the same table for Directors.
- One newcomer every two game hours at the headquarters, and at every other office with more than 30 people. Survivors who follow the signal stay as they are and come on top (owner, 2026-12-30).
- Morning report at 6:00 on one page: what happened, what runs out next, three suggestions to click. Achievements unlock coats, name plates and weapon finishes; the next world's lobby shows a portrait of the office that was lost. A docile Trollge in a tie joins the staff one day and nobody notices. The cat stays when a Director says so, sleeps on keyboards and hisses towards the next raid (owner, 2026-12-30).
- Games: arcade, pool, shooting range, all with high scores. **No vehicle races: every game is inside the office** (owner, 2026-12-30).
- The game looks for a new release at every start and offers to download and install it (owner, 2026-12-30).
- Tests: short. Confirm a thing twice, then go on to the next (owner, 2026-12-30).
- FPS counter as a setting. Flashlight: the owner only wanted the hint for it, not another brightness.
- Graphics very good, Nanite everywhere, optimised hard. CC0 downloads approved: Blender Human Base Meshes, Poly Haven textures.

## Conventions
- Blender: metres, Z up, models face +X, +Y = model's left. UE gets +X forward.
- Vertex colour: R = AO, G = edge wear, B = part variation (Trollge heads: B = back-of-skull blend).
- Materials bind by slot name (see `PALETTE` in `tclib.py`) -> `/Game/Materials/MI_<name>`.
- C++ prefix `TC`. Server authoritative; Trollge are simulated as plain data and drawn with Nanite instances.

## Build + run
- Editor code: `Build.bat TrollgeCivilizationEditor Win64 Development -Project=...` (MSVC 14.44; 14.51 is banned by 5.9). Not while an editor or game instance is running.
- Package: `RunUAT.bat BuildCookRun -project=... -platform=Win64 -clientconfig=Shipping -build -cook -stage -pak -iostore -archive -archivedirectory=<project>/Packaged`. Do not archive into `Build/`, that folder holds the program icon. Cooking goes into plain files (`bUseZenStore=False`), because the Zen storage service stopped answering twice and packaging failed with "Failed to load Chunk".
- Trollge art: `python SourceArt/Scripts/trollge_faces.py` then `blender -b --python SourceArt/Blender/build_trollge.py`.
- Scripted test runs: `UnrealEditor.exe <uproject> /Game/Maps/TrollgeWorld -game -RenderOffscreen -windowed -unattended -NoSound -TCScript=<file>` (steps: wait, until, cam, uncam, shot, cmd, log, quit; `@MapName step` runs a step only on that map). Screenshots land in `Saved/Shots`. Useful commands in `TCCheats.cpp`: `tc.people`, `tc.stuck`, `tc.spots`, `tc.census`, `tc.net`, `tc.perf`, `tc.goto`, `tc.interact`, `tc.talk`, `tc.radio`, `tc.mission`, `tc.host`, `tc.join`, `tc.range all` (shooting range), `tc.raytest`, `tc.siege` and `tc.colony` (one-line reports), `tc.rooms <floor>`, `tc.nav x y z`, `tc.dig n`, `tc.quest <kind>`, `tc.view 0-2`, `tc.fly`, `tc.sandbox`, `tc.press <key> [s]` (a real key press), `tc.gun <vehicle> [seat] [m]`, `tc.fell`, `tc.down`, `tc.safe 1` (nothing hurts the players: use it when a test visits other offices, or it ends in the sick bay).
- Testing the packaged game: always add `-UserDir=<some folder>/`. Without it the test writes into the player's own worlds and settings in `%LOCALAPPDATA%/TrollgeCivilization`.
- `wait` counts game time: under `slomo 10` a wait of 360 is 36 real seconds and six game hours.

## Things that already went wrong once
- `ServerReload` set a timer that only the owner's computer counted down: on a server the magazines of joined players never filled up, and after the first one every gun fired blanks. The server now runs `TickReload` for remote players (.8 of the time, so that a slow connection does not eat shots). Anything the client counts down has to be counted on the server, too. Test with `tc.bag` on both sides.
- `Tailor.eye` is a landmark for hats, hair and mouth, not the place of the eyeballs: on the male body it lies 14 mm below the lids, and all men had their eyes in their cheeks. `Tailor.look` is the measured centre of the opening. Check faces from the front and close up, not only in the contact sheet.
- The FBX importer silently drops UCX hulls. `save_asset` writes them as boxes into the side file and `step3_meshes.py` builds them with `TCEditorLib.set_boxes`. Run `check_collision.py` after importing buildings.
- Stairs: the top railing (`SM_Bld_StairsRail`) belongs only on the topmost landing, otherwise it blocks the next flight.
- Furniture can make a place unreachable. `ATCOffice::TuneSpots` moves access points onto the walk mesh; `tc.spots` must report close to 0.
- `FSlateDrawElement::MakeBox` ignores the colour stored in a brush: use `TCS::Tinted`.
- `Array.Add(Array[i])` asserts; copy the element first.
- Roads end in the middle of every site; `ATCVehicle::AutoTo` swings around the buildings.
- The sizes given to `Wall` and `Try` in `TCLayout` must match the collision of the mesh: the flag was 2 m wide and planned with 60 cm, and closed doors. The flag is made for the roof (5.2 m tall), indoors it is scaled to 58 %.
- `using namespace TCS` in the interface files leaks into whatever follows them in a unity build: names like `Dim`, `Card`, `Line` then clash with engine headers (C4459). Build once with `-DisableAdaptiveUnity` before a release, that is what a fresh clone does.
- `SetStaticMesh` registers a component for pathfinding at once. Call `SetCanEverAffectNavigation(false)` BEFORE it, otherwise things like door leaves become walls for every NPC.
- MSVC sign-extended `uint32(Y)` in the ray grid key and bullets missed Trollge north of the office. Keep grid keys positive; `tc.raytest` must report every ray as a hit.
- A build that fails leaves the old DLL in place, and a test that follows happily measures the old code. Chain them with `&&`.
- Test weapons far away from the office (`tc.range` does): guards shoot too and hide a broken gun.
- Trollge and people must reach path corners closely (34 cm), else they rub along walls at stairs and doors.
- Springs written as `V += A * Dt` explode when a frame is long (slow computer, hitch, `slomo 10`). Use small steps like the recoil spring in `TickView`, and test with `t.MaxFPS 9`.
- Assets loaded by path string must sit in a folder listed under `DirectoriesToAlwaysCook`.
- Daylight is 42 lux, lamps are dimmed by day (`DayDim`), additive effects are 3.6 times stronger by day through `MPC_World.Night`.

- Unreal's `UCableComponent` has no motion data for its swinging points: TSR takes a moving cable for flicker and wipes it away. Ropes are therefore instances of short rope pieces with previous transforms, and their materials (`M_SurfaceMoving`, `MI_Bit*`) set *Has Pixel Animation*. Anything else that is thin and moves needs the same.
- Details of 1-2 mm (twisted strands) collapse on Nanite's automatic grid. Pass `precision=8` to `save_asset`.
- The template's death clips stop half way, still almost upright. `TCFall` lets physics finish the fall and freezes the body afterwards.
- Clothes in layers poke through each other when a character crouches: remove what the outer layer hides (`hidden` in `director`), keep leg weights out of coat waists (`calm_hips`).
- A click can be shorter than a frame. Ask for "down or just pressed".
- People who squeeze past each other can end up a few centimetres inside a wall. A ray that starts inside a wall reports the wall as floor: they climbed up in it and stood in the air. `StepMove` ignores such hits (`bStartPenetrating`). Test: `tc.floaters 60`.
- Far from players, the HQ and transports Trollge are only simulated roughly and never attack. Whatever has to fight out there needs an entry in `ATCTrollgeManager::Interest`.
- Thin things that lie close together (feathers, blades) shade each other black when masks are baked: `finish(ao=False)`.
- Git Bash turns `/Game/...` arguments into Windows paths. Set `MSYS_NO_PATHCONV=1`.
- Building the same model twice in one Blender session creates materials called `Brass.001`, which match no slot. Remove the unused ones first.

## Views, flying, falls
- `ATCCharacter::ViewMode()` 0 eyes, 1 behind, 2 front (setting `View`, key F5, only for the local player, 0 while scoped). `ThirdPerson` places the camera. Everything that aims uses `AimFrom()` / `AimDir()`: in view 1 the ray starts beside the shoulder, on the crosshair line. Use `Muzzle()` for effects.
- Own body: `WorldSpaceRepresentation` in first person, normal outside; `ShowBody` switches, and hides it when a wall presses the camera into it.
- Weapons are carried low (`FTCAnimInput::Low`) until somebody aims or shoots (`StayReady`).
- `SetFly` / `TickFly`: MOVE_Flying, only when `CanFly()` (sandbox rule, on foot).

## Ropes (`TCRope`, `TCCharacterRope`)
- `ATCRope` replicates two ends (World, Thing, Person, Troll, Hand), length and style. Hand = the shooter still holds it. The actor stays at the origin.
- Server, after everybody has moved: solid bodies get a physics joint with a distance limit (a kinematic post stands in for whatever does not simulate); inhabitants and Trollge are moved by `RopePull`; players by `OnMoved` in their own movement, on the client and on the server.
- Weight decides who gives way (`Body`, `Strain`). Placed objects weigh 12 % of solid water.
- People go limp (`bLimp`) when pulled faster than 6.2 m/s or off the floor: chest = a weight on a string, limbs simulate. They get up after 1.1 s at rest.
- Every screen simulates the hanging line itself (`Swing`) and draws it with `SM_Prj_RopeBit0-3`, 10 cm pieces of one full lay, so the strands continue from piece to piece.
- Tests: `tc.tie <end> <end> [length] [style]` with `person:n`, `troll:n`, `object:n`, `vehicle:n`, `me`, `world:x:y[:z]`, then `tc.ropes`; the real way is `tc.aimat` + `tc.press LeftMouseButton`. `tc.manyropes 40` costs about 1.2 ms.

## NVIDIA: DLSS, Frame Generation, Reflex (`TCNvidia`)
- The plugins live in `Plugins/NVIDIA` (ignored by git, licence!) and are built from source, because NVIDIA's ready-made files only load in the exact engine build they were made for. To renew them: move the old folder away and run `Plugins/Install-NVIDIA.ps1`.
- `TrollgeCivilization.Build.cs` sets `TC_NVIDIA` when the folder exists; in the `.uproject` they are `Optional`. Only `TCNvidia.cpp` talks to them. Everything else asks `TCNv::`.
- `UTCSettings`: `Dlss`, `bRayRec`, `FrameGen`, `Reflex`. `RenderScaleNow()` is the one place that decides the resolution, `Watch()` follows changes of the window size. DLSS replaces TSR through `r.TemporalAA.Upscaler`; the anti-aliasing method stays 4.
- "Auto" for DLSS (`AutoMode`) keeps about 720-1080 real lines: DLAA below 1080p, Quality at 1080p, Balanced at 1440p (same speed as the old TSR setting), Performance up to 4K, Ultra above. "Auto" for frames is NVIDIA's Dynamic mode on RTX 50, their Auto on RTX 40.
- Frames are generated only while the window is in front. They pause in the main menu and the pause menu, with their memory kept (`RetainResourcesWhenOff`), or every return would stutter. NVIDIA suggests pausing behind every large panel; do not: each restart means late controls, and the tablet looks clean with them.
- Late controls: when frame generation starts, or the game hiccups while it runs, two or three finished frames pile up in front of the card and the delay doubles (40 -> 85 ms and more) until Reflex has worked them off after 2-3 s. `WorkOffPile` paces the next 8 frames a little slower than the card, which halves that time. Measure with `tc.delay <name> <seconds>`, compare with `tc.leavepile 1`, provoke with `tc.hitch 250`.
- `UpdateCameraManager` announces view jumps as camera cuts. Without it the upscaler and the frame generator blend two unrelated pictures.
- The interface must write its transparency (Slate does). Text drawn on a canvas would smear in generated frames.
- The plugins may not fetch newer AI models by themselves (`bAllowOTAUpdate=False` in `DefaultEngine.ini`): the game stays as tested and never goes online.
- Tests: `tc.dlss <mode> [ray reconstruction]`, `tc.framegen <0|1|2-6> [reflex]`, `tc.vsync`, `tc.quality`, `tc.picture`, `tc.stats 1 1` (numbers the drawn frames), `tc.turn`. `-graphicsadapter=1` starts on the second graphics chip.
- Generated frames do not appear in desktop recordings: the graphics chip spaces them out itself and a recorder gets one picture per group. To see them, start with `-slbinaries=development`, put `{ "runWhenNoFocus": true, "useFlipMetering": false }` as `sl.dlss_g.json` next to NVIDIA's development DLLs, use `tc.focus 1` and photograph the window with `PrintWindow`.
- Splash screen: `SourceArt/Scripts/make_splash.py` makes one with and one without NVIDIA's name, `TrollgeCivilization.Build.cs` picks.

## Dedicated server (`TCServer`, `ATCGameMode`)
- Owner (2026-12-30): a server that is always on, for friends over the internet. Nobody online: the staff work on like in a closed world (speed from the new world menu, at most 3 game days, no raids); as soon as somebody joins, the normal simulation goes on.
- `FTCServer` reads `Saved/Server.ini` and writes it at the first start, with a made-up password. `ATCGameMode::InitGame` chooses the world, `PreLogin` checks the password (only `FTCServer::Key`, a hash, travels), `Rest` pauses the world after `RestAfter` seconds without a Director, `Wake` runs `UTCSaveGame::CatchUp` before the first one spawns.
- `AloneSince` is the time the last Director left. It is the time in the save file, so a restarted server must not save a world nobody has visited since, or the absence would start anew. A world nobody has ever been in never catches up: everybody starts on day 1.
- A world that cannot be read is never overwritten: the server stops. Copies for seven days are in `Saved/Backups`.
- The version check is our own (`FNetworkVersion::GetLocalNetworkVersionOverride`: name and `ProjectVersion`), because a server built from source and a game built with Epic's engine count differently. Same `ProjectVersion` = may play together, so raise it whenever something replicated changes.
- Files for the server are cooked on the PC as `WindowsServer` and packed on Linux as `LinuxServer`. They hold no pixels, sounds or shaders, so the two are the same, and Linux needs neither the editor nor the full 300 GB.
- Try it without Linux: `UnrealEditor-Cmd.exe <uproject> /Game/Maps/TrollgeWorld -server -port=7790 -nullrhi -UserDir=<folder>/`, then `tc.join 127.0.0.1:7790 <password>` in a second game. `-TCAway=5` pretends that nobody was there for five hours.

## What may not go to GitHub
- `Plugins/NVIDIA` and `Content/Characters/Mannequins` (Epic's template characters): both ignored, both with an install script.
- Personal data. Unreal writes the full path of every imported file into the asset, Blender into the .blend, the compiler into the .exe. Run `python SourceArt/Scripts/remove_names.py --check` before every commit with new assets, and without `--check` to clean them.

## Publishing a version
- One download, marked as latest, and it contains NVIDIA's plugins although they are still a beta (owner, 2026-12-30). Up to 0.1.0 the normal download was built without them, and the one with DLSS was marked as experimental.
- Raise `ProjectVersion` in `DefaultGame.ini`: Unreal only lets games of the same version join each other.
- Commit first, then package that state with the plugins installed (`BuildCookRun`, Shipping). Somebody who clones the repository has no NVIDIA plugins, so the code must also compile without them, and with `-DisableAdaptiveUnity`.
- Clean both `.exe` files with `remove_names.py`, leave `*.pdb` and `Manifest_*` out of the zip, and look for NVIDIA's name on the splash screen and its licence next to the program.
- Test the packaged game itself, also with `-graphicsadapter=1` (no RTX card), then `gh release create`.

## Supplies on the road (`TCConvoy`, `TCVehicle`)
- `UTCConvoys` (server) runs every transport: `Wait > Board > Out > Unload > Back > Done`, one `FTCHaul` with a list of vehicles in the game state, a short version of it is replicated for tablets, maps and the compass. `Order` sets goods and money aside, `Exchange` hands them over on arrival, `Undo` gives back what never arrived.
- Who drives: the giver's vehicles bring it, what does not fit is fetched by ours. `Ready` lists vehicles that may go (at home, healthy, empty, not tied up, *May carry supplies* on the Vehicles page). `FTCVehicleDef::Cargo` is the limit.
- They wait while `Danger` counts three or more hostiles (a Tangled one counts four) within 90 m of the road **that somebody has seen** (`ATCGameState::Intel`, filled by `Observe`). Unseen packs are what kills transports. 12 % of the other offices' transports go anyway, a Director can order the same.
- No schedule: `Mishap` spoils a stock now and then (a day has about 0, 1.5, 4 or 8 of them, rolled at midnight, never two empty days in a row; two out of three lead to a transport), `Barter` lets whoever is short ask the closest office that can spare something.
- Far from every player (260 m) a vehicle glides along its road (`SetRail`, `Glide`), close by it is a normal physics vehicle again. Trollge within 130 m of a transport are simulated in full, wherever it is.
- Encounters: hostiles are spread thin (about 2 per square kilometre on day 7), so without help transports hardly ever met one. `ATCTrollgeManager::Haunts` are stretches of road where some of the angry ones gather for 14-34 hours, one per 18 hostiles, at most 8, never within 450 m of an office. `UTCConvoys::Warn` remembers for 9 hours where somebody was attacked, and `Danger` counts what is there as seen.
- A fight: bodies under the wheels can make a transport crash (`Bump`, 4-7 s), every claw that lands slows it down for a moment (`Claws`, `Held`), giants aim ahead of it (`FTargetRef::Vel`), and giants hit transports with 60 (`Strike`). Since they sprint, whatever is held too long never gets away: `ClawHold` 550 (was 1100) and `ClawHarm` 1 (was 2.3) keep the losses where they were. Measured with `tc.ambush`, lost of ten ambushed: 8 hostiles 0; 15: 0-2; 30: 4-5; one Tangled 1-3.
- Soldiers inside a vehicle are no targets, the vehicle is (`GatherTargets`, `Blame`). Before that, whoever was shot at by the crew ran after a man it could not reach, and vehicles driven by soldiers were nearly invulnerable.
- When time jumps (sleeping, being away) `Skip` and `Away` move the transports along.
- Reference (20 simulated days, nobody playing, three runs): 54-70 transports, 3-4 days without any, 7-8 on the busiest day, 3-6 vehicles lost, some of them to a single Trollge.
- The log has one `ROAD day ...` line for every step. Tests: `tc.haul <giver> <getter> <resource> <amount> [bold] [director]`, `tc.hauls`, `tc.mishap`, `tc.busy n`, `tc.risk`, `tc.ambush <count> [phase] [m ahead]`, `tc.haunts`, `tc.around` (what the pack around a transport is doing), `tc.chase <n>` (camera that follows a transport), `tc.ask ...` (the tablet's buttons, also as a guest), `tc.offices`.

## Random rooms (`TCPlanner`, `TCLayout`)
- `ATCOffice::Layout` is the seed, 0 = the old fixed plan (worlds from before, and whenever no plan is found). `TCPlan::Random` grows corridors, cuts the rest into rows of rooms, deals the rooms out (`Wishes` says what belongs where), furnishes the plan and walks through it on paper (`WalkFloor`, `FTCPlanReport`) on the same 20 cm squares as the walking mesh and with the real collision boxes of all furniture. Anything with a blocked door or a room that is shut is rolled again. Use `FurnishSeed` wherever a plan is furnished: checking with another seed than the building uses approves a room that is never built. An HQ also needs 98-150 beds and enough places for every trade.
- Reference (final rules): all offices of four random worlds, and their headquarters again with two more basements: 0 of 1,772 rooms shut, 0 of 15,754 places out of reach. A test that puts something on the roof at `0 0 880` blocks the exit of the stairs and makes everything on the roof unreachable. Every new world logs its seed (`New world, seed ...`), so it can be made again with `-TCSeed`.
- Every change later on goes through `TCPlan::Settle`: it walks through the floor before and after (`Walk`) and tries other furniture (`FTCRoom::Look`) until nothing is out of reach that was not before. The neighbours count too, because a new door next door rearranges their furniture. If it cannot be done, `AddRoom` and `RemoveRoom` refuse, for example a room in front of the last front door or clearing the only way to another room. `AutoPlace` then looks for another place, so the managers never get stuck.
- `Build` connects every corridor: one that touches nothing but rooms gets a door to a room that can be reached. Before that, doors moved over to such an isolated corridor, and after ten days a tenth of a headquarters was shut off.
- `TCPlan::Mend` does the same for a whole building, when a world starts and when it is loaded. In the fixed plan of older worlds it only helps rooms that cannot be entered: a few seats there (6 or 7 of about 750) were never reachable, and making way for them would cost eight tables.
- Reference for changes: 3,175 rooms added or cleared at random in 90 offices (`tc.growtest`, on paper): nothing shut off. 42 more rooms of every kind in each of eight headquarters (`tc.mix`, on the real walking mesh): 0 of 716 rooms shut, 0 of 7,016 places out of reach. Two times ten days with the managers building: 37 checks, nothing closed.
- On random floors furniture keeps free space in front of it (`FBuilder::Keep`, `Front`). A way needs six free squares of 20 cm, so at least 1.4 m between two things. Leave `bRoomy` out of the fixed plans, or old worlds change; a room there gets it only when it needed other furniture (`Look` > 0).
- `tc.growtest <offices> [type] [specialty] [1 = fixed plan] [changes]` adds and clears rooms at random, `tc.mix <rooms> [seed] [office]` and `tc.grow <rooms>` really build them, `tc.layouts 300 0` rolls plans and counts mistakes, `tc.rooms <floor> [office]` draws one as text, `tc.spots <office>` walks to every place and into every room of a real office, `tc.navpic <office>` paints the walking mesh of every floor into `Saved/Shots` (green = reachable from the front door, red = not). `-TCSeed=n` makes the same world again.

## The Soldier Lab (`TCLab`, `TCSoldier`)
- `ETCMod` = the 40 buttons in the order of the console, saved as bits in `FTCPerson::Mods`: only ever add at the end. `TCLab::Mods()` holds names, prices and tiers, `TCLab::Sum()` adds up health, strength and so on.
- The room is part of the plan (`FBuilder::SoldierLab`, `FTCLayout::Lab`): always 3 x 3, one door that never changes (`Build`), never a way through to other rooms. All positions in the room exist three times: there, in `ATCSoldierLab` and in `SourceArt/Blender/build_lab.py`.
- `ATCSoldierLab` (spawned by `ATCOffice::SyncLab`) knows who stands on the pedestal and what is paid for (`Queue`), and draws everything that moves: ring, arms, button caps (instances with their own colour, `M_LabButton`), and three Slate surfaces (print on the console, two screens). `Aim` finds the button under a look by calculation, there is no collision per button.
- `FTCPerson::Lab`: 1 on the way, 2 on the pedestal. Every order, a squad or a rope calls `QuitLab`, which pays back what is not done. The role becomes Supersoldier with the first procedure; `Assign` refuses other roles after that. Old supersoldiers (no `Mods`) stay as they were.
- `UTCSoldier` is a component on everybody with upgrades, on every machine. Server: `Act` (leash by order in `Seek`, `Attack`, `Jump`, `Blink`, `Fly`), `Soak` (reflexes, skin, barrier, thorns), `Rise`. Everybody: `Wear` hangs parts on bones, `Show` animates them, `OnPower` draws what `ATCNpc::MulticastPower` announces.
- Body parts are modelled in place on the male body in its bind pose. `Rel` = inverse of the bone in that pose, scaled about the bone (`TCBulk::Axes`), because muscles scale each bone on its own (`FTCAnimInput::Bulk`).
- Reference (`tc.duel <phase> <count> <m> <s> <mods...>`, on open ground, normal difficulty): vitality + muscle + plating beats one Tangled in 27 s with 30 % health left; ten good melee upgrades beat three Tangled in 10 s unharmed; fire and frost beat 30 hostiles in 12 s; one or two cheap upgrades die to 12 hostiles.
- Tests: `tc.lab` (technology and room at once), `tc.labnow [mods]`, `tc.labpress <buttons>`, `tc.labstat`, `tc.labaim`, `tc.labview`, `tc.labdo follow|squad|free`, `tc.soldierat`, `tc.labrid`.

## Furniture that can be moved (`FTCPiece::Key`, `ATCOffice::TakePiece`)
- Furniture is still drawn from the plan as instances. `Key` = room, mesh, and the how-manieth of its kind in the room, so it survives new furniture in the room. The manipulation gun finds it with rays against bounding boxes (`PickPiece`), because chairs, rugs and posters have no collision there.
- `TakePiece` puts the key into `ATCOffice::Taken` (replicated, saved), rebuilds the plan without it (2-3 ms) and spawns an `ATCBuildable` with the same key. It brings its chairs, its places for the staff and its uses along (`FTCKit`). Such objects give no bonus, cost nothing and pay nothing back.
- `RebuildSpots` keeps everybody at a place that is still there; before, every change sent the whole office walking.
- New furniture needs a catalogue entry with the same mesh (`TCCat::ByMesh`), or it cannot be taken: `tc.pieces` counts them. Tests: `tc.facepiece`, `tc.tool`, `tc.take`.

## Chairs (`TCSeat`)
- Players sit on every chair, armchair, couch, bench and at the cafeteria and picnic tables (owner, 2026-12-30). `SeatsOf` lists the places per mesh, so chairs work wherever they stand: part of an office, carried away, or placed by a player. A new kind of chair needs a line there.
- `ATCCharacter::Sit` is replicated: seat, direction, and after getting up the place where he stands. The server checks that the seat exists and is free, keeps `StoodAt` for getting up (and for the save file), and gets him up when somebody carries the chair away. The staff leave a taken seat alone (`TCSeats::Taken`).
- Tests: `tc.chair <n> [radius]`, then `tc.press E`, `tc.sit`.

## Directors at work (`TCDuty`, `TCShift`)
- `UTCDuty` is a world subsystem. The server side runs once a second (`TickServer`): people who met a Director (`FTCPerson::Seen`, `Talked`, `Drive`), emergencies, the briefing, people with problems and what became of decisions (`Laters`). Replicated: `ATCGameState::Today` (plan of the day, briefing, goodwill from the radio) and `Directors` (room and deeds per name). Saved with the world.
- `Show` draws what is not part of the floor plan: the tool cabinet beside every elevator, name plates (Slate in the world), trophies on the shelf, the board in the meeting room. Nothing of it is a plan piece, so old worlds are not refurnished.
- **Shifts:** `TCDuty::WorkAt` knows what a chair is for, also when desks were carried away. The mini games run on the player's computer (`STCShift`), the server only takes a piece every 1.1 s from somebody who sits there. A Director at work counts as 1.2 people of that trade.
- **Emergencies:** `ATCTroubleSpot`. Only while a Director is in the building, never during a raid, every 16-36 hours, more often when the condition is bad. Fires start at furniture, pipes and fuse boxes replace a poster or a clock on a wall that can be reached. Engineers hear of it after 22 s. The fuse box takes the power down to 28 %.
- **The wounded:** `ATCNpc::FallDown` instead of `Die` for six in ten, at most 8 at a time, and only with a Director within 160 m. They bleed for 150 s, half as fast when carried. `Carry` and `Carried` are clips from `build_anims.py`; `Ride` puts the carried one into the arms on every machine.
- **Hold and press:** `UsePress`, `TickUse`, `ServerHold`, `TickBusy`: a short press of the use key uses, holding it works. In `TickFocus` help comes before people who stand in the way, people come before work, and work comes before the screen in front of the chair.
- **Briefing:** `BestTeam` picks the ten, `OrderAttend` gives them a chair (`bChair`, `bOnChair` in `ATCNpc`). At the long table everybody has a card, in the order of `TCDuty::Team`: the cards are part of the mesh (`LONG_CARDS` in `build_furniture.py`), change both together. Every new headquarters has a room for the long table (`Serves` in `TCPlanner`), smaller rooms get the old one with nine chairs.
- **Decisions:** `DutyCases` (text) and `Settle` (what happens). The answer has to match the text of the option.
- **Rooms:** `ETCRoom::Director` has one door and nobody of the staff works there. A new headquarters has one upstairs; whoever joins without a free one gets a new one in the basement, twelve at most.
- Tests: `tc.duty [label]` (everything at a glance), `tc.team`, `tc.workseat <1-4>` + `tc.solve [0]`, `tc.trouble <0-2> [1]` + `tc.gotrouble`, `tc.gotool <1|2>`, `tc.fallen` + `tc.gofallen` + `tc.gobed`, `tc.brief <0-5>`, `tc.case [kind]` + `tc.gocase`, `tc.myroom <0-2>`, `tc.deeds <n>`, `tc.gopeer`. In scripts, `until <players2|trouble|fixed|fallen|carry|helped|asks|brief> <seconds>` waits for something to happen, which is what tests with several players need.
- Newcomers: `ATCOffice::Drip`. Measured: +4 and +4 people in 8.8 hours each at the headquarters, plus a group of 4 from the signal.

## Report, achievements, games, cat, colleague
- `TCFun.h` holds the replicated and saved data. `TCReport::Tick` writes the page when a new day is six hours old (`ATCGameState::Report`), compared with `Since`. `ReportTips` weighs everything the office could do and keeps the best three with different reasons; `Do` carries one out.
- Achievements (`TCProfile`): a save file of their own on the player's computer (`TCProfile.sav`), never part of a world. The server calls `TCAwards::Give`, the client counts. `ETCDeed`s count by themselves (`UTCDuty::Deed`). Coats and finishes only swap materials (`TCStyles::Dress`, `Paint`), replicated as `ATCCharacter::Worn`; the plate is kept with `FTCDirector`.
- A lost office: nobody left for five seconds in an office that once had ten people (`TickFate`). `ATCGameMode::NewWorld` takes the last one into `GS->Memory`, `UTCDuty::Show` hangs its portrait over the first poster of the lobby.
- `UTCPlay::Sync` (server) keeps an `ATCPool` at every pool table, plan piece or carried one, and an `ATCRange` in every Shooting Range. `FocusAt` finds games and the cat under a look, `ServerDuty` 9, 11 and 12 use them.
- **Pool:** `FTCPoolSim` has equal steps of 1/480 s and no engine physics. Only the stroke is replicated; every machine computes the same run, the server's rest positions have the last word. `tc.pool sim` plays 40 strokes twice and compares them.
- **Range:** the troughs, console and board are plan pieces, the targets are components of the actor. Bullets hit a box that only exists while a target stands. Ammunition is given back after the round.
- **Arcade:** `STCArcade`, only on the player's computer, reports its score.
- **Cat:** `ATCCat`, meshes for eight steps, sitting, sleeping and hissing, three heads. She learns of a raid when the group forms, which is some minutes before the alarm.
- **Troy:** `FTCPerson::bTroll`. `ATCNpc` hides the skeleton and shows `SM_Trollge_P1` with an outfit; `TCIsHuman` is false, so nobody hunts him. Not animated, like every Trollge.
- **Updater** (`TCUpdate`): asks GitHub for the latest release, compares it with `ProjectVersion`, needs an asset `*-Windows.zip` with a `sha256` digest. Download (`curl.exe`) and exchange of the files are a PowerShell script inside the .exe that runs after the game has closed, started from outside the game's folder (the engine's own HTTP stream did not always report the end of a large file), and puts everything back when something fails. Test with `-TCUpdate=http://127.0.0.1:<port>/latest.json`. The zip may hold the files directly or in one folder.
- **Stairwell:** the floor is 10 cm thick and the walls below end 30 cm lower; `SM_Bld_StairBand` closes the slit around the stairs on every floor.
- Tests: `tc.report [tip]`, `tc.award`, `tc.style`, `tc.arcade`, `tc.pool`, `tc.lane`, `tc.cat`, `tc.troy`, `tc.fall`, `tc.words` (every room must be understood by its own name), `tc.addroom`, `tc.roomview`, `tc.fresh <slot>` (a world as if nobody had ever been there, for a server).
- A console command name that exists twice crashes the program when it closes.
- Face material: vertex blue must be 0 where the picture shows (`ob['var'] = 0` in `tclib`), otherwise the face is plain white.

## Money and people (0.5.5)
- `FTCAutopilot::Savings`: `ATCOffice::StaffCan` is asked before the staff build anything on their own; Directors are not limited. `Book` keeps the accounts by `ETCMoney`, the report resets them, and whatever nobody booked is "everything else", so the sum is always right.
- No cap on people any more (was 260), only beds and food at the headquarters; same rates (owner, 2026-12-31). The list of people travels in pieces of 60, because one array in a message may not be larger than 64 KB. 600 people: about 35 fps with a server and a second game on the same PC.
- Release zips: file names must not start with `./` (tar does that), Windows Explorer then shows an empty zip. Extract with Explorer before publishing.

## Performance options (0.6.0)
- `UTCSettings`: `bCalmCrowd`, `bFewBodies`, `bPlainLight`, `bPlainShadows`, `bClearAir`, `Coarse` (0-2); `Preset(0-2)` sets all of them. Everything off = the picture as before.
- `ATCNpc::Ease` sets the tick interval of a person and the mesh: unseen .06 s (up to 12 m), .14 s, beyond 60 m .25 s; seen beyond 35 m .04 s; on the screen but behind a wall (three traces) .06 s. Whoever is busy (fight, squad, follower, hurt, vehicle, rope, talk, a weapon in the hand during an alarm) is never slowed; without that last one, attackers lasted 11 s instead of 8 s and people died. Seen means on the screen (`GetLastRenderTimeOnScreen`): `WasRecentlyRendered` also counts shadows, which kept half of an office awake. Distances count to every player, so a listen server stays right. A dedicated server never does it.
- `StepMove` never goes past the next corner, or long steps would overshoot.
- Tests: `tc.opt <crowd|bodies|light|shadows|air|coarse|preset> <value>` (not stored), `tc.cost <label>` (3 s average: frame, game, render, gpu, people, Trollge).

## Vehicles and the ground (0.6.1)
- `ATCVehicle::Probe`: five rays along the rim, started 1.4 m above the hub so that they never begin below the surface; a second try from just above the wheel if something hangs over it. Past the end of the spring (33 cm) the wheel pushes the body up by speed, not by force. The host draws the wheels one step ahead (`FWheel::Shown`), because the physics moves the body after the actor's tick.
- `Skid`: a second, slippery box from the bumpers down to the axles (landing gear for aircraft), welded to `Body`. The old body box ended 55-85 cm above the ground.
- `ATCScatter`: solid trees and rocks belong to whoever walks or drives; parked vehicles do not count (they used up all 24 places). Rocks, logs and stumps use the collision of their mesh. Bodies are **teleported** into place: moved there, the physics gave them that speed and threw vehicles at up to 190,000 km/h. Nothing becomes solid inside a vehicle.
- `Rescue`: whatever is more than 2.5 m below the ground without a floor under it comes back up at the same place or on the nearest road.
- Drone: a rope on the pilot used to pull at the drone, with a lever as long as the distance between them. Its ground cushion now looks two seconds ahead.
- Too fast is clamped; the 40 % brake is only for sudden jumps in speed.
- Tests: `tc.sunk <count> <seconds> [throttle, -1 = aircraft] [seed]` (wheels deeper than 10 cm: 5 % of the time before, .1 % now), `tc.shake <seconds>`, `tc.bury <m>`, `tc.groundcheck`. They also run with `-nullrhi`.

## The walking mesh
- The size of the tiles is chosen on purpose: all offices stand on multiples of 8 m, so with tiles of 8 m a border always runs through the middle of the stairs. With bigger tiles the engine sometimes puts two flights above each other into one layer, and the upper one wipes out the lower one: a whole floor is cut off. Moving an office or changing `TileSizeUU` / `CellSize` needs `tc.stairs` and `tc.spots` in several random worlds.
- `CellSize` and `AgentMaxStepHeight` are only read from `NavMeshResolutionParams`. The old single settings do nothing.
- A search for a path stops after `DefaultMaxSearchNodes` polygons and then counts as "no way there". The usual 2048 cut off every room below the seventh basement of a headquarters (`tc.dig 10`, then `tc.spots 0`: 13 of 102 rooms); 16384 is plenty.
- `UNavigationInvokerComponent` has to be deactivated before it is destroyed, or the mesh of every office that was ever visited stays in memory.

## Who may shoot at whom (`ATCTrollgeManager`)
- `ClearLine` asks two channels: `TC::Shot` (everything solid, but window panes let it through, so that Directors can shoot out of windows) and the channel of the Trollge (panes and walls, but no furniture). `ClearShot` also accepts the visible half of a Tangled one. `PickFoe` chooses a target that can really be hit: the two closest at every look, the others in turns, so that a crowd behind a wall does not hide the one in the open.
- Every shot asks again: the last look is up to half a second old, and they are quick. Sentries also ask `TooLow` (25 degrees down, measured from 1.3 m above their feet). Lab soldiers use walls only (`Foes`), so that a desk does not protect anybody from fists.
- `Softened`: damage falls with the number of different shooters that hit the same one within three seconds (`Hail`). `SlopeHostile` .5, `SlopeTangled` .35, never below 25 % (Calm, Normal) or 20 % (Hard, Nightmare). Hits above 60 lose less, those of 400 and more keep the .4th power of it. `TCDmg_Full` (superweapons) and damage without a shooter are not reduced. `RemoteLife` uses the same slope with guards per attacker.
- Tests: `tc.whokills <x> <y> <count> <seconds> [phase] [office]` (who hurts them, from where, how long they last), `tc.deadzone` (how close the sentries can hit), `tc.slope`, `tc.claws`.
- Reference (Normal, limit 75 %): one Tangled lasts 14 s after the first hit at a new HQ (0-1 people lost) and 9 s at a colony of 210 on day 18; before the slope it was 1-2 s there. Three at once: 20 s and 13 people lost on day 1, 6 s and nobody lost at the colony. Raids: 30 and 40 raiders on day 1 cost nobody; 140 and 4 Tangled cost the colony 2 people when the limit was still 92 %.

## How a raid works
Recruits assemble at a rally point (80 % present or 330 s), march, storm at 95 m. In the assault they sense people up to 260 m, except in a bunker whose blast doors hold (`ATCOffice::IsSheltered`): then only the one who was chasing keeps hammering for 25 s. Without prey they use `WayOut` through an entrance; after 22 s without any target the group turns into a migration. Blast doors stay shut while a hostile is within 7.5 m and take a quarter of the damage from claws. The rally point is the richest of nine random ones; migrating herds are swept up; from day 5 a raid turns a few reformed ones into Tangled ones (a reformed one that is killed becomes phase 4, whoever kills it).

## Balance reference (normal difficulty, nobody playing)
- 80 people at the start, 36 docile and 4 hostile Trollge. About 700 Trollge on day 7, 2000 on day 10, 3000 and more from day 15 (the reformed count only 30 % towards the cap).
- The staff alone: 152 people and no losses on day 10, 260 people and 10 losses on day 22. Raids: 10-30 in the first week, 60-140 plus 1-4 Tangled after day 10.
- Day 1 stress tests: 37 raiders are beaten without losses, 134 cost 13 lives, 210 destroy the office after several minutes of siege.
- Hostile health grows 3.5 % a day from day 7 on.
- Docile loners: 25 docile ones 300 m apart, half of them loners; after 4 minutes every loner had company within 110 m. Breaks measured: 3.1-4.9 s (`tc.loners <label> [seconds]`).
- Speed (RTX 5070 Ti Laptop, 1080p, Epic, 67 % TSR): 60-75 fps, also with 260 people and 3200 Trollge. DLSS Quality 80 instead of 74 in the same place, Ray Reconstruction 55.
- 2560 x 1440, Epic: TSR 59, DLSS Quality 51, Balanced 59, Performance 63. High with Balanced: 69.

## Pipeline map (SourceArt)
- `Scripts/generate_terrain.py` -> height/layers + `Content/Data` (world.json, height_2m.bin, forest/clear maps) + map picture.
- `Scripts/generate_textures.py`, `Scripts/fetch_polyhaven.py`, `Scripts/trollge_faces.py` -> textures.
- `Blender/build_*.py` (trollge, nature, building, objects, furniture, duty, fun, people, vehicles, weapons, anims) -> `Exports/`; `--preview` writes contact sheets to `Renders/`.
- `Scripts/Unreal/step1_textures, step2_materials, step2b_materials, step3_meshes (TC_CAT=Category), step3b_grass, step4_landscape_material, step5_map (needs full editor), step6_people, step2c_sky, step7_audio_icons, step8_menu_map (full editor)` import everything. Sounds come from `Scripts/generate_audio.py`, the Soldier Lab from `Blender/build_lab.py` (`live()` builds in a scene of its own in an open Blender) and `step2e_lab.py`, menu icons from `Blender/build_icons.py`, the browsable .blend files from `Blender/make_library.py` and `build_people.py -- --blend-only`.
- People are not FBX: Blender writes `.tcsk` (skinned mesh) / `.tcan` (animation) and `UTCEditorLib` builds the assets on the UE mannequin skeleton, so all template mocap in `/Game/Characters/Mannequins/Anims` plays on them. Female meshes use Quinn's proportions.
- HLSL custom node input names are case-insensitive (v and V collide!). Run matcheck on the log after material changes.
- Meshes with Glass/Water slots must not be Nanite.
- Rope gun: `RopeGun` and `Prj_Rope*` in `build_weapons.py`, materials in `step2d_rope.py`, everything at once with `update_rope.py`. The scene as built in the owner's Blender: `Blender/Library/Weapons/RopeGun_scene.blend`.
- In the owner's open Blender never call `tclib.reset()` (it loads factory settings and closes everything): build in a scene of its own, as the rope gun was.
