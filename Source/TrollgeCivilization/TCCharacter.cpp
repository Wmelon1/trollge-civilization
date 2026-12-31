#include "TCCharacter.h"
#include "TrollgeCivilization.h"
#include "TCBuildable.h"
#include "TCCatalog.h"
#include "TCCommand.h"
#include "TCDuty.h"
#include "TCFx.h"
#include "TCGameState.h"
#include "TCLab.h"
#include "TCNpc.h"
#include "TCOffice.h"
#include "TCPlay.h"
#include "TCProfile.h"
#include "TCPlayerController.h"
#include "TCSave.h"
#include "TCScatter.h"
#include "TCSeat.h"
#include "TCSettings.h"
#include "TCSky.h"
#include "TCTerrain.h"
#include "TCTrollge.h"
#include "Camera/CameraComponent.h"
#include "Components/AudioComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerState.h"
#include "Net/UnrealNetwork.h"

ATCCharacter::ATCCharacter(const FObjectInitializer& OI) : Super(OI)
{
	PrimaryActorTick.bCanEverTick = true;
	SetNetUpdateFrequency(40.f);
	GetCapsuleComponent()->InitCapsuleSize(34.f, 88.f);
	GetCapsuleComponent()->SetCollisionResponseToChannel(TC::Shot, ECR_Ignore);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_GameTraceChannel2, ECR_Ignore);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	BaseEyeHeight = 72.f;
	CrouchedEyeHeight = 42.f;
	bUseControllerRotationYaw = true;

	UCharacterMovementComponent* M = GetCharacterMovement();
	M->GetNavAgentPropertiesRef().bCanCrouch = true;
	M->MaxWalkSpeed = 360.f;
	M->MaxWalkSpeedCrouched = 170.f;
	M->MaxAcceleration = 2600.f;
	M->BrakingDecelerationWalking = 2100.f;
	M->BrakingDecelerationFlying = 4200.f;
	M->GroundFriction = 7.5f;
	M->JumpZVelocity = 460.f;
	M->AirControl = .32f;
	M->MaxStepHeight = 46.f;
	M->SetWalkableFloorAngle(50.f);
	M->SetCrouchedHalfHeight(58.f);
	M->bUseSeparateBrakingFriction = false;
	M->NetworkSmoothingMode = ENetworkSmoothingMode::Exponential;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(GetCapsuleComponent());
	Camera->SetRelativeLocation(FVector(0, 0, 72));
	Camera->SetEnableFirstPersonFieldOfView(true);
	Camera->SetFirstPersonFieldOfView(64.f);
	Camera->SetEnableFirstPersonScale(true);
	Camera->SetFirstPersonScale(.42f);

	Arms = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Arms"));
	Arms->SetupAttachment(Camera);
	Arms->SetRelativeLocationAndRotation(FVector(-7.f, 0, -166.f), FRotator(0, -90, 0));
	Arms->SetOnlyOwnerSee(true);
	Arms->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Arms->SetCastShadow(false);
	Arms->bReceivesDecals = false;
	Arms->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::FirstPerson;
	Arms->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	GunFP = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GunFP"));
	GunFP->SetupAttachment(Camera);
	GunFP->SetOnlyOwnerSee(true);
	GunFP->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GunFP->SetCastShadow(false);
	GunFP->bReceivesDecals = false;
	GunFP->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::FirstPerson;

	USkeletalMeshComponent* B = GetMesh();
	B->SetRelativeLocationAndRotation(FVector(0, 0, -89), FRotator(0, -90, 0));
	B->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	B->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::WorldSpaceRepresentation;
	B->bCastHiddenShadow = true;
	B->bVisibleInRayTracing = false;
	Arms->bVisibleInRayTracing = false;
	GunFP->bVisibleInRayTracing = false;
	B->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPose;
	GunTP = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GunTP"));
	GunTP->SetupAttachment(B);
	GunTP->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GunTP->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::WorldSpaceRepresentation;
	GunTP->bCastHiddenShadow = true;

	// the grapple sits in the muzzle of the rope gun until it is shot
	HookFP = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HookFP"));
	HookFP->SetupAttachment(GunFP);
	HookFP->SetOnlyOwnerSee(true);
	HookFP->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HookFP->SetCastShadow(false);
	HookFP->bReceivesDecals = false;
	HookFP->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::FirstPerson;
	HookFP->bVisibleInRayTracing = false;
	HookFP->SetVisibility(false);
	HookTP = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HookTP"));
	HookTP->SetupAttachment(GunTP);
	HookTP->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HookTP->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::WorldSpaceRepresentation;
	HookTP->bCastHiddenShadow = true;
	HookTP->SetVisibility(false);

	Lamp = CreateDefaultSubobject<USpotLightComponent>(TEXT("Lamp"));
	Lamp->SetupAttachment(Camera);
	Lamp->SetRelativeLocation(FVector(18, 16, -10));
	Lamp->SetIntensityUnits(ELightUnits::Lumens);
	Lamp->SetIntensity(3200.f);
	Lamp->SetAttenuationRadius(3600.f);
	Lamp->SetOuterConeAngle(27.f);
	Lamp->SetInnerConeAngle(9.f);
	Lamp->SetLightColor(FLinearColor(1.f, .94f, .84f));
	Lamp->SetVisibility(false);

	Ghost = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Ghost"));
	Ghost->SetupAttachment(GetCapsuleComponent());
	Ghost->SetUsingAbsoluteLocation(true);
	Ghost->SetUsingAbsoluteRotation(true);
	Ghost->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Ghost->SetCastShadow(false);
	Ghost->SetVisibility(false);
	Ghost->SetForceDisableNanite(true);
	GhostHead = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GhostHead"));
	GhostHead->SetupAttachment(Ghost);
	GhostHead->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GhostHead->SetCastShadow(false);
	GhostHead->SetVisibility(false);
	GhostHead->SetForceDisableNanite(true);
}

void ATCCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ATCCharacter, Health);
	DOREPLIFETIME(ATCCharacter, Food);
	DOREPLIFETIME(ATCCharacter, Water);
	DOREPLIFETIME(ATCCharacter, Sanity);
	DOREPLIFETIME(ATCCharacter, Energy);
	DOREPLIFETIME(ATCCharacter, bDown);
	DOREPLIFETIME(ATCCharacter, DownLeft);
	DOREPLIFETIME(ATCCharacter, Outfit);
	DOREPLIFETIME(ATCCharacter, bFemale);
	DOREPLIFETIME(ATCCharacter, Worn);
	DOREPLIFETIME(ATCCharacter, Bag);
	DOREPLIFETIME_CONDITION(ATCCharacter, Held, COND_None);
	DOREPLIFETIME_CONDITION(ATCCharacter, bAim, COND_SkipOwner);
	DOREPLIFETIME_CONDITION(ATCCharacter, bSprint, COND_SkipOwner);
	DOREPLIFETIME_CONDITION(ATCCharacter, bLamp, COND_SkipOwner);
	DOREPLIFETIME(ATCCharacter, Vehicle);
	DOREPLIFETIME(ATCCharacter, Seat);
	DOREPLIFETIME(ATCCharacter, Sit);
	DOREPLIFETIME(ATCCharacter, Shift);
	DOREPLIFETIME(ATCCharacter, Pool);
	DOREPLIFETIME(ATCCharacter, Carry);
	DOREPLIFETIME(ATCCharacter, Busy);
	DOREPLIFETIME_CONDITION(ATCCharacter, BusyOn, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(ATCCharacter, BusyPct, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(ATCCharacter, Handed, COND_OwnerOnly);
}

ATCPlayerController* ATCCharacter::PC() const { return Cast<ATCPlayerController>(GetController()); }

float ATCCharacter::MaxHealth() const
{
	const ATCGameState* GS = ATCGameState::Get(this);
	return GS && GS->HasTech(TEXT("sup_armor")) ? 140.f : 100.f;
}

void ATCCharacter::BeginPlay()
{
	Super::BeginPlay();
	FovNow = UTCSettings::Get().Fov;
	if (HasAuthority())
	{
		if (ATCGameState* GS = ATCGameState::Get(this)) GS->RegisterTarget(this);
		if (Bag.Num() == 0) GiveDefaultBag();
	}
	if (UMaterialInterface* G = TCCat::Material(TEXT("M_Ghost")))
	{
		Ghost->SetMaterial(0, G);
	}
	OnCharacterMovementUpdated.AddDynamic(this, &ATCCharacter::OnMoved);
}

void ATCCharacter::EndPlay(const EEndPlayReason::Type Reason)
{
	if (HasAuthority() && Vehicle) Vehicle->Leave(this);
	if (HasAuthority() && IsValid(Carry)) Carry->PutDown(GetActorLocation(), GetActorRotation().Yaw);
	if (HasAuthority() && IsValid(Handed) && Handed->bHeld) { Handed->bHeld = false; Handed->SetLoose(false); }        // left the game with a desk in the beam
	Super::EndPlay(Reason);
}

void ATCCharacter::PossessedBy(AController* C)
{
	Super::PossessedBy(C);
	if (Bag.Num() == 0) GiveDefaultBag();
	UTCSaveGame::Welcome(this);
}

void ATCCharacter::MakeBody()
{
	bBody = true;
	const FString N = bFemale ? TEXT("SK_Director_F") : TEXT("SK_Director_M");
	if (USkeletalMesh* S = LoadObject<USkeletalMesh>(nullptr, *FString::Printf(TEXT("/Game/Characters/People/%s.%s"), *N, *N)))
	{
		GetMesh()->SetSkeletalMeshAsset(S);
		GetMesh()->SetAnimInstanceClass(UTCAnim::StaticClass());
		GunTP->AttachToComponent(GetMesh(), FAttachmentTransformRules::KeepRelativeTransform, TEXT("hand_r"));
	}
	if (IsLocallyControlled() || GetNetMode() == NM_Standalone)
	{
		if (USkeletalMesh* A = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Characters/People/SK_FPArms_Director.SK_FPArms_Director")))
		{
			Arms->SetSkeletalMeshAsset(A);
			Arms->SetAnimInstanceClass(UTCArmsAnim::StaticClass());
		}
	}
	ShowWeapon();
	OnRep_Style();
}

void ATCCharacter::OnRep_Style()
{
	if (GetNetMode() == NM_DedicatedServer) return;
	TCStyles::Dress(GetMesh(), Worn.Coat);
	TCStyles::Dress(Arms, Worn.Coat);
	TCStyles::Paint(GunFP, Weapon(), Worn.Finish);
	TCStyles::Paint(GunTP, Weapon(), Worn.Finish);
}

void ATCCharacter::ServerStyle_Implementation(FTCStyle S)
{
	Worn = S;
	OnRep_Style();
	if (UTCDuty* D = UTCDuty::Get(this)) D->Styled(this, S);
}

// ------------------------------------------------------------------ damage and recovery
/** tc.safe: a test that visits ruins should not end in a sick bed. */
bool GTCSafe = false;

void ATCCharacter::TCDamage(const FTCHit& Hit)
{
	if (!HasAuthority() || bDown || GTCSafe) return;
	const ATCGameState* GS = ATCGameState::Get(this);
	if (GS->Rules.bCreative && Hit.FromPhase == ETCPhase::Count) return;
	const float D = Hit.Damage * (Vehicle ? .3f : 1.f);
	Health -= D;
	Sanity = FMath::Max(0.f, Sanity - D * .12f);
	RegenWait = 7.f;
	ClientHurt(Hit.Direction, D);
	if (Health <= 0.f) GoDown();
}

void ATCCharacter::ClientHurt_Implementation(FVector_NetQuantizeNormal From, float Amount)
{
	HurtTime = GetWorld()->GetTimeSeconds();
	HurtDir = From;
	RecoilV += FVector(0, TC::Rnd(-1, 1), -1) * FMath::Min(60.f, Amount * 2.f);
	ViewKick = FMath::Min(6.f, ViewKick + Amount * .12f);
	if (ATCGameState* GS = ATCGameState::Get(this)) if (GS->Sky) GS->Sky->Hurt = FMath::Min(1.f, GS->Sky->Hurt + Amount / 45.f);
	if (UTCFx* Fx = UTCFx::Get(this)) Fx->Play2D(TEXT("Hurt"), .7f, TC::Rnd(.92f, 1.08f));
}

void ATCCharacter::ClientNote_Implementation(const FString& Text, uint8 Tone)
{
	Note = Text;
	NoteTone = Tone;
	NoteTime = GetWorld()->GetTimeSeconds();
}

void ATCCharacter::ClientMark_Implementation(uint8 Kind)
{
	MarkTime = GetWorld()->GetTimeSeconds();
	MarkKind = Kind;
	if (UTCFx* Fx = UTCFx::Get(this)) Fx->Play2D(Kind == 2 ? TEXT("MarkKill") : TEXT("Mark"), Kind == 2 ? .5f : .3f, Kind == 1 ? 1.35f : 1.f);
}

void ATCCharacter::GoDown()
{
	Health = 0.f;
	bDown = true;
	ATCGameState* GS = ATCGameState::Get(this);
	const ATCOffice* HQ = GS->HQ();
	const bool bCare = HQ && HQ->CountRole(ETCRole::Doctor) > 0;
	DownLeft = bCare ? 12.f : 22.f;
	if (Vehicle) Vehicle->Leave(this);
	StandUp();
	if (IsValid(Carry)) Carry->PutDown(GetActorLocation(), GetActorRotation().Yaw);
	Busy = ETCHold::None;
	OnRep_Down();
	GS->Alert(ETCAlert::Danger, FString::Printf(TEXT("%s is down! %s"), GetPlayerState() ? *GetPlayerState()->GetPlayerName() : TEXT("A Director"), bCare ? TEXT("The medics are on their way.") : TEXT("There is no doctor left to help.")), GetActorLocation());
}

void ATCCharacter::Recover()
{
	ATCGameState* GS = ATCGameState::Get(this);
	bDown = false;
	Health = MaxHealth() * .6f;
	Food = FMath::Max(Food, 35.f);
	Water = FMath::Max(Water, 35.f);
	Sanity = FMath::Max(Sanity, 30.f);
	const TCHAR* Where = TEXT("You wake up in the infirmary.");
	if (ATCOffice* HQ = GS->HQ())
	{
		HQ->Stock[ETCRes::Medicine] = FMath::Max(0.f, HQ->Stock[ETCRes::Medicine] - 3.f);
		// never in the middle of what brought you down
		auto Quiet = [&](const FVector& W)
		{
			if (!GS->Trolls) return true;
			TArray<int32> L;
			GS->Trolls->InRadius(W, 1700.f, L);
			for (int32 I : L) if (ATCTrollgeManager::IsHostile(GS->Trolls->Trolls[I].Phase) && FMath::Abs(GS->Trolls->Trolls[I].P.Z - W.Z) < 330.f) return false;
			return true;
		};
		FVector At = HQ->ToWorld(FVector(0, 1300, 100));
		int32 S = HQ->FindSpot([](const FTCSpotDef& D) { return D.Type == ETCSpot::Treat; }, At);
		if (S != INDEX_NONE) At = HQ->ToWorld(HQ->Spots[S].Entry) + FVector(0, 0, 95);
		if (!Quiet(At))
		{
			S = HQ->FindSpot([&](const FTCSpotDef& D) { return D.Type == ETCSpot::Shelter && HQ->IsSheltered(HQ->ToWorld(D.P)); }, At);
			if (S != INDEX_NONE && Quiet(HQ->ToWorld(HQ->Spots[S].Entry)))
			{
				At = HQ->ToWorld(HQ->Spots[S].Entry) + FVector(0, 0, 95);
				Where = TEXT("Someone dragged you into the bunker.");
			}
			else if (const UTCTerrain* T = UTCTerrain::Get(this))
			{
				for (int32 k = 0; k < 24; ++k)
				{
					const double A = k * 2.4, R = 14000.0 + k * 700.0;
					const FVector2D Q = FVector2D(HQ->GetActorLocation()) + FVector2D(FMath::Cos(A), FMath::Sin(A)) * R;
					if (T->InLake(Q.X, Q.Y)) continue;
					At = T->Ground(Q.X, Q.Y, 95);
					if (GS->Trolls->CountNear(At, 6000.f, true) == 0) break;
				}
				Where = TEXT("You crawled out through a service tunnel. The office is overrun.");
			}
		}
		TeleportTo(At, GetActorRotation(), false, true);
	}
	OnRep_Down();
	ClientNote(Where, 0);
}

void ATCCharacter::OnRep_Down()
{
	UCharacterMovementComponent* M = GetCharacterMovement();
	if (bDown)
	{
		M->DisableMovement();
		bTrigger = bAlt = false;
	}
	else M->SetMovementMode(MOVE_Walking);
	if (UTCAnim* A = Cast<UTCAnim>(GetMesh()->GetAnimInstance())) A->SetActivity(bDown ? FName(TEXT("Death_1")) : NAME_None, !bDown, 1.f, .15f);
	if (bDown)
	{
		if (!GetMesh()->IsSimulatingPhysics()) BodyAt = GetMesh()->GetRelativeTransform();
		GetWorldTimerManager().SetTimer(FallTimer, FTimerDelegate::CreateWeakLambda(this, [this] { if (bDown) TCFall::Start(GetMesh(), GetActorForwardVector() * 60.0); }), .42f, false);
	}
	else
	{
		GetWorldTimerManager().ClearTimer(FallTimer);
		TCFall::Stop(GetMesh(), GetCapsuleComponent(), BodyAt);
	}
}

void ATCCharacter::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);
	const float V = -GetCharacterMovement()->Velocity.Z;
	LandKick = FMath::Clamp(V / 900.f, 0.f, 1.2f);
	if (HasAuthority() && V > 1150.f && !bDown)
	{
		FTCHit H;
		H.Damage = (V - 1150.f) * .09f;
		H.Direction = FVector(0, 0, -1);
		TCDamage(H);
	}
	if (UTCFx* Fx = UTCFx::Get(this)) Fx->PlayAt(TEXT("Step"), GetActorLocation() - FVector(0, 0, 85), .6f, .8f, 1800.f);
}

// ------------------------------------------------------------------ needs (server)
void ATCCharacter::TickNeeds(float Dt)
{
	ATCGameState* GS = ATCGameState::Get(this);
	const float H = Dt * GS->HoursPerSecond();
	if (bDown)
	{
		DownLeft -= Dt;
		if (DownLeft <= 0.f) Recover();
		return;
	}
	if (GS->Rules.bCreative) { Food = Water = Energy = 100.f; Sanity = FMath::Min(100.f, Sanity + 10 * H); }
	Food = FMath::Max(0.f, Food - 2.5f * H * (bSprint ? 1.6f : 1.f));
	Water = FMath::Max(0.f, Water - 3.2f * H * (bSprint ? 1.8f : 1.f));
	Energy = FMath::Max(0.f, Energy - 2.4f * H);
	const ATCOffice* HQ = GS->HQ();
	const bool bIn = HQ && HQ->IsInside(GetActorLocation());
	float S = bIn ? 1.4f : -.5f;
	if (!bIn && GS->IsNight()) S -= bLamp ? .8f : 1.8f;
	if (GS->Weather == ETCWeather::InkRain && !bIn) S -= 4.f;
	if (GS->Trolls)
	{
		const int32 N = GS->Trolls->CountNear(GetActorLocation(), 2500.f, false);
		S -= FMath::Min(10.f, N * .9f);
	}
	if (Food < 15 || Water < 15) S -= 1.5f;
	Sanity = FMath::Clamp(Sanity + S * H, 0.f, 100.f);
	RegenWait -= Dt;
	if (Food <= 0.f || Water <= 0.f) Health -= 14.f * H;
	else if (RegenWait <= 0.f && Health < MaxHealth()) Health = FMath::Min(MaxHealth(), Health + (GS->HasTech(TEXT("life_nano")) ? 5.f : Food > 30 ? 1.6f : .4f) * Dt);
	if (Health <= 0.f) GoDown();
}

/** Nobody falls out of the world: far below the ground and below every basement means something went wrong. */
void ATCCharacter::CatchFall(float Dt)
{
	FallCheck -= Dt;
	if (FallCheck > 0.f || Vehicle || Sit.b) return;
	FallCheck = .7f;
	const UTCTerrain* T = UTCTerrain::Get(this);
	const FVector P = GetActorLocation();
	const ATCOffice* O = ATCOffice::Closest(this, P, 20000.f);
	if (!T || P.Z > T->Height(P.X, P.Y) - 700.f) return;
	if (O && P.Z > O->GetActorLocation().Z + TCPlan::Lowest(O->Rooms) * TC::Storey - 500.f && O->RoomAt(P)) return;       // a proper basement
	if (O && P.Z > O->GetActorLocation().Z + TCPlan::Lowest(O->Rooms) * TC::Storey - 900.f && !GetCharacterMovement()->IsFalling()) return;
	const FVector E = O && O->Plan.Entrances.Num() ? O->ToWorld(O->Plan.Entrances[0] + O->Plan.Entrances[0].GetSafeNormal2D() * 300.0) : P;
	TeleportTo(T->Ground(E.X, E.Y, 110.f), GetActorRotation(), false, true);
	GetCharacterMovement()->StopMovementImmediately();
	ClientNote(TEXT("You find your way back to the surface."), 0);
}

// ------------------------------------------------------------------ frame
void ATCCharacter::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!bBody) MakeBody();
	if (HasAuthority())
	{
		TickNeeds(Dt);
		CatchFall(Dt);
		if (Sit.b && (SitCheck -= Dt) <= 0.f)
		{
			// somebody carried the chair away
			SitCheck = .3f;
			TArray<FTCSeat> L;
			TCSeats::Near(this, Sit.P, 25.0, L);
			if (!L.Num()) StandUp();
		}
		if (Carry && !IsValid(Carry)) LetGo();
		TickBusy(Dt);
	}
	const ATCGameState* GS = ATCGameState::Get(this);
	const bool bLocal = IsLocallyControlled();
	if (HasAuthority() && !bLocal) { if (bDown || Vehicle || Sit.b) ReloadLeft = 0.f; else TickReload(Dt); }
	UCharacterMovementComponent* M = GetCharacterMovement();
	const float Exo = GS && GS->HasTech(TEXT("sup_exo")) ? 1.18f : 1.f;
	const float Tired = Energy < 12 ? .85f : 1.f;
	const FTCWeaponDef* W = Weapon();
	const float Heavy = W && (W->Id == TEXT("Minigun") || W->Id == TEXT("RocketLauncher")) ? .84f : 1.f;
	M->MaxWalkSpeed = Busy != ETCHold::None ? 40.f : (Carry ? 260.f : bSprint && !bAim ? 640.f : bAim ? 210.f : 370.f) * Exo * Tired * Heavy;
	M->MaxFlySpeed = bSprint ? 3400.f : bAim ? 420.f : 1150.f;
	if (bFly) TickFly();
	M->JumpZVelocity = GS && GS->HasTech(TEXT("sup_exo")) ? 640.f : 460.f;
	if (bLocal)
	{
		if (Sit.b) TickFocus();
		else if (!bDown)
		{
			if (!Carry && Busy == ETCHold::None) TickWeapon(Dt);
			TickFocus();
			if (!Carry)
			{
				TickBuild(Dt);
				TickRope(Dt);
			}
		}
		TickUse(Dt);
		TickVehicle(Dt);
		const bool bRun = bSprint && M->Velocity.SizeSquared2D() > 90000.f && !Vehicle && !bFly;
		Stamina = FMath::Clamp(Stamina + (bRun ? -11.f : 17.f) * Dt, 0.f, 100.f);
		if (GS && GS->Sky)
		{
			GS->Sky->Sanity = Sanity / 100.f;
			const ATCOffice* O = ATCOffice::Closest(this, GetActorLocation(), 12000.f);
			GS->Sky->bIndoors = O && O->IsInside(Camera->GetComponentLocation(), 0.f);
			GS->Sky->Power = O ? O->Stats.PowerRatio : 1.f;
			GS->Sky->Alarm = O && O->bAlarm ? 1.f : 0.f;
		}
	}
	TickView(Dt);
	if (UTCAnim* A = Cast<UTCAnim>(GetMesh()->GetAnimInstance()))
	{
		const FVector L = GetActorRotation().UnrotateVector(Vehicle ? FVector::ZeroVector : GetVelocity());
		A->In.Move = FVector2f(L.X, L.Y);
		A->In.bAir = (M->IsFalling() || M->IsFlying()) && !Vehicle;
		A->In.Crouch = bIsCrouched ? 1.f : 0.f;
		A->In.AimPitch = FRotator::NormalizeAxis(GetBaseAimRotation().Pitch);
		if (bAim || bTrigger || !Build.Id.IsNone() || Build.Held.IsValid()) StayReady(1.1f);
		A->In.Low = GetWorld()->GetTimeSeconds() < ReadyUntil ? 0.f : 1.f;
		const FRotator Head = (GetBaseAimRotation() - GetActorRotation()).GetNormalized();
		A->In.LookYaw = Sit.b && FMath::Abs(Head.Yaw) < 115.f ? FMath::Clamp(float(Head.Yaw), -72.f, 72.f) : 0.f;
		A->In.Stance = W && !Vehicle && !Sit.b && !Carry ? (W->bPistolPose || W->Kind == ETCWeaponKind::Melee ? ETCStance::Pistol : ETCStance::Rifle) : ETCStance::Unarmed;
		if (!bDown) A->SetActivity(Vehicle ? (Seat == 0 ? FName(TEXT("Drive")) : Vehicle->GunsOf(Seat).Num() ? FName(TEXT("Gunner")) : FName(TEXT("SitIdle"))) : Sit.b ? FName(Shift == ETCShift::Radio ? TEXT("Radio") : Shift != ETCShift::None ? TEXT("SitType") : TEXT("SitIdle")) : Busy == ETCHold::Repair ? FName(TEXT("Repair")) : Busy == ETCHold::Bandage ? FName(TEXT("Treat")) : NAME_None);
		A->SetUpper(Carry && !bDown ? FName(TEXT("Carry")) : NAME_None);
	}
}

