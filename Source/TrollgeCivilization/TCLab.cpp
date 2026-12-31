#include "TCLab.h"
#include "TrollgeCivilization.h"
#include "TCCatalog.h"
#include "TCCharacter.h"
#include "TCFx.h"
#include "TCGameState.h"
#include "TCNpc.h"
#include "TCOffice.h"
#include "TCProfile.h"
#include "TCStyle.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/World.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "Rendering/DrawElements.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SLeafWidget.h"

// ================================================================== the catalogue
namespace TCLab
{
	const TArray<FTCModDef>& Mods()
	{
		static const TArray<FTCModDef> L = []
		{
			auto P = [](float Money, float Med, float Mat = 0, float Samples = 0, float Ammo = 0) { return FTCStock::Make(Money, 0, 0, Med, Mat, Ammo, 0, Samples); };
			TArray<FTCModDef> A = {
				// body
				{TEXT("Vitality Serum"), TEXT("Twice the health."), 1, P(1600, 20)},
				{TEXT("Second Heart"), TEXT("Two and a half times the health."), 2, P(5200, 40, 0, 4)},
				{TEXT("Muscle Graft"), TEXT("Twice as strong, and it shows."), 1, P(1800, 20)},
				{TEXT("Titan Muscles"), TEXT("Three times as strong. New clothes recommended."), 2, P(6400, 40, 0, 5)},
				{TEXT("Growth Hormone"), TEXT("A head taller, with the reach and the health to match."), 1, P(1500, 15)},
				{TEXT("Giant Frame"), TEXT("Half as tall again, half as much health again. The floor notices."), 3, P(11000, 70, 40, 12)},
				{TEXT("Dense Bones"), TEXT("Three times the mass: punches throw Trollge back, 20% less harm."), 1, P(1900, 10, 30)},
				{TEXT("Quick Fibres"), TEXT("Runs 40% faster."), 1, P(1700, 15)},
				// protection
				{TEXT("Skin Plating"), TEXT("Armor plates: 30% less harm."), 1, P(2400, 10, 80)},
				{TEXT("Diamond Skin"), TEXT("Halves all harm."), 3, P(14000, 40, 60, 18)},
				{TEXT("Regeneration"), TEXT("Wounds close while you watch, even in battle."), 2, P(5000, 60, 0, 5)},
				{TEXT("Thorns"), TEXT("Whatever claws at him bleeds for it."), 2, P(4200, 30, 40, 3)},
				{TEXT("Energy Barrier"), TEXT("A shield that takes the first blows and recharges by itself."), 3, P(12500, 20, 90, 14)},
				{TEXT("Phoenix Heart"), TEXT("Killed? He rises in a storm of fire. Ready again six hours later."), 3, P(16000, 80, 0, 22)},
				{TEXT("Adrenal Overdrive"), TEXT("Below half health: twice as deadly and 60% faster."), 2, P(4600, 45, 0, 3)},
				{TEXT("Endless Metabolism"), TEXT("Needs no food, no water, no sleep, and never despairs."), 1, P(2100, 30)},
				// attacks
				{TEXT("Living Torch"), TEXT("On fire, and fine with it. Everything close to him burns."), 2, P(5800, 30, 0, 5)},
				{TEXT("Fire Breath"), TEXT("Breathes a cone of fire, eleven meters long."), 2, P(5600, 30, 20, 5)},
				{TEXT("Laser Eyes"), TEXT("Two beams that cut through anything within sixty meters."), 3, P(13500, 40, 60, 16)},
				{TEXT("Lightning Hands"), TEXT("Lightning that jumps from one Trollge to the next, seven times."), 3, P(12000, 30, 50, 14)},
				{TEXT("Frost Aura"), TEXT("Trollge near him slow down and freeze."), 2, P(5400, 30, 20, 5)},
				{TEXT("Ground Slam"), TEXT("Pile-driver fists: a shock wave around him."), 2, P(4400, 20, 60, 3)},
				{TEXT("Sonic Scream"), TEXT("A scream that hurts, stuns and pushes back."), 2, P(4800, 25, 20, 4)},
				{TEXT("Gravity Fist"), TEXT("Pulls a crowd into one point and crushes it."), 3, P(15500, 30, 80, 24)},
				// Trollge
				{TEXT("Trollface Graft"), TEXT("Wears their face: Trollge take him for one of them until he strikes."), 3, P(17500, 60, 0, 28)},
				{TEXT("Ink Tendrils"), TEXT("Four arms of living ink that strike up to nine meters away."), 3, P(14500, 50, 0, 22)},
				{TEXT("Bone Blades"), TEXT("Blades on both arms: twice the damage, longer reach, whole crowds."), 2, P(5200, 40, 0, 5)},
				{TEXT("Ink Veil"), TEXT("Wrapped in darkness: Trollge notice him only up close."), 2, P(4900, 25, 0, 6)},
				// movement and senses
				{TEXT("Spring Tendons"), TEXT("Super jumps: leaps at the enemy or up to you, and lands like a bomb."), 2, P(5000, 20, 60, 3)},
				{TEXT("Wings"), TEXT("Flies under the open sky, and follows you there."), 3, P(16500, 60, 0, 20)},
				{TEXT("Blink"), TEXT("Is suddenly somewhere else: behind the enemy, or next to you."), 3, P(13000, 20, 60, 18)},
				{TEXT("Hawk Eyes"), TEXT("Sees and shoots 60% further, and rarely misses."), 1, P(1800, 15)},
				{TEXT("Fast Reflexes"), TEXT("Dodges every third blow and strikes 60% faster."), 2, P(4700, 30, 20, 3)},
				{TEXT("Pheromones"), TEXT("Trollge go for him first. Good for everybody else."), 1, P(1500, 10, 0, 2)},
				// weapons
				{TEXT("Shotgun"), TEXT("An M870 for close company. Replaces any other gun."), 1, P(1500, 0, 30, 0, 100), TEXT("Shotgun")},
				{TEXT("Minigun"), TEXT("An M134, carried like a briefcase. Replaces any other gun."), 2, P(4800, 0, 80, 0, 300), TEXT("Minigun")},
				{TEXT("Flamethrower"), TEXT("An X15 for the ink. Replaces any other gun."), 1, P(2600, 0, 50, 0, 120), TEXT("Flamethrower")},
				{TEXT("Rocket Launcher"), TEXT("An RPG-9 for tangled problems. Replaces any other gun."), 2, P(6200, 0, 90, 0, 250), TEXT("RocketLauncher")},
				{TEXT("Railgun"), TEXT("Pierces every Trollge in a line. Replaces any other gun."), 2, P(7500, 0, 100, 6, 150), TEXT("Railgun")},
				{TEXT("Obliterator"), TEXT("Plasma that leaves nothing to reform. Replaces any other gun."), 3, P(15000, 0, 120, 16, 200), TEXT("Plasma")},
			};
			check(A.Num() == Num);
			return A;
		}();
		return L;
	}

