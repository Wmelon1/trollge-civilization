#include "TCOffice.h"
#include "TCSeat.h"
#include "NavigationData.h"
#include "NavigationSystem.h"
#include "TrollgeCivilization.h"
#include "TCBuildable.h"
#include "TCCatalog.h"
#include "TCDuty.h"
#include "TCFx.h"
#include "TCGameState.h"
#include "TCLab.h"
#include "TCNpc.h"
#include "TCSky.h"
#include "TCTerrain.h"
#include "TCTrollge.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/RectLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "NavigationInvokerComponent.h"
#include "Net/UnrealNetwork.h"

namespace
{
	constexpr float InteriorRange = 26000.f;
	bool IsShellPiece(const TCHAR* M)
	{
		if (FCString::Strncmp(M, TEXT("Building/SM_Bld_"), 16) != 0) return false;
		const TCHAR* N = M + 16;
		return FCString::Strncmp(N, TEXT("Ext"), 3) == 0 || FCString::Strncmp(N, TEXT("Roof"), 4) == 0 || FCString::Strncmp(N, TEXT("Parapet"), 7) == 0 || FCString::Strncmp(N, TEXT("Pillar"), 6) == 0
			|| FCString::Strncmp(N, TEXT("StairHouse"), 10) == 0 || FCString::Strncmp(N, TEXT("Sign"), 4) == 0 || FCString::Strncmp(N, TEXT("Plaza"), 5) == 0;
	}
	const FVector LiftCenter(283.0, -200.0, 0.0);
}

ATCOffice::ATCOffice()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	bAlwaysRelevant = true;
	SetNetUpdateFrequency(3.f);
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent->SetMobility(EComponentMobility::Static);
	Cab = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Cab"));
	Cab->SetupAttachment(RootComponent);
	Cab->SetMobility(EComponentMobility::Movable);
	Cab->SetCollisionProfileName(TEXT("BlockAll"));
	Cab->SetCanEverAffectNavigation(false);
	Cab->SetRelativeLocation(LiftCenter);
	for (float& W : Work) W = 0.f;
}

void ATCOffice::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ATCOffice, Index);
	DOREPLIFETIME(ATCOffice, OfficeName);
	DOREPLIFETIME(ATCOffice, Specialty);
	DOREPLIFETIME(ATCOffice, Type);
	DOREPLIFETIME(ATCOffice, Rooms);
	DOREPLIFETIME(ATCOffice, Layout);
	DOREPLIFETIME(ATCOffice, Broken);
	DOREPLIFETIME(ATCOffice, Stock);
	DOREPLIFETIME(ATCOffice, Stats);
	DOREPLIFETIME(ATCOffice, Auto);
	DOREPLIFETIME(ATCOffice, Relation);
	DOREPLIFETIME(ATCOffice, bKnown);
	DOREPLIFETIME(ATCOffice, bAlarm);
	DOREPLIFETIME(ATCOffice, Specimens);
	DOREPLIFETIME(ATCOffice, SpecOut);
	DOREPLIFETIME(ATCOffice, Taken);
	DOREPLIFETIME(ATCOffice, LiftGoal);
}

ATCOffice* ATCOffice::Closest(const UObject* Ctx, const FVector& P, float MaxDist)
{
	const ATCGameState* GS = ATCGameState::Get(Ctx);
	ATCOffice* Best = nullptr;
	double BD = FMath::Square(double(MaxDist));
	if (GS)
	{
		for (ATCOffice* O : GS->Offices)
		{
			if (O)
			{
				const double D = FVector::DistSquaredXY(O->GetActorLocation(), P);
				if (D < BD)
				{
					BD = D;
					Best = O;
				}
			}
		}
	}
	return Best;
}

void ATCOffice::Setup(int32 InIndex, const FString& InName, ETCOfficeType InType, const FString& InSpec, int32 Population, int32 InLayout)
{
	Index = InIndex;
	OfficeName = InName;
	Type = InType;
	Specialty = InSpec;
	Layout = InLayout;
	Rooms = TCPlan::Initial(InType, InSpec, InIndex + 1, Layout);
	TCPlan::Mend(Rooms, TCPlan::FurnishSeed(Index), Type, Layout);
	FRandomStream R(InIndex * 997 + 5 + Layout);
	switch (InType)
	{
	case ETCOfficeType::HQ: Stock = FTCStock::Make(1800, 860, 900, 110, 460, 1000, 40, 3); Population = FMath::Max(Population, 80); bKnown = true; Relation = 100; break;
	case ETCOfficeType::Bustling: Stock = FTCStock::Make(R.FRandRange(2000, 5200), R.FRandRange(500, 1200), R.FRandRange(500, 1200), R.FRandRange(60, 260), R.FRandRange(400, 1400), R.FRandRange(300, 900), 50, R.RandRange(0, 8)); Relation = R.FRandRange(42, 66); break;
	case ETCOfficeType::Military: Stock = FTCStock::Make(R.FRandRange(1500, 3500), R.FRandRange(300, 700), R.FRandRange(300, 700), R.FRandRange(60, 160), R.FRandRange(400, 900), R.FRandRange(2200, 5200), 50, R.RandRange(0, 6)); Relation = R.FRandRange(34, 56); break;
	case ETCOfficeType::Struggling: Stock = FTCStock::Make(R.FRandRange(200, 700), R.FRandRange(40, 140), R.FRandRange(60, 160), R.FRandRange(4, 26), R.FRandRange(80, 260), R.FRandRange(40, 220), 10, R.RandRange(0, 5)); Relation = R.FRandRange(50, 74); break;
	default: Stock = FTCStock::Make(R.FRandRange(300, 1600), R.FRandRange(20, 160), R.FRandRange(20, 90), R.FRandRange(20, 110), R.FRandRange(300, 1000), R.FRandRange(120, 700), 0, R.RandRange(0, 4)); Relation = 0; break;
	}
	if (Specialty == TEXT("Medical")) Stock[ETCRes::Medicine] += 380;
	if (Specialty == TEXT("Farming")) { Stock[ETCRes::Food] += 700; }
	if (Specialty == TEXT("Technology") || Specialty == TEXT("Science")) Stock[ETCRes::Samples] += 8;
	Stats.Pop = Population;
	if (InType == ETCOfficeType::Abandoned)
	{
		TCPlan::Build(Rooms, {}, TCPlan::FurnishSeed(Index), Type, false, Plan, Layout);
		for (const TPair<uint32, uint8>& E : Plan.EdgeKind)
		{
			if (E.Value == 1 && R.FRand() < .30f) Broken.Add(E.Key);
		}
	}
	if (IsHQ())
	{
		// a working crowd from day one
		const TPair<ETCRole, int32> Crew[] = {{ETCRole::Researcher, 12}, {ETCRole::Doctor, 5}, {ETCRole::MilitaryDirector, 2}, {ETCRole::Manager, 5}, {ETCRole::Guard, 10}, {ETCRole::Soldier, 10}, {ETCRole::Engineer, 6}, {ETCRole::Farmer, 5}, {ETCRole::Cook, 3}, {ETCRole::RadioOperator, 1}, {ETCRole::Counselor, 2}};
		int32 N = 0;
		for (const auto& C : Crew)
		{
			for (int32 i = 0; i < C.Value && N < Population; ++i, ++N) AddPerson(C.Key, false);
		}
		for (; N < Population; ++N) AddPerson(ETCRole::Civilian, false);
	}
}

void ATCOffice::BeginPlay()
{
	Super::BeginPlay();
	if (ATCGameState* GS = ATCGameState::Get(this))
	{
		if (HasAuthority() && !GS->Offices.Contains(this)) GS->Offices.Add(this);
	}
	Cab->SetStaticMesh(TCCat::Mesh(TEXT("Building/SM_Bld_ElevatorCab")));
	Cab->SetVisibility(false);
	Cab->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	LodTimer = 0.f;
}

// ------------------------------------------------------------------ queries
const FTCRoom* ATCOffice::RoomAt(const FVector& World) const
{
	const FVector L = ToLocal(World);
	const int32 F = FloorAt(World.Z), X = FMath::FloorToInt32(L.X / TC::Cell), Y = FMath::FloorToInt32(L.Y / TC::Cell);
	for (const FTCRoom& R : Rooms)
	{
		if (R.Floor == F && R.Contains(X, Y)) return &R;
	}
	return nullptr;
}

bool ATCOffice::IsInside(const FVector& World, float Pad) const
{
	const FVector L = ToLocal(World);
	if (L.Z > Plan.RoofZ - 20 || L.Z < Plan.Lowest * TC::Storey - 100) return false;
	if (L.Z < -40)
	{
		// basements reach wherever somebody dug, valleys do not count
		const int32 F = FloorAt(World.Z), P = Pad > 0.f ? 1 : 0;
		const int32 X = FMath::FloorToInt32(L.X / TC::Cell), Y = FMath::FloorToInt32(L.Y / TC::Cell);
		for (const FTCRoom& R : Rooms) if (R.Floor <= F && R.Floor >= F - 1 && X >= R.X - P && Y >= R.Y - P && X < R.X + R.W + P && Y < R.Y + R.H + P) return true;
		return false;
	}
	const FIntRect& B = Plan.Bounds;
	return L.X > B.Min.X * TC::Cell - Pad && L.X < B.Max.X * TC::Cell + Pad && L.Y > B.Min.Y * TC::Cell - Pad && L.Y < B.Max.Y * TC::Cell + Pad;
}

bool ATCOffice::IsSheltered(const FVector& World) const
{
	const FTCRoom* R = RoomAt(World);
	if (!R || R->Type != ETCRoom::Bunker || R->Built < 1.f) return false;
	for (const FTCDoorDef& D : Plan.Doors)
	{
		if (D.Room != R->Id) continue;
		const TWeakObjectPtr<ATCDoor>* A = Doors.Find(D.Edge);
		if (!A || !A->IsValid() || (*A)->bBroken) return false;
	}
	return true;
}

bool ATCOffice::Owns(const FVector& World) const
{
	const FVector L = ToLocal(World);
	const FIntRect& B = Plan.Bounds;
	return L.X > B.Min.X * TC::Cell - 7000 && L.X < B.Max.X * TC::Cell + 7000 && L.Y > B.Min.Y * TC::Cell - 7000 && L.Y < B.Max.Y * TC::Cell + 7000;
}

int32 ATCOffice::Cells(ETCRoom T) const
{
	int32 N = 0;
	for (const FTCRoom& R : Rooms)
	{
		if (R.Type == T && R.Built >= 1.f) N += R.Area();
	}
	return N;
}

bool ATCOffice::InCab(const FVector& World) const
{
	const FVector L = ToLocal(World) - LiftCenter;
	return FMath::Abs(L.X) < 100 && FMath::Abs(L.Y) < 98 && L.Z > LiftZ - 30 && L.Z < LiftZ + 250;
}

ATCNpc* ATCOffice::Actor(int32 Id) const
{
	const TWeakObjectPtr<ATCNpc>* A = Actors.Find(Id);
	return A ? A->Get() : nullptr;
}

int32 ATCOffice::CountRole(ETCRole R) const
{
	int32 N = 0;
	for (const FTCPerson& P : People) N += P.Role == R;
	return N;
}

float ATCOffice::ObjectSum(uint8 Func) const
{
	float S = 0.f;
	for (const TWeakObjectPtr<ATCBuildable>& W : Objects)
	{
		const ATCBuildable* B = W.Get();
		if (B && B->Def && uint8(B->Def->Func) == Func && (!B->Key || B->Def->Func == ETCFunc::Cell) && B->Works()) S += B->Def->Param;
	}
	return S;
}

