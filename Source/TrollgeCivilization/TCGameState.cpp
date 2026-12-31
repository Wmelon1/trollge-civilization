#include "TCGameState.h"
#include "TCOffice.h"
#include "TrollgeCivilization.h"
#include "TCBuildable.h"
#include "TCCatalog.h"
#include "TCCharacter.h"
#include "TCFx.h"
#include "TCSky.h"
#include "TCScatter.h"
#include "TCTrollge.h"
#include "TCVehicle.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Net/UnrealNetwork.h"

ATCGameState::ATCGameState()
{
	PrimaryActorTick.bCanEverTick = true;
	for (float& C : SuperCooldown) C = 0.f;
	for (int32& C : Census) C = 0;
	SetNetUpdateFrequency(5.f);
}

ATCGameState* ATCGameState::Get(const UObject* Ctx)
{
	const UWorld* W = Ctx ? Ctx->GetWorld() : nullptr;
	return W ? W->GetGameState<ATCGameState>() : nullptr;
}

void ATCGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ATCGameState, Hours);
	DOREPLIFETIME(ATCGameState, TimeScale);
	DOREPLIFETIME(ATCGameState, Weather);
	DOREPLIFETIME(ATCGameState, Rules);
	DOREPLIFETIME(ATCGameState, Census);
	DOREPLIFETIME(ATCGameState, Kills);
	DOREPLIFETIME(ATCGameState, Deaths);
	DOREPLIFETIME(ATCGameState, PeakTrolls);
	DOREPLIFETIME(ATCGameState, Techs);
	DOREPLIFETIME(ATCGameState, CurrentTech);
	DOREPLIFETIME(ATCGameState, TechProgress);
	DOREPLIFETIME(ATCGameState, TechQueue);
	DOREPLIFETIME(ATCGameState, bAutoResearch);
	DOREPLIFETIME(ATCGameState, ResearchRate);
	DOREPLIFETIME(ATCGameState, Trolls);
	DOREPLIFETIME(ATCGameState, Offices);
	DOREPLIFETIME(ATCGameState, Squads);
	DOREPLIFETIME(ATCGameState, Missions);
	DOREPLIFETIME(ATCGameState, Hauls);
	DOREPLIFETIME(ATCGameState, RoadRisk);
	DOREPLIFETIME(ATCGameState, HaulsDone);
	DOREPLIFETIME(ATCGameState, HaulsLost);
	DOREPLIFETIME(ATCGameState, Today);
	DOREPLIFETIME(ATCGameState, Directors);
	DOREPLIFETIME(ATCGameState, Report);
	DOREPLIFETIME(ATCGameState, Scores);
	DOREPLIFETIME(ATCGameState, Memory);
	DOREPLIFETIME(ATCGameState, SuperCooldown);
	DOREPLIFETIME(ATCGameState, Threat);
}

void ATCGameState::BeginPlay()
{
	Super::BeginPlay();
	LocalHours = Hours;
	if (GetNetMode() != NM_DedicatedServer)
	{
		FActorSpawnParameters SP;
		SP.ObjectFlags |= RF_Transient;
		Sky = GetWorld()->SpawnActor<ATCSky>(SP);
	}
	FActorSpawnParameters SP;
	SP.ObjectFlags |= RF_Transient;
	GetWorld()->SpawnActor<ATCScatter>(SP);
}

void ATCGameState::OnRep_Hours()
{
	if (FMath::Abs(Hours - LocalHours) > 0.03f)
	{
		LocalHours = Hours;
	}
}

