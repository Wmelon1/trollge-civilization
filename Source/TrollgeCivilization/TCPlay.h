#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "TCTypes.h"
#include "TCFun.h"
#include "TCPlay.generated.h"

class ATCCharacter;
class ATCOffice;
class ATCPlayerController;
class SWidget;
class UBoxComponent;
class UStaticMeshComponent;
class UWidgetComponent;
struct FTCFocus;
struct FTCSlot;

/** A ball at rest: where on the cloth (cm, X along the table), or in a pocket. */
USTRUCT()
struct FTCBall
{
	GENERATED_BODY()
	UPROPERTY() FVector2f P = FVector2f::ZeroVector;
	UPROPERTY() bool bIn = false;
};

/** One stroke. Every machine computes the balls from it by itself and arrives at the same picture. */
USTRUCT()
struct FTCStroke
{
	GENERATED_BODY()
	UPROPERTY() uint16 Serial = 0;
	UPROPERTY() float Yaw = 0.f;
	/** 0..1 */
	UPROPERTY() float Power = 0.f;
	/** Where the tip meets the ball: right, up, each -1..1. */
	UPROPERTY() FVector2f Spin = FVector2f::ZeroVector;
};

USTRUCT()
struct FTCPoolPlayer
{
	GENERATED_BODY()
	UPROPERTY() TObjectPtr<ATCCharacter> Who;
	UPROPERTY() FString Name;
	UPROPERTY() int32 Points = 0;
	/** Balls in a row, now and at best. */
	UPROPERTY() int32 Run = 0;
	UPROPERTY() int32 Best = 0;
};

/** The balls on a table while they roll: small equal steps, no engine physics. */
struct FTCPoolSim
{
	struct FBall { FVector2D P, V = FVector2D::ZeroVector, S = FVector2D::ZeroVector; double W = 0.0; bool bIn = false; int32 Pocket = 0; };
	/** 0 ball on ball, 1 cushion, 2 pocket, 3 the cue. */
	struct FNoise { uint8 Kind = 0; FVector2D P; float Loud = 0.f; };
	FBall B[16];
	double T = 0.0, Rest = 0.0;
	bool bMoving = false;
	int32 FirstHit = 0;
	TArray<FNoise> Noises;
	void Set(const TArray<FTCBall>& Balls);
	void Get(TArray<FTCBall>& Balls) const;
	void Strike(const FTCStroke& S);
	/** Runs for so many seconds; at most until everything lies still. */
	void Run(double Dt);
	/** The first ball in the way of the cue ball. -1 = a cushion. Out: where the cue ball is then. */
	int32 Look(const FVector2D& Dir, FVector2D& At) const;
	static void Rack(TArray<FTCBall>& Balls);
private:
	void Step();
};

/** A pool table with its balls. Whoever joins takes turns; a ball in a pocket is a point and another stroke. */
UCLASS()
class ATCPool : public AActor
{
	GENERATED_BODY()
public:
	ATCPool();
	virtual void BeginPlay() override;
	virtual void Tick(float Dt) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UPROPERTY(ReplicatedUsing = OnRep_Balls) TArray<FTCBall> Balls;
	UPROPERTY(ReplicatedUsing = OnRep_Stroke) FTCStroke Stroke;
	UPROPERTY(Replicated) TArray<FTCPoolPlayer> Players;
	UPROPERTY(Replicated) uint8 Turn = 0;
	/** The cue of whoever is to play, for the others. */
	UPROPERTY(Replicated) float AimYaw = 0.f;
	UPROPERTY(Replicated) uint8 AimPull = 0;
	UPROPERTY(Replicated) FString Say;

	// ---- server
	void Join(ATCCharacter* C);
	void Leave(ATCCharacter* C);
	void Shoot(ATCCharacter* C, float Yaw, float Power, const FVector2f& Spin);
	// ---- whoever plays, on their own computer
	void Input(ATCCharacter* C, ATCPlayerController* PC, float Dt);
	void View(const ATCCharacter* C, float Dt, struct FMinimalViewInfo& Out);
	bool Rolling() const { return Sim.bMoving || StrikeT > 0.f; }
	const FTCPoolPlayer* Current() const { return Players.IsValidIndex(Turn) ? &Players[Turn] : nullptr; }
	bool MyTurn(const ATCCharacter* C) const { return C && Current() && Current()->Who == C && !Rolling(); }
	float MyYaw = 0.f, MyPower = 0.f, MyPitch = 24.f, MyOrbit = 0.f;
	FVector2f MySpin = FVector2f::ZeroVector;
	/** A stroke that puts a ball away, if there is an easy one (tests). */
	bool Advice(float& Yaw, float& Power) const;
	/** Its place: which piece of which office, or somebody's own table. */
	TWeakObjectPtr<AActor> Host;
	uint32 Key = 0;
	int32 Office = 0;

private:
	UFUNCTION() void OnRep_Balls();
	UFUNCTION() void OnRep_Stroke();
	void Settle();
	void Place(int32 I, const FVector2D& P);
	void Picture(float Dt);
	FVector World(const FVector2D& P, double Up = 0.0) const;
	FTCPoolSim Sim;
	uint16 Done = 0;
	bool bSettled = true, bHold = false;
	float StrikeT = 0.f, Swing = 0.f, SendWait = 0.f, Kick = 0.f, IdleT = 0.f;
	FVector CamP = FVector::ZeroVector, CamAt = FVector::ZeroVector;
	bool bCam = false;
	FVector2D Drawn[16];
	FQuat Turned[16];
	float Sink[16];
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Ball;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Cue;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Guide;
};

