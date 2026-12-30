#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TCTypes.h"
#include "TCTrollge.generated.h"

class UInstancedStaticMeshComponent;
class UAudioComponent;
class UTCTerrain;
class ATCGameState;
class APlayerController;

enum class ETCTrollState : uint8 { Wander, March, Chase, Attack, Breach, Leap, Reforming, Mutating, Stunned };

/** One Trollge. Plain data: thousands are updated per second, none is an actor. */
struct FTCTroll
{
	FVector3f P = FVector3f::ZeroVector;
	/** Where the renderer/clients are heading (net smoothing). */
	FVector3f NetP = FVector3f::ZeroVector;
	FVector3f Vel = FVector3f::ZeroVector;
	FVector2f Goal = FVector2f::ZeroVector;
	float Yaw = 0.f, NetYaw = 0.f;
	/** Transform drawn last frame, for motion vectors. */
	FVector3f PrevP = FVector3f(0, 0, -1e9f);
	float PrevYaw = 0.f;
	float Hp = 60.f, MaxHp = 60.f;
	float Timer = 0.f;
	float Cooldown = 0.f;
	float Think = 0.f;
	float Burn = 0.f, Freeze = 0.f, Flash = 0.f, Slow = 0.f;
	float Stuck = 0.f;
	float Seen = 0.f;
	/** Tangled ones fold themselves to fit under a ceiling (1 = standing tall). */
	float Squeeze = 1.f;
	/** Seconds left of being provoked: comes after the attacker from any distance. */
	float Rage = 0.f;
	TWeakObjectPtr<AActor> Target;
	TWeakObjectPtr<AActor> LastHitBy;
	uint32 Id = 0;
	int32 Group = INDEX_NONE;
	ETCPhase Phase = ETCPhase::Docile;
	ETCTrollState State = ETCTrollState::Wander;
	uint8 Seed = 0;
	bool bNear = false;
	bool bBurnt = false;
	/** Standing on floors/structures instead of the terrain. */
	bool bOffTerrain = false;
	/** Lifted or dragged by a rope. */
	bool bHang = false;
	float Tight = 0.f, Calm = 0.f;
	FVector3f HangWas = FVector3f::ZeroVector, Pull = FVector3f::UpVector;
	FQuat4f TiltQ = FQuat4f::Identity;
};

enum class ETCGroupKind : uint8 { Migration, Hunt, Raid };
enum class ETCGroupStage : uint8 { Gather, March, Assault };

struct FTCGroup
{
	int32 Id = 0;
	ETCGroupKind Kind = ETCGroupKind::Migration;
	ETCGroupStage Stage = ETCGroupStage::Gather;
	FVector2D Pos = FVector2D::ZeroVector;
	FVector2D Goal = FVector2D::ZeroVector;
	int32 Office = INDEX_NONE;
	int32 Count = 0;
	float Timer = 0.f;
	float Speed = 220.f;
	bool bAnnounced = false;
	/** Seconds without any prey in sight during an assault. */
	float Idle = 0.f, Check = 0.f;
};

struct FTCTrollHit
{
	int32 Index = INDEX_NONE;
	float Distance = 0.f;
	FVector Point = FVector::ZeroVector;
	bool bHead = false;
};

/** Damage modifiers. */
enum : uint32
{
	TCDmg_None = 0,
	TCDmg_Head = 1,
	TCDmg_Fire = 2,
	TCDmg_Cryo = 4,
	/** Victim stays dead whatever its phase. */
	TCDmg_Erase = 8,
	TCDmg_Blast = 16,
	TCDmg_Shock = 32
};

/** A lightweight summary of a herd for the map screen. */
USTRUCT()
struct FTCHerdBlip
{
	GENERATED_BODY()
	UPROPERTY() FVector2f Pos = FVector2f::ZeroVector;
	UPROPERTY() FVector2f Goal = FVector2f::ZeroVector;
	UPROPERTY() uint16 Count = 0;
	UPROPERTY() uint8 Kind = 0;
	UPROPERTY() bool bHostile = false;
};