	int32 Count(uint64 M) { int32 N = 0; for (; M; M &= M - 1) ++N; return N; }

	FTCSum Sum(uint64 M)
	{
		using E = ETCMod;
		FTCSum S;
		S.Mods = M;
		S.Num = Count(M);
		if (S.Has(E::Vitality)) S.Hp *= 2.f;
		if (S.Has(E::SecondHeart)) S.Hp *= 2.5f;
		if (S.Has(E::Muscle)) { S.Strength *= 2.f; S.Bulk += .55f; }
		if (S.Has(E::Titan)) { S.Strength *= 3.f; S.Bulk += .95f; }
		if (S.Has(E::Growth)) { S.Height *= 1.22f; S.Hp *= 1.2f; S.Strength *= 1.15f; }
		if (S.Has(E::Giant)) { S.Height *= 1.48f; S.Hp *= 1.5f; S.Strength *= 1.35f; }
		S.Height = FMath::Min(S.Height, 1.74f);
		if (S.Has(E::Bones)) { S.Mass *= 3.f; S.Harm *= .8f; S.Strength *= 1.2f; }
		if (S.Has(E::Fibres)) S.Speed *= 1.4f;
		if (S.Has(E::Plating)) { S.Harm *= .7f; S.Mass *= 1.25f; }
		if (S.Has(E::Diamond)) S.Harm *= .5f;
		if (S.Has(E::Blades)) S.Strength *= 2.f;
		if (S.Has(E::Reflexes)) S.Rate *= 1.6f;
		return S;
	}

	FName Weapon(uint64 M)
	{
		for (int32 i = int32(ETCMod::Shotgun); i < Num; ++i) if (M & Bit(i)) return Mods()[i].Weapon;
		return NAME_None;
	}

	FTCStock Cost(const UObject* Ctx, int32 I)
	{
		const ATCGameState* GS = ATCGameState::Get(Ctx);
		return Mods().IsValidIndex(I) ? Mods()[I].Cost.Share(GS && GS->HasTech(TEXT("sup_titan")) ? .75f : 1.f) : FTCStock();
	}

	FString Price(const FTCStock& S)
	{
		FString T = TEXT("$") + FText::AsNumber(FMath::RoundToInt32(S[ETCRes::Money])).ToString();
		for (ETCRes R : {ETCRes::Medicine, ETCRes::Materials, ETCRes::Ammo, ETCRes::Samples}) if (S[R] >= .5f) T += FString::Printf(TEXT(", %d %s"), FMath::CeilToInt32(S[R]), *FString(TC::ResName(R)).ToLower());
		return T;
	}

	float Seconds(int32 I) { static const float T[] = {2.6f, 3.6f, 5.2f}; return Mods().IsValidIndex(I) ? T[FMath::Clamp(int32(Mods()[I].Tier) - 1, 0, 2)] : 1.f; }
	FIntPoint Cell(int32 I) { return I < 28 ? FIntPoint(I / 4, I % 4) : FIntPoint(7 + (I - 28) % 3, (I - 28) / 3); }
	int32 Group(int32 I) { return I < 8 ? 0 : I < 16 ? 1 : I < 24 ? 2 : I < 28 ? 3 : I < 34 ? 4 : 5; }
	const TCHAR* GroupName(int32 G) { static const TCHAR* N[] = {TEXT("BODY"), TEXT("PROTECTION"), TEXT("ATTACKS"), TEXT("TROLLGE"), TEXT("MOVEMENT AND SENSES"), TEXT("WEAPONS")}; return N[FMath::Clamp(G, 0, 5)]; }
	FLinearColor GroupColor(int32 G)
	{
		static const FLinearColor C[] = {{.16f, .85f, .34f}, {.14f, .55f, 1.f}, {1.f, .34f, .08f}, {.62f, .20f, 1.f}, {.10f, .85f, .82f}, {1.f, .70f, .12f}};
		return C[FMath::Clamp(G, 0, 5)];
	}
	FString Names(uint64 M)
	{
		FString T;
		for (int32 i = 0; i < Num; ++i) if (M & Bit(i)) T += (T.IsEmpty() ? TEXT("") : TEXT(", ")) + FString(Mods()[i].Name);
		return T;
	}
}

// ================================================================== what is written on the console and its screens
namespace
{
	// the slope of the console, as it was modelled (SourceArt/Blender/build_lab.py)
	constexpr double PanTilt = 24.0, PanX = -6.15, PanZ = 109.52, Pu = 41.5, Pv = 20.5, Lift = 3.0, BigY = 207.5;
	constexpr double PxCm = 10.0, PanW = 433.0, PanL = 92.0;

