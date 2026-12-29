#pragma once

#include "CoreMinimal.h"

class UTCSettings;

/**
 * NVIDIA's share of the picture: DLSS, Ray Reconstruction, frame generation and Reflex.
 * Their plugins are optional (Plugins/Install-NVIDIA.ps1). Without them, or on another card, everything here answers "no"
 * and the game keeps drawing with Unreal's own upscaler.
 */
namespace TCNv
{
	enum class ECan : uint8 { Yes, NoPlugin, Card, Driver, Windows, Scheduling, Other };
	ECan Dlss();
	ECan RayRec();
	ECan FrameGen();
	ECan Reflex();
	/** One line for the settings page; empty when it works. */
	FString Why(ECan C, const TCHAR* Card);

	/** DLSS modes as the settings count them. */
	enum EMode : int32 { Off, Auto, Quality, Balanced, Performance, Ultra, Dlaa, ModeCount };
	const TCHAR* ModeName(int32 Mode);
	/** What "auto" means for a picture of this size. */
	int32 AutoMode(const FIntPoint& Screen);
	/** Percent of the screen resolution to draw in this mode; 0 = no DLSS. */
	float Scale(int32 Mode, const FIntPoint& Screen);

	/** Frames shown for each one drawn: 1 = none generated, 2 on RTX 40, up to 6 on RTX 50. */
	int32 MaxFactor();
	/** Frame generation can live with V-Sync. */
	bool VSyncOk();

	/** Ray Reconstruction lends some of the engine's switches; give them back before the quality level is set anew. */
	void Release();
	void Apply(const UTCSettings& S, bool bDlss);
	/** Every frame: no generated frames in the main menu and the pause menu, and no late controls after a hiccup. */
	void Tick(bool bMenu);

	struct FNow
	{
		bool bDlss = false, bRayRec = false, bReflex = false;
		/** Frames shown for each one drawn, averaged. */
		float Factor = 1.f;
		/** From reading the input to the finished picture, 0 = unknown. */
		float LatencyMs = 0.f;
	};
	FNow Now();
	/** Tests: leave a pile of waiting frames alone. */
	extern bool bLeavePile;
}
