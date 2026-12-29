#pragma once

#include "CoreMinimal.h"
#include "TCTypes.h"

/** What a person can do at a place inside an office. */
enum class ETCSpot : uint8 { Desk, Lab, Console, Bed, Eat, Relax, Patient, Treat, Cook, Grow, Bench, Counsel, Client, Command, Post, Toilet, Train, Stand, Shelter, Count };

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
};

struct FTCDoorDef
{
	uint32 Edge = 0;
	FVector P = FVector::ZeroVector;
	float Yaw = 0.f;
	/** 0 office, 1 entry (double), 2 garage, 3 blast */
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
};

struct FTCUseDef
{
	ETCUse Type = ETCUse::None;
	FVector P = FVector::ZeroVector;
	float Radius = 90.f;
	int32 Room = 0;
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
	/** Points just outside the entrances. */
	TArray<FVector> Entrances;
	TMap<uint32, uint8> EdgeKind;
	FIntRect Bounds = FIntRect(0, 0, 0, 0);
	int32 Lowest = 0, Highest = 0;
	float RoofZ = 0.f;
};

namespace TCPlan
{
	/** Vertical core (stairs + elevator) of every office: cells -1..0 / -1..0. */
	inline bool IsHall(ETCRoom T) { return T == ETCRoom::Corridor || T == ETCRoom::Lobby; }
	/** Dir 0: the +X side of the cell, 1: the +Y side. */
	inline uint32 Edge(int32 F, int32 X, int32 Y, int32 Dir) { return (uint32(F + 64) << 24) | (uint32(X + 512) << 13) | (uint32(Y + 512) << 2) | uint32(Dir) | 2u; }
	inline void Unpack(uint32 E, int32& F, int32& X, int32& Y, int32& Dir) { F = int32(E >> 24) - 64; X = int32((E >> 13) & 2047) - 512; Y = int32((E >> 2) & 2047) - 512; Dir = int32(E & 1); }
	inline FVector CellCenter(int32 F, int32 X, int32 Y) { return FVector((X + .5) * TC::Cell, (Y + .5) * TC::Cell, F * TC::Storey); }

	/** Starting floor plan. */
	TArray<FTCRoom> Initial(ETCOfficeType Type, const FString& Specialty, int32 Seed);
	/** Builds everything visible and usable. Broken: destroyed windows/walls. */
	void Build(const TArray<FTCRoom>& Rooms, const TSet<uint32>& Broken, int32 Seed, ETCOfficeType Type, bool bSign, FTCLayout& Out);
	/** Can a room be added here? Reason is filled when it cannot. */
	bool CanPlace(const TArray<FTCRoom>& Rooms, const FTCRoom& R, bool bWings, FString& Reason);
	/** Lowest floor in the plan. */
	int32 Lowest(const TArray<FTCRoom>& Rooms);
}