	/** The print on the black panel: names, prices, and frames around the six groups. */
	class SLabPrint : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SLabPrint) {}
		SLATE_END_ARGS()
		void Construct(const FArguments&, ATCSoldierLab* L) { Lab = L; }
		virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(PanW * PxCm, PanL * PxCm); }
		virtual int32 OnPaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle&, bool) const override
		{
			const ATCSoldierLab* L = Lab.Get();
			if (!L) return Layer;
			const TSharedRef<FSlateFontMeasure> Fm = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
			auto At = [](double Along, double Up) { return FVector2D((PanW * .5 + Along) * PxCm, (PanL * .5 - Up) * PxCm); };
			auto Text = [&](const FString& S, FVector2D P, int32 Size, const FLinearColor& C, bool bBold, double Max = 0)
			{
				FSlateFontInfo F = TCS::Font(Size, bBold);
				FVector2D Z = Fm->Measure(S, F);
				while (Max > 0 && Z.X > Max && Size > 9) { F = TCS::Font(--Size, bBold); Z = Fm->Measure(S, F); }
				FSlateDrawElement::MakeText(Out, Layer + 2, G.ToPaintGeometry(FVector2f(Z), FSlateLayoutTransform(FVector2f(P - Z * .5))), S, F, ESlateDrawEffect::None, C);
			};
			auto Frame = [&](double X0, double X1, double U0, double U1, const FLinearColor& C)
			{
				const FVector2D A = At(X0, U1), B = At(X1, U0);
				const FSlateBrush* Br = TCS::Box(FLinearColor(C.R, C.G, C.B, .055f), 14.f, FLinearColor(C.R, C.G, C.B, .8f), 2.5f);
				FSlateDrawElement::MakeBox(Out, Layer, G.ToPaintGeometry(FVector2f(B - A), FSlateLayoutTransform(FVector2f(A))), Br, ESlateDrawEffect::None, TCS::Tinted(Br));
			};
			const double W = Pu, H = Pv;
			for (int32 g = 0; g < 6; ++g)
			{
				static const FIntRect R[] = {{0, 0, 2, 4}, {2, 0, 4, 4}, {4, 0, 6, 4}, {6, 0, 7, 4}, {7, 0, 10, 2}, {7, 2, 10, 4}};
				const FLinearColor C = TCLab::GroupColor(g);
				Frame((R[g].Min.X - 5) * W + .8, (R[g].Max.X - 5) * W - .8, (2 - R[g].Max.Y) * H + (g == 4 ? .5 : 0), (2 - R[g].Min.Y) * H - (g == 5 ? .5 : 0), C);
				Text(TCLab::GroupName(g), At(((R[g].Min.X + R[g].Max.X) * .5 - 5) * W, g == 5 ? -43.4 : 43.4), 17, C, true);
			}
			const uint64 Plan = L->Planned(), Has = L->Subject ? L->Subject->Look.Mods : 0;
			for (int32 i = 0; i < TCLab::Num; ++i)
			{
				const FIntPoint Q = TCLab::Cell(i);
				const double X = (Q.X - 4.5) * W, U = (1.5 - Q.Y) * H;
				const FTCModDef& D = TCLab::Mods()[i];
				const bool bHas = (Has & TCLab::Bit(i)) != 0, bOrdered = !bHas && (Plan & TCLab::Bit(i)) != 0;
				Text(D.Name, At(X, U - 3.6), 23, bHas ? TCS::Good : TCS::White, true, (W - 3) * PxCm);
				const FTCStock Cost = TCLab::Cost(L, i);
				const bool bPay = !L->Office || L->Office->Stock.Covers(Cost);
				Text(bHas ? FString(TEXT("done")) : bOrdered ? FString(TEXT("ordered")) : FString::Printf(TEXT("$%s"), *FText::AsNumber(FMath::RoundToInt32(Cost[ETCRes::Money])).ToString()), At(X, U - 7.1), 18, bHas ? TCS::Good : bOrdered ? TCS::Warn : bPay ? TCS::Dim * 1.5f : TCS::Bad, false);
				// one to three marks: how complex it is
				for (int32 k = 0; k < D.Tier; ++k)
				{
					const FVector2D P = At(X - 8.2, U + Lift + 2.2 - k * 2.2);
					FSlateDrawElement::MakeBox(Out, Layer + 1, G.ToPaintGeometry(FVector2f(11, 11), FSlateLayoutTransform(FVector2f(P - FVector2D(5.5, 5.5)))), TCS::Box(TCLab::GroupColor(TCLab::Group(i)), 5.f), ESlateDrawEffect::None, TCLab::GroupColor(TCLab::Group(i)));
				}
			}
			Text(TEXT("CALL A"), At(-BigY, -8.6), 15, TCS::White, true);
			Text(TEXT("CIVILIAN"), At(-BigY, -11.2), 15, TCS::White, true);
			Text(TEXT("LET"), At(BigY, -8.6), 15, TCS::White, true);
			Text(TEXT("THEM GO"), At(BigY, -11.2), 15, TCS::White, true);
			return Layer + 3;
		}
	private:
		TWeakObjectPtr<ATCSoldierLab> Lab;
	};

	TSharedRef<SWidget> Fact(const TCHAR* Name, TFunction<FString()> F)
	{
		return SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()[TCS::Text(Name, 19, TCS::Dim * 1.4f, true)]
			+ SVerticalBox::Slot().AutoHeight()[TCS::Live(MoveTemp(F), 34, TCS::White, true)];
	}

	TSharedRef<SWidget> SubjectScreen(TWeakObjectPtr<ATCSoldierLab> L)
	{
		auto S = [L]() -> const ATCNpc* { return L.IsValid() && L->Subject && !L->Subject->bDead ? L->Subject.Get() : nullptr; };
		auto Sum = [S] { const ATCNpc* N = S(); return TCLab::Sum(N ? N->Look.Mods : 0); };
		auto Val = [S, Sum](TFunction<FString(const ATCNpc&, const FTCSum&)> F) { return [S, Sum, F] { const ATCNpc* N = S(); return N ? F(*N, Sum()) : FString(TEXT("-")); }; };
		TSharedRef<SHorizontalBox> Pips = SNew(SHorizontalBox);
		for (int32 i = 0; i < TCLab::MaxMods; ++i)
		{
			Pips->AddSlot().FillWidth(1).Padding(4, 0)[SNew(SBox).HeightOverride(26)[SNew(SBorder).BorderImage(TCS::White1()).BorderBackgroundColor_Lambda([L, S, i]
			{
				const ATCNpc* N = S();
				const int32 Has = N ? TCLab::Count(N->Look.Mods) : 0, Plan = L.IsValid() && N ? TCLab::Count(L->Planned()) : 0;
				return FSlateColor(i < Has ? TCS::Accent : i < Plan ? TCS::Warn : TCS::Line);
			})]];
		}
		return SNew(SBorder).BorderImage(TCS::White1()).BorderBackgroundColor(FLinearColor(.006f, .012f, .016f)).Padding(FMargin(52, 40))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()[TCS::Live([L, S] { const ATCNpc* N = S(); return N ? N->PersonName : L.IsValid() && L->Coming ? FString::Printf(TEXT("%s is on the way"), *L->Coming->PersonName) : FString(TEXT("Nobody on the pedestal")); }, 50, TCS::White, true)]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 2, 0, 18)[TCS::Live([S] { const ATCNpc* N = S(); return N ? FString::Printf(TEXT("%s, %d of %d upgrades"), TC::RoleName(N->Look.Role), TCLab::Count(N->Look.Mods), TCLab::MaxMods) : FString(TEXT("Call a civilian with the green button, or bring one yourself.")); }, 26, TCS::Accent)]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 26)[Pips]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 20)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1)[Fact(TEXT("HEALTH"), Val([](const ATCNpc& N, const FTCSum& Q) { const int32 Max = FMath::RoundToInt32(100 * ATCNpc::HealthScale(&N, N.Look.Role, N.Look.Mods)); return FString::Printf(TEXT("%d / %d"), Max * N.HealthPct / 100, Max); }))]
				+ SHorizontalBox::Slot().FillWidth(1)[Fact(TEXT("HARM TAKEN"), Val([](const ATCNpc&, const FTCSum& Q) { return FString::Printf(TEXT("%d%%"), FMath::RoundToInt32(Q.Harm * 100)); }))]
				+ SHorizontalBox::Slot().FillWidth(1)[Fact(TEXT("PUNCH"), Val([](const ATCNpc&, const FTCSum& Q) { return Q.Num ? FString::Printf(TEXT("%d"), FMath::RoundToInt32(Q.Punch())) : FString(TEXT("3")); }))]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 24)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1)[Fact(TEXT("HEIGHT"), Val([](const ATCNpc&, const FTCSum& Q) { return FString::Printf(TEXT("%.2f m"), 1.81f * Q.Height); }))]
				+ SHorizontalBox::Slot().FillWidth(1)[Fact(TEXT("MASS"), Val([](const ATCNpc&, const FTCSum& Q) { return FString::Printf(TEXT("%d kg"), FMath::RoundToInt32(Q.Kilos())); }))]
				+ SHorizontalBox::Slot().FillWidth(1)[Fact(TEXT("TOP SPEED"), Val([](const ATCNpc&, const FTCSum& Q) { return FString::Printf(TEXT("%d km/h"), FMath::RoundToInt32((Q.Num ? 6.2f : 4.7f) * Q.Speed * 3.6f)); }))]
			]
			+ SVerticalBox::Slot().AutoHeight()[TCS::Text(TEXT("UPGRADES"), 19, TCS::Dim * 1.4f, true)]
			+ SVerticalBox::Slot().FillHeight(1)[SNew(STextBlock).AutoWrapText(true).Font(TCS::Font(25)).ColorAndOpacity(TCS::White).Text_Lambda([S] { const ATCNpc* N = S(); return FText::FromString(N ? (N->Look.Mods ? TCLab::Names(N->Look.Mods) : FString(TEXT("None yet. An ordinary human being."))) : FString()); })]
		];
	}

	TSharedRef<SWidget> WorkScreen(TWeakObjectPtr<ATCSoldierLab> L)
	{
		auto D = [L]() -> const FTCModDef* { return L.IsValid() && TCLab::Mods().IsValidIndex(L->Hover) ? &TCLab::Mods()[L->Hover] : nullptr; };
		auto Stock = [L](ETCRes R) { return [L, R] { return L.IsValid() && L->Office ? TC::Num(L->Office->Stock[R]) : FString(TEXT("-")); }; };
		return SNew(SBorder).BorderImage(TCS::White1()).BorderBackgroundColor(FLinearColor(.006f, .012f, .016f)).Padding(FMargin(52, 40))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()[TCS::Live([D] { const FTCModDef* M = D(); return M ? FString(M->Name) : FString(TEXT("Soldier Lab")); }, 50, TCS::White, true)]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 2, 0, 14)[TCS::LiveColor([L, D] { const FTCModDef* M = D(); if (!M) return FString(TEXT("Point at a button to read about it.")); const FString Why = L->Trouble(L->Hover); return Why.IsEmpty() ? TCLab::Price(TCLab::Cost(L.Get(), L->Hover)) : Why; }, [L, D] { return D() && !L->Trouble(L->Hover).IsEmpty() ? TCS::Warn : TCS::Accent; }, 26)]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 22)[SNew(SBox).HeightOverride(110)[SNew(STextBlock).AutoWrapText(true).Font(TCS::Font(28)).ColorAndOpacity(TCS::White).Text_Lambda([D] { const FTCModDef* M = D(); return FText::FromString(M ? FString(M->Desc) : FString::Printf(TEXT("%d procedures, at most %d for each person. Everything is paid for in advance."), TCLab::Num, TCLab::MaxMods)); })]]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)[TCS::Live([L] { return L.IsValid() && L->IsRunning() ? FString::Printf(TEXT("In progress: %s"), TCLab::Mods()[L->Queue[0]].Name) : FString(TEXT("Ready")); }, 30, TCS::White, true)]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 14)[TCS::Bar([L] { return L.IsValid() ? L->Progress() : 0.f; }, [] { return TCS::Accent; }, 26.f)]
			+ SVerticalBox::Slot().FillHeight(1)[SNew(STextBlock).AutoWrapText(true).Font(TCS::Font(24)).ColorAndOpacity(TCS::Dim * 1.6f).Text_Lambda([L]
			{
				FString T;
				if (L.IsValid()) for (int32 i = 1; i < L->Queue.Num(); ++i) T += (T.IsEmpty() ? TEXT("Next: ") : TEXT(", ")) + FString(TCLab::Mods()[L->Queue[i]].Name);
				return FText::FromString(T);
			})]
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1)[Fact(TEXT("MONEY"), Stock(ETCRes::Money))]
				+ SHorizontalBox::Slot().FillWidth(1)[Fact(TEXT("MEDICINE"), Stock(ETCRes::Medicine))]
				+ SHorizontalBox::Slot().FillWidth(1)[Fact(TEXT("MATERIALS"), Stock(ETCRes::Materials))]
				+ SHorizontalBox::Slot().FillWidth(1)[Fact(TEXT("SAMPLES"), Stock(ETCRes::Samples))]
			]
		];
	}
}

