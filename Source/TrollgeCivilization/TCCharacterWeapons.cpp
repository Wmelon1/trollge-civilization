#include "TCCharacter.h"
#include "TrollgeCivilization.h"
#include "TCBuildable.h"
#include "TCCatalog.h"
#include "TCCommand.h"
#include "TCDuty.h"
#include "TCFx.h"
#include "TCGameState.h"
#include "TCNpc.h"
#include "TCOffice.h"
#include "TCPlay.h"
#include "TCProfile.h"
#include "TCPlayerController.h"
#include "TCProjectile.h"
#include "TCTrollge.h"
#include "Camera/CameraComponent.h"
#include "Components/AudioComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMeshSocket.h"
#include "Engine/World.h"

const FTCWeaponDef* ATCCharacter::Weapon() const { return Bag.IsValidIndex(Held) ? TCCat::Weapon(Bag[Held].Id) : nullptr; }

void ATCCharacter::GiveDefaultBag()
{
	Bag.Reset();
	const TPair<FName, int32> L[] = {{TEXT("Rifle"), 210}, {TEXT("Pistol"), 68}, {TEXT("Crowbar"), 0}, {TEXT("Frag"), 4}, {TEXT("Medkit"), 0}, {TEXT("Scanner"), 0}, {TEXT("Designator"), 0}, {TEXT("Manipulator"), 0}, {TEXT("RopeGun"), 0}};
	for (const auto& I : L)
	{
		FTCSlot& S = Bag.AddDefaulted_GetRef();
		S.Id = I.Key;
		const FTCWeaponDef* W = TCCat::Weapon(I.Key);
		S.Mag = W ? int16(W->Mag) : 0;
		S.Spare = int16(I.Value);
	}
	Held = 0;
	OnRep_Held();
}

FString ATCCharacter::Resupply(ATCOffice* From)
{
	const ATCGameState* GS = ATCGameState::Get(this);
	float Cost = 0;
	for (FTCSlot& S : Bag)
	{
		const FTCWeaponDef* W = TCCat::Weapon(S.Id);
		if (!W || W->Mag <= 0) continue;
		const int32 Max = W->Kind == ETCWeaponKind::Throw ? 6 : W->Mag * (W->Splash > 0 ? 6 : W->Mag >= 100 ? 3 : 8);
		const int32 Need = FMath::Max(0, Max - S.Spare) + (W->Mag - S.Mag);
		const float Per = W->AmmoCost * .12f;
		int32 Get = Need;
		if (From && !GS->Rules.bCreative) Get = FMath::Min(Need, int32((From->Stock[ETCRes::Ammo] - Cost) / FMath::Max(.01f, Per)));
		if (Get <= 0) continue;
		Cost += Get * Per;
		const int32 ToMag = FMath::Min(Get, W->Mag - S.Mag);
		S.Mag += ToMag;
		S.Spare += Get - ToMag;
	}
	if (From && !GS->Rules.bCreative) From->Stock[ETCRes::Ammo] = FMath::Max(0.f, From->Stock[ETCRes::Ammo] - Cost);
	ForceNetUpdate();
	return Cost > 0 ? FString::Printf(TEXT("Restocked. Used %s ammo from the stockpile."), *TC::Num(Cost)) : TEXT("You are fully stocked.");
}

void ATCCharacter::ServerLoadout_Implementation(const TArray<FName>& Ids)
{
	const ATCGameState* GS = ATCGameState::Get(this);
	TArray<FTCSlot> N;
	for (FName Id : Ids)
	{
		const FTCWeaponDef* W = TCCat::Weapon(Id);
		if (!W || W->bBorrowed || !GS->HasTech(W->Tech) || N.Num() >= 9 || N.ContainsByPredicate([Id](const FTCSlot& S) { return S.Id == Id; })) continue;
		if (const FTCSlot* Old = Bag.FindByPredicate([Id](const FTCSlot& S) { return S.Id == Id; })) N.Add(*Old);
		else { FTCSlot S; S.Id = Id; N.Add(S); }
	}
	if (N.Num() == 0) return;
	Bag = N;
	Held = 0;
	ClientNote(Resupply(GS->HQ()), 0);
	OnRep_Held();
	ForceNetUpdate();
}

void ATCCharacter::OnRep_Bag() { ShowWeapon(); }
void ATCCharacter::OnRep_Held() { ReloadLeft = 0.f; ShowWeapon(); }
void ATCCharacter::OnRep_Lamp() { Lamp->SetVisibility(bLamp); }

