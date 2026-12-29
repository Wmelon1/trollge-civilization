#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "TCTypes.h"
#include "TCAnim.h"
#include "TCVehicle.h"
#include "TCLayout.h"
#include "TCCharacter.generated.h"

class UCameraComponent;
class USpotLightComponent;
class UStaticMeshComponent;
class UAudioComponent;
class ATCOffice;
class ATCNpc;
class ATCBuildable;
class ATCPlayerController;
struct FTCWeaponDef;


/** One weapon in a Director's hands or bag. */
USTRUCT()
struct FTCSlot
{
	GENERATED_BODY()
	UPROPERTY() FName Id;
	UPROPERTY() int16 Mag = 0;
	UPROPERTY() int16 Spare = 0;
};

USTRUCT()
struct FTCShotHit
{
	GENERATED_BODY()
	UPROPERTY() FVector_NetQuantize End = FVector::ZeroVector;
	/** Trollge ids pierced by this pellet. */
	UPROPERTY() TArray<uint32> Ids;
	/** Bit i: headshot on Ids[i]. */
	UPROPERTY() uint8 Heads = 0;
	UPROPERTY() TObjectPtr<AActor> Actor;
	UPROPERTY() FVector_NetQuantizeNormal N = FVector::UpVector;
};

/** What the crosshair rests on. */
struct FTCFocus
{
	TWeakObjectPtr<AActor> Actor;
	/** Copy, because the office may rebuild its plan at any moment. */
	FTCUseDef Use;
	TWeakObjectPtr<ATCOffice> Office;
	FString Text;
	bool operator==(const FTCFocus& O) const { return Actor == O.Actor && Use.Type == O.Use.Type && Text == O.Text; }
};

/** The build tool: what is selected and how it is being placed. Local to the owning player. */
struct FTCBuildState
{
	FName Id;
	uint8 Finish = 0;
	bool bGrid = true;
	bool bAlign = true;
	bool bPhysics = false;
	float Yaw = 0.f, Pitch = 0.f, Roll = 0.f;
	float Dist = 700.f;
	/** Grid step in cm, 0 = the object's own. */
	float Step = 0.f;
	FTransform Ghost;
	bool bValid = false;
	FString Problem;
	TWeakObjectPtr<ATCBuildable> Held;
	FTransform HeldOffset;
	TWeakObjectPtr<ATCBuildable> Look;
	float Refund = 0.f;
};

/** A Director: first person body, needs, weapons, build tool. */
UCLASS()
class ATCCharacter : public ACharacter, public ITCTarget
{
	GENERATED_BODY()
public:
	ATCCharacter(const FObjectInitializer& OI);
	virtual void BeginPlay() override;
	virtual void Tick(float Dt) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void PossessedBy(AController* C) override;
	virtual void Landed(const FHitResult& Hit) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void CalcCamera(float Dt, FMinimalViewInfo& Out) override;
	ATCPlayerController* PC() const;

	// ---- target
	virtual bool TCIsAlive() const override { return !bDown; }
	virtual bool TCIsHuman() const override { return true; }
	virtual float TCThreat() const override { return Vehicle ? .6f : 1.25f; }
	virtual void TCDamage(const FTCHit& Hit) override;
	virtual FVector TCAimPoint() const override { return GetActorLocation() + FVector(0, 0, 50); }

	// ---- needs (0..100)
	UPROPERTY(Replicated) float Health = 100.f;
	UPROPERTY(Replicated) float Food = 85.f;
	UPROPERTY(Replicated) float Water = 85.f;
	UPROPERTY(Replicated) float Sanity = 90.f;
	UPROPERTY(Replicated) float Energy = 100.f;
	UPROPERTY(ReplicatedUsing = OnRep_Down) bool bDown = false;
	/** Seconds until the doctors have you back on your feet. */
	UPROPERTY(Replicated) float DownLeft = 0.f;
	float Stamina = 100.f;
	float MaxHealth() const;

	// ---- identity
	UPROPERTY(ReplicatedUsing = OnRep_Body) uint8 Outfit = 0;
	UPROPERTY(ReplicatedUsing = OnRep_Body) bool bFemale = false;

