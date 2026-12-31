#include "TCTrollge.h"
#include "TCOffice.h"
#include "TrollgeCivilization.h"
#include "TCBuildable.h"
#include "TCCatalog.h"
#include "TCFx.h"
#include "TCGameState.h"
#include "TCNpc.h"
#include "TCSoldier.h"
#include "TCTerrain.h"
#include "Components/AudioComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"
#include "Net/UnrealNetwork.h"
#include "TCPlayerController.h"
#include "TCVehicle.h"

DECLARE_STATS_GROUP(TEXT("Trollge"), STATGROUP_Trollge, STATCAT_Advanced);
DECLARE_CYCLE_STAT(TEXT("Simulate"), STAT_TrollSim, STATGROUP_Trollge);
DECLARE_CYCLE_STAT(TEXT("Render"), STAT_TrollRender, STATGROUP_Trollge);

namespace
{
	constexpr ECollisionChannel TrollChannel = ECC_GameTraceChannel2;
	constexpr float NearRange = 22000.f;
	float BaseHp(ETCPhase P)
	{
		switch (P)
		{
		case ETCPhase::Docile: return 70.f;
		case ETCPhase::Hostile: return 130.f;
		case ETCPhase::Reformed: return 110.f;
		default: return 3200.f;
		}
	}
	float BodyRadius(ETCPhase P) { return P == ETCPhase::Tangled ? 190.f : 42.f; }
}

ATCTrollgeManager::ATCTrollgeManager()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	bAlwaysRelevant = true;
	SetNetUpdateFrequency(2.f);
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	// 4 phases x (close with shadows, far without)
	for (int32 i = 0; i < 8; ++i)
	{
		UInstancedStaticMeshComponent* C = CreateDefaultSubobject<UInstancedStaticMeshComponent>(*FString::Printf(TEXT("Trolls%d"), i));
		C->SetupAttachment(RootComponent);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCanEverAffectNavigation(false);
		C->NumCustomDataFloats = 4;
		C->SetCastShadow(i < 4);
		C->bAffectDistanceFieldLighting = false;
		C->SetMobility(EComponentMobility::Movable);
		C->SetHasPerInstancePrevTransforms(true);
		Meshes.Add(C);
	}
	Head.Init(INDEX_NONE, HashSize);
}

ATCTrollgeManager* ATCTrollgeManager::Get(const UObject* Ctx)
{
	const ATCGameState* GS = ATCGameState::Get(Ctx);
	return GS ? GS->Trolls : nullptr;
}

void ATCTrollgeManager::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ATCTrollgeManager, Blips);
	DOREPLIFETIME(ATCTrollgeManager, Heat);
}

void ATCTrollgeManager::BeginPlay()
{
	Super::BeginPlay();
	Terrain = UTCTerrain::Get(this);
	for (int32 i = 0; i < 8; ++i)
	{
		Meshes[i]->SetStaticMesh(TCCat::Mesh(FString::Printf(TEXT("Trollge/SM_Trollge_P%d"), i % 4 + 1)));
	}
	if (ATCGameState* GS = ATCGameState::Get(this))
	{
		GS->Trolls = this;
	}
}

// ------------------------------------------------------------------ population
void ATCTrollgeManager::SetPhase(FTCTroll& T, ETCPhase P)
{
	const ATCGameState* GS = ATCGameState::Get(this);
	T.Phase = P;
	// the ink adapts: after the first week the hostile ones take more and more bullets
	const float Adapt = GS && IsHostile(P) ? 1.f + FMath::Clamp((GS->Day() - 6) * .035f * (.6f + .4f * GS->Rules.Difficulty), 0.f, 1.5f) : 1.f;
	T.MaxHp = BaseHp(P) * (GS ? GS->Rules.TrollHealth : 1.f) * Adapt;
	T.Hp = T.MaxHp;
	T.Burn = 0.f;
	T.Freeze = 0.f;
	T.Target.Reset();
	Paths.Remove(T.Id);
	Hails.Remove(T.Id);
}

int32 ATCTrollgeManager::Spawn(const FVector& P, ETCPhase Phase, int32 GroupId)
{
	FTCTroll T;
	T.Id = NextId++;
	T.Seed = uint8(FMath::Rand());
	T.P = FVector3f(P);
	T.NetP = T.P;
	T.Yaw = T.NetYaw = FMath::FRandRange(-180.f, 180.f);
	T.Goal = FVector2f(P.X, P.Y);
	T.Group = GroupId;
	T.Think = FMath::FRand();
	SetPhase(T, Phase);
	T.bLoner = Phase == ETCPhase::Docile && FMath::FRand() < .5f;
	if (T.bLoner) T.Group = INDEX_NONE;
	T.State = T.Group != INDEX_NONE ? ETCTrollState::March : ETCTrollState::Wander;
	const int32 I = Trolls.Add(T);
	IdMap.Add(T.Id, I);
	return I;
}

void ATCTrollgeManager::Remove(int32 I)
{
	if (!Trolls.IsValidIndex(I))
	{
		return;
	}
	IdMap.Remove(Trolls[I].Id);
	Paths.Remove(Trolls[I].Id);
	Hails.Remove(Trolls[I].Id);
	Trolls.RemoveAtSwap(I, EAllowShrinking::No);
	if (Trolls.IsValidIndex(I))
	{
		IdMap.Add(Trolls[I].Id, I);
	}
}

bool ATCTrollgeManager::Capture(int32 I)
{
	FString Why;
	if (!CanCatch(I, Why)) return false;
	Trolls[I].Hp = -1.f;
	DeadList.AddUnique(I);
	return true;
}

bool ATCTrollgeManager::CanCatch(int32 I, FString& Say) const
{
	if (!Trolls.IsValidIndex(I) || Trolls[I].Hp <= 0.f) { Say = TEXT("gone"); return false; }
	const FTCTroll& T = Trolls[I];
	if (T.State == ETCTrollState::Reforming || T.State == ETCTrollState::Mutating) { Say = TEXT("not while it changes"); return false; }
	if (T.Phase == ETCPhase::Tangled) { Say = TEXT("far too big for a net"); return false; }
	if (T.Phase == ETCPhase::Hostile && T.Freeze < .5f && T.Hp > T.MaxHp * .35f) { Say = TEXT("too violent: weaken or freeze it first"); return false; }
	return true;
}

void ATCTrollgeManager::SeedPopulation(int32 Docile, int32 Hostile)
{
	if (!Terrain)
	{
		Terrain = UTCTerrain::Get(this);
	}
	int32 Left = Docile;
	while (Left > 0)
	{
		const float A = FMath::FRand() * 2 * PI, D = FMath::FRandRange(42000.f, 240000.f);
		const FVector2D C(FMath::Cos(A) * D, FMath::Sin(A) * D);
		if (Terrain->InLake(C.X, C.Y))
		{
			continue;
		}
		const int32 N = FMath::Min(Left, FMath::RandRange(3, 8));
		for (int32 i = 0; i < N; ++i)
		{
			const FVector2D Q = C + FVector2D(FMath::VRand()) * 1800.0;
			Spawn(Terrain->Ground(Q.X, Q.Y), ETCPhase::Docile);
		}
		Left -= N;
	}
	for (int32 i = 0; i < Hostile; ++i)
	{
		const float A = FMath::FRand() * 2 * PI, D = FMath::FRandRange(60000.f, 260000.f);
		Spawn(Terrain->Ground(FMath::Cos(A) * D, FMath::Sin(A) * D), ETCPhase::Hostile);
	}
	GatherTimer = 0.f;
}

// ------------------------------------------------------------------ main loop
void ATCTrollgeManager::Tick(float Dt)
{
	Super::Tick(Dt);
	const double T0 = FPlatformTime::Seconds();
	if (!Terrain)
	{
		return;
	}
	++Frame;
	{
		SCOPE_CYCLE_COUNTER(STAT_TrollSim);
		GatherTimer -= Dt;
		if (HasAuthority())
		{
			if (GatherTimer <= 0.f)
			{
				GatherTimer = .25f;
				GatherTargets();
			}
			Rehash();
			PathBudget = 6;
			for (int32 i = 0; i < Trolls.Num(); ++i)
			{
				if (Trolls[i].bNear)
				{
					Update(i, Dt);
				}
				else if (((uint32(i) + Frame) & 15u) == 0u)
				{
					Update(i, Dt * 16.f);
				}
			}
			TickGroups(Dt);
			SlowTimer += Dt;
			if (SlowTimer >= 1.f)
			{
				SlowTick(SlowTimer);
				SlowTimer = 0.f;
			}
			if (DeadList.Num())
			{
				DeadList.Sort([](int32 A, int32 B) { return A > B; });
				for (int32 I : DeadList)
				{
					Remove(I);
				}
				DeadList.Reset();
			}
			SendPackets(Dt);
		}
		else
		{
			const float K = 1.f - FMath::Exp(-9.f * Dt);
			for (int32 i = Trolls.Num() - 1; i >= 0; --i)
			{
				FTCTroll& T = Trolls[i];
				T.Seen += Dt;
				T.Flash = FMath::Max(0.f, T.Flash - Dt * 6.f);
				T.Timer = FMath::Max(0.f, T.Timer - Dt);
				if (T.Seen > (T.bNear ? 1.6f : 7.f))
				{
					Remove(i);
					continue;
				}
				const FVector3f D = T.NetP - T.P;
				T.P += D.SizeSquared() > FMath::Square(2500.f) ? D : D * (T.bNear ? K : FMath::Min(1.f, K * .25f));
				if (!T.bOffTerrain)
				{
					T.P.Z = Terrain->Height(T.P.X, T.P.Y);
				}
				T.Yaw += FMath::FindDeltaAngleDegrees(T.Yaw, T.NetYaw) * K;
			}
			if (GatherTimer <= 0.f)
			{
				GatherTimer = .1f;
				Rehash();
			}
		}
	}
	if (GetNetMode() != NM_DedicatedServer)
	{
		SCOPE_CYCLE_COUNTER(STAT_TrollRender);
		Render(Dt);
		UpdateSounds(Dt);
	}
	LastMs = FMath::Lerp(LastMs, float((FPlatformTime::Seconds() - T0) * 1000.0), .1f);
}

/** Who gets the blame for a shot: soldiers who fire out of a vehicle are out of reach, so it is the vehicle. */
static AActor* Blame(AActor* A)
{
	const ATCNpc* N = Cast<ATCNpc>(A);
	return N && N->Vehicle ? N->Vehicle.Get() : A;
}

void ATCTrollgeManager::GatherTargets()
{
	ATCGameState* GS = ATCGameState::Get(this);
	Targets.Reset();
	Interest.Reset();
	for (int32 i = GS->TargetActors.Num() - 1; i >= 0; --i)
	{
		AActor* A = GS->TargetActors[i].Get();
		if (!A)
		{
			GS->TargetActors.RemoveAtSwap(i);
			continue;
		}
		ITCTarget* I = Cast<ITCTarget>(A);
		if (!I || !I->TCIsAlive())
		{
			continue;
		}
		// whoever sits in a vehicle is out of reach: the vehicle gets the claws
		if (const ATCNpc* N = Cast<ATCNpc>(A)) if (N->Vehicle) continue;
		FTargetRef& R = Targets.AddDefaulted_GetRef();
		R.Actor = A;
		R.I = I;
		R.P = A->GetActorLocation();
		R.R = I->TCRadius();
		R.Threat = I->TCThreat();
		R.bHuman = I->TCIsHuman();
		if (const ATCNpc* N = Cast<ATCNpc>(A)) if (N->Sup) { R.Notice = N->Sup->Notice(); R.bMimic = N->Sup->S.Has(ETCMod::Face); }
		if (const ATCVehicle* V = Cast<ATCVehicle>(A)) if (V->Def) { R.Fwd = FVector2D(V->GetActorForwardVector()).GetSafeNormal(); R.Half = FVector2D(V->Def->Box.X, V->Def->Box.Y) * 50.0; if (V->OnSupplyRun() && !V->IsAir()) { R.bSupplies = true; R.Vel = V->Velocity; } }
		if (R.bHuman) for (const ATCOffice* O : GS->Offices) if (O && FVector::DistSquaredXY(R.P, O->GetActorLocation()) < FMath::Square(17000.0) && O->IsSheltered(R.P)) { R.bHidden = true; break; }
	}
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		if (const APlayerController* PC = It->Get())
		{
			FVector L;
			FRotator Q;
			PC->GetPlayerViewPoint(L, Q);
			Interest.Add(FVector(L.X, L.Y, NearRange));
		}
	}
	Interest.Add(FVector(0, 0, NearRange));
	// whoever drives through the wild is hunted there, whether a Director watches or not
	for (const FTargetRef& R : Targets) if (R.bHuman) if (const ATCVehicle* V = Cast<ATCVehicle>(R.Actor.Get())) if (V->bRail || V->Haul) Interest.Add(FVector(R.P.X, R.P.Y, 13000.0));
	// and soldiers out of the lab fight wherever they were sent
	for (const FTargetRef& R : Targets) if (R.P.SizeSquared2D() > FMath::Square(16000.0)) if (const ATCNpc* N = Cast<ATCNpc>(R.Actor.Get())) if (N->Sup) Interest.Add(FVector(R.P.X, R.P.Y, 9000.0));
	for (FTCTroll& T : Trolls)
	{
		T.bNear = false;
		for (const FVector& P : Interest)
		{
			if (FMath::Square(P.X - T.P.X) + FMath::Square(P.Y - T.P.Y) < P.Z * P.Z)
			{
				T.bNear = true;
				break;
			}
		}
		if (T.bNear)
		{
			T.Slow = 0.f;
			for (const FField& F : Fields)
			{
				if (F.S > 0 && FVector::DistSquared(F.P, FVector(T.P)) < F.R * F.R)
				{
					T.Slow = FMath::Max(T.Slow, F.S);
				}
			}
		}
	}
	for (int32 i = Fields.Num() - 1; i >= 0; --i)
	{
		Fields[i].T -= .25f;
		if (Fields[i].T <= 0.f)
		{
			Fields.RemoveAtSwap(i);
		}
	}
}

