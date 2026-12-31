#include "TCProfile.h"
#include "TCCatalog.h"
#include "TCCharacter.h"
#include "TCGameState.h"
#include "TCPlayerController.h"
#include "TCStyle.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SUniformGridPanel.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

static const TCHAR* const ProfileSlot = TEXT("TCProfile");

UTCProfile* UTCProfile::Get()
{
	static TStrongObjectPtr<UTCProfile> P;
	if (!P.IsValid())
	{
		UTCProfile* L = Cast<UTCProfile>(UGameplayStatics::LoadGameFromSlot(ProfileSlot, 0));
		P.Reset(L ? L : Cast<UTCProfile>(UGameplayStatics::CreateSaveGameObject(StaticClass())));
	}
	return P.Get();
}

void UTCProfile::Store() { UGameplayStatics::SaveGameToSlot(this, ProfileSlot, 0); }

bool UTCProfile::Owns(uint8 Gift, uint8 Index) const
{
	if (Index == 0) return true;
	for (const FTCAward& A : TCAwards::All()) if (A.Gift == Gift && A.Index == Index) return Has(A.Id);
	return false;
}

const FTCAward* UTCProfile::Add(FName Id, int32 N, bool bMax)
{
	const FTCAward* A = TCAwards::Find(Id);
	if (!A || Has(Id)) return nullptr;
	int32& V = Count.FindOrAdd(Id);
	const int32 Was = V;
	V = bMax ? FMath::Max(V, N) : V + N;
	const bool bDone = V >= A->Goal;
	if (bDone) { V = A->Goal; Done.Add(Id); }
	if (V != Was || bDone) Store();
	return bDone ? A : nullptr;
}

void UTCProfile::Fell(const FTCLost& L)
{
	Lost.Add(L);
	if (Lost.Num() > 12) Lost.RemoveAt(0);
	Store();
}

// ================================================================== the list
const TArray<FTCAward>& TCAwards::All()
{
	static const TArray<FTCAward> A = {
		{TEXT("Day2"), TEXT("Still here"), TEXT("See the sun rise on day 3."), 1, 1, 1, false},
		{TEXT("Week"), TEXT("A whole week"), TEXT("Keep an office alive until day 7."), 1, 1, 4, false},
		{TEXT("Month"), TEXT("Employee of the month"), TEXT("Keep an office alive until day 30."), 1, 1, 7, false},
		{TEXT("Crowd"), TEXT("Full house"), TEXT("150 people live in your office."), 1, 2, 4, false},
		{TEXT("Raids"), TEXT("Not today"), TEXT("Be there when 10 raids fail."), 10, 3, 2, false},
		{TEXT("Tangled"), TEXT("Untangled"), TEXT("Bring down 5 Tangled ones."), 5, 3, 6, false},
		{TEXT("Capture"), TEXT("Problem?"), TEXT("Catch 5 Trollge alive."), 5, 1, 8, false},
		{TEXT("Mission"), TEXT("Field work"), TEXT("Lead 5 missions to success."), 5, 3, 1, false},
		{TEXT("Haul"), TEXT("Free shipping"), TEXT("20 transports of yours arrive."), 20, 0, 0, false},
		{TEXT("Titan"), TEXT("Made in the basement"), TEXT("Let a soldier with 10 upgrades leave the Soldier Lab."), 1, 3, 7, false},
		{TEXT("Fix"), TEXT("Have you tried a wrench?"), TEXT("Deal with 10 emergencies by hand."), 10, 3, 4, true},
		{TEXT("Medic"), TEXT("Stay with me"), TEXT("Carry 5 people to a bed."), 5, 1, 5, true},
		{TEXT("Listen"), TEXT("My door is open"), TEXT("Settle 15 problems people bring to you."), 15, 2, 1, true},
		{TEXT("Brief"), TEXT("Could have been an email"), TEXT("Hold 5 briefings with all ten at the table."), 5, 2, 3, true},
		{TEXT("Desk"), TEXT("Bookkeeper"), TEXT("Check 12 invoices in a row without a mistake."), 12, 1, 2, true},
		{TEXT("Lab"), TEXT("Twelve samples"), TEXT("Find 12 samples in a row without a mistake."), 12, 0, 0, true},
		{TEXT("Radio"), TEXT("Anybody out there?"), TEXT("Find 25 voices on the radio."), 25, 0, 0, true},
		{TEXT("Report"), TEXT("Read before nine"), TEXT("Follow 10 suggestions of the morning report."), 10, 0, 0, true},
		{TEXT("Arcade"), TEXT("Insert coin"), TEXT("Score 10,000 in TROLL ATTACK."), 10000, 3, 5, true},
		{TEXT("Pool"), TEXT("Clear the table"), TEXT("Pocket 6 balls in a row."), 6, 2, 2, true},
		{TEXT("Range"), TEXT("Sharp eyes"), TEXT("Score 400 on the shooting range."), 400, 3, 3, true},
		{TEXT("Games"), TEXT("Lunch break champion"), TEXT("Lead all three lists of high scores."), 3, 2, 5, true},
		{TEXT("Troy"), TEXT("Nobody noticed"), TEXT("Have the new colleague around for 3 days."), 1, 1, 6, true},
		{TEXT("Cat"), TEXT("Cat person"), TEXT("Pet the office cat 10 times."), 10, 2, 6, true},
		{TEXT("Hiss"), TEXT("She knew it"), TEXT("Get warned of a raid by the cat."), 1, 0, 0, true},
		{TEXT("Fallen"), TEXT("It was a good office"), TEXT("Lose an office. The next one will remember it."), 1, 3, 8, false},
	};
	return A;
}

