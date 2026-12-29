#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TCScatter.generated.h"

class UInstancedStaticMeshComponent;
class UCapsuleComponent;
class UTCTerrain;

/** Deterministic world dressing: ~90k Nanite trees, bushes and rocks. Collision exists only around moving things. */
UCLASS()
class ATCScatter : public AActor
{
	GENERATED_BODY()
public:
	ATCScatter();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

private:
	struct FSolid
	{
		FVector3f P;
		float R;
	};
	UInstancedStaticMeshComponent* Layer(const TCHAR* Mesh, bool bShadow, float WpoDist, float CullEnd);
	void Build();

	UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> Dressing;
	UPROPERTY() TArray<TObjectPtr<UCapsuleComponent>> Pool;
	TMap<uint32, TArray<FSolid>> Solids;
	TArray<FVector> LastFocus;
	float Timer = 0.f;
};
