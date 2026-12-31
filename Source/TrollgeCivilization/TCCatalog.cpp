#include "TCCatalog.h"
#include "TrollgeCivilization.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"

namespace TCCat
{
	template <typename T>
	static const T* FindIn(const TArray<T>& A, FName Id)
	{
		static TMap<FName, int32> Map;
		if (Map.Num() == 0)
		{
			for (int32 i = 0; i < A.Num(); ++i)
			{
				Map.Add(A[i].Id, i);
			}
		}
		const int32* I = Map.Find(Id);
		return I ? &A[*I] : nullptr;
	}

	// ------------------------------------------------------------------ weapons
	const TArray<FTCWeaponDef>& Weapons()
	{
		static TArray<FTCWeaponDef> A;
		if (A.Num())
		{
			return A;
		}
		using K = ETCWeaponKind;
		auto W = [&](const TCHAR* Id, const TCHAR* Name, const TCHAR* Desc, K Kind, float Dmg, float Rpm, int32 Mag, float Reload, float Spread, float Range) -> FTCWeaponDef&
		{
			FTCWeaponDef& D = A.AddDefaulted_GetRef();
			D.Id = Id; D.Name = Name; D.Desc = Desc; D.Kind = Kind; D.Damage = Dmg; D.Rpm = Rpm; D.Mag = Mag; D.Reload = Reload; D.Spread = Spread; D.Range = Range;
			return D;
		};
		{ auto& D = W(TEXT("Crowbar"), TEXT("Crowbar"), TEXT("Quiet, reliable, never runs dry."), K::Melee, 45, 95, 0, 0, 0, 2.6f); D.Sound = TEXT("Swing"); D.bAuto = true; }
		{ auto& D = W(TEXT("Pistol"), TEXT("M17 Pistol"), TEXT("Standard sidearm. Accurate and quick to draw."), K::Hitscan, 28, 380, 17, 1.35f, .55f, 120); D.bAuto = false; D.bPistolPose = true; D.Recoil = .9f; D.Sound = TEXT("Pistol"); D.Muzzle = .20f; D.AmmoCost = .4f; }
		{ auto& D = W(TEXT("SMG"), TEXT("MP7 Submachine Gun"), TEXT("High rate of fire for hallway fighting."), K::Hitscan, 17, 900, 40, 1.8f, 1.5f, 110); D.Recoil = .55f; D.Sound = TEXT("SMG"); D.Muzzle = .42f; D.AmmoCost = .8f; }
		{ auto& D = W(TEXT("Rifle"), TEXT("M4 Assault Rifle"), TEXT("The soldier's workhorse at any distance."), K::Hitscan, 27, 700, 30, 2.1f, .7f, 320); D.Recoil = .75f; D.Sound = TEXT("Rifle"); D.Muzzle = .62f; D.ZoomFov = 52; }
		{ auto& D = W(TEXT("Shotgun"), TEXT("M870 Shotgun"), TEXT("Nine pellets of immediate personal space."), K::Hitscan, 17, 78, 8, 2.9f, 3.8f, 55); D.Pellets = 9; D.bAuto = false; D.Recoil = 3.2f; D.Sound = TEXT("Shotgun"); D.Muzzle = .72f; }
		{ auto& D = W(TEXT("Sniper"), TEXT("M24 Marksman Rifle"), TEXT("Scoped bolt-action. Headshots end arguments."), K::Hitscan, 210, 46, 5, 2.8f, .04f, 1400); D.bAuto = false; D.Recoil = 4.f; D.ZoomFov = 14; D.Sound = TEXT("Sniper"); D.Tech = TEXT("wpn_marksman"); D.Muzzle = .95f; }
		{ auto& D = W(TEXT("LMG"), TEXT("M249 Machine Gun"), TEXT("Two hundred rounds of crowd control."), K::Hitscan, 25, 820, 200, 4.4f, 1.6f, 300); D.Recoil = .85f; D.Sound = TEXT("LMG"); D.Tech = TEXT("wpn_heavy"); D.Muzzle = .78f; D.AmmoCost = 5; }
		{ auto& D = W(TEXT("Minigun"), TEXT("M134 Minigun"), TEXT("Hold the trigger. Hold on."), K::Hitscan, 19, 2200, 500, 6.f, 2.4f, 260); D.Recoil = .35f; D.Sound = TEXT("Minigun"); D.Tech = TEXT("wpn_heavy"); D.Muzzle = .85f; D.AmmoCost = 12; }
		{ auto& D = W(TEXT("GrenadeLauncher"), TEXT("M32 Grenade Launcher"), TEXT("Six 40 mm answers to a horde."), K::Projectile, 150, 130, 6, 3.6f, .8f, 200); D.Splash = 5.5f; D.Speed = 62; D.bAuto = false; D.Recoil = 2.2f; D.Sound = TEXT("Launcher"); D.Tech = TEXT("wpn_explosive"); D.Muzzle = .55f; D.AmmoCost = 6; }
		{ auto& D = W(TEXT("RocketLauncher"), TEXT("RPG-9 Launcher"), TEXT("For tangled problems."), K::Projectile, 520, 40, 1, 3.f, .3f, 600); D.Splash = 7.5f; D.Speed = 95; D.bAuto = false; D.Recoil = 3.f; D.Sound = TEXT("Rocket"); D.Tech = TEXT("wpn_explosive"); D.Muzzle = .85f; D.AmmoCost = 8; }
		{ auto& D = W(TEXT("Flamethrower"), TEXT("X15 Flamethrower"), TEXT("Burned ink reforms far less often."), K::Flame, 9, 900, 200, 3.4f, 5.f, 16); D.Recoil = .1f; D.Sound = TEXT("Flame"); D.Tech = TEXT("wpn_flame"); D.Muzzle = .72f; D.AmmoCost = 5; }
		{ auto& D = W(TEXT("Railgun"), TEXT("Gauss Rail Rifle"), TEXT("Pierces every Trollge in a line."), K::Beam, 380, 52, 4, 2.6f, 0, 1600); D.bAuto = false; D.Recoil = 4.5f; D.ZoomFov = 24; D.Sound = TEXT("Railgun"); D.Tech = TEXT("wpn_rail"); D.Tracer = FLinearColor(.25f, .65f, 1.f); D.Muzzle = .95f; D.AmmoCost = 6; }
		{ auto& D = W(TEXT("Tesla"), TEXT("Tesla Projector"), TEXT("Lightning that chains through packed groups."), K::Beam, 34, 480, 60, 2.8f, 1.f, 38); D.Recoil = .3f; D.Sound = TEXT("Tesla"); D.Tech = TEXT("wpn_tesla"); D.Tracer = FLinearColor(.55f, .75f, 1.f); D.Muzzle = .7f; D.AmmoCost = 4; }
		{ auto& D = W(TEXT("Cryo"), TEXT("Cryo Sprayer"), TEXT("Freezes Trollge solid without triggering reformation."), K::Cryo, 3, 900, 220, 3.2f, 4.f, 18); D.Recoil = .1f; D.Sound = TEXT("Cryo"); D.Tech = TEXT("wpn_cryo"); D.Tracer = FLinearColor(.5f, .9f, 1.f); D.Muzzle = .7f; D.AmmoCost = 4; }
		{ auto& D = W(TEXT("Plasma"), TEXT("Obliterator"), TEXT("Superweapon in rifle form. Leaves nothing to reform."), K::Projectile, 260, 210, 20, 3.4f, .4f, 700); D.Splash = 3.f; D.Speed = 140; D.Recoil = 1.4f; D.Sound = TEXT("Plasma"); D.Tech = TEXT("wpn_plasma"); D.Tracer = FLinearColor(.6f, .2f, 1.f); D.Muzzle = .8f; D.AmmoCost = 10; }
		{ auto& D = W(TEXT("Frag"), TEXT("Frag Grenades"), TEXT("Cook, throw, take cover."), K::Throw, 190, 70, 1, .9f, 0, 45); D.Splash = 6.5f; D.Speed = 21; D.bAuto = false; D.Sound = TEXT("Throw"); D.bPistolPose = true; D.AmmoCost = 2; D.Muzzle = .1f; }
		{ auto& D = W(TEXT("Containment"), TEXT("Containment Net Gun"), TEXT("Catches docile and reformed Trollge alive, hostile ones only when they are frozen or nearly dead. The net finds what is close to the crosshair. Needs a free containment cell."), K::Capture, 0, 60, 3, 2.f, .1f, 60); D.bAuto = false; D.Speed = 75; D.Sound = TEXT("Net"); D.Tech = TEXT("bio_containment"); D.Tracer = FLinearColor(.3f, 1.f, .8f); D.Muzzle = .6f; D.AmmoCost = 2; }
		{ auto& D = W(TEXT("Scanner"), TEXT("Field Scanner"), TEXT("Observe a Trollge to earn research data. The rarer the phase, the better."), K::Scanner, 0, 120, 0, 0, 0, 70); D.bPistolPose = true; D.Sound = TEXT("Scan"); D.Tracer = FLinearColor(.2f, 1.f, .9f); D.Muzzle = .15f; }
		{ auto& D = W(TEXT("Medkit"), TEXT("Trauma Kit"), TEXT("Left click treats someone else, right click treats yourself. Uses medicine."), K::Medkit, 45, 60, 0, 0, 0, 3.f); D.bPistolPose = true; D.bAuto = false; D.Sound = TEXT("Heal"); }
		{ auto& D = W(TEXT("Designator"), TEXT("Command Designator"), TEXT("Point to order your squad. Alt-fire calls in researched superweapons."), K::Designator, 0, 120, 0, 0, 0, 2500); D.bPistolPose = true; D.bAuto = false; D.ZoomFov = 28; D.Sound = TEXT("Beep"); D.Tracer = FLinearColor(1.f, .2f, .1f); D.Muzzle = .2f; }
		{ auto& D = W(TEXT("Manipulator"), TEXT("Manipulation Gun"), TEXT("Spawn, grab, rotate and place anything. On the grid or completely free."), K::Manipulator, 0, 240, 0, 0, 0, 60); D.Sound = TEXT("Beep"); D.Tracer = FLinearColor(.15f, .75f, 1.f); D.Muzzle = .55f; }
		{ auto& D = W(TEXT("RopeGun"), TEXT("Rope Gun"), TEXT("Shoot one end, then the other: ground, walls, objects, vehicles, people, Trollge. The rope holds them together."), K::Rope, 0, 190, 0, 0, 0, 90); D.bAuto = false; D.Sound = TEXT("RopeShot"); D.Tracer = FLinearColor(1.f, .7f, .3f); D.Muzzle = .42f; }
		{ auto& D = W(TEXT("Extinguisher"), TEXT("Fire Extinguisher"), TEXT("Aim at the heart of the fire and hold the trigger."), K::Foam, 0, 600, 100, 0, 1.f, 6); D.Sound = TEXT("Cryo"); D.Tracer = FLinearColor(.9f, .95f, 1.f); D.Muzzle = .66f; D.Recoil = .08f; D.bBorrowed = true; }
		{ auto& D = W(TEXT("Wrench"), TEXT("Pipe Wrench"), TEXT("Burst pipes and burnt fuses. Hold the use key in front of them."), K::Melee, 40, 95, 0, 0, 0, 2.4f); D.Sound = TEXT("Swing"); D.bBorrowed = true; }
		return A;
	}
	const FTCWeaponDef* Weapon(FName Id) { return FindIn(Weapons(), Id); }

