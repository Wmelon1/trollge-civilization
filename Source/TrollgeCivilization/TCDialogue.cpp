#include "TCDialogue.h"
#include "TCCatalog.h"
#include "TCCharacter.h"
#include "TCCommand.h"
#include "TCConvoy.h"
#include "TCDuty.h"
#include "TCGameState.h"
#include "TCLab.h"
#include "TCNpc.h"
#include "TCOffice.h"
#include "TCPlayerController.h"
#include "TCTerrain.h"
#include "TCTrollge.h"
#include "TCVehicle.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "GameFramework/PlayerState.h"

namespace
{
	/** Finds whole words: "eat" is not in "threat". Longer words also match their endings (research -> researching). */
	bool Has(const FString& T, const TCHAR* X)
	{
		const int32 L = FCString::Strlen(X);
		for (int32 At = 0; (At = T.Find(X, ESearchCase::IgnoreCase, ESearchDir::FromStart, At)) != INDEX_NONE; ++At)
		{
			if (At > 0 && FChar::IsAlpha(T[At - 1])) continue;
			const int32 E = At + L;
			if (E >= T.Len() || !FChar::IsAlpha(T[E]) || L > 4) return true;
			if (T[E] == TEXT('s') && (E + 1 >= T.Len() || !FChar::IsAlpha(T[E + 1]))) return true;
		}
		return false;
	}
	bool Any(const FString& T, std::initializer_list<const TCHAR*> W)
	{
		for (const TCHAR* X : W) if (Has(T, X)) return true;
		return false;
	}
	/** "send three soldiers", "make 5 farmers" */
	int32 CountIn(const FString& T, int32 Default)
	{
		static const TCHAR* const N[] = {TEXT("one"), TEXT("two"), TEXT("three"), TEXT("four"), TEXT("five"), TEXT("six"), TEXT("seven"), TEXT("eight"), TEXT("nine"), TEXT("ten"), TEXT("eleven"), TEXT("twelve")};
		for (int32 i = 0; i < T.Len(); ++i) if (FChar::IsDigit(T[i]) && (i == 0 || !FChar::IsAlpha(T[i - 1]))) return FMath::Clamp(FCString::Atoi(*T + i), 1, 60);
		for (int32 i = 11; i >= 0; --i) if (Has(T, N[i])) return i + 1;
		if (Any(T, {TEXT("a dozen")})) return 12;
		if (Any(T, {TEXT("a few"), TEXT("some")})) return 3;
		if (Any(T, {TEXT("all"), TEXT("every"), TEXT("everyone")})) return 60;
		return Default;
	}
	template <int32 N>
	FString Pick(const TCHAR* const (&L)[N]) { return L[FMath::RandRange(0, N - 1)]; }

