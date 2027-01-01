#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TCTypes.h"
#include "TCAnim.h"
#include "TCNpc.generated.h"

class ATCOffice;
class ATCCharacter;
class ATCVehicle;
class UCapsuleComponent;
class USkeletalMeshComponent;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;
class UTCSoldier;
struct FTCPerson;
struct FTCSpotDef;
struct FTCWeaponDef;

USTRUCT()
struct FTCNpcLook
{
	GENERATED_BODY()
	UPROPERTY() ETCRole Role = ETCRole::Civilian;
	UPROPERTY() bool bFemale = false;
	UPROPERTY() uint8 Seed = 0;
	UPROPERTY() FName Weapon;
	/** Upgrades from the Soldier Lab (ETCMod), one bit each. */
	UPROPERTY() uint64 Mods = 0;
	/** A docile Trollge in a tie. */
	UPROPERTY() bool bTroll = false;
	bool operator==(const FTCNpcLook& O) const { return Role == O.Role && bFemale == O.bFemale && Seed == O.Seed && Weapon == O.Weapon && Mods == O.Mods && bTroll == O.bTroll; }
};

USTRUCT()
struct FTCNpcMove
{
	GENERATED_BODY()
	UPROPERTY() FVector_NetQuantize10 P = FVector::ZeroVector;
	UPROPERTY() uint8 Yaw = 0;
	/** View pitch, 128 = level. */
	UPROPERTY() uint8 Pitch = 128;
};

/** One inhabitant with a body: lives by a daily routine, works, eats, sleeps, talks, fights and takes orders. */
UCLASS()
class ATCNpc : public AActor, public ITCTarget
{
	GENERATED_BODY()
public:
	ATCNpc();
	virtual void BeginPlay() override;
	virtual void Tick(float Dt) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// ---- target
	virtual bool TCIsAlive() const override { return !bDead && !bFallen; }
	virtual bool TCIsHuman() const override { return !Look.bTroll; }
	virtual float TCThreat() const override;
	virtual void TCDamage(const FTCHit& Hit) override;
	virtual FVector TCAimPoint() const override;

	/** Server. */
	void Init(ATCOffice* InHome, const FTCPerson& P);
	void ApplyRole(const FTCPerson& P);
	void ApplyLook() { OnRep_Look(); }
	FTCPerson* Data() const;

	// ---- identity (replicated)
	UPROPERTY(ReplicatedUsing = OnRep_Look) FTCNpcLook Look;
	UPROPERTY(Replicated) FString PersonName;
	UPROPERTY(Replicated) int32 PersonId = 0;
	UPROPERTY(Replicated) TObjectPtr<ATCOffice> Home;
	UPROPERTY(Replicated) uint8 HealthPct = 100;
	UPROPERTY(Replicated) uint8 SanityPct = 75;
	UPROPERTY(Replicated) ETCTask Task = ETCTask::Idle;
	UPROPERTY(Replicated) int32 SquadId = 0;
	UPROPERTY(ReplicatedUsing = OnRep_Dead) bool bDead = false;
	UPROPERTY(Replicated) FName Activity;
	UPROPERTY(Replicated) bool bAiming = false;
	UPROPERTY(ReplicatedUsing = OnRep_Vehicle) TObjectPtr<ATCVehicle> Vehicle;
	UPROPERTY(Replicated) int8 Seat = -1;
	UPROPERTY(ReplicatedUsing = OnRep_Move) FTCNpcMove NetMove;

	// ---- speech
	void Say(const FString& Text, float Seconds = 4.f);
	UFUNCTION(NetMulticast, Unreliable) void MulticastSay(const FString& Text, float Seconds);
	FString Bubble;
	float BubbleUntil = 0.f;
	FString Describe() const;