const FTCAward* TCAwards::Find(FName Id) { return All().FindByPredicate([Id](const FTCAward& A) { return A.Id == Id; }); }

void TCAwards::Give(const ATCCharacter* C, FName Id, int32 N, bool bMax)
{
	const ATCGameState* GS = ATCGameState::Get(C);
	const FTCAward* A = Find(Id);
	if (!GS || !A || (GS->Rules.bCreative && !A->bSandbox)) return;
	if (ATCPlayerController* PC = C->PC()) PC->ClientAward(Id, N, bMax);
}

void TCAwards::Champion(const ATCCharacter* C)
{
	const ATCGameState* GS = ATCGameState::Get(C);
	if (!GS || !C->GetPlayerState()) return;
	int32 N = 0;
	for (int32 g = 0; g < int32(ETCGame::Count); ++g) { const TArray<FTCScore> T = TCScores::Top(GS, ETCGame(g)); N += T.Num() && T[0].Name == C->GetPlayerState()->GetPlayerName(); }
	Give(C, TEXT("Games"), N, true);
}

void TCAwards::GiveAll(const UObject* Ctx, FName Id, int32 N, bool bMax)
{
	if (const UWorld* W = Ctx ? Ctx->GetWorld() : nullptr) for (TActorIterator<ATCCharacter> It(W); It; ++It) if (It->GetPlayerState()) Give(*It, Id, N, bMax);
}

