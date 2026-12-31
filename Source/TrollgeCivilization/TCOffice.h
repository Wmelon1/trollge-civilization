#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TCTypes.h"
#include "TCLayout.h"
#include "TCFun.h"
#include "TCOffice.generated.h"

class UInstancedStaticMeshComponent;
class UStaticMeshComponent;
class URectLightComponent;
class UStaticMesh;
class UMaterialInterface;
class ATCNpc;
class ATCBuildable;
class ATCDoor;
class ATCGameState;
class ATCSoldierLab;

/** Everything about one inhabitant that must survive saving, travelling and despawning. */
USTRUCT()
struct FTCPerson
{
	GENERATED_BODY()
	UPROPERTY() int32 Id = 0;
	UPROPERTY() FString Name;
	UPROPERTY() ETCRole Role = ETCRole::Civilian;
	UPROPERTY() bool bFemale = false;
	UPROPERTY() uint8 Look = 0;
	/** 0..100, high is good. */
	UPROPERTY() float Health = 100.f;
	UPROPERTY() float Food = 85.f;
	UPROPERTY() float Water = 85.f;
	UPROPERTY() float Sanity = 75.f;
	UPROPERTY() float Energy = 85.f;
	/** 0..1 */
	UPROPERTY() float Skill = .2f;
	UPROPERTY() float Trust = .5f;
	UPROPERTY() int32 Squad = 0;
	UPROPERTY() int32 Kills = 0;
	/** Standing order from a Director; Idle = decides alone. */
	UPROPERTY() ETCTask Order = ETCTask::Idle;
	UPROPERTY() FVector OrderAt = FVector::ZeroVector;
	/** Room the person was told to work in, None = any. */
	UPROPERTY() ETCRoom OrderRoom = ETCRoom::None;
	/** Out with a supply transport (see TCConvoy). */
	UPROPERTY() bool bRoad = false;
	/** Upgrades from the Soldier Lab, one bit each (ETCMod). */
	UPROPERTY() uint64 Mods = 0;
	/** 1 on the way to the Soldier Lab, 2 on its pedestal. */
	UPROPERTY() uint8 Lab = 0;
	/** World hour at which the Phoenix Heart works again. */
	UPROPERTY() float Phoenix = 0.f;
	/** World hour a Director was last seen (-1 = not counted yet) and last talked to. */
	UPROPERTY() float Seen = -1.f;
	UPROPERTY() float Talked = -99.f;
	/** Hours of extra zeal left, from meeting a Director. */
	UPROPERTY() float Drive = 0.f;
	/** Has the day off until this world hour. */
	UPROPERTY() float OffUntil = 0.f;
	/** The new colleague. Nobody has noticed. */
	UPROPERTY() bool bTroll = false;
};

/** Numbers shown on the Director's tablet. */
USTRUCT()
struct FTCOfficeStats
{
	GENERATED_BODY()
	UPROPERTY() int32 Pop = 0;
	UPROPERTY() int32 Beds = 0;
	UPROPERTY() uint16 Roles[13] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
	UPROPERTY() uint8 Wounded = 0;
	/** Tubes and cells for living Trollge. */
	UPROPERTY() uint8 Cells = 0;
	/** One survivor every two hours: 0 they come, 1 no free bed, 2 not enough food, 3 nobody is let in, 4 full. */
	UPROPERTY() uint8 Drip = 0;
	UPROPERTY() float Sanity = 75.f;
	UPROPERTY() float Hunger = 85.f;
	/** Net change per hour. */
	UPROPERTY() FTCStock Rate;
	UPROPERTY() float Cap = 600.f;
	UPROPERTY() float PowerMake = 0.f;
	UPROPERTY() float PowerUse = 0.f;
	UPROPERTY() float PowerCap = 60.f;
	/** 0..1 share of the demand that is met. */
	UPROPERTY() float PowerRatio = 1.f;
	UPROPERTY() float Protection = 0.f;
	/** 0..100 state of the building itself: pipes, wiring, roof. Wears down, engineers keep it up. */
	UPROPERTY() float Condition = 92.f;
	UPROPERTY() float ResearchRate = 0.f;
	UPROPERTY() int32 Attackers = 0;
	/** Balance over the last hours, rain and night evened out. */
	UPROPERTY() float AvgFood = 0.f;
	UPROPERTY() float AvgWater = 0.f;
	UPROPERTY() float AvgResearch = 0.f;
};