// ================================================================== the actor
ATCSoldierLab::ATCSoldierLab()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetReplicateMovement(true);
	SetNetUpdateFrequency(8.f);
	SetNetCullDistanceSquared(FMath::Square(16000.f));
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void ATCSoldierLab::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ATCSoldierLab, Office);
	DOREPLIFETIME(ATCSoldierLab, Subject);
	DOREPLIFETIME(ATCSoldierLab, Coming);
	DOREPLIFETIME(ATCSoldierLab, Queue);
	DOREPLIFETIME(ATCSoldierLab, Serial);
}

void ATCSoldierLab::BeginPlay()
{
	Super::BeginPlay();
	if (Office) Office->LabActor = this;
}

void ATCSoldierLab::EndPlay(const EEndPlayReason::Type Reason)
{
	if (HasAuthority() && Reason == EEndPlayReason::Destroyed)
	{
		// the room was torn down: whatever is not done yet is paid back
		ATCNpc* L[] = {Subject.Get(), Coming.Get()};
		for (ATCNpc* N : L) if (IsValid(N)) { Left(N); N->QuitLab(); }
	}
	Super::EndPlay(Reason);
}

// ------------------------------------------------------------------ people
bool ATCSoldierLab::Fits(const FTCPerson& P, FString* Why)
{
	const TCHAR* No = nullptr;
	if (P.Role != ETCRole::Civilian && P.Mods == 0) No = P.Role == ETCRole::Supersoldier ? TEXT("This one was made the old way. The lab works on civilians, and on soldiers who came from it.") : TEXT("Only civilians go to the Soldier Lab. Everybody else has work to do.");
	else if (TCLab::Count(P.Mods) >= TCLab::MaxMods && !(P.Mods & TCLab::Guns())) No = TEXT("Ten upgrades are all a body can take.");
	else if (P.bRoad) No = TEXT("Out on the road with a transport.");
	else if (P.Health < 25.f) No = TEXT("Too badly hurt. See a doctor first.");
	if (No && Why) *Why = No;
	return !No;
}

bool ATCSoldierLab::Invite(ATCNpc* Who, FString& Why)
{
	FTCPerson* P = Who ? Who->Data() : nullptr;
	if (!P || Who->bDead || Who->Home != Office) { Why = TEXT("Nobody there."); return false; }
	if (Who == Subject || Who == Coming) { Why = Who == Subject ? TEXT("Already on the pedestal.") : TEXT("Already on the way."); return false; }
	if (Subject && !Subject->bDead) { Why = FString::Printf(TEXT("%s stands on the pedestal. One at a time."), *Subject->PersonName); return false; }
	if (Coming && !Coming->bDead) { Why = FString::Printf(TEXT("%s is already on the way."), *Coming->PersonName); return false; }
	if (!Fits(*P, &Why)) return false;
	Coming = Who;
	Who->GoToLab();
	ForceNetUpdate();
	return true;
}

