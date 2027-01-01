#include "TCRope.h"
#include "TCBuildable.h"
#include "TCCatalog.h"
#include "TCCharacter.h"
#include "TCFx.h"
#include "TCGameState.h"
#include "TCNpc.h"
#include "TCSoldier.h"
#include "TCOffice.h"
#include "TCTerrain.h"
#include "TCTrollge.h"
#include "TCVehicle.h"
#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Net/UnrealNetwork.h"
#include "PhysicsEngine/PhysicsConstraintComponent.h"

namespace
{
	TMap<TWeakObjectPtr<const UWorld>, TArray<ATCRope*>> GRopes;
	/** Knot models: 0 none, 1 bolted ring, 2 loop round a body, 3 grapple in flight. */
	const TCHAR* KnotMesh[] = {TEXT(""), TEXT("Weapons/SM_Prj_RopeAnchor"), TEXT("Weapons/SM_Prj_RopeLoop"), TEXT("Weapons/SM_Prj_RopeHook")};

	double TrollTie(const FTCTroll& T) { return ATCTrollgeManager::BodyHeight(T.Phase) * (T.Phase == ETCPhase::Tangled ? .46 : .58); }
	float TrollMass(ETCPhase P) { return P == ETCPhase::Tangled ? 2600.f : P == ETCPhase::Hostile ? 110.f : 80.f; }
}

const TArray<ATCRope::FStyle>& ATCRope::Styles()
{
	static const TArray<FStyle> S = {
		{TEXT("Hemp rope"), TEXT("Weapons/SM_Prj_RopeBit0"), TEXT("MI_Rope"), 3.1f},
		{TEXT("Steel cable"), TEXT("Weapons/SM_Prj_RopeBit1"), TEXT("MI_Metal"), 2.4f},
		{TEXT("Climbing rope"), TEXT("Weapons/SM_Prj_RopeBit2"), TEXT("MI_RopeOrange"), 2.8f},
		{TEXT("Light line"), TEXT("Weapons/SM_Prj_RopeBit3"), TEXT("MI_EmitCyan"), 2.1f}};
	return S;
}

ATCRope::ATCRope()
{
	bReplicates = true;
	bAlwaysRelevant = true;                                          // the actor itself stays at the origin, only its line is somewhere
	SetNetUpdateFrequency(20.f);
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;                  // after everybody has moved and the view is known
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Bits = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Bits"));
	Bits->SetupAttachment(RootComponent);
	Bits->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Bits->SetCanEverAffectNavigation(false);
	Bits->SetMobility(EComponentMobility::Movable);
	Bits->bAffectDistanceFieldLighting = false;
	Bits->bVisibleInRayTracing = false;
	Bits->SetHasPerInstancePrevTransforms(true);                       // motion data: without it the image smoothing wipes a swinging rope away
	for (int32 i = 0; i < 2; ++i)
	{
		Knots[i] = CreateDefaultSubobject<UStaticMeshComponent>(i ? TEXT("Knot1") : TEXT("Knot0"));
		Knots[i]->SetupAttachment(RootComponent);
		Knots[i]->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Knots[i]->SetCanEverAffectNavigation(false);
		Knots[i]->SetVisibility(false);
	}
	Post = CreateDefaultSubobject<USphereComponent>(TEXT("Post"));
	Post->SetupAttachment(RootComponent);
	Post->InitSphereRadius(4.f);
	Post->SetCollisionResponseToAllChannels(ECR_Ignore);
	Post->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Post->SetCanEverAffectNavigation(false);
	Post->SetHiddenInGame(true);
}

void ATCRope::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ATCRope, A);
	DOREPLIFETIME(ATCRope, B);
	DOREPLIFETIME(ATCRope, Length);
	DOREPLIFETIME(ATCRope, Style);
	DOREPLIFETIME(ATCRope, CutKind);
	DOREPLIFETIME(ATCRope, By);
}

void ATCRope::BeginPlay()
{
	Super::BeginPlay();
	GRopes.FindOrAdd(GetWorld()).AddUnique(this);
	if (Pending()) { bPendingWas = true; Fly(0); }
	OnRep_Ends();
}

void ATCRope::EndPlay(const EEndPlayReason::Type Reason)
{
	if (TArray<ATCRope*>* L = GRopes.Find(GetWorld())) L->Remove(this);
	Super::EndPlay(Reason);
}

const TArray<ATCRope*>& ATCRope::All(const UObject* Ctx)
{
	static const TArray<ATCRope*> None;
	const TArray<ATCRope*>* L = Ctx ? GRopes.Find(Ctx->GetWorld()) : nullptr;
	return L ? *L : None;
}

bool ATCRope::On(const AActor* X, uint32 Troll) const
{
	if (CutKind) return false;
	for (const FTCRopeEnd* E : {&A, &B}) if (E->Kind != ETCRopeEnd::Hand && (X ? E->Actor == X : (E->Kind == ETCRopeEnd::Troll && Troll && E->Troll == Troll))) return true;
	return false;
}

int32 ATCRope::CountOn(const UObject* Ctx, const AActor* X, uint32 Troll)
{
	int32 N = 0;
	for (const ATCRope* R : All(Ctx)) N += R->On(X, Troll);
	return N;
}

ATCRope* ATCRope::PendingOf(const ATCCharacter* C)
{
	for (ATCRope* R : All(C)) if (R->Pending() && !R->CutKind && R->B.Actor == C) return R;
	return nullptr;
}

