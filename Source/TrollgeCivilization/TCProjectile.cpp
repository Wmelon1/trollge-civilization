#include "TCProjectile.h"
#include "TCBuildable.h"
#include "TCCatalog.h"
#include "TCCharacter.h"
#include "TCFx.h"
#include "TCGameState.h"
#include "TCOffice.h"
#include "TCTerrain.h"
#include "TCTrollge.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"

ATCProjectile::ATCProjectile()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	bAlwaysRelevant = true;
	InitialLifeSpan = 16.f;
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(false);
}

void ATCProjectile::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(ATCProjectile, Kind, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(ATCProjectile, Start, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(ATCProjectile, V0, COND_InitialOnly);
}

ATCProjectile* ATCProjectile::Launch(UWorld* W, EKind K, const FVector& From, const FVector& Velocity, float Dmg, float SplashCm, AActor* InBy, uint32 Foe)
{
	FActorSpawnParameters SP;
	SP.bDeferConstruction = true;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FTransform T(Velocity.Rotation(), From);
	ATCProjectile* P = W->SpawnActor<ATCProjectile>(ATCProjectile::StaticClass(), T, SP);
	P->Kind = K;
	P->Start = From;
	P->V0 = Velocity;
	P->Damage = Dmg;
	P->Splash = SplashCm;
	P->By = InBy;
	P->FoeId = Foe;
	P->Fuse = K == Frag ? 2.6f : 12.f;
	P->FinishSpawning(T);
	P->OnRep_Kind();
	return P;
}

void ATCProjectile::OnRep_Kind()
{
	static const TCHAR* M[] = {TEXT("Weapons/SM_Prj_Rocket"), TEXT("Weapons/SM_Prj_Grenade"), TEXT("Weapons/SM_Prj_Plasma"), TEXT("Weapons/SM_Prj_Net"), TEXT("Weapons/SM_Prj_Shell"), TEXT("Weapons/SM_Prj_Missile"), TEXT("Weapons/SM_Wpn_Frag")};
	Mesh->SetStaticMesh(TCCat::Mesh(M[Kind % 7]));
}

void ATCProjectile::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!bStarted)
	{
		if (FVector(V0).IsNearlyZero()) return;
		bStarted = true;
		V = V0;
		SetActorLocation(Start);
		if (Mesh->GetStaticMesh() == nullptr) OnRep_Kind();
		if (UTCFx* Fx = UTCFx::Get(this)) if (Kind == Rocket || Kind == Missile) Fx->Loop(TEXT("RocketFly"), RootComponent, .6f, 6000.f);
	}
	if (bDone) return;
	Age += Dt;
	const FVector A = GetActorLocation();
	const float G = Kind == Grenade ? 780.f : Kind == Frag ? 980.f : Kind == Net ? 420.f : Kind == Shell ? 120.f : Kind == Rocket ? 60.f : 0.f;
	V.Z -= G * Dt;
	ATCTrollgeManager* TM = ATCTrollgeManager::Get(this);
	if (Kind == Missile && FoeId && TM)
	{
		const int32 I = TM->IndexOf(FoeId);
		if (I != INDEX_NONE && Age > .25f)
		{
			const FVector D = (TM->AimPoint(I) - A).GetSafeNormal();
			V = FMath::VInterpNormalRotationTo(V.GetSafeNormal(), D, Dt, 150.f) * FMath::Min(V.Size() + 3500.f * Dt, 7500.f);
		}
	}
	FVector B = A + V * Dt;
	FHitResult H;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(TCProj), false, this);
	if (By.IsValid()) Q.AddIgnoredActor(By.Get());
	const bool bWorld = GetWorld()->LineTraceSingleByChannel(H, A, B, TC::Shot, Q);
	if (bWorld) B = H.ImpactPoint;
	FTCTrollHit T;
	const bool bTroll = TM && TM->RayCast(A, B, Kind == Net ? 85.f : 16.f, T) && Age > .02f;
	if (Kind == Frag)
	{
		// bounces instead of bursting on contact
		if (bWorld)
		{
			SetActorLocation(H.ImpactPoint + H.ImpactNormal * 4);
			V = (V - 2.0 * FVector::DotProduct(V, H.ImpactNormal) * H.ImpactNormal) * .42f;
			if (UTCFx* Fx = UTCFx::Get(this)) if (V.Size() > 120) Fx->PlayAt(TEXT("Clink"), A, .5f, TC::Rnd(.9f, 1.2f), 2500.f);
			if (V.Size() < 60) V = FVector::ZeroVector;
		}
		else SetActorLocation(B);
		Spin += Dt * 700.f * FMath::Clamp(V.Size() / 900.f, 0.f, 1.f);
		SetActorRotation(FRotator(Spin, V.Rotation().Yaw, Spin * .6f));
		if (Age > Fuse && HasAuthority()) Boom(GetActorLocation(), FVector::UpVector);
		return;
	}
	SetActorLocationAndRotation(bTroll ? T.Point : B, V.Rotation() + FRotator(0, 0, Kind == Net ? Age * 500 : Age * 220));
	if (GetNetMode() != NM_DedicatedServer)
	{
		Trail -= Dt;
		if (Trail <= 0.f)
		{
			Trail = .016f;
			if (UTCFx* Fx = UTCFx::Get(this))
			{
				if (Kind == Rocket || Kind == Missile) { Fx->Smoke(A, 26, 1.5f, FLinearColor(.62f, .62f, .62f), .4f); Fx->Flame(A - V.GetSafeNormal() * 20, -V * .12f); }
				else if (Kind == Plasma) { FTCParticle P; P.P = A; P.S0 = 46; P.S1 = 8; P.Life = P.Max = .28f; P.C = FLinearColor(.55f, .12f, 1.f) * 6.f; Fx->Add(P); }
				else if (Kind == Shell) Fx->Tracer(A, B, FLinearColor(1.f, .6f, .2f), 5.f, .05f);
				else if (Kind == Grenade) Fx->Smoke(A, 7, .5f, FLinearColor(.5f, .5f, .5f), .22f);
			}
		}
	}
	if (!HasAuthority()) return;
	if (bTroll && Kind == Net)
	{
		ATCGameState* GS = ATCGameState::Get(this);
		ATCCharacter* C = Cast<ATCCharacter>(By.Get());
		ATCOffice* O = GS->HQ();
		const ETCPhase P = TM->At(T.Index)->Phase;
		FString Say;
		if (!TM->CanCatch(T.Index, Say)) { if (C) C->ClientNote(FString::Printf(TEXT("%s: %s."), TC::PhaseName(P), *Say), 1); }
		else if (!O || !O->Capture(P, Say)) { if (C) C->ClientNote(Say, 1); }
		else
		{
			TM->Capture(T.Index);
			const int32 Got = P == ETCPhase::Docile ? 2 : 4;
			if (UTCDuty* Du = UTCDuty::Get(this); Du && C) Du->Deed(C, ETCDeed::Capture);
			O->Stock[ETCRes::Samples] += Got;
			GS->Alert(ETCAlert::Research, FString::Printf(TEXT("Caught alive: a %s Trollge. It is in %s now. +%d samples"), *FString(TC::PhaseName(P)).ToLower(), *Say, Got), GetActorLocation());
		}
		Boom(T.Point, FVector::UpVector);
		return;
	}
	if (bTroll || bWorld || Age > Fuse) Boom(bTroll ? T.Point : B, bWorld ? H.ImpactNormal : FVector::UpVector);
}