// ================================================================== coats, plates, finishes
namespace TCStyles
{
	const TArray<FCoat>& Coats()
	{
		static const TArray<FCoat> A = {
			{TEXT("Grey wool"), nullptr, {1, 1, 1}, {.16f, .16f, .15f}},
			{TEXT("Night shift"), TEXT("MI_Suit"), {.16f, .16f, .18f}, {.018f, .018f, .022f}},
			{TEXT("Navy"), TEXT("MI_SuitNavy"), {.55f, .70f, 1.1f}, {.03f, .05f, .12f}},
			{TEXT("Burgundy"), TEXT("MI_Suit"), {1.1f, .20f, .20f}, {.20f, .02f, .025f}},
			{TEXT("Field coat"), TEXT("MI_FabricOlive"), {1, 1, 1}, {.10f, .11f, .05f}},
			{TEXT("Doctor's white"), TEXT("MI_FabricWhite"), {1, 1, 1}, {.72f, .72f, .70f}},
			{TEXT("Troy's favourite"), TEXT("MI_Suit"), {2.1f, 1.5f, .55f}, {.45f, .30f, .08f}},
			{TEXT("Gold"), TEXT("MI_Gold"), {1, 1, 1}, {.90f, .60f, .18f}},
			{TEXT("Ink"), TEXT("MI_Ink"), {1, 1, 1}, {.005f, .005f, .008f}},
		};
		return A;
	}
	const TArray<FPlate>& Plates()
	{
		static const TArray<FPlate> A = {
			{TEXT("Brass"), nullptr, nullptr, {0, 0, 0}, {1.f, .74f, .32f}},
			{TEXT("Silver"), TEXT("MI_Chrome"), TEXT("MI_MetalDark"), {.01f, .012f, .015f}, {.85f, .90f, .95f}},
			{TEXT("Eight ball"), TEXT("MI_PlasticWhite"), TEXT("MI_PlasticBlack"), {.004f, .004f, .004f}, {1.f, 1.f, 1.f}},
			{TEXT("Boardroom"), TEXT("MI_Copper"), TEXT("MI_Leather"), {.05f, .016f, .008f}, {1.f, .62f, .38f}},
			{TEXT("Neon"), TEXT("MI_EmitCyan"), TEXT("MI_PaintBlack"), {.0f, .02f, .025f}, {.25f, 1.f, .95f}},
			{TEXT("Champion"), TEXT("MI_Gold"), TEXT("MI_PlasticRed"), {.16f, .008f, .008f}, {1.f, .82f, .30f}},
			{TEXT("Cat person"), TEXT("MI_PlasticPurple"), TEXT("MI_FurBlack"), {.10f, .04f, .14f}, {1.f, .72f, .95f}},
		};
		return A;
	}
	const TArray<FFinish>& Finishes()
	{
		static const TArray<FFinish> A = {
			{TEXT("As issued"), nullptr, nullptr, {.05f, .05f, .055f}},
			{TEXT("Desert"), TEXT("MI_PaintTan"), TEXT("MI_PaintTan"), {.36f, .28f, .17f}},
			{TEXT("Camouflage"), TEXT("MI_Camo"), TEXT("MI_PaintOlive"), {.13f, .15f, .07f}},
			{TEXT("Match white"), TEXT("MI_PlasticWhite"), TEXT("MI_Metal"), {.78f, .78f, .76f}},
			{TEXT("Workshop red"), TEXT("MI_PaintRed"), TEXT("MI_MetalDark"), {.42f, .03f, .02f}},
			{TEXT("Arcade"), TEXT("MI_PlasticPurple"), TEXT("MI_PlasticBlue"), {.20f, .05f, .55f}},
			{TEXT("Ink"), TEXT("MI_Ink"), TEXT("MI_PlasticBlack"), {.005f, .005f, .008f}},
			{TEXT("Gold"), TEXT("MI_PlasticBlack"), TEXT("MI_Gold"), {.90f, .60f, .18f}},
			{TEXT("From the ruins"), TEXT("MI_MetalRust"), TEXT("MI_MetalRust"), {.30f, .13f, .06f}},
		};
		return A;
	}

	void Dress(UMeshComponent* M, uint8 Coat)
	{
		if (!M) return;
		const int32 I = M->GetMaterialIndex(TEXT("Suit"));
		if (I == INDEX_NONE) return;
		const FCoat& C = Coats()[Coats().IsValidIndex(Coat) ? Coat : 0];
		UMaterialInterface* B = C.Mat ? TCCat::Material(C.Mat) : nullptr;
		if (!B) { M->SetMaterial(I, nullptr); return; }
		if (C.Tint == FLinearColor(1, 1, 1)) { M->SetMaterial(I, B); return; }
		UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(B, M);
		D->SetVectorParameterValue(TEXT("Tint"), C.Tint);
		M->SetMaterial(I, D);
	}

