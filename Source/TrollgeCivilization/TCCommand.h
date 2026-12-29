#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "TCTypes.h"
#include "TCGameState.h"
#include "TCCommand.generated.h"

class ATCNpc;
class ATCOffice;
class ATCCharacter;
class UStaticMeshComponent;

/** What can be asked over the radio. */
UENUM()
enum class ETCRadio : uint8 { Status, AskAid, Gift, Buy, Sell, Reinforce, Invite, JointAttack, Count };

/** Supplies lying around: abandoned offices, mission sites, crash sites. */
UCLASS()
class ATCLoot : public AActor
{
	GENERATED_BODY()
public:
	ATCLoot();
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	FString Take(ATCCharacter* Who);
	UPROPERTY(Replicated) FTCStock Content;
	UPROPERTY(Replicated) int32 Mission = 0;
	UPROPERTY(ReplicatedUsing = OnRep_Look) uint8 Look = 0;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Mesh;
	UFUNCTION() void OnRep_Look();
	FString Describe() const;
};

/** Server brain for everything beyond a single person: squads, missions, radio diplomacy, superweapons. */
UCLASS()
class UTCCommand : public UTickableWorldSubsystem
{
	GENERATED_BODY()
public:
	static UTCCommand* Get(const UObject* Ctx);
	virtual bool DoesSupportWorldType(const EWorldType::Type T) const override { return T == EWorldType::Game || T == EWorldType::PIE; }
	virtual void Tick(float Dt) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UTCCommand, STATGROUP_Tickables); }

	// ---- squads
	int32 CreateSquad(const TArray<int32>& People, APawn* Leader);
	/** Gathers the closest free fighters. */
	int32 Muster(APawn* Leader, int32 Count);
	void Join(int32 Squad, int32 Person);
	void Quit(int32 Person);
	void Disband(int32 Squad);
	void Order(int32 Squad, ETCSquadOrder O, const FVector& At, float Yaw, APawn* Leader = nullptr);
	void SetFormation(int32 Squad, ETCFormation F);
	static FVector SlotPos(const UObject* Ctx, const FTCSquad& S, int32 Slot, int32 Count);

	// ---- missions
	FString StartMission(int32 Id, int32 Squad, bool bPlayerLed);
	void CancelMission(int32 Id);
	void OnLoot(int32 Mission);

	// ---- radio
	bool CanRadio(FString& Why) const;
	FString Radio(int32 Office, ETCRadio What, ETCRes Res, float Amount, ATCCharacter* Who);
	static float Price(ETCRes R, bool bBuy, const ATCOffice* From);

	// ---- superweapons
	bool HasSuper(int32 Kind) const;
	FString FireSuper(int32 Kind, const FVector& At, float Yaw, AActor* By);

	/** Loot caches for an empty office. */
	void StockRuin(ATCOffice* O);

	/** Puts one more mission on the board. */
	void OfferMissions();
private:
	void TickSquads(float Dt);
	void TickMissions(float Dt);
	void FinishMission(FTCMission& M, bool bWon);
	void SendAway(FTCSquad& S, bool bAway);
	void TickStrikes(float Dt);
	void HurtPeople(const FVector& At, float Radius, float Damage, AActor* By);
	void OnKill(ETCPhase P, const FVector& At, AActor* Killer, bool bFinal);
	struct FStrike { int32 Kind = 0; FVector P = FVector::ZeroVector; FVector Dir = FVector::ForwardVector; float T = 0.f; float Next = 0.f; int32 Shots = 0; TWeakObjectPtr<AActor> By; };
	TArray<FStrike> Strikes;
	int32 NextSquad = 1, NextMission = 1;
	float OfferWait = .12f, SquadWait = 0.f;
	bool bHooked = false;
	TSet<int32> Ruins;
	friend class UTCSaveGame;
};
