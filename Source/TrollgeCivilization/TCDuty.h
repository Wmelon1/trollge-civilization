#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "TCTypes.h"
#include "TCDuty.generated.h"

class ATCCharacter;
class ATCGameState;
class ATCNpc;
class ATCOffice;
struct FTCReport;
struct FTCStyle;
class UAudioComponent;
class UPointLightComponent;
class UStaticMeshComponent;
class UWidgetComponent;
struct FTCPerson;
struct FTCPiece;

/** Work a Director can do on a chair in front of the right thing. */
UENUM()
enum class ETCShift : uint8 { None, Desk, Lab, Radio };

/** What breaks in the office now and then. */
UENUM()
enum class ETCTrouble : uint8 { Fire, Pipe, Fuse, Count };

/** What the morning briefing was about. */
UENUM()
enum class ETCTheme : uint8 { None, Money, Research, Defense, Morale, Upkeep, Count };

/** Things a Director is remembered for: one trophy each. Saved, so only ever add at the end. */
UENUM()
enum class ETCDeed : uint8 { Raid, Mission, Reclaim, Tangled, Capture, Fix, Medic, Work, Listen, Radio, Count };

/** Something that takes a few seconds while the use key is held. */
UENUM()
enum class ETCHold : uint8 { None, Repair, Bandage };

/** What the office remembers about a Director, also while they are away. */
USTRUCT()
struct FTCDirector
{
	GENERATED_BODY()
	UPROPERTY() FString Name;
	/** Their own office (FTCRoom::Id), 0 = none. */
	UPROPERTY() int32 Room = 0;
	/** Has been there: nobody has to show the way any more. */
	UPROPERTY() bool bMoved = false;
	/** The name plate they chose (TCStyles). */
	UPROPERTY() uint8 Plate = 0;
	/** By ETCDeed. */
	UPROPERTY() uint16 Deeds[10] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
};

/** What is special about today in the office. */
USTRUCT()
struct FTCToday
{
	GENERATED_BODY()
	UPROPERTY() ETCTheme Theme = ETCTheme::None;
	/** World hour at which it wears off. */
	UPROPERTY() float Until = 0.f;
	/** 0..1, the more people came the better. */
	UPROPERTY() float Power = 0.f;
	/** The last day a briefing was held on. */
	UPROPERTY() int32 Day = 0;
	/** 0 nothing, 1 people are on their way to the briefing, 2 it is held. */
	UPROPERTY() uint8 Stage = 0;
	/** How many people of the staff are at the table, and how many were called. */
	UPROPERTY() uint8 Here = 0;
	UPROPERTY() uint8 Called = 0;
	/** 0..1 goodwill earned at the radio: better prices. Fades within a day. */
	UPROPERTY() float Haggle = 0.f;
	/** Percent of the staff who met a Director within the last day. */
	UPROPERTY() uint8 Met = 100;
};

namespace TCDuty
{
	const TCHAR* ThemeName(ETCTheme T);
	/** "+45 % income" at full attendance. */
	FString ThemeGain(ETCTheme T, float Power);
	const TCHAR* TroubleName(ETCTrouble T);
	const TCHAR* DeedName(ETCDeed D);
	const TCHAR* DeedMesh(ETCDeed D);
	/** Strength of the plan of the day, 0 when it is about something else or over. */
	float Focus(const UObject* Ctx, ETCTheme T);
	/** The work that can be done on this chair. */
	ETCShift WorkAt(const UObject* Ctx, const FVector& Seat);
	/** Is it the chair in this Director's own office? */
	bool OwnDesk(const ATCCharacter* C);
	/** The red cabinet with tools beside the elevator, in office space. */
	FTransform Cabinet(int32 Floor);
	/** Extinguisher (1) or wrench (2) under a look, 0 = neither. */
	int32 ToolAt(const ATCOffice* O, const FVector& From, const FVector& Dir, double Far);
	/** A free bed in an infirmary close to somebody, in the world. */
	bool FreeBed(const ATCCharacter* C, FVector& At);
	const FTCDirector* Find(const ATCGameState* GS, const FString& Name);
	/** Who sits at the morning briefing: two of each, in the order of the cards on the long table. */
	extern const ETCRole Team[5];
	/** The best two of every kind: whoever has the most sanity and energy left. Nobody = null. */
	void BestTeam(const TArray<FTCPerson>& All, const FTCPerson* Out[10], TFunctionRef<bool(const FTCPerson&)> May);
	/** Half the length of a meeting table, 0 = it is something else. */
	double TableHalf(const TCHAR* Mesh);
	/** The meeting table within reach of a point in the world, in the same room; the flat transform is its own space. */
	bool TableNear(const ATCOffice* O, const FVector& At, double Far, FTransform& Out, double& Half);
	/** Where the board with the plan of the day stands at this table (office space); it is always at the same end. */
	bool BoardAt(const ATCOffice* O, const FTransform& Table, double Half, FTransform& Out);
}

