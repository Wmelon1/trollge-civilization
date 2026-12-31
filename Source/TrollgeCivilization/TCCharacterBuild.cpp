#include "TCCharacter.h"
#include "TCBuildable.h"
#include "TCCatalog.h"
#include "TCFx.h"
#include "TCGameState.h"
#include "TCOffice.h"
#include "TCPlayerController.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	/** Half extents and centre of a rotated mesh box around its pivot. */
	void RotatedBox(const FBox& B, const FQuat& Q, FVector& Min, FVector& Max)
	{
		Min = FVector(1e9);
		Max = FVector(-1e9);
		for (int32 i = 0; i < 8; ++i)
		{
			const FVector P = Q.RotateVector(FVector(i & 1 ? B.Max.X : B.Min.X, i & 2 ? B.Max.Y : B.Min.Y, i & 4 ? B.Max.Z : B.Min.Z));
			Min = Min.ComponentMin(P);
			Max = Max.ComponentMax(P);
		}
	}
	FTCStock CostOf(const FTCObjectDef& D, const ATCGameState* GS)
	{
		const float K = GS && GS->HasTech(TEXT("eng_logistics")) ? .85f : 1.f;
		return FTCStock::Make(D.Money, 0, 0, 0, D.Materials * K);
	}
}

void ATCCharacter::BuildSelect(FName Id)
{
	Build.Id = Id;
	Build.Held.Reset();
	Build.Pitch = Build.Roll = 0.f;
	{
		// new things face the player, guns face where the player looks
		const FTCObjectDef* D = TCCat::Object(Id);
		const bool bGun = D && (D->Func == ETCFunc::Turret || D->Func == ETCFunc::FlameTurret || D->Func == ETCFunc::Searchlight);
		Build.Yaw = FRotator::NormalizeAxis(FMath::RoundToFloat(GetControlRotation().Yaw / 90.f) * 90.f + (bGun ? 0.f : 180.f));
	}
	// take the tool out if it is somewhere in the bag
	for (int32 i = 0; i < Bag.Num(); ++i) if (Bag[i].Id == TEXT("Manipulator") && i != Held) { const FName Keep = Id; Select(i); Build.Id = Keep; }
}

void ATCCharacter::BuildWheel(float V, bool bShift)
{
	if (Build.Held.IsValid() && !Build.bGrid) { Build.Dist = FMath::Clamp(Build.Dist + V * 60.f, 180.f, 5000.f); return; }
	const float Step = bShift ? 5.f : Build.bGrid ? 45.f : 15.f;
	Build.Yaw = FRotator::NormalizeAxis(Build.Yaw + V * Step);
	if (UTCFx* Fx = UTCFx::Get(this)) Fx->Play2D(TEXT("Tick"), .25f, 1.f);
}

