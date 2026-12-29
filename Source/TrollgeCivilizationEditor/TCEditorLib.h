#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "TCEditorLib.generated.h"

class UStaticMesh;
class USkeletalMesh;

/** Editor-only helpers the Python asset pipeline calls (they work headless, unlike the editor subsystems). */
UCLASS()
class UTCEditorLib : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()
public:
	/** Collision: box | kdop | complex | none | ucx | convex:N */
	/** Number of simple collision shapes of a mesh. */
	UFUNCTION(BlueprintCallable, Category = "TC")
	static int32 CountShapes(UStaticMesh* Mesh);

	/** Replaces the simple collision by oriented boxes (the FBX importer drops UCX hulls). */
	UFUNCTION(BlueprintCallable, Category = "TC")
	static bool SetBoxes(UStaticMesh* Mesh, const TArray<FVector>& Centers, const TArray<FVector>& Sizes, const TArray<FRotator>& Rotations);

	UFUNCTION(BlueprintCallable, Category = "TC")
	static bool FinishStaticMesh(UStaticMesh* Mesh, bool bNanite, const FString& Collision, bool bFoliage);

	/** Writes bone names, parents and component-space reference transforms as JSON. */
	UFUNCTION(BlueprintCallable, Category = "TC")
	static bool DumpSkeleton(USkeletalMesh* Mesh, const FString& File);

	/** Builds a skinned mesh from a .tcsk file (written by Blender) on the template's skeleton. */
	UFUNCTION(BlueprintCallable, Category = "TC")
	static USkeletalMesh* BuildSkeletalMesh(const FString& File, USkeletalMesh* Template, const FString& AssetPath, const FString& MaterialRoot);

	/** Builds an animation from a .tcan file: per frame component-space rotation offsets relative to the reference pose. */
	UFUNCTION(BlueprintCallable, Category = "TC")
	static class UAnimSequence* BuildAnimation(const FString& File, USkeletalMesh* Template, const FString& AssetPath);

	/** Component-space transforms of a pose, same JSON layout as DumpSkeleton. */
	UFUNCTION(BlueprintCallable, Category = "TC")
	static bool DumpPose(class UAnimSequence* Anim, float Time, USkeletalMesh* Mesh, const FString& File);

	/** Turns on Nanite skinning and flags the materials' usage for a skeletal mesh. */
	UFUNCTION(BlueprintCallable, Category = "TC")
	static bool FinishSkeletalMesh(USkeletalMesh* Mesh, bool bNanite);

	/** Creates the world landscape in the currently open level from raw 16-bit heights and 8-bit layer weights. */
	UFUNCTION(BlueprintCallable, Category = "TC")
	static bool BuildLandscape(class UMaterialInterface* Material, const FString& HeightFile, const TArray<FName>& LayerNames, const TArray<FString>& LayerFiles, const FString& HoleFile, int32 Resolution, float StepCm, float ZScale, bool bNanite);

	/** One navigation volume over the whole world (tiles are generated around invokers at runtime). */
	UFUNCTION(BlueprintCallable, Category = "TC")
	static bool AddNavVolume(FVector Center, FVector Extent);

	/** Replaces the grass varieties of a grass type asset. */
	UFUNCTION(BlueprintCallable, Category = "TC")
	static bool SetGrassVarieties(class ULandscapeGrassType* Type, const TArray<UStaticMesh*>& Meshes, const TArray<float>& Density, const TArray<float>& CullStart, const TArray<float>& CullEnd, float MinScale, float MaxScale);

	/** Adds a socket on a skeleton bone. */
	UFUNCTION(BlueprintCallable, Category = "TC")
	static bool AddSocket(USkeletalMesh* Mesh, FName SocketName, FName BoneName, FVector Location, FRotator Rotation);
};
