#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TCTypes.h"
#include "TCProjectile.generated.h"

class UStaticMeshComponent;

/** Rockets, grenades, plasma bolts, nets, tank shells. Simulated on the server, drawn everywhere. */
UCLASS()
class ATCProjectile : public AActor
{
	GENERATED_BODY()
public:
	ATCProjectile();
	virtual void Tick(float Dt) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	enum EKind : uint8 { Rocket, Grenade, Plasma, Net, Shell, Missile, Frag };
	static ATCProjectile* Launch(UWorld* W, EKind Kind, const FVector& From, const FVector& Velocity, float Damage, float SplashCm, AActor* By, uint32 Foe = 0);

	UPROPERTY(ReplicatedUsing = OnRep_Kind) uint8 Kind = 0;
	UPROPERTY(Replicated) FVector_NetQuantize10 Start = FVector::ZeroVector;
	UPROPERTY(Replicated) FVector_NetQuantize10 V0 = FVector::ZeroVector;
	float Damage = 100.f, Splash = 400.f, Fuse = 12.f;
	uint32 FoeId = 0;
	TWeakObjectPtr<AActor> By;

private:
	UFUNCTION() void OnRep_Kind();
	UFUNCTION(NetMulticast, Reliable) void MulticastBoom(FVector_NetQuantize At, FVector_NetQuantizeNormal N);
	void Boom(const FVector& At, const FVector& N);
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Mesh;
	FVector V = FVector::ZeroVector;
	float Age = 0.f, Trail = 0.f, Spin = 0.f;
	bool bStarted = false, bDone = false;
};