/** What the AI staff may decide without asking the Directors. */
USTRUCT()
struct FTCAutopilot
{
	GENERATED_BODY()
	UPROPERTY() bool bAssign = true;
	UPROPERTY() bool bBuild = true;
	UPROPERTY() bool bRecruit = true;
	UPROPERTY() bool bTrade = true;
	UPROPERTY() bool bMissions = false;
	UPROPERTY() bool bDefend = true;
	/** Money the staff leave alone when they build something on their own. */
	UPROPERTY() int32 Savings = 300;
};

/** One office building: floor plan, inhabitants, stockpile and the AI that keeps it running. */
UCLASS()
class ATCOffice : public AActor, public ITCTarget
{
	GENERATED_BODY()
public:
	ATCOffice();
	virtual void BeginPlay() override;
	virtual void Tick(float Dt) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Server: fill a fresh office. InLayout: which random floor plan, 0 = the one every office had before. */
	void Setup(int32 InIndex, const FString& InName, ETCOfficeType InType, const FString& InSpec, int32 Population, int32 InLayout);
	static ATCOffice* Closest(const UObject* Ctx, const FVector& P, float MaxDist = 1e9f);
	/** Where a building stands on its site: on whole layers of the walking mesh (10 cm), or the headroom on the stairs is lost to rounding. */
	static FVector Footing(const FVector& Site) { return FVector(FMath::RoundToDouble(Site.X / 200) * 200, FMath::RoundToDouble(Site.Y / 200) * 200, FMath::CeilToDouble(Site.Z / 10 - .01) * 10 + 20); }

	// ---- ITCTarget: walls and windows
	virtual bool TCIsAlive() const override { return true; }
	virtual void TCDamage(const FTCHit& Hit) override;
	virtual FVector TCAimPoint() const override { return GetActorLocation(); }

	// ---- replicated state
	UPROPERTY(Replicated) int32 Index = 0;
	UPROPERTY(Replicated) FString OfficeName;
	UPROPERTY(Replicated) FString Specialty;
	UPROPERTY(ReplicatedUsing = OnRep_Plan) ETCOfficeType Type = ETCOfficeType::HQ;
	UPROPERTY(ReplicatedUsing = OnRep_Plan) TArray<FTCRoom> Rooms;
	/** Number the rooms and their furniture were rolled from, 0 = the fixed plan of older worlds. */
	UPROPERTY(ReplicatedUsing = OnRep_Plan) int32 Layout = 0;
	UPROPERTY(ReplicatedUsing = OnRep_Plan) TArray<uint32> Broken;
	UPROPERTY(Replicated) FTCStock Stock;
	UPROPERTY(Replicated) FTCOfficeStats Stats;
	UPROPERTY(Replicated) FTCAutopilot Auto;
	/** 0..100 friendship with the HQ. */
	UPROPERTY(Replicated) float Relation = 50.f;
	/** Contacted by radio or visited. */
	UPROPERTY(Replicated) bool bKnown = false;
	UPROPERTY(Replicated) bool bAlarm = false;
	/** Specimens held in containment tubes (phase per tube). */
	UPROPERTY(ReplicatedUsing = OnRep_Specimens) TArray<uint8> Specimens;
	/** How many of them (the last ones in the list) are in cells that stand around as objects: put up by somebody, or tubes that were carried off. */
	UPROPERTY(ReplicatedUsing = OnRep_Specimens) uint8 SpecOut = 0;
	/** Furniture that somebody took with the manipulation gun (FTCPiece::Key): it stands around as ATCBuildable now. */
	UPROPERTY(ReplicatedUsing = OnRep_Plan) TArray<uint32> Taken;
	bool IsHQ() const { return Index == 0; }