	ETCRoom RoomIn(const FString& T)
	{
		struct K { const TCHAR* W; ETCRoom R; };
		static const K L[] = {{TEXT("director's office"), ETCRoom::Director}, {TEXT("my office"), ETCRoom::Director}, {TEXT("private office"), ETCRoom::Director}, {TEXT("lobby"), ETCRoom::Lobby}, {TEXT("entrance"), ETCRoom::Lobby}, {TEXT("cafeteria"), ETCRoom::Cafeteria}, {TEXT("kitchen"), ETCRoom::Cafeteria}, {TEXT("canteen"), ETCRoom::Cafeteria}, {TEXT("superweapon"), ETCRoom::SuperweaponLab}, {TEXT("soldier lab"), ETCRoom::SoldierLab}, {TEXT("laborator"), ETCRoom::Lab}, {TEXT("shooting range"), ETCRoom::Range}, {TEXT("firing range"), ETCRoom::Range}, {TEXT("lab"), ETCRoom::Lab}, {TEXT("infirmary"), ETCRoom::Infirmary}, {TEXT("hospital"), ETCRoom::Infirmary}, {TEXT("medbay"), ETCRoom::Infirmary}, {TEXT("barracks"), ETCRoom::Barracks}, {TEXT("dormitor"), ETCRoom::Dormitory}, {TEXT("dorm"), ETCRoom::Dormitory}, {TEXT("sleeping room"), ETCRoom::Dormitory}, {TEXT("bedroom"), ETCRoom::Dormitory}, {TEXT("armory"), ETCRoom::Armory}, {TEXT("armoury"), ETCRoom::Armory}, {TEXT("storage"), ETCRoom::Storage}, {TEXT("warehouse"), ETCRoom::Storage}, {TEXT("radio"), ETCRoom::Radio}, {TEXT("workshop"), ETCRoom::Workshop}, {TEXT("recreation"), ETCRoom::Recreation}, {TEXT("rec room"), ETCRoom::Recreation}, {TEXT("server"), ETCRoom::ServerRoom}, {TEXT("containment"), ETCRoom::Containment}, {TEXT("cell"), ETCRoom::Containment}, {TEXT("hydroponic"), ETCRoom::Hydroponics}, {TEXT("power plant"), ETCRoom::PowerPlant}, {TEXT("generator room"), ETCRoom::PowerPlant}, {TEXT("water plant"), ETCRoom::WaterPlant}, {TEXT("bunker"), ETCRoom::Bunker}, {TEXT("shelter"), ETCRoom::Bunker}, {TEXT("counsel"), ETCRoom::Counseling}, {TEXT("garage"), ETCRoom::Garage}, {TEXT("command"), ETCRoom::Command}, {TEXT("war room"), ETCRoom::Command}, {TEXT("meeting"), ETCRoom::Meeting}, {TEXT("restroom"), ETCRoom::Restroom}, {TEXT("toilet"), ETCRoom::Restroom}, {TEXT("bathroom"), ETCRoom::Restroom}, {TEXT("office"), ETCRoom::OpenOffice}, {TEXT("corridor"), ETCRoom::Corridor}, {TEXT("hallway"), ETCRoom::Corridor}};
		for (const K& X : L) if (Has(T, X.W)) return X.R;
		return ETCRoom::None;
	}
	bool RoleIn(const FString& T, ETCRole& R)
	{
		struct K { const TCHAR* W; ETCRole R; };
		static const K L[] = {{TEXT("research"), ETCRole::Researcher}, {TEXT("scientist"), ETCRole::Researcher}, {TEXT("doctor"), ETCRole::Doctor}, {TEXT("medic"), ETCRole::Doctor}, {TEXT("nurse"), ETCRole::Doctor}, {TEXT("military director"), ETCRole::MilitaryDirector}, {TEXT("commander"), ETCRole::MilitaryDirector}, {TEXT("manager"), ETCRole::Manager}, {TEXT("guard"), ETCRole::Guard}, {TEXT("security"), ETCRole::Guard}, {TEXT("soldier"), ETCRole::Soldier}, {TEXT("fighter"), ETCRole::Soldier}, {TEXT("engineer"), ETCRole::Engineer}, {TEXT("mechanic"), ETCRole::Engineer}, {TEXT("builder"), ETCRole::Engineer}, {TEXT("farmer"), ETCRole::Farmer}, {TEXT("gardener"), ETCRole::Farmer}, {TEXT("cook"), ETCRole::Cook}, {TEXT("chef"), ETCRole::Cook}, {TEXT("radio"), ETCRole::RadioOperator}, {TEXT("counselor"), ETCRole::Counselor}, {TEXT("therapist"), ETCRole::Counselor}, {TEXT("civilian"), ETCRole::Civilian}};
		for (const K& X : L) if (Has(T, X.W)) { R = X.R; return true; }
		return false;
	}
	FString Mood(const FTCPerson& P)
	{
		if (P.Health < 40) return TEXT("I am hurt, Director. Badly.");
		if (P.Water < 25) return TEXT("Thirsty. So thirsty.");
		if (P.Food < 25) return TEXT("Hungry. My hands are shaking.");
		if (P.Energy < 20) return TEXT("I could fall asleep standing.");
		if (P.Sanity < 25) return TEXT("It's behind the walls. You hear it too, don't you?");
		if (P.Sanity < 45) return TEXT("Holding on. Somehow.");
		if (P.Sanity > 78) return TEXT("Honestly? Good. Better than I have any right to be.");
		return TEXT("I'm all right. One day at a time.");
	}
	FString Greeting(ATCNpc* N, const FTCPerson& P, const ATCGameState* GS)
	{
		if (GS->HQ() && GS->HQ()->bAlarm && !TC::IsCombatRole(P.Role)) return TEXT("Director! They're here, what do we do?");
		if (P.Sanity < 25) return TEXT("Oh. You're real. Good. You are real, aren't you?");
		if (P.Trust < .25f) return TEXT("What do you want?");
		switch (P.Role)
		{
		case ETCRole::Researcher: { static const TCHAR* const L[] = {TEXT("Director. Mind the samples, they notice movement."), TEXT("Perfect timing. Look at this, it is folding itself."), TEXT("We are close to something. Or something is close to us.")}; return Pick(L); }
		case ETCRole::Doctor: { static const TCHAR* const L[] = {TEXT("Sit down, tell me where it hurts."), TEXT("Director. You look tired. That was not a question."), TEXT("If you are bleeding, please do it over there.")}; return Pick(L); }
		case ETCRole::Guard: { static const TCHAR* const L[] = {TEXT("Director. All doors accounted for."), TEXT("Quiet shift so far. I don't trust it."), TEXT("Need something opened? Or closed?")}; return Pick(L); }
		case ETCRole::Soldier: { static const TCHAR* const L[] = {TEXT("Director on deck. Orders?"), TEXT("Rifle's clean, boots are not. What do you need?"), TEXT("Point me at them.")}; return Pick(L); }
		case ETCRole::Supersoldier: return TEXT("Ready. I am always ready now.");
		case ETCRole::MilitaryDirector: { static const TCHAR* const L[] = {TEXT("Director. The map does not look better today."), TEXT("Good, you're here. Let's talk positions."), TEXT("Three things win this: walls, discipline and coffee.")}; return Pick(L); }
		case ETCRole::Manager: { static const TCHAR* const L[] = {TEXT("Director! I have figures. You won't love them."), TEXT("The office runs, more or less on schedule."), TEXT("Before you ask: yes, it is in the spreadsheet.")}; return Pick(L); }
		case ETCRole::Engineer: { static const TCHAR* const L[] = {TEXT("If it broke, I already know. If it's new, show me."), TEXT("Careful, that wire is live. Probably."), TEXT("Need something built, Director?")}; return Pick(L); }
		case ETCRole::Farmer: { static const TCHAR* const L[] = {TEXT("Morning, Director. The beans say hello."), TEXT("Want a tomato? First one's free."), TEXT("Soil doesn't panic. I try to learn from it.")}; return Pick(L); }
		case ETCRole::Cook: { static const TCHAR* const L[] = {TEXT("You're too thin. Sit."), TEXT("Today it's stew. Don't ask what kind."), TEXT("Kitchen's open. Kitchen's always open.")}; return Pick(L); }
		case ETCRole::RadioOperator: { static const TCHAR* const L[] = {TEXT("Shh. Wait. ...no, just static."), TEXT("Director, want me to raise somebody?"), TEXT("I heard a voice on channel nine. It was laughing.")}; return Pick(L); }
		case ETCRole::Counselor: { static const TCHAR* const L[] = {TEXT("Come in. How are you sleeping?"), TEXT("You carry a lot, Director. Put some of it down here."), TEXT("Tea? It's mostly hot water, but it's warm.")}; return Pick(L); }
		default: { static const TCHAR* const L[] = {TEXT("Oh! Director. Hello."), TEXT("Is there something I can do? Anything?"), TEXT("Nice to see you. Nice to see anyone, really."), TEXT("Hi. Is it safe today?")}; return Pick(L); }
		}
	}
	FString Lore(const FString& T, const ATCGameState* GS)
	{
		if (Any(T, {TEXT("phase 4"), TEXT("phase four"), TEXT("tangle"), TEXT("mess"), TEXT("giant"), TEXT("big one")})) return TEXT("Phase four. When a reformed one dies again it does not stay down: it tangles into something three times our height. It jumps over walls. Bring explosives, or do not bring anyone.");
		if (Any(T, {TEXT("phase 3"), TEXT("phase three"), TEXT("reform")})) return TEXT("Phase three is a dead one that got up again. Slow, calm, almost sad. Leave it alone or contain it. Kill it and you get phase four.");
		if (Any(T, {TEXT("phase 2"), TEXT("phase two"), TEXT("hostile")})) return TEXT("Phase two is the one that runs at you. The grin gets wider. When it dies it folds together, and a while later phase three stands up in the same spot.");
		if (Any(T, {TEXT("phase 1"), TEXT("phase one"), TEXT("docile")})) return TEXT("Phase one just walks and stares. It never attacks on its own. Hurt one, or let the hive call it, and it turns.");
		return FString::Printf(TEXT("There are about %d of them out there now. They walk in herds, follow our lights at night and gather before a raid. Shoot the hostile ones, leave the slow ones alone, burn what you can."), GS->TotalTrolls());
	}
	FString Report(ATCOffice* O, const ATCGameState* GS)
	{
		const FTCOfficeStats& S = O->Stats;
		if (O->bAlarm) return TEXT("We are under attack. Everything else can wait.");
		if (S.PowerRatio < .95f) return FString::Printf(TEXT("Power. We make %.0f kilowatts and need %.0f. Generators or solar, please."), S.PowerMake, S.PowerUse);
		if (O->Stock[ETCRes::Water] < S.Pop * 2.f) return TEXT("Water. We have a day left at best. Purifiers or rain collectors on the roof.");
		if (O->Stock[ETCRes::Food] < S.Pop * 3.f) return TEXT("Food. The shelves are nearly empty. Greenhouses, farm plots, or trade for it.");
		if (S.Condition < 55.f) return FString::Printf(TEXT("The building itself. It is down to %d percent. More engineers, more materials."), int32(S.Condition));
		if (S.Beds < S.Pop) return FString::Printf(TEXT("Beds. %d people, %d beds. People are sleeping in chairs."), S.Pop, S.Beds);
		if (O->Stock[ETCRes::Medicine] < 15) return TEXT("Medicine. A handful of doses left.");
		if (S.Sanity < 45) return TEXT("Morale. People are close to breaking. Recreation, counselors, better food.");
		if (S.Rate[ETCRes::Food] < 0 || S.Rate[ETCRes::Water] < 0) return FString::Printf(TEXT("We eat more than we make: food %+.1f and water %+.1f an hour. Not urgent yet, but it will be."), S.Rate[ETCRes::Food], S.Rate[ETCRes::Water]);
		if (O->CountRole(ETCRole::Soldier) + O->CountRole(ETCRole::Guard) < S.Pop / 4) return TEXT("Defense. Too few people with rifles for a building this size.");
		return FString::Printf(TEXT("For once: nothing. %d people, all fed, lights on, building at %d percent. Enjoy the minute."), S.Pop, int32(S.Condition));
	}
	void DefaultOptions(const FTCPerson& P, const ATCGameState* GS, TArray<FString>& O)
	{
		if (FString No; (P.Role == ETCRole::Manager || P.Role == ETCRole::MilitaryDirector) && UTCDuty::BriefingOpen(GS, No)) O.Add(TEXT("Hold the morning briefing"));
		if (P.Role == ETCRole::Manager) O.Append({TEXT("What do we need most?"), TEXT("Build a dormitory")});
		if (P.Role == ETCRole::Engineer) O.Append({TEXT("Build a storage"), TEXT("How is the building?")});
		if (P.Role == ETCRole::Researcher) O.Append({TEXT("What are you researching?"), TEXT("Tell me about the Trollge")});
		if (P.Role == ETCRole::Doctor) O.Append({TEXT("Heal me"), TEXT("Any wounded?")});
		if (P.Role == ETCRole::MilitaryDirector) O.Append({TEXT("Threat report"), TEXT("Gather a squad for me"), TEXT("Sound the alarm")});
		if (P.Role == ETCRole::Counselor) O.Add(TEXT("I need to talk"));
		if (P.Role == ETCRole::Cook) O.Add(TEXT("I'm hungry"));
		if (P.Role == ETCRole::RadioOperator) O.Append({TEXT("Who is out there?"), TEXT("Any calls for help?"), TEXT("Where are our transports?")});
		if (TC::IsCombatRole(P.Role)) O.Append({P.Squad ? TEXT("Leave the squad") : TEXT("Join my squad"), TEXT("Guard this place"), TEXT("Patrol here"), TEXT("Take us home")});
		if (GS->HQ() && GS->HQ()->LabActor.IsValid() && !P.Lab && ATCSoldierLab::Fits(P)) O.Add(TEXT("Go to the Soldier Lab"));
		if (P.Role == ETCRole::Civilian) O.Append({TEXT("Become a soldier"), TEXT("Become an engineer"), TEXT("Become a farmer"), TEXT("Become a researcher")});
		O.Append({P.Order == ETCTask::Follow ? TEXT("Stop following me") : TEXT("Follow me"), P.Order != ETCTask::Idle || P.OrderRoom != ETCRoom::None ? TEXT("Go back to your routine") : TEXT("Wait here"), TEXT("How are you?"), TEXT("Who are you?"), TEXT("Goodbye")});
		if (O.Num() > 9) { const FString Bye = O.Last(); O.SetNum(8); O.Add(Bye); }
	}
}

