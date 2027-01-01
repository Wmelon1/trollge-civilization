#include "TCSettings.h"
#include "TCFx.h"
#include "TCGameState.h"
#include "TCNvidia.h"
#include "TCSky.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/GameUserSettings.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformProcess.h"

UTCSettings& UTCSettings::Get()
{
	UTCSettings* S = GetMutableDefault<UTCSettings>();
	if (S->PlayerName.IsEmpty()) S->PlayerName = TEXT("Director");
	return *S;
}

void UTCSettings::Store() { SaveConfig(); }

const TArray<UTCSettings::FAction>& UTCSettings::Actions()
{
	static const TArray<FAction> A = {
		{TEXT("Forward"), TEXT("Move forward"), EKeys::W, TEXT("Movement")}, {TEXT("Back"), TEXT("Move back"), EKeys::S, TEXT("Movement")}, {TEXT("Left"), TEXT("Move left"), EKeys::A, TEXT("Movement")}, {TEXT("Right"), TEXT("Move right"), EKeys::D, TEXT("Movement")},
		{TEXT("Jump"), TEXT("Jump / climb (aircraft)"), EKeys::SpaceBar, TEXT("Movement")}, {TEXT("Sprint"), TEXT("Sprint"), EKeys::LeftShift, TEXT("Movement")}, {TEXT("Crouch"), TEXT("Crouch / descend (aircraft)"), EKeys::LeftControl, TEXT("Movement")},
		{TEXT("Fire"), TEXT("Fire / place"), EKeys::LeftMouseButton, TEXT("Combat")}, {TEXT("Aim"), TEXT("Aim / alternate"), EKeys::RightMouseButton, TEXT("Combat")}, {TEXT("Reload"), TEXT("Reload / rotate part"), EKeys::R, TEXT("Combat")}, {TEXT("Melee"), TEXT("Melee / change finish"), EKeys::V, TEXT("Combat")}, {TEXT("Lamp"), TEXT("Flashlight"), EKeys::F, TEXT("Combat")},
		{TEXT("Use"), TEXT("Use / talk / enter"), EKeys::E, TEXT("World")}, {TEXT("Tablet"), TEXT("Director's tablet"), EKeys::Tab, TEXT("World")}, {TEXT("Map"), TEXT("Map"), EKeys::M, TEXT("World")}, {TEXT("Report"), TEXT("Morning report"), EKeys::O, TEXT("World")}, {TEXT("Spawn"), TEXT("Spawn menu"), EKeys::Q, TEXT("World")}, {TEXT("Chat"), TEXT("Chat"), EKeys::Enter, TEXT("World")}, {TEXT("Help"), TEXT("Controls overlay"), EKeys::F1, TEXT("World")}, {TEXT("View"), TEXT("View: eyes, behind, front"), EKeys::F5, TEXT("World")},
		{TEXT("Grid"), TEXT("Toggle grid"), EKeys::G, TEXT("Building")}, {TEXT("Tilt"), TEXT("Tilt part"), EKeys::T, TEXT("Building")}, {TEXT("Copy"), TEXT("Copy part"), EKeys::C, TEXT("Building")}, {TEXT("Delete"), TEXT("Take apart"), EKeys::X, TEXT("Building")}, {TEXT("Physics"), TEXT("Place loose / frozen"), EKeys::B, TEXT("Building")},
		{TEXT("SquadFollow"), TEXT("Squad: follow me"), EKeys::Z, TEXT("Squad")}, {TEXT("SquadGo"), TEXT("Squad: go there"), EKeys::H, TEXT("Squad")}, {TEXT("SquadForm"), TEXT("Squad: next formation"), EKeys::J, TEXT("Squad")}, {TEXT("SquadCharge"), TEXT("Squad: charge"), EKeys::K, TEXT("Squad")}, {TEXT("Muster"), TEXT("Gather soldiers"), EKeys::L, TEXT("Squad")},
		{TEXT("Deploy"), TEXT("Vehicle: everyone out"), EKeys::N, TEXT("Vehicle")}, {TEXT("Seat"), TEXT("Vehicle: next seat"), EKeys::LeftAlt, TEXT("Vehicle")},
	};
	return A;
}

FKey UTCSettings::Key(FName Id) const
{
	if (const FString* S = Keys.Find(Id))
	{
		const FKey K(**S);
		if (K.IsValid()) return K;
	}
	for (const FAction& A : Actions()) if (A.Id == Id) return A.Key;
	return EKeys::Invalid;
}