void ATCTrollgeManager::AddSlowField(const FVector& P, float Radius, float Strength)
{
	for (FField& F : Fields)
	{
		if (FVector::DistSquared(F.P, P) < 100.f)
		{
			F.T = .8f;
			F.S = Strength;
			F.R = Radius;
			return;
		}
	}
	Fields.Add({P, Radius, Strength, .8f});
}

void ATCTrollgeManager::Rehash()
{
	FMemory::Memset(Head.GetData(), 0xFF, Head.Num() * sizeof(int32));
	Next.SetNumUninitialized(Trolls.Num(), EAllowShrinking::No);
	for (int32 i = 0; i < Trolls.Num(); ++i)
	{
		const int32 H = HashOf(Cell(Trolls[i].P.X), Cell(Trolls[i].P.Y));
		Next[i] = Head[H];
		Head[H] = i;
	}
}

/** On the last stretch of a raid. */
bool ATCTrollgeManager::Storms(const FTCTroll& T) const
{
	if (!T.bNear || T.Group == INDEX_NONE || T.State != ETCTrollState::March) return false;
	const FTCGroup* G = Groups.FindByPredicate([&T](const FTCGroup& Q) { return Q.Id == T.Group; });
	return G && G->Stage == ETCGroupStage::Assault;
}

float ATCTrollgeManager::SpeedOf(const FTCTroll& T) const
{
	const ATCGameState* GS = ATCGameState::Get(this);
	const bool bNight = GS && GS->IsNight();
	float S = 110.f;
	switch (T.Phase)
	{
	case ETCPhase::Docile: S = T.Group != INDEX_NONE || T.bSeek ? 170.f : 105.f; break;
	// after somebody they sprint: a Director without an exoskeleton (640) does not get away on foot
	case ETCPhase::Hostile: S = T.State == ETCTrollState::Chase || Storms(T) ? (bNight ? 780.f : 700.f) : T.State == ETCTrollState::March ? 330.f : 160.f; break;
	case ETCPhase::Reformed: S = 52.f; break;
	default: S = T.State == ETCTrollState::Chase || Storms(T) ? 960.f : 360.f; break;
	}
	S *= .9f + T.Seed / 255.f * .22f;
	if (!T.bNear && T.Phase == ETCPhase::Hostile && T.State == ETCTrollState::Wander) for (const FHaunt& Q : Haunts) if (T.Goal == Q.P) S *= 3.f;
	// far from every eye they cover ground quickly, so that a raid can assemble
	if (!T.bNear && T.Group != INDEX_NONE && T.State == ETCTrollState::March) S *= 1.8f;
	return S * (1.f - T.Slow) * (1.f - FMath::Clamp(T.Freeze, 0.f, 1.f));
}

void ATCTrollgeManager::Update(int32 I, float Dt)
{
	FTCTroll& T = Trolls[I];
	if (T.Hp <= 0.f && T.State != ETCTrollState::Reforming && T.State != ETCTrollState::Mutating)
	{
		return;
	}
	T.Flash = FMath::Max(0.f, T.Flash - Dt * 6.f);
	T.Freeze = FMath::Max(0.f, T.Freeze - Dt * (T.Phase == ETCPhase::Tangled ? .5f : .16f));
	T.Cooldown -= Dt;
	T.Rage = FMath::Max(0.f, T.Rage - Dt);
	if (T.Burn > 0.f)
	{
		T.Burn -= Dt;
		T.bBurnt = true;
		if (T.State != ETCTrollState::Reforming && T.State != ETCTrollState::Mutating)
		{
			T.Hp -= 11.f * Dt;
			if (T.Hp <= 0.f)
			{
				Die(I, T.LastHitBy.Get(), TCDmg_Fire);
				return;
			}
		}
	}
	T.Tight = FMath::Max(0.f, T.Tight - Dt);
	if (T.bHang && (T.State == ETCTrollState::Reforming || T.State == ETCTrollState::Mutating))
	{
		// killed on the rope: the puddle belongs on the ground, not in the air
		const float F = FloorOf(FVector(T.P), T.Phase);
		T.P.Z = FMath::Max(F, T.P.Z - 1100.f * Dt);
		T.HangWas = T.P;
		T.TiltQ = FQuat4f::Identity;
		if (T.P.Z <= F + 1.f) T.bHang = false;
	}
	if (T.bHang && T.State != ETCTrollState::Reforming && T.State != ETCTrollState::Mutating) { Hang(T, Dt); return; }
	switch (T.State)
	{
	case ETCTrollState::Reforming:
	case ETCTrollState::Mutating:
		T.Timer -= Dt;
		if (T.Timer <= 0.f)
		{
			const bool bMut = T.State == ETCTrollState::Mutating;
			T.State = ETCTrollState::Wander;
			T.Hp = T.MaxHp;
			T.Timer = 1.5f;
			T.Goal = FVector2f(T.P.X, T.P.Y);
			if (bMut)
			{
				MulticastFx(1, FVector(T.P), 1.f);
				AlertArea(FVector(T.P), 2500.f, T.LastHitBy.Get());
			}
		}
		return;
	case ETCTrollState::Stunned:
		T.Timer -= Dt;
		if (T.Timer <= 0.f)
		{
			T.State = ETCTrollState::Wander;
		}
		return;
	case ETCTrollState::Leap:
	{
		T.Vel.Z -= 2000.f * Dt;
		const FVector A(T.P);
		FVector B = A + FVector(T.Vel) * Dt;
		float Floor = Terrain->Height(B.X, B.Y);
		if (T.Vel.Z < 0.f)
		{
			FHitResult H;
			FCollisionQueryParams Q(SCENE_QUERY_STAT(TrollLand), false);
			if (GetWorld()->LineTraceSingleByChannel(H, A + FVector(0, 0, 60), B - FVector(0, 0, 40), TrollChannel, Q) && H.ImpactNormal.Z > .5f)
			{
				Floor = FMath::Max(Floor, float(H.ImpactPoint.Z));
			}
		}
		if (B.Z <= Floor && T.Vel.Z < 0.f)
		{
			B.Z = Floor;
			T.State = ETCTrollState::Chase;
			T.Think = 0.f;
			T.bOffTerrain = Floor > Terrain->Height(B.X, B.Y) + 25.f;
			MulticastFx(2, B, 1.6f);
			Strike(T, nullptr, nullptr, B);
			T.Cooldown = .7f;
		}
		T.P = FVector3f(B);
		return;
	}
	default:
		break;
	}
	if (T.Freeze >= .98f)
	{
		return;
	}
	T.Think -= Dt;
	if (T.Think <= 0.f)
	{
		if (IsHostile(T.Phase))
		{
			ThinkHostile(T, I);
		}
		else
		{
			ThinkDocile(T);
		}
	}

	// ---- act on the current decision
	AActor* TA = T.Target.Get();
	const FTargetRef* Ref = nullptr;
	if (TA && (T.State == ETCTrollState::Chase || T.State == ETCTrollState::Attack || T.State == ETCTrollState::Breach))
	{
		Ref = Targets.FindByPredicate([TA](const FTargetRef& R) { return R.Actor.Get() == TA; });
		if (!Ref)
		{
			T.Target.Reset();
			T.State = ETCTrollState::Wander;
			T.Think = 0.f;
			return;
		}
		T.Seen = Ref->bHidden ? T.Seen + Dt : 0.f;
		const FVector To = Ref->P - FVector(T.P);
		const float D = float(Ref->Dist(FVector(T.P)));
		const float Reach = (T.Phase == ETCPhase::Tangled ? 340.f : 115.f) + Ref->R;
		T.Goal = FVector2f(Ref->P.X, Ref->P.Y);
		const float Want = FMath::RadiansToDegrees(FMath::Atan2(To.Y, To.X));
		if (D < Reach && FMath::Abs(To.Z - 80.f) < (T.Phase == ETCPhase::Tangled ? 520.f : 210.f))
		{
			T.State = ETCTrollState::Attack;
			T.Yaw = FMath::FixedTurn(T.Yaw, Want, 540.f * Dt);
			if (T.Cooldown <= 0.f)
			{
				Strike(T, Ref, nullptr, Ref->P);
			}
			return;
		}
		T.State = ETCTrollState::Chase;
		if (T.Phase == ETCPhase::Tangled && T.Cooldown <= 0.f && (D > 1100.f || To.Z > 260.f || T.Stuck > 1.2f) && TryLeap(T, Ref->P, 7500.f, Ref->Vel))
		{
			return;
		}
	}
	FVector2D Goal(T.Goal);
	bool bCorner = false;
	if (FPath* Path = Paths.Find(T.Id))
	{
		Path->Age += Dt;
		const FVector2D Me(T.P.X, T.P.Y);
		while (Path->Pts.IsValidIndex(Path->I))
		{
			// reach every corner properly, unless a crowd has already pushed us past it
			const FVector2D C(Path->Pts[Path->I]);
			const double D2 = FVector2D::DistSquared(C, Me);
			const bool bPast = Path->I > 0 && D2 < FMath::Square(120.0) && FVector2D::DotProduct(Me - C, C - FVector2D(Path->Pts[Path->I - 1])) > 0.0;
			if (D2 > FMath::Square(34.0) && !bPast) break;
			++Path->I;
		}
		if (Path->Pts.IsValidIndex(Path->I))
		{
			Goal = FVector2D(Path->Pts[Path->I]);
			bCorner = true;
		}
	}
	FVector2D Dir = Goal - FVector2D(T.P.X, T.P.Y);
	const double Dist = Dir.Size();
	if (Dist < (bCorner ? 5.0 : 60.0))
	{
		T.Vel = FVector3f::ZeroVector;
		return;
	}
	Dir /= Dist;
	Move(T, I, Dir, SpeedOf(T), Dt);
}

void ATCTrollgeManager::ThinkDocile(FTCTroll& T)
{
	T.Think = FMath::FRandRange(1.2f, 3.2f) * (T.bNear ? 1.f : 3.f);
	const FVector2f P(T.P.X, T.P.Y);
	for (const FField& F : Fields)
	{
		if (F.S < 0 && FVector::DistSquared(F.P, FVector(T.P)) < F.R * F.R)
		{
			const FVector2D Away = (FVector2D(P) - FVector2D(F.P)).GetSafeNormal();
			T.Goal = P + FVector2f(Away * 6000.0);
			T.State = ETCTrollState::Wander;
			T.Think = 6.f;
			return;
		}
	}
	const bool bLoner = T.bLoner && T.Phase == ETCPhase::Docile;
	if (bLoner) T.Group = INDEX_NONE;
	if (T.Group != INDEX_NONE)
	{
		if (const FTCGroup* G = Group(T.Group))
		{
			const float A = T.Seed * 2.39996f, R = 170.f * FMath::Sqrt(float(T.Seed % 97) + 1.f);
			T.Goal = FVector2f(G->Pos) + FVector2f(FMath::Cos(A), FMath::Sin(A)) * R;
			T.State = ETCTrollState::March;
			return;
		}
		T.Group = INDEX_NONE;
	}
	T.State = ETCTrollState::Wander;
	if (T.bNear && WayOut(T)) return;
	// they like to stop and stare at people
	if (T.bNear)
	{
		for (const FTargetRef& R : Targets)
		{
			if (R.bHuman && FVector::DistSquared(R.P, FVector(T.P)) < FMath::Square(900.0))
			{
				T.Goal = P;
				T.NetYaw = T.Yaw = FMath::RadiansToDegrees(FMath::Atan2(R.P.Y - T.P.Y, R.P.X - T.P.X));
				T.Think = FMath::FRandRange(1.f, 2.5f);
				return;
			}
		}
	}
	if (bLoner) { Stroll(T); return; }
	if (FVector2f::DistSquared(P, T.Goal) < FMath::Square(150.f) || FMath::FRand() < .06f)
	{
		// the reformed drift away from the noise of the living instead of piling up at the doors
		const FTCSiteDef* Loud = nullptr;
		if (T.Phase == ETCPhase::Reformed) for (const FTCSiteDef& S : Terrain->Sites) if (FMath::Square(P.X - S.Location.X) + FMath::Square(P.Y - S.Location.Y) < FMath::Square(17000.f)) { Loud = &S; break; }
		if (FMath::FRand() < (Loud ? .12f : .45f))
		{
			T.Goal = P;
		}
		else
		{
			const float A = Loud ? FMath::Atan2(P.Y - float(Loud->Location.Y), P.X - float(Loud->Location.X)) + FMath::FRandRange(-.8f, .8f) : FMath::FRand() * 2 * PI;
			const float D = Loud ? FMath::FRandRange(6000.f, 12000.f) : FMath::FRandRange(1200.f, 7000.f);
			FVector2f G = P + FVector2f(FMath::Cos(A), FMath::Sin(A)) * D;
			G.X = FMath::Clamp(G.X, -375000.f, 375000.f);
			G.Y = FMath::Clamp(G.Y, -375000.f, 375000.f);
			T.Goal = Terrain->InLake(G.X, G.Y) ? P : G;
		}
	}
}

/** Half of the docile ones keep to themselves: they wander at random and stand still for a few seconds now and then.
    Whoever has nobody of his kind within 100 m goes to the closest one until he has, and wanders on from there. */