/** First person camera: walk bob, recoil, landing, seats. Also places arms and weapon. */
void ATCCharacter::TickView(float Dt)
{
	const UTCSettings& Set = UTCSettings::Get();
	const FRotator View = GetController() ? GetControlRotation() : GetBaseAimRotation();
	const FVector V = GetVelocity();
	const bool bGround = GetCharacterMovement()->IsMovingOnGround() && !Vehicle;
	const float Sp = V.Size2D();
	const float Target = bIsCrouched ? CrouchedEyeHeight : BaseEyeHeight;
	// the capsule jumps when crouching; the eye glides
	const float WorldEye = Target;
	CrouchZ = FMath::FInterpTo(CrouchZ, WorldEye, Dt, 13.f);
	BobAmp = FMath::FInterpTo(BobAmp, bGround ? FMath::Clamp(Sp / 640.f, 0.f, 1.f) : 0.f, Dt, 8.f);
	const float Stride = bSprint ? 300.f : bIsCrouched ? 150.f : 210.f;
	BobPhase += Dt * Sp / Stride * PI;
	LandKick = FMath::FInterpTo(LandKick, 0.f, Dt, 8.f);
	ViewKick = FMath::FInterpTo(ViewKick, 0.f, Dt, 7.f);
	BreathT += Dt;
	if (!IsLocallyControlled())
	{
		Camera->SetWorldRotation(View);
		return;
	}
	const float Bob = Set.HeadBob * (1.f - AimT * .7f);
	SitT = FMath::FInterpTo(SitT, Sit.b ? 1.f : 0.f, Dt, 9.f);
	const float Down = (bDown ? -58.f : 0.f) - 40.f * SitT;
	const FVector Eye(6.f * SitT, FMath::Cos(BobPhase) * 1.3f * BobAmp * Bob, CrouchZ + Down + FMath::Abs(FMath::Sin(BobPhase)) * -2.2f * BobAmp * Bob - LandKick * 14.f);
	if (!Vehicle || Vehicle->Id == TEXT("Drone"))
	{
		Camera->SetRelativeLocation(Eye);
		Camera->SetWorldRotation(View + FRotator(ViewKick * .4f - LandKick * 3.f, 0, FMath::Sin(BobPhase) * .35f * BobAmp * Bob + (bDown ? 62.f : 0.f)));
	}
	// footsteps
	if (bGround && Sp > 120.f)
	{
		StepWait -= Dt * Sp / Stride;
		if (StepWait <= 0.f)
		{
			StepWait = 1.f;
			if (UTCFx* Fx = UTCFx::Get(this))
			{
				const ATCGameState* GS = ATCGameState::Get(this);
				Fx->PlayAt(GS && GS->Sky && GS->Sky->bIndoors ? TEXT("Step") : TEXT("StepGrass"), GetActorLocation() - FVector(0, 0, 85), bIsCrouched ? .15f : bSprint ? .5f : .3f, TC::Rnd(.9f, 1.1f), 1600.f);
			}
		}
	}

	// ---- weapon placement in camera space
	const FTCWeaponDef* W = Weapon();
	const bool bUse = W && !Vehicle && !Sit.b && !Carry && !Pool && !bDown && !(PC() && PC()->Panel == ETCPanel::Tablet);
	const bool bShow = bUse && ViewMode() == 0;
	if (Arms->IsVisible() != bShow) { Arms->SetVisibility(bShow); GunFP->SetVisibility(bShow); }
	if (!bUse) { bScoped = false; return; }
	const bool bPistol = W->bPistolPose;
	const bool bMelee = W->Kind == ETCWeaponKind::Melee;
	const bool bFix = Busy == ETCHold::Repair && W->Id == TEXT("Wrench");
	const bool bWantAim = bAim && !bSprint && ReloadLeft <= 0.f && SwapLeft <= 0.f && !TCIsTool(W->Kind) && W->Kind != ETCWeaponKind::Foam && !bMelee && W->Kind != ETCWeaponKind::Medkit && W->Kind != ETCWeaponKind::Throw;
	AimT = FMath::FInterpTo(AimT, bWantAim ? 1.f : 0.f, Dt, W->Id == TEXT("Sniper") || W->Id == TEXT("LMG") ? 9.f : 14.f);
	SprintT = FMath::FInterpTo(SprintT, bSprint && Sp > 300 && bGround && !bTrigger && ReloadLeft <= 0 ? 1.f : 0.f, Dt, 9.f);
	SwapT = FMath::FInterpTo(SwapT, SwapLeft > 0.f ? 1.f : 0.f, Dt, 16.f);
	LowerT = FMath::FInterpTo(LowerT, (PC() && PC()->UiOpen()) || (Busy != ETCHold::None && !bFix) ? 1.f : 0.f, Dt, 10.f);

	const UStaticMesh* GM = GunFP->GetStaticMesh();
	auto Sock = [GM](const TCHAR* N, const FVector& E) { const UStaticMeshSocket* S = GM ? GM->FindSocket(N) : nullptr; return S ? S->RelativeLocation : E; };
	const FVector EyeS = Sock(TEXT("Eye"), FVector(0, 0, 14));
	FVector Hip = bPistol ? FVector(47, 10, -15.5) : FVector(38, 12, -18.5);
	FRotator HipR(0, 0, 0);
	if (W->Id == TEXT("Minigun")) { Hip = FVector(36, 13, -28); }
	else if (W->Id == TEXT("LMG") || W->Id == TEXT("Flamethrower") || W->Id == TEXT("Cryo") || W->Id == TEXT("Tesla") || W->Id == TEXT("Plasma")) Hip = FVector(36, 13, -21);
	else if (W->Id == TEXT("RocketLauncher")) Hip = FVector(28, 15, -14);
	else if (W->Kind == ETCWeaponKind::Manipulator) Hip = FVector(38, 13, -20);
	else if (W->Kind == ETCWeaponKind::Rope) Hip = FVector(41, 16, -31);
	else if (W->Kind == ETCWeaponKind::Foam) Hip = FVector(33, 15, -31);
	else if (W->Id == TEXT("Wrench")) { Hip = FVector(44, 19, -24); HipR = FRotator(-55, -8, -6); }
	else if (bMelee) { Hip = FVector(45, 17, -15); HipR = FRotator(-24, -28, -8); }
	if (bFix)
	{
		// the jaw on the pipe: pull, let go, pull
		const float Q = FMath::Frac(GetWorld()->GetTimeSeconds() * 1.1f), S = Q < .6f ? FMath::SmoothStep(0.f, 1.f, Q / .6f) : 1.f - FMath::SmoothStep(0.f, 1.f, (Q - .6f) / .4f);
		HipR = FRotator(-16, 0, -34.f - 34.f * S);
		Hip = FVector(71, 1, -4) - HipR.RotateVector(FVector(0, 0, 39));
	}
	else if (W->Kind == ETCWeaponKind::Throw) { Hip = FVector(44, 11, -10.5); HipR = FRotator(10, -20, 0); }
	else if (W->Kind == ETCWeaponKind::Medkit) { Hip = FVector(47, 8, -13); }
	const FVector Ads = FVector(bPistol ? 46.f : 25.f, 0, 0) - EyeS;
	const float A = FMath::SmoothStep(0.f, 1.f, AimT);
	FVector P = FMath::Lerp(Hip, Ads, A);
	FQuat Q = FQuat::Slerp(HipR.Quaternion(), FQuat::Identity, A);

	// sway behind the view, drift with movement
	const FRotator D = (View - LastView).GetNormalized();
	LastView = View;
	const float K = 1.f / FMath::Max(Dt, .004f) / 60.f;
	SwayR = FMath::RInterpTo(SwayR, FRotator(FMath::Clamp(-D.Pitch * 1.5f * K, -7.f, 7.f), FMath::Clamp(-D.Yaw * 1.5f * K, -8.f, 8.f), FMath::Clamp(D.Yaw * 1.1f * K, -7.f, 7.f)), Dt, 10.f);
	const FVector Lv = GetActorRotation().UnrotateVector(V) / 640.f;
	SwayP = FMath::VInterpTo(SwayP, FVector(-Lv.X * 1.4, -Lv.Y * 1.6, GetCharacterMovement()->IsFalling() ? 1.8f : 0.f), Dt, 7.f);
	const float Free = 1.f - A * .86f;
	P += (SwayP + FVector(0, FMath::Cos(BobPhase) * 1.15f, FMath::Abs(FMath::Sin(BobPhase)) * -1.3f) * BobAmp * (bSprint ? 1.9f : 1.f) + FVector(0, FMath::Sin(BreathT * .9f) * .16f, FMath::Sin(BreathT * 1.35f) * .24f)) * Free;
	P.Z -= LandKick * 5.f * Free;
	Q = FRotator(SwayR.Pitch * Free, SwayR.Yaw * Free, SwayR.Roll * Free + FMath::Sin(BobPhase) * 1.4f * BobAmp * Free).Quaternion() * Q;

	// recoil spring
	for (float Left = FMath::Min(Dt, .25f); Left > 0.f; Left -= .011f)
	{
		// small steps: one long frame must not fling the weapon into the next county
		const float h = FMath::Min(Left, .011f);
		const FVector Acc = -RecoilP * 260.f - RecoilV * 23.f;
		RecoilV += Acc * h;
		RecoilP += RecoilV * h;
	}
	if (RecoilP.ContainsNaN() || RecoilV.ContainsNaN()) RecoilP = RecoilV = FVector::ZeroVector;
	RecoilP = RecoilP.GetClampedToMaxSize(26.0);
	RecoilR = FMath::RInterpTo(RecoilR, FRotator::ZeroRotator, Dt, 12.f);
	P += RecoilP * FMath::Lerp(1.f, .55f, A);
	Q = (RecoilR * FMath::Lerp(1.f, .4f, A)).Quaternion() * Q;

	// sprint, swap, interface: weapon goes away from the line of sight
	const float S = FMath::SmoothStep(0.f, 1.f, SprintT) * (1.f - A);
	P = FMath::Lerp(P, P + (bPistol ? FVector(-6, -5, -5) : FVector(-3, -4, -4)), S);
	Q = FQuat::Slerp(Q, (bPistol ? FRotator(28, -14, 6) : FRotator(-16, -42, 14)).Quaternion() * Q, S);
	const float Away = FMath::Max(SwapT, LowerT * .8f);
	P += FVector(-4, 0, -26) * Away;
	Q = FQuat::Slerp(Q, FRotator(-46, 12, 0).Quaternion() * Q, Away);

	// reload: tip the weapon, the left hand fetches a magazine
	FVector LeftOff = FVector::ZeroVector;
	float LeftGrip = 1.f;
	if (ReloadLeft > 0.f)
	{
		const float T = ReloadFraction();
		const float Tip = FMath::SmoothStep(0.f, .16f, T) * (1.f - FMath::SmoothStep(.82f, 1.f, T));
		P += FVector(-1.5, -3.5, 2.5) * Tip;
		Q = FRotator(9.f * Tip, -9.f * Tip, 26.f * Tip).Quaternion() * Q;
		const float Out = FMath::SmoothStep(.12f, .34f, T) * (1.f - FMath::SmoothStep(.52f, .74f, T));
		LeftOff = FVector(-16, -8, -30) * Out;
		LeftGrip = 1.f - .75f * Out;
		const float Slap = FMath::Exp(-FMath::Square((T - .76f) / .035f));
		P += FVector(0, 0, 1.4f) * Slap;
	}
	// swings and throws
	if (MeleeLeft > 0.f)
	{
		const float T = 1.f - MeleeLeft / .52f;
		const float Wind = FMath::SmoothStep(0.f, .28f, T) * (1.f - FMath::SmoothStep(.28f, .52f, T));
		const float Hit = FMath::SmoothStep(.26f, .50f, T) * (1.f - FMath::SmoothStep(.62f, 1.f, T));
		const float Sd = (ShotCount & 1) ? -1.f : 1.f;
		P += FVector(-6, 11 * Sd, 9) * Wind + FVector(19, -15 * Sd, -2) * Hit;
		Q = FRotator(26 * Wind - 62 * Hit, 34 * Sd * Wind - 58 * Sd * Hit, 22 * Sd * Hit).Quaternion() * Q;
	}
	if (ThrowLeft > 0.f)
	{
		const float T = 1.f - ThrowLeft / .55f;
		const float Go = FMath::SmoothStep(0.f, .35f, T) * (1.f - FMath::SmoothStep(.6f, 1.f, T));
		P += FVector(26, -9, 10) * Go;
		Q = FRotator(-50 * Go, -10 * Go, 0).Quaternion() * Q;
		GunFP->SetVisibility(bShow && (T < .2f || T > .85f));
	}
	else if (W->Kind == ETCWeaponKind::Throw && bTrigger) P += FVector(-15, 5, 7) * FMath::Min(1.f, HoldTime * 4.f);

	Q.Normalize();
	if (P.ContainsNaN() || Q.ContainsNaN()) { P = Hip; Q = FQuat::Identity; SwayP = FVector::ZeroVector; SwayR = RecoilR = FRotator::ZeroRotator; }
	const FTransform Wc(Q, P);
	GunFP->SetRelativeTransform(Wc);
	if (UTCArmsAnim* An = Cast<UTCArmsAnim>(Arms->GetAnimInstance()))
	{
		const FTransform InArms = Wc.GetRelativeTransform(Arms->GetRelativeTransform());
		const ETCStance St = bPistol || bMelee || W->Kind == ETCWeaponKind::Throw ? ETCStance::Pistol : ETCStance::Rifle;
		An->In.Fingers = St;
		An->In.Fwd = InArms.GetUnitAxis(EAxis::X);
		An->In.Right = TCGrip::WeaponInHand(St).Inverse() * InArms;
		const UStaticMeshSocket* L = GM ? GM->FindSocket(TEXT("Left")) : nullptr;
		if (L)
		{
			FTransform Lh = TCGrip::LeftInWeapon(St, L->RelativeLocation) * InArms;
			Lh.AddToTranslation(Arms->GetRelativeTransform().InverseTransformVector(LeftOff));
			An->In.Left = Lh;
		}
		else An->In.Left = FTransform(FQuat(FVector::ForwardVector, 0), FVector(22, 2, 96));
		An->In.GripL = L ? LeftGrip : .3f;
		An->In.GripR = 1.f;
	}
	bScoped = W->ZoomFov < 26.f && AimT > .86f && W->Kind != ETCWeaponKind::Designator;
	if (bScoped) { GunFP->SetVisibility(false); Arms->SetVisibility(false); }
	else if (bShow && ThrowLeft <= 0.f && !GunFP->IsVisible()) { GunFP->SetVisibility(true); Arms->SetVisibility(true); }
}

