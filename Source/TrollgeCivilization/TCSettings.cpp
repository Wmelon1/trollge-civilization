#include "TCSettings.h"
#include "TCFx.h"
#include "TCGameState.h"
#include "TCSky.h"
#include "Engine/Engine.h"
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
		{TEXT("Use"), TEXT("Use / talk / enter"), EKeys::E, TEXT("World")}, {TEXT("Tablet"), TEXT("Director's tablet"), EKeys::Tab, TEXT("World")}, {TEXT("Map"), TEXT("Map"), EKeys::M, TEXT("World")}, {TEXT("Spawn"), TEXT("Spawn menu"), EKeys::Q, TEXT("World")}, {TEXT("Chat"), TEXT("Chat"), EKeys::Enter, TEXT("World")}, {TEXT("Help"), TEXT("Controls overlay"), EKeys::F1, TEXT("World")},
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

float UTCSettings::RenderScaleNow() const
{
	if (RenderScale >= 40.f) return RenderScale;
	// about 800 real lines are plenty for the upscaler; a bigger monitor should not cost twice the frame rate
	const UGameUserSettings* U = GEngine ? GEngine->GetGameUserSettings() : nullptr;
	const float H = U ? float(bFullscreen ? U->GetDesktopResolution().Y : U->GetScreenResolution().Y) : 1080.f;
	return FMath::Clamp(FMath::RoundToFloat(80000.f / FMath::Max(480.f, H)), 42.f, 100.f);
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
		U->SetVSyncEnabled(bVSync);
		U->SetFrameRateLimit(FrameLimit);
		U->SetResolutionScaleValueEx(FParse::Param(FCommandLine::Get(), TEXT("RenderOffscreen")) ? 67.f : RenderScaleNow());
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
	auto Set = [](const TCHAR* N, float V) { if (IConsoleVariable* C = IConsoleManager::Get().FindConsoleVariable(N)) C->Set(V, ECVF_SetByGameSetting); };
	Set(TEXT("r.ScreenPercentage"), FParse::Param(FCommandLine::Get(), TEXT("RenderOffscreen")) ? 67.f : RenderScaleNow());
	Set(TEXT("grass.densityScale"), Quality >= 3 ? 1.f : Quality == 2 ? .7f : Quality == 1 ? .45f : .2f);
	Set(TEXT("grass.CullDistanceScale"), Quality >= 3 ? 1.f : Quality == 2 ? .8f : .55f);
	Set(TEXT("r.SSS.Quality"), Quality >= 2 ? 1.f : 0.f);
	if (W)
	{
		if (UTCFx* Fx = UTCFx::Get(W)) Fx->MasterVolume = Volume;
		if (const ATCGameState* GS = W->GetGameState<ATCGameState>()) if (GS->Sky) GS->Sky->ApplyQuality(Quality);
	}
}