void ATCCharacter::ShowWeapon()
{
	const FTCWeaponDef* W = Weapon();
	const FName Id = W ? W->Id : NAME_None;
	if (ShownFP == Id) return;
	ShownFP = Id;
	UStaticMesh* M = W ? TCCat::Mesh(FString::Printf(TEXT("Weapons/SM_Wpn_%s"), *Id.ToString())) : nullptr;
	GunFP->SetStaticMesh(M);
	GunTP->SetStaticMesh(M);
	TCStyles::Paint(GunFP, W, Worn.Finish);
	TCStyles::Paint(GunTP, W, Worn.Finish);
	const ETCStance St = W && (W->bPistolPose || W->Kind == ETCWeaponKind::Melee) ? ETCStance::Pistol : ETCStance::Rifle;
	GunTP->SetRelativeTransform(TCGrip::WeaponInHand(St));
	{
		UStaticMesh* Hook = W && W->Kind == ETCWeaponKind::Rope ? TCCat::Mesh(TEXT("Weapons/SM_Prj_RopeHook")) : nullptr;
		const UStaticMeshSocket* S = M && Hook ? M->FindSocket(TEXT("Muzzle")) : nullptr;
		for (UStaticMeshComponent* H : {HookFP.Get(), HookTP.Get()}) { H->SetStaticMesh(Hook); if (S) H->SetRelativeLocation(S->RelativeLocation); H->SetVisibility(Hook != nullptr); }
	}
	if (UTCAnim* A = Cast<UTCAnim>(GetMesh()->GetAnimInstance()))
	{
		const UStaticMeshSocket* L = M ? M->FindSocket(TEXT("Left")) : nullptr;
		A->In.bLeftHand = L && St == ETCStance::Rifle;
		if (L) A->In.LeftFromRight = TCGrip::LeftFromRight(St, L->RelativeLocation);
	}
	if (LoopSound) { LoopSound->Stop(); LoopSound = nullptr; LoopName = NAME_None; }
	SpinUp = 0.f;
	Bloom = 0.f;
}

void ATCCharacter::Select(int32 I)
{
	if (!Bag.IsValidIndex(I) || I == Held || bDown || Vehicle || Sit.b || Carry || Pool) return;
	Held = uint8(I);
	ReloadLeft = 0.f;
	SwapLeft = .32f;
	SwapT = 1.f;
	bTrigger = bAlt = false;
	Build.Id = NAME_None;
	Build.Held.Reset();
	ShowWeapon();
	if (UTCFx* Fx = UTCFx::Get(this)) Fx->Play2D(TEXT("Equip"), .35f, TC::Rnd(.95f, 1.05f));
	if (!HasAuthority()) ServerSelect(uint8(I));
}

void ATCCharacter::ServerSelect_Implementation(uint8 I) { if (Bag.IsValidIndex(I)) { if (I != Held) ReloadLeft = 0.f; Held = I; ShowWeapon(); } }

void ATCCharacter::Cycle(int32 Dir)
{
	if (Bag.Num() > 1) Select((Held + Dir + Bag.Num()) % Bag.Num());
}

float ATCCharacter::ReloadFraction() const { return ReloadLeft > 0.f ? 1.f - ReloadLeft / FMath::Max(.01f, ReloadMax) : 1.f; }

void ATCCharacter::Reload()
{
	const FTCWeaponDef* W = Weapon();
	const FTCSlot* S = Slot();
	if (!W || !S || W->Mag <= 0 || ReloadLeft > 0.f || S->Mag >= W->Mag || S->Spare <= 0 || Vehicle || Sit.b || bDown) return;
	ReloadLeft = ReloadMax = W->Reload;
	bAim = false;
	if (UTCFx* Fx = UTCFx::Get(this)) Fx->Play2D(TEXT("Reload"), .5f, FMath::Clamp(2.1f / W->Reload, .6f, 1.6f));
	BodyGesture(0);
	if (!HasAuthority()) ServerReload();
	else MulticastGesture(0);
}

void ATCCharacter::ServerReload_Implementation()
{
	const FTCWeaponDef* W = Weapon();
	if (!W || W->Mag <= 0 || ReloadLeft > 0.f) return;
	// a little faster than on the player's own screen: the first shots after it must not arrive at an empty magazine
	ReloadLeft = ReloadMax = W->Reload * .8f;
	MulticastGesture(0);
}

/** Rounds from the reserve into the weapon. The player's own computer does it in TickWeapon, the server for everybody who plays on another one. */
void ATCCharacter::TickReload(float Dt)
{
	if (ReloadLeft <= 0.f) return;
	ReloadLeft -= Dt;
	if (ReloadLeft > 0.f) return;
	const FTCWeaponDef* W = Weapon();
	FTCSlot* S = Slot();
	if (!W || !S) return;
	const int32 N = FMath::Min<int32>(W->Mag - S->Mag, S->Spare);
	if (N <= 0) return;
	S->Mag += N;
	S->Spare -= N;
}

void ATCCharacter::MulticastGesture_Implementation(uint8 Kind) { if (!IsLocallyControlled()) BodyGesture(Kind); }

void ATCCharacter::BodyGesture(uint8 Kind)
{
	const FTCWeaponDef* W = Weapon();
	StayReady(Kind == 0 && W ? W->Reload : .9f);
	if (UTCAnim* A = Cast<UTCAnim>(GetMesh()->GetAnimInstance()))
	{
		if (Kind == 0) A->PlayShot(W && W->bPistolPose ? TEXT("Pistol_Reload") : TEXT("Rifle_Reload"), true, W ? 2.2f / FMath::Max(.5f, W->Reload) : 1.f);
		else A->PlayShot(*FString::Printf(TEXT("Melee_%d"), FMath::RandRange(0, 2)), true, 1.4f);
	}
}

void ATCCharacter::ServerPose_Implementation(bool A, bool S, bool L)
{
	bAim = A;
	bSprint = S;
	if (bLamp != L) { bLamp = L; OnRep_Lamp(); }
}