void ATCTrollgeManager::Stroll(FTCTroll& T)
{
	constexpr float Close = 10000.f;
	const FVector2f P(T.P.X, T.P.Y);
	T.Think = FMath::FRandRange(.6f, 1.2f) * (T.bNear ? 1.f : 4.f);
	const FTCTroll* Mate = nullptr;
	float Least = 1e30f;
	for (const FTCTroll& Q : Trolls)
	{
		if (Q.Id == T.Id || Q.Phase != ETCPhase::Docile || Q.Hp <= 0.f) continue;
		const float D = FVector2f::DistSquared(P, FVector2f(Q.P.X, Q.P.Y));
		if (D >= Least) continue;
		Least = D;
		Mate = &Q;
		if (D < Close * Close) break;
	}
	if (Mate && Least > Close * Close)
	{
		T.bSeek = true;
		T.Goal = FVector2f(Mate->P.X, Mate->P.Y);
		return;
	}
	const bool bThere = T.bSeek || FVector2f::DistSquared(P, T.Goal) < FMath::Square(150.f);
	T.bSeek = false;
	if (!bThere && FMath::FRand() > .03f) return;                           // now and then a new idea, or somebody stands at a wall for good
	if (bThere && !T.bRested && FMath::FRand() < .4f)
	{
		T.bRested = true;
		T.Goal = P;
		T.Think = FMath::FRandRange(3.f, 5.f);
		return;
	}
	T.bRested = false;
	for (int32 k = 0; k < 6; ++k)
	{
		const float A = FMath::FRand() * 2 * PI, D = FMath::FRandRange(1200.f, 7000.f);
		const FVector2f G(FMath::Clamp(P.X + FMath::Cos(A) * D, -375000.f, 375000.f), FMath::Clamp(P.Y + FMath::Sin(A) * D, -375000.f, 375000.f));
		if (Terrain->InLake(G.X, G.Y)) continue;
		T.Goal = G;
		break;
	}
}

void ATCTrollgeManager::ThinkHostile(FTCTroll& T, int32 I)
{
	const ATCGameState* GS = ATCGameState::Get(this);
	T.Think = T.bNear ? FMath::FRandRange(.25f, .5f) : FMath::FRandRange(2.f, 4.f);
	const FVector P(T.P);
	FTCGroup* G = T.Group != INDEX_NONE ? Group(T.Group) : nullptr;
	if (T.Group != INDEX_NONE && !G)
	{
		T.Group = INDEX_NONE;
	}
	const bool bAssault = G && G->Stage == ETCGroupStage::Assault;
	const float Aggro = bAssault || T.Rage > 0.f ? 26000.f : T.Phase == ETCPhase::Tangled ? 12000.f : (GS->IsNight() ? 8500.f : 5500.f);
	const FTargetRef* Best = nullptr;
	float BestScore = 1e18f;
	if (T.bNear)
	{
		for (const FTargetRef& R : Targets)
		{
			if (!R.bHuman && R.Threat < 2.f && !bAssault && T.Rage <= 0.f && T.Phase != ETCPhase::Tangled)
			{
				continue;
			}
			const float DZ = float(R.P.Z - P.Z);
			// behind blast doors: whoever saw them go in hammers at the door for a while, nobody else notices
			if (R.bHidden && (T.Target.Get() != R.Actor.Get() || T.Seen > 25.f)) continue;
			// one of them, as far as they can tell; only those who were hit, or saw it, know better for a while
			const bool bKnows = T.Rage > 0.f && T.Target.Get() == R.Actor.Get();
			if (R.bMimic && !bKnows) continue;
			// guns on the roof and aircraft are out of reach for anything that cannot leap
			if (!R.bHuman && FMath::Abs(DZ) > 330.f && T.Phase != ETCPhase::Tangled) continue;
			// people deep underground or behind many floors are hard to sense
			const float D = FVector::Dist2D(R.P, P) + FMath::Abs(DZ) * 3.f;
			if (D > Aggro * (bKnows ? 1.f : R.Notice))
			{
				continue;
			}
			const float S = D / FMath::Max(.2f, R.Threat * (R.bHuman ? 1.6f : .5f)) * (T.Target.Get() == R.Actor.Get() ? .75f : 1.f);
			if (S < BestScore)
			{
				BestScore = S;
				Best = &R;
			}
		}
	}
	if (Best)
	{
		T.Target = Best->Actor;
		if (T.State != ETCTrollState::Attack)
		{
			T.State = ETCTrollState::Chase;
		}
		// around buildings use the navigation mesh, in the open just run
		FPath* Path = Paths.Find(T.Id);
		const bool bComplex = FVector::DistSquaredXY(Best->P, FVector::ZeroVector) < FMath::Square(16000.0) || Terrain->Cleared(Best->P.X, Best->P.Y) > .6f;
		if (bComplex && FVector::DistSquaredXY(Best->P, P) < FMath::Square(9000.0))
		{
			if (PathBudget > 0 && (!Path || Path->Age > 1.4f))
			{
				--PathBudget;
				UNavigationPath* NP = UNavigationSystemV1::FindPathToLocationSynchronously(GetWorld(), P, Best->P);
				if (NP && NP->IsValid() && NP->PathPoints.Num() > 1)
				{
					FPath& N = Paths.FindOrAdd(T.Id);
					N.Pts = NP->PathPoints;
					N.I = 1;
					N.Age = 0.f;
				}
				else
				{
					Paths.Remove(T.Id);
				}
			}
		}
		else if (WayOut(T))
		{
			// far prey: out of the building first, then after it
			T.State = ETCTrollState::Chase;
		}
		else if (Path)
		{
			Paths.Remove(T.Id);
		}
		return;
	}
	T.Target.Reset();
	if (T.bNear && !bAssault && WayOut(T)) return;
	Paths.Remove(T.Id);
	if (G)
	{
		const float A = T.Seed * 2.39996f, R = 190.f * FMath::Sqrt(float(T.Seed % 113) + 1.f);
		T.Goal = FVector2f(bAssault ? G->Goal : G->Pos) + FVector2f(FMath::Cos(A), FMath::Sin(A)) * R;
		T.State = ETCTrollState::March;
		return;
	}
	T.State = ETCTrollState::Wander;
	const FVector2f P2(T.P.X, T.P.Y);
	const bool bThere = FVector2f::DistSquared(P2, T.Goal) < FMath::Square(250.f);
	for (const FHaunt& Q : Haunts)
	{
		// already waiting at the road: stay around
		if (FVector2f::DistSquared(P2, Q.P) > FMath::Square(6000.f)) continue;
		if (bThere || FVector2f::DistSquared(T.Goal, Q.P) > FMath::Square(4500.f) || T.Goal == Q.P)
		{
			const float A = FMath::FRand() * 2 * PI;
			T.Goal = Q.P + FVector2f(FMath::Cos(A), FMath::Sin(A)) * FMath::FRandRange(260.f, 3000.f);
		}
		return;
	}
	if (bThere || FMath::FRand() < .03f)
	{
		if (FMath::FRand() < .5f)
		{
			const FHaunt* Close = nullptr;
			float Least = FMath::Square(150000.f);
			for (const FHaunt& Q : Haunts) { const float D2 = FVector2f::DistSquared(P2, Q.P); if (D2 < Least) { Least = D2; Close = &Q; } }
			if (Close) { T.Goal = Close->P; return; }
		}
		// at night lone hunters drift towards the lights of the nearest office
		const float Roll = FMath::FRand();
		if (GS->IsNight() && Roll < .30f && Terrain->Sites.Num())
		{
			const FTCSiteDef* S = nullptr;
			double BD = 1e18;
			for (const FTCSiteDef& Q : Terrain->Sites)
			{
				const double D = FVector::DistSquaredXY(Q.Location, P);
				if (D < BD) { BD = D; S = &Q; }
			}
			T.Goal = FVector2f(FMath::Lerp(P2.X, float(S->Location.X), .35f), FMath::Lerp(P2.Y, float(S->Location.Y), .35f));
		}
		else
		{
			const float A = FMath::FRand() * 2 * PI, D = FMath::FRandRange(3000.f, 16000.f);
			T.Goal = P2 + FVector2f(FMath::Cos(A), FMath::Sin(A)) * D;
			T.Goal.X = FMath::Clamp(T.Goal.X, -375000.f, 375000.f);
			T.Goal.Y = FMath::Clamp(T.Goal.Y, -375000.f, 375000.f);
		}
	}
}

bool ATCTrollgeManager::WayOut(FTCTroll& T)
{
	const ATCGameState* GS = ATCGameState::Get(this);
	const FVector P(T.P);
	const ATCOffice* In = nullptr;
	for (const ATCOffice* O : GS->Offices) if (O && FVector::DistSquaredXY(P, O->GetActorLocation()) < FMath::Square(17000.0) && O->IsInside(P, 60.f)) { In = O; break; }
	// ruins are their home
	if (!In || In->Plan.Entrances.Num() == 0 || In->Type == ETCOfficeType::Abandoned || In->Type == ETCOfficeType::Overrun) return false;
	T.State = ETCTrollState::Wander;
	const FPath* Path = Paths.Find(T.Id);
	if (Path && Path->Age < 30.f && Path->Pts.IsValidIndex(Path->I)) return true;
	if (PathBudget <= 0) return true;
	--PathBudget;
	const FVector E = In->Plan.Entrances[T.Seed % In->Plan.Entrances.Num()];
	// a spread of points well outside the door
	const FVector Out = In->ToWorld(E + E.GetSafeNormal2D() * (900.0 + T.Seed * 5.0));
	UNavigationPath* NP = UNavigationSystemV1::FindPathToLocationSynchronously(GetWorld(), P, Terrain->Ground(Out.X, Out.Y));
	T.Goal = FVector2f(Out.X, Out.Y);
	if (!NP || !NP->IsValid() || NP->PathPoints.Num() < 2) return false;
	FPath& N = Paths.FindOrAdd(T.Id);
	N.Pts = NP->PathPoints;
	N.I = 1;
	N.Age = 0.f;
	return true;
}

void ATCTrollgeManager::Move(FTCTroll& T, int32 I, const FVector2D& InDir, float Speed, float Dt)
{
	FVector2D Dir = InDir;
	FVector P(T.P);
	const float R = BodyRadius(T.Phase);
	if (T.bNear)
	{
		// keep some distance from each other
		FVector2D Push = FVector2D::ZeroVector;
		const int32 CX = Cell(P.X), CY = Cell(P.Y);
		int32 Seen = 0;
		for (int32 J = Head[HashOf(CX, CY)]; J != INDEX_NONE && Seen < 14; J = Next.IsValidIndex(J) ? Next[J] : INDEX_NONE)
		{
			if (J == I || !Trolls.IsValidIndex(J))
			{
				continue;
			}
			++Seen;
			const FVector2D D(P.X - Trolls[J].P.X, P.Y - Trolls[J].P.Y);
			const double L = D.Size(), Min = R + BodyRadius(Trolls[J].Phase) + 14.0;
			if (L < Min && L > 1.0)
			{
				Push += D / L * (1.0 - L / Min);
			}
		}
		Dir = (Dir + Push * 1.5).GetSafeNormal();
	}
	const FVector Step(Dir * Speed * Dt, 0);
	T.Yaw = FMath::FixedTurn(T.Yaw, FMath::RadiansToDegrees(FMath::Atan2(Dir.Y, Dir.X)), (T.State == ETCTrollState::Chase ? 420.f : 150.f) * Dt);
	const float Ground = Terrain->Height(P.X, P.Y);
	const bool bSolid = T.bNear && (FVector::DistSquaredXY(P, FVector::ZeroVector) < FMath::Square(15000.0) || Terrain->Cleared(P.X, P.Y) > .5f || T.bOffTerrain || ((Frame + I) & (T.State == ETCTrollState::Chase ? 3u : 7u)) == 0);
	FVector Q = P + Step;
	if (bSolid)
	{
		FCollisionQueryParams QP(SCENE_QUERY_STAT(TrollMove), false);
		FHitResult H;
		const FVector A = P + FVector(0, 0, T.Phase == ETCPhase::Tangled ? 160 : 75);
		if (GetWorld()->LineTraceSingleByChannel(H, A, A + FVector(Dir, 0) * (Speed * Dt + R), TrollChannel, QP) && H.ImpactNormal.Z < .6f)
		{
			T.Stuck += Dt;
			if (IsHostile(T.Phase) && T.Cooldown <= 0.f && T.State != ETCTrollState::Wander)
			{
				T.State = T.State == ETCTrollState::March ? T.State : ETCTrollState::Breach;
				Strike(T, nullptr, H.GetActor(), H.ImpactPoint);
			}
			const FVector2D N = FVector2D(H.ImpactNormal).GetSafeNormal();
			FVector2D Slide = Dir - N * FVector2D::DotProduct(Dir, N);
			if (Slide.SizeSquared() < .05)
			{
				Slide = FVector2D(-N.Y, N.X) * (T.Seed & 1 ? 1.0 : -1.0);
			}
			Q = P + FVector(Slide.GetSafeNormal() * Speed * Dt * .7, 0);
			if (GetWorld()->LineTraceTestByChannel(A, A + (Q - P).GetSafeNormal() * (Speed * Dt + R), TrollChannel, QP))
			{
				Q = P;
			}
			if (T.Stuck > 1.6f && Paths.Remove(T.Id)) T.Stuck = .6f;      // the way is blocked: look for another one
			if (!IsHostile(T.Phase) && T.Stuck > 1.f)
			{
				T.Goal = FVector2f(P.X, P.Y) + FVector2f(N) * 2500.f;
				T.Stuck = 0.f;
			}
		}
		else
		{
			T.Stuck = FMath::Max(0.f, T.Stuck - Dt * 2.f);
		}
		const float Up = T.Phase == ETCPhase::Tangled ? 240.f : 75.f;
		if (GetWorld()->LineTraceSingleByChannel(H, Q + FVector(0, 0, Up), Q - FVector(0, 0, 420), TrollChannel, QP))
		{
			const float Z = H.ImpactPoint.Z;
			Q.Z = Z < Q.Z - 45.f ? FMath::Max(Z, float(Q.Z) - 900.f * Dt) : Z;
		}
		else
		{
			Q.Z = FMath::Max(Ground, float(Q.Z) - 900.f * Dt);
		}
		T.bOffTerrain = FMath::Abs(Q.Z - Terrain->Height(Q.X, Q.Y)) > 12.f;
	}
	else
	{
		if (Terrain->InLake(Q.X, Q.Y))
		{
			// wade around the shore instead of walking on the lake bed
			T.Goal = FVector2f(P.X, P.Y) - FVector2f(Dir) * 5000.f + FVector2f(-Dir.Y, Dir.X) * 5000.f;
			Q = P;
		}
		Q.Z = Terrain->Height(Q.X, Q.Y);
		T.bOffTerrain = false;
	}
	Q.X = FMath::Clamp(Q.X, -395000.0, 395000.0);
	Q.Y = FMath::Clamp(Q.Y, -395000.0, 395000.0);
	T.Vel = FVector3f((Q - P) / FMath::Max(Dt, .001f));
	T.P = FVector3f(Q);
}