void ATCCharacter::CalcCamera(float Dt, FMinimalViewInfo& Out)
{
	const UTCSettings& Set = UTCSettings::Get();
	if (IsValid(Pool)) { ShowBody(true, true); Pool->View(this, Dt, Out); return; }
	const FTCWeaponDef* W = Weapon();
	float Fov = Set.Fov;
	if (Vehicle)
	{
		const FTransform E = Vehicle->EyeTransform(FMath::Max<int32>(0, Seat));
		Camera->SetWorldLocationAndRotation(E.GetLocation(), GetControlRotation() + FRotator(0, 0, Vehicle->IsAir() ? Vehicle->GetActorRotation().Roll * .55f : Vehicle->GetActorRotation().Roll * .8f));
		if (bAim && Vehicle->GunsOf(Seat).Num()) Fov = 48.f;
	}
	else if (W) Fov = FMath::Lerp(Set.Fov + SprintT * 5.f, FMath::Min(Set.Fov, W->ZoomFov * Set.Fov / 90.f), FMath::SmoothStep(0.f, 1.f, AimT));
	FovNow = FMath::FInterpTo(FovNow, Fov, Dt, 18.f);
	Camera->SetFieldOfView(FovNow);
	Camera->SetFirstPersonFieldOfView(FMath::Lerp(64.f, 54.f, AimT));
	Camera->GetCameraView(Dt, Out);
	const int32 Mode = ViewMode();
	Lamp->SetVolumetricScatteringIntensity(Mode == 2 ? .06f : 1.f);            // no dazzling fog in front of the own face
	if (Mode) ThirdPerson(Dt, Mode, Out);
	else { ThirdDist = ThirdSide = 0.f; }
	// a drone pilot can look at himself
	ShowBody(Mode != 0 || (Vehicle && Vehicle->Id == TEXT("Drone")), Mode != 0 && !Vehicle && ThirdDist < 62.f);
}

void ATCCharacter::StayReady(float Seconds) { ReadyUntil = FMath::Max(ReadyUntil, float(GetWorld()->GetTimeSeconds()) + Seconds); }

// ------------------------------------------------------------------ views
int32 ATCCharacter::ViewMode() const
{
	if (!IsLocallyControlled() || bScoped) return 0;
	return FMath::Clamp(UTCSettings::Get().View, 0, 2);
}

void ATCCharacter::CycleView()
{
	UTCSettings& S = UTCSettings::Get();
	S.View = (FMath::Clamp(S.View, 0, 2) + 1) % 3;
	S.Store();
	ThirdDist = ThirdSide = 0.f;
	static const TCHAR* N[] = {TEXT("Through your own eyes"), TEXT("From behind"), TEXT("From the front")};
	ClientNote_Implementation(N[S.View], 0);
	if (UTCFx* Fx = UTCFx::Get(this)) Fx->Play2D(TEXT("Tick"), .3f, 1.f + S.View * .1f);
	// start above the roof line instead of staring at a tailgate
	if (Vehicle && S.View == 1) if (AController* C = GetController()) { FRotator R = C->GetControlRotation(); if (FMath::Abs(FRotator::NormalizeAxis(R.Pitch)) < 6.f) { R.Pitch = -9.f; C->SetControlRotation(R); } }
}

FVector ATCCharacter::AimFrom() const { return ViewMode() == 1 ? ThirdFrom : Camera->GetComponentLocation(); }
FVector ATCCharacter::AimDir() const { return ViewMode() == 1 ? ThirdDir : Vehicle ? GetControlRotation().Vector() : Camera->GetForwardVector(); }

/** Own body: hidden through the eyes (its shadow stays), shown from outside, hidden again when a wall presses the view into it. */
void ATCCharacter::ShowBody(bool bSeen, bool bTooClose)
{
	if (bSeen != bBodySeen)
	{
		bBodySeen = bSeen;
		const EFirstPersonPrimitiveType T = bSeen ? EFirstPersonPrimitiveType::None : EFirstPersonPrimitiveType::WorldSpaceRepresentation;
		GetMesh()->SetFirstPersonPrimitiveType(T);
		GunTP->SetFirstPersonPrimitiveType(T);
		HookTP->SetFirstPersonPrimitiveType(T);
	}
	bTooClose &= bSeen;
	if (bTooClose != bBodyClose)
	{
		bBodyClose = bTooClose;
		GetMesh()->SetOwnerNoSee(bTooClose);
		GunTP->SetOwnerNoSee(bTooClose);
		HookTP->SetOwnerNoSee(bTooClose);
	}
}

/**
 * Pulls the view out of the head: over the right shoulder or in front of the face, and around the whole vehicle when riding.
 * The pivot lies on the crosshair ray, so whatever the crosshair touches is what gets hit, used or built on.
 */
void ATCCharacter::ThirdPerson(float Dt, int32 Mode, FMinimalViewInfo& Out)
{
	const bool bFront = Mode == 2;
	const float Far = FMath::Clamp(UTCSettings::Get().ViewDistance, .5f, 2.f);
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ViewProbe), false, this);
	FCollisionResponseParams R;
	R.CollisionResponse.SetResponse(ECC_Pawn, ECR_Ignore);              // people do not push the view around
	if (!Trees.IsValid()) for (TActorIterator<ATCScatter> It(GetWorld()); It; ++It) { Trees = *It; break; }
	if (AActor* T = Trees.Get()) Q.AddIgnoredActor(T);                      // nor does every trunk along the road
	FRotator Look = GetControlRotation();
	Look.Pitch = FRotator::NormalizeAxis(Look.Pitch) + ViewKick * .25f;
	Look.Roll = 0.f;
	if (bFront) Look.Pitch = FMath::Clamp(Look.Pitch, bDown ? 16.f : -14.f, 65.f);          // looking down must not bury the view in the ground
	const FVector Dir = Look.Vector();
	FVector Eye, Pivot;
	double Want, Fat;
	if (Vehicle && Vehicle->Def)
	{
		Q.AddIgnoredActor(Vehicle);
		for (AActor* A : Vehicle->Seats) if (A) Q.AddIgnoredActor(A);
		Eye = Vehicle->GetActorLocation();
		Pivot = Eye + FVector(0, 0, Vehicle->Def->CamHeight * (bFront ? 36.f : 58.f));
		Want = Vehicle->Def->CamDist * 100.f * Far;
		Fat = 24.0;
	}
	else
	{
		Eye = GetActorLocation() + FVector(0, 0, CrouchZ + (bDown ? -58.f : 0.f) - 40.f * SitT);
		const float A = FMath::SmoothStep(0.f, 1.f, AimT);
		ThirdSide = FMath::FInterpTo(ThirdSide, 1.f, Dt, 7.f);
		const FVector Side = FRotationMatrix(FRotator(0, Look.Yaw, 0)).GetUnitAxis(EAxis::Y);
		Pivot = bFront ? Eye - FVector(0, 0, 9) : Eye + (Side * FMath::Lerp(50.f, 44.f, A) + FVector(0, 0, FMath::Lerp(9.f, 5.f, A))) * ThirdSide;
		Want = bFront ? 235.0 * Far : FMath::Lerp(265.f * Far, 118.f, A);
		Fat = 13.0;
	}
	FHitResult H;
	const FCollisionShape Ball = FCollisionShape::MakeSphere(Fat);
	UWorld* W = GetWorld();
	if (W->SweepSingleByChannel(H, Eye, Pivot, FQuat::Identity, ECC_Pawn, Ball, Q, R)) Pivot = Eye + (Pivot - Eye) * FMath::Max(0.f, H.Time - .02f);
	const FVector Way = bFront ? Dir : -Dir;
	if (!Vehicle && Way.Z > .02)
	{
		// ceiling tiles have no collision: stay below them
		const ATCOffice* O = ATCOffice::Closest(this, Eye, 12000.f);
		const FTCRoom* In = O ? O->RoomAt(Eye) : nullptr;
		if (In && In->Type != ETCRoom::Stairs) Want = FMath::Clamp((O->GetActorLocation().Z + In->Floor * TC::Storey + (In->Floor < 0 ? 330.0 : 312.0) - Pivot.Z) / Way.Z, 8.0, Want);
	}
	double Free = Want;
	if (W->SweepSingleByChannel(H, Pivot, Pivot + Way * Want, FQuat::Identity, ECC_Pawn, Ball, Q, R)) Free = FMath::Max(8.0, H.Distance - 3.0);
	// in at once, out gently
	ThirdDist = Free < ThirdDist ? float(Free) : FMath::FInterpTo(ThirdDist, float(Free), Dt, Vehicle ? 5.f : 9.f);
	Out.Location = Pivot + Way * ThirdDist;
	Out.Rotation = bFront ? (-Dir).Rotation() : Look;
	if (Vehicle && Vehicle->Def) Out.FOV += 7.f * FMath::Clamp(Vehicle->Speed() / FMath::Max(100.f, Vehicle->Def->MaxSpeed * 100.f), 0.f, 1.f);
	ThirdFrom = Pivot;
	ThirdDir = Dir;
}