void ATCCharacter::SetTrigger(bool b)
{
	if (b && !bTrigger) { bFresh = true; HoldTime = 0.f; }
	if (!b && bTrigger)
	{
		const FTCWeaponDef* W = Weapon();
		if (W && W->Kind == ETCWeaponKind::Throw && !Vehicle && FireWait <= 0.f)
		{
			FTCSlot* S = Slot();
			if (S && S->Mag > 0)
			{
				// cooked and thrown on release
				if (!HasAuthority()) --S->Mag;
				FireWait = 60.f / W->Rpm;
				ThrowLeft = .55f;
				BodyGesture(1);
				ServerLaunch(W->Id, Camera->GetComponentLocation() + Camera->GetForwardVector() * 45.f + Camera->GetRightVector() * 12.f, Camera->GetForwardVector(), FMath::Clamp(.55f + HoldTime, .55f, 1.25f));
			}
		}
	}
	bTrigger = b;
}

void ATCCharacter::SetAlt(bool b)
{
	const FTCWeaponDef* W = Weapon();
	if (b && !bAlt && W && !Vehicle)
	{
		if (W->Kind == ETCWeaponKind::Medkit && FireWait <= 0.f) { FireWait = 1.f; ServerMedkit(this); }
	}
	bAlt = b;
	bAim = b && (!W || (!TCIsTool(W->Kind) && W->Kind != ETCWeaponKind::Foam));
}

float ATCCharacter::SpreadNow() const
{
	const FTCWeaponDef* W = Weapon();
	if (!W) return 0.f;
	const float Move = FMath::Clamp(GetVelocity().Size2D() / 640.f, 0.f, 1.f);
	return (W->Spread * FMath::Lerp(1.f, W->Pellets > 1 ? .75f : .22f, AimT) + Bloom * FMath::Lerp(1.f, .45f, AimT) + Move * 1.4f * (1.f - AimT * .7f)) * (bIsCrouched ? .75f : 1.f) * (Sanity < 25 ? 1.5f : 1.f);
}

FVector ATCCharacter::MuzzleFP() const
{
	const FTCWeaponDef* W = Weapon();
	const FVector M = GunFP->DoesSocketExist(TEXT("Muzzle")) ? GunFP->GetSocketLocation(TEXT("Muzzle")) : GunFP->GetComponentTransform().TransformPosition(FVector(W ? W->Muzzle * 100 : 50, 0, 8));
	// first person geometry is drawn closer than it is and with a narrower lens: this is the world point behind the drawn muzzle
	const FVector L = Camera->GetComponentTransform().InverseTransformPositionNoScale(M);
	if (L.X < 1.0) return M;
	const double X = L.X * .42 + 12.0, Lens = FMath::Tan(FMath::DegreesToRadians(FovNow * .5)) / FMath::Tan(FMath::DegreesToRadians(Camera->FirstPersonFieldOfView * .5));
	return Camera->GetComponentTransform().TransformPositionNoScale(FVector(X, L.Y / L.X * X * Lens, L.Z / L.X * X * Lens));
}

FVector ATCCharacter::MuzzleTP() const { return GunTP->DoesSocketExist(TEXT("Muzzle")) ? GunTP->GetSocketLocation(TEXT("Muzzle")) : GetActorLocation() + FVector(0, 0, 55) + GetActorForwardVector() * 60; }

void ATCCharacter::Melee()
{
	if (MeleeLeft > 0.f || Vehicle || Sit.b || Carry || bDown || FireWait > 0.f) return;
	MeleeLeft = .52f;
	FireWait = .6f;
	++ShotCount;
	BodyGesture(1);
	const FTCWeaponDef* W = Weapon();
	const bool bBar = W && W->Kind == ETCWeaponKind::Melee;
	ATCTrollgeManager* TM = ATCTrollgeManager::Get(this);
	const FVector A = Camera->GetComponentLocation(), D = Camera->GetForwardVector();
	TArray<FTCShotHit> Hits;
	if (TM)
	{
		TArray<int32> L;
		TM->InRadius(A, 330.f, L);
		FTCShotHit H;
		H.End = A + D * 200.f;
		for (int32 I : L)
		{
			const FVector P = TM->AimPoint(I);
			if (FVector::DotProduct((P - A).GetSafeNormal(), D) > .72f && H.Ids.Num() < 3) { H.Ids.Add(TM->Trolls[I].Id); H.End = P; }
		}
		if (H.Ids.Num()) { Hits.Add(H); ViewKick = 1.4f; }
	}
	if (UTCFx* Fx = UTCFx::Get(this))
	{
		Fx->Play2D(TEXT("Swing"), .6f, TC::Rnd(.9f, 1.1f));
		for (const FTCShotHit& H : Hits) { Fx->Ink(H.End, D, 1.4f); Fx->Play2D(TEXT("TrollHit"), .8f); }
	}
	ServerShots(bBar ? W->Id : FName(TEXT("Crowbar")), A, Hits);
}

