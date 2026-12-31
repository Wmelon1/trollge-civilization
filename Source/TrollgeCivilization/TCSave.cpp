#include "TCSave.h"
#include "TrollgeCivilization.h"
#include "TCBuildable.h"
#include "TCCharacter.h"
#include "TCCommand.h"
#include "TCConvoy.h"
#include "TCCatalog.h"
#include "TCGameInstance.h"
#include "TCLab.h"
#include "TCNpc.h"
#include "TCRope.h"
#include "TCTerrain.h"
#include "TCTrollge.h"
#include "TCVehicle.h"
#include "Containers/Ticker.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"

static TArray<FTCSavedPlayer> GReturning;
/** The loaded world was saved before rope guns existed. */
static bool GOldBags = false;

UTCSaveIndex* UTCSaveIndex::Get()
{
	UTCSaveIndex* I = Cast<UTCSaveIndex>(UGameplayStatics::LoadGameFromSlot(TEXT("TCIndex"), 0));
	return I ? I : Cast<UTCSaveIndex>(UGameplayStatics::CreateSaveGameObject(UTCSaveIndex::StaticClass()));
}

void UTCSaveIndex::Store() { UGameplayStatics::SaveGameToSlot(this, TEXT("TCIndex"), 0); }

static FTCSavedPlayer PlayerRecord(const ATCCharacter* C)
{
	FTCSavedPlayer Q;
	Q.Name = C->GetPlayerState() ? C->GetPlayerState()->GetPlayerName() : FString();
	Q.At = C->Vehicle ? C->Vehicle->GetActorLocation() + FVector(0, 0, 200) : C->Sit.b ? C->StoodAt : C->GetActorLocation();
	Q.Yaw = C->GetControlRotation().Yaw;
	Q.Health = FMath::Max(20.f, C->Health); Q.Food = C->Food; Q.Water = C->Water; Q.Sanity = C->Sanity; Q.Energy = C->Energy;
	for (const FTCSlot& B : C->Bag)
	{
		// borrowed tools stay in the office
		if (const FTCWeaponDef* W = TCCat::Weapon(B.Id); W && W->bBorrowed) continue;
		Q.Weapons.Add(B.Id); Q.Mags.Add(B.Mag); Q.Spares.Add(B.Spare);
	}
	return Q;
}

void UTCSaveGame::Remember(const ATCCharacter* C)
{
	if (!C || !C->GetPlayerState()) return;
	const FTCSavedPlayer Q = PlayerRecord(C);
	GReturning.RemoveAll([&](const FTCSavedPlayer& P) { return P.Name == Q.Name; });
	GReturning.Add(Q);
}

void UTCSaveGame::Forget() { GReturning.Reset(); }

