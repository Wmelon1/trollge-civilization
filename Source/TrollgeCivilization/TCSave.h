#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "TCGameState.h"
#include "TCOffice.h"
#include "TCBuildable.h"
#include "TCSave.generated.h"

USTRUCT()
struct FTCSavedOffice
{
	GENERATED_BODY()
	UPROPERTY() int32 Index = 0;
	UPROPERTY() FVector At = FVector::ZeroVector;
	UPROPERTY() FString Name;
	UPROPERTY() FString Spec;
	UPROPERTY() ETCOfficeType Type = ETCOfficeType::HQ;
	UPROPERTY() TArray<FTCRoom> Rooms;
	UPROPERTY() TArray<uint32> Broken;
	UPROPERTY() FTCStock Stock;
	UPROPERTY() FTCOfficeStats Stats;
	UPROPERTY() FTCAutopilot Auto;
	UPROPERTY() float Relation = 50.f;
	UPROPERTY() bool bKnown = false;
	UPROPERTY() TArray<uint8> Specimens;
	UPROPERTY() TArray<FTCPerson> People;
	UPROPERTY() int32 NextPerson = 1;
	UPROPERTY() bool bRuinSearched = false;
	UPROPERTY() int32 Layout = 0;
	/** Furniture that was carried off (FTCPiece::Key). */
	UPROPERTY() TArray<uint32> Taken;
};

USTRUCT()
struct FTCSavedObject
{
	GENERATED_BODY()
	UPROPERTY() FName Id;
	UPROPERTY() FTransform T;
	UPROPERTY() uint8 Finish = 0;
	UPROPERTY() uint8 Hp = 100;
	UPROPERTY() bool bOn = true;
	UPROPERTY() bool bLoose = false;
	UPROPERTY() uint8 State = 0;
	/** Furniture of an office: which piece, whose, and what belongs to it. */
	UPROPERTY() uint32 Key = 0;
	UPROPERTY() int32 Base = 0;
	UPROPERTY() TArray<FTCKit> Kit;
};

USTRUCT()
struct FTCSavedVehicle
{
	GENERATED_BODY()
	UPROPERTY() FName Id;
	UPROPERTY() FVector At = FVector::ZeroVector;
	UPROPERTY() float Yaw = 0.f;
	UPROPERTY() float Hp = 1.f;
	/** Office that owns it, 0 = ours. */
	UPROPERTY() int32 Base = 0;
	UPROPERTY() bool bForWork = true;
	UPROPERTY() FTCStock Cargo;
};

/** Supplies lying around: in ruins, beside wrecks. */
USTRUCT()
struct FTCSavedLoot
{
	GENERATED_BODY()
	UPROPERTY() FVector At = FVector::ZeroVector;
	UPROPERTY() float Yaw = 0.f;
	UPROPERTY() FTCStock Content;
	UPROPERTY() int32 Mission = 0;
	UPROPERTY() uint8 Look = 0;
};

/** A rope between two of: a place, a saved object, a saved vehicle, an inhabitant. */
USTRUCT()
struct FTCSavedRope
{
	GENERATED_BODY()
	/** 0 world, 1 object, 2 vehicle, 3 person. */
	UPROPERTY() uint8 KindA = 0;
	UPROPERTY() uint8 KindB = 0;
	UPROPERTY() int32 A = 0;
	UPROPERTY() int32 B = 0;
	UPROPERTY() FVector AtA = FVector::ZeroVector;
	UPROPERTY() FVector AtB = FVector::ZeroVector;
	UPROPERTY() FVector OutA = FVector::UpVector;
	UPROPERTY() FVector OutB = FVector::UpVector;
	UPROPERTY() float Length = 500.f;
	UPROPERTY() uint8 Style = 0;
};

USTRUCT()
struct FTCSavedTroll
{
	GENERATED_BODY()
	UPROPERTY() FVector3f P = FVector3f::ZeroVector;
	UPROPERTY() uint8 Phase = 0;
	UPROPERTY() float Hp = 1.f;
	UPROPERTY() float Timer = 0.f;
	UPROPERTY() uint8 State = 0;
	UPROPERTY() bool bLoner = false;
};

USTRUCT()
struct FTCSavedPlayer
{
	GENERATED_BODY()
	UPROPERTY() FString Name;
	UPROPERTY() FVector At = FVector::ZeroVector;
	UPROPERTY() float Yaw = 0.f;
	UPROPERTY() float Health = 100.f;
	UPROPERTY() float Food = 85.f;
	UPROPERTY() float Water = 85.f;
	UPROPERTY() float Sanity = 90.f;
	UPROPERTY() float Energy = 100.f;
	UPROPERTY() TArray<FName> Weapons;
	UPROPERTY() TArray<int32> Mags;
	UPROPERTY() TArray<int32> Spares;
};

