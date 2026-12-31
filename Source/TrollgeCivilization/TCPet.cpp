#include "TCPet.h"
#include "TrollgeCivilization.h"
#include "TCCatalog.h"
#include "TCCharacter.h"
#include "TCDuty.h"
#include "TCFx.h"
#include "TCGameState.h"
#include "TCNpc.h"
#include "TCOffice.h"
#include "TCProfile.h"
#include "TCSeat.h"
#include "TCTrollge.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "NavigationSystem.h"
#include "NavigationPath.h"
#include "Net/UnrealNetwork.h"

namespace
{
	const TCHAR* const PetCompass[] = {TEXT("east"), TEXT("south-east"), TEXT("south"), TEXT("south-west"), TEXT("west"), TEXT("north-west"), TEXT("north"), TEXT("north-east")};
	bool PetIs(const TCHAR* A, const TCHAR* B) { return A && FCString::Strcmp(A, B) == 0; }
}

ATCCat::ATCCat()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetNetCullDistanceSquared(FMath::Square(9000.f));
	SetNetUpdateFrequency(20.f);
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void ATCCat::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ATCCat, Pose);
	DOREPLIFETIME(ATCCat, At);
	DOREPLIFETIME(ATCCat, Yaw);
	DOREPLIFETIME(ATCCat, bPurr);
}

void ATCCat::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority()) { At = GetActorLocation(); Yaw = FRotator::CompressAxisToByte(GetActorRotation().Yaw); Ground = GetActorLocation(); }
	ShowP = At;
	if (GetNetMode() == NM_DedicatedServer) return;
	auto Make = [&]
	{
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCanEverAffectNavigation(false);
		C->SetupAttachment(RootComponent);
		C->SetCullDistance(9000.f);
		C->RegisterComponent();
		return C;
	};
	Body = Make();
	Face = Make();
}

FString ATCCat::Prompt() const { return Pose == 2 ? TEXT("Pet the cat, very quietly") : TEXT("Pet Problem, the office cat"); }

FString ATCCat::State() const
{
	static const TCHAR* const D[] = {TEXT("waits"), TEXT("walks"), TEXT("jumps"), TEXT("is there")};
	static const TCHAR* const P[] = {TEXT("on her feet"), TEXT("sitting"), TEXT("asleep"), TEXT("hissing")};
	return FString::Printf(TEXT("%s, %s, at %s"), D[Doing & 3], P[Pose & 3], *GetActorLocation().ToCompactString());
}

void ATCCat::Pet(ATCCharacter* By)
{
	if (!By) return;
	if (Pose == 3) { By->ClientNote(TEXT("Not now. She listens to something outside."), 1); return; }
	bPurr = true;
	PurrT = 3.6f;
	MulticastSound(0);
	double& T = Petted.FindOrAdd(By);
	const double Now = GetWorld()->GetTimeSeconds();
	if (T <= 0.0 || Now - T > 12.0)
	{
		T = Now;
		By->Sanity = FMath::Min(100.f, By->Sanity + 5.f);
		TCAwards::Give(By, TEXT("Cat"));
	}
	Wait = FMath::Max(Wait, 6.f);
	ForceNetUpdate();
}

void ATCCat::MulticastSound_Implementation(uint8 Kind)
{
	static const TCHAR* const N[] = {TEXT("CatPurr"), TEXT("CatMeow"), TEXT("CatHiss")};
	if (UTCFx* Fx = UTCFx::Get(this)) Fx->PlayAt(N[FMath::Min<int32>(Kind, 2)], GetActorLocation() + FVector(0, 0, 20), Kind == 0 ? .8f : .75f, TC::Rnd(.94, 1.08), Kind == 0 ? 700.f : 2200.f);
}

// ================================================================== a mind of her own
bool ATCCat::Go(const FVector& To)
{
	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	const ANavigationData* Data = Nav ? Nav->GetDefaultNavDataInstance() : nullptr;
	FNavLocation A, B;
	if (!Data || !Nav->ProjectPointToNavigation(Ground, A, FVector(140, 140, 160), Data) || !Nav->ProjectPointToNavigation(To, B, FVector(110, 110, 160), Data)) return false;
	const FPathFindingQuery Q(this, *Data, A.Location, B.Location);
	const FPathFindingResult R = Nav->FindPathSync(Q);
	if (!R.IsSuccessful() || R.IsPartial() || !R.Path.IsValid() || R.Path->GetPathPoints().Num() < 1) return false;
	Path.Reset();
	for (const FNavPathPoint& P : R.Path->GetPathPoints()) Path.Add(P.Location);
	PathI = FMath::Min(1, Path.Num() - 1);
	Stuck = 0.f;
	return true;
}