	// ---- orders (server)
	void OrderFollow(APawn* Who);
	void OrderHold(const FVector& At, bool bGuard);
	void OrderPatrol(const FVector& At);
	void OrderGo(const FVector& At, const FString& Why);
	void OrderWork(ETCRoom Room);
	void OrderFree();
	/** Walk to a vehicle and get in; the driver then sets off to the goal. */
	void OrderBoard(ATCVehicle* V, bool bDrive, const FVector& Goal = FVector::ZeroVector);
	/** Play one activity on the spot: salute, dance, push-ups... */
	void OrderAct(FName Clip, float Seconds);
	/** Eat, sleep, see a doctor... right now. False when there is no free place for it. */
	bool OrderNeed(ETCTask T);
	void BeginTalk(ATCCharacter* With);
	void EndTalk();
	/** For tests: why this one runs at full speed. */
	TCHAR EaseWhy = TEXT('-');
	bool IsBusyFighting() const { return Task == ETCTask::Fight || Task == ETCTask::Flee; }
	void Board(ATCVehicle* V, int32 InSeat);
	void Unboard(const FVector& At);
	void Heal(float Amount);

	// ---- too badly hurt to stand (see TCDuty)
	/** Lies there and bleeds until somebody helps; then it takes a bed in the infirmary. */
	UPROPERTY(ReplicatedUsing = OnRep_Fallen) bool bFallen = false;
	/** Bandaged on the spot: time stands still for this person. */
	UPROPERTY(Replicated) bool bBound = false;
	/** What is left of the time to save them, percent. */
	UPROPERTY(Replicated) uint8 BleedPct = 100;
	UPROPERTY(ReplicatedUsing = OnRep_Carried) TObjectPtr<ATCCharacter> CarriedBy;
	/** Server. */
	void FallDown();
	void PickUp(ATCCharacter* By);
	void PutDown(const FVector& At, float Yaw);
	/** Into a bed; false when somebody lies in it already. */
	bool LieDown(int32 InSpot);
	/** Back on their feet, still weak. */
	void GetUp(float Health);
	/** In a bed of the infirmary, or on the floor, waiting for a bandage. */
	bool NeedsBandage() const { return !bDead && (bFallen ? !bBound : Task == ETCTask::Heal && Activity == TEXT("Wounded") && HealthPct < 92); }
	/** Away from a fire or a flood. */
	void Shy(const FVector& From, bool bFire);

	// ---- people with something to say
	/** Has a problem and looks for a Director. */
	UPROPERTY(Replicated) bool bAsks = false;
	void Visit(ATCCharacter* To);
	void EndVisit();
	bool IsTalking() const { return TalkTo.IsValid(); }
	/** Comes to a meeting: stands there, looks at something, for so many seconds. */
	/** Be there and listen; on this chair if there is one. */
	void OrderAttend(const FVector& At, const FVector& Look, FName Clip, float Seconds, const struct FTCSeat* On = nullptr);
	bool OnChair() const { return bOnChair; }
	/** What the hands do while listening. */
	void Gesture(FName Clip) { if (bOnChair && !bDead) Activity = ActClip = Clip; }
	/** Whoever sits or stands in this room on no particular order goes somewhere else. */
	void MakeRoom(int32 Room);

	// ---- tied up
	/** Where a rope holds this person: round the chest. */
	FVector TiePoint() const;
	/** Server: a rope wants this person moved. Walks along, gets dragged, or dangles. */
	void RopePull(const FVector& Delta, const FVector& Dir, float Dt);
	bool Tied() const;
	/** Limbs hang loose: dragged behind a car or dangling below a helicopter. */
	UPROPERTY(ReplicatedUsing = OnRep_Limp) bool bLimp = false;
	UPROPERTY(Replicated) FVector_NetQuantize10 LimpAt = FVector::ZeroVector;
	UPROPERTY(Replicated) FVector_NetQuantizeNormal LimpUp = FVector::UpVector;
	void Replan() { ThinkIn = 0.f; bPlanned = false; }
	/** Sent by the office towards somebody in trouble. */
	void Respond(const FVector& At, float Seconds) { RespondAt = At; RespondLeft = Seconds; ThinkIn = 0.f; }
	bool IsResponding() const { return RespondLeft > 0.f; }
	/** The places of the office have new numbers, but this one is still there. */
	void SpotMoved(const TMap<int32, int32>& To, uint32 Serial) { if (Spot != INDEX_NONE && SpotSerial + 1 == Serial) if (const int32* N = To.Find(Spot)) { Spot = *N; SpotSerial = Serial; } }
	FString TravelInfo() const;
	float TravelTime() const { return Spot != INDEX_NONE && !bAtSpot ? Travel : 0.f; }