	// ------------------------------------------------------------------ vehicles
	const TArray<FTCVehicleDef>& Vehicles()
	{
		static TArray<FTCVehicleDef> A;
		if (A.Num())
		{
			return A;
		}
		using K = ETCVehicleKind;
		auto V = [&](const TCHAR* Id, const TCHAR* Name, const TCHAR* Desc, K Kind, float Mass, float Hp, float Speed, float Accel, float Turn, int32 Seats, float Money, float Mat, FName Tech = NAME_None) -> FTCVehicleDef&
		{
			FTCVehicleDef& D = A.AddDefaulted_GetRef();
			D.Id = Id; D.Name = Name; D.Desc = Desc; D.Kind = Kind; D.Mass = Mass; D.Hp = Hp; D.MaxSpeed = Speed; D.Accel = Accel; D.Turn = Turn; D.Seats = Seats; D.Money = Money; D.Materials = Mat; D.Tech = Tech;
			return D;
		};
		{ auto& D = V(TEXT("Quad"), TEXT("Quad Bike"), TEXT("Fast two-seat scout for rough hills."), K::Wheeled, 420, 220, 24, 9, 95, 2, 350, 40); D.Wheels = {{.68, .46}, {-.62, .46}}; D.WheelRadius = .31f; D.RideHeight = .34f; D.Box = FVector(1.9, 1.0, .6); D.BoxZ = .72f; D.CamDist = 5.5f; D.CamHeight = 1.9f; D.DriverEye = FVector(-.36, 0, 1.36); D.Engine = TEXT("EngineSmall"); }
		{ auto& D = V(TEXT("Pickup"), TEXT("Pickup Truck"), TEXT("Civilian workhorse with a cargo bed."), K::Wheeled, 2100, 520, 32, 7.5f, 70, 5, 900, 90); D.Wheels = {{1.65, .82}, {-1.65, .82}}; D.WheelRadius = .42f; D.RideHeight = .46f; D.Box = FVector(5.3, 1.95, 1.0); D.BoxZ = 1.0f; D.CamDist = 8.5f; D.DriverEye = FVector(.45, .42, 1.52); }
		{ auto& D = V(TEXT("Humvee"), TEXT("Humvee"), TEXT("Armored 4x4 with a roof-mounted .50 cal."), K::Wheeled, 3600, 1300, 29, 7, 66, 6, 2200, 180); D.Wheels = {{1.65, .92}, {-1.70, .92}}; D.WheelRadius = .49f; D.RideHeight = .58f; D.Box = FVector(4.8, 2.2, 1.25); D.BoxZ = 1.22f; D.DriverEye = FVector(.25, .52, 1.62); D.Guns = {{TEXT("MG"), FVector(-.35, 0, 2.02), 1, 42, 560}}; }
		{ auto& D = V(TEXT("Ambulance"), TEXT("Ambulance"), TEXT("Heals everyone riding in the back."), K::Wheeled, 3800, 850, 29, 6.2f, 60, 8, 1600, 140); D.Wheels = {{1.95, .90}, {-1.75, .90}}; D.WheelRadius = .43f; D.RideHeight = .5f; D.Box = FVector(6.0, 2.15, 2.0); D.BoxZ = 1.55f; D.CamDist = 10; D.CamHeight = 3.6f; D.DriverEye = FVector(1.15, .5, 1.75); }
		{ auto& D = V(TEXT("Bus"), TEXT("Armored Bus"), TEXT("Moves twenty-four people behind welded plates and a plow."), K::Wheeled, 11000, 2200, 25, 4.2f, 42, 24, 2600, 240); D.Wheels = {{3.35, 1.05}, {-2.55, 1.05}}; D.WheelRadius = .52f; D.RideHeight = .6f; D.Box = FVector(10.4, 2.5, 2.4); D.BoxZ = 1.85f; D.CamDist = 14.5f; D.CamHeight = 4.6f; D.DriverEye = FVector(4.1, .72, 2.15); D.Engine = TEXT("EngineHeavy"); }
		{ auto& D = V(TEXT("Truck"), TEXT("Supply Truck"), TEXT("6x6 hauler. The backbone of every supply transport."), K::Wheeled, 9000, 1500, 24, 4.6f, 44, 14, 1900, 170); D.Wheels = {{2.65, 1.02}, {-1.35, 1.02}, {-2.65, 1.02}}; D.WheelRadius = .56f; D.RideHeight = .72f; D.Box = FVector(7.6, 2.45, 2.1); D.BoxZ = 1.9f; D.CamDist = 12; D.CamHeight = 4; D.DriverEye = FVector(1.75, .6, 2.35); D.Engine = TEXT("EngineHeavy"); }
		{ auto& D = V(TEXT("APC"), TEXT("Stryker APC"), TEXT("Eight wheels, thick armor and an autocannon."), K::Wheeled, 16500, 3600, 26, 4.6f, 44, 12, 6500, 420, TEXT("eng_armor")); D.Wheels = {{2.25, 1.10}, {.95, 1.10}, {-.55, 1.10}, {-1.85, 1.10}}; D.WheelRadius = .56f; D.RideHeight = .7f; D.Box = FVector(6.9, 2.7, 1.5); D.BoxZ = 1.5f; D.CamDist = 12; D.CamHeight = 3.8f; D.DriverEye = FVector(2.2, .6, 2.2); D.Guns = {{TEXT("Autocannon"), FVector(-.35, 0, 2.28), 1, 70, 240, 1.6f}}; D.Engine = TEXT("EngineHeavy"); }
		{ auto& D = V(TEXT("Tank"), TEXT("Abrams Tank"), TEXT("120 mm cannon, coaxial gun, unstoppable tracks."), K::Tracked, 48000, 9000, 18, 5, 48, 4, 14000, 800, TEXT("eng_armor")); D.Wheels = {{2.75, 1.42}, {1.65, 1.42}, {.55, 1.42}, {-.55, 1.42}, {-1.65, 1.42}, {-2.75, 1.42}}; D.WheelRadius = .38f; D.RideHeight = .52f; D.Box = FVector(7.6, 3.5, 1.15); D.BoxZ = 1.05f; D.CamDist = 13; D.CamHeight = 4.4f; D.DriverEye = FVector(-.2, .55, 2.75); D.Guns = {{TEXT("Cannon"), FVector(.05, 0, 1.62), 0, 900, 11, 7.f}, {TEXT("MG"), FVector(.05, 0, 1.62), 0, 34, 650}}; D.Engine = TEXT("EngineTank"); }
		{ auto& D = V(TEXT("Heli"), TEXT("Transport Helicopter"), TEXT("Twelve seats and two door guns. The fastest way to another office."), K::Heli, 7200, 1800, 72, 13, 62, 12, 9000, 420, TEXT("eng_aviation")); D.Box = FVector(9.5, 2.5, 2.4); D.BoxZ = 1.65f; D.CamDist = 17; D.CamHeight = 5; D.DriverEye = FVector(3.35, .5, 1.95); D.Rotor = FVector(.25, 0, 3.62); D.TailRotor = FVector(-8.35, -.32, 3.75); D.Guns = {{TEXT("MG"), FVector(1.7, 1.25, 1.55), 1, 32, 900, 0, false}, {TEXT("MG"), FVector(1.7, -1.25, 1.55), 2, 32, 900, 0, false}}; D.Engine = TEXT("EngineHeli"); }
		{ auto& D = V(TEXT("Gunship"), TEXT("Attack Helicopter"), TEXT("Chin cannon and rocket pods. Built for hordes."), K::Heli, 6500, 1600, 78, 15, 78, 2, 16000, 620, TEXT("eng_gunship")); D.Box = FVector(9.0, 1.7, 2.0); D.BoxZ = 1.75f; D.CamDist = 15; D.CamHeight = 4.4f; D.DriverEye = FVector(1.9, 0, 2.5); D.Rotor = FVector(-.1, 0, 3.78); D.TailRotor = FVector(-7.8, -.32, 3.25); D.Guns = {{TEXT("Autocannon"), FVector(3.4, 0, .72), 0, 48, 620, 1.2f}, {TEXT("Rockets"), FVector(.7, 1.75, 1.35), 0, 220, 200, 5.f, false}}; D.Engine = TEXT("EngineHeli"); }
		{ auto& D = V(TEXT("Hovership"), TEXT("Hovership 'Leviathan'"), TEXT("Anti-grav dropship. Stores thirty soldiers, deploys them anywhere, shreds what is below."), K::Hover, 30000, 7500, 58, 10, 42, 32, 42000, 1600, TEXT("eng_hover")); D.Box = FVector(17, 8.5, 3.6); D.BoxZ = 3.0f; D.CamDist = 28; D.CamHeight = 8; D.DriverEye = FVector(7.4, 0, 3.9); D.Guns = {{TEXT("Autocannon"), FVector(6.6, 0, 1.0), 1, 80, 420, 2.2f}, {TEXT("Minigun"), FVector(-1.5, 4.3, 2.3), 2, 26, 1500, 0, false}, {TEXT("Minigun"), FVector(-1.5, -4.3, 2.3), 3, 26, 1500, 0, false}}; D.Engine = TEXT("EngineHover"); }
		{ auto& D = V(TEXT("Drone"), TEXT("Recon Drone"), TEXT("Remote scout. Reveals every Trollge near it on the map."), K::Drone, 40, 120, 34, 16, 130, 1, 700, 60, TEXT("eng_drones")); D.Box = FVector(1.1, 1.1, .3); D.BoxZ = .25f; D.CamDist = 3.6f; D.CamHeight = 1.0f; D.DriverEye = FVector(.35, 0, .15); D.Engine = TEXT("EngineDrone"); }
		// what fits in and on them; the bed of the truck and the pickup shows it
		auto Hold = [&](const TCHAR* Id, float Cargo, TArray<FVector4f> Crates = {}) { if (FTCVehicleDef* D = A.FindByPredicate([Id](const FTCVehicleDef& Q) { return Q.Id == Id; })) { D->Cargo = Cargo; D->Crates = MoveTemp(Crates); } };
		Hold(TEXT("Quad"), 40, {FVector4f(-.70f, 0.f, .93f, .38f)});
		Hold(TEXT("Pickup"), 200, {FVector4f(-1.42f, .34f, .75f, .46f), FVector4f(-1.42f, -.34f, .75f, .46f), FVector4f(-1.42f, .02f, 1.21f, .44f), FVector4f(-2.24f, .30f, 1.08f, .40f), FVector4f(-2.24f, -.26f, 1.08f, .40f)});
		Hold(TEXT("Humvee"), 120, {FVector4f(-1.84f, .40f, 1.29f, .46f), FVector4f(-1.84f, -.40f, 1.29f, .46f)});
		Hold(TEXT("Ambulance"), 160);
		Hold(TEXT("Bus"), 400);
		Hold(TEXT("Truck"), 600, {FVector4f(-3.34f, 0.f, 1.21f, .74f), FVector4f(-2.62f, .31f, 1.21f, .60f), FVector4f(-2.62f, -.31f, 1.21f, .60f), FVector4f(-3.34f, .02f, 1.95f, .62f), FVector4f(-2.62f, 0.f, 1.81f, .60f), FVector4f(-1.90f, -.08f, 1.71f, .58f), FVector4f(-.80f, .12f, 1.81f, .56f), FVector4f(.28f, 0.f, 1.91f, .60f)});
		Hold(TEXT("APC"), 250);
		Hold(TEXT("Heli"), 500);
		Hold(TEXT("Hovership"), 3000);
		return A;
	}
	const FTCVehicleDef* Vehicle(FName Id) { return FindIn(Vehicles(), Id); }