bool ATCCat::Send(int32 What, float Bearing)
{
	const ATCGameState* GS = ATCGameState::Get(this);
	const ATCOffice* HQ = GS ? GS->HQ() : nullptr;
	if (!HQ || !HQ->IsReady()) return false;
	const UWorld* W = GetWorld();
	FAim X;
	X.b = true;
	auto Pieces = [&](std::initializer_list<const TCHAR*> M, TArray<FTransform>& Out)
	{
		for (const FTCPiece& P : HQ->Plan.Pieces) if (P.Key) for (const TCHAR* N : M) if (PetIs(P.Mesh, N)) { Out.Add(FTransform(P.T.GetRotation(), HQ->ToWorld(P.T.GetLocation()))); break; }
	};
	// not all the way through the building every time
	auto Pick = [&](const TArray<FTransform>& L) -> const FTransform* { const FTransform* Best = nullptr; double D = 1e18; for (int32 k = 0; k < 4 && L.Num(); ++k) { const FTransform& T = L[FMath::RandRange(0, L.Num() - 1)]; const double Q = FVector::DistSquared(T.GetLocation(), GetActorLocation()) + (FMath::Abs(T.GetLocation().Z - GetActorLocation().Z) > 200 ? 9e6 : 0.0); if (Q < D) { D = Q; Best = &T; } } return Best; };
	TArray<FTransform> L;
	switch (What)
	{
	case 0:
	{
		Pieces({TEXT("Objects/SM_Obj_Computer")}, L);
		const FTransform* T = Pick(L);
		if (!T) return false;
		X.Perch = T->TransformPosition(FVector(17, FMath::RandBool() ? 3 : -3, 79.2));
		X.Floor = T->TransformPosition(FVector(112, FMath::RandBool() ? 46 : -46, 0));
		X.Yaw = T->Rotator().Yaw + (FMath::RandBool() ? 90.f : -90.f);
		X.Pose = 2;
		X.Stay = TC::Rnd(70, 190);
		X.bJump = true;
		break;
	}
	case 1:
	{
		TArray<FTCSeat> S;
		TCSeats::Near(this, GetActorLocation(), 3000.0, S);
		for (int32 k = 0; k < 12 && S.Num(); ++k)
		{
			const FTCSeat& Q = S[FMath::RandRange(0, S.Num() - 1)];
			if (TCSeats::Taken(W, Q.P, true)) continue;
			const FVector F = FRotator(0, Q.Yaw, 0).Vector();
			X.Perch = Q.P + FVector(0, 0, 47.5) + F * 2.0;
			X.Floor = Q.P + F * 75.0;
			X.Yaw = Q.Yaw + TC::Rnd(-30, 30);
			X.Pose = FMath::FRand() < .65f ? 2 : 1;
			X.Stay = X.Pose == 2 ? TC::Rnd(60, 170) : TC::Rnd(20, 45);
			X.bJump = true;
			break;
		}
		if (!X.bJump) return false;
		break;
	}
	case 2:
	{
		TArray<ATCCharacter*> D;
		for (TActorIterator<ATCCharacter> It(W); It; ++It) if (!It->bDown && !It->Vehicle && !It->bFly && HQ->IsInside(It->GetActorLocation())) D.Add(*It);
		if (D.Num() == 0) return false;
		ATCCharacter* C = D[FMath::RandRange(0, D.Num() - 1)];
		X.Floor = C->GetActorLocation() - FVector(0, 0, 88) + (GetActorLocation() - C->GetActorLocation()).GetSafeNormal2D() * 95.0;
		X.Watch = C;
		X.Stay = TC::Rnd(18, 40);
		break;
	}
	case 3: case 5:
	{
		TArray<ATCNpc*> N;
		for (const auto& A : HQ->Actors) if (ATCNpc* Q = A.Value.Get(); Q && !Q->bDead && !Q->Vehicle && !Q->bFallen && Q->Look.bTroll == (What == 5) && HQ->IsInside(Q->GetActorLocation())) N.Add(Q);
		if (N.Num() == 0) return false;
		ATCNpc* Q = N[FMath::RandRange(0, N.Num() - 1)];
		X.Floor = Q->GetActorLocation() + (GetActorLocation() - Q->GetActorLocation()).GetSafeNormal2D() * (What == 5 ? 170.0 : 100.0);
		X.Watch = Q;
		// the only one in the building who has noticed
		X.Pose = What == 5 ? 3 : 1;
		X.Stay = What == 5 ? 5.f : TC::Rnd(12, 30);
		break;
	}
	case 4:
	{
		Pieces({TEXT("Furniture/SM_Fur_Rug")}, L);
		const FTransform* T = Pick(L);
		if (!T) return false;
		X.Floor = T->TransformPosition(FVector(TC::Rnd(-40, 40), TC::Rnd(-60, 60), 0));
		X.Yaw = TC::Rnd(-180, 180);
		X.Pose = FMath::FRand() < .5f ? 2 : 1;
		X.Stay = TC::Rnd(40, 110);
		break;
	}
	case 6:
	{
		// as close to them as the building allows
		const FVector D = FRotator(0, Bearing, 0).Vector();
		double Best = -1e18;
		for (const FTCSpotDef& S : HQ->Spots)
		{
			if (S.Floor != 0) continue;
			const FVector P = HQ->ToWorld(S.Entry);
			const double Q = ((P - HQ->GetActorLocation()) | D) + FMath::FRand() * 60.0;
			if (Q > Best) { Best = Q; X.Floor = P; }
		}
		if (Best < -1e17) return false;
		X.Yaw = Bearing;
		X.Pose = 3;
		X.Stay = 26.f;
		X.bRun = true;
		bWarned = false;
		From = PetCompass[(FMath::RoundToInt32(FRotator::ClampAxis(Bearing) / 45.f)) % 8];
		break;
	}
	default: return false;
	}
	if (!Go(X.Floor)) return false;
	if (!X.bJump) X.Perch = Path.Last();
	Aim = X;
	if (bUp) Down();
	else { Doing = 1; Pose = 0; }
	return true;
}