/** Small header the menu can read without loading the world. */
USTRUCT()
struct FTCSaveInfo
{
	GENERATED_BODY()
	UPROPERTY() FString Slot;
	UPROPERTY() FString Name;
	UPROPERTY() int32 Day = 1;
	UPROPERTY() int32 Population = 0;
	UPROPERTY() int32 Trollge = 0;
	UPROPERTY() uint8 Difficulty = 1;
	UPROPERTY() bool bCreative = false;
	UPROPERTY() FDateTime When;
};

UCLASS()
class UTCSaveIndex : public USaveGame
{
	GENERATED_BODY()
public:
	UPROPERTY() TArray<FTCSaveInfo> Saves;
	static UTCSaveIndex* Get();
	void Store();
};

/** The whole civilization in one file. */
UCLASS()
class UTCSaveGame : public USaveGame
{
	GENERATED_BODY()
public:
	/** 2: ropes, and the rope gun in every bag. 3: supply transports, vehicles of other offices, random floor plans, loot. */
	UPROPERTY() int32 Version = 1;
	UPROPERTY() FDateTime When;
	UPROPERTY() FTCRules Rules;
	UPROPERTY() float Hours = 32.f;
	UPROPERTY() ETCWeather Weather = ETCWeather::Clear;
	UPROPERTY() TArray<FName> Techs;
	UPROPERTY() FName CurrentTech;
	UPROPERTY() float TechProgress = 0.f;
	UPROPERTY() TArray<FName> TechQueue;
	UPROPERTY() bool bAutoResearch = true;
	UPROPERTY() int32 Kills = 0;
	UPROPERTY() int32 Deaths = 0;
	UPROPERTY() int32 PeakTrolls = 0;
	UPROPERTY() float NextRaid = 30.f;
	UPROPERTY() TArray<float> SuperCooldown;
	UPROPERTY() TArray<FTCSavedOffice> Offices;
	UPROPERTY() TArray<FTCSavedObject> Objects;
	UPROPERTY() TArray<FTCSavedVehicle> Vehicles;
	UPROPERTY() TArray<FTCSavedTroll> Trolls;
	UPROPERTY() TArray<FTCSavedRope> Ropes;
	UPROPERTY() TArray<FTCSavedPlayer> Players;
	UPROPERTY() TArray<FTCSquad> Squads;
	UPROPERTY() TArray<FTCMission> Missions;
	UPROPERTY() TArray<FTCHaul> Hauls;
	UPROPERTY() TArray<FTCSavedLoot> Loot;
	UPROPERTY() bool bFleets = false;
	UPROPERTY() int32 HaulsDone = 0;
	UPROPERTY() int32 HaulsLost = 0;
	UPROPERTY() TArray<FTCAlertMsg> Log;
	UPROPERTY() FTCToday Today;
	UPROPERTY() TArray<FTCDirector> Directors;
	/** World hours of the next emergency and the next visitor, below zero = not rolled yet. */
	UPROPERTY() float NextTrouble = -1.f;
	UPROPERTY() float NextCase = -1.f;
	UPROPERTY() bool bCat = false;
	UPROPERTY() uint8 Cat = 0;
	UPROPERTY() uint8 Troy = 0;
	UPROPERTY() int32 TroyDay = 0;
	UPROPERTY() int32 TroySince = 0;
	UPROPERTY() FTCReport Report;
	UPROPERTY() FTCSnap Since;
	UPROPERTY() TArray<float> Ledger;
	UPROPERTY() TArray<FTCScore> Scores;
	UPROPERTY() FTCLost Memory;
	UPROPERTY() int32 PeakPeople = 0;

	/** bFresh: as if no Director had ever been there (a prepared world for a server). */
	static bool Store(UWorld* W, const FString& Slot, bool bFresh = false);
	/** The staff goes on while nobody plays. */
	static void Away(UWorld* W, float Hours);
	/** Since: do not add the staff's work for the time nobody played, only tell since when (nothing if nobody ever did). */
	static bool Load(UWorld* W, const FString& Slot, FDateTime* Since = nullptr);
	/** The staff's work since then, at the speed the world was made with. */
	static void CatchUp(UWorld* W, const FDateTime& Since);
	/** Restores a returning Director's body and bag. */
	static void Welcome(class ATCCharacter* C);
	/** Keeps the state of a Director who leaves, for the next time they join. */
	static void Remember(const class ATCCharacter* C);
	/** A new world knows nobody yet. */
	static void Forget();

private:
};