USTRUCT()
struct FTCShooter
{
	GENERATED_BODY()
	UPROPERTY() TObjectPtr<ATCCharacter> Who;
	UPROPERTY() FString Name;
	UPROPERTY() int32 Points = 0;
	UPROPERTY() int32 Hits = 0;
	UPROPERTY() int32 Shots = 0;
};

/** The shooting range: 45 seconds, targets that pop up, one kind of which only wanted to bring the invoices. */
UCLASS()
class ATCRange : public AActor
{
	GENERATED_BODY()
public:
	ATCRange();
	virtual void Tick(float Dt) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UPROPERTY(Replicated) int32 Room = 0;
	/** Per target: 0 down, 1 the face, 2 the clerk. */
	UPROPERTY(Replicated) TArray<uint8> Up;
	/** 0 closed, 1 get ready, 2 go, 3 over. */
	UPROPERTY(ReplicatedUsing = OnRep_Stage) uint8 Stage = 0;
	UPROPERTY(Replicated) uint8 Left = 0;
	UPROPERTY(Replicated) TArray<FTCShooter> Shooters;

	// ---- server
	void Start(ATCCharacter* By);
	/** A shot was fired by somebody in this room; and what it hit. */
	void Shot(ATCCharacter* By);
	void Hit(ATCCharacter* By, const FVector& At);
	UFUNCTION(NetMulticast, Unreliable) void MulticastHit(uint8 Target, int16 Points);
	bool Holds(const AActor* A) const;
	/** Tests: what a good shot would aim at. */
	bool Best(FVector& At) const;
	FTransform Console = FTransform::Identity, Board = FTransform::Identity;
	bool bConsole = false, bBoard = false;
	/** What just happened, for the screens of the shooters: points and when. */
	int32 LastPoints = 0;
	float LastTime = -10.f;
	int32 Targets() const { return Hinge.Num(); }

private:
	UFUNCTION() void OnRep_Stage();
	void Look();
	void TickServer(float Dt);
	void Write();
	TArray<FTransform> Hinge;
	TArray<float> Row, Lean, Stay, Wait, Shock;
	TArray<uint8> Shown;
	uint32 Serial = 0;
	float Clock = 0.f, Next = 0.f, LookWait = 0.f;
	int32 BeepAt = 0;
	uint32 Written = 0;
	int32 Paints = 0;
	TMap<TWeakObjectPtr<ATCCharacter>, TArray<FTCSlot>> Bags;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Figure;
	UPROPERTY() TArray<TObjectPtr<UBoxComponent>> Block;
	UPROPERTY() TObjectPtr<UWidgetComponent> Sign;
};

/** Keeps a game at every pool table and in every shooting range, and knows what somebody looks at. */
UCLASS()
class UTCPlay : public UTickableWorldSubsystem
{
	GENERATED_BODY()
public:
	static UTCPlay* Get(const UObject* Ctx);
	virtual bool DoesSupportWorldType(const EWorldType::Type T) const override { return T == EWorldType::Game || T == EWorldType::PIE; }
	virtual void Tick(float Dt) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UTCPlay, STATGROUP_Tickables); }
	/** Something to play with (or to pet) under a look. */
	static bool FocusAt(const ATCCharacter* C, const FVector& From, const FVector& Dir, double Far, const FString& Key, FTCFocus& F);
	/** Server: the use key on one of them (codes 9, 11, 12 of ServerDuty). */
	static void Use(ATCCharacter* C, uint8 What, AActor* On);
	static ATCRange* RangeOf(const ATCCharacter* C);
	/** Something to read in the world: a sheet of Slate on a surface, front = X of the transform. */
	static UWidgetComponent* Sheet(AActor* On, const TSharedRef<SWidget>& W, const FTransform& T, const FVector2D& Px, double Cm, bool bSolid, float Glow);
	void Sync();

private:
	float Wait = 1.f;
};
