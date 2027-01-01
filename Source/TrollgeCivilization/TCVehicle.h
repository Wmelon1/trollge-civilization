#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "TCTypes.h"
#include "TCVehicle.generated.h"

class UBoxComponent;
class UStaticMeshComponent;
class UAudioComponent;
class USpotLightComponent;
class ATCNpc;
class ATCOffice;
struct FTCVehicleDef;

USTRUCT()
struct FTCDrive
{
	GENERATED_BODY()
	UPROPERTY() float Throttle = 0.f;
	UPROPERTY() float Steer = 0.f;
	UPROPERTY() float Lift = 0.f;
	UPROPERTY() float Roll = 0.f;
	UPROPERTY() bool bBrake = false;
	/** View direction of the driver (aircraft follow it). */
	UPROPERTY() float Yaw = 0.f;
	UPROPERTY() float Pitch = 0.f;
};

USTRUCT()
struct FTCGunAim
{
	GENERATED_BODY()
	UPROPERTY() float Yaw = 0.f;
	UPROPERTY() float Pitch = 0.f;
};

/** Every vehicle: ray-cast suspension or thrusters on a physics body, first person seats, gunners, soldiers on board. */
UCLASS()
class ATCVehicle : public APawn, public ITCTarget
{
	GENERATED_BODY()
public:
	ATCVehicle();
	virtual void BeginPlay() override;
	virtual void Tick(float Dt) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void OnRep_ReplicatedMovement() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	static ATCVehicle* Spawn(UWorld* W, FName Id, const FVector& At, float Yaw);

	virtual bool TCIsAlive() const override { return Hp > 0.f; }
	virtual bool TCIsHuman() const override { return NumRiders() > 0; }
	virtual float TCThreat() const override { return NumRiders() > 0 ? 1.4f : .3f; }
	virtual void TCDamage(const FTCHit& Hit) override;
	virtual FVector TCAimPoint() const override;
	virtual float TCRadius() const override;

	UPROPERTY(ReplicatedUsing = OnRep_Id) FName Id;
	UPROPERTY(Replicated) float HpPct = 1.f;
	/** Character or NPC per seat, 0 drives. */
	UPROPERTY(ReplicatedUsing = OnRep_Seats) TArray<TObjectPtr<AActor>> Seats;
	UPROPERTY(Replicated) FTCDrive Drive;
	UPROPERTY(Replicated) TArray<FTCGunAim> Aim;
	UPROPERTY(Replicated) bool bEngine = false;
	UPROPERTY(Replicated) bool bLights = true;
	UPROPERTY(Replicated) FString Label;
	// ---- supplies
	/** Office that owns it: 0 = ours, -1 = nobody. */
	UPROPERTY(Replicated) int32 Base = 0;
	/** Soldiers may take it for supply transports. */
	UPROPERTY(Replicated) bool bForWork = true;
	/** Supply transport it drives for right now, 0 = none. */
	UPROPERTY(Replicated) int32 Haul = 0;
	UPROPERTY(ReplicatedUsing = OnRep_Cargo) FTCStock Cargo;
	void SetCargo(const FTCStock& S);
	/** Supplies it can carry. */
	float Hold() const;
	const FTCVehicleDef* Def = nullptr;
	float Hp = 100.f;

	int32 NumRiders() const;
	int32 FreeSeat(bool bDriver = true) const;
	bool Enter(AActor* Who, int32 Wish = -1);
	void Leave(AActor* Who);
	void SwitchSeat(AActor* Who, int32 To);
	int32 SeatOf(const AActor* Who) const { return Seats.IndexOfByKey(Who); }
	/** Eye of a seat in world space. */
	FTransform EyeTransform(int32 Seat) const;
	/** Guns fired from this seat. */
	TArray<int32> GunsOf(int32 Seat) const;
	FVector GunMuzzle(int32 Gun) const;
	bool IsAir() const;
	float Speed() const { return Velocity.Size(); }
	float Altitude() const;
	/** For tests: how deep wheels and bodywork are in the ground right now, cm. */
	void Sunk(float& Wheels, float& Hull, FString& What) const;
	FVector Velocity = FVector::ZeroVector;

	UFUNCTION(NetMulticast, Unreliable) void MulticastFire(uint8 Gun, FVector_NetQuantize End);
	UFUNCTION(NetMulticast, Reliable) void MulticastWreck();
	void DeployAll(bool bGuard);
	void FireGun(int32 Gun, const FVector& Target, AActor* By);
	bool GunReady(int32 Gun) const;
	float GunWait(int32 Gun) const { return Cool.IsValidIndex(Gun) ? Cool[Gun] : 0.f; }
	void Fix(float Amount);

	UPROPERTY(VisibleAnywhere) TObjectPtr<UBoxComponent> Body;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Mesh;