void UTCSettings::Bind(FName Id, FKey K)
{
	// one key, one job
	for (const FAction& A : Actions()) if (A.Id != Id && Key(A.Id) == K) Keys.Add(A.Id, TEXT("None"));
	Keys.Add(Id, K.ToString());
	Store();
}

FString UTCSettings::KeyName(FName Id) const
{
	const FKey K = Key(Id);
	if (K == EKeys::LeftMouseButton) return TEXT("LMB");
	if (K == EKeys::RightMouseButton) return TEXT("RMB");
	if (K == EKeys::MiddleMouseButton) return TEXT("MMB");
	return K.IsValid() ? K.GetDisplayName(false).ToString() : TEXT("-");
}

static void SetVar(const TCHAR* N, float V) { if (IConsoleVariable* C = IConsoleManager::Get().FindConsoleVariable(N)) C->Set(V, ECVF_SetByGameSetting); }

FIntPoint UTCSettings::Screen() const
{
	FVector2D V(0, 0);
	if (GEngine && GEngine->GameViewport) GEngine->GameViewport->GetViewportSize(V);
	if (V.X >= 320 && V.Y >= 200) return FIntPoint(FMath::RoundToInt32(V.X), FMath::RoundToInt32(V.Y));
	const UGameUserSettings* U = GEngine ? GEngine->GetGameUserSettings() : nullptr;
	return !U ? FIntPoint(1920, 1080) : bFullscreen ? U->GetDesktopResolution() : U->GetScreenResolution();
}

bool UTCSettings::UsesDlss() const { return TCNv::Scale(Dlss, Screen()) > 0.f; }

float UTCSettings::RenderScaleNow() const
{
	const FIntPoint P = Screen();
	if (const float D = TCNv::Scale(Dlss, P); D > 0.f) return D;
	if (RenderScale >= 40.f) return RenderScale;
	// about 800 real lines are plenty for the upscaler; a bigger monitor should not cost twice the frame rate
	return FMath::Clamp(FMath::RoundToFloat(80000.f / FMath::Max(480, P.Y)), 42.f, 100.f);
}

void UTCSettings::Watch()
{
	static FIntPoint Last = FIntPoint::ZeroValue;
	const FIntPoint P = Screen();
	if (P == Last) return;
	Last = P;
	SetVar(TEXT("r.ScreenPercentage"), RenderScaleNow());
	TCNv::Apply(*this, UsesDlss());
}

void UTCSettings::Preset(int32 K)
{
	bCalmCrowd = K >= 1;
	bFewBodies = K >= 1;
	bPlainShadows = K >= 1;
	Coarse = FMath::Clamp(K, 0, 2);
	bPlainLight = bClearAir = K >= 2;
}

int32 UTCSettings::PresetNow() const
{
	const int32 Mask = (bCalmCrowd ? 1 : 0) + (bFewBodies ? 2 : 0) + (bPlainShadows ? 4 : 0) + (bPlainLight ? 8 : 0) + (bClearAir ? 16 : 0);
	return Mask == 0 && Coarse == 0 ? 0 : Mask == 7 && Coarse == 1 ? 1 : Mask == 31 && Coarse == 2 ? 2 : -1;
}

bool GTCNumberFrames = false;

FString TCFpsLine()
{
	static double Since = 0.0;
	static uint64 First = 0;
	static FString S;
	const double Now = FPlatformTime::Seconds();
	const uint64 Frames = GFrameCounter - First;
	if (Since > 0.0 && Now - Since < .5 && !S.IsEmpty()) return S;
	const double T = Now - Since;
	const bool bValid = Since > 0.0 && T < 5.0 && Frames > 0;
	const double Drawn = bValid ? Frames / T : 0.0;
	Since = Now;
	First = GFrameCounter;
	if (!bValid) return S;
	const float K = TCNv::Now().Factor;
	S = K > 1.02f ? FString::Printf(TEXT("%.0f FPS  (%.0f drawn)"), Drawn * K, Drawn) : FString::Printf(TEXT("%.0f FPS"), Drawn);
	return S;
}

FString TCPictureLine()
{
	extern ENGINE_API float GAverageFPS;
	const UTCSettings& S = UTCSettings::Get();
	const TCNv::FNow N = TCNv::Now();
	const FIntPoint P = S.Screen();
	const float K = S.RenderScaleNow() / 100.f;
	FString T = N.bDlss ? FString::Printf(TEXT("DLSS %s"), TCNv::ModeName(S.Dlss == TCNv::Auto ? TCNv::AutoMode(P) : S.Dlss)) : FString(TEXT("TSR"));
	T += FString::Printf(TEXT("  %.0f x %.0f to %d x %d"), P.X * K, P.Y * K, P.X, P.Y);
	if (N.bRayRec) T += TEXT("   Ray Reconstruction");
	T += N.Factor > 1.02f ? FString::Printf(TEXT("   Frame Generation %.1fx = %.0f fps on the screen"), N.Factor, GAverageFPS * N.Factor) : FString(TEXT("   no generated frames"));
	if (N.bReflex) T += FString::Printf(TEXT("   Reflex %.0f ms"), N.LatencyMs);
	if (GTCNumberFrames) T += FString::Printf(TEXT("   #%llu"), GFrameCounter);
	return T;
}