/** From the desk back to the floor. */
void ATCCat::Down()
{
	Doing = 2;
	HopT = 0.f;
	HopA = GetActorLocation();
	HopB = Ground;
	bUp = false;
	Pose = 0;
}

void ATCCat::Think(float Dt)
{
	const ATCGameState* GS = ATCGameState::Get(this);
	const ATCOffice* HQ = GS ? GS->HQ() : nullptr;
	if (!HQ || !HQ->IsReady()) return;
	Slow -= Dt;
	if (Slow <= 0.f)
	{
		Slow = 1.f;
		// they have not even set off yet, and she knows
		if (GS->Trolls) for (const FTCGroup& G : GS->Trolls->Groups)
		{
			if (G.Kind != ETCGroupKind::Raid || G.Office != 0 || Known.Contains(G.Id)) continue;
			Known.Add(G.Id);
			const FVector2D D = G.Pos - FVector2D(HQ->GetActorLocation());
			if (D.Size() < 9000.0) continue;
			const float B = FMath::RadiansToDegrees(FMath::Atan2(D.Y, D.X));
			for (int32 k = 0; k < 5; ++k) if (Send(6, B)) break;
			break;
		}
		// somebody carried her desk away, or the building changed around her
		if (Doing == 3 && !bUp) { FHitResult H; FCollisionQueryParams Q(SCENE_QUERY_STAT(CatFloor), false, this); if (!GetWorld()->LineTraceSingleByChannel(H, GetActorLocation() + FVector(0, 0, 60), GetActorLocation() - FVector(0, 0, 60), ECC_GameTraceChannel2, Q)) Wait = 0.f; }
	}
	if (PurrT > 0.f) { PurrT -= Dt; if (PurrT <= 0.f) bPurr = false; }
	if (Doing == 1 || Doing == 2) return;
	Wait -= Dt;
	if (Doing == 3 && Aim.b)
	{
		if (Pose == 3)
		{
			HissT -= Dt;
			if (HissT <= 0.f) { HissT = TC::Rnd(2.6, 4.2); MulticastSound(2); }
			if (Aim.bRun && !bWarned)
			{
				bWarned = true;
				ATCGameState* G = GetWorld()->GetGameState<ATCGameState>();
				G->Alert(ETCAlert::Warning, FString::Printf(TEXT("The cat hisses to the %s. Something is gathering out there."), *From), GetActorLocation());
				TCAwards::GiveAll(this, TEXT("Hiss"));
			}
		}
		if (const AActor* Q = Aim.Watch.Get())
		{
			const FVector D = Q->GetActorLocation() - GetActorLocation();
			if (D.SizeSquared2D() > FMath::Square(420.0)) Wait = FMath::Min(Wait, 0.f);
			else if (Pose != 2) SetActorRotation(FRotator(0, FMath::FixedTurn(GetActorRotation().Yaw, D.Rotation().Yaw, 90.f * Dt), 0));
		}
	}
	if (Wait > 0.f) return;
	Wait = 2.f;
	const float H = GS->HourOfDay(), R = FMath::FRand();
	const UTCDuty* Du = UTCDuty::Get(this);
	if (Du && Du->Troy == 1 && R < .09f) { if (Send(5)) return; }
	const bool bNight = H < 6.f || H > 21.f;
	if (!(R < (bNight ? .5f : .34f) ? Send(0) : R < .60f ? Send(1) : R < .80f ? Send(2) : R < .90f ? Send(3) : Send(4))) Send(FMath::RandRange(0, 4));
}