/** Owning player: triggers, timers, sustained weapons. */
void ATCCharacter::TickWeapon(float Dt)
{
	FireWait -= Dt;
	SwapLeft -= Dt;
	MeleeLeft -= Dt;
	ThrowLeft -= Dt;
	if (bTrigger) HoldTime += Dt;
	Bloom = FMath::FInterpTo(Bloom, 0.f, Dt, bTrigger ? 1.5f : 6.f);
	// recoil climbs over a few frames instead of snapping
	if (!KickLeft.IsNearlyZero(.001))
	{
		const FVector2D K = KickLeft * FMath::Min(1.f, Dt * 22.f);
		KickLeft -= K;
		if (AController* C = GetController()) C->SetControlRotation(C->GetControlRotation() + FRotator(K.Y, K.X, 0));
		Climb += K * .8;
	}
	else if (!bTrigger && !Climb.IsNearlyZero(.01))
	{
		// the muzzle settles back once the trigger is released
		const FVector2D K = Climb * FMath::Min(1.f, Dt * 6.f);
		Climb -= K;
		if (AController* C = GetController()) C->SetControlRotation(C->GetControlRotation() - FRotator(K.Y, K.X, 0));
	}
	const FTCWeaponDef* W = Weapon();
	FTCSlot* S = Slot();
	if (!W || !S || Vehicle) return;
	if (ReloadLeft > 0.f) { TickReload(Dt); return; }
	// the net gun takes the next cartridge by itself
	if (W->Kind == ETCWeaponKind::Capture && S->Mag <= 0 && S->Spare > 0 && FireWait <= .7f) { Reload(); return; }
	const bool bUi = PC() && PC()->UiOpen();
	if (W->Kind == ETCWeaponKind::Scanner)
	{
		ATCTrollgeManager* TM = ATCTrollgeManager::Get(this);
		FTCTrollHit H;
		const FVector A = AimFrom();
		const bool b = bTrigger && !bUi && TM && TM->RayCast(A, A + AimDir() * W->Range * 100, 70.f, H);
		const uint32 Id = b ? TM->Trolls[H.Index].Id : 0;
		if (Id && Scanned.Contains(Id)) { if (GetWorld()->GetTimeSeconds() - NoteTime > 1.5f) ClientNote_Implementation(TEXT("Already scanned this one."), 0); ScanT = 0; ScanId = 0; }
		else if (Id)
		{
			if (Id != ScanId) { ScanId = Id; ScanT = 0.f; }
			const float Was = ScanT;
			ScanT += Dt / 1.9f;
			if (UTCFx* Fx = UTCFx::Get(this))
			{
				if (int32(Was * 8) != int32(ScanT * 8)) Fx->Play2D(TEXT("Scan"), .3f, .8f + ScanT * .6f);
				Fx->Beam(Muzzle(), H.Point, FLinearColor(.1f, 1.f, .85f) * .5f, .8f, .02f);
			}
			if (ScanT >= 1.f) { Scanned.Add(Id, 1.f); ServerScan(Id); ScanT = 0.f; ScanId = 0; }
		}
		else { ScanT = FMath::Max(0.f, ScanT - Dt * 2.f); if (ScanT <= 0.f) ScanId = 0; }
	}
	if (!bTrigger || bUi) { SpinUp = FMath::Max(0.f, SpinUp - Dt * 1.6f); if (LoopSound) { LoopSound->FadeOut(.15f, 0.f); LoopSound = nullptr; LoopName = NAME_None; } return; }
	if (SwapLeft > 0.f || (bSprint && AimT < .1f && SprintT > .3f && W->Kind != ETCWeaponKind::Melee && GetVelocity().Size2D() > 400)) return;
	if (W->Id == TEXT("Minigun"))
	{
		SpinUp = FMath::Min(1.f, SpinUp + Dt * 1.5f);
		if (SpinUp < .75f) return;
	}
	if (FireWait > 0.f || (!W->bAuto && !bFresh)) return;
	switch (W->Kind)
	{
	case ETCWeaponKind::Manipulator: case ETCWeaponKind::Rope: case ETCWeaponKind::Scanner: case ETCWeaponKind::Throw: return;
	case ETCWeaponKind::Melee: FireWait = 0; Melee(); return;
	case ETCWeaponKind::Medkit:
	{
		bFresh = false;
		FireWait = 1.f;
		ServerMedkit(Focus.Actor.IsValid() ? Focus.Actor.Get() : nullptr);
		return;
	}
	case ETCWeaponKind::Designator:
	{
		bFresh = false;
		FireWait = .35f;
		const FVector T = LookPoint(250000.f);
		ATCPlayerController* C = PC();
		if (!C) return;
		if (Designate >= 6) C->ServerSuper(Designate - 5, T, GetControlRotation().Yaw);
		else
		{
			static const ETCSquadOrder O[] = {ETCSquadOrder::MoveTo, ETCSquadOrder::AttackMove, ETCSquadOrder::Charge, ETCSquadOrder::Defend, ETCSquadOrder::Follow, ETCSquadOrder::Hold};
			if (const FTCSquad* Sq = C->CurrentSquad()) C->ServerSquad(Sq->Id, O[Designate], T, (T - GetActorLocation()).Rotation().Yaw);
			else ClientNote_Implementation(TEXT("No squad. Gather soldiers first."), 1);
		}
		if (UTCFx* Fx = UTCFx::Get(this)) { Fx->Ring(T + FVector(0, 0, 15), 260.f, .7f, FLinearColor(1.f, .25f, .08f) * 4.f); Fx->Beam(Muzzle(), T, FLinearColor(1.f, .1f, .05f), 1.5f, .15f); Fx->Play2D(TEXT("Beep"), .4f); }
		return;
	}
	default: break;
	}
	if (S->Mag <= 0)
	{
		if (bFresh) if (UTCFx* Fx = UTCFx::Get(this)) Fx->Play2D(TEXT("Dry"), .5f);
		if (bFresh && W->Kind == ETCWeaponKind::Foam) ClientNote_Implementation(TEXT("Empty. Full ones hang beside the elevators."), 1);
		bFresh = false;
		FireWait = .25f;
		Reload();
		return;
	}
	bFresh = false;
	FireShots(*W);
}