// ------------------------------------------------------------------ on a rope
float ATCTrollgeManager::FloorOf(const FVector& P, ETCPhase Phase) const
{
	float F = Terrain->Height(P.X, P.Y);
	FHitResult H;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(TrollRope), false);
	if (GetWorld()->LineTraceSingleByChannel(H, P + FVector(0, 0, Phase == ETCPhase::Tangled ? 240 : 90), P - FVector(0, 0, 500), TrollChannel, Q) && H.ImpactNormal.Z > .5f) F = FMath::Max(F, float(H.ImpactPoint.Z));
	return F;
}

void ATCTrollgeManager::RopePull(uint32 Id, const FVector& Delta, const FVector& Dir, float Dt)
{
	const int32 I = IndexOf(Id);
	if (!Trolls.IsValidIndex(I) || Dt <= 0.f) return;
	FTCTroll& T = Trolls[I];
	T.Tight = .3f;
	T.Pull = FVector3f(Dir);
	FVector N = FVector(T.P) + Delta;
	if (T.State == ETCTrollState::Leap)
	{
		const double Out = FVector(T.Vel) | Dir;
		if (Out < 0) T.Vel -= FVector3f(Dir * Out);
	}
	else if (!T.bHang)
	{
		const float F = FloorOf(N, T.Phase);
		if ((Delta.Z > 0 && N.Z > F + 14.f) || Delta.Size() / Dt > 1100.0) { T.bHang = true; T.Calm = 0.f; T.HangWas = T.P; }
		else
		{
			FHitResult H;
			FCollisionQueryParams Q(SCENE_QUERY_STAT(TrollRope), false);
			const FVector Up(0, 0, T.Phase == ETCPhase::Tangled ? 160 : 75);
			if (GetWorld()->LineTraceSingleByChannel(H, FVector(T.P) + Up, FVector(N.X, N.Y, T.P.Z) + Up + Delta.GetSafeNormal2D() * 25.0, TrollChannel, Q) && H.ImpactNormal.Z < .5f) { N.X = T.P.X; N.Y = T.P.Y; }
			N.Z = F;
			T.bOffTerrain = F > Terrain->Height(N.X, N.Y) + 25.f;
		}
	}
	T.P = FVector3f(N);
}

void ATCTrollgeManager::Hang(FTCTroll& T, float Dt)
{
	FVector V = ((FVector(T.P) - FVector(T.HangWas)) / FMath::Max(Dt, .004f)).GetClampedToMaxSize(7000.0);
	V *= FMath::Exp(-.2 * Dt);
	V.Z -= 980.0 * Dt;
	const FVector A(T.P), Up(0, 0, 60);
	FVector B = A + V * Dt;
	FHitResult H;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(TrollRope), false);
	if (GetWorld()->LineTraceSingleByChannel(H, A + Up, B + Up, TrollChannel, Q) && H.ImpactNormal.Z < .5f) { V -= H.ImpactNormal * FMath::Min(0.0, V | H.ImpactNormal) * 1.2; B = A + V * Dt; }
	const float F = FloorOf(B, T.Phase);
	const bool bFloor = B.Z <= F + 1.f;
	if (bFloor) { B.Z = F; V.Z = FMath::Max(0.0, V.Z); const double K = FMath::Exp(-2.6 * Dt); V.X *= K; V.Y *= K; }
	T.P = FVector3f(B);
	T.HangWas = FVector3f(B - V * Dt);
	T.bOffTerrain = B.Z > Terrain->Height(B.X, B.Y) + 25.f;
	const FQuat4f Want = T.Tight > 0.f && !(bFloor && V.SizeSquared() < 40000.0) ? FQuat4f::FindBetweenNormals(FVector3f::UpVector, T.Pull.GetSafeNormal()) : bFloor ? FQuat4f::Identity : T.TiltQ;
	T.TiltQ = FQuat4f::Slerp(T.TiltQ, Want, FMath::Min(1.f, Dt * 5.f)).GetNormalized();
	T.Calm = bFloor && V.SizeSquared() < FMath::Square(160.0) ? T.Calm + Dt : 0.f;
	if (T.Calm > .7f) { T.bHang = false; T.TiltQ = FQuat4f::Identity; T.Think = 0.f; T.Goal = FVector2f(T.P.X, T.P.Y); }
}

bool ATCTrollgeManager::TryLeap(FTCTroll& T, const FVector& At, float MaxRange, const FVector& Lead)
{
	const FVector A(T.P);
	const FVector To = At + Lead * FMath::Clamp((At + Lead * 1.2 - A).Size2D() / 2100.0, .75, 2.6);
	const FVector D = To - A;
	const float L = D.Size2D();
	if (L > MaxRange || FMath::Abs(D.Z) > 2600.f)
	{
		return false;
	}
	// never leap into a building: only when the target is outside or on a roof
	FHitResult H;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(TrollLeap), false);
	if (GetWorld()->LineTraceSingleByChannel(H, To + FVector(0, 0, 2500), To + FVector(0, 0, 150), TrollChannel, Q))
	{
		if (T.Stuck < 1.2f)
		{
			return false;
		}
	}
	const float Time = FMath::Clamp(L / 2100.f, .75f, 2.6f);
	T.Vel = FVector3f(D.X / Time, D.Y / Time, (D.Z + 1000.f * Time * Time) / Time);
	T.State = ETCTrollState::Leap;
	T.Yaw = FMath::RadiansToDegrees(FMath::Atan2(D.Y, D.X));
	T.Cooldown = FMath::FRandRange(3.5f, 6.5f);
	T.Stuck = 0.f;
	Paths.Remove(T.Id);
	MulticastFx(2, A, 1.2f);
	return true;
}

void ATCTrollgeManager::Strike(FTCTroll& T, const FTargetRef* Target, AActor* Blocker, const FVector& At)
{
	const ATCGameState* GS = ATCGameState::Get(this);
	const float Mul = GS->Rules.TrollDamage;
	const bool bBig = T.Phase == ETCPhase::Tangled;
	T.Cooldown = bBig ? 1.35f : FMath::FRandRange(.75f, 1.05f);
	FTCHit Hit;
	Hit.FromPhase = T.Phase;
	Hit.Instigator = nullptr;
	Hit.Location = At;
	if (bBig)
	{
		// a sweep catches the few closest victims it can actually reach, not the whole floor
		T.Cooldown = 1.75f;
		TArray<TPair<double, const FTargetRef*>> L;
		const FVector Mid = FVector(T.P) + FVector(0, 0, 150);
		for (const FTargetRef& R : Targets)
		{
			const double D2 = FVector::DistSquared2D(R.P, FVector(T.P));
			if (R.Actor.IsValid() && D2 < FMath::Square(430.0 + R.R) && FMath::Abs(R.P.Z - T.P.Z) < 380.0) L.Add({D2, &R});
		}
		L.Sort([](const TPair<double, const FTargetRef*>& A, const TPair<double, const FTargetRef*>& B) { return A.Key < B.Key; });
		int32 Hits = 0;
		for (const auto& V : L)
		{
			const FTargetRef& R = *V.Value;
			FHitResult W;
			FCollisionQueryParams Q(SCENE_QUERY_STAT(TrollSweep), false);
			Q.AddIgnoredActor(R.Actor.Get());
			if (GetWorld()->LineTraceSingleByChannel(W, Mid, R.P + FVector(0, 0, 60), TrollChannel, Q) && W.GetActor() != R.Actor.Get()) continue;
			Hit.Direction = (R.P - FVector(T.P)).GetSafeNormal();
			Hit.Damage = (R.bSupplies ? 60.f : R.bHuman ? 46.f : 170.f) * Mul;
			R.I->TCDamage(Hit);
			if (++Hits >= 4) break;
		}
		if (Blocker)
		{
			if (ITCTarget* I = Cast<ITCTarget>(Blocker))
			{
				Hit.Damage = 240.f * Mul;
				Hit.Direction = (At - FVector(T.P)).GetSafeNormal();
				I->TCDamage(Hit);
			}
		}
		MulticastFx(6, At, 1.f);
		return;
	}
	Hit.Damage = 13.f * Mul;
	Hit.Direction = (At - FVector(T.P)).GetSafeNormal();
	if (Target && Target->Actor.IsValid())
	{
		Target->I->TCDamage(Hit);
	}
	else if (Blocker)
	{
		if (ITCTarget* I = Cast<ITCTarget>(Blocker))
		{
			Hit.Damage = 17.f * Mul;
			I->TCDamage(Hit);
		}
	}
	MulticastFx(7, At, 1.f);
}

// ------------------------------------------------------------------ damage
int32 ATCTrollgeManager::Hail(uint32 Id, const AActor* By)
{
	const float Now = GetWorld()->GetTimeSeconds();
	TArray<TPair<const AActor*, float>>& L = Hails.FindOrAdd(Id);
	L.RemoveAllSwap([Now](const TPair<const AActor*, float>& X) { return Now - X.Value > 3.f; }, EAllowShrinking::No);
	if (TPair<const AActor*, float>* Q = L.FindByPredicate([By](const TPair<const AActor*, float>& X) { return X.Key == By; })) Q->Value = Now;
	else L.Add({By, Now});
	return L.Num();
}

void ATCTrollgeManager::Damage(int32 I, float Amount, const FVector& From, AActor* Inst, uint32 Flags)
{
	if (!HasAuthority() || !Trolls.IsValidIndex(I))
	{
		return;
	}
	FTCTroll& T = Trolls[I];
	const ATCGameState* GS = ATCGameState::Get(this);
	T.LastHitBy = Inst;
	if (T.State == ETCTrollState::Reforming || T.State == ETCTrollState::Mutating || T.Hp <= 0.f)
	{
		return;
	}
	if (Flags & TCDmg_Cryo)
	{
		T.Freeze = FMath::Min(T.Phase == ETCPhase::Tangled ? .85f : 1.4f, T.Freeze + (T.Phase == ETCPhase::Tangled ? .012f : .07f));
	}
	if (Flags & TCDmg_Fire)
	{
		T.Burn = FMath::Max(T.Burn, 4.f);
	}
	if (Flags & TCDmg_Shock)
	{
		T.Slow = FMath::Max(T.Slow, .5f);
	}
	if (Flags & TCDmg_Head)
	{
		Amount *= T.Phase == ETCPhase::Tangled ? 1.6f : 2.2f;
		if (GS->HasTech(TEXT("bio_anatomy")))
		{
			Amount *= 1.6f;
		}
	}
	if (T.Freeze > .9f && !(Flags & TCDmg_Cryo))
	{
		Amount *= 1.5f;
	}
	if (IsHostile(T.Phase) && Inst && !(Flags & TCDmg_Full))
	{
		// the ink hardens where everybody aims: one shooter does full damage, a firing squad gets less and less out of every bullet
		const int32 N = Hail(T.Id, Inst);
		// heavy hits still get through: a rocket or a rail loses far less than a rifle bullet
		Amount *= FMath::Pow(Softened(float(N), T.Phase, GS->Rules.Difficulty), FMath::GetMappedRangeValueClamped(FVector2f(60.f, 400.f), FVector2f(1.f, .4f), Amount));
		if (N >= 6 && T.Phase == ETCPhase::Tangled && !bHardNoted)
		{
			bHardNoted = true;
			const_cast<ATCGameState*>(GS)->Alert(ETCAlert::Research, TEXT("The lab reports: the more of us fire at the same one, the harder its ink gets. Heavy guns get through better than rifles."));
		}
	}
	if (bTally && T.Phase == ETCPhase::Tangled)
	{
		const ATCNpc* N = Cast<ATCNpc>(Inst);
		const ATCBuildable* B = Cast<ATCBuildable>(Inst);
		Tally.FindOrAdd(N ? FString::Printf(TEXT("%s with %s"), TC::RoleName(N->Look.Role), *N->Look.Weapon.ToString()) : B && B->Def ? FString(B->Def->Name) : Inst ? Inst->GetClass()->GetName() : FString(TEXT("fire, mines and falls"))) += FMath::Min(Amount, T.Hp);
	}
	T.Hp -= Amount;
	T.Flash = 1.f;
	if (IsHostile(T.Phase) && Inst)
	{
		// the pack notices where it came from
		if (T.Rage < 8.f) AlertArea(FVector(T.P), 1600.f, Inst);
		T.Rage = 16.f;
	}
	if (T.Hp <= 0.f)
	{
		Die(I, Inst, Flags);
		return;
	}
	if (T.Phase == ETCPhase::Docile)
	{
		// provoked: turns on the spot
		const float Frac = T.Hp / T.MaxHp;
		SetPhase(T, ETCPhase::Hostile);
		T.Hp = T.MaxHp * FMath::Max(.6f, Frac);
		T.State = ETCTrollState::Wander;
		T.Think = 0.f;
		MulticastFx(4, FVector(T.P), 1.f);
		AlertArea(FVector(T.P), 1400.f, Inst);
	}
	else if (IsHostile(T.Phase) && Inst && !T.Target.IsValid())
	{
		T.Target = Blame(Inst);
		T.State = ETCTrollState::Chase;
		T.Goal = FVector2f(Inst->GetActorLocation().X, Inst->GetActorLocation().Y);
		T.Think = .2f;
	}
}