	// ------------------------------------------------------------------ buildable objects
	const TArray<FTCObjectDef>& Objects()
	{
		static TArray<FTCObjectDef> A;
		if (A.Num())
		{
			return A;
		}
		using F = ETCFunc;
		auto Part = [&](const TCHAR* Id, const TCHAR* Name, float Mat, float Hp, float Snap)
		{
			FTCObjectDef& D = A.AddDefaulted_GetRef();
			D.Id = Id; D.Name = Name; D.Desc = TEXT("Basic part. Any finish, any angle."); D.Category = TEXT("Parts"); D.Mesh = FString::Printf(TEXT("Parts/SM_Part_%s"), Id + 2); D.Materials = Mat; D.Hp = Hp; D.bPart = true; D.Snap = Snap;
		};
		Part(TEXT("P_Cube"), TEXT("Cube 1m"), 2, 300, 50); Part(TEXT("P_CubeBig"), TEXT("Block 2m"), 8, 900, 100); Part(TEXT("P_Slab"), TEXT("Slab 4x4"), 8, 700, 100); Part(TEXT("P_SlabHalf"), TEXT("Slab 2x2"), 3, 400, 100);
		Part(TEXT("P_Wall"), TEXT("Wall 4x3"), 7, 650, 50); Part(TEXT("P_WallHalf"), TEXT("Low Wall"), 4, 420, 50); Part(TEXT("P_WallWindow"), TEXT("Window Wall"), 6, 500, 50); Part(TEXT("P_WallDoor"), TEXT("Door Wall"), 6, 500, 50);
		Part(TEXT("P_Pillar"), TEXT("Pillar"), 3, 500, 50); Part(TEXT("P_Beam"), TEXT("Beam 4m"), 3, 400, 50); Part(TEXT("P_Ramp"), TEXT("Ramp"), 6, 600, 100); Part(TEXT("P_Stairs"), TEXT("Stairs"), 6, 600, 100); Part(TEXT("P_Wedge"), TEXT("Wedge"), 2, 260, 50);
		Part(TEXT("P_Cylinder"), TEXT("Cylinder"), 2, 280, 50); Part(TEXT("P_Sphere"), TEXT("Sphere"), 2, 260, 50); Part(TEXT("P_Cone"), TEXT("Cone"), 2, 240, 50); Part(TEXT("P_Pipe"), TEXT("Pipe 4m"), 3, 320, 50); Part(TEXT("P_Arch"), TEXT("Arch"), 6, 520, 50);
		Part(TEXT("P_Railing"), TEXT("Railing"), 2, 160, 50); Part(TEXT("P_Panel"), TEXT("Panel 2x2"), 2, 220, 50); Part(TEXT("P_Ladder"), TEXT("Truss Tower"), 4, 420, 50); Part(TEXT("P_Plank"), TEXT("Plank"), 1, 120, 25);

		auto O = [&](const TCHAR* Id, const TCHAR* Name, const TCHAR* Desc, const TCHAR* Cat, float Mat, float Money, float Pow, float Hp, F Func = F::None, float P1 = 0, float P2 = 0, FName Tech = NAME_None) -> FTCObjectDef&
		{
			FTCObjectDef& D = A.AddDefaulted_GetRef();
			D.Id = Id; D.Name = Name; D.Desc = Desc; D.Category = Cat; D.Mesh = FString::Printf(TEXT("Objects/SM_Obj_%s"), Id); D.Materials = Mat; D.Money = Money; D.Power = Pow; D.Hp = Hp; D.Func = Func; D.Param = P1; D.Param2 = P2; D.Tech = Tech;
			return D;
		};
		const TCHAR* Pw = TEXT("Power");
		O(TEXT("Generator"), TEXT("Diesel Generator"), TEXT("Steady power. Loud enough to be noticed."), Pw, 40, 250, 30, 400, F::Generator, 30);
		O(TEXT("SolarPanel"), TEXT("Solar Array"), TEXT("Free power while the sun is up."), Pw, 25, 180, 12, 160, F::Solar, 12);
		O(TEXT("WindTurbine"), TEXT("Wind Turbine"), TEXT("Works day and night, best in storms."), Pw, 45, 260, 16, 300, F::Wind, 16, 0, TEXT("eng_wind"));
		O(TEXT("Battery"), TEXT("Battery Bank"), TEXT("Stores surplus power for the night."), Pw, 35, 300, 0, 260, F::Battery, 250);
		O(TEXT("Reactor"), TEXT("Micro Reactor"), TEXT("Enough electricity for superweapons."), Pw, 260, 4500, 220, 900, F::Reactor, 220, 0, TEXT("eng_reactor"));
		const TCHAR* Fd = TEXT("Food & Water");
		O(TEXT("WaterTank"), TEXT("Water Tower"), TEXT("Raises water storage by 400."), Fd, 35, 120, 0, 350, F::Tank, 400);
		O(TEXT("RainCollector"), TEXT("Rain Collector"), TEXT("Slow trickle, much faster in rain."), Fd, 15, 40, 0, 160, F::RainCollector, 3.2f);
		O(TEXT("Purifier"), TEXT("Water Purifier"), TEXT("Turns groundwater into drinking water."), Fd, 40, 300, -6, 260, F::Purifier, 11);
		O(TEXT("Greenhouse"), TEXT("Greenhouse"), TEXT("Grows food all year. Farmers double its yield."), Fd, 55, 260, -3, 260, F::Greenhouse, 7.5f);
		O(TEXT("FarmPlot"), TEXT("Farm Plot"), TEXT("Open-air crops. Cheap food in daylight."), Fd, 10, 30, 0, 90, F::FarmPlot, 2.6f);
		O(TEXT("Coop"), TEXT("Chicken Coop"), TEXT("Eggs, meat and a little morale."), Fd, 22, 90, 0, 140, F::Coop, 2.2f);
		O(TEXT("Stove"), TEXT("Field Kitchen"), TEXT("Cooked meals: less waste, happier people."), Fd, 20, 120, -2, 200, F::Kitchen, 1);
		const TCHAR* Df = TEXT("Defense");
		auto Tur = [&](const TCHAR* Id, const TCHAR* Name, const TCHAR* Desc, float Mat, float Money, float Pow, float Hp, float Dmg, float Rpm, float RangeM, float Splash, FName Snd, FName Tech, F Fn = F::Turret)
		{
			FTCObjectDef& D = O(Id, Name, Desc, Df, Mat, Money, Pow, Hp, Fn, Dmg, 0, Tech);
			D.Rpm = Rpm; D.Range = RangeM; D.Splash = Splash; D.Sound = Snd;
		};
		Tur(TEXT("TurretMG"), TEXT("Sentry Gun"), TEXT("AI-controlled machine gun. Never sleeps."), 45, 400, -2, 420, 20, 480, 95, 0, TEXT("Rifle"), NAME_None);
		Tur(TEXT("TurretMinigun"), TEXT("Minigun Sentry"), TEXT("Four times the bullets, four times the noise."), 90, 1100, -5, 600, 17, 1500, 90, 0, TEXT("Minigun"), TEXT("def_minigun"));
		Tur(TEXT("TurretCannon"), TEXT("Autocannon"), TEXT("Explosive 30 mm shells that stagger Tangled ones."), 120, 1500, -5, 800, 85, 120, 150, 2.4f, TEXT("Cannon"), TEXT("def_cannon"));
		Tur(TEXT("TurretMissile"), TEXT("Missile Battery"), TEXT("Homing missiles for packed groups far away."), 150, 2400, -8, 650, 320, 22, 320, 6.5f, TEXT("Rocket"), TEXT("def_missile"));
		Tur(TEXT("TurretFlame"), TEXT("Flame Turret"), TEXT("Short range, nothing walks through it."), 70, 800, -3, 550, 14, 600, 17, 0, TEXT("Flame"), TEXT("wpn_flame"), F::FlameTurret);
		Tur(TEXT("TurretTesla"), TEXT("Tesla Tower"), TEXT("Arcs through up to eight targets."), 160, 2600, -16, 700, 65, 70, 42, 0, TEXT("Tesla"), TEXT("def_tesla"), F::Tesla);
		Tur(TEXT("TurretLaser"), TEXT("Laser Defense Turret"), TEXT("Perfect accuracy, burns what it touches."), 190, 3600, -20, 620, 60, 360, 190, 0, TEXT("Laser"), TEXT("def_laser"));
		Tur(TEXT("TurretRail"), TEXT("Rail Battery"), TEXT("One shot, one Tangled."), 320, 7500, -40, 1200, 1400, 14, 650, 1.5f, TEXT("Railgun"), TEXT("def_rail"));
		O(TEXT("Sonic"), TEXT("Sonic Emitter"), TEXT("Slows everything hostile around it to a crawl."), Df, 110, 1300, -10, 420, F::Sonic, 38, .45f, TEXT("def_sonic"));
		O(TEXT("Shield"), TEXT("Barrier Projector"), TEXT("Absorbs damage dealt to nearby structures and people."), Df, 260, 5200, -35, 700, F::Shield, 28, 0, TEXT("def_shield"));
		O(TEXT("Repeller"), TEXT("Calming Beacon"), TEXT("Docile Trollge near it stay docile and drift away."), Df, 90, 900, -6, 320, F::Repeller, 120, 0, TEXT("bio_pheromone"));
		O(TEXT("Searchlight"), TEXT("Searchlight"), TEXT("Sweeps the dark. Turrets see further in its beam."), Df, 14, 60, -1.5f, 140, F::Searchlight, 90);
		O(TEXT("Siren"), TEXT("Alarm Siren"), TEXT("Warns the office earlier and sends civilians to safety."), Df, 12, 60, -.5f, 120, F::Siren, 1);
		O(TEXT("Watchtower"), TEXT("Watchtower"), TEXT("Guards posted here spot raids far out."), Df, 45, 100, 0, 700, F::Watchtower, 1);
		O(TEXT("Sandbags"), TEXT("Sandbag Wall"), TEXT("Cheap cover."), Df, 6, 0, 0, 500); O(TEXT("Barricade"), TEXT("Steel Barricade"), TEXT("Blocks a doorway or a street."), Df, 14, 0, 0, 900);
		O(TEXT("Barrier"), TEXT("Concrete Barrier"), TEXT("Stops almost everything once."), Df, 12, 0, 0, 1400); O(TEXT("BarbedWire"), TEXT("Razor Wire"), TEXT("Slows and cuts what walks through."), Df, 6, 0, 0, 180, F::Barbed, 9);
		O(TEXT("Fence"), TEXT("Chain-link Fence"), TEXT("Keeps docile wanderers off your crops."), Df, 4, 0, 0, 240, F::Fence); O(TEXT("FenceWood"), TEXT("Farm Fence"), TEXT("Post and rail fence for fields and animals."), Df, 3, 0, 0, 150, F::Fence); O(TEXT("Gate"), TEXT("Security Gate"), TEXT("Opens for people, not for them."), Df, 16, 60, -.5f, 800, F::Fence);
		O(TEXT("Mine"), TEXT("Proximity Mine"), TEXT("One use, one very loud bang."), Df, 5, 20, 0, 20, F::Mine, 380, 6.f, TEXT("def_mines"));
		const TCHAR* Sc = TEXT("Science & Comms");
		O(TEXT("RadioTower"), TEXT("Radio Tower"), TEXT("Contact other offices: trade, aid, joint missions."), Sc, 80, 500, -4, 600, F::RadioTower, 400000);
		O(TEXT("SatDish"), TEXT("Satellite Dish"), TEXT("Speeds up research and extends radio range."), Sc, 40, 350, -3, 220, F::SatDish, .06f); O(TEXT("Radar"), TEXT("Radar Dome"), TEXT("Tracks Trollge herds on the map within 2.5 km."), Sc, 110, 1500, -12, 420, F::Radar, 250000, 0, TEXT("def_radar"));
		O(TEXT("Computer"), TEXT("Computer Station"), TEXT("A workplace for one more researcher."), Sc, 18, 160, -1.5f, 120, F::Computer, 1); O(TEXT("LabBench"), TEXT("Lab Bench"), TEXT("Analyses samples twice as fast."), Sc, 35, 380, -3, 160, F::Lab, 1.6f);
		O(TEXT("ServerRack"), TEXT("Server Rack"), TEXT("Raw computing power for research."), Sc, 40, 520, -5, 180, F::Computer, 1.8f); O(TEXT("Cell"), TEXT("Containment Cell"), TEXT("Holds a captured Trollge for study. Watch the power."), Sc, 90, 900, -8, 900, F::Cell, 1, 0, TEXT("bio_containment"));
		const TCHAR* Lv = TEXT("Living");
		O(TEXT("Bed"), TEXT("Bunk Bed"), TEXT("Two more people can live here."), Lv, 10, 30, 0, 120, F::Bed, 2); O(TEXT("Tent"), TEXT("Survivor Tent"), TEXT("Shelter for four on the roof."), Lv, 14, 20, 0, 90, F::Bed, 4); O(TEXT("MedStation"), TEXT("Medical Station"), TEXT("Heals people who stand close. Uses medicine."), Lv, 30, 260, -2, 200, F::MedStation, 6);
		O(TEXT("Couch"), TEXT("Couch"), TEXT("Comfort."), Lv, 8, 40, 0, 120, F::Comfort, .6f); O(TEXT("TV"), TEXT("Television"), TEXT("Old recordings. Calms people down."), Lv, 10, 120, -.6f, 80, F::Comfort, 1.4f); O(TEXT("Arcade"), TEXT("Arcade Cabinet"), TEXT("Ten more minutes of the old world."), Lv, 16, 220, -.8f, 120, F::Comfort, 2.f);
		O(TEXT("Vending"), TEXT("Vending Machine"), TEXT("Snacks for money."), Lv, 18, 160, -.8f, 200, F::Comfort, .8f); O(TEXT("Table"), TEXT("Picnic Table"), TEXT("A place to eat outside."), Lv, 6, 0, 0, 140, F::Comfort, .4f); O(TEXT("Bench"), TEXT("Bench"), TEXT("Sit. Breathe."), Lv, 4, 0, 0, 120, F::Comfort, .3f);
		O(TEXT("Plant"), TEXT("Potted Tree"), TEXT("Something green."), Lv, 3, 15, 0, 60, F::Comfort, .4f); O(TEXT("Campfire"), TEXT("Fire Barrel"), TEXT("Warm light and company."), Lv, 4, 0, 0, 120, F::Campfire, .8f); O(TEXT("Speaker"), TEXT("Jukebox"), TEXT("Plays music across the roof."), Lv, 14, 140, -.6f, 100, F::Speaker, 1.8f);
		O(TEXT("Statue"), TEXT("Memorial"), TEXT("For those who did not make it."), Lv, 40, 200, 0, 900, F::Comfort, 3.f); O(TEXT("Flag"), TEXT("Flag of Humanity"), TEXT("Still here."), Lv, 5, 10, 0, 120, F::Comfort, .5f);
		const TCHAR* Ut = TEXT("Utility");
		O(TEXT("LampPost"), TEXT("Lamp Post"), TEXT("Warm outdoor light."), Ut, 6, 10, -.4f, 120, F::Light, 14); O(TEXT("Floodlight"), TEXT("Floodlight"), TEXT("Turns night into noon."), Ut, 10, 40, -1.2f, 120, F::Light, 34); O(TEXT("NeonSign"), TEXT("Neon Sign"), TEXT("OPEN, technically."), Ut, 6, 40, -.3f, 60, F::Light, 6);
		O(TEXT("Crate"), TEXT("Supply Crate"), TEXT("Raises storage of everything by 60."), Ut, 6, 0, 0, 200, F::Storage, 60); O(TEXT("Container"), TEXT("Shipping Container"), TEXT("Raises storage of everything by 400."), Ut, 45, 120, 0, 1600, F::Storage, 400); O(TEXT("Barrel"), TEXT("Barrel"), TEXT("Classic."), Ut, 3, 0, 0, 100);
		O(TEXT("AmmoCrate"), TEXT("Ammo Station"), TEXT("Refills your weapons on use."), Ut, 14, 80, 0, 240, F::Ammo, 1); O(TEXT("WeaponRack"), TEXT("Weapon Rack"), TEXT("Change your loadout here."), Ut, 16, 90, 0, 240, F::WeaponRack); O(TEXT("Workbench"), TEXT("Workshop Bench"), TEXT("Engineers turn scrap into ammo and materials."), Ut, 24, 160, -2, 240, F::Workshop, 4);
		O(TEXT("Helipad"), TEXT("Helipad"), TEXT("Aircraft spawn, land and repair here."), Ut, 60, 150, -1, 2000, F::Helipad, 1); O(TEXT("VehiclePad"), TEXT("Vehicle Bay"), TEXT("Ground vehicles spawn and repair here."), Ut, 50, 150, -1, 2000, F::VehiclePad, 1);
		const TCHAR* Sw = TEXT("Superweapons");
		O(TEXT("Artillery"), TEXT("Artillery Battery"), TEXT("Designate a target up to 4 km away for a six-shell barrage."), Sw, 420, 6000, -10, 1500, F::Superweapon, 1, 60, TEXT("sw_artillery"));
		O(TEXT("OrbitalUplink"), TEXT("Orbital Lance Uplink"), TEXT("Steers a leftover satellite. Burns a line across the world."), Sw, 700, 16000, -60, 1200, F::Superweapon, 2, 240, TEXT("sw_orbital"));
		O(TEXT("MissileSilo"), TEXT("Tactical Missile Silo"), TEXT("Clears an entire valley. Use wisely."), Sw, 1100, 30000, -30, 3000, F::Superweapon, 3, 600, TEXT("sw_nuke"));
		O(TEXT("Singularity"), TEXT("Singularity Projector"), TEXT("Opens a black hole that swallows ink. No reformation."), Sw, 1600, 60000, -150, 2500, F::Superweapon, 4, 900, TEXT("sw_singularity"));
		// ---- furniture, plants and office modules: the models of the office itself, for your own rooms and roof gardens
		auto Dec = [&](const TCHAR* Id, const TCHAR* Name, const TCHAR* Desc, const TCHAR* Cat, const FString& Mesh, float Mat, float Money, float Hp, F Fn = F::None, float Param = 0.f, float Power = 0.f) -> FTCObjectDef&
		{
			FTCObjectDef& D = A.AddDefaulted_GetRef();
			D.Id = Id; D.Name = Name; D.Desc = Desc; D.Category = Cat; D.Mesh = Mesh; D.Materials = Mat; D.Money = Money; D.Hp = Hp; D.Func = Fn; D.Param = Param; D.Power = Power;
			return D;
		};
		const TCHAR* Fu = TEXT("Furniture");
		Dec(TEXT("Fur_Chair"), TEXT("Plastic Chair"), TEXT("Four legs, no opinions."), Fu, TEXT("Furniture/SM_Fur_Chair"), 2, 0, 60, F::Comfort, 0.1f, 0.f);
		Dec(TEXT("Fur_OfficeChair"), TEXT("Office Chair"), TEXT("Rolls away when you need it most."), Fu, TEXT("Furniture/SM_Fur_OfficeChair"), 3, 10, 70, F::Comfort, 0.2f, 0.f);
		Dec(TEXT("Fur_Armchair"), TEXT("Armchair"), TEXT("For the person who earned it today."), Fu, TEXT("Furniture/SM_Fur_Armchair"), 6, 25, 110, F::Comfort, 0.7f, 0.f);
		Dec(TEXT("Fur_Couchbed"), TEXT("Sofa Bed"), TEXT("One more person can live here."), Fu, TEXT("Furniture/SM_Fur_Couchbed"), 8, 35, 110, F::Bed, 1.f, 0.f);
		Dec(TEXT("Fur_HospitalBed"), TEXT("Hospital Bed"), TEXT("Sleep under observation."), Fu, TEXT("Furniture/SM_Fur_HospitalBed"), 12, 60, 140, F::Bed, 1.f, 0.f);
		Dec(TEXT("Duty_Desk"), TEXT("Director's Desk"), TEXT("Sit down behind it and do the paperwork."), Fu, TEXT("Duty/SM_Duty_Desk"), 24, 240, 240, F::Comfort, 0.6f, 0.f);
		Dec(TEXT("Duty_Chair"), TEXT("Director's Chair"), TEXT("Turns slowly, for effect."), Fu, TEXT("Duty/SM_Duty_Chair"), 8, 90, 110, F::Comfort, 0.6f, 0.f);
		Dec(TEXT("Duty_Shelf"), TEXT("Trophy Shelf"), TEXT("In your own office it holds what you are remembered for."), Fu, TEXT("Duty/SM_Duty_Shelf"), 20, 120, 220, F::Comfort, 0.5f, 0.f);
		Dec(TEXT("Fur_CoffeeTable"), TEXT("Coffee Table"), TEXT("Rings included."), Fu, TEXT("Furniture/SM_Fur_CoffeeTable"), 3, 10, 80, F::Comfort, 0.2f, 0.f);
		Dec(TEXT("Fur_CafeteriaTable"), TEXT("Cafeteria Table"), TEXT("Eight seats, one conversation."), Fu, TEXT("Furniture/SM_Fur_CafeteriaTable"), 8, 20, 160, F::Comfort, 0.5f, 0.f);
		Dec(TEXT("Fur_ConferenceTable"), TEXT("Conference Table"), TEXT("This could have been an email."), Fu, TEXT("Furniture/SM_Fur_ConferenceTable"), 14, 60, 240, F::Comfort, 0.4f, 0.f);
		Dec(TEXT("Fur_ConferenceTableLong"), TEXT("Long Conference Table"), TEXT("This could have been a very long email. Seats twenty-one."), Fu, TEXT("Furniture/SM_Fur_ConferenceTableLong"), 34, 180, 420, F::Comfort, 0.8f, 0.f);
		Dec(TEXT("Fur_Cubicle"), TEXT("Cubicle"), TEXT("Desk, partition, computer: a workplace."), Fu, TEXT("Furniture/SM_Fur_Cubicle"), 16, 120, 160, F::Computer, 0.7f, -0.8f);
		Dec(TEXT("Fur_ReceptionDesk"), TEXT("Reception Desk"), TEXT("Please take a number."), Fu, TEXT("Furniture/SM_Fur_ReceptionDesk"), 14, 60, 260, F::None, 0.f, 0.f);
		Dec(TEXT("Fur_Counter"), TEXT("Kitchen Counter"), TEXT("Food goes further when somebody cooks."), Fu, TEXT("Furniture/SM_Fur_Counter"), 14, 80, 180, F::Kitchen, 0.5f, -1.f);
		Dec(TEXT("Fur_Bookshelf"), TEXT("Bookshelf"), TEXT("Everything we still know."), Fu, TEXT("Furniture/SM_Fur_Bookshelf"), 8, 20, 140, F::Comfort, 0.4f, 0.f);
		Dec(TEXT("Fur_FilingCabinet"), TEXT("Filing Cabinet"), TEXT("Alphabetical, once."), Fu, TEXT("Furniture/SM_Fur_FilingCabinet"), 6, 15, 200, F::Storage, 15.f, 0.f);
		Dec(TEXT("Fur_Lockers"), TEXT("Lockers"), TEXT("Room for everybody's things."), Fu, TEXT("Furniture/SM_Fur_Lockers"), 10, 30, 240, F::Storage, 35.f, 0.f);
		Dec(TEXT("Fur_ShelfBox"), TEXT("Storage Shelf"), TEXT("Raises storage of everything by 80."), Fu, TEXT("Furniture/SM_Fur_ShelfBox"), 12, 25, 200, F::Storage, 80.f, 0.f);
		Dec(TEXT("Fur_ShelfFood"), TEXT("Pantry Shelf"), TEXT("Raises storage of everything by 60."), Fu, TEXT("Furniture/SM_Fur_ShelfFood"), 12, 25, 200, F::Storage, 60.f, 0.f);
		Dec(TEXT("Fur_Fridge"), TEXT("Refrigerator"), TEXT("Hums to itself at night."), Fu, TEXT("Furniture/SM_Fur_Fridge"), 12, 90, 200, F::Storage, 40.f, -0.5f);
		Dec(TEXT("Fur_Sinks"), TEXT("Wash Basins"), TEXT("Hands first."), Fu, TEXT("Furniture/SM_Fur_Sinks"), 8, 30, 160, F::Comfort, 0.2f, 0.f);
		Dec(TEXT("Fur_Toilet"), TEXT("Toilet"), TEXT("Civilization, summarized."), Fu, TEXT("Furniture/SM_Fur_Toilet"), 6, 20, 120, F::Comfort, 0.3f, 0.f);
		Dec(TEXT("Fur_WaterCooler"), TEXT("Water Cooler"), TEXT("The oldest social network."), Fu, TEXT("Furniture/SM_Fur_WaterCooler"), 5, 30, 70, F::Comfort, 0.4f, -0.2f);
		Dec(TEXT("Fur_Printer"), TEXT("Office Printer"), TEXT("PC LOAD LETTER."), Fu, TEXT("Furniture/SM_Fur_Printer"), 8, 60, 90, F::None, 0.f, -0.3f);
		Dec(TEXT("Fur_Whiteboard"), TEXT("Whiteboard"), TEXT("Plans, arrows, more arrows."), Fu, TEXT("Furniture/SM_Fur_Whiteboard"), 4, 15, 70, F::Comfort, 0.1f, 0.f);
		Dec(TEXT("Fur_WallScreen"), TEXT("Wall Screen"), TEXT("Live map of everything going wrong."), Fu, TEXT("Furniture/SM_Fur_WallScreen"), 12, 140, 90, F::Computer, 0.4f, -0.6f);
		Dec(TEXT("Fur_WarTable"), TEXT("War Table"), TEXT("Small flags, big decisions."), Fu, TEXT("Furniture/SM_Fur_WarTable"), 26, 220, 320, F::None, 0.f, -0.5f);
		Dec(TEXT("Fur_RadioConsole"), TEXT("Radio Console"), TEXT("Somebody out there might answer."), Fu, TEXT("Furniture/SM_Fur_RadioConsole"), 18, 160, 140, F::Computer, 0.4f, -0.6f);
		Dec(TEXT("Fur_HydroRack"), TEXT("Hydroponic Rack"), TEXT("Lettuce under purple light."), Fu, TEXT("Furniture/SM_Fur_HydroRack"), 22, 140, 140, F::Greenhouse, 1.6f, -1.2f);
		Dec(TEXT("Fur_FumeHood"), TEXT("Fume Hood"), TEXT("Keeps the ink on that side of the glass."), Fu, TEXT("Furniture/SM_Fur_FumeHood"), 24, 240, 180, F::Lab, 1.2f, -1.5f);
		Dec(TEXT("Fur_OpTable"), TEXT("Operating Table"), TEXT("Bright light, steady hands."), Fu, TEXT("Furniture/SM_Fur_OpTable"), 24, 260, 200, F::MedStation, 1.f, -1.f);
		Dec(TEXT("Fur_PoolTable"), TEXT("Pool Table"), TEXT("Eight ball, corner pocket."), Fu, TEXT("Furniture/SM_Fur_PoolTable"), 18, 120, 240, F::Comfort, 1.8f, 0.f);
		Dec(TEXT("Fun_CueRack"), TEXT("Cue Rack"), TEXT("Six cues, all of them crooked."), Fu, TEXT("Fun/SM_Fun_CueRack"), 3, 20, 60, F::Comfort, 0.1f, 0.f);
		Dec(TEXT("Rng_Counter"), TEXT("Shooting Bench"), TEXT("One lane of a shooting range."), Fu, TEXT("Fun/SM_Rng_Counter"), 14, 60, 240, F::None, 0.f, 0.f);
		Dec(TEXT("Rng_Base"), TEXT("Pop-up Target"), TEXT("Only pops up inside a Shooting Range."), Fu, TEXT("Fun/SM_Rng_Base"), 6, 40, 120, F::None, 0.f, 0.f);
		Dec(TEXT("Rng_Trap"), TEXT("Bullet Trap"), TEXT("Rubber and sand. Forgives everything."), Fu, TEXT("Fun/SM_Rng_Trap"), 16, 40, 400, F::None, 0.f, 0.f);
		Dec(TEXT("Rng_Console"), TEXT("Range Clock"), TEXT("The button that starts a round, inside a Shooting Range."), Fu, TEXT("Fun/SM_Rng_Console"), 6, 60, 90, F::None, 0.f, 0.f);
		Dec(TEXT("Rng_Board"), TEXT("Score Board"), TEXT("Your name goes here."), Fu, TEXT("Fun/SM_Rng_Board"), 3, 10, 60, F::Comfort, 0.05f, 0.f);
		Dec(TEXT("Fur_Weights"), TEXT("Weight Bench"), TEXT("Keeps the soldiers busy."), Fu, TEXT("Furniture/SM_Fur_Weights"), 12, 40, 240, F::Comfort, 0.9f, 0.f);
		Dec(TEXT("Fur_Clock"), TEXT("Wall Clock"), TEXT("Still right."), Fu, TEXT("Furniture/SM_Fur_Clock"), 1, 5, 30, F::Comfort, 0.05f, 0.f);
		Dec(TEXT("Fur_Rug"), TEXT("Rug"), TEXT("Ties the room together."), Fu, TEXT("Furniture/SM_Fur_Rug"), 3, 20, 60, F::Comfort, 0.3f, 0.f);
		Dec(TEXT("Fur_TrashBin"), TEXT("Trash Bin"), TEXT("Full since March."), Fu, TEXT("Furniture/SM_Fur_TrashBin"), 1, 2, 50, F::None, 0.f, 0.f);
		Dec(TEXT("Fur_Papers"), TEXT("Loose Papers"), TEXT("Nobody will ever file these."), Fu, TEXT("Furniture/SM_Fur_Papers"), 1, 0, 10, F::None, 0.f, 0.f);
		Dec(TEXT("Fur_Extinguisher"), TEXT("Fire Extinguisher"), TEXT("Break glass. Or don't."), Fu, TEXT("Furniture/SM_Fur_Extinguisher"), 3, 10, 50, F::None, 0.f, 0.f);
		Dec(TEXT("Fur_Specimen"), TEXT("Specimen Tank"), TEXT("It follows you with its smile."), Fu, TEXT("Furniture/SM_Fur_Specimen"), 30, 300, 160, F::Lab, 0.8f, -1.f);
		Dec(TEXT("Fur_WaterPump"), TEXT("Water Pump"), TEXT("Pulls groundwater up here."), Fu, TEXT("Furniture/SM_Fur_WaterPump"), 26, 180, 240, F::Purifier, 5.f, -2.5f);
		Dec(TEXT("Fur_Turbine"), TEXT("Steam Turbine"), TEXT("Fuel in, power out."), Fu, TEXT("Furniture/SM_Fur_Turbine"), 60, 600, 500, F::Generator, 38.f, 38.f);
		Dec(TEXT("Fur_Poster0"), TEXT("Poster: Do Not Smile Back"), TEXT("Goes on any wall."), Fu, TEXT("Furniture/SM_Fur_Poster0"), 1, 2, 20, F::Comfort, .06f);
		Dec(TEXT("Fur_Poster1"), TEXT("Poster: Keep Calm"), TEXT("Goes on any wall."), Fu, TEXT("Furniture/SM_Fur_Poster1"), 1, 2, 20, F::Comfort, .06f);
		Dec(TEXT("Fur_Poster2"), TEXT("Poster: Evacuation Plan"), TEXT("Goes on any wall."), Fu, TEXT("Furniture/SM_Fur_Poster2"), 1, 2, 20, F::Comfort, .06f);
		Dec(TEXT("Fur_Poster3"), TEXT("Poster: Perseverance"), TEXT("Goes on any wall."), Fu, TEXT("Furniture/SM_Fur_Poster3"), 1, 2, 20, F::Comfort, .06f);
		Dec(TEXT("Fur_Poster4"), TEXT("Poster: Know Your Trollge"), TEXT("Goes on any wall."), Fu, TEXT("Furniture/SM_Fur_Poster4"), 1, 2, 20, F::Comfort, .06f);
		Dec(TEXT("Fur_Poster5"), TEXT("Poster: Blood Drive"), TEXT("Goes on any wall."), Fu, TEXT("Furniture/SM_Fur_Poster5"), 1, 2, 20, F::Comfort, .06f);
		Dec(TEXT("Fur_Poster6"), TEXT("Poster: Human Resources"), TEXT("Goes on any wall."), Fu, TEXT("Furniture/SM_Fur_Poster6"), 1, 2, 20, F::Comfort, .06f);
		Dec(TEXT("Fur_Poster7"), TEXT("Poster: Canteen Menu"), TEXT("Goes on any wall."), Fu, TEXT("Furniture/SM_Fur_Poster7"), 1, 2, 20, F::Comfort, .06f);
		Dec(TEXT("Fur_Poster8"), TEXT("Poster: Authorized Personnel"), TEXT("Goes on any wall."), Fu, TEXT("Furniture/SM_Fur_Poster8"), 1, 2, 20, F::Comfort, .06f);
		Dec(TEXT("Fur_Poster9"), TEXT("Poster: Missing"), TEXT("Goes on any wall."), Fu, TEXT("Furniture/SM_Fur_Poster9"), 1, 2, 20, F::Comfort, .06f);
		Dec(TEXT("Fur_Poster10"), TEXT("Poster: High Voltage"), TEXT("Goes on any wall."), Fu, TEXT("Furniture/SM_Fur_Poster10"), 1, 2, 20, F::Comfort, .06f);
		Dec(TEXT("Fur_Poster11"), TEXT("Poster: Ink Hazard"), TEXT("Goes on any wall."), Fu, TEXT("Furniture/SM_Fur_Poster11"), 1, 2, 20, F::Comfort, .06f);
		const TCHAR* Na = TEXT("Nature");
		Dec(TEXT("Nat_Oak_A"), TEXT("Oak"), TEXT("A tree of your own. People like to sit near it."), Na, TEXT("Nature/SM_Oak_A"), 8, 0, 300, F::Comfort, .25f);
		Dec(TEXT("Nat_Oak_B"), TEXT("Broad Oak"), TEXT("A tree of your own. People like to sit near it."), Na, TEXT("Nature/SM_Oak_B"), 9, 0, 300, F::Comfort, .25f);
		Dec(TEXT("Nat_OakDry_A"), TEXT("Autumn Oak"), TEXT("A tree of your own. People like to sit near it."), Na, TEXT("Nature/SM_OakDry_A"), 7, 0, 300, F::Comfort, .25f);
		Dec(TEXT("Nat_OakDead_A"), TEXT("Dead Oak"), TEXT("A tree of your own. People like to sit near it."), Na, TEXT("Nature/SM_OakDead_A"), 4, 0, 300, F::Comfort, .25f);
		Dec(TEXT("Nat_Pine_A"), TEXT("Pine"), TEXT("A tree of your own. People like to sit near it."), Na, TEXT("Nature/SM_Pine_A"), 7, 0, 300, F::Comfort, .25f);
		Dec(TEXT("Nat_Pine_B"), TEXT("Tall Pine"), TEXT("A tree of your own. People like to sit near it."), Na, TEXT("Nature/SM_Pine_B"), 8, 0, 300, F::Comfort, .25f);
		Dec(TEXT("Nat_Pine_C"), TEXT("Young Pine"), TEXT("A tree of your own. People like to sit near it."), Na, TEXT("Nature/SM_Pine_C"), 5, 0, 300, F::Comfort, .25f);
		Dec(TEXT("Nat_PineDead_A"), TEXT("Dead Pine"), TEXT("A tree of your own. People like to sit near it."), Na, TEXT("Nature/SM_PineDead_A"), 3, 0, 300, F::Comfort, .25f);
		Dec(TEXT("Nat_Bush_A"), TEXT("Bush"), TEXT("Makes the place look alive."), Na, TEXT("Nature/SM_Bush_A"), 2, 0, 60, F::Comfort, .05f);
		Dec(TEXT("Nat_Bush_B"), TEXT("Wide Bush"), TEXT("Makes the place look alive."), Na, TEXT("Nature/SM_Bush_B"), 2, 0, 60, F::Comfort, .05f);
		Dec(TEXT("Nat_Flowers_A"), TEXT("Yellow Flowers"), TEXT("Makes the place look alive."), Na, TEXT("Nature/SM_Flowers_A"), 1, 0, 60, F::Comfort, .05f);
		Dec(TEXT("Nat_Flowers_B"), TEXT("White Flowers"), TEXT("Makes the place look alive."), Na, TEXT("Nature/SM_Flowers_B"), 1, 0, 60, F::Comfort, .05f);
		Dec(TEXT("Nat_Grass_A"), TEXT("Grass Tuft"), TEXT("Makes the place look alive."), Na, TEXT("Nature/SM_Grass_A"), 1, 0, 60, F::Comfort, .05f);
		Dec(TEXT("Nat_Grass_B"), TEXT("Meadow Grass"), TEXT("Makes the place look alive."), Na, TEXT("Nature/SM_Grass_B"), 1, 0, 60, F::Comfort, .05f);
		Dec(TEXT("Nat_Grass_C"), TEXT("Short Grass"), TEXT("Makes the place look alive."), Na, TEXT("Nature/SM_Grass_C"), 1, 0, 60, F::Comfort, .05f);
		Dec(TEXT("Nat_GrassDry_A"), TEXT("Dry Grass"), TEXT("Makes the place look alive."), Na, TEXT("Nature/SM_GrassDry_A"), 1, 0, 60, F::Comfort, .05f);
		Dec(TEXT("Nat_Crop_Cabbage"), TEXT("Cabbage"), TEXT("Makes the place look alive."), Na, TEXT("Nature/SM_Crop_Cabbage"), 1, 0, 60, F::Comfort, .05f);
		Dec(TEXT("Nat_Crop_Corn"), TEXT("Corn"), TEXT("Makes the place look alive."), Na, TEXT("Nature/SM_Crop_Corn"), 1, 0, 60, F::Comfort, .05f);
		Dec(TEXT("Nat_Crop_Tomato"), TEXT("Tomato Plant"), TEXT("Makes the place look alive."), Na, TEXT("Nature/SM_Crop_Tomato"), 1, 0, 60, F::Comfort, .05f);
		Dec(TEXT("Nat_Log_A"), TEXT("Fallen Log"), TEXT("Makes the place look alive."), Na, TEXT("Nature/SM_Log_A"), 2, 0, 60, F::Comfort, .05f);
		Dec(TEXT("Nat_Stump_A"), TEXT("Tree Stump"), TEXT("Makes the place look alive."), Na, TEXT("Nature/SM_Stump_A"), 2, 0, 60, F::Comfort, .05f);
		Dec(TEXT("Nat_Rock_A"), TEXT("Boulder"), TEXT("Makes the place look alive."), Na, TEXT("Nature/SM_Rock_A"), 6, 0, 900, F::Comfort, .05f);
		Dec(TEXT("Nat_Rock_B"), TEXT("Flat Rock"), TEXT("Makes the place look alive."), Na, TEXT("Nature/SM_Rock_B"), 5, 0, 900, F::Comfort, .05f);
		Dec(TEXT("Nat_Rock_C"), TEXT("Round Rock"), TEXT("Makes the place look alive."), Na, TEXT("Nature/SM_Rock_C"), 5, 0, 900, F::Comfort, .05f);
		Dec(TEXT("Nat_Rock_D"), TEXT("Tall Rock"), TEXT("Makes the place look alive."), Na, TEXT("Nature/SM_Rock_D"), 7, 0, 900, F::Comfort, .05f);
		Dec(TEXT("Nat_Rock_E"), TEXT("Small Rock"), TEXT("Makes the place look alive."), Na, TEXT("Nature/SM_Rock_E"), 2, 0, 900, F::Comfort, .05f);
		const TCHAR* Of = TEXT("Office Pieces");
		{ auto& D = Dec(TEXT("Bld_ExtWin"), TEXT("Outer Wall, Windows"), TEXT("The same module the office is built from. Snaps together on a 2 m grid."), Of, TEXT("Building/SM_Bld_ExtWin"), 14, 28, 700, F::None); D.bPivot = true; }
		{ auto& D = Dec(TEXT("Bld_ExtSolid"), TEXT("Outer Wall"), TEXT("The same module the office is built from. Snaps together on a 2 m grid."), Of, TEXT("Building/SM_Bld_ExtSolid"), 14, 28, 1100, F::None); D.bPivot = true; }
		{ auto& D = Dec(TEXT("Bld_ExtEntry"), TEXT("Entrance Portal"), TEXT("The same module the office is built from. Snaps together on a 2 m grid."), Of, TEXT("Building/SM_Bld_ExtEntry"), 18, 36, 800, F::None); D.bPivot = true; }
		{ auto& D = Dec(TEXT("Bld_ExtGarage"), TEXT("Garage Portal"), TEXT("The same module the office is built from. Snaps together on a 2 m grid."), Of, TEXT("Building/SM_Bld_ExtGarage"), 18, 36, 900, F::None); D.bPivot = true; }
		{ auto& D = Dec(TEXT("Bld_ExtBroken"), TEXT("Broken Outer Wall"), TEXT("The same module the office is built from. Snaps together on a 2 m grid."), Of, TEXT("Building/SM_Bld_ExtBroken"), 4, 8, 300, F::None); D.bPivot = true; }
		{ auto& D = Dec(TEXT("Bld_WallInt"), TEXT("Inner Wall"), TEXT("The same module the office is built from. Snaps together on a 2 m grid."), Of, TEXT("Building/SM_Bld_WallInt"), 8, 16, 500, F::None); D.bPivot = true; }
		{ auto& D = Dec(TEXT("Bld_WallDoor"), TEXT("Inner Wall with Door"), TEXT("The same module the office is built from. Snaps together on a 2 m grid."), Of, TEXT("Building/SM_Bld_WallDoor"), 8, 16, 450, F::None); D.bPivot = true; }
		{ auto& D = Dec(TEXT("Bld_WallGlass"), TEXT("Glass Wall"), TEXT("The same module the office is built from. Snaps together on a 2 m grid."), Of, TEXT("Building/SM_Bld_WallGlass"), 10, 20, 260, F::None); D.bPivot = true; }
		{ auto& D = Dec(TEXT("Bld_WallGlassDoor"), TEXT("Glass Wall with Door"), TEXT("The same module the office is built from. Snaps together on a 2 m grid."), Of, TEXT("Building/SM_Bld_WallGlassDoor"), 10, 20, 240, F::None); D.bPivot = true; }
		{ auto& D = Dec(TEXT("Bld_WallBase"), TEXT("Basement Wall"), TEXT("The same module the office is built from. Snaps together on a 2 m grid."), Of, TEXT("Building/SM_Bld_WallBase"), 12, 24, 1000, F::None); D.bPivot = true; }
		{ auto& D = Dec(TEXT("Bld_WallBaseDoor"), TEXT("Basement Wall with Door"), TEXT("The same module the office is built from. Snaps together on a 2 m grid."), Of, TEXT("Building/SM_Bld_WallBaseDoor"), 12, 24, 900, F::None); D.bPivot = true; }
		{ auto& D = Dec(TEXT("Bld_ShaftWall"), TEXT("Shaft Wall"), TEXT("The same module the office is built from. Snaps together on a 2 m grid."), Of, TEXT("Building/SM_Bld_ShaftWall"), 12, 24, 1000, F::None); D.bPivot = true; }
		{ auto& D = Dec(TEXT("Bld_Floor"), TEXT("Floor Tile"), TEXT("The same module the office is built from. Snaps together on a 2 m grid."), Of, TEXT("Building/SM_Bld_Floor"), 6, 12, 500, F::None); D.bPivot = true; }
		{ auto& D = Dec(TEXT("Bld_Slab"), TEXT("Concrete Slab"), TEXT("The same module the office is built from. Snaps together on a 2 m grid."), Of, TEXT("Building/SM_Bld_Slab"), 12, 24, 1200, F::None); D.bPivot = true; }
		{ auto& D = Dec(TEXT("Bld_Plaza"), TEXT("Plaza Paving"), TEXT("The same module the office is built from. Snaps together on a 2 m grid."), Of, TEXT("Building/SM_Bld_Plaza"), 6, 12, 600, F::None); D.bPivot = true; }
		{ auto& D = Dec(TEXT("Bld_Roof"), TEXT("Roof Tile"), TEXT("The same module the office is built from. Snaps together on a 2 m grid."), Of, TEXT("Building/SM_Bld_Roof"), 8, 16, 700, F::None); D.bPivot = true; }
		{ auto& D = Dec(TEXT("Bld_Ceiling"), TEXT("Ceiling Grid"), TEXT("The same module the office is built from. Snaps together on a 2 m grid."), Of, TEXT("Building/SM_Bld_Ceiling"), 5, 10, 200, F::None); D.bPivot = true; }
		{ auto& D = Dec(TEXT("Bld_CeilingBase"), TEXT("Pipe Ceiling"), TEXT("The same module the office is built from. Snaps together on a 2 m grid."), Of, TEXT("Building/SM_Bld_CeilingBase"), 8, 16, 300, F::None); D.bPivot = true; }
		{ auto& D = Dec(TEXT("Bld_CeilingLight"), TEXT("Ceiling Lamp Panel"), TEXT("The same module the office is built from. Snaps together on a 2 m grid."), Of, TEXT("Building/SM_Bld_CeilingLight"), 6, 12, 120, F::Light, 10.f, -.3f); D.bPivot = true; }
		{ auto& D = Dec(TEXT("Bld_Column"), TEXT("Column"), TEXT("The same module the office is built from. Snaps together on a 2 m grid."), Of, TEXT("Building/SM_Bld_Column"), 8, 16, 1200, F::None); D.bPivot = true; }
		{ auto& D = Dec(TEXT("Bld_Pillar"), TEXT("Facade Pillar"), TEXT("The same module the office is built from. Snaps together on a 2 m grid."), Of, TEXT("Building/SM_Bld_Pillar"), 8, 16, 1200, F::None); D.bPivot = true; }
		{ auto& D = Dec(TEXT("Bld_Parapet"), TEXT("Parapet"), TEXT("The same module the office is built from. Snaps together on a 2 m grid."), Of, TEXT("Building/SM_Bld_Parapet"), 6, 12, 600, F::None); D.bPivot = true; }
		{ auto& D = Dec(TEXT("Bld_ParapetCorner"), TEXT("Parapet Corner"), TEXT("The same module the office is built from. Snaps together on a 2 m grid."), Of, TEXT("Building/SM_Bld_ParapetCorner"), 3, 6, 500, F::None); D.bPivot = true; }
		{ auto& D = Dec(TEXT("Bld_Stairs"), TEXT("Office Stairs"), TEXT("The same module the office is built from. Snaps together on a 2 m grid."), Of, TEXT("Building/SM_Bld_Stairs"), 24, 48, 1400, F::None); D.bPivot = true; }
		{ auto& D = Dec(TEXT("Bld_StairsBase"), TEXT("Basement Stairs"), TEXT("The same module the office is built from. Snaps together on a 2 m grid."), Of, TEXT("Building/SM_Bld_StairsBase"), 24, 48, 1400, F::None); D.bPivot = true; }
		{ auto& D = Dec(TEXT("Bld_StairHouse"), TEXT("Stair House"), TEXT("The same module the office is built from. Snaps together on a 2 m grid."), Of, TEXT("Building/SM_Bld_StairHouse"), 36, 72, 1600, F::None); D.bPivot = true; }
		{ auto& D = Dec(TEXT("Bld_Sign"), TEXT("Office Sign"), TEXT("The same module the office is built from. Snaps together on a 2 m grid."), Of, TEXT("Building/SM_Bld_Sign"), 20, 40, 300, F::Light, 10.f, -.3f); D.bPivot = true; }
		for (FTCObjectDef& D : A)
		{
			if (!D.bPart)
			{
				if (D.bPivot) { D.Snap = 200.f; continue; }
				D.Snap = D.Id == TEXT("Fence") || D.Id == TEXT("FenceWood") || D.Id == TEXT("Greenhouse") || D.Id == TEXT("FarmPlot") || D.Id == TEXT("Helipad") || D.Id == TEXT("VehiclePad") ? 100.f : 50.f;
			}
		}
		return A;
	}
	const FTCObjectDef* Object(FName Id) { return FindIn(Objects(), Id); }
	FName ByMesh(const FString& Mesh)
	{
		static TMap<FString, FName> M;
		if (M.Num() == 0) for (const FTCObjectDef& D : Objects()) if (!M.Contains(D.Mesh)) M.Add(D.Mesh, D.Id);
		return M.FindRef(Mesh);
	}