void ATCCharacter::BuildKey(FName A)
{
	UTCFx* Fx = UTCFx::Get(this);
	ATCBuildable* L = Build.Look.Get();
	ATCOffice* Of = L ? nullptr : Build.Piece && Build.Id.IsNone() ? Build.PieceOf.Get() : nullptr;
	if (A == TEXT("Reload")) Build.Yaw = FRotator::NormalizeAxis(Build.Yaw + (Build.bGrid ? 90.f : 45.f));
	else if (A == TEXT("Tilt")) Build.Pitch = FRotator::NormalizeAxis(Build.Pitch + (Build.bGrid ? 90.f : 15.f));
	else if (A == TEXT("Grid")) { Build.bGrid = !Build.bGrid; ClientNote_Implementation(Build.bGrid ? TEXT("Grid on") : TEXT("Free placement"), 0); }
	else if (A == TEXT("Physics"))
	{
		if (L && Build.Id.IsNone()) { const bool bFree = !L->bLoose; ServerMoveObject(L, L->GetActorTransform(), true, bFree); ClientNote_Implementation(bFree ? TEXT("Physics on") : TEXT("Frozen"), 0); }
		else if (Of) { ServerTakePiece(Of, Build.Piece, 1); ClientNote_Implementation(TEXT("Physics on"), 0); }
		else { Build.bPhysics = !Build.bPhysics; ClientNote_Implementation(Build.bPhysics ? TEXT("New parts are loose") : TEXT("New parts are frozen"), 0); }
	}
	else if (A == TEXT("Copy"))
	{
		if (L) { Build.Id = L->Id; Build.Finish = L->Finish; const FRotator R = L->GetActorRotation(); Build.Yaw = R.Yaw; Build.Pitch = R.Pitch; Build.Roll = R.Roll; ClientNote_Implementation(FString::Printf(TEXT("Copied %s"), L->Def ? L->Def->Name : TEXT("part")), 0); }
		else if (Of) if (const FTCPiece* P = Of->Plan.Pieces.FindByPredicate([this](const FTCPiece& Q) { return Q.Key == Build.Piece; })) { Build.Id = TCCat::ByMesh(P->Mesh); Build.Yaw = P->T.Rotator().Yaw; Build.Pitch = Build.Roll = 0.f; ClientNote_Implementation(FString::Printf(TEXT("Copied %s"), *Build.PieceName), 0); }
	}
	else if (A == TEXT("Delete"))
	{
		if (L) { ServerRemove(L); Build.Look.Reset(); if (Fx) Fx->Play2D(TEXT("Zap"), .4f, 1.2f); }
		else if (Of) { ServerTakePiece(Of, Build.Piece, 2); Build.Piece = 0; if (Fx) Fx->Play2D(TEXT("Zap"), .4f, 1.2f); }
		else Build.Id = NAME_None;
	}
	else if (A == TEXT("Melee"))
	{
		const int32 N = TCCat::Finishes().Num();
		Build.Finish = uint8((Build.Finish + 1) % (N + 1));
		ClientNote_Implementation(FString::Printf(TEXT("Finish: %s"), Build.Finish ? TCCat::Finishes()[Build.Finish - 1].Key : TEXT("Default")), 0);
		if (L && Build.Id.IsNone()) ServerFinish(L, Build.Finish);
	}
	if (Fx) Fx->Play2D(TEXT("Tick"), .3f, 1.1f);
}

FTransform ATCCharacter::SnapGhost(const FVector& Hit, const FVector& N, AActor* On)
{
	const ATCBuildable* H = Build.Held.Get();
	const FTCObjectDef* D = H ? H->Def : TCCat::Object(Build.Id);
	const UStaticMesh* M = D ? TCCat::Mesh(D->Mesh) : nullptr;
	if (!M) return FTransform(Hit);
	// what hangs on a wall faces away from it
	bool bHangs = false;
	for (const TCHAR* K : {TEXT("_Poster"), TEXT("_Clock"), TEXT("_Whiteboard"), TEXT("_WallScreen"), TEXT("_Extinguisher")}) bHangs |= D->Mesh.Contains(K);
	if (bHangs && FMath::Abs(N.Z) < .3f) { Build.Yaw = float(FMath::RoundToDouble(N.Rotation().Yaw)); Build.Pitch = Build.Roll = 0.f; }
	const FQuat Q = (FQuat(FRotator(0, Build.Yaw, 0)) * FQuat(FRotator(Build.Pitch, 0, 0)) * FQuat(FRotator(0, 0, Build.Roll))).GetNormalized();
	FVector Mn, Mx;
	const FVector Sz = H ? H->GetActorScale3D() : FVector::OneVector;
	const FBox Bx = M->GetBoundingBox();
	RotatedBox(FBox(Bx.Min * Sz, Bx.Max * Sz), Q, Mn, Mx);
	const ATCOffice* O = ATCOffice::Closest(this, Hit);
	const FVector Org = O ? O->GetActorLocation() : FVector::ZeroVector;
	FVector P = Hit;
	const bool bUp = N.Z > .7f, bDownN = N.Z < -.7f;
	if (bUp) P.Z -= Mn.Z;
	else if (bDownN) P.Z -= Mx.Z;
	else
	{
		// lean against the side of whatever is there
		P.X += N.X > .5f ? -Mn.X : N.X < -.5f ? -Mx.X : -(Mn.X + Mx.X) * .5;
		P.Y += N.Y > .5f ? -Mn.Y : N.Y < -.5f ? -Mx.Y : -(Mn.Y + Mx.Y) * .5;
		P.Z -= (Mn.Z + Mx.Z) * .5;
	}
	if (Build.bGrid)
	{
		const float S = Build.Step > 0 ? Build.Step : D->Snap;
		// align edges, not pivots, so parts of any size meet cleanly
		auto Snap = [S](double V, double Lo) { return FMath::RoundToDouble((V + Lo) / S) * S - Lo; };
		if (D->bPivot)
		{
			P.X = FMath::GridSnap(P.X - Org.X, double(S)) + Org.X;
			P.Y = FMath::GridSnap(P.Y - Org.Y, double(S)) + Org.Y;
		}
		else
		{
			P.X = Snap(P.X - Org.X, Mn.X) + Org.X;
			P.Y = Snap(P.Y - Org.Y, Mn.Y) + Org.Y;
		}
		if (!bUp)
		{
			const double Base = On && Cast<ATCBuildable>(On) ? On->GetComponentsBoundingBox().Min.Z : Org.Z + (O ? O->Plan.RoofZ : 0.f);
			P.Z = FMath::RoundToDouble((P.Z + Mn.Z - Base) / 25.0) * 25.0 + Base - Mn.Z;
		}
	}
	return FTransform(Q, P);
}

