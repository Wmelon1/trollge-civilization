#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "TCTypes.h"
#include "TCGameState.generated.h"

class ATCTrollgeManager;
class ATCOffice;
class ATCSky;
class ATCNpc;

USTRUCT(BlueprintType)
struct FTCRules
{
	GENERATED_BODY()
	/** 0 calm, 1 normal, 2 hard, 3 nightmare */
	UPROPERTY() uint8 Difficulty = 1;
	UPROPERTY() float Growth = 1.f;
	UPROPERTY() float TrollHealth = 1.f;
	UPROPERTY() float TrollDamage = 1.f;
	UPROPERTY() int32 TrollCap = 3000;
	UPROPERTY() int32 StartTrolls = 36;
	UPROPERTY() float DayMinutes = 24.f;
	/** The dead rise as Trollge. */
	UPROPERTY() bool bInfection = true;
	/** Sandbox: everything unlocked and free. */
	UPROPERTY() bool bCreative = false;
	/** Game hours simulated per real hour away from the save, 0 = off. */
	UPROPERTY() float OfflineHours = 24.f;
};

USTRUCT()
struct FTCAlertMsg
{
	GENERATED_BODY()
	UPROPERTY() ETCAlert Type = ETCAlert::Info;
	UPROPERTY() FString Text;
	UPROPERTY() float Hours = 0.f;
	UPROPERTY() FVector_NetQuantize Loc = FVector::ZeroVector;
};

USTRUCT()
struct FTCSquad
{
	GENERATED_BODY()
	UPROPERTY() int32 Id = 0;
	UPROPERTY() FString Name;
	UPROPERTY() ETCSquadOrder Order = ETCSquadOrder::Hold;
	UPROPERTY() ETCFormation Formation = ETCFormation::Phalanx;
	UPROPERTY() FVector_NetQuantize Anchor = FVector::ZeroVector;
	UPROPERTY() float Yaw = 0.f;
	UPROPERTY() uint8 Count = 0;
	UPROPERTY() float Health = 1.f;
	UPROPERTY() TObjectPtr<APawn> Leader;
	/** Away on an AI-led mission. */
	UPROPERTY() int32 Mission = 0;
};

USTRUCT()
struct FTCMission
{
	GENERATED_BODY()
	UPROPERTY() int32 Id = 0;
	UPROPERTY() FName Kind;
	UPROPERTY() FString Title;
	UPROPERTY() FString Status;
	UPROPERTY() FVector_NetQuantize Loc = FVector::ZeroVector;
	UPROPERTY() int32 Office = INDEX_NONE;
	UPROPERTY() int32 Squad = 0;
	UPROPERTY() float Progress = 0.f;
	UPROPERTY() float HoursLeft = 0.f;
	UPROPERTY() float Odds = .5f;
	UPROPERTY() bool bPlayerLed = false;
	/** 0 offered, 1 active, 2 done, 3 failed */
	UPROPERTY() uint8 State = 0;
	UPROPERTY() int32 Goal = 0;
	UPROPERTY() int32 Count = 0;
	UPROPERTY() FTCStock Reward;
};

DECLARE_MULTICAST_DELEGATE_OneParam(FTCOnAlert, const FTCAlertMsg&);
/** phase that fell, where, who did it, true when it will never come back */
DECLARE_MULTICAST_DELEGATE_FourParams(FTCOnTrollKilled, ETCPhase, const FVector&, AActor*, bool);

/** Replicated state of the whole civilization. */
UCLASS()
class ATCGameState : public AGameStateBase
{
	GENERATED_BODY()
public:
	ATCGameState();
	virtual void BeginPlay() override;
	virtual void Tick(float Dt) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	static ATCGameState* Get(const UObject* Ctx);

	// ---- clock
	/** Hours since midnight before day 1. */
	UPROPERTY(ReplicatedUsing = OnRep_Hours) float Hours = 32.f;
	UPROPERTY(Replicated) float TimeScale = 1.f;
	UPROPERTY(Replicated) ETCWeather Weather = ETCWeather::Clear;
	UPROPERTY(Replicated) FTCRules Rules;
	float HourOfDay() const { return FMath::Fmod(LocalHours, 24.f); }
	int32 Day() const { return int32(LocalHours / 24.f); }
	bool IsNight() const { const float H = HourOfDay(); return H < 5.8f || H > 20.2f; }
	/** Server: jump to an hour of the current (or next) day. */
	void SetHour(float H);
	void SetTotalHours(float H) { Hours = LocalHours = H; }
	float HoursPerSecond() const { return 24.f / (FMath::Max(1.f, Rules.DayMinutes) * 60.f) * TimeScale; }

