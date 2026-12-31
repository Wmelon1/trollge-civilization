#include "TCFun.h"
#include "TrollgeCivilization.h"
#include "TCCatalog.h"
#include "TCCharacter.h"
#include "TCCommand.h"
#include "TCDuty.h"
#include "TCGameState.h"
#include "TCNpc.h"
#include "TCOffice.h"
#include "TCProfile.h"
#include "TCTrollge.h"
#include "Engine/World.h"

namespace
{
	FString ReportCount(int32 N, const TCHAR* One, const TCHAR* Many) { return FString::Printf(TEXT("%d %s"), N, N == 1 ? One : Many); }
	/** Names joined like people do it: "a, b and c". */
	FString ReportList(const TArray<FString>& L)
	{
		FString S;
		for (int32 i = 0; i < L.Num(); ++i) S += (i == 0 ? TEXT("") : i == L.Num() - 1 ? TEXT(" and ") : TEXT(", ")) + L[i];
		return S;
	}
	void ReportNews(const ATCGameState* GS, const ATCOffice* HQ, const FTCSnap& Was, TArray<FString>& Out)
	{
		const int32 Died = GS->Deaths - Was.Deaths, Came = HQ->People.Num() - Was.People + Died, Fell = GS->Kills - Was.Kills;
		if (Came > 0) Out.Add(FString::Printf(TEXT("%s found their way to us."), *ReportCount(Came, TEXT("person"), TEXT("people"))));
		if (Died > 0) Out.Add(FString::Printf(TEXT("We lost %s."), *ReportCount(Died, TEXT("person"), TEXT("people"))));
		int32 Raids = 0, Fires = 0;
		for (const FTCAlertMsg& M : GS->Log) if (M.Hours >= Was.Hours)
		{
			Raids += M.Text.StartsWith(TEXT("Alarm!"));
			Fires += M.Text.EndsWith(TEXT("hangs beside every elevator."));
		}
		if (Raids) Out.Add(FString::Printf(TEXT("The alarm went off %s. %s fell."), Raids == 1 ? TEXT("once") : *FString::Printf(TEXT("%d times"), Raids), *ReportCount(Fell, TEXT("Trollge"), TEXT("Trollge"))));
		else if (Fell > 0) Out.Add(FString::Printf(TEXT("%s fell, without any alarm."), *ReportCount(Fell, TEXT("Trollge"), TEXT("Trollge"))));
		if (Fires) Out.Add(FString::Printf(TEXT("%s in the building."), *ReportCount(Fires, TEXT("emergency"), TEXT("emergencies"))));
		TArray<FString> L;
		for (int32 i = FMath::Max(0, Was.Techs); i < GS->Techs.Num() && L.Num() < 4; ++i) if (const FTCTechDef* T = TCCat::Tech(GS->Techs[i])) L.Add(T->Name);
		if (L.Num()) Out.Add(FString::Printf(TEXT("Research finished: %s."), *ReportList(L)));
		L.Reset();
		for (const FTCRoom& R : HQ->Rooms) if (R.Built >= 1.f && R.Type != ETCRoom::Corridor && !Was.Rooms.Contains(R.Id) && L.Num() < 4) L.Add(FString(TC::RoomName(R.Type)).ToLower());
		if (L.Num()) Out.Add(FString::Printf(TEXT("New in the building: %s."), *ReportList(L)));
		const int32 Done = GS->HaulsDone - Was.Hauls, Lost = GS->HaulsLost - Was.Lost;
		if (Done > 0 || Lost > 0) Out.Add(FString::Printf(TEXT("%s arrived somewhere%s."), *ReportCount(Done, TEXT("transport"), TEXT("transports")), Lost > 0 ? *FString::Printf(TEXT(", %d did not"), Lost) : TEXT("")));
		L.Reset();
		for (ETCRes R : {ETCRes::Money, ETCRes::Food, ETCRes::Water, ETCRes::Materials, ETCRes::Ammo})
		{
			const float D = HQ->Stock[R] - Was.Stock[R];
			if (FMath::Abs(D) >= 15.f) L.Add(FString::Printf(TEXT("%s%s %s"), D > 0 ? TEXT("+") : TEXT("-"), *TC::Num(FMath::Abs(D)), *FString(TC::ResName(R)).ToLower()));
		}
		if (L.Num()) Out.Add(FString::Printf(TEXT("In store since yesterday: %s."), *ReportList(L)));
		if (Out.Num() == 0) Out.Add(TEXT("Nothing happened. Nobody can remember when that was the last time."));
	}