void ATCSoldierLab::Arrived(ATCNpc* Who)
{
	if (Subject == Who) return;
	Subject = Who;
	Coming = nullptr;
	Queue.Reset();
	OnRep_Subject();
	ForceNetUpdate();
}

void ATCSoldierLab::Left(ATCNpc* Who)
{
	if (Coming == Who) Coming = nullptr;
	if (Subject != Who) return;
	Subject = nullptr;
	FTCStock Back;
	for (uint8 I : Queue) Back.Add(TCLab::Cost(this, I));
	if (Queue.Num() && Office)
	{
		Office->Stock.Add(Back);
		if (ATCGameState* GS = ATCGameState::Get(this)) if (!GS->Rules.bCreative) GS->Alert(ETCAlert::Info, FString::Printf(TEXT("The Soldier Lab paid back %s: nobody is on the pedestal any more."), *TCLab::Price(Back)));
	}
	Queue.Reset();
	++Serial;
	OnRep_Serial();
	OnRep_Subject();
	ForceNetUpdate();
}

uint64 ATCSoldierLab::Planned() const
{
	uint64 M = Subject ? Subject->Look.Mods : 0;
	for (uint8 I : Queue)
	{
		if (TCLab::Guns() & TCLab::Bit(I)) M &= ~TCLab::Guns();
		M |= TCLab::Bit(I);
	}
	return M;
}

// ------------------------------------------------------------------ the console
FString ATCSoldierLab::Trouble(int32 I) const
{
	if (!Office) return TEXT("Not connected.");
	if (I == TCLab::Call)
	{
		if (Subject) return FString::Printf(TEXT("%s stands on the pedestal"), *Subject->PersonName);
		if (Coming) return FString::Printf(TEXT("%s is on the way"), *Coming->PersonName);
		return FString();
	}
	if (I == TCLab::Done) return Subject || Coming ? FString() : FString(TEXT("Nobody is here"));
	if (!TCLab::Mods().IsValidIndex(I)) return FString();
	if (!Subject) return Coming ? FString::Printf(TEXT("Wait for %s"), *Coming->PersonName) : FString(TEXT("Nobody stands on the pedestal"));
	const uint64 Plan = Planned();
	if (Plan & TCLab::Bit(I)) return (Subject->Look.Mods & TCLab::Bit(I)) ? TEXT("Already done") : TEXT("Already ordered");
	const bool bSwap = (TCLab::Guns() & TCLab::Bit(I)) && (Plan & TCLab::Guns());
	if (TCLab::Count(Plan) >= TCLab::MaxMods && !bSwap) return TEXT("Ten upgrades are all a body can take");
	if (Office->Stats.PowerRatio < .5f) return TEXT("Not enough power");
	const ATCGameState* GS = ATCGameState::Get(this);
	const FTCStock C = TCLab::Cost(this, I);
	if (!(GS && GS->Rules.bCreative) && !Office->Stock.Covers(C))
	{
		FTCStock Miss;
		for (int32 k = 0; k < 8; ++k) Miss.V[k] = FMath::Max(0.f, FMath::CeilToFloat(C.V[k] - Office->Stock.V[k]));
		return FString::Printf(TEXT("Missing: %s"), *TC::Goods(Miss));
	}
	return FString();
}

FString ATCSoldierLab::Prompt(int32 I) const
{
	if (I == TCLab::Call) return TEXT("Call a civilian to the pedestal");
	if (I == TCLab::Done) return Subject ? (Subject->Look.Mods ? FString::Printf(TEXT("Let %s go"), *Subject->PersonName) : FString::Printf(TEXT("Send %s back"), *Subject->PersonName)) : FString(TEXT("Let them go"));
	return TCLab::Mods().IsValidIndex(I) ? FString::Printf(TEXT("%s: %s"), TCLab::Mods()[I].Name, *TCLab::Price(TCLab::Cost(this, I))) : FString();
}

FString ATCSoldierLab::Press(int32 I, ATCCharacter* By, bool& bOk)
{
	bOk = false;
	if (I < 0 || I > TCLab::Done) return FString();
	FString Say = Trouble(I);
	ATCGameState* GS = ATCGameState::Get(this);
	if (I == TCLab::Done && Subject && Queue.Num()) Say = TEXT("Wait until the procedures are finished.");
	if (Say.IsEmpty() && I == TCLab::Call)
	{
		// the closest free civilian; whoever was brought here by hand is the closest
		ATCNpc* Best = nullptr;
		double Least = 1e18;
		for (const auto& A : Office->Actors)
		{
			ATCNpc* N = A.Value.Get();
			const FTCPerson* P = N ? N->Data() : nullptr;
			if (!P || N->bDead || N->Vehicle || P->Squad || !Fits(*P)) continue;
			const FVector D = N->GetActorLocation() - PedestalAt();
			const bool bHere = D.Size2D() < 900.0 && FMath::Abs(D.Z) < 250.0;
			if (!bHere && (P->Role != ETCRole::Civilian || P->Order != ETCTask::Idle)) continue;
			const double S = D.Size2D() + FMath::Abs(D.Z) * 4.0;
			if (S < Least) { Least = S; Best = N; }
		}
		if (!Best) Say = TEXT("No civilian is free right now.");
		else if (Invite(Best, Say)) { bOk = true; Say = FString::Printf(TEXT("%s is on the way."), *Best->PersonName); }
	}
	else if (Say.IsEmpty() && I == TCLab::Done)
	{
		ATCNpc* N = Subject ? Subject.Get() : Coming.Get();
		const bool bMade = N->Look.Mods != 0;
		N->QuitLab();
		N->OrderFree();
		if (bMade) N->Say(FMath::RandBool() ? TEXT("Where do you need me?") : TEXT("I feel... useful."), 4.f);
		bOk = true;
		Say = bMade ? FString::Printf(TEXT("%s is ready for duty."), *N->PersonName) : FString::Printf(TEXT("%s goes back to work."), *N->PersonName);
	}
	else if (Say.IsEmpty() && Office->Spend(TCLab::Cost(this, I), ETCMoney::Lab))
	{
		bOk = true;
		Queue.Add(uint8(I));
		if (Queue.Num() == 1) { ++Serial; OnRep_Serial(); }
		Say = FString::Printf(TEXT("%s: %s paid."), TCLab::Mods()[I].Name, *TCLab::Price(TCLab::Cost(this, I)));
		if (GS && GS->Rules.bCreative) Say = FString::Printf(TEXT("%s ordered."), TCLab::Mods()[I].Name);
	}
	MulticastPress(uint8(I), bOk);
	ForceNetUpdate();
	return Say;
}

