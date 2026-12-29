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

	/** AI pilot: fly/drive to a point and stop there. */
	void AutoTo(const FVector& P);
	/** An inhabitant takes the wheel and drives (roads) or flies there. False when nobody is around. */
	bool SendDriver(const FVector& Goal, class ATCNpc* Prefer = nullptr);
	TArray<FVector> Route;
	float AutoStuck = 0.f, AutoBack = 0.f;
	bool bAuto = false;
	FVector AutoGoal = FVector::ZeroVector;

private:
	UFUNCTION() void OnRep_Id();
	UFUNCTION() void OnRep_Seats();
	void Setup();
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
		bool bGround = false, bSteer = false;
	};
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
	int32 AiFoe = INDEX_NONE;
	friend class ATCCharacter;
};
