#include "TCUI.h"
#include "TCBuildable.h"
#include "TCCatalog.h"
#include "TCCharacter.h"
#include "TCCommand.h"
#include "TCConvoy.h"
#include "TCGameInstance.h"
#include "TCHud.h"
#include "TCLab.h"
#include "TCNpc.h"
#include "TCNvidia.h"
#include "TCPlayerController.h"
#include "TCProfile.h"
#include "TCSave.h"
#include "TCSettings.h"
#include "TCArcade.h"
#include "TCShift.h"
#include "TCStyle.h"
#include "TCTerrain.h"
#include "TCTrollge.h"
#include "TCVehicle.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerState.h"
#include "HAL/PlatformApplicationMisc.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Rendering/DrawElements.h"
#include "Fonts/FontMeasure.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SComboButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SSpacer.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Views/SListView.h"

using namespace TCS;

#define VBOX SNew(SVerticalBox)
#define HBOX SNew(SHorizontalBox)
#define VAUTO + SVerticalBox::Slot().AutoHeight()
#define VFILL + SVerticalBox::Slot().FillHeight(1.f)
#define HAUTO + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
#define HFILL + SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)

// ================================================================== root
void STCRoot::Construct(const FArguments& A)
{
	Owner = A._PC;
	ChildSlot
	[
		SNew(SOverlay)
		+ SOverlay::Slot()[SNew(STCHud, A._PC)]
		+ SOverlay::Slot()[SAssignNew(Holder, SBox)]
	];
}

TSharedPtr<SWidget> STCRoot::FocusTarget() { return Focus.IsValid() ? Focus : TSharedPtr<SWidget>(AsShared()); }

bool STCRoot::IsTyping() const
{
	const TSharedPtr<SWidget> W = FSlateApplication::Get().GetUserFocusedWidget(0);
	return W.IsValid() && W->GetTypeAsString().Contains(TEXT("EditableText"));
}

void STCRoot::Refresh() { if (OnRefresh) OnRefresh(); }

void STCRoot::Rebuild()
{
	ATCPlayerController* PC = Owner.Get();
	if (!PC) return;
	OnRefresh = nullptr;
	Focus.Reset();
	PeopleList.Reset();
	TSharedRef<SWidget> W = SNullWidget::NullWidget;
	switch (PC->Panel)
	{
	case ETCPanel::Tablet: W = Tablet(); break;
	case ETCPanel::Spawn: W = Spawn(); break;
	case ETCPanel::Dialogue: W = Dialogue(); break;
	case ETCPanel::Loadout: W = Loadout(); break;
	case ETCPanel::Lift: W = Lift(); break;
	case ETCPanel::Pause: W = Pause(); break;
	case ETCPanel::Chat: W = Chat(); break;
	case ETCPanel::Help: W = Help(); break;
	case ETCPanel::Briefing: W = Briefing(); break;
	case ETCPanel::Shift: W = ShiftScreen(); break;
	case ETCPanel::Report: W = ReportPage(); break;
	case ETCPanel::Arcade: W = ArcadeScreen(); break;
	default: bSettings = bAwards = false; break;
	}
	Holder->SetContent(W);
}

// ================================================================== tablet
TSharedRef<SWidget> STCRoot::Tablet()
{
	ATCPlayerController* PC = Owner.Get();
	static const TCHAR* Names[] = {TEXT("Overview"), TEXT("People"), TEXT("Research"), TEXT("Office"), TEXT("Map"), TEXT("Squads"), TEXT("Missions"), TEXT("Radio"), TEXT("Transports"), TEXT("Vehicles"), TEXT("Log")};
	TSharedRef<SVerticalBox> Nav = VBOX;
	Nav->AddSlot().AutoHeight().Padding(6, 4, 0, 18)[Text(TEXT("DIRECTOR"), 15, Accent, true)];
	for (int32 i = 0; i < int32(ETCTab::Count); ++i)
	{
		const bool b = int32(PC->Tab) == i;
		Nav->AddSlot().AutoHeight().Padding(0, 0, 0, 4)
		[
			SNew(SButton).ButtonStyle(b ? &Primary() : &Ghost()).IsFocusable(false).HAlign(HAlign_Left).ContentPadding(FMargin(6, 5))
			.OnClicked_Lambda([PC, i] { Sound(); PC->OpenTab(ETCTab(i)); return FReply::Handled(); })
			[Text(Names[i], 13, b ? FLinearColor::White : Dim, true)]
		];
	}
	Nav->AddSlot().FillHeight(1.f)[SNew(SSpacer)];
	Nav->AddSlot().AutoHeight().Padding(6, 0, 0, 2)[Live([PC] { const ATCGameState* GS = ATCGameState::Get(PC); const float H = GS->HourOfDay(); return FString::Printf(TEXT("Day %d  %02d:%02d"), GS->Day(), int32(H), int32(FMath::Frac(H) * 60)); }, 13, White, true)];
	Nav->AddSlot().AutoHeight().Padding(6, 0, 0, 6)[Live([PC] { return FString(TC::WeatherName(ATCGameState::Get(PC)->Weather)); }, 11, Dim)];
	Nav->AddSlot().AutoHeight().Padding(0, 0, 0, 6)[Btn(TEXT("Morning report"), [PC] { PC->Open(ETCPanel::Report); }, &Button(), 12)];
	Nav->AddSlot().AutoHeight()[Btn(TEXT("Close"), [PC] { PC->Close(); }, &Button(), 12)];

	TSharedRef<SWidget> Body = SNullWidget::NullWidget;
	switch (PC->Tab)
	{
	case ETCTab::Overview: Body = TabOverview(); break;
	case ETCTab::People: Body = TabPeople(); break;
	case ETCTab::Research: Body = TabResearch(); break;
	case ETCTab::Office: Body = TabOffice(); break;
	case ETCTab::Map: Body = TabMap(); break;
	case ETCTab::Squads: Body = TabSquads(); break;
	case ETCTab::Missions: Body = TabMissions(); break;
	case ETCTab::Radio: Body = TabRadio(); break;
	case ETCTab::Transports: Body = TabTransports(); break;
	case ETCTab::Vehicles: Body = TabVehicles(); break;
	default: Body = TabLog(); break;
	}
	return SNew(SBorder).BorderImage(White1()).BorderBackgroundColor(FLinearColor(0, 0, 0, .55f)).Padding(FMargin(56, 44)).HAlign(HAlign_Center).VAlign(VAlign_Fill)
	[
		SNew(SBox).WidthOverride(1660)
		[
			SNew(SBorder).BorderImage(Box(Panel, 12.f, Line, 1.5f)).Padding(16)
			[
				HBOX
				+ SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(168)[Nav]]
				+ SHorizontalBox::Slot().AutoWidth().Padding(14, 0)[SNew(SBox).WidthOverride(1)[SNew(SBorder).BorderImage(White1()).BorderBackgroundColor(Line)]]
				+ SHorizontalBox::Slot().FillWidth(1.f)
				[
					VBOX
					VFILL[Body]
					VAUTO.Padding(0, 8, 0, 0)[SNew(STextBlock).Font(Font(12, true)).Text_Lambda([PC] { return FText::FromString(PC->GetWorld()->GetTimeSeconds() - PC->LastReplyTime < 9.f ? PC->LastReply : FString()); }).ColorAndOpacity(Accent).AutoWrapText(true)]
				]
			]
		]
	];
}

static TSharedRef<SWidget> StockCard(ATCPlayerController* PC, ETCRes R)
{
	auto V = [PC, R] { const ATCOffice* O = PC->Home(); return O ? O->Stock[R] : 0.f; };
	auto D = [PC, R] { const ATCOffice* O = PC->Home(); return O ? O->Stats.Rate[R] : 0.f; };
	return Framed(VBOX
		VAUTO[HBOX HAUTO[SNew(SBox).WidthOverride(9).HeightOverride(9)[SNew(SBorder).BorderImage(Box(TC::ResColor(R), 4.f))]] HAUTO.Padding(7, 0, 0, 0)[Text(TC::ResName(R), 11, Dim, true)]]
		VAUTO.Padding(0, 4, 0, 0)[Live([V] { return TC::Num(V()); }, 21, White, true)]
		VAUTO[LiveColor([D, R] { return R == ETCRes::Power || R == ETCRes::Samples ? FString(TEXT(" ")) : FString::Printf(TEXT("%+.1f per hour"), D()); }, [D] { return D() < 0 ? Warn : Good; }, 10)]);
}

TSharedRef<SWidget> STCRoot::TabOverview()
{
	ATCPlayerController* PC = Owner.Get();
	auto O = [PC] { return PC->Home(); };
	TSharedRef<SHorizontalBox> Res = HBOX;
	for (int32 i = 0; i < 8; ++i) Res->AddSlot().FillWidth(1.f).Padding(i ? 8 : 0, 0, 0, 0)[StockCard(PC, ETCRes(i))];

	auto Row = [](const FString& N, TFunction<FString()> V, TFunction<float()> B, TFunction<FLinearColor()> C) -> TSharedRef<SWidget>
	{
		return VBOX VAUTO[HBOX HFILL[Text(N, 12, Dim)] HAUTO[LiveColor(V, C, 12, true)]] VAUTO.Padding(0, 4, 0, 9)[Bar(B, C, 5)];
	};
	TSharedRef<SVerticalBox> Health = VBOX;
	Health->AddSlot().AutoHeight().Padding(0, 0, 0, 10)[Title(TEXT("The office"))];
	Health->AddSlot().AutoHeight()[Row(TEXT("Building condition"), [O] { return O() ? FString::Printf(TEXT("%.0f%%"), O()->Stats.Condition) : FString(); }, [O] { return O() ? O()->Stats.Condition / 100.f : 0.f; }, [O] { return Level(O() ? O()->Stats.Condition / 100.f : 0.f); })];
	Health->AddSlot().AutoHeight()[Row(TEXT("Power"), [O] { return O() ? FString::Printf(TEXT("%.0f of %.0f kW used, %.0f kWh stored"), O()->Stats.PowerUse, O()->Stats.PowerMake, O()->Stock[ETCRes::Power]) : FString(); }, [O] { return O() ? FMath::Min(1.f, O()->Stats.PowerMake / FMath::Max(1.f, O()->Stats.PowerUse)) : 0.f; }, [O] { return O() && O()->Stats.PowerRatio > .97f ? Accent : Bad; })];
	Health->AddSlot().AutoHeight()[Row(TEXT("Morale"), [O] { return O() ? FString::Printf(TEXT("%.0f%%"), O()->Stats.Sanity) : FString(); }, [O] { return O() ? O()->Stats.Sanity / 100.f : 0.f; }, [O] { return Level(O() ? O()->Stats.Sanity / 100.f : 0.f); })];
	Health->AddSlot().AutoHeight()[Row(TEXT("Fed"), [O] { return O() ? FString::Printf(TEXT("%.0f%%"), O()->Stats.Hunger) : FString(); }, [O] { return O() ? O()->Stats.Hunger / 100.f : 0.f; }, [O] { return Level(O() ? O()->Stats.Hunger / 100.f : 0.f); })];
	Health->AddSlot().AutoHeight()[Row(TEXT("Beds"), [O] { return O() ? FString::Printf(TEXT("%d people, %d beds"), O()->Stats.Pop, O()->Stats.Beds) : FString(); }, [O] { return O() ? float(O()->Stats.Beds) / FMath::Max(1, O()->Stats.Pop) : 0.f; }, [O] { return O() && O()->Stats.Beds >= O()->Stats.Pop ? Accent : Warn; })];
	Health->AddSlot().AutoHeight()[Row(TEXT("Protection"), [O] { return O() ? FString::Printf(TEXT("%.0f"), O()->Stats.Protection) : FString(); }, [O] { return O() ? O()->Stats.Protection / 1500.f : 0.f; }, [] { return FLinearColor(.35f, .60f, .98f); })];
	Health->AddSlot().AutoHeight()[HBOX HAUTO[Text(TEXT("Storage per item"), 12, Dim)] HFILL[SNew(SSpacer)] HAUTO[Live([O] { return O() ? TC::Num(O()->Stats.Cap) : FString(); }, 12, White, true)]];

	TSharedRef<SVerticalBox> Crew = VBOX;
	Crew->AddSlot().AutoHeight().Padding(0, 0, 0, 10)[Title(TEXT("Crew"))];
	for (int32 i = 0; i < 13; ++i)
	{
		Crew->AddSlot().AutoHeight().Padding(0, 0, 0, 6)
		[HBOX HAUTO[SNew(SBox).WidthOverride(8).HeightOverride(8)[SNew(SBorder).BorderImage(Box(TC::RoleColor(ETCRole(i)), 4.f))]] HFILL.Padding(8, 0, 0, 0)[Text(TC::RoleName(ETCRole(i)), 12)] HAUTO[Live([O, i] { return O() ? FString::FromInt(O()->Stats.Roles[i]) : FString(); }, 13, White, true)]];
	}

	TSharedRef<SVerticalBox> Ai = VBOX;
	auto Tg = [PC, O](const FString& N, bool FTCAutopilot::* M, const FString& Tip) { return Toggle(N, [O, M] { return O() && O()->Auto.*M; }, [PC, O, M](bool b) { if (!O()) return; FTCAutopilot A = O()->Auto; A.*M = b; O()->Auto = A; PC->ServerAutopilot(A); }, Tip); };
	Ai->AddSlot().AutoHeight().Padding(0, 0, 0, 10)[Title(TEXT("What the staff may decide alone"))];
	Ai->AddSlot().AutoHeight().Padding(0, 0, 0, 7)[Tg(TEXT("Give civilians a job"), &FTCAutopilot::bAssign, TEXT("Managers fill missing roles with civilians."))];
	Ai->AddSlot().AutoHeight().Padding(0, 0, 0, 7)[Tg(TEXT("Build and dig rooms"), &FTCAutopilot::bBuild, TEXT("Managers order dormitories, storage, labs and power when they are needed."))];
	{
		auto Step = [PC, O](int32 Way)
		{
			static const int32 L[] = {0, 100, 200, 300, 500, 750, 1000, 1500, 2000, 3000, 5000, 7500, 10000, 20000, 50000};
			if (!O()) return;
			FTCAutopilot A = O()->Auto;
			int32 i = 0;
			while (i < UE_ARRAY_COUNT(L) - 1 && L[i] < A.Savings) ++i;
			A.Savings = L[FMath::Clamp(i + Way, 0, int32(UE_ARRAY_COUNT(L)) - 1)];
			O()->Auto = A;
			PC->ServerAutopilot(A);
		};
		Ai->AddSlot().AutoHeight().Padding(0, 0, 0, 9)[HBOX
			HFILL[Live([O] { return O() ? FString::Printf(TEXT("Savings they may not touch: %d"), O()->Auto.Savings) : FString(); }, 12)]
			HAUTO.Padding(6, 0, 4, 0)[SNew(SBox).WidthOverride(32)[Btn(TEXT("-"), [Step] { Step(-1); }, nullptr, 12, nullptr, TEXT("Managers only build on their own while this much money stays in the box. You can always spend it."))]]
			HAUTO[SNew(SBox).WidthOverride(32)[Btn(TEXT("+"), [Step] { Step(1); }, nullptr, 12, nullptr, TEXT("Managers only build on their own while this much money stays in the box. You can always spend it."))]]];
	}
	Ai->AddSlot().AutoHeight().Padding(0, 0, 0, 7)[Tg(TEXT("Take in survivors"), &FTCAutopilot::bRecruit, TEXT("Survivors who follow the signal are let in while there are free beds and food."))];
	Ai->AddSlot().AutoHeight().Padding(0, 0, 0, 7)[Tg(TEXT("Defend when the alarm sounds"), &FTCAutopilot::bDefend, TEXT("Guards and soldiers man the roof and the doors."))];
	Ai->AddSlot().AutoHeight().Padding(0, 0, 0, 12)[Toggle(TEXT("Choose research projects"), [PC] { return ATCGameState::Get(PC)->bAutoResearch; }, [PC](bool b) { ATCGameState::Get(PC)->bAutoResearch = b; PC->ServerAutoResearch(b); })];
	Ai->AddSlot().AutoHeight()[HBOX HFILL.Padding(0, 0, 6, 0)[Btn(TEXT("Sound the alarm"), [PC] { PC->ServerAlarm(true); }, &Danger())] HFILL[Btn(TEXT("All clear"), [PC] { PC->ServerAlarm(false); })]];

	// ---- the Directors themselves
	auto Gs = [PC] { return ATCGameState::Get(PC); };
	Ai->AddSlot().AutoHeight().Padding(0, 20, 0, 10)[Title(TEXT("Directors"))];
	Ai->AddSlot().AutoHeight().Padding(0, 0, 0, 6)[SNew(STextBlock).AutoWrapText(true).Font(Font(12)).ColorAndOpacity(White).Text_Lambda([Gs]
	{
		const FTCToday& D = Gs()->Today;
		return FText::FromString(D.Stage ? FString::Printf(TEXT("Briefing: %d of %d are at the table."), D.Here, D.Called) : D.Theme != ETCTheme::None && Gs()->Hours < D.Until ? FString::Printf(TEXT("Today is about %s: %s until 20:00."), *FString(TCDuty::ThemeName(D.Theme)).ToLower(), *TCDuty::ThemeGain(D.Theme, D.Power)) : FString(TEXT("No plan for today. Briefings: 5 to 12, at the table in the Meeting Room, or ask a manager.")));
	})];
	Ai->AddSlot().AutoHeight().Padding(0, 0, 0, 6)[SNew(STextBlock).AutoWrapText(true).Font(Font(12)).ColorAndOpacity_Lambda([Gs] { return FSlateColor(Gs()->Today.Met < 40 ? Warn : White); }).Text_Lambda([Gs] { return FText::FromString(FString::Printf(TEXT("%d %% of the staff met a Director within the last day. They work better for it."), Gs()->Today.Met)); })];
	Ai->AddSlot().AutoHeight()[SNew(STextBlock).AutoWrapText(true).Font(Font(12)).ColorAndOpacity_Lambda([O] { return FSlateColor(O() && O()->Stats.Drip ? Warn : White); }).Text_Lambda([O]
	{
		static const TCHAR* const L[] = {TEXT("Newcomers: one every 2 hours, and whoever follows the signal."), TEXT("Newcomers are turned away: no free bed."), TEXT("Newcomers are turned away: not enough food."), TEXT("Newcomers are not let in."), TEXT("Newcomers: the office is full.")};
		return FText::FromString(O() ? L[FMath::Min<int32>(O()->Stats.Drip, 4)] : TEXT(""));
	})];

	TSharedRef<SVerticalBox> War = VBOX;
	War->AddSlot().AutoHeight().Padding(0, 0, 0, 10)[Title(TEXT("Outside"))];
	static const TCHAR* Ph[] = {TEXT("Docile"), TEXT("Hostile"), TEXT("Reformed"), TEXT("Tangled")};
	static const FLinearColor Pc[] = {FLinearColor(.6f, .68f, .72f), Bad, FLinearColor(.55f, .75f, .98f), FLinearColor(.72f, .32f, .98f)};
	for (int32 i = 0; i < 4; ++i) War->AddSlot().AutoHeight().Padding(0, 0, 0, 5)[HBOX HFILL[Text(Ph[i], 12, Pc[i])] HAUTO[Live([PC, i] { return FString::FromInt(ATCGameState::Get(PC)->Census[i]); }, 13, White, true)]];
	War->AddSlot().AutoHeight().Padding(0, 4, 0, 10)[Live([PC] { const ATCGameState* GS = ATCGameState::Get(PC); return FString::Printf(TEXT("%d destroyed so far, %d of ours lost"), GS->Kills, GS->Deaths); }, 11, Dim)];
	War->AddSlot().AutoHeight().Padding(0, 6, 0, 8)[Title(TEXT("Superweapons"))];
	static const TCHAR* Sw[] = {TEXT("Artillery"), TEXT("Orbital lance"), TEXT("Tactical missile"), TEXT("Singularity")};
	for (int32 i = 0; i < 4; ++i)
	{
		War->AddSlot().AutoHeight().Padding(0, 0, 0, 5)[HBOX HFILL[Text(Sw[i], 12)] HAUTO[LiveColor([PC, i] { bool b = false; if (const ATCOffice* H = PC->Home()) for (TActorIterator<ATCBuildable> It(PC->GetWorld()); It; ++It) if (It->Def && It->Def->Func == ETCFunc::Superweapon && int32(It->Def->Param) == i + 1) b = true; const float Cd = ATCGameState::Get(PC)->SuperCooldown[i + 1]; return b ? (Cd > 0 ? FString::Printf(TEXT("ready in %.1f h"), Cd) : FString(TEXT("READY"))) : FString(TEXT("not built")); }, [PC, i] { return ATCGameState::Get(PC)->SuperCooldown[i + 1] > 0 ? Warn : White; }, 12, true)]];
	}
	War->AddSlot().AutoHeight().Padding(0, 6, 0, 0)[Text(TEXT("Aim them with the Command Designator."), 10, Dim, false, true)];

	return VBOX
		VAUTO[HBOX HFILL[Live([O] { return O() ? O()->OfficeName : FString(); }, 22, White, true)] HAUTO[LiveColor([O] { return O() && O()->bAlarm ? FString(TEXT("UNDER ATTACK")) : FString(TEXT("All quiet")); }, [O] { return O() && O()->bAlarm ? Bad : Good; }, 14, true)]]
		VAUTO.Padding(0, 12, 0, 12)[Res]
		VFILL
		[
			HBOX
			+ SHorizontalBox::Slot().FillWidth(1.15f)[Framed(Health, Card, 16)]
			+ SHorizontalBox::Slot().FillWidth(.85f).Padding(10, 0)[Framed(Crew, Card, 16)]
			+ SHorizontalBox::Slot().FillWidth(1.f)[Framed(Ai, Card, 16)]
			+ SHorizontalBox::Slot().FillWidth(.9f).Padding(10, 0, 0, 0)[Framed(War, Card, 16)]
		];
}