void ATCSoldierLab::Finish()
{
	const int32 I = Queue[0];
	Queue.RemoveAt(0);
	++Serial;
	OnRep_Serial();
	FTCPerson* P = Subject->Data();
	if (!P) return;
	const bool bFirst = P->Mods == 0;
	if (TCLab::Guns() & TCLab::Bit(I)) P->Mods &= ~TCLab::Guns();
	P->Mods |= TCLab::Bit(I);
	P->Health = 100.f;
	if (P->Role != ETCRole::Supersoldier)
	{
		P->Role = ETCRole::Supersoldier;
		P->Skill = FMath::Max(P->Skill, .55f);
		P->OrderRoom = ETCRoom::None;
	}
	Subject->ApplyRole(*P);
	MulticastDone(uint8(I));
	ForceNetUpdate();
	ATCGameState* GS = ATCGameState::Get(this);
	if (GS && FMath::CountBits64(P->Mods) >= 10) TCAwards::GiveAll(this, TEXT("Titan"));
	if (GS && bFirst) GS->Alert(ETCAlert::Research, FString::Printf(TEXT("%s is no longer a civilian: the Soldier Lab finished its first procedure."), *P->Name), GetActorLocation());
	if (FMath::FRand() < .55f)
	{
		static const TCHAR* L[] = {TEXT("I can feel it. All of it."), TEXT("That tickled. And then it did not."), TEXT("Is it supposed to hum?"), TEXT("Again. Do that again."), TEXT("My hands... look at my hands."), TEXT("I am not afraid any more. Should I be?"), TEXT("Tell my cat I will be late.")};
		Subject->Say(L[FMath::RandRange(0, UE_ARRAY_COUNT(L) - 1)], 4.f);
	}
}

void ATCSoldierLab::OnRep_Serial() { Clock = 0.f; }

void ATCSoldierLab::OnRep_Subject()
{
	if (!Subject) return;
	ScanT = 2.6f;
	if (UTCFx* Fx = UTCFx::Get(this)) Fx->PlayAt(TEXT("Scan"), PedestalAt(), .8f, .8f, 2600.f);
}

void ATCSoldierLab::MulticastPress_Implementation(uint8 I, bool bOk)
{
	if (I < UE_ARRAY_COUNT(Sunk)) Sunk[I] = 1.f;
	if (UTCFx* Fx = UTCFx::Get(this)) { Fx->PlayAt(TEXT("Click"), ButtonAt(I), .8f, bOk ? .8f : .7f, 1500.f); Fx->PlayAt(bOk ? TEXT("Beep") : TEXT("Deny"), ButtonAt(I), bOk ? .5f : .4f, bOk ? 1.2f : 1.f, 1500.f); }
}

void ATCSoldierLab::MulticastDone_Implementation(uint8 I)
{
	Flash = 1.f;
	UTCFx* Fx = UTCFx::Get(this);
	if (!Fx) return;
	const FLinearColor C = TCLab::GroupColor(TCLab::Group(I));
	const FVector P = PedestalAt();
	Fx->Ring(P + FVector(0, 0, 8), 420.f, .7f, C * 3.f);
	Fx->Ring(P + FVector(0, 0, 90), 260.f, .5f, C * 3.f);
	Fx->Light(P + FVector(0, 0, 130), C, 170.f, 1400.f, .6f);
	Fx->PlayAt(TEXT("Zap"), P, .8f, .7f, 3000.f);
	Fx->PlayAt(TEXT("Heal"), P, .7f, .85f, 3000.f);
	if (Subject) if (UTCAnim* A = Subject->Body()) A->PlayShot(TEXT("Hit_Heavy"), false, 1.f, .1f);
}

FVector2D ATCSoldierLab::ButtonOn(int32 I)
{
	if (I >= TCLab::Num) return FVector2D(Lift, I == TCLab::Call ? -BigY : BigY);
	const FIntPoint Q = TCLab::Cell(I);
	return FVector2D((1.5 - Q.Y) * Pv + Lift, (Q.X - 4.5) * Pu);
}

FTransform ATCSoldierLab::PanelT() const { return FTransform(FRotator(PanTilt, 0, 0), FVector(ConX + PanX, ConY, PanZ)) * GetActorTransform(); }
FVector ATCSoldierLab::ButtonAt(int32 I) const { return PanelT().TransformPosition(FVector(ButtonOn(I), 1.0)); }

int32 ATCSoldierLab::Aim(const FVector& From, const FVector& Dir, float Reach, float* Dist) const
{
	const FTransform T = PanelT();
	const FVector A = T.InverseTransformPosition(From), D = T.InverseTransformVector(Dir);
	if (A.Z < 0.0 || D.Z > -.02) return INDEX_NONE;
	const double L = -A.Z / D.Z;
	if (L > Reach) return INDEX_NONE;
	if (Dist) *Dist = float(L);
	const FVector P = A + D * L;
	for (int32 I : {TCLab::Call, TCLab::Done}) if (FVector2D::DistSquared(FVector2D(P), ButtonOn(I)) < FMath::Square(13.0)) return I;
	// a name belongs to its button
	const int32 C = FMath::FloorToInt32(P.Y / Pu + 5.0), R = FMath::FloorToInt32(2.0 - P.X / Pv);
	if (C < 0 || C > 9 || R < 0 || R > 3) return INDEX_NONE;
	return C < 7 ? C * 4 + R : 28 + R * 3 + C - 7;
}