	void Paint(UStaticMeshComponent* M, const FTCWeaponDef* W, uint8 Finish)
	{
		if (!M) return;
		M->EmptyOverrideMaterials();
		const FFinish& F = Finishes()[Finishes().IsValidIndex(Finish) ? Finish : 0];
		if (!F.Body || !W || !M->GetStaticMesh()) return;
		if (W->Kind != ETCWeaponKind::Hitscan && W->Kind != ETCWeaponKind::Projectile && W->Kind != ETCWeaponKind::Beam && W->Kind != ETCWeaponKind::Flame && W->Kind != ETCWeaponKind::Cryo) return;
		static const FName Body[] = {TEXT("Plastic"), TEXT("PaintOlive"), TEXT("PaintTan"), TEXT("PaintBlack"), TEXT("PlasticWhite"), TEXT("PaintNavy"), TEXT("PlasticGrey"), TEXT("WoodDark"), TEXT("PaintTeal"), TEXT("PaintRed"), TEXT("PaintGrey")};
		static const FName Metal[] = {TEXT("Gunmetal"), TEXT("MetalDark")};
		const TArray<FName> S = M->GetMaterialSlotNames();
		for (int32 i = 0; i < S.Num(); ++i)
		{
			if (MakeArrayView(Body).Contains(S[i])) M->SetMaterial(i, TCCat::Material(F.Body));
			else if (MakeArrayView(Metal).Contains(S[i])) M->SetMaterial(i, TCCat::Material(F.Metal));
		}
	}
}

