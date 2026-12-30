#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "TCLab.h"
#include "TCSoldier.generated.h"

class ATCNpc;
class ATCTrollgeManager;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class UStaticMeshComponent;
struct FTCPerson;

/** What everybody gets to see of a power (ATCNpc::MulticastPower). */
enum class ETCPower : uint8 { Swing, Slam, Jump, Land, Blink, Breath, Laser, Bolt, Scream, Gravity, Tendril, Block, Break, Rise, Dodge, Thorn };

/** A soldier from the Soldier Lab: how he fights beyond shooting, and everything that shows on his body. Lives on every machine. */
UCLASS()
class UTCSoldier : public UActorComponent
{
	GENERATED_BODY()
public:
	UTCSoldier();
	/** bNew: in front of everybody's eyes, so things grow instead of being there. */
	void Setup(uint64 Mods, bool bNew);
	virtual void OnComponentDestroyed(bool bDestroyingHierarchy) override;
	FTCSum S;

	// ---- server
	/** Fights, leaps, flies. True when it moved the body itself this frame. */
	bool Act(float Dt, FTCPerson& P, bool bShooting);
	/** What is left of a wound (in percent of his health) after shields, skin and reflexes. */
	float Soak(float Wound, const FTCHit& Hit);
	/** Killed, but not for long. */
	bool Rise(FTCPerson& P);
	/** How well Trollge notice him: 1 like anybody else. */
	float Notice() const { return S.Has(ETCMod::Veil) ? .30f : S.Has(ETCMod::Pheromones) ? 1.7f : 1.f; }
	float Threat() const;

	// ---- pictures
	void Show(float Dt);
	void OnPower(uint8 Kind, const TArray<FVector_NetQuantize>& Pts);
	/** Dead: nothing glows any more. */
	void Fade();
	/** Height that fits where he is: giants stoop inside buildings. */
	float Tall = 1.f, Bulk = 0.f;
	/** Damage done and wounds taken so far (tests). */
	float Dealt = 0.f, Taken = 0.f;

private:
	ATCNpc* Npc() const;
	enum EWait { WSwing, WSlam, WJump, WBlink, WBreath, WLaser, WBolt, WScream, WGravity, WTendril, WFly, WCount };
	void Seek(float Dt, const FTCPerson& P);
	void Attack(FTCPerson& P, int32 I);
	bool Hurt(FTCPerson& P, int32 I, float Damage, uint32 Flags = 0);
	void Shove(int32 I, const FVector& Dir, double Cm);
	/** Living hostile ones whose body is within R and not behind a wall. Up: how far above C to look from. */
	TArray<int32> Foes(const FVector& C, float R, float Up = 0.f) const;
	void Aura(float Dt, FTCPerson& P);
	bool Jump(const FVector& To);
	void TickJump(float Dt, FTCPerson& P);
	bool Blink(const FVector& To);
	bool Fly(float Dt, FTCPerson& P, int32 I);
	bool Chase(float Dt, FTCPerson& P);
	void Down();
	bool OpenSky(const FVector& At, double Up) const;
	float Reach() const { return 170.f * S.Height + (S.Has(ETCMod::Blades) ? 120.f : 0.f); }
	/** Adrenaline and research. */
	float Power(const FTCPerson& P) const;
	AActor* Leader(const FTCPerson& P) const;
	void Tell(ETCPower K, std::initializer_list<FVector> Pts = {}) const;

	float Wait[WCount] = {};
	uint32 Foe = 0;
	bool bSee = false, bFly = false;
	float SeekWait = 0.f, AuraWait = 0.f, ShieldWait = 0.f, Shield = 60.f, BreathLeft = 0.f, BreathWait = 0.f, ThornDue = 0.f, BlastDue = 0.f, Stuck = 0.f;
	FVector ThornAt = FVector::ZeroVector;
	FVector JumpA = FVector::ZeroVector, JumpB = FVector::ZeroVector, FlyV = FVector::ZeroVector, LastAt = FVector::ZeroVector;
	float JumpT = -1.f, JumpLen = 1.f, JumpH = 200.f;
	TMap<uint32, double> Skip;

	// ---- what he wears
	struct FWorn { TWeakObjectPtr<UStaticMeshComponent> C; FName Bone; FTransform Rel; float Pop = 1.f; int32 Kind = 0; };
	TArray<FWorn> Worn;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Keep;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Ink;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Bubble;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> BubbleSkin;
	UPROPERTY() TObjectPtr<UPointLightComponent> Glow;
	void Wear();
	void ShowTendrils(float Dt);
	float Flap = 0.f, Spread = 0.f, FlameWait = 0.f, SparkWait = 0.f, StepLeft = 0.f, BubbleHit = 0.f, LaserLeft = 0.f, ScreamLeft = 0.f, TurnT = 0.f;
	FVector LaserAt = FVector::ZeroVector, Strike[4] = {}, WasAt = FVector::ZeroVector;
	float StrikeT[4] = {};
	bool bFaded = false;
};