/** A fire, a burst pipe or a burnt fuse box. Engineers see to it in time, a Director with the right tool does it in seconds. */
UCLASS()
class ATCTroubleSpot : public AActor
{
	GENERATED_BODY()
public:
	ATCTroubleSpot();
	virtual void BeginPlay() override;
	virtual void Tick(float Dt) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UPROPERTY(ReplicatedUsing = OnRep_Kind) ETCTrouble Kind = ETCTrouble::Fire;
	/** Percent of the work that is left. */
	UPROPERTY(Replicated) uint8 Left = 100;
	UPROPERTY(ReplicatedUsing = OnRep_Over) bool bOver = false;
	/** What burns, in its own space. */
	FBox Body = FBox(FVector(-30, -45, 0), FVector(30, 45, 105));
	/** Where people stand who work on it (server, in the world). */
	FVector Stand = FVector::ZeroVector;
	float Age = 0.f;
	/** The point to look at. */
	FVector Heart() const;
	/** Server. */
	void Work(float Share, ATCCharacter* By);
	/** The tool for it: weapon id. */
	FName Tool() const;
	FString Where() const;

private:
	UFUNCTION() void OnRep_Kind();
	UFUNCTION() void OnRep_Over();
	void Picture(float Dt);
	float Need = 1.f, BurnWait = 0.f, FxWait = 0.f, Fade = 0.f, FxLeft = 0.f;
	bool bMade = false;
	TMap<TWeakObjectPtr<ATCCharacter>, float> Hands;
	UPROPERTY() TObjectPtr<USceneComponent> Root;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Mesh;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Puddle;
	UPROPERTY() TObjectPtr<UPointLightComponent> Glow;
	UPROPERTY() TObjectPtr<UAudioComponent> Noise;
};