ETCRoom TCDialogue::Room(const FString& T) { return RoomIn(T); }

FString TCDialogue::Reply(ATCNpc* N, ATCCharacter* Who, const FString& Raw, TArray<FString>& Opt)
{
	ATCGameState* GS = ATCGameState::Get(N);
	FTCPerson* P = N->Data();
	ATCOffice* Home = N->Home;
	ATCPlayerController* PC = Who->PC();
	if (!P || !Home || !PC) return TEXT("...");
	const bool bOurs = Home->IsHQ();
	const FString T = Raw.ToLower().TrimStartAndEnd();
	const FVector Here = Who->GetActorLocation() - FVector(0, 0, 88);

	auto Done = [&](const FString& S) { DefaultOptions(*P, GS, Opt); return S; };
	if (P->bTroll)
	{
		Opt = {TEXT("How do you like it here, Troy?"), TEXT("What are you working on?"), TEXT("Take a break"), TEXT("You are fired"), TEXT("Goodbye")};
		if (T.IsEmpty()) return TEXT("...");
		if (Any(T, {TEXT("goodbye"), TEXT("bye"), TEXT("see you")})) { N->EndTalk(); Opt = {}; return TEXT("..."); }
		if (Any(T, {TEXT("fired"), TEXT("fire you"), TEXT("leave")}))
		{
			// it takes two tries
			if (P->Trust > .5f) { P->Trust = .2f; return TEXT("Problem?"); }
			const FVector Gone = N->GetActorLocation();
			UTCDuty* Du = UTCDuty::Get(N);
			if (Du) Du->Troy = 2;
			N->EndTalk();
			Home->People.RemoveAll([&](const FTCPerson& Q) { return Q.Id == N->PersonId; });
			Home->Actors.Remove(N->PersonId);
			N->SetLifeSpan(2.2f);
			if (GS->Trolls) GS->Trolls->MulticastFx(4, Gone, .8f);
			GS->Alert(ETCAlert::Info, TEXT("Troy has cleared his desk. There was nothing in it. Three people cried, and nobody knows who is going to do all the work now."), Gone);
			Opt = {};
			return TEXT("Fine.");
		}
		if (Any(T, {TEXT("break"), TEXT("sleep"), TEXT("eat"), TEXT("home")})) return TEXT("No.");
		if (Any(T, {TEXT("working"), TEXT("work"), TEXT("doing")})) return TEXT("Yes.");
		if (Any(T, {TEXT("like it"), TEXT("how are"), TEXT("how do")})) return TEXT("Problem?");
		if (Any(T, {TEXT("trollge"), TEXT("human"), TEXT("what are you"), TEXT("who are you")})) return TEXT("I am in administration.");
		static const TCHAR* const L[] = {TEXT("..."), TEXT("Problem?"), TEXT("Per my last e-mail."), TEXT("Noted.")};
		return Pick(L);
	}
	if (UTCDuty* Du = bOurs ? UTCDuty::Get(N) : nullptr)
	{
		// being talked to by a Director makes a difference, and some came with a problem of their own
		if (T.IsEmpty()) Du->Met(*P, 6.f, 4.f);
		FString S;
		if (Du->Answer(N, Who, Raw, S, Opt)) return S;
		if (Any(T, {TEXT("briefing")}))
		{
			if (!UTCDuty::BriefingOpen(N, S)) return Done(S);
			Opt = {TEXT("Today is about money"), TEXT("Today is about research"), TEXT("Today is about defense"), TEXT("Today is about morale"), TEXT("Today is about upkeep"), TEXT("Goodbye")};
			return TEXT("I will get everybody together, right here. What is today about, Director?");
		}
		if (T.StartsWith(TEXT("today is about")))
		{
			const ETCTheme Th = T.Contains(TEXT("money")) ? ETCTheme::Money : T.Contains(TEXT("research")) ? ETCTheme::Research : T.Contains(TEXT("defen")) ? ETCTheme::Defense : T.Contains(TEXT("morale")) ? ETCTheme::Morale : T.Contains(TEXT("upkeep")) || T.Contains(TEXT("building")) ? ETCTheme::Upkeep : ETCTheme::None;
			if (Th != ETCTheme::None)
			{
				S = Du->CallBriefing(Who, Th);
				if (S.IsEmpty()) N->EndTalk();
				return Done(S.IsEmpty() ? FString(TEXT("Everybody! To the Director, please!")) : S);
			}
		}
	}
	if (T.IsEmpty())
	{
		if (!bOurs)
		{
			Opt = {TEXT("How are things here?"), TEXT("What do you need?"), TEXT("Tell me about the Trollge"), TEXT("Come live with us"), TEXT("Goodbye")};
			Home->Relation = FMath::Min(100.f, Home->Relation + .6f);
			return FString::Printf(TEXT("You're a Director? From the big office? Welcome to %s."), *Home->OfficeName);
		}
		return Done(Greeting(N, *P, GS));
	}
	P->Trust = FMath::Min(1.f, P->Trust + .01f);
	if (Any(T, {TEXT("goodbye"), TEXT("bye"), TEXT("see you"), TEXT("dismissed"), TEXT("that's all")}))
	{
		static const TCHAR* const L[] = {TEXT("Take care out there."), TEXT("Director."), TEXT("Stay in the light."), TEXT("Until next time.")};
		N->EndTalk();
		Opt = {};
		return Pick(L);
	}
	if (!bOurs)
	{
		Opt = {TEXT("How are things here?"), TEXT("What do you need?"), TEXT("Tell me about the Trollge"), TEXT("Come live with us"), TEXT("Goodbye")};
		if (Any(T, {TEXT("live with"), TEXT("come with"), TEXT("join us")}))
		{
			if (Home->Relation < 60 || FMath::FRand() < .4f) return TEXT("Leave my people? No. But thank you for asking.");
			const FVector At = GS->HQ()->ToWorld(FVector(0, 5200, 0));
			if (GS->HQ()->Stats.Beds <= GS->HQ()->People.Num()) return TEXT("I would. But I heard you don't even have a free bed.");
			GS->HQ()->AddPerson(P->Role, true, &At);
			Home->Stats.Pop = FMath::Max(0, Home->Stats.Pop - 1);
			Home->People.RemoveAll([&](const FTCPerson& Q) { return Q.Id == N->PersonId; });
			Home->Actors.Remove(N->PersonId);
			N->SetLifeSpan(1.5f);
			return TEXT("You mean it? Let me get my bag. I'll take the next supply run to your office.");
		}
		if (Any(T, {TEXT("need"), TEXT("want")})) return Home->Stock[ETCRes::Food] < Home->Stats.Pop * 4 ? TEXT("Food. Anything. Our stores are nearly gone.") : Home->Stock[ETCRes::Medicine] < 25 ? TEXT("Medicine, if you can spare some. Radio us, or bring it by truck.") : TEXT("We manage. A trade now and then would be welcome.");
		if (Any(T, {TEXT("how"), TEXT("things")})) return FString::Printf(TEXT("%d of us here. %s"), Home->Stats.Pop, Home->Relation > 65 ? TEXT("Knowing you are out there helps, honestly.") : TEXT("We keep to ourselves. It has kept us alive."));
		return Lore(T, GS);
	}

	// ---- the Soldier Lab
	if (Any(T, {TEXT("soldier lab"), TEXT("supersoldier"), TEXT("super soldier"), TEXT("pedestal"), TEXT("experiment")}) && !Any(T, {TEXT("build"), TEXT("dig"), TEXT("construct"), TEXT("research")}))
	{
		if (P->Lab) return Done(TEXT("I am in the middle of it, Director."));
		if (!Home->LabActor.IsValid()) return Done(GS->HasTech(TEXT("sup_soldier")) ? TEXT("What lab? You would have to build a Soldier Lab first. In the basement, I hope.") : TEXT("The researchers whisper about something like that. They have not figured it out yet."));
		FString Why;
		if (!Home->LabActor->Invite(N, Why)) return Done(Why);
		N->EndTalk();
		static const TCHAR* const L[] = {TEXT("Me? If it helps the others... I'm going."), TEXT("I knew you would ask one day. Tell my family I was brave."), TEXT("The room with the glass wall? All right. All right.")};
		return Done(P->Mods ? FString(TEXT("Again? Good. I was hoping you would say that.")) : Pick(L));
	}

	UTCCommand* Cmd = UTCCommand::Get(N);
	const bool bCombat = TC::IsCombatRole(P->Role);
	const bool bBoss = bCombat || P->Role == ETCRole::MilitaryDirector || P->Role == ETCRole::Manager;
	const bool bAll = Any(T, {TEXT("everyone"), TEXT("everybody"), TEXT("all of you"), TEXT("you all"), TEXT("all people")});

	// ---- driving and flying
	if (Any(T, {TEXT("drive"), TEXT("fly"), TEXT("take me"), TEXT("take us"), TEXT("bring us"), TEXT("bring me"), TEXT("get in"), TEXT("board"), TEXT("hop in"), TEXT("get out"), TEXT("land"), TEXT("stop the car"), TEXT("stop here")}) && !Any(T, {TEXT("become"), TEXT("food"), TEXT("ammo")}))
	{
		ATCVehicle* V = N->Vehicle ? N->Vehicle.Get() : Who->Vehicle.Get();
		if (!V)
		{
			double D = FMath::Square(9000.0);
			for (TActorIterator<ATCVehicle> It(N->GetWorld()); It; ++It) { const double Q = FVector::DistSquared(It->GetActorLocation(), N->GetActorLocation()); if (It->Hp > 0.f && It->Id != TEXT("Drone") && Q < D && It->FreeSeat() != INDEX_NONE) { D = Q; V = *It; } }
		}
		if (!V || !V->Def) return Done(TEXT("In what? There's no vehicle around here."));
		if (Any(T, {TEXT("get out")}) && N->Vehicle) { V->Leave(N); return Done(TEXT("Stretching my legs. Gladly.")); }
		if (Any(T, {TEXT("stop the car"), TEXT("stop here"), TEXT("land")}) && N->Vehicle) { V->AutoTo(V->GetActorLocation()); return Done(V->IsAir() ? TEXT("Setting her down.") : TEXT("Pulling over.")); }
		const ATCOffice* Goal = nullptr;
		if (Any(T, {TEXT("home"), TEXT("headquarters"), TEXT("hq"), TEXT("back to the office"), TEXT("our office")})) Goal = Home;
		int32 Best = 0;
		for (const ATCOffice* O : GS->Offices)
		{
			if (!O || O->IsHQ()) continue;
			TArray<FString> W;
			O->OfficeName.ToLower().ParseIntoArrayWS(W);
			int32 Sc = 0;
			for (const FString& X : W) if (X.Len() > 3 && X != TEXT("office") && X != TEXT("offices") && Has(T, *X)) Sc += X.Len();
			if (Sc > Best) { Best = Sc; Goal = O; }
		}
		if (Goal)
		{
			const FVector To = Goal->ToWorld(FVector(0, V->IsAir() ? 6200 : 5200, 0));
			if (!V->SendDriver(To, N)) return Done(TEXT("No free seat for me in there."));
			N->EndTalk();
			return Done(FString::Printf(TEXT("%s to %s, %.1f kilometers. %s"), V->IsAir() ? TEXT("Flying") : TEXT("Driving"), *Goal->OfficeName, FVector::Dist2D(To, V->GetActorLocation()) / 100000.0, Who->Vehicle == V ? TEXT("Hold on to something.") : TEXT("Get in if you're coming.")));
		}
		if (Any(T, {TEXT("drive"), TEXT("fly"), TEXT("take me"), TEXT("take us")}) && !Any(T, {TEXT("get in"), TEXT("board")})) return Done(TEXT("Where to? Say the name of an office, or 'home'."));
		N->EndTalk();
		if (bAll) { int32 C = 0; for (const TWeakObjectPtr<ATCNpc>& Q : GS->Npcs) if (Q.IsValid() && !Q->bDead && Q->Home == Home && !Q->Vehicle && FVector::DistSquared(Q->GetActorLocation(), N->GetActorLocation()) < FMath::Square(1800.f) && C < V->Def->Seats - 1) { Q->OrderBoard(V, false); ++C; } return Done(TEXT("You heard the Director. Everybody in!")); }
		N->OrderBoard(V, false);
		return Done(FString::Printf(TEXT("The %s? On my way."), *FString(V->Def->Name).ToLower()));
	}

	// ---- squads
	if (bBoss && Any(T, {TEXT("phalanx"), TEXT("wedge"), TEXT("line up"), TEXT("in a line"), TEXT("column"), TEXT("circle"), TEXT("spread out"), TEXT("charge"), TEXT("attack"), TEXT("advance"), TEXT("fall back"), TEXT("retreat"), TEXT("hold position"), TEXT("hold the line"), TEXT("regroup"), TEXT("defend the office")}) && !Any(T, {TEXT("any attack"), TEXT("last attack"), TEXT("next attack")}))
	{
		FTCSquad* S = P->Squad ? GS->Squad(P->Squad) : PC->CurrentSquad();
		if (!S && bCombat) { Cmd->CreateSquad({P->Id}, Who); S = GS->Squad(P->Squad); }
		if (!S) return Done(TEXT("We need a squad for that. Tell me to gather one."));
		const int32 Id = S->Id;
		if (Any(T, {TEXT("phalanx")})) { Cmd->SetFormation(Id, ETCFormation::Phalanx); return Done(TEXT("Phalanx! Shoulder to shoulder!")); }
		if (Any(T, {TEXT("wedge")})) { Cmd->SetFormation(Id, ETCFormation::Wedge); return Done(TEXT("Wedge. On me.")); }
		if (Any(T, {TEXT("line up"), TEXT("in a line")})) { Cmd->SetFormation(Id, ETCFormation::Line); return Done(TEXT("Form a line!")); }
		if (Any(T, {TEXT("column")})) { Cmd->SetFormation(Id, ETCFormation::Column); return Done(TEXT("Column, two by two.")); }
		if (Any(T, {TEXT("circle")})) { Cmd->SetFormation(Id, ETCFormation::Circle); return Done(TEXT("Circle! Eyes outward!")); }
		if (Any(T, {TEXT("spread out")})) { Cmd->SetFormation(Id, ETCFormation::Loose); return Done(TEXT("Spread out, five meters.")); }
		const float Yaw = Who->GetControlRotation().Yaw;
		if (Any(T, {TEXT("charge")})) { Cmd->Order(Id, ETCSquadOrder::Charge, Here + FRotator(0, Yaw, 0).Vector() * 6000.f, Yaw, Who); return Done(TEXT("CHAAARGE!")); }
		if (Any(T, {TEXT("fall back"), TEXT("retreat")})) { Cmd->Order(Id, ETCSquadOrder::ReturnHome, Home->ToWorld(FVector(0, 3300, 0)), 90, Who); return Done(TEXT("Falling back to the office!")); }
		if (Any(T, {TEXT("regroup")})) { Cmd->Order(Id, ETCSquadOrder::Follow, Here, Yaw, Who); return Done(TEXT("Regroup on the Director!")); }
		if (Any(T, {TEXT("hold position"), TEXT("hold the line")})) { Cmd->Order(Id, ETCSquadOrder::Hold, S->Anchor, Yaw, Who); return Done(TEXT("Nobody moves. Nobody gets past.")); }
		if (Any(T, {TEXT("defend the office")})) { Cmd->Order(Id, ETCSquadOrder::Defend, Home->ToWorld(FVector(0, 3600, 0)), 90, Who); return Done(TEXT("We'll hold the forecourt.")); }
		const int32 I = GS->Trolls ? GS->Trolls->Nearest(Here, 60000.f, true) : INDEX_NONE;
		const FVector To = I != INDEX_NONE ? FVector(GS->Trolls->Trolls[I].P) : Here + FRotator(0, Yaw, 0).Vector() * 6000.f;
		Cmd->Order(Id, ETCSquadOrder::AttackMove, To, (To - Here).Rotation().Yaw, Who);
		return Done(I != INDEX_NONE ? FString::Printf(TEXT("Moving on the nearest pack, %d meters out."), int32(FVector::Dist2D(To, Here) / 100)) : FString(TEXT("Advancing. No targets in sight yet.")));
	}

	// ---- many people at once
	ETCRole Many;
	if (Any(T, {TEXT("send"), TEXT("position"), TEXT("station"), TEXT("put")}) && RoleIn(T, Many) && (Has(T, TEXT("roof")) || Any(T, {TEXT("outside"), TEXT("yard"), TEXT("entrance"), TEXT("door")}) || RoomIn(T) != ETCRoom::None))
	{
		const ETCRoom R0 = RoomIn(T);
		const FTCRoom* R = Home->Rooms.FindByPredicate([R0](const FTCRoom& Q) { return Q.Type == R0 && Q.Built >= 1.f; });
		const bool bRoof = Has(T, TEXT("roof"));
		const FVector At = bRoof ? FVector(0, 1500, Home->Plan.RoofZ) : R && R0 != ETCRoom::Lobby ? FVector(TCPlan::CellCenter(R->Floor, R->X + R->W / 2, R->Y + R->H / 2)) : FVector(0, 3300, 0);
		int32 Left = CountIn(T, 1), Sent = 0;
		for (const TWeakObjectPtr<ATCNpc>& Q : GS->Npcs)
		{
			if (Sent >= Left) break;
			const FTCPerson* D = Q.IsValid() && !Q->bDead && Q->Home == Home ? Q->Data() : nullptr;
			if (!D || D->Role != Many || D->Squad || D->Order != ETCTask::Idle || Q->Vehicle) continue;
			const float A = Sent * 2.4f, Rr = 130.f * FMath::Sqrt(float(Sent));
			Q->OrderHold(Home->ToWorld(At + FVector(FMath::Cos(A) * Rr, FMath::Sin(A) * Rr, 0)), TC::IsCombatRole(Many));
			++Sent;
		}
		return Done(Sent ? FString::Printf(TEXT("%d on the way."), Sent) : FString(TEXT("There's nobody free with that job.")));
	}
	if (Any(T, {TEXT("make"), TEXT("train"), TEXT("assign"), TEXT("recruit"), TEXT("we need more"), TEXT("i need more"), TEXT("turn")}) && RoleIn(T, Many) && Many != ETCRole::Civilian && !Any(T, {TEXT("make me")}))
	{
		const int32 Want = CountIn(T, 1);
		int32 Got = 0;
		TArray<int32> Ids;
		for (const FTCPerson& Q : Home->People) if (Q.Role == ETCRole::Civilian && Q.Health > 30 && Ids.Num() < Want) Ids.Add(Q.Id);
		for (int32 Id : Ids) { Home->Assign(Id, Many); ++Got; }
		return Done(Got ? FString::Printf(TEXT("Done. %d of our civilians start as %s today."), Got, *FString(TC::RoleName(Many)).ToLower()) : FString(TEXT("Everybody already has a job. We need more survivors first.")));
	}
	if (bAll && Any(T, {TEXT("follow"), TEXT("come"), TEXT("with me"), TEXT("wait"), TEXT("stay"), TEXT("back to work"), TEXT("carry on"), TEXT("inside"), TEXT("roof"), TEXT("outside")}))
	{
		int32 C = 0;
		for (const TWeakObjectPtr<ATCNpc>& Q : GS->Npcs)
		{
			if (!Q.IsValid() || Q->bDead || Q->Home != Home || Q->Vehicle || FVector::DistSquared(Q->GetActorLocation(), N->GetActorLocation()) > FMath::Square(1600.f)) continue;
			const FVector Off(TC::Rnd(-420, 420), TC::Rnd(-420, 420), 0);
			if (Any(T, {TEXT("follow"), TEXT("come"), TEXT("with me")})) Q->OrderFollow(Who);
			else if (Any(T, {TEXT("wait"), TEXT("stay")})) Q->OrderHold(Q->GetActorLocation(), false);
			else if (Any(T, {TEXT("roof")})) Q->OrderHold(Home->ToWorld(FVector(0, 1300, Home->Plan.RoofZ) + Off), false);
			else if (Any(T, {TEXT("outside")})) Q->OrderHold(Home->ToWorld(FVector(0, 3500, 0) + Off), false);
			else Q->OrderFree();
			++C;
		}
		N->EndTalk();
		return Done(FString::Printf(TEXT("%d people heard you, Director."), C));
	}

	// ---- small things on the spot
	struct FAct { const TCHAR* W; const TCHAR* Clip; float T; const TCHAR* Say; };
	static const FAct Acts[] = {{TEXT("salute"), TEXT("Salute"), 4.f, TEXT("Director!")}, {TEXT("dance"), TEXT("Dance"), 14.f, TEXT("At the end of the world? Why not!")}, {TEXT("push-up"), TEXT("Pushups"), 16.f, TEXT("One. Two. Three...")}, {TEXT("pushup"), TEXT("Pushups"), 16.f, TEXT("One. Two. Three...")}, {TEXT("push up"), TEXT("Pushups"), 16.f, TEXT("One. Two. Three...")}, {TEXT("wave"), TEXT("Wave"), 5.f, TEXT("Hello out there!")}, {TEXT("cheer"), TEXT("Cheer"), 7.f, TEXT("HOORAY FOR DOORS!")}, {TEXT("pray"), TEXT("Pray"), 12.f, TEXT("For all of us.")}, {TEXT("hide"), TEXT("Cower"), 15.f, TEXT("They can't see me. They can't see me.")}, {TEXT("cross your arms"), TEXT("CrossArms"), 12.f, TEXT("Like this?")}, {TEXT("point"), TEXT("Point"), 5.f, TEXT("There?")}};
	for (const FAct& X : Acts) if (Has(T, X.W)) { N->OrderAct(FName(X.Clip), X.T); P->Sanity = FMath::Min(100.f, P->Sanity + 1.f); return Done(X.Say); }

	if (Any(T, {TEXT("how is everyone"), TEXT("morale"), TEXT("how are people"), TEXT("how is everybody"), TEXT("mood")}))
	{
		const FTCOfficeStats& St = Home->Stats;
		return Done(FString::Printf(TEXT("%d people. Spirits at %d percent, %d wounded, %s. %s"), St.Pop, int32(St.Sanity), St.Wounded, St.Beds >= St.Pop ? TEXT("everyone has a bed") : TEXT("some sleep on the floor"), St.Sanity > 65 ? TEXT("We're holding together.") : St.Sanity > 40 ? TEXT("Tired. Give them something to look forward to.") : TEXT("They're breaking, Director.")));
	}
	if (Any(T, {TEXT("how many")}))
	{
		ETCRole R;
		if (Any(T, {TEXT("troll"), TEXT("them"), TEXT("hostile")})) return Done(GS->Trolls ? FString::Printf(TEXT("%d within a kilometer that want us dead. I stopped counting the others."), GS->Trolls->CountNear(Home->GetActorLocation(), 100000.f, true)) : FString(TEXT("Too many.")));
		if (RoleIn(T, R)) return Done(FString::Printf(TEXT("%s: %d."), TC::RoleName(R), Home->CountRole(R)));
		return Done(FString::Printf(TEXT("%d of us, %d beds."), Home->Stats.Pop, Home->Stats.Beds));
	}
	if (Any(T, {TEXT("what time"), TEXT("what day")})) return Done(FString::Printf(TEXT("Day %d, %02d:%02d. I still wear a watch."), GS->Day(), int32(GS->HourOfDay()), int32(FMath::Frac(GS->HourOfDay()) * 60)));
	if (Any(T, {TEXT("repair"), TEXT("fix")}))
	{
		if (P->Role != ETCRole::Engineer) return Done(TEXT("With my hands? You'd want an engineer for that."));
		N->OrderFree();
		N->EndTalk();
		return Done(Home->Broken.Num() ? FString::Printf(TEXT("%d holes in the walls. I'll start with the closest."), Home->Broken.Num()) : FString(TEXT("Nothing is broken right now. I'll do the rounds anyway.")));
	}

	// ---- direct orders about movement
	if (Any(T, {TEXT("stop following"), TEXT("don't follow"), TEXT("do not follow")})) { N->OrderFree(); return Done(TEXT("All right. You know where to find me.")); }
	if (Any(T, {TEXT("back to your routine"), TEXT("back to work"), TEXT("as you were"), TEXT("carry on"), TEXT("you're free"), TEXT("go home")})) { if (P->Squad) UTCCommand::Get(N)->Quit(P->Id); N->OrderFree(); return Done(TEXT("Back to it, then.")); }
	if (Any(T, {TEXT("leave the squad"), TEXT("leave squad")})) { UTCCommand::Get(N)->Quit(P->Id); return Done(TEXT("Understood. It was an honor.")); }
	if (Any(T, {TEXT("gather a squad"), TEXT("squad for me"), TEXT("muster"), TEXT("gather soldiers")}))
	{
		const int32 Id = UTCCommand::Get(N)->Muster(Who, 8);
		return Done(Id ? TEXT("Eight rifles, on their way to you.") : TEXT("I have nobody free. Give me civilians and I'll make them soldiers."));
	}
	if (Any(T, {TEXT("join my squad"), TEXT("join me"), TEXT("fight with me"), TEXT("in my squad")}))
	{
		FTCSquad* S = PC->CurrentSquad();
		if (S) UTCCommand::Get(N)->Join(S->Id, P->Id);
		else UTCCommand::Get(N)->CreateSquad({P->Id}, Who);
		N->EndTalk();
		return Done(P->Role == ETCRole::Civilian ? TEXT("Me? With a rifle? ...Give it here.") : TEXT("Right behind you."));
	}
	if (Any(T, {TEXT("follow"), TEXT("come with me"), TEXT("come here"), TEXT("with me")})) { N->OrderFollow(Who); N->EndTalk(); return Done(P->Sanity < 30 ? TEXT("Don't walk too fast. Please.") : TEXT("Lead the way.")); }
	if (Any(T, {TEXT("wait"), TEXT("stay"), TEXT("hold here"), TEXT("hold this"), TEXT("stand here"), TEXT("don't move")})) { N->OrderHold(N->GetActorLocation(), false); return Done(TEXT("I'll be right here.")); }
	if (Any(T, {TEXT("guard"), TEXT("protect this"), TEXT("defend this")}) && !Any(T, {TEXT("become"), TEXT("be a"), TEXT("work as")})) { N->OrderHold(Here, true); return Done(TC::IsCombatRole(P->Role) ? TEXT("Nothing gets past me.") : TEXT("Guard? With what, my mug? ...Fine. I'll watch.")); }
	if (Any(T, {TEXT("patrol")})) { N->OrderPatrol(Here); return Done(TEXT("I'll walk the rounds here.")); }

	// ---- needs
	if (Any(T, {TEXT("heal me"), TEXT("treat me"), TEXT("i'm hurt"), TEXT("patch me"), TEXT("help me doctor")}))
	{
		if (P->Role != ETCRole::Doctor) return Done(TEXT("You want one of the doctors for that. Infirmary, ground floor."));
		if (Who->Health >= Who->MaxHealth()) return Done(TEXT("You're healthier than I am. Next!"));
		if (Home->Stock[ETCRes::Medicine] < 1) return Done(TEXT("With what? The cabinet is empty."));
		Home->Stock[ETCRes::Medicine] -= 1;
		Who->Health = Who->MaxHealth();
		return Done(TEXT("Hold still. There. Try not to do that again."));
	}
	if (Any(T, {TEXT("i need to talk"), TEXT("talk to me"), TEXT("i'm scared"), TEXT("i am scared"), TEXT("therapy"), TEXT("can't sleep")}))
	{
		Who->Sanity = FMath::Min(100.f, Who->Sanity + (P->Role == ETCRole::Counselor ? 26.f : 5.f));
		return Done(P->Role == ETCRole::Counselor ? TEXT("Then talk. I have time, and this door locks from the inside. ...See? Your hands stopped shaking.") : TEXT("We all are. It helps to say it out loud, doesn't it?"));
	}
	if (Any(T, {TEXT("i'm hungry"), TEXT("i am hungry"), TEXT("feed me"), TEXT("give me food")}))
	{
		if (Home->Stock[ETCRes::Food] < 2) return Done(TEXT("There's nothing left. Not even crumbs."));
		Home->Stock[ETCRes::Food] -= 2;
		Who->Food = Who->Water = 100.f;
		return Done(P->Role == ETCRole::Cook ? TEXT("Finally someone with an appetite. Eat, all of it.") : TEXT("Here, half of mine. Don't tell the cook."));
	}
	if (Any(T, {TEXT("ammo"), TEXT("bullets"), TEXT("magazines")}) && TC::IsCombatRole(P->Role)) return Done(Who->Resupply(Home));
	if (Any(T, {TEXT("sleep"), TEXT("get some rest"), TEXT("go to bed"), TEXT("take a nap")})) return Done(N->OrderNeed(ETCTask::Sleep) ? TEXT("I won't argue with that.") : TEXT("There isn't a free bed, Director."));
	if (Any(T, {TEXT("eat"), TEXT("lunch"), TEXT("drink something")})) return Done(N->OrderNeed(ETCTask::Eat) ? TEXT("Good idea. I skipped the last one.") : TEXT("Every seat in the cafeteria is taken."));
	if (Any(T, {TEXT("see a doctor"), TEXT("infirmary"), TEXT("get treated")}) && P->Health < 95) return Done(N->OrderNeed(ETCTask::Heal) ? TEXT("Yes. Yes, I should.") : TEXT("All the beds are full."));
	if (Any(T, {TEXT("relax"), TEXT("take a break"), TEXT("have fun")})) return Done(N->OrderNeed(ETCTask::Relax) ? TEXT("A break? Is it my birthday?") : TEXT("No place to sit. I'll just stand here and relax."));

	// ---- the office
	if (Any(T, {TEXT("alarm"), TEXT("everyone inside"), TEXT("to the bunker"), TEXT("lockdown")}) && !Any(T, {TEXT("stop"), TEXT("off"), TEXT("cancel")})) { Home->SetAlarm(true); return Done(TEXT("Sounding it now. EVERYBODY INSIDE!")); }
	if (Any(T, {TEXT("all clear"), TEXT("stop the alarm"), TEXT("alarm off")})) { Home->SetAlarm(false); return Done(TEXT("All clear. You can breathe again.")); }
	if (Any(T, {TEXT("build"), TEXT("dig"), TEXT("construct")}) && !Any(T, {TEXT("how is"), TEXT("how's"), TEXT("condition of")}))
	{
		FString Why;
		if (Any(T, {TEXT("dig"), TEXT("deeper"), TEXT("basement")}) && RoomIn(T) == ETCRoom::None) return Done(Home->DigFloor(false, Why) ? TEXT("We'll break through the floor right away. New level coming up. Down, I mean.") : Why);
		const ETCRoom R = RoomIn(T);
		if (R == ETCRoom::None || R == ETCRoom::Lobby) return Done(TEXT("Build what, exactly? A lab, a dormitory, a storage, an infirmary, a bunker... say the word."));
		const FTCRoomDef* D = TCCat::Room(R);
		FTCRoom Q;
		if (!Home->AutoPlace(R, FMath::Max(3, D->MinW), FMath::Max(2, D->MinH), Q))
		{
			if (!Home->DigFloor(false, Why)) return Done(TEXT("No room left down there, and we can't afford to dig deeper."));
			if (!Home->AutoPlace(R, FMath::Max(3, D->MinW), FMath::Max(2, D->MinH), Q)) return Done(TEXT("I can't find a place for it. Mark one on your tablet."));
		}
		if (!Home->AddRoom(Q, false, Why)) return Done(Why);
		return Done(FString::Printf(TEXT("One %s, basement %d. We start now."), *FString(TC::RoomName(R)).ToLower(), -Q.Floor));
	}
	if (Any(T, {TEXT("need most"), TEXT("what do we need"), TEXT("problems"), TEXT("status"), TEXT("report")}) && !Any(T, {TEXT("threat"), TEXT("report to")})) return Done(Report(Home, GS));
	if (Any(T, {TEXT("how is the building"), TEXT("building")})) return Done(FString::Printf(TEXT("%d percent. %s"), int32(Home->Stats.Condition), Home->Stats.Condition > 75 ? TEXT("She'll outlive us all.") : Home->Stats.Condition > 45 ? TEXT("Pipes knock, lights flicker. Nothing I can't fix with time and materials.") : TEXT("Bad. Give me more hands and more materials, or we'll be sleeping in puddles.")));
	if (Any(T, {TEXT("threat"), TEXT("raid"), TEXT("attack"), TEXT("where are they")}))
	{
		const int32 I = GS->Trolls ? GS->Trolls->Nearest(Home->GetActorLocation(), 200000.f, true) : INDEX_NONE;
		if (I == INDEX_NONE) return Done(TEXT("Nothing hostile within two kilometers. That never lasts."));
		const FVector D = FVector(GS->Trolls->Trolls[I].P) - Home->GetActorLocation();
		static const TCHAR* const Dir[] = {TEXT("east"), TEXT("south-east"), TEXT("south"), TEXT("south-west"), TEXT("west"), TEXT("north-west"), TEXT("north"), TEXT("north-east")};
		return Done(FString::Printf(TEXT("Closest hostile: %d meters to the %s. %d of them within a kilometer. We have %d rifles and %.0f points of firepower on the roof."), int32(D.Size2D() / 100), Dir[(FMath::RoundToInt32(FMath::RadiansToDegrees(FMath::Atan2(D.Y, D.X)) / 45.f) + 8) % 8], GS->Trolls->CountNear(Home->GetActorLocation(), 100000.f, true), Home->CountRole(ETCRole::Soldier) + Home->CountRole(ETCRole::Guard), Home->Stats.Protection));
	}
	if (Any(T, {TEXT("wounded")})) return Done(Home->Stats.Wounded ? FString::Printf(TEXT("%d. I'm doing what I can with %d doses of medicine."), Home->Stats.Wounded, int32(Home->Stock[ETCRes::Medicine])) : TEXT("None. Knock on wood. Real wood, if you find any."));
	if (Any(T, {TEXT("transport"), TEXT("convoy"), TEXT("deliver"), TEXT("supply truck")}))
	{
		FString S;
		int32 K = 0;
		for (const FTCHaul& H : GS->Hauls)
		{
			if (!H.bOurs || H.Step == ETCHaulStep::Done || ++K > 3) continue;
			const int32 I = H.From == 0 ? H.To : H.From;
			S += FString::Printf(TEXT(" %s %s %s: %s."), *TC::Goods(H.Load), H.Receiver() == 0 ? TEXT("from") : TEXT("for"), GS->Offices.IsValidIndex(I) && GS->Offices[I] ? *GS->Offices[I]->OfficeName : TEXT("somewhere"), *UTCConvoys::Describe(N, H));
		}
		return Done(K == 0 ? FString(TEXT("None of ours is out right now. The road is all yours.")) : K == 1 ? TEXT("One of them.") + S : FString::Printf(TEXT("%d of them."), K) + S);
	}
	if (Any(T, {TEXT("out there"), TEXT("other offices"), TEXT("calls for help")}))
	{
		FString S;
		for (const ATCOffice* O : GS->Offices) if (O && !O->IsHQ() && O->bKnown) S += FString::Printf(TEXT("%s%s"), S.IsEmpty() ? TEXT("") : TEXT(", "), *O->OfficeName);
		FString Help;
		for (const ATCOffice* O : GS->Offices) if (O && !O->IsHQ() && O->bKnown && O->bAlarm) Help = O->OfficeName;
		if (!Help.IsEmpty()) return Done(FString::Printf(TEXT("%s is under attack right now. I can hear it in the background."), *Help));
		if (T.Contains(TEXT("help"))) for (const ATCOffice* O : GS->Offices) if (O && !O->IsHQ() && O->bKnown && O->Stats.Pop > 0 && !O->Shortages().IsEmpty()) return Done(FString::Printf(TEXT("%s is short of %s. They would remember a gift."), *O->OfficeName, *O->Shortages()));
		return Done(S.IsEmpty() ? TEXT("Nobody yet. With a radio tower on the roof I could reach them all.") : FString::Printf(TEXT("We have had contact with: %s."), *S));
	}
	if (Any(T, {TEXT("researching"), TEXT("working on"), TEXT("progress")}) || (T.StartsWith(TEXT("research")) && T.Len() < 10))
	{
		const FTCTechDef* D = TCCat::Tech(GS->CurrentTech);
		return Done(D ? FString::Printf(TEXT("%s. We're at %d percent. %s"), D->Name, int32(100 * GS->TechProgress / D->Cost), D->Desc) : TEXT("Nothing right now. Pick a project on the tablet, or just say 'research' and its name."));
	}
	if (Any(T, {TEXT("research"), TEXT("study"), TEXT("invent")}) && !Any(T, {TEXT("become"), TEXT("be a"), TEXT("work as")}))
	{
		const FTCTechDef* Best = nullptr;
		int32 Score = 0;
		for (const FTCTechDef& D : TCCat::Techs())
		{
			TArray<FString> W;
			FString(D.Name).ToLower().ParseIntoArrayWS(W);
			int32 S = 0;
			for (const FString& X : W) if (X.Len() > 3 && T.Contains(X.LeftChop(X.Len() > 6 ? 2 : 0))) S += X.Len();
			if (S > Score && !GS->HasTech(D.Id)) { Score = S; Best = &D; }
		}
		if (!Best) for (const FTCTechDef& D : TCCat::Techs()) if (GS->HasTech(D.Id) && T.Contains(FString(D.Name).ToLower())) return Done(FString::Printf(TEXT("%s? We finished that already. %s"), D.Name, D.Desc));
		if (!Best) return Done(TEXT("I don't know that one. Hardened rounds, containment, laser turrets, supersoldiers... give me a name."));
		GS->QueueTech(Best->Id, true);
		return Done(FString::Printf(TEXT("%s? Bold. We'll put it at the top of the list."), Best->Name));
	}

	// ---- careers
	ETCRole NewRole;
	if (Any(T, {TEXT("become"), TEXT("be a"), TEXT("work as"), TEXT("you are now"), TEXT("your new job"), TEXT("train as")}) && RoleIn(T, NewRole))
	{
		if (NewRole == P->Role) return Done(TEXT("I already am, Director."));
		Home->Assign(P->Id, NewRole);
		static const TCHAR* const L[] = {TEXT("New job, new badge. I'll do my best."), TEXT("I've never done that. When do I start?"), TEXT("If that's where you need me."), TEXT("Finally. I hated the old uniform.")};
		return Done(Pick(L));
	}
	// ---- places
	const ETCRoom Rm = RoomIn(T);
	if (T.Contains(TEXT("roof"))) { N->OrderHold(Home->ToWorld(FVector(TC::Rnd(-900, 900), 900, Home->Plan.RoofZ)), TC::IsCombatRole(P->Role)); return Done(TEXT("Fresh air. I'll be on the roof.")); }
	if (Any(T, {TEXT("outside"), TEXT("yard")})) { N->OrderHold(Home->ToWorld(FVector(TC::Rnd(-500, 500), 3300, 0)), TC::IsCombatRole(P->Role)); return Done(TC::IsCombatRole(P->Role) ? TEXT("Moving out.") : TEXT("Outside? With them? ...If you say so.")); }
	if (Rm != ETCRoom::None && Any(T, {TEXT("go"), TEXT("work"), TEXT("move"), TEXT("report"), TEXT("walk"), TEXT("help"), TEXT("head")}))
	{
		const FTCRoom* R = Home->Rooms.FindByPredicate([Rm](const FTCRoom& Q) { return Q.Type == Rm; });
		if (!R) return Done(FString::Printf(TEXT("We don't have a %s. Yet."), *FString(TC::RoomName(Rm)).ToLower()));
		if (Any(T, {TEXT("work"), TEXT("help")})) { N->OrderWork(Rm); return Done(FString::Printf(TEXT("I'll work in the %s from now on."), *FString(TC::RoomName(Rm)).ToLower())); }
		N->OrderHold(Home->ToWorld(TCPlan::CellCenter(R->Floor, R->X + R->W / 2, R->Y + R->H / 2)), false);
		return Done(FString::Printf(TEXT("On my way to the %s."), *FString(TC::RoomName(Rm)).ToLower()));
	}
	// ---- small talk
	if (Any(T, {TEXT("how are you"), TEXT("how do you feel"), TEXT("you okay"), TEXT("you ok"), TEXT("all right?")})) return Done(Mood(*P) + (P->Kills > 0 ? FString::Printf(TEXT(" %d of them won't come back because of me."), P->Kills) : FString()));
	if (Any(T, {TEXT("who are you"), TEXT("your name"), TEXT("your story"), TEXT("before all this"), TEXT("about yourself")}))
	{
		static const TCHAR* const Job[] = {TEXT("taught geography"), TEXT("sold insurance"), TEXT("drove a night bus"), TEXT("ran a flower shop"), TEXT("fixed elevators"), TEXT("wrote songs nobody bought"), TEXT("studied law, badly"), TEXT("raised three kids"), TEXT("worked in this very building, third desk from the window"), TEXT("played goalkeeper, second league"), TEXT("baked wedding cakes"), TEXT("was about to retire")};
		static const TCHAR* const End[] = {TEXT("Now I count the ones outside the window."), TEXT("Funny what turns out to matter."), TEXT("I still wake up at six out of habit."), TEXT("I don't miss it. I miss the people."), TEXT("You learn quickly when the alternative grins at you.")};
		FRandomStream R(P->Look * 77 + P->Id);
		return Done(FString::Printf(TEXT("%s. Before all this I %s. %s"), *P->Name, Job[R.RandRange(0, 11)], End[R.RandRange(0, 4)]));
	}
	if (Any(T, {TEXT("troll"), TEXT("ink"), TEXT("phase"), TEXT("them"), TEXT("creature"), TEXT("monster")})) return Done(Lore(T, GS));
	if (Any(T, {TEXT("joke"), TEXT("funny"), TEXT("laugh")})) { static const TCHAR* const L[] = {TEXT("Why did the Trollge cross the road? It didn't. It just stood there. Grinning."), TEXT("Our mission statement used to be 'synergy'. Now it's 'doors'."), TEXT("I told the ink one a joke. It was already smiling."), TEXT("Good news: no more meetings that could have been an email. Bad news: no email.")}; P->Sanity = FMath::Min(100.f, P->Sanity + 3); Who->Sanity = FMath::Min(100.f, Who->Sanity + 2); return Done(Pick(L)); }
	if (Any(T, {TEXT("thank"), TEXT("good work"), TEXT("good job"), TEXT("well done"), TEXT("proud")})) { P->Sanity = FMath::Min(100.f, P->Sanity + 6); P->Trust = FMath::Min(1.f, P->Trust + .08f); return Done(TEXT("That means a lot, Director. Really.")); }
	if (Any(T, {TEXT("idiot"), TEXT("stupid"), TEXT("useless"), TEXT("shut up"), TEXT("hate you")})) { P->Sanity = FMath::Max(0.f, P->Sanity - 7); P->Trust = FMath::Max(0.f, P->Trust - .2f); return Done(P->Trust < .2f ? TEXT("Say that again when the walls come down.") : TEXT("...Noted.")); }
	if (Any(T, {TEXT("hello"), TEXT("hi"), TEXT("hey"), TEXT("good morning"), TEXT("good evening")})) return Done(Greeting(N, *P, GS));
	if (Any(T, {TEXT("hope"), TEXT("win"), TEXT("survive"), TEXT("future")})) return Done(GS->HasTech(TEXT("bio_origin")) ? TEXT("With what the labs found? Yes. I think we actually win this.") : TEXT("Every morning we're still here is a win. Ask me again when the lab has answers."));
	static const TCHAR* const L[] = {TEXT("I'm not sure I follow, Director. Try: follow me, guard this place, become a doctor, build a lab, research lasers..."), TEXT("Say again? Give me something simple: go to the roof, wait here, sound the alarm..."), TEXT("Hm. I don't know about that. But tell me where you need me and I'll go.")};
	return Done(Pick(L));
}