float ATCRope::WeightOf(const AActor* P)
{
	const ATCNpc* N = Cast<ATCNpc>(P);
	return N && N->Look.Role == ETCRole::Supersoldier ? 260.f : 90.f;
}

// ------------------------------------------------------------------ the two ends
bool ATCRope::Valid(int32 I) const
{
	const FTCRopeEnd& E = End(I);
	switch (E.Kind)
	{
	case ETCRopeEnd::World: return true;
	case ETCRopeEnd::Troll:
	{
		const ATCTrollgeManager* TM = ATCTrollgeManager::Get(this);
		const FTCTroll* T = TM ? TM->At(TM->IndexOf(E.Troll)) : nullptr;
		return T && T->Hp > 0.f && T->State != ETCTrollState::Reforming;
	}
	case ETCRopeEnd::Person: if (const ATCNpc* N = Cast<ATCNpc>(E.Actor)) return IsValid(N) && !N->bDead; return IsValid(E.Actor);
	case ETCRopeEnd::Thing:
		if (const ATCBuildable* O = Cast<ATCBuildable>(E.Actor)) return IsValid(O) && (O->Hp > 0.f || !HasAuthority());
		if (const ATCVehicle* V = Cast<ATCVehicle>(E.Actor)) return IsValid(V) && (V->Hp > 0.f || !HasAuthority());
		return IsValid(E.Actor);
	default: return IsValid(E.Actor);
	}
}

FVector ATCRope::Spot(int32 I) const
{
	const FTCRopeEnd& E = End(I);
	switch (E.Kind)
	{
	case ETCRopeEnd::Troll:
	{
		const ATCTrollgeManager* TM = ATCTrollgeManager::Get(this);
		const FTCTroll* T = TM ? TM->At(TM->IndexOf(E.Troll)) : nullptr;
		return T ? FVector(T->P) + FVector(0, 0, TrollTie(*T)) : Was[I];
	}
	case ETCRopeEnd::Person:
		if (const ATCNpc* N = Cast<ATCNpc>(E.Actor)) return N->TiePoint();
		if (const ATCCharacter* C = Cast<ATCCharacter>(E.Actor)) return C->TiePoint();
		return Was[I];
	case ETCRopeEnd::Hand:
		if (const ATCCharacter* C = Cast<ATCCharacter>(E.Actor)) return C->IsLocallyControlled() ? C->Muzzle() : C->MuzzleTP();
		return Was[I];
	case ETCRopeEnd::Thing: return E.Actor ? E.Actor->GetActorTransform().TransformPositionNoScale(FVector(E.At)) : Was[I];
	default: return E.At;
	}
}

ATCRope::FBody ATCRope::Body(int32 I) const
{
	FBody X;
	const FTCRopeEnd& E = End(I);
	const AActor* Act = E.Actor;
	if (E.Kind == ETCRopeEnd::Person)
	{
		const ATCNpc* N = Cast<ATCNpc>(Act);
		const ATCCharacter* C = Cast<ATCCharacter>(Act);
		const ATCVehicle* V = N ? N->Vehicle.Get() : C ? C->Vehicle.Get() : nullptr;
		// whoever steers a drone stands on the ground: a rope on the pilot is no rope on the drone
		if (V && V->Id != TEXT("Drone")) Act = V;
		else { X.bWalks = true; X.Mass = WeightOf(Act); return X; }
	}
	if (E.Kind == ETCRopeEnd::Troll)
	{
		const ATCTrollgeManager* TM = ATCTrollgeManager::Get(this);
		const FTCTroll* T = TM ? TM->At(TM->IndexOf(E.Troll)) : nullptr;
		X.bWalks = true;
		X.Mass = T ? TrollMass(T->Phase) : 80.f;
		return X;
	}
	if (const ATCVehicle* V = Cast<ATCVehicle>(Act)) { X.Prim = V->Body; X.Mass = V->Def ? V->Def->Mass : 2000.f; }
	else if (const ATCBuildable* O = Cast<ATCBuildable>(Act)) { if (O->bLoose && !O->bHeld) { X.Prim = O->Mesh; X.Mass = FMath::Max(2.f, O->Mesh->CalculateMass()); } }
	return X;
}

bool ATCRope::Strain(const AActor* Who, uint32 Troll, FVector& Mine, FVector& Other, float& Share, FVector& Tow) const
{
	if (CutKind || Pending() || !Valid(0) || !Valid(1)) return false;
	const int32 Me = (Who ? A.Actor == Who : A.Troll == Troll && A.Kind == ETCRopeEnd::Troll) ? 0 : 1;
	Mine = Spot(Me);
	Other = Spot(1 - Me);
	if (FVector::DistSquared(Mine, Other) <= FMath::Square(double(Length))) return false;
	const FBody X = Body(Me), Y = Body(1 - Me);
	// a heavy body does not care who hangs on it, a light one comes along
	Share = Y.Mass <= 0.f || (!Y.bWalks && Y.Mass > X.Mass * 4.f) ? 1.f : Y.Mass / (Y.Mass + X.Mass);
	Tow = Speed[1 - Me];
	return true;
}