	// ------------------------------------------------------------------ research tree
	const TArray<FTCTechDef>& Techs()
	{
		static TArray<FTCTechDef> A;
		if (A.Num())
		{
			return A;
		}
		using B = ETCBranch;
		A = {
			{TEXT("bio_observation"), TEXT("Field Observation"), TEXT("Scanner data is worth 50% more and shows a Trollge's phase and health."), B::Biology, 60, {}},
			{TEXT("bio_anatomy"), TEXT("Ink Anatomy"), TEXT("Headshots deal 60% more damage for everyone."), B::Biology, 130, {TEXT("bio_observation")}, 2},
			{TEXT("bio_migration"), TEXT("Migration Patterns"), TEXT("Herds and their headings appear on the map."), B::Biology, 160, {TEXT("bio_observation")}, 2},
			{TEXT("bio_containment"), TEXT("Containment Protocols"), TEXT("Unlocks the Containment Net Gun (at any weapon rack) and containment cells. Live specimens boost research and give samples."), B::Biology, 220, {TEXT("bio_anatomy")}, 4},
			{TEXT("bio_suppress"), TEXT("Reformation Suppressant"), TEXT("35% of killed hostiles stay dead instead of reforming."), B::Biology, 340, {TEXT("bio_containment")}, 8},
			{TEXT("bio_pheromone"), TEXT("Calming Frequency"), TEXT("Unlocks the calming beacon that keeps docile Trollge docile."), B::Biology, 300, {TEXT("bio_migration")}, 6},
			{TEXT("bio_hive"), TEXT("Hive Decryption"), TEXT("Raids are predicted hours ahead with their size and target."), B::Biology, 460, {TEXT("bio_pheromone")}, 10},
			{TEXT("bio_vaccine"), TEXT("Ink Vaccine"), TEXT("The dead no longer rise as Trollge, and wounds stop festering."), B::Biology, 520, {TEXT("bio_suppress")}, 14},
			{TEXT("bio_collapse"), TEXT("Collapse Serum"), TEXT("60% of killed reformed Trollge dissolve instead of becoming Tangled."), B::Biology, 780, {TEXT("bio_suppress"), TEXT("bio_vaccine")}, 24},
			{TEXT("bio_origin"), TEXT("Origin Theory"), TEXT("Understand what multiplies them: Trollge population growth is cut in half."), B::Biology, 1600, {TEXT("bio_collapse"), TEXT("bio_hive")}, 50},

			{TEXT("wpn_marksman"), TEXT("Marksman Training"), TEXT("Unlocks the sniper rifle."), B::Weapons, 80, {}},
			{TEXT("wpn_heavy"), TEXT("Heavy Weapons"), TEXT("Unlocks the machine gun and the minigun."), B::Weapons, 170, {TEXT("wpn_marksman")}},
			{TEXT("wpn_explosive"), TEXT("Explosive Ordnance"), TEXT("Unlocks grenade and rocket launchers."), B::Weapons, 220, {TEXT("wpn_marksman")}},
			{TEXT("wpn_ap"), TEXT("Hardened Rounds"), TEXT("All bullets deal 25% more damage."), B::Weapons, 260, {TEXT("wpn_heavy")}, 4},
			{TEXT("wpn_flame"), TEXT("Incendiary Weapons"), TEXT("Unlocks the flamethrower and flame turrets. Burned Trollge reform half as often."), B::Weapons, 300, {TEXT("wpn_explosive")}, 5},
			{TEXT("wpn_tesla"), TEXT("Arc Weapons"), TEXT("Unlocks the Tesla projector."), B::Weapons, 420, {TEXT("wpn_ap")}, 8},
			{TEXT("wpn_cryo"), TEXT("Cryogenics"), TEXT("Unlocks the cryo sprayer."), B::Weapons, 420, {TEXT("wpn_flame")}, 8},
			{TEXT("wpn_rail"), TEXT("Electromagnetic Rails"), TEXT("Unlocks the Gauss rail rifle."), B::Weapons, 640, {TEXT("wpn_tesla")}, 12},
			{TEXT("wpn_plasma"), TEXT("Obliterator Project"), TEXT("Unlocks the Obliterator. Its victims never reform."), B::Weapons, 1300, {TEXT("wpn_rail"), TEXT("wpn_cryo")}, 30},

			{TEXT("def_mines"), TEXT("Area Denial"), TEXT("Unlocks proximity mines."), B::Defense, 70, {}},
			{TEXT("def_radar"), TEXT("Radar Network"), TEXT("Unlocks the radar dome."), B::Defense, 150, {}},
			{TEXT("def_minigun"), TEXT("Rotary Sentries"), TEXT("Unlocks the minigun sentry."), B::Defense, 200, {TEXT("def_mines")}},
			{TEXT("def_cannon"), TEXT("Automatic Cannons"), TEXT("Unlocks the autocannon turret."), B::Defense, 280, {TEXT("def_minigun")}},
			{TEXT("def_ai"), TEXT("Networked Fire Control"), TEXT("Turrets see 30% further and share targets."), B::Defense, 320, {TEXT("def_radar"), TEXT("def_minigun")}},
			{TEXT("def_walls"), TEXT("Reinforced Structure"), TEXT("Office doors, windows and all parts are 60% tougher."), B::Defense, 260, {TEXT("def_mines")}},
			{TEXT("def_sonic"), TEXT("Resonance Field"), TEXT("Unlocks the sonic emitter."), B::Defense, 380, {TEXT("def_ai")}, 6},
			{TEXT("def_missile"), TEXT("Guided Missiles"), TEXT("Unlocks the missile battery."), B::Defense, 480, {TEXT("def_cannon"), TEXT("def_ai")}},
			{TEXT("def_tesla"), TEXT("Tesla Grid"), TEXT("Unlocks the Tesla tower."), B::Defense, 540, {TEXT("def_sonic"), TEXT("wpn_tesla")}, 8},
			{TEXT("def_laser"), TEXT("Directed Energy"), TEXT("Unlocks laser defense turrets."), B::Defense, 760, {TEXT("def_missile")}, 10},
			{TEXT("def_shield"), TEXT("Barrier Projection"), TEXT("Unlocks the barrier projector."), B::Defense, 980, {TEXT("def_tesla")}, 16},
			{TEXT("def_rail"), TEXT("Rail Battery"), TEXT("Unlocks the rail battery."), B::Defense, 1250, {TEXT("def_laser"), TEXT("wpn_rail")}, 20},

			{TEXT("eng_logistics"), TEXT("Logistics"), TEXT("Construction costs 15% fewer materials."), B::Engineering, 70, {}},
			{TEXT("eng_excavate"), TEXT("Rapid Excavation"), TEXT("Basement rooms cost 35% less and finish twice as fast."), B::Engineering, 140, {TEXT("eng_logistics")}},
			{TEXT("eng_wind"), TEXT("Renewables"), TEXT("Unlocks wind turbines. Solar output +40%."), B::Engineering, 130, {TEXT("eng_logistics")}},
			{TEXT("eng_wings"), TEXT("Structural Extension"), TEXT("The office can grow two cells further in every direction."), B::Engineering, 200, {TEXT("eng_excavate")}},
			{TEXT("eng_drones"), TEXT("Recon Drones"), TEXT("Unlocks the remote scout drone."), B::Engineering, 180, {TEXT("eng_logistics")}},
			{TEXT("eng_armor"), TEXT("Armored Vehicles"), TEXT("Unlocks the APC and the tank."), B::Engineering, 380, {TEXT("eng_logistics")}},
			{TEXT("eng_aviation"), TEXT("Aviation"), TEXT("Unlocks the transport helicopter."), B::Engineering, 420, {TEXT("eng_drones")}},
			{TEXT("eng_gunship"), TEXT("Attack Aviation"), TEXT("Unlocks the attack helicopter."), B::Engineering, 640, {TEXT("eng_aviation"), TEXT("eng_armor")}},
			{TEXT("eng_robotics"), TEXT("Workshop Robotics"), TEXT("Workshops, generators and purifiers produce 40% more."), B::Engineering, 460, {TEXT("eng_wind")}},
			{TEXT("eng_reactor"), TEXT("Micro Reactor"), TEXT("Unlocks compact nuclear power."), B::Engineering, 820, {TEXT("eng_robotics")}},
			{TEXT("eng_hover"), TEXT("Anti-Gravity"), TEXT("Unlocks the hovership."), B::Engineering, 1400, {TEXT("eng_reactor"), TEXT("eng_gunship")}, 20},

			{TEXT("life_triage"), TEXT("Triage"), TEXT("Doctors heal 40% faster."), B::Life, 60, {}},
			{TEXT("life_rations"), TEXT("Ration Science"), TEXT("People eat 20% less without going hungry."), B::Life, 90, {}},
			{TEXT("life_hydro"), TEXT("Hydroponics"), TEXT("Greenhouses and hydroponic rooms grow 50% more."), B::Life, 190, {TEXT("life_rations")}},
			{TEXT("life_therapy"), TEXT("Group Therapy"), TEXT("Counselors restore sanity twice as fast; panic is rarer."), B::Life, 170, {TEXT("life_triage")}},
			{TEXT("life_surgery"), TEXT("Trauma Surgery"), TEXT("Fatally wounded people have a 50% chance to survive."), B::Life, 300, {TEXT("life_triage")}},
			{TEXT("life_water"), TEXT("Deep Purification"), TEXT("Purifiers produce 50% more."), B::Life, 180, {TEXT("life_rations")}},
			{TEXT("life_gmo"), TEXT("Ink-resistant Crops"), TEXT("All food production +35%."), B::Life, 420, {TEXT("life_hydro")}, 6},
			{TEXT("life_nano"), TEXT("Nanomedicine"), TEXT("Everyone slowly regenerates health."), B::Life, 900, {TEXT("life_surgery")}, 14},

			{TEXT("sup_training"), TEXT("Veteran Training"), TEXT("Soldiers and guards deal 20% more damage and aim faster."), B::Supersoldier, 120, {}},
			{TEXT("sup_phalanx"), TEXT("Phalanx Doctrine"), TEXT("Soldiers in formation take 35% less damage."), B::Supersoldier, 220, {TEXT("sup_training")}},
			{TEXT("sup_armor"), TEXT("Composite Armor"), TEXT("Soldiers and players have 40% more health."), B::Supersoldier, 320, {TEXT("sup_training")}},
			{TEXT("sup_exo"), TEXT("Exoskeletons"), TEXT("Everyone in combat roles moves 25% faster. Players jump higher."), B::Supersoldier, 520, {TEXT("sup_armor"), TEXT("eng_robotics")}},
			{TEXT("sup_serum"), TEXT("Troll Serum"), TEXT("Combat stimulants: soldiers regenerate health in battle."), B::Supersoldier, 760, {TEXT("sup_exo"), TEXT("bio_vaccine")}, 20},
			{TEXT("sup_soldier"), TEXT("Soldier Labs"), TEXT("Unlocks the Soldier Lab, a basement room with forty procedures that turn a civilian into a supersoldier of your own design."), B::Supersoldier, 1200, {TEXT("sup_serum")}, 32},
			{TEXT("sup_titan"), TEXT("Titan Protocol"), TEXT("Supersoldiers have twice the health and hit twice as hard. Procedures in the Soldier Lab cost a quarter less."), B::Supersoldier, 2000, {TEXT("sup_soldier"), TEXT("eng_reactor")}, 45},

			{TEXT("sw_artillery"), TEXT("Artillery Battery"), TEXT("Unlocks long range barrages."), B::Superweapon, 520, {TEXT("def_cannon")}},
			{TEXT("sw_orbital"), TEXT("Orbital Lance"), TEXT("Unlocks the satellite uplink."), B::Superweapon, 1300, {TEXT("sw_artillery"), TEXT("def_laser")}, 15},
			{TEXT("sw_nuke"), TEXT("Tactical Warheads"), TEXT("Unlocks the missile silo."), B::Superweapon, 2000, {TEXT("sw_orbital"), TEXT("eng_reactor")}, 20},
			{TEXT("sw_singularity"), TEXT("Singularity Weapon"), TEXT("Unlocks the singularity projector, the end of the ink."), B::Superweapon, 3600, {TEXT("sw_nuke"), TEXT("bio_origin")}, 80},
		};
		return A;
	}
	const FTCTechDef* Tech(FName Id) { return FindIn(Techs(), Id); }
	const TCHAR* BranchName(ETCBranch B)
	{
		static const TCHAR* N[] = {TEXT("Trollge Biology"), TEXT("Weapons"), TEXT("Defense"), TEXT("Engineering"), TEXT("Life Support"), TEXT("Supersoldiers"), TEXT("Superweapons")};
		return N[int32(B)];
	}
	FLinearColor BranchColor(ETCBranch B)
	{
		static const FLinearColor C[] = {{.72f, .50f, .98f}, {.95f, .45f, .25f}, {.35f, .65f, .98f}, {.95f, .75f, .25f}, {.40f, .88f, .50f}, {.98f, .30f, .45f}, {.98f, .95f, .60f}};
		return C[int32(B)];
	}