// ================================================================== the page
TSharedRef<SWidget> TCAwards::Page(TFunction<void()> Back, UWorld* World)
{
	using namespace TCS;
	UTCProfile* P = UTCProfile::Get();
	TWeakObjectPtr<UWorld> W = World;
	static const TCHAR* const Gift[] = {TEXT(""), TEXT("Coat"), TEXT("Name plate"), TEXT("Weapon finish")};
	auto GiftName = [](const FTCAward& A) -> FString
	{
		return A.Gift == 1 ? TCStyles::Coats()[A.Index].Name : A.Gift == 2 ? TCStyles::Plates()[A.Index].Name : A.Gift == 3 ? TCStyles::Finishes()[A.Index].Name : TEXT("");
	};
	// ---- achievements
	TSharedRef<SUniformGridPanel> G = SNew(SUniformGridPanel).SlotPadding(FMargin(0, 0, 9, 9));
	int32 n = 0;
	for (const FTCAward& A : All())
	{
		const bool b = P->Has(A.Id);
		const int32 V = b ? A.Goal : P->Count.FindRef(A.Id);
		TSharedRef<SVerticalBox> C = SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()[Text(A.Name, 14, b ? White : Dim, true)]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 2, 0, 5)[Text(A.Text, 11, Dim, false, true)]
			+ SVerticalBox::Slot().FillHeight(1.f)[SNullWidget::NullWidget];
		if (A.Goal > 1 && !b) C->AddSlot().AutoHeight().Padding(0, 0, 0, 5)[SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[Bar([V, A] { return float(V) / A.Goal; }, [] { return Accent; }, 4.f)]
			+ SHorizontalBox::Slot().AutoWidth().Padding(8, 0, 0, 0)[Text(FString::Printf(TEXT("%s / %s"), *TC::Num(V), *TC::Num(A.Goal)), 10, Dim)]];
		C->AddSlot().AutoHeight()[Text(b ? (A.Gift ? FString::Printf(TEXT("Done. %s: %s"), Gift[A.Gift], *GiftName(A)) : FString(TEXT("Done."))) : A.Gift ? FString::Printf(TEXT("Unlocks a %s"), *FString(Gift[A.Gift]).ToLower()) : FString(), 11, b ? Good : Warn, b)];
		G->AddSlot(n % 3, n / 3)[SNew(SBox).HeightOverride(122)[SNew(SBorder).BorderImage(Box(b ? FLinearColor(.03f, .11f, .10f, .95f) : Card, 7.f, b ? Accent : Line, 1.f)).Padding(11)[C]]];
		++n;
	}
	// ---- wardrobe
	TSharedRef<SVerticalBox> D = SNew(SVerticalBox);
	auto Wear = [W]
	{
		Sound();
		UTCProfile::Get()->Store();
		if (ATCPlayerController* PC = W.IsValid() ? Cast<ATCPlayerController>(W->GetFirstPlayerController()) : nullptr) if (ATCCharacter* C = PC->Me()) C->ServerStyle(UTCProfile::Get()->Style);
	};
	auto Row = [&](const TCHAR* Head, uint8 Kind, uint8 FTCStyle::* What, TArray<TPair<FString, FLinearColor>> L)
	{
		D->AddSlot().AutoHeight().Padding(0, 0, 0, 8)[Title(Head)];
		for (int32 i = 0; i < L.Num(); ++i)
		{
			const bool bOwn = P->Owns(Kind, uint8(i));
			FString Need;
			for (const FTCAward& A : All()) if (A.Gift == Kind && A.Index == i) Need = A.Name;
			D->AddSlot().AutoHeight().Padding(0, 0, 0, 4)
			[
				SNew(SButton).ButtonStyle(&Button()).IsFocusable(false).IsEnabled(bOwn).ContentPadding(FMargin(6, 4))
				.OnClicked_Lambda([P, What, i, Wear] { P->Style.*What = uint8(i); Wear(); return FReply::Handled(); })
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 10, 0)[SNew(SBox).WidthOverride(34).HeightOverride(18)[SNew(SBorder).BorderImage(Box(L[i].Value, 4.f, Line, 1.f))]]
					+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[LiveColor([N = L[i].Key] { return N; }, [P, What, i, bOwn] { return !bOwn ? Dim : P->Style.*What == i ? Accent : White; }, 12, true)]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[LiveColor([P, What, i, bOwn, Need] { return !bOwn ? Need : P->Style.*What == i ? FString(TEXT("in use")) : FString(); }, [bOwn] { return bOwn ? Accent : Dim; }, 10)]
				]
			];
		}
		D->AddSlot().AutoHeight().Padding(0, 0, 0, 14)[SNullWidget::NullWidget];
	};
	TArray<TPair<FString, FLinearColor>> L;
	for (const TCStyles::FCoat& C : TCStyles::Coats()) L.Add({C.Name, C.Show});
	Row(TEXT("Coat"), 1, &FTCStyle::Coat, L);
	L.Reset();
	for (const TCStyles::FPlate& C : TCStyles::Plates()) L.Add({C.Name, C.Text});
	Row(TEXT("Name plate"), 2, &FTCStyle::Plate, L);
	L.Reset();
	for (const TCStyles::FFinish& C : TCStyles::Finishes()) L.Add({C.Name, C.Show});
	Row(TEXT("Weapons"), 3, &FTCStyle::Finish, L);
	if (P->Lost.Num())
	{
		D->AddSlot().AutoHeight().Padding(0, 0, 0, 8)[Title(TEXT("Offices we lost"))];
		for (int32 i = P->Lost.Num() - 1; i >= FMath::Max(0, P->Lost.Num() - 5); --i) D->AddSlot().AutoHeight().Padding(0, 0, 0, 4)[Text(FString::Printf(TEXT("%s, day %d, %d people"), *P->Lost[i].Name, P->Lost[i].Day, P->Lost[i].People), 11, Dim, false, true)];
	}
	return SNew(SBox).WidthOverride(1260).HeightOverride(790)
	[
		SNew(SBorder).BorderImage(Box(Panel, 12.f, Line, 1.5f)).Padding(24)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 14)[SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[Text(FString::Printf(TEXT("Achievements   %d of %d"), P->Done.Num(), All().Num()), 22, White, true)]
				+ SHorizontalBox::Slot().AutoWidth()[Btn(TEXT("Back"), Back, nullptr, 13)]]
			+ SVerticalBox::Slot().FillHeight(1.f)[SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.f)[SNew(SScrollBox).ScrollBarThickness(FVector2D(5, 5)) + SScrollBox::Slot()[G]]
				+ SHorizontalBox::Slot().AutoWidth().Padding(20, 0, 0, 0)[SNew(SBox).WidthOverride(372)[SNew(SScrollBox).ScrollBarThickness(FVector2D(5, 5)) + SScrollBox::Slot().Padding(0, 0, 8, 0)[D]]]]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 10, 0, 0)[Text(TEXT("They belong to you, not to a world. Most of the office ones do not count in sandbox worlds."), 11, Dim)]
		]
	];
}
