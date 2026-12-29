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
- Scripted test runs: `UnrealEditor.exe <uproject> /Game/Maps/TrollgeWorld -game -RenderOffscreen -windowed -unattended -NoSound -TCScript=<file>` (steps: wait, cam, uncam, shot, cmd, log, quit; `@MapName step` runs a step only on that map). Screenshots land in `Saved/Shots`. Useful commands in `TCCheats.cpp`: `tc.people`, `tc.stuck`, `tc.spots`, `tc.census`, `tc.net`, `tc.perf`, `tc.goto`, `tc.interact`, `tc.talk`, `tc.radio`, `tc.mission`, `tc.host`, `tc.join`, `tc.range all` (shooting range), `tc.raytest`, `tc.siege` and `tc.colony` (one-line reports), `tc.rooms <floor>`, `tc.nav x y z`, `tc.dig n`, `tc.quest <kind>`, `tc.view 0-2`, `tc.fly`, `tc.sandbox`, `tc.press <key> [s]` (a real key press), `tc.gun <vehicle> [seat] [m]`, `tc.fell`, `tc.down`.
- Testing the packaged game: always add `-UserDir=<some folder>/`. Without it the test writes into the player's own worlds and settings in `%LOCALAPPDATA%/TrollgeCivilization`.
- `wait` counts game time: under `slomo 10` a wait of 360 is 36 real seconds and six game hours.

## Things that already went wrong once
- The FBX importer silently drops UCX hulls. `save_asset` writes them as boxes into the side file and `step3_meshes.py` builds them with `TCEditorLib.set_boxes`. Run `check_collision.py` after importing buildings.
- Stairs: the top railing (`SM_Bld_StairsRail`) belongs only on the topmost landing, otherwise it blocks the next flight.
- Furniture can make a place unreachable. `ATCOffice::TuneSpots` moves access points onto the walk mesh; `tc.spots` must report close to 0.
- `FSlateDrawElement::MakeBox` ignores the colour stored in a brush: use `TCS::Tinted`.
- `Array.Add(Array[i])` asserts; copy the element first.
- Roads end in the middle of every site; `ATCVehicle::AutoTo` swings around the buildings.
- `SetStaticMesh` registers a component for pathfinding at once. Call `SetCanEverAffectNavigation(false)` BEFORE it, otherwise things like door leaves become walls for every NPC.
- MSVC sign-extended `uint32(Y)` in the ray grid key and bullets missed Trollge north of the office. Keep grid keys positive; `tc.raytest` must report every ray as a hit.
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

## What may not go to GitHub
- `Plugins/NVIDIA` and `Content/Characters/Mannequins` (Epic's template characters): both ignored, both with an install script.
- Personal data. Unreal writes the full path of every imported file into the asset, Blender into the .blend, the compiler into the .exe. Run `python SourceArt/Scripts/remove_names.py --check` before every commit with new assets, and without `--check` to clean them.
- The normal public download is built from a fresh clone without NVIDIA's plugins. The experimental one contains NVIDIA's beta and has a release of its own (`-dlss-beta`), never marked as latest. When the plugin is final, one download with DLSS replaces both.

## How a raid works
Recruits assemble at a rally point (80 % present or 330 s), march, storm at 95 m. In the assault they sense people up to 260 m, except in a bunker whose blast doors hold (`ATCOffice::IsSheltered`): then only the one who was chasing keeps hammering for 25 s. Without prey they use `WayOut` through an entrance; after 22 s without any target the group turns into a migration. Blast doors stay shut while a hostile is within 7.5 m and take a quarter of the damage from claws. The rally point is the richest of nine random ones; migrating herds are swept up; from day 5 a raid turns a few reformed ones into Tangled ones (a reformed one that is killed becomes phase 4, whoever kills it).

## Balance reference (normal difficulty, nobody playing)
- 80 people at the start, 36 docile and 4 hostile Trollge. About 700 Trollge on day 7, 2000 on day 10, 3000 and more from day 15 (the reformed count only 30 % towards the cap).
- The staff alone: 152 people and no losses on day 10, 260 people and 10 losses on day 22. Raids: 10-30 in the first week, 60-140 plus 1-4 Tangled after day 10.
- Day 1 stress tests: 37 raiders are beaten without losses, 134 cost 13 lives, 210 destroy the office after several minutes of siege.
- Hostile health grows 3.5 % a day from day 7 on.
- Speed (RTX 5070 Ti Laptop, 1080p, Epic, 67 % TSR): 60-75 fps, also with 260 people and 3200 Trollge. DLSS Quality 80 instead of 74 in the same place, Ray Reconstruction 55.
- 2560 x 1440, Epic: TSR 59, DLSS Quality 51, Balanced 59, Performance 63. High with Balanced: 69.

## Pipeline map (SourceArt)
- `Scripts/generate_terrain.py` -> height/layers + `Content/Data` (world.json, height_2m.bin, forest/clear maps) + map picture.
- `Scripts/generate_textures.py`, `Scripts/fetch_polyhaven.py`, `Scripts/trollge_faces.py` -> textures.
- `Blender/build_*.py` (trollge, nature, building, objects, furniture, people, vehicles, weapons, anims) -> `Exports/`; `--preview` writes contact sheets to `Renders/`.
- `Scripts/Unreal/step1_textures, step2_materials, step2b_materials, step3_meshes (TC_CAT=Category), step3b_grass, step4_landscape_material, step5_map (needs full editor), step6_people, step2c_sky, step7_audio_icons, step8_menu_map (full editor)` import everything. Sounds come from `Scripts/generate_audio.py`, menu icons from `Blender/build_icons.py`, the browsable .blend files from `Blender/make_library.py` and `build_people.py -- --blend-only`.
- People are not FBX: Blender writes `.tcsk` (skinned mesh) / `.tcan` (animation) and `UTCEditorLib` builds the assets on the UE mannequin skeleton, so all template mocap in `/Game/Characters/Mannequins/Anims` plays on them. Female meshes use Quinn's proportions.
- HLSL custom node input names are case-insensitive (v and V collide!). Run matcheck on the log after material changes.
- Meshes with Glass/Water slots must not be Nanite.
- Rope gun: `RopeGun` and `Prj_Rope*` in `build_weapons.py`, materials in `step2d_rope.py`, everything at once with `update_rope.py`. The scene as built in the owner's Blender: `Blender/Library/Weapons/RopeGun_scene.blend`.
- In the owner's open Blender never call `tclib.reset()` (it loads factory settings and closes everything): build in a scene of its own, as the rope gun was.
