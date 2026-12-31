#pragma once

#include "CoreMinimal.h"
#include "TCTypes.h"

class UStaticMesh;
class UMaterialInterface;

enum class ETCWeaponKind : uint8 { Melee, Hitscan, Projectile, Flame, Beam, Cryo, Throw, Capture, Manipulator, Scanner, Medkit, Designator, Rope, Foam };
/** Tools never aim down sights and do not shoot. */
inline bool TCIsTool(ETCWeaponKind K) { return K == ETCWeaponKind::Manipulator || K == ETCWeaponKind::Rope; }

struct FTCWeaponDef
{
	FName Id;
	const TCHAR* Name;
	const TCHAR* Desc;
	ETCWeaponKind Kind = ETCWeaponKind::Hitscan;
	float Damage = 20.f;
	float Rpm = 400.f;
	int32 Mag = 30;
	float Reload = 2.f;
	float Spread = 1.f;
	/** Metres. */
	float Range = 200.f;
	int32 Pellets = 1;
	/** Splash radius in metres. */
	float Splash = 0.f;
	/** Projectile speed in m/s. */
	float Speed = 0.f;
	float Recoil = 1.f;
	float ZoomFov = 65.f;
	bool bAuto = true;
	/** Hangs beside the elevators for emergencies: not in the loadout, not saved. */
	bool bBorrowed = false;
	bool bPistolPose = false;
	FName Tech = NAME_None;
	float AmmoCost = 1.f;
	FName Sound = TEXT("Rifle");
	FLinearColor Tracer = FLinearColor(1.f, .75f, .35f);
	/** Metres: muzzle offset along the barrel from the grip. */
	float Muzzle = .55f;
};

enum class ETCVehicleKind : uint8 { Wheeled, Tracked, Heli, Hover, Drone };

struct FTCVehicleGun
{
	FName Id;                 // weapon behaviour: MG, Cannon, Minigun, Rockets, Autocannon
	FVector Mount;            // metres in body space
	int32 Seat = 0;
	float Damage = 30.f;
	float Rpm = 600.f;
	float Splash = 0.f;
	bool bTurret = true;      // uses the turret + gun meshes
};

struct FTCVehicleDef
{
	FName Id;
	const TCHAR* Name;
	const TCHAR* Desc;
	ETCVehicleKind Kind = ETCVehicleKind::Wheeled;
	float Mass = 3000.f;
	float Hp = 800.f;
	/** m/s and m/s^2. */
	float MaxSpeed = 25.f;
	float Accel = 6.f;
	/** deg/s at full lock. */
	float Turn = 60.f;
	int32 Seats = 4;
	float WheelRadius = .5f;
	/** x, y pairs in metres (left side; mirrored automatically). */
	TArray<FVector2D> Wheels;
	float RideHeight = .55f;
	/** Collision box: size + centre height, metres. */
	FVector Box = FVector(4.5, 2.1, 1.4);
	float BoxZ = 1.1f;
	float CamDist = 9.f;
	float CamHeight = 3.f;
	TArray<FTCVehicleGun> Guns;
	FVector DriverEye = FVector(.3, .45, 1.5);
	float Money = 1000.f;
	float Materials = 100.f;
	FName Tech = NAME_None;
	/** Rotor hub positions (metres) for helicopters. */
	FVector Rotor = FVector::ZeroVector;
	FVector TailRotor = FVector::ZeroVector;
	FName Engine = TEXT("EngineTruck");
	/** Supplies it can carry; 0 = none. */
	float Cargo = 0.f;
	/** Where the load shows: x, y, z and size of a crate, in metres. */
	TArray<FVector4f> Crates;
};

enum class ETCFunc : uint8
{
	None, Light, Generator, Solar, Wind, Reactor, Battery, RainCollector, Purifier, Tank, Greenhouse, FarmPlot, Fence, Turret, RadioTower, SatDish, Radar, Computer, Lab, Bed, MedStation, Storage,
	Ammo, Siren, Searchlight, Shield, Repeller, Mine, Cell, Helipad, VehiclePad, Superweapon, Comfort, Kitchen, Workshop, Sonic, Tesla, FlameTurret, Watchtower, Barbed, WeaponRack, Speaker, Campfire, Coop
};

struct FTCObjectDef
{
	FName Id;
	const TCHAR* Name;
	const TCHAR* Desc;
	const TCHAR* Category;
	/** /Game/Meshes/<Mesh> */
	FString Mesh;
	float Materials = 10.f;
	float Money = 0.f;
	/** +produces / -consumes, kW */
	float Power = 0.f;
	float Hp = 200.f;
	ETCFunc Func = ETCFunc::None;
	/** Function strength: production per hour, damage, radius... */
	float Param = 0.f;
	float Param2 = 0.f;
	FName Tech = NAME_None;
	/** Basic part: can be tinted, resized materials, physics unfrozen. */
	bool bPart = false;
	/** Grid the pivot snaps to by default (cm). */
	float Snap = 50.f;
	/** Office modules: the pivot sits on the grid, so walls, floors and stairs meet exactly. */
	bool bPivot = false;
	/** Weapon profile for turrets. */
	float Rpm = 0.f;
	float Range = 0.f;
	float Splash = 0.f;
	FName Sound = NAME_None;
};

enum class ETCBranch : uint8 { Biology, Weapons, Defense, Engineering, Life, Supersoldier, Superweapon, Count };

struct FTCTechDef
{
	FName Id;
	const TCHAR* Name;
	const TCHAR* Desc;
	ETCBranch Branch;
	float Cost;
	TArray<FName> Req;
	int32 Samples = 0;
};

struct FTCRoomDef
{
	ETCRoom Type;
	/** Minimum footprint in cells. */
	int32 MinW, MinH;
	float MatPerCell;
	float MoneyPerCell;
	const TCHAR* Desc;
	FName Tech;
	/** Can the player build it (corridors and stairs are automatic). */
	bool bBuildable;
	bool bUnderOnly;
};

struct FTCMissionDef
{
	FName Id;
	const TCHAR* Name;
	const TCHAR* Desc;
	int32 MinSquad;
	float Difficulty;
	float Hours;
	FTCStock Reward;
	ETCOfficeType Target;
};

/** Read-only game data. */
namespace TCCat
{
	const TArray<FTCWeaponDef>& Weapons();
	const FTCWeaponDef* Weapon(FName Id);
	const TArray<FTCVehicleDef>& Vehicles();
	const FTCVehicleDef* Vehicle(FName Id);
	const TArray<FTCObjectDef>& Objects();
	const FTCObjectDef* Object(FName Id);
	/** Which object looks like this mesh, None if there is none. */
	FName ByMesh(const FString& Mesh);
	const TArray<FTCTechDef>& Techs();
	const FTCTechDef* Tech(FName Id);
	const TArray<FTCRoomDef>& Rooms();
	const FTCRoomDef* Room(ETCRoom T);
	const TCHAR* BranchName(ETCBranch B);
	FLinearColor BranchColor(ETCBranch B);
	/** Paints and finishes offered for basic parts: display name + material asset. */
	const TArray<TPair<const TCHAR*, const TCHAR*>>& Finishes();

	UStaticMesh* Mesh(const FString& Path);
	UMaterialInterface* Material(const FString& Name);
	class UTexture2D* Icon(FName Id);
}