	UPROPERTY(VisibleAnywhere) TObjectPtr<UCapsuleComponent> Capsule;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USkeletalMeshComponent> Mesh;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Gun;
	TWeakObjectPtr<APawn> Leader;
	/** Position inside the squad. */
	int32 Slot = 0;
	/** Multipliers granted by technology. */
	static float HealthScale(const UObject* Ctx, ETCRole R, uint64 Mods = 0);

	// ---- the Soldier Lab
	/** Powers and looks of somebody with upgrades, nullptr for everybody else. */
	UPROPERTY() TObjectPtr<UTCSoldier> Sup;
	/** 0 on the ground, 1 leaping, 2 flying. */
	UPROPERTY(Replicated) uint8 AirMode = 0;
	/** What is left of the energy barrier. */
	UPROPERTY(Replicated) uint8 ShieldPct = 0;
	UFUNCTION(NetMulticast, Unreliable) void MulticastPower(uint8 Kind, const TArray<FVector_NetQuantize>& Pts);
	/** Server: walk to the pedestal and stay there, or leave it for good. */
	void GoToLab();
	void QuitLab();
	UTCAnim* Body() const { return Anim(); }
	FVector GetVelocityShown() const { return SmoothVel; }
	/** How tall somebody of this height can stand where he is. */
	float Fits(float Tall) const;
	/** Something thin over the whole body: diamond, frost, darkness. */
	void Skin(FName Material) { SkinName = Material; bSkinDirty = true; }
	/** The lab at work, every frame anew: floats over the pedestal and glows. */
	void Treat(float Up, const FLinearColor& C, float Amount) { LiftWant = Up; GlowColor = C; GlowWant = Amount; }

	UFUNCTION(NetMulticast, Unreliable) void MulticastShoot(const TArray<FVector_NetQuantize>& Ends);
	UFUNCTION(NetMulticast, Unreliable) void MulticastHurt(FVector_NetQuantize At, uint8 Kind);
	static FString RandomName(bool bFemale, int32 Seed);

private:
	friend class UTCSoldier;
	UFUNCTION() void OnRep_Look();
	UFUNCTION() void OnRep_Dead();
	UFUNCTION() void OnRep_Vehicle();
	UFUNCTION() void OnRep_Move();
	UFUNCTION() void OnRep_Limp();
	void GoLimp(bool b);
	UFUNCTION() void OnRep_Fallen();
	UFUNCTION() void OnRep_Carried();
	void TickFallen(float Dt);
	/** In somebody's arms: every machine works out where that is. */
	void Ride();
	float FellFor = 0.f, Bleed = 0.f, MoanWait = 6.f, HelpT = 0.f;
	TWeakObjectPtr<ATCCharacter> Asking;
	FVector Regard = FVector::ZeroVector;
	bool bRegard = false;
	/** A chair at the meeting table: on the way to it, sitting on it. */
	bool bChair = false, bOnChair = false;
	FVector ChairAt = FVector::ZeroVector, ChairFrom = FVector::ZeroVector;
	float ChairYaw = 0.f;
	void TickLimp(float Dt);
	void PoseLimp(float Dt);
	float FloorAt(const FVector& N, float Z) const;
	float TieHeight() const;
	FVector LimpP = FVector::ZeroVector, LimpWas = FVector::ZeroVector, LimpPull = FVector::UpVector, ShowLimp = FVector::ZeroVector, ShowUp = FVector::UpVector;
	float LimpDt = .016f, LimpCalm = 0.f, RopeTight = 0.f, RopeHeld = 0.f, RopeTalk = 0.f, Drag = 0.f;
	UTCAnim* Anim() const;