// ------------------------------------------------------------------ people
void STCRoot::SyncPeople()
{
	ATCPlayerController* PC = Owner.Get();
	TArray<TSharedPtr<FTCPerson>> N;
	for (const FTCPerson& P : PC->PeopleView)
	{
		if (RoleFilter >= 0 && int32(P.Role) != RoleFilter) continue;
		TSharedPtr<FTCPerson>* Old = People.FindByPredicate([&](const TSharedPtr<FTCPerson>& Q) { return Q->Id == P.Id; });
		if (Old) { **Old = P; N.Add(*Old); }
		else N.Add(MakeShared<FTCPerson>(P));
	}
	N.Sort([](const TSharedPtr<FTCPerson>& A, const TSharedPtr<FTCPerson>& B) { return A->Role != B->Role ? A->Role < B->Role : A->Name < B->Name; });
	const bool bSame = N == People;
	People = N;
	if (PeopleList.IsValid() && !bSame) PeopleList->RequestListRefresh();
}

TSharedRef<SWidget> STCRoot::TabPeople()
{
	ATCPlayerController* PC = Owner.Get();
	SyncPeople();
	OnRefresh = [this] { SyncPeople(); };
	TSharedRef<SWrapBox> F = SNew(SWrapBox).UseAllottedSize(true).InnerSlotPadding(FVector2D(5, 5));
	F->AddSlot()[Btn(TEXT("Everyone"), [this] { RoleFilter = -1; SyncPeople(); }, nullptr, 11)];
	for (int32 i = 0; i < 13; ++i) F->AddSlot()[Btn(TC::RoleName(ETCRole(i)), [this, i] { RoleFilter = i; SyncPeople(); }, nullptr, 11)];
	auto Cell = [](TSharedRef<SWidget> W, float Wd) { return SNew(SBox).WidthOverride(Wd).VAlign(VAlign_Center)[W]; };
	auto Head = [&](const TCHAR* S, float Wd) { return Cell(Text(S, 10, Dim, true), Wd); };
	return VBOX
		VAUTO[Text(TEXT("People"), 22, White, true)]
		VAUTO.Padding(0, 10)[F]
		VAUTO.Padding(12, 2, 0, 4)[HBOX HAUTO[Head(TEXT("NAME"), 210)] HAUTO[Head(TEXT("ROLE"), 190)] HAUTO[Head(TEXT("HEALTH"), 96)] HAUTO[Head(TEXT("FOOD"), 96)] HAUTO[Head(TEXT("WATER"), 96)] HAUTO[Head(TEXT("SANITY"), 96)] HAUTO[Head(TEXT("ENERGY"), 96)] HAUTO[Head(TEXT("SKILL"), 60)] HAUTO[Head(TEXT("KILLS"), 54)] HAUTO[Head(TEXT("SQUAD"), 130)]]
		VFILL
		[
			SAssignNew(PeopleList, SListView<TSharedPtr<FTCPerson>>).ListItemsSource(&People).SelectionMode(ESelectionMode::None)
			.OnGenerateRow_Lambda([PC, Cell](TSharedPtr<FTCPerson> P, const TSharedRef<STableViewBase>& T) -> TSharedRef<ITableRow>
			{
				auto B = [P](float FTCPerson::* M) { return SNew(SBox).Padding(FMargin(0, 0, 18, 0))[Bar([P, M] { return P.Get()->*M / 100.f; }, [P, M] { return Level(P.Get()->*M / 100.f); }, 5)]; };
				TSharedRef<SWidget> Role = SNew(SComboButton).ButtonStyle(&Button()).HasDownArrow(false).IsFocusable(false).ContentPadding(FMargin(3, 0))
					.ButtonContent()[LiveColor([P] { return P->Mods ? FString::Printf(TEXT("%s (%d)"), TC::RoleName(P->Role), TCLab::Count(P->Mods)) : P->Lab ? FString(TEXT("In the Soldier Lab")) : FString(TC::RoleName(P->Role)); }, [P] { return TC::RoleColor(P->Role); }, 11, true)]
					.OnGetMenuContent_Lambda([PC, P]() -> TSharedRef<SWidget>
					{
						TSharedRef<SVerticalBox> M = VBOX;
						for (int32 i = 0; i < 13; ++i)
						{
							if (ETCRole(i) == ETCRole::Supersoldier || P->Mods) continue;
							M->AddSlot().AutoHeight().Padding(1)[Btn(TC::RoleName(ETCRole(i)), [PC, P, i] { PC->ServerAssign(P->Id, ETCRole(i)); FSlateApplication::Get().DismissAllMenus(); }, &Ghost(), 11)];
						}
						if (P->Role == ETCRole::Civilian || P->Mods) M->AddSlot().AutoHeight().Padding(1)[Btn(TEXT("To the Soldier Lab"), [PC, P] { PC->ServerToLab(P->Id); FSlateApplication::Get().DismissAllMenus(); }, &Danger(), 11, nullptr, TEXT("Walks to the pedestal in the Soldier Lab and waits for you at the console"))];
						return SNew(SBorder).BorderImage(Box(Ink, 6.f, Line, 1.f)).Padding(6)[M];
					});
				TSharedRef<SWidget> Sq = SNew(SComboButton).ButtonStyle(&Button()).HasDownArrow(false).IsFocusable(false).ContentPadding(FMargin(3, 0))
					.ButtonContent()[Live([PC, P] { const FTCSquad* S = ATCGameState::Get(PC)->Squad(P->Squad); return P->bRoad ? FString(TEXT("transport")) : S ? S->Name : FString(TEXT("none")); }, 11)]
					.OnGetMenuContent_Lambda([PC, P]() -> TSharedRef<SWidget>
					{
						TSharedRef<SVerticalBox> M = VBOX;
						for (const FTCSquad& S : ATCGameState::Get(PC)->Squads) { const int32 Id = S.Id; M->AddSlot().AutoHeight().Padding(1)[Btn(S.Name, [PC, P, Id] { PC->ServerSquadAdd(Id, P->Id); FSlateApplication::Get().DismissAllMenus(); }, &Ghost(), 11)]; }
						M->AddSlot().AutoHeight().Padding(1)[Btn(TEXT("New squad"), [PC, P] { PC->ServerSquadAdd(0, P->Id); FSlateApplication::Get().DismissAllMenus(); }, &Ghost(), 11)];
						M->AddSlot().AutoHeight().Padding(1)[Btn(TEXT("No squad"), [PC, P] { PC->ServerSquadAdd(-1, P->Id); FSlateApplication::Get().DismissAllMenus(); }, &Ghost(), 11)];
						return SNew(SBorder).BorderImage(Box(Ink, 6.f, Line, 1.f)).Padding(6)[M];
					});
				return SNew(STableRow<TSharedPtr<FTCPerson>>, T).Padding(FMargin(0, 2)).ShowSelection(false)
				[
					SNew(SBorder).BorderImage(Box(Card, 5.f)).Padding(FMargin(12, 6))
					[
						HBOX HAUTO[Cell(Live([P] { return P->Name; }, 12, White, true), 210)] HAUTO[Cell(SNew(SBox).Padding(FMargin(0, 0, 14, 0))[Role], 190)]
						HAUTO[Cell(B(&FTCPerson::Health), 96)] HAUTO[Cell(B(&FTCPerson::Food), 96)] HAUTO[Cell(B(&FTCPerson::Water), 96)] HAUTO[Cell(B(&FTCPerson::Sanity), 96)] HAUTO[Cell(B(&FTCPerson::Energy), 96)]
						HAUTO[Cell(Live([P] { return FString::Printf(TEXT("%.0f"), P->Skill * 100); }, 12), 60)] HAUTO[Cell(Live([P] { return FString::FromInt(P->Kills); }, 12), 54)] HAUTO[Cell(Sq, 130)]
					]
				];
			})
		];
}

// ------------------------------------------------------------------ research
TSharedRef<SWidget> STCRoot::TabResearch()
{
	ATCPlayerController* PC = Owner.Get();
	auto GS = [PC] { return ATCGameState::Get(PC); };
	TSharedRef<SHorizontalBox> Cols = HBOX;
	for (int32 b = 0; b < int32(ETCBranch::Count); ++b)
	{
		TSharedRef<SVerticalBox> V = VBOX;
		V->AddSlot().AutoHeight().Padding(0, 0, 0, 8)[Text(TCCat::BranchName(ETCBranch(b)), 12, TCCat::BranchColor(ETCBranch(b)), true)];
		for (const FTCTechDef& D : TCCat::Techs())
		{
			if (int32(D.Branch) != b) continue;
			const FName Id = D.Id;
			const float Cost = D.Cost;
			FString Tip = D.Desc;
			for (const FName& R : D.Req) if (const FTCTechDef* Q = TCCat::Tech(R)) Tip += FString::Printf(TEXT("\nNeeds: %s"), Q->Name);
			auto St = [GS, Id] { const ATCGameState* G = GS(); return G->Techs.Contains(Id) ? 3 : G->CurrentTech == Id ? 2 : G->TechQueue.Contains(Id) ? 1 : G->CanResearch(Id) ? 0 : -1; };
			const FLinearColor Bc = TCCat::BranchColor(ETCBranch(b));
			V->AddSlot().AutoHeight().Padding(0, 0, 0, 5)
			[
				SNew(SButton).ButtonStyle(&Button()).IsFocusable(false).ContentPadding(FMargin(0)).ToolTipText(FText::FromString(Tip))
				.OnClicked_Lambda([PC, Id, St] { Sound(); const int32 S = St(); if (S == 3) return FReply::Handled(); PC->ServerResearch(Id, S >= 1 ? 2 : 1); return FReply::Handled(); })
				[
					VBOX
					VAUTO[LiveColor([D] { return FString(D.Name); }, [St] { const int32 S = St(); return S == 3 ? Good : S == 2 ? Accent : S == 1 ? White : S == 0 ? White : Dim; }, 11, true)]
					VAUTO[LiveColor([GS, St, Cost, Id, Drops = D.Samples] { const int32 S = St(); return S == 3 ? FString(TEXT("done")) : S == 2 ? FString::Printf(TEXT("%.0f / %.0f"), GS()->TechProgress, Cost) : S == 1 ? FString::Printf(TEXT("queued #%d"), GS()->TechQueue.IndexOfByKey(Id) + 1) : (Drops > 0 ? FString::Printf(TEXT("%.0f points, %d samples"), Cost, Drops) : FString::Printf(TEXT("%.0f points"), Cost)); }, [St, Bc] { return St() >= 1 ? Accent : Dim; }, 9)]
					VAUTO.Padding(0, 3, 0, 0)[Bar([GS, St, Cost] { const int32 S = St(); return S == 3 ? 1.f : S == 2 ? GS()->TechProgress / Cost : 0.f; }, [Bc] { return Bc; }, 2)]
				]
			];
		}
		Cols->AddSlot().FillWidth(1.f).Padding(b ? 9 : 0, 0, 0, 0)[SNew(SScrollBox).ScrollBarThickness(FVector2D(4, 4)) + SScrollBox::Slot()[V]];
	}
	return VBOX
		VAUTO[HBOX HFILL[Text(TEXT("Research"), 22, White, true)] HAUTO[Toggle(TEXT("Staff choose projects when the queue is empty"), [GS] { return GS()->bAutoResearch; }, [PC, GS](bool b) { GS()->bAutoResearch = b; PC->ServerAutoResearch(b); })]]
		VAUTO.Padding(0, 10)[Framed(HBOX
			HFILL[VBOX VAUTO[Live([GS] { const FTCTechDef* D = TCCat::Tech(GS()->CurrentTech); return D ? FString::Printf(TEXT("%s"), D->Name) : FString(TEXT("No project")); }, 16, White, true)] VAUTO[Live([GS] { const FTCTechDef* D = TCCat::Tech(GS()->CurrentTech); return D ? FString(D->Desc) : FString(TEXT("Click a technology to start it. Requirements are queued automatically.")); }, 12, Dim)]
				VAUTO.Padding(0, 8, 0, 0)[Bar([GS] { const FTCTechDef* D = TCCat::Tech(GS()->CurrentTech); return D ? GS()->TechProgress / D->Cost : 0.f; }, [] { return Accent; }, 6)]]
			HAUTO.Padding(26, 0, 0, 0)[VBOX VAUTO[Live([GS] { return FString::Printf(TEXT("%.1f points per hour"), GS()->ResearchRate); }, 14, Accent, true)] VAUTO[Live([GS] { const FTCTechDef* D = TCCat::Tech(GS()->CurrentTech); return D && GS()->ResearchRate > .01f ? FString::Printf(TEXT("%.1f hours left"), (D->Cost - GS()->TechProgress) / GS()->ResearchRate) : FString(TEXT("Researchers work in labs")); }, 11, Dim)]], Card, 14)]
		VFILL[Cols];
}

// ------------------------------------------------------------------ floor plan
FLinearColor STCPlanView::RoomColor(ETCRoom T)
{
	switch (T)
	{
	case ETCRoom::Corridor: case ETCRoom::Lobby: return FLinearColor(.12f, .15f, .17f);
	case ETCRoom::Stairs: return FLinearColor(.30f, .30f, .32f);
	case ETCRoom::Lab: case ETCRoom::ServerRoom: return FLinearColor(.08f, .30f, .46f);
	case ETCRoom::Containment: case ETCRoom::SuperweaponLab: return FLinearColor(.30f, .10f, .42f);
	case ETCRoom::SoldierLab: return FLinearColor(.05f, .42f, .46f);
	case ETCRoom::Director: return FLinearColor(.44f, .30f, .07f);
	case ETCRoom::Range: return FLinearColor(.30f, .33f, .10f);
	case ETCRoom::Infirmary: case ETCRoom::Counseling: return FLinearColor(.42f, .12f, .20f);
	case ETCRoom::Cafeteria: case ETCRoom::Hydroponics: return FLinearColor(.12f, .34f, .12f);
	case ETCRoom::Barracks: case ETCRoom::Armory: case ETCRoom::Bunker: return FLinearColor(.24f, .27f, .10f);
	case ETCRoom::Dormitory: case ETCRoom::Restroom: return FLinearColor(.16f, .20f, .38f);
	case ETCRoom::Storage: case ETCRoom::Workshop: case ETCRoom::Garage: return FLinearColor(.36f, .22f, .08f);
	case ETCRoom::PowerPlant: case ETCRoom::WaterPlant: return FLinearColor(.40f, .34f, .06f);
	case ETCRoom::Command: case ETCRoom::Meeting: case ETCRoom::Radio: return FLinearColor(.06f, .34f, .32f);
	default: return FLinearColor(.20f, .24f, .28f);
	}
}

void STCPlanView::Construct(const FArguments& A, ATCPlayerController* PC) { Owner = PC; SetCanTick(false); }
double STCPlanView::Scale(const FGeometry& G) const { return FMath::Min(G.GetLocalSize().X / (Half().X * 2.0), G.GetLocalSize().Y / (Half().Y * 2.0)); }
FIntPoint STCPlanView::CellAt(const FGeometry& G, const FVector2D& S) const { const FVector2D P = (G.AbsoluteToLocal(S) - FVector2D(G.GetLocalSize()) * .5) / Scale(G); return FIntPoint(FMath::FloorToInt32(P.X), FMath::FloorToInt32(P.Y)); }

FTCRoom STCPlanView::Draft() const
{
	FTCRoom R;
	const FTCRoomDef* D = TCCat::Room(Type);
	const FIntPoint A = bDrag ? Start : Hover, B = bDrag ? Hover : Hover + FIntPoint(D ? D->MinW - 1 : 1, D ? D->MinH - 1 : 1);
	R.Type = Type;
	R.Floor = int8(Floor);
	R.X = int16(FMath::Min(A.X, B.X)); R.Y = int16(FMath::Min(A.Y, B.Y));
	R.W = uint8(FMath::Clamp(FMath::Abs(A.X - B.X) + 1, 1, 16)); R.H = uint8(FMath::Clamp(FMath::Abs(A.Y - B.Y) + 1, 1, 16));
	if (D && Type == ETCRoom::SoldierLab) { R.W = uint8(D->MinW); R.H = uint8(D->MinH); }                  // comes in one size
	return R;
}

