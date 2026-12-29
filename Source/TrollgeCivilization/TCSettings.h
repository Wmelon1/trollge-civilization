#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"
#include "UObject/Object.h"
#include "TCSettings.generated.h"

/** Player preferences, stored in Saved/Config. */
UCLASS(Config = GameUserSettings)
class UTCSettings : public UObject
{
	GENERATED_BODY()
public:
	static UTCSettings& Get();
	void Store();
	void Apply(UWorld* W);

	UPROPERTY(Config) FString PlayerName;
	UPROPERTY(Config) float Sensitivity = 1.f;
	UPROPERTY(Config) float AimSensitivity = .75f;
	UPROPERTY(Config) bool bInvertY = false;
	UPROPERTY(Config) float Fov = 95.f;
	UPROPERTY(Config) float HeadBob = 1.f;
	UPROPERTY(Config) float Volume = .85f;
	UPROPERTY(Config) float MusicVolume = .6f;
	/** 0 low .. 4 cinematic */
	UPROPERTY(Config) int32 Quality = 3;
	/** Percent of the output resolution, 0 = automatic. */
	/** Percent of the screen resolution; below 40 = chosen to suit the monitor. */
	UPROPERTY(Config) float RenderScale = 39.f;
	float RenderScaleNow() const;
	UPROPERTY(Config) bool bVSync = false;
	UPROPERTY(Config) int32 FrameLimit = 0;
	/** 0 off, 1 on */
	UPROPERTY(Config) bool bFullscreen = true;
	UPROPERTY(Config) bool bFemale = false;
	UPROPERTY(Config) bool bHints = true;
	UPROPERTY(Config) TMap<FName, FString> Keys;

	/** Actions the player can rebind, with their default keys. */
	struct FAction { FName Id; const TCHAR* Name; FKey Key; const TCHAR* Group; };
	static const TArray<FAction>& Actions();
	FKey Key(FName Action) const;
	void Bind(FName Action, FKey K);
	FString KeyName(FName Action) const;
};
