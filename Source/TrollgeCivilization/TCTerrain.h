#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "TCTypes.h"
#include "TCTerrain.generated.h"

struct FTCSiteDef
{
	FString Name;
	FString Type;
	FString Specialty;
	FVector Location = FVector::ZeroVector;
	float Radius = 7000.f;
	int32 Population = 0;
};

struct FTCRoadDef
{
	int32 A = 0;
	int32 B = 0;
	bool bPaved = false;
	TArray<FVector> Points;
};

struct FTCLakeDef
{
	FVector Location = FVector::ZeroVector;
	float Radius = 0.f;
};

/** Static world data shared by simulation, scattering, AI and the map screen (heights at 2 m, forests, sites, roads, lakes). */
UCLASS()
class UTCTerrain : public UGameInstanceSubsystem
{
	GENERATED_BODY()
public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	static UTCTerrain* Get(const UObject* Ctx);

	/** Ground height in cm (triangle-exact with the landscape). */
	float Height(double X, double Y) const;
	FVector Ground(double X, double Y, float Up = 0.f) const { return FVector(X, Y, Height(X, Y) + Up); }
	FVector Normal(double X, double Y) const;
	float Slope(double X, double Y) const;
	/** 0..1 forest density / cleared area (roads, forecourts). */
	float Forest(double X, double Y) const { return Sample8(ForestMap, X, Y); }
	float Cleared(double X, double Y) const { return Sample8(ClearMap, X, Y); }
	bool InLake(double X, double Y, float* OutSurface = nullptr) const;
	/** Follows the road graph between two sites; empty when they are not linked. */
	TArray<FVector> RoadRoute(int32 From, int32 To) const;
	FVector NearestRoadPoint(const FVector& P) const;
	/** March along a ray until it goes underground. */
	bool Raycast(const FVector& Start, const FVector& End, FVector& Out) const;

	TArray<FTCSiteDef> Sites;
	TArray<FTCRoadDef> Roads;
	TArray<FTCLakeDef> Lakes;
	bool bLoaded = false;

private:
	float Sample8(const TArray<uint8>& M, double X, double Y) const;
	static constexpr int32 Grid2 = 4033;
	static constexpr int32 Grid8 = 1008;
	TArray<uint16> H;
	TArray<uint8> ForestMap;
	TArray<uint8> ClearMap;
};