bool UTCSaveGame::Store(UWorld* W, const FString& Slot, bool bFresh)
{
	ATCGameState* GS = W ? W->GetGameState<ATCGameState>() : nullptr;
	if (!GS || !GS->HQ() || !GS->Trolls) return false;
	UTCSaveGame* S = Cast<UTCSaveGame>(UGameplayStatics::CreateSaveGameObject(StaticClass()));
	S->When = FDateTime::UtcNow();
	S->Rules = GS->Rules;
	S->Hours = GS->Hours;
	S->Weather = GS->Weather;
	S->Techs = GS->Techs;
	S->CurrentTech = GS->CurrentTech;
	S->TechProgress = GS->TechProgress;
	S->TechQueue = GS->TechQueue;
	S->bAutoResearch = GS->bAutoResearch;
	S->Kills = GS->Kills;
	S->Deaths = GS->Deaths;
	S->PeakTrolls = GS->PeakTrolls;
	S->NextRaid = GS->Trolls->NextRaidHours;
	for (float C : GS->SuperCooldown) S->SuperCooldown.Add(C);
	const UTCCommand* Cmd = UTCCommand::Get(W);
	for (const ATCOffice* O : GS->Offices)
	{
		if (!O) continue;
		FTCSavedOffice& Q = S->Offices.AddDefaulted_GetRef();
		Q.Index = O->Index; Q.At = O->GetActorLocation(); Q.Name = O->OfficeName; Q.Spec = O->Specialty; Q.Type = O->Type; Q.Rooms = O->Rooms; Q.Broken = O->Broken; Q.Stock = O->Stock; Q.Stats = O->Stats; Q.Auto = O->Auto; Q.Relation = O->Relation; Q.bKnown = O->bKnown; Q.Specimens = O->Specimens; Q.People = O->People; Q.NextPerson = O->NextPerson;
		Q.bRuinSearched = Cmd && Cmd->Ruins.Contains(O->Index);
		Q.Layout = O->Layout;
		Q.Taken = O->Taken;
		// procedures in the Soldier Lab start over after loading, so their price goes back into the box
		if (const ATCSoldierLab* Lab = O->LabActor.Get()) for (uint8 I : Lab->Queue) Q.Stock.Add(TCLab::Cost(Lab, I));
	}
	S->Version = 3;
	TMap<const AActor*, int32> ObjectAt, VehicleAt;
	for (TActorIterator<ATCBuildable> It(W); It; ++It)
	{
		if (It->Hp <= 0.f) continue;
		ObjectAt.Add(*It, S->Objects.Num());
		FTCSavedObject& Q = S->Objects.AddDefaulted_GetRef();
		Q.Id = It->Id; Q.T = It->GetActorTransform(); Q.Finish = It->Finish; Q.Hp = It->HpPct; Q.bOn = It->bOn; Q.bLoose = It->bLoose; Q.State = It->State;
		Q.Key = It->Key; Q.Kit = It->Kit; Q.Base = It->Office ? It->Office->Index : 0;
	}
	for (TActorIterator<ATCVehicle> It(W); It; ++It)
	{
		if (It->Hp <= 0.f || !It->Def) continue;
		VehicleAt.Add(*It, S->Vehicles.Num());
		FTCSavedVehicle& Q = S->Vehicles.AddDefaulted_GetRef();
		Q.Id = It->Id; Q.At = It->GetActorLocation() - FVector(0, 0, It->Def->BoxZ * 100); Q.Yaw = It->GetActorRotation().Yaw; Q.Hp = It->HpPct;
		Q.Base = It->Base; Q.bForWork = It->bForWork; Q.Cargo = It->Cargo;
	}
	S->Hauls = GS->Hauls;
	for (FTCHaul& H : S->Hauls) for (FTCHaulCar& C : H.List)
	{
		const int32* I = IsValid(C.Car) ? VehicleAt.Find(C.Car) : nullptr;
		C.Saved = I ? *I : INDEX_NONE;
		C.Car = nullptr;
	}
	if (const UTCConvoys* Road = UTCConvoys::Get(W)) S->bFleets = Road->bFleets;
	S->HaulsDone = GS->HaulsDone;
	S->HaulsLost = GS->HaulsLost;
	for (TActorIterator<ATCLoot> It(W); It; ++It)
	{
		FTCSavedLoot& Q = S->Loot.AddDefaulted_GetRef();
		Q.At = It->GetActorLocation(); Q.Yaw = It->GetActorRotation().Yaw; Q.Content = It->Content; Q.Mission = It->Mission; Q.Look = It->Look;
	}
	for (const ATCRope* R : ATCRope::All(W))
	{
		if (R->CutKind || R->Pending()) continue;
		FTCSavedRope Q;
		auto Put = [&](const FTCRopeEnd& E, uint8& Kind, int32& I, FVector& At, FVector& Out) -> bool
		{
			At = E.At;
			Out = E.Out;
			const ATCNpc* N = Cast<ATCNpc>(E.Actor);
			const int32* O = E.Kind == ETCRopeEnd::Thing ? ObjectAt.Find(E.Actor) : nullptr;
			const int32* V = E.Kind == ETCRopeEnd::Thing ? VehicleAt.Find(E.Actor) : nullptr;
			if (E.Kind == ETCRopeEnd::World) Kind = 0;
			else if (O) { Kind = 1; I = *O; }
			else if (V) { Kind = 2; I = *V; }
			else if (N && N->Home == GS->HQ()) { Kind = 3; I = N->PersonId; At = N->GetActorLocation(); }
			else return false;                                      // Directors and Trollge have slipped the knot by next time
			return true;
		};
		if (!Put(R->A, Q.KindA, Q.A, Q.AtA, Q.OutA) || !Put(R->B, Q.KindB, Q.B, Q.AtB, Q.OutB)) continue;
		Q.Length = R->Length;
		Q.Style = R->Style;
		S->Ropes.Add(Q);
	}
	for (const FTCTroll& T : GS->Trolls->Trolls)
	{
		if (T.Hp <= 0.f) continue;
		FTCSavedTroll& Q = S->Trolls.AddDefaulted_GetRef();
		Q.P = T.P; Q.Phase = uint8(T.Phase); Q.Hp = T.Hp; Q.Timer = T.Timer; Q.State = uint8(T.State); Q.bLoner = T.bLoner;
	}
	for (FConstPlayerControllerIterator It = W->GetPlayerControllerIterator(); It; ++It)
	{
		const ATCCharacter* C = It->Get() ? Cast<ATCCharacter>(It->Get()->GetPawn()) : nullptr;
		if (!C || !It->Get()->PlayerState) continue;
		S->Players.Add(PlayerRecord(C));
	}
	// Directors who are not here right now keep their place
	for (const FTCSavedPlayer& P : GReturning) if (!S->Players.ContainsByPredicate([&](const FTCSavedPlayer& Q) { return Q.Name == P.Name; })) S->Players.Add(P);
	S->Squads = GS->Squads;
	for (FTCSquad& Q : S->Squads) Q.Leader = nullptr;
	S->Missions = GS->Missions;
	S->Log = GS->Log;
	S->Today = GS->Today;
	S->Today.Stage = 0;
	S->Directors = GS->Directors;
	S->Report = GS->Report;
	S->Since = GS->Since;
	S->Ledger.Append(GS->HQ()->Ledger, int32(ETCMoney::Count));
	S->Scores = GS->Scores;
	S->Memory = GS->Memory;
	S->PeakPeople = GS->PeakPeople;
	if (const UTCDuty* D = UTCDuty::Get(W))
	{
		S->NextTrouble = D->NextTrouble;
		S->NextCase = D->NextCase;
		S->bCat = D->bCat;
		S->Cat = D->Cat;
		S->Troy = D->Troy;
		S->TroyDay = D->TroyDay;
		S->TroySince = D->TroySince;
		// a briefing that was going on is not there any more when the world is loaded
		if (S->Offices.Num()) for (FTCPerson& P : S->Offices[0].People) if (D->AtBriefing(P.Id) && P.Order == ETCTask::Hold) P.Order = ETCTask::Idle;
	}
	if (bFresh)
	{
		S->Players.Reset();
		S->Directors.Reset();
		S->Scores.Reset();
		if (S->Offices.Num()) for (FTCPerson& P : S->Offices[0].People) { P.Seen = -1.f; P.Talked = -99.f; }
	}
	const bool bOk = UGameplayStatics::SaveGameToSlot(S, Slot, 0);

	UTCSaveIndex* I = UTCSaveIndex::Get();
	FTCSaveInfo* E = I->Saves.FindByPredicate([&](const FTCSaveInfo& Q) { return Q.Slot == Slot; });
	if (!E) E = &I->Saves.AddDefaulted_GetRef();
	const UTCGameInstance* GI = UTCGameInstance::Get(W);
	E->Slot = Slot;
	if (GI && !GI->WorldName.IsEmpty()) E->Name = GI->WorldName;
	if (E->Name.IsEmpty()) E->Name = Slot;
	E->Day = GS->Day(); E->Population = GS->HQ()->People.Num(); E->Trollge = GS->Trolls->Trolls.Num(); E->Difficulty = GS->Rules.Difficulty; E->bCreative = GS->Rules.bCreative; E->When = FDateTime::Now();
	I->Store();
	UE_LOG(LogTC, Display, TEXT("Saved %s: %d objects, %d Trollge, %d people (%s)"), *Slot, S->Objects.Num(), S->Trolls.Num(), GS->HQ()->People.Num(), bOk ? TEXT("ok") : TEXT("FAILED"));
	return bOk;
}

