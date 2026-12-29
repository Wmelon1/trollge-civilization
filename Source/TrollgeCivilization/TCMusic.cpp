#include "TCMusic.h"
#include "TCFx.h"
#include "TCGameState.h"
#include "TCMenu.h"
#include "TCOffice.h"
#include "TCSettings.h"
#include "TCSky.h"
#include "TCTrollge.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

enum { ADay, ANight, AIndoor, ABasement, ARain, AWind, AAlarm, MCalm, MNight, MBattle, MCount };

void UTCMusic::Mix(int32 I, float Goal, float Dt, float Speed)
{
	static const TCHAR* N[MCount] = {TEXT("AmbDay"), TEXT("AmbNight"), TEXT("AmbIndoor"), TEXT("AmbBasement"), TEXT("RainLoop"), TEXT("WindLoop"), TEXT("Alarm"), TEXT("MusicCalm"), TEXT("MusicNight"), TEXT("MusicBattle")};
	Vol[I] = FMath::FInterpConstantTo(Vol[I], Goal, Dt, Speed);
	const float Master = UTCSettings::Get().Volume * (I >= MCalm ? UTCSettings::Get().MusicVolume : 1.f);
	if (Vol[I] > .004f)
	{
		if (!Comp[I])
		{
			UTCFx* Fx = UTCFx::Get(this);
			if (USoundBase* S = Fx ? Fx->Sound(N[I]) : nullptr) Comp[I] = UGameplayStatics::CreateSound2D(this, S, 1.f, 1.f, 0.f, nullptr, false, false);
			if (!Comp[I]) return;
		}
		if (!Comp[I]->IsPlaying()) Comp[I]->Play();
		Comp[I]->SetVolumeMultiplier(FMath::Max(.001f, Vol[I] * Vol[I] * Master));
	}
	else if (Comp[I] && Comp[I]->IsPlaying()) Comp[I]->Stop();
}

void UTCMusic::Tick(float Dt)
{
	Super::Tick(Dt);
	UWorld* W = GetWorld();
	if (!W || W->GetNetMode() == NM_DedicatedServer) return;
	if (Comp.Num() == 0) { Comp.SetNum(MCount); Vol.Init(0.f, MCount); }
	const APlayerController* PC = W->GetFirstPlayerController();
	if (!PC) return;
	if (PC->IsA<ATCMenuController>())
	{
		Mix(MNight, .9f, Dt, .25f);
		Mix(ANight, .6f, Dt, .3f);
		return;
	}
	const ATCGameState* GS = W->GetGameState<ATCGameState>();
	if (!GS || !GS->Sky || !PC->GetPawn()) return;
	const FVector P = PC->GetPawn()->GetActorLocation();
	const ATCOffice* O = ATCOffice::Closest(this, P, 14000.f);
	const bool bIn = GS->Sky->bIndoors;
	const bool bDeep = bIn && O && P.Z < O->GetActorLocation().Z - 60;
	const float Night = GS->Sky->NightFactor;
	const float Out = bIn ? .22f : 1.f;
	const bool bRain = GS->Weather == ETCWeather::Rain || GS->Weather == ETCWeather::Storm || GS->Weather == ETCWeather::InkRain;
	Mix(ADay, (1.f - Night) * Out * (bRain ? .3f : .8f) * (bDeep ? 0.f : 1.f), Dt, .5f);
	Mix(ANight, Night * Out * .85f * (bDeep ? 0.f : 1.f), Dt, .5f);
	Mix(AIndoor, bIn && !bDeep ? .7f : 0.f, Dt, .9f);
	Mix(ABasement, bDeep ? .8f : 0.f, Dt, .9f);
	Mix(ARain, bRain && !bDeep ? (bIn ? .38f : .95f) : 0.f, Dt, .3f);
	Mix(AWind, bDeep ? 0.f : Out * (GS->Weather == ETCWeather::Storm ? .95f : .28f + FMath::Clamp(float(P.Z) / 60000.f, 0.f, .45f)), Dt, .3f);
	Mix(AAlarm, O && O->bAlarm ? (bIn ? .42f : FMath::GetMappedRangeValueClamped(FVector2f(6000, 14000), FVector2f(.5f, 0.f), float(FVector::Dist2D(P, O->GetActorLocation())))) : 0.f, Dt, 1.2f);

	// ---- danger is what is close and awake
	const float Near = GS->Trolls ? FMath::Clamp(GS->Trolls->CountNear(P, 4200.f, true) / 5.f, 0.f, 1.f) : 0.f;
	const float Want = FMath::Max(Near, O && O->bAlarm && O->Stats.Attackers > 2 ? .9f : 0.f);
	Danger = FMath::FInterpConstantTo(Danger, Want, Dt, Want > Danger ? .7f : .07f);
	const bool bFight = Danger > .35f;
	// music comes and goes, silence is part of it
	if (bFight) { Playing = 0.f; Rest = 45.f; }
	else if (Playing > 0.f) { Playing -= Dt; if (Playing <= 0.f) Rest = FMath::FRandRange(60.f, 150.f); }
	else { Rest -= Dt; if (Rest <= 0.f) { Playing = FMath::FRandRange(75.f, 150.f); bNight = Night > .5f; } }
	Mix(MBattle, bFight ? .55f + Danger * .4f : 0.f, Dt, bFight ? .6f : .22f);
	Mix(MCalm, !bFight && Playing > 0 && !bNight ? .75f : 0.f, Dt, .14f);
	Mix(MNight, !bFight && Playing > 0 && bNight ? .8f : 0.f, Dt, .14f);
}