// ------------------------------------------------------------------ what moves and glows
void ATCSoldierLab::MakeParts()
{
	bParts = true;
	auto Add = [this](const TCHAR* Mesh)
	{
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
		C->SetCanEverAffectNavigation(false);
		C->SetStaticMesh(TCCat::Mesh(FString(TEXT("Lab/SM_Lab_")) + Mesh));
		C->SetMobility(EComponentMobility::Movable);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCullDistance(9000.f);
		C->SetupAttachment(RootComponent);
		C->RegisterComponent();
		return C;
	};
	Ring = Add(TEXT("Ring"));
	for (int32 i = 0; i < 4; ++i) Arms.Add(Add(i % 2 ? TEXT("ArmB") : TEXT("ArmA")));
	for (int32 i = 0; i < 2; ++i)
	{
		UStaticMeshComponent* C = Add(TEXT("BigButton"));
		if (UMaterialInstanceDynamic* M = C->CreateDynamicMaterialInstance(0)) M->SetVectorParameterValue(TEXT("Color"), i ? FLinearColor(1.f, .34f, .04f) : FLinearColor(.08f, 1.f, .25f));
		Big.Add(C);
	}
	Caps = NewObject<UInstancedStaticMeshComponent>(this);
	Caps->SetCanEverAffectNavigation(false);
	Caps->SetStaticMesh(TCCat::Mesh(TEXT("Lab/SM_Lab_Button")));
	Caps->SetMobility(EComponentMobility::Movable);
	Caps->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Caps->SetNumCustomDataFloats(4);
	if (UMaterialInterface* M = TCCat::Material(TEXT("M_LabButton"))) Caps->SetMaterial(0, M);
	Caps->SetupAttachment(RootComponent);
	Caps->RegisterComponent();
	const FTransform Pan = PanelT().GetRelativeTransform(GetActorTransform());
	for (int32 i = 0; i < TCLab::Num; ++i) Caps->AddInstance(FTransform(FVector(ButtonOn(i), 0)) * Pan);
	for (int32 i = 0; i < 2; ++i) Big[i]->SetRelativeTransform(FTransform(FVector(ButtonOn(TCLab::Call + i), 0)) * Pan);
	for (int32 i = 0; i < 2; ++i)
	{
		UPointLightComponent* L = NewObject<UPointLightComponent>(this);
		L->SetupAttachment(RootComponent);
		L->SetRelativeLocation(i ? FVector(ConX - 60, ConY, 175) : FVector(PedX, 0, 250));
		L->SetIntensityUnits(ELightUnits::Lumens);
		L->SetIntensity(0.f);
		L->SetAttenuationRadius(i ? 420.f : 1000.f);
		L->SetSourceRadius(20.f);
		L->SetCastShadows(false);
		if (i) L->SetSpecularScale(0.f);                               // it would shine back from the big window
		L->SetLightColor(FLinearColor(.4f, .9f, 1.f));
		L->RegisterComponent();
		L->MaxDrawDistance = 5000.f;
		L->MaxDistanceFadeRange = 800.f;
		Lamps.Add(L);
	}
	if (UTCFx* Fx = UTCFx::Get(this)) Hum = Fx->Loop(TEXT("Hum"), RootComponent, .35f, 1500.f);
	if (!FSlateApplication::IsInitialized()) return;
	const TWeakObjectPtr<ATCSoldierLab> Me = this;
	const TSharedRef<SWidget> W[] = {SNew(SLabPrint, this), SubjectScreen(Me), WorkScreen(Me)};
	for (int32 i = 0; i < 3; ++i)
	{
		UWidgetComponent* C = NewObject<UWidgetComponent>(this);
		C->SetCanEverAffectNavigation(false);
		C->SetWidgetSpace(EWidgetSpace::World);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetGenerateOverlapEvents(false);
		C->SetCastShadow(false);
		C->SetTwoSided(false);
		C->SetBlendMode(i ? EWidgetBlendMode::Opaque : EWidgetBlendMode::Transparent);
		C->SetBackgroundColor(i ? FLinearColor::Black : FLinearColor::Transparent);
		C->SetTintColorAndOpacity(i ? FLinearColor(3.f, 3.f, 3.f, 1.f) : FLinearColor(6.5f, 6.5f, 6.5f, 1.f));
		C->SetDrawSize(i ? FVector2D(1560, 1000) : FVector2D(PanW * PxCm, PanL * PxCm));
		C->SetPivot(FVector2D(.5, .5));
		C->SetWindowFocusable(false);
		C->SetSlateWidget(W[i]);
		C->SetupAttachment(RootComponent);
		C->SetMobility(EComponentMobility::Movable);
		if (i == 0)
		{
			const FVector N = Pan.GetUnitAxis(EAxis::Z), Up = Pan.GetUnitAxis(EAxis::X);
			C->SetRelativeTransform(FTransform(FRotationMatrix::MakeFromXZ(N, Up).ToQuat(), Pan.TransformPosition(FVector(0, 0, .5)), FVector(1.0 / PxCm)));
			C->SetManuallyRedraw(true);
		}
		else
		{
			// the picture sits just in front of the dark glass of its stand
			const FTransform Stand(FRotator(0, i == 1 ? 18 : -18, 0), i == 1 ? FVector(-275, -430, 0) : FVector(-275, 220, 0));
			C->SetRelativeTransform(FTransform(FRotator(0, 180, 0), FVector(-2.9, 0, 170), FVector(.1)) * Stand);
			C->SetRedrawTime(.12f);
		}
		C->RegisterComponent();
		Screens.Add(C);
	}
}

