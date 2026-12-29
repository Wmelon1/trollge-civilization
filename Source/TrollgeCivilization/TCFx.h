#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "TCFx.generated.h"

class UInstancedStaticMeshComponent;
class UPointLightComponent;
class UDecalComponent;
class USoundBase;
class USoundAttenuation;
class UAudioComponent;
class UMaterialInterface;

struct FTCParticle
{
	FVector P = FVector::ZeroVector;
	FVector V = FVector::ZeroVector;
	/** Streaks and beams: fixed axis; zero = follow velocity. */
	FVector Axis = FVector::ZeroVector;
	float Life = 1.f, Max = 1.f;
	float S0 = 20.f, S1 = 20.f;
	float Len = 0.f;
	FLinearColor C = FLinearColor::White;
	float Alpha = 1.f;
	float Drag = 0.f;
	float Grav = 0.f;
	float Seed = 0.f;
	/** 0 glow, 1 streak, 2 puff, 3 ring, 4 star */
	uint8 Shape = 0;
	bool bAdd = true;
	/** Flat on the ground (shock rings) instead of facing the camera. */
	bool bFlat = false;
};

enum class ETCImpact : uint8 { Dirt, Metal, Concrete, Wood, Ink, Flesh };

/** Client-side effects: one instanced draw for all glowing sprites, one for all smoke, pooled lights, decals and sounds. */
UCLASS()
class UTCFx : public UTickableWorldSubsystem
{
	GENERATED_BODY()
public:
	static UTCFx* Get(const UObject* Ctx);
	virtual bool DoesSupportWorldType(const EWorldType::Type T) const override { return T == EWorldType::Game || T == EWorldType::PIE; }
	virtual void Tick(float Dt) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UTCFx, STATGROUP_Tickables); }

	void Add(const FTCParticle& P);
	void Light(const FVector& L, const FLinearColor& C, float Intensity, float Radius, float Life);
	void Muzzle(const FVector& L, const FVector& Dir, float Scale, const FLinearColor& C);
	void Tracer(const FVector& A, const FVector& B, const FLinearColor& C, float Width = 2.f, float Life = 0.06f);
	void Beam(const FVector& A, const FVector& B, const FLinearColor& C, float Width, float Life);
	void Arc(const FVector& A, const FVector& B, const FLinearColor& C, float Width = 4.f);
	void Impact(const FVector& L, const FVector& N, ETCImpact Type, float Scale = 1.f);
	void Explosion(const FVector& L, float RadiusCm);
	void Ink(const FVector& L, const FVector& Dir, float Scale = 1.f);
	void InkBurst(const FVector& L, float Scale);
	void Flame(const FVector& L, const FVector& V);
	void Frost(const FVector& L, const FVector& V);
	void Smoke(const FVector& L, float Size, float Life, const FLinearColor& C, float Alpha = .35f);
	void Ring(const FVector& L, float Radius, float Life, const FLinearColor& C);
	void Dust(const FVector& L, float Scale);
	void Nuke(const FVector& L, float RadiusCm);
	void Decal(const FVector& L, const FVector& N, float Size, bool bInk);

	/** Sounds are /Game/Audio/S_<Name>. Radius in cm. */
	void Play2D(FName Name, float Vol = 1.f, float Pitch = 1.f, float Delay = 0.f);
	void PlayAt(FName Name, const FVector& L, float Vol = 1.f, float Pitch = 1.f, float Radius = 6000.f);
	UAudioComponent* Loop(FName Name, class USceneComponent* Attach, float Vol = 1.f, float Radius = 5000.f);
	USoundBase* Sound(FName Name);
	USoundAttenuation* Attenuation(float Radius);

	float MasterVolume = 1.f;
	int32 ParticleCount() const { return Parts.Num(); }

private:
	void Ensure();
	UPROPERTY() TObjectPtr<AActor> Holder;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Add_;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Smoke_;
	UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> Lights;
	UPROPERTY() TArray<TObjectPtr<UDecalComponent>> Decals;
	UPROPERTY() TObjectPtr<UMaterialInterface> InkDecal;
	UPROPERTY() TObjectPtr<UMaterialInterface> HoleDecal;
	UPROPERTY() TMap<FName, TObjectPtr<USoundBase>> Sounds;
	UPROPERTY() TMap<int32, TObjectPtr<USoundAttenuation>> Attens;
	struct FLightState { float Life = 0, Max = 1, I = 0; };
	TArray<FLightState> LightStates;
	int32 NextDecal = 0;
	TArray<FTCParticle> Parts;
	TMap<FName, float> LastPlayed;
	struct FDelayed { FName N; float V, P, T; };
	TArray<FDelayed> Delayed;
};
