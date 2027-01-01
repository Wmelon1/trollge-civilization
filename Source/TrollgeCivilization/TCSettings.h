#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"
#include "UObject/Object.h"
#include "TCSettings.generated.h"

/** How the picture is made right now, in one line for F3 and the tests. */
FString TCPictureLine();
/** Frames per second on the screen, averaged over half a second; with generated frames also how many were drawn. */
FString TCFpsLine();
/** Tests: number the drawn frames in that line, to tell them from generated ones. */
extern bool GTCNumberFrames;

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
	/** The server joined last, and what stands for its password (never the password itself). */
	UPROPERTY(Config) FString LastAddress;
	UPROPERTY(Config) FString LastKey;
	UPROPERTY(Config) float Sensitivity = 1.f;
	UPROPERTY(Config) float AimSensitivity = .75f;
	UPROPERTY(Config) bool bInvertY = false;
	UPROPERTY(Config) float Fov = 95.f;
	UPROPERTY(Config) float HeadBob = 1.f;
	/** 0 through the eyes, 1 from behind, 2 from the front; on foot and in vehicles. */
	UPROPERTY(Config) int32 View = 0;
	/** Third person distance, 1 = normal. */
	UPROPERTY(Config) float ViewDistance = 1.f;
	UPROPERTY(Config) float Volume = .85f;
	UPROPERTY(Config) float MusicVolume = .6f;
	/** 0 low .. 4 cinematic */
	UPROPERTY(Config) int32 Quality = 3;
	/** Percent of the screen resolution without DLSS; below 40 = chosen to suit the monitor. */
	UPROPERTY(Config) float RenderScale = 39.f;
	/** NVIDIA DLSS, see TCNv::EMode: 0 off, 1 auto, 2 quality, 3 balanced, 4 performance, 5 ultra performance, 6 DLAA. RTX cards only. */
	UPROPERTY(Config) int32 Dlss = 1;
	/** DLSS also cleans up the ray traced light. */
	UPROPERTY(Config) bool bRayRec = false;
	/** 0 off, 1 auto, 2..6 = frames shown for each one drawn. RTX 40 and newer. */
	UPROPERTY(Config) int32 FrameGen = 1;
	/** NVIDIA Reflex: 0 off, 1 on, 2 on + boost. Always on while frames are generated. */
	UPROPERTY(Config) int32 Reflex = 1;
	/** Size of the picture on the screen. */
	FIntPoint Screen() const;
	bool UsesDlss() const;
	/** Percent of the screen resolution that is really drawn. */
	float RenderScaleNow() const;
	/** The window may have changed its size: choose the resolution anew. */
	void Watch();
	UPROPERTY(Config) bool bVSync = false;
	UPROPERTY(Config) int32 FrameLimit = 0;
	/** 0 off, 1 on */
	UPROPERTY(Config) bool bFullscreen = true;
	UPROPERTY(Config) bool bFemale = false;
	UPROPERTY(Config) bool bHints = true;
	/** The player has found the flashlight, no need to mention it again. */
	UPROPERTY(Config) bool bLampFound = false;
	/** Small counter in the top right corner. */
	UPROPERTY(Config) bool bShowFps = false;

	// ---- performance: everything off = the full picture
	/** People nobody looks at are computed less often. */
	UPROPERTY(Config) bool bCalmCrowd = false;
	/** People far away disappear sooner, and only those close by cast a shadow. */
	UPROPERTY(Config) bool bFewBodies = false;
	/** Light that bounces is guessed from the picture instead of traced. */
	UPROPERTY(Config) bool bPlainLight = false;
	UPROPERTY(Config) bool bPlainShadows = false;
	/** No light shafts in the haze, no moving clouds. */
	UPROPERTY(Config) bool bClearAir = false;
	/** Shapes get coarser with distance and small things end sooner: 0 full, 1 less, 2 least. */
	UPROPERTY(Config) int32 Coarse = 0;
	/** 0 everything off, 1 balanced, 2 fastest. */
	void Preset(int32 K);
	int32 PresetNow() const;
	UPROPERTY(Config) TMap<FName, FString> Keys;

	/** Actions the player can rebind, with their default keys. */
	struct FAction { FName Id; const TCHAR* Name; FKey Key; const TCHAR* Group; };
	static const TArray<FAction>& Actions();
	FKey Key(FName Action) const;
	void Bind(FName Action, FKey K);
	FString KeyName(FName Action) const;
};
