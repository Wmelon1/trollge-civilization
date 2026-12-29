#include "TCScatter.h"
#include "TrollgeCivilization.h"
#include "TCTerrain.h"
#include "Components/CapsuleComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "Materials/MaterialInterface.h"

namespace
{
	constexpr double SolidCell = 2400.0;
	uint32 SolidKey(double X, double Y)
	{
		return (uint32(FMath::FloorToInt32(X / SolidCell) + 4096) << 16) | uint32(FMath::FloorToInt32(Y / SolidCell) + 4096);
	}
}

ATCScatter::ATCScatter()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

UInstancedStaticMeshComponent* ATCScatter::Layer(const TCHAR* Mesh, bool bShadow, float WpoDist, float CullEnd)
{
	UStaticMesh* SM = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Meshes/Nature/%s.%s"), Mesh, Mesh));
	UInstancedStaticMeshComponent* C = NewObject<UInstancedStaticMeshComponent>(this);
	C->SetCanEverAffectNavigation(false);
	C->SetStaticMesh(SM);
	C->SetMobility(EComponentMobility::Static);
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetCastShadow(bShadow);
	C->bAffectDistanceFieldLighting = false;
	// bounced light and reflections only need the big things
	C->SetVisibleInRayTracing(CullEnd <= 0.f);
	C->SetWorldPositionOffsetDisableDistance(WpoDist);
	// swaying leaves do not redraw their cached shadows
	C->ShadowCacheInvalidationBehavior = EShadowCacheInvalidationBehavior::Rigid;
	if (CullEnd > 0)
	{
		C->SetCullDistances(int32(CullEnd * 0.8f), int32(CullEnd));
	}
	C->SetupAttachment(RootComponent);
	C->RegisterComponent();
	Dressing.Add(C);
	return C;
}

void ATCScatter::BeginPlay()
{
	Super::BeginPlay();
	Build();
	for (int32 i = 0; i < 180; ++i)
	{
		UCapsuleComponent* C = NewObject<UCapsuleComponent>(this);
		C->InitCapsuleSize(30.f, 400.f);
		C->SetCollisionObjectType(ECC_WorldStatic);
		C->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		C->SetCollisionResponseToAllChannels(ECR_Block);
		C->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
		C->SetCanEverAffectNavigation(false);
		C->SetUsingAbsoluteLocation(true);
		C->SetupAttachment(RootComponent);
		C->RegisterComponent();
		C->SetWorldLocation(FVector(0, 0, -900000));
		Pool.Add(C);
	}
}