	// ---- weapons
	UPROPERTY(ReplicatedUsing = OnRep_Bag) TArray<FTCSlot> Bag;
	UPROPERTY(ReplicatedUsing = OnRep_Held) uint8 Held = 0;
	UPROPERTY(Replicated) bool bAim = false;
	UPROPERTY(Replicated) bool bSprint = false;
	UPROPERTY(ReplicatedUsing = OnRep_Lamp) bool bLamp = false;
	const FTCWeaponDef* Weapon() const;
	FTCSlot* Slot() { return Bag.IsValidIndex(Held) ? &Bag[Held] : nullptr; }
	const FTCSlot* Slot() const { return Bag.IsValidIndex(Held) ? &Bag[Held] : nullptr; }
	bool Has(FName Id) const { return Bag.ContainsByPredicate([Id](const FTCSlot& S) { return S.Id == Id; }); }
	void Select(int32 Index);
	void Cycle(int32 Dir);
	void Reload();
	void SetTrigger(bool b);
	void SetAlt(bool b);
	void Melee();
	void GiveDefaultBag();
	bool IsReloading() const { return ReloadLeft > 0.f; }
	float ReloadFraction() const;
	float SpreadNow() const;
	/** Refill from the office armoury. Returns what happened. */
	FString Resupply(ATCOffice* From);

	UFUNCTION(Server, Reliable) void ServerSelect(uint8 Index);
	UFUNCTION(Server, Reliable) void ServerReload();
	UFUNCTION(Server, Reliable) void ServerPose(bool bInAim, bool bInSprint, bool bInLamp);
	UFUNCTION(Server, Reliable) void ServerShots(FName WeaponId, FVector_NetQuantize From, const TArray<FTCShotHit>& Hits);
	UFUNCTION(Server, Reliable) void ServerLaunch(FName WeaponId, FVector_NetQuantize From, FVector_NetQuantizeNormal Dir, float Charge);
	UFUNCTION(Server, Reliable) void ServerLoadout(const TArray<FName>& Ids);
	UFUNCTION(Server, Reliable) void ServerScan(uint32 TrollId);
	UFUNCTION(Server, Reliable) void ServerMedkit(AActor* On);
	UFUNCTION(NetMulticast, Unreliable) void MulticastShots(FName WeaponId, const TArray<FVector_NetQuantize>& Ends);
	UFUNCTION(NetMulticast, Unreliable) void MulticastGesture(uint8 Kind);
	UFUNCTION(Client, Unreliable) void ClientHurt(FVector_NetQuantizeNormal From, float Amount);
	UFUNCTION(Client, Unreliable) void ClientMark(uint8 Kind);
	UFUNCTION(Client, Reliable) void ClientNote(const FString& Text, uint8 Tone);

	// ---- using things
	FTCFocus Focus;
	void Interact();
	UFUNCTION(Server, Reliable) void ServerUseActor(AActor* A);
	/** Test runs only: puts a joined player somewhere. */
	UFUNCTION(Server, Reliable) void ServerTestMove(FVector_NetQuantize At);
	UFUNCTION(Server, Reliable) void ServerUseSpot(ATCOffice* O, uint8 Type, FVector_NetQuantize At);
	UFUNCTION(Server, Reliable) void ServerLift(ATCOffice* O, int8 Floor);
	bool Reach(const FVector& P, float Range = 420.f) const { return FVector::DistSquared(GetActorLocation(), P) < FMath::Square(Range); }

	// ---- building
	FTCBuildState Build;
	void BuildSelect(FName Id);
	void BuildWheel(float V, bool bAltAxis);
	void BuildKey(FName Action);
	UFUNCTION(Server, Reliable) void ServerPlace(FName Id, const FTransform& T, uint8 Finish, bool bLoose);
	UFUNCTION(Server, Reliable) void ServerMoveObject(ATCBuildable* B, const FTransform& T, bool bDrop, bool bLoose);
	UFUNCTION(Server, Reliable) void ServerRemove(ATCBuildable* B);
	UFUNCTION(Server, Reliable) void ServerFinish(ATCBuildable* B, uint8 Finish);

