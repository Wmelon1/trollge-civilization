#include "TCCharacter.h"
#include "TCBuildable.h"
#include "TCCatalog.h"
#include "TCFx.h"
#include "TCGameState.h"
#include "TCNpc.h"
#include "TCPlayerController.h"
#include "TCSettings.h"
#include "TCVehicle.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"

FVector ATCCharacter::TiePoint() const
{
	if (Vehicle) return GetActorLocation() + FVector(0, 0, 10);
	if (bDown && GetMesh()->IsSimulatingPhysics()) return GetMesh()->GetBoneLocation(TEXT("spine_04"));
	return GetActorLocation() + FVector(0, 0, bIsCrouched ? 12.0 : 34.0);
}

ATCRope* ATCCharacter::MyRope() const
{
	for (ATCRope* R : ATCRope::All(this)) if (!R->Pending() && R->On(this)) return R;
	return nullptr;
}

// ------------------------------------------------------------------ the rope gun
void ATCCharacter::TickRope(float Dt)
{
	const FTCWeaponDef* W = Weapon();
	const bool bTool = W && W->Kind == ETCWeaponKind::Rope && !Vehicle && !Sit.b && !bDown;
	ATCRope* Mine = bTool ? ATCRope::PendingOf(this) : nullptr;
	for (UStaticMeshComponent* H : {HookFP.Get(), HookTP.Get()}) if (H->GetStaticMesh() && H->IsVisible() != (bTool && !Mine && FireWait <= .12f && (H != HookFP || GunFP->IsVisible()))) H->SetVisibility(bTool && !Mine && FireWait <= .12f && (H != HookFP || GunFP->IsVisible()));
	if (!bTool || (PC() && PC()->UiOpen())) { RopeLook = FTCRopeLook(); Reeling.Reset(); bAltWas = bAlt; return; }
	RopeLook = ATCRope::Look(this);
	UTCFx* Fx = UTCFx::Get(this);
	if (bTrigger && bFresh && FireWait <= 0.f && SwapLeft <= 0.f)
	{
		bFresh = false;
		if (!RopeLook.bHit) { ClientNote_Implementation(TEXT("Nothing within reach. The rope flies 90 metres."), 1); if (Fx) Fx->Play2D(TEXT("Deny"), .4f); }
		else if (Mine && RopeLook.End.Same(Mine->A)) { ClientNote_Implementation(TEXT("Both ends on the same thing hold nothing together."), 1); if (Fx) Fx->Play2D(TEXT("Deny"), .4f); }
		else
		{
			FireWait = .34f;
			ServerRope(RopeLook.End, RopeStyle, RopeSlack);
			if (Mine) RopeSlack = 0.f;                                  // meant for this rope only
			RecoilV += FVector(-190, 0, 26);
			ViewKick = FMath::Min(5.f, ViewKick + .8f);
			StayReady(1.4f);
			if (Fx)
			{
				Fx->Play2D(TEXT("RopeShot"), .65f, Mine ? 1.08f : 1.f);
				Fx->Smoke(Muzzle(), 14.f, .5f, FLinearColor(.8f, .82f, .85f), .22f);
			}
		}
	}
	// ---- right button: tie the loose end to yourself, or wind a rope in
	if (bAlt && !bAltWas)
	{
		if (Mine) { ServerRopeSelf(RopeSlack); RopeSlack = 0.f; if (Fx) Fx->Play2D(TEXT("RopeCut"), .5f, .9f); }
		else
		{
			Reeling = RopeLook.Rope.IsValid() ? RopeLook.Rope.Get() : MyRope();
			ReelBy = 0.f;
			if (!Reeling.IsValid()) ClientNote_Implementation(TEXT("Point at a rope to wind it in."), 0);
		}
	}
	if (!bAlt) Reeling.Reset();
	else if (ATCRope* R = Reeling.Get())
	{
		if (R->CutKind) Reeling.Reset();
		else
		{
			// the key itself: hanging on a rope nobody can sprint
			const bool bFast = PC() && PC()->IsInputKeyDown(UTCSettings::Get().Key(TEXT("Sprint")));
			ReelBy += (bFast ? 560.f : 260.f) * Dt;
			ReelWait -= Dt;
			ReelTick -= Dt;
			if (ReelWait <= 0.f)
			{
				ReelWait = .05f;
				ServerRopeLength(R, FMath::Min(R->Length, float(R->Span()) + 6.f) - ReelBy);
				ReelBy = 0.f;
			}
			if (ReelTick <= 0.f && Fx) { ReelTick = .11f; Fx->Play2D(TEXT("RopeReel"), .3f, TC::Rnd(.95f, 1.05f)); }
			StayReady(.6f);
		}
	}
	bAltWas = bAlt;
}