void ATCScatter::Build()
{
	const UTCTerrain* T = UTCTerrain::Get(this);
	if (!T || !T->bLoaded)
	{
		return;
	}
	const double T0 = FPlatformTime::Seconds();
	struct FKind
	{
		const TCHAR* Mesh;
		float Trunk;
		float SMin, SMax;
		bool bShadow;
		float Wpo, Cull;
		TArray<FTransform> X;
	};
	FKind Kinds[] = {
		{TEXT("SM_Pine_A"), 34, .85f, 1.25f, true, 6000, 0}, {TEXT("SM_Pine_B"), 26, .8f, 1.25f, true, 6000, 0}, {TEXT("SM_Pine_C"), 18, .7f, 1.3f, true, 5000, 0}, {TEXT("SM_PineDead_A"), 24, .8f, 1.2f, true, 1, 0},
		{TEXT("SM_Oak_A"), 34, .85f, 1.25f, true, 6000, 0}, {TEXT("SM_Oak_B"), 28, .8f, 1.25f, true, 6000, 0}, {TEXT("SM_OakDry_A"), 28, .8f, 1.2f, true, 6000, 0}, {TEXT("SM_OakDead_A"), 28, .8f, 1.2f, true, 1, 0},
		{TEXT("SM_Bush_A"), 0, .7f, 1.5f, true, 4000, 60000}, {TEXT("SM_Bush_B"), 0, .7f, 1.5f, true, 4000, 60000},
		{TEXT("SM_Rock_A"), 105, .7f, 1.5f, true, 1, 0}, {TEXT("SM_Rock_B"), 52, .6f, 1.6f, true, 1, 70000}, {TEXT("SM_Rock_C"), 185, .7f, 1.4f, true, 1, 0}, {TEXT("SM_Rock_E"), 270, .8f, 1.6f, true, 1, 0},
		{TEXT("SM_Log_A"), 0, .8f, 1.3f, true, 1, 60000}, {TEXT("SM_Stump_A"), 34, .8f, 1.5f, true, 1, 50000}};
	enum { PineA, PineB, PineC, PineDead, OakA, OakB, OakDry, OakDead, BushA, BushB, RockA, RockB, RockC, RockE, LogA, StumpA };

	FRandomStream R(90210);
	auto Place = [&](int32 K, double X, double Y, float Sink, bool bAlign)
	{
		FKind& Q = Kinds[K];
		const float S = R.FRandRange(Q.SMin, Q.SMax);
		FQuat Rot = FQuat(FVector::UpVector, R.FRandRange(0.f, 2 * PI));
		if (bAlign)
		{
			Rot = FQuat::FindBetweenNormals(FVector::UpVector, FMath::Lerp(FVector::UpVector, T->Normal(X, Y), 0.8).GetSafeNormal()) * Rot;
		}
		const FVector P(X, Y, T->Height(X, Y) - Sink * S);
		Q.X.Add(FTransform(Rot, P, FVector(S)));
		if (Q.Trunk > 0)
		{
			Solids.FindOrAdd(SolidKey(X, Y)).Add({FVector3f(P), Q.Trunk * S});
		}
	};
	const double Step = 1050.0;
	const int32 N = int32(TC::WorldHalf * 2 / Step);
	for (int32 iy = 0; iy < N; ++iy)
	{
		for (int32 ix = 0; ix < N; ++ix)
		{
			const double X = -TC::WorldHalf + (ix + R.FRandRange(0.08f, 0.92f)) * Step;
			const double Y = -TC::WorldHalf + (iy + R.FRandRange(0.08f, 0.92f)) * Step;
			const float F = T->Forest(X, Y);
			const float Roll = R.FRand();
			const float Kind = R.FRand();
			const bool bTree = Roll < F * 0.62f + 0.0045f;
			const bool bBush = !bTree && Roll < F * 0.62f + 0.03f + F * 0.10f;
			const bool bRock = !bTree && !bBush && Roll > 0.9955f;
			const bool bLog = !bTree && !bBush && !bRock && F > 0.35f && Roll > 0.982f;
			if (!(bTree || bBush || bRock || bLog) || T->Cleared(X, Y) > 0.02f || T->InLake(X, Y))
			{
				continue;
			}
			const float Sl = T->Slope(X, Y);
			if (bTree && Sl < 0.75f)
			{
				// broad regions favour conifers or broadleaf woods; everywhere some trees have died
				const float Region = FMath::PerlinNoise2D(FVector2D(X, Y) / 90000.0) + FMath::PerlinNoise2D(FVector2D(X + 7000, Y) / 21000.0) * 0.35f;
				if (Kind < 0.09f)
				{
					Place(Region > 0 ? PineDead : OakDead, X, Y, 8, false);
				}
				else if (Region > -0.08f)
				{
					Place(Kind < 0.45f ? PineA : Kind < 0.78f ? PineB : PineC, X, Y, 8, false);
				}
				else
				{
					Place(Kind < 0.42f ? OakA : Kind < 0.80f ? OakB : OakDry, X, Y, 8, false);
				}
			}
			else if (bBush)
			{
				Place(Kind < 0.66f ? BushA : BushB, X, Y, 4, true);
			}
			else if (bRock || (bTree && Sl >= 0.75f && Kind < 0.05f))
			{
				Place(Kind < 0.36f ? RockA : Kind < 0.74f ? RockB : Kind < 0.93f ? RockC : RockE, X, Y, 14, true);
			}
			else if (bLog)
			{
				Place(Kind < 0.5f ? LogA : StumpA, X, Y, 4, true);
			}
		}
	}
	int32 Total = 0;
	for (FKind& K : Kinds)
	{
		if (K.X.Num())
		{
			Layer(K.Mesh, K.bShadow, K.Wpo, K.Cull)->AddInstances(K.X, false, true, false);
			Total += K.X.Num();
		}
	}

	// lakes
	UStaticMesh* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Meshes/Basic/SM_Plane.SM_Plane"));
	UMaterialInterface* Water = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Water.M_Water"));
	for (const FTCLakeDef& L : T->Lakes)
	{
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
		C->SetCanEverAffectNavigation(false);
		C->SetStaticMesh(Plane);
		if (Water)
		{
			C->SetMaterial(0, Water);
		}
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCastShadow(false);
		C->SetupAttachment(RootComponent);
		C->RegisterComponent();
		C->SetWorldLocationAndRotation(L.Location, FRotator::ZeroRotator);
		C->SetWorldScale3D(FVector(L.Radius * 2.7f / 100.f, L.Radius * 2.7f / 100.f, 1));
	}
	UE_LOG(LogTC, Display, TEXT("Scatter: %d instances in %.0f ms"), Total, (FPlatformTime::Seconds() - T0) * 1000.0);
}

void ATCScatter::Tick(float Dt)
{
	Super::Tick(Dt);
	Timer -= Dt;
	if (Timer > 0.f)
	{
		return;
	}
	Timer = 0.2f;
	TArray<FVector> Focus;
	for (TActorIterator<APawn> It(GetWorld()); It && Focus.Num() < 24; ++It)
	{
		if (!It->IsHidden())
		{
			Focus.Add(It->GetActorLocation());
		}
	}
	bool bMoved = Focus.Num() != LastFocus.Num();
	for (int32 i = 0; !bMoved && i < Focus.Num(); ++i)
	{
		bMoved = FVector::DistSquared(Focus[i], LastFocus[i]) > FMath::Square(350.0);
	}
	if (!bMoved)
	{
		return;
	}
	LastFocus = Focus;
	struct FNear
	{
		double D;
		FSolid S;
	};
	TArray<FNear> Near;
	const double Reach = 2600.0;
	for (const FVector& F : Focus)
	{
		for (int32 oy = -1; oy <= 1; ++oy)
		{
			for (int32 ox = -1; ox <= 1; ++ox)
			{
				if (const TArray<FSolid>* L = Solids.Find(SolidKey(F.X + ox * SolidCell, F.Y + oy * SolidCell)))
				{
					for (const FSolid& S : *L)
					{
						const double D = FVector::DistSquaredXY(F, FVector(S.P));
						if (D < Reach * Reach)
						{
							Near.Add({D, S});
						}
					}
				}
			}
		}
	}
	Near.Sort([](const FNear& A, const FNear& B) { return A.D < B.D; });
	for (int32 i = 0; i < Pool.Num(); ++i)
	{
		if (Near.IsValidIndex(i))
		{
			Pool[i]->SetCapsuleSize(Near[i].S.R, FMath::Max(Near[i].S.R, Near[i].S.R > 50 ? Near[i].S.R : 420.f), false);
			Pool[i]->SetWorldLocation(FVector(Near[i].S.P) + FVector(0, 0, Near[i].S.R > 50 ? Near[i].S.R * 0.25f : 380.f));
		}
		else if (Pool[i]->GetComponentLocation().Z > -800000)
		{
			Pool[i]->SetWorldLocation(FVector(0, 0, -900000));
		}
	}
}
