#pragma once

#include "CoreMinimal.h"
#include "TCTypes.h"

/** What a person can do at a place inside an office. */
enum class ETCSpot : uint8 { Desk, Lab, Console, Bed, Eat, Relax, Patient, Treat, Cook, Grow, Bench, Counsel, Client, Command, Post, Toilet, Train, Stand, Shelter, Subject, Count };

/** Things a player can use inside an office. */
enum class ETCUse : uint8 { None, Loadout, Ammo, Research, Radio, WarTable, Heal, Eat, Drink, Sleep, Elevator, Relax, Specimen };

struct FTCPiece
{
	const TCHAR* Mesh = nullptr;
	/** Overrides material slot 0, nullptr keeps the mesh's own. */
	const TCHAR* Mat = nullptr;
	FTransform T;
	uint32 Edge = 0;
	int8 Floor = 0;
	/** 0 structure, 1 furniture, 2 no collision */
	uint8 Kind = 0;
	/** Furniture can be carried away with the manipulation gun and is known by this number; 0 = part of the building. */
	uint32 Key = 0;
	/** The piece this one belongs to and moves with: the desk of a chair. */
	uint32 Host = 0;
};

struct FTCDoorDef
{
	uint32 Edge = 0;
	FVector P = FVector::ZeroVector;
	float Yaw = 0.f;
	/** 0 office, 1 entry (double), 2 garage, 3 blast, 4 the glass one inside the Soldier Lab */
	uint8 Kind = 0;
	int8 Floor = 0;
	int32 Room = 0;
};

struct FTCSpotDef
{
	ETCSpot Type = ETCSpot::Stand;
	FVector P = FVector::ZeroVector;
	float Yaw = 0.f;
	/** Where to stand before sitting or lying down. */
	FVector Entry = FVector::ZeroVector;
	FName Anim;
	int32 Room = 0;
	ETCRoom RoomType = ETCRoom::None;
	int8 Floor = 0;
	/** The furniture it is at, and the chair somebody sits on there; 0 = none. */
	uint32 Key = 0, Seat = 0;
};

struct FTCUseDef
{
	ETCUse Type = ETCUse::None;
	FVector P = FVector::ZeroVector;
	float Radius = 90.f;
	int32 Room = 0;
	uint32 Key = 0;
};

struct FTCLampDef
{
	FVector P = FVector::ZeroVector;
	FLinearColor C = FLinearColor::White;
	float Lumens = 1800.f;
	int8 Floor = 0;
};

/** Complete, deterministic description of one building in local space (cm). */
struct FTCLayout
{
	TArray<FTCPiece> Pieces;
	TArray<FTCDoorDef> Doors;
	TArray<FTCSpotDef> Spots;
	TArray<FTCUseDef> Uses;
	TArray<FTCLampDef> Lamps;
	/** Containment tubes, for the captured specimens. */
	TArray<FVector> Cells;
	TArray<uint32> CellKeys;
	/** The Soldier Lab: middle of its floor, X from the watchers into the chamber. LabRoom 0 = there is none. */
	FTransform Lab;
	int32 LabRoom = 0;
	/** Points just outside the entrances. */
	TArray<FVector> Entrances;
	TMap<uint32, uint8> EdgeKind;
	/** Edges between two cells where people can walk through: doors, glass doors, open corridors, the stairs. */
	TSet<uint32> Ways;
	FIntRect Bounds = FIntRect(0, 0, 0, 0);
	int32 Lowest = 0, Highest = 0;
	float RoofZ = 0.f;
};

/** What somebody finds who walks through a plan with a tape measure. */
struct FTCPlanReport
{
	/** Rooms nobody can enter from the front door. */
	int32 Shut = 0;
	/** Doors with furniture in front of them, or cut off from the rest of their room. */
	int32 Blocked = 0;
	/** Places to work, sit, sleep or use something, and how many of them cannot be reached. */
	int32 Places = 0, Lost = 0;
	/** The largest piece of floor in one room that furniture shuts off, in square metres. */
	float CutOff = 0.f;
	/** Rooms with any of these problems; those where a door, a place or the room itself cannot be reached; those that cannot be entered or left through every door. */
	TArray<int32> Cramped, Hurt, Barred;
	/** What exactly is wrong (tests). */
	TArray<FString> Notes;
};