	// ---- vehicles
	UPROPERTY(ReplicatedUsing = OnRep_Vehicle) TObjectPtr<ATCVehicle> Vehicle;
	UPROPERTY(Replicated) int8 Seat = -1;
	UFUNCTION(Server, Unreliable) void ServerDrive(FTCDrive In);
	UFUNCTION(Server, Unreliable) void ServerGunAim(uint8 Gun, FTCGunAim In);
	UFUNCTION(Server, Reliable) void ServerGunFire(uint8 Gun, FVector_NetQuantize Target);
	UFUNCTION(Server, Reliable) void ServerSeat(int8 To);
	UFUNCTION(Server, Reliable) void ServerDeploy(bool bGuard);
	/** Point the crosshair rests on, for guns and orders. */
	FVector LookPoint(float Range = 150000.f, AActor** Out = nullptr) const;
	/** Raw pilot input from the controller. */
	FTCDrive WantDrive;
	int32 Designate = 0;
	void EnterVehicle(ATCVehicle* V, int32 InSeat);
	void LeaveVehicle(const FVector& At);

	UPROPERTY(VisibleAnywhere) TObjectPtr<UCameraComponent> Camera;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USkeletalMeshComponent> Arms;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> GunFP;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> GunTP;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USpotLightComponent> Lamp;
	FVector MuzzleFP() const;
	FVector MuzzleTP() const;

	/** Hit marker for the HUD: time, 0 body 1 head 2 kill. */
	float MarkTime = -10.f;
	uint8 MarkKind = 0;
	float HurtTime = -10.f;
	FVector HurtDir = FVector::ZeroVector;
	FString Note;
	uint8 NoteTone = 0;
	float NoteTime = -20.f;
	/** Field scanner: watched Trollge and progress 0..1. */
	uint32 ScanId = 0;
	float ScanT = 0.f;
	bool bScoped = false;
	/** Scripted tests hold buttons through these. */
	FVector2D Climb = FVector2D::ZeroVector;                                 // recoil that will settle again
	bool bForceAim = false, bForceFire = false, bForceDrive = false;

private:
	UFUNCTION() void OnRep_Down();
	UFUNCTION() void OnRep_Body() { bBody = false; }
	UFUNCTION() void OnRep_Bag();
	UFUNCTION() void OnRep_Held();
	UFUNCTION() void OnRep_Lamp();
	UFUNCTION() void OnRep_Vehicle();
	void MakeBody();
	void ShowWeapon();
	void Fire(float Dt);
	void FireShots(const FTCWeaponDef& W);
	void TickWeapon(float Dt);
	void TickView(float Dt);
	void TickNeeds(float Dt);
	void TickFocus();
	void TickBuild(float Dt);
	void TickVehicle(float Dt);
	void ApplyShots(const FTCWeaponDef& W, const FVector& From, const TArray<FTCShotHit>& Hits);
	void ShotFx(const FTCWeaponDef& W, const FVector& Muzzle, const TArray<FVector_NetQuantize>& Ends, bool bOwn);
	void GoDown();
	void Recover();
	FTransform SnapGhost(const FVector& P, const FVector& N, AActor* On);

	bool bBody = false;
	bool bTrigger = false, bAlt = false, bFresh = false;
	float FireWait = 0.f, ReloadLeft = 0.f, ReloadMax = 1.f, SwapLeft = 0.f, Bloom = 0.f, SpinUp = 0.f, HoldTime = 0.f, MeleeLeft = 0.f, ThrowLeft = 0.f;
	int32 ShotCount = 0;
	// view model springs
	FVector SwayP = FVector::ZeroVector, RecoilP = FVector::ZeroVector, RecoilV = FVector::ZeroVector;
	FRotator SwayR = FRotator::ZeroRotator, RecoilR = FRotator::ZeroRotator, LastView = FRotator::ZeroRotator;
	float AimT = 0.f, SprintT = 0.f, BobPhase = 0.f, BobAmp = 0.f, LandKick = 0.f, CrouchZ = 0.f, SwapT = 0.f, LowerT = 0.f, FovNow = 90.f, ViewKick = 0.f, StepWait = 0.f, BreathT = 0.f;
	FVector2D KickLeft = FVector2D::ZeroVector;
	float DriveWait = 0.f, VehYaw = 0.f;
	TWeakObjectPtr<class ATCVehicle> LastVehicle;
	bool bHadVehicle = false;
	TMap<uint32, float> Scanned;
	float NeedAcc = 0.f, FocusWait = 0.f, RegenWait = 0.f, HoldSync = 0.f, HeartWait = 0.f;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Ghost;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> GhostHead;
	UPROPERTY() TObjectPtr<UAudioComponent> LoopSound;
	FName GhostId, LoopName;
	bool bGhostOk = true;
	FName ShownFP;
};