	// ---- building
	FTCLayout Plan;
	FVector ToWorld(const FVector& L) const { return GetActorLocation() + L; }
	FVector ToLocal(const FVector& W) const { return W - GetActorLocation(); }
	/** The furniture a look rests on: part of the plan (Key) or carried off before (Moved). Hit: what the look ran into, if anything. */
	uint32 PickPiece(const FVector& From, const FVector& Dir, const FHitResult* Hit, FString& Name, ATCBuildable*& Loose) const;
	/** Server: makes a piece of furniture a thing of its own, together with its chairs and with what people do there. */
	ATCBuildable* TakePiece(uint32 Key);
	/** Furniture that was carried off, on every machine. */
	TArray<TWeakObjectPtr<ATCBuildable>> Moved;
	/** The Soldier Lab, on every machine. */
	TWeakObjectPtr<ATCSoldierLab> LabActor;
	/** Room containing a world position (nullptr outside). */
	const FTCRoom* RoomAt(const FVector& World) const;
	int32 FloorAt(double WorldZ) const { return FMath::FloorToInt32((WorldZ - GetActorLocation().Z + 30.0) / TC::Storey); }
	bool IsInside(const FVector& World, float Pad = 0.f) const;
	/** In a safe bunker whose blast doors still hold: Trollge cannot tell that somebody is there. */
	bool IsSheltered(const FVector& World) const;
	/** Is this point on the roof or in the yard close enough to belong to this office? */
	bool Owns(const FVector& World) const;
	bool HasRoom(ETCRoom T) const { return Rooms.ContainsByPredicate([T](const FTCRoom& R) { return R.Type == T && R.Built >= 1.f; }); }
	int32 Cells(ETCRoom T) const;
	/** Somewhere in a corridor or the lobby of this floor, in the world. */
	FVector HallPoint(int32 Floor) const;
	/** How much of something this office needs to feel safe again; 0 = no shortage. Other offices send it (TCConvoy). */
	float Lack(ETCRes R) const;
	/** How much it could give away without feeling it. */
	float Spare(ETCRes R) const;
	/** "water, medicine": what an office is short of, empty when nothing. */
	FString Shortages() const;
	FTCStock RoomCost(const FTCRoom& R) const;
	FTCStock DigCost() const;
	bool AddRoom(FTCRoom R, bool bFree, FString& Reason);
	bool DigFloor(bool bFree, FString& Reason);
	bool RemoveRoom(int32 Id, FString& Reason);
	void MarkDirty() { bDirty = true; }
	bool IsReady() const { return bInterior; }

	// ---- places: rooms first, then work places offered by placed objects
	TArray<FTCSpotDef> Spots;
	int32 FindSpot(TFunctionRef<bool(const FTCSpotDef&)> Filter, const FVector& From, float Random = 400.f) const;
	bool Claim(int32 Spot, ATCNpc* Who);
	void Release(int32 Spot, ATCNpc* Who);
	uint32 PlanSerial = 0;
	/** Counts every rebuild of the building, on every machine. */
	uint32 BuildSerial = 0;
	/** Server: can somebody walk there from the front door? Out = the closest place where they can stand. */
	bool Reachable(const FVector& World, FVector& Out) const;

