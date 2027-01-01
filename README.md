# Trollge Civilization

**Run the last offices of humanity.** Trollge Civilization is an apocalypse sandbox made with Unreal Engine 5.9: part shooter, part colony builder, part strategy game, alone, together over LAN, or on a server of your own.

The Trollge have infected the world. The only people left live in office buildings, and you are a Director of the biggest one. You walk its corridors yourself, talk to your staff in your own words, dig new floors under the building, put turrets on the roof, research your way from rifles to a weapon that opens a black hole, and drive or fly out to find the other offices before they fall. The world keeps moving without you: the staff work and research, the Trollge multiply, and other offices thrive or go silent.

**Contents:** [Start playing](#start-playing) · [The Trollge](#the-trollge) · [What you do](#what-you-do) · [How to progress](#how-to-progress) · [Features in detail](#features-in-detail) · [Views](#views) · [Flying](#flying) · [Rope gun](#the-rope-gun) · [Controls](#controls) · [Graphics and speed](#graphics-and-speed) · [Building from source](#building-from-source)

![A Tangled one breaks into the lobby](Docs/Screenshots/14_tangled_in_the_lobby.jpg)

| | |
|---|---|
| ![The office](Docs/Screenshots/02_office.jpg) | ![Night raid seen from the roof](Docs/Screenshots/16_night_raid_roof.jpg) |
| ![Waiting in the bunker](Docs/Screenshots/15_bunker.jpg) | ![The hovership](Docs/Screenshots/12_hovership.jpg) |

More pictures are in `Docs/Screenshots`.

## Start playing

1. Download the zip from the [latest release](../../releases/latest) (Windows, 64 bit).
2. Unpack it into a folder and start `TrollgeCivilization.exe`.

You need a graphics card with DirectX 12. On an NVIDIA RTX card the game also offers DLSS and Frame Generation, see [Graphics and speed](#graphics-and-speed). It was built and measured on an RTX 5070 Ti Laptop; on weaker cards start with *Quality: Low* or *Medium*.

To play together, everybody needs the same version of the game. From version 0.5.0 on the game looks for a new release at every start and offers to install it: it downloads the new version, closes, replaces its files and starts again. Worlds and settings stay.

Every new world is different: the rooms and corridors of every office are rolled anew, and so are the names of the offices. If you prefer Northgate, Harlow and Fort Kessler, choose *The original ones* when you create the world.

In the menu choose *Play* for a solo world, *Host a LAN game* to let others in, or *Join a game* to find a host on your network. There you can also type an address: the one shown in the host's pause menu, or that of a [server of your own](Docs/SERVER.md) on the internet, with its password. The first time, Windows or your antivirus program may ask whether the game may use the network: allow it on both computers, otherwise the list stays empty. Worlds save themselves every few minutes and whenever you quit. While a world is closed, the staff keep working: when you come back you get a report of what happened.

## The Trollge

| Phase | Behaviour |
|---|---|
| 1 Docile | Walks and stares. Never attacks by itself. Hurt it, or let the hive call it, and it turns. |
| 2 Hostile | Sprints at people, breaks windows, doors and walls. When it dies it folds together and becomes phase 3. |
| 3 Reformed | Slow and calm. Leave it alone, or catch it with the net gun. If it dies again, it becomes phase 4. |
| 4 Tangled | Three times your height, extremely hostile, even faster, leaps over walls and onto roofs. Dies for good. |

They start with a few dozen and multiply into the thousands. They wander, migrate in herds, hunt, and gather for planned raids on any office on the map. Every second docile one is born a loner: it strolls about at random, stands still for a few seconds now and then, and goes looking for the next docile one when there is nobody within 100 m. From the fourth day on, packs also tear reformed ones apart, so Tangled ones appear without your help, and after the first week the hostile ones take more and more bullets.

**You cannot outrun them.** Hostile ones sprint at about 25 km/h (28 at night), Tangled ones at 35. A Director without an exoskeleton makes 23, so have a door, a vehicle or a loaded gun close by.

**Their ink hardens under fire.** A single shooter does full damage. The more people and sentries hit the same hostile or Tangled one at the same time, the less every bullet does: down to a quarter on Calm and Normal, down to a fifth on Hard and Nightmare. Rockets, rails and cannons lose less, superweapons nothing.

Research and special weapons change what a death means: fire makes reforming rarer, the Obliterator, the singularity and some technologies erase them for good.

### When they raid

Sirens, red light, civilians run to the bunker, guards and soldiers go to the doors. A small pack stops at the entrance, a big one comes through the walls and uses the stairs.

- **Safe bunkers** in the basement hide people. The blast doors close by themselves when something comes down the corridor. Only a Trollge that saw somebody slip in will hammer at the door, and it loses interest after a while.
- Soldiers, guards and sentries only fire when nothing is in the way: no wall, no furniture, no closed window. That goes for every office.
- Sentries cannot point further down than 25 degrees. One on the roof hits nothing closer than about 20 m, so put some on the ground to cover the walls and the entrance.
- Raiders that find nobody left to hunt leave the building and move on. Engineers then repair doors and walls.
- If you go down you wake up in the infirmary, in the bunker, or, when the office is lost, outside. Survivors keep arriving as long as there are beds and food, so a fallen office can start again.

## What you do

- **Keep the office alive.** Food, water, medicine, materials, ammo, power, money, sanity and the condition of the building itself. Everybody has needs: you, every inhabitant and the building.
- **Lead people.** Walk up to anyone and press **E**. Pick an answer or type what you want in your own words, for example *"make 3 soldiers"*, *"send four guards to the roof"*, *"build a lab"*, *"research lasers"*, *"form a phalanx"*, *"drive us to Larkmere"*, *"how is everyone doing?"* or *"dance"*.
- **Let the staff decide, or do it yourself.** On the tablet you choose what they may do alone: give people jobs, build rooms, take in survivors, defend, choose research.
- **Build on the roof and in the yard.** The manipulation gun (**8**) places about 190 different objects: turrets, power, greenhouses, radio towers, furniture, trees, office walls and basic parts in 30 finishes, on a grid or completely free. It also moves every piece of furniture inside the offices: desks, beds, fridges, posters. Walls, doors and stairs stay where they are.
- **Take a seat.** Look at any chair, armchair, couch or bench and press **E**. Any step gets you up again.
- **Work with your people.** Take a shift at a desk, in the lab or at the radio, hold the morning briefing, put out fires, carry the wounded to a bed, and decide what people bring to your door. You have an office of your own, too. See [A Director's day](#a-directors-day).
- **Tie things together.** The rope gun (**9**) shoots a grapple at one thing and then at another: ground, walls, objects, vehicles, people, Trollge. A real rope holds them together. See below.
- **Grow the building.** Tablet > Office: drag to order rooms, right-click to clear one, make the building wider, and dig as many basement levels as you like. Above ground there are two floors. A room that would shut off another one, or the front door, is refused.
- **Research** 60 projects in seven branches, up to the Soldier Lab, attack helicopters, the hovership and four superweapons.
- **Design your own supersoldiers.** Forty procedures turn a civilian into whatever you can pay for: a winged giant, a burning brawler, a soldier with a Trollge's face. See [the Soldier Lab](#the-soldier-lab).
- **Command squads.** Gather soldiers and guards, choose phalanx, line, column, wedge, circle or loose order, load them into vehicles, or send them on missions alone.
- **Find the others.** Build a radio tower to reach twelve more offices. Trade, ask for help, send aid, plan joint missions, or drive and fly there. They live their own lives and can fall. Ruins can be searched and reclaimed.
- **Move supplies by road.** Nothing arrives by magic: soldiers board a vehicle, load up, drive to the other office, unload and drive back. Whether they make it depends on what they meet on the way.

## How to progress

There is no scripted ending. You start with 80 people and a few dozen Trollge, and both sides grow. The goal is to be stronger every day than what comes through the door. The hints at the bottom of the screen lead you through the first steps.

### 1. The first day: get to know the office

1. Walk in and talk to a Civilian Manager (**E**): *"What do we need most?"*
2. Open the tablet (**Tab**). *Overview* shows what you have, what you gain or lose per hour, and what the staff may decide alone. Leave those permissions on until you know the game.
3. Take the stairs or the elevator to the roof, pick the manipulation gun (**8**), press **Q** and place a **Radio Tower** (*Science & Comms*). It brings contact with other offices, and more survivors.
4. Queue research on the tablet. *Ration Science*, *Triage*, *Field Observation* and *Logistics* are cheap and help at once.

### 2. Days 1 to 3: a base that feeds itself

- Food and water must not shrink. Order rooms on *Tablet > Office*, make more farmers, and research *Hydroponics* and *Deep Purification*.
- Watch the power. *Renewables* unlocks wind turbines. Below ground you can add a Power Plant.
- Survivors only stay while there are free beds and enough food: build Dormitories.
- Keep Engineers and materials. The building wears down, and raids break walls.
- Place the first turrets, on the roof for the distance and on the ground for whatever reaches the walls, and make sure the basement has a **Bunker** for everybody.
- Use the **Field Scanner** on every new Trollge. Rarer phases give much more research, and sometimes an ink sample.
- Order a **Supply Truck** as soon as you can afford it. The three vehicles you start with carry 360 supplies together, the truck alone carries 600, and it survives more on the road.

### 3. Days 4 to 7: Tangled ones and the first real raids

- From day four Tangled ones appear by themselves. Get *Heavy Weapons*, *Explosive Ordnance* and *Automatic Cannons*.
- *Ink Anatomy* and *Containment Protocols* unlock the net gun. Living specimens in Containment keep producing **ink samples**, and the later projects need them.
- Gather a squad (**L**), take the Humvee and accept missions. Scavenging and hunting pay for the next steps.
- Trade and send gifts by radio. The better another office likes you, the more it does for you. Look at the road first: the radio page says how many hostile Trollge were seen on it.
- Clear the roads you use. Packs that nobody has seen are what kills transports; a *Radar Dome* sees them from 2.5 km away.

### 4. From the second week: adapt

- Hostile Trollge now take more bullets every day. *Hardened Rounds*, *Reformation Suppressant* and *Networked Fire Control* pay off, then rail, laser or Tesla weapons.
- Fewer Trollge should come back: fire, cryo, *Collapse Serum* and the Obliterator make deaths final.
- *Armored Vehicles* and *Aviation* let you reach every office. From the third day on you can **reclaim** ruined offices and settle people there.
- *Hive Decryption* predicts raids hours ahead with their size and target.

### 5. The long game

- **Supersoldiers:** *Troll Serum*, then *Soldier Labs* and the *Titan Protocol*. Build the lab in the basement, save money and ink samples, and make one that a Tangled runs from.
- **Superweapons:** artillery, the orbital lance, the tactical missile and finally the **Singularity**, whose victims never reform.
- ***Origin Theory*** cuts the growth of the Trollge in half.
- The hovership carries thirty soldiers to any place on the map.

### If things go wrong

- Food or water at zero, a dark building or a falling condition kill more offices than raids do. Fix those first.
- The dead can rise as Trollge until *Ink Vaccine* is done (a rule you can switch off when you create a world).
- Too hard? A new world lets you choose Calm to Nightmare, the number of Trollge, how fast they multiply and how long a day lasts. *Sandbox* unlocks everything for free.

## Features in detail

### People

Thirteen roles: Civilian, Researcher, Doctor, Military Director, Civilian Manager, Guard, Soldier, Supersoldier, Engineer, Farmer, Cook, Radio Operator and Counselor. Everyone has a name, a skill, food, water, energy, sanity and health. Change roles on *Tablet > People*, or simply tell somebody. If sanity drops, build a Recreation Room or Counseling.

### A Director's day

| | |
|---|---|
| ![The morning briefing](Docs/Screenshots/27_briefing.jpg) | ![Trophies in your own office](Docs/Screenshots/28_trophies.jpg) |

The staff manage without you, but you do these things faster and better.

| | What you do | What it brings |
|---|---|---|
| **Take a shift** | Sit down at a desk, at a place in the lab or at the radio console and press **E** once more. Check invoices, find the one sample that differs, or tune in until the static clears. | Money, research, or friends on the radio: better prices, and survivors who come sooner. Every right answer in a row pays 8 % more than the last. |
| **Morning briefing** | From 5 to 12 at the long table in the Meeting Room, or ask a manager for it. Choose what today is about: money, research, defense, morale or upkeep. The best two managers, military directors, researchers, counselors and engineers take their places: whoever has the most sanity and energy left. Eleven more chairs are for Directors. | A bonus until 20:00, at full strength when all ten are at the table. |
| **Emergencies** | Something catches fire, a pipe bursts or a fuse box burns out. An extinguisher and a wrench hang beside every elevator. Spray at the heart of the fire, or hold **E** in front of a leak or a fuse box. | With the right tool you need about five seconds, by hand twenty, and the engineers more than a minute. Until then the building, the water or the lights suffer. |
| **The wounded** | Some of those who would have died lie on the floor instead and have two and a half minutes. Hold **E** to stop the bleeding, press **E** to pick them up, carry them to a bed in the infirmary, and hold **E** again for a bandage. | They live. Doctors only come out for them when the alarm is over. |
| **People at your door** | Somebody comes to you with a problem: a fight, a day off, a stranger at the gate, a wedding. They have a **!** over their heads. Talk to them and decide. | Some decisions show hours later what they were worth. |
| **Walking the floor** | Be there: talk to people, sit down with them at lunch. | Whoever met a Director within the last day works better. Whoever has not seen one for two days loses heart. |
| **Your own office** | Every Director gets one, with a name plate at the door. Move the furniture as you like. Trophies for raids, missions, rescues, catches and work appear on the shelf. | Work at your own desk pays 25 % more, and more people come to you with their problems. |

### The morning report

Every morning at six a page is on your desk: press **O**. It says what happened since yesterday, where the money came from and where it went, what runs out next and when, and suggests three things that would help most. A click does them: give people a job, order a room, research something, buy supplies.

### Games in the office

| | |
|---|---|
| ![Pool](Docs/Screenshots/29_pool.jpg) | ![The shooting range](Docs/Screenshots/30_shooting_range.jpg) |

- **Pool.** Press **E** at any pool table. Every ball is a point and another turn, the white one costs a point. Up to eight people take turns at one table. Mouse to aim, hold the left button and let go to strike, wheel and A / D for spin.
- **Troll Attack** on the arcade machines in the Recreation Room. They come down in rows, and all you have is a desk. Hits in a row are worth up to five times as much.
- **Shooting Range**, a room you can order. Press the button, 45 seconds, targets pop up. The grin counts double. The clerk only wanted to bring the invoices. Practice costs no ammunition.

Each game keeps a list of the best five of the office.

### The office cat, and other colleagues

One day somebody will ask you whether the cat may stay. If she does, she sleeps on keyboards and chairs and likes to be petted. When she runs to one side of the building and hisses, believe her: that is where they gather for the next raid, long before the alarm. And if you think there is something odd about the new one in administration: nobody else does.

### Achievements and clothes

*Achievements and clothes* in the main menu and in the pause menu. There are 26 achievements, and most of them unlock a coat, a name plate for your office or a finish for your weapons. They belong to you, not to a world. If an office is lost, the lobby of the next one you start shows its portrait.

![The wardrobe](Docs/Screenshots/31_achievements.jpg)

### Newcomers

One survivor finds the headquarters every two hours, and so does one for every other office with more than 30 people. Groups that follow the signal of your radio come on top of that. There is no limit to how many can live with you, as long as there is enough food and a free bed: *Tablet > Overview* says why somebody was turned away.

### Resources

Money, food, water, medicine, materials, ammo, power and ink samples. The managers build on their own as long as your savings stay in the box: set the amount on *Tablet > Overview*. You can always spend it yourself. Samples come from kills near the office, scans, captured specimens, missions and trade.

### Rooms

| For | Rooms |
|---|---|
| Living | Dormitory, Cafeteria, Restroom, Recreation (pool and arcade), Counseling, Infirmary |
| Supplies | Storage, Workshop, Hydroponics*, Water Plant*, Power Plant*, Garage |
| Progress and money | Lab, Server Room (faster research), Open Office, Meeting Room (morning briefing), Radio, Director's Office |
| Defence | Barracks, Armory, Shooting Range, Bunker, Command, Containment*, Superweapon Lab*, Soldier Lab* |

\* needs research

### Research

60 projects in seven branches. Many later ones also cost ink samples.

| Branch | What it leads to |
|---|---|
| Trollge Biology | Better scans, capturing, fewer reformations, raid warnings, slower growth |
| Weapons | Sniper rifle, machine guns, launchers, fire, Tesla, cryo, rail rifle, Obliterator |
| Defense | Mines, radar, turrets from minigun to laser and rail battery, shields |
| Engineering | Cheaper building, faster digging, wind and nuclear power, armour, aircraft, hovership |
| Life Support | More food and water, better doctors, nanomedicine |
| Supersoldiers | Training, phalanx, armour, exoskeletons, the Soldier Lab, titans |
| Superweapons | Artillery, orbital lance, tactical missile, singularity |

### The Soldier Lab

Research *Soldier Labs*, then order the room on *Tablet > Office*: underground, 3 x 3 cells, only one, and only in your own office. Behind a wall of glass stands a pedestal, in front of it a console with forty buttons and two screens.

1. Bring a civilian: press **Call a civilian**, pick somebody on *Tablet > People*, or tell them to *"go to the Soldier Lab"*.
2. Point at a button to read what it does and what it costs, and press it with **E**. Everything is paid in advance. Ten upgrades are the most a body can take.
3. Several Directors can work on the same soldier. Orders wait in line.
4. When you are done, press **Let them go**, say *"follow me"*, take them into a squad, or pull them out with the rope gun. If they leave early, unfinished procedures are paid back. They can come back later for more.

| Group | Procedures |
|---|---|
| Body | Vitality Serum, Second Heart, Muscle Graft, Titan Muscles, Growth Hormone, Giant Frame, Dense Bones, Quick Fibres |
| Protection | Skin Plating, Diamond Skin, Regeneration, Thorns, Energy Barrier, Phoenix Heart, Adrenal Overdrive, Endless Metabolism |
| Attacks | Living Torch, Fire Breath, Laser Eyes, Lightning Hands, Frost Aura, Ground Slam, Sonic Scream, Gravity Fist |
| Trollge | Trollface Graft (they take him for one of them until he strikes), Ink Tendrils, Bone Blades, Ink Veil |
| Movement and senses | Spring Tendons (super jumps), Wings, Blink, Hawk Eyes, Fast Reflexes, Pheromones |
| Weapons, one at a time | Shotgun, Minigun, Flamethrower, Rocket Launcher, Railgun, Obliterator |

Simple procedures cost $1,500 to $2,600, the complex ones up to $17,500 and many ink samples. Three cheap ones are just enough to survive a single Tangled. Ten good ones beat three of them at once.

### Weapons and tools

You carry up to nine at once and choose them at a weapon rack.

- **From the start:** crowbar, pistol, submachine gun, assault rifle, shotgun, grenades
- **By research:** marksman rifle, machine gun, minigun, grenade launcher, rocket launcher, flamethrower, Tesla projector, cryo sprayer, Gauss rail rifle, Obliterator
- **Tools:** Field Scanner, Trauma Kit, Command Designator (squad orders and superweapons), Manipulation Gun, Rope Gun, Containment Net Gun (by research)
- **To borrow:** a fire extinguisher and a pipe wrench beside every elevator. They do not count towards the nine.

With the net gun, the crosshair tells you whether a Trollge can be caught, whether it is close enough, and whether a containment cell is free. The caught one appears in that cell.

### Vehicles

| Vehicle | Good for | Supplies it carries |
|---|---|---|
| Quad Bike, Pickup Truck, Humvee | Scouting and small trips. One of each is parked at the entrance. | 40, 200, 120 |
| Ambulance, Armored Bus | Healing on the way, 24 people at once | 160, 400 |
| Supply Truck | The backbone of every supply transport | 600 |
| Stryker APC, Abrams Tank | Fighting (*Armored Vehicles*) | 250, none |
| Recon Drone | Shows every Trollge near it on the map (*Recon Drones*) | none |
| Transport and Attack Helicopter | The fast way to other offices, and hordes (*Aviation*, *Attack Aviation*) | 500, none |
| Hovership "Leviathan" | Thirty soldiers, anywhere (*Anti-Gravity*) | 3,000 |

### Missions

Lead them yourself, or send a squad of at least three and see the odds first.

| Mission | What to do |
|---|---|
| Scavenge | Search a ruin for five supply caches |
| Hunt | Destroy a number of Trollge in the marked area |
| Rescue | Bring survivors home from the road |
| Supply run | Take 60 food and 60 water to another office |
| Reclaim (from day 3) | Clear a ruined office so that settlers can move in |

### The other twelve offices

They trade, farm, research, heal or fight, and three are ruins at the start. By radio you can ask how they are, buy and sell, send gifts, ask for aid, call reinforcements, invite people or attack together. For aid, joint attacks and soldiers they have to like you enough: gifts, trade and supply runs help.

### Supply transports

| | |
|---|---|
| ![A pack stops a supply truck](Docs/Screenshots/25_transports.jpg) | ![Transports on the tablet](Docs/Screenshots/26_transports_tablet.jpg) |

Everything you buy, sell, give away or ask for travels by road.

- **Who drives:** whoever sends something brings it. Soldiers or guards walk to a free vehicle, load it, drive there, unload and drive home. When you order more than the other office can carry, your own vehicles fetch the rest.
- **Room:** every vehicle holds a limited amount. An order that does not fit is refused: send less, or get bigger or more vehicles.
- **Payment:** goods and money are set aside when you order and change hands on arrival. You do not pay for what never arrives.
- **Danger:** when three or more hostile Trollge were seen on the road, or a Tangled one, a transport waits at home until the way is clear. You can send yours anyway. Nobody can see everything, though: angry ones like to gather at the roads, and a pack that nobody has noticed can catch a transport. The crew shoots back and drives through a few of them, but a big pack hangs on to the vehicle until it stops, and a Tangled one leaps right in front of it. A pickup lives much shorter than a truck. Helicopters avoid the road.
- **Word gets around:** once a transport was attacked somewhere, the others know about that stretch of road for some hours and stay at home while the pack is still there. Drive out and clear it, or wait.
- **Losses:** when a vehicle is destroyed, part of its load stays beside the wreck, and whoever gets there first can take it. The crew fights on foot and walks home.
- **The others:** offices also send supplies to each other, but only when one of them runs short, because a pipe burst, food spoiled or people fell ill. On some days the roads are empty, on others they are busy.

*Tablet > Transports* shows every trip, lets you call one off, and tells you which of your vehicles soldiers may take. The map shows them on their roads. You can ride along, escort them, or take the wheel yourself. When you visit another office in your own vehicle, what you buy there is loaded into it at once.

### Superweapons

Build the device on the roof, give it power, then aim with the Command Designator.

| Weapon | Effect | Ready again after |
|---|---|---|
| Artillery Battery | Six shells, up to 4 km away | 1 game hour |
| Orbital Lance | Burns a line across the land | 4 hours |
| Tactical Missile | Clears a valley. Refuses targets near the office. | 10 hours |
| Singularity | A black hole. Nothing reforms. | 15 hours |

A Superweapon Lab halves these times.

### World

Every world has its own offices: the building shells and their places on the map stay the same, but rooms, corridors, doors and furniture are random, and every room can be reached. The reception is always behind the front doors, the stairs are in the middle, wounded people, workshops and stores are on the ground floor, and most beds and the command room are upstairs. The basement is yours to dig. Worlds from older versions keep the rooms they have; only offices you have never visited get new ones.

A map of about 8 x 8 km with hills, lakes, forests and roads, day and night, rain, storms, and from day four on black ink rain in which Trollge multiply five times as fast. They are also busier at night.

### Playing together

Up to eight Directors share one office over LAN. The host's world is the one that is saved.

For a world that is always there, run a dedicated server on a Linux machine: friends join over the internet by address and password, and while nobody is online the staff keep working without raids, for up to three game days. [How to set one up](Docs/SERVER.md).

## Views

**F5** switches between your own eyes, a view from behind and a view from the front. It works on foot and in every vehicle, and the crosshair stays exact from behind. In the settings you can choose the view and how far away the outside camera is. Scopes are always looked through.

| | |
|---|---|
| ![Seen from behind](Docs/Screenshots/18_from_behind.jpg) | ![Flying over the roof](Docs/Screenshots/22_flying.jpg) |

## Flying

In worlds created as *Sandbox* press **Space** twice quickly to fly, and twice again to stop. **Space** goes up, **Ctrl** down, **Shift** makes you fast. Touching the ground while going down also ends the flight.

## The rope gun

| | |
|---|---|
| ![Two researchers tied together](Docs/Screenshots/19_rope_people.jpg) | ![A helicopter lifts a crate and a researcher](Docs/Screenshots/21_rope_helicopter.jpg) |

| | |
|---|---|
| Left click, then left click again | First end, second end. The rope is as long as the distance, up to 90 m away. |
| Mouse wheel with one end in your hand | Extra slack |
| Right click with one end in your hand | Ties it to yourself |
| Hold right click on a rope | Winds it in (Shift: faster). Without aiming at a rope it winds in the one you hang on: that is how you climb. |
| Mouse wheel on a rope | Longer or shorter |
| R | Lets go of the loose end, cuts the rope you aim at, or unties whatever you aim at |
| V | Hemp rope, steel cable, climbing rope, light line |
| B | Makes the object you aim at loose, or fixes it in place |

Good to know:

- Objects you build are fixed in place. Press **B** on them if the rope should move them.
- Everything has a weight. A person drags a chair but not a car, a car drags a person, a helicopter lifts a crate, a quad bike or a Trollge.
- People who are tied up stay within the length of the rope and complain about it. Pulled faster than they can run, they are dragged along or dangle until they come to rest.
- A Trollge on a rope is a Trollge on a leash. It still bites whatever it can reach.
- Ropes between places, objects, vehicles and people are saved with the world.

## Controls

| | |
|---|---|
| W A S D, Space, Shift, Ctrl | Move, jump, sprint, crouch |
| Left / right mouse | Fire or place / aim or alternate action |
| R, V, F | Reload (rotate a part, cut a rope), melee (change finish or rope), flashlight |
| 1-9, mouse wheel | Weapons (seats when in a vehicle) |
| F5 | View: own eyes, from behind, from the front |
| Space twice | Sandbox worlds: fly |
| E | Use, talk, enter. Hold: repair, bandage |
| Tab, M, O | Director's tablet, map, morning report |
| Q | Spawn menu |
| G, T, C, X, B | Building: grid on/off, tilt, copy, take apart, loose or frozen |
| Z, H, J, K, L | Squad: follow, go there, next formation, charge, gather soldiers |
| Left Alt, N | Vehicle: next seat, everyone out |
| Space / Ctrl in aircraft | Climb / descend |
| Enter | Chat. People listen too: call somebody by name, or tell your driver where to go. |
| F1, F3, Esc | Controls, performance display, pause |

All keys can be changed in the settings.

## Graphics and speed

Everything solid is Nanite. Lighting is Lumen with virtual shadow maps. If the game is slow, lower *Quality* first; the highest Trollge population can be lowered when you create a world.

### Performance options

*Settings > Performance* holds options for slower computers and big offices. All of them are off at first. *Balanced* and *Fastest* set them all at once.

| | |
|---|---|
| Calm crowd | People you cannot see are computed 4 to 16 times a second instead of in every frame. They do the same work. It helps if the world runs on your computer. Anybody who fights, follows you, belongs to a squad or is hurt is always computed in full, and so is everybody with a weapon during an alarm. |
| Fewer distant people | People are drawn up to 65 m instead of 160 m, and only those within 10 m cast a shadow. |
| Simple light | Light no longer bounces off walls. Rooms get darker and flatter. |
| Softer shadows | Shadows with fewer details. |
| Clear air | No light shafts in the haze and no clouds. |
| Distant detail | *Less* and *Least* make shapes coarser with distance, thin out the grass and hide small things sooner. |

Measured on an RTX 5070 Ti Laptop at 1920 x 1080, *Epic*, DLSS Auto without Frame Generation, hosting a world with 311 people at the headquarters (frames per second):

| | Full picture | Balanced | Fastest |
|---|---|---|---|
| Inside the office | 52 | 82 | 129 |
| In front of the office | 79 | 83 | 141 |

People outside the picture are never drawn, with or without these options.

On an NVIDIA RTX card the settings also offer DLSS, Frame Generation and more. They come from NVIDIA's plugin for Unreal 5.9, which is still a **beta**. If the picture looks wrong or the game crashes, switch off Frame Generation first, then DLSS.

| | |
|---|---|
| NVIDIA DLSS | Draws fewer pixels and lets AI build the full picture from them. *Auto* picks the mode that suits your monitor. *DLAA* draws every pixel and uses AI only to smooth the edges. |
| Frame Generation | RTX 40 and 50 cards: AI adds frames between the drawn ones. *Auto* adds as many as your monitor can show. Movement gets smoother, but the controls still react at the speed of the drawn frames, so lower *Quality* if those drop below about 40 per second. It pauses in the menus. |
| Ray Reconstruction | AI cleans up the ray traced light. The difference is small here and it costs about a quarter of the speed, so it is off at first. |
| NVIDIA Reflex | Shortens the time between your hand and the picture. Always on together with Frame Generation. |

![The settings page](Docs/Screenshots/23_settings.jpg)

Measured on an RTX 5070 Ti Laptop at 2560 x 1440, *Epic*, in front of the office:

| | Drawn per second | Shown per second |
|---|---|---|
| Without DLSS | 57 | 57 |
| DLSS Auto, a cleaner picture | 58 | 58 |
| DLSS Auto and Frame Generation 2x | 45 | 91 |
| DLSS Auto and Frame Generation Auto (3x on a 119 Hz monitor) | 41 | 123 |
| DLSS Auto and Frame Generation 4x | 36 | 144 |
| Quality *High*: DLSS Auto | 69 | 69 |
| Quality *High*: DLSS Auto and Frame Generation Auto (2x) | 55 | 110 |

For fighting, *High* with Frame Generation on *Auto* is the better mix on such a computer: almost as smooth, and the controls answer faster.

The settings have an **FPS counter** for the corner of the screen; with Frame Generation it shows both numbers. **F3** shows more. Frame Generation needs *Hardware-accelerated GPU scheduling* (Windows settings > System > Display > Graphics); the settings page says so if it is off. Every other graphics card uses Unreal's own upscaler with the *Render resolution* slider.

## Building from source

You need Unreal Engine 5.9, Visual Studio 2022 with the C++ tools (MSVC 14.44) and [Git LFS](https://git-lfs.com), because the world map is stored there.

1. `git lfs install`, then clone this repository.
2. Copy Epic's template characters from your Unreal installation into the project: `powershell -ExecutionPolicy Bypass -File SourceArt\Scripts\Install-Mannequins.ps1`. Everybody in the game walks with their animations, but they may not be published here.
3. Optional: install NVIDIA's plugins, see [NVIDIA RTX](#nvidia-rtx). Without them the game builds without DLSS.
4. Open `TrollgeCivilization.uproject` and let Unreal compile it.

How to package and test it is described in `Docs/DEV_NOTES.md`.

## The project folder

| Folder | Content |
|---|---|
| `Source` | The game code in C++ |
| `Content` | Imported models, textures, materials, sounds, maps |
| `SourceArt/Blender` | Scripts that model every asset. `Library/*.blend` are ready to open in Blender. |
| `SourceArt/Scripts` | Terrain, textures, sounds and the Unreal import steps |
| `Docs/DEV_NOTES.md` | Rules and conventions for adding more |

Third-party material: Poly Haven textures and Blender's Human Base Meshes (both CC0, free for any use), plus the character animations from Unreal's own template. Everything else was made for this project.

### NVIDIA RTX™

DLSS, DLAA, Ray Reconstruction, Frame Generation and Reflex come from NVIDIA's plugins for Unreal Engine, © NVIDIA Corporation, used under the NVIDIA RTX SDKs License. What that means for this project:

- The plugins are not part of the repository and must not be published in one. On a new computer download the package for Unreal 5.9 from <https://developer.nvidia.com/rtx/dlss> and run `powershell -ExecutionPolicy Bypass -File Plugins\Install-NVIDIA.ps1 -Zip <the zip>`. Without them the game builds and runs, just without these settings.
- A finished game may contain them. It must then show the name NVIDIA RTX™ on the splash screen and in the credits (the build takes care of both).
- Before a commercial release NVIDIA must be told: <https://developer.nvidia.com/sw-notification>.
- The version used here (8.9.1) is a beta that NVIDIA made for a preview of Unreal 5.9 and does not recommend for released games. The official download contains it anyway since version 0.2.0. Replace it when the final one is out.