// ------------------------------------------------------------------ flying
bool ATCCharacter::CanFly() const
{
	const ATCGameState* GS = ATCGameState::Get(this);
	return GS && GS->Rules.bCreative && !Vehicle && !Sit.b && !bDown;
}

void ATCCharacter::SetFly(bool b)
{
	b &= CanFly();
	if (b == bFly) return;
	bFly = b;
	FlyLift = 0.f;
	UCharacterMovementComponent* M = GetCharacterMovement();
	if (b && bIsCrouched) UnCrouch();
	if (!Vehicle && !bDown) M->SetMovementMode(b ? MOVE_Flying : MOVE_Falling);
	if (b) M->Velocity.Z = FMath::Max(M->Velocity.Z, 0.0);
	if (IsLocallyControlled())
	{
		const UTCSettings& S = UTCSettings::Get();
		ClientNote_Implementation(b ? FString::Printf(TEXT("Flying. %s up, %s down, %s fast."), *S.KeyName(TEXT("Jump")), *S.KeyName(TEXT("Crouch")), *S.KeyName(TEXT("Sprint"))) : TEXT("Back on your feet"), 0);
		if (UTCFx* Fx = UTCFx::Get(this)) Fx->Play2D(TEXT("Tick"), .35f, b ? 1.3f : .9f);
		if (!HasAuthority()) ServerFly(b);
	}
}

void ATCCharacter::ServerFly_Implementation(bool b) { SetFly(b); }

void ATCCharacter::TickFly()
{
	UCharacterMovementComponent* M = GetCharacterMovement();
	if (!CanFly()) { bFly = false; if (!Vehicle && !bDown) M->SetMovementMode(MOVE_Falling); return; }
	if (M->MovementMode != MOVE_Flying) M->SetMovementMode(MOVE_Flying);          // teleports and pushes drop it
	if (!IsLocallyControlled()) return;
	const UTCTerrain* T = UTCTerrain::Get(this);
	const FVector P = GetActorLocation();
	bool bCeiling = T && P.Z - T->Height(P.X, P.Y) > 90000.f;
	const ATCOffice* O = ATCOffice::Closest(this, P, 12000.f);
	const FTCRoom* In = O ? O->RoomAt(P) : nullptr;
	if (In && In->Type != ETCRoom::Stairs && P.Z + 97.0 > O->GetActorLocation().Z + In->Floor * TC::Storey + (In->Floor < 0 ? 330.0 : 312.0))
	{
		// ceiling tiles have no collision: keep the head below them
		bCeiling = true;
		M->Velocity.Z = FMath::Min(M->Velocity.Z, 0.0);
	}
	if (FlyLift != 0.f && !(FlyLift > 0.f && bCeiling)) AddMovementInput(FVector::UpVector, FlyLift);
	if (FlyLift < 0.f)
	{
		// touching down ends it
		FFindFloorResult F;
		M->FindFloor(GetCapsuleComponent()->GetComponentLocation(), F, false);
		if (F.IsWalkableFloor() && F.GetDistanceToFloor() < 5.f) SetFly(false);
	}
}

FVector ATCCharacter::LookPoint(float Range, AActor** OutActor) const
{
	const FVector A = AimFrom(), B = A + AimDir() * Range;
	FHitResult H;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(Look), false, this);
	if (Vehicle) Q.AddIgnoredActor(Vehicle);
	FVector E = B;
	if (GetWorld()->LineTraceSingleByChannel(H, A, B, TC::Shot, Q))
	{
		E = H.ImpactPoint;
		if (OutActor) *OutActor = H.GetActor();
	}
	else if (const UTCTerrain* T = UTCTerrain::Get(this)) T->Raycast(A, B, E);
	FTCTrollHit Th;
	if (const ATCTrollgeManager* TM = ATCTrollgeManager::Get(this)) if (TM->RayCast(A, E, 30.f, Th)) E = Th.Point;
	return E;
}

// ------------------------------------------------------------------ using things
/** Whose vehicle it is, and what it carries. */
static FString VehicleNote(const ATCVehicle* V)
{
	const ATCGameState* GS = ATCGameState::Get(V);
	FString S;
	if (V->Base > 0 && GS && GS->Offices.IsValidIndex(V->Base) && GS->Offices[V->Base]) S = FString::Printf(TEXT("   belongs to %s"), *GS->Offices[V->Base]->OfficeName);
	else if (V->Base < 0) S = TEXT("   abandoned");
	if (V->Cargo.Bulk() >= 1.f) S += FString::Printf(TEXT("   on board: %s"), *TC::Goods(V->Cargo));
	return S;
}

static const TCHAR* UseText(ETCUse U)
{
	static const TCHAR* T[] = {TEXT(""), TEXT("Change loadout"), TEXT("Refill ammunition"), TEXT("Open research"), TEXT("Open radio"), TEXT("Plan missions"), TEXT("Treat wounds"), TEXT("Eat"), TEXT("Drink"), TEXT("Sleep"), TEXT("Elevator"), TEXT("Relax"), TEXT("Study the specimen")};
	return T[int32(U)];
}