void ATCProjectile::Boom(const FVector& At, const FVector& N)
{
	if (bDone) return;
	bDone = true;
	if (Kind != Net)
	{
		ATCGameState* GS = ATCGameState::Get(this);
		if (GS && GS->Trolls)
		{
			GS->Trolls->Explode(At, Splash, Damage, By.Get(), Kind == Plasma ? TCDmg_Erase : TCDmg_Blast);
			GS->Trolls->AlertArea(At, 6000.f, By.Get());
		}
		if (GS)
		{
			// friends are pushed around, not blown up, unless they stand right on it
			TArray<TWeakObjectPtr<AActor>> L = GS->TargetActors;
			for (const TWeakObjectPtr<AActor>& W : L)
			{
				AActor* A = W.Get();
				ITCTarget* T = Cast<ITCTarget>(A);
				if (!T || !T->TCIsAlive() || !T->TCIsHuman()) continue;
				const float D = FVector::Dist(T->TCAimPoint(), At);
				if (D > Splash * .55f) continue;
				FTCHit H;
				H.Damage = Damage * .16f * (1.f - D / (Splash * .55f));
				H.Location = At;
				H.Direction = (T->TCAimPoint() - At).GetSafeNormal();
				H.Instigator = By.Get();
				H.bExplosive = true;
				T->TCDamage(H);
			}
		}
	}
	MulticastBoom(At, N);
	SetActorHiddenInGame(true);
	SetLifeSpan(.6f);
}

void ATCProjectile::MulticastBoom_Implementation(FVector_NetQuantize At, FVector_NetQuantizeNormal N)
{
	bDone = true;
	Mesh->SetVisibility(false);
	UTCFx* Fx = UTCFx::Get(this);
	if (!Fx) return;
	if (Kind == Net) { Fx->Ring(At, 180.f, .4f, FLinearColor(.3f, 1.f, .8f) * 3.f); Fx->PlayAt(TEXT("Net"), At, .8f, .8f, 3000.f); return; }
	if (Kind == Plasma)
	{
		Fx->Ring(At, 420.f, .45f, FLinearColor(.55f, .12f, 1.f) * 5.f);
		Fx->Light(At, FLinearColor(.55f, .15f, 1.f), 4000.f, 1400.f, .3f);
		Fx->PlayAt(TEXT("Explosion"), At, .7f, 1.5f, 12000.f);
		return;
	}
	Fx->Explosion(At, Splash > 0.f && Splash != 400.f ? Splash : Kind == Shell ? 700.f : 600.f);
}