bool ATCCharacter::RopeWheel(float V)
{
	UTCFx* Fx = UTCFx::Get(this);
	if (ATCRope::PendingOf(this)) RopeSlack = FMath::Clamp(RopeSlack + V * 50.f, 0.f, 3000.f);
	else if (ATCRope* R = RopeLook.Rope.Get()) ServerRopeLength(R, R->Length + V * 50.f);
	else return false;
	if (Fx) Fx->Play2D(TEXT("RopeReel"), .25f, V > 0 ? .85f : 1.15f);
	return true;
}

void ATCCharacter::RopeKey(FName K)
{
	UTCFx* Fx = UTCFx::Get(this);
	if (K == TEXT("Reload"))
	{
		if (ATCRope::PendingOf(this)) ServerRopeDrop();
		else if (ATCRope* R = RopeLook.Rope.Get()) ServerRopeCut(R);
		else if (RopeLook.bHit && RopeLook.End.Kind != ETCRopeEnd::World && ATCRope::CountOn(this, RopeLook.End.Actor, RopeLook.End.Troll)) ServerRopeFree(RopeLook.End.Actor, RopeLook.End.Troll);
		else if (MyRope()) ServerRopeFree(this, 0);
		else { ClientNote_Implementation(TEXT("Point at a rope, or at whatever is tied up."), 0); return; }
		if (Fx) Fx->Play2D(TEXT("RopeCut"), .5f);
	}
	else if (K == TEXT("Melee"))
	{
		RopeStyle = uint8((RopeStyle + 1) % ATCRope::Styles().Num());
		ClientNote_Implementation(ATCRope::Styles()[RopeStyle].Name, 0);
		if (Fx) Fx->Play2D(TEXT("Tick"), .3f, 1.1f);
	}
	else if (K == TEXT("Physics"))
	{
		ATCBuildable* L = Cast<ATCBuildable>(RopeLook.End.Actor);
		if (!L) { ClientNote_Implementation(TEXT("Point at an object to loosen or fix it."), 0); return; }
		const bool bFree = !L->bLoose;
		ServerMoveObject(L, L->GetActorTransform(), true, bFree);
		ClientNote_Implementation(bFree ? TEXT("Loose: it can be moved now") : TEXT("Fixed in place"), 0);
		if (Fx) Fx->Play2D(TEXT("Tick"), .3f, 1.1f);
	}
}

// ------------------------------------------------------------------ server side
void ATCCharacter::ServerRope_Implementation(FTCRopeEnd E, uint8 Style, float Slack)
{
	const FTCWeaponDef* W = Weapon();
	if (bDown || Vehicle || !W || W->Kind != ETCWeaponKind::Rope || E.Kind == ETCRopeEnd::Hand) return;
	if (E.Kind != ETCRopeEnd::World && E.Kind != ETCRopeEnd::Troll && !IsValid(E.Actor)) return;
	if (E.Actor == this) return;
	ATCRope* R = ATCRope::PendingOf(this);
	if (!R)
	{
		FTCRopeEnd H;
		H.Kind = ETCRopeEnd::Hand;
		H.Actor = this;
		R = ATCRope::Tie(GetWorld(), E, H, 0.f, Style, this);
		if (!R) { ClientNote(FString::Printf(TEXT("There are %d ropes in this world already. Cut some first."), ATCRope::Most), 1); return; }
		if (!Reach(R->Spot(0), ATCRope::Reach + 600.f)) { R->Destroy(); return; }
	}
	else
	{
		if (E.Same(R->A)) return;
		R->Attach(E, FMath::Clamp(Slack, 0.f, 3000.f));
		if (!Reach(R->Spot(1), ATCRope::Reach + 600.f)) { R->Destroy(); return; }
	}
	if (ATCNpc* N = Cast<ATCNpc>(E.Actor))
	{
		static const TCHAR* L[] = {TEXT("Director? What is the rope for?"), TEXT("Hey! I was going somewhere."), TEXT("Is this in my contract?"), TEXT("Careful, that itches."), TEXT("I am sure there is a good reason for this."), TEXT("Right. Tied up. Great.")};
		if (!N->IsBusyFighting()) N->Say(L[FMath::RandRange(0, UE_ARRAY_COUNT(L) - 1)], 3.5f);
	}
}