FReply STCPlanView::OnMouseButtonDown(const FGeometry& G, const FPointerEvent& E)
{
	Hover = CellAt(G, E.GetScreenSpacePosition());
	const ATCOffice* O = Owner.IsValid() ? Owner->Home() : nullptr;
	if (E.GetEffectingButton() == EKeys::LeftMouseButton) { Start = Hover; bDrag = true; return FReply::Handled().CaptureMouse(AsShared()); }
	if (E.GetEffectingButton() == EKeys::RightMouseButton && O)
	{
		for (const FTCRoom& R : O->Rooms) if (R.Floor == Floor && R.Contains(Hover.X, Hover.Y)) { Owner->ServerDemolish(R.Id); Sound(); break; }
		return FReply::Handled();
	}
	return FReply::Unhandled();
}
FReply STCPlanView::OnMouseButtonUp(const FGeometry& G, const FPointerEvent& E)
{
	if (!bDrag || E.GetEffectingButton() != EKeys::LeftMouseButton) return FReply::Unhandled();
	Hover = CellAt(G, E.GetScreenSpacePosition());
	if (Hover == Start) bDrag = false;                                    // a click places the smallest size
	const FTCRoom R = Draft();
	bDrag = false;
	if (Owner.IsValid()) { Owner->ServerRoom(R); Sound(TEXT("Place")); }
	return FReply::Handled().ReleaseMouseCapture();
}
FReply STCPlanView::OnMouseMove(const FGeometry& G, const FPointerEvent& E) { Hover = CellAt(G, E.GetScreenSpacePosition()); return FReply::Handled(); }

int32 STCPlanView::OnPaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 L, const FWidgetStyle& S, bool bEn) const
{
	const ATCOffice* O = Owner.IsValid() ? Owner->Home() : nullptr;
	const FVector2D Z = G.GetLocalSize(), C = Z * .5;
	const double K = Scale(G);
	auto Rect = [&](int32 Ly, double X, double Y, double W, double H, const FLinearColor& Col) { FSlateDrawElement::MakeBox(Out, Ly, G.ToPaintGeometry(FVector2D(W, H), FSlateLayoutTransform(C + FVector2D(X, Y) * K)), White1(), ESlateDrawEffect::None, Col); };
	auto RectC = [&](int32 Ly, const FTCRoom& R, double In, const FLinearColor& Col) { FSlateDrawElement::MakeBox(Out, Ly, G.ToPaintGeometry(FVector2D(R.W * K - In * 2, R.H * K - In * 2), FSlateLayoutTransform(C + FVector2D(R.X * K + In, R.Y * K + In))), Box(FLinearColor::White, 4.f), ESlateDrawEffect::None, Col); };
	FSlateDrawElement::MakeBox(Out, L, G.ToPaintGeometry(), Box(FLinearColor::White, 8.f), ESlateDrawEffect::None, FLinearColor(.008f, .012f, .015f));
	const FIntPoint H = Half();
	for (int32 x = -H.X; x <= H.X; ++x) Rect(L + 1, x, -H.Y, .7 / K, H.Y * 2, FLinearColor(1, 1, 1, .035f));
	for (int32 y = -H.Y; y <= H.Y; ++y) Rect(L + 1, -H.X, y, H.X * 2, .7 / K, FLinearColor(1, 1, 1, .035f));
	if (!O) return L + 2;
	const TSharedRef<FSlateFontMeasure> M = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	for (const FTCRoom& R : O->Rooms)
	{
		if (R.Floor != Floor)
		{
			if (Floor == 1 && R.Floor == 0) RectC(L + 1, R, 1, FLinearColor(1, 1, 1, .02f));
			continue;
		}
		FLinearColor Col = RoomColor(R.Type);
		const bool bHov = R.Contains(Hover.X, Hover.Y);
		if (bHov) Col *= 1.5f;
		Col.A = R.Built < 1.f ? .4f : .95f;
		RectC(L + 2, R, 1.2, Col);
		if (R.Built < 1.f) FSlateDrawElement::MakeBox(Out, L + 3, G.ToPaintGeometry(FVector2D((R.W * K - 8) * R.Built, 4), FSlateLayoutTransform(C + FVector2D(R.X * K + 4, (R.Y + R.H) * K - 8))), White1(), ESlateDrawEffect::None, Accent);
		if (R.Type != ETCRoom::Corridor)
		{
			const FSlateFontInfo F = Font(R.W * K > 86 ? 10 : 8, true);
			FString N = R.Type == ETCRoom::Stairs ? TEXT("Core") : TC::RoomName(R.Type);
			if (R.Type == ETCRoom::Director)
			{
				const ATCGameState* Gs = ATCGameState::Get(Owner.Get());
				const FTCDirector* Who = Gs ? Gs->Directors.FindByPredicate([&](const FTCDirector& X) { return X.Room == R.Id; }) : nullptr;
				N = Who ? Who->Name : FString(TEXT("Free office"));
			}
			const FVector2D Tz = M->Measure(N, F);
			if (Tz.X > R.W * K - 6) N = N.Left(FMath::Max(1, int32(N.Len() * (R.W * K - 8) / Tz.X)));
			const FVector2D T2 = M->Measure(N, F);
			FSlateDrawElement::MakeText(Out, L + 4, G.ToPaintGeometry(FVector2D(1, 1), FSlateLayoutTransform(C + FVector2D((R.X + R.W * .5) * K - T2.X / 2, (R.Y + R.H * .5) * K - T2.Y / 2))), N, F, ESlateDrawEffect::None, FLinearColor(1, 1, 1, .92f));
		}
	}
	// where people stand right now
	for (TActorIterator<ATCNpc> It(Owner->GetWorld()); It; ++It)
	{
		if (It->Home != O || It->bDead) continue;
		const FVector P = O->ToLocal(It->GetActorLocation());
		if (O->FloorAt(It->GetActorLocation().Z) != Floor || FMath::Abs(P.X) > H.X * 400 || FMath::Abs(P.Y) > H.Y * 400) continue;
		FSlateDrawElement::MakeBox(Out, L + 5, G.ToPaintGeometry(FVector2D(5, 5), FSlateLayoutTransform(C + FVector2D(P.X, P.Y) / 400.0 * K - FVector2D(2.5, 2.5))), Box(FLinearColor::White, 2.5f), ESlateDrawEffect::None, TC::RoleColor(It->Look.Role));
	}
	if (const ATCCharacter* Me = Owner->Me())
	{
		const FVector P = O->ToLocal(Me->GetActorLocation());
		if (O->FloorAt(Me->GetActorLocation().Z - 60) == Floor) FSlateDrawElement::MakeBox(Out, L + 6, G.ToPaintGeometry(FVector2D(10, 10), FSlateLayoutTransform(C + FVector2D(P.X, P.Y) / 400.0 * K - FVector2D(5, 5))), Box(Accent, 5.f, FLinearColor::White, 1.5f), ESlateDrawEffect::None, Accent);
	}
	if (Hover.X < 900 && !O->Rooms.ContainsByPredicate([&](const FTCRoom& R) { return R.Floor == Floor && R.Contains(Hover.X, Hover.Y); }))
	{
		const FTCRoom D = Draft();
		FString Why;
		const ATCGameState* GS = ATCGameState::Get(Owner.Get());
		const bool b = TCPlan::CanPlace(O->Rooms, D, GS->HasTech(TEXT("eng_wings")), Why);
		RectC(L + 5, D, 1, b ? FLinearColor(.1f, .8f, .7f, .35f) : FLinearColor(1.f, .15f, .1f, .28f));
		const FTCStock Cost = O->RoomCost(D);
		const FString T = b ? FString::Printf(TEXT("%s %dx%d   %s money, %s materials"), TC::RoomName(D.Type), D.W, D.H, *TC::Num(Cost[ETCRes::Money]), *TC::Num(Cost[ETCRes::Materials])) : Why;
		FSlateDrawElement::MakeText(Out, L + 7, G.ToPaintGeometry(FVector2D(1, 1), FSlateLayoutTransform(FVector2D(14, Z.Y - 26))), T, Font(12, true), ESlateDrawEffect::None, b ? Accent : Warn);
	}
	return L + 8;
}

TSharedRef<SWidget> STCRoot::TabOffice()
{
	ATCPlayerController* PC = Owner.Get();
	TSharedPtr<STCPlanView> V;
	SAssignNew(V, STCPlanView, PC);
	V->Floor = PlanFloor;
	V->Type = PlanType;
	TSharedRef<SVerticalBox> Types = VBOX;
	for (const FTCRoomDef& D : TCCat::Rooms())
	{
		if (!D.bBuildable) continue;
		const ETCRoom T = D.Type;
		const FName Tech = D.Tech;
		Types->AddSlot().AutoHeight().Padding(0, 0, 0, 4)
		[
			SNew(SButton).ButtonStyle(&Button()).IsFocusable(false).ContentPadding(FMargin(0)).ToolTipText(FText::FromString(D.Desc))
			.OnClicked_Lambda([this, V, T] { Sound(); PlanType = V->Type = T; return FReply::Handled(); })
			[
				HBOX HAUTO[SNew(SBox).WidthOverride(12).HeightOverride(24)[SNew(SBorder).BorderImage(Box(STCPlanView::RoomColor(T) * 1.6f, 3.f))]]
				HFILL.Padding(8, 0, 0, 0)[VBOX VAUTO[LiveColor([T] { return FString(TC::RoomName(T)); }, [V, T] { return V->Type == T ? Accent : White; }, 12, true)] VAUTO[LiveColor([PC, D, Tech] { const FTCTechDef* Q = TCCat::Tech(Tech); return ATCGameState::Get(PC)->HasTech(Tech) ? FString::Printf(TEXT("%.0f money, %.0f mat. per cell%s"), D.MoneyPerCell, D.MatPerCell, D.bUnderOnly ? TEXT(", underground") : TEXT("")) : FString::Printf(TEXT("needs %s"), Q ? Q->Name : TEXT("research")); }, [PC, Tech] { return ATCGameState::Get(PC)->HasTech(Tech) ? Dim : Warn; }, 9)]]
			]
		];
	}
	TSharedRef<SHorizontalBox> Floors = HBOX;
	const ATCOffice* O = PC->Home();
	const int32 Low = O ? TCPlan::Lowest(O->Rooms) : 0;
	for (int32 F = 1; F >= Low; --F)
	{
		Floors->AddSlot().AutoWidth().Padding(0, 0, 5, 0)[Btn(F == 1 ? FString(TEXT("Upper")) : F == 0 ? FString(TEXT("Ground")) : FString::Printf(TEXT("B%d"), -F), [this, V, F] { PlanFloor = V->Floor = F; }, nullptr, 12)];
	}
	Floors->AddSlot().AutoWidth().Padding(12, 0, 0, 0)[Btn(TEXT("Dig a new level"), [PC, this] { PC->ServerDig(); }, &Primary(), 12, nullptr, O ? FString::Printf(TEXT("%.0f money, %.0f materials"), O->DigCost()[ETCRes::Money], O->DigCost()[ETCRes::Materials]) : FString())];
	return VBOX
		VAUTO[HBOX HFILL[Text(TEXT("Office"), 22, White, true)] HAUTO[Text(TEXT("Drag to order a room. Right click clears one. Above ground: two floors. Below: as deep as you like."), 11, Dim)]]
		VAUTO.Padding(0, 10)[HBOX HFILL[Floors] HAUTO[Live([V] { return V->Floor > 0 ? FString(TEXT("Upper floor")) : V->Floor == 0 ? FString(TEXT("Ground floor")) : FString::Printf(TEXT("Basement level %d"), -V->Floor); }, 14, Accent, true)]]
		VFILL
		[
			HBOX
			+ SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(268)[SNew(SScrollBox).ScrollBarThickness(FVector2D(4, 4)) + SScrollBox::Slot()[Types]]]
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(12, 0, 0, 0)[V.ToSharedRef()]
		];
}

// ------------------------------------------------------------------ map
void STCMap::Construct(const FArguments& A, ATCPlayerController* PC, TFunction<void(int32)> P)
{
	Owner = PC;
	Pick = P;
	SetClipping(EWidgetClipping::ClipToBounds);
	if (const APawn* Me = PC->GetPawn()) Center = FVector2D(FMath::Clamp((Me->GetActorLocation().X + TC::WorldHalf) / (TC::WorldHalf * 2), .3, .7), FMath::Clamp((Me->GetActorLocation().Y + TC::WorldHalf) / (TC::WorldHalf * 2), .3, .7));
}
FVector2D STCMap::ToScreen(const FGeometry& G, const FVector& W) const
{
	const FVector2D Z = G.GetLocalSize();
	const double K = FMath::Max(Z.X, Z.Y) * Zoom;
	return Z * .5 + (FVector2D((W.X + TC::WorldHalf) / (TC::WorldHalf * 2), (W.Y + TC::WorldHalf) / (TC::WorldHalf * 2)) - Center) * K;
}
FVector STCMap::ToWorld(const FGeometry& G, const FVector2D& S) const
{
	const FVector2D Z = G.GetLocalSize();
	const FVector2D U = (S - Z * .5) / (FMath::Max(Z.X, Z.Y) * Zoom) + Center;
	return FVector(U.X * TC::WorldHalf * 2 - TC::WorldHalf, U.Y * TC::WorldHalf * 2 - TC::WorldHalf, 0);
}
FReply STCMap::OnMouseWheel(const FGeometry& G, const FPointerEvent& E)
{
	const FVector2D S = G.AbsoluteToLocal(E.GetScreenSpacePosition());
	const FVector W = ToWorld(G, S);
	Zoom = FMath::Clamp(Zoom * (E.GetWheelDelta() > 0 ? 1.22 : 1 / 1.22), 1.0, 14.0);
	const FVector2D Z = G.GetLocalSize();
	Center = FVector2D((W.X + TC::WorldHalf) / (TC::WorldHalf * 2), (W.Y + TC::WorldHalf) / (TC::WorldHalf * 2)) - (S - Z * .5) / (FMath::Max(Z.X, Z.Y) * Zoom);
	return FReply::Handled();
}
FReply STCMap::OnMouseButtonDown(const FGeometry& G, const FPointerEvent& E)
{
	if (E.GetEffectingButton() == EKeys::LeftMouseButton) { bDrag = true; Moved = 0; return FReply::Handled().CaptureMouse(AsShared()); }
	if (E.GetEffectingButton() == EKeys::RightMouseButton && Owner.IsValid())
	{
		const FVector W = ToWorld(G, G.AbsoluteToLocal(E.GetScreenSpacePosition()));
		if (const FTCSquad* S = Owner->CurrentSquad()) { Owner->ServerSquad(S->Id, ETCSquadOrder::AttackMove, W, (W - FVector(S->Anchor)).Rotation().Yaw); Sound(TEXT("Beep")); }
		return FReply::Handled();
	}
	return FReply::Unhandled();
}
FReply STCMap::OnMouseMove(const FGeometry& G, const FPointerEvent& E)
{
	Mouse = G.AbsoluteToLocal(E.GetScreenSpacePosition());
	if (bDrag)
	{
		const FVector2D Z = G.GetLocalSize();
		const FVector2D D = FVector2D(E.GetCursorDelta()) / G.Scale;
		Moved += D.Size();
		Center -= D / (FMath::Max(Z.X, Z.Y) * Zoom);
		Center.X = FMath::Clamp(Center.X, 0.0, 1.0);
		Center.Y = FMath::Clamp(Center.Y, 0.0, 1.0);
	}
	return FReply::Handled();
}
FReply STCMap::OnMouseButtonUp(const FGeometry& G, const FPointerEvent& E)
{
	if (!bDrag) return FReply::Unhandled();
	bDrag = false;
	if (Moved < 5 && Owner.IsValid())
	{
		const FVector2D S = G.AbsoluteToLocal(E.GetScreenSpacePosition());
		const ATCGameState* GS = ATCGameState::Get(Owner.Get());
		for (const ATCOffice* O : GS->Offices) if (O && FVector2D::Distance(ToScreen(G, O->GetActorLocation()), S) < 16) { Selected = O->Index; if (Pick) Pick(Selected); Sound(); break; }
	}
	return FReply::Handled().ReleaseMouseCapture();
}