	/** Hours until it is gone, or a negative number. */
	float ReportLeft(const ATCOffice* HQ, ETCRes R, float& Rate)
	{
		Rate = R == ETCRes::Food ? HQ->Stats.AvgFood : R == ETCRes::Water ? HQ->Stats.AvgWater : HQ->Stats.Rate[R];
		return Rate < -.05f ? HQ->Stock[R] / -Rate : -1.f;
	}
	void ReportLow(const ATCOffice* HQ, TArray<FTCLow>& Out)
	{
		for (ETCRes R : {ETCRes::Food, ETCRes::Water, ETCRes::Medicine, ETCRes::Materials, ETCRes::Ammo, ETCRes::Money})
		{
			FTCLow L;
			L.Hours = ReportLeft(HQ, R, L.Rate);
			L.What = TC::ResName(R);
			if (L.Hours >= 0.f && L.Hours < 24.f * 14.f) Out.Add(L);
		}
		const int32 Beds = HQ->Stats.Beds - HQ->People.Num();
		if (HQ->Auto.bRecruit && Beds < 48) { FTCLow L; L.What = TEXT("Free beds"); L.Hours = FMath::Max(0, Beds) * 2.f; L.Rate = -.5f; Out.Add(L); }
		if (HQ->Stats.PowerMake < HQ->Stats.PowerUse) { FTCLow L; L.What = TEXT("Power"); L.Rate = HQ->Stats.PowerMake - HQ->Stats.PowerUse; L.Hours = HQ->Stock[ETCRes::Power] / FMath::Max(.1f, -L.Rate); Out.Add(L); }
		Out.Sort([](const FTCLow& A, const FTCLow& B) { return A.Hours < B.Hours; });
		if (Out.Num() > 4) Out.SetNum(4);
	}

