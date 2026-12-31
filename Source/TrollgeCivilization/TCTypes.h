#pragma once

#include "CoreMinimal.h"
#include "TCTypes.generated.h"

namespace TC
{
	/** Office building grid. */
	constexpr float Cell = 400.f;
	constexpr float Storey = 440.f;
	/** Half extent of the playable world. */
	constexpr float WorldHalf = 403200.f;
	constexpr int32 MaxOffices = 16;
	/** Collision channel for bullets (see DefaultEngine.ini). */
	constexpr ECollisionChannel Shot = ECC_GameTraceChannel1;
	/** Random float; accepts any mix of numbers. */
	inline float Rnd(double A, double B) { return FMath::FRandRange(float(A), float(B)); }
}

/** Trollge life cycle: Docile -> Hostile -> (dies) Reformed -> (dies again) Tangled. */
UENUM(BlueprintType)
enum class ETCPhase : uint8
{
	Docile,
	Hostile,
	Reformed,
	Tangled,
	Count UMETA(Hidden)
};

UENUM(BlueprintType)
enum class ETCRole : uint8
{
	Civilian,
	Researcher,
	Doctor,
	MilitaryDirector,
	Manager,
	Guard,
	Soldier,
	Supersoldier,
	Engineer,
	Farmer,
	Cook,
	RadioOperator,
	Counselor,
	Count UMETA(Hidden)
};

UENUM(BlueprintType)
enum class ETCRes : uint8
{
	Money,
	Food,
	Water,
	Medicine,
	Materials,
	Ammo,
	Power,
	Samples,
	Count UMETA(Hidden)
};

UENUM(BlueprintType)
enum class ETCRoom : uint8
{
	None,
	Corridor,
	Lobby,
	Stairs,
	OpenOffice,
	Meeting,
	Command,
	Lab,
	Infirmary,
	Cafeteria,
	Barracks,
	Dormitory,
	Armory,
	Storage,
	Radio,
	Workshop,
	Recreation,
	Restroom,
	ServerRoom,
	Containment,
	Hydroponics,
	PowerPlant,
	WaterPlant,
	Bunker,
	SuperweaponLab,
	Counseling,
	Garage,
	SoldierLab,
	/** A Director's own office. */
	Director,
	Range,
	Count UMETA(Hidden)
};

UENUM(BlueprintType)
enum class ETCOfficeType : uint8
{
	HQ,
	Bustling,
	Struggling,
	Military,
	Abandoned,
	Overrun
};

/** What an NPC is currently trying to do. */
UENUM(BlueprintType)
enum class ETCTask : uint8
{
	Idle,
	Work,
	Eat,
	Sleep,
	Relax,
	Heal,
	Wander,
	Follow,
	Hold,
	Guard,
	Patrol,
	Squad,
	Fight,
	Flee,
	Repair,
	Board,
	Talk,
	Dead,
	Lab
};

UENUM(BlueprintType)
enum class ETCFormation : uint8
{
	Phalanx,
	Line,
	Column,
	Wedge,
	Circle,
	Loose,
	Count UMETA(Hidden)
};

UENUM(BlueprintType)
enum class ETCSquadOrder : uint8
{
	Follow,
	Hold,
	MoveTo,
	AttackMove,
	Charge,
	Defend,
	ReturnHome,
	Count UMETA(Hidden)
};

UENUM(BlueprintType)
enum class ETCWeather : uint8
{
	Clear,
	Cloudy,
	Fog,
	Rain,
	Storm,
	InkRain
};

UENUM(BlueprintType)
enum class ETCAlert : uint8
{
	Info,
	Good,
	Warning,
	Danger,
	Research,
	Radio,
	Mission
};

/** A bundle of every stockpiled resource. */
USTRUCT(BlueprintType)
struct FTCStock
{
	GENERATED_BODY()

	UPROPERTY()
	float V[8] = {0, 0, 0, 0, 0, 0, 0, 0};