int32 STCMap::OnPaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 L, const FWidgetStyle& St, bool bEn) const
{
	const ATCPlayerController* PC = Owner.Get();
	const ATCGameState* GS = PC ? ATCGameState::Get(PC) : nullptr;
	if (!GS) return L;
	const FVector2D Z = G.GetLocalSize();
	const double K = FMath::Max(Z.X, Z.Y) * Zoom;
	auto Bx = [&](int32 Ly, const FVector2D& P, const FVector2D& S, const FSlateBrush* B, const FLinearColor& C) { FSlateDrawElement::MakeBox(Out, Ly, G.ToPaintGeometry(S, FSlateLayoutTransform(P)), B, ESlateDrawEffect::None, Tinted(B, C)); };
	auto Tx = [&](const FString& S, const FVector2D& P, int32 Sz, const FLinearColor& C, bool bB = true)
	{
		const FSlateFontInfo F = Font(Sz, bB);
		const FVector2D W = FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(S, F);
		FSlateDrawElement::MakeText(Out, L + 7, G.ToPaintGeometry(FVector2D(1, 1), FSlateLayoutTransform(P - FVector2D(W.X / 2 - 1, -1))), S, F, ESlateDrawEffect::None, FLinearColor(0, 0, 0, .85f));
		FSlateDrawElement::MakeText(Out, L + 8, G.ToPaintGeometry(FVector2D(1, 1), FSlateLayoutTransform(P - FVector2D(W.X / 2, 0))), S, F, ESlateDrawEffect::None, C);
	};
	Bx(L, FVector2D::ZeroVector, Z, White1(), FLinearColor(.01f, .014f, .017f));
	Bx(L + 1, Z * .5 - Center * K, FVector2D(K, K), Texture(TEXT("/Game/Textures/Generated/T_WorldMap_D")), FLinearColor(.82f, .86f, .88f));
	// known presence of the ink
	if (GS->Trolls && GS->Trolls->Heat.Num() == 4096)
	{
		const double C = K / 64.0;
		for (int32 y = 0; y < 64; ++y)
		{
			for (int32 x = 0; x < 64; ++x)
			{
				const uint8 H = GS->Trolls->Heat[y * 64 + x];
				if (!H) continue;
				const FVector2D P = Z * .5 - Center * K + FVector2D(x, y) * C;
				if (P.X < -C || P.Y < -C || P.X > Z.X || P.Y > Z.Y) continue;
				Bx(L + 2, P, FVector2D(C, C), White1(), FLinearColor(.9f, .06f, .03f, FMath::Min(.5f, H / 255.f * .55f)));
			}
		}
	}
	auto Line2 = [&](const FVector2D& A, const FVector2D& B, const FLinearColor& C, float W) { TArray<FVector2f> P = {FVector2f(A), FVector2f(B)}; FSlateDrawElement::MakeLines(Out, L + 4, G.ToPaintGeometry(), P, ESlateDrawEffect::None, C, true, W); };
	if (GS->Trolls)
	{
		for (const FTCHerdBlip& B : GS->Trolls->Blips)
		{
			const FVector2D P = ToScreen(G, FVector(B.Pos.X, B.Pos.Y, 0));
			const FLinearColor C = B.bHostile ? Bad : FLinearColor(.75f, .80f, .84f);
			const double R = 6 + FMath::Sqrt(double(B.Count)) * 1.6;
			if (B.Goal.SizeSquared() > 1) { const FVector2D D = (ToScreen(G, FVector(B.Goal.X, B.Goal.Y, 0)) - P).GetSafeNormal(); Line2(P, P + D * (R + 22), C, 2.f); }
			Bx(L + 5, P - FVector2D(R, R), FVector2D(R * 2, R * 2), Box(FLinearColor(C.R, C.G, C.B, .30f), 60.f, C, 1.5f), FLinearColor::White);
			Tx(FString::FromInt(B.Count), P - FVector2D(0, 7), 9, White);
		}
	}
	for (const ATCOffice* O : GS->Offices)
	{
		if (!O) continue;
		const FVector2D P = ToScreen(G, O->GetActorLocation());
		const FLinearColor C = O->IsHQ() ? Accent : !O->bKnown ? FLinearColor(.35f, .38f, .40f) : O->Type == ETCOfficeType::Overrun ? Bad : O->Stats.Pop <= 0 ? FLinearColor(.5f, .5f, .5f) : O->bAlarm ? Warn : O->Relation > 65 ? Good : FLinearColor(.85f, .88f, .55f);
		const double R = O->IsHQ() ? 9 : 7;
		if (Selected == O->Index) Bx(L + 5, P - FVector2D(R + 5, R + 5), FVector2D(R + 5, R + 5) * 2, Box(FLinearColor(0, 0, 0, 0), 5.f, FLinearColor::White, 2.f), FLinearColor::White);
		Bx(L + 6, P - FVector2D(R, R), FVector2D(R, R) * 2, Box(C, 3.f, FLinearColor::Black, 1.5f), FLinearColor::White);
		if (O->bKnown || O->IsHQ()) Tx(O->IsHQ() ? TEXT("HEADQUARTERS") : *O->OfficeName, P + FVector2D(0, R + 3), 10, White);
		else if (Zoom > 2) Tx(TEXT("unknown building"), P + FVector2D(0, R + 3), 9, Dim);
	}
	for (const FTCMission& M : GS->Missions)
	{
		if (M.State > 1) continue;
		const FVector2D P = ToScreen(G, M.Loc) + FVector2D(0, -16);
		Bx(L + 6, P - FVector2D(6, 6), FVector2D(12, 12), Box(TC::AlertColor(ETCAlert::Mission), 6.f, FLinearColor::Black, 1.5f), FLinearColor(1, 1, 1, M.State == 1 ? 1.f : .7f));
		if (M.State == 1 || Zoom > 2.2) Tx(M.Title, P - FVector2D(0, 22), 9, TC::AlertColor(ETCAlert::Mission));
	}
	auto Known = [GS](int32 I) { return I == 0 || (GS->Offices.IsValidIndex(I) && GS->Offices[I] && GS->Offices[I]->bKnown); };
	const FLinearColor Gold(.95f, .72f, .25f);
	for (TActorIterator<ATCVehicle> It(PC->GetWorld()); It; ++It)
	{
		// vehicles of other offices only up close, and only when we know them
		if (It->Haul || (It->Base != 0 && (Zoom < 5 || !Known(FMath::Max(0, It->Base))))) continue;
		const FVector2D P = ToScreen(G, It->GetActorLocation());
		Bx(L + 6, P - FVector2D(4, 4), FVector2D(8, 8), Box(It->Base == 0 ? Gold : FLinearColor(.55f, .58f, .60f), 2.f, FLinearColor::Black, 1.f), FLinearColor::White);
		if (Zoom > 5 && It->Def) Tx(It->Def->Name, P + FVector2D(0, 5), 8, FLinearColor(.95f, .8f, .45f));
	}
	// supplies on the road
	for (const FTCHaul& H : GS->Hauls)
	{
		if (H.Step == ETCHaulStep::Done || !(H.bOurs || (Known(H.From) && Known(H.To)))) continue;
		const FLinearColor C = H.bAttacked ? Bad : H.bOurs ? Gold : FLinearColor(.72f, .76f, .78f);
		if (H.Step >= ETCHaulStep::Out && !H.bAir)
		{
			TArray<FVector>* W = Roads.Find(H.Id);
			if (!W) { const UTCTerrain* T = UTCTerrain::Get(PC); W = &Roads.Add(H.Id, T ? T->RoadRoute(H.From, H.To) : TArray<FVector>()); }
			TArray<FVector2f> Q;
			for (int32 i = 0; i < W->Num(); i += 3) Q.Add(FVector2f(ToScreen(G, (*W)[i])));
			if (Q.Num() > 1) FSlateDrawElement::MakeLines(Out, L + 3, G.ToPaintGeometry(), Q, ESlateDrawEffect::None, FLinearColor(C.R, C.G, C.B, H.bOurs ? .75f : .35f), true, H.bOurs ? 3.f : 2.f);
		}
		const FVector2D P = ToScreen(G, H.At);
		const double R = H.bOurs ? 7 : 5;
		Bx(L + 6, P - FVector2D(R + 2, R), FVector2D(R * 2 + 4, R * 2), Box(C, 2.f, FLinearColor::Black, 1.5f), FLinearColor::White);
		if (H.bOurs || Zoom > 3) Tx(H.bAttacked ? FString(TEXT("UNDER ATTACK")) : TC::Goods(H.Load), P - FVector2D(0, R + 15), 9, C);
	}
	for (const FTCSquad& S : GS->Squads)
	{
		if (S.Mission) continue;
		const FVector2D P = ToScreen(G, S.Anchor);
		Bx(L + 6, P - FVector2D(6, 6), FVector2D(12, 12), Box(FLinearColor(.25f, .85f, .35f), 3.f, FLinearColor::Black, 1.5f), FLinearColor::White);
		Tx(FString::Printf(TEXT("%s %d"), *S.Name, S.Count), P + FVector2D(0, 7), 9, FLinearColor(.5f, 1.f, .6f));
	}
	for (TActorIterator<ATCCharacter> It(PC->GetWorld()); It; ++It)
	{
		const FVector2D P = ToScreen(G, It->GetActorLocation());
		const bool bMe = *It == PC->GetPawn();
		const double A = FMath::DegreesToRadians(bMe ? PC->GetControlRotation().Yaw : It->GetActorRotation().Yaw);
		const FVector2D F(FMath::Cos(A), FMath::Sin(A)), R(-F.Y, F.X);
		TArray<FVector2f> T = {FVector2f(P + F * 12), FVector2f(P - F * 8 + R * 7), FVector2f(P - F * 4), FVector2f(P - F * 8 - R * 7), FVector2f(P + F * 12)};
		FSlateDrawElement::MakeLines(Out, L + 9, G.ToPaintGeometry(), T, ESlateDrawEffect::None, bMe ? FLinearColor::White : Accent, true, 2.5f);
		if (!bMe && It->GetPlayerState()) Tx(It->GetPlayerState()->GetPlayerName(), P + FVector2D(0, 12), 10, Accent);
	}
	Tx(TEXT("N"), FVector2D(Z.X - 24, 12), 14, White);
	const FVector W = ToWorld(G, Mouse);
	if (Mouse.X >= 0) Tx(FString::Printf(TEXT("%.0f m from HQ"), W.Size2D() / 100), FVector2D(90, Z.Y - 24), 10, Dim);
	return L + 10;
}

TSharedRef<SWidget> STCRoot::TabMap()
{
	ATCPlayerController* PC = Owner.Get();
	TSharedPtr<STCMap> M;
	SAssignNew(M, STCMap, PC, [this](int32 I) { MapOffice = I; });
	auto Of = [PC, this]() -> ATCOffice* { const ATCGameState* GS = ATCGameState::Get(PC); return GS->Offices.IsValidIndex(MapOffice) ? GS->Offices[MapOffice].Get() : nullptr; };
	TSharedRef<SVerticalBox> V = VBOX;
	V->AddSlot().AutoHeight()[Title(TEXT("Selected"))];
	V->AddSlot().AutoHeight().Padding(0, 10, 0, 0)[Live([Of] { return Of() ? (Of()->bKnown ? Of()->OfficeName : FString(TEXT("Unknown building"))) : FString(TEXT("Click an office")); }, 17, White, true)];
	V->AddSlot().AutoHeight()[Live([Of] { return Of() && Of()->bKnown ? FString::Printf(TEXT("%s  -  %s"), TC::OfficeTypeName(Of()->Type), *Of()->Specialty) : FString(); }, 12, Accent)];
	V->AddSlot().AutoHeight().Padding(0, 10, 0, 0)[Live([Of, PC] { if (!Of()) return FString(); const APawn* P = PC->GetPawn(); return FString::Printf(TEXT("%.0f m away\n%s"), P ? FVector::Dist2D(P->GetActorLocation(), Of()->GetActorLocation()) / 100 : 0, Of()->bKnown ? *FString::Printf(TEXT("%d people\nFriendship %.0f%%%s"), Of()->Stats.Pop, Of()->Relation, Of()->bAlarm ? TEXT("\nUNDER ATTACK") : TEXT("")) : TEXT("Nobody has answered the radio yet.")); }, 12, Dim)];
	V->AddSlot().AutoHeight().Padding(0, 14, 0, 0)[Btn(TEXT("Call on the radio"), [this, PC] { RadioOffice = MapOffice; PC->OpenTab(ETCTab::Radio); }, &Primary())];
	V->AddSlot().AutoHeight().Padding(0, 7, 0, 0)[Btn(TEXT("Let someone drive me there"), [this, PC] { PC->ServerAutoDrive(MapOffice); })];
	V->AddSlot().FillHeight(1.f)[SNew(SSpacer)];
	V->AddSlot().AutoHeight()[Text(TEXT("Drag to move, wheel to zoom.\nRight click sends your current squad there.\nRed fields: known Trollge presence. Scouts, radar, drones and allied offices reveal more."), 11, Dim, false, true)];
	return HBOX
		+ SHorizontalBox::Slot().FillWidth(1.f)[SNew(SBorder).BorderImage(Box(Ink, 8.f, Line, 1.f)).Padding(2)[M.ToSharedRef()]]
		+ SHorizontalBox::Slot().AutoWidth().Padding(12, 0, 0, 0)[SNew(SBox).WidthOverride(250)[Framed(V, Card, 14)]];
}

// ------------------------------------------------------------------ squads
TSharedRef<SWidget> STCRoot::TabSquads()
{
	ATCPlayerController* PC = Owner.Get();
	const ATCGameState* GS = ATCGameState::Get(PC);
	TSharedRef<SVerticalBox> V = VBOX;
	const int32 Shown = GS->Squads.Num();
	OnRefresh = [this, PC, Shown] { if (ATCGameState::Get(PC)->Squads.Num() != Shown) Rebuild(); };
	for (const FTCSquad& S0 : GS->Squads)
	{
		const int32 Id = S0.Id;
		auto S = [PC, Id] { return ATCGameState::Get(PC)->Squad(Id); };
		TSharedRef<SWrapBox> Ord = SNew(SWrapBox).UseAllottedSize(true).InnerSlotPadding(FVector2D(5, 5));
		static const ETCSquadOrder Os[] = {ETCSquadOrder::Follow, ETCSquadOrder::Hold, ETCSquadOrder::Defend, ETCSquadOrder::ReturnHome};
		for (ETCSquadOrder O : Os) Ord->AddSlot()[Btn(TC::OrderName(O), [PC, Id, O] { const APawn* P = PC->GetPawn(); PC->ActiveSquad = Id; PC->ServerSquad(Id, O, P ? P->GetActorLocation() - FVector(0, 0, 88) : FVector::ZeroVector, PC->GetControlRotation().Yaw); }, nullptr, 11)];
		TSharedRef<SWrapBox> Fo = SNew(SWrapBox).UseAllottedSize(true).InnerSlotPadding(FVector2D(5, 5));
		for (int32 f = 0; f < int32(ETCFormation::Count); ++f) Fo->AddSlot()[Btn(TC::FormationName(ETCFormation(f)), [PC, Id, f] { PC->ServerFormation(Id, ETCFormation(f)); }, nullptr, 11)];
		V->AddSlot().AutoHeight().Padding(0, 0, 0, 10)
		[Framed(VBOX
			VAUTO[HBOX HAUTO[Live([S] { return S() ? S()->Name : FString(); }, 17, White, true)] HAUTO.Padding(14, 0)[Live([S] { return S() ? FString::Printf(TEXT("%d strong, %.0f%% health, %s, %s"), S()->Count, S()->Health * 100, *FString(TC::OrderName(S()->Order)).ToLower(), *FString(TC::FormationName(S()->Formation)).ToLower()) : FString(); }, 12, Dim)] HFILL[SNew(SSpacer)]
				HAUTO.Padding(0, 0, 6, 0)[Btn(TEXT("Command this one"), [PC, Id] { PC->ActiveSquad = Id; }, PC->ActiveSquad == Id ? &Primary() : &Button(), 11)] HAUTO[Btn(TEXT("Disband"), [PC, Id, this] { PC->ServerDisband(Id); }, &Danger(), 11)]]
			VAUTO.Padding(0, 10, 0, 5)[Ord] VAUTO[Fo], Card, 14)];
	}
	if (Shown == 0) V->AddSlot().AutoHeight().Padding(0, 8)[Text(TEXT("No squads yet. Gather free soldiers and guards into one, then lead them in formation, load them into vehicles, or send them on missions."), 13, Dim, false, true)];
	auto Mus = [PC](int32 N) { return Btn(FString::Printf(TEXT("Gather %d"), N), [PC, N] { PC->ServerMuster(N); }, &Primary(), 12); };
	return VBOX
		VAUTO[HBOX HFILL[Text(TEXT("Squads"), 22, White, true)] HAUTO.Padding(0, 0, 6, 0)[Mus(4)] HAUTO.Padding(0, 0, 6, 0)[Mus(8)] HAUTO.Padding(0, 0, 6, 0)[Mus(16)] HAUTO[Mus(32)]]
		VAUTO.Padding(0, 8, 0, 12)[Live([PC] { const ATCOffice* O = PC->Home(); return O ? FString::Printf(TEXT("%d soldiers, %d guards, %d supersoldiers in the office. Train more on the People page; supersoldiers come from the Soldier Lab."), O->Stats.Roles[int32(ETCRole::Soldier)], O->Stats.Roles[int32(ETCRole::Guard)], O->Stats.Roles[int32(ETCRole::Supersoldier)]) : FString(); }, 12, Dim)]
		VFILL[SNew(SScrollBox) + SScrollBox::Slot()[V]];
}

// ------------------------------------------------------------------ missions
TSharedRef<SWidget> STCRoot::TabMissions()
{
	ATCPlayerController* PC = Owner.Get();
	const ATCGameState* GS = ATCGameState::Get(PC);
	TSharedRef<SVerticalBox> V = VBOX;
	for (const FTCMission& M : GS->Missions)
	{
		const int32 Id = M.Id;
		auto Q = [PC, Id] { return ATCGameState::Get(PC)->Mission(Id); };
		TSharedRef<SHorizontalBox> Act = HBOX;
		if (M.State == 0)
		{
			Act->AddSlot().AutoWidth().Padding(0, 0, 6, 0)[Btn(TEXT("Lead it yourself"), [PC, Id] { PC->ServerMission(Id, 0, true); PC->Close(); }, &Primary(), 12)];
			for (const FTCSquad& S : GS->Squads) if (!S.Mission) { const int32 Sq = S.Id; Act->AddSlot().AutoWidth().Padding(0, 0, 6, 0)[Btn(FString::Printf(TEXT("Send %s (%d)"), *S.Name, S.Count), [PC, Id, Sq] { PC->ServerMission(Id, Sq, false); }, nullptr, 12)]; }
			Act->AddSlot().AutoWidth()[Btn(TEXT("Decline"), [PC, Id] { PC->ServerCancelMission(Id); }, &Ghost(), 12)];
		}
		else if (M.State == 1) Act->AddSlot().AutoWidth()[Btn(TEXT("Abort"), [PC, Id] { PC->ServerCancelMission(Id); }, &Danger(), 12)];
		FString Rw;
		for (int32 i = 0; i < 8; ++i) if (M.Reward.V[i] > 0) Rw += FString::Printf(TEXT("%s%s %s"), Rw.IsEmpty() ? TEXT("") : TEXT(",  "), *TC::Num(M.Reward.V[i]), *FString(TC::ResName(ETCRes(i))).ToLower());
		const FLinearColor C = M.State == 2 ? Good : M.State == 3 ? Bad : M.State == 1 ? Accent : White;
		V->AddSlot().AutoHeight().Padding(0, 0, 0, 9)
		[Framed(VBOX
			VAUTO[HBOX HFILL[Text(M.Title, 15, C, true)] HAUTO[Live([Q] { const FTCMission* X = Q(); if (!X) return FString(TEXT("gone")); return X->State == 0 ? FString::Printf(TEXT("open for %.0f h, staff chance about %.0f%%"), X->HoursLeft, X->Odds * 100) : X->State == 1 ? (X->bPlayerLed ? FString::Printf(TEXT("%d of %d, %.0f h left"), X->Count, X->Goal, X->HoursLeft) : FString::Printf(TEXT("underway, back in %.1f h, %.0f%% chance"), X->HoursLeft, X->Odds * 100)) : X->State == 2 ? FString(TEXT("accomplished")) : FString(TEXT("failed")); }, 12, Dim)]]
			VAUTO.Padding(0, 4, 0, 2)[Text(M.Status, 12, White, false, true)]
			VAUTO.Padding(0, 0, 0, 8)[Text(Rw.IsEmpty() ? FString() : TEXT("Reward: ") + Rw, 11, TC::ResColor(ETCRes::Money))]
			VAUTO[Act], Card, 14)];
	}
	if (GS->Missions.Num() == 0) V->AddSlot().AutoHeight()[Text(TEXT("Scouts have nothing to report yet. New missions appear every few hours."), 13, Dim)];
	const uint32 Sig = GetTypeHash(GS->Missions.Num());
	return VBOX
		VAUTO[HBOX HFILL[Text(TEXT("Missions"), 22, White, true)] HAUTO[Btn(TEXT("Refresh"), [this] { Rebuild(); }, nullptr, 11)]]
		VAUTO.Padding(0, 6, 0, 12)[Text(TEXT("Lead a mission yourself, or let a squad handle it. Squads can lose people out there."), 12, Dim)]
		VFILL[SNew(SScrollBox) + SScrollBox::Slot()[V]];
}