bool UTCSaveGame::Load(UWorld* W, const FString& Slot, FDateTime* Since)
{
	UTCSaveGame* S = Cast<UTCSaveGame>(UGameplayStatics::LoadGameFromSlot(Slot, 0));
	ATCGameState* GS = W->GetGameState<ATCGameState>();
	if (!S || !GS || S->Offices.Num() == 0) return false;
	GS->Rules = S->Rules;
	GS->SetTotalHours(S->Hours);
	GS->Weather = S->Weather;
	for (const FName& T : S->Techs) GS->GrantTech(T, true);
	GS->CurrentTech = S->CurrentTech;
	GS->TechProgress = S->TechProgress;
	GS->TechQueue = S->TechQueue;
	GS->bAutoResearch = S->bAutoResearch;
	GS->Kills = S->Kills;
	GS->Deaths = S->Deaths;
	GS->PeakTrolls = S->PeakTrolls;
	for (int32 i = 0; i < S->SuperCooldown.Num() && i < 5; ++i) GS->SuperCooldown[i] = S->SuperCooldown[i];
	GS->Log = S->Log;
	GS->Today = S->Today;
	GS->Directors = S->Directors;
	if (UTCDuty* D = UTCDuty::Get(W)) { D->NextTrouble = S->NextTrouble; D->NextCase = S->NextCase; D->bCat = S->bCat; D->Cat = S->Cat; D->Troy = S->Troy; D->TroyDay = S->TroyDay; D->TroySince = S->TroySince; }
	GS->Report = S->Report;
	GS->Since = S->Since;
	GS->Scores = S->Scores;
	GS->Memory = S->Memory;
	GS->PeakPeople = S->PeakPeople;
	UTCCommand* Cmd = UTCCommand::Get(W);
	for (const FTCSavedOffice& Q : S->Offices)
	{
		// offices nobody has ever set foot in get rooms of their own, even in older worlds
		const bool bNew = S->Version < 3 && Q.Index > 0 && Q.People.Num() == 0 && !Q.bRuinSearched;
		ATCOffice* O = W->SpawnActor<ATCOffice>(bNew ? ATCOffice::Footing(Q.At - FVector(0, 0, 20)) : Q.At, FRotator::ZeroRotator);
		O->Index = Q.Index; O->OfficeName = Q.Name; O->Specialty = Q.Spec; O->Type = Q.Type; O->Rooms = Q.Rooms; O->Broken = Q.Broken; O->Stock = Q.Stock; O->Stats = Q.Stats; O->Auto = Q.Auto; O->Relation = Q.Relation; O->bKnown = Q.bKnown; O->Specimens = Q.Specimens; O->People = Q.People; O->NextPerson = Q.NextPerson; O->Layout = Q.Layout; O->Taken = Q.Taken;
		if (bNew)
		{
			O->Layout = FMath::RandRange(1, 999999);
			O->Rooms = TCPlan::Initial(Q.Type, Q.Spec, Q.Index + 1, O->Layout);
		}
		// furniture that was in the way in an older version of the game
		TCPlan::Mend(O->Rooms, TCPlan::FurnishSeed(O->Index), O->Type, O->Layout);
		if (Q.bRuinSearched && Cmd) Cmd->Ruins.Add(Q.Index);
		if (!GS->Offices.Contains(O)) GS->Offices.Add(O);
	}
	for (ATCOffice* O : GS->Offices) if (O && O->Index == 0) for (int32 i = 0; i < S->Ledger.Num() && i < int32(ETCMoney::Count); ++i) O->Ledger[i] = S->Ledger[i];
	GS->Offices.Sort([](const ATCOffice& A, const ATCOffice& B) { return A.Index < B.Index; });
	TArray<TWeakObjectPtr<AActor>> Objects, Cars;
	for (const FTCSavedObject& Q : S->Objects)
	{
		ATCOffice* Of = Q.Base > 0 && GS->Offices.IsValidIndex(Q.Base) && GS->Offices[Q.Base] ? GS->Offices[Q.Base].Get() : GS->HQ();
		ATCBuildable* B = ATCBuildable::Place(W, Q.Id, Q.T, Q.Finish, Of, Q.bLoose, Q.Key, &Q.Kit, Q.State);
		if (B && Q.State && B->Def && B->Def->Func == ETCFunc::Cell) ++Of->SpecOut;
		Objects.Add(B);
		if (B)
		{
			B->HpPct = Q.Hp;
			B->Hp *= Q.Hp / 100.f;
			B->bOn = Q.bOn;
			B->State = Q.State;
		}
	}
	for (const FTCSavedVehicle& Q : S->Vehicles)
	{
		ATCVehicle* V = ATCVehicle::Spawn(W, Q.Id, Q.At, Q.Yaw);
		Cars.Add(V);
		if (V) { V->HpPct = Q.Hp; V->Hp *= Q.Hp; V->Base = Q.Base; V->bForWork = Q.bForWork; V->SetCargo(Q.Cargo); }
	}
	for (const FTCSavedLoot& Q : S->Loot)
	{
		ATCLoot* L = W->SpawnActor<ATCLoot>(Q.At, FRotator(0, Q.Yaw, 0));
		if (L) { L->Content = Q.Content; L->Mission = Q.Mission; L->Look = Q.Look; L->OnRep_Look(); }
	}
	GS->HaulsDone = S->HaulsDone;
	GS->HaulsLost = S->HaulsLost;
	GS->Hauls = S->Hauls;
	for (FTCHaul& H : GS->Hauls) for (FTCHaulCar& C : H.List) C.Car = Cars.IsValidIndex(C.Saved) ? Cast<ATCVehicle>(Cars[C.Saved].Get()) : nullptr;
	if (UTCConvoys* Road = UTCConvoys::Get(W)) { Road->bFleets = S->bFleets; Road->Restore(); }
	if (S->Ropes.Num())
	{
		// inhabitants get their bodies a little later: keep trying until everybody has turned up
		TSharedRef<TArray<FTCSavedRope>> Left = MakeShared<TArray<FTCSavedRope>>(S->Ropes);
		TWeakObjectPtr<UWorld> Ww = W;
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Left, Ww, Objects, Cars, Tries = 0](float) mutable -> bool
		{
			UWorld* World = Ww.Get();
			ATCGameState* G = World ? World->GetGameState<ATCGameState>() : nullptr;
			if (!G || ++Tries > 60) return false;
			for (int32 i = Left->Num() - 1; i >= 0; --i)
			{
				const FTCSavedRope& Q = (*Left)[i];
				bool bGone = false;
				auto Get = [&](uint8 Kind, int32 I, const FVector& At, const FVector& Out, FTCRopeEnd& E) -> bool
				{
					E.At = At;
					E.Out = Out;
					if (Kind == 0) return true;
					if (Kind == 3)
					{
						E.Kind = ETCRopeEnd::Person;
						ATCNpc* Who = nullptr;
						for (const auto& N : G->Npcs) if (N.IsValid() && N->PersonId == I && N->Home == G->HQ() && !N->bDead) Who = N.Get();
						E.Actor = Who;
						E.At = FVector::ZeroVector;
						// whoever was tied up is still where the rope is, not at home in bed
						if (Who && !Who->Vehicle && FVector::DistSquared(Who->GetActorLocation(), At) > 40000.0) Who->SetActorLocation(At);
						return Who != nullptr;
					}
					const TArray<TWeakObjectPtr<AActor>>& L = Kind == 1 ? Objects : Cars;
					E.Kind = ETCRopeEnd::Thing;
					E.Actor = L.IsValidIndex(I) ? L[I].Get() : nullptr;
					if (!E.Actor) bGone = true;
					return E.Actor != nullptr;
				};
				FTCRopeEnd A, B;
				const bool bA = Get(Q.KindA, Q.A, Q.AtA, Q.OutA, A), bB = Get(Q.KindB, Q.B, Q.AtB, Q.OutB, B);
				if (bA && bB) ATCRope::Tie(World, A, B, Q.Length, Q.Style, nullptr);
				if ((bA && bB) || bGone) Left->RemoveAt(i);
			}
			return Left->Num() > 0;
		}), .5f);
	}
	for (const FTCSavedTroll& Q : S->Trolls)
	{
		const int32 I = GS->Trolls->Spawn(FVector(Q.P), ETCPhase(Q.Phase));
		FTCTroll& T = GS->Trolls->Trolls[I];
		T.Hp = FMath::Min(T.MaxHp, Q.Hp);
		T.bLoner = Q.bLoner;
		if (ETCTrollState(Q.State) == ETCTrollState::Reforming || ETCTrollState(Q.State) == ETCTrollState::Mutating) { T.State = ETCTrollState(Q.State); T.Timer = Q.Timer; }
	}
	GS->Trolls->NextRaidHours = S->NextRaid;
	GS->Squads = S->Squads;
	GS->Missions = S->Missions;
	if (Cmd)
	{
		for (const FTCSquad& Q : GS->Squads) Cmd->NextSquad = FMath::Max(Cmd->NextSquad, Q.Id + 1);
		for (const FTCMission& Q : GS->Missions) Cmd->NextMission = FMath::Max(Cmd->NextMission, Q.Id + 1);
	}
	for (FTCSquad& Q : GS->Squads) if (Q.Order == ETCSquadOrder::Follow) Q.Order = ETCSquadOrder::ReturnHome, Q.Anchor = GS->HQ()->ToWorld(FVector(0, 3300, 0));
	GReturning = S->Players;
	GOldBags = S->Version < 2;
	if (Since) *Since = S->Players.Num() ? S->When : FDateTime::MinValue();
	else CatchUp(W, S->When);
	UE_LOG(LogTC, Display, TEXT("Loaded %s: day %d, %d objects, %d Trollge"), *Slot, GS->Day(), S->Objects.Num(), S->Trolls.Num());
	return true;
}