void ATCTrollgeManager::AlertArea(const FVector& P, float Radius, AActor* Cause)
{
	Cause = Blame(Cause);
	TArray<int32> L;
	InRadius(P, Radius, L);
	for (int32 I : L)
	{
		FTCTroll& T = Trolls[I];
		if (IsHostile(T.Phase) && Cause)
		{
			T.Target = Cause;
			T.Rage = FMath::Max(T.Rage, 12.f);
			T.State = T.State == ETCTrollState::Leap ? T.State : ETCTrollState::Chase;
		}
		else if (T.Phase == ETCPhase::Docile && FMath::FRand() < .10f)
		{
			SetPhase(T, ETCPhase::Hostile);
			T.Think = FMath::FRandRange(.1f, .8f);
		}
	}
}

int32 ATCTrollgeManager::Explode(const FVector& C, float Radius, float Amount, AActor* Inst, uint32 Flags)
{
	TArray<int32> L;
	InRadius(C, Radius + 200.f, L);
	int32 N = 0;
	for (int32 I : L)
	{
		const FVector P(Trolls[I].P);
		const float H = BodyHeight(Trolls[I].Phase);
		const FVector Q(P.X, P.Y, FMath::Clamp(C.Z, P.Z, P.Z + H));
		const float D = FMath::Max(0.f, float(FVector::Dist(C, Q)) - BodyRadius(Trolls[I].Phase));
		if (D < Radius)
		{
			Damage(I, Amount * FMath::Lerp(1.f, .25f, D / Radius), C, Inst, Flags);
			++N;
		}
	}
	return N;
}

FString ATCTrollgeManager::HauntLine() const
{
	FString S;
	for (const FHaunt& Q : Haunts) S += FString::Printf(TEXT(" [%.0f %.0f: %d angry, %.0f h left]"), Q.P.X, Q.P.Y, CountNear(FVector(Q.P.X, Q.P.Y, Terrain->Height(Q.P.X, Q.P.Y)), 6500.f, true), Q.Until - ATCGameState::Get(this)->Hours);
	return S;
}

FString ATCTrollgeManager::Sensed(const FVector& P, float Radius) const
{
	FString S;
	for (const FTargetRef& R : Targets) if (FVector::DistSquared2D(R.P, P) < Radius * Radius) S += FString::Printf(TEXT(" %s(%.1f%s%s)"), *GetNameSafe(R.Actor.Get()), R.Threat, R.bHuman ? TEXT(" alive") : TEXT(""), R.bHidden ? TEXT(" hidden") : TEXT(""));
	return S;
}

int32 ATCTrollgeManager::Ram(const FVector& C, const FVector& Fwd, float HalfL, float HalfW, const FVector& Velocity, AActor* Vehicle, bool bHostileOnly, int32* Giants)
{
	const float Speed = Velocity.Size();
	if (Speed < 250.f)
	{
		return 0;
	}
	TArray<int32> L;
	InRadius(C, HalfL + 250.f, L);
	const FVector Rt = FVector::CrossProduct(FVector::UpVector, Fwd);
	int32 N = 0;
	for (int32 I : L)
	{
		FTCTroll& T = Trolls[I];
		if (bHostileOnly && (!IsHostile(T.Phase) || T.State == ETCTrollState::Mutating)) continue;
		const FVector D = FVector(T.P) - C;
		const float Pad = BodyRadius(T.Phase);
		if (FMath::Abs(FVector::DotProduct(D, Fwd)) < HalfL + Pad && FMath::Abs(FVector::DotProduct(D, Rt)) < HalfW + Pad && FMath::Abs(D.Z) < 400.f)
		{
			++N;
			if (Giants && T.Phase == ETCPhase::Tangled) ++*Giants;
			if (T.Cooldown < 5.f || T.Phase != ETCPhase::Tangled)
			{
				T.P += FVector3f(Velocity.GetSafeNormal() * (T.Phase == ETCPhase::Tangled ? 20.f : 120.f));
				MulticastFx(3, FVector(T.P) + FVector(0, 0, 100), 1.6f);
				Damage(I, Speed * .22f, C, Vehicle, TCDmg_None);
			}
		}
	}
	return N;
}

void ATCTrollgeManager::Die(int32 I, AActor* Killer, uint32 Flags)
{
	FTCTroll& T = Trolls[I];
	ATCGameState* GS = ATCGameState::Get(this);
	const FVector P(T.P);
	const ETCPhase Was = T.Phase;
	bool bFinal = (Flags & TCDmg_Erase) != 0;
	const bool bFire = (Flags & TCDmg_Fire) || T.bBurnt;
	if (Was == ETCPhase::Tangled)
	{
		bFinal = true;
	}
	else if (!bFinal && Was == ETCPhase::Reformed)
	{
		bFinal = GS->HasTech(TEXT("bio_collapse")) && FMath::FRand() < .6f;
	}
	else if (!bFinal)
	{
		float C = GS->HasTech(TEXT("bio_suppress")) ? .35f : 0.f;
		C += bFire ? .5f : 0.f;
		bFinal = FMath::FRand() < C;
	}
	++GS->Kills;
	if (ATCOffice* H = GS->HQ())
	{
		// what is left near the office ends up in the lab
		if (FVector::DistSquaredXY(P, H->GetActorLocation()) < FMath::Square(16000.0) && FMath::FRand() < (Was == ETCPhase::Tangled ? 1.f : .16f)) H->Stock[ETCRes::Samples] += Was == ETCPhase::Tangled ? 4.f : 1.f;
	}
	GS->OnTrollKilled.Broadcast(Was, P, Killer, bFinal);
	MulticastFx(Was == ETCPhase::Tangled ? 5 : 0, P + FVector(0, 0, 40), Was == ETCPhase::Tangled ? 3.f : 1.f);
	T.bBurnt = false;
	if (bFinal)
	{
		T.Hp = -1.f;
		DeadList.AddUnique(I);
		return;
	}
	T.Group = INDEX_NONE;
	if (Was == ETCPhase::Reformed)
	{
		SetPhase(T, ETCPhase::Tangled);
		T.State = ETCTrollState::Mutating;
		T.Timer = 3.6f;
		T.LastHitBy = Killer;
		if (T.bNear)
		{
			GS->Alert(ETCAlert::Danger, TEXT("A reformed Trollge is mutating into a Tangled one!"), P);
		}
	}
	else
	{
		SetPhase(T, ETCPhase::Reformed);
		T.State = ETCTrollState::Reforming;
		T.Timer = 5.5f;
	}
}

// ------------------------------------------------------------------ groups
int32 ATCTrollgeManager::AddGroup(ETCGroupKind Kind, const FVector2D& Pos, const FVector2D& Goal)
{
	FTCGroup& G = Groups.AddDefaulted_GetRef();
	G.Id = NextGroup++;
	G.Kind = Kind;
	G.Pos = Pos;
	G.Goal = Goal;
	G.Speed = Kind == ETCGroupKind::Migration ? 150.f : 300.f;
	return G.Id;
}

void ATCTrollgeManager::TickGroups(float Dt)
{
	ATCGameState* GS = ATCGameState::Get(this);
	for (int32 g = Groups.Num() - 1; g >= 0; --g)
	{
		FTCGroup& G = Groups[g];
		G.Timer += Dt;
		if (G.Count == 0 && G.Timer > 6.f)
		{
			if (G.Kind == ETCGroupKind::Raid && G.Stage != ETCGroupStage::Gather && G.Office == 0)
			{
				GS->Alert(ETCAlert::Good, TEXT("The raid has been broken. The office stands."));
				if (UTCDuty* Du = UTCDuty::Get(this)) Du->DeedForAll(ETCDeed::Raid);
			}
			Groups.RemoveAt(g);
			continue;
		}
		if (G.Stage == ETCGroupStage::Gather)
		{
			bool bGo = G.Timer > (G.Kind == ETCGroupKind::Raid ? 330.f : 12.f);
			G.Check -= Dt;
			if (!bGo && G.Kind == ETCGroupKind::Raid && G.Timer > 38.f && G.Check <= 0.f)
			{
				// a raid sets out as one mass, not as a string of stragglers
				G.Check = 1.f;
				int32 All = 0, Here = 0;
				for (const FTCTroll& T : Trolls) if (T.Group == G.Id) { ++All; if (FVector2D::DistSquared(FVector2D(T.P.X, T.P.Y), G.Pos) < FMath::Square(7500.0)) ++Here; }
				bGo = Here * 10 >= All * 8;
			}
			if (bGo)
			{
				G.Stage = ETCGroupStage::March;
				G.Timer = G.Check = 0.f;
			}
			continue;
		}
		if (G.Stage == ETCGroupStage::March)
		{
			FVector2D D = G.Goal - G.Pos;
			const double L = D.Size();
			const double Stop = G.Kind == ETCGroupKind::Raid ? 9500.0 : 400.0;
			if (L < Stop)
			{
				if (G.Kind == ETCGroupKind::Raid)
				{
					G.Stage = ETCGroupStage::Assault;
					G.Timer = 0.f;
					if (G.Office == 0)
					{
						GS->Alert(ETCAlert::Danger, FString::Printf(TEXT("RAID! %d Trollge are storming the office!"), G.Count), FVector(G.Pos, 0));
					}
				}
				else
				{
					for (FTCTroll& T : Trolls)
					{
						if (T.Group == G.Id)
						{
							T.Group = INDEX_NONE;
							T.Goal = FVector2f(T.P.X, T.P.Y);
						}
					}
					Groups.RemoveAt(g);
				}
				continue;
			}
			D /= L;
			FVector2D N = G.Pos + D * G.Speed * Dt;
			if (Terrain->InLake(N.X, N.Y))
			{
				N = G.Pos + FVector2D(-D.Y, D.X) * G.Speed * Dt * 1.5;
			}
			G.Pos = N;
			if (G.Kind == ETCGroupKind::Raid && G.Office == 0 && !G.bAnnounced)
			{
				const bool bEarly = GS->HasTech(TEXT("bio_hive")) || GS->Intel.ContainsByPredicate([&](const FVector& C) { return FVector2D::DistSquared(FVector2D(C), G.Pos) < C.Z * C.Z; });
				if (bEarly || L < 24000.0)
				{
					G.bAnnounced = true;
					const float Deg = FMath::RadiansToDegrees(FMath::Atan2(G.Pos.Y, G.Pos.X));
					static const TCHAR* Dirs[] = {TEXT("east"), TEXT("south-east"), TEXT("south"), TEXT("south-west"), TEXT("west"), TEXT("north-west"), TEXT("north"), TEXT("north-east")};
					GS->Alert(ETCAlert::Danger, FString::Printf(TEXT("Raid approaching from the %s: about %d Trollge, %d m away."), Dirs[(FMath::RoundToInt(Deg / 45.f) + 8) % 8], G.Count, int32(L / 100)), FVector(G.Pos, 0));
				}
			}
		}
		else
		{
			G.Check -= Dt;
			if (G.Check <= 0.f)
			{
				G.Check = 1.f;
				const bool bHunting = Trolls.ContainsByPredicate([&](const FTCTroll& T) { return T.Group == G.Id && T.Target.IsValid(); });
				G.Idle = bHunting ? 0.f : G.Idle + 1.f;
			}
			if (G.Idle > 22.f || G.Timer > 300.f)
			{
				// either everyone who came is dead, or there is nobody left to hunt and the pack moves on
				const bool bAny = Trolls.ContainsByPredicate([&](const FTCTroll& T) { return T.Group == G.Id && FVector2D::DistSquared(FVector2D(T.P.X, T.P.Y), G.Goal) < FMath::Square(16000.0); });
				if (G.Office == 0) GS->Alert(ETCAlert::Good, bAny ? TEXT("The Trollge have lost the trail. They are leaving.") : TEXT("The raid has been broken. The office stands."));
				if (UTCDuty* Du = UTCDuty::Get(this); Du && G.Office == 0) Du->DeedForAll(ETCDeed::Raid);
				const float A = FMath::FRand() * 2 * PI;
				G.Kind = ETCGroupKind::Migration;
				G.Stage = ETCGroupStage::March;
				G.Goal = G.Pos + FVector2D(FMath::Cos(A), FMath::Sin(A)) * FMath::FRandRange(90000.f, 160000.f);
				G.Goal.X = FMath::Clamp(G.Goal.X, -360000.0, 360000.0);
				G.Goal.Y = FMath::Clamp(G.Goal.Y, -360000.0, 360000.0);
				G.Speed = 170.f;
				G.Office = INDEX_NONE;
				G.Timer = 0.f;
			}
		}
	}
}

