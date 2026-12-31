#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TCTypes.h"
#include "TCCatalog.h"
#include "TCLayout.h"
#include "TCBuildable.generated.h"

class ATCOffice;
class ATCCharacter;
class UStaticMeshComponent;
class ULocalLightComponent;
class UAudioComponent;
class UMaterialInstanceDynamic;

/** Something that goes with a piece of office furniture when it is carried off: its chair, a place where somebody works, something a player can use there. */
USTRUCT()
struct FTCKit
{
	GENERATED_BODY()
	/** 0 another mesh, 1 a place for the staff (ETCSpot), 2 a use for players (ETCUse) */
	UPROPERTY() uint8 Kind = 0;
	UPROPERTY() uint8 Type = 0;
	/** The mesh, or what people do there. */
	UPROPERTY() FName Name;
	/** Relative to the furniture. */
	UPROPERTY() FVector P = FVector::ZeroVector;
	UPROPERTY() FVector Entry = FVector::ZeroVector;
	UPROPERTY() float Yaw = 0.f;
	/** Scale of the mesh, radius of the use. */
	UPROPERTY() float Size = 1.f;
	UPROPERTY() ETCRoom Room = ETCRoom::None;
};

/** Anything the manipulation gun can place: basic parts, furniture, machines, turrets, superweapons. */
UCLASS()
class ATCBuildable : public AActor, public ITCTarget
{
	GENERATED_BODY()
public:
	ATCBuildable();
	virtual void BeginPlay() override;
	virtual void Tick(float Dt) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	static ATCBuildable* Place(UWorld* W, FName Id, const FTransform& T, uint8 Finish, ATCOffice* Office, bool bLoose = false, uint32 Key = 0, const TArray<FTCKit>* Kit = nullptr, uint8 State = 0);

	virtual bool TCIsAlive() const override { return Hp > 0.f; }
	virtual float TCThreat() const override;
	virtual void TCDamage(const FTCHit& Hit) override;
	virtual FVector TCAimPoint() const override;
	virtual float TCRadius() const override;

	UPROPERTY(ReplicatedUsing = OnRep_Look) FName Id;
	/** 0 = as modelled, otherwise index + 1 into TCCat::Finishes(). */
	UPROPERTY(ReplicatedUsing = OnRep_Look) uint8 Finish = 0;
	UPROPERTY(ReplicatedUsing = OnRep_Loose) bool bLoose = false;
	UPROPERTY(Replicated) uint8 HpPct = 100;
	UPROPERTY(Replicated) bool bOn = true;
	UPROPERTY(Replicated) bool bPowered = true;
	UPROPERTY(Replicated) TObjectPtr<ATCOffice> Office;
	/** Turret aim, degrees * 100. */
	UPROPERTY(Replicated) FVector2f Aim = FVector2f::ZeroVector;
	/** Machine specific number: specimen phase, stored charge, cooldown. */
	UPROPERTY(ReplicatedUsing = OnRep_Look) uint8 State = 0;
	/** Furniture that belonged to an office (FTCPiece::Key): it gives no bonus, costs nothing and pays nothing back. 0 = placed by somebody. */
	UPROPERTY(ReplicatedUsing = OnRep_Look) uint32 Key = 0;
	UPROPERTY(ReplicatedUsing = OnRep_Look) TArray<FTCKit> Kit;
	/** What a player can use here, close to a point. */
	const FTCKit* UseNear(const FVector& At) const;
	const FTCObjectDef* Def = nullptr;
	float Hp = 100.f;
	bool Works() const { return bOn && Hp > 0.f && !bLoose && (bPowered || !Def || Def->Power >= 0.f); }

	/** Server: a player pressed use. Returns the message to show. */
	FString Use(ATCCharacter* Who);
	FString Prompt() const;
	void SetState(uint8 S) { State = S; OnRep_Look(); ForceNetUpdate(); }
	void SetFinish(uint8 F);
	void SetLoose(bool b);
	void MoveTo(const FTransform& T);
	void TakeApart(bool bRefund);
	void Fix(float Amount);
	/** Places where staff can work, in world space. */
	void Spots(TArray<FTCSpotDef>& Out) const;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Mesh;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Head;
	/** The chairs of a desk that was carried away with it. */
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Chairs;
	bool bHeld = false;
	bool IsTurret() const { return Def && (Def->Func == ETCFunc::Turret || Def->Func == ETCFunc::FlameTurret || Def->Func == ETCFunc::Tesla); }
	/** Where the sight of a sentry sits. */
	FVector SightPoint() const;
	/** So far down that no barrel can point there: whoever stands at the wall is safe from the guns on the roof. */
	bool TooLow(const FVector& P) const;

	UFUNCTION(NetMulticast, Unreliable) void MulticastFire(FVector_NetQuantize End, uint8 Kind);
	UFUNCTION(NetMulticast, Unreliable) void MulticastArc(const TArray<FVector_NetQuantize>& Pts);
	UFUNCTION(NetMulticast, Reliable) void MulticastDestroyed();

private:
	UFUNCTION() void OnRep_Look();
	UFUNCTION() void OnRep_Loose();
	void Build();
	void TickTurret(float Dt);
	void TickField(float Dt);
	void Visuals(float Dt);
	FVector MuzzlePoint() const;
	UPROPERTY() TArray<TObjectPtr<ULocalLightComponent>> Glow;
	UPROPERTY() TObjectPtr<UAudioComponent> Hum;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Extra;
	bool bListed = false;
	FName BuiltId;
	FVector HeadAt = FVector::ZeroVector;
	bool bHeadZ = false;
	FVector2f AimShown = FVector2f::ZeroVector;
	uint32 FoeId = 0;
	int32 LookFrom = 0;
	float SeekWait = 0.f, FireWait = 0.f, FieldWait = 0.f, Heat = 0.f, Spin = 0.f, SleepWait = 0.f;
};
