#include "TCSky.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/StaticMeshComponent.h"
#include "TCGameState.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialParameterCollection.h"
#include "TCFx.h"

ATCSky::ATCSky()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	Sun = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Sun"));
	Sun->SetupAttachment(RootComponent);
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->SetIntensity(10.f);
	Sun->bAtmosphereSunLight = true;
	Sun->AtmosphereSunLightIndex = 0;
	Sun->LightSourceAngle = 0.6f;
	Sun->bCastCloudShadows = true;
	Sun->CloudShadowStrength = 0.65f;
	Sun->CloudShadowExtent = 60.f;
	Sun->DynamicShadowDistanceMovableLight = 40000.f;
	Sun->VolumetricScatteringIntensity = 1.4f;

	Moon = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Moon"));
	Moon->SetupAttachment(RootComponent);
	Moon->SetMobility(EComponentMobility::Movable);
	Moon->SetIntensity(0.f);
	Moon->bAtmosphereSunLight = true;
	Moon->AtmosphereSunLightIndex = 1;
	Moon->SetLightColor(FLinearColor(0.55f, 0.70f, 1.0f));
	Moon->SetCastShadows(false);
	Moon->ForwardShadingPriority = 1;

	Atmosphere = CreateDefaultSubobject<USkyAtmosphereComponent>(TEXT("Atmosphere"));
	Atmosphere->SetupAttachment(RootComponent);

	SkyLight = CreateDefaultSubobject<USkyLightComponent>(TEXT("SkyLight"));
	SkyLight->SetupAttachment(RootComponent);
	SkyLight->SetMobility(EComponentMobility::Movable);
	SkyLight->bRealTimeCapture = true;
	SkyLight->SetIntensity(1.15f);

	Clouds = CreateDefaultSubobject<UVolumetricCloudComponent>(TEXT("Clouds"));
	Clouds->SetupAttachment(RootComponent);

	Fog = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("Fog"));
	Fog->SetupAttachment(RootComponent);
	Fog->SetFogDensity(0.010f);
	Fog->SetFogHeightFalloff(0.06f);
	Fog->SetVolumetricFog(true);

	Post = CreateDefaultSubobject<UPostProcessComponent>(TEXT("Post"));
	Post->SetupAttachment(RootComponent);
	Post->bUnbound = true;

	Rain = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Rain"));
	Rain->SetupAttachment(RootComponent);
	Rain->SetUsingAbsoluteLocation(true);
	Rain->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Rain->SetCastShadow(false);
	Rain->NumCustomDataFloats = 6;
	Rain->bNeverDistanceCull = true;

	// stars, Milky Way and moon behind the physical atmosphere
	Dome = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Dome"));
	Dome->SetupAttachment(RootComponent);
	Dome->SetWorldScale3D(FVector(400000.f));
	Dome->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Dome->SetCastShadow(false);
	Dome->bAffectDistanceFieldLighting = false;
	Dome->bAffectDynamicIndirectLighting = false;
	Dome->bVisibleInRayTracing = false;
	Dome->SetCanEverAffectNavigation(false);
	Dome->bNeverDistanceCull = true;
}

void ATCSky::BeginPlay()
{
	Super::BeginPlay();
	MPC = LoadObject<UMaterialParameterCollection>(nullptr, TEXT("/Game/Materials/MPC_World.MPC_World"));
	if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/MI_Clouds.MI_Clouds")))
	{
		Clouds->SetMaterial(M);
	}
	if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_SkyDome.M_SkyDome")))
	{
		DomeMat = UMaterialInstanceDynamic::Create(M, this);
		Dome->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Meshes/Basic/SM_Sphere.SM_Sphere")));
		Dome->SetMaterial(0, DomeMat);
	}
	Rain->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Meshes/Basic/SM_Plane.SM_Plane")));
	Rain->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_FXSmoke.M_FXSmoke")));

	FPostProcessSettings& S = Post->Settings;
	S.bOverride_DynamicGlobalIlluminationMethod = true;
	S.DynamicGlobalIlluminationMethod = EDynamicGlobalIlluminationMethod::Lumen;
	S.bOverride_ReflectionMethod = true;
	S.ReflectionMethod = EReflectionMethod::Lumen;
	S.bOverride_AutoExposureMethod = true;
	S.AutoExposureMethod = AEM_Histogram;
	S.bOverride_AutoExposureMinBrightness = S.bOverride_AutoExposureMaxBrightness = true;
	S.bOverride_AutoExposureSpeedUp = S.bOverride_AutoExposureSpeedDown = true;
	S.AutoExposureSpeedUp = 3.5f;
	S.AutoExposureSpeedDown = 1.6f;
	S.bOverride_AutoExposureBias = true;
	S.bOverride_BloomIntensity = true;
	S.BloomIntensity = 0.55f;
	S.bOverride_VignetteIntensity = true;
	S.bOverride_SceneFringeIntensity = true;
	S.bOverride_FilmGrainIntensity = true;
	S.bOverride_MotionBlurAmount = true;
	S.MotionBlurAmount = 0.18f;
	S.bOverride_ColorSaturation = S.bOverride_ColorContrast = S.bOverride_ColorGammaShadows = S.bOverride_ColorGainHighlights = true;
	S.ColorGammaShadows = FVector4(0.985, 0.995, 1.02, 1.0);
	S.ColorGainHighlights = FVector4(1.02, 1.0, 0.975, 1.0);
	S.bOverride_LumenSceneLightingQuality = true;
	S.LumenSceneLightingQuality = 1.f;
	S.bOverride_LumenFinalGatherQuality = true;
	S.LumenFinalGatherQuality = 1.f;
	Tick(0.f);
}