/** How hard it was to find a random plan (tests). */
struct FTCRollStats
{
	int32 Tries = 0, Misfits = 0, Unreachable = 0, Lacking = 0, Beds = 0, Lost = 0;
	TMap<FString, int32> Why;
};

namespace TCPlan
{
	/** Vertical core (stairs + elevator) of every office: cells -1..0 / -1..0. */
	inline bool IsHall(ETCRoom T) { return T == ETCRoom::Corridor || T == ETCRoom::Lobby; }
	/** Dir 0: the +X side of the cell, 1: the +Y side. */
	inline uint32 Edge(int32 F, int32 X, int32 Y, int32 Dir) { return (uint32(F + 64) << 24) | (uint32(X + 512) << 13) | (uint32(Y + 512) << 2) | uint32(Dir) | 2u; }
	inline void Unpack(uint32 E, int32& F, int32& X, int32& Y, int32& Dir) { F = int32(E >> 24) - 64; X = int32((E >> 13) & 2047) - 512; Y = int32((E >> 2) & 2047) - 512; Dir = int32(E & 1); }
	inline FVector CellCenter(int32 F, int32 X, int32 Y) { return FVector((X + .5) * TC::Cell, (Y + .5) * TC::Cell, F * TC::Storey); }

	/** The number a new room gets. */
	inline int32 NextId(const TArray<FTCRoom>& Rooms) { int32 Id = 0; for (const FTCRoom& Q : Rooms) Id = FMath::Max(Id, Q.Id); return Id + 1; }
	/** What an office is furnished with depends on this number. Whoever checks a plan has to use the same one as the building. */
	inline int32 FurnishSeed(int32 Office) { return Office * 7 + 3; }
	/** Starting floor plan. Seed: number of the office + 1. Layout: 0 = the fixed one of older worlds, anything else = a random one. */
	TArray<FTCRoom> Initial(ETCOfficeType Type, const FString& Specialty, int32 Seed, int32 Layout);
	/** Rolls rooms until every one of them can be reached and used (TCPlanner). Empty when it gives up. */
	TArray<FTCRoom> Random(ETCOfficeType Type, const FString& Specialty, int32 Seed, int32 Layout, FTCRollStats* Stats = nullptr);
	int32 CountBeds(const FTCLayout& L);
	/** Builds everything visible and usable. Broken: destroyed windows/walls. Report: also walk through it. */
	void Build(const TArray<FTCRoom>& Rooms, const TSet<uint32>& Broken, int32 Seed, ETCOfficeType Type, bool bSign, FTCLayout& Out, int32 Layout = 0, FTCPlanReport* Report = nullptr);
	/** What somebody finds who walks through one floor, once everything on it is built (or right now). */
	FTCPlanReport Walk(const TArray<FTCRoom>& Rooms, int32 Floor, int32 Seed, ETCOfficeType Type, int32 Layout, bool bNow = false);
	/** After a change on a floor: furnishes a new room, and others if necessary, so that everything can still be reached (FTCRoom::Look). False when it cannot. */
	bool Settle(TArray<FTCRoom>& Rooms, const TArray<FTCRoom>& Before, int32 Floor, int32 Seed, ETCOfficeType Type, int32 Layout);
	/** The same for a whole building that is new or comes out of a file. The fixed plan keeps its furniture unless a room cannot be entered: it costs tables. */
	bool Mend(TArray<FTCRoom>& Rooms, int32 Seed, ETCOfficeType Type, int32 Layout);
	/** Can a room be added here? Reason is filled when it cannot. */
	bool CanPlace(const TArray<FTCRoom>& Rooms, const FTCRoom& R, bool bWings, FString& Reason);
	/** Furniture that was carried off: takes it out of a plan, with everything people did there. */
	void Clear(FTCLayout& L, const TArray<uint32>& Taken);
	/** Lowest floor in the plan. */
	int32 Lowest(const TArray<FTCRoom>& Rooms);
}