// ------------------------------------------------------------------ geometry
void ATCOffice::Rebuild()
{
	bDirty = false;
	const double T0 = FPlatformTime::Seconds();
	FTCLayout New;
	TCPlan::Build(Rooms, TSet<uint32>(Broken), TCPlan::FurnishSeed(Index), Type, IsHQ(), New, Layout);
	TCPlan::Clear(New, Taken);
	Plan = MoveTemp(New);
	++BuildSerial;
	RebuildSpots();
	bSpecDirty = true;

	TMap<const void*, UStaticMesh*> MeshCache;
	TMap<const void*, UMaterialInterface*> MatCache;
	TMap<FIsmKey, TArray<FTransform>> Want;
	for (const FTCPiece& P : Plan.Pieces)
	{
		if (!bInterior && !IsShellPiece(P.Mesh)) continue;
		UStaticMesh*& M = MeshCache.FindOrAdd(P.Mesh);
		if (!M) M = TCCat::Mesh(P.Mesh);
		UMaterialInterface* Mat = nullptr;
		if (P.Mat)
		{
			UMaterialInterface*& Q = MatCache.FindOrAdd(P.Mat);
			if (!Q) Q = TCCat::Material(FString(TEXT("MI_")) + P.Mat);
			Mat = Q;
		}
		Want.FindOrAdd({M, Mat, P.Floor, P.Kind}).Add(P.T);
	}
	int32 Changed = 0, Count = 0;
	for (auto It = Isms.CreateIterator(); It; ++It)
	{
		if (!Want.Contains(It.Key()))
		{
			if (It.Value().C.IsValid()) It.Value().C->DestroyComponent();
			It.RemoveCurrent();
			++Changed;
		}
	}
	for (TPair<FIsmKey, TArray<FTransform>>& W : Want)
	{
		uint32 H = GetTypeHash(W.Value.Num());
		for (const FTransform& X : W.Value)
		{
			const FVector L = X.GetLocation();
			H = HashCombineFast(H, HashCombineFast(GetTypeHash(FIntVector(FMath::RoundToInt32(L.X), FMath::RoundToInt32(L.Y), FMath::RoundToInt32(L.Z))), GetTypeHash(FMath::RoundToInt32(X.Rotator().Yaw * 4))));
		}
		Count += W.Value.Num();
		FIsm& Slot = Isms.FindOrAdd(W.Key);
		if (Slot.C.IsValid() && Slot.Hash == H) continue;
		if (Slot.C.IsValid()) Slot.C->DestroyComponent();
		++Changed;
		UInstancedStaticMeshComponent* C = NewObject<UInstancedStaticMeshComponent>(this);
		C->SetCanEverAffectNavigation(W.Key.Kind < 2);                  // before the mesh is set: that already registers it for pathfinding
		C->SetMobility(EComponentMobility::Static);
		C->SetStaticMesh(const_cast<UStaticMesh*>(W.Key.Mesh));
		if (W.Key.Mat) C->SetMaterial(0, const_cast<UMaterialInterface*>(W.Key.Mat));
		if (W.Key.Kind == 2)
		{
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
		else if (W.Key.Kind == 3)
		{
			// window panes: only bodies notice them
			C->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
			C->SetCollisionObjectType(ECC_WorldStatic);
			C->SetCollisionResponseToAllChannels(ECR_Ignore);
			for (ECollisionChannel Ch : {ECC_Pawn, ECC_Vehicle, ECC_PhysicsBody, ECC_GameTraceChannel2}) C->SetCollisionResponseToChannel(Ch, ECR_Block);
			C->SetVisibility(false);
			C->SetCastShadow(false);
		}
		else
		{
			C->SetCollisionProfileName(TEXT("BlockAll"));
			C->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
			if (W.Key.Kind == 1) C->SetCollisionResponseToChannel(ECC_GameTraceChannel2, ECR_Ignore);
		}
		C->bAffectDistanceFieldLighting = W.Key.Kind == 0;
		if (W.Key.Kind == 1 || W.Key.Floor < 0) C->SetCullDistances(9000, 11000);
		C->SetupAttachment(RootComponent);
		C->AddInstances(W.Value, false, false, false);
		C->RegisterComponent();
		Slot.C = C;
		Slot.Hash = H;
	}

	// elevator leaves
	for (UStaticMeshComponent* L : LiftLeaves) if (L) L->DestroyComponent();
	LiftLeaves.Reset();
	LiftOpen.Reset();
	if (bInterior)
	{
		UStaticMesh* LM = TCCat::Mesh(TEXT("Building/SM_Bld_ElevatorLeaf"));
		for (int32 F = Plan.Lowest; F <= Plan.Highest + 1; ++F)
		{
			for (int32 s = 0; s < 2; ++s)
			{
				UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
				C->SetCanEverAffectNavigation(false);
				C->SetStaticMesh(LM);
				C->SetMobility(EComponentMobility::Movable);
				C->SetCollisionProfileName(TEXT("BlockAll"));
				C->SetupAttachment(RootComponent);
				C->RegisterComponent();
				LiftLeaves.Add(C);
			}
			LiftOpen.Add(0.f);
		}
	}
	Cab->SetVisibility(bInterior);
	Cab->SetCollisionEnabled(bInterior ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	SyncDoors();
	SyncLab();
	UE_LOG(LogTC, Display, TEXT("Office %d %s: %d rooms, %d pieces, %d components (%d rebuilt), %d places, %d doors, %.1f ms"), Index, *OfficeName, Rooms.Num(), Count, Isms.Num(), Changed, Spots.Num(), Plan.Doors.Num(), (FPlatformTime::Seconds() - T0) * 1000.0);
}

void ATCOffice::RebuildSpots()
{
	bSpotsDirty = false;
	TArray<FTCSpotDef> N = Plan.Spots;
	for (int32 i = Objects.Num() - 1; i >= 0; --i)
	{
		const ATCBuildable* B = Objects[i].Get();
		if (!B)
		{
			Objects.RemoveAtSwap(i);
			continue;
		}
		TArray<FTCSpotDef> S;
		B->Spots(S);
		for (FTCSpotDef& Q : S)
		{
			Q.P = ToLocal(Q.P);
			Q.Entry = ToLocal(Q.Entry);
			Q.Floor = int8(FloorAt(Q.P.Z + GetActorLocation().Z));
			N.Add(Q);
		}
	}
	uint32 H = N.Num();
	for (const FTCSpotDef& S : N) H = HashCombineFast(H, GetTypeHash(FIntVector(FMath::RoundToInt32(S.P.X), FMath::RoundToInt32(S.P.Y), FMath::RoundToInt32(S.P.Z))));
	if (H != SpotHash)
	{
		SpotHash = H;
		// whoever is at a place that is still there stays at it, everybody else picks a new one
		auto Mark = [](const FTCSpotDef& S) { return FIntVector(FMath::RoundToInt32(S.P.X), FMath::RoundToInt32(S.P.Y), FMath::RoundToInt32(S.P.Z) * 32 + int32(S.Type)); };
		TMap<FIntVector, int32> Old;
		for (int32 i = 0; i < Spots.Num(); ++i) Old.Add(Mark(Spots[i]), i);
		TArray<TWeakObjectPtr<ATCNpc>> Users;
		Users.SetNum(N.Num());
		TMap<int32, int32> To;
		TMap<int32, double> Shut;
		for (int32 i = 0; i < N.Num(); ++i)
		{
			const int32* Was = Old.Find(Mark(N[i]));
			if (!Was) continue;
			N[i].Entry = Spots[*Was].Entry;
			if (SpotUser.IsValidIndex(*Was)) Users[i] = SpotUser[*Was];
			if (const double* Until = SpotSkip.Find(*Was)) Shut.Add(i, *Until);
			To.Add(*Was, i);
		}
		Spots = MoveTemp(N);
		SpotUser = MoveTemp(Users);
		SpotSkip = MoveTemp(Shut);
		++PlanSerial;
		for (const auto& A : Actors) if (A.Value.IsValid()) A.Value->SpotMoved(To, PlanSerial);
	}
}

// ------------------------------------------------------------------ furniture that people carry around
uint32 ATCOffice::PickPiece(const FVector& From, const FVector& Dir, const FHitResult* Hit, FString& Name, ATCBuildable*& Loose) const
{
	Loose = nullptr;
	if (!bInterior) return 0;
	const double Far = Hit ? double(Hit->Distance) : 6000.0;
	const FVector A = ToLocal(From), At = Hit ? ToLocal(Hit->ImpactPoint) : FVector::ZeroVector;
	uint32 Best = 0;
	double Least = 1e18, Small = 1e18;
	const TCHAR* Mesh = nullptr;
	static TMap<const void*, FBox> Boxes;
	// a look goes through the boxes of thin things in front of what it hits; solid things have to be hit
	auto Test = [&](const FBox& B, const FTransform& T, bool bSolid) -> bool
	{
		const FBox Q = B.ExpandBy(FVector(1.2) / T.GetScale3D().GetAbs().ComponentMax(FVector(.05)));
		const FVector O = T.InverseTransformPosition(A), D = T.InverseTransformVector(Dir);
		double In = 0.0, Out = Far + 6.0;
		for (int32 k = 0; k < 3; ++k)
		{
			if (FMath::Abs(D[k]) < 1e-6) { if (O[k] < Q.Min[k] || O[k] > Q.Max[k]) return false; continue; }
			double t0 = (Q.Min[k] - O[k]) / D[k], t1 = (Q.Max[k] - O[k]) / D[k];
			if (t0 > t1) Swap(t0, t1);
			In = FMath::Max(In, t0);
			Out = FMath::Min(Out, t1);
			if (In > Out) return false;
		}
		if (bSolid) { if (!Hit || !Q.ExpandBy(4.0).IsInsideOrOn(T.InverseTransformPosition(At))) return false; In = Far; }
		const double V = B.GetVolume();
		if (In > Least + 3.0 || (In > Least - 3.0 && V >= Small)) return false;
		Least = In;
		Small = V;
		return true;
	};
	const FVector Mid = A + Dir * Far * .5;
	for (const FTCPiece& P : Plan.Pieces)
	{
		if (!P.Key || FVector::DistSquared(P.T.GetLocation(), Mid) > FMath::Square(Far * .5 + 420.0)) continue;
		FBox* B = Boxes.Find(P.Mesh);
		if (!B) { const UStaticMesh* M = TCCat::Mesh(P.Mesh); B = &Boxes.Add(P.Mesh, M ? M->GetBoundingBox() : FBox(FVector(-20), FVector(20))); }
		if (Test(*B, P.T, P.Kind != 2)) { Best = P.Key; Mesh = P.Mesh; Loose = nullptr; }
	}
	for (const TWeakObjectPtr<ATCBuildable>& W : Moved)
	{
		ATCBuildable* B = W.Get();
		const UStaticMesh* M = B && B->Mesh ? B->Mesh->GetStaticMesh() : nullptr;
		if (!M || FVector::DistSquared(ToLocal(B->GetActorLocation()), Mid) > FMath::Square(Far * .5 + 420.0)) continue;
		if (Test(M->GetBoundingBox(), FTransform(B->GetActorQuat(), ToLocal(B->GetActorLocation()), B->GetActorScale3D()), false)) { Best = 0; Loose = B; }
	}
	if (Best) if (const FTCObjectDef* D = TCCat::Object(TCCat::ByMesh(Mesh))) Name = D->Name;
	return Best;
}

ATCBuildable* ATCOffice::TakePiece(uint32 Key)
{
	const FTCPiece* P = Key && HasAuthority() && !Taken.Contains(Key) ? Plan.Pieces.FindByPredicate([Key](const FTCPiece& Q) { return Q.Key == Key; }) : nullptr;
	const FName Id = P ? TCCat::ByMesh(P->Mesh) : NAME_None;
	if (Id.IsNone()) return nullptr;
	const FTransform T = P->T, Flat(FRotator(0, T.Rotator().Yaw, 0), T.GetLocation());
	const float Yaw = T.Rotator().Yaw;
	TArray<FTCKit> Kit;
	TArray<uint32> Gone = {Key};
	for (const FTCPiece& Q : Plan.Pieces)
	{
		if (!Q.Key || Q.Host != Key) continue;
		Gone.Add(Q.Key);
		FTCKit& K = Kit.AddDefaulted_GetRef();
		K.Name = Q.Mesh; K.P = Flat.InverseTransformPosition(Q.T.GetLocation()); K.Yaw = FRotator::NormalizeAxis(Q.T.Rotator().Yaw - Yaw); K.Size = float(Q.T.GetScale3D().X);
	}
	for (const FTCSpotDef& S : Plan.Spots)
	{
		if (S.Key != Key) continue;
		FTCKit& K = Kit.AddDefaulted_GetRef();
		K.Kind = 1; K.Type = uint8(S.Type); K.Name = S.Anim; K.P = Flat.InverseTransformPosition(S.P); K.Entry = Flat.InverseTransformPosition(S.Entry); K.Yaw = FRotator::NormalizeAxis(S.Yaw - Yaw); K.Room = S.RoomType;
	}
	for (const FTCUseDef& U : Plan.Uses)
	{
		if (U.Key != Key) continue;
		FTCKit& K = Kit.AddDefaulted_GetRef();
		K.Kind = 2; K.Type = uint8(U.Type); K.P = Flat.InverseTransformPosition(U.P); K.Size = U.Radius;
	}
	// a tube goes with whatever is in it
	uint8 Inside = 0;
	const int32 Cell = Plan.CellKeys.IndexOfByKey(Key);
	if (Cell != INDEX_NONE && Cell < Specimens.Num() - SpecOut) { const uint8 Ph = Specimens[Cell]; Specimens.RemoveAt(Cell); Specimens.Add(Ph); ++SpecOut; Inside = Ph + 1; }
	Taken.Append(Gone);
	ATCBuildable* B = ATCBuildable::Place(GetWorld(), Id, FTransform(T.GetRotation(), ToWorld(T.GetLocation()), T.GetScale3D()), 0, this, false, Key, &Kit, Inside);
	Rebuild();
	ForceNetUpdate();
	return B;
}

void ATCOffice::SyncLab()
{
	if (!HasAuthority()) return;
	ATCSoldierLab* A = LabActor.Get();
	if (!Plan.LabRoom)
	{
		LabActor = nullptr;
		if (A) A->Destroy();
		return;
	}
	const FTransform T(Plan.Lab.GetRotation(), ToWorld(Plan.Lab.GetLocation()));
	if (A) { if (!A->GetActorTransform().Equals(T, 1.f)) A->SetActorTransform(T); return; }
	FActorSpawnParameters SP;
	SP.bDeferConstruction = true;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	A = GetWorld()->SpawnActor<ATCSoldierLab>(ATCSoldierLab::StaticClass(), T, SP);
	A->Office = this;
	A->FinishSpawning(T);
	LabActor = A;
}

void ATCOffice::SyncDoors()
{
	if (!HasAuthority()) return;
	TSet<uint32> Keep;
	if (bInterior)
	{
		for (const FTCDoorDef& D : Plan.Doors)
		{
			Keep.Add(D.Edge);
			if (!Doors.Contains(D.Edge) || !Doors[D.Edge].IsValid())
			{
				FActorSpawnParameters SP;
				SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
				ATCDoor* A = GetWorld()->SpawnActor<ATCDoor>(ToWorld(D.P), FRotator(0, D.Yaw, 0), SP);
				A->Init(D.Kind, this, D.Edge);
				if (Type == ETCOfficeType::Abandoned && FMath::FRand() < .4f) A->bBroken = true;
				Doors.Add(D.Edge, A);
			}
		}
	}
	for (auto It = Doors.CreateIterator(); It; ++It)
	{
		if (!Keep.Contains(It.Key()))
		{
			if (It.Value().IsValid()) It.Value()->Destroy();
			It.RemoveCurrent();
		}
	}
}

// ------------------------------------------------------------------ places
int32 ATCOffice::FindSpot(TFunctionRef<bool(const FTCSpotDef&)> Filter, const FVector& From, float Random) const
{
	const FVector L = ToLocal(From);
	int32 Best = INDEX_NONE;
	double BD = 1e18;
	for (int32 i = 0; i < Spots.Num(); ++i)
	{
		if (SpotUser.IsValidIndex(i) && SpotUser[i].IsValid()) continue;
		if (const double* Until = SpotSkip.Find(i)) if (*Until > GetWorld()->GetTimeSeconds()) continue;
		const FTCSpotDef& S = Spots[i];
		if (!Filter(S) || TCSeats::Taken(GetWorld(), ToWorld(S.P), false)) continue;
		const double D = FVector::Dist2D(S.P, L) + FMath::Abs(S.P.Z - L.Z) * 4.0 + FMath::FRand() * Random;
		if (D < BD)
		{
			BD = D;
			Best = i;
		}
	}
	return Best;
}

void ATCOffice::TuneSpots()
{
	if (TuneSerial != PlanSerial) { TuneSerial = PlanSerial; TuneAt = TuneMoved = TuneLost = 0; TuneWait = 3.f; SpotSkip.Reset(); }
	if (!bInterior || TuneAt >= Spots.Num() || TuneWait > 0.f) return;
	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	const ANavigationData* D = Nav ? Nav->GetDefaultNavDataInstance() : nullptr;
	if (!D || Nav->IsNavigationBuildInProgress()) { TuneWait = .5f; return; }
	FNavLocation Hub;
	bool bHub = false;
	for (const FVector& E : Plan.Entrances) if (!bHub) bHub = Nav->ProjectPointToNavigation(ToWorld(E), Hub, FVector(90, 90, 120), D);
	if (!bHub) bHub = Nav->ProjectPointToNavigation(ToWorld(FVector(600, 200, 0)), Hub, FVector(150, 150, 120), D);
	if (!bHub) { TuneWait = 2.f; return; }
	for (int32 k = 0; k < 9 && TuneAt < Spots.Num(); ++k)
	{
		const int32 I = TuneAt++;
		FTCSpotDef& S = Spots[I];
		auto Try = [&](const FVector& L, double R)
		{
			FNavLocation N;
			if (!Nav->ProjectPointToNavigation(ToWorld(L), N, FVector(R, R, 90), D)) return false;
			FPathFindingQuery Q(this, *D, Hub.Location, N.Location);
			Q.SetAllowPartialPaths(false);
			if (!Nav->TestPathSync(Q)) return false;
			const FVector E = ToLocal(N.Location);
			S.Entry = FVector(E.X, E.Y, S.Entry.Z);
			return true;
		};
		if (Try(S.Entry, 30.0)) continue;
		bool bOk = false;
		const double A0 = FMath::Atan2(S.Entry.Y - S.P.Y, S.Entry.X - S.P.X);
		for (double R : {60.0, 95.0, 135.0, 180.0, 240.0})
		{
			for (int32 a = 0; a < 12 && !bOk; ++a)
			{
				const double A = A0 + ((a + 1) / 2) * (a & 1 ? 1 : -1) * PI / 6;
				bOk = Try(FVector(S.P.X + FMath::Cos(A) * R, S.P.Y + FMath::Sin(A) * R, S.Entry.Z), 22.0);
			}
			if (bOk) break;
		}
		if (bOk) ++TuneMoved;
		else { ++TuneLost; SpotSkip.Add(I, 1e15); }
	}
	if (TuneAt >= Spots.Num()) UE_LOG(LogTC, Display, TEXT("%s: %d places checked, %d access points moved, %d closed"), *OfficeName, Spots.Num(), TuneMoved, TuneLost);
}

bool ATCOffice::Reachable(const FVector& World, FVector& Out) const
{
	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	const ANavigationData* D = Nav ? Nav->GetDefaultNavDataInstance() : nullptr;
	if (!D || !bInterior) return false;
	FNavLocation Hub, N;
	bool bHub = false;
	for (const FVector& E : Plan.Entrances) if (!bHub) bHub = Nav->ProjectPointToNavigation(ToWorld(E), Hub, FVector(90, 90, 120), D);
	if (!bHub) bHub = Nav->ProjectPointToNavigation(ToWorld(FVector(600, 200, 0)), Hub, FVector(150, 150, 120), D);
	if (!bHub || !Nav->ProjectPointToNavigation(World, N, FVector(60, 60, 110), D)) return false;
	FPathFindingQuery Q(this, *D, Hub.Location, N.Location);
	Q.SetAllowPartialPaths(false);
	if (!Nav->TestPathSync(Q)) return false;
	Out = N.Location;
	return true;
}

bool ATCOffice::Claim(int32 Spot, ATCNpc* Who)
{
	if (!SpotUser.IsValidIndex(Spot) || (SpotUser[Spot].IsValid() && SpotUser[Spot].Get() != Who)) return false;
	SpotUser[Spot] = Who;
	return true;
}

void ATCOffice::Release(int32 Spot, ATCNpc* Who)
{
	if (SpotUser.IsValidIndex(Spot) && SpotUser[Spot].Get() == Who) SpotUser[Spot].Reset();
}

void ATCOffice::RegisterObject(ATCBuildable* B)
{
	Objects.AddUnique(B);
	bSpotsDirty = true;
}

void ATCOffice::UnregisterObject(ATCBuildable* B)
{
	Objects.Remove(B);
	bSpotsDirty = true;
}

// ------------------------------------------------------------------ expansion
FTCStock ATCOffice::RoomCost(const FTCRoom& R) const
{
	const ATCGameState* GS = ATCGameState::Get(this);
	const FTCRoomDef* D = TCCat::Room(R.Type);
	if (!D || !GS) return FTCStock();
	float M = R.Floor < 0 ? 1.25f + .12f * -R.Floor : 1.f;
	if (GS->HasTech(TEXT("eng_logistics"))) M *= .85f;
	if (R.Floor < 0 && GS->HasTech(TEXT("eng_excavate"))) M *= .65f;
	return FTCStock::Make(D->MoneyPerCell * R.Area() * M, 0, 0, 0, D->MatPerCell * R.Area() * M);
}

FTCStock ATCOffice::DigCost() const
{
	const int32 Next = -TCPlan::Lowest(Rooms) + 1;
	return FTCStock::Make(250.f * Next, 0, 0, 0, 90.f * Next);
}

bool ATCOffice::AddRoom(FTCRoom R, bool bFree, FString& Reason)
{
	const ATCGameState* GS = ATCGameState::Get(this);
	const FTCRoomDef* D = TCCat::Room(R.Type);
	if (!GS || !D) { Reason = TEXT("Unknown room."); return false; }
	if (!GS->HasTech(D->Tech))
	{
		const FTCTechDef* T = TCCat::Tech(D->Tech);
		Reason = FString::Printf(TEXT("Research %s first."), T ? T->Name : TEXT("the technology"));
		return false;
	}
	if (!TCPlan::CanPlace(Rooms, R, GS->HasTech(TEXT("eng_wings")), Reason)) return false;
	bFree |= GS->Rules.bCreative;
	if (!bFree && !Stock.Covers(RoomCost(R)))
	{
		Reason = TEXT("Not enough money or materials.");
		return false;
	}
	R.Id = TCPlan::NextId(Rooms);
	R.Built = bFree ? 1.f : .01f;
	TArray<FTCRoom> After = Rooms;
	After.Add(R);
	if (!TCPlan::Settle(After, Rooms, R.Floor, TCPlan::FurnishSeed(Index), Type, Layout))
	{
		Reason = TEXT("Nobody could get through there any more. Try another place or size.");
		return false;
	}
	if (!bFree) Spend(RoomCost(R), bByStaff ? ETCMoney::StaffRooms : ETCMoney::Rooms);
	Rooms = After;
	bDirty = true;
	ForceNetUpdate();
	return true;
}

bool ATCOffice::DigFloor(bool bFree, FString& Reason)
{
	const ATCGameState* GS = ATCGameState::Get(this);
	bFree |= GS && GS->Rules.bCreative;
	if (!bFree && !Spend(DigCost(), bByStaff ? ETCMoney::StaffRooms : ETCMoney::Rooms))
	{
		Reason = TEXT("Not enough money or materials to dig deeper.");
		return false;
	}
	const int32 F = TCPlan::Lowest(Rooms) - 1;
	int32 Id = 0;
	for (const FTCRoom& Q : Rooms) Id = FMath::Max(Id, Q.Id);
	FTCRoom A;
	A.Id = Id + 1; A.Type = ETCRoom::Stairs; A.Floor = int8(F); A.X = -1; A.Y = -1; A.W = 2; A.H = 2; A.Built = 1.f;
	FTCRoom B = A;
	B.Id = Id + 2; B.Type = ETCRoom::Corridor; B.X = 1; B.Y = -1; B.W = 1; B.H = 2;
	Rooms.Add(A);
	Rooms.Add(B);
	bDirty = true;
	ForceNetUpdate();
	return true;
}

bool ATCOffice::RemoveRoom(int32 Id, FString& Reason)
{
	const int32 I = Rooms.IndexOfByPredicate([Id](const FTCRoom& R) { return R.Id == Id; });
	// neither the stairs nor what they open onto
	if (I == INDEX_NONE || Rooms[I].Type == ETCRoom::Stairs || Rooms[I].Type == ETCRoom::Lobby || (Rooms[I].Floor < 0 && Rooms[I].Contains(1, 0)))
	{
		Reason = TEXT("This part holds the building together.");
		return false;
	}
	TArray<FTCRoom> Rest = Rooms;
	if (Rooms[I].Floor >= 0)
	{
		// above ground a room can only be re-purposed, never knocked out from under the roof
		Rest[I].Type = ETCRoom::Corridor;
		Rest[I].Built = 1.f;
	}
	else Rest.RemoveAt(I);
	if (!TCPlan::Settle(Rest, Rooms, Rooms[I].Floor, TCPlan::FurnishSeed(Index), Type, Layout))
	{
		Reason = TEXT("Other rooms can only be reached through this one.");
		return false;
	}
	// its furniture goes with it, wherever it stands, and so does whatever was carried in there
	Taken.RemoveAll([Id](uint32 K) { return int32(K >> 22) == (Id & 0x3FF); });
	for (const TWeakObjectPtr<ATCBuildable>& W : TArray<TWeakObjectPtr<ATCBuildable>>(Objects))
	{
		ATCBuildable* B = W.Get();
		const FTCRoom* In = B && B->Key ? RoomAt(B->GetActorLocation() + FVector(0, 0, 20)) : nullptr;
		if (B && B->Key && (int32(B->Key >> 22) == (Id & 0x3FF) || (In && In->Id == Id))) B->Destroy();
	}
	Rooms = Rest;
	bDirty = true;
	ForceNetUpdate();
	return true;
}

bool ATCOffice::AutoPlace(ETCRoom T, int32 W, int32 H, FTCRoom& Out, bool bSure) const
{
	const ATCGameState* GS = ATCGameState::Get(this);
	const bool bWings = GS && GS->HasTech(TEXT("eng_wings"));
	const int32 Low = TCPlan::Lowest(Rooms);
	FString Why;
	for (int32 Way = 0; Way < (T == ETCRoom::Corridor ? 2 : 1); ++Way) for (int32 F = -1; F >= Low; --F)
	{
		TArray<TPair<int32, FTCRoom>> Found;
		for (int32 Turn = 0; Turn < 2; ++Turn)
		{
			const int32 w = Turn ? H : W, h = Turn ? W : H;
			for (int32 y = -11; y <= 11; ++y)
			{
				for (int32 x = -13; x <= 13; ++x)
				{
					FTCRoom R;
					R.Type = T; R.Floor = int8(F); R.X = int16(x); R.Y = int16(y); R.W = uint8(w); R.H = uint8(h);
					// rooms open onto a corridor; a new corridor carries on from another one, or else it starts at a room and gets a door (TCPlan::Build)
					bool bHall = T == ETCRoom::Corridor && Way > 0;
					for (const FTCRoom& O : Rooms)
					{
						if (O.Floor != F || !TCPlan::IsHall(O.Type)) continue;
						const bool bX = (R.X + R.W == O.X || O.X + O.W == R.X) && R.Y < O.Y + O.H && O.Y < R.Y + R.H;
						const bool bY = (R.Y + R.H == O.Y || O.Y + O.H == R.Y) && R.X < O.X + O.W && O.X < R.X + R.W;
						bHall |= bX || bY;
					}
					if (bHall && TCPlan::CanPlace(Rooms, R, bWings, Why)) Found.Add({FMath::Abs(x * 2 + w - 1) + FMath::Abs(y * 2 + h - 1), R});
				}
			}
		}
		// the closest one where everybody still gets everywhere
		Found.StableSort([](const TPair<int32, FTCRoom>& A, const TPair<int32, FTCRoom>& B) { return A.Key < B.Key; });
		for (int32 i = 0; i < FMath::Min(Found.Num(), 6); ++i)
		{
			Out = Found[i].Value;
			if (!bSure) return true;
			TArray<FTCRoom> After = Rooms;
			After.Add(Out);
			After.Last().Id = TCPlan::NextId(Rooms);
			if (TCPlan::Settle(After, Rooms, F, TCPlan::FurnishSeed(Index), Type, Layout)) return true;
		}
	}
	return false;
}

// ------------------------------------------------------------------ damage and repairs
void ATCOffice::TCDamage(const FTCHit& Hit)
{
	if (!HasAuthority()) return;
	ATCGameState* GS = ATCGameState::Get(this);
	const FVector L = ToLocal(Hit.Location);
	const int32 F = FloorAt(Hit.Location.Z);
	if (F < 0) return;
	const bool bBig = Hit.FromPhase == ETCPhase::Tangled || Hit.bExplosive;
	uint32 Best = 0;
	double BD = FMath::Square(bBig ? 420.0 : 330.0);
	for (const TPair<uint32, uint8>& E : Plan.EdgeKind)
	{
		if (E.Value == 9 || (E.Value == 0 && !bBig)) continue;
		int32 Ef, X, Y, D;
		TCPlan::Unpack(E.Key, Ef, X, Y, D);
		if (Ef != F) continue;
		const FVector P = TCPlan::CellCenter(Ef, X, Y) + (D == 0 ? FVector(200, 0, 0) : FVector(0, 200, 0));
		const double Dd = FVector::DistSquaredXY(P, L);
		if (Dd < BD)
		{
			BD = Dd;
			Best = E.Key;
		}
	}
	if (!Best) return;
	const float Max = (Plan.EdgeKind[Best] == 1 ? 190.f : 900.f) * (GS && GS->HasTech(TEXT("def_walls")) ? 1.6f : 1.f);
	float& Hp = EdgeHp.FindOrAdd(Best, Max);
	Hp -= Hit.Damage;
	if (Hp <= 0.f)
	{
		EdgeHp.Remove(Best);
		Broken.AddUnique(Best);
		Stats.Condition = FMath::Max(0.f, Stats.Condition - 1.5f);
		bDirty = true;
		ForceNetUpdate();
		if (GS && GS->Trolls) GS->Trolls->MulticastFx(8, Hit.Location, 1.4f);
		if (GS && IsHQ() && GetWorld()->GetTimeSeconds() - SayTimer > 12.f)
		{
			SayTimer = GetWorld()->GetTimeSeconds();
			const FTCRoom* R = RoomAt(Hit.Location - Hit.Direction * -160.f);
			GS->Alert(ETCAlert::Danger, FString::Printf(TEXT("They broke through a wall%s! Engineers can board it up again."), R ? *FString::Printf(TEXT(" at the %s"), TC::RoomName(R->Type)) : TEXT("")), Hit.Location);
		}
		SetAlarm(true);
	}
}

bool ATCOffice::FindRepair(FVector& At, uint32& Edge) const
{
	for (const TPair<uint32, TWeakObjectPtr<ATCDoor>>& D : Doors)
	{
		if (D.Value.IsValid() && (D.Value->bBroken || D.Value->Health < .7f))
		{
			At = D.Value->GetActorLocation() + D.Value->GetActorForwardVector() * -110.f;
			Edge = D.Key;
			return true;
		}
	}
	for (uint32 E : Broken)
	{
		int32 F, X, Y, D;
		TCPlan::Unpack(E, F, X, Y, D);
		const FVector P = TCPlan::CellCenter(F, X, Y) + (D == 0 ? FVector(200, 0, 0) : FVector(0, 200, 0));
		const FVector N = D == 0 ? FVector(1, 0, 0) : FVector(0, 1, 0);
		const bool bInsideNeg = Rooms.ContainsByPredicate([&](const FTCRoom& R) { return R.Floor == F && R.Contains(X, Y); });
		At = ToWorld(P + N * (bInsideNeg ? -110.0 : 110.0));
		Edge = E;
		return true;
	}
	return false;
}

void ATCOffice::Repair(uint32 Edge, float Amount)
{
	if (TWeakObjectPtr<ATCDoor>* D = Doors.Find(Edge))
	{
		if (D->IsValid())
		{
			(*D)->Health = FMath::Min(1.f, (*D)->Health + Amount * .25f);
			if ((*D)->Health > .5f && (*D)->bBroken)
			{
				(*D)->bBroken = false;
				Stock[ETCRes::Materials] = FMath::Max(0.f, Stock[ETCRes::Materials] - 6.f);
			}
		}
		return;
	}
	float& Hp = EdgeHp.FindOrAdd(Edge, 0.f);
	Hp += Amount * 60.f;
	if (Hp > 170.f)
	{
		EdgeHp.Remove(Edge);
		Broken.Remove(Edge);
		Stock[ETCRes::Materials] = FMath::Max(0.f, Stock[ETCRes::Materials] - 8.f);
		bDirty = true;
	}
}

void ATCOffice::SetAlarm(bool b)
{
	ATCGameState* GS = ATCGameState::Get(this);
	if (b) AlarmLeft = 45.f;
	if (b && !bAlarm)
	{
		if (IsHQ() && GS) GS->Alert(ETCAlert::Danger, TEXT("Alarm! Civilians to the bunker, guards to the doors."), GetActorLocation());
	}
	else if (!b && bAlarm)
	{
		if (IsHQ() && GS) GS->Alert(ETCAlert::Good, TEXT("All clear. Back to work."));
	}
	bAlarm = b;
}

ATCBuildable* ATCOffice::FreeCell(int32& All, bool& bDark) const
{
	ATCBuildable* Free = nullptr;
	for (const TWeakObjectPtr<ATCBuildable>& W : Objects)
	{
		ATCBuildable* B = W.Get();
		if (!B || !B->Def || B->Def->Func != ETCFunc::Cell || B->Hp <= 0.f) continue;
		++All;
		if (B->State) continue;
		if (!B->Works()) bDark = true;
		else if (!Free) Free = B;
	}
	return Free;
}

bool ATCOffice::Capture(ETCPhase P, FString& Say)
{
	const int32 In = Specimens.Num() - SpecOut;
	if (In < Plan.Cells.Num())
	{
		Specimens.Insert(uint8(P), In);
		Say = TEXT("a tube of the containment room");
	}
	else
	{
		int32 All = Plan.Cells.Num();
		bool bDark = false;
		ATCBuildable* Free = FreeCell(All, bDark);
		if (!Free)
		{
			Say = All == 0 ? TEXT("There is no place for it: put up a Containment Cell (spawn menu, Science & Comms) or order a Containment room in the basement.") : bDark ? TEXT("The containment cell has no power.") : TEXT("Every containment cell is taken.");
			return false;
		}
		Specimens.Add(uint8(P));
		++SpecOut;
		Free->SetState(uint8(P) + 1);
		Say = FString::Printf(TEXT("the containment cell %s"), IsInside(Free->GetActorLocation() + FVector(0, 0, 30)) ? TEXT("inside") : Free->GetActorLocation().Z - GetActorLocation().Z > Plan.RoofZ - 60.f ? TEXT("on the roof") : TEXT("in the yard"));
	}
	bSpecDirty = true;
	ForceNetUpdate();
	return true;
}

void ATCOffice::LoseSpecimen(uint8 Phase)
{
	if (SpecOut <= 0 || Specimens.Num() == 0) return;
	const int32 From = FMath::Max(0, Specimens.Num() - SpecOut);
	int32 I = Specimens.Num() - 1;
	while (I > From && Specimens[I] != Phase) --I;
	Specimens.RemoveAt(I);
	--SpecOut;
	bSpecDirty = true;
}

// ------------------------------------------------------------------ people
int32 ATCOffice::AddPerson(ETCRole InRole, bool bSpawn, const FVector* At)
{
	FTCPerson P;
	P.Id = NextPerson++;
	P.Role = InRole;
	P.bFemale = FMath::RandBool();
	P.Look = uint8(FMath::RandRange(0, 255));
	P.Name = ATCNpc::RandomName(P.bFemale, FMath::Rand());
	P.Skill = TC::Rnd(.1f, .5f);
	P.Food = TC::Rnd(55, 95);
	P.Water = TC::Rnd(55, 95);
	P.Energy = TC::Rnd(50, 100);
	P.Sanity = TC::Rnd(55, 90);
	People.Add(P);
	if (bSpawn && bInterior && bActive) SpawnActorFor(People.Last(), At);
	return P.Id;
}

void ATCOffice::SpawnActorFor(FTCPerson& P, const FVector* At)
{
	FVector L;
	if (At)
	{
		L = *At;
	}
	else
	{
		const int32 S = FindSpot([&](const FTCSpotDef& D) { return D.Type == ETCSpot::Stand || D.Type == ETCSpot::Bench || D.Type == ETCSpot::Lab || D.Type == ETCSpot::Post; }, ToWorld(FVector(TC::Rnd(-3000, 3000), TC::Rnd(-2000, 2000), FMath::RandRange(0, FMath::Max(0, Plan.Highest)) * TC::Storey)), 3000.f);
		L = S != INDEX_NONE ? ToWorld(Spots[S].Entry) : HallPoint(0);
	}
	Embody(P, L);
}

ATCNpc* ATCOffice::Embody(FTCPerson& P, const FVector& At)
{
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ATCNpc* N = GetWorld()->SpawnActor<ATCNpc>(At, FRotator(0, TC::Rnd(-180, 180), 0), SP);
	N->Init(this, P);
	Actors.Add(P.Id, N);
	return N;
}

FVector ATCOffice::HallPoint(int32 Floor) const
{
	const FTCRoom* Pick = nullptr;
	int32 N = 0;
	for (const FTCRoom& R : Rooms) if (R.Floor == Floor && TCPlan::IsHall(R.Type)) { N += R.Area(); if (FMath::RandRange(1, FMath::Max(1, N)) <= R.Area()) Pick = &R; }
	if (!Pick) return ToWorld(FVector(600, 200, Floor * TC::Storey));
	return ToWorld(TCPlan::CellCenter(Floor, Pick->X + FMath::RandRange(0, Pick->W - 1), Pick->Y + FMath::RandRange(0, Pick->H - 1)) + FVector(TC::Rnd(-90, 90), TC::Rnd(-90, 90), 0));
}

// ------------------------------------------------------------------ what an office needs from the others
namespace
{
	/** Comfortable stock: enough for a few days. */
	float Comfort(const ATCOffice& O, ETCRes R)
	{
		const float Pop = O.Stats.Pop;
		const bool bArmy = O.Type == ETCOfficeType::Military;
		switch (R)
		{
		case ETCRes::Food: return Pop * 2.88f * 2.5f;
		case ETCRes::Water: return Pop * 3.36f * 2.5f;
		case ETCRes::Medicine: return Pop * .8f;
		case ETCRes::Materials: return 120.f + Pop * 1.5f;
		case ETCRes::Ammo: return Pop * (bArmy ? 14.f : 4.f);
		default: return 0.f;
		}
	}
}

float ATCOffice::Lack(ETCRes R) const
{
	const float Want = Stats.Pop > 0 ? Comfort(*this, R) : 0.f;
	return Stock[R] < Want * .4f ? Want - Stock[R] : 0.f;
}

float ATCOffice::Spare(ETCRes R) const { return Stats.Pop > 0 ? FMath::Max(0.f, Stock[R] - Comfort(*this, R) * 1.15f) : 0.f; }

FString ATCOffice::Shortages() const
{
	FString S;
	for (ETCRes R : {ETCRes::Food, ETCRes::Water, ETCRes::Medicine, ETCRes::Materials, ETCRes::Ammo}) if (Lack(R) > 0.f) S += (S.IsEmpty() ? TEXT("") : TEXT(", ")) + FString(TC::ResName(R)).ToLower();
	return S;
}

void ATCOffice::Distress(const FVector& At)
{
	if (DistressWait > 0.f) return;
	DistressWait = 1.2f;
	TArray<TPair<double, ATCNpc*>> L;
	for (const auto& A : Actors)
	{
		ATCNpc* N = A.Value.Get();
		if (!N || N->bDead || N->Vehicle || N->SquadId || N->bAiming || !TC::IsCombatRole(N->Look.Role)) continue;
		const FVector D = N->GetActorLocation() - At;
		L.Add({D.Size2D() + FMath::Abs(D.Z) * 3.0, N});
	}
	L.Sort([](const TPair<double, ATCNpc*>& A, const TPair<double, ATCNpc*>& B) { return A.Key < B.Key; });
	for (int32 i = 0; i < FMath::Min(5, L.Num()); ++i) L[i].Value->Respond(At, 14.f);
}

void ATCOffice::OnPersonDied(int32 Id, const FVector& At, bool bInfected, const FString& Cause)
{
	ATCGameState* GS = ATCGameState::Get(this);
	const int32 I = People.IndexOfByPredicate([Id](const FTCPerson& P) { return P.Id == Id; });
	if (I == INDEX_NONE) return;
	const FTCPerson P = People[I];
	People.RemoveAt(I);
	Actors.Remove(Id);
	// offices without visitors only have a head count, the list holds no more than their crews on the road
	Stats.Pop = IsHQ() || bActive ? People.Num() : FMath::Max(0, Stats.Pop - 1);
	++GS->Deaths;
	for (FTCPerson& Q : People) Q.Sanity = FMath::Max(0.f, Q.Sanity - 2.2f);
	if (IsHQ())
	{
		GS->Alert(ETCAlert::Danger, FString::Printf(TEXT("%s, %s, %s.%s"), *P.Name, TC::RoleName(P.Role), *Cause, bInfected ? TEXT(" The body is turning...") : TEXT("")), At);
		if (People.Num() == 0) GS->Alert(ETCAlert::Danger, TEXT("The office is empty. You are the last Director."));
	}
}

void ATCOffice::Assign(int32 Id, ETCRole InRole)
{
	if (FTCPerson* P = Person(Id))
	{
		if (P->Mods && InRole != ETCRole::Supersoldier) return;               // there is no way back from the Soldier Lab
		if (P->Lab && P->Role != InRole) if (ATCNpc* A = Actor(Id)) A->QuitLab();
		if (P->Role != InRole)
		{
			P->Role = InRole;
			P->Skill = FMath::Max(.08f, P->Skill * .55f);
			P->OrderRoom = ETCRoom::None;
			if (!TC::IsCombatRole(InRole)) P->Squad = 0;
		}
		if (ATCNpc* A = Actor(Id)) A->ApplyRole(*P);
	}
}

// ------------------------------------------------------------------ economy
bool ATCOffice::StaffCan(const FTCStock& Cost) const
{
	const ATCGameState* GS = ATCGameState::Get(this);
	return Stock.Covers(Cost) && (Cost[ETCRes::Money] <= 0.f || (GS && GS->Rules.bCreative) || Stock[ETCRes::Money] - Cost[ETCRes::Money] >= Auto.Savings);
}

bool ATCOffice::Spend(const FTCStock& Cost, ETCMoney For)
{
	const ATCGameState* GS = ATCGameState::Get(this);
	if (GS && GS->Rules.bCreative && IsHQ()) return true;
	if (!Stock.Covers(Cost)) return false;
	Stock.Add(Cost, -1.f);
	Book(For, -Cost[ETCRes::Money]);
	return true;
}

void ATCOffice::Gain(const FTCStock& S, float Mul)
{
	Stock.Add(S, Mul);
	for (int32 i = 0; i < 8; ++i)
	{
		if (i != int32(ETCRes::Money) && i != int32(ETCRes::Power) && i != int32(ETCRes::Samples)) Stock.V[i] = FMath::Min(Stock.V[i], FMath::Max(Stats.Cap, 200.f) * (i == int32(ETCRes::Ammo) ? 3.f : 1.f));
	}
}

void ATCOffice::Economy(float H)
{
	ATCGameState* GS = ATCGameState::Get(this);
	const float Pop = People.Num();
	const bool bRobots = GS->HasTech(TEXT("eng_robotics"));
	const float Hour = GS->HourOfDay();
	const float Sun = FMath::Clamp(FMath::Sin((Hour - 5.6f) / 14.8f * PI) * 1.4f, 0.f, 1.f) * (GS->Weather == ETCWeather::Clear ? 1.f : GS->Weather == ETCWeather::Cloudy ? .6f : .3f) * (GS->HasTech(TEXT("eng_wind")) ? 1.4f : 1.f);
	const bool bRain = GS->Weather == ETCWeather::Rain || GS->Weather == ETCWeather::Storm;
	const float FoodMul = GS->HasTech(TEXT("life_gmo")) ? 1.35f : 1.f;
	const float Hydro = GS->HasTech(TEXT("life_hydro")) ? 1.5f : 1.f;

	float Make = IsHQ() ? 45.f : 30.f, Use = 0.f, PCap = 60.f, Cap = 500.f, WaterCap = 0.f, Sat = 0.f, LabMul = 1.f, Comfort = 0.f, Protection = 0.f;
	FTCStock D;                                                          // per hour
	float FarmPlaces = 0.f;
	const float Ratio = Stats.PowerRatio;
	const float Farmers = Work[int32(ETCRole::Farmer)] / FMath::Max(.01f, H);
	for (int32 i = Objects.Num() - 1; i >= 0; --i)
	{
		ATCBuildable* B = Objects[i].Get();
		if (!B || !B->Def || B->Key) continue;                             // the office's own furniture counts through its room
		const FTCObjectDef& O = *B->Def;
		if (B->bOn && B->Hp > 0 && O.Power < 0) Use -= O.Power;
		B->bPowered = Ratio > .35f;
		if (!B->Works()) continue;
		switch (O.Func)
		{
		case ETCFunc::Generator: if (Stock[ETCRes::Materials] > 1) { Make += O.Param * (bRobots ? 1.4f : 1.f); D[ETCRes::Materials] -= .5f; } break;
		case ETCFunc::Solar: Make += O.Param * Sun; break;
		case ETCFunc::Wind: Make += O.Param * (GS->Weather == ETCWeather::Storm ? 1.5f : .75f); break;
		case ETCFunc::Reactor: Make += O.Param; break;
		case ETCFunc::Battery: PCap += O.Param; break;
		case ETCFunc::Tank: WaterCap += O.Param; break;
		case ETCFunc::RainCollector: D[ETCRes::Water] += O.Param * (bRain ? 4.f : .4f); break;
		case ETCFunc::Purifier: D[ETCRes::Water] += O.Param * Ratio * (bRobots ? 1.4f : 1.f) * (GS->HasTech(TEXT("life_water")) ? 1.5f : 1.f); break;
		case ETCFunc::Greenhouse: FarmPlaces += O.Param * Hydro; break;
		case ETCFunc::FarmPlot: FarmPlaces += O.Param * (Sun > .1f ? 1.4f : .5f); break;
		case ETCFunc::Coop: D[ETCRes::Food] += O.Param * FoodMul; break;
		case ETCFunc::SatDish: Sat += O.Param; break;
		case ETCFunc::Computer: LabMul += .03f * O.Param; break;
		case ETCFunc::Lab: LabMul += .05f * O.Param; break;
		case ETCFunc::Storage: Cap += O.Param; break;
		case ETCFunc::Comfort: case ETCFunc::Speaker: case ETCFunc::Campfire: Comfort += O.Param; break;
		case ETCFunc::Workshop: D[ETCRes::Ammo] += 1.f; break;
		default: break;
		}
		if (B->IsTurret()) Protection += O.Param * FMath::Max(1.f, O.Rpm / 60.f) * .5f;
	}
	// farmers double what the beds and greenhouses give by themselves
	const float Tended = FMath::Min(1.f, Farmers * 9.f / FMath::Max(1.f, FarmPlaces));
	D[ETCRes::Food] += (FarmPlaces * (.5f + .5f * Tended) + Farmers * 1.3f) * FoodMul;

	// ---- rooms
	int32 CellsAll = 0;
	for (const FTCRoom& R : Rooms)
	{
		if (R.Built < 1.f) continue;
		const float A = R.Area();
		CellsAll += R.Area();
		switch (R.Type)
		{
		case ETCRoom::Lab: Use += A * .35f; break;
		case ETCRoom::ServerRoom: Use += A * 1.2f; Sat += .08f * FMath::Min(1.f, A / 2.f); break;
		case ETCRoom::Infirmary: Use += A * .2f; break;
		case ETCRoom::Hydroponics: Use += A * .6f; D[ETCRes::Food] += A * 1.5f * Hydro * FoodMul * Ratio; break;
		case ETCRoom::PowerPlant: Make += A * 12.5f * (bRobots ? 1.4f : 1.f); D[ETCRes::Materials] -= A * .05f; break;
		case ETCRoom::WaterPlant: Use += A * .6f; D[ETCRes::Water] += A * 3.6f * Ratio; break;
		case ETCRoom::Containment: Use += A * .9f; break;
		case ETCRoom::SuperweaponLab: Use += A * 1.5f; break;
		case ETCRoom::SoldierLab: Use += A * 2.f; break;
		case ETCRoom::Storage: Cap += A * 120.f; break;
		case ETCRoom::Recreation: Comfort += A * .5f; break;
		case ETCRoom::Cafeteria: Use += A * .15f; Comfort += A * .15f; break;
		default: break;
		}
	}
	Use += CellsAll * .06f;
	const UTCDuty* Duty = IsHQ() ? UTCDuty::Get(this) : nullptr;
	const float Handy = 1.f + .6f * TCDuty::Focus(this, ETCTheme::Upkeep);
	if (Duty) Make *= 1.f + Duty->Boost;

	// ---- people at work (person-hours since the last step)
	auto W = [&](ETCRole R) { return Work[int32(R)] / FMath::Max(.01f, H); };
	const float Research = (W(ETCRole::Researcher) * 3.2f + W(ETCRole::Supersoldier) * 0.f) * (LabMul + Sat + .10f * Specimens.Num()) * FMath::Max(.15f, Ratio) * FMath::Lerp(.6f, 1.15f, Stats.Sanity / 100.f) * (1.f + .35f * TCDuty::Focus(this, ETCTheme::Research));
	D[ETCRes::Money] += (W(ETCRole::Manager) * 9.f + W(ETCRole::Civilian) * 2.4f) * (1.f + .45f * TCDuty::Focus(this, ETCTheme::Money)) - Pop * .22f;
	D[ETCRes::Materials] += W(ETCRole::Engineer) * 2.2f * (bRobots ? 1.4f : 1.f) * Handy;
	D[ETCRes::Ammo] += W(ETCRole::Engineer) * 4.5f * (bRobots ? 1.4f : 1.f);
	D[ETCRes::Medicine] += W(ETCRole::Doctor) * .45f;
	D[ETCRes::Samples] += Specimens.Num() * .06f;                        // living specimens keep giving
	// ---- the building has needs too: it wears down, faster when damaged or drenched, and engineers keep it alive
	{
		const float Was = Stats.Condition;
		const float Wear = (.32f + CellsAll * .0011f + Broken.Num() * .10f) * (GS->Weather == ETCWeather::Storm || GS->Weather == ETCWeather::InkRain ? 1.7f : 1.f);
		const float Care = FMath::Min(W(ETCRole::Engineer) * .75f * Handy, Stats.Condition < 99.f ? 6.f : Wear);
		const bool bParts = Stock[ETCRes::Materials] > 1.f;
		D[ETCRes::Materials] -= bParts ? Care * .55f : 0.f;
		Stats.Condition = FMath::Clamp(Stats.Condition + (Care * (bParts ? 1.f : .25f) - Wear) * H, 0.f, 100.f);
		if (Stats.Condition < 45.f)
		{
			// leaking pipes and burnt wiring
			D[ETCRes::Water] -= (45.f - Stats.Condition) * .06f;
			Make *= FMath::Lerp(.72f, 1.f, Stats.Condition / 45.f);
		}
		if (IsHQ() && Was >= 45.f && Stats.Condition < 45.f) GS->Alert(ETCAlert::Warning, TEXT("The building is falling apart: pipes leak and the wiring burns. It needs engineers and materials."));
		if (IsHQ() && Was >= 20.f && Stats.Condition < 20.f) GS->Alert(ETCAlert::Danger, TEXT("The building is close to collapse. Put more engineers to work!"));
	}
	const float Saved = FMath::Min(.25f, W(ETCRole::Cook) * .07f);
	D[ETCRes::Food] -= Pop * .12f * (GS->HasTech(TEXT("life_rations")) ? .8f : 1.f) * (1.f - Saved);
	D[ETCRes::Water] -= Pop * .14f;
	for (float& Q : Work) Q = 0.f;

	Stats.Cap = Cap;
	Stats.Rate = D;
	Stats.AvgFood += (D[ETCRes::Food] - Stats.AvgFood) * FMath::Min(1.f, H / 9.f);
	Stats.AvgWater += (D[ETCRes::Water] - Stats.AvgWater) * FMath::Min(1.f, H / 9.f);
	Stats.ResearchRate = Research;
	Stats.AvgResearch += (Research - Stats.AvgResearch) * FMath::Min(1.f, H / 18.f);
	Stats.PowerMake = Make;
	Stats.PowerUse = Use;
	Stats.PowerCap = PCap;
	const float Net = (Make - Use) * H;
	Stock[ETCRes::Power] = FMath::Clamp(Stock[ETCRes::Power] + Net, 0.f, PCap);
	const float Before = Stats.PowerRatio;
	Stats.PowerRatio = Net >= 0 || Stock[ETCRes::Power] > .01f ? 1.f : FMath::Clamp(Make / FMath::Max(1.f, Use), .05f, 1.f);
	if (Duty && Duty->bDark) Stats.PowerRatio = FMath::Min(Stats.PowerRatio, .28f);      // a fuse box burns out
	else if (IsHQ() && Before > .97f && Stats.PowerRatio < .97f) GS->Alert(ETCAlert::Warning, FString::Printf(TEXT("Power shortage: %.0f of %.0f kW. Build generators, solar arrays or batteries."), Make, Use));
	const FTCStock Was = Stock;
	Gain(D, H);
	Book(ETCMoney::Work, D[ETCRes::Money] * H);
	Stock[ETCRes::Water] = FMath::Min(Stock[ETCRes::Water], Cap + WaterCap);
	if (IsHQ())
	{
		GS->AddResearch(Research * H);
		GS->ResearchRate = Research;
		if (Was[ETCRes::Food] > 0.f && Stock[ETCRes::Food] <= 0.f) GS->Alert(ETCAlert::Danger, TEXT("The food is gone. People are starting to starve."));
		if (Was[ETCRes::Water] > 0.f && Stock[ETCRes::Water] <= 0.f) GS->Alert(ETCAlert::Danger, TEXT("The water is gone. Thirst kills faster than hunger."));
	}
	Protection += CountRole(ETCRole::Guard) * 14 + CountRole(ETCRole::Soldier) * 26;
	for (const FTCPerson& P : People) if (P.Role == ETCRole::Supersoldier) Protection += P.Mods ? 60 + 45 * TCLab::Count(P.Mods) : 160;
	Stats.Protection = Protection;

	// ---- mood that comes from the surroundings
	const float Cozy = FMath::Clamp(Comfort / FMath::Max(6.f, Pop) * 1.6f, 0.f, 1.6f);
	for (FTCPerson& P : People) P.Sanity = FMath::Clamp(P.Sanity + (Cozy - .55f + 1.8f * TCDuty::Focus(this, ETCTheme::Morale) - (Stats.PowerRatio < .5f ? 1.2f : 0.f) - (Stats.Condition < 45.f ? 1.1f : 0.f)) * H, 0.f, 100.f);
}

void ATCOffice::RefreshStats()
{
	Stats.Pop = People.Num();
	for (uint16& R : Stats.Roles) R = 0;
	float San = 0, Hun = 0;
	int32 Wounded = 0;
	for (const FTCPerson& P : People)
	{
		Stats.Roles[int32(P.Role)] = uint16(Stats.Roles[int32(P.Role)] + 1);
		San += P.Sanity;
		Hun += P.Food;
		Wounded += P.Health < 60.f;
	}
	Stats.Wounded = uint8(FMath::Min(255, Wounded));
	Stats.Sanity = People.Num() ? San / People.Num() : 0.f;
	Stats.Hunger = People.Num() ? Hun / People.Num() : 0.f;
	int32 Beds = 0;
	for (const FTCSpotDef& S : Spots) Beds += S.Type == ETCSpot::Bed;
	Stats.Beds = Beds;
	// living Trollge: whatever has no tube (any more) moves into a cell that stands around
	int32 All = Plan.Cells.Num();
	bool bDark = false;
	ATCBuildable* Free = FreeCell(All, bDark);
	Stats.Cells = uint8(FMath::Min(255, All));
	if (const int32 In = Specimens.Num() - SpecOut; bInterior && !bDirty && In > Plan.Cells.Num() && Free)
	{
		const uint8 Ph = Specimens[In - 1];
		Specimens.RemoveAt(In - 1);
		Specimens.Add(Ph);
		++SpecOut;
		Free->SetState(Ph + 1);
		bSpecDirty = true;
	}
}

void ATCOffice::Construction(float H)
{
	const ATCGameState* GS = ATCGameState::Get(this);
	float Pool = (BuildWork + H * .35f) * (IsHQ() ? 1.f + .6f * TCDuty::Focus(this, ETCTheme::Upkeep) : 1.f);
	BuildWork = 0.f;
	bool bDone = false;
	for (FTCRoom& R : Rooms)
	{
		if (R.Built >= 1.f || Pool <= 0.f) continue;
		const float Need = R.Area() * .32f * (R.Floor < 0 && GS->HasTech(TEXT("eng_excavate")) ? .5f : 1.f);
		const float Take = FMath::Min(Pool, (1.f - R.Built) * Need);
		R.Built += Take / Need;
		Pool -= Take;
		if (R.Built >= .999f)
		{
			R.Built = 1.f;
			bDone = true;
			if (IsHQ()) const_cast<ATCGameState*>(GS)->Alert(ETCAlert::Good, FString::Printf(TEXT("Construction finished: %s on %s."), TC::RoomName(R.Type), R.Floor < 0 ? *FString::Printf(TEXT("basement %d"), -R.Floor) : R.Floor == 0 ? TEXT("the ground floor") : TEXT("the upper floor")), ToWorld(TCPlan::CellCenter(R.Floor, R.X, R.Y)));
		}
	}
	if (bDone) bDirty = true;
}

void ATCOffice::Drip(float H)
{
	DripTimer -= H;
	const bool bUs = IsHQ();
	const int32 Pop = bUs ? People.Num() : Stats.Pop;
	const uint8 Was = Stats.Drip;
	Stats.Drip = bUs ? (!Auto.bRecruit ? 3 : Stats.Beds <= Pop ? 1 : Stock[ETCRes::Food] <= Pop * 1.5f ? 2 : 0) : Pop <= 30 ? 3 : Stock[ETCRes::Food] <= Pop * 1.5f ? 2 : 0;
	if (DripTimer > 0.f) return;
	DripTimer = FMath::Max(.05f, DripTimer + 2.f);
	ATCGameState* GS = ATCGameState::Get(this);
	if (Stats.Drip)
	{
		// said once a day, when it could be helped
		if (bUs && (Stats.Drip == 1 || Stats.Drip == 2) && Was == Stats.Drip && GS->Hours - DripTold > 24.f)
		{
			DripTold = GS->Hours;
			GS->Alert(ETCAlert::Warning, Stats.Drip == 1 ? TEXT("Survivors are turned away at the gate: there is no free bed. Build a Dormitory.") : TEXT("Survivors are turned away at the gate: there is not enough food for them."));
		}
		return;
	}
	if (!bUs && !bActive) { ++Stats.Pop; return; }
	const float A = TC::Rnd(20.f, 160.f) * PI / 180.f;
	const FVector2D P = FVector2D(GetActorLocation()) + FVector2D(FMath::Cos(A), FMath::Sin(A)) * 7000.0;
	const FVector At = UTCTerrain::Get(this)->Ground(P.X, P.Y);
	if (FTCPerson* Q = Person(AddPerson(ETCRole::Civilian, true, &At))) { Q->Food = 40; Q->Water = 40; Q->Sanity = 45; }
}

/** The civilian managers and military directors run the place when nobody tells them what to do. */
void ATCOffice::Autopilot(float H)
{
	ATCGameState* GS = ATCGameState::Get(this);
	TGuardValue<bool> Staff(bByStaff, true);
	ArriveTimer -= H * (1.f + .25f * CountRole(ETCRole::RadioOperator) + .5f * FMath::Min(1.f, ObjectSum(uint8(ETCFunc::RadioTower))));
	Drip(H);
	if (Auto.bRecruit && ArriveTimer <= 0.f)
	{
		ArriveTimer = TC::Rnd(9.f, 20.f);
		const int32 Room = Stats.Beds - People.Num();
		if (Room > 0 && Stock[ETCRes::Food] > People.Num() * 1.5f)
		{
			const int32 N = FMath::Min(Room, FMath::RandRange(1, 3 + People.Num() / 40));
			const UTCTerrain* T = UTCTerrain::Get(this);
			const float A = TC::Rnd(20.f, 160.f) * PI / 180.f;
			for (int32 i = 0; i < N; ++i)
			{
				const FVector2D P = FVector2D(GetActorLocation()) + FVector2D(FMath::Cos(A), FMath::Sin(A)) * 7000.0 + FVector2D(TC::Rnd(-250, 250), TC::Rnd(-250, 250));
				const FVector At = T->Ground(P.X, P.Y);
				const int32 Id = AddPerson(ETCRole::Civilian, true, &At);
				if (FTCPerson* Q = Person(Id)) { Q->Food = 35; Q->Water = 35; Q->Sanity = 45; }
			}
			GS->Alert(ETCAlert::Good, FString::Printf(TEXT("%d survivor%s heard the signal and %s walking to the office."), N, N == 1 ? TEXT("") : TEXT("s"), N == 1 ? TEXT("is") : TEXT("are")), ToWorld(FVector(FMath::Cos(A) * 7000, FMath::Sin(A) * 7000, 0)));
		}
	}
	AutoTimer -= H;
	if (AutoTimer > 0.f) return;
	AutoTimer = TC::Rnd(1.2f, 2.4f);
	const int32 Pop = People.Num();
	if (Pop == 0) return;

	if (Auto.bAssign)
	{
		// fill the gaps with civilians
		auto Need = [&](ETCRole R, int32 N) { return CountRole(R) < N; };
		TArray<ETCRole> Wish;
		if (Need(ETCRole::Guard, FMath::Max(3, Pop / 9))) Wish.Add(ETCRole::Guard);
		if (Need(ETCRole::Doctor, FMath::Max(1, Pop / 16))) Wish.Add(ETCRole::Doctor);
		if (Need(ETCRole::Cook, FMath::Max(1, Pop / 24))) Wish.Add(ETCRole::Cook);
		if (Stats.AvgFood < 0.f && Need(ETCRole::Farmer, FMath::Max(2, Pop / 9))) Wish.Add(ETCRole::Farmer);
		if (Need(ETCRole::Engineer, FMath::Max(2, Pop / 11))) Wish.Add(ETCRole::Engineer);
		if (Need(ETCRole::Researcher, FMath::Max(3, Pop / 6))) Wish.Add(ETCRole::Researcher);
		if (Need(ETCRole::Soldier, FMath::Max(3, Pop / 7))) Wish.Add(ETCRole::Soldier);
		if (Need(ETCRole::Manager, FMath::Max(1, Pop / 14))) Wish.Add(ETCRole::Manager);
		if (Need(ETCRole::RadioOperator, 1)) Wish.Add(ETCRole::RadioOperator);
		// two of each sit at the morning briefing of the headquarters
		const int32 Pair = IsHQ() && Pop >= 40 ? 2 : 1;
		if (Need(ETCRole::Counselor, FMath::Max(Pair, Pop / 40))) Wish.Add(ETCRole::Counselor);
		if (Need(ETCRole::MilitaryDirector, Pair)) Wish.Add(ETCRole::MilitaryDirector);
		int32 Free = 0;
		for (const FTCPerson& P : People) Free += P.Role == ETCRole::Civilian;
		const int32 Keep = FMath::Max(2, Pop / 8);
		for (ETCRole R : Wish)
		{
			if (Free <= Keep) break;
			FTCPerson* Pick = People.FindByPredicate([](const FTCPerson& P) { return P.Role == ETCRole::Civilian && P.Order == ETCTask::Idle && P.Health > 60 && !P.Lab; });
			if (!Pick) break;
			Assign(Pick->Id, R);
			--Free;
		}
	}
	ObjectWait -= AutoTimer;
	if (ObjectWait <= 0.f && CountRole(ETCRole::Engineer) > 0)
	{
		ObjectWait = 4.f;
		bool b = false;
		if (Auto.bBuild)
		{
			if (Stats.PowerMake < Stats.PowerUse * 1.08f) b = (GS->HasTech(TEXT("eng_wind")) && AutoObject(TEXT("WindTurbine"), false)) || AutoObject(TEXT("Generator"), false);
			if (!b && Stats.AvgWater < 0.f && Stock[ETCRes::Water] < Pop * 16.f) b = AutoObject(TEXT("Purifier"), false);
			if (!b && Stats.AvgFood < 0.f && Stock[ETCRes::Food] < Pop * 16.f) b = AutoObject(TEXT("Greenhouse"), false) || AutoObject(TEXT("FarmPlot"), false);
			if (!b && GS->Day() >= 3 && ObjectSum(uint8(ETCFunc::RadioTower)) <= 0.f) b = AutoObject(TEXT("RadioTower"), false);
		}
		if (!b && Auto.bDefend && GS->Trolls && Stats.Protection < 420.f + Pop * 3.f + GS->Day() * 70.f + GS->Census[1] * 2.f)
		{
			const FTCObjectDef* Best = nullptr;
			float Power = 0.f;
			for (const FTCObjectDef& O : TCCat::Objects())
			{
				if (O.Func != ETCFunc::Turret || !GS->HasTech(O.Tech) || O.Materials > Stock[ETCRes::Materials] * .4f || O.Money > Stock[ETCRes::Money] * .5f) continue;
				const float V = O.Param * FMath::Max(1.f, O.Rpm / 60.f);
				if (V > Power) { Power = V; Best = &O; }
			}
			if (Best) AutoObject(Best->Id, true);
		}
	}
	if (Auto.bBuild && CountRole(ETCRole::Manager) > 0 && !Rooms.ContainsByPredicate([](const FTCRoom& R) { return R.Built < 1.f; }))
	{
		ETCRoom T = ETCRoom::None;
		int32 W = 3, Hh = 2;
		if (Stats.Beds < Pop + 4) { T = ETCRoom::Dormitory; W = 4; Hh = 3; }
		else if (Stats.PowerRatio < .95f && GS->HasTech(TEXT("eng_wind"))) { T = ETCRoom::PowerPlant; W = 4; Hh = 2; }
		else if (Stats.AvgFood < .5f && GS->HasTech(TEXT("life_hydro"))) { T = ETCRoom::Hydroponics; W = 3; Hh = 3; }
		else if (Stats.AvgWater < .5f && GS->HasTech(TEXT("life_water"))) { T = ETCRoom::WaterPlant; W = 2; Hh = 2; }
		else if (Stats.Cap < 700 + Pop * 12) { T = ETCRoom::Storage; W = 4; Hh = 2; }
		else if (Cells(ETCRoom::Recreation) < Pop / 5) { T = ETCRoom::Recreation; W = 4; Hh = 3; }
		else if (Cells(ETCRoom::Lab) < CountRole(ETCRole::Researcher) * 2) { T = ETCRoom::Lab; W = 4; Hh = 3; }
		if (T != ETCRoom::None && GS->HasTech(TCCat::Room(T)->Tech))
		{
			FTCRoom R;
			FString Why;
			// a quick look first: checking the way through takes longer
			const bool bPlace = AutoPlace(T, W, Hh, R, false);
			const bool bPay = bPlace && StaffCan(RoomCost(R)) && Stock[ETCRes::Materials] > RoomCost(R)[ETCRes::Materials] + 60;
			if (bPlace && (!bPay || AutoPlace(T, W, Hh, R)))
			{
				if (bPay && AddRoom(R, false, Why)) GS->Alert(ETCAlert::Info, FString::Printf(TEXT("The managers ordered a new %s in basement %d."), TC::RoomName(T), -R.Floor));
			}
			else
			{
				// more corridor, then more depth
				FTCRoom C;
				if (AutoPlace(ETCRoom::Corridor, 1, 4, C, false) && StaffCan(RoomCost(C)) && AutoPlace(ETCRoom::Corridor, 1, 4, C)) AddRoom(C, false, Why);
				else if (StaffCan(DigCost()) && Stock[ETCRes::Materials] > DigCost()[ETCRes::Materials] + 80 && DigFloor(false, Why)) GS->Alert(ETCAlert::Info, FString::Printf(TEXT("The managers opened basement level %d."), -TCPlan::Lowest(Rooms)));
			}
		}
	}
}

bool ATCOffice::AutoObject(FName Id, bool bRoof)
{
	const FTCObjectDef* D = TCCat::Object(Id);
	const UStaticMesh* M = D ? TCCat::Mesh(D->Mesh) : nullptr;
	const ATCGameState* GS = ATCGameState::Get(this);
	const UTCTerrain* T = UTCTerrain::Get(this);
	if (!M || !T || !GS->HasTech(D->Tech)) return false;
	const float Save = GS->HasTech(TEXT("eng_logistics")) ? .85f : 1.f;
	const FTCStock Cost = FTCStock::Make(D->Money, 0, 0, 0, D->Materials * Save, 0, 0, 0);
	if (!StaffCan(Cost) || Stock[ETCRes::Materials] < Cost[ETCRes::Materials] + 60) return false;
	const FBox B = M->GetBoundingBox();
	const FIntRect& Bd = Plan.Bounds;
	TArray<FTransform> Try;
	if (bRoof)
	{
		// guns look outwards from the edge of the roof
		const double Hx = (Bd.Max.X - Bd.Min.X) * 200.0 - 190, Hy = (Bd.Max.Y - Bd.Min.Y) * 200.0 - 190, Cx = (Bd.Max.X + Bd.Min.X) * 200.0, Cy = (Bd.Max.Y + Bd.Min.Y) * 200.0;
		for (double K : {1.0, -1.0, .5, -.5, .75, -.75, .25, -.25, 0.0})
		{
			Try.Add(FTransform(FRotator(0, 90, 0), FVector(Cx + Hx * K, Cy + Hy, Plan.RoofZ)));
			Try.Add(FTransform(FRotator(0, -90, 0), FVector(Cx - Hx * K, Cy - Hy, Plan.RoofZ)));
			Try.Add(FTransform(FRotator(0, 0, 0), FVector(Cx + Hx, Cy + Hy * K, Plan.RoofZ)));
			Try.Add(FTransform(FRotator(0, 180, 0), FVector(Cx - Hx, Cy - Hy * K, Plan.RoofZ)));
		}
	}
	else
	{
		for (int32 r = 0; r < 4; ++r) for (double X = Bd.Min.X * 400.0 + 300; X < Bd.Max.X * 400.0 - 200; X += 350)
		{
			const FVector W = T->Ground(ToWorld(FVector(X, 0, 0)).X, ToWorld(FVector(0, Bd.Min.Y * 400.0 - 750 - r * 620, 0)).Y);
			if (T->Slope(W.X, W.Y) < .12f) Try.Add(FTransform(FRotator(0, -90, 0), ToLocal(W)));
		}
	}
	for (const FTransform& L : Try)
	{
		const FVector P = ToWorld(L.GetLocation()) - FVector(0, 0, B.Min.Z);
		FVector E = B.GetExtent() + FVector(35, 35, 0);
		E.Z = FMath::Max(10.0, E.Z - 12.0);
		const FVector C = P + L.GetRotation().RotateVector(FVector(B.GetCenter().X, B.GetCenter().Y, 0)) + FVector(0, 0, B.GetCenter().Z + 14.0);
		FCollisionObjectQueryParams Q;
		Q.AddObjectTypesToQuery(ECC_WorldStatic);
		Q.AddObjectTypesToQuery(ECC_WorldDynamic);
		Q.AddObjectTypesToQuery(ECC_Vehicle);
		if (GetWorld()->OverlapAnyTestByObjectType(C, L.GetRotation(), Q, FCollisionShape::MakeBox(E))) continue;
		if (!Spend(Cost, ETCMoney::StaffObjects)) return false;
		ATCBuildable::Place(GetWorld(), Id, FTransform(L.GetRotation(), P), 0, this);
		const_cast<ATCGameState*>(GS)->Alert(ETCAlert::Info, FString::Printf(TEXT("The staff put up a %s %s."), D->Name, bRoof ? TEXT("on the roof") : TEXT("behind the office")), P);
		return true;
	}
	return false;
}

/** Offices nobody is watching live by the numbers, but live they do. */
void ATCOffice::RemoteLife(float H)
{
	ATCGameState* GS = ATCGameState::Get(this);
	const int32 Near = GS->Trolls ? GS->Trolls->CountNear(GetActorLocation(), 11000.f, true) : 0;
	Stats.Attackers = Near;
	if (Type == ETCOfficeType::Abandoned || Type == ETCOfficeType::Overrun)
	{
		Stats.Pop = 0;
		return;
	}
	float Pop = Stats.Pop;
	const float Guards = Pop * (Type == ETCOfficeType::Military ? .55f : .22f) + 2.f;
	if (Near > 0 && !bActive)
	{
		// a fight, resolved in small steps: shots fired versus people lost
		DefenseAcc += H * Guards * (Stock[ETCRes::Ammo] > 5 ? 2.4f : .5f) * (Type == ETCOfficeType::Military ? 1.6f : 1.f);
		Stock[ETCRes::Ammo] = FMath::Max(0.f, Stock[ETCRes::Ammo] - Near * 2.f * H * 8.f);
		while (DefenseAcc >= 1.f)
		{
			DefenseAcc -= 1.f;
			const int32 I = GS->Trolls->Nearest(GetActorLocation(), 11000.f, true);
			if (I == INDEX_NONE) break;
			// few of them against many guards: everybody aims at the same ones, and their ink hardens
			GS->Trolls->Damage(I, 160.f * ATCTrollgeManager::Softened(Guards / Near, GS->Trolls->Trolls[I].Phase, GS->Rules.Difficulty), GetActorLocation(), nullptr, 0);
		}
		const float Loss = Near * .55f * H * GS->Rules.TrollDamage;
		Pop -= Loss * TC::Rnd(.4f, 1.4f) > FMath::FRand() ? FMath::Max(1.f, FMath::RoundToFloat(Loss)) : 0.f;
		if (bKnown && !bAlarm)
		{
			GS->Alert(ETCAlert::Radio, FString::Printf(TEXT("%s is under attack by about %d Trollge and asks for help!"), *OfficeName, Near), GetActorLocation());
		}
		bAlarm = true;
	}
	else
	{
		if (bAlarm && bKnown && Near == 0) GS->Alert(ETCAlert::Radio, FString::Printf(TEXT("%s held the line. %d people are still standing."), *OfficeName, int32(Pop)), GetActorLocation());
		bAlarm = Near > 0;
		const bool bStruggle = Type == ETCOfficeType::Struggling;
		const float Thrift = bStruggle ? .86f : Type == ETCOfficeType::Military ? .97f : 1.09f;
		Stock[ETCRes::Food] += Pop * .12f * (Thrift * (Specialty == TEXT("Farming") ? 1.35f : 1.f) - 1.f) * H;
		Stock[ETCRes::Water] += Pop * .14f * (Thrift - 1.f) * H;
		Stock[ETCRes::Money] += Pop * (Specialty == TEXT("Trade") ? .55f : .22f) * Thrift * H;
		Stock[ETCRes::Materials] += Pop * (Specialty == TEXT("Trade") || Specialty == TEXT("Technology") ? .10f : .05f) * H;
		Stock[ETCRes::Ammo] += Pop * (Type == ETCOfficeType::Military ? .55f : .08f) * H;
		Stock[ETCRes::Medicine] += Pop * (Specialty == TEXT("Medical") ? .07f : .008f) * H;
		Stock[ETCRes::Samples] += Pop * (Specialty == TEXT("Science") || Specialty == TEXT("Technology") ? .0022f : .0004f) * H;
		for (int32 i = 0; i < 8; ++i) Stock.V[i] = FMath::Clamp(Stock.V[i], 0.f, i == 7 ? 60.f : 9000.f);
		if (Stock[ETCRes::Food] <= 0.f || Stock[ETCRes::Water] <= 0.f)
		{
			if (FMath::FRand() < H * .10f) Pop -= 1.f;
		}
		else if (Pop < 140 && FMath::FRand() < H * Pop * .0024f)
		{
			Pop += 1.f;
		}
	}
	Stats.Pop = FMath::Max(0, FMath::RoundToInt32(Pop));
	if (!bAlarm) Drip(H);
	Stats.Protection = Guards * 24.f;
	Stats.Sanity = Type == ETCOfficeType::Struggling ? 42.f : 68.f;
	Stats.Condition = Type == ETCOfficeType::Struggling ? 38.f : Type == ETCOfficeType::Military ? 82.f : 74.f;
	Stats.Beds = Stats.Pop + 10;
	if (Stats.Pop <= 0)
	{
		Type = ETCOfficeType::Overrun;
		People.RemoveAll([](const FTCPerson& P) { return !P.bRoad; });      // whoever is out with a transport lives
		bAlarm = false;
		GS->Alert(ETCAlert::Danger, FString::Printf(TEXT("%s has fallen. Nobody answers the radio any more."), *OfficeName), GetActorLocation());
		for (const TPair<uint32, uint8>& E : Plan.EdgeKind) if (E.Value == 1 && FMath::FRand() < .4f) Broken.AddUnique(E.Key);
		bDirty = true;
		if (GS->Trolls) for (int32 i = 0; i < 6; ++i) GS->Trolls->Spawn(ToWorld(FVector(TC::Rnd(-1500, 1500), 2600 + TC::Rnd(0, 900), 0)), ETCPhase::Hostile);
	}
	else if (Type == ETCOfficeType::Struggling && Stats.Pop > 58)
	{
		Type = ETCOfficeType::Bustling;
		if (bKnown) GS->Alert(ETCAlert::Radio, FString::Printf(TEXT("%s is thriving again: %d people."), *OfficeName, Stats.Pop));
	}
	else if (Type == ETCOfficeType::Bustling && Stats.Pop < 24)
	{
		Type = ETCOfficeType::Struggling;
		if (bKnown) GS->Alert(ETCAlert::Radio, FString::Printf(TEXT("%s is barely holding on: %d people left."), *OfficeName, Stats.Pop));
	}
	// trusted friends share what they learn
	if (Relation > 72.f && Stats.Pop > 0) GS->AddResearch(Stats.Pop * .02f * H);
}

void ATCOffice::Activate(bool b)
{
	if (b == bActive) return;
	bActive = b;
	if (b)
	{
		if (!IsHQ())
		{
			// match the crowd to the simulated head count
			for (int32 i = People.Num() - 1; i >= 0 && People.Num() > Stats.Pop; --i) if (!People[i].bRoad) People.RemoveAt(i);
			FRandomStream R(Index * 31 + Stats.Pop);
			while (People.Num() < Stats.Pop)
			{
				const float K = R.FRand();
				const bool bArmy = Type == ETCOfficeType::Military;
				const ETCRole Job = K < (bArmy ? .42f : .06f) ? ETCRole::Soldier : K < (bArmy ? .56f : .18f) ? ETCRole::Guard : K < .30f ? ETCRole::Researcher : K < .37f ? ETCRole::Doctor : K < .47f ? ETCRole::Engineer : K < .55f ? ETCRole::Farmer : K < .60f ? ETCRole::Cook : K < .66f ? ETCRole::Manager : K < .69f ? ETCRole::RadioOperator : K < .71f ? ETCRole::Counselor : ETCRole::Civilian;
				AddPerson(Job, false);
			}
			if (People.Num() && !People.ContainsByPredicate([](const FTCPerson& P) { return P.Role == ETCRole::Manager; })) People[0].Role = ETCRole::Manager;
		}
		int32 N = 0;
		for (FTCPerson& P : People)
		{
			if (!Actors.Contains(P.Id) && !P.bRoad && (IsHQ() || N < 46))
			{
				SpawnActorFor(P);
				++N;
			}
		}
		if (!bKnown)
		{
			bKnown = true;
			if (ATCGameState* GS = ATCGameState::Get(this)) GS->Alert(ETCAlert::Radio, FString::Printf(TEXT("Discovered: %s (%s)"), *OfficeName, TC::OfficeTypeName(Type)), GetActorLocation());
		}
	}
	else
	{
		TMap<int32, TWeakObjectPtr<ATCNpc>> Out;
		for (auto& A : Actors)
		{
			if (!A.Value.IsValid()) continue;
			const FTCPerson* P = Person(A.Key);
			if (P && P->bRoad) Out.Add(A.Key, A.Value);                     // the crews drive on
			else if (A.Value->SquadId == 0) A.Value->Destroy();
		}
		Actors = MoveTemp(Out);
		if (!IsHQ()) Stats.Pop = People.Num();
	}
}

// ------------------------------------------------------------------ elevator
void ATCOffice::CallLift(int32 Floor)
{
	LiftGoal = int8(FMath::Clamp(Floor, Plan.Lowest, Plan.Highest + 1));
	LiftWait = .5f;
	ForceNetUpdate();
}

void ATCOffice::UpdateLift(float Dt)
{
	if (!bInterior || LiftOpen.Num() == 0) return;
	const float Goal = LiftGoal * TC::Storey;
	bool bClosed = true;
	for (float O : LiftOpen) bClosed &= O < .04f;
	if (FMath::Abs(Goal - LiftZ) > .5f)
	{
		if (bClosed)
		{
			const float Left = FMath::Abs(Goal - LiftZ);
			LiftZ = FMath::FInterpConstantTo(LiftZ, Goal, Dt, FMath::Clamp(Left * 1.6f, 40.f, 420.f));
		}
	}
	else if (LiftZ != Goal)
	{
		LiftZ = Goal;
		if (UTCFx* Fx = UTCFx::Get(this)) Fx->PlayAt(TEXT("Ding"), ToWorld(LiftCenter + FVector(0, 0, LiftZ + 200)), .6f, 1.f, 1500.f);
	}
	Cab->SetRelativeLocation(LiftCenter + FVector(0, 0, LiftZ));
	for (int32 i = 0; i < LiftOpen.Num(); ++i)
	{
		const int32 F = Plan.Lowest + i;
		const bool bHere = LiftGoal == F && FMath::Abs(LiftZ - F * TC::Storey) < 1.f;
		LiftOpen[i] = FMath::FInterpConstantTo(LiftOpen[i], bHere ? 1.f : 0.f, Dt, 1.25f);
		for (int32 s = 0; s < 2; ++s)
		{
			UStaticMeshComponent* L = LiftLeaves[i * 2 + s];
			const float Y = -200.f + (s ? 1.f : -1.f) * (38.f + 74.f * FMath::SmoothStep(0.f, 1.f, LiftOpen[i]));
			L->SetRelativeLocation(FVector(398, Y, F * TC::Storey));
			const ECollisionEnabled::Type C = LiftOpen[i] > .6f ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryAndPhysics;
			if (L->GetCollisionEnabled() != C) L->SetCollisionEnabled(C);
		}
	}
}

// ------------------------------------------------------------------ lighting: a small pool follows the camera
void ATCOffice::UpdateLights(float Dt, const FVector& Cam)
{
	constexpr int32 PoolSize = 56;
	const FVector L = ToLocal(Cam);
	const bool bNear = bInterior && FVector::DistXY(Cam, GetActorLocation()) < 11000.f;
	LightTimer -= Dt;
	if (bNear && LightTimer <= 0.f)
	{
		LightTimer = .22f;
		if (Lights.Num() == 0)
		{
			for (int32 i = 0; i < PoolSize; ++i)
			{
				URectLightComponent* C = NewObject<URectLightComponent>(this);
				C->SetMobility(EComponentMobility::Movable);
				C->SetIntensityUnits(ELightUnits::Lumens);
				C->SetIntensity(0.f);
				C->SetSourceWidth(230.f);
				C->SetSourceHeight(260.f);
				C->SetBarnDoorAngle(88.f);
				C->SetAttenuationRadius(950.f);
				C->SetVolumetricScatteringIntensity(.25f);
				C->SetCastShadows(true);
				C->SetupAttachment(RootComponent);
				C->SetRelativeRotation(FRotator(-90, 0, 0));
				C->RegisterComponent();
				Lights.Add(C);
			}
			LightLamp.Init(INDEX_NONE, PoolSize);
			LightNow.Init(0.f, PoolSize);
		}
		TArray<TPair<double, int32>> Order;
		for (int32 i = 0; i < Plan.Lamps.Num(); ++i)
		{
			if (Plan.Lamps[i].Lumens <= 0.f) continue;
			const FVector D = Plan.Lamps[i].P - L;
			const double S = D.Size2D() + FMath::Abs(D.Z - 140.0) * 3.2;
			if (S < 7600.0) Order.Add({S, i});
		}
		Order.Sort([](const TPair<double, int32>& A, const TPair<double, int32>& B) { return A.Key < B.Key; });
		if (Order.Num() > PoolSize) Order.SetNum(PoolSize);
		TSet<int32> Want;
		for (const auto& O : Order) Want.Add(O.Value);
		for (int32 i = 0; i < PoolSize; ++i)
		{
			if (LightLamp[i] != INDEX_NONE && Want.Contains(LightLamp[i])) Want.Remove(LightLamp[i]);
			else LightLamp[i] = INDEX_NONE;
		}
		for (int32 Lamp : Want)
		{
			const int32 Free = LightLamp.IndexOfByKey(INDEX_NONE);
			if (Free == INDEX_NONE) break;
			LightLamp[Free] = Lamp;
			LightNow[Free] = 0.f;
			Lights[Free]->SetRelativeLocation(Plan.Lamps[Lamp].P);
			Lights[Free]->SetLightColor(Plan.Lamps[Lamp].C);
		}
	}
	if (Lights.Num() == 0) return;
	const float T = GetWorld()->GetTimeSeconds();
	const float Power = Stats.PowerRatio;
	const ATCGameState* LightState = ATCGameState::Get(this);
	const float DayDim = LightState && LightState->Sky ? FMath::Lerp(.38f, 1.f, LightState->Sky->NightFactor) : 1.f;     // daylight outside is stronger than lamps
	for (int32 i = 0; i < Lights.Num(); ++i)
	{
		float Goal = 0.f;
		if (bNear && LightLamp[i] != INDEX_NONE && Plan.Lamps.IsValidIndex(LightLamp[i]))
		{
			const FTCLampDef& Q = Plan.Lamps[LightLamp[i]];
			Goal = Q.Lumens * DayDim * FMath::Lerp(.04f, 1.f, Power);
			if (Power < .9f && Power > .1f) Goal *= .55f + .45f * FMath::Clamp(FMath::PerlinNoise1D(T * 5.f + LightLamp[i] * 1.7f) * 3.f + .6f, 0.f, 1.f);
			if (bAlarm && (LightLamp[i] % 3) == 0)
			{
				Lights[i]->SetLightColor(FLinearColor(1.f, .06f, .03f));
				Goal *= .5f + .5f * FMath::Sin(T * 5.f);
			}
			else
			{
				Lights[i]->SetLightColor(Q.C);
			}
		}
		LightNow[i] = FMath::FInterpTo(LightNow[i], Goal, Dt, 7.f);
		Lights[i]->SetIntensity(LightNow[i]);
		const bool bVis = LightNow[i] > 3.f;
		if (Lights[i]->IsVisible() != bVis) Lights[i]->SetVisibility(bVis);
	}
}

// ------------------------------------------------------------------ frame
void ATCOffice::Tick(float Dt)
{
	Super::Tick(Dt);
	ATCGameState* GS = ATCGameState::Get(this);
	if (!GS) return;
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const FVector Cam = PC && PC->PlayerCameraManager ? PC->PlayerCameraManager->GetCameraLocation() : FVector::ZeroVector;

	LodTimer -= Dt;
	if (LodTimer <= 0.f)
	{
		LodTimer = .5f;
		// interiors exist on machines that need them; the server needs every one with a visitor
		double D = FVector::DistXY(Cam, GetActorLocation());
		if (HasAuthority())
		{
			for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
			{
				if (It->Get() && It->Get()->GetPawnOrSpectator()) D = FMath::Min(D, FVector::DistXY(It->Get()->GetPawnOrSpectator()->GetActorLocation(), GetActorLocation()));
			}
		}
		const bool bWant = IsHQ() || D < (bInterior ? InteriorRange * 1.35f : InteriorRange);
		if (bWant != bInterior || !bShell)
		{
			bInterior = bWant;
			bShell = true;
			bDirty = true;
			if (bInterior && !FindComponentByClass<UNavigationInvokerComponent>() && HasAuthority())
			{
				UNavigationInvokerComponent* Inv = NewObject<UNavigationInvokerComponent>(this);
				Inv->SetGenerationRadii(IsHQ() ? 9000.f : 6000.f, IsHQ() ? 11000.f : 8000.f);
				Inv->RegisterComponent();
			}
			if (!bInterior) if (UNavigationInvokerComponent* Inv = FindComponentByClass<UNavigationInvokerComponent>())
			{
				Inv->Deactivate();                                       // destroying it alone would keep its walking mesh for good
				Inv->DestroyComponent();
			}
		}
	}
	RebuildWait -= Dt;
	if (bDirty && RebuildWait <= 0.f)
	{
		RebuildWait = .6f;
		Rebuild();
	}
	if (bSpotsDirty && HasAuthority()) RebuildSpots();
	UpdateLift(Dt);
	if (GetNetMode() != NM_DedicatedServer)
	{
		UpdateLights(Dt, Cam);
		if (bSpecDirty && bInterior)
		{
			bSpecDirty = false;
			for (UStaticMeshComponent* C : SpecimenMeshes) if (C) C->DestroyComponent();
			SpecimenMeshes.Reset();
			for (int32 i = 0; i < Specimens.Num() - SpecOut && i < Plan.Cells.Num(); ++i)
			{
				UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
				C->SetCanEverAffectNavigation(false);
				C->SetStaticMesh(TCCat::Mesh(FString::Printf(TEXT("Trollge/SM_Trollge_P%d"), FMath::Clamp(int32(Specimens[i]) + 1, 1, 3))));
				C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				C->SetupAttachment(RootComponent);
				C->RegisterComponent();
				C->SetRelativeScale3D(FVector(.88));
				SpecimenMeshes.Add(C);
			}
		}
		const float T = GetWorld()->GetTimeSeconds();
		for (int32 i = 0; i < SpecimenMeshes.Num(); ++i)
		{
			if (SpecimenMeshes[i] && Plan.Cells.IsValidIndex(i)) SpecimenMeshes[i]->SetRelativeLocationAndRotation(Plan.Cells[i] + FVector(0, 0, 14 + 6 * FMath::Sin(T * .9f + i)), FRotator(0, T * 9.f + i * 70, 0));
		}
	}
	if (!HasAuthority()) return;

	const float DH = Dt * GS->HoursPerSecond();
	if (bInterior && !bDirty) Activate(true);
	else if (!bInterior) Activate(false);
	AlarmLeft -= Dt;
	if (bAlarm && AlarmLeft <= 0.f && IsHQ()) SetAlarm(false);
	DistressWait -= Dt;
	IntruderWait -= Dt;
	TuneWait -= Dt;
	TuneSpots();
	if (IntruderWait <= 0.f && IsHQ() && GS->Trolls)
	{
		IntruderWait = .7f;
		TArray<int32> In;
		GS->Trolls->InRadius(GetActorLocation(), 5400.f, In);
		const FVector Was = bIntruder ? Intruder : GetActorLocation();
		double Best = 1e18;
		bIntruder = false;
		for (int32 I : In)
		{
			const FTCTroll& T = GS->Trolls->Trolls[I];
			if (!ATCTrollgeManager::IsHostile(T.Phase) || T.Hp <= 0.f || !IsInside(FVector(T.P), 0.f)) continue;
			const double D = FVector::DistSquared(FVector(T.P), Was);
			if (D < Best) { Best = D; Intruder = FVector(T.P); bIntruder = true; }
		}
		if (bIntruder) SetAlarm(true);
	}
	HourAcc += DH;
	if (HourAcc >= .08f)
	{
		if (IsHQ())
		{
			Economy(HourAcc);
			Construction(HourAcc);
			Autopilot(HourAcc);
			const int32 Near = GS->Trolls ? GS->Trolls->CountNear(GetActorLocation(), 9000.f, true) : 0;
			Stats.Attackers = Near;
			GS->Threat = FMath::Clamp(Near / 18.f + (bAlarm ? .25f : 0.f), 0.f, 1.f);
			const bool bSirens = ObjectSum(uint8(ETCFunc::Siren)) > 0.f;
			if (Near >= (bSirens ? 2 : 4)) SetAlarm(true);
		}
		else
		{
			RemoteLife(HourAcc);
			if (bActive) Stats.Pop = People.Num();
		}
		HourAcc = 0.f;
	}
	StatTimer -= Dt;
	if (StatTimer <= 0.f)
	{
		StatTimer = 1.f;
		if (IsHQ() || bActive) RefreshStats();
	}
}

// ================================================================== doors
ATCDoor::ATCDoor()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetNetUpdateFrequency(6.f);
	SetNetCullDistanceSquared(FMath::Square(16000.f));
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void ATCDoor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ATCDoor, Kind);
	DOREPLIFETIME(ATCDoor, bOpen);
	DOREPLIFETIME(ATCDoor, bBroken);
	DOREPLIFETIME(ATCDoor, Health);
	DOREPLIFETIME(ATCDoor, bLocked);
}