	float& operator[](ETCRes R) { return V[int32(R)]; }
	float operator[](ETCRes R) const { return V[int32(R)]; }
	static FTCStock Make(float Money, float Food = 0, float Water = 0, float Med = 0, float Mat = 0, float Ammo = 0, float Power = 0, float Samples = 0)
	{
		FTCStock S;
		S.V[0] = Money; S.V[1] = Food; S.V[2] = Water; S.V[3] = Med; S.V[4] = Mat; S.V[5] = Ammo; S.V[6] = Power; S.V[7] = Samples;
		return S;
	}
	bool Covers(const FTCStock& Cost) const
	{
		for (int32 i = 0; i < 8; ++i)
		{
			if (Cost.V[i] > 0 && V[i] < Cost.V[i])
			{
				return false;
			}
		}
		return true;
	}
	void Add(const FTCStock& O, float Mul = 1.f)
	{
		for (int32 i = 0; i < 8; ++i)
		{
			V[i] = FMath::Max(0.f, V[i] + O.V[i] * Mul);
		}
	}
	bool IsZero() const
	{
		for (float F : V)
		{
			if (F != 0) return false;
		}
		return true;
	}
	/** Room it takes on a vehicle: one unit per item, money hardly any, electricity does not travel. */
	float Bulk() const { return V[0] * .02f + V[1] + V[2] + V[3] + V[4] + V[5] + V[7]; }
	/** Part of everything. */
	FTCStock Share(float K) const
	{
		FTCStock S;
		for (int32 i = 0; i < 8; ++i) S.V[i] = V[i] * K;
		return S;
	}
};

/** One room of an office floor plan, in building cells. Floor 0/1 are above ground, negatives are basements. */
USTRUCT(BlueprintType)
struct FTCRoom
{
	GENERATED_BODY()

	UPROPERTY() int32 Id = 0;
	UPROPERTY() ETCRoom Type = ETCRoom::None;
	UPROPERTY() int8 Floor = 0;
	UPROPERTY() int16 X = 0;
	UPROPERTY() int16 Y = 0;
	UPROPERTY() uint8 W = 1;
	UPROPERTY() uint8 H = 1;
	/** 0..1 while under construction. */
	UPROPERTY() float Built = 1.f;
	/** Which arrangement of furniture and doors: the planner tries the next one when somebody could not get through. */
	UPROPERTY() uint8 Look = 0;

	bool Contains(int32 CX, int32 CY) const { return CX >= X && CY >= Y && CX < X + W && CY < Y + H; }
	int32 Area() const { return int32(W) * int32(H); }
};

/** Damage report shared by players, NPCs, structures and vehicles. */
struct FTCHit
{
	float Damage = 0.f;
	FVector Location = FVector::ZeroVector;
	FVector Direction = FVector::ForwardVector;
	AActor* Instigator = nullptr;
	/** Trollge phase that dealt it, Count when it was a human weapon. */
	ETCPhase FromPhase = ETCPhase::Count;
	bool bExplosive = false;
};

UINTERFACE()
class UTCTarget : public UInterface
{
	GENERATED_BODY()
};

/** Anything a Trollge can attack or a weapon can hurt. */
class ITCTarget
{
	GENERATED_BODY()
public:
	virtual bool TCIsAlive() const { return true; }
	/** Humans attract Trollge; structures are only attacked when they block or provoke. */
	virtual bool TCIsHuman() const { return false; }
	virtual float TCThreat() const { return 1.f; }
	virtual void TCDamage(const FTCHit& Hit) {}
	virtual FVector TCAimPoint() const { return FVector::ZeroVector; }
	virtual float TCRadius() const { return 40.f; }
};

namespace TC
{
	const TCHAR* RoleName(ETCRole R);
	const TCHAR* RoleShort(ETCRole R);
	FLinearColor RoleColor(ETCRole R);
	const TCHAR* ResName(ETCRes R);
	FLinearColor ResColor(ETCRes R);
	const TCHAR* PhaseName(ETCPhase P);
	const TCHAR* RoomName(ETCRoom R);
	const TCHAR* TaskName(ETCTask T);
	const TCHAR* FormationName(ETCFormation F);
	const TCHAR* OrderName(ETCSquadOrder O);
	const TCHAR* WeatherName(ETCWeather W);
	const TCHAR* OfficeTypeName(ETCOfficeType T);
	FLinearColor AlertColor(ETCAlert A);
	FString Num(float V);
	/** "120 food, 40 water". */
	FString Goods(const FTCStock& S);
	bool IsCombatRole(ETCRole R);
}