void ATCCat::Step(float Dt)
{
	const FVector P = GetActorLocation();
	if (Doing == 2)
	{
		HopT += Dt / FMath::Clamp(float(FVector::Dist(HopA, HopB)) / 290.f, .3f, .7f);
		const float K = FMath::Min(1.f, HopT);
		const FVector D = HopB - HopA;
		SetActorLocation(FMath::Lerp(HopA, HopB, double(K)) + FVector(0, 0, FMath::Sin(K * PI) * (18.0 + FMath::Max(0.0, D.Z) * .22)));
		SetActorRotation(FRotator(0, FMath::FixedTurn(GetActorRotation().Yaw, float(D.Rotation().Yaw), 700.f * Dt), 0));
		if (K < 1.f) return;
		SetActorLocation(HopB);
		if (bUp) { Doing = 3; Pose = Aim.Pose; Wait = Aim.Stay; SetActorRotation(FRotator(0, Aim.Yaw, 0)); }
		else Doing = 1;
		return;
	}
	if (Doing != 1) return;
	if (!Path.IsValidIndex(PathI))
	{
		// she is there, or below it
		Ground = P;
		if (Aim.bJump) { Doing = 2; HopT = 0.f; HopA = P; HopB = Aim.Perch; bUp = true; return; }
		Doing = 3;
		Pose = Aim.Pose;
		Wait = Aim.Stay;
		if (!Aim.Watch.IsValid()) SetActorRotation(FRotator(0, Aim.Yaw, 0));
		else if (Pose == 1 && Cast<ATCCharacter>(Aim.Watch.Get())) MulticastSound(1);
		HissT = 0.f;
		return;
	}
	const FVector T = Path[PathI];
	FVector D(T.X - P.X, T.Y - P.Y, 0);
	const double L = D.Size();
	if (L < 9.0) { ++PathI; return; }
	D /= L;
	const float Speed = Aim.bRun ? 430.f : 92.f;
	FVector N = P + D * FMath::Min(L, double(Speed * Dt));
	FHitResult H;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(CatFloor), false, this);
	if (GetWorld()->LineTraceSingleByChannel(H, N + FVector(0, 0, 70), N - FVector(0, 0, 140), ECC_GameTraceChannel2, Q) && !H.bStartPenetrating) N.Z = FMath::FInterpTo(P.Z, H.ImpactPoint.Z, Dt, 18.f);
	else N.Z = FMath::FInterpTo(P.Z, T.Z, Dt, 6.f);
	SetActorLocationAndRotation(N, FRotator(0, FMath::FixedTurn(GetActorRotation().Yaw, float(FMath::RadiansToDegrees(FMath::Atan2(D.Y, D.X))), 480.f * Dt), 0));
	Stuck += Dt;
	if (Stuck > 70.f) { Doing = 0; Pose = 1; Ground = N; Wait = 5.f; Aim.b = false; }
}

void ATCCat::Tick(float Dt)
{
	Super::Tick(Dt);
	if (HasAuthority())
	{
		Think(Dt);
		Step(Dt);
		NetWait -= Dt;
		if (NetWait <= 0.f) { NetWait = .05f; At = GetActorLocation(); Yaw = FRotator::CompressAxisToByte(GetActorRotation().Yaw); }
	}
	if (GetNetMode() != NM_DedicatedServer) Picture(Dt);
}