void ATCTrollgeManager::StartRaid(int32 Office, int32 Size, float Bearing)
{
	if (!Terrain->Sites.IsValidIndex(Office))
	{
		return;
	}
	const ATCGameState* GS0 = ATCGameState::Get(this);
	const FVector Site = Terrain->Sites[Office].Location;
	// they gather on the side where most of them roam
	auto Point = [&](float A)
	{
		FVector2D Q = FVector2D(Site) + FVector2D(FMath::Cos(A), FMath::Sin(A)) * FMath::FRandRange(42000.f, 60000.f);
		Q.X = FMath::Clamp(Q.X, -370000.0, 370000.0);
		Q.Y = FMath::Clamp(Q.Y, -370000.0, 370000.0);
		return Q;
	};
	auto Free = [&](const FTCTroll& T)
	{
		if (T.Phase == ETCPhase::Reformed || T.Hp <= 0.f || T.Target.IsValid()) return false;
		if (T.Group == INDEX_NONE) return true;
		const FTCGroup* G = Group(T.Group);                             // herds on the move are swept up as well
		return G && G->Kind == ETCGroupKind::Migration;
	};
	const float Day = GS0 ? float(GS0->Day()) : 1.f;
	const double Reach = 180000.0 + FMath::Min(Day, 20.f) * 5000.0;
	FVector2D Rally = Point(Bearing >= 0 ? FMath::DegreesToRadians(Bearing) : FMath::FRand() * 2 * PI);
	if (Bearing < 0)
	{
		float Best = -1.f;
		for (int32 k = 0; k < 9; ++k)
		{
			const FVector2D Q = Point(FMath::FRand() * 2 * PI);
			float N = 0.f;
			for (const FTCTroll& T : Trolls) if (Free(T) && FVector2D::DistSquared(FVector2D(T.P.X, T.P.Y), Q) < FMath::Square(110000.0)) N += IsHostile(T.Phase) ? 1.f : .3f;
			if (N > Best) { Best = N; Rally = Q; }
		}
	}
	const int32 Id = AddGroup(ETCGroupKind::Raid, Rally, FVector2D(Site));
	Group(Id)->Office = Office;
	// nearest hostiles answer the call; docile ones are swept up and turned
	TArray<TPair<double, int32>> Near;
	for (int32 i = 0; i < Trolls.Num(); ++i)
	{
		const FTCTroll& T = Trolls[i];
		if (Free(T))
		{
			const double D = FVector2D::DistSquared(FVector2D(T.P.X, T.P.Y), Rally) * (IsHostile(T.Phase) ? 1.0 : 4.0);
			if (D < FMath::Square(Reach))
			{
				Near.Add({D, i});
			}
		}
	}
	Near.Sort([](const TPair<double, int32>& X, const TPair<double, int32>& Y) { return X.Key < Y.Key; });
	const int32 N = FMath::Min(Size, Near.Num());
	for (int32 k = 0; k < N; ++k)
	{
		FTCTroll& T = Trolls[Near[k].Value];
		if (T.Phase == ETCPhase::Docile)
		{
			SetPhase(T, ETCPhase::Hostile);
		}
		T.Group = Id;
		T.State = ETCTrollState::March;
		T.Think = 0.f;
	}
	// a big raid tears a few reformed ones apart on the way: what rises from that joins in
	const float Big = Bearing >= 0 ? 0.f : (Day - 4.f) * .34f * (.6f + .4f * (GS0 ? GS0->Rules.Difficulty : 1)) * FMath::FRandRange(.6f, 1.4f);
	int32 Giants = FMath::Clamp(FMath::RoundToInt32(Big), 0, 12), Made = 0;
	if (Giants > 0)
	{
		TArray<TPair<double, int32>> Weak;
		for (int32 i = 0; i < Trolls.Num(); ++i)
		{
			const FTCTroll& T = Trolls[i];
			if (T.Phase != ETCPhase::Reformed || T.Hp <= 0.f || T.bNear || T.State == ETCTrollState::Reforming) continue;
			const double D = FVector2D::DistSquared(FVector2D(T.P.X, T.P.Y), Rally);
			if (D < FMath::Square(Reach)) Weak.Add({D, i});
		}
		Weak.Sort([](const TPair<double, int32>& X, const TPair<double, int32>& Y) { return X.Key < Y.Key; });
		for (; Made < Giants && Made < Weak.Num(); ++Made)
		{
			FTCTroll& T = Trolls[Weak[Made].Value];
			SetPhase(T, ETCPhase::Tangled);
			T.Group = Id;
			T.State = ETCTrollState::March;
			T.Think = 0.f;
		}
	}
	Group(Id)->Count = N + Made;
	UE_LOG(LogTC, Display, TEXT("Raid planned on office %d with %d Trollge and %d Tangled"), Office, N, Made);
}

void ATCTrollgeManager::PlanRaids(float Dt)
{
	const ATCGameState* GS = ATCGameState::Get(this);
	NextRaidHours -= Dt * GS->HoursPerSecond();
	if (NextRaidHours > 0.f)
	{
		return;
	}
	const int32 Hostile = GS->Census[1] + GS->Census[3];
	const float DayF = FMath::Max(1, GS->Day());
	NextRaidHours = FMath::FRandRange(14.f, 34.f) / (1.f + DayF * .05f) / (.7f + .3f * GS->Rules.Difficulty);
	int32 Office = 0;
	const float R = FMath::FRand();
	if (R > .55f && Terrain->Sites.Num() > 1)
	{
		Office = FMath::RandRange(1, Terrain->Sites.Num() - 1);
	}
	const int32 Size = FMath::Clamp(int32((4 + DayF * 3.4f) * (.7f + .35f * GS->Rules.Difficulty) + Hostile * .24f * FMath::FRandRange(.6f, 1.4f) + (GS->HQ() && Office == 0 ? GS->HQ()->People.Num() * .12f : 0.f)), 5, 420);
	if (GS->Day() >= 8 && GS->Day() < 11 && !bAdaptNoted)
	{
		bAdaptNoted = true;
		const_cast<ATCGameState*>(GS)->Alert(ETCAlert::Research, TEXT("The lab reports: the hostile ones take more bullets than last week. The ink adapts. So should we."));
	}
	StartRaid(Office, Size);
}

void ATCTrollgeManager::PlanMigrations(float Dt)
{
	MigrateTimer -= Dt;
	if (MigrateTimer > 0.f || Trolls.Num() < 6)
	{
		return;
	}
	MigrateTimer = FMath::FRandRange(25.f, 70.f);
	if (Groups.Num() > 24)
	{
		return;
	}
	const int32 Seed = FMath::RandRange(0, Trolls.Num() - 1);
	const FTCTroll& S = Trolls[Seed];
	if (S.Group != INDEX_NONE || S.Hp <= 0.f || S.Target.IsValid() || S.Phase == ETCPhase::Reformed || (S.bLoner && S.Phase == ETCPhase::Docile))
	{
		MigrateTimer = 3.f;
		return;
	}
	const bool bHostile = IsHostile(S.Phase);
	const FVector2D C(S.P.X, S.P.Y);
	FVector2D Goal;
	if (bHostile && FMath::FRand() < .45f)
	{
		const FTCSiteDef& Site = Terrain->Sites[FMath::RandRange(0, Terrain->Sites.Num() - 1)];
		Goal = FVector2D(Site.Location) + FVector2D(FMath::VRand()) * 20000.0;
	}
	else
	{
		const float A = FMath::FRand() * 2 * PI, D = FMath::FRandRange(60000.f, 260000.f);
		Goal = C + FVector2D(FMath::Cos(A), FMath::Sin(A)) * D;
	}
	Goal.X = FMath::Clamp(Goal.X, -360000.0, 360000.0);
	Goal.Y = FMath::Clamp(Goal.Y, -360000.0, 360000.0);
	TArray<int32> L;
	InRadius(FVector(S.P), 14000.f, L);
	const int32 Id = AddGroup(bHostile ? ETCGroupKind::Hunt : ETCGroupKind::Migration, C, Goal);
	int32 N = 0;
	for (int32 I : L)
	{
		FTCTroll& T = Trolls[I];
		if (T.Group == INDEX_NONE && IsHostile(T.Phase) == bHostile && T.Phase != ETCPhase::Reformed && T.Hp > 0.f && N < 60 && !(T.bLoner && T.Phase == ETCPhase::Docile))
		{
			T.Group = Id;
			T.State = ETCTrollState::March;
			++N;
		}
	}
	Group(Id)->Count = N;
}

void ATCTrollgeManager::TickHaunts(int32 Angry)
{
	const ATCGameState* GS = ATCGameState::Get(this);
	Haunts.RemoveAll([GS](const FHaunt& Q) { return GS->Hours > Q.Until; });
	if (Trolls.Num() == 0 || Haunts.Num() >= FMath::Clamp(Angry / 18, 0, 8)) return;
	// where there are angry ones already, and never at somebody's door
	const FTCTroll& T = Trolls[FMath::RandRange(0, Trolls.Num() - 1)];
	if (!IsHostile(T.Phase) || T.Group != INDEX_NONE || T.bNear) return;
	const FVector P = Terrain->NearestRoadPoint(FVector(T.P));
	if (FVector::DistSquaredXY(P, FVector(T.P)) > FMath::Square(100000.0)) return;
	for (const FTCSiteDef& S : Terrain->Sites) if (FVector::DistSquaredXY(S.Location, P) < FMath::Square(45000.0)) return;
	for (const FHaunt& Q : Haunts) if (FMath::Square(Q.P.X - P.X) + FMath::Square(Q.P.Y - P.Y) < FMath::Square(80000.0)) return;
	Haunts.Add({FVector2f(float(P.X), float(P.Y)), float(GS->Hours) + TC::Rnd(14.f, 34.f)});
}

void ATCTrollgeManager::SlowTick(float Dt)
{
	ATCGameState* GS = ATCGameState::Get(this);
	int32 C[4] = {0, 0, 0, 0};
	TMap<int32, int32> GC;
	for (const FTCTroll& T : Trolls)
	{
		++C[int32(T.Phase)];
		if (T.Group != INDEX_NONE)
		{
			++GC.FindOrAdd(T.Group);
		}
	}
	for (int32 i = 0; i < 4; ++i)
	{
		GS->Census[i] = C[i];
	}
	GS->PeakTrolls = FMath::Max(GS->PeakTrolls, Trolls.Num());
	TickHaunts(C[1] + C[3]);
	for (FTCGroup& G : Groups)
	{
		G.Count = GC.FindRef(G.Id);
	}

	for (auto It = Hails.CreateIterator(); It; ++It) if (!It.Value().ContainsByPredicate([Now = GetWorld()->GetTimeSeconds()](const TPair<const AActor*, float>& X) { return Now - X.Value <= 3.f; })) It.RemoveCurrent();

	// ---- multiplying: logistic growth, faster at night and much faster in ink rain
	const float H = Dt * GS->HoursPerSecond();
	const float Cap = FMath::Max(50, GS->Rules.TrollCap);
	const float Crowd = Trolls.Num() - C[2] * .7f;                          // the reformed hardly take part any more
	float Rate = .026f * GS->Rules.Growth * FMath::Max(0.f, 1.f - Crowd / Cap);
	Rate *= GS->IsNight() ? 1.35f : .85f;
	Rate *= GS->Weather == ETCWeather::InkRain ? 5.f : 1.f;
	Rate *= GS->HasTech(TEXT("bio_origin")) && !GS->Rules.bCreative ? .5f : 1.f;
	BirthAcc += FMath::Max(6, C[0] + C[1] / 3) * Rate * H;
	int32 Guard = 40;
	while (BirthAcc >= 1.f && Trolls.Num() < Cap * 1.3f && Trolls.Num() > 0 && Guard-- > 0)
	{
		const int32 I = FMath::RandRange(0, Trolls.Num() - 1);
		if (Trolls[I].Phase != ETCPhase::Docile || Trolls[I].Hp <= 0.f)
		{
			if (C[0] == 0)
			{
				// nothing left to split: one seeps out of the ground somewhere far away
				const float A = FMath::FRand() * 2 * PI;
				Spawn(Terrain->Ground(FMath::Cos(A) * 250000, FMath::Sin(A) * 250000), ETCPhase::Docile);
				BirthAcc -= 1.f;
			}
			continue;
		}
		BirthAcc -= 1.f;
		const FTCTroll Parent = Trolls[I];
		const FVector2D O = FVector2D(FMath::VRand()).GetSafeNormal() * 130.0;
		FVector Q = Terrain->Ground(Parent.P.X + O.X, Parent.P.Y + O.Y);
		if (Parent.bOffTerrain)
		{
			Q.Z = Parent.P.Z;
		}
		Spawn(Q, ETCPhase::Docile, Parent.Group);
		if (Parent.bNear)
		{
			MulticastFx(4, Q, 1.f);
		}
	}

	// ---- packs tear reformed ones apart somewhere out there: Tangled ones appear without anybody's help
	const int32 Giants = GS->Day() < 4 ? 0 : FMath::Min(26, int32((GS->Day() - 3) * (.45f + .3f * GS->Rules.Difficulty)));
	if (C[3] < Giants && C[1] > 6 && C[2] > 6 && FMath::FRand() < H * .4f)
	{
		for (int32 k = 0; k < 40; ++k)
		{
			FTCTroll& T = Trolls[FMath::RandRange(0, Trolls.Num() - 1)];
			if (T.Phase != ETCPhase::Reformed || T.bNear || T.Hp <= 0.f || T.State == ETCTrollState::Reforming) continue;
			SetPhase(T, ETCPhase::Tangled);
			T.State = ETCTrollState::Wander;
			break;
		}
	}

	// ---- some docile ones turn on their own
	const float Turn = C[0] * .0035f * H * (GS->IsNight() ? 3.f : .7f) * (.6f + .4f * GS->Rules.Difficulty) * FMath::Min(4.f, 1.f + GS->Day() * .12f);
	const int32 NT = int32(Turn) + (FMath::FRand() < FMath::Frac(Turn) ? 1 : 0);
	for (int32 k = 0; k < NT && Trolls.Num(); ++k)
	{
		FTCTroll& T = Trolls[FMath::RandRange(0, Trolls.Num() - 1)];
		bool bCalm = T.Phase != ETCPhase::Docile;
		for (const FField& F : Fields)
		{
			bCalm |= F.S < 0 && FVector::DistSquared(F.P, FVector(T.P)) < F.R * F.R;
		}
		if (!bCalm)
		{
			SetPhase(T, ETCPhase::Hostile);
			if (T.bNear)
			{
				MulticastFx(4, FVector(T.P), 1.f);
			}
		}
	}
	PlanMigrations(Dt);
	PlanRaids(Dt);

	// ---- threat meter around the HQ
	const int32 Close = CountNear(FVector::ZeroVector, 14000.f, true);
	GS->Threat = FMath::Lerp(GS->Threat, FMath::Clamp(Close / 24.f, 0.f, 1.f), .25f);
	IntelTimer -= Dt;
	if (IntelTimer <= 0.f)
	{
		IntelTimer = 2.f;
		UpdateIntel();
	}
}