// ------------------------------------------------------------------ making and ending
ATCRope* ATCRope::Tie(UWorld* W, const FTCRopeEnd& InA, const FTCRopeEnd& InB, float InLength, uint8 InStyle, ATCCharacter* InBy)
{
	if (!W || All(W).Num() >= Most) return nullptr;
	ATCRope* R = W->SpawnActorDeferred<ATCRope>(StaticClass(), FTransform::Identity, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!R) return nullptr;
	R->A = InA;
	R->B = InB;
	R->Style = uint8(InStyle % Styles().Num());
	R->By = InBy;
	R->Length = InLength;
	R->FinishSpawning(FTransform::Identity);
	if (!R->Pending() && InLength <= 0.f) R->Length = FMath::Max(Shortest, float(R->Span()) + 8.f);
	return R;
}

void ATCRope::Attach(const FTCRopeEnd& E, float Slack)
{
	if (!Pending()) return;
	Was[1] = Spot(1);
	B = E;
	Length = FMath::Clamp(float(Span()) + 8.f + FMath::Max(0.f, Slack), Shortest, Longest);
	bWas = false;
	OnRep_Ends();
	ForceNetUpdate();
}

void ATCRope::Cut(bool bSnapped)
{
	if (CutKind) return;
	CutKind = bSnapped ? 2 : 1;
	Unbind();
	OnRep_Cut();
	ForceNetUpdate();
	SetLifeSpan(3.5f);
}

void ATCRope::SetLength(float L)
{
	// never far ahead of what the bodies can follow, or the joint would explode
	Length = FMath::Clamp(FMath::Max(L, float(Span()) - 45.f), Shortest, Longest);
}

void ATCRope::OnRep_Ends()
{
	if (Pending()) return;
	if (bPendingWas)
	{
		bPendingWas = false;
		if (B.Kind != ETCRopeEnd::Person || B.Actor != By) Fly(1);
	}
}

void ATCRope::OnRep_Cut()
{
	if (!CutKind) return;
	if (UTCFx* Fx = UTCFx::Get(this)) Fx->PlayAt(CutKind == 2 ? TEXT("RopeSnap") : TEXT("RopeCut"), (Spot(0) + Spot(1)) * .5, .7f, TC::Rnd(.93f, 1.07f), 4000.f);
	for (UStaticMeshComponent* K : {Knots[0].Get(), Knots[1].Get()}) K->SetVisibility(false);
}