/** Simulates, renders, replicates and answers queries about every Trollge in the world. */
UCLASS()
class ATCTrollgeManager : public AActor
{
	GENERATED_BODY()
public:
	ATCTrollgeManager();
	virtual void BeginPlay() override;
	virtual void Tick(float Dt) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	static ATCTrollgeManager* Get(const UObject* Ctx);

	// ---- queries (valid on server and clients)
	bool RayCast(const FVector& A, const FVector& B, float Fat, FTCTrollHit& Out, const TSet<int32>* Skip = nullptr) const;
	/** Nearest living Trollge. Hostile only by default. */
	int32 Nearest(const FVector& P, float Range, bool bHostileOnly = true, bool bSkipReforming = true) const;
	void InRadius(const FVector& P, float Radius, TArray<int32>& Out) const;
	int32 CountNear(const FVector& P, float Radius, bool bHostileOnly) const;
	const FTCTroll* At(int32 Index) const { return Trolls.IsValidIndex(Index) ? &Trolls[Index] : nullptr; }
	int32 IndexOf(uint32 Id) const { const int32* I = IdMap.Find(Id); return I ? *I : INDEX_NONE; }
	FVector AimPoint(int32 Index) const;
	static bool IsHostile(ETCPhase P) { return P == ETCPhase::Hostile || P == ETCPhase::Tangled; }
	static float BodyHeight(ETCPhase P) { return P == ETCPhase::Tangled ? 640.f : P == ETCPhase::Reformed ? 185.f : 212.f; }
	int32 Num() const { return Trolls.Num(); }

	// ---- server actions
	void Damage(int32 Index, float Amount, const FVector& From, AActor* Instigator, uint32 Flags = 0);
	int32 Explode(const FVector& C, float RadiusCm, float Amount, AActor* Instigator, uint32 Flags = TCDmg_Blast);
	/** A vehicle ploughs through; returns how many were hit. */
	/** The gathering places at the roads (tests). */
	FString HauntLine() const;
	/** What hostile ones can sense around a point (tests). */
	FString Sensed(const FVector& P, float Radius) const;
	int32 Ram(const FVector& C, const FVector& Fwd, float HalfL, float HalfW, const FVector& Velocity, AActor* Vehicle, bool bHostileOnly = false, int32* Giants = nullptr);
	int32 Spawn(const FVector& P, ETCPhase Phase, int32 Group = INDEX_NONE);
	void Remove(int32 Index);
	/** Removes it alive (containment). */
	bool Capture(int32 Index);
	void SeedPopulation(int32 Docile, int32 Hostile);
	void StartRaid(int32 Office, int32 Size, float Bearing = -1.f);
	void AlertArea(const FVector& P, float Radius, AActor* Cause);
	void AddSlowField(const FVector& P, float Radius, float Strength);
	/** A rope wants it moved: it is held back, dragged or lifted. */
	void RopePull(uint32 Id, const FVector& Delta, const FVector& Dir, float Dt);

	TArray<FTCTroll> Trolls;
	TArray<FTCGroup> Groups;
	float NextRaidHours = 30.f;

	/** What the map may show; filled server side according to research and radar. */
	UPROPERTY(Replicated) TArray<FTCHerdBlip> Blips;
	/** 64x64 presence grid, revealed areas only. */
	UPROPERTY(Replicated) TArray<uint8> Heat;

	UFUNCTION(NetMulticast, Unreliable) void MulticastFx(uint8 Kind, FVector_NetQuantize L, float Scale);
	/** Client side: unpack a state packet. */
	void ReceivePacket(const TArray<uint8>& Data);