	void ReportTips(ATCGameState* GS, ATCOffice* HQ, TArray<FTCTip>& Out)
	{
		TArray<TPair<float, FTCTip>> L;
		auto Add = [&](float Weight, const FTCTip& T) { if (Weight > 0.f) L.Add({Weight, T}); };
		const int32 Pop = HQ->People.Num(), Free = HQ->CountRole(ETCRole::Civilian);
		auto Roles = [&](float Weight, ETCRole R, int32 N, const FString& Why)
		{
			N = FMath::Min(N, Free);
			if (N <= 0) return;
			FTCTip T;
			T.Kind = ETCTip::Roles; T.Role = R; T.N = N; T.Why = Why;
			T.Text = FString::Printf(TEXT("Make %d %s %s"), N, N == 1 ? TEXT("civilian a") : TEXT("civilians"), *(FString(R == ETCRole::Manager ? TEXT("manager") : TC::RoleName(R)).ToLower() + (N == 1 ? TEXT("") : TEXT("s"))));
			Add(Weight, T);
		};
		auto Room = [&](float Weight, ETCRoom R, const FString& Why)
		{
			const FTCRoomDef* D = TCCat::Room(R);
			if (!D || !GS->HasTech(D->Tech) || HQ->Rooms.ContainsByPredicate([R](const FTCRoom& Q) { return Q.Type == R && Q.Built < 1.f; })) return;
			FTCRoom Q;
			Q.Type = R; Q.W = int8(FMath::Max(3, D->MinW)); Q.H = int8(FMath::Max(2, D->MinH)); Q.Floor = -1;
			if (!HQ->Stock.Covers(HQ->RoomCost(Q))) Weight *= .5f;
			FTCTip T;
			T.Kind = ETCTip::Room; T.Room = R; T.Why = Why;
			T.Text = FString::Printf(TEXT("Order a %s"), *FString(D ? TC::RoomName(R) : TEXT("")).ToLower());
			Add(Weight, T);
		};
		auto Tech = [&](float Weight, const TCHAR* Goal, const FString& Why)
		{
			const FName F = GS->FirstStep(Goal);
			const FTCTechDef* D = F.IsNone() ? nullptr : TCCat::Tech(F);
			if (!D || GS->CurrentTech == F || GS->TechQueue.Contains(F)) return;
			FTCTip T;
			T.Kind = ETCTip::Research; T.Tech = F; T.Why = Why;
			T.Text = FString::Printf(TEXT("Research %s next"), D->Name);
			Add(Weight, T);
		};
		auto Buy = [&](float Weight, ETCRes R, float N, const FString& Why)
		{
			FString No;
			const UTCCommand* C = UTCCommand::Get(GS);
			if (!C || !C->CanRadio(No)) return;
			const ATCOffice* Best = nullptr;
			for (const ATCOffice* O : GS->Offices) if (O && !O->IsHQ() && O->bKnown && O->Stats.Pop > 0 && O->Stock[R] > N * 3.f && (!Best || O->Relation > Best->Relation)) Best = O;
			if (!Best) return;
			FTCTip T;
			T.Kind = ETCTip::Buy; T.Res = R; T.Office = Best->Index; T.N = int32(N); T.Why = Why;
			T.Text = FString::Printf(TEXT("Buy %.0f %s from %s"), N, *FString(TC::ResName(R)).ToLower(), *Best->OfficeName);
			Add(Weight, T);
		};
		float Rate;
		const float Food = ReportLeft(HQ, ETCRes::Food, Rate), FoodRate = Rate, Water = ReportLeft(HQ, ETCRes::Water, Rate);
		if (Food >= 0.f && Food < 200.f)
		{
			const FString Why = FString::Printf(TEXT("We eat %.1f more than we grow, every hour."), -FoodRate);
			Roles(200.f - Food, ETCRole::Farmer, FMath::Clamp(FMath::CeilToInt32(-FoodRate / 4.f), 1, 6), Why);
			Tech(150.f - Food, TEXT("life_hydro"), Why);
			if (GS->HasTech(TEXT("life_hydro"))) Room(190.f - Food, ETCRoom::Hydroponics, Why);
			Buy(120.f - Food, ETCRes::Food, 150.f, Why);
		}
		if (Water >= 0.f && Water < 200.f)
		{
			const FString Why = FString::Printf(TEXT("The tanks last for %s."), *ReportCount(FMath::RoundToInt32(Water), TEXT("more hour"), TEXT("more hours")));
			if (GS->HasTech(TEXT("life_water"))) Room(210.f - Water, ETCRoom::WaterPlant, Why);
			else Tech(210.f - Water, TEXT("life_water"), Why);
			Buy(130.f - Water, ETCRes::Water, 150.f, Why);
		}
		const int32 Beds = HQ->Stats.Beds - Pop;
		if (Beds < 24) Room(170.f - Beds * 5.f, ETCRoom::Dormitory, Beds <= 0 ? FString(TEXT("Every bed is taken. Newcomers are turned away.")) : FString::Printf(TEXT("%d beds are free, and somebody comes every two hours."), Beds));
		if (HQ->Stats.PowerMake < HQ->Stats.PowerUse * 1.05f)
		{
			if (GS->HasTech(TEXT("eng_wind"))) Room(180.f, ETCRoom::PowerPlant, TEXT("We use more power than we make."));
			else Tech(180.f, TEXT("eng_wind"), TEXT("We use more power than we make."));
		}
		if (HQ->Stats.Condition < 80.f) Roles(230.f - HQ->Stats.Condition * 2.f, ETCRole::Engineer, 2, FString::Printf(TEXT("The building is at %.0f %%."), HQ->Stats.Condition));
		if (HQ->Stock[ETCRes::Medicine] < 25.f) { Roles(95.f, ETCRole::Doctor, 1, TEXT("Hardly any medicine is left, and doctors make it.")); Buy(100.f, ETCRes::Medicine, 25.f, TEXT("Hardly any medicine is left.")); }
		if (HQ->Stock[ETCRes::Materials] < 60.f) { Roles(105.f, ETCRole::Engineer, 2, TEXT("Without materials nothing gets built or mended.")); Buy(110.f, ETCRes::Materials, 120.f, TEXT("Without materials nothing gets built or mended.")); }
		const int32 Arms = HQ->CountRole(ETCRole::Guard) + HQ->CountRole(ETCRole::Soldier);
		if (Arms < Pop / 4) Roles(80.f + GS->Threat * 60.f, GS->Threat > .3f ? ETCRole::Soldier : ETCRole::Guard, FMath::Clamp(Pop / 4 - Arms, 1, 5), FString::Printf(TEXT("%d people with weapons watch over %d."), Arms, Pop));
		if (HQ->Stats.Rate[ETCRes::Money] < 6.f || HQ->Stock[ETCRes::Money] < 300.f) Roles(75.f, ETCRole::Manager, 2, TEXT("Money is tight, and managers bring in the most."));
		if (HQ->Stats.Sanity < 55.f) Room(120.f - HQ->Stats.Sanity, ETCRoom::Recreation, TEXT("People are worn out. A pool table does wonders."));
		if (GS->CurrentTech.IsNone())
		{
			const FName F = GS->StaffChoice();
			if (!F.IsNone()) Tech(85.f, *F.ToString(), TEXT("The labs have nothing to do."));
		}
		if (Free > Pop / 5) Roles(40.f, ETCRole::Researcher, FMath::Clamp(Free / 4, 1, 4), FString::Printf(TEXT("%d civilians are waiting for something useful to do."), Free));
		{
			// when all is well: the day itself
			FTCTip T;
			T.Kind = ETCTip::Brief;
			T.Text = TEXT("Hold the morning briefing");
			T.Why = TEXT("Until 12:00, at the long table in the Meeting Room.");
			if (GS->Today.Day != GS->Day()) Add(30.f, T);
		}
		Tech(20.f, TEXT("wpn_ap"), TEXT("They get tougher every day."));
		Tech(18.f, TEXT("def_minigun"), TEXT("The next raid is a matter of time."));
		Tech(16.f, TEXT("bio_vaccine"), TEXT("Our dead should stay dead."));
		Room(12.f, ETCRoom::Range, TEXT("Nobody complains about too much practice."));
		L.Sort([](const TPair<float, FTCTip>& A, const TPair<float, FTCTip>& B) { return A.Key > B.Key; });
		for (const auto& Q : L)
		{
			// three different things, not the same one three times
			const FTCTip& T = Q.Value;
			if (Out.ContainsByPredicate([&](const FTCTip& X) { return X.Why == T.Why || (X.Kind == T.Kind && X.Kind == ETCTip::Roles && X.Role == T.Role) || (X.Kind == T.Kind && X.Kind == ETCTip::Room && X.Room == T.Room); })) continue;
			Out.Add(T);
			if (Out.Num() == 3) break;
		}
	}
}