void ATCSky::ApplyQuality(int32 Level, bool bPlain, bool bClear)
{
	Clouds->SetVisibility(Level >= 1 && !bClear);
	Fog->SetVolumetricFog(Level >= 1 && !bClear);
	Post->Settings.LumenFinalGatherQuality = Level >= 3 ? 1.5f : 1.f;
	if (Level == 0 || bPlain)
	{
		Post->Settings.DynamicGlobalIlluminationMethod = EDynamicGlobalIlluminationMethod::ScreenSpace;
		Post->Settings.ReflectionMethod = EReflectionMethod::ScreenSpace;
	}
	else
	{
		Post->Settings.DynamicGlobalIlluminationMethod = EDynamicGlobalIlluminationMethod::Lumen;
		Post->Settings.ReflectionMethod = EReflectionMethod::Lumen;
	}
}

void ATCSky::Tick(float Dt)
{
	Super::Tick(Dt);
	const ATCGameState* GS = GetWorld()->GetGameState<ATCGameState>();
	ETCWeather W = ETCWeather::Clear;
	if (GS)
	{
		Hour = GS->HourOfDay();
		W = GS->Weather;
	}

	// ---- weather targets
	float TCloud = 0.30f, TFog = 0.f, TRain = 0.f, TInk = 0.f;
	switch (W)
	{
	case ETCWeather::Cloudy: TCloud = 0.62f; TFog = 0.10f; break;
	case ETCWeather::Fog: TCloud = 0.70f; TFog = 1.f; break;
	case ETCWeather::Rain: TCloud = 0.85f; TFog = 0.35f; TRain = 0.65f; break;
	case ETCWeather::Storm: TCloud = 1.f; TFog = 0.45f; TRain = 1.f; break;
	case ETCWeather::InkRain: TCloud = 1.f; TFog = 0.6f; TRain = 0.8f; TInk = 1.f; break;
	default: break;
	}
	const float K = Dt > 0 ? FMath::Clamp(Dt * 0.12f, 0.f, 1.f) : 1.f;
	Cloudiness = FMath::Lerp(Cloudiness, TCloud, K);
	FogAmount = FMath::Lerp(FogAmount, TFog, K);
	RainAmount = FMath::Lerp(RainAmount, TRain, K);
	InkAmount = FMath::Lerp(InkAmount, TInk, K);
	Wetness = FMath::Clamp(Wetness + (RainAmount > 0.15f ? 0.02f : -0.008f) * Dt, 0.f, 1.f);

	// ---- sun and moon
	const float DayT = (Hour - 5.6f) / 14.8f;
	const float SunElev = FMath::Sin(FMath::Clamp(DayT, -0.12f, 1.12f) * PI) * 58.f;
	const float SunAz = FMath::Lerp(165.f, 375.f, DayT);                  // rises in the east (+X), stands in the south (+Y) at noon
	// the sun moves in tiny steps so cached shadow pages stay valid in between
	const FRotator SunR = FRotator(-SunElev, SunAz, 0.f).GetNormalized();
	if (!SunR.Equals(LastSun, .14f)) { LastSun = SunR; Sun->SetWorldRotation(SunR); }
	const float SunUp = FMath::SmoothStep(-1.5f, 9.f, SunElev);
	const float Overcast = FMath::Lerp(1.f, 0.22f, FMath::SmoothStep(0.55f, 1.f, Cloudiness)) * FMath::Lerp(1.f, 0.55f, InkAmount);
	Sun->SetIntensity(42.f * SunUp * Overcast);                            // clearly stronger than any lamp indoors
	Sun->SetVisibility(SunElev > -4.f);
	NightFactor = 1.f - FMath::SmoothStep(-3.f, 7.f, SunElev);

	const float NightT = FMath::Fmod(Hour + 24.f - 19.6f, 24.f) / 10.4f;
	const float MoonElev = FMath::Sin(FMath::Clamp(NightT, 0.f, 1.f) * PI) * 46.f + 4.f;
	const FRotator MoonR = FRotator(-MoonElev, FMath::Lerp(178.f, 340.f, NightT), 0.f).GetNormalized();
	if (!MoonR.Equals(LastMoon, .2f)) { LastMoon = MoonR; Moon->SetWorldRotation(MoonR); }
	if (DomeMat)
	{
		// the lit side of the moon wanders over a month
		const ATCGameState* DayState = ATCGameState::Get(this);
		const float Ph = (DayState ? DayState->Day() + Hour / 24.f : 0.f) * 2.f * PI / 28.f + 2.2f;
		const FVector Md = -MoonR.Vector();
		const FVector Rt = FVector::CrossProduct(FVector::UpVector, Md).GetSafeNormal(), Up = FVector::CrossProduct(Md, Rt);
		const FVector Ms = -Md * FMath::Max(.18, -FMath::Cos(Ph) * .5 + .5) + Rt * FMath::Sin(Ph) + Up * .25;
		DomeMat->SetScalarParameterValue(TEXT("Night"), FMath::Square(NightFactor));
		DomeMat->SetVectorParameterValue(TEXT("MoonDir"), FLinearColor(Md));
		DomeMat->SetVectorParameterValue(TEXT("MoonSun"), FLinearColor(Ms));
	}
	Moon->SetIntensity(0.85f * NightFactor * FMath::Lerp(1.f, 0.35f, Cloudiness));
	const bool bMoonShadow = NightFactor > 0.7f;
	if (Moon->CastShadows != bMoonShadow)
	{
		Moon->SetCastShadows(bMoonShadow);
		Sun->SetCastShadows(!bMoonShadow);
	}

	// ---- lightning
	Lightning = FMath::FInterpTo(Lightning, 0.f, Dt, 5.f);
	if (W == ETCWeather::Storm)
	{
		NextBolt -= Dt;
		if (NextBolt <= 0.f)
		{
			NextBolt = FMath::FRandRange(6.f, 22.f);
			Lightning = 1.f;
			if (UTCFx* Fx = UTCFx::Get(this))
			{
				Fx->Play2D(TEXT("Thunder"), 0.8f, FMath::FRandRange(0.8f, 1.1f), FMath::FRandRange(0.3f, 2.2f));
			}
		}
	}
	SkyLight->SetIntensity(FMath::Lerp(1.15f, 1.6f, NightFactor) * FMath::Lerp(1.f, 0.8f, Cloudiness) + Lightning * 7.f);

	// ---- fog
	const float Dawn = FMath::Exp(-FMath::Square((Hour - 6.4f) / 1.1f)) + 0.6f * FMath::Exp(-FMath::Square((Hour - 20.f) / 1.0f));
	Fog->SetFogDensity(0.0065f + 0.012f * Dawn + 0.075f * FogAmount + 0.004f * NightFactor);
	Fog->SetFogHeightFalloff(FMath::Lerp(0.055f, 0.018f, FogAmount));
	Fog->SetVolumetricFogExtinctionScale(1.f + 1.2f * FogAmount);
	Fog->SetVolumetricFogAlbedo(FMath::Lerp(FLinearColor(0.92f, 0.94f, 1.f), FLinearColor(0.25f, 0.25f, 0.27f), InkAmount).ToFColor(true));

	Clouds->SetLayerBottomAltitude(FMath::Lerp(4.2f, 2.0f, Cloudiness));
	Clouds->SetLayerHeight(FMath::Lerp(5.5f, 9.f, Cloudiness));

	// ---- camera state
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const FVector Cam = PC && PC->PlayerCameraManager ? PC->PlayerCameraManager->GetCameraLocation() : FVector::ZeroVector;
	IndoorBlend = FMath::FInterpTo(IndoorBlend, bIndoors ? 1.f : 0.f, Dt, 2.5f);
	UpdateRain(Dt, Cam);

	// ---- post
	FPostProcessSettings& S = Post->Settings;
	S.AutoExposureMinBrightness = FMath::Lerp(FMath::Lerp(0.0f, -2.1f, NightFactor), -0.6f, IndoorBlend);
	S.AutoExposureMaxBrightness = 7.5f;
	S.AutoExposureBias = FMath::Lerp(0.25f, -0.55f, NightFactor * (1.f - IndoorBlend)) - 0.55f * IndoorBlend;
	const float Mad = FMath::Clamp(1.f - Sanity / 0.45f, 0.f, 1.f);
	const float T = GetWorld()->GetTimeSeconds();
	S.VignetteIntensity = 0.38f + 0.3f * Mad + 0.6f * Hurt;
	S.SceneFringeIntensity = 0.15f + Mad * (1.1f + 0.8f * FMath::Sin(T * 1.7f)) + Hurt * 2.f + InkAmount * 0.8f;
	S.FilmGrainIntensity = 0.10f + 0.55f * Mad + 0.12f * NightFactor;
	const float Sat = FMath::Lerp(0.94f, 0.35f, Mad) * FMath::Lerp(1.f, 0.78f, FMath::Max(Cloudiness - 0.5f, 0.f)) * FMath::Lerp(1.f, 0.55f, InkAmount);
	S.ColorSaturation = FVector4(Sat + 0.3f * Hurt, Sat, Sat, 1.0);
	S.ColorContrast = FVector4(1.04, 1.04, 1.04, 1.0) * (1.f + 0.12f * Mad);
	Hurt = FMath::FInterpTo(Hurt, 0.f, Dt, 1.6f);

	if (MPC)
	{
		UKismetMaterialLibrary::SetScalarParameterValue(this, MPC, TEXT("Night"), NightFactor);
		UKismetMaterialLibrary::SetScalarParameterValue(this, MPC, TEXT("Wet"), Wetness);
		UKismetMaterialLibrary::SetScalarParameterValue(this, MPC, TEXT("Wind"), 0.8f + 0.7f * Cloudiness + 1.6f * RainAmount);
		UKismetMaterialLibrary::SetScalarParameterValue(this, MPC, TEXT("Power"), Power);
		UKismetMaterialLibrary::SetScalarParameterValue(this, MPC, TEXT("Alarm"), Alarm);
	}
}