void ATCSoldierLab::Show(float Dt)
{
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const FVector Cam = PC && PC->PlayerCameraManager ? PC->PlayerCameraManager->GetCameraLocation() : FVector::ZeroVector;
	const bool bClose = FVector::DistSquared2D(Cam, GetActorLocation()) < FMath::Square(2600.0) && FMath::Abs(Cam.Z - GetActorLocation().Z - 150) < 420.0;
	if (bClose && !bParts) MakeParts();
	if (!bParts) return;
	if (bClose != bNear)
	{
		bNear = bClose;
		for (UWidgetComponent* W : Screens) { W->SetComponentTickEnabled(bNear); W->SetVisibility(bNear); }
		for (UPointLightComponent* L : Lamps) L->SetVisibility(bNear);
		PanelHash = 0;
	}
	if (!bNear) return;
	UTCFx* Fx = UTCFx::Get(this);
	const float T = GetWorld()->GetTimeSeconds();
	const bool bRun = IsRunning();
	const float Power = Office ? FMath::Clamp(Office->Stats.PowerRatio, 0.f, 1.f) : 1.f;

	// ---- the scanner ring and the four arms
	ScanT = FMath::Max(0.f, ScanT - Dt);
	const float RingGoal = ScanT > 0.f ? FMath::Lerp(48.f, 300.f, FMath::Abs(ScanT / 1.3f - 1.f)) : bRun ? 262.f + 34.f * FMath::Sin(T * 2.2f) : 305.f;
	RingZ = FMath::FInterpTo(RingZ, RingGoal, Dt, ScanT > 0.f ? 9.f : 3.f);
	Ring->SetRelativeLocationAndRotation(FVector(PedX, 0, RingZ), FRotator::ZeroRotator);
	Swing = FMath::FInterpTo(Swing, bRun && ScanT <= 0.f ? 1.f : 0.f, Dt, 3.2f);
	FVector Tip[4];
	static const float Around[] = {40.f, 140.f, 220.f, 320.f};
	for (int32 i = 0; i < 4; ++i)
	{
		const float A = FMath::DegreesToRadians(Around[i]), Side = i % 2 ? -1.f : 1.f;
		const FRotator R(Swing * 3.f * FMath::Sin(T * 3.1f + i * 1.9f) - (1.f - Swing) * 14.f, Around[i] + 180.f + Side * (1.f - Swing) * 74.f + Swing * 5.f * FMath::Sin(T * 1.7f + i), 0);
		const FTransform X(R, FVector(PedX + 205.f * FMath::Cos(A), 205.f * FMath::Sin(A), 94.f));
		Arms[i]->SetRelativeTransform(X);
		Tip[i] = (X * GetActorTransform()).TransformPosition(i % 2 ? FVector(111, 0, 88.6) : FVector(120, 0, 87));
	}
	const FLinearColor Work = bRun ? TCLab::GroupColor(TCLab::Group(Queue[0])) : FLinearColor(.4f, .9f, 1.f);
	if (Subject) { if (bRun) Subject->Treat(Swing > .4f ? 40.f : 0.f, Work, Swing * (.55f + .25f * FMath::Sin(T * 9.f))); else if (ScanT > 0.f) Subject->Treat(0.f, FLinearColor(.3f, .9f, 1.f), .35f); }
	if (bRun && Fx && Swing > .82f)
	{
		const FVector C = Subject->TiePoint();
		FxWait -= Dt;
		if (FxWait <= 0.f)
		{
			FxWait = .045f;
			for (int32 i = 0; i < 4; ++i)
			{
				if (i % 2 == 0) Fx->Beam(Tip[i], C + FMath::VRand() * 9.0, Work * (1.4f + .6f * FMath::Sin(T * 21.f + i)), 2.6f, .055f);
				else if (FMath::FRand() < .55f) Fx->Arc(Tip[i], C + FMath::VRand() * 26.0, FLinearColor(.62f, .45f, 1.f) * 3.f, 3.f);
			}
			if (FMath::FRand() < .35f) Fx->Ring(Subject->GetActorLocation() + FVector(0, 0, TC::Rnd(20, 170)), 120.f, .35f, Work * 1.4f);
		}
		SparkWait -= Dt;
		if (SparkWait <= 0.f) { SparkWait = TC::Rnd(.35f, .8f); Fx->PlayAt(FMath::RandBool() ? TEXT("Tesla") : TEXT("Zap"), C, .34f, TC::Rnd(.8f, 1.3f), 2200.f); }
	}
	Flash = FMath::Max(0.f, Flash - Dt * 1.6f);
	Lamps[0]->SetLightColor(Work);
	Lamps[0]->SetIntensity((500.f + (bRun ? 1500.f * (.75f + .25f * FMath::Sin(T * 17.f)) : 0.f) + Flash * 9000.f) * Power);
	Lamps[1]->SetIntensity(260.f * Power);
	if (Hum) Hum->SetVolumeMultiplier((bRun ? .8f : .3f) * Power);

	// ---- buttons
	const uint64 Has = Subject ? Subject->Look.Mods : 0, Plan = Planned();
	ColorWait -= Dt;
	const FTransform Pan = PanelT().GetRelativeTransform(GetActorTransform());
	bool bMoved = false, bPaint = false;
	uint32 H = GetTypeHash(Has) ^ (GetTypeHash(Plan) * 7u) ^ (Subject ? 0x55u : 0u);
	for (int32 i = 0; i < TCLab::Num; ++i)
	{
		if (Sunk[i] > 0.f)
		{
			Sunk[i] = FMath::Max(0.f, Sunk[i] - Dt * 3.f);
			Caps->UpdateInstanceTransform(i, FTransform(FVector(ButtonOn(i), -1.7 * FMath::Sin(FMath::Min(1.f, Sunk[i] * 1.3f) * HALF_PI))) * Pan, false, false, true);
			bMoved = true;
		}
		if (ColorWait > 0.f) continue;
		FLinearColor C = TCLab::GroupColor(TCLab::Group(i));
		float S = 1.1f;
		const bool bPay = !Office || Office->Stock.Covers(TCLab::Cost(this, i)) || (ATCGameState::Get(this) && ATCGameState::Get(this)->Rules.bCreative);
		if (Queue.Num() && Queue[0] == i) S = 5.f + 4.f * FMath::Sin(T * 12.f);
		else if (Has & TCLab::Bit(i)) { C = FLinearColor(.12f, 1.f, .30f); S = 4.2f; }
		else if (Plan & TCLab::Bit(i)) { C = FLinearColor(1.f, .62f, .10f); S = 3.f + 1.6f * FMath::Sin(T * 5.f); }
		else if (!Subject) S = .35f;
		else if (!bPay) { C = FLinearColor(1.f, .06f, .04f); S = .5f; }
		if (Hover == i) S = FMath::Max(S * 1.5f, 3.f);
		S *= FMath::Lerp(.1f, 1.f, Power);
		const float V[4] = {C.R, C.G, C.B, S};
		for (int32 k = 0; k < 4; ++k) Caps->SetCustomDataValue(i, k, V[k], false);
		bPaint = true;
		H = HashCombineFast(H, uint32(bPay) + i * 2);
	}
	if (bMoved || bPaint) Caps->MarkRenderStateDirty();
	for (int32 i = 0; i < 2; ++i)
	{
		float& Q = Sunk[TCLab::Call + i];
		Q = FMath::Max(0.f, Q - Dt * 3.f);
		Big[i]->SetRelativeTransform(FTransform(FVector(ButtonOn(TCLab::Call + i), -1.6 * FMath::Sin(FMath::Min(1.f, Q * 1.3f) * HALF_PI))) * Pan);
		if (UMaterialInstanceDynamic* M = Cast<UMaterialInstanceDynamic>(Big[i]->GetMaterial(0))) M->SetScalarParameterValue(TEXT("Strength"), (Hover == TCLab::Call + i ? 7.f : Trouble(TCLab::Call + i).IsEmpty() ? 3.4f + (i == 0 ? 1.4f * FMath::Sin(T * 3.f) : 0.f) : .5f) * Power);
	}
	if (ColorWait <= 0.f)
	{
		ColorWait = .07f;
		if (H != PanelHash && Screens.Num()) { PanelHash = H; DrawWait = .25f; Screens[0]->RequestRedraw(); }
	}
	// fonts can arrive a moment late: paint the panel once more
	if (DrawWait > 0.f && (DrawWait -= Dt) <= 0.f && Screens.Num()) Screens[0]->RequestRedraw();
}

void ATCSoldierLab::Tick(float Dt)
{
	Super::Tick(Dt);
	if (Office && Office->LabActor != this) Office->LabActor = this;
	if (IsRunning()) Clock += Dt * (Office && Office->Stats.PowerRatio < .5f ? .2f : 1.f);
	if (HasAuthority())
	{
		CheckWait -= Dt;
		if (CheckWait <= 0.f)
		{
			CheckWait = .5f;
			for (ATCNpc* N : {Subject.Get(), Coming.Get()}) if (N && (N->bDead || !N->Data() || N->Data()->Lab == 0)) Left(N);
			if (Coming && !IsValid(Coming)) Coming = nullptr;
			if (Subject && !IsValid(Subject)) Left(Subject);
		}
		if (IsRunning() && Clock >= TCLab::Seconds(Queue[0])) Finish();
	}
	if (GetNetMode() != NM_DedicatedServer) Show(Dt);
}