	// ---- people (server)
	UPROPERTY() TArray<FTCPerson> People;
	FTCPerson* Person(int32 Id) { return People.FindByPredicate([Id](const FTCPerson& P) { return P.Id == Id; }); }
	int32 AddPerson(ETCRole InRole, bool bSpawn = true, const FVector* At = nullptr);
	/** A body for somebody who has none right now. */
	ATCNpc* Embody(FTCPerson& P, const FVector& At);
	void OnPersonDied(int32 Id, const FVector& At, bool bInfected, const FString& Cause);
	/** Somebody was hurt here: the closest free guards and soldiers come running. */
	void Distress(const FVector& At);
	/** This place turned out to be unreachable, leave it alone for a while. */
	void SkipSpot(int32 Spot) { if (GetWorld()) SpotSkip.Add(Spot, GetWorld()->GetTimeSeconds() + 180.0); }
	/** A hostile Trollge is inside the building right now. */
	bool bIntruder = false;
	FVector Intruder = FVector::ZeroVector;
	void Assign(int32 Id, ETCRole InRole);
	ATCNpc* Actor(int32 Id) const;
	int32 CountRole(ETCRole R) const;
	TMap<int32, TWeakObjectPtr<ATCNpc>> Actors;
	/** Doors by edge. */
	TMap<uint32, TWeakObjectPtr<ATCDoor>> Doors;

	// ---- economy (server)
	bool Spend(const FTCStock& Cost, ETCMoney For = ETCMoney::Other);
	/** May the staff pay this without asking? They never touch the savings. */
	bool StaffCan(const FTCStock& Cost) const;
	/** The accounts for the morning report (headquarters, server). */
	void Book(ETCMoney K, float Amount) { if (IsHQ()) Ledger[int32(K)] += Amount; }
	float Ledger[int32(ETCMoney::Count)] = {};
	/** The managers are ordering something, not a Director. */
	bool bByStaff = false;
	void Gain(const FTCStock& S, float Mul = 1.f);
	/** Person-hours of work done since the last economy step, by role. */
	float Work[13];
	/** Fraction of an hour of construction work. */
	float BuildWork = 0.f;
	TArray<TWeakObjectPtr<ATCBuildable>> Objects;
	void RegisterObject(ATCBuildable* B);
	void UnregisterObject(ATCBuildable* B);
	float ObjectSum(uint8 Func) const;
	void SetAlarm(bool b);
	/** The next survivors come sooner. */
	void Hurry(float Hours) { ArriveTimer -= Hours; }
	/** One survivor every two hours finds the way alone, besides the groups that follow the signal. */
	void Drip(float Hours);
	float AlarmLeft = 0.f;
	/** Free place for a room of this size, nearest to the core. */
	/** bSure: only places where everybody still gets everywhere. */
	bool AutoPlace(ETCRoom T, int32 W, int32 H, FTCRoom& Out, bool bSure = true) const;
	/** Somebody caught a Trollge. Say: where it is kept, or why there is no place for it. */
	bool Capture(ETCPhase P, FString& Say);
	/** A cell that was put up somewhere is gone, and so is what was in it. */
	void LoseSpecimen(uint8 Phase);
	/** Repairs the worst damage, returns where the engineer should stand; false when nothing is broken. */
	bool FindRepair(FVector& At, uint32& Edge) const;
	void Repair(uint32 Edge, float Amount);

	// ---- elevator
	UPROPERTY(Replicated) int8 LiftGoal = 0;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Cab;
	void CallLift(int32 Floor);
	float LiftZ = 0.f;
	int32 TopStop() const { return Plan.Highest + 1; }
	bool InCab(const FVector& World) const;

	// ---- population simulation for offices without visitors
	bool bActive = false;
	float ActiveTimer = 0.f;

private:
	UFUNCTION() void OnRep_Plan() { bDirty = true; }
	UFUNCTION() void OnRep_Specimens() { bSpecDirty = true; }
	void Rebuild();
	void RebuildSpots();
	void UpdateLights(float Dt, const FVector& Cam);
	void UpdateLift(float Dt);
	void SyncDoors();
	void SyncLab();
	void Economy(float Hours);
	void RemoteLife(float Hours);
	void Autopilot(float Hours);
	void Construction(float Hours);
	void Activate(bool b);
	void SpawnActorFor(FTCPerson& P, const FVector* At = nullptr);
	void RefreshStats();
	/** A working cell somewhere that holds nothing yet. Dark: there is one without power. */
	ATCBuildable* FreeCell(int32& All, bool& bDark) const;

