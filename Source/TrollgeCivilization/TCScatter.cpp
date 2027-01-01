#include "TCScatter.h"
#include "TrollgeCivilization.h"
#include "TCTerrain.h"
#include "TCVehicle.h"
#include "TCCatalog.h"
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
	for (int32 i = 0; i < 220; ++i)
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
		if (Q.Trunk > 0 || K == LogA)
		{
			FSolid& N = All.AddDefaulted_GetRef();
			N.P = FVector3f(P);
			N.R = (K == LogA ? 215.f : Q.Trunk) * S;
			if (K >= RockA)
			{
				N.Shape = Shaped.Num();
				Shaped.Add({Q.X.Last(), K});
			}
			Solids.FindOrAdd(SolidKey(X, Y)).Add(All.Num() - 1);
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
		ShapeMesh.Add(LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Meshes/Nature/%s.%s"), K.Mesh, K.Mesh)));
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

UPrimitiveComponent* ATCScatter::Take(const FSolid& S)
{
	if (S.Shape == INDEX_NONE)
	{
		for (UCapsuleComponent* C : Pool)
		{
			if (C->GetComponentLocation().Z > -800000) continue;
			C->SetCapsuleSize(S.R, 420.f, false);
			// put there, not moved there: a body that arrives from far below at once throws whatever touches it
			C->SetWorldLocation(FVector(S.P) + FVector(0, 0, 380), false, nullptr, ETeleportType::TeleportPhysics);
			return C;
		}
		return nullptr;
	}
	const FShaped& Q = Shaped[S.Shape];
	UStaticMesh* M = ShapeMesh[Q.Kind];
	UStaticMeshComponent* Free = nullptr;
	for (UStaticMeshComponent* C : ShapePool) if (C->GetComponentLocation().Z < -800000 && C->GetStaticMesh() == M) { Free = C; break; }
	if (!Free)
	{
		if (ShapePool.Num() >= 160) return nullptr;
		Free = NewObject<UStaticMeshComponent>(this);
		Free->SetCanEverAffectNavigation(false);
		Free->SetMobility(EComponentMobility::Movable);
		Free->SetStaticMesh(M);
		Free->SetVisibility(false);
		Free->SetHiddenInGame(true);
		Free->SetCastShadow(false);
		Free->bAffectDistanceFieldLighting = false;
		Free->SetVisibleInRayTracing(false);
		Free->SetCollisionObjectType(ECC_WorldStatic);
		Free->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		Free->SetCollisionResponseToAllChannels(ECR_Block);
		Free->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
		Free->SetUsingAbsoluteLocation(true);
		Free->SetUsingAbsoluteRotation(true);
		Free->SetUsingAbsoluteScale(true);
		Free->SetupAttachment(RootComponent);
		Free->RegisterComponent();
		ShapePool.Add(Free);
	}
	Free->SetWorldTransform(Q.X, false, nullptr, ETeleportType::TeleportPhysics);
	return Free;
}

void ATCScatter::Tick(float Dt)
{
	Super::Tick(Dt);
	Timer -= Dt;
	if (Timer > 0.f) return;
	Timer = 0.2f;
	// people first, then whatever drives; a full car park needs no solid trees
	TArray<FVector> Focus;
	TArray<const ATCVehicle*> Cars;
	for (TActorIterator<APawn> It(GetWorld()); It; ++It)
	{
		const ATCVehicle* V = Cast<ATCVehicle>(*It);
		if (!V) { if (!It->IsHidden() && Focus.Num() < 24) Focus.Add(It->GetActorLocation()); }
		else if (!V->bRail && V->Def && (V->NumRiders() > 0 || V->bEngine || V->Velocity.SizeSquared() > 900.0)) Cars.Add(V);
	}
	for (const ATCVehicle* V : Cars) if (Focus.Num() < 60) Focus.Add(V->GetActorLocation());
	bool bMoved = bWaiting || Focus.Num() != LastFocus.Num();
	for (int32 i = 0; !bMoved && i < Focus.Num(); ++i) bMoved = FVector::DistSquared(Focus[i], LastFocus[i]) > FMath::Square(350.0);
	if (!bMoved) return;
	LastFocus = Focus;
	bWaiting = false;
	TMap<int32, double> Near;
	const double Reach = 2600.0;
	for (const FVector& F : Focus)
	{
		for (int32 oy = -1; oy <= 1; ++oy)
		{
			for (int32 ox = -1; ox <= 1; ++ox)
			{
				const TArray<int32>* L = Solids.Find(SolidKey(F.X + ox * SolidCell, F.Y + oy * SolidCell));
				if (!L) continue;
				for (const int32 I : *L)
				{
					const double D = FVector::DistSquaredXY(F, FVector(All[I].P));
					if (D > Reach * Reach) continue;
					double& Q = Near.FindOrAdd(I, D);
					Q = FMath::Min(Q, D);
				}
			}
		}
	}
	for (auto It = Active.CreateIterator(); It; ++It)
	{
		if (Near.Contains(It.Key())) continue;
		if (UPrimitiveComponent* C = It.Value().Get()) C->SetWorldLocation(FVector(0, 0, -900000), false, nullptr, ETeleportType::TeleportPhysics);
		It.RemoveCurrent();
	}
	Near.ValueSort([](double A, double B) { return A < B; });
	for (const TPair<int32, double>& X : Near)
	{
		if (Active.Contains(X.Key)) continue;
		const FSolid& S = All[X.Key];
		// never inside a vehicle: that would throw it across the map. It becomes solid once the vehicle has left
		bool bInside = false;
		for (const ATCVehicle* V : Cars)
		{
			const FVector L = V->GetActorTransform().InverseTransformPositionNoScale(FVector(S.P));
			if (FMath::Abs(L.X) < V->Def->Box.X * 50.0 + S.R + 15.0 && FMath::Abs(L.Y) < V->Def->Box.Y * 50.0 + S.R + 15.0 && FMath::Abs(L.Z) < 900.0) { bInside = true; break; }
		}
		if (bInside) { bWaiting = true; continue; }
		if (UPrimitiveComponent* C = Take(S)) Active.Add(X.Key, C);
	}
}