	/** AI pilot: fly/drive to a point and stop there. Stop = how close, in cm. */
	void AutoTo(const FVector& P, float Stop = 1100.f);
	/** Length of the way that is left, in cm. */
	/** Soldiers drive supplies, no Director is on board: the road is more dangerous for them. */
	bool OnSupplyRun() const;
	/** Seconds until a transport that ran into something gets going again (tests). */
	float Stall() const { return StallT; }
	int32 CratesShown() const { return Crates.Num(); }
	double RouteLeft() const;
	/** What it averages on the road, in cm/s. */
	static float RoadSpeed(const FTCVehicleDef& D);
	/** Time was skipped (a Director slept): drive on for that long at once. Returns the seconds left over after arriving. */
	float Forward(float Seconds);
	/** Too far from every Director to be seen: it glides along its route instead of being simulated wheel by wheel. */
	bool bRail = false;
	void SetRail(bool b);
	/** Stuck for good: slip past whatever is in the way for a few seconds. */
	void Glide(float Seconds) { GlideT = Seconds; WatchT = 0.f; }
	/** Puts it on the ground there, level with the slope. */
	void Settle(const FVector& At, float Yaw);
	/** How often it had to back up on this trip. */
	int32 AutoTries = 0;
	float AutoStop = 1100.f;
	/** An inhabitant takes the wheel and drives (roads) or flies there. False when nobody is around. */
	bool SendDriver(const FVector& Goal, class ATCNpc* Prefer = nullptr);
	TArray<FVector> Route;
	float AutoStuck = 0.f, AutoBack = 0.f;
	bool bAuto = false;
	FVector AutoGoal = FVector::ZeroVector;

private:
	UFUNCTION() void OnRep_Id();
	UFUNCTION() void OnRep_Seats();
	UFUNCTION() void OnRep_Cargo();
	void Setup();
	void Rail(float Dt);
	void Watch();
	void Bump(float Dt);
	/** Speed that suits the road ahead; Ang = how far to turn towards it. */
	float Cruise(float V, float& Ang, FVector& Aim2);
	void LookDownLane(const FVector& Ahead, float V);
	/** Whoever claws at a transport hangs on for a moment: the part of its speed that is left, 0-1. */
	float Held(float Dt);
	float Claws = 0.f;
	float RailV = 0.f, WatchT = 0.f, GlideT = 0.f, StallT = 0.f, LookT = 0.f, Dodge = 0.f, DodgeNow = 0.f, LaneFree = 1e9f, LaneSpeed = 1e9f;
	bool bYield = false;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Crates;
	void Physics(float Dt);
	void Wheels(float Dt);
	void Fly(float Dt);
	void AiCrew(float Dt);
	void Visuals(float Dt);
	void PlaceRider(AActor* A, int32 Seat);
	FVector ExitPoint(int32 Seat) const;

	struct FWheel
	{
		FVector P = FVector::ZeroVector;
		float Comp = 0.f, Spin = 0.f;
		/** Where the picture shows it. */
		float Shown = 0.f;
		bool bGround = false, bSteer = false;
	};
	/** Feels the ground along the whole rim; Comp = how far the spring is pressed in. */
	bool Probe(const FWheel& W, const FTransform& T, float& Comp, FHitResult& H) const;
	/** Whatever fell through the ground is put back on top of it. */
	void Rescue();
	UPROPERTY() TObjectPtr<UBoxComponent> Skid;
	float StillT = 0.f;

	TArray<FWheel> Wheel;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> WheelMesh;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> TurretMesh;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> GunMesh;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Rotor;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> TailRotor;
	UPROPERTY() TArray<TObjectPtr<USpotLightComponent>> Beams;
	UPROPERTY() TObjectPtr<UAudioComponent> Motor;
	TArray<FVector> EyeAt;
	TArray<float> Cool;
	TArray<FTCGunAim> AimShown;
	FName BuiltId;
	float RotorSpeed = 0.f, RotorAngle = 0.f, SteerNow = 0.f, RamWait = 0.f, AiWait = 0.f, SmokeWait = 0.f, Idle = 0.f, StuckT = 0.f, Healing = 0.f;
	FVector LastV = FVector::ZeroVector;
	FVector NetP = FVector::ZeroVector, NetV = FVector::ZeroVector;
	FQuat NetQ = FQuat::Identity;
	float NetAge = 0.f;
	bool bNet = false;
	int32 AiFoe = INDEX_NONE, AiFrom = 0;
public:
	/** How much every claw holds a transport back, and how much more it hurts one. They sprint, so whatever is held too long never gets away. */
	static inline float ClawHold = 550.f, ClawHarm = 1.f;
private:
	uint32 AiFoeId = 0;
	friend class ATCCharacter;
};