	struct FIsmKey
	{
		const UStaticMesh* Mesh;
		const UMaterialInterface* Mat;
		int8 Floor;
		uint8 Kind;
		bool operator==(const FIsmKey& O) const { return Mesh == O.Mesh && Mat == O.Mat && Floor == O.Floor && Kind == O.Kind; }
		friend uint32 GetTypeHash(const FIsmKey& K) { return HashCombine(HashCombine(GetTypeHash(K.Mesh), GetTypeHash(K.Mat)), uint32(K.Floor + 64) * 8 + K.Kind); }
	};
	struct FIsm
	{
		TWeakObjectPtr<UInstancedStaticMeshComponent> C;
		uint32 Hash = 0;
	};
	TMap<FIsmKey, FIsm> Isms;
	UPROPERTY() TArray<TObjectPtr<URectLightComponent>> Lights;
	TArray<int32> LightLamp;
	TArray<float> LightNow;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> LiftLeaves;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> SpecimenMeshes;
	TArray<float> LiftOpen;
	TMap<int32, double> SpotSkip;
	/** Checks place by place that people can really walk there, and moves the access point where furniture is in the way. */
	void TuneSpots();
	/** The staff put something up themselves: in the service yard behind the office, guns on the roof edge. */
	bool AutoObject(FName Id, bool bRoof);
	float ObjectWait = 6.f;
	int32 TuneAt = 0, TuneMoved = 0, TuneLost = 0;
	uint32 TuneSerial = 0;
	float TuneWait = 0.f;
	float IntruderWait = 0.f, DistressWait = 0.f;
	TArray<TWeakObjectPtr<ATCNpc>> SpotUser;
	TMap<uint32, float> EdgeHp;
	bool bDirty = true, bSpecDirty = true, bSpotsDirty = false;
	uint32 SpotHash = 0;
	TMap<int32, TWeakObjectPtr<UStaticMeshComponent>> Unused;
	bool bShell = false, bInterior = false;
	float RebuildWait = 0.f, LodTimer = 0.f, LightTimer = 0.f, HourAcc = 0.f, StatTimer = 0.f, LiftWait = 0.f, ArriveTimer = 14.f, DripTimer = 2.f, DripTold = -99.f, AutoTimer = 1.f, SayTimer = 0.f, DefenseAcc = 0.f;
	int32 NextPerson = 1;
	friend class UTCSaveGame;
};

/** A door leaf (or pair) that opens for people and has to be broken by everything else. */
UCLASS()
class ATCDoor : public AActor, public ITCTarget
{
	GENERATED_BODY()
public:
	ATCDoor();
	virtual void Tick(float Dt) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual bool TCIsAlive() const override { return !bBroken; }
	virtual void TCDamage(const FTCHit& Hit) override;
	virtual FVector TCAimPoint() const override { return GetActorLocation() + FVector(0, 0, 120); }
	void Init(uint8 InKind, ATCOffice* InOffice, uint32 InEdge);
	float MaxHp() const;

	UPROPERTY(ReplicatedUsing = OnRep_Kind) uint8 Kind = 0;
	UPROPERTY(Replicated) bool bOpen = false;
	UPROPERTY(ReplicatedUsing = OnRep_Broken) bool bBroken = false;
	/** 0..1 */
	UPROPERTY(Replicated) float Health = 1.f;
	UPROPERTY(Replicated) bool bLocked = false;
	uint32 Edge = 0;
	TWeakObjectPtr<ATCOffice> Office;

private:
	UFUNCTION() void OnRep_Kind() { bMesh = false; }
	UFUNCTION() void OnRep_Broken();
	void MakeMesh();
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Leaves;
	float Open = 0.f, Check = 0.f;
	bool bMesh = false;
};
