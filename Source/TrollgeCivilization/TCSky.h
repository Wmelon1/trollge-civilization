#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TCTypes.h"
#include "TCSky.generated.h"

class UDirectionalLightComponent;
class USkyLightComponent;
class USkyAtmosphereComponent;
class UVolumetricCloudComponent;
class UExponentialHeightFogComponent;
class UPostProcessComponent;
class UInstancedStaticMeshComponent;
class UMaterialParameterCollection;

/** Local-only sky, sun, moon, clouds, fog, weather and post process. Driven by the replicated clock in the game state. */
UCLASS()
class ATCSky : public AActor
{
	GENERATED_BODY()
public:
	ATCSky();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

	/** Hour 0..24. */
	float Hour = 10.f;
	float NightFactor = 0.f;
	/** 0..1 severity used by red alert lighting in the office. */
	float Alarm = 0.f;
	/** 0..1, set by the local office power state. */
	float Power = 1.f;
	/** Local player's sanity 0..1 (1 = calm); low values distort the picture. */
	float Sanity = 1.f;
	float Hurt = 0.f;
	/** Camera is inside or below ground: exposure and fog adapt. */
	bool bIndoors = false;
	void Flash(float Strength) { Lightning = FMath::Max(Lightning, Strength); }
	void ApplyQuality(int32 Level, bool bPlain = false, bool bClear = false);

private:
	void UpdateRain(float Dt, const FVector& Cam);

	UPROPERTY() TObjectPtr<UDirectionalLightComponent> Sun;
	UPROPERTY() TObjectPtr<UDirectionalLightComponent> Moon;
	UPROPERTY() TObjectPtr<USkyLightComponent> SkyLight;
	UPROPERTY() TObjectPtr<USkyAtmosphereComponent> Atmosphere;
	UPROPERTY() TObjectPtr<UVolumetricCloudComponent> Clouds;
	UPROPERTY() TObjectPtr<UExponentialHeightFogComponent> Fog;
	UPROPERTY() TObjectPtr<UPostProcessComponent> Post;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Rain;
	UPROPERTY(VisibleAnywhere) TObjectPtr<class UStaticMeshComponent> Dome;
	UPROPERTY() TObjectPtr<class UMaterialInstanceDynamic> DomeMat;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Stars;
	UPROPERTY() TObjectPtr<UMaterialParameterCollection> MPC;
	float Cloudiness = 0.35f;
	float FogAmount = 0.f;
	float RainAmount = 0.f;
	float InkAmount = 0.f;
	float Wetness = 0.f;
	float Lightning = 0.f;
	float NextBolt = 8.f;
	float IndoorBlend = 0.f;
	TArray<FVector> Drops;
	FRotator LastSun = FRotator(500, 0, 0), LastMoon = FRotator(500, 0, 0);
};