void ATCDoor::Init(uint8 InKind, ATCOffice* InOffice, uint32 InEdge)
{
	Kind = InKind;
	Office = InOffice;
	Edge = InEdge;
}

float ATCDoor::MaxHp() const
{
	static const float Hp[] = {170.f, 460.f, 950.f, 1700.f, 1100.f};
	const ATCGameState* GS = ATCGameState::Get(this);
	return Hp[FMath::Min<int32>(Kind, 4)] * (GS && GS->HasTech(TEXT("def_walls")) ? 1.6f : 1.f);
}

void ATCDoor::MakeMesh()
{
	bMesh = true;
	for (UStaticMeshComponent* C : Leaves) if (C) C->DestroyComponent();
	Leaves.Reset();
	static const TCHAR* M[] = {TEXT("Building/SM_Bld_DoorOffice"), TEXT("Building/SM_Bld_DoorEntry"), TEXT("Building/SM_Bld_DoorGarage"), TEXT("Building/SM_Bld_DoorBlast"), TEXT("Lab/SM_Lab_Door")};
	for (int32 i = 0; i < (Kind == 1 ? 2 : 1); ++i)
	{
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
		C->SetCanEverAffectNavigation(false);
		C->SetStaticMesh(TCCat::Mesh(M[FMath::Min<int32>(Kind, 4)]));
		C->SetMobility(EComponentMobility::Movable);
		C->SetCollisionProfileName(TEXT("BlockAll"));
		C->SetupAttachment(RootComponent);
		C->RegisterComponent();
		Leaves.Add(C);
	}
	Open = -1.f;
}