void ATCCharacter::GrabObject(ATCBuildable* Hd, const FVector& At)
{
	Build.Held = Hd;
	Build.Ghost = Hd->GetActorTransform();
	Build.Dist = FMath::Max(200.f, float(FVector::Dist(AimFrom(), At)));
	Build.HeldOffset = FTransform(Hd->GetActorQuat().UnrotateVector(At - Hd->GetActorLocation()));
	const FRotator R = Hd->GetActorRotation();
	Build.Yaw = R.Yaw; Build.Pitch = R.Pitch; Build.Roll = R.Roll;
	ServerMoveObject(Hd, Build.Ghost, false, false);
	if (UTCFx* Fx = UTCFx::Get(this)) Fx->Play2D(TEXT("Grab"), .5f);
}

void ATCCharacter::TickBuild(float Dt)
{
	// a piece of furniture arrived from the server: into the beam with it, or straight back when nobody pulls any more
	if (Handed && WasHanded.Get() != Handed)
	{
		WasHanded = Handed;
		if (!Build.Held.IsValid() && bTrigger && Build.Asked > 0.f) GrabObject(Handed, Build.GrabAt);
		else ServerMoveObject(Handed, Handed->GetActorTransform(), true, false);
		Build.Asked = 0.f;
	}
	Build.Asked = FMath::Max(0.f, Build.Asked - Dt);
	const FTCWeaponDef* W = Weapon();
	const bool bTool = W && W->Kind == ETCWeaponKind::Manipulator && !Vehicle && !(PC() && PC()->UiOpen());
	if (!bTool)
	{
		if (Ghost->IsVisible()) { Ghost->SetVisibility(false); GhostHead->SetVisibility(false); }
		if (Build.Held.IsValid()) { ServerMoveObject(Build.Held.Get(), Build.Ghost, true, false); Build.Held.Reset(); }
		Build.Look.Reset();
		Build.Piece = 0;
		return;
	}
	const ATCGameState* GS = ATCGameState::Get(this);
	const FVector A = AimFrom(), F = AimDir();
	FHitResult H;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(BuildAim), false, this);
	ATCBuildable* Hd = Build.Held.Get();
	if (Hd) Q.AddIgnoredActor(Hd);
	const bool b = GetWorld()->LineTraceSingleByChannel(H, A, A + F * 6000.f, ECC_GameTraceChannel3, Q);
	UTCFx* Fx = UTCFx::Get(this);

	if (Hd)
	{
		// carrying: on the grid it slides over surfaces, free it hangs in the beam
		FTransform T;
		if (Build.bGrid && b) T = SnapGhost(H.ImpactPoint, H.ImpactNormal, H.GetActor());
		else
		{
			const FQuat R = (FQuat(FRotator(0, Build.Yaw, 0)) * FQuat(FRotator(Build.Pitch, 0, 0)) * FQuat(FRotator(0, 0, Build.Roll))).GetNormalized();
			T = FTransform(R, A + F * Build.Dist - R.RotateVector(Build.HeldOffset.GetLocation()));
		}
		const float K = FMath::Min(1.f, Dt * 16.f);
		Build.Ghost = FTransform(FQuat::Slerp(Build.Ghost.GetRotation(), T.GetRotation(), K), FMath::Lerp(Build.Ghost.GetLocation(), T.GetLocation(), K));
		Hd->SetActorLocationAndRotation(Build.Ghost.GetLocation(), Build.Ghost.GetRotation(), false, nullptr, ETeleportType::TeleportPhysics);
		HoldSync -= Dt;
		if (HoldSync <= 0.f && !HasAuthority()) { HoldSync = .07f; ServerMoveObject(Hd, Build.Ghost, false, false); }
		if (Fx) Fx->Beam(Muzzle(), Hd->TCAimPoint(), FLinearColor(.15f, .75f, 1.f) * 1.4f, 2.2f, .02f);
		if (!bTrigger)
		{
			ServerMoveObject(Hd, T, true, bAlt ? true : Build.bPhysics);
			Build.Held.Reset();
			if (Fx) Fx->Play2D(TEXT("Place"), .5f);
		}
		return;
	}

	Build.Look = b ? Cast<ATCBuildable>(H.GetActor()) : nullptr;
	Build.Piece = 0;
	if (Build.Id.IsNone() && !Build.Look.IsValid())
	{
		// furniture is part of its office until somebody takes it; rugs, chairs and posters cannot be hit by a ray at all
		const FVector Mid = b ? FVector(H.ImpactPoint) : A + F * 1500.f;
		if (ATCOffice* O = ATCOffice::Closest(this, Mid, 16000.f))
		{
			ATCBuildable* Loose = nullptr;
			Build.Piece = O->PickPiece(A, F, b ? &H : nullptr, Build.PieceName, Loose);
			Build.PieceOf = O;
			if (Loose) Build.Look = Loose;
		}
	}
	const FTCObjectDef* D = TCCat::Object(Build.Id);
	if (!D)
	{
		if (Ghost->IsVisible()) { Ghost->SetVisibility(false); GhostHead->SetVisibility(false); }
		if (bTrigger && bFresh && Build.Look.IsValid())
		{
			bFresh = false;
			Hd = Build.Look.Get();
			GrabObject(Hd, b && H.GetActor() == Hd ? FVector(H.ImpactPoint) : Hd->TCAimPoint());
		}
		else if (bTrigger && bFresh && Build.Piece && Build.PieceOf.IsValid())
		{
			bFresh = false;
			Build.Asked = 2.f;
			const FTCPiece* P = Build.PieceOf->Plan.Pieces.FindByPredicate([this](const FTCPiece& Q) { return Q.Key == Build.Piece; });
			Build.GrabAt = b ? FVector(H.ImpactPoint) : Build.PieceOf->ToWorld(P ? P->T.GetLocation() : FVector::ZeroVector);
			if (P && FVector::DistSquared(Build.GrabAt, Build.PieceOf->ToWorld(P->T.GetLocation())) > FMath::Square(500.0)) Build.GrabAt = Build.PieceOf->ToWorld(P->T.GetLocation());
			ServerTakePiece(Build.PieceOf.Get(), Build.Piece, 0);
		}
		return;
	}
	// ---- placing something new
	if (bAlt) { Build.Id = NAME_None; bAlt = false; return; }
	if (GhostId != Build.Id)
	{
		GhostId = Build.Id;
		UStaticMesh* M = TCCat::Mesh(D->Mesh);
		Ghost->SetStaticMesh(M);
		const bool bHead = D->Func == ETCFunc::Turret || D->Func == ETCFunc::FlameTurret || D->Func == ETCFunc::Searchlight || D->Func == ETCFunc::Wind || D->Id == TEXT("Artillery");
		GhostHead->SetStaticMesh(bHead ? TCCat::Mesh(D->Mesh + TEXT("_Head")) : nullptr);
		if (const UStaticMeshSocket* S = M ? M->FindSocket(TEXT("Head")) : nullptr) GhostHead->SetRelativeLocation(S->RelativeLocation);
		bGhostOk = false;
		if (UMaterialInterface* G = TCCat::Material(TEXT("M_Ghost")))
		{
			UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(G, this);
			for (UStaticMeshComponent* C : {Ghost.Get(), GhostHead.Get()}) for (int32 i = 0; i < C->GetNumMaterials(); ++i) C->SetMaterial(i, MID);
			MID->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.f, .15f, .08f));
		}
	}
	Build.Problem.Empty();
	const FVector P = b ? FVector(H.ImpactPoint) : A + F * 900.f;
	Build.Ghost = SnapGhost(P, b ? FVector(H.ImpactNormal) : FVector::UpVector, H.GetActor());
	const ATCOffice* HQ = GS->HQ();
	if (!b) Build.Problem = TEXT("Aim at a surface");
	else if (!GS->HasTech(D->Tech)) { const FTCTechDef* T = TCCat::Tech(D->Tech); Build.Problem = FString::Printf(TEXT("Research needed: %s"), T ? T->Name : TEXT("?")); }
	else if (HQ && !GS->Rules.bCreative && FVector::DistSquared2D(P, HQ->GetActorLocation()) > FMath::Square(16000.f)) Build.Problem = TEXT("Too far from the office");
	else if (HQ && !GS->Rules.bCreative && !HQ->Stock.Covers(CostOf(*D, GS))) Build.Problem = TEXT("Not enough materials or money");
	Build.bValid = Build.Problem.IsEmpty();
	if (bGhostOk != Build.bValid)
	{
		bGhostOk = Build.bValid;
		if (UMaterialInstanceDynamic* MID = Cast<UMaterialInstanceDynamic>(Ghost->GetMaterial(0))) MID->SetVectorParameterValue(TEXT("Color"), bGhostOk ? FLinearColor(.1f, .8f, 1.f) : FLinearColor(1.f, .15f, .08f));
	}
	Ghost->SetWorldTransform(Build.Ghost);
	Ghost->SetVisibility(true);
	GhostHead->SetVisibility(GhostHead->GetStaticMesh() != nullptr);
	if (Fx && b) Fx->Beam(Muzzle(), Build.Ghost.GetLocation() + FVector(0, 0, 30), (bGhostOk ? FLinearColor(.1f, .7f, 1.f) : FLinearColor(1.f, .15f, .08f)) * .5f, 1.2f, .02f);
	if (bTrigger && bFresh)
	{
		bFresh = false;
		if (Build.bValid)
		{
			ServerPlace(Build.Id, Build.Ghost, Build.Finish, Build.bPhysics);
			RecoilV += FVector(-40, 0, 6);
			if (Fx) { Fx->Play2D(TEXT("Place"), .55f, TC::Rnd(.95f, 1.05f)); Fx->Ring(Build.Ghost.GetLocation() + FVector(0, 0, 10), 160.f, .3f, FLinearColor(.1f, .7f, 1.f) * 2.f); }
		}
		else { ClientNote_Implementation(Build.Problem, 1); if (Fx) Fx->Play2D(TEXT("Deny"), .4f); }
	}
}