void UTCSaveGame::CatchUp(UWorld* W, const FDateTime& Since)
{
	const ATCGameState* GS = W->GetGameState<ATCGameState>();
	double Gone = (FDateTime::UtcNow() - Since).GetTotalHours(), More = 0.0;
	if (FParse::Value(FCommandLine::Get(), TEXT("-TCAway="), More)) Gone += More;      // tests
	if (GS && GS->Rules.OfflineHours > 0.f && Gone > .05) Away(W, FMath::Min(72.f, float(Gone) * GS->Rules.OfflineHours));
}

/** The staff did not stop when the Directors left. */
void UTCSaveGame::Away(UWorld* W, float H)
{
	ATCGameState* GS = W->GetGameState<ATCGameState>();
	ATCOffice* O = GS->HQ();
	const FTCStock Before = O->Stock;
	const int32 TechsWas = GS->Techs.Num(), PopWas = O->People.Num();
	float Studied = 0.f;
	for (float T = 0.f; T < H; T += 1.f)
	{
		FTCStock D = O->Stats.Rate;
		D[ETCRes::Food] = O->Stats.AvgFood;
		D[ETCRes::Water] = O->Stats.AvgWater;
		for (int32 i = 0; i < 8; ++i) if (D.V[i] < 0) D.V[i] *= .6f;                 // people save when supplies run low
		O->Gain(D, 1.f);
		O->Book(ETCMoney::Work, D[ETCRes::Money]);
		const float Points = FMath::Max(O->Stats.AvgResearch, O->Stats.ResearchRate * .5f) * .8f;
		Studied += Points;
		GS->AddResearch(Points);
		if (FMath::FRand() < .05f && O->Stats.Beds > O->People.Num() && O->Stock[ETCRes::Food] > 100) O->AddPerson(ETCRole::Civilian, false);
		O->Drip(1.f);
	}
	for (FTCRoom& R : O->Rooms) if (R.Built < 1.f) R.Built = FMath::Min(1.f, R.Built + H * .08f);
	for (FTCPerson& P : O->People) { P.Food = FMath::Max(P.Food, 60.f); P.Water = FMath::Max(P.Water, 60.f); P.Energy = FMath::Max(P.Energy, 60.f); P.Health = FMath::Min(100.f, P.Health + H * 2); }
	if (UTCDuty* D = UTCDuty::Get(W)) D->Skip(H);
	GS->SetTotalHours(GS->Hours + H);
	if (UTCConvoys* Road = UTCConvoys::Get(W)) Road->Away(H);
	GS->Alert(ETCAlert::Info, FString::Printf(TEXT("While you were away, %d hours passed: %+d food, %+d water, %+d money, %+d materials, %+d research (finished projects: %d), %+d people."), int32(H), int32(O->Stock[ETCRes::Food] - Before[ETCRes::Food]), int32(O->Stock[ETCRes::Water] - Before[ETCRes::Water]), int32(O->Stock[ETCRes::Money] - Before[ETCRes::Money]), int32(O->Stock[ETCRes::Materials] - Before[ETCRes::Materials]), int32(Studied), GS->Techs.Num() - TechsWas, O->People.Num() - PopWas));
}