const TCHAR* TCReport::CashName(ETCMoney K)
{
	static const TCHAR* const N[] = {TEXT("The staff's work, minus upkeep"), TEXT("Your shifts at the desk"), TEXT("Sold to other offices"), TEXT("Missions"), TEXT("Rooms the staff ordered"), TEXT("Rooms you ordered"), TEXT("Machines and guns by the staff"), TEXT("Things you built"), TEXT("Vehicles"), TEXT("Bought from other offices"), TEXT("Soldier Lab"), TEXT("Everything else")};
	return N[FMath::Min(int32(K), int32(ETCMoney::Other))];
}

void TCReport::Remember(ATCGameState* GS)
{
	ATCOffice* HQ = GS->HQ();
	for (float& V : HQ->Ledger) V = 0.f;
	FTCSnap& S = GS->Since;
	S.Hours = GS->Hours;
	S.Stock = HQ->Stock;
	S.People = HQ->People.Num();
	S.Deaths = GS->Deaths;
	S.Kills = GS->Kills;
	S.Techs = GS->Techs.Num();
	S.Hauls = GS->HaulsDone;
	S.Lost = GS->HaulsLost;
	S.Rooms.Reset();
	for (const FTCRoom& R : HQ->Rooms) if (R.Built >= 1.f) S.Rooms.Add(R.Id);
}

