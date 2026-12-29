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
	bool operator==(const FTCNpcLook& O) const { return Role == O.Role && bFemale == O.bFemale && Seed == O.Seed && Weapon == O.Weapon; }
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
	virtual bool TCIsAlive() const override { return !bDead; }
	virtual bool TCIsHuman() const override { return true; }
	virtual float TCThreat() const override;
	virtual void TCDamage(const FTCHit& Hit) override;
	virtual FVector TCAimPoint() const override { return GetActorLocation() + FVector(0, 0, 125); }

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
	bool IsBusyFighting() const { return Task == ETCTask::Fight || Task == ETCTask::Flee; }
	void Board(ATCVehicle* V, int32 InSeat);
	void Unboard(const FVector& At);
	void Heal(float Amount);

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
	FString TravelInfo() const;
	float TravelTime() const { return Spot != INDEX_NONE && !bAtSpot ? Travel : 0.f; }

	UPROPERTY(VisibleAnywhere) TObjectPtr<UCapsuleComponent> Capsule;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USkeletalMeshComponent> Mesh;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Gun;
	TWeakObjectPtr<APawn> Leader;
	/** Position inside the squad. */
	int32 Slot = 0;
	/** Multipliers granted by technology. */
	static float HealthScale(const UObject* Ctx, ETCRole R);

	UFUNCTION(NetMulticast, Unreliable) void MulticastShoot(const TArray<FVector_NetQuantize>& Ends);
	UFUNCTION(NetMulticast, Unreliable) void MulticastHurt(FVector_NetQuantize At, uint8 Kind);
	static FString RandomName(bool bFemale, int32 Seed);

private:
	UFUNCTION() void OnRep_Look();
	UFUNCTION() void OnRep_Dead();
	UFUNCTION() void OnRep_Vehicle();
	UFUNCTION() void OnRep_Move();
	UFUNCTION() void OnRep_Limp();
	void GoLimp(bool b);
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
};