void UTCSettings::Apply(UWorld* W)
{
	UGameUserSettings* U = GEngine ? GEngine->GetGameUserSettings() : nullptr;
	if (U)
	{
		const int32 Q = FMath::Clamp(Quality, 0, 4);
		// view, AA, shadow, GI, reflection, post, texture, effects, foliage, shading
		static const int32 L[5][10] = {{0, 1, 0, 0, 0, 0, 1, 0, 0, 0}, {1, 2, 1, 1, 1, 1, 2, 1, 1, 1}, {2, 2, 2, 2, 2, 2, 3, 2, 2, 2}, {3, 3, 3, 3, 3, 3, 3, 3, 3, 3}, {4, 4, 4, 3, 3, 4, 4, 4, 4, 4}};
		U->SetViewDistanceQuality(L[Q][0]); U->SetAntiAliasingQuality(L[Q][1]); U->SetShadowQuality(L[Q][2]); U->SetGlobalIlluminationQuality(L[Q][3]); U->SetReflectionQuality(L[Q][4]);
		U->SetPostProcessingQuality(L[Q][5]); U->SetTextureQuality(L[Q][6]); U->SetVisualEffectQuality(L[Q][7]); U->SetFoliageQuality(L[Q][8]); U->SetShadingQuality(L[Q][9]);
		TCNv::Release();
		U->SetVSyncEnabled(bVSync && (FrameGen == 0 || TCNv::MaxFactor() < 2 || TCNv::VSyncOk()));
		U->SetFrameRateLimit(FrameLimit);
		U->SetResolutionScaleValueEx(RenderScaleNow());
		const bool bScripted = FParse::Param(FCommandLine::Get(), TEXT("RenderOffscreen")) || FParse::Param(FCommandLine::Get(), TEXT("windowed"));
		if (bScripted) U->ApplyNonResolutionSettings();                    // command line decides about the window
		else
		{
			U->SetFullscreenMode(bFullscreen ? EWindowMode::WindowedFullscreen : EWindowMode::Windowed);
			if (bFullscreen) U->SetScreenResolution(U->GetDesktopResolution());
			else if (U->GetScreenResolution() == U->GetDesktopResolution()) U->SetScreenResolution(FIntPoint(1600, 900));
			U->ApplySettings(false);
		}
	}
	SetVar(TEXT("r.ScreenPercentage"), RenderScaleNow());
	TCNv::Apply(*this, UsesDlss());
	const int32 Cr = FMath::Clamp(Coarse, 0, 2);
	static const float Thin[] = {1.f, .7f, .4f}, Near[] = {1.f, .7f, .45f}, Edge[] = {1.f, 2.f, 4.f}, Far[] = {.4f, .6f, .8f, 1.f, 1.f};
	SetVar(TEXT("grass.densityScale"), (Quality >= 3 ? 1.f : Quality == 2 ? .7f : Quality == 1 ? .45f : .2f) * Thin[Cr]);
	SetVar(TEXT("grass.CullDistanceScale"), (Quality >= 3 ? 1.f : Quality == 2 ? .8f : .55f) * Near[Cr]);
	SetVar(TEXT("r.ViewDistanceScale"), Far[FMath::Clamp(Quality, 0, 4)] * Near[Cr]);
	SetVar(TEXT("r.Nanite.MaxPixelsPerEdge"), Edge[Cr]);
	SetVar(TEXT("r.Shadow.Virtual.ResolutionLodBiasDirectional"), bPlainShadows ? 1.f : -.5f);
	SetVar(TEXT("r.Shadow.Virtual.ResolutionLodBiasLocal"), bPlainShadows ? 1.5f : 0.f);
	SetVar(TEXT("r.SSS.Quality"), Quality >= 2 ? 1.f : 0.f);
	if (W)
	{
		if (UTCFx* Fx = UTCFx::Get(W)) Fx->MasterVolume = Volume;
		if (const ATCGameState* GS = W->GetGameState<ATCGameState>()) if (GS->Sky) GS->Sky->ApplyQuality(Quality, bPlainLight, bClearAir);
	}
}
