#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "TCTypes.h"
#include "TCAnim.h"
#include "TCVehicle.h"
#include "TCLayout.h"
#include "TCRope.h"
#include "TCDuty.h"
#include "TCFun.h"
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

/** Sitting on a chair. */
USTRUCT()
struct FTCSitting
{
	GENERATED_BODY()
	UPROPERTY() bool b = false;
	/** The seat (on the floor below it), or where he stands since he got up (middle of the body). */
	UPROPERTY() FVector_NetQuantize10 P = FVector::ZeroVector;
	UPROPERTY() float Yaw = 0.f;
};

/** What the crosshair rests on. */
struct FTCFocus
{
	/** 1 a free chair, 2 get up from this one, 3 work at it. */
	uint8 Chair = 0;
	/** 1 extinguisher, 2 wrench, 4 the briefing table, 5 a free bed, 6 put somebody down, 7 pick somebody up, 8 an office nobody has, 9 a pool table, 10 the arcade machine, 11 the clock of the shooting range, 12 the cat (see ServerDuty). */
	uint8 Duty = 0;
	FVector DutyAt = FVector::ZeroVector;
	/** What holding the key does (Actor), besides the short press. */
	ETCHold Hold = ETCHold::None;
	FVector ChairAt = FVector::ZeroVector;
	TWeakObjectPtr<AActor> Actor;
	/** Copy, because the office may rebuild its plan at any moment. */
	FTCUseDef Use;
	TWeakObjectPtr<ATCOffice> Office;
	/** A button of the Soldier Lab. */
	TWeakObjectPtr<class ATCSoldierLab> Lab;
	int32 Button = INDEX_NONE;
	FString Text;
	bool operator==(const FTCFocus& O) const { return Actor == O.Actor && Use.Type == O.Use.Type && Chair == O.Chair && Duty == O.Duty && Text == O.Text; }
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
	/** Furniture that still belongs to the plan of an office (FTCPiece::Key), 0 = none. */
	uint32 Piece = 0;
	TWeakObjectPtr<ATCOffice> PieceOf;
	FString PieceName;
	/** Where it was grabbed, until the server hands it over. */
	FVector GrabAt = FVector::ZeroVector;
	float Asked = 0.f;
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
	/** Coat and weapon finish this Director has unlocked and chosen. */
	UPROPERTY(ReplicatedUsing = OnRep_Style) FTCStyle Worn;
	UFUNCTION(Server, Reliable) void ServerStyle(FTCStyle S);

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
	/** Office furniture. How: 0 into the beam, 1 let it fall where it is, 2 throw it away. */
	UFUNCTION(Server, Reliable) void ServerTakePiece(ATCOffice* O, uint32 Key, uint8 How);
	/** What the server just took out of an office for this player. */
	UPROPERTY(Replicated) TObjectPtr<ATCBuildable> Handed;
	UFUNCTION(Server, Reliable) void ServerLabPress(class ATCSoldierLab* L, uint8 Button);

	// ---- ropes
	/** What the rope gun points at. */
	FTCRopeLook RopeLook;
	uint8 RopeStyle = 0;
	/** Extra length for the next rope. */
	float RopeSlack = 0.f;
	/** The rope being reeled in. */
	TWeakObjectPtr<ATCRope> Reeling;
	FVector TiePoint() const;
	void RopeKey(FName Action);
	/** False when there is nothing to adjust: then the wheel changes weapons. */
	bool RopeWheel(float V);
	ATCRope* MyRope() const;
	UFUNCTION(Server, Reliable) void ServerRope(FTCRopeEnd E, uint8 Style, float Slack);
	UFUNCTION(Server, Reliable) void ServerRopeSelf(float Slack);
	UFUNCTION(Server, Reliable) void ServerRopeDrop();
	UFUNCTION(Server, Reliable) void ServerRopeCut(ATCRope* R);
	UFUNCTION(Server, Reliable) void ServerRopeFree(AActor* On, uint32 Troll);
	UFUNCTION(Server, Reliable) void ServerRopeLength(ATCRope* R, float L);