// ------------------------------------------------------------------ radio
TSharedRef<SWidget> STCRoot::TabRadio()
{
	ATCPlayerController* PC = Owner.Get();
	const ATCGameState* GS = ATCGameState::Get(PC);
	// start with somebody who answers
	if (!GS->Offices.IsValidIndex(RadioOffice) || RadioOffice == 0) { RadioOffice = INDEX_NONE; for (const ATCOffice* O : GS->Offices) if (O && !O->IsHQ() && O->bKnown && O->Stats.Pop > 0) { RadioOffice = O->Index; break; } }
	TSharedRef<SVerticalBox> L = VBOX;
	for (const ATCOffice* O : GS->Offices)
	{
		if (!O || O->IsHQ()) continue;
		const int32 I = O->Index;
		TWeakObjectPtr<const ATCOffice> W = O;
		L->AddSlot().AutoHeight().Padding(0, 0, 0, 5)
		[
			SNew(SButton).ButtonStyle(RadioOffice == I ? &Primary() : &Button()).IsFocusable(false).ContentPadding(FMargin(2, 2)).OnClicked_Lambda([this, I] { Sound(); RadioOffice = I; Rebuild(); return FReply::Handled(); })
			[HBOX HFILL[VBOX VAUTO[Live([W] { return W.IsValid() ? W->OfficeName : FString(); }, 12, White, true)] VAUTO[Live([W] { return !W.IsValid() ? FString() : W->bKnown ? FString::Printf(TEXT("%s, %d people"), TC::OfficeTypeName(W->Type), W->Stats.Pop) : FString(TEXT("no contact yet")); }, 10, Dim)]] HAUTO[LiveColor([W] { return W.IsValid() && W->bKnown ? (W->bAlarm ? FString(TEXT("UNDER ATTACK")) : FString::Printf(TEXT("%.0f%%"), W->Relation)) : FString(TEXT("?")); }, [W] { return W.IsValid() && W->bAlarm ? Bad : W.IsValid() && W->Relation > 65 ? Good : Warn; }, 12, true)]]
		];
	}
	ATCOffice* Sel = GS->Offices.IsValidIndex(RadioOffice) ? GS->Offices[RadioOffice].Get() : nullptr;
	TSharedRef<SVerticalBox> R = VBOX;
	if (!Sel || Sel->IsHQ()) R->AddSlot().AutoHeight()[Text(TEXT("Pick a station. You need a working Radio Tower on the roof, or you have to be there in person."), 13, Dim, false, true)];
	else
	{
		const int32 I = Sel->Index;
		TWeakObjectPtr<ATCOffice> W = Sel;
		auto Say = [PC, I, this](ETCRadio X) { PC->ServerRadio(I, X, RadioRes, RadioAmount); };
		TSharedRef<SWrapBox> Rs = SNew(SWrapBox).UseAllottedSize(true).InnerSlotPadding(FVector2D(5, 5));
		for (ETCRes X : {ETCRes::Food, ETCRes::Water, ETCRes::Medicine, ETCRes::Materials, ETCRes::Ammo, ETCRes::Samples, ETCRes::Money}) Rs->AddSlot()[Btn(TC::ResName(X), [this, X] { RadioRes = X; Rebuild(); }, RadioRes == X ? &Primary() : &Button(), 11)];
		R->AddSlot().AutoHeight()[HBOX HFILL[Text(Sel->OfficeName, 19, White, true)] HAUTO[Live([W] { return W.IsValid() && W->bKnown ? FString::Printf(TEXT("%s, %s"), TC::OfficeTypeName(W->Type), *W->Specialty) : FString(TEXT("no contact yet")); }, 13, Accent)]];
		R->AddSlot().AutoHeight().Padding(0, 6, 0, 2)[HBOX HAUTO[Text(TEXT("Friendship"), 11, Dim)] HFILL.Padding(10, 0)[Bar([W] { return W.IsValid() ? W->Relation / 100.f : 0.f; }, [W] { return W.IsValid() && W->Relation > 65 ? Good : Warn; }, 6)]];
		R->AddSlot().AutoHeight().Padding(0, 4, 0, 0)[LiveColor([W] { const FString S = W.IsValid() && W->bKnown ? W->Shortages() : FString(); return S.IsEmpty() ? FString() : FString::Printf(TEXT("They are short of %s."), *S); }, [] { return Warn; }, 11, true)];
		R->AddSlot().AutoHeight().Padding(0, 4, 0, 12)[Live([W] { if (!W.IsValid() || !W->bKnown) return FString(); FString S = TEXT("They have about: "); for (int32 i = 0; i < 6; ++i) S += FString::Printf(TEXT("%s%s %s"), i ? TEXT(", ") : TEXT(""), *TC::Num(FMath::RoundToFloat(W->Stock.V[i] / 10) * 10), *FString(TC::ResName(ETCRes(i))).ToLower()); return S; }, 11, Dim)];
		R->AddSlot().AutoHeight().Padding(0, 0, 0, 12)[SNew(SWrapBox).UseAllottedSize(true).InnerSlotPadding(FVector2D(6, 6)) + SWrapBox::Slot()[Btn(TEXT("Call them"), [Say] { Say(ETCRadio::Status); }, &Primary())] + SWrapBox::Slot()[Btn(TEXT("Send us soldiers"), [Say] { Say(ETCRadio::Reinforce); })] + SWrapBox::Slot()[Btn(TEXT("Joint attack on the hills"), [Say] { Say(ETCRadio::JointAttack); })] + SWrapBox::Slot()[Btn(TEXT("Move in with us"), [Say] { Say(ETCRadio::Invite); })]];
		R->AddSlot().AutoHeight()[Title(TEXT("Supplies"))];
		R->AddSlot().AutoHeight().Padding(0, 10, 0, 8)[Rs];
		// who could carry it, and what waits on the road
		R->AddSlot().AutoHeight().Padding(0, 0, 0, 2)[Live([PC, W, I] { return W.IsValid() && W->bKnown ? FString::Printf(TEXT("Room on free vehicles: theirs %s, ours %s. On the road %s."), *TC::Num(UTCConvoys::Room(PC, I)), *TC::Num(UTCConvoys::Room(PC, 0)), *UTCConvoys::HoursText(UTCConvoys::Hours(PC, 0, I))) : FString(); }, 11, Dim)];
		R->AddSlot().AutoHeight().Padding(0, 0, 0, 10)[LiveColor([PC, I] { const ATCGameState* G = ATCGameState::Get(PC); const int32 N = G->RoadRisk.IsValidIndex(I) ? G->RoadRisk[I] : 0; return N == 0 ? FString(TEXT("The road is clear as far as anybody has seen.")) : N < UTCConvoys::TooMany ? FString::Printf(TEXT("%d hostile Trollge seen on the road, not enough to stop a transport."), N) : FString::Printf(TEXT("%d hostile Trollge seen on the road. Transports wait until it is clear."), N); }, [PC, I] { const ATCGameState* G = ATCGameState::Get(PC); const int32 N = G->RoadRisk.IsValidIndex(I) ? G->RoadRisk[I] : 0; return N == 0 ? Good : N < UTCConvoys::TooMany ? Dim : Bad; }, 11, true)];
		R->AddSlot().AutoHeight()[HBOX HFILL[SNew(SSlider).Style(&Slider()).MinValue(10.f).MaxValue(2000.f).Value_Lambda([this] { return RadioAmount; }).OnValueChanged_Lambda([this](float X) { RadioAmount = FMath::RoundToFloat(X / 10) * 10; }).IsFocusable(false)] HAUTO.Padding(14, 0, 0, 0)[SNew(SBox).WidthOverride(60)[Live([this] { return TC::Num(RadioAmount); }, 15, White, true)]]];
		R->AddSlot().AutoHeight().Padding(0, 10, 0, 0)[SNew(SWrapBox).UseAllottedSize(true).InnerSlotPadding(FVector2D(6, 6)) + SWrapBox::Slot()[Btn(TEXT("Ask for help"), [Say] { Say(ETCRadio::AskAid); })] + SWrapBox::Slot()[Btn(TEXT("Send as a gift"), [Say] { Say(ETCRadio::Gift); })]
			+ SWrapBox::Slot()[SNew(SButton).ButtonStyle(&Button()).IsFocusable(false).OnClicked_Lambda([Say] { Sound(); Say(ETCRadio::Buy); return FReply::Handled(); })[Live([this, W] { return FString::Printf(TEXT("Buy for %s"), *TC::Num(RadioAmount * UTCCommand::Price(RadioRes, true, W.Get()))); }, 12, White, true)]]
			+ SWrapBox::Slot()[SNew(SButton).ButtonStyle(&Button()).IsFocusable(false).OnClicked_Lambda([Say] { Sound(); Say(ETCRadio::Sell); return FReply::Handled(); })[Live([this, W] { return FString::Printf(TEXT("Sell for %s"), *TC::Num(RadioAmount * UTCCommand::Price(RadioRes, false, W.Get()))); }, 12, White, true)]]];
		R->AddSlot().AutoHeight().Padding(0, 10, 0, 0)[HBOX HAUTO[Btn(TEXT("Transports on the road"), [PC] { PC->OpenTab(ETCTab::Transports); }, &Ghost(), 11)] HFILL.Padding(8, 0, 0, 0)[Live([PC] { int32 N = 0; for (const FTCHaul& H : ATCGameState::Get(PC)->Hauls) N += H.bOurs && H.Step != ETCHaulStep::Done; return N ? FString::Printf(TEXT("%d of ours under way"), N) : FString(); }, 11, Accent)]];
		R->AddSlot().AutoHeight().Padding(0, 18, 0, 0)[SNew(SBorder).BorderImage(Box(Ink, 7.f, Line, 1.f)).Padding(16)[SNew(STextBlock).Text_Lambda([PC] { return FText::FromString(PC->LastReply.IsEmpty() ? TEXT("...static...") : *PC->LastReply); }).Font(Font(14)).ColorAndOpacity(FLinearColor(.60f, .95f, .88f)).AutoWrapText(true)]];
	}
	return VBOX
		VAUTO.Padding(0, 0, 0, 10)[Text(TEXT("Radio"), 22, White, true)]
		VFILL[HBOX + SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(360)[SNew(SScrollBox).ScrollBarThickness(FVector2D(4, 4)) + SScrollBox::Slot()[L]]] + SHorizontalBox::Slot().FillWidth(1.f).Padding(14, 0, 0, 0)[Framed(SNew(SScrollBox) + SScrollBox::Slot()[R], Card, 18)]];
}

// ------------------------------------------------------------------ vehicles
TSharedRef<SWidget> STCRoot::TabVehicles()
{
	ATCPlayerController* PC = Owner.Get();
	const ATCGameState* GS = ATCGameState::Get(PC);
	TSharedRef<SWrapBox> G = SNew(SWrapBox).UseAllottedSize(true).InnerSlotPadding(FVector2D(10, 10));
	for (const FTCVehicleDef& D : TCCat::Vehicles())
	{
		const FName Id = D.Id;
		const bool bT = GS->HasTech(D.Tech);
		const FTCTechDef* T = TCCat::Tech(D.Tech);
		G->AddSlot()
		[
			SNew(SBox).WidthOverride(334)
			[Framed(VBOX
				VAUTO[SNew(SBox).HeightOverride(138).HAlign(HAlign_Center).VAlign(VAlign_Center)[SNew(SBox).WidthOverride(246).HeightOverride(138)[SNew(SImage).Image(Icon(Id)).ColorAndOpacity(bT ? FLinearColor::White : FLinearColor(.25f, .27f, .3f, .8f))]]]
				VAUTO.Padding(0, 6, 0, 0)[Text(D.Name, 15, bT ? White : Dim, true)]
				VAUTO.Padding(0, 2, 0, 0)[SNew(SBox).HeightOverride(34)[Text(D.Desc, 11, Dim, false, true)]]
				VAUTO.Padding(0, 4, 0, 0)[Text(FString::Printf(TEXT("%d seats   %.0f km/h   armor %s"), D.Seats, D.MaxSpeed * 3.6f, *TC::Num(D.Hp)), 11, White)]
				VAUTO.Padding(0, 1, 0, 6)[Text(D.Cargo > 0.f ? FString::Printf(TEXT("carries %s supplies"), *TC::Num(D.Cargo)) : FString(TEXT("carries no supplies")), 11, D.Cargo > 0.f ? Accent : Dim, true)]
				VAUTO[bT ? Btn(FString::Printf(TEXT("Order: %s money, %s materials"), *TC::Num(D.Money), *TC::Num(D.Materials)), [PC, Id] { PC->ServerVehicle(Id); }, &Primary(), 11) : Btn(FString::Printf(TEXT("Research %s"), T ? T->Name : TEXT("")), [PC, T] { if (T) PC->ServerResearch(T->Id, 1); }, nullptr, 11)], Card, 12)]
		];
	}
	return VBOX
		VAUTO[Text(TEXT("Vehicles"), 22, White, true)]
		VAUTO.Padding(0, 6, 0, 12)[Text(TEXT("Delivered to a Vehicle Bay or Helipad if you built one, otherwise to the yard. A garage makes them a fifth cheaper and repairs them."), 12, Dim)]
		VFILL[SNew(SScrollBox) + SScrollBox::Slot()[G]];
}

// ------------------------------------------------------------------ transports
uint32 STCRoot::RoadState() const
{
	const ATCGameState* GS = ATCGameState::Get(Owner.Get());
	uint32 H = 7;
	if (GS) for (const FTCHaul& Q : GS->Hauls) H = HashCombineFast(H, uint32(Q.Id * 16 + int32(Q.Step)));
	for (TActorIterator<ATCVehicle> It(Owner->GetWorld()); It; ++It) if (It->Base == 0 && It->Hold() > 0.f && It->HpPct > 0.f) H = HashCombineFast(H, GetTypeHash(It->GetFName()));
	return H;
}

/** Nobody tells us about trips between offices we have never found. */
static bool KnownHaul(const ATCGameState* G, const FTCHaul& H)
{
	auto Known = [G](int32 I) { return I == 0 || (G->Offices.IsValidIndex(I) && G->Offices[I] && G->Offices[I]->bKnown); };
	return H.bOurs || (Known(H.From) && Known(H.To));
}

TSharedRef<SWidget> STCRoot::TabTransports()
{
	ATCPlayerController* PC = Owner.Get();
	const ATCGameState* GS = ATCGameState::Get(PC);
	auto Name = [GS](int32 I) { const ATCOffice* O = GS->Offices.IsValidIndex(I) ? GS->Offices[I].Get() : nullptr; return !O ? FString(TEXT("?")) : O->IsHQ() ? FString(TEXT("Headquarters")) : O->bKnown ? O->OfficeName : FString(TEXT("an unknown office")); };
	RoadSign = RoadState();
	RegisterActiveTimer(.5f, FWidgetActiveTimerDelegate::CreateLambda([this, Sign = RoadSign](double, float)
	{
		const ATCPlayerController* P = Owner.Get();
		if (!P || P->Panel != ETCPanel::Tablet || P->Tab != ETCTab::Transports || RoadSign != Sign) return EActiveTimerReturnType::Stop;
		if (RoadState() == Sign) return EActiveTimerReturnType::Continue;
		Rebuild();
		return EActiveTimerReturnType::Stop;
	}));

	TSharedRef<SVerticalBox> V = VBOX;
	TArray<FTCHaul> L = GS->Hauls;
	// ours first, the finished ones last
	L.StableSort([](const FTCHaul& A, const FTCHaul& B) { const int32 X = (A.Step == ETCHaulStep::Done ? 2 : 0) + !A.bOurs, Y = (B.Step == ETCHaulStep::Done ? 2 : 0) + !B.bOurs; return X != Y ? X < Y : A.Id > B.Id; });
	int32 Shown = 0;
	for (const FTCHaul& H : L)
	{
		if (!KnownHaul(GS, H)) continue;
		++Shown;
		const int32 Id = H.Id;
		auto Q = [PC, Id] { return ATCGameState::Get(PC)->Haul(Id); };
		const bool bDone = H.Step == ETCHaulStep::Done;
		TSharedRef<SHorizontalBox> Act = HBOX;
		if (H.bOurs && H.Step == ETCHaulStep::Wait) Act->AddSlot().AutoWidth().Padding(0, 0, 6, 0)[Btn(TEXT("Leave anyway"), [PC, Id] { PC->ServerHaul(Id, 1); }, &Danger(), 11, nullptr, TEXT("They leave although hostile Trollge were seen on the road."))];
		if (H.bOurs && H.Step <= ETCHaulStep::Out) Act->AddSlot().AutoWidth()[Btn(H.Step == ETCHaulStep::Out ? TEXT("Turn around") : TEXT("Call it off"), [PC, Id] { PC->ServerHaul(Id, 0); }, &Ghost(), 11)];
		const FString What = FString::Printf(TEXT("%s%s"), *TC::Goods(H.Load), H.Price > 0.f ? *FString::Printf(TEXT(" for %s money"), *TC::Num(H.Price)) : H.Deal == ETCDeal::Gift ? TEXT(" as a gift") : TEXT(" as help"));
		V->AddSlot().AutoHeight().Padding(0, 0, 0, 9)
		[Framed(VBOX
			VAUTO[HBOX HFILL[Text(H.bFetch ? FString::Printf(TEXT("%s  picks up at  %s"), *Name(H.From), *Name(H.To)) : FString::Printf(TEXT("%s  to  %s"), *Name(H.From), *Name(H.To)), 14, bDone ? Dim : H.bOurs ? White : FLinearColor(.75f, .80f, .83f), true)]
				HAUTO[LiveColor([PC, Q] { const FTCHaul* X = Q(); return X ? UTCConvoys::Describe(PC, *X) : FString(TEXT("gone")); }, [Q] { const FTCHaul* X = Q(); return !X ? Dim : X->bAttacked ? Bad : X->Step == ETCHaulStep::Done ? (X->Lost ? Warn : Good) : X->Step == ETCHaulStep::Wait ? Warn : Accent; }, 12, true)]]
			VAUTO.Padding(0, 3, 0, 0)[HBOX HFILL[Text(What, 12, bDone ? Dim : TC::ResColor(ETCRes::Money))] HAUTO[Live([Q] { const FTCHaul* X = Q(); return X && X->Step != ETCHaulStep::Done && X->Step != ETCHaulStep::Wait ? FString::Printf(TEXT("%d vehicle%s, crew of %d%s"), X->Cars, X->Cars == 1 ? TEXT("") : TEXT("s"), X->Crew, X->Lost ? *FString::Printf(TEXT(", %d lost"), X->Lost) : TEXT("")) : FString(); }, 11, Dim)]]
			VAUTO.Padding(0, bDone ? 0 : 7, 0, 0)[bDone ? SNullWidget::NullWidget : Bar([Q] { const FTCHaul* X = Q(); return X ? (X->Step == ETCHaulStep::Back ? 1.f - X->Progress : X->Progress) : 0.f; }, [Q] { const FTCHaul* X = Q(); return X && X->bAttacked ? Bad : X && X->Step == ETCHaulStep::Back ? Dim : Accent; }, 4)]
			VAUTO.Padding(0, H.bOurs && H.Step <= ETCHaulStep::Out ? 8 : 0, 0, 0)[Act], Card, 13)];
	}
	if (Shown == 0) V->AddSlot().AutoHeight().Padding(0, 6)[Text(TEXT("The roads are empty. Order or send supplies on the Radio page: soldiers of the sending office load a vehicle, drive there, unload and come back.\n\nOffices also help each other, but only when one of them runs short. Some days nobody drives at all."), 13, Dim, false, true)];

	TSharedRef<SVerticalBox> C = VBOX;
	C->AddSlot().AutoHeight()[HBOX HFILL[Title(TEXT("Our vehicles"))] HAUTO[Live([PC] { return FString::Printf(TEXT("room for %s right now"), *TC::Num(UTCConvoys::Room(PC, 0))); }, 12, Accent, true)]];
	C->AddSlot().AutoHeight().Padding(0, 5, 0, 10)[Text(TEXT("Soldiers may take the ones that are switched on. An order that does not fit needs a bigger vehicle, or more of them."), 11, Dim, false, true)];
	TArray<ATCVehicle*> Cars;
	for (TActorIterator<ATCVehicle> It(PC->GetWorld()); It; ++It) if (It->Base == 0 && It->Hold() > 0.f && It->HpPct > 0.f) Cars.Add(*It);
	Cars.Sort([](const ATCVehicle& A, const ATCVehicle& B) { return A.Hold() != B.Hold() ? A.Hold() > B.Hold() : A.GetName() < B.GetName(); });
	for (ATCVehicle* Car : Cars)
	{
		TWeakObjectPtr<ATCVehicle> W = Car;
		C->AddSlot().AutoHeight().Padding(0, 0, 0, 6)
		[SNew(SBorder).BorderImage(Box(Ink, 6.f, Line, 1.f)).Padding(FMargin(10, 7))
			[HBOX
				HAUTO.Padding(0, 0, 10, 0)[SNew(SBox).WidthOverride(76).HeightOverride(43)[SNew(SImage).Image(Icon(Car->Id))]]
				HFILL[VBOX
					VAUTO[HBOX HAUTO[Text(Car->Def ? Car->Def->Name : TEXT("Vehicle"), 12, White, true)] HAUTO.Padding(9, 0, 0, 0)[Text(FString::Printf(TEXT("carries %s"), *TC::Num(Car->Hold())), 11, Accent)]]
					VAUTO[Live([W, PC]
					{
						const ATCVehicle* X = W.Get();
						const ATCOffice* O = PC->Home();
						if (!X || !O) return FString(TEXT("gone"));
						const FString Hp = FString::Printf(TEXT("%.0f%% condition"), X->HpPct * 100);
						if (X->Haul) return FString::Printf(TEXT("supply transport, %s"), *Hp);
						if (X->NumRiders()) return FString::Printf(TEXT("in use, %s"), *Hp);
						const double D = FVector::Dist2D(X->GetActorLocation(), O->GetActorLocation()) / 100;
						return D < 120 ? FString::Printf(TEXT("in the yard, %s"), *Hp) : FString::Printf(TEXT("stands %.0f m away, %s"), D, *Hp);
					}, 10, Dim)]]
				HAUTO[Toggle(TEXT(""), [W] { return W.IsValid() && W->bForWork; }, [PC, W](bool b) { if (W.IsValid()) { W->bForWork = b; PC->ServerForWork(W.Get(), b); } }, TEXT("May soldiers take it for supply transports?"))]]];
	}
	if (Cars.Num() == 0) C->AddSlot().AutoHeight().Padding(0, 4)[Text(TEXT("We have nothing that could carry supplies."), 12, Warn, false, true)];
	C->AddSlot().AutoHeight().Padding(0, 8, 0, 0)[Btn(TEXT("Order more vehicles"), [PC] { PC->OpenTab(ETCTab::Vehicles); }, &Primary(), 12)];
	return VBOX
		VAUTO[HBOX HFILL[Text(TEXT("Transports"), 22, White, true)] HAUTO[Live([PC] { const ATCGameState* G = ATCGameState::Get(PC); int32 N = 0; for (const FTCHaul& H : G->Hauls) N += H.Step != ETCHaulStep::Done && H.Step != ETCHaulStep::Wait && KnownHaul(G, H); return FString::Printf(TEXT("%d on the road now   %d arrived so far   %d vehicles lost"), N, G->HaulsDone, G->HaulsLost); }, 12, Dim)]]
		VAUTO.Padding(0, 6, 0, 12)[Text(TEXT("Supplies travel by road, and the road belongs to the Trollge. When hostile ones were seen on it, a transport usually stays at home until it is clear."), 12, Dim)]
		VFILL[HBOX
			+ SHorizontalBox::Slot().FillWidth(1.55f)[SNew(SScrollBox) + SScrollBox::Slot()[V]]
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(14, 0, 0, 0)[Framed(SNew(SScrollBox) + SScrollBox::Slot()[C], Card, 16)]];
}