void ATCTrollgeManager::UpdateIntel()
{
	ATCGameState* GS = ATCGameState::Get(this);
	GS->Observe();
	const bool bAll = GS->HasTech(TEXT("bio_migration"));
	auto Seen = [&](double X, double Y)
	{
		for (const FVector& C : GS->Intel)
		{
			if (FMath::Square(C.X - X) + FMath::Square(C.Y - Y) < C.Z * C.Z)
			{
				return true;
			}
		}
		return false;
	};
	TArray<uint8> H;
	H.Init(0, 64 * 64);
	for (const FTCTroll& T : Trolls)
	{
		if (Seen(T.P.X, T.P.Y))
		{
			const int32 X = FMath::Clamp(int32((T.P.X + TC::WorldHalf) / (TC::WorldHalf * 2) * 64), 0, 63);
			const int32 Y = FMath::Clamp(int32((T.P.Y + TC::WorldHalf) / (TC::WorldHalf * 2) * 64), 0, 63);
			uint8& V = H[Y * 64 + X];
			V = uint8(FMath::Min(255, V + (IsHostile(T.Phase) ? 26 : 12)));
		}
	}
	Heat = MoveTemp(H);
	Blips.Reset();
	for (const FTCGroup& G : Groups)
	{
		if (G.Count > 0 && (bAll || Seen(G.Pos.X, G.Pos.Y)))
		{
			FTCHerdBlip& B = Blips.AddDefaulted_GetRef();
			B.Pos = FVector2f(G.Pos);
			B.Goal = FVector2f(G.Goal);
			B.Count = uint16(G.Count);
			B.Kind = uint8(G.Kind);
			B.bHostile = G.Kind != ETCGroupKind::Migration;
		}
	}
}

// ------------------------------------------------------------------ queries
void ATCTrollgeManager::InRadius(const FVector& P, float Radius, TArray<int32>& Out) const
{
	const float R2 = Radius * Radius;
	if (Radius > 20000.f)
	{
		for (int32 i = 0; i < Trolls.Num(); ++i)
		{
			if (Trolls[i].Hp > 0.f && FMath::Square(Trolls[i].P.X - P.X) + FMath::Square(Trolls[i].P.Y - P.Y) < R2)
			{
				Out.Add(i);
			}
		}
		return;
	}
	const int32 X0 = Cell(P.X - Radius), X1 = Cell(P.X + Radius), Y0 = Cell(P.Y - Radius), Y1 = Cell(P.Y + Radius);
	for (int32 Y = Y0; Y <= Y1; ++Y)
	{
		for (int32 X = X0; X <= X1; ++X)
		{
			for (int32 I = Head[HashOf(X, Y)]; I != INDEX_NONE; I = Next.IsValidIndex(I) ? Next[I] : INDEX_NONE)
			{
				if (Trolls.IsValidIndex(I) && Trolls[I].Hp > 0.f && Cell(Trolls[I].P.X) == X && Cell(Trolls[I].P.Y) == Y && FMath::Square(Trolls[I].P.X - P.X) + FMath::Square(Trolls[I].P.Y - P.Y) < R2)
				{
					Out.Add(I);
				}
			}
		}
	}
}

int32 ATCTrollgeManager::CountNear(const FVector& P, float Radius, bool bHostileOnly) const
{
	int32 N = 0;
	const float R2 = Radius * Radius;
	for (const FTCTroll& T : Trolls)
	{
		if ((!bHostileOnly || IsHostile(T.Phase)) && T.Hp > 0.f && FMath::Square(T.P.X - P.X) + FMath::Square(T.P.Y - P.Y) < R2)
		{
			++N;
		}
	}
	return N;
}

int32 ATCTrollgeManager::Nearest(const FVector& P, float Range, bool bHostileOnly, bool bSkipReforming) const
{
	TArray<int32> L;
	InRadius(P, Range, L);
	int32 Best = INDEX_NONE;
	double BD = double(Range) * Range;
	for (int32 I : L)
	{
		const FTCTroll& T = Trolls[I];
		if ((bHostileOnly && !IsHostile(T.Phase)) || (bSkipReforming && (T.State == ETCTrollState::Reforming || T.State == ETCTrollState::Mutating)))
		{
			continue;
		}
		const double D = FVector::DistSquared(FVector(T.P), P);
		if (D < BD)
		{
			BD = D;
			Best = I;
		}
	}
	return Best;
}

FVector ATCTrollgeManager::AimPoint(int32 I) const
{
	if (!Trolls.IsValidIndex(I))
	{
		return FVector::ZeroVector;
	}
	const FTCTroll& T = Trolls[I];
	return FVector(T.P) + FVector(0, 0, T.Phase == ETCPhase::Tangled ? 300.f : 120.f);
}

bool ATCTrollgeManager::ClearLine(const FVector& A, const FVector& B, const AActor* Me, const AActor* Also, bool bWallsOnly) const
{
	FCollisionQueryParams Q(SCENE_QUERY_STAT(TrollClear), false, Me);
	if (Also) Q.AddIgnoredActor(Also);
	// window panes let the shots of Directors through, only the channel of the Trollge knows them; furniture is the other way round
	return !GetWorld()->LineTraceTestByChannel(A, B, TrollChannel, Q) && (bWallsOnly || !GetWorld()->LineTraceTestByChannel(A, B, TC::Shot, Q));
}

bool ATCTrollgeManager::ClearShot(const FVector& A, int32 I, FVector& Out, const AActor* Me, const AActor* Also) const
{
	if (!Trolls.IsValidIndex(I)) return false;
	Out = AimPoint(I);
	if (ClearLine(A, Out, Me, Also)) return true;
	if (Trolls[I].Phase != ETCPhase::Tangled) return false;
	// the big ones often stand behind something that hides only half of them
	const FVector3f P = Trolls[I].P;
	Out = FVector(P.X, P.Y, FMath::Clamp(A.Z, P.Z + 110.0, P.Z + 560.0));
	return ClearLine(A, Out, Me, Also);
}

uint32 ATCTrollgeManager::PickFoe(const FVector& Eye, float Range, uint32 Was, int32& From, int32 Looks, TFunctionRef<double(int32)> Score, TFunctionRef<bool(int32)> Clear) const
{
	TArray<int32> L;
	InRadius(Eye, Range, L);
	TArray<TPair<double, int32>> Q;
	for (int32 I : L)
	{
		const FTCTroll& T = Trolls[I];
		if (!IsHostile(T.Phase) || T.Hp <= 0.f || T.State == ETCTrollState::Reforming || T.State == ETCTrollState::Mutating) continue;
		const double S = Score(I);
		if (S >= 0.0) Q.Add({S, I});
	}
	Q.Sort([](const TPair<double, int32>& X, const TPair<double, int32>& Y) { return X.Key < Y.Key; });
	uint32 Best = 0;
	double Least = 1e30;
	// whoever is in the sights already stays there unless somebody else is a good deal closer
	const int32 Old = Was ? IndexOf(Was) : INDEX_NONE;
	if (const TPair<double, int32>* O = Old == INDEX_NONE ? nullptr : Q.FindByPredicate([Old](const TPair<double, int32>& X) { return X.Value == Old; })) if (Clear(Old)) { Best = Was; Least = O->Key * .7; }
	int32 Done = 0;
	for (int32 n = 0; n < Q.Num() && Q[n].Key < Least; ++n)
	{
		// the two closest ones at every look, the others in turns
		if (Q[n].Value == Old || (n >= 2 && n < 2 + From)) continue;
		if (Done++ == Looks) { From += FMath::Max(1, Looks - 2); return Best; }
		if (Clear(Q[n].Value)) { Best = Trolls[Q[n].Value].Id; break; }
	}
	From = 0;
	return Best;
}

bool ATCTrollgeManager::RayCast(const FVector& A, const FVector& B, float Fat, FTCTrollHit& Out, const TSet<int32>* Skip) const
{
	const FVector D = B - A;
	const double L = D.Size();
	if (L < 1.0)
	{
		return false;
	}
	const FVector U = D / L;
	double Best = L;
	Out.Index = INDEX_NONE;
	auto Sphere = [&](const FVector& C, double R, int32 I, bool bHead)
	{
		const FVector M = C - A;
		const double T = FVector::DotProduct(M, U);
		if (T < 0 || T > Best + R)
		{
			return;
		}
		const double P2 = M.SizeSquared() - T * T;
		if (P2 < R * R)
		{
			const double H = FMath::Max(0.0, T - FMath::Sqrt(R * R - P2));
			if (H < Best || (Out.Index == I && bHead))
			{
				Best = FMath::Min(Best, H);
				Out.Index = I;
				Out.bHead = bHead;
			}
		}
	};
	auto Capsule = [&](const FVector& C0, double H, double R, int32 I)
	{
		FVector P1, P2;
		FMath::SegmentDistToSegmentSafe(A, B, C0 + FVector(0, 0, R), C0 + FVector(0, 0, H - R), P1, P2);
		const double Dq = FVector::DistSquared(P1, P2);
		if (Dq < R * R)
		{
			const double T = FMath::Max(0.0, FVector::DotProduct(P1 - A, U) - FMath::Sqrt(R * R - Dq));
			if (T < Best)
			{
				Best = T;
				Out.Index = I;
				Out.bHead = false;
			}
		}
	};
	auto Test = [&](int32 I)
	{
		const FTCTroll& T = Trolls[I];
		if (T.Hp <= 0.f || T.State == ETCTrollState::Reforming || T.State == ETCTrollState::Mutating || (Skip && Skip->Contains(I)))
		{
			return;
		}
		const FVector P(T.P);
		const FVector F = FRotator(0, T.Yaw, 0).Vector();
		switch (T.Phase)
		{
		case ETCPhase::Docile:
			Capsule(P, 165, 17 + Fat, I);
			Sphere(P + FVector(0, 0, 169), 41 + Fat, I, true);
			break;
		case ETCPhase::Hostile:
			Capsule(P + F * 14, 160, 26 + Fat, I);
			Sphere(P + F * 55 + FVector(0, 0, 169), 41 + Fat, I, true);
			break;
		case ETCPhase::Reformed:
			Capsule(P + F * 14, 150, 26 + Fat, I);
			Sphere(P + F * 68 + FVector(0, 0, 130), 43 + Fat, I, true);
			break;
		default:
			Capsule(P, 430, 150 + Fat, I);
			Sphere(P + F * 10 + FVector(0, 0, 545), 95 + Fat, I, true);
			Sphere(P + F * 42 + FVector::CrossProduct(FVector::UpVector, F) * 165 + FVector(0, 0, 432), 82 + Fat, I, true);
			Sphere(P + F * 42 - FVector::CrossProduct(FVector::UpVector, F) * 165 + FVector(0, 0, 432), 82 + Fat, I, true);
			break;
		}
	};
	// walk the hash grid along the ray, one neighbour ring wide for the big ones
	TSet<uint64> Done;
	const int32 Steps = FMath::Max(1, FMath::CeilToInt32(FVector2D(D).Size() / (HashCell * .5)));
	for (int32 s = 0; s <= Steps; ++s)
	{
		const double T = double(s) / Steps;
		if (T * L > Best + 1500.0)
		{
			break;
		}
		const int32 CX = Cell(A.X + D.X * T), CY = Cell(A.Y + D.Y * T);
		for (int32 oy = -1; oy <= 1; ++oy)
		{
			for (int32 ox = -1; ox <= 1; ++ox)
			{
				const int32 X = CX + ox, Y = CY + oy;
				// shifted into the positive range: with negative rows MSVC sign-extends the lower half and different cells look the same
				const uint64 K = (uint64(uint32(X + 65536)) << 32) | uint64(uint32(Y + 65536));
				bool bWas = false;
				Done.Add(K, &bWas);
				if (bWas)
				{
					continue;
				}
				for (int32 I = Head[HashOf(X, Y)]; I != INDEX_NONE; I = Next.IsValidIndex(I) ? Next[I] : INDEX_NONE)
				{
					if (Trolls.IsValidIndex(I) && Cell(Trolls[I].P.X) == X && Cell(Trolls[I].P.Y) == Y)
					{
						Test(I);
					}
				}
			}
		}
	}
	if (Out.Index == INDEX_NONE)
	{
		return false;
	}
	Out.Distance = float(Best);
	Out.Point = A + U * Best;
	return true;
}