void UTCSaveGame::Welcome(ATCCharacter* C)
{
	if (!C || !C->GetPlayerState()) return;
	const FString N = C->GetPlayerState()->GetPlayerName();
	const int32 I = GReturning.IndexOfByPredicate([&](const FTCSavedPlayer& Q) { return Q.Name == N; });
	if (I == INDEX_NONE) return;
	const FTCSavedPlayer P = GReturning[I];
	GReturning.RemoveAt(I);
	C->Health = P.Health; C->Food = P.Food; C->Water = P.Water; C->Sanity = P.Sanity; C->Energy = P.Energy;
	if (P.Weapons.Num())
	{
		C->Bag.Reset();
		for (int32 k = 0; k < P.Weapons.Num(); ++k) { FTCSlot S; S.Id = P.Weapons[k]; S.Mag = int16(P.Mags[k]); S.Spare = int16(P.Spares[k]); C->Bag.Add(S); }
		// worlds from before there was a rope gun
		if (GOldBags && C->Bag.Num() < 9 && !C->Has(TEXT("RopeGun"))) { FTCSlot S; S.Id = TEXT("RopeGun"); C->Bag.Add(S); }
	}
	C->TeleportTo(P.At + FVector(0, 0, 10), FRotator(0, P.Yaw, 0), false, true);
	if (AController* K = C->GetController()) K->SetControlRotation(FRotator(0, P.Yaw, 0));
}