// ------------------------------------------------------------------ physics (server)
void ATCRope::Unbind()
{
	if (Joint) { Joint->BreakConstraint(); Joint->DestroyComponent(); Joint = nullptr; }
	Bound[0] = Bound[1] = nullptr;
	BoundKind = 0;
	Post->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void ATCRope::Bind(const FBody& X, const FBody& Y)
{
	UPrimitiveComponent* P = X.Prim;
	UPrimitiveComponent* Q = Y.Prim;
	const FVector S0 = Spot(0), S1 = Spot(1);
	if (!P || !Q)
	{
		// a post stands in for whatever does not move by physics
		Post->SetWorldLocation(P ? S1 : S0, false, nullptr, ETeleportType::TeleportPhysics);
		Post->SetCollisionEnabled(ECollisionEnabled::PhysicsOnly);
		(P ? Q : P) = Post;
	}
	Joint = NewObject<UPhysicsConstraintComponent>(this);
	Joint->SetupAttachment(RootComponent);
	FConstraintInstance& I = Joint->ConstraintInstance;
	I.SetLinearXLimit(LCM_Limited, Length);
	I.SetLinearYLimit(LCM_Limited, Length);
	I.SetLinearZLimit(LCM_Limited, Length);
	I.SetAngularSwing1Limit(ACM_Free, 0);
	I.SetAngularSwing2Limit(ACM_Free, 0);
	I.SetAngularTwistLimit(ACM_Free, 0);
	I.SetDisableCollision(false);
	Joint->RegisterComponent();
	Joint->SetWorldLocation((S0 + S1) * .5);
	Joint->SetConstrainedComponents(P, NAME_None, Q, NAME_None);
	Joint->SetConstraintReferencePosition(EConstraintFrame::Frame1, P->GetComponentTransform().InverseTransformPositionNoScale(S0));
	Joint->SetConstraintReferencePosition(EConstraintFrame::Frame2, Q->GetComponentTransform().InverseTransformPositionNoScale(S1));
	BoundLength = Length;
	for (UPrimitiveComponent* C : {P, Q}) if (C != Post) C->WakeAllRigidBodies();
}

void ATCRope::Solve(float Dt)
{
	if (!Valid(0) || !Valid(1)) { Cut(false); return; }
	const FVector S0 = Spot(0), S1 = Spot(1);
	if (Pending())
	{
		const ATCCharacter* C = Cast<ATCCharacter>(B.Actor);
		const FTCWeaponDef* W = C ? C->Weapon() : nullptr;
		if (!C || C->bDown || C->Vehicle || !W || W->Kind != ETCWeaponKind::Rope) Cut(false);
		else if (FVector::DistSquared(S0, S1) > FMath::Square(double(Longest))) { const_cast<ATCCharacter*>(C)->ClientNote(TEXT("The rope is not that long."), 1); Cut(false); }
		return;
	}
	const FBody X = Body(0), Y = Body(1);
	const FVector D = S1 - S0;
	const double L = D.Size();

	// ---- solid bodies: a joint that lets go of nothing beyond the length of the rope
	auto Moves = [](const FBody& Me, const FBody& O) { return Me.Prim && (!O.bWalks || Me.Mass <= O.Mass * 4.f); };
	const bool bX = Moves(X, Y), bY = Moves(Y, X);
	const int32 Kind = X.Prim == Y.Prim ? 0 : (bX ? 1 : 0) | (bY ? 2 : 0);
	if (Kind != BoundKind || (Kind & 1 && Bound[0] != X.Prim) || (Kind & 2 && Bound[1] != Y.Prim))
	{
		Unbind();
		if (Kind)
		{
			FBody P = X, Q = Y;
			if (!bX) P.Prim = nullptr;
			if (!bY) Q.Prim = nullptr;
			Bind(P, Q);
			Bound[0] = P.Prim;
			Bound[1] = Q.Prim;
			BoundKind = Kind;
		}
	}
	if (Joint)
	{
		if (Kind != 3) Post->SetWorldLocation(bX ? S1 : S0);
		if (FMath::Abs(BoundLength - Length) > .5f)
		{
			BoundLength = Length;
			Joint->ConstraintInstance.SetLinearLimitSize(Length);
			for (const TWeakObjectPtr<UPrimitiveComponent>& C : Bound) if (C.IsValid()) C->WakeAllRigidBodies();
		}
		if (L > Length - 2.f && (X.bWalks || Y.bWalks)) for (const TWeakObjectPtr<UPrimitiveComponent>& C : Bound) if (C.IsValid()) C->WakeAllRigidBodies();
	}

	// ---- everybody on legs; Directors do it in their own movement, so it feels right for them, too
	if (L > Length && L > 1.0)
	{
		const FVector N = D / L;
		for (int32 E = 0; E < 2; ++E)
		{
			const FTCRopeEnd& Q = End(E);
			if (!(E ? Y : X).bWalks) continue;
			FVector Mine, Other, Tow;
			float Share;
			if (!Strain(Q.Kind == ETCRopeEnd::Troll ? nullptr : Q.Actor.Get(), Q.Troll, Mine, Other, Share, Tow)) continue;
			const FVector Pull = N * (E ? -1.0 : 1.0);
			if (ATCNpc* P = Cast<ATCNpc>(Q.Actor)) P->RopePull(Pull * (L - Length) * Share, Pull, Dt);
			else if (Q.Kind == ETCRopeEnd::Troll) if (ATCTrollgeManager* TM = ATCTrollgeManager::Get(this)) TM->RopePull(Q.Troll, Pull * (L - Length) * Share, Pull, Dt);
		}
	}
	// ---- torn apart, or what it was bolted to is gone
	Torn = L > Length * 1.5 + 500.0 ? Torn + Dt : 0.f;
	if (Torn > 1.2f) { Cut(true); return; }
	Check -= Dt;
	if (Check <= 0.f)
	{
		Check = TC::Rnd(1.6f, 2.4f);
		for (const FTCRopeEnd* E : {&A, &B})
		{
			if (E->Kind != ETCRopeEnd::World) continue;
			FCollisionQueryParams Q(SCENE_QUERY_STAT(RopePost), false, this);
			FHitResult H;
			const FVector U = E->At + E->Out * 25.0, V = E->At - E->Out * 25.0;
			const FCollisionShape Ball = FCollisionShape::MakeSphere(9.f);
			if (!GetWorld()->SweepSingleByChannel(H, U, V, FQuat::Identity, ECC_GameTraceChannel3, Ball, Q) && !GetWorld()->SweepSingleByChannel(H, U, V, FQuat::Identity, ECC_GameTraceChannel2, Ball, Q)) { Cut(false); return; }
		}
	}
}

// ------------------------------------------------------------------ frame
void ATCRope::Tick(float Dt)
{
	Super::Tick(Dt);
	if (Dt <= 0.f) return;
	const FVector S[2] = {Spot(0), Spot(1)};
	for (int32 i = 0; i < 2; ++i)
	{
		const FVector V = bWas ? (S[i] - Was[i]) / Dt : FVector::ZeroVector;
		Speed[i] = FMath::Lerp(Speed[i], V.GetClampedToMaxSize(9000.0), FMath::Min(1.f, Dt * 14.f));
		Was[i] = S[i];
	}
	bWas = true;
	if (HasAuthority() && !CutKind) Solve(Dt);
	if (GetNetMode() != NM_DedicatedServer) Draw(Dt);
}

void ATCRope::Fly(int32 E)
{
	const ATCCharacter* C = By;
	if (!C || GetNetMode() == NM_DedicatedServer) return;
	FlyE = E;
	FlyT = 0.f;
	FlyFrom = C->IsLocallyControlled() ? C->Muzzle() : C->MuzzleTP();
	FlyL = FMath::Clamp(float(FVector::Dist(FlyFrom, Spot(E))) / 8500.f, .05f, 1.1f);
}

FVector ATCRope::Knot(int32 E, const FVector& Toward, float Dt)
{
	const FTCRopeEnd& Q = End(E);
	UStaticMeshComponent* K = Knots[E];
	const FVector P = Spot(E);
	int32 Kind = Q.Kind == ETCRopeEnd::World || Q.Kind == ETCRopeEnd::Thing ? 1 : Q.Kind == ETCRopeEnd::Hand ? 0 : 2;
	FTransform T(P);
	FVector Leave = P;
	if (FlyE == E)
	{
		// the grapple is still in the air
		Kind = 3;
		const float t = FMath::Clamp(FlyT / FlyL, 0.f, 1.f);
		const double Far = FVector::Dist(FlyFrom, P);
		Leave = FMath::Lerp(FlyFrom, P, double(t)) + FVector(0, 0, FMath::Sin(t * PI) * Far * .025);
		T = FTransform((P - FlyFrom).ToOrientationQuat() * FQuat(FRotator(0, 0, FlyT * 900.f)), Leave);
	}
	else if (Kind == 1)
	{
		const FVector N = Q.Kind == ETCRopeEnd::World || !Q.Actor ? FVector(Q.Out) : Q.Actor->GetActorQuat().RotateVector(FVector(Q.Out));
		T = FTransform(FRotationMatrix::MakeFromXZ(N, Toward - P).ToQuat(), P);
		Leave = P + N.GetSafeNormal() * 14.5;
	}
	else if (Kind == 2)
	{
		// three turns round the chest, knot on the side the rope comes from
		FVector Up = FVector::UpVector, Fwd = FVector::ForwardVector, C = P;
		float Size = 1.f, Flat = 1.f;
		if (Q.Kind == ETCRopeEnd::Troll)
		{
			const ATCTrollgeManager* TM = ATCTrollgeManager::Get(this);
			if (const FTCTroll* R = TM ? TM->At(TM->IndexOf(Q.Troll)) : nullptr) { Fwd = FRotator(0, R->Yaw, 0).Vector(); Size = R->Phase == ETCPhase::Tangled ? 4.2f : 1.02f; Up = FVector(R->TiltQ.RotateVector(FVector3f::UpVector)); }
		}
		else
		{
			const ATCNpc* N = Cast<ATCNpc>(Q.Actor);
			const ATCCharacter* H = Cast<ATCCharacter>(Q.Actor);
			const USkeletalMeshComponent* M = N ? N->Mesh.Get() : H ? H->GetMesh() : nullptr;
			if (M && M->DoesSocketExist(TEXT("spine_04")))
			{
				const FTransform S = M->GetSocketTransform(TEXT("spine_04"));
				C = S.GetLocation();
				Up = S.GetUnitAxis(EAxis::X);
				Fwd = Q.Actor->GetActorForwardVector();
			}
			Size = N ? (N->Sup ? 1.06f * N->Sup->Tall * (1.f + N->Sup->Bulk * .26f) : N->Look.Role == ETCRole::Supersoldier ? 1.42f : TC::IsCombatRole(N->Look.Role) ? 1.06f : .92f) : 1.02f;
		}
		Fwd = (Fwd - Up * (Fwd | Up)).GetSafeNormal();
		if (Fwd.IsNearlyZero()) Fwd = Up.GetSafeNormal().Cross(FVector::RightVector).GetSafeNormal();
		const FVector Rt = Up.Cross(Fwd);
		const FVector D = (Toward - C).GetSafeNormal();
		const double F[4] = {D | Fwd, D | Rt, -(D | Fwd), -(D | Rt)};
		for (int32 i = 0; i < 4; ++i) if (Side[E] < 0 || F[i] > F[Side[E]] + .22) Side[E] = i;
		const FVector X = Side[E] == 0 ? Fwd : Side[E] == 1 ? Rt : Side[E] == 2 ? -Fwd : -Rt;
		Flat = Side[E] & 1 ? 1.f : 0.f;                              // a chest is wider than deep
		T = FTransform(FRotationMatrix::MakeFromXZ(X, Up).ToQuat(), C, FVector(Size * FMath::Lerp(1.f, 1.2f, Flat), Size * FMath::Lerp(1.f, .83f, Flat), Size));
		Leave = T.TransformPosition(FVector(25.0, 0, 0));
	}
	if (KnotKind[E] != Kind)
	{
		KnotKind[E] = Kind;
		K->SetStaticMesh(Kind ? TCCat::Mesh(KnotMesh[Kind]) : nullptr);
		K->EmptyOverrideMaterials();
		if (Kind == 1 || Kind == 2) if (UMaterialInterface* M = TCCat::Material(Styles()[Style].Knot)) { const int32 S = K->GetMaterialIndex(TEXT("Rope")); if (S != INDEX_NONE) K->SetMaterial(S, M); }
	}
	K->SetVisibility(Kind != 0 && !CutKind);
	K->SetWorldTransform(T);
	return Leave;
}

FString ATCRope::LineInfo() const
{
	return FString::Printf(TEXT("shown %d points %d pieces %d first %s mid %s last %s rest %.0f width %.1f still %d mesh %s"), bShown, Pts.Num(), Bits->GetInstanceCount(), Pts.Num() ? *Pts[0].ToCompactString() : TEXT("-"), Pts.Num() ? *Pts[Pts.Num() / 2].ToCompactString() : TEXT("-"), Pts.Num() ? *Pts.Last().ToCompactString() : TEXT("-"), RestWas, WidthWas, Still, *GetNameSafe(Bits->GetStaticMesh()));
}

void ATCRope::Draw(float Dt)
{
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	FVector Cam = FVector::ZeroVector;
	FRotator Cr;
	if (PC) PC->GetPlayerViewPoint(Cam, Cr);
	const double Near = Pts.Num() ? FMath::PointDistToSegment(Cam, Pts[0], Pts.Last()) : FMath::PointDistToSegment(Cam, Was[0], Was[1]);
	if (CutKind)
	{
		// both ends are loose: it falls down in a heap
		if (bShown) { Swing(Dt, FVector::ZeroVector, FVector::ZeroVector, RestWas, true, true); Lay(WidthWas, Near); }
		return;
	}
	const bool bOk = Valid(0) && Valid(1);
	if (!bOk || Near > 26000.0)
	{
		// not known here (yet), or too thin to be seen
		if (bShown) { bShown = false; Bits->SetVisibility(false); for (UStaticMeshComponent* K : {Knots[0].Get(), Knots[1].Get()}) K->SetVisibility(false); }
		return;
	}
	UTCFx* Fx = UTCFx::Get(this);
	if (FlyE != INDEX_NONE)
	{
		FlyT += Dt;
		if (FlyT >= FlyL)
		{
			const int32 E = FlyE;
			FlyE = INDEX_NONE;
			const FTCRopeEnd& Q = End(E);
			const bool bSoft = Q.Kind == ETCRopeEnd::Person || Q.Kind == ETCRopeEnd::Troll;
			if (Fx)
			{
				Fx->PlayAt(bSoft ? TEXT("RopeCut") : TEXT("RopeHit"), Spot(E), .8f, TC::Rnd(.94f, 1.08f), 5000.f);
				if (!bSoft) Fx->Impact(Spot(E), Q.Kind == ETCRopeEnd::World || !Q.Actor ? FVector(Q.Out) : Q.Actor->GetActorQuat().RotateVector(FVector(Q.Out)), ETCImpact::Metal, .8f);
			}
		}
	}
	const FVector Pa = Knot(0, Was[1], Dt);
	const FVector Pb = End(1).Kind == ETCRopeEnd::Hand ? (Knot(1, Was[0], Dt), Was[1]) : Knot(1, Was[0], Dt);
	const double Gap = FVector::Dist(Pa, Pb);
	const float Want = Pending() || FlyE != INDEX_NONE ? float(Gap) * 1.004f + 1.f : FMath::Max(float(Gap) * 1.0005f, Length - 38.f);
	// a line that ends in one's own first person hands is drawn as thin as the gun is small
	const ATCCharacter* Mine = Pending() ? Cast<ATCCharacter>(B.Actor) : nullptr;
	float Wd = Styles()[Style].Width * (Mine && Mine->IsLocallyControlled() && Mine->ViewMode() == 0 ? .5f : 1.f);
	// far away a rope would fall between the pixels: it never gets thinner than two or three of them
	const float Lens = PC && PC->PlayerCameraManager ? FMath::Tan(FMath::DegreesToRadians(FMath::Clamp(PC->PlayerCameraManager->GetFOVAngle(), 5.f, 150.f) * .5f)) : 1.f;
	Wd = FMath::Max(Wd, float(Near) * Lens * .0036f);
	if (!bShown)
	{
		bShown = true;
		Pts.Reset();
		Bits->SetStaticMesh(TCCat::Mesh(Styles()[Style].Bit));
		Bits->SetVisibility(true);
	}
	Swing(Dt, Pa, Pb, Want, false, Want > Gap * 1.03 + 6.0 && Near < 5000.0);
	Lay(Wd, Near);
	// it groans under load
	Creak -= Dt;
	if (Creak <= 0.f && !Pending() && Fx && Near < 2500.0 && Gap > 30.0 && Tight() && (Speed[0] - Speed[1]).SizeSquared() > 900.0)
	{
		Creak = TC::Rnd(1.6f, 4.f);
		Fx->PlayAt(TEXT("RopeCreak"), (Pa + Pb) * .5, .35f, TC::Rnd(.85f, 1.15f), 2600.f);
	}
}

FVector ATCRope::At(double U) const
{
	const int32 n = Pts.Num() - 1, i = FMath::Clamp(int32(U), 0, n - 1);
	const double t = U - i;
	const FVector &P1 = Pts[i], &P2 = Pts[i + 1], P0 = i > 0 ? Pts[i - 1] : P1 * 2.0 - P2, P3 = i + 2 <= n ? Pts[i + 2] : P2 * 2.0 - P1;
	return .5 * (P1 * 2.0 + (P2 - P0) * t + (P0 * 2.0 - P1 * 5.0 + P2 * 4.0 - P3) * t * t + (P1 * 3.0 - P0 - P2 * 3.0 + P3) * t * t * t);
}

/** Weights on a string. It cannot be stretched, but it folds up as it likes. */
void ATCRope::Swing(float Dt, const FVector& Pa, const FVector& Pb, float Rest, bool bFree, bool bFloor)
{
	const int32 Want = bFree && Pts.Num() ? Pts.Num() : FMath::Clamp(FMath::CeilToInt32(Rest / 38.f), 8, 46) + 1;
	if (!Pts.Num())
	{
		for (int32 i = 0; i < Want; ++i) Pts.Add(FMath::Lerp(Pa, Pb, double(i) / (Want - 1)));
		Old = Pts;
		EndWas[0] = Pa;
		EndWas[1] = Pb;
		Still = 0;
	}
	else if (FMath::Abs(Pts.Num() - Want) > FMath::Max(1, Want / 6))
	{
		// longer or shorter now: the same curve with another number of weights
		TArray<FVector> N, O;
		const TArray<FVector> Keep = Pts;
		for (int32 i = 0; i < Want; ++i) N.Add(At(double(i) / (Want - 1) * (Keep.Num() - 1)));
		Swap(Pts, Old);
		for (int32 i = 0; i < Want; ++i) O.Add(At(double(i) / (Want - 1) * (Keep.Num() - 1)));
		Pts = N;
		Old = O;
		Still = 0;
	}
	const int32 n = Pts.Num();
	if (Floor.Num() != n) Floor.Init(-1e9f, n);
	const bool bEnds = !bFree && (FVector::DistSquared(Pa, EndWas[0]) > .0004 || FVector::DistSquared(Pb, EndWas[1]) > .0004);
	if (bEnds || FMath::Abs(Rest - RestWas) > .1f || bFree) Still = 0;
	RestWas = Rest;
	if (Still > 50) return;                                          // hangs still, costs nothing
	if (bFloor)
	{
		// where the ground is, a few weights per frame
		FCollisionQueryParams Q(SCENE_QUERY_STAT(RopeFloor), false, this);
		FCollisionResponseParams Rs;
		Rs.CollisionResponse.SetAllChannels(ECR_Ignore);
		Rs.CollisionResponse.SetResponse(ECC_WorldStatic, ECR_Block);
		Rs.CollisionResponse.SetResponse(ECC_WorldDynamic, ECR_Block);
		for (int32 k = 0; k < 5; ++k)
		{
			FloorAt = (FloorAt + 1) % n;
			const FVector P = Pts[FloorAt];
			FHitResult H;
			Floor[FloorAt] = GetWorld()->LineTraceSingleByChannel(H, P + FVector(0, 0, 45), P - FVector(0, 0, 400), ECC_PhysicsBody, Q, Rs) && !H.bStartPenetrating ? H.ImpactPoint.Z : -1e9f;
		}
	}
	const float Step = 1.f / 90.f;
	StepLeft = FMath::Min(StepLeft + Dt, Step * 5);
	const int32 Steps = int32(StepLeft / Step);
	StepLeft -= Steps * Step;
	const double Seg = double(Rest) / (n - 1), G = -980.0 * Step * Step;
	double Moved = 0;
	for (int32 s = 0; s < Steps; ++s)
	{
		const double T = double(s + 1) / Steps;
		for (int32 i = 0; i < n; ++i)
		{
			const FVector V = (Pts[i] - Old[i]) * .9925;
			Old[i] = Pts[i];
			Pts[i] += V.GetClampedToMaxSize(120.0) + FVector(0, 0, G);
		}
		auto Pin = [&]() { if (!bFree) { Pts[0] = FMath::Lerp(EndWas[0], Pa, T); Pts[n - 1] = FMath::Lerp(EndWas[1], Pb, T); } };
		Pin();
		for (int32 It = 0; It < 9; ++It)
		{
			if (!bFree)
			{
				// nobody is further from an end than the rope between them is long: tight ropes are straight at once
				for (int32 i = 1; i < n - 1; ++i)
				{
					FVector D = Pts[i] - Pts[0];
					double L = D.Size(), M = Seg * i;
					if (L > M) Pts[i] = Pts[0] + D * (M / L);
					D = Pts[i] - Pts[n - 1];
					L = D.Size();
					M = Seg * (n - 1 - i);
					if (L > M) Pts[i] = Pts[n - 1] + D * (M / L);
				}
			}
			for (int32 q = 1; q < n; ++q)
			{
				const int32 i = It & 1 ? n - q : q;
				const FVector D = Pts[i] - Pts[i - 1];
				const double L = D.Size();
				if (L <= Seg || L < .001) continue;
				const FVector C = D * ((L - Seg) / L * .5);
				Pts[i] -= C;
				Pts[i - 1] += C;
			}
			Pin();
		}
		if (bFloor)
		{
			for (int32 i = bFree ? 0 : 1; i < (bFree ? n : n - 1); ++i)
			{
				if (Pts[i].Z > Floor[i] + 1.6 || Pts[i].Z < Floor[i] - 60.0) continue;
				Pts[i].Z = Floor[i] + 1.6;
				Old[i] = FMath::Lerp(Old[i], Pts[i], .35);              // friction
			}
		}
	}
	if (Steps)
	{
		for (int32 i = 0; i < n; ++i) Moved = FMath::Max(Moved, FVector::DistSquared(Pts[i], Old[i]));
		Still = Moved < .0006 && !bEnds ? Still + 1 : 0;
	}
	EndWas[0] = Pa;
	EndWas[1] = Pb;
	if (!bFree) { Pts[0] = Pa; Pts[n - 1] = Pb; }
}

/** Draws the curve with pieces of ten centimetres, longer ones further away. */
void ATCRope::Lay(float Width, double Near)
{
	if (Pts.Num() < 2) return;
	if (Still > 51 && FMath::Abs(Width - WidthWas) < .1f && Drawn.Num()) return;
	WidthWas = Width;
	const float Real = Styles()[Style].Width;
	const double Piece = FMath::Max(10.0 * Width / Real, Near < 900 ? 10.0 : Near < 2200 ? 20.0 : Near < 6000 ? 40.0 : 90.0);
	const int32 N = FMath::Clamp(FMath::RoundToInt32(RestWas / Piece), 6, 420);
	TArray<FTransform> X;
	X.Reserve(N);
	FVector P = At(0), Perp = FVector::ZeroVector;
	const double End = Pts.Num() - 1;
	for (int32 i = 0; i < N; ++i)
	{
		const FVector Q = At(End * (i + 1) / N);
		const FVector D = Q - P;
		const double L = D.Size();
		const FVector F = L > .01 ? D / L : FVector::ForwardVector;
		// carried along without twisting, so the strands of one piece run on in the next
		Perp = i ? (Perp - F * (Perp | F)).GetSafeNormal() : F.Cross(FMath::Abs(F.Z) < .9 ? FVector::UpVector : FVector::RightVector).GetSafeNormal();
		if (Perp.IsNearlyZero()) Perp = F.Cross(FVector::RightVector).GetSafeNormal();
		X.Add(FTransform(FRotationMatrix::MakeFromXY(F, Perp).ToQuat(), P, FVector(FMath::Max(.01, L / 10.0), Width / Real, Width / Real)));
		P = Q;
	}
	const bool bSame = Drawn.Num() == N;
	if (Bits->GetInstanceCount() != N)
	{
		Bits->ClearInstances();
		Bits->AddInstances(X, false, true, false);
	}
	else Bits->BatchUpdateInstancesTransforms(0, X, bSame ? Drawn : X, true, true, false);
	Drawn = MoveTemp(X);
}

// ------------------------------------------------------------------ aiming
FTCRopeLook ATCRope::Look(const ATCCharacter* C)
{
	FTCRopeLook R;
	const FVector From = C->AimFrom(), D = C->AimDir();
	UWorld* W = C->GetWorld();
	FCollisionQueryParams Q(SCENE_QUERY_STAT(RopeAim), false, C);
	FHitResult H;
	bool b = W->LineTraceSingleByChannel(H, From, From + D * Reach, ECC_GameTraceChannel3, Q);
	bool bPane = false;
	{
		// the crosshair looks through window panes, a grapple does not fly through them
		FHitResult G;
		if (W->LineTraceSingleByChannel(G, From, b ? FVector(H.ImpactPoint) : From + D * Reach, ECC_GameTraceChannel2, Q) && Cast<ATCOffice>(G.GetActor()) && (!b || G.Distance < H.Distance - 3.f)) { H = G; b = bPane = true; }
	}
	FVector E = b ? FVector(H.ImpactPoint) : From + D * Reach;
	FTCTrollHit T;
	const ATCTrollgeManager* TM = ATCTrollgeManager::Get(C);
	if (TM && TM->RayCast(From, E, 14.f, T))
	{
		R.bHit = true;
		R.End.Kind = ETCRopeEnd::Troll;
		R.End.Troll = TM->Trolls[T.Index].Id;
		R.P = T.Point;
		R.Name = FString::Printf(TEXT("%s Trollge"), TC::PhaseName(TM->Trolls[T.Index].Phase));
	}
	else if (b)
	{
		R.bHit = true;
		R.P = H.ImpactPoint;
		AActor* On = H.GetActor();
		R.End.Actor = On;
		if (const ATCNpc* N = Cast<ATCNpc>(On)) { R.End.Kind = ETCRopeEnd::Person; R.Name = N->PersonName; }
		else if (const ATCCharacter* P = Cast<ATCCharacter>(On)) { R.End.Kind = ETCRopeEnd::Person; R.Name = P->GetPlayerState() ? P->GetPlayerState()->GetPlayerName() : FString(TEXT("Director")); }
		else if (const ATCVehicle* V = Cast<ATCVehicle>(On)) { R.End.Kind = ETCRopeEnd::Thing; R.Name = V->Def ? V->Def->Name : TEXT("Vehicle"); }
		else if (const ATCBuildable* O = Cast<ATCBuildable>(On)) { R.End.Kind = ETCRopeEnd::Thing; R.Name = FString::Printf(TEXT("%s%s"), O->Def ? O->Def->Name : TEXT("Object"), O->bLoose ? TEXT("") : TEXT(" (fixed in place)")); }
		else
		{
			R.End.Kind = ETCRopeEnd::World;
			R.End.Actor = nullptr;
			R.Name = bPane ? TEXT("Window") : Cast<ATCOffice>(On) ? TEXT("Building") : H.ImpactNormal.Z > .6f ? TEXT("Ground") : TEXT("Anchor point");
		}
		const FTransform X = R.End.Kind == ETCRopeEnd::Thing ? On->GetActorTransform() : FTransform::Identity;
		R.End.At = X.InverseTransformPositionNoScale(H.ImpactPoint);
		R.End.Out = X.InverseTransformVectorNoScale(H.ImpactNormal);
	}
	// ---- a rope in the way?
	double Best = 1e18;
	const double Wall = b ? H.Distance + 30.0 : Reach;
	for (ATCRope* Rp : All(C))
	{
		if (Rp->CutKind || Rp->Pending() || !Rp->bShown) continue;
		const TArray<FVector>& L = Rp->Pts;
		for (int32 i = 1; i < L.Num(); ++i)
		{
			FVector X, Y;
			FMath::SegmentDistToSegmentSafe(L[i - 1], L[i], From, From + D * Wall, X, Y);
			const double Dist = FVector::Dist(From, Y), Off = FVector::Dist(X, Y);
			if (Off < 7.0 + Dist * .012 && Dist > 25.0 && Off + Dist * .001 < Best) { Best = Off + Dist * .001; R.Rope = Rp; }
		}
	}
	return R;
}