TSharedRef<SWidget> STCRoot::TabLog()
{
	ATCPlayerController* PC = Owner.Get();
	TSharedRef<SScrollBox> S = SNew(SScrollBox);
	for (const FTCAlertMsg& M : ATCGameState::Get(PC)->Log)
	{
		S->AddSlot().Padding(0, 0, 0, 5)[SNew(SBorder).BorderImage(Box(Card, 5.f)).Padding(FMargin(12, 7))[HBOX HAUTO[SNew(SBox).WidthOverride(110)[Text(FString::Printf(TEXT("Day %d  %02d:%02d"), int32(M.Hours / 24), int32(FMath::Fmod(M.Hours, 24.f)), int32(FMath::Frac(M.Hours) * 60)), 11, Dim)]] HAUTO.Padding(0, 0, 10, 0)[SNew(SBox).WidthOverride(8).HeightOverride(8)[SNew(SBorder).BorderImage(Box(TC::AlertColor(M.Type), 4.f))]] HFILL[Text(M.Text, 12, White, false, true)]]];
	}
	return VBOX VAUTO.Padding(0, 0, 0, 10)[Text(TEXT("Log"), 22, White, true)] VFILL[S];
}

// ================================================================== spawn menu
TSharedRef<SWidget> STCRoot::Spawn()
{
	ATCPlayerController* PC = Owner.Get();
	const ATCGameState* GS = ATCGameState::Get(PC);
	TArray<FString> Cats;
	for (const FTCObjectDef& D : TCCat::Objects()) Cats.AddUnique(D.Category);
	TSharedRef<SVerticalBox> Cv = VBOX;
	for (const FString& C : Cats) Cv->AddSlot().AutoHeight().Padding(0, 0, 0, 4)[Btn(C, [this, C] { Category = C; FindText.Empty(); Rebuild(); }, C == Category && FindText.IsEmpty() ? &Primary() : &Ghost(), 12)];
	TSharedPtr<SWrapBox> G;
	SAssignNew(G, SWrapBox).UseAllottedSize(true).InnerSlotPadding(FVector2D(8, 8));
	auto Fill = [this, PC, GS, G]
	{
		G->ClearChildren();
		for (const FTCObjectDef& D : TCCat::Objects())
		{
			if (FindText.IsEmpty() ? Category != D.Category : !(FString(D.Name).Contains(FindText) || FString(D.Desc).Contains(FindText))) continue;
			const FName Id = D.Id;
			const bool bT = GS->HasTech(D.Tech);
			const FTCTechDef* T = TCCat::Tech(D.Tech);
			FString Tip = D.Desc;
			if (D.Power != 0) Tip += FString::Printf(TEXT("\nPower %+.1f kW"), D.Power);
			if (!bT && T) Tip += FString::Printf(TEXT("\nResearch needed: %s"), T->Name);
			G->AddSlot()
			[
				SNew(SBox).WidthOverride(126)
				[
					SNew(SButton).ButtonStyle(&Button()).IsFocusable(false).ContentPadding(FMargin(-4, 0)).ToolTipText(FText::FromString(Tip))
					.OnClicked_Lambda([PC, Id] { Sound(); if (ATCCharacter* C = PC->Me()) C->BuildSelect(Id); PC->Close(); return FReply::Handled(); })
					[
						VBOX
						VAUTO.HAlign(HAlign_Center)[SNew(SBox).WidthOverride(104).HeightOverride(80)[SNew(SImage).Image(Icon(Id)).ColorAndOpacity(bT ? FLinearColor::White : FLinearColor(.22f, .24f, .27f, .7f))]]
						VAUTO.HAlign(HAlign_Center)[SNew(STextBlock).Text(FText::FromString(D.Name)).Font(Font(10, true)).ColorAndOpacity(bT ? White : Dim).Justification(ETextJustify::Center)]
						VAUTO.HAlign(HAlign_Center)[Text(D.Money > 0 ? FString::Printf(TEXT("%.0f mat  %.0f $"), D.Materials, D.Money) : FString::Printf(TEXT("%.0f mat"), D.Materials), 9, Dim)]
					]
				]
			];
		}
	};
	Fill();
	TSharedRef<SWrapBox> Fin = SNew(SWrapBox).UseAllottedSize(true).InnerSlotPadding(FVector2D(4, 4));
	auto Fb = [PC](const FString& N, uint8 F) { return Btn(N, [PC, F] { if (ATCCharacter* C = PC->Me()) C->Build.Finish = F; }, nullptr, 9); };
	Fin->AddSlot()[Fb(TEXT("Default"), 0)];
	for (int32 i = 0; i < TCCat::Finishes().Num(); ++i) Fin->AddSlot()[Fb(TCCat::Finishes()[i].Key, uint8(i + 1))];
	auto Bs = [PC]() -> FTCBuildState* { ATCCharacter* C = PC->Me(); return C ? &C->Build : nullptr; };
	TSharedRef<SWrapBox> Opt = SNew(SWrapBox).UseAllottedSize(true).InnerSlotPadding(FVector2D(12, 6));
	Opt->AddSlot()[Toggle(TEXT("Snap to grid"), [Bs] { return Bs() && Bs()->bGrid; }, [Bs](bool b) { if (Bs()) Bs()->bGrid = b; })];
	Opt->AddSlot()[Toggle(TEXT("New parts fall (physics)"), [Bs] { return Bs() && Bs()->bPhysics; }, [Bs](bool b) { if (Bs()) Bs()->bPhysics = b; })];
	for (float S : {0.f, 25.f, 50.f, 100.f, 200.f}) Opt->AddSlot()[Btn(S == 0 ? FString(TEXT("Grid: auto")) : FString::Printf(TEXT("%.2g m"), S / 100), [Bs, S] { if (Bs()) Bs()->Step = S; }, nullptr, 10)];
	TSharedPtr<SEditableTextBox> E;
	return SNew(SBox).HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(FMargin(0, 0, 0, 56))
	[
		SNew(SBox).WidthOverride(1240).HeightOverride(640)
		[
			SNew(SBorder).BorderImage(Box(Panel, 12.f, Line, 1.5f)).Padding(16)
			[
				HBOX
				+ SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(176)[VBOX VAUTO.Padding(4, 0, 0, 12)[Text(TEXT("SPAWN MENU"), 14, Accent, true)] VAUTO[Cv] VFILL[SNew(SSpacer)] VAUTO.Padding(4, 0, 0, 0)[Live([PC] { const ATCOffice* O = PC->Home(); return O ? FString::Printf(TEXT("%s materials\n%s money"), *TC::Num(O->Stock[ETCRes::Materials]), *TC::Num(O->Stock[ETCRes::Money])) : FString(); }, 12, White, true)]]]
				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(14, 0, 0, 0)
				[
					VBOX
					VAUTO[SAssignNew(E, SEditableTextBox).Style(&Edit()).HintText(FText::FromString(TEXT("Search everything..."))).Text(FText::FromString(FindText)).OnTextChanged_Lambda([this, Fill](const FText& T) { FindText = T.ToString(); Fill(); })]
					VFILL.Padding(0, 10)[SNew(SScrollBox).ScrollBarThickness(FVector2D(5, 5)) + SScrollBox::Slot()[G.ToSharedRef()]]
					VAUTO[Opt]
					VAUTO.Padding(0, 8, 0, 0)[SNew(SBox).Visibility_Lambda([this] { return Category == TEXT("Parts") && FindText.IsEmpty() ? EVisibility::Visible : EVisibility::Collapsed; })[Fin]]
				]
			]
		]
	];
}

// ================================================================== dialogue
TSharedRef<SWidget> STCRoot::Dialogue()
{
	ATCPlayerController* PC = Owner.Get();
	TWeakObjectPtr<ATCNpc> N = PC->TalkNpc;
	TSharedPtr<SScrollBox> Log;
	TSharedPtr<SWrapBox> Opts;
	TSharedPtr<SEditableTextBox> E;
	auto Send = [PC, N](const FString& T)
	{
		if (T.TrimStartAndEnd().IsEmpty() || !N.IsValid()) return;
		PC->Talk.Add({TEXT("You"), T});
		PC->ServerTalk(N.Get(), T);
		if (T == TEXT("Goodbye")) { FTimerHandle H; PC->GetWorldTimerManager().SetTimer(H, FTimerDelegate::CreateWeakLambda(PC, [PC] { if (PC->Panel == ETCPanel::Dialogue) PC->Close(); }), 1.1f, false); }
	};
	TSharedRef<SWidget> W = SNew(SBox).HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(FMargin(0, 0, 0, 40))
	[
		SNew(SBox).WidthOverride(980).HeightOverride(430)
		[
			SNew(SBorder).BorderImage(Box(Panel, 12.f, Line, 1.5f)).Padding(18)
			[
				VBOX
				VAUTO[HBOX HAUTO[Live([N] { return N.IsValid() ? N->PersonName : FString(); }, 19, White, true)] HAUTO.Padding(12, 3, 0, 0)[LiveColor([N] { return N.IsValid() ? FString(TC::RoleName(N->Look.Role)) : FString(); }, [N] { return N.IsValid() ? TC::RoleColor(N->Look.Role) : Dim; }, 13, true)] HFILL[SNew(SSpacer)]
					HAUTO.Padding(0, 0, 14, 0)[Live([N] { return N.IsValid() ? FString::Printf(TEXT("health %d   sanity %d"), N->HealthPct, N->SanityPct) : FString(); }, 11, Dim)] HAUTO[Btn(TEXT("Leave"), [PC] { PC->Close(); }, &Ghost(), 11)]]
				VFILL.Padding(0, 10)[SAssignNew(Log, SScrollBox)]
				VAUTO.Padding(0, 0, 0, 10)[SAssignNew(Opts, SWrapBox).UseAllottedSize(true).InnerSlotPadding(FVector2D(6, 6))]
				VAUTO[SAssignNew(E, SEditableTextBox).Style(&Edit()).HintText(FText::FromString(TEXT("Say anything: \"follow me\", \"go to the roof\", \"become a doctor\", \"build a lab\", \"research laser turrets\"...")))
					.OnTextCommitted_Lambda([Send, this](const FText& T, ETextCommit::Type C) { if (C == ETextCommit::OnEnter) { Send(T.ToString()); if (TSharedPtr<SEditableTextBox> X = StaticCastSharedPtr<SEditableTextBox>(Focus)) { X->SetText(FText::GetEmpty()); FSlateApplication::Get().SetKeyboardFocus(X); } if (OnRefresh) OnRefresh(); } })]
			]
		]
	];
	Focus = E;
	TWeakPtr<SScrollBox> Lw = Log;
	TWeakPtr<SWrapBox> Ow = Opts;
	OnRefresh = [PC, Lw, Ow, Send]
	{
		TSharedPtr<SScrollBox> L = Lw.Pin();
		TSharedPtr<SWrapBox> O = Ow.Pin();
		if (!L || !O) return;
		L->ClearChildren();
		for (const TPair<FString, FString>& T : PC->Talk)
		{
			const bool bMe = T.Key == TEXT("You");
			L->AddSlot().Padding(bMe ? FMargin(180, 0, 6, 7) : FMargin(0, 0, 180, 7)).HAlign(bMe ? HAlign_Right : HAlign_Left)[SNew(SBorder).BorderImage(Box(bMe ? FLinearColor(.02f, .17f, .16f, .95f) : Card, 8.f)).Padding(FMargin(13, 8))[Text(T.Value, 13, White, false, true)]];
		}
		L->ScrollToEnd();
		O->ClearChildren();
		for (const FString& S : PC->TalkOptions) O->AddSlot()[Btn(S, [Send, S] { Send(S); }, nullptr, 11)];
	};
	OnRefresh();
	return W;
}

// ================================================================== loadout
TSharedRef<SWidget> STCRoot::Loadout()
{
	ATCPlayerController* PC = Owner.Get();
	const ATCGameState* GS = ATCGameState::Get(PC);
	Wanted.Reset();
	if (const ATCCharacter* C = PC->Me()) for (const FTCSlot& S : C->Bag) Wanted.Add(S.Id);
	TSharedRef<SWrapBox> G = SNew(SWrapBox).UseAllottedSize(true).InnerSlotPadding(FVector2D(9, 9));
	for (const FTCWeaponDef& D : TCCat::Weapons())
	{
		if (D.bBorrowed) continue;
		const FName Id = D.Id;
		const bool bT = GS->HasTech(D.Tech);
		const FTCTechDef* T = TCCat::Tech(D.Tech);
		G->AddSlot()
		[
			SNew(SBox).WidthOverride(236)
			[
				SNew(SButton).ButtonStyle(&Button()).IsFocusable(false).ContentPadding(FMargin(0)).IsEnabled(bT).ToolTipText(FText::FromString(D.Desc))
				.OnClicked_Lambda([this, Id] { const bool bFull = !Wanted.Contains(Id) && Wanted.Num() >= 9; Sound(bFull ? TEXT("Deny") : TEXT("Click")); bBagFull = bFull; if (Wanted.Contains(Id)) Wanted.Remove(Id); else if (!bFull) Wanted.Add(Id); return FReply::Handled(); })
				[
					VBOX
					VAUTO.HAlign(HAlign_Center)[SNew(SBox).WidthOverride(200).HeightOverride(82)[SNew(SImage).Image(Icon(Id)).ColorAndOpacity(bT ? FLinearColor::White : FLinearColor(.2f, .22f, .25f, .7f))]]
					VAUTO[HBOX HFILL[Text(D.Name, 12, bT ? White : Dim, true)] HAUTO[Live([this, Id] { const int32 I = Wanted.IndexOfByKey(Id); return I == INDEX_NONE ? FString() : FString::Printf(TEXT("%d"), I + 1); }, 14, Accent, true)]]
					VAUTO[Text(bT ? (D.Damage > 0 ? FString::Printf(TEXT("%.0f dmg%s   %.0f rpm   %d rounds"), D.Damage, D.Pellets > 1 ? *FString::Printf(TEXT(" x%d"), D.Pellets) : TEXT(""), D.Rpm, D.Mag) : FString(TEXT("Tool"))) : FString::Printf(TEXT("needs %s"), T ? T->Name : TEXT("research")), 10, bT ? Dim : Warn)]
				]
			]
		];
	}
	return SNew(SBorder).BorderImage(White1()).BorderBackgroundColor(FLinearColor(0, 0, 0, .55f)).HAlign(HAlign_Center).VAlign(VAlign_Center)
	[
		SNew(SBox).WidthOverride(1320).HeightOverride(860)
		[
			SNew(SBorder).BorderImage(Box(Panel, 12.f, Line, 1.5f)).Padding(20)
			[
				VBOX
				VAUTO[HBOX HFILL[Text(TEXT("Your loadout"), 22, White, true)] HAUTO.Padding(0, 0, 14, 0)[LiveColor([this] { return bBagFull ? FString(TEXT("Nine is all you can carry. Click one of the numbered ones to leave it here.")) : FString::Printf(TEXT("%d of 9 chosen"), Wanted.Num()); }, [this] { return bBagFull ? Warn : Accent; }, 13, true)] HAUTO.Padding(0, 0, 8, 0)[Btn(TEXT("Take these"), [this, PC] { if (ATCCharacter* C = PC->Me()) C->ServerLoadout(Wanted); PC->Close(); }, &Primary(), 13)] HAUTO[Btn(TEXT("Cancel"), [PC] { PC->Close(); }, nullptr, 13)]]
				VAUTO.Padding(0, 5, 0, 12)[Text(TEXT("Click in the order you want them on the number keys. Ammunition comes from the stockpile."), 12, Dim)]
				VFILL[SNew(SScrollBox) + SScrollBox::Slot()[G]]
			]
		]
	];
}