void ATCDoor::TCDamage(const FTCHit& Hit)
{
	if (!HasAuthority() || bBroken) return;
	// claws hardly scratch a blast door, it takes a crowd or patience
	Health -= Hit.Damage * (Kind == 3 && Hit.FromPhase != ETCPhase::Count ? .25f : 1.f) / MaxHp();
	if (Office.IsValid()) Office->SetAlarm(true);
	if (Health <= 0.f)
	{
		Health = 0.f;
		bBroken = true;
		OnRep_Broken();
		ForceNetUpdate();
	}
}

void ATCDoor::OnRep_Broken()
{
	if (bBroken)
	{
		if (UTCFx* Fx = UTCFx::Get(this))
		{
			Fx->Dust(GetActorLocation() + FVector(0, 0, 100), 2.2f);
			Fx->Impact(GetActorLocation() + FVector(0, 0, 110), GetActorForwardVector(), ETCImpact::Wood, 3.f);
			Fx->PlayAt(TEXT("Thud"), GetActorLocation(), 1.f, .7f, 5000.f);
		}
	}
	Open = -1.f;
}

void ATCDoor::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!bMesh) MakeMesh();
	if (HasAuthority())
	{
		Check -= Dt;
		if (Check <= 0.f)
		{
			Check = .14f + FMath::FRand() * .04f;
			const ATCGameState* GS = ATCGameState::Get(this);
			const double R = Kind == 2 ? 900.0 : Kind == 1 ? 330.0 : 190.0;
			const FVector P = GetActorLocation();
			bool b = false;
			if (GS && !bLocked)
			{
				for (const TWeakObjectPtr<AActor>& W : GS->TargetActors)
				{
					const AActor* A = W.Get();
					if (!A || FMath::Abs(A->GetActorLocation().Z - P.Z - 90) > 230 || FVector::DistSquaredXY(A->GetActorLocation(), P) > R * R) continue;
					const ITCTarget* T = Cast<ITCTarget>(A);
					if (T && T->TCIsAlive() && T->TCIsHuman())
					{
						b = true;
						break;
					}
				}
			}
			if (b && Kind == 3 && GS->Trolls)
			{
				// nobody holds a blast door open for what is coming down the corridor
				TArray<int32> L;
				GS->Trolls->InRadius(P, 750.f, L);
				for (int32 I : L) if (ATCTrollgeManager::IsHostile(GS->Trolls->Trolls[I].Phase) && FMath::Abs(GS->Trolls->Trolls[I].P.Z - P.Z) < 260.f) { b = false; break; }
			}
			bOpen = b;
		}
	}
	const float Goal = bOpen || bBroken ? 1.f : 0.f;
	if (Open == Goal) return;
	const float Was = Open;
	Open = Open < 0.f ? Goal : FMath::FInterpConstantTo(Open, Goal, Dt, Kind == 2 ? .7f : 3.2f);
	if ((Was == 0.f || Was == 1.f) && Open != Was && !bBroken)
	{
		if (UTCFx* Fx = UTCFx::Get(this)) Fx->PlayAt(Kind == 0 ? TEXT("Door") : TEXT("DoorSlide"), GetActorLocation(), .45f, TC::Rnd(.94f, 1.06f), 1600.f);
	}
	const float K = FMath::SmoothStep(0.f, 1.f, Open);
	for (int32 i = 0; i < Leaves.Num(); ++i)
	{
		UStaticMeshComponent* C = Leaves[i];
		if (!C) continue;
		C->SetVisibility(!bBroken);
		if (Kind == 0)
		{
			// hinge on one side
			const FVector Hinge(0, -61, 0);
			const FRotator R(0, -92.f * K, 0);
			C->SetRelativeLocationAndRotation(Hinge + R.RotateVector(FVector(0, 61, 0)), R);
		}
		else if (Kind == 1)
		{
			const float s = i ? 1.f : -1.f;
			C->SetRelativeLocationAndRotation(FVector(3.f * s, s * (67.f + 122.f * K), 0), FRotator(0, i ? 180 : 0, 0));
		}
		else if (Kind == 2)
		{
			C->SetRelativeLocation(FVector(0, 0, 330.f * K));
			C->SetRelativeScale3D(FVector(1, 1, FMath::Max(.04f, 1.f - .96f * K)));
		}
		else
		{
			C->SetRelativeLocation(FVector(0, (Kind == 4 ? -164.f : 146.f) * K, 0));
		}
		C->SetCollisionEnabled(Open > .35f ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryAndPhysics);
	}
}