void ATCCharacter::TickFocus()
{
	// somebody who sits can still talk, read the screen or get up
	const bool bGetUp = Sit.b;
	struct FLast
	{
		ATCCharacter* C;
		bool b;
		~FLast()
		{
			if (!b || !C->Focus.Text.IsEmpty()) return;
			const bool bWork = C->SitWork != ETCShift::None;
			static const TCHAR* const Job[] = {TEXT("Stand up"), TEXT("Do the paperwork   (any step gets you up)"), TEXT("Look through the samples   (any step gets you up)"), TEXT("Search the radio   (any step gets you up)")};
			C->Focus.Chair = bWork ? 3 : 2;
			C->Focus.Text = FString::Printf(TEXT("[%s] %s"), *UTCSettings::Get().KeyName(TEXT("Use")), Job[int32(C->SitWork) & 3]);
		}
	} Last{this, bGetUp};
	FocusWait -= GetWorld()->GetDeltaSeconds();
	if (FocusWait > 0.f) return;
	FocusWait = .06f;
	FTCFocus F;
	const FString E = UTCSettings::Get().KeyName(TEXT("Use"));
	if (IsValid(Pool)) { Focus = F; return; }
	NetFoe = 0;
	if (const FTCWeaponDef* W = Weapon(); W && W->Kind == ETCWeaponKind::Capture && !Vehicle && !Sit.b)
	{
		// what a net would catch, before it is shot
		const ATCTrollgeManager* TM = ATCTrollgeManager::Get(this);
		const ATCGameState* GS = ATCGameState::Get(this);
		const ATCOffice* O = GS ? GS->HQ() : nullptr;
		const int32 I = NetTarget(AimFrom(), AimDir());
		const int32 Room = O ? O->Stats.Cells - O->Specimens.Num() : 0;
		bNetOk = false;
		if (I != INDEX_NONE)
		{
			const FTCTroll& T = TM->Trolls[I];
			const float M = FVector::Dist(TM->AimPoint(I), GetActorLocation()) / 100.f;
			FString Why;
			bNetOk = TM->CanCatch(I, Why);
			if (bNetOk && M > W->Range) { bNetOk = false; Why = TEXT("too far"); }
			if (bNetOk && Room <= 0) { bNetOk = false; Why = O && O->Stats.Cells ? TEXT("every cell is taken") : TEXT("no containment cell yet"); }
			NetFoe = T.Id;
			NetSay = FString::Printf(TEXT("%s   %.0f m   %s"), TC::PhaseName(T.Phase), M, bNetOk ? TEXT("can be caught") : *Why);
		}
	}
	if (Vehicle)
	{
		F.Text = FString::Printf(TEXT("[%s] Leave %s"), *E, Vehicle->Def ? Vehicle->Def->Name : TEXT("vehicle"));
		Focus = F;
		return;
	}
	if (Carry)
	{
		FVector Bed;
		const bool bBed = TCDuty::FreeBed(this, Bed);
		F.Duty = bBed ? 5 : 6;
		F.DutyAt = Bed;
		F.Text = bBed ? FString::Printf(TEXT("[%s] Lay %s on the bed"), *E, *Carry->PersonName) : FString::Printf(TEXT("[%s] Put %s down"), *E, *Carry->PersonName);
		Focus = F;
		return;
	}
	const FVector A = AimFrom(), D = AimDir();
	FHitResult H;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(Focus), false, this);
	const bool b = GetWorld()->LineTraceSingleByChannel(H, A, A + D * 330.f, ECC_GameTraceChannel3, Q);
	AActor* On = b ? H.GetActor() : nullptr;
	const FVector P = b ? H.ImpactPoint : A + D * 200.f;
	// the console of the Soldier Lab, unless somebody stands in front of it
	const ATCOffice* HQ = ATCOffice::Closest(this, A, 14000.f);
	if (ATCSoldierLab* L = HQ ? HQ->LabActor.Get() : nullptr)
	{
		float Far = 0.f;
		L->Hover = Cast<ATCNpc>(On) ? INDEX_NONE : L->Aim(A, D, 290.f, &Far);
		if (L->Hover != INDEX_NONE && (!b || H.Distance > Far - 22.f))
		{
			const FString Why = L->Trouble(L->Hover);
			F.Lab = L;
			F.Button = L->Hover;
			F.Text = Why.IsEmpty() ? FString::Printf(TEXT("[%s] %s"), *E, *L->Prompt(L->Hover)) : FString::Printf(TEXT("%s   (%s)"), *L->Prompt(L->Hover), *Why);
			Focus = F;
			return;
		}
		L->Hover = INDEX_NONE;
	}
	UTCDuty* Du = UTCDuty::Get(this);
	const double Far = b ? double(H.Distance) : 330.0;
	const FName InHand = Weapon() ? Weapon()->Id : NAME_None;
	const bool bBuilder = Weapon() && Weapon()->Kind == ETCWeaponKind::Manipulator;
	if (!Sit.b && !bDown)
	{
		// whoever stands in the way does not matter when somebody or something needs help
		const double Past = Cast<ATCNpc>(On) || Cast<ATCCharacter>(On) ? 330.0 : Far;
		// something that burns, leaks or throws sparks
		TArray<ATCTroubleSpot*> Bad3;
		UTCDuty::Troubles(this, Bad3);
		for (ATCTroubleSpot* X : Bad3)
		{
			const FVector C = X->Heart();
			const double Along = (C - A) | D;
			if (Along < 0.0 || Along > 330.0 || Along > Past + 70.0 || FMath::PointDistToLine(C, D, A) > (X->Kind == ETCTrouble::Fire ? 75.0 : 55.0)) continue;
			const bool bTool = InHand == X->Tool();
			F.Actor = X;
			if (X->Kind == ETCTrouble::Fire && bTool) F.Text = FString::Printf(TEXT("[%s] Hold: spray at the heart of the fire"), *UTCSettings::Get().KeyName(TEXT("Fire")));
			else
			{
				F.Hold = ETCHold::Repair;
				F.Text = FString::Printf(TEXT("[%s] Hold: %s"), *E, X->Kind == ETCTrouble::Fire ? TEXT("beat out the flames   (faster: the extinguisher beside the elevator)") : X->Kind == ETCTrouble::Pipe ? (bTool ? TEXT("tighten the pipe") : TEXT("press it shut with your hands   (faster: the wrench beside the elevator)"))
					: bTool ? TEXT("change the fuses") : TEXT("change the fuses by hand   (faster: the wrench beside the elevator)"));
			}
			Focus = F;
			return;
		}
		// somebody who cannot get up, or lies in a bed with a wound (the bed is in front of them)
		ATCNpc* Low = nullptr;
		double Least = 46.0;
		for (TActorIterator<ATCNpc> It(GetWorld()); It; ++It)
		{
			if (It->bDead || It->CarriedBy || !Reach(It->GetActorLocation(), 340.f)) continue;
			if (!It->bFallen && !(It->Activity == TEXT("Wounded") && It->NeedsBandage())) continue;
			const FVector P0 = It->GetActorLocation() + FVector(0, 0, 16), W0 = It->GetActorForwardVector();
			FVector Q0, Q1;
			FMath::SegmentDistToSegmentSafe(A, A + D * FMath::Min(Past + (It->bFallen ? 40.0 : 95.0), 330.0), P0 - W0 * 85.0, P0 + W0 * 70.0, Q0, Q1);
			if (const double Off = FVector::Dist(Q0, Q1); Off < Least) { Least = Off; Low = *It; }
		}
		if (Low)
		{
			F.Actor = Low;
			F.Duty = Low->bFallen ? 7 : 0;
			F.Hold = Low->NeedsBandage() ? ETCHold::Bandage : ETCHold::None;
			F.Text = Low->bFallen ? FString::Printf(TEXT("[%s] Pick up %s%s"), *E, *Low->PersonName, F.Hold != ETCHold::None ? TEXT("   (hold: stop the bleeding)") : TEXT("")) : FString::Printf(TEXT("[%s] Talk to %s   (hold: bandage)"), *E, *Low->PersonName);
			Focus = F;
			return;
		}
		// tools on the wall
		if (const int32 T = bBuilder ? 0 : TCDuty::ToolAt(HQ, A, D, Far))
		{
			const FName Id = T == 1 ? FName(TEXT("Extinguisher")) : FName(TEXT("Wrench"));
			const FTCSlot* S = Bag.FindByPredicate([Id](const FTCSlot& Q1) { return Q1.Id == Id; });
			F.Duty = uint8(T);
			F.Text = FString::Printf(TEXT("[%s] %s"), *E, InHand == Id && S && (T == 2 || S->Mag >= 100) ? (T == 1 ? TEXT("Hang the extinguisher back") : TEXT("Put the wrench back")) : InHand == Id ? TEXT("Take a full one") : T == 1 ? TEXT("Take the fire extinguisher") : TEXT("Take the wrench"));
			Focus = F;
			return;
		}
	}
	// work comes before the screen in front of the chair (the tablet shows the same pages), people come before work
	if (Sit.b && SitWork != ETCShift::None && !Cast<ATCNpc>(On) && !Cast<ATCCharacter>(On)) { Focus = F; return; }
	// a chair, unless somebody is in the way
	FTCSeat Chair;
	if (!Sit.b && !bDown && !bFly && !Cast<ATCNpc>(On) && !Cast<ATCVehicle>(On) && !Cast<ATCLoot>(On) && !(Weapon() && Weapon()->Kind == ETCWeaponKind::Manipulator)
		&& TCSeats::Look(this, A, D, b ? double(H.Distance) : 300.0, Chair) && Reach(Chair.P, 260.f) && !TCSeats::Taken(GetWorld(), Chair.P, true, this))
	{
		F.Chair = 1;
		F.ChairAt = Chair.P;
		F.Text = FString::Printf(TEXT("[%s] Sit down"), *E);
		Focus = F;
		return;
	}
	if (ATCNpc* N = Cast<ATCNpc>(On)) { if (!N->bDead) { F.Actor = N; F.Text = FString::Printf(TEXT("[%s] %s to %s, %s"), *E, N->bAsks ? TEXT("Listen") : TEXT("Talk"), *N->PersonName, TC::RoleName(N->Look.Role)); if (N->NeedsBandage() && !Sit.b) { F.Hold = ETCHold::Bandage; F.Text += TEXT("   (hold: bandage)"); } } }
	else if (ATCVehicle* V = Cast<ATCVehicle>(On)) { if (V->Hp > 0 || !HasAuthority()) { F.Actor = V; F.Text = FString::Printf(TEXT("[%s] Enter %s (%d/%d)%s"), *E, V->Def ? V->Def->Name : TEXT("vehicle"), V->NumRiders(), V->Seats.Num(), *VehicleNote(V)); } }
	else if (ATCLoot* L = Cast<ATCLoot>(On)) { F.Actor = L; F.Text = FString::Printf(TEXT("[%s] Take: %s"), *E, *L->Describe()); }
	else if (ATCCharacter* C = Cast<ATCCharacter>(On)) { if (C->bDown) { F.Actor = C; F.Text = FString::Printf(TEXT("[%s] Help up"), *E); } }
	else if (ATCBuildable* B = Cast<ATCBuildable>(On))
	{
		// a fridge or a radio that was carried somewhere else still works
		if (const FTCKit* K = B->UseNear(P); K && B->Office && !(Weapon() && Weapon()->Kind == ETCWeaponKind::Manipulator))
		{
			F.Use = {ETCUse(K->Type), B->Office->ToLocal(P), K->Size};
			F.Office = B->Office;
			F.Text = FString::Printf(TEXT("[%s] %s"), *E, UseText(F.Use.Type));
			Focus = F;
			return;
		}
		const FString Pr = B->Prompt();
		if (!Pr.IsEmpty() && !(Weapon() && Weapon()->Kind == ETCWeaponKind::Manipulator)) { F.Actor = B; F.Text = FString::Printf(TEXT("[%s] %s"), *E, *Pr); }
	}
	// the table where the day is planned
	if (F.Text.IsEmpty() && HQ && HQ->IsHQ() && b && !bBuilder)
	{
		const FTCRoom* Rm = HQ->RoomAt(P);
		FTransform X;
		double Half = 0.0;
		if (Rm && Rm->Type == ETCRoom::Meeting && TCDuty::TableNear(HQ, P, 420.0, X, Half))
		{
			const FVector Q1 = X.InverseTransformPosition(P);
			FString Why;
			if (FMath::Abs(Q1.X) < Half + 12.0 && FMath::Abs(Q1.Y) < 100.0 && Q1.Z > 20.0 && Q1.Z < 130.0)
			{
				if (UTCDuty::BriefingOpen(this, Why)) { F.Duty = 4; F.Text = FString::Printf(TEXT("[%s] Hold the morning briefing"), *E); }
				else if (!Sit.b) F.Text = Why;
				Focus = F;
				return;
			}
		}
	}
	if (F.Text.IsEmpty() && !bBuilder && !Sit.b && !bDown && UTCPlay::FocusAt(this, A, D, Far, E, F)) { Focus = F; return; }
	if (F.Text.IsEmpty() && Du && !bBuilder)
	{
		if (const UTCDuty::FInfo* I = Du->InfoAt(A, D, FMath::Min(Far, 300.0)))
		{
			if (I->Text.IsEmpty()) { F.Duty = 8; F.DutyAt = FVector(I->Room, 0, 0); F.Text = FString::Printf(TEXT("[%s] Make this your office"), *E); }
			else F.Text = I->Text;
			Focus = F;
			return;
		}
	}
	if (F.Text.IsEmpty())
	{
		if (ATCOffice* O = ATCOffice::Closest(this, A, 14000.f))
		{
			if (O->IsReady())
			{
				const FVector Lp = O->ToLocal(P);
				double Best = 1e18;
				for (const FTCUseDef& U : O->Plan.Uses)
				{
					const double Ds = FVector::DistSquared(U.P, Lp);
					if (Ds < FMath::Square(U.Radius) && Ds < Best && FMath::Abs(U.P.Z - Lp.Z) < 170)
					{
						Best = Ds;
						F.Use = U;
					}
				}
				if (O->InCab(Camera->GetComponentLocation())) F.Use.Type = ETCUse::Elevator;
				if (F.Use.Type != ETCUse::None)
				{
					F.Office = O;
					F.Text = FString::Printf(TEXT("[%s] %s"), *E, UseText(F.Use.Type));
				}
			}
		}
	}
	Focus = F;
}

void ATCCharacter::Interact()
{
	ATCPlayerController* C = PC();
	if (!C || bDown) return;
	if (Vehicle) { ServerUseActor(Vehicle); return; }
	if (Focus.Chair == 1) { ServerSit(Focus.ChairAt); return; }
	if (Focus.Chair == 2) { ServerStand(); return; }
	if (Focus.Chair == 3) { C->OpenShift(SitWork); return; }
	if (Focus.Duty == 4) { C->Open(ETCPanel::Briefing); return; }
	if (Focus.Duty == 10) { C->Open(ETCPanel::Arcade); return; }
	if (Focus.Duty) { ServerDuty(Focus.Duty, Focus.Actor.Get(), Focus.DutyAt); return; }
	if (Cast<ATCTroubleSpot>(Focus.Actor.Get())) { ClientNote_Implementation(TEXT("Keep the key pressed."), 0); return; }
	if (Focus.Lab.IsValid()) { ServerLabPress(Focus.Lab.Get(), uint8(Focus.Button)); return; }
	if (ATCNpc* N = Cast<ATCNpc>(Focus.Actor.Get())) { C->OpenDialogue(N); return; }
	if (ATCBuildable* B = Cast<ATCBuildable>(Focus.Actor.Get()))
	{
		if (!B->Def) return;
		switch (B->Def->Func)
		{
		case ETCFunc::WeaponRack: C->Open(ETCPanel::Loadout); return;
		case ETCFunc::Computer: case ETCFunc::Lab: C->OpenTab(ETCTab::Research); return;
		case ETCFunc::RadioTower: C->OpenTab(ETCTab::Radio); return;
		case ETCFunc::VehiclePad: case ETCFunc::Helipad: C->OpenTab(ETCTab::Vehicles); return;
		case ETCFunc::Superweapon: C->OpenTab(ETCTab::Overview); return;
		default: break;
		}
	}
	if (Focus.Actor.IsValid()) { ServerUseActor(Focus.Actor.Get()); return; }
	if (Focus.Use.Type != ETCUse::None && Focus.Office.IsValid())
	{
		switch (Focus.Use.Type)
		{
		case ETCUse::Loadout: C->Open(ETCPanel::Loadout); return;
		case ETCUse::Research: C->OpenTab(ETCTab::Research); return;
		case ETCUse::Radio: C->OpenTab(ETCTab::Radio); return;
		case ETCUse::WarTable: C->OpenTab(ETCTab::Missions); return;
		case ETCUse::Elevator:
			C->LiftOffice = Focus.Office;
			if (Focus.Office->InCab(Camera->GetComponentLocation())) C->Open(ETCPanel::Lift);
			else ServerLift(Focus.Office.Get(), int8(Focus.Office->FloorAt(GetActorLocation().Z - 60)));
			return;
		default: ServerUseSpot(Focus.Office.Get(), uint8(Focus.Use.Type), Focus.Office->ToWorld(Focus.Use.P)); return;
		}
	}
}