	// ---- chairs
	UPROPERTY(ReplicatedUsing = OnRep_Sit) FTCSitting Sit;
	UFUNCTION(Server, Reliable) void ServerSit(FVector_NetQuantize10 At);
	UFUNCTION(Server, Reliable) void ServerStand();
	/** Server. bMove: back to where he stood before, otherwise somebody else decides where he goes. */
	void StandUp(bool bMove = true);
	/** The work that can be done on this chair. */
	ETCShift SitWork = ETCShift::None;
	/** Where he stood before he sat down (server). */
	FVector StoodAt = FVector::ZeroVector;

	// ---- games (see TCPlay)
	/** The pool table this Director stands at. */
	UPROPERTY(ReplicatedUsing = OnRep_Pool) TObjectPtr<class ATCPool> Pool;
	UFUNCTION() void OnRep_Pool();

	// ---- work (see TCDuty)
	/** What this Director is doing on the chair. */
	UPROPERTY(Replicated) ETCShift Shift = ETCShift::None;
	/** Somebody who cannot walk, in this Director's arms. */
	UPROPERTY(ReplicatedUsing = OnRep_Carry) TObjectPtr<ATCNpc> Carry;
	/** Server: the arms are empty again. */
	void LetGo() { if (!Carry) return; Carry = nullptr; OnRep_Carry(); ForceNetUpdate(); }
	/** While the use key is held: what, on whom, and how far it is (percent). */
	UPROPERTY(Replicated) ETCHold Busy = ETCHold::None;
	UPROPERTY(Replicated) TObjectPtr<AActor> BusyOn;
	UPROPERTY(Replicated) uint8 BusyPct = 0;
	bool bUseDown = false;
	/** The use key went down: a short press uses the thing, holding it works on it. */
	void UsePress();
	UFUNCTION(Server, Reliable) void ServerHold(ETCHold Kind, AActor* On);
	UFUNCTION(Server, Reliable) void ServerDuty(uint8 What, AActor* On, FVector_NetQuantize At);
	/** Server: a tool from the wall into the hands, and back. */
	void TakeUp(FName Id);
	void DropTool(FName Id);

	// ---- vehicles
	UPROPERTY(ReplicatedUsing = OnRep_Vehicle) TObjectPtr<ATCVehicle> Vehicle;
	UPROPERTY(Replicated) int8 Seat = -1;
	UFUNCTION(Server, Unreliable) void ServerDrive(FTCDrive In);
	UFUNCTION(Server, Unreliable) void ServerGunAim(uint8 Gun, FTCGunAim In);
	UFUNCTION(Server, Reliable) void ServerGunFire(uint8 Gun, FVector_NetQuantize Target);
	UFUNCTION(Server, Reliable) void ServerSeat(int8 To);
	void GoDown();
	UFUNCTION(Server, Reliable) void ServerDeploy(bool bGuard);
	/** Point the crosshair rests on, for guns and orders. */
	FVector LookPoint(float Range = 150000.f, AActor** Out = nullptr) const;

	// ---- views (this player's screen only)
	/** 0 through the eyes, 1 from behind, 2 from the front. Telescopic sights are always looked through. */
	int32 ViewMode() const;
	void CycleView();
	/** The ray under the crosshair: from the eye, or from beside the shoulder in third person. */
	FVector AimFrom() const;
	FVector AimDir() const;
	/** The muzzle this player sees. */
	FVector Muzzle() const { return ViewMode() ? MuzzleTP() : MuzzleFP(); }
	/** Seconds since the mouse last moved; the chase camera then swings back behind the car. */
	float LookIdle = 0.f;