	// ---- mind (server)
	void Think(float Dt);
	void PlanRoutine();
	bool GoToSpot(ETCTask T, TFunctionRef<bool(const FTCSpotDef&)> Filter, float Stay);
	void LeaveSpot();
	void DoSpot(float Dt, FTCPerson& P);
	bool Combat(float Dt, FTCPerson& P);
	/** Flames, rockets, plasma and rails; only soldiers from the lab carry them. */
	void FireHeavy(const FTCWeaponDef& W, FTCPerson& P, int32 Foe, const FVector& Eye, const FVector& Aim);
	void PoseBody(float Dt);
	/** Performance options: how often, how far, with a shadow or not. */
	void Ease(float Dt);
	float EaseWait = 0.f, EaseNow = 0.f;
	bool bFewNow = false, bShade = true;
	void Needs(float Dt, FTCPerson& P);
	void Chatter(float Dt, const FTCPerson& P);
	void Die(const FTCHit& Hit);

	// ---- legs (server)
	bool MoveTo(const FVector& Goal, float Accept, float Speed);
	void StopMove() { Path.Reset(); PathI = 0; bPathing = false; }
	void StepMove(float Dt);
	bool Arrived() const { return Path.Num() == 0 && !bPathing; }
	void OnPath(uint32 Id, ENavigationQueryResult::Type Result, TSharedPtr<struct FNavigationPath, ESPMode::ThreadSafe> P);
	void Face(float Yaw, float Dt, float Rate = 360.f);
	float RunSpeed() const;

	TArray<FVector> Path;
	int32 PathI = 0;
	uint32 PathId = 0;
	bool bPathing = false;
	int32 PathFails = 0;
	FVector PathGoal = FVector::ZeroVector;
	float PathAge = 0.f, WantSpeed = 160.f, StuckTime = 0.f;
	FVector LastP = FVector::ZeroVector;
	FVector Vel = FVector::ZeroVector;

	float ThinkIn = 0.f, StayLeft = 0.f, ShotWait = 0.f, NetWait = 0.f, SeeWait = 0.f, TalkWait = 8.f, HurtWait = 0.f, RegenWait = 0.f, FearLeft = 0.f;
	int32 Spot = INDEX_NONE;
	/** Seconds on the way to the current place. */
	float Travel = 0.f;
	uint32 SpotSerial = 0;
	bool bPlanned = false, bAtSpot = false;
	ETCTask SpotTask = ETCTask::Idle;
	int32 Burst = 0;
	uint32 FoeId = 0;
	int32 LookFrom = 0;
	bool bFoeSeen = false;
	TWeakObjectPtr<ATCCharacter> TalkTo;
	FVector Post = FVector::ZeroVector;
	TWeakObjectPtr<ATCVehicle> WantVehicle;
	FVector WantGoal = FVector::ZeroVector;
	bool bWantDrive = false;
	FName ActClip;
	FVector RespondAt = FVector::ZeroVector;
	float RespondLeft = 0.f;
	float ActLeft = 0.f;
	bool bHasPost = false;
	FString DeathCause;
	float DeadFor = 0.f;
	int32 FallStep = 0;
	FTimerHandle FallTimer;
	void Fall();
	FVector FellFrom = FVector::ForwardVector;

	// ---- client smoothing
	FVector ShowP = FVector::ZeroVector;
	float ShowYaw = 0.f, ShowPitch = 0.f, Sleepy = 0.f;
	FVector PrevShow = FVector::ZeroVector;
	FVector SmoothVel = FVector::ZeroVector;
	bool bLooked = false;
	/** Did the powers move the body in the last frame? */
	bool bSupMoved = false;
	float Size0 = 1.f, LiftWant = 0.f, LiftNow = 0.f, GlowWant = 0.f, GlowNow = 0.f, LeanNow = 0.f;
	FLinearColor GlowColor = FLinearColor::White;
	FName SkinName;
	bool bSkinDirty = false, bPosed = false;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> GlowSkin;
	/** The new colleague: the figure, and what he wears. */
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Ink1;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Tie;
	float Aside = 0.f;
};