	// ------------------------------------------------------------------ rooms
	const TArray<FTCRoomDef>& Rooms()
	{
		using R = ETCRoom;
		static const TArray<FTCRoomDef> A = {
			{R::Corridor, 1, 1, 4, 10, TEXT("Connects rooms. Cheap and quick to dig."), NAME_None, true, false},
			{R::Dormitory, 2, 2, 9, 25, TEXT("Beds for four people per 2x2 block."), NAME_None, true, false},
			{R::Barracks, 2, 2, 10, 35, TEXT("Bunks and lockers for soldiers. Trains recruits."), NAME_None, true, false},
			{R::Lab, 2, 2, 16, 90, TEXT("Workplaces for researchers. The heart of progress."), NAME_None, true, false},
			{R::Infirmary, 2, 2, 14, 70, TEXT("Doctors treat the wounded and the sick here."), NAME_None, true, false},
			{R::Cafeteria, 3, 2, 10, 40, TEXT("Hot meals restore hunger and sanity."), NAME_None, true, false},
			{R::Storage, 2, 1, 6, 15, TEXT("Raises storage limits by 120 per cell."), NAME_None, true, false},
			{R::Armory, 2, 1, 12, 60, TEXT("Weapon racks, ammunition and loadouts."), NAME_None, true, false},
			{R::Workshop, 2, 2, 12, 60, TEXT("Engineers produce ammo and materials."), NAME_None, true, false},
			{R::Recreation, 2, 2, 10, 50, TEXT("Games, sofas and a pool table. Restores sanity."), NAME_None, true, false},
			{R::Counseling, 1, 2, 9, 45, TEXT("Counselors keep people from breaking."), NAME_None, true, false},
			{R::OpenOffice, 2, 2, 8, 30, TEXT("Managers and staff earn money for the office."), NAME_None, true, false},
			{R::Meeting, 2, 2, 8, 35, TEXT("Planning speeds up missions."), NAME_None, true, false},
			{R::ServerRoom, 2, 1, 18, 140, TEXT("Computing clusters: research +8% each."), NAME_None, true, false},
			{R::Hydroponics, 2, 2, 15, 80, TEXT("Underground farm under violet light."), TEXT("life_hydro"), true, false},
			{R::PowerPlant, 3, 2, 22, 140, TEXT("Turbine hall producing 25 kW per 2 cells."), TEXT("eng_wind"), true, true},
			{R::WaterPlant, 2, 2, 16, 100, TEXT("Deep well with pumps and filters."), TEXT("life_water"), true, true},
			{R::Containment, 2, 2, 24, 180, TEXT("Reinforced cells for live Trollge specimens."), TEXT("bio_containment"), true, true},
			{R::Bunker, 2, 2, 22, 60, TEXT("Civilians shelter here during attacks."), NAME_None, true, true},
			{R::SuperweaponLab, 4, 3, 40, 500, TEXT("Halves superweapon cooldowns."), TEXT("sup_serum"), true, true},
			{R::SoldierLab, 3, 3, 30, 500, TEXT("A pedestal behind glass and a console with 40 procedures: turns one civilian at a time into a supersoldier. Only one per office."), TEXT("sup_soldier"), true, true},
			{R::Garage, 3, 3, 14, 60, TEXT("Vehicles are repaired and cheaper to build. Ground floor only."), NAME_None, true, false},
			{R::Restroom, 1, 1, 8, 20, TEXT("Civilization, defined."), NAME_None, true, false},
			{R::Radio, 1, 1, 10, 60, TEXT("Radio operators work here."), NAME_None, true, false},
			{R::Director, 2, 2, 12, 40, TEXT("An office of your own: a desk, your trophies, your name on the door. People come here with their problems."), NAME_None, true, false},
			{R::Range, 2, 4, 10, 45, TEXT("Pop-up targets, a stopwatch and a list of the best shots. Press the button and aim for the grin."), NAME_None, true, false},
			{R::Command, 3, 2, 14, 120, TEXT("The war table: missions, squads, superweapons."), NAME_None, true, false},
			{R::Lobby, 1, 1, 6, 20, TEXT("Entrance hall."), NAME_None, false, false},
			{R::Stairs, 2, 1, 0, 0, TEXT("Main stairwell and elevator."), NAME_None, false, false},
		};
		return A;
	}
	const FTCRoomDef* Room(ETCRoom T)
	{
		return Rooms().FindByPredicate([T](const FTCRoomDef& D) { return D.Type == T; });
	}