// ------------------------------------------------------------------ rendering
void ATCTrollgeManager::Render(float Dt)
{
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC)
	{
		return;
	}
	FVector Cam;
	FRotator CR;
	PC->GetPlayerViewPoint(Cam, CR);
	TArray<FTransform> X[8], Prev[8];
	TArray<float> D[8];
	const ATCGameState* RenderState = ATCGameState::Get(this);
	if (!RenderState) return;
	for (FTCTroll& T : Trolls)
	{
		if (T.Hp <= 0.f && T.State != ETCTrollState::Reforming && T.State != ETCTrollState::Mutating)
		{
			continue;
		}
		const FVector P(T.P);
		const double D2 = FVector::DistSquared(P, Cam);
		if (D2 > FMath::Square(260000.0))
		{
			continue;
		}
		const int32 K = int32(T.Phase) + (D2 < FMath::Square(9000.0) || (T.Phase == ETCPhase::Tangled && D2 < FMath::Square(20000.0)) ? 0 : 4);
		const float S = .94f + (T.Seed % 32) / 32.f * .12f;
		FVector Sc(S);
		if (T.State == ETCTrollState::Reforming)
		{
			// rises out of its own puddle
			const float A = FMath::Clamp(1.f - T.Timer / 5.5f, 0.f, 1.f);
			const float E = FMath::SmoothStep(.35f, 1.f, A);
			Sc = FVector(S * FMath::Lerp(1.5f, 1.f, E), S * FMath::Lerp(1.5f, 1.f, E), S * FMath::Max(.02f, E));
		}
		else if (T.State == ETCTrollState::Mutating)
		{
			const float A = FMath::Clamp(1.f - T.Timer / 3.6f, 0.f, 1.f);
			const float E = FMath::Lerp(.22f, 1.f, A * A) * (1.f + .06f * FMath::Sin(A * 60.f) * (1.f - A));
			Sc = FVector(S * E);
		}
		if (T.Phase == ETCPhase::Tangled)
		{
			float Want = 1.f;
			if (D2 < FMath::Square(20000.0)) for (const ATCOffice* O : RenderState->Offices) if (O && O->IsInside(P, 40.f)) { Want = .73f; break; }
			T.Squeeze = FMath::FInterpTo(T.Squeeze, Want, Dt, 5.f);
			Sc *= FVector(1.f + (1.f - T.Squeeze) * .35f, 1.f + (1.f - T.Squeeze) * .35f, T.Squeeze);
		}
		if (FVector3f::DistSquared(T.PrevP, T.P) > FMath::Square(900.f))
		{
			T.PrevP = T.P;
			T.PrevYaw = T.Yaw;
		}
		if (T.bHang)
		{
			// tilted about the knot, not about the feet
			const FQuat Q(T.TiltQ);
			const FVector H(0, 0, BodyHeight(T.Phase) * .58), Off = H - Q.RotateVector(H);
			X[K].Add(FTransform(Q * FQuat(FRotator(0, T.Yaw, 0)), P + Off, Sc));
			Prev[K].Add(FTransform(Q * FQuat(FRotator(0, T.PrevYaw, 0)), FVector(T.PrevP) + Off, Sc));
		}
		else
		{
			X[K].Add(FTransform(FRotator(0, T.Yaw, 0), P, Sc));
			Prev[K].Add(FTransform(FRotator(0, T.PrevYaw, 0), FVector(T.PrevP), Sc));
		}
		T.PrevP = T.P;
		T.PrevYaw = T.Yaw;
		D[K].Append({T.Flash, T.Burn > 0.f ? 1.f : 0.f, IsHostile(T.Phase) ? 1.f : .5f, FMath::Clamp(T.Freeze, 0.f, 1.f)});
	}
	for (int32 k = 0; k < 8; ++k)
	{
		UInstancedStaticMeshComponent* C = Meshes[k];
		const int32 Live = X[k].Num();
		if (Live == 0 && C->GetInstanceCount() == 0)
		{
			continue;
		}
		if (Live > C->GetInstanceCount())
		{
			TArray<FTransform> More;
			More.Init(FTransform(FQuat::Identity, FVector(0, 0, -500000), FVector(.001)), FMath::Max(64, Live - C->GetInstanceCount()));
			C->AddInstances(More, false, true, false);
		}
		const int32 N = C->GetInstanceCount();
		while (X[k].Num() < N)
		{
			X[k].Add(FTransform(FQuat::Identity, FVector(0, 0, -500000), FVector(.001)));
			Prev[k].Add(X[k].Last());
		}
		if (Live)
		{
			C->SetCustomData(0, Live - 1, D[k], false);
		}
		C->BatchUpdateInstancesTransforms(0, X[k], Prev[k], true, true, false);
	}
}

void ATCTrollgeManager::UpdateSounds(float Dt)
{
	VoiceTimer -= Dt;
	if (VoiceTimer > 0.f)
	{
		return;
	}
	VoiceTimer = .3f;
	UTCFx* Fx = UTCFx::Get(this);
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!Fx || !PC)
	{
		return;
	}
	if (Voices.Num() == 0)
	{
		static const TCHAR* N[] = {TEXT("TrollDocile"), TEXT("TrollHostile"), TEXT("TrollReformed"), TEXT("TrollTangled")};
		static const float R[] = {2200.f, 5200.f, 2400.f, 12000.f};
		for (int32 i = 0; i < 4; ++i)
		{
			UAudioComponent* A = Fx->Loop(N[i], RootComponent, 0.f, R[i]);
			if (A)
			{
				A->SetUsingAbsoluteLocation(true);
			}
			Voices.Add(A);
		}
	}
	FVector Cam;
	FRotator Q;
	PC->GetPlayerViewPoint(Cam, Q);
	int32 Best[4] = {INDEX_NONE, INDEX_NONE, INDEX_NONE, INDEX_NONE};
	double BD[4] = {1e18, 1e18, 1e18, 1e18};
	for (int32 i = 0; i < Trolls.Num(); ++i)
	{
		const int32 K = int32(Trolls[i].Phase);
		const double D = FVector::DistSquared(FVector(Trolls[i].P), Cam);
		if (D < BD[K])
		{
			BD[K] = D;
			Best[K] = i;
		}
	}
	for (int32 k = 0; k < 4; ++k)
	{
		if (Voices[k])
		{
			const bool bOn = Best[k] != INDEX_NONE;
			if (bOn)
			{
				Voices[k]->SetWorldLocation(FVector(Trolls[Best[k]].P) + FVector(0, 0, 150));
			}
			Voices[k]->SetVolumeMultiplier(bOn ? Fx->MasterVolume * .8f : 0.f);
		}
	}
}

// ------------------------------------------------------------------ networking
void ATCTrollgeManager::SendPackets(float Dt)
{
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		ATCPlayerController* PC = Cast<ATCPlayerController>(It->Get());
		if (!PC || PC->IsLocalController())
		{
			continue;
		}
		FVector2f& Tm = SendTimers.FindOrAdd(PC);
		Tm.X -= Dt;
		Tm.Y -= Dt;
		const bool bNearNow = Tm.X <= 0.f, bFarNow = Tm.Y <= 0.f;
		if (!bNearNow && !bFarNow)
		{
			continue;
		}
		if (bNearNow) Tm.X = .09f;
		if (bFarNow) Tm.Y = 1.8f;
		FVector Cam;
		FRotator Q;
		PC->GetPlayerViewPoint(Cam, Q);
		TArray<uint8> Buf;
		Buf.Reserve(1024);
		auto Flush = [&]()
		{
			if (Buf.Num())
			{
				PC->ClientTrolls(Buf);
				Buf.Reset();
			}
		};
		for (const FTCTroll& T : Trolls)
		{
			const double D2 = FMath::Square(T.P.X - Cam.X) + FMath::Square(T.P.Y - Cam.Y);
			const bool bN = D2 < FMath::Square(18000.0);
			if (bN ? !bNearNow : !(bFarNow && D2 < FMath::Square(220000.0)))
			{
				continue;
			}
			const uint32 Id = T.Id;
			const uint16 PX = uint16(FMath::Clamp((T.P.X + TC::WorldHalf) / (TC::WorldHalf * 2) * 65535.f, 0.f, 65535.f));
			const uint16 PY = uint16(FMath::Clamp((T.P.Y + TC::WorldHalf) / (TC::WorldHalf * 2) * 65535.f, 0.f, 65535.f));
			const int16 PZ = int16(FMath::Clamp(T.P.Z / 2.f, -32000.f, 32000.f));
			const uint8 F1 = uint8(T.Phase) | (T.bOffTerrain || T.State == ETCTrollState::Leap ? 4 : 0) | (bN ? 8 : 0) | (T.Burn > 0 ? 16 : 0) | (T.State == ETCTrollState::Reforming ? 32 : 0) | (T.State == ETCTrollState::Mutating ? 64 : 0) | (T.Flash > .5f ? 128 : 0);
			const uint8 Yaw = uint8(FMath::RoundToInt(FRotator::ClampAxis(T.Yaw) / 360.f * 255.f));
			const uint8 Hp = uint8(FMath::Clamp(T.Hp / FMath::Max(1.f, T.MaxHp) * 255.f, 1.f, 255.f));
			const uint8 Fz = uint8(FMath::Clamp(T.Freeze, 0.f, 1.f) * 255.f);
			const uint8 Tmr = uint8(FMath::Clamp(T.Timer * 20.f, 0.f, 255.f));
			Buf.Append({uint8(Id), uint8(Id >> 8), uint8(Id >> 16), F1, uint8(PX), uint8(PX >> 8), uint8(PY), uint8(PY >> 8), uint8(uint16(PZ)), uint8(uint16(PZ) >> 8), Yaw, Hp, Fz, Tmr, T.Seed});
			if (Buf.Num() > 900)
			{
				Flush();
			}
		}
		Flush();
	}
}

void ATCTrollgeManager::ReceivePacket(const TArray<uint8>& B)
{
	if (HasAuthority())
	{
		return;
	}
	for (int32 o = 0; o + 15 <= B.Num(); o += 15)
	{
		const uint8* D = B.GetData() + o;
		const uint32 Id = D[0] | (uint32(D[1]) << 8) | (uint32(D[2]) << 16);
		const float X = (D[4] | (D[5] << 8)) / 65535.f * TC::WorldHalf * 2 - TC::WorldHalf;
		const float Y = (D[6] | (D[7] << 8)) / 65535.f * TC::WorldHalf * 2 - TC::WorldHalf;
		const float Z = int16(uint16(D[8] | (D[9] << 8))) * 2.f;
		int32 I = IndexOf(Id);
		const bool bNew = I == INDEX_NONE;
		if (bNew)
		{
			FTCTroll N;
			N.Id = Id;
			N.P = FVector3f(X, Y, Z);
			N.Yaw = D[10] / 255.f * 360.f;
			N.Seed = D[14];
			I = Trolls.Add(N);
			IdMap.Add(Id, I);
		}
		FTCTroll& T = Trolls[I];
		T.Seen = 0.f;
		T.NetP = FVector3f(X, Y, Z);
		T.NetYaw = D[10] / 255.f * 360.f;
		T.Phase = ETCPhase(D[3] & 3);
		T.bOffTerrain = (D[3] & 4) != 0;
		T.bNear = (D[3] & 8) != 0;
		T.Burn = (D[3] & 16) ? 1.f : 0.f;
		T.State = (D[3] & 32) ? ETCTrollState::Reforming : (D[3] & 64) ? ETCTrollState::Mutating : ETCTrollState::Wander;
		if (D[3] & 128)
		{
			T.Flash = 1.f;
		}
		T.MaxHp = BaseHp(T.Phase);
		T.Hp = T.MaxHp * D[11] / 255.f;
		T.Freeze = D[12] / 255.f;
		T.Timer = D[13] / 20.f;
	}
}

void ATCTrollgeManager::MulticastFx_Implementation(uint8 Kind, FVector_NetQuantize L, float Scale)
{
	UTCFx* Fx = UTCFx::Get(this);
	if (!Fx)
	{
		return;
	}
	const FVector P(L);
	switch (Kind)
	{
	case 0:
		Fx->InkBurst(P, Scale);
		Fx->PlayAt(TEXT("TrollDie"), P, .9f, FMath::FRandRange(.85f, 1.15f), 7000);
		break;
	case 1:
		Fx->InkBurst(P + FVector(0, 0, 250), 4.f);
		Fx->Ring(P + FVector(0, 0, 30), 2200, .8f, FLinearColor(.6f, .7f, 1.f) * 2.f);
		Fx->PlayAt(TEXT("TrollRoar"), P, 1.f, 1.f, 40000);
		break;
	case 2:
		Fx->Dust(P, 1.4f * Scale);
		Fx->PlayAt(TEXT("Slam"), P, .9f, FMath::FRandRange(.8f, 1.f), 14000);
		break;
	case 3:
		Fx->Ink(P, FVector::UpVector, Scale);
		Fx->PlayAt(TEXT("Thud"), P, .8f, FMath::FRandRange(.8f, 1.1f), 5000);
		break;
	case 4:
		Fx->InkBurst(P + FVector(0, 0, 90), .6f);
		Fx->PlayAt(TEXT("TrollTurn"), P, .8f, FMath::FRandRange(.9f, 1.1f), 6000);
		break;
	case 5:
		Fx->InkBurst(P + FVector(0, 0, 260), 4.5f);
		Fx->PlayAt(TEXT("TrollRoar"), P, 1.f, .7f, 30000);
		break;
	case 6:
		Fx->Dust(P, 1.6f);
		Fx->PlayAt(TEXT("Slam"), P, 1.f, FMath::FRandRange(.9f, 1.1f), 9000);
		break;
	case 8:
		Fx->Dust(P, 2.f * Scale);
		Fx->Impact(P, FVector::UpVector, ETCImpact::Concrete, 3.f);
		Fx->PlayAt(TEXT("Glass"), P, 1.f, FMath::FRandRange(.9f, 1.1f), 9000);
		break;
	default:
		Fx->PlayAt(TEXT("TrollHit"), P, .8f, FMath::FRandRange(.85f, 1.2f), 3500);
		break;
	}
}