// ================================================================== the morning briefing, and work on a chair
TSharedRef<SWidget> STCRoot::Briefing()
{
	ATCPlayerController* PC = Owner.Get();
	static const TCHAR* const Say[] = {TEXT(""), TEXT("Managers and staff hunt every open invoice."), TEXT("The labs get whatever they ask for."), TEXT("Double watch at the doors, clean rifles, fresh plates."), TEXT("A good day, for once. Everybody feels it."), TEXT("Engineers build, repair and produce more.")};
	static const FLinearColor Col[] = {FLinearColor::White, {.98f, .80f, .25f}, {.35f, .65f, .98f}, {.98f, .38f, .24f}, {.72f, .55f, .98f}, {.98f, .58f, .16f}};
	TSharedRef<SHorizontalBox> H = HBOX;
	for (int32 i = 1; i < int32(ETCTheme::Count); ++i)
	{
		const ETCTheme T = ETCTheme(i);
		H->AddSlot().FillWidth(1.f).Padding(i > 1 ? 10 : 0, 0, 0, 0)
		[
			SNew(SButton).ButtonStyle(&Button()).IsFocusable(false).ContentPadding(FMargin(6, 8))
			.OnClicked_Lambda([PC, T] { Sound(); PC->ServerBriefing(T); PC->Close(); return FReply::Handled(); })
			[
				SNew(SBox).HeightOverride(190)
				[
					VBOX
					VAUTO[SNew(SBox).HeightOverride(5)[SNew(SBorder).BorderImage(Box(Col[i], 2.f))]]
					VAUTO.Padding(0, 14, 0, 8)[Text(TCDuty::ThemeName(T), 20, White, true)]
					VAUTO.Padding(0, 0, 0, 10)[Text(TCDuty::ThemeGain(T, 1.f), 13, Col[i], true, true)]
					VAUTO[Text(Say[i], 12, Dim, false, true)]
				]
			]
		];
	}
	// who would come right now
	TSharedRef<SHorizontalBox> Crew = HBOX;
	for (int32 i = 0; i < 5; ++i)
	{
		TSharedRef<SVerticalBox> V = VBOX;
		V->AddSlot().AutoHeight().Padding(0, 0, 0, 5)[Text(FString(TC::RoleName(TCDuty::Team[i])).ToUpper(), 10, Accent, true)];
		for (int32 k = 0; k < 2; ++k)
		{
			auto Who = [PC, i, k]() -> const FTCPerson* { const FTCPerson* L[10]; TCDuty::BestTeam(PC->PeopleView, L, [](const FTCPerson&) { return true; }); return L[i * 2 + k]; };
			V->AddSlot().AutoHeight().Padding(0, 0, 0, 4)
			[
				VBOX
				VAUTO[SNew(STextBlock).Font(Font(13)).ColorAndOpacity_Lambda([Who] { return FSlateColor(Who() ? White : Warn); }).Text_Lambda([Who, PC] { const FTCPerson* P = Who(); return FText::FromString(P ? P->Name : PC->PeopleView.Num() ? FString(TEXT("nobody")) : FString(TEXT("..."))); })]
				VAUTO[SNew(STextBlock).Font(Font(11)).ColorAndOpacity(Dim).Text_Lambda([Who] { const FTCPerson* P = Who(); return FText::FromString(P ? FString::Printf(TEXT("sanity %.0f   energy %.0f"), P->Sanity, P->Energy) : FString(TEXT("no second one is free"))); })]
			];
		}
		Crew->AddSlot().FillWidth(1.f).Padding(i ? 10 : 0, 0, 0, 0)[Framed(V, Card, 12)];
	}
	return SNew(SBorder).BorderImage(White1()).BorderBackgroundColor(FLinearColor(0, 0, 0, .5f)).HAlign(HAlign_Center).VAlign(VAlign_Center)
	[
		SNew(SBox).WidthOverride(1240)
		[
			SNew(SBorder).BorderImage(Box(Panel, 12.f, Line, 1.5f)).Padding(24)
			[
				VBOX
				VAUTO[HBOX HFILL[Text(TEXT("What is today about?"), 24, White, true)] HAUTO[Btn(TEXT("Not now"), [PC] { PC->Close(); }, &Ghost(), 12)]]
				VAUTO.Padding(0, 6, 0, 18)[Text(TEXT("The best two of every kind come to the table: whoever has the most sanity and energy left. With all ten it works at full strength, until 20:00."), 13, Dim, false, true)]
				VAUTO[H]
				VAUTO.Padding(0, 18, 0, 8)[Text(TEXT("At the table"), 15, White, true)]
				VAUTO[Crew]
			]
		]
	];
}

TSharedRef<SWidget> STCRoot::ShiftScreen()
{
	ATCPlayerController* PC = Owner.Get();
	TSharedRef<STCShift> S = SNew(STCShift, PC, PC->ShiftKind);
	Focus = S;
	return SNew(SBorder).BorderImage(White1()).BorderBackgroundColor(FLinearColor(0, 0, 0, .35f)).HAlign(HAlign_Center).VAlign(VAlign_Center)
	[SNew(SBox).WidthOverride(1120).HeightOverride(640)[S]];
}

TSharedRef<SWidget> STCRoot::ArcadeScreen()
{
	TSharedRef<STCArcade> S = SNew(STCArcade, Owner.Get());
	Focus = S;
	return SNew(SBorder).BorderImage(White1()).BorderBackgroundColor(FLinearColor(0, 0, 0, .55f)).HAlign(HAlign_Center).VAlign(VAlign_Center)
	[SNew(SBox).WidthOverride(1060).HeightOverride(800)[S]];
}

TSharedRef<SWidget> STCRoot::ReportPage()
{
	ATCPlayerController* PC = Owner.Get();
	const FTCReport R = ATCGameState::Get(PC)->Report;
	ReportSign = uint32(R.Day);
	TSharedRef<SVerticalBox> News = VBOX;
	News->AddSlot().AutoHeight().Padding(0, 0, 0, 10)[Title(TEXT("Since yesterday"))];
	for (const FString& S : R.News) News->AddSlot().AutoHeight().Padding(0, 0, 0, 9)[HBOX
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Top).Padding(0, 7, 10, 0)[SNew(SBox).WidthOverride(5).HeightOverride(5)[SNew(SBorder).BorderImage(Box(Accent, 2.5f))]]
		+ SHorizontalBox::Slot().FillWidth(1.f)[Text(S, 13, White, false, true)]];
	if (R.Day == 0) News->AddSlot().AutoHeight()[Text(TEXT("The first report is written tomorrow at six."), 13, Dim, false, true)];
	TSharedRef<SVerticalBox> Low = VBOX;
	Low->AddSlot().AutoHeight().Padding(0, 0, 0, 10)[Title(TEXT("What runs out next"))];
	for (const FTCLow& L : R.Low)
	{
		const FLinearColor C = L.Hours < 24.f ? Bad : L.Hours < 72.f ? Warn : Good;
		const FString When = L.Hours < 1.f ? FString(TEXT("now")) : L.Hours < 48.f ? FString::Printf(TEXT("in %.0f hours"), L.Hours) : FString::Printf(TEXT("in %.0f days"), L.Hours / 24.f);
		Low->AddSlot().AutoHeight().Padding(0, 0, 0, 12)[VBOX
			VAUTO.Padding(0, 0, 0, 4)[HBOX HFILL[Text(L.What, 14, White, true)] HAUTO[Text(When, 14, C, true)]]
			VAUTO[Bar([H = L.Hours] { return FMath::Clamp(H / 168.f, .02f, 1.f); }, [C] { return C; }, 5.f)]];
	}
	if (R.Day && R.Low.Num() == 0) Low->AddSlot().AutoHeight()[Text(TEXT("Nothing, for the next two weeks. Enjoy it."), 13, Good, false, true)];
	if (R.Day)
	{
		auto Sum = [](float V) { return FString(V < 0 ? TEXT("-") : TEXT("+")) + TC::Num(FMath::Abs(V)); };
		Low->AddSlot().AutoHeight().Padding(0, 10, 0, 10)[Title(TEXT("Where the money went"))];
		for (const FTCCash& C : R.Cash) Low->AddSlot().AutoHeight().Padding(0, 0, 0, 5)[HBOX HFILL[Text(TCReport::CashName(C.What), 12)] HAUTO[Text(Sum(C.Amount), 12, C.Amount < 0 ? Warn : Good, true)]];
		Low->AddSlot().AutoHeight().Padding(0, 4, 0, 0)[HBOX HFILL[Text(TEXT("All together"), 13, White, true)] HAUTO[Text(Sum(R.CashSum), 13, R.CashSum < 0 ? Bad : Good, true)]];
	}
	TSharedRef<SHorizontalBox> Tips = HBOX;
	for (int32 i = 0; i < R.Tips.Num(); ++i)
	{
		const FTCTip& T = R.Tips[i];
		auto Done = [PC, i, Day = R.Day] { const ATCGameState* G = ATCGameState::Get(PC); return !G || G->Report.Day != Day || !G->Report.Tips.IsValidIndex(i) || G->Report.Tips[i].bDone; };
		Tips->AddSlot().FillWidth(1.f).Padding(i ? 12 : 0, 0, 0, 0)
		[
			SNew(SButton).ButtonStyle(&Button()).IsFocusable(false).ContentPadding(FMargin(8, 10)).IsEnabled_Lambda([Done] { return !Done(); })
			.OnClicked_Lambda([PC, i] { Sound(); PC->ServerTip(uint8(i)); return FReply::Handled(); })
			[
				SNew(SBox).HeightOverride(118)
				[
					VBOX
					VAUTO[Text(T.Text, 15, White, true, true)]
					VAUTO.Padding(0, 6, 0, 0)[Text(T.Why, 12, Dim, false, true)]
					VFILL[SNew(SSpacer)]
					VAUTO[LiveColor([Done] { return Done() ? FString(TEXT("Done")) : FString(TEXT("Do it")); }, [Done] { return Done() ? Good : Accent; }, 12, true)]
				]
			]
		];
	}
	if (R.Tips.Num()) Tips->AddSlot().AutoWidth()[SNew(SSpacer)];
	return SNew(SBorder).BorderImage(White1()).BorderBackgroundColor(FLinearColor(0, 0, 0, .5f)).HAlign(HAlign_Center).VAlign(VAlign_Center)
	[
		SNew(SBox).WidthOverride(1120)
		[
			SNew(SBorder).BorderImage(Box(Panel, 12.f, Line, 1.5f)).Padding(28)
			[
				VBOX
				VAUTO[HBOX
					HFILL[Text(R.Day ? FString::Printf(TEXT("Morning report, day %d"), R.Day) : FString(TEXT("Morning report")), 26, White, true)]
					HAUTO.Padding(0, 0, 16, 0)[Text(PC->Home() ? PC->Home()->OfficeName : FString(), 13, Dim)]
					HAUTO[Btn(TEXT("Close"), [PC] { PC->Close(); }, &Ghost(), 12)]]
				VAUTO.Padding(0, 18, 0, 18)[HBOX
					+ SHorizontalBox::Slot().FillWidth(1.45f)[Framed(News, Card, 18)]
					+ SHorizontalBox::Slot().FillWidth(1.f).Padding(12, 0, 0, 0)[Framed(Low, Card, 18)]]
				VAUTO.Padding(0, 0, 0, 10)[R.Tips.Num() ? Text(TEXT("What we would do"), 15, White, true) : SNullWidget::NullWidget]
				VAUTO[Tips]
				VAUTO.Padding(0, 16, 0, 0)[HBOX HFILL[Text(R.Last, 12, Dim, false, true)]
					HAUTO.Padding(14, 0, 0, 0)[SNew(STextBlock).Font(Font(12, true)).ColorAndOpacity(Accent).Text_Lambda([PC] { return FText::FromString(PC->GetWorld()->GetTimeSeconds() - PC->LastReplyTime < 9.f ? PC->LastReply : FString()); })]]
			]
		]
	];
}

TSharedRef<SWidget> STCRoot::Lift()
{
	ATCPlayerController* PC = Owner.Get();
	ATCOffice* O = PC->LiftOffice.Get();
	TSharedRef<SVerticalBox> V = VBOX;
	V->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 12)[Text(TEXT("ELEVATOR"), 14, Accent, true)];
	if (O)
	{
		for (int32 F = O->Plan.Highest + 1; F >= O->Plan.Lowest; --F)
		{
			const FString N = F == O->Plan.Highest + 1 ? FString(TEXT("Roof")) : F == 1 ? FString(TEXT("Upper floor")) : F == 0 ? FString(TEXT("Ground floor")) : FString::Printf(TEXT("Basement %d"), -F);
			V->AddSlot().AutoHeight().Padding(0, 0, 0, 5)[Btn(N, [PC, O, F] { if (ATCCharacter* C = PC->Me()) C->ServerLift(O, int8(F)); PC->Close(); }, O->LiftGoal == F ? &Primary() : &Button(), 14)];
		}
	}
	return SNew(SBox).HAlign(HAlign_Center).VAlign(VAlign_Center)[SNew(SBox).WidthOverride(260)[SNew(SBorder).BorderImage(Box(Panel, 12.f, Line, 1.5f)).Padding(18)[V]]];
}

// ================================================================== chat, help, pause
TSharedRef<SWidget> STCRoot::Chat()
{
	ATCPlayerController* PC = Owner.Get();
	TSharedPtr<SEditableTextBox> E;
	TSharedRef<SWidget> W = SNew(SBox).HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(FMargin(34, 0, 0, 270))[SNew(SBox).WidthOverride(520)[SAssignNew(E, SEditableTextBox).Style(&Edit()).HintText(FText::FromString(TEXT("Message to all Directors")))
		.OnTextCommitted_Lambda([PC](const FText& T, ETextCommit::Type C) { if (C == ETextCommit::OnEnter) { if (!T.IsEmpty()) PC->ServerChat(T.ToString()); PC->Close(); } })]];
	Focus = E;
	return W;
}

TSharedRef<SWidget> STCRoot::Help()
{
	ATCPlayerController* PC = Owner.Get();
	const UTCSettings& S = UTCSettings::Get();
	TSharedRef<SHorizontalBox> H = HBOX;
	TMap<FString, TSharedPtr<SVerticalBox>> Groups;
	TArray<FString> Order;
	for (const UTCSettings::FAction& A : UTCSettings::Actions())
	{
		TSharedPtr<SVerticalBox>& V = Groups.FindOrAdd(A.Group);
		if (!V) { V = VBOX; Order.Add(A.Group); V->AddSlot().AutoHeight().Padding(0, 0, 0, 9)[Title(A.Group)]; }
		V->AddSlot().AutoHeight().Padding(0, 0, 0, 5)[HBOX HAUTO[SNew(SBox).WidthOverride(74)[Text(S.KeyName(A.Id), 12, Accent, true)]] HFILL[Text(A.Name, 12)]];
	}
	TSharedPtr<SVerticalBox> Col;
	int32 i = 0;
	for (const FString& G : Order) { if (i++ % 2 == 0) { Col = VBOX; H->AddSlot().FillWidth(1.f).Padding(i > 1 ? 22 : 0, 0, 0, 0)[Col.ToSharedRef()]; } Col->AddSlot().AutoHeight().Padding(0, 0, 0, 20)[Groups[G].ToSharedRef()]; }
	return SNew(SBorder).BorderImage(White1()).BorderBackgroundColor(FLinearColor(0, 0, 0, .5f)).HAlign(HAlign_Center).VAlign(VAlign_Center)
	[SNew(SBox).WidthOverride(1240)[SNew(SBorder).BorderImage(Box(Panel, 12.f, Line, 1.5f)).Padding(24)[VBOX VAUTO.Padding(0, 0, 0, 18)[HBOX HFILL[Text(TEXT("Controls"), 22, White, true)] HAUTO[Btn(TEXT("Close"), [PC] { PC->Close(); }, nullptr, 12)]] VAUTO[H]
		VAUTO[Text(TEXT("Hold the use key to repair, to stop a bleeding and to put a bandage on. 1-9 and the mouse wheel change weapons. In vehicles 1-9 change seats. Rope gun: fire at two things to tie them together, aim button winds in, reload cuts. F3 shows performance. Keys can be changed in Settings."), 12, Dim, false, true)]]]];
}