void ATCGameState::Tick(float Dt)
{
	Super::Tick(Dt);
	LocalHours += Dt * HoursPerSecond();
	if (!HasAuthority())
	{
		return;
	}
	SyncTimer -= Dt;
	if (SyncTimer <= 0.f)
	{
		SyncTimer = 1.f;
		Hours = LocalHours;
	}
	const float DH = Dt * HoursPerSecond();
	for (float& C : SuperCooldown)
	{
		C = FMath::Max(0.f, C - DH);
	}
	WeatherTimer -= DH;
	if (WeatherTimer <= 0.f)
	{
		WeatherTimer = FMath::FRandRange(3.f, 9.f);
		const float R = FMath::FRand();
		const ETCWeather Old = Weather;
		Weather = R < .42f ? ETCWeather::Clear : R < .64f ? ETCWeather::Cloudy : R < .76f ? ETCWeather::Fog : R < .90f ? ETCWeather::Rain : R < .97f || Day() < 4 ? ETCWeather::Storm : ETCWeather::InkRain;
		if (Weather == ETCWeather::InkRain && Old != Weather)
		{
			WeatherTimer = FMath::FRandRange(1.5f, 3.f);
			Alert(ETCAlert::Danger, TEXT("The rain is turning black. Trollge multiply faster in ink rain. Keep people inside."));
		}
		else if (Weather == ETCWeather::Storm && Old != Weather)
		{
			Alert(ETCAlert::Warning, TEXT("Storm front moving in. Solar power will drop, wind power will rise."));
		}
	}
}

/** Everybody who can report what is out there: offices in contact, radar, Directors, crews, squads. */
void ATCGameState::Observe()
{
	Intel.Reset();
	auto Eye = [this](const FVector& P, double Range) { Intel.Add(FVector(P.X, P.Y, Range)); };
	for (const ATCOffice* O : Offices)
	{
		if (!O || !(O->IsHQ() || (O->bKnown && O->Stats.Pop > 0))) continue;
		Eye(O->GetActorLocation(), 26000.0);
		if (O->IsHQ()) for (const TWeakObjectPtr<ATCBuildable>& B : O->Objects) if (B.IsValid() && B->Def && B->Def->Func == ETCFunc::Radar && B->Works()) Eye(B->GetActorLocation(), B->Def->Param);
	}
	for (const TWeakObjectPtr<AActor>& W : TargetActors)
	{
		if (const ATCCharacter* C = Cast<ATCCharacter>(W.Get())) { if (!C->Vehicle) Eye(C->GetActorLocation(), 18000.0); }
		else if (const ATCVehicle* V = Cast<ATCVehicle>(W.Get()))
		{
			// strangers do not tell us what they see
			if (V->Hp <= 0.f || V->NumRiders() == 0 || (V->Base > 0 && Offices.IsValidIndex(V->Base) && Offices[V->Base] && !Offices[V->Base]->bKnown)) continue;
			Eye(V->GetActorLocation(), V->Id == TEXT("Drone") ? 36000.0 : V->IsAir() ? 30000.0 : 16000.0);
		}
	}
	for (const FTCSquad& S : Squads) if (!S.Mission) Eye(S.Anchor, 14000.0);
}

void ATCGameState::SetHour(float H)
{
	const float Base = FMath::FloorToFloat(LocalHours / 24.f) * 24.f;
	LocalHours = Base + H + (Base + H < LocalHours ? 24.f : 0.f);
	Hours = LocalHours;
}

// ------------------------------------------------------------------ research
FName ATCGameState::FirstStep(FName Goal) const
{
	TArray<FName> Open = {Goal};
	TSet<FName> Seen;
	while (Open.Num())
	{
		const FName Id = Open.Pop();
		const FTCTechDef* D = TCCat::Tech(Id);
		if (!D || HasTech(Id) || Seen.Contains(Id)) continue;
		Seen.Add(Id);
		if (CanResearch(Id)) return D->Samples > 0 && HQ() && HQ()->Stock[ETCRes::Samples] < D->Samples ? NAME_None : Id;
		for (const FName& R : D->Req) Open.Add(R);
	}
	return NAME_None;
}