void ATCCharacter::FireShots(const FTCWeaponDef& W)
{
	FTCSlot* S = Slot();
	const int32 Rounds = W.Rpm > 1500 ? 2 : 1;
	FireWait = 60.f / W.Rpm * Rounds;
	if (!HasAuthority()) S->Mag = int16(FMath::Max(0, S->Mag - Rounds));
	++ShotCount;
	ATCTrollgeManager* TM = ATCTrollgeManager::Get(this);
	const FVector A = AimFrom(), F = AimDir();

	// feel
	StayReady(1.6f);
	if (UTCAnim* An = Cast<UTCAnim>(GetMesh()->GetAnimInstance())) An->Kick(FMath::Min(1.5f, W.Recoil * .6f));
	const float R = W.Recoil * (bIsCrouched ? .75f : 1.f) * FMath::Lerp(1.f, .72f, AimT);
	KickLeft += FVector2D(TC::Rnd(-.32f, .32f) * R, .62f * R);
	RecoilV += FVector(-46.f * FMath::Min(R, 3.f), TC::Rnd(-5, 5) * R, 9.f * R);
	RecoilR += FRotator(FMath::Min(9.f, 1.5f * R), TC::Rnd(-.8f, .8f) * R, TC::Rnd(-1.4f, 1.4f) * R);
	Bloom = FMath::Min(3.5f, Bloom + .16f * W.Recoil);

	if (W.Kind == ETCWeaponKind::Projectile || W.Kind == ETCWeaponKind::Capture)
	{
		const FVector T = LookPoint(80000.f);
		const FVector M = Camera->GetComponentLocation() + F * 60.f + Camera->GetRightVector() * 14.f - Camera->GetUpVector() * 12.f;
		const FVector D = (FVector::DistSquared(T, A) > 90000 ? (T - M) : F).GetSafeNormal();
		ServerLaunch(W.Id, M, (D + FMath::VRand() * FMath::DegreesToRadians(SpreadNow()) * .4f).GetSafeNormal(), 1.f);
		if (UTCFx* Fx = UTCFx::Get(this)) { Fx->Muzzle(Muzzle(), F, 1.4f, W.Tracer); Fx->Play2D(W.Sound, .8f, TC::Rnd(.96f, 1.04f)); }
		return;
	}
	TArray<FTCShotHit> Hits;
	if (W.Kind == ETCWeaponKind::Foam)
	{
		FTCShotHit H;
		FHitResult B;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(FoamSpray), false, this);
		H.End = GetWorld()->LineTraceSingleByChannel(B, A, A + F * W.Range * 100, TC::Shot, Q) ? FVector(B.ImpactPoint) : A + F * W.Range * 100;
		Hits.Add(H);
	}
	else if (W.Kind == ETCWeaponKind::Flame || W.Kind == ETCWeaponKind::Cryo)
	{
		FTCShotHit H;
		H.End = A + F * W.Range * 100;
		if (TM)
		{
			TArray<int32> L;
			TM->InRadius(A, W.Range * 100, L);
			for (int32 I : L)
			{
				const FVector P = TM->AimPoint(I);
				if (FVector::DotProduct((P - A).GetSafeNormal(), F) < .93f) continue;
				FHitResult B;
				FCollisionQueryParams Q(SCENE_QUERY_STAT(Flame), false, this);
				if (GetWorld()->LineTraceSingleByChannel(B, A, P, TC::Shot, Q)) continue;
				H.Ids.Add(TM->Trolls[I].Id);
			}
		}
		Hits.Add(H);
	}
	else
	{
		for (int32 p = 0; p < W.Pellets * Rounds; ++p)
		{
			const FVector D = FMath::VRandCone(F, FMath::DegreesToRadians(SpreadNow() * .5f));
			FTCShotHit H;
			FHitResult B;
			FCollisionQueryParams Q(SCENE_QUERY_STAT(PlayerShot), false, this);
			const float Range = W.Range * 100;
			const bool bW = GetWorld()->LineTraceSingleByChannel(B, A, A + D * Range, TC::Shot, Q);
			FVector End = bW ? B.ImpactPoint : A + D * Range;
			H.N = bW ? FVector(B.ImpactNormal) : FVector(-D);
			if (bW) H.Actor = B.GetActor();
			if (TM)
			{
				FTCTrollHit T;
				const bool bPierce = W.Kind == ETCWeaponKind::Beam && W.Id == TEXT("Railgun");
				TSet<int32> Skip;
				while (TM->RayCast(A, End, W.Kind == ETCWeaponKind::Beam ? 22.f : 5.f, T, &Skip))
				{
					H.Ids.Add(TM->Trolls[T.Index].Id);
					if (T.bHead && H.Ids.Num() <= 8) H.Heads |= 1 << (H.Ids.Num() - 1);
					if (!bPierce) { End = T.Point; H.Actor = nullptr; break; }
					Skip.Add(T.Index);
					if (Skip.Num() > 14) break;
				}
			}
			H.End = End;
			Hits.Add(H);
		}
	}
	TArray<FVector_NetQuantize> Ends;
	for (const FTCShotHit& H : Hits) Ends.Add(H.End);
	ShotFx(W, Muzzle(), Ends, true);
	if (UTCFx* Fx = UTCFx::Get(this))
	{
		for (const FTCShotHit& H : Hits)
		{
			if (W.Kind == ETCWeaponKind::Flame || W.Kind == ETCWeaponKind::Cryo || W.Kind == ETCWeaponKind::Foam) break;
			if (H.Ids.Num()) Fx->Ink(H.End, F, W.Damage > 60 ? 1.8f : .8f);
			else if (FVector::DistSquared(H.End, A) < FMath::Square(W.Range * 99.f)) Fx->Impact(H.End, H.N, Cast<ATCVehicle>(H.Actor) ? ETCImpact::Metal : Cast<ATCOffice>(H.Actor) ? ETCImpact::Concrete : Cast<ATCBuildable>(H.Actor) ? ETCImpact::Metal : ETCImpact::Dirt, 1.f);
		}
	}
	ServerShots(W.Id, A, Hits);
}

