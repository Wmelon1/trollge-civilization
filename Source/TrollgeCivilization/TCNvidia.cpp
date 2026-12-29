#include "TCNvidia.h"
#include "TCSettings.h"
#include "DynamicRHI.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformProcess.h"
#include "Misc/App.h"
#include "Misc/CoreDelegates.h"

#if TC_NVIDIA
#include "DLSSLibrary.h"
#include "StreamlineLibraryDLSSG.h"
#include "StreamlineLibraryReflex.h"
#endif

namespace TCNv
{
bool bLeavePile = false;

const TCHAR* ModeName(int32 Mode)
{
	static const TCHAR* N[ModeCount] = {TEXT("Off"), TEXT("Auto"), TEXT("Quality"), TEXT("Balanced"), TEXT("Performance"), TEXT("Ultra Performance"), TEXT("DLAA")};
	return N[FMath::Clamp(Mode, 0, ModeCount - 1)];
}

FString Why(ECan C, const TCHAR* Card)
{
	switch (C)
	{
	case ECan::Yes: return FString();
	case ECan::NoPlugin: return TEXT("Not part of this build");
	case ECan::Card: return FString::Printf(TEXT("Needs %s"), Card);
	case ECan::Driver: return TEXT("Needs a newer NVIDIA driver");
	case ECan::Windows: return TEXT("Needs a newer Windows");
	case ECan::Scheduling: return TEXT("Turn on GPU scheduling in Windows' graphics settings, then restart");
	default: return TEXT("Not available on this PC");
	}
}

int32 AutoMode(const FIntPoint& Screen)
{
	// a small window is cheap enough to draw in full; from there on fewer and fewer of the pixels are really drawn
	const double Mp = double(Screen.X) * Screen.Y / 1.0e6;
	return Mp < 2.0 ? Dlaa : Mp < 3.6 ? Quality : Mp < 4.0 ? Balanced : Mp < 8.4 ? Performance : Ultra;
}

#if TC_NVIDIA
static ECan From(UDLSSSupport S)
{
	switch (S)
	{
	case UDLSSSupport::Supported: return ECan::Yes;
	case UDLSSSupport::NotSupportedIncompatibleHardware: return ECan::Card;
	case UDLSSSupport::NotSupportedDriverOutOfDate: return ECan::Driver;
	case UDLSSSupport::NotSupportedOperatingSystemOutOfDate: return ECan::Windows;
	default: return ECan::Other;
	}
}

static ECan From(EStreamlineFeatureSupport S)
{
	switch (S)
	{
	case EStreamlineFeatureSupport::Supported: return ECan::Yes;
	case EStreamlineFeatureSupport::NotSupportedIncompatibleHardware: return ECan::Card;
	case EStreamlineFeatureSupport::NotSupportedDriverOutOfDate: return ECan::Driver;
	case EStreamlineFeatureSupport::NotSupportedOperatingSystemOutOfDate: return ECan::Windows;
	case EStreamlineFeatureSupport::NotSupportedHardewareSchedulingDisabled: return ECan::Scheduling;
	default: return ECan::Other;
	}
}

// what the card can do does not change while the game runs
ECan Dlss() { static const ECan C = !IsRHIDeviceNVIDIA() ? ECan::Card : From(UDLSSLibrary::QueryDLSSSupport()); return C; }
ECan RayRec() { static const ECan C = !IsRHIDeviceNVIDIA() ? ECan::Card : From(UDLSSLibrary::QueryDLSSRRSupport()); return C; }
ECan FrameGen() { static const ECan C = !IsRHIDeviceNVIDIA() ? ECan::Card : From(UStreamlineLibraryDLSSG::QueryDLSSGSupport()); return C; }
ECan Reflex() { static const ECan C = UStreamlineLibraryReflex::IsReflexSupported() ? ECan::Yes : ECan::Card; return C; }

float Scale(int32 Mode, const FIntPoint& Screen)
{
	if (Mode <= Off || Mode >= ModeCount || Dlss() != ECan::Yes) return 0.f;
	if (Mode == Auto) Mode = AutoMode(Screen);
	static const UDLSSMode M[ModeCount] = {UDLSSMode::Off, UDLSSMode::Auto, UDLSSMode::Quality, UDLSSMode::Balanced, UDLSSMode::Performance, UDLSSMode::UltraPerformance, UDLSSMode::DLAA};
	bool bOk = false, bFixed = false;
	float Best = 0, Min = 0, Max = 0, Sharp = 0;
	UDLSSLibrary::GetDLSSModeInformation(M[Mode], FVector2D(Screen), bOk, Best, bFixed, Min, Max, Sharp);
	return bOk ? Best : 0.f;
}

static EStreamlineDLSSGMode Times(int32 N)
{
	switch (N)
	{
	case 2: return EStreamlineDLSSGMode::On2X;
	case 3: return EStreamlineDLSSGMode::On3X;
	case 4: return EStreamlineDLSSGMode::On4X;
	case 5: return EStreamlineDLSSGMode::On5X;
	case 6: return EStreamlineDLSSGMode::On6X;
	default: return EStreamlineDLSSGMode::Off;
	}
}

int32 MaxFactor()
{
	static const int32 N = []
	{
		if (FrameGen() != ECan::Yes) return 1;
		for (int32 i = 6; i > 1; --i) if (UStreamlineLibraryDLSSG::IsDLSSGModeSupported(Times(i))) return i;
		return 1;
	}();
	return N;
}

bool VSyncOk() { return UStreamlineLibraryDLSSG::GetDLSSGIsVsyncSupportAvailable(); }

static EStreamlineDLSSGMode Want = EStreamlineDLSSGMode::Off;
static EStreamlineDLSSGMode Is = EStreamlineDLSSGMode::Off;
static bool bMenuNow = true;
static float Average = 1.f;

void Release() { if (RayRec() == ECan::Yes) UDLSSLibrary::EnableDLSSRR(false); }

void Apply(const UTCSettings& S, bool bDlss)
{
	if (Dlss() == ECan::Yes)
	{
		UDLSSLibrary::EnableDLSS(bDlss);
		if (RayRec() == ECan::Yes) UDLSSLibrary::EnableDLSSRR(bDlss && S.bRayRec);
	}
	Want = EStreamlineDLSSGMode::Off;
	if (S.FrameGen > 0 && MaxFactor() > 1)
	{
		// RTX 50 cards choose the number of frames themselves so that the monitor is kept busy, RTX 40 cards switch between one and two
		if (S.FrameGen == 1) Want = UStreamlineLibraryDLSSG::IsDLSSGModeSupported(EStreamlineDLSSGMode::OnDynamic) ? EStreamlineDLSSGMode::OnDynamic : EStreamlineDLSSGMode::Auto;
		else Want = Times(FMath::Min(S.FrameGen, MaxFactor()));
	}
	// menus switch it off and on again: keep its memory, or every return to the game would stutter. Give it back when the player does not want it at all
	if (IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(TEXT("r.Streamline.DLSSG.RetainResourcesWhenOff"))) V->Set(Want != EStreamlineDLSSGMode::Off ? 1 : 0, ECVF_SetByGameSetting);
	if (Reflex() == ECan::Yes)
	{
		const bool bOn = S.Reflex > 0 || Want != EStreamlineDLSSGMode::Off;
		UStreamlineLibraryReflex::SetReflexMode(!bOn ? EStreamlineReflexMode::Off : S.Reflex == 2 ? EStreamlineReflexMode::Boost : EStreamlineReflexMode::Enabled);
	}
	Tick(bMenuNow);
}

/**
 * Whenever frame generation starts, or the game hiccups while it runs, two or three finished frames pile up in front of the graphics card.
 * Reflex needs about two seconds to work them off, and all that time the controls answer late (85 ms instead of 40).
 * So for a few frames the game starts them a little more slowly than the card finishes them: the card lives off the pile meanwhile,
 * nothing on the screen gets slower, and the pile is gone at once. (Merely pausing for a moment changes nothing: with a pile the game waits for the card anyway.)
 */
static void WorkOffPile(float DelayMs)
{
	constexpr int32 Steps = 8;
	static float FrameMs = 20.f;
	static int32 Left = 0;
	static double Pace = 0.0, Start = 0.0, Rest = 0.0;
	static bool bHooked = false;
	if (!bHooked)
	{
		bHooked = true;
		FCoreDelegates::OnBeginFrame.AddLambda([]
		{
			if (Left > 0)
			{
				--Left;
				const double Wait = FMath::Min(Start + Pace - FPlatformTime::Seconds(), .1);
				if (Wait > 0.0) FPlatformProcess::Sleep(float(Wait));
			}
			Start = FPlatformTime::Seconds();
		});
	}
	const float Ms = float(FApp::GetDeltaTime() * 1000.0);
	const double T = FPlatformTime::Seconds();
	if (Left > 0) return;
	FrameMs = FMath::Lerp(FrameMs, FMath::Min(Ms, FrameMs * 1.6f + 2.f), .3f);
	if (bLeavePile || T < Rest) return;
	const float Extra = DelayMs - 2.f * FrameMs;                          // two frames of delay are normal
	if (Extra < .4f * FrameMs) return;
	Left = Steps;
	Pace = .001 * (FrameMs + 1.4f * FMath::Min(Extra, 3.f * FrameMs) / Steps);
	Rest = T + Steps * Pace + .3;                                         // the measured delay lags behind: do not count the same pile twice
}

void Tick(bool bMenu)
{
	bMenuNow = bMenu;
	const EStreamlineDLSSGMode M = bMenu ? EStreamlineDLSSGMode::Off : Want;
	if (M != Is && FrameGen() == ECan::Yes)
	{
		UStreamlineLibraryDLSSG::SetDLSSGMode(M);
		Is = M;
	}
	float Rate = 0;
	int32 Shown = 1;
	if (Is != EStreamlineDLSSGMode::Off) UStreamlineLibraryDLSSG::GetDLSSGFrameTiming(Rate, Shown);
	Average = Is == EStreamlineDLSSGMode::Off ? 1.f : FMath::Lerp(Average, float(FMath::Clamp(Shown, 1, 8)), .06f);
	if (Is != EStreamlineDLSSGMode::Off && Reflex() == ECan::Yes) WorkOffPile(UStreamlineLibraryReflex::GetGameToRenderLatencyInMs());
}

FNow Now()
{
	FNow N;
	N.bDlss = UDLSSLibrary::IsDLSSEnabled();
	N.bRayRec = N.bDlss && UDLSSLibrary::IsDLSSRREnabled();
	N.Factor = Average;
	if (Reflex() == ECan::Yes)
	{
		N.bReflex = UStreamlineLibraryReflex::GetReflexMode() != EStreamlineReflexMode::Off;
		N.LatencyMs = UStreamlineLibraryReflex::GetGameToRenderLatencyInMs();
	}
	return N;
}
#else
ECan Dlss() { return ECan::NoPlugin; }
ECan RayRec() { return ECan::NoPlugin; }
ECan FrameGen() { return ECan::NoPlugin; }
ECan Reflex() { return ECan::NoPlugin; }
float Scale(int32, const FIntPoint&) { return 0.f; }
int32 MaxFactor() { return 1; }
bool VSyncOk() { return true; }
void Release() {}
void Apply(const UTCSettings&, bool) {}
void Tick(bool) {}
FNow Now() { return FNow(); }
#endif
}