FName ATCGameState::StaffChoice() const
{
	const ATCOffice* O = HQ();
	if (O)
	{
		// needs first
		const FTCOfficeStats& S = O->Stats;
		TArray<const TCHAR*> Goals;
		if (S.AvgWater < 0.f && O->Stock[ETCRes::Water] < S.Pop * 14.f) Goals.Add(TEXT("life_water"));
		if (S.AvgFood < 0.f && O->Stock[ETCRes::Food] < S.Pop * 14.f) { Goals.Add(TEXT("life_rations")); Goals.Add(TEXT("life_hydro")); }
		if (S.PowerMake < S.PowerUse * 1.05f) Goals.Add(TEXT("eng_wind"));
		if (Deaths > 6 + Day() * 2) { Goals.Add(TEXT("wpn_ap")); Goals.Add(TEXT("def_cannon")); }
		if (Threat > .5f) Goals.Add(TEXT("def_minigun"));
		for (const TCHAR* G : Goals)
		{
			const FName F = FirstStep(G);
			if (!F.IsNone()) return F;
		}
	}
	// otherwise the cheapest sensible project, leaning on defense when threatened
	float Best = 1e9f;
	FName Pick;
	for (const FTCTechDef& D : TCCat::Techs())
	{
		if (!CanResearch(D.Id) || (D.Samples > 0 && O && O->Stock[ETCRes::Samples] < D.Samples)) continue;
		const float Bias = (D.Branch == ETCBranch::Defense && Threat > .3f ? .6f : 1.f) * (D.Branch == ETCBranch::Superweapon ? 1.4f : 1.f);
		if (D.Cost * Bias < Best)
		{
			Best = D.Cost * Bias;
			Pick = D.Id;
		}
	}
	return Pick;
}

bool ATCGameState::CanResearch(FName Id) const
{
	const FTCTechDef* D = TCCat::Tech(Id);
	if (!D || TechSet.Contains(Id))
	{
		return false;
	}
	for (const FName& R : D->Req)
	{
		if (!TechSet.Contains(R))
		{
			return false;
		}
	}
	return true;
}

void ATCGameState::GrantTech(FName Id, bool bSilent)
{
	if (TechSet.Contains(Id))
	{
		return;
	}
	Techs.Add(Id);
	TechSet.Add(Id);
	if (!bSilent)
	{
		if (const FTCTechDef* D = TCCat::Tech(Id))
		{
			Alert(ETCAlert::Research, FString::Printf(TEXT("Research complete: %s. %s"), D->Name, D->Desc));
		}
	}
	ForceNetUpdate();
}

void ATCGameState::QueueTech(FName Id, bool bFront)
{
	const FTCTechDef* D = TCCat::Tech(Id);
	if (!D || TechSet.Contains(Id))
	{
		return;
	}
	// queue missing requirements first
	for (const FName& R : D->Req)
	{
		if (!TechSet.Contains(R) && CurrentTech != R)
		{
			QueueTech(R, false);
		}
	}
	if (bFront && CanResearch(Id))
	{
		TechQueue.Remove(Id);
		if (!CurrentTech.IsNone() && CurrentTech != Id)
		{
			TechQueue.Insert(CurrentTech, 0);
		}
		if (CurrentTech != Id)
		{
			CurrentTech = Id;
			TechProgress = 0.f;
		}
	}
	else if (CurrentTech != Id)
	{
		TechQueue.AddUnique(Id);
	}
}

void ATCGameState::UnqueueTech(FName Id)
{
	TechQueue.Remove(Id);
	if (CurrentTech == Id)
	{
		CurrentTech = NAME_None;
		TechProgress = 0.f;
	}
}