void ATCCharacter::ServerRopeSelf_Implementation(float Slack)
{
	ATCRope* R = ATCRope::PendingOf(this);
	if (!R) return;
	FTCRopeEnd E;
	E.Kind = ETCRopeEnd::Person;
	E.Actor = this;
	R->Attach(E, FMath::Clamp(Slack, 0.f, 3000.f));
	ClientNote(TEXT("Tied to you. Hold the right button to wind it in."), 0);
}

void ATCCharacter::ServerRopeDrop_Implementation() { if (ATCRope* R = ATCRope::PendingOf(this)) R->Cut(); }
void ATCCharacter::ServerRopeCut_Implementation(ATCRope* R) { if (IsValid(R) && (Reach(R->Spot(0), 13000.f) || Reach(R->Spot(1), 13000.f))) R->Cut(); }
void ATCCharacter::ServerRopeFree_Implementation(AActor* On, uint32 Troll)
{
	const TArray<ATCRope*> L = ATCRope::All(this);
	for (ATCRope* R : L) if (R->On(On, Troll)) R->Cut();
}
void ATCCharacter::ServerRopeLength_Implementation(ATCRope* R, float L) { if (IsValid(R) && !R->Pending() && !R->CutKind && (Reach(R->Spot(0), 13000.f) || Reach(R->Spot(1), 13000.f))) R->SetLength(L); }

// ------------------------------------------------------------------ being tied up
void ATCCharacter::OnMoved(float Dt, FVector, FVector)
{
	const TArray<ATCRope*>& All = ATCRope::All(this);
	if (!All.Num() || GetLocalRole() == ROLE_SimulatedProxy || Vehicle || Sit.b || bDown || Dt <= 0.f) return;
	UCharacterMovementComponent* M = GetCharacterMovement();
	for (const ATCRope* R : All)
	{
		if (R->Pending() || !R->On(this)) continue;
		FVector Mine, Other, Tow;
		float Share;
		if (!R->Strain(this, 0, Mine, Other, Share, Tow)) continue;
		const FVector D = Other - Mine;
		const double L = D.Size();
		if (L < 1.0) continue;
		const FVector N = D / L;
		const double Over = FMath::Min((L - R->Length) * Share, 9000.0 * Dt);
		if (M->IsMovingOnGround() && N.Z > .2 && Over * N.Z > .7) M->SetMovementMode(MOVE_Falling);
		const FVector Step = M->IsMovingOnGround() ? FVector(N.X, N.Y, 0) * Over : N * Over;
		FHitResult H;
		M->SafeMoveUpdatedComponent(Step, GetCapsuleComponent()->GetComponentQuat(), true, H);
		if (H.IsValidBlockingHit())
		{
			// along the wall instead of through it
			const FVector Rest = Step * (1.f - H.Time), Along = Rest - H.Normal * (Rest | H.Normal);
			M->SafeMoveUpdatedComponent(Along, GetCapsuleComponent()->GetComponentQuat(), true, H);
		}
		// never away from the other end faster than it comes along: this makes a pendulum out of a fall
		const double Vn = M->Velocity | N, Need = FMath::Clamp((Tow | N) * Share, 0.0, 6000.0);
		if (Vn < Need) M->Velocity += N * (Need - Vn);
	}
}