void ATCCharacter::ShotFx(const FTCWeaponDef& W, const FVector& M, const TArray<FVector_NetQuantize>& Ends, bool bOwn)
{
	UTCFx* Fx = UTCFx::Get(this);
	if (!Fx || Ends.Num() == 0) return;
	const FVector D = (FVector(Ends[0]) - M).GetSafeNormal();
	auto Snd = [&](FName N, float V, float R) { if (bOwn) Fx->Play2D(N, V, TC::Rnd(.96f, 1.04f)); else Fx->PlayAt(N, M, V, TC::Rnd(.94f, 1.06f), R); };
	switch (W.Kind)
	{
	case ETCWeaponKind::Flame:
		for (int32 i = 0; i < 2; ++i) Fx->Flame(M, (D + FMath::VRand() * .07f) * TC::Rnd(1250.f, 1700.f) + GetVelocity());
		break;
	case ETCWeaponKind::Cryo:
		for (int32 i = 0; i < 2; ++i) Fx->Frost(M, (D + FMath::VRand() * .07f) * TC::Rnd(1300.f, 1800.f) + GetVelocity());
		break;
	case ETCWeaponKind::Foam:
		for (int32 i = 0; i < 4; ++i)
		{
			FTCParticle P;
			P.Shape = 2; P.bAdd = false; P.P = M + D * TC::Rnd(0, 30); P.V = (D + FMath::VRand() * .10f) * TC::Rnd(620.f, 980.f) + GetVelocity(); P.Drag = 2.1f; P.Life = P.Max = TC::Rnd(.55f, 1.f); P.S0 = 7.f; P.S1 = TC::Rnd(70.f, 125.f); P.C = FLinearColor(.84f, .88f, .92f); P.Alpha = .30f;
			Fx->Add(P);
		}
		break;
	case ETCWeaponKind::Beam:
		if (W.Id == TEXT("Tesla")) for (const FVector_NetQuantize& E : Ends) Fx->Arc(M, E, W.Tracer * 3.f, 3.f);
		else for (const FVector_NetQuantize& E : Ends) Fx->Beam(M, E, W.Tracer * 5.f, 7.f, .42f);
		Fx->Muzzle(M, D, 1.8f, W.Tracer);
		Snd(W.Sound, .8f, 16000.f);
		return;
	default:
		Fx->Muzzle(M, D, bOwn ? .7f : 1.f, W.Tracer);
		for (const FVector_NetQuantize& E : Ends) if (Ends.Num() < 4 || FMath::FRand() < .5f) Fx->Tracer(M, E, W.Tracer, bOwn ? 1.2f : 2.f);
		Snd(W.Sound, .75f, 12000.f);
		return;
	}
	// sustained spray: one loop instead of a machine gun of samples
	if (bOwn)
	{
		if (LoopName != W.Sound) { LoopName = W.Sound; LoopSound = Fx->Loop(W.Sound, Camera, .7f, 4000.f); if (LoopSound) LoopSound->Play(); }
	}
	else if (ShotCount++ % 6 == 0) Snd(W.Sound, .5f, 4000.f);
}

void ATCCharacter::MulticastShots_Implementation(FName Id, const TArray<FVector_NetQuantize>& Ends)
{
	if (IsLocallyControlled()) return;
	const FTCWeaponDef* W = TCCat::Weapon(Id);
	if (!W) return;
	StayReady(1.6f);
	ShotFx(*W, MuzzleTP(), Ends, false);
	if (UTCAnim* A = Cast<UTCAnim>(GetMesh()->GetAnimInstance()))
	{
		A->Kick(FMath::Min(1.5f, W->Recoil * .6f));
		if (W->Kind == ETCWeaponKind::Melee || W->Kind == ETCWeaponKind::Throw) A->PlayShot(*FString::Printf(TEXT("Melee_%d"), FMath::RandRange(0, 2)), true, 1.5f);
	}
}