void ATCGameState::AddResearch(float Points)
{
	if (CurrentTech.IsNone())
	{
		for (int32 i = 0; i < TechQueue.Num(); ++i)
		{
			const FTCTechDef* QD = TCCat::Tech(TechQueue[i]);
			const bool bNoInk = QD && QD->Samples > 0 && HQ() && HQ()->Stock[ETCRes::Samples] < QD->Samples && TechQueue[i] == SampleHint;
			if (CanResearch(TechQueue[i]) && !bNoInk)
			{
				CurrentTech = TechQueue[i];
				TechQueue.RemoveAt(i);
				TechProgress = 0.f;
				break;
			}
		}
		if (CurrentTech.IsNone() && bAutoResearch)
		{
			CurrentTech = StaffChoice();
			TechProgress = 0.f;
			if (const FTCTechDef* D = TCCat::Tech(CurrentTech))
			{
				Alert(ETCAlert::Research, FString::Printf(TEXT("Research staff started on their own: %s"), D->Name));
			}
		}
	}
	if (const FTCTechDef* D = TCCat::Tech(CurrentTech))
	{
		TechProgress = FMath::Min(D->Cost, TechProgress + Points);
		if (TechProgress >= D->Cost && D->Samples > 0 && HQ())
		{
			// the last step needs real ink on the table
			float& Have = HQ()->Stock[ETCRes::Samples];
			if (Have < D->Samples)
			{
				if (SampleHint != CurrentTech)
				{
					SampleHint = CurrentTech;
					Alert(ETCAlert::Warning, FString::Printf(TEXT("%s is almost done, but the lab needs %d ink samples (%.0f in stock). Kill or catch Trollge near the office, scan them, or trade."), D->Name, D->Samples, Have));
				}
				// meanwhile the staff can continue with something else
				if (bAutoResearch)
				{
					const FName Other = StaffChoice();
					if (!Other.IsNone() && Other != CurrentTech) { TechQueue.AddUnique(CurrentTech); CurrentTech = Other; TechProgress = 0.f; }
				}
				return;
			}
			Have -= D->Samples;
		}
		if (TechProgress >= D->Cost)
		{
			const FName Done = CurrentTech;
			CurrentTech = NAME_None;
			TechProgress = 0.f;
			GrantTech(Done);
		}
	}
}

// ------------------------------------------------------------------ messages
void ATCGameState::Alert(ETCAlert Type, const FString& Text, const FVector& Loc)
{
	FTCAlertMsg M;
	M.Type = Type;
	M.Text = Text;
	M.Hours = LocalHours;
	M.Loc = Loc;
	MulticastAlert(M);
}

void ATCGameState::MulticastAlert_Implementation(const FTCAlertMsg& Msg)
{
	Log.Insert(Msg, 0);
	if (Log.Num() > 120)
	{
		Log.SetNum(120);
	}
	OnAlert.Broadcast(Msg);
	if (UTCFx* Fx = UTCFx::Get(this))
	{
		Fx->Play2D(Msg.Type == ETCAlert::Danger ? TEXT("AlertDanger") : Msg.Type == ETCAlert::Warning ? TEXT("AlertWarn") : Msg.Type == ETCAlert::Research ? TEXT("AlertResearch") : Msg.Type == ETCAlert::Radio ? TEXT("RadioBlip") : TEXT("AlertInfo"), .55f);
	}
	UE_LOG(LogTC, Display, TEXT("ALERT [%d] %s"), int32(Msg.Type), *Msg.Text);
}

void ATCGameState::MulticastSuper_Implementation(uint8 Kind, FVector_NetQuantize L)
{
	UTCFx* Fx = UTCFx::Get(this);
	if (!Fx)
	{
		return;
	}
	switch (Kind)
	{
	case 1:
		Fx->Explosion(L, 1300.f);
		break;
	case 2:
		Fx->Beam(FVector(L) + FVector(0, 0, 400000), L, FLinearColor(.35f, .7f, 1.f), 420.f, .5f);
		Fx->Explosion(L, 1600.f);
		break;
	case 3:
		Fx->Nuke(L, 14000.f);
		if (Sky)
		{
			Sky->Flash(3.f);
		}
		break;
	case 4:
		Fx->Ring(FVector(L) + FVector(0, 0, 600), 6000.f, 1.2f, FLinearColor(.55f, .15f, 1.f) * 5.f);
		Fx->Light(FVector(L) + FVector(0, 0, 900), FLinearColor(.5f, .15f, 1.f), 6000.f, 12000.f, 1.2f);
		break;
	default:
		break;
	}
}