void TCReport::Tick(ATCGameState* GS, bool bNow)
{
	ATCOffice* HQ = GS->HQ();
	if (!HQ || !HQ->IsReady()) return;
	if (GS->Since.Hours < 0.f || GS->Since.Hours > GS->Hours) { Remember(GS); if (!bNow) return; }
	if (!bNow && (GS->Report.Day == GS->Day() || GS->HourOfDay() < 6.f || GS->Hours - GS->Since.Hours < 8.f)) return;
	FTCReport R;
	R.Day = GS->Day();
	ReportNews(GS, HQ, GS->Since, R.News);
	ReportLow(HQ, R.Low);
	// the accounts always add up: whatever has no line of its own is "everything else"
	R.CashSum = HQ->Stock[ETCRes::Money] - GS->Since.Stock[ETCRes::Money];
	HQ->Ledger[int32(ETCMoney::Other)] = R.CashSum;
	for (int32 i = 0; i < int32(ETCMoney::Other); ++i) HQ->Ledger[int32(ETCMoney::Other)] -= HQ->Ledger[i];
	for (int32 i = 0; i < int32(ETCMoney::Count); ++i) if (FMath::Abs(HQ->Ledger[i]) >= 1.f) { FTCCash C; C.What = ETCMoney(i); C.Amount = HQ->Ledger[i]; R.Cash.Add(C); }
	R.Cash.Sort([](const FTCCash& A, const FTCCash& B) { return A.Amount > B.Amount; });
	ReportTips(GS, HQ, R.Tips);
	static const TCHAR* const Last[] = {TEXT("The coffee machine has been repaired. It now only does tea."), TEXT("Lost and found: one left boot, one right boot, not a pair."), TEXT("Somebody drew a smile on the notice board. Nobody admits it."), TEXT("Lunch: beans. Dinner: a surprise. It is beans."), TEXT("The night shift reports humming in the basement. It was the night shift."),
		TEXT("Please stop feeding the printer."), TEXT("Reminder: the war table is not a table for lunch."), TEXT("The suggestion box was emptied. It contained a suggestion box."), TEXT("The elevator music has been replaced by silence. Complaints have doubled.")};
	R.Last = Last[FMath::RandRange(0, UE_ARRAY_COUNT(Last) - 1)];
	if (UTCDuty* D = UTCDuty::Get(GS)) D->ReportExtras(R);
	GS->Report = R;
	Remember(GS);
	GS->Alert(ETCAlert::Info, TEXT("The morning report is on your desk."));
	GS->ForceNetUpdate();
	UE_LOG(LogTC, Display, TEXT("Morning report, day %d: %d news, %d low, %d suggestions"), R.Day, R.News.Num(), R.Low.Num(), R.Tips.Num());
}

