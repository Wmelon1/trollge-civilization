#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TCTypes.h"
#include "TCLab.generated.h"

class ATCCharacter;
class ATCNpc;
class ATCOffice;
class UAudioComponent;
class UInstancedStaticMeshComponent;
class UPointLightComponent;
class UStaticMeshComponent;
class UWidgetComponent;

/** The forty buttons of the Soldier Lab, in the order of the console. Saved as bits: only ever add at the end. */
enum class ETCMod : uint8
{
	Vitality, SecondHeart, Muscle, Titan, Growth, Giant, Bones, Fibres,
	Plating, Diamond, Regen, Thorns, Barrier, Phoenix, Adrenal, Metabolism,
	Torch, Breath, Laser, Lightning, Frost, Slam, Scream, Gravity,
	Face, Tendrils, Blades, Veil,
	Springs, Wings, Blink, Hawk, Reflexes, Pheromones,
	Shotgun, Minigun, Flamer, Rocket, Railgun, Obliterator,
	Count
};

struct FTCModDef
{
	const TCHAR* Name;
	const TCHAR* Desc;
	/** 1 simple, 2 advanced, 3 complex: longer to do and far more expensive. */
	uint8 Tier;
	FTCStock Cost;
	FName Weapon;
};

/** What all upgrades of one person add up to. */
struct FTCSum
{
	uint64 Mods = 0;
	int32 Num = 0;
	float Hp = 1.f, Strength = 1.f, Speed = 1.f, Mass = 1.f, Height = 1.f;
	/** How much muscle shows, 0..1.6. */
	float Bulk = 0.f;
	/** Share of every hit that gets through, and how fast the fists fly. */
	float Harm = 1.f, Rate = 1.f;
	bool Has(ETCMod M) const { return (Mods >> int32(M)) & 1; }
	/** Kilograms on the scales of the lab. */
	float Kilos() const { return 78.f * Height * Height * Height * (1.f + Bulk * .45f) * Mass; }
	/** Damage of one punch. */
	float Punch() const { return 60.f * Strength; }
};

namespace TCLab
{
	constexpr int32 MaxMods = 10;
	constexpr int32 Num = int32(ETCMod::Count);
	/** Two big buttons beside the forty. */
	constexpr int32 Call = 40, Done = 41;

	const TArray<FTCModDef>& Mods();
	inline uint64 Bit(int32 I) { return uint64(1) << I; }
	inline uint64 Guns() { return Bit(34) | Bit(35) | Bit(36) | Bit(37) | Bit(38) | Bit(39); }
	int32 Count(uint64 M);
	FTCSum Sum(uint64 M);
	/** The gun in his hands, None = bare fists. */
	FName Weapon(uint64 M);
	FTCStock Cost(const UObject* Ctx, int32 I);
	/** "$1,600, 20 medicine". */
	FString Price(const FTCStock& S);
	float Seconds(int32 I);
	/** Column and row on the console, counted from the far left. */
	FIntPoint Cell(int32 I);
	int32 Group(int32 I);
	const TCHAR* GroupName(int32 G);
	FLinearColor GroupColor(int32 G);
	FString Names(uint64 M);
}

/** The living part of the Soldier Lab: who stands on the pedestal, what the console does, and everything that moves or glows. */
UCLASS()
class ATCSoldierLab : public AActor
{
	GENERATED_BODY()
public:
	ATCSoldierLab();
	virtual void BeginPlay() override;
	virtual void Tick(float Dt) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Where things stand in the room, in cm. X points from the watchers into the chamber, Y to their right. */
	static constexpr double PedX = 200.0, ConX = -330.0, ConY = -100.0, WallX = -200.0, DoorY = 488.0, PedTop = 36.0;

	UPROPERTY(Replicated) TObjectPtr<ATCOffice> Office;
	/** Stands on the pedestal. */
	UPROPERTY(ReplicatedUsing = OnRep_Subject) TObjectPtr<ATCNpc> Subject;
	/** On the way to it. */
	UPROPERTY(Replicated) TObjectPtr<ATCNpc> Coming;
	/** Procedures that are paid for, the first one is running. */
	UPROPERTY(Replicated) TArray<uint8> Queue;
	/** Goes up whenever a procedure starts or ends. */
	UPROPERTY(ReplicatedUsing = OnRep_Serial) uint8 Serial = 0;

	// ---- server
	/** Sends somebody here. False: Why says what is wrong. */
	bool Invite(ATCNpc* Who, FString& Why);
	void Arrived(ATCNpc* Who);
	/** Whoever was here or on the way is gone, whatever was paid for and not done comes back. */
	void Left(ATCNpc* Who);
	FString Press(int32 I, ATCCharacter* By, bool& bOk);
	/** Upgrades done and ordered. */
	uint64 Planned() const;
	/** Civilians, and soldiers who came from here. */
	static bool Fits(const struct FTCPerson& P, FString* Why = nullptr);

	// ---- everybody
	/** Which button a look rests on, INDEX_NONE for none. */
	int32 Aim(const FVector& From, const FVector& Dir, float Reach, float* Dist = nullptr) const;
	FString Prompt(int32 I) const;
	/** Why a button does nothing right now, empty when it does. */
	FString Trouble(int32 I) const;
	FVector PedestalAt() const { return GetActorTransform().TransformPosition(FVector(PedX, 0, PedTop)); }
	FVector ButtonAt(int32 I) const;
	bool IsRunning() const { return Queue.Num() > 0 && Subject != nullptr; }
	float Progress() const { return IsRunning() ? FMath::Clamp(Clock / TCLab::Seconds(Queue[0]), 0.f, 1.f) : 0.f; }
	/** The button this player's crosshair rests on. */
	int32 Hover = INDEX_NONE;

private:
	UFUNCTION() void OnRep_Subject();
	UFUNCTION() void OnRep_Serial();
	UFUNCTION(NetMulticast, Unreliable) void MulticastPress(uint8 I, bool bOk);
	UFUNCTION(NetMulticast, Reliable) void MulticastDone(uint8 I);
	void Finish();
	void MakeParts();
	void Show(float Dt);
	FTransform PanelT() const;
	static FVector2D ButtonOn(int32 I);

	UPROPERTY() TObjectPtr<UStaticMeshComponent> Ring;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Arms;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Caps;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Big;
	UPROPERTY() TArray<TObjectPtr<UWidgetComponent>> Screens;
	UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> Lamps;
	UPROPERTY() TObjectPtr<UAudioComponent> Hum;
	float Clock = 0.f, Swing = 0.f, RingZ = 300.f, ScanT = 0.f, SparkWait = 0.f, FxWait = 0.f, ColorWait = 0.f, CheckWait = 0.f, Flash = 0.f, DrawWait = 0.f;
	float Sunk[42] = {};
	uint32 PanelHash = 0;
	bool bParts = false, bNear = false;
};