	/** Simulation cost of the last frame in ms (shown by the stats overlay). */
	float LastMs = 0.f;

private:
	struct FTargetRef
	{
		TWeakObjectPtr<AActor> Actor;
		class ITCTarget* I = nullptr;
		FVector P = FVector::ZeroVector;
		float R = 40.f;
		float Threat = 1.f;
		bool bHuman = true;
		/** Behind the blast doors of a bunker. */
		bool bHidden = false;
		/** Vehicles are long: which way it points, and half its length and width. */
		FVector2D Fwd = FVector2D(1, 0), Half = FVector2D::ZeroVector;
		/** A supply transport on the road. Its speed: whoever leaps at one has to aim ahead of it. */
		bool bSupplies = false;
		FVector Vel = FVector::ZeroVector;
		/** How far away its closest side is, plus its radius. */
		double Dist(const FVector& From) const
		{
			const FVector2D D(From.X - P.X, From.Y - P.Y);
			if (Half.X <= 0.0) return D.Size();
			return FMath::Sqrt(FMath::Square(FMath::Max(0.0, FMath::Abs(FVector2D::DotProduct(D, Fwd)) - Half.X)) + FMath::Square(FMath::Max(0.0, FMath::Abs(FVector2D::CrossProduct(D, Fwd)) - Half.Y))) + R;
		}
	};
	struct FField { FVector P; float R; float S; float T; };
	struct FPath { TArray<FVector> Pts; int32 I = 0; float Age = 0.f; };

	/** Stretches of road where angry ones gather for a day or so: people drive past there. */
	struct FHaunt { FVector2f P = FVector2f::ZeroVector; float Until = 0.f; };
	TArray<FHaunt> Haunts;
	void TickHaunts(int32 Angry);
	void SlowTick(float Dt);
	void GatherTargets();
	void Rehash();
	void Update(int32 I, float Dt);
	void ThinkHostile(FTCTroll& T, int32 I);
	void ThinkDocile(FTCTroll& T);
	void Move(FTCTroll& T, int32 I, const FVector2D& Dir, float Speed, float Dt);
	bool TryLeap(FTCTroll& T, const FVector& At, float MaxRange, const FVector& Lead = FVector::ZeroVector);
	void Hang(FTCTroll& T, float Dt);
	float FloorOf(const FVector& P, ETCPhase Phase) const;
	/** Inside a building without prey: walk out through the entrance instead of scratching at the walls. */
	bool WayOut(FTCTroll& T);
	void Strike(FTCTroll& T, const FTargetRef* Target, AActor* Blocker, const FVector& At);
	void Die(int32 I, AActor* Killer, uint32 Flags);
	void TickGroups(float Dt);
	void PlanMigrations(float Dt);
	void PlanRaids(float Dt);
	void UpdateIntel();
	void Render(float Dt);
	void SendPackets(float Dt);
	void UpdateSounds(float Dt);
	void SetPhase(FTCTroll& T, ETCPhase P);
	float SpeedOf(const FTCTroll& T) const;
	int32 AddGroup(ETCGroupKind Kind, const FVector2D& Pos, const FVector2D& Goal);
	FTCGroup* Group(int32 Id) { return Groups.FindByPredicate([Id](const FTCGroup& G) { return G.Id == Id; }); }

	static constexpr int32 HashSize = 16384;
	static constexpr float HashCell = 1000.f;
	static int32 Cell(float V) { return FMath::FloorToInt32(V / HashCell); }
	static int32 HashOf(int32 X, int32 Y) { return ((X * 73856093) ^ (Y * 19349663)) & (HashSize - 1); }
	TArray<int32> Head;
	TArray<int32> Next;

	UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> Meshes;
	UPROPERTY() TArray<TObjectPtr<UAudioComponent>> Voices;
	TArray<FTargetRef> Targets;
	/** Places that are simulated in full (x, y, radius): around Directors, the HQ and every crew on the road. */
	TArray<FVector> Interest;
	TArray<FField> Fields;
	TMap<uint32, FPath> Paths;
	TMap<uint32, int32> IdMap;
	TArray<int32> DeadList;
	TMap<TWeakObjectPtr<APlayerController>, FVector2f> SendTimers;
	uint32 NextId = 1;
	int32 NextGroup = 1;
	uint32 Frame = 0;
	int32 PathBudget = 0;
	float GatherTimer = 0.f, SlowTimer = 0.f, IntelTimer = 0.f, VoiceTimer = 0.f, BirthAcc = 0.f, MigrateTimer = 20.f;
	const UTCTerrain* Terrain = nullptr;
	bool bAdaptNoted = false;
	friend class UTCSaveGame;
};