void ATCCharacter::UsePress()
{
	if (Focus.Hold == ETCHold::None || !Focus.Actor.IsValid() || Vehicle || bDown) { Interact(); return; }
	bUsing = true;
	UseT = 0.f;
}

/** Short press or long one? And is the key still down? */
void ATCCharacter::TickUse(float Dt)
{
	if (!bUsing) return;
	if (UseT >= 0.f)
	{
		UseT += Dt;
		if (!bUseDown) { bUsing = false; Interact(); }
		else if (UseT > .22f)
		{
			UseT = -1.f;
			UseOn = Focus.Actor;
			if (Focus.Hold != ETCHold::None && UseOn.IsValid()) ServerHold(Focus.Hold, UseOn.Get());
			else bUsing = false;
		}
		return;
	}
	if (bUseDown && UseOn.IsValid() && Focus.Actor == UseOn && !bDown && !Vehicle) return;
	bUsing = false;
	ServerHold(ETCHold::None, nullptr);
}

void ATCCharacter::ServerHold_Implementation(ETCHold Kind, AActor* On)
{
	Busy = ETCHold::None;
	BusyOn = nullptr;
	BusyPct = 0;
	BusyT = 0.f;
	if (Kind == ETCHold::None || !On || bDown || Vehicle || Sit.b || Carry || !Reach(On->GetActorLocation(), 360.f)) return;
	if (Kind == ETCHold::Repair && !Cast<ATCTroubleSpot>(On)) return;
	if (Kind == ETCHold::Bandage)
	{
		const ATCNpc* N = Cast<ATCNpc>(On);
		const ATCGameState* GS = ATCGameState::Get(this);
		if (!N || !N->NeedsBandage()) return;
		if (GS->HQ() && GS->HQ()->Stock[ETCRes::Medicine] < 1.f && !GS->Rules.bCreative) { ClientNote(TEXT("Out of medicine."), 1); return; }
	}
	Busy = Kind;
	BusyOn = On;
}

void ATCCharacter::TickBusy(float Dt)
{
	if (Busy == ETCHold::None) return;
	auto Stop = [this] { Busy = ETCHold::None; BusyOn = nullptr; BusyPct = 0; BusyT = 0.f; };
	if (!IsValid(BusyOn) || bDown || Vehicle || Sit.b || !Reach(BusyOn->GetActorLocation(), 380.f)) { Stop(); return; }
	if (ATCTroubleSpot* X = Cast<ATCTroubleSpot>(BusyOn))
	{
		if (X->bOver) { Stop(); return; }
		X->Work(Dt / (X->Kind != ETCTrouble::Fire && Weapon() && Weapon()->Id == X->Tool() ? 5.5f : 19.f), this);
		BusyPct = uint8(100 - X->Left);
		return;
	}
	ATCNpc* N = Cast<ATCNpc>(BusyOn);
	if (!N || !N->NeedsBandage()) { Stop(); return; }
	BusyT += Dt;
	BusyPct = uint8(FMath::Min(100.f, BusyT / 2.8f * 100.f));
	if (BusyT < 2.8f) return;
	Stop();
	ATCGameState* GS = ATCGameState::Get(this);
	if (ATCOffice* HQ = GS->HQ()) HQ->Stock[ETCRes::Medicine] = FMath::Max(0.f, HQ->Stock[ETCRes::Medicine] - 1.f);
	if (UTCFx* Fx = UTCFx::Get(this)) Fx->PlayAt(TEXT("Heal"), GetActorLocation(), .6f, 1.f, 1500.f);
	if (N->bFallen) { N->bBound = true; N->Say(TEXT("It stopped... thank you."), 3.5f); N->ForceNetUpdate(); ClientNote(TEXT("The bleeding has stopped. They still need a bed in the infirmary."), 0); return; }
	N->Heal(42.f);
	if (FTCPerson* P = N->Data())
	{
		P->Sanity = FMath::Min(100.f, P->Sanity + 8.f);
		P->Trust = FMath::Min(1.f, P->Trust + .1f);
		if (UTCDuty* Du = UTCDuty::Get(this)) Du->Met(*P, 8.f, 0.f);
	}
	static const TCHAR* const L[] = {TEXT("You are good at this, Director."), TEXT("That hardly hurt. That was a lie."), TEXT("Thank you. Really."), TEXT("Tell the doctor you did it. I want to see their face.")};
	N->Say(L[FMath::RandRange(0, 3)], 4.f);
	ClientNote(FString::Printf(TEXT("%s is at %d %%."), *N->PersonName, N->HealthPct), 0);
}

void ATCCharacter::ServerDuty_Implementation(uint8 What, AActor* On, FVector_NetQuantize At)
{
	UTCDuty* Du = UTCDuty::Get(this);
	const ATCGameState* GS = ATCGameState::Get(this);
	ATCOffice* HQ = GS ? GS->HQ() : nullptr;
	if (!Du || !HQ || bDown || Vehicle) return;
	switch (What)
	{
	case 1: case 2:
	{
		bool b = FVector::DistSquared(HQ->ToWorld(TCDuty::Cabinet(HQ->FloorAt(GetActorLocation().Z - 40)).GetLocation()) + FVector(0, 0, 88), GetActorLocation()) < FMath::Square(380.0);
		const FVector L = HQ->ToLocal(GetActorLocation());
		if (!b && What == 1) for (const FTCPiece& P : HQ->Plan.Pieces) if (P.Mesh && FCString::Strcmp(P.Mesh, TEXT("Furniture/SM_Fur_Extinguisher")) == 0 && FVector::DistSquared(P.T.GetLocation() + FVector(0, 0, 88), L) < FMath::Square(360.0)) { b = true; break; }
		if (b && !Carry) ClientNote(Du->TakeTool(this, What), 0);
		break;
	}
	case 5:
		if (IsValid(Carry))
		{
			ATCNpc* N = Carry;
			int32 Best = INDEX_NONE;
			double D = FMath::Square(130.0);
			for (int32 i = 0; i < HQ->Spots.Num(); ++i) if (HQ->Spots[i].Type == ETCSpot::Patient) if (const double Q = FVector::DistSquared(HQ->ToWorld(HQ->Spots[i].P), At); Q < D) { D = Q; Best = i; }
			if (Best != INDEX_NONE && N->LieDown(Best))
			{
				Du->Deed(this, ETCDeed::Medic);
				N->Say(TEXT("A bed. A real bed."), 3.5f);
				ClientNote(FString::Printf(TEXT("%s will live. Hold the use key to put a bandage on."), *N->PersonName), 2);
			}
			else ClientNote(TEXT("Somebody has this bed already."), 1);
		}
		break;
	case 6: if (IsValid(Carry)) Carry->PutDown(GetActorLocation(), GetActorRotation().Yaw); break;
	case 7:
		if (ATCNpc* N = Cast<ATCNpc>(On); N && N->bFallen && !N->bDead && !N->CarriedBy && !Carry && !Sit.b && Reach(N->GetActorLocation(), 360.f))
		{
			ServerHold_Implementation(ETCHold::None, nullptr);
			if (bIsCrouched) UnCrouch();
			Carry = N;
			N->PickUp(this);
			OnRep_Carry();
			ForceNetUpdate();
		}
		break;
	case 9: case 11: case 12: UTCPlay::Use(this, What, On); break;
	case 8: if (Du->Claim(this, FMath::RoundToInt32(At.X))) ClientNote(TEXT("This is your office now. Your name is on the door."), 2); break;
	default: break;
	}
}

void ATCCharacter::OnRep_Pool()
{
	bTrigger = bAlt = bAim = bSprint = false;
	GunTP->SetVisibility(!Pool && !Carry && !Sit.b);
	if (Pool) GetCharacterMovement()->StopMovementImmediately();
	if (Pool && IsLocallyControlled())
	{
		Pool->MyPower = 0.f;
		Pool->MySpin = FVector2f::ZeroVector;
		Pool->MyYaw = Pool->GetActorTransform().InverseTransformVectorNoScale(GetActorForwardVector()).Rotation().Yaw;
	}
	FocusWait = 0.f;
	Focus = FTCFocus();
}

void ATCCharacter::OnRep_Carry()
{
	GunTP->SetVisibility(!Carry && !Sit.b);
	bTrigger = bAlt = bAim = false;
	FocusWait = 0.f;
	Focus = FTCFocus();
	if (Carry) if (UTCFx* Fx = UTCFx::Get(this)) Fx->PlayAt(TEXT("Grab"), GetActorLocation(), .4f, .8f, 900.f);
}

void ATCCharacter::TakeUp(FName Id)
{
	const int32 I = Bag.IndexOfByPredicate([Id](const FTCSlot& S) { return S.Id == Id; });
	if (I == INDEX_NONE) return;
	Held = uint8(I);
	OnRep_Held();
	ForceNetUpdate();
}

void ATCCharacter::DropTool(FName Id)
{
	const int32 I = Bag.IndexOfByPredicate([Id](const FTCSlot& S) { return S.Id == Id; });
	if (I == INDEX_NONE) return;
	Bag.RemoveAt(I);
	if (Held == I) Held = 0;
	else if (Held > I) --Held;
	OnRep_Held();
	ForceNetUpdate();
}

void ATCCharacter::ServerLabPress_Implementation(ATCSoldierLab* L, uint8 Button)
{
	if (!L || bDown || !Reach(L->ButtonAt(Button), 480.f)) return;
	bool bOk = false;
	const FString Say = L->Press(Button, this, bOk);
	ClientNote(Say, bOk ? 0 : 1);
}

void ATCCharacter::ServerTestMove_Implementation(FVector_NetQuantize At)
{
#if !UE_BUILD_SHIPPING
	TeleportTo(At, GetActorRotation(), false, true);
#endif
}

void ATCCharacter::ServerUseActor_Implementation(AActor* A)
{
	if (!A || bDown) return;
	if (ATCVehicle* V = Cast<ATCVehicle>(A))
	{
		if (Vehicle == V) V->Leave(this);
		else if (!Vehicle && FVector::DistSquared(V->GetActorLocation(), GetActorLocation()) < FMath::Square(1500.f) && !V->Enter(this)) ClientNote(TEXT("No free seat."), 1);
		return;
	}
	if (!Reach(A->GetActorLocation(), 700.f)) return;
	if (ATCLoot* L = Cast<ATCLoot>(A)) ClientNote(L->Take(this), 0);
	else if (ATCBuildable* B = Cast<ATCBuildable>(A)) ClientNote(B->Use(this), 0);
	else if (ATCCharacter* C = Cast<ATCCharacter>(A)) { if (C->bDown) { C->bDown = false; C->Health = 35; C->OnRep_Down(); ClientNote(TEXT("Back on your feet, colleague."), 0); } }
}

