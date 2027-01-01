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
		/** Rocks, logs and stumps have their true shape: index into Shaped; trees are trunks. */
		int32 Shape = INDEX_NONE;
	};
	struct FShaped
	{
		FTransform X;
		int32 Kind = 0;
	};
	UInstancedStaticMeshComponent* Layer(const TCHAR* Mesh, bool bShadow, float WpoDist, float CullEnd);
	void Build();
	UPrimitiveComponent* Take(const FSolid& S);

	UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> Dressing;
	UPROPERTY() TArray<TObjectPtr<UCapsuleComponent>> Pool;
	TArray<FSolid> All;
	TArray<FShaped> Shaped;
	TMap<uint32, TArray<int32>> Solids;
	/** What is solid right now; everything keeps its own body for as long as somebody is near. */
	TMap<int32, TWeakObjectPtr<UPrimitiveComponent>> Active;
	UPROPERTY() TArray<TObjectPtr<UStaticMesh>> ShapeMesh;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> ShapePool;
	TArray<FVector> LastFocus;
	bool bWaiting = false;
	float Timer = 0.f;
};
