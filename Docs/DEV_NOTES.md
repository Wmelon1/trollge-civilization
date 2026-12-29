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
- FIRST PERSON ONLY (owner, explicit): on foot = own arms + weapon; vehicles = seat/cockpit view with modelled interiors. No third-person toggle. Co-op partners see the full body.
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
- Package: `RunUAT.bat BuildCookRun -project=... -platform=Win64 -clientconfig=Shipping -build -cook -stage -pak -iostore -archive -archivedirectory=<project>/Packaged`. Do not archive into `Build/`, that folder holds the program icon.
- Trollge art: `python SourceArt/Scripts/trollge_faces.py` then `blender -b --python SourceArt/Blender/build_trollge.py`.
- Scripted test runs: `UnrealEditor.exe <uproject> /Game/Maps/TrollgeWorld -game -RenderOffscreen -windowed -unattended -NoSound -TCScript=<file>` (steps: wait, cam, uncam, shot, cmd, log, quit; `@MapName step` runs a step only on that map). Screenshots land in `Saved/Shots`. Useful commands in `TCCheats.cpp`: `tc.people`, `tc.stuck`, `tc.spots`, `tc.census`, `tc.net`, `tc.perf`, `tc.goto`, `tc.interact`, `tc.talk`, `tc.radio`, `tc.mission`, `tc.host`, `tc.join`, `tc.range all` (shooting range), `tc.raytest`, `tc.siege` and `tc.colony` (one-line reports), `tc.rooms <floor>`, `tc.nav x y z`, `tc.dig n`, `tc.quest <kind>`.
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

## How a raid works
Recruits assemble at a rally point (80 % present or 330 s), march, storm at 95 m. In the assault they sense people up to 260 m, except in a bunker whose blast doors hold (`ATCOffice::IsSheltered`): then only the one who was chasing keeps hammering for 25 s. Without prey they use `WayOut` through an entrance; after 22 s without any target the group turns into a migration. Blast doors stay shut while a hostile is within 7.5 m and take a quarter of the damage from claws. The rally point is the richest of nine random ones; migrating herds are swept up; from day 5 a raid turns a few reformed ones into Tangled ones (a reformed one that is killed becomes phase 4, whoever kills it).

## Balance reference (normal difficulty, nobody playing)
- 80 people at the start, 36 docile and 4 hostile Trollge. About 700 Trollge on day 7, 2000 on day 10, 3000 and more from day 15 (the reformed count only 30 % towards the cap).
- The staff alone: 152 people and no losses on day 10, 260 people and 10 losses on day 22. Raids: 10-30 in the first week, 60-140 plus 1-4 Tangled after day 10.
- Day 1 stress tests: 37 raiders are beaten without losses, 134 cost 13 lives, 210 destroy the office after several minutes of siege.
- Hostile health grows 3.5 % a day from day 7 on.
- Speed (RTX 5070 Ti Laptop, 1080p, Epic, 67 % TSR): 60-75 fps, also with 260 people and 3200 Trollge.

## Pipeline map (SourceArt)
- `Scripts/generate_terrain.py` -> height/layers + `Content/Data` (world.json, height_2m.bin, forest/clear maps) + map picture.
- `Scripts/generate_textures.py`, `Scripts/fetch_polyhaven.py`, `Scripts/trollge_faces.py` -> textures.
- `Blender/build_*.py` (trollge, nature, building, objects, furniture, people, vehicles, weapons, anims) -> `Exports/`; `--preview` writes contact sheets to `Renders/`.
- `Scripts/Unreal/step1_textures, step2_materials, step2b_materials, step3_meshes (TC_CAT=Category), step3b_grass, step4_landscape_material, step5_map (needs full editor), step6_people, step2c_sky, step7_audio_icons, step8_menu_map (full editor)` import everything. Sounds come from `Scripts/generate_audio.py`, menu icons from `Blender/build_icons.py`, the browsable .blend files from `Blender/make_library.py` and `build_people.py -- --blend-only`.
- People are not FBX: Blender writes `.tcsk` (skinned mesh) / `.tcan` (animation) and `UTCEditorLib` builds the assets on the UE mannequin skeleton, so all template mocap in `/Game/Characters/Mannequins/Anims` plays on them. Female meshes use Quinn's proportions.
- HLSL custom node input names are case-insensitive (v and V collide!). Run matcheck on the log after material changes.
- Meshes with Glass/Water slots must not be Nanite.