void ATCCharacter::ServerShots_Implementation(FName Id, FVector_NetQuantize From, const TArray<FTCShotHit>& Hits)
{
	const FTCWeaponDef* W = TCCat::Weapon(Id);
	if (!W || bDown || (W->Kind != ETCWeaponKind::Melee && !Has(Id)) || Hits.Num() > 24) return;
	if (!Reach(From, 450.f)) return;
	if (W->Mag > 0)
	{
		FTCSlot* S = Bag.FindByPredicate([Id](const FTCSlot& Q) { return Q.Id == Id; });
		if (!S || S->Mag <= 0) return;
		S->Mag = int16(FMath::Max(0, S->Mag - (W->Rpm > 1500 ? 2 : 1)));
	}
	if (W->Kind == ETCWeaponKind::Foam) { if (UTCDuty* Du = UTCDuty::Get(this); Du && Hits.Num()) Du->Spray(this, From, (FVector(Hits[0].End) - FVector(From)).GetSafeNormal()); }
	else
	{
		if (ATCRange* R = W->Mag > 0 ? UTCPlay::RangeOf(this) : nullptr) R->Shot(this);
		ApplyShots(*W, From, Hits);
	}
	TArray<FVector_NetQuantize> Ends;
	for (const FTCShotHit& H : Hits) Ends.Add(H.End);
	if (Ends.Num() == 0) Ends.Add(FVector(From) + GetControlRotation().Vector() * 150);
	MulticastShots(Id, Ends);
	if (W->Kind != ETCWeaponKind::Melee && W->Kind != ETCWeaponKind::Foam && FMath::FRand() < .35f) if (ATCTrollgeManager* TM = ATCTrollgeManager::Get(this)) TM->AlertArea(From, W->Sound == TEXT("Sniper") ? 9000.f : 5000.f, this);
}

void ATCCharacter::ApplyShots(const FTCWeaponDef& W, const FVector& From, const TArray<FTCShotHit>& Hits)
{
	ATCGameState* GS = ATCGameState::Get(this);
	ATCTrollgeManager* TM = GS->Trolls;
	if (!TM) return;
	const bool bBullet = W.Kind == ETCWeaponKind::Hitscan;
	const float Buff = bBullet && GS->HasTech(TEXT("wpn_ap")) ? 1.25f : 1.f;
	int32 Mark = -1;
	const int32 KillsWas = GS->Kills;
	for (const FTCShotHit& H : Hits)
	{
		for (int32 k = 0; k < H.Ids.Num() && k < 40; ++k)
		{
			const int32 I = TM->IndexOf(H.Ids[k]);
			if (I == INDEX_NONE) continue;
			const bool bHead = k < 8 && (H.Heads >> k & 1);
			uint32 F = bHead ? TCDmg_Head : 0;
			if (W.Kind == ETCWeaponKind::Flame) F |= TCDmg_Fire;
			if (W.Kind == ETCWeaponKind::Cryo) F |= TCDmg_Cryo;
			if (W.Id == TEXT("Tesla")) F |= TCDmg_Shock;
			const FVector At = TM->AimPoint(I);
			const float Fall = bBullet ? FMath::GetMappedRangeValueClamped(FVector2f(W.Range * 40, W.Range * 100), FVector2f(1.f, .55f), float(FVector::Dist(At, From))) : 1.f;
			TM->Damage(I, W.Damage * Buff * Fall, From, this, F);
			Mark = FMath::Max(Mark, bHead ? 1 : 0);
			if (W.Id == TEXT("Tesla"))
			{
				// jump to neighbours
				TArray<int32> L;
				TM->InRadius(At, 650.f, L);
				TArray<uint32> Next;
				for (int32 J : L) if (J != I && Next.Num() < 4 && TM->Trolls[J].Hp > 0) Next.Add(TM->Trolls[J].Id);
				TArray<FVector_NetQuantize> Pts;
				for (uint32 X : Next) { const int32 J = TM->IndexOf(X); if (J != INDEX_NONE) { Pts.Add(TM->AimPoint(J)); TM->Damage(J, W.Damage * .6f, At, this, TCDmg_Shock); } }
			}
		}
		if (H.Actor && H.Ids.Num() == 0)
		{
			if (ATCBuildable* B = Cast<ATCBuildable>(H.Actor)) { if (B->Def && B->Def->Id == TEXT("Mine")) { FTCHit X; X.Damage = 999; B->TCDamage(X); } }
			else if (ATCRange* R = Cast<ATCRange>(H.Actor)) R->Hit(this, H.End);
		}
	}
	if (GS->Kills > KillsWas) Mark = 2;
	if (Mark >= 0) ClientMark(uint8(Mark));
}

void ATCCharacter::ServerLaunch_Implementation(FName Id, FVector_NetQuantize From, FVector_NetQuantizeNormal Dir, float Charge)
{
	const FTCWeaponDef* W = TCCat::Weapon(Id);
	FTCSlot* S = Bag.FindByPredicate([Id](const FTCSlot& Q) { return Q.Id == Id; });
	if (!W || !S || S->Mag <= 0 || bDown || !Reach(From, 450.f)) return;
	--S->Mag;
	const ATCProjectile::EKind K = Id == TEXT("GrenadeLauncher") ? ATCProjectile::Grenade : Id == TEXT("RocketLauncher") ? ATCProjectile::Rocket : Id == TEXT("Plasma") ? ATCProjectile::Plasma : Id == TEXT("Containment") ? ATCProjectile::Net : ATCProjectile::Frag;
	FVector V = FVector(Dir) * W->Speed * 100.f * FMath::Clamp(Charge, .4f, 1.3f);
	if (K == ATCProjectile::Frag) V += FVector(0, 0, 210) + GetVelocity() * .6f;
	if (K == ATCProjectile::Net)
	{
		// thrown in the arc that ends where its prey will be by then
		ATCTrollgeManager* TM = ATCTrollgeManager::Get(this);
		const int32 I = NetTarget(From, Dir);
		if (I != INDEX_NONE)
		{
			const FVector Q = TM->AimPoint(I), Run(TM->Trolls[I].Vel);
			FVector To = Q;
			double T = 0.0;
			for (int32 k = 0; k < 3; ++k) { T = FMath::Max(.02, FVector::Dist(To, From) / (W->Speed * 100.0)); To = Q + FVector(Run.X, Run.Y, 0) * T; }
			V = (To - FVector(From)) / T + FVector(0, 0, .5 * 420.0 * T);
		}
	}
	ATCProjectile::Launch(GetWorld(), K, From, V, W->Damage, W->Splash * 100, this);
	if (K == ATCProjectile::Frag && S->Mag <= 0 && S->Spare > 0) { --S->Spare; ++S->Mag; }
	TArray<FVector_NetQuantize> E = {FVector(From) + FVector(Dir) * 200};
	MulticastShots(Id, E);
}