// ------------------------------------------------------------------ server side
void ATCCharacter::ServerPlace_Implementation(FName Id, const FTransform& T, uint8 Finish, bool bLoose)
{
	const FTCObjectDef* D = TCCat::Object(Id);
	ATCGameState* GS = ATCGameState::Get(this);
	ATCOffice* O = GS->HQ();
	if (!D || !O || !GS->HasTech(D->Tech) || !Reach(T.GetLocation(), 7000.f)) return;
	if (!GS->Rules.bCreative && !O->Spend(CostOf(*D, GS), ETCMoney::Objects)) { ClientNote(TEXT("Not enough materials or money"), 1); return; }
	// objects near another inhabited office work for that office's roof too, but belong to us
	ATCBuildable::Place(GetWorld(), Id, FTransform(T.GetRotation(), T.GetLocation()), Finish, O, bLoose);
}

void ATCCharacter::ServerMoveObject_Implementation(ATCBuildable* B, const FTransform& T, bool bDrop, bool bLoose)
{
	if (!B || !Reach(T.GetLocation(), 8000.f)) return;
	B->bHeld = !bDrop;
	B->SetLoose(false);
	B->SetActorLocationAndRotation(T.GetLocation(), T.GetRotation(), false, nullptr, ETeleportType::TeleportPhysics);
	if (bDrop) { B->MoveTo(T); B->SetLoose(bLoose); }
}

void ATCCharacter::ServerTakePiece_Implementation(ATCOffice* O, uint32 Key, uint8 How)
{
	const FTCPiece* P = O ? O->Plan.Pieces.FindByPredicate([Key](const FTCPiece& Q) { return Q.Key == Key; }) : nullptr;
	if (!P || !Key || bDown || !Reach(O->ToWorld(P->T.GetLocation()), 8000.f)) return;
	ATCBuildable* B = O->TakePiece(Key);
	if (!B) return;
	if (How == 2) { B->Destroy(); return; }
	if (How == 1) { B->SetLoose(true); return; }
	B->bHeld = true;
	B->SetLoose(false);
	Handed = B;
	ForceNetUpdate();
}

void ATCCharacter::ServerRemove_Implementation(ATCBuildable* B) { if (B && Reach(B->GetActorLocation(), 8000.f)) B->TakeApart(true); }
void ATCCharacter::ServerFinish_Implementation(ATCBuildable* B, uint8 F) { if (B && Reach(B->GetActorLocation(), 8000.f)) B->SetFinish(F); }