	// ---- flying (sandbox worlds)
	bool bFly = false;
	bool CanFly() const;
	void SetFly(bool b);
	UFUNCTION(Server, Reliable) void ServerFly(bool b);
	/** -1 down .. 1 up, from the jump and crouch keys. */
	float FlyLift = 0.f;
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
	/** Net gun: the Trollge a shot would go for (index), and what is to be said about it. */
	int32 NetTarget(const FVector& From, const FVector& Dir) const;
	uint32 NetFoe = 0;
	bool bNetOk = false;
	FString NetSay;
	/** Field scanner: watched Trollge and progress 0..1. */
	uint32 ScanId = 0;
	float ScanT = 0.f;
	bool bScoped = false;
	/** Scripted tests hold buttons through these. */
	FVector2D Climb = FVector2D::ZeroVector;                                 // recoil that will settle again
	bool bForceAim = false, bForceFire = false, bForceDrive = false, bForceLift = false;
	FVector ForceMove = FVector::ZeroVector;                                 // forward, right, sprint

private:
	UFUNCTION() void OnRep_Down();
	UFUNCTION() void OnRep_Body() { bBody = false; }
	UFUNCTION() void OnRep_Style();
	UFUNCTION() void OnRep_Bag();
	UFUNCTION() void OnRep_Held();
	UFUNCTION() void OnRep_Lamp();
	UFUNCTION() void OnRep_Vehicle();
	UFUNCTION() void OnRep_Sit();
	UFUNCTION() void OnRep_Carry();
	void TickBusy(float Dt);
	void TickUse(float Dt);
	float BusyT = 0.f, UseT = 0.f;
	bool bUsing = false;
	TWeakObjectPtr<AActor> UseOn;
	bool bSat = false;
	/** 0 standing .. 1 sitting, for the eyes. */
	float SitT = 0.f, SitCheck = 0.f;
	void MakeBody();
	void ShowWeapon();
	void Fire(float Dt);
	void FireShots(const FTCWeaponDef& W);
	void TickWeapon(float Dt);
	void TickReload(float Dt);
	void TickView(float Dt);
	void ThirdPerson(float Dt, int32 Mode, FMinimalViewInfo& Out);
	void ShowBody(bool bSeen, bool bTooClose);
	/** Reload, swing, throw on the body that others and the third person view see. */
	void BodyGesture(uint8 Kind);
	void TickFly();
	void CatchFall(float Dt);
	float FallCheck = 0.f;
	/** Where the body hangs on the capsule while it stands. */
	FTransform BodyAt = FTransform::Identity;
	FTimerHandle FallTimer;
	void TickNeeds(float Dt);
	void TickFocus();
	void TickBuild(float Dt);
	void TickRope(float Dt);
	/** Ropes hold back whoever is tied up, on his own computer and on the server alike. */
	UFUNCTION() void OnMoved(float Dt, FVector OldLocation, FVector OldVelocity);
	bool bAltWas = false;
	float ReelWait = 0.f, ReelBy = 0.f, ReelTick = 0.f;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> HookFP;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> HookTP;
	void TickVehicle(float Dt);
	void ApplyShots(const FTCWeaponDef& W, const FVector& From, const TArray<FTCShotHit>& Hits);
	void ShotFx(const FTCWeaponDef& W, const FVector& Muzzle, const TArray<FVector_NetQuantize>& Ends, bool bOwn);
	void Recover();
	FTransform SnapGhost(const FVector& P, const FVector& N, AActor* On);
	void GrabObject(ATCBuildable* B, const FVector& At);
	TWeakObjectPtr<ATCBuildable> WasHanded;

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
	// third person
	FVector ThirdFrom = FVector::ZeroVector, ThirdDir = FVector::ForwardVector;
	float ThirdDist = 0.f, ThirdSide = 0.f;
	/** World time until which the weapon stays at the shoulder. */
	float ReadyUntil = 0.f;
	void StayReady(float Seconds);
	bool bBodySeen = false, bBodyClose = false;
	TWeakObjectPtr<AActor> Trees;
};