/** The one closest to the crosshair, in reach or a little beyond, with nothing solid in between. */
int32 ATCCharacter::NetTarget(const FVector& A, const FVector& D) const
{
	const ATCTrollgeManager* TM = ATCTrollgeManager::Get(this);
	const FTCWeaponDef* W = TCCat::Weapon(TEXT("Containment"));
	if (!TM || !W) return INDEX_NONE;
	const double Far = W->Range * 135.0;
	TArray<int32> L;
	TM->InRadius(A, float(Far), L);
	TArray<TPair<double, int32>> Near;
	for (int32 I : L)
	{
		if (TM->Trolls[I].Hp <= 0.f) continue;
		const FVector Q = TM->AimPoint(I) - A;
		const double X = Q | D, Wide = 105.0 + X * .05;                 // its body, and about three degrees
		const double Off = X > 50.0 ? (Q - D * X).Size() : 1e9;
		if (Off < Wide) Near.Add({Off / Wide + X / Far * .4, I});
	}
	Near.Sort([](const TPair<double, int32>& X, const TPair<double, int32>& Y) { return X.Key < Y.Key; });
	FCollisionQueryParams Q(SCENE_QUERY_STAT(NetAim), false, this);
	for (int32 k = 0; k < FMath::Min(4, Near.Num()); ++k)
	{
		FHitResult H;
		if (!GetWorld()->LineTraceSingleByChannel(H, A, TM->AimPoint(Near[k].Value), TC::Shot, Q)) return Near[k].Value;
	}
	return INDEX_NONE;
}

void ATCCharacter::ServerScan_Implementation(uint32 Id)
{
	ATCGameState* GS = ATCGameState::Get(this);
	const int32 I = GS->Trolls ? GS->Trolls->IndexOf(Id) : INDEX_NONE;
	const FTCTroll* T = GS->Trolls ? GS->Trolls->At(I) : nullptr;
	if (!T || FVector::DistSquared(FVector(T->P), GetActorLocation()) > FMath::Square(9000.f)) return;
	static const float V[] = {4.f, 8.f, 18.f, 34.f};
	float P = V[int32(T->Phase)] * (GS->HasTech(TEXT("bio_observation")) ? 1.5f : 1.f);
	GS->AddResearch(P);
	const bool bSample = FMath::FRand() < (T->Phase == ETCPhase::Tangled ? .9f : T->Phase == ETCPhase::Reformed ? .55f : .22f);
	if (bSample && GS->HQ()) GS->HQ()->Stock[ETCRes::Samples] += 1;
	ClientNote(FString::Printf(TEXT("%s Trollge recorded: +%.0f research%s"), TC::PhaseName(T->Phase), P, bSample ? TEXT(", 1 sample") : TEXT("")), 2);
}

void ATCCharacter::ServerMedkit_Implementation(AActor* On)
{
	ATCGameState* GS = ATCGameState::Get(this);
	ATCOffice* HQ = GS->HQ();
	if (!HQ || (HQ->Stock[ETCRes::Medicine] < 1 && !GS->Rules.bCreative)) { ClientNote(TEXT("Out of medicine."), 1); return; }
	if (On == this)
	{
		if (Health >= MaxHealth()) { ClientNote(TEXT("You are fine."), 0); return; }
		Health = FMath::Min(MaxHealth(), Health + 45);
	}
	else if (ATCNpc* N = Cast<ATCNpc>(On)) { if (!Reach(N->GetActorLocation(), 450)) return; N->Heal(45); N->Say(TEXT("Thank you, Director."), 3.f); }
	else if (ATCCharacter* C = Cast<ATCCharacter>(On)) { if (C->bDown) { C->bDown = false; C->OnRep_Down(); C->Health = 30; } C->Health = FMath::Min(C->MaxHealth(), C->Health + 45); }
	else { ClientNote(TEXT("Nobody to treat. Right click treats yourself."), 0); return; }
	HQ->Stock[ETCRes::Medicine] = FMath::Max(0.f, HQ->Stock[ETCRes::Medicine] - 1);
	if (UTCFx* Fx = UTCFx::Get(this)) Fx->PlayAt(TEXT("Heal"), GetActorLocation(), .6f, 1.f, 1500.f);
	ClientNote(TEXT("Treated."), 0);
}