/** Directors at work in their office: shifts, emergencies, the briefing, people with problems, their own rooms and trophies. */
UCLASS()
class UTCDuty : public UTickableWorldSubsystem
{
	GENERATED_BODY()
public:
	static UTCDuty* Get(const UObject* Ctx);
	virtual bool DoesSupportWorldType(const EWorldType::Type T) const override { return T == EWorldType::Game || T == EWorldType::PIE; }
	virtual void Tick(float Dt) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UTCDuty, STATGROUP_Tickables); }

	// ---- what Directors did (server)
	void Deed(const ATCCharacter* C, ETCDeed D, int32 N = 1);
	/** For every Director who is at the office right now. */
	void DeedForAll(ETCDeed D);

	// ---- shifts (server)
	/** One piece of work is done. Returns what to say about it. */
	FString Shift(ATCCharacter* C, ETCShift Kind, int32 Streak);

	// ---- emergencies (server)
	ATCTroubleSpot* StartTrouble(ETCTrouble K, bool bNear = false);
	static void Troubles(const UObject* Ctx, TArray<ATCTroubleSpot*>& Out);
	/** Something for this engineer to put right. */
	ATCTroubleSpot* JobFor(const ATCNpc* N) const;
	/** Foam from a Director's extinguisher. */
	void Spray(ATCCharacter* C, const FVector& From, const FVector& Dir);
	FString TakeTool(ATCCharacter* C, int32 Which);
	/** The fuse box is out: next to no power. */
	bool bDark = false;

	// ---- the wounded (server)
	/** May somebody who should be dead now lie there and wait for help instead? */
	bool MayFall(const ATCNpc* N) const;

	// ---- the morning briefing (server)
	FString CallBriefing(ATCCharacter* C, ETCTheme T);
	static bool BriefingOpen(const UObject* Ctx, FString& Why);
	/** Is there only because of the briefing. */
	bool AtBriefing(int32 Person) const { return Guests.Contains(Person); }

	// ---- people with problems (server)
	/** What somebody who came to a Director says. False: nothing special, talk as usual. */
	bool Answer(ATCNpc* N, ATCCharacter* Who, const FString& Said, FString& Reply, TArray<FString>& Options);
	/** Sends somebody with a problem. Kind -1 = any. */
	bool StartCase(ATCCharacter* To, int32 Kind = -1);

	// ---- meeting people (server)
	void Met(FTCPerson& P, float Hours, float Cheer);
	/** Time jumped: nobody has been neglected meanwhile. */
	void Skip(float Hours);

	// ---- rooms of their own (server)
	/** Finds a room for a Director who has none. */
	void Lodge(ATCCharacter* C);
	bool Claim(ATCCharacter* C, int32 Room);

	/** Saved with the world. */
	float NextTrouble = -1.f, NextCase = -1.f;
	/** An engineer got more out of the generators: share, hours left. */
	float Boost = 0.f, BoostFor = 0.f;
	/** The question about the cat has been answered; what became of her: 0 not asked, 1 she lives here, 2 she was put outside. */
	bool bCat = false;
	uint8 Cat = 0;
	/** The new colleague: 0 not here yet, 1 on the staff, 2 gone. The day he comes, and the day he came. */
	uint8 Troy = 0;
	int32 TroyDay = 0, TroySince = 0;
	bool bTroyBack = false;
	/** One day he is on the staff list. False: no room for him yet. */
	bool Hire();
	/** Adds what only this part of the office knows to the morning report. */
	void ReportExtras(FTCReport& R);
	/** A Director put on other clothes, or hangs up another plate. */
	void Styled(const ATCCharacter* C, const FTCStyle& S);

private:
	struct FCase
	{
		int32 Kind = 0, A = 0, B = 0;
		TWeakObjectPtr<ATCCharacter> To;
		float T = 0.f;
		bool bThere = false, bOpen = false;
	};
	TArray<FCase> Cases;
	/** Consequences that show later. */
	struct FLater { float T = 0.f; int32 What = 0, Who = 0; };
	TArray<FLater> Laters;
	void TickServer(float Dt);
	void TickTroubles(float Dt, const TArray<ATCCharacter*>& Here);
	void TickCases(float Dt, const TArray<ATCCharacter*>& Here);
	void TickBriefing(float Dt);
	void TickPeople(const TArray<ATCCharacter*>& Here);
	void TickLater(float Hours);
	FString Settle(FCase& Q, ATCNpc* N, ATCCharacter* Who, int32 Choice);
	void Close(int32 Index, bool bPolite);

	// ---- the briefing
	TWeakObjectPtr<ATCCharacter> Speaker;
	TArray<int32> Guests;
	ETCTheme Plan = ETCTheme::None;
	FVector Table = FVector::ZeroVector;
	float BriefT = 0.f;
	int32 Spoken = 0;

	float Second = 0.f, Slow = 0.f;
	/** Seconds without a living soul in the office. */
	float Empty = 0.f;
	int32 AwardDay = 0;
	void TickFate(const TArray<ATCCharacter*>& Here);
	TMap<TWeakObjectPtr<ATCCharacter>, float> LastPiece;
	/** There was no space for another office: not again before this second. */
	float NoRoom = 0.f;

	// ---- the picture: cabinets, nameplates, trophies, the board in the meeting room
	void Show();
	void Clear();
	UPROPERTY() TObjectPtr<AActor> Holder;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Things;
	UPROPERTY() TArray<TObjectPtr<UWidgetComponent>> Signs;
	uint32 Shown = 0;
	float ShowWait = 0.f;
	int32 ShowTime = 0;
public:
	/** Something to read under a look: a trophy, a name. */
	struct FInfo { FBox Box = FBox(ForceInit); FString Text; int32 Room = 0; };
	TArray<FInfo> Infos;
	const FInfo* InfoAt(const FVector& From, const FVector& Dir, double Far) const;
};