	const TArray<TPair<const TCHAR*, const TCHAR*>>& Finishes()
	{
		static const TArray<TPair<const TCHAR*, const TCHAR*>> A = {
			{TEXT("Concrete"), TEXT("MI_Concrete")}, {TEXT("Dark Concrete"), TEXT("MI_ConcreteDark")}, {TEXT("Steel"), TEXT("MI_Metal")}, {TEXT("Tread Plate"), TEXT("MI_MetalPlate")}, {TEXT("Rusty Metal"), TEXT("MI_MetalRust")}, {TEXT("Corrugated"), TEXT("MI_Corrugated")},
			{TEXT("Planks"), TEXT("MI_WoodPlanks")}, {TEXT("Oak"), TEXT("MI_Wood")}, {TEXT("Brick"), TEXT("MI_Brick")}, {TEXT("Plaster"), TEXT("MI_Plaster")}, {TEXT("Glass"), TEXT("MI_Glass")}, {TEXT("White"), TEXT("MI_PaintWhite")}, {TEXT("Black"), TEXT("MI_PaintBlack")},
			{TEXT("Red"), TEXT("MI_PaintRed")}, {TEXT("Orange"), TEXT("MI_PaintOrange")}, {TEXT("Yellow"), TEXT("MI_PaintYellow")}, {TEXT("Green"), TEXT("MI_PaintGreen")}, {TEXT("Teal"), TEXT("MI_PaintTeal")}, {TEXT("Blue"), TEXT("MI_PaintBlue")}, {TEXT("Olive"), TEXT("MI_PaintOlive")}, {TEXT("Camo"), TEXT("MI_Camo")},
			{TEXT("Chrome"), TEXT("MI_Chrome")}, {TEXT("Gold"), TEXT("MI_Gold")}, {TEXT("Neon White"), TEXT("MI_EmitWhite")}, {TEXT("Neon Red"), TEXT("MI_EmitRed")}, {TEXT("Neon Blue"), TEXT("MI_EmitBlue")}, {TEXT("Neon Green"), TEXT("MI_EmitGreen")}, {TEXT("Neon Purple"), TEXT("MI_EmitPurple")}};
		return A;
	}