FString TCReport::Do(ATCCharacter* By, int32 I)
{
	ATCGameState* GS = ATCGameState::Get(By);
	ATCOffice* HQ = GS ? GS->HQ() : nullptr;
	if (!HQ || !GS->Report.Tips.IsValidIndex(I)) return FString();
	FTCTip& T = GS->Report.Tips[I];
	if (T.bDone) return TEXT("That has been done already.");
	FString Say;
	bool b = false;
	switch (T.Kind)
	{
	case ETCTip::Roles:
	{
		TArray<int32> Ids;
		for (const FTCPerson& P : HQ->People) if (P.Role == ETCRole::Civilian && !P.Lab && !P.Squad && !P.bRoad && Ids.Num() < T.N) Ids.Add(P.Id);
		for (int32 Id : Ids) HQ->Assign(Id, T.Role);
		b = Ids.Num() > 0;
		Say = b ? FString::Printf(TEXT("%d of our civilians start as %s today."), Ids.Num(), *(FString(TC::RoleName(T.Role)).ToLower() + (Ids.Num() == 1 ? TEXT("") : TEXT("s")))) : FString(TEXT("Everybody already has a job."));
		break;
	}
	case ETCTip::Room:
	{
		const FTCRoomDef* D = TCCat::Room(T.Room);
		FTCRoom R;
		FString Why;
		if (D && HQ->AutoPlace(T.Room, FMath::Max(3, D->MinW), FMath::Max(2, D->MinH), R)) b = HQ->AddRoom(R, false, Why);
		else Why = TEXT("There is no space for it. Dig another basement first.");
		Say = b ? FString::Printf(TEXT("One %s, basement %d. We start now."), *FString(TC::RoomName(T.Room)).ToLower(), -R.Floor) : Why;
		break;
	}
	case ETCTip::Research:
		GS->QueueTech(T.Tech, true);
		b = GS->CurrentTech == T.Tech || GS->TechQueue.Contains(T.Tech);
		Say = b ? TEXT("The labs are on it.") : TEXT("The labs can't start that right now.");
		break;
	case ETCTip::Buy:
		if (UTCCommand* C = UTCCommand::Get(GS))
		{
			const int32 Was = GS->Hauls.Num();
			Say = C->Radio(T.Office, ETCRadio::Buy, T.Res, float(T.N), By);
			b = GS->Hauls.Num() > Was;
		}
		break;
	default:
		Say = TEXT("They wait for you at the long table in the Meeting Room.");
		b = true;
		break;
	}
	if (b)
	{
		T.bDone = true;
		GS->ForceNetUpdate();
		if (T.Kind != ETCTip::Brief) TCAwards::Give(By, TEXT("Report"));
	}
	return Say;
}

// ================================================================== lists of the best
const TCHAR* TCScores::Name(ETCGame G)
{
	static const TCHAR* const N[] = {TEXT("Troll Attack"), TEXT("Pool, balls in a row"), TEXT("Shooting range")};
	return N[FMath::Min(int32(G), 2)];
}

TArray<FTCScore> TCScores::Top(const ATCGameState* GS, ETCGame G)
{
	TArray<FTCScore> L;
	if (GS) for (const FTCScore& S : GS->Scores) if (S.Game == G) L.Add(S);
	L.StableSort([](const FTCScore& A, const FTCScore& B) { return A.Points > B.Points; });
	return L;
}

int32 TCScores::Enter(ATCGameState* GS, ETCGame G, const FString& Name, int32 Points)
{
	if (Points <= 0 || Name.IsEmpty()) return 0;
	// everybody stands on a list once, with the best result
	const int32 Mine = GS->Scores.IndexOfByPredicate([&](const FTCScore& S) { return S.Game == G && S.Name == Name; });
	if (Mine != INDEX_NONE && GS->Scores[Mine].Points >= Points) return 0;
	if (Mine != INDEX_NONE) GS->Scores.RemoveAt(Mine);
	FTCScore S;
	S.Game = G; S.Name = Name; S.Points = Points;
	GS->Scores.Add(S);
	TArray<FTCScore> L = Top(GS, G);
	const int32 At = L.IndexOfByPredicate([&](const FTCScore& Q) { return Q.Name == Name; }) + 1;
	while (L.Num() > 5) { const FTCScore Last = L.Pop(); GS->Scores.RemoveAll([&](const FTCScore& Q) { return Q.Game == G && Q.Name == Last.Name; }); }
	if (At == 1) GS->Alert(ETCAlert::Good, FString::Printf(TEXT("New high score in %s: %s with %s."), TCScores::Name(G), *Name, *TC::Num(Points)));
	GS->ForceNetUpdate();
	return At <= 5 ? At : 0;
}
