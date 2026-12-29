#include "TCCharacter.h"
#include "TrollgeCivilization.h"
#include "TCBuildable.h"
#include "TCCatalog.h"
#include "TCCommand.h"
#include "TCFx.h"
#include "TCGameState.h"
#include "TCNpc.h"
#include "TCOffice.h"
#include "TCPlayerController.h"
#include "TCSave.h"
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
	DOREPLIFETIME(ATCCharacter, Bag);
	DOREPLIFETIME_CONDITION(ATCCharacter, Held, COND_None);
	DOREPLIFETIME_CONDITION(ATCCharacter, bAim, COND_SkipOwner);
	DOREPLIFETIME_CONDITION(ATCCharacter, bSprint, COND_SkipOwner);
	DOREPLIFETIME_CONDITION(ATCCharacter, bLamp, COND_SkipOwner);
	DOREPLIFETIME(ATCCharacter, Vehicle);
	DOREPLIFETIME(ATCCharacter, Seat);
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
}

void ATCCharacter::EndPlay(const EEndPlayReason::Type Reason)
{
	if (HasAuthority() && Vehicle) Vehicle->Leave(this);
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
}

// ------------------------------------------------------------------ damage and recovery
void ATCCharacter::TCDamage(const FTCHit& Hit)
{
	if (!HasAuthority() || bDown) return;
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

// ------------------------------------------------------------------ frame
void ATCCharacter::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!bBody) MakeBody();
	if (HasAuthority()) TickNeeds(Dt);
	const ATCGameState* GS = ATCGameState::Get(this);
	const bool bLocal = IsLocallyControlled();
	UCharacterMovementComponent* M = GetCharacterMovement();
	const float Exo = GS && GS->HasTech(TEXT("sup_exo")) ? 1.18f : 1.f;
	const float Tired = Energy < 12 ? .85f : 1.f;
	const FTCWeaponDef* W = Weapon();
	const float Heavy = W && (W->Id == TEXT("Minigun") || W->Id == TEXT("RocketLauncher")) ? .84f : 1.f;
	M->MaxWalkSpeed = (bSprint && !bAim ? 640.f : bAim ? 210.f : 370.f) * Exo * Tired * Heavy;
	M->JumpZVelocity = GS && GS->HasTech(TEXT("sup_exo")) ? 640.f : 460.f;
	if (bLocal)
	{
		if (!bDown)
		{
			TickWeapon(Dt);
			TickFocus();
			TickBuild(Dt);
		}
		TickVehicle(Dt);
		const bool bRun = bSprint && M->Velocity.SizeSquared2D() > 90000.f && !Vehicle;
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
		A->In.bAir = M->IsFalling() && !Vehicle;
		A->In.Crouch = bIsCrouched ? 1.f : 0.f;
		A->In.AimPitch = FRotator::NormalizeAxis(GetBaseAimRotation().Pitch);
		A->In.Stance = W && !Vehicle ? (W->bPistolPose || W->Kind == ETCWeaponKind::Melee ? ETCStance::Pistol : ETCStance::Rifle) : ETCStance::Unarmed;
		if (!bDown) A->SetActivity(Vehicle ? (Seat == 0 ? FName(TEXT("Drive")) : Vehicle->GunsOf(Seat).Num() ? FName(TEXT("Gunner")) : FName(TEXT("SitIdle"))) : NAME_None);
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
	const float Down = bDown ? -58.f : 0.f;
	const FVector Eye(0, FMath::Cos(BobPhase) * 1.3f * BobAmp * Bob, CrouchZ + Down + FMath::Abs(FMath::Sin(BobPhase)) * -2.2f * BobAmp * Bob - LandKick * 14.f);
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
	const bool bShow = W && !Vehicle && !bDown && !(PC() && PC()->Panel == ETCPanel::Tablet);
	if (Arms->IsVisible() != bShow) { Arms->SetVisibility(bShow); GunFP->SetVisibility(bShow); }
	if (!bShow) return;
	const bool bPistol = W->bPistolPose;
	const bool bMelee = W->Kind == ETCWeaponKind::Melee;
	const bool bWantAim = bAim && !bSprint && ReloadLeft <= 0.f && SwapLeft <= 0.f && W->Kind != ETCWeaponKind::Manipulator && !bMelee && W->Kind != ETCWeaponKind::Medkit && W->Kind != ETCWeaponKind::Throw;
	AimT = FMath::FInterpTo(AimT, bWantAim ? 1.f : 0.f, Dt, W->Id == TEXT("Sniper") || W->Id == TEXT("LMG") ? 9.f : 14.f);
	SprintT = FMath::FInterpTo(SprintT, bSprint && Sp > 300 && bGround && !bTrigger && ReloadLeft <= 0 ? 1.f : 0.f, Dt, 9.f);
	SwapT = FMath::FInterpTo(SwapT, SwapLeft > 0.f ? 1.f : 0.f, Dt, 16.f);
	LowerT = FMath::FInterpTo(LowerT, PC() && PC()->UiOpen() ? 1.f : 0.f, Dt, 10.f);

	const UStaticMesh* GM = GunFP->GetStaticMesh();
	auto Sock = [GM](const TCHAR* N, const FVector& E) { const UStaticMeshSocket* S = GM ? GM->FindSocket(N) : nullptr; return S ? S->RelativeLocation : E; };
	const FVector EyeS = Sock(TEXT("Eye"), FVector(0, 0, 14));
	FVector Hip = bPistol ? FVector(47, 10, -15.5) : FVector(38, 12, -18.5);
	FRotator HipR(0, 0, 0);
	if (W->Id == TEXT("Minigun")) { Hip = FVector(36, 13, -28); }
	else if (W->Id == TEXT("LMG") || W->Id == TEXT("Flamethrower") || W->Id == TEXT("Cryo") || W->Id == TEXT("Tesla") || W->Id == TEXT("Plasma")) Hip = FVector(36, 13, -21);
	else if (W->Id == TEXT("RocketLauncher")) Hip = FVector(28, 15, -14);
	else if (W->Kind == ETCWeaponKind::Manipulator) Hip = FVector(38, 13, -20);
	else if (bMelee) { Hip = FVector(45, 17, -15); HipR = FRotator(-24, -28, -8); }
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
		GunFP->SetVisibility(T < .2f || T > .85f);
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
	else if (ThrowLeft <= 0.f && !GunFP->IsVisible()) { GunFP->SetVisibility(true); Arms->SetVisibility(true); }
}