TSharedRef<SWidget> STCRoot::Pause()
{
	ATCPlayerController* PC = Owner.Get();
	if (bSettings) return SNew(SBorder).BorderImage(White1()).BorderBackgroundColor(FLinearColor(0, 0, 0, .62f)).HAlign(HAlign_Center).VAlign(VAlign_Center)[TCSettingsPage([this] { bSettings = false; Rebuild(); }, PC->GetWorld())];
	if (bAwards) return SNew(SBorder).BorderImage(White1()).BorderBackgroundColor(FLinearColor(0, 0, 0, .62f)).HAlign(HAlign_Center).VAlign(VAlign_Center)[TCAwards::Page([this] { bAwards = false; Rebuild(); }, PC->GetWorld())];
	UTCGameInstance* GI = UTCGameInstance::Get(PC);
	const bool bServer = PC->HasAuthority();
	TSharedRef<SVerticalBox> V = VBOX;
	V->AddSlot().AutoHeight().Padding(0, 0, 0, 4).HAlign(HAlign_Center)[Text(TEXT("TROLLGE CIVILIZATION"), 20, White, true)];
	V->AddSlot().AutoHeight().Padding(0, 0, 0, 18).HAlign(HAlign_Center)[Live([PC] { const ATCGameState* GS = ATCGameState::Get(PC); return FString::Printf(TEXT("Day %d   %d people   %d Trollge   %d Director%s online"), GS->Day(), GS->HQ() ? GS->HQ()->Stats.Pop : 0, GS->TotalTrolls(), GS->PlayerArray.Num(), GS->PlayerArray.Num() == 1 ? TEXT("") : TEXT("s")); }, 12, Dim)];
	V->AddSlot().AutoHeight().Padding(0, 0, 0, 7)[Btn(TEXT("Continue"), [PC] { PC->Close(); }, &Primary(), 15)];
	if (bServer) V->AddSlot().AutoHeight().Padding(0, 0, 0, 7)[Btn(TEXT("Save now"), [PC, GI] { if (GI->SaveSlot.IsEmpty()) GI->SaveSlot = TEXT("World1"); PC->ClientReply_Implementation(UTCSaveGame::Store(PC->GetWorld(), GI->SaveSlot) ? TEXT("Saved.") : TEXT("Saving failed."), 0); }, nullptr, 15)];
	V->AddSlot().AutoHeight().Padding(0, 0, 0, 7)[Btn(TEXT("Settings"), [this] { bSettings = true; Rebuild(); }, nullptr, 15)];
	V->AddSlot().AutoHeight().Padding(0, 0, 0, 7)[Btn(TEXT("Controls"), [PC] { PC->Open(ETCPanel::Help); }, nullptr, 15)];
	V->AddSlot().AutoHeight().Padding(0, 0, 0, 7)[Btn(TEXT("Achievements and clothes"), [this] { bAwards = true; Rebuild(); }, nullptr, 15)];
	if (GI && GI->bHosting) V->AddSlot().AutoHeight().Padding(0, 4, 0, 11)[Text(FString::Printf(TEXT("This world is open to your local network. Friends find it under Join a LAN game, or type your address there: %s"), *UTCGameInstance::MyAddress()), 11, Accent, false, true)];
	V->AddSlot().AutoHeight().Padding(0, 10, 0, 7)[Btn(bServer ? TEXT("Save and quit to menu") : TEXT("Leave to menu"), [GI] { GI->ToMenu(); }, nullptr, 14)];
	V->AddSlot().AutoHeight()[Btn(bServer ? TEXT("Save and quit to desktop") : TEXT("Quit to desktop"), [PC, GI] { if (PC->HasAuthority() && !GI->SaveSlot.IsEmpty()) UTCSaveGame::Store(PC->GetWorld(), GI->SaveSlot); UKismetSystemLibrary::QuitGame(PC, PC, EQuitPreference::Quit, false); }, &Danger(), 14)];
	return SNew(SBorder).BorderImage(White1()).BorderBackgroundColor(FLinearColor(0, 0, 0, .58f)).HAlign(HAlign_Center).VAlign(VAlign_Center)[SNew(SBox).WidthOverride(440)[SNew(SBorder).BorderImage(Box(Panel, 12.f, Line, 1.5f)).Padding(26)[V]]];
}

// ================================================================== settings
TSharedRef<SWidget> TCSettingsPage(TFunction<void()> Back, UWorld* World)
{
	UTCSettings* S = &UTCSettings::Get();
	TWeakObjectPtr<UWorld> W = World;
	auto Row = [](const FString& N, TSharedRef<SWidget> X) -> TSharedRef<SWidget> { return HBOX HAUTO[SNew(SBox).WidthOverride(172)[Text(N, 13)]] HFILL[X]; };
	auto Sld = [](float* V, float A, float B, TFunction<FString(float)> F) -> TSharedRef<SWidget>
	{
		return HBOX HFILL[SNew(SSlider).Style(&Slider()).IsFocusable(false).MinValue(A).MaxValue(B).Value_Lambda([V] { return *V; }).OnValueChanged_Lambda([V](float X) { *V = X; })] HAUTO.Padding(14, 0, 0, 0)[SNew(SBox).WidthOverride(96)[Live([V, F] { return F(*V); }, 13, White, true)]];
	};
	TSharedRef<SVerticalBox> G = VBOX;
	auto Add = [&](TSharedRef<SWidget> X) { G->AddSlot().AutoHeight().Padding(0, 0, 0, 11)[X]; };
	Add(Title(TEXT("Picture")));
	{
		TSharedRef<SHorizontalBox> Q = HBOX;
		static const TCHAR* N[] = {TEXT("Low"), TEXT("Medium"), TEXT("High"), TEXT("Epic"), TEXT("Cinematic")};
		static const float Wide[] = {.8f, 1.2f, .85f, .8f, 1.45f};
		for (int32 i = 0; i < 5; ++i) Q->AddSlot().FillWidth(Wide[i]).Padding(i ? 4 : 0, 0, 0, 0)[SNew(SButton).ButtonStyle(&Button()).ContentPadding(FMargin(2, 6)).HAlign(HAlign_Center).IsFocusable(false).OnClicked_Lambda([S, i, W] { Sound(); S->Quality = i; S->Apply(W.Get()); S->Store(); return FReply::Handled(); })[LiveColor([i] { return FString(N[i]); }, [S, i] { return S->Quality == i ? Accent : White; }, 12, true)]];
		Add(Row(TEXT("Quality"), Q));
	}
	{
		// a row of choices, or one line that says why there are none
		struct FPick { FString Name; int32 Value; float Wide; };
		auto Pick = [S, W](int32* V, const TArray<FPick>& P, const FString& Tip, TFunction<bool(int32)> Can = nullptr, int32 Size = 12) -> TSharedRef<SWidget>
		{
			TSharedRef<SHorizontalBox> Q = HBOX;
			for (int32 i = 0; i < P.Num(); ++i)
			{
				const int32 N = P[i].Value;
				auto Free = [Can, N] { return !Can || Can(N); };
				Q->AddSlot().FillWidth(P[i].Wide).Padding(i ? 4 : 0, 0, 0, 0)[SNew(SButton).ButtonStyle(&Button()).ContentPadding(FMargin(1, 6)).HAlign(HAlign_Center).IsFocusable(false).IsEnabled_Lambda(Free).ToolTipText(FText::FromString(Tip))
					.OnClicked_Lambda([S, V, N, W] { Sound(); *V = N; S->Apply(W.Get()); S->Store(); return FReply::Handled(); })
					[LiveColor([T = P[i].Name] { return T; }, [V, N, Free] { return *V == N ? Accent : Free() ? White : Dim; }, Size, true)]];
			}
			return Q;
		};
		auto No = [](TCNv::ECan C, const TCHAR* Gpu) -> TSharedRef<SWidget> { return Text(TCNv::Why(C, Gpu), 12, Dim); };
		const TCNv::ECan D = TCNv::Dlss(), F = TCNv::FrameGen(), X = TCNv::Reflex();
		Add(Row(TEXT("NVIDIA DLSS"), D != TCNv::ECan::Yes ? No(D, TEXT("an NVIDIA RTX card")) : Pick(&S->Dlss,
			{{TEXT("Off"), 0, .62f}, {TEXT("Auto"), 1, .74f}, {TEXT("Quality"), 2, 1.f}, {TEXT("Balanced"), 3, 1.14f}, {TEXT("Performance"), 4, 1.48f}, {TEXT("Ultra"), 5, .78f}, {TEXT("DLAA"), 6, .84f}},
			TEXT("NVIDIA DLSS draws fewer pixels and lets AI build the full picture from them. DLAA draws all of them and uses AI only to smooth the edges."), nullptr, 11)));
		Add(Row(TEXT("Frame Generation"), F != TCNv::ECan::Yes ? No(F, TEXT("a GeForce RTX 40 or 50 card")) : [&]() -> TSharedRef<SWidget>
		{
			TArray<FPick> P = {{TEXT("Off"), 0, .8f}, {TEXT("Auto"), 1, .9f}};
			for (int32 i = 2; i <= TCNv::MaxFactor(); ++i) P.Add({FString::Printf(TEXT("%dx"), i), i, .7f});
			return Pick(&S->FrameGen, P, TEXT("DLSS Frame Generation adds frames made by AI between the drawn ones. Auto adds as many as your monitor can show. It pauses in this menu."));
		}()));
		if (TCNv::RayRec() == TCNv::ECan::Yes) Add(Row(TEXT("Ray Reconstruction"), HBOX HAUTO[Toggle(TEXT("Cleaner ray traced light, about 25% slower (with DLSS)"), [S] { return S->bRayRec; }, [S, W](bool b) { S->bRayRec = b; S->Apply(W.Get()); S->Store(); })]));
		Add(Row(TEXT("NVIDIA Reflex"), X != TCNv::ECan::Yes ? No(X, TEXT("an NVIDIA card")) : Pick(&S->Reflex, {{TEXT("Off"), 0, 1.f}, {TEXT("On"), 1, 1.f}, {TEXT("On + Boost"), 2, 1.4f}},
			TEXT("NVIDIA Reflex shortens the time between your hand and the picture. Frame Generation needs it."), [S](int32 N) { return N > 0 || S->FrameGen == 0 || TCNv::MaxFactor() < 2; })));
	}
	Add(Row(TEXT("Render resolution"), SNew(SOverlay)
		+ SOverlay::Slot()[SNew(SBox).Visibility_Lambda([S] { return S->UsesDlss() ? EVisibility::Hidden : EVisibility::Visible; })[Sld(&S->RenderScale, 38, 100, [S](float V) { return V < 40.f ? FString::Printf(TEXT("auto (%.0f%%)"), S->RenderScaleNow()) : FString::Printf(TEXT("%.0f%%"), V); })]]
		+ SOverlay::Slot().VAlign(VAlign_Center)[SNew(SBox).Visibility_Lambda([S] { return S->UsesDlss() ? EVisibility::HitTestInvisible : EVisibility::Hidden; })[Live([S]
		{
			const FIntPoint P = S->Screen();
			const float K = S->RenderScaleNow() / 100.f;
			return FString::Printf(TEXT("%s: %.0f x %.0f of %d x %d"), TCNv::ModeName(S->Dlss == TCNv::Auto ? TCNv::AutoMode(P) : S->Dlss), P.X * K, P.Y * K, P.X, P.Y);
		}, 12, Dim)]]));
	Add(Row(TEXT("Field of view"), Sld(&S->Fov, 70, 115, [](float V) { return FString::Printf(TEXT("%.0f"), V); })));
	{
		TSharedRef<SHorizontalBox> Q = HBOX;
		static const TCHAR* N[] = {TEXT("Own eyes"), TEXT("Behind"), TEXT("Front")};
		for (int32 i = 0; i < 3; ++i) Q->AddSlot().FillWidth(1.f).Padding(i ? 4 : 0, 0, 0, 0)[SNew(SButton).ButtonStyle(&Button()).ContentPadding(FMargin(2, 6)).HAlign(HAlign_Center).IsFocusable(false).OnClicked_Lambda([S, i] { Sound(); S->View = i; S->Store(); return FReply::Handled(); })[LiveColor([i] { return FString(N[i]); }, [S, i] { return S->View == i ? Accent : White; }, 12, true)]];
		Add(Row(TEXT("View"), Q));
	}
	Add(Row(TEXT("Outside distance"), Sld(&S->ViewDistance, .6f, 1.8f, [](float V) { return FString::Printf(TEXT("%.0f%%"), V * 100); })));
	Add(HBOX HFILL[Toggle(TEXT("Fullscreen"), [S] { return S->bFullscreen; }, [S](bool b) { S->bFullscreen = b; })] HFILL[Toggle(TEXT("V-Sync"), [S] { return S->bVSync; }, [S](bool b) { S->bVSync = b; })] HFILL[Toggle(TEXT("Hints"), [S] { return S->bHints; }, [S](bool b) { S->bHints = b; })] HFILL[Toggle(TEXT("FPS counter"), [S] { return S->bShowFps; }, [S](bool b) { S->bShowFps = b; S->Store(); }, TEXT("Shows the frames per second in the top right corner."))]);
	// ---- what can be given up for speed
	Add(Title(TEXT("Performance")));
	{
		TSharedRef<SHorizontalBox> Q = HBOX;
		static const TCHAR* N[] = {TEXT("Full picture"), TEXT("Balanced"), TEXT("Fastest")};
		for (int32 i = 0; i < 3; ++i) Q->AddSlot().FillWidth(1.f).Padding(i ? 4 : 0, 0, 0, 0)[SNew(SButton).ButtonStyle(&Button()).ContentPadding(FMargin(2, 6)).HAlign(HAlign_Center).IsFocusable(false).OnClicked_Lambda([S, i, W] { Sound(); S->Preset(i); S->Apply(W.Get()); S->Store(); return FReply::Handled(); })[LiveColor([i] { return FString(N[i]); }, [S, i] { return S->PresetNow() == i ? Accent : White; }, 12, true)]];
		Add(Row(TEXT("Set all at once"), Q));
		auto Sw = [S, W](const FString& T, bool UTCSettings::* M, const FString& Tip) { return Toggle(T, [S, M] { return S->*M; }, [S, M, W](bool b) { S->*M = b; S->Apply(W.Get()); S->Store(); }, Tip); };
		Add(HBOX HFILL[Sw(TEXT("Calm crowd"), &UTCSettings::bCalmCrowd, TEXT("People you cannot see are computed 4 to 16 times a second instead of in every frame. They do the same work. Helps most in big offices, and only if the world runs on this computer."))]
			HFILL[Sw(TEXT("Fewer distant people"), &UTCSettings::bFewBodies, TEXT("People are drawn up to 65 m instead of 160 m, and only those within 10 m cast a shadow."))]);
		Add(HBOX HFILL[Sw(TEXT("Simple light"), &UTCSettings::bPlainLight, TEXT("Light does not bounce off walls any more. Rooms get darker and flatter."))]
			HFILL[Sw(TEXT("Softer shadows"), &UTCSettings::bPlainShadows, TEXT("Shadows with fewer details."))]
			HFILL[Sw(TEXT("Clear air"), &UTCSettings::bClearAir, TEXT("No light shafts in the haze and no clouds."))]);
		TSharedRef<SHorizontalBox> Q2 = HBOX;
		static const TCHAR* N2[] = {TEXT("Full"), TEXT("Less"), TEXT("Least")};
		for (int32 i = 0; i < 3; ++i) Q2->AddSlot().FillWidth(1.f).Padding(i ? 4 : 0, 0, 0, 0)[SNew(SButton).ButtonStyle(&Button()).ContentPadding(FMargin(2, 6)).HAlign(HAlign_Center).IsFocusable(false).ToolTipText(FText::FromString(TEXT("Shapes get coarser with distance, grass thins out and small things end sooner."))).OnClicked_Lambda([S, i, W] { Sound(); S->Coarse = i; S->Apply(W.Get()); S->Store(); return FReply::Handled(); })[LiveColor([i] { return FString(N2[i]); }, [S, i] { return S->Coarse == i ? Accent : White; }, 12, true)]];
		Add(Row(TEXT("Distant detail"), Q2));
	}
	Add(Title(TEXT("Hands")));
	Add(Row(TEXT("Mouse sensitivity"), Sld(&S->Sensitivity, .1f, 4.f, [](float V) { return FString::Printf(TEXT("%.2f"), V); })));
	Add(Row(TEXT("While aiming"), Sld(&S->AimSensitivity, .1f, 2.f, [](float V) { return FString::Printf(TEXT("%.2f"), V); })));
	Add(Row(TEXT("Head movement"), Sld(&S->HeadBob, 0.f, 1.5f, [](float V) { return FString::Printf(TEXT("%.0f%%"), V * 100); })));
	Add(HBOX HFILL[Toggle(TEXT("Invert vertical look"), [S] { return S->bInvertY; }, [S](bool b) { S->bInvertY = b; })] HFILL[Toggle(TEXT("Female Director"), [S] { return S->bFemale; }, [S](bool b) { S->bFemale = b; })]);
	Add(Title(TEXT("Sound")));
	Add(Row(TEXT("Volume"), Sld(&S->Volume, 0.f, 1.f, [](float V) { return FString::Printf(TEXT("%.0f%%"), V * 100); })));
	Add(Row(TEXT("Music"), Sld(&S->MusicVolume, 0.f, 1.f, [](float V) { return FString::Printf(TEXT("%.0f%%"), V * 100); })));

	// ---- keys: click, then press the new one
	class SKey : public SCompoundWidget
	{
	public:
		SLATE_BEGIN_ARGS(SKey) {} SLATE_END_ARGS()
		void Construct(const FArguments&, FName InId)
		{
			Id = InId;
			ChildSlot[SNew(SBorder).BorderImage_Lambda([this] { return bWait ? Box(FLinearColor(.04f, .22f, .21f), 5.f, Accent, 1.f) : Box(FLinearColor(.06f, .08f, .095f), 5.f, Line, 1.f); }).Padding(FMargin(10, 4)).HAlign(HAlign_Center)[SNew(SBox).WidthOverride(108).HAlign(HAlign_Center)[Live([this] { return bWait ? FString(TEXT("press a key")) : UTCSettings::Get().KeyName(Id); }, 11, White, true)]]];
		}
		virtual bool SupportsKeyboardFocus() const override { return true; }
		virtual FReply OnMouseButtonDown(const FGeometry&, const FPointerEvent& E) override
		{
			if (bWait) { UTCSettings::Get().Bind(Id, E.GetEffectingButton()); bWait = false; return FReply::Handled(); }
			bWait = true;
			return FReply::Handled().SetUserFocus(AsShared());
		}
		virtual FReply OnKeyDown(const FGeometry&, const FKeyEvent& E) override
		{
			if (!bWait) return FReply::Unhandled();
			bWait = false;
			if (E.GetKey() != EKeys::Escape) UTCSettings::Get().Bind(Id, E.GetKey());
			return FReply::Handled();
		}
		virtual void OnFocusLost(const FFocusEvent&) override { bWait = false; }
	private:
		FName Id;
		bool bWait = false;
	};
	TSharedRef<SVerticalBox> K = VBOX;
	FString Gr;
	for (const UTCSettings::FAction& A : UTCSettings::Actions())
	{
		if (Gr != A.Group) { Gr = A.Group; K->AddSlot().AutoHeight().Padding(0, 8, 0, 7)[Title(Gr)]; }
		K->AddSlot().AutoHeight().Padding(0, 0, 8, 4)[HBOX HFILL[Text(A.Name, 12)] HAUTO[SNew(SKey, A.Id)]];
	}
	return SNew(SBox).WidthOverride(1260).HeightOverride(790)
	[
		SNew(SBorder).BorderImage(Box(Panel, 12.f, Line, 1.5f)).Padding(24)
		[
			VBOX
			VAUTO.Padding(0, 0, 0, 14)[HBOX HFILL[Text(TEXT("Settings"), 22, White, true)] HAUTO.Padding(0, 0, 8, 0)[Btn(TEXT("Reset keys"), [S] { S->Keys.Reset(); S->Store(); }, &Ghost(), 12)] HAUTO[Btn(TEXT("Done"), [S, W, Back] { S->Apply(W.Get()); S->Store(); Back(); }, &Primary(), 13)]]
			VFILL[HBOX + SHorizontalBox::Slot().FillWidth(1.15f)[SNew(SScrollBox) + SScrollBox::Slot()[G]] + SHorizontalBox::Slot().FillWidth(.85f).Padding(28, 0, 0, 0)[SNew(SScrollBox).ScrollBarThickness(FVector2D(5, 5)) + SScrollBox::Slot()[K]]]
		]
	];
}