void ATCSky::UpdateRain(float Dt, const FVector& Cam)
{
	const int32 Want = bIndoors ? 0 : FMath::RoundToInt(RainAmount * 850.f);
	if (Want == 0 && Drops.Num() == 0)
	{
		return;
	}
	const float R = 1700.f;
	while (Drops.Num() < Want)
	{
		Drops.Add(Cam + FVector(FMath::FRandRange(-R, R), FMath::FRandRange(-R, R), FMath::FRandRange(-600.f, 1500.f)));
	}
	if (Drops.Num() > Want)
	{
		Drops.SetNum(Want);
	}
	if (Rain->GetInstanceCount() != Drops.Num())
	{
		Rain->ClearInstances();
		TArray<FTransform> X;
		X.Init(FTransform::Identity, Drops.Num());
		if (X.Num())
		{
			Rain->AddInstances(X, false, true);
		}
		const FLinearColor C = FMath::Lerp(FLinearColor(0.55f, 0.62f, 0.70f), FLinearColor(0.01f, 0.01f, 0.012f), InkAmount);
		for (int32 i = 0; i < X.Num(); ++i)
		{
			const float D[6] = {C.R, C.G, C.B, FMath::Lerp(0.16f, 0.75f, InkAmount), FMath::FRand(), 1.f};
			Rain->SetCustomData(i, MakeArrayView(D, 6), false);
		}
	}
	const FVector V(260.f, 120.f, -2300.f);
	const FQuat Q = FRotationMatrix::MakeFromX(V.GetSafeNormal()).ToQuat();
	TArray<FTransform> X;
	X.Reserve(Drops.Num());
	for (FVector& P : Drops)
	{
		P += V * Dt;
		if (P.Z < Cam.Z - 600.f || FMath::Abs(P.X - Cam.X) > R || FMath::Abs(P.Y - Cam.Y) > R)
		{
			P = Cam + FVector(FMath::FRandRange(-R, R), FMath::FRandRange(-R, R), FMath::FRandRange(900.f, 1500.f));
		}
		const FVector ToCam = (Cam - P).GetSafeNormal();
		const FVector Fwd = V.GetSafeNormal();
		const FVector Side = FVector::CrossProduct(Fwd, ToCam).GetSafeNormal();
		X.Add(FTransform(FRotationMatrix::MakeFromXY(Fwd, Side).ToQuat(), P, FVector(1.1, 0.012, 1.0)));
	}
	if (X.Num())
	{
		Rain->BatchUpdateInstancesTransforms(0, X, true, true, true);
	}
}