void ATCCharacter::CalcCamera(float Dt, FMinimalViewInfo& Out)
{
	const UTCSettings& Set = UTCSettings::Get();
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
}

FVector ATCCharacter::LookPoint(float Range, AActor** OutActor) const
{
	const FVector A = Camera->GetComponentLocation(), B = A + (Vehicle ? GetControlRotation().Vector() : Camera->GetForwardVector()) * Range;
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
void ATCCharacter::TickFocus()
{
	FocusWait -= GetWorld()->GetDeltaSeconds();
	if (FocusWait > 0.f) return;
	FocusWait = .06f;
	FTCFocus F;
	const FString E = UTCSettings::Get().KeyName(TEXT("Use"));
	if (Vehicle)
	{
		F.Text = FString::Printf(TEXT("[%s] Leave %s"), *E, Vehicle->Def ? Vehicle->Def->Name : TEXT("vehicle"));
		Focus = F;
		return;
	}
	const FVector A = Camera->GetComponentLocation(), D = Camera->GetForwardVector();
	FHitResult H;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(Focus), false, this);
	const bool b = GetWorld()->LineTraceSingleByChannel(H, A, A + D * 330.f, ECC_GameTraceChannel3, Q);
	AActor* On = b ? H.GetActor() : nullptr;
	const FVector P = b ? H.ImpactPoint : A + D * 200.f;
	if (ATCNpc* N = Cast<ATCNpc>(On)) { if (!N->bDead) { F.Actor = N; F.Text = FString::Printf(TEXT("[%s] Talk to %s, %s"), *E, *N->PersonName, TC::RoleName(N->Look.Role)); } }
	else if (ATCVehicle* V = Cast<ATCVehicle>(On)) { if (V->Hp > 0 || !HasAuthority()) { F.Actor = V; F.Text = FString::Printf(TEXT("[%s] Enter %s (%d/%d)"), *E, V->Def ? V->Def->Name : TEXT("vehicle"), V->NumRiders(), V->Seats.Num()); } }
	else if (ATCLoot* L = Cast<ATCLoot>(On)) { F.Actor = L; F.Text = FString::Printf(TEXT("[%s] Take: %s"), *E, *L->Describe()); }
	else if (ATCCharacter* C = Cast<ATCCharacter>(On)) { if (C->bDown) { F.Actor = C; F.Text = FString::Printf(TEXT("[%s] Help up"), *E); } }
	else if (ATCBuildable* B = Cast<ATCBuildable>(On))
	{
		const FString Pr = B->Prompt();
		if (!Pr.IsEmpty() && !(Weapon() && Weapon()->Kind == ETCWeaponKind::Manipulator)) { F.Actor = B; F.Text = FString::Printf(TEXT("[%s] %s"), *E, *Pr); }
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
				if (O->InCab(A)) F.Use.Type = ETCUse::Elevator;
				if (F.Use.Type != ETCUse::None)
				{
					static const TCHAR* T[] = {TEXT(""), TEXT("Change loadout"), TEXT("Refill ammunition"), TEXT("Open research"), TEXT("Open radio"), TEXT("Plan missions"), TEXT("Treat wounds"), TEXT("Eat"), TEXT("Drink"), TEXT("Sleep"), TEXT("Elevator"), TEXT("Relax"), TEXT("Study the specimen")};
					F.Office = O;
					F.Text = FString::Printf(TEXT("[%s] %s"), *E, T[int32(F.Use.Type)]);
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

// ------------------------------------------------------------------ vehicles
void ATCCharacter::EnterVehicle(ATCVehicle* V, int32 InSeat)
{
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
		if (C) C->SetControlRotation(FRotator(0, Yaw, 0));
	}
	else if (C && !(Vehicle->IsAir() && Seat == 0))
	{
		// the head turns with the cabin
		FRotator R = C->GetControlRotation();
		R.Yaw += FRotator::NormalizeAxis(Yaw - VehYaw);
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