	// ---- census
	UPROPERTY(Replicated) int32 Census[4];
	UPROPERTY(Replicated) int32 Kills = 0;
	UPROPERTY(Replicated) int32 Deaths = 0;
	UPROPERTY(Replicated) int32 PeakTrolls = 0;
	int32 TotalTrolls() const { return Census[0] + Census[1] + Census[2] + Census[3]; }

	// ---- research
	UPROPERTY(ReplicatedUsing = OnRep_Techs) TArray<FName> Techs;
	UPROPERTY(Replicated) FName CurrentTech;
	UPROPERTY(Replicated) float TechProgress = 0.f;
	UPROPERTY(Replicated) TArray<FName> TechQueue;
	/** AI picks projects when the queue is empty. */
	UPROPERTY(Replicated) bool bAutoResearch = true;
	/** Points per hour, for the UI. */
	UPROPERTY(Replicated) float ResearchRate = 0.f;
	bool HasTech(FName Id) const { return Id.IsNone() || Rules.bCreative || TechSet.Contains(Id); }
	bool CanResearch(FName Id) const;
	/** Project that waits for ink samples (hint shown once). */
	FName SampleHint;
	/** First project that can start now on the way to a technology. */
	FName FirstStep(FName Goal) const;
	/** What the staff would work on next, given what the office is short of. */
	FName StaffChoice() const;
	/** Server: feed research points into the current project. */
	void AddResearch(float Points);
	void QueueTech(FName Id, bool bFront);
	void UnqueueTech(FName Id);
	void GrantTech(FName Id, bool bSilent = false);

	// ---- world actors
	UPROPERTY(Replicated) TObjectPtr<ATCTrollgeManager> Trolls;
	UPROPERTY(Replicated) TArray<TObjectPtr<ATCOffice>> Offices;
	ATCOffice* HQ() const { return Offices.Num() ? Offices[0] : nullptr; }
	UPROPERTY() TObjectPtr<ATCSky> Sky;
	/** Server: everything Trollge may attack or collide with (implements ITCTarget). */
	TArray<TWeakObjectPtr<AActor>> TargetActors;
	void RegisterTarget(AActor* A) { TargetActors.AddUnique(A); }
	/** Server: circles (x, y, radius) currently observed by people, radar, drones and allied offices. */
	TArray<FVector> Intel;
	FTCOnTrollKilled OnTrollKilled;
	/** Server list of living NPC actors. */
	TArray<TWeakObjectPtr<ATCNpc>> Npcs;

	// ---- squads and missions
	UPROPERTY(Replicated) TArray<FTCSquad> Squads;
	UPROPERTY(Replicated) TArray<FTCMission> Missions;
	FTCSquad* Squad(int32 Id) { return Squads.FindByPredicate([Id](const FTCSquad& S) { return S.Id == Id; }); }
	FTCMission* Mission(int32 Id) { return Missions.FindByPredicate([Id](const FTCMission& S) { return S.Id == Id; }); }

	/** Hours until each superweapon (index 1..4) is ready again. */
	UPROPERTY(Replicated) float SuperCooldown[5];

	// ---- messages
	/** Server: tell everyone. */
	void Alert(ETCAlert Type, const FString& Text, const FVector& Loc = FVector::ZeroVector);
	UFUNCTION(NetMulticast, Reliable) void MulticastAlert(const FTCAlertMsg& Msg);
	UFUNCTION(NetMulticast, Unreliable) void MulticastSuper(uint8 Kind, FVector_NetQuantize L);
	FTCOnAlert OnAlert;
	TArray<FTCAlertMsg> Log;

	/** Threat level 0..1 near the HQ, drives music and alarm lights. */
	UPROPERTY(Replicated) float Threat = 0.f;

private:
	UFUNCTION() void OnRep_Hours();
	UFUNCTION() void OnRep_Techs() { TechSet = TSet<FName>(Techs); }
	float LocalHours = 32.f;
	float SyncTimer = 0.f;
	float WeatherTimer = 3.f;
	TSet<FName> TechSet;
};