	UStaticMesh* Mesh(const FString& Path)
	{
		FString Dir, Name;
		if (!Path.Split(TEXT("/"), &Dir, &Name, ESearchCase::CaseSensitive, ESearchDir::FromEnd))
		{
			Name = Path;
		}
		const FString Full = FString::Printf(TEXT("/Game/Meshes/%s.%s"), *Path, *Name);
		if (UStaticMesh* M = FindObject<UStaticMesh>(nullptr, *Full))
		{
			return M;
		}
		static TSet<FString> Missing;
		if (Missing.Contains(Full))
		{
			return LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Meshes/Basic/SM_Cube.SM_Cube"));
		}
		if (FPackageName::DoesPackageExist(FString::Printf(TEXT("/Game/Meshes/%s"), *Path)))
		{
			if (UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, *Full))
			{
				return M;
			}
		}
		Missing.Add(Full);
		UE_LOG(LogTC, Warning, TEXT("Missing mesh %s"), *Full);
		return LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Meshes/Basic/SM_Cube.SM_Cube"));
	}
	UMaterialInterface* Material(const FString& Name)
	{
		return LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Materials/%s.%s"), *Name, *Name));
	}
	UTexture2D* Icon(FName Id)
	{
		static TMap<FName, TWeakObjectPtr<UTexture2D>> Cache;
		if (TWeakObjectPtr<UTexture2D>* C = Cache.Find(Id))
		{
			if (C->IsValid())
			{
				return C->Get();
			}
		}
		const FString N = FString::Printf(TEXT("/Game/UI/Icons/I_%s"), *Id.ToString());
		UTexture2D* T = FPackageName::DoesPackageExist(N) ? LoadObject<UTexture2D>(nullptr, *(N + TEXT(".I_") + Id.ToString())) : nullptr;
		if (T)
		{
			T->AddToRoot();
		}
		Cache.Add(Id, T);
		return T;
	}
}