void ATCCat::Picture(float Dt)
{
	if (!Body || Dt <= 0.f) return;
	const FVector Was = ShowP;
	if (HasAuthority()) { ShowP = GetActorLocation(); ShowYaw = GetActorRotation().Yaw; }
	else
	{
		const FVector T(At);
		const float K = 1.f - FMath::Exp(-13.f * Dt);
		ShowP = FVector::DistSquared(ShowP, T) > FMath::Square(400.f) ? T : FMath::Lerp(ShowP, T, K);
		ShowYaw += FMath::FindDeltaAngleDegrees(ShowYaw, FRotator::DecompressAxisFromByte(Yaw)) * K;
		SetActorLocationAndRotation(ShowP, FRotator(0, ShowYaw, 0));
	}
	const double Gone = FVector::Dist2D(Was, ShowP);
	Phase += float(Gone / 18.3 * 8.0);
	const bool bAir = FMath::Abs(ShowP.Z - Was.Z) / Dt > 90.0;
	// ---- which picture
	const int32 F = Pose == 0 ? (bAir ? 3 : Gone / Dt < 8.0 ? 0 : int32(Phase) & 7) : 7 + Pose;
	if (F != Frame)
	{
		Frame = F;
		static const TCHAR* const N[] = {TEXT("Sit"), TEXT("Sleep"), TEXT("Hiss")};
		Body->SetStaticMesh(TCCat::Mesh(F < 8 ? FString::Printf(TEXT("Fun/SM_Cat_Walk%d"), F) : FString::Printf(TEXT("Fun/SM_Cat_%s"), N[F - 8])));
	}
	Body->SetRelativeRotation(FRotator(bAir && Pose == 0 ? FMath::Clamp((ShowP.Z - Was.Z) / Dt / 9.0, -26.0, 30.0) : 0.0, 0, 0));
	Body->SetRelativeScale3D(FVector(1, 1, Pose == 2 ? 1.0 + .018 * FMath::Sin(GetWorld()->GetTimeSeconds() * 2.1) : 1.0));
	// ---- the head: looks at whoever is close, and blinks slowly at people she likes
	BlinkT -= Dt;
	if (BlinkT < -.13f) BlinkT = TC::Rnd(1.6, 5.5);
	const int32 Hd = Pose == 3 ? 2 : Pose == 2 || bPurr || BlinkT < 0.f ? 1 : 0;
	if (Hd != Head) { Head = Hd; static const TCHAR* const N[] = {TEXT("Open"), TEXT("Shut"), TEXT("Hiss")}; Face->SetStaticMesh(TCCat::Mesh(FString::Printf(TEXT("Fun/SM_Cat_Head_%s"), N[Hd]))); }
	static const FVector Neck[] = {{17.8, 0, 26.2}, {6.6, 0, 27.2}, {5.2, 6.2, 6.0}, {16.0, 0, 22.2}};
	auto Ax = [](double X, double Y, double Z) { return FQuat(FVector::ZAxisVector, FMath::DegreesToRadians(Z)) * FQuat(FVector::YAxisVector, FMath::DegreesToRadians(Y)) * FQuat(FVector::XAxisVector, FMath::DegreesToRadians(X)); };
	const FQuat Base = Pose == 1 ? Ax(0, 8, 0) : Pose == 2 ? Ax(18, 26, -52) : Pose == 3 ? Ax(0, -4, 0) : FQuat::Identity;
	float Wy = 0.f, Wp = 0.f;
	if (Pose < 2)
	{
		const APlayerController* PC = GetWorld()->GetFirstPlayerController();
		FVector See = PC && PC->PlayerCameraManager ? PC->PlayerCameraManager->GetCameraLocation() : FVector::ZeroVector;
		if (FVector::DistSquared(See, ShowP) < FMath::Square(Pose == 1 ? 620.0 : 300.0))
		{
			const FRotator R = GetActorRotation().UnrotateVector(See - (ShowP + GetActorRotation().RotateVector(Neck[Pose]))).Rotation();
			if (FMath::Abs(R.Yaw) < 105.0) { Wy = float(FMath::Clamp(R.Yaw, -68.0, 68.0)); Wp = float(FMath::Clamp(R.Pitch, -30.0, 42.0)); }
		}
		else if (Pose == 1) Wy = 34.f * FMath::PerlinNoise1D(GetWorld()->GetTimeSeconds() * .21f + 7.f) * 2.f;
	}
	HeadYaw = FMath::FInterpTo(HeadYaw, Wy, Dt, 5.f);
	HeadPitch = FMath::FInterpTo(HeadPitch, Wp, Dt, 5.f);
	const FQuat Look = FRotator(HeadPitch, HeadYaw, 0).Quaternion();
	Face->SetRelativeLocationAndRotation(Body->GetRelativeRotation().RotateVector(Neck[Pose & 3]), Pose < 2 ? Look * Base : Base);
}