void ATCCharacter::ServerUseSpot_Implementation(ATCOffice* O, uint8 Type, FVector_NetQuantize At)
{
	if (!O || bDown || !Reach(At, 500.f)) return;
	switch (ETCUse(Type))
	{
	case ETCUse::Ammo: ClientNote(Resupply(O), 0); break;
	case ETCUse::Heal:
		if (Health >= MaxHealth()) ClientNote(TEXT("You are in good shape."), 0);
		else if (O->Stock[ETCRes::Medicine] < 1) ClientNote(TEXT("The cabinet is empty."), 1);
		else { O->Stock[ETCRes::Medicine] -= 1; Health = FMath::Min(MaxHealth(), Health + 60); ClientNote(TEXT("Patched up."), 0); }
		break;
	case ETCUse::Eat:
		if (O->Stock[ETCRes::Food] < 1) ClientNote(TEXT("The fridge is empty."), 1);
		else { O->Stock[ETCRes::Food] -= 1; Food = FMath::Min(100.f, Food + 40); ClientNote(TEXT("You eat."), 0); }
		break;
	case ETCUse::Drink:
		if (O->Stock[ETCRes::Water] < 1) ClientNote(TEXT("The tap coughs. No water."), 1);
		else { O->Stock[ETCRes::Water] -= 1; Water = FMath::Min(100.f, Water + 45); ClientNote(TEXT("You drink."), 0); }
		break;
	case ETCUse::Sleep:
	{
		ATCGameState* GS = ATCGameState::Get(this);
		Energy = 100;
		Sanity = FMath::Min(100.f, Sanity + 14);
		// alone in the world: skip the night
		int32 N = 0;
		for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It) ++N;
		if (N == 1 && GS->IsNight() && !O->bAlarm && GS->Threat < .1f) { GS->SetHour(6.5f); ClientNote(TEXT("You sleep until dawn."), 0); }
		else ClientNote(TEXT("You rest for a while."), 0);
		break;
	}
	case ETCUse::Relax: Sanity = FMath::Min(100.f, Sanity + 5); ClientNote(TEXT("Old recordings. People laughing. It helps."), 0); break;
	case ETCUse::Specimen: ClientNote(O->Specimens.Num() ? TEXT("It is watching you too.") : TEXT("Empty. Catch one with the containment net gun."), 0); break;
	default: break;
	}
}

void ATCCharacter::ServerLift_Implementation(ATCOffice* O, int8 Floor) { if (O && FVector::DistSquared2D(O->GetActorLocation(), GetActorLocation()) < FMath::Square(6000.f)) O->CallLift(Floor); }

// ------------------------------------------------------------------ chairs
void ATCCharacter::ServerSit_Implementation(FVector_NetQuantize10 At)
{
	if (bDown || Vehicle || Sit.b || Carry || !Reach(At, 330.f)) return;
	TArray<FTCSeat> L;
	TCSeats::Near(this, At, 40.0, L);
	const FTCSeat* Best = nullptr;
	for (const FTCSeat& S : L) if (!Best || FVector::DistSquared(S.P, At) < FVector::DistSquared(Best->P, At)) Best = &S;
	if (!Best) return;
	if (TCSeats::Taken(GetWorld(), Best->P, true, this)) { ClientNote(TEXT("Somebody sits there already."), 1); return; }
	if (bFly) SetFly(false);
	if (bIsCrouched) { UnCrouch(); GetCharacterMovement()->UnCrouch(); }
	StoodAt = GetActorLocation();
	Sit.b = true;
	Sit.P = Best->P;
	Sit.Yaw = Best->Yaw;
	SitCheck = 1.f;
	OnRep_Sit();
	ForceNetUpdate();
}

void ATCCharacter::ServerStand_Implementation() { StandUp(); }

void ATCCharacter::StandUp(bool bMove)
{
	if (!Sit.b || !HasAuthority()) return;
	const FVector Chair = Sit.P;
	Sit.b = false;
	Shift = ETCShift::None;
	FVector To = GetActorLocation();
	if (bMove)
	{
		// back to where he came from; if something stands there by now, beside the chair
		const FVector F = FRotator(0, Sit.Yaw, 0).Vector(), R(-F.Y, F.X, 0);
		const FVector Try[] = {StoodAt, Chair + F * 75 + FVector(0, 0, 92), Chair + R * 80 + FVector(0, 0, 92), Chair - R * 80 + FVector(0, 0, 92), Chair - F * 85 + FVector(0, 0, 92)};
		FCollisionQueryParams Q(SCENE_QUERY_STAT(StandUp), false, this);
		To = StoodAt;
		for (const FVector& P : Try) if (!GetWorld()->OverlapBlockingTestByChannel(P + FVector(0, 0, 4), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(33.f, 84.f), Q)) { To = P; break; }
	}
	Sit.P = To;
	OnRep_Sit();
	ForceNetUpdate();
}

void ATCCharacter::OnRep_Sit()
{
	if (Sit.b == bSat) return;                                         // joined later: nothing to undo
	bSat = Sit.b;
	SitWork = Sit.b ? TCDuty::WorkAt(this, Sit.P) : ETCShift::None;
	UCharacterMovementComponent* M = GetCharacterMovement();
	if (Sit.b)
	{
		bFly = false;
		bTrigger = bAlt = bAim = bSprint = false;
		M->StopMovementImmediately();
		M->SetMovementMode(MOVE_None);
		bUseControllerRotationYaw = false;
		SetActorLocationAndRotation(FVector(Sit.P) + FVector(0, 0, 88), FRotator(0, Sit.Yaw, 0), false, nullptr, ETeleportType::TeleportPhysics);
		if (AController* C = GetController(); C && IsLocallyControlled()) C->SetControlRotation(FRotator(-6.f, Sit.Yaw, 0));
		if (UTCFx* Fx = UTCFx::Get(this)) Fx->PlayAt(TEXT("Step"), GetActorLocation(), .35f, .7f, 900.f);
	}
	else
	{
		SetActorLocation(Sit.P, false, nullptr, ETeleportType::TeleportPhysics);
		bUseControllerRotationYaw = true;
		if (!bDown && !Vehicle) M->SetMovementMode(MOVE_Falling);
	}
	GunTP->SetVisibility(!Sit.b);
	FocusWait = 0.f;
	Focus = FTCFocus();
}

// ------------------------------------------------------------------ vehicles
void ATCCharacter::EnterVehicle(ATCVehicle* V, int32 InSeat)
{
	StandUp(false);
	if (IsValid(Carry)) Carry->PutDown(GetActorLocation(), GetActorRotation().Yaw);
	Vehicle = V;
	Seat = int8(InSeat);
	OnRep_Vehicle();
	ForceNetUpdate();
}

void ATCCharacter::LeaveVehicle(const FVector& At)
{
	const bool bDrone = Vehicle && Vehicle->Id == TEXT("Drone");
	Vehicle = nullptr;
	Seat = -1;
	OnRep_Vehicle();
	if (!bDrone) TeleportTo(At + FVector(0, 0, 95), FRotator(0, GetActorRotation().Yaw, 0), false, true);
	ForceNetUpdate();
}

void ATCCharacter::OnRep_Vehicle()
{
	UCharacterMovementComponent* M = GetCharacterMovement();
	const bool bIn = Vehicle != nullptr;
	const bool bRide = bIn && Vehicle->Id != TEXT("Drone");
	bFly = false;
	ThirdDist = 0.f;
	if (bIn)
	{
		M->StopMovementImmediately();
		M->SetMovementMode(MOVE_None);
		if (bIsCrouched) UnCrouch();
	}
	else
	{
		DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
		SetActorHiddenInGame(false);
		const FRotator R = GetActorRotation();
		SetActorRotation(FRotator(0, R.Yaw, 0));
		if (!bDown) M->SetMovementMode(MOVE_Falling);
	}
	SetActorEnableCollision(!bRide);
	bUseControllerRotationYaw = !bRide;
	bTrigger = bAlt = false;
	GunTP->SetVisibility(!bRide);
}

void ATCCharacter::TickVehicle(float Dt)
{
	if (!Vehicle || !Vehicle->Def) { bHadVehicle = false; return; }
	const float Yaw = Vehicle->GetActorRotation().Yaw;
	AController* C = GetController();
	if (!bHadVehicle || LastVehicle != Vehicle)
	{
		bHadVehicle = true;
		LastVehicle = Vehicle;
		if (C) C->SetControlRotation(FRotator(ViewMode() == 1 ? -9.f : ViewMode() == 2 ? 10.f : 0.f, Yaw, 0));
	}
	else if (C && !(Vehicle->IsAir() && Seat == 0))
	{
		// the head turns with the cabin
		FRotator R = C->GetControlRotation();
		R.Yaw += FRotator::NormalizeAxis(Yaw - VehYaw);
		// hands off the mouse: the outside view swings back in line with the road
		LookIdle += Dt;
		if (ViewMode() && Seat == 0 && LookIdle > 1.4f && Vehicle->Speed() > 350.f && Vehicle->GunsOf(0).Num() == 0)
		{
			const float K = FMath::Clamp((LookIdle - 1.4f) * 1.2f, 0.f, 2.4f) * Dt;
			R.Yaw += FRotator::NormalizeAxis(Yaw - R.Yaw) * FMath::Min(1.f, K);
			R.Pitch = FMath::Lerp(FRotator::NormalizeAxis(R.Pitch), ViewMode() == 1 ? -9.f : 10.f, FMath::Min(1.f, K));
		}
		C->SetControlRotation(R);
	}
	VehYaw = Yaw;
	const FRotator V = GetControlRotation();
	if (Seat == 0)
	{
		WantDrive.Yaw = V.Yaw;
		WantDrive.Pitch = V.Pitch;
		if (HasAuthority()) Vehicle->Drive = WantDrive;
		else
		{
			DriveWait -= Dt;
			if (DriveWait <= 0.f) { DriveWait = .033f; ServerDrive(WantDrive); }
			Vehicle->Drive = WantDrive;
		}
	}
	const TArray<int32> G = Vehicle->GunsOf(Seat);
	if (G.Num())
	{
		const FVector T = LookPoint(90000.f);
		HoldSync -= Dt;
		for (int32 i = 0; i < G.Num(); ++i)
		{
			const FVector M = Vehicle->GunMuzzle(G[i]);
			const FVector From = Vehicle->GetActorLocation() + FVector(0, 0, M.Z - Vehicle->GetActorLocation().Z);
			const FRotator R = (Vehicle->GetActorQuat().Inverse() * (T - From).ToOrientationQuat()).Rotator();
			FTCGunAim A;
			A.Yaw = R.Yaw;
			A.Pitch = R.Pitch;
			if (Vehicle->Aim.IsValidIndex(G[i])) Vehicle->Aim[G[i]] = A;
			if (!HasAuthority() && HoldSync <= 0.f) ServerGunAim(uint8(G[i]), A);
			const bool bWant = i == 0 ? bTrigger : bAlt;
			if (bWant && Vehicle->GunReady(G[i]))
			{
				if (HasAuthority()) Vehicle->FireGun(G[i], T, this);
				else { ServerGunFire(uint8(G[i]), T); Vehicle->Cool[G[i]] = 60.f / Vehicle->Def->Guns[G[i]].Rpm * (Vehicle->Def->Guns[G[i]].Rpm > 900 ? 3 : 1); }
				ViewKick = FMath::Min(5.f, ViewKick + (Vehicle->Def->Guns[G[i]].Id == TEXT("Cannon") ? 4.f : .25f));
			}
		}
		if (HoldSync <= 0.f) HoldSync = .05f;
	}
}

void ATCCharacter::ServerDrive_Implementation(FTCDrive In) { if (Vehicle && Seat == 0) Vehicle->Drive = In; }
void ATCCharacter::ServerGunAim_Implementation(uint8 G, FTCGunAim In) { if (Vehicle && Vehicle->Aim.IsValidIndex(G) && Vehicle->GunsOf(Seat).Contains(G)) Vehicle->Aim[G] = In; }
void ATCCharacter::ServerGunFire_Implementation(uint8 G, FVector_NetQuantize T) { if (Vehicle && Vehicle->GunsOf(Seat).Contains(G)) Vehicle->FireGun(G, T, this); }
void ATCCharacter::ServerSeat_Implementation(int8 To)
{
	if (!Vehicle) return;
	if (To < 0)
	{
		for (int32 k = 1; k < Vehicle->Seats.Num(); ++k)
		{
			const int32 S = (Seat + k) % Vehicle->Seats.Num();
			if (!Vehicle->Seats[S] || (Vehicle->Seats[S]->IsA<ATCNpc>() && Vehicle->GunsOf(S).Num())) { Vehicle->SwitchSeat(this, S); return; }
		}
	}
	else Vehicle->SwitchSeat(this, To);
}
void ATCCharacter::ServerDeploy_Implementation(bool bGuard) { if (Vehicle) Vehicle->DeployAll(bGuard); }
