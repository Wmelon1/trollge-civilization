#include "TCArcade.h"
#include "TCFun.h"
#include "TCFx.h"
#include "TCGameState.h"
#include "TCPlayerController.h"
#include "TCSettings.h"
#include "TCStyle.h"
#include "Engine/World.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerState.h"
#include "Rendering/DrawElements.h"

TWeakPtr<STCArcade> STCArcade::Open;
bool STCArcade::bSelf = false;

namespace
{
	// the field of the machine; one of its pixels is three of ours
	constexpr float ArcW = 320.f, ArcH = 240.f, ArcFloor = 220.f;
	const TCHAR* const ArcDocile[2][10] = {
		{TEXT("....#####...."), TEXT("..#########.."), TEXT(".###########."), TEXT(".##..###..##."), TEXT(".##..###..##."), TEXT(".###########."), TEXT(".#.#######.#."), TEXT(".##.......##."), TEXT("..#########.."), TEXT("...##...##...")},
		{TEXT("............."), TEXT("....#####...."), TEXT("..#########.."), TEXT(".##..###..##."), TEXT(".##..###..##."), TEXT(".###########."), TEXT(".#.#######.#."), TEXT(".##.......##."), TEXT("..#########.."), TEXT("..##.....##..")}};
	const TCHAR* const ArcHostile[2][10] = {
		{TEXT("#....###....#"), TEXT("#..#######..#"), TEXT("#.#########.#"), TEXT("####..#..####"), TEXT(".###..#..###."), TEXT(".###########."), TEXT(".#.........#."), TEXT(".##.#.#.#.##."), TEXT("..###...###.."), TEXT("....#####....")},
		{TEXT(".....###....."), TEXT("...#######..."), TEXT("..#########.."), TEXT(".###..#..###."), TEXT("####..#..####"), TEXT("#############"), TEXT("#.#.......#.#"), TEXT("#.##.#.#.##.#"), TEXT("#.###...###.#"), TEXT("....#####....")}};
	const TCHAR* const ArcTangled[2][10] = {
		{TEXT("#..#.###.#..#"), TEXT(".#.#######.#."), TEXT("..#########.."), TEXT("###.#.#.#.###"), TEXT("..#.#.#.#.#.."), TEXT("#############"), TEXT(".#.........#."), TEXT("###.#.#.#.###"), TEXT("#..#######..#"), TEXT(".#.#.#.#.#.#.")},
		{TEXT(".#.#.###.#.#."), TEXT("#..#######..#"), TEXT(".##.......##."), TEXT("..#.#.#.#.#.."), TEXT("###.#.#.#.###"), TEXT(".###########."), TEXT("##.........##"), TEXT("..#.#.#.#.#.."), TEXT("##.#######.##"), TEXT("#..#.#.#.#..#")}};
	const TCHAR* const ArcMan[10] = {TEXT("......#......"), TEXT("......#......"), TEXT(".....###....."), TEXT(".....###....."), TEXT("......#......"), TEXT("...#######..."), TEXT("..#########.."), TEXT("#############"), TEXT("#############"), TEXT("##.........##")};
	const TCHAR* const ArcBig[10] = {TEXT("...##########..."), TEXT("..############.."), TEXT(".##############."), TEXT("####..####..####"), TEXT("####..####..####"), TEXT("################"), TEXT("##............##"), TEXT(".##.#.#..#.#.##."), TEXT("..###......###.."), TEXT("....########....")};
	const TCHAR* const ArcDesk[9] = {TEXT("##############"), TEXT("##############"), TEXT("##############"), TEXT("##############"), TEXT("####......####"), TEXT("####......####"), TEXT("####......####"), TEXT("####......####"), TEXT("####......####")};
	const FLinearColor ArcPaint[3] = {{.86f, .92f, .95f}, {1.f, .26f, .17f}, {.72f, .34f, 1.f}};
	const int32 ArcWorth[3] = {10, 20, 30};
	const FVector2D ArcAt(50, 40);
	constexpr double ArcScale = 3.0;
	float ArcDeskX(int32 i) { return 40.f + i * 68.f; }
	constexpr float ArcDeskY = 180.f, ArcCell = 2.f;
}

void STCArcade::Construct(const FArguments& A, ATCPlayerController* PC)
{
	Owner = PC;
	SetCanTick(true);
	Open = SharedThis(this);
	FMemory::Memzero(Desk);
}

void STCArcade::Noise(const TCHAR* Name, float Vol, float Pitch) const { if (UTCFx* Fx = UTCFx::Get(Owner.Get())) Fx->Play2D(Name, Vol, Pitch); }

FString STCArcade::State()
{
	const TSharedPtr<STCArcade> S = Open.Pin();
	if (!S) return TEXT("closed");
	static const TCHAR* const N[] = {TEXT("title"), TEXT("playing"), TEXT("hit"), TEXT("over")};
	int32 Left = 0;
	for (const FFoe& F : S->Foes) Left += F.b;
	return FString::Printf(TEXT("%s, wave %d, score %d, %d lives, %d left"), N[int32(S->Now)], S->Level1, S->Score, S->Lives, Left);
}

void STCArcade::Stop() { if (const TSharedPtr<STCArcade> S = Open.Pin()) { S->Lives = 1; S->Safe = 0.f; S->Lose(); } }

void STCArcade::Start()
{
	Score = 0;
	Lives = 3;
	Level1 = 0;
	Row = 0;
	X = 160.f;
	bSent = false;
	Theirs.Reset();
	Bits.Reset();
	Pops.Reset();
	for (int32 d = 0; d < 4; ++d) for (int32 y = 0; y < 9; ++y) for (int32 x = 0; x < 14; ++x) Desk[d][y][x] = ArcDesk[y][x] == '#';
	Now = EStep::Play;
	Safe = 1.5f;
	Wave();
	Noise(TEXT("ArcStart"), .5f);
}

void STCArcade::Wave()
{
	++Level1;
	Foes.Reset();
	Mine.Reset();
	Dir = 1;
	March = 0.f;
	FoeCool = 1.6f;
	const float Low = 38.f + FMath::Min(5, Level1 - 1) * 8.f;
	for (int32 r = 0; r < 5; ++r) for (int32 c = 0; c < 11; ++c)
	{
		FFoe F;
		F.P = FVector2f(34.f + c * 20.f, Low + r * 15.f);
		F.Kind = r == 0 ? 2 : r < 3 ? 1 : 0;
		F.b = true;
		Foes.Add(F);
	}
	if (Level1 > 1) { Pops.Add({FVector2f(160, 110), 1.6f, FString::Printf(TEXT("WAVE %d"), Level1)}); Noise(TEXT("ArcWave"), .5f); }
}

void STCArcade::Burst(const FVector2f& P, const FLinearColor& C, int32 N)
{
	for (int32 i = 0; i < N; ++i)
	{
		const float A = FMath::FRandRange(0.f, 6.2832f), V = FMath::FRandRange(14.f, 80.f);
		Bits.Add({P, FVector2f(FMath::Cos(A), FMath::Sin(A)) * V, FMath::FRandRange(.18f, .5f), C});
	}
}

bool STCArcade::Chip(const FVector2f& P, int32 Size)
{
	for (int32 d = 0; d < 4; ++d)
	{
		const int32 Cx = FMath::FloorToInt32((P.X - ArcDeskX(d)) / ArcCell), Cy = FMath::FloorToInt32((P.Y - ArcDeskY) / ArcCell);
		if (Cx < 0 || Cy < 0 || Cx >= 14 || Cy >= 9 || !Desk[d][Cy][Cx]) continue;
		for (int32 y = -Size; y <= Size; ++y) for (int32 x = -Size; x <= Size; ++x)
			if (Cx + x >= 0 && Cx + x < 14 && Cy + y >= 0 && Cy + y < 9 && (FMath::Abs(x) + FMath::Abs(y) <= Size || FMath::FRand() < .4f)) Desk[d][Cy + y][Cx + x] = false;
		Burst(P, FLinearColor(.75f, .48f, .24f), 5);
		return true;
	}
	return false;
}

void STCArcade::Lose()
{
	if (Safe > 0.f || Now != EStep::Play) return;
	--Lives;
	Row = 0;
	Shake = .5f;
	Burst(FVector2f(X, ArcFloor), FLinearColor(.2f, 1.f, .9f), 40);
	Noise(TEXT("ArcHurt"), .6f);
	Theirs.Reset();
	Now = EStep::Dead;
	Since = 0.f;
}

void STCArcade::Step(float Dt)
{
	Since += Dt;
	Shake = FMath::Max(0.f, Shake - Dt);
	for (int32 i = Bits.Num() - 1; i >= 0; --i) { Bits[i].P += Bits[i].V * Dt; Bits[i].V *= .97f; Bits[i].T -= Dt; if (Bits[i].T <= 0.f) Bits.RemoveAtSwap(i); }
	for (int32 i = Pops.Num() - 1; i >= 0; --i) { Pops[i].P.Y -= 12.f * Dt; Pops[i].T -= Dt; if (Pops[i].T <= 0.f) Pops.RemoveAt(i); }
	if (Now == EStep::Title || Now == EStep::Over) { if (bSelf && Now == EStep::Title && Since > 1.f) Start(); return; }
	if (Now == EStep::Dead)
	{
		if (Since < 1.3f) return;
		if (Lives > 0) { Now = EStep::Play; Safe = 2.f; X = 160.f; return; }
		Now = EStep::Over;
		Since = 0.f;
		Noise(TEXT("ArcOver"), .55f);
		if (ATCPlayerController* PC = Owner.Get(); PC && !bSent && Score > 0) { PC->LastPlace = 0; PC->ServerArcade(Score); }
		bSent = true;
		return;
	}
	Safe = FMath::Max(0.f, Safe - Dt);
	Cool = FMath::Max(0.f, Cool - Dt);

	// ---- whoever sits at the machine
	float Go = (bRight ? 1.f : 0.f) - (bLeft ? 1.f : 0.f);
	bool bShoot = bFire;
	if (bSelf)
	{
		float Best = 1e9f, To = 160.f;
		for (const FFoe& F : Foes) if (F.b) { const float Lead = F.P.X + Dir * 6.f, D = FMath::Abs(Lead - X) - F.P.Y * .6f; if (D < Best) { Best = D; To = Lead; } }
		for (const FShot& S : Theirs) if (S.P.Y > 120.f && FMath::Abs(S.P.X - X) < 11.f) To = X + (S.P.X > X ? -30.f : 30.f) * (X < 24.f || X > 296.f ? -1.f : 1.f);
		Go = FMath::Clamp((To - X) / 4.f, -1.f, 1.f);
		bShoot = true;
	}
	X = FMath::Clamp(X + Go * 112.f * Dt, 10.f, ArcW - 10.f);
	if (bShoot && Cool <= 0.f && Mine.Num() < 2) { Mine.Add({FVector2f(X, ArcFloor - 7.f), -250.f}); Cool = .24f; Noise(TEXT("ArcShot"), .35f, FMath::FRandRange(.95f, 1.05f)); }

	// ---- they march
	int32 Left = 0;
	float Lo = 1e9f, Hi = -1e9f, Down = 0.f;
	for (const FFoe& F : Foes) if (F.b) { ++Left; Lo = FMath::Min(Lo, F.P.X); Hi = FMath::Max(Hi, F.P.X); Down = FMath::Max(Down, F.P.Y); }
	if (Left == 0) { Score += 250 * Level1; Wave(); return; }
	March -= Dt;
	if (March <= 0.f)
	{
		March = FMath::Lerp(.055f, .62f, FMath::Pow(Left / 55.f, .8f)) / (1.f + .09f * (Level1 - 1));
		Frame ^= 1;
		++Beat;
		const bool bTurn = Dir > 0 ? Hi > ArcW - 16.f : Lo < 16.f;
		if (bTurn) Dir = -Dir;
		for (FFoe& F : Foes) if (F.b) { if (bTurn) F.P.Y += 8.f; else F.P.X += Dir * 4.f; }
		static const float Tone[] = {.55f, .5f, .45f, .4f};
		Noise(TEXT("Tick"), .30f, Tone[Beat & 3]);
		if (Down > ArcFloor - 14.f) { Lives = 1; Safe = 0.f; Lose(); return; }
		// they walk through the desks
		if (Down > ArcDeskY - 6.f) for (const FFoe& F : Foes) if (F.b) for (float O = -6.f; O <= 6.f; O += 3.f) Chip(F.P + FVector2f(O, 4.f), 1);
	}
	FoeCool -= Dt;
	if (FoeCool <= 0.f)
	{
		FoeCool = FMath::FRandRange(.35f, 1.25f) / (1.f + .16f * (Level1 - 1));
		// the lowest one of a column near the player, or of any
		TArray<const FFoe*> L;
		for (const FFoe& F : Foes) if (F.b && !Foes.ContainsByPredicate([&](const FFoe& O) { return O.b && FMath::Abs(O.P.X - F.P.X) < 2.f && O.P.Y > F.P.Y + 1.f; })) L.Add(&F);
		if (L.Num() && Theirs.Num() < 3 + Level1)
		{
			L.Sort([this](const FFoe& A, const FFoe& B) { return FMath::Abs(A.P.X - X) < FMath::Abs(B.P.X - X); });
			const FFoe* F = L[FMath::FRand() < .5f ? 0 : FMath::RandRange(0, L.Num() - 1)];
			Theirs.Add({F->P + FVector2f(0, 6), 78.f + 7.f * Level1 + F->Kind * 12.f});
		}
	}
	// ---- the big one behind them
	BonusWait -= Dt;
	if (BonusV == 0.f && BonusWait <= 0.f) { BonusV = FMath::RandBool() ? 52.f : -52.f; BonusX = BonusV > 0 ? -14.f : ArcW + 14.f; }
	if (BonusV != 0.f) { BonusX += BonusV * Dt; if (BonusX < -16.f || BonusX > ArcW + 16.f) { BonusV = 0.f; BonusWait = FMath::FRandRange(14.f, 26.f); } }

	// ---- shots
	for (int32 i = Mine.Num() - 1; i >= 0; --i)
	{
		FShot& S = Mine[i];
		S.P.Y += S.V * Dt;
		bool bGone = false;
		for (FFoe& F : Foes)
		{
			if (!F.b || FMath::Abs(F.P.X - S.P.X) > 7.f || FMath::Abs(F.P.Y - S.P.Y) > 6.f) continue;
			F.b = false;
			++Row;
			const int32 K = 1 + FMath::Min(4, Row / 6), N = ArcWorth[F.Kind] * K;
			Score += N;
			if (K > 1) Pops.Add({F.P, .5f, FString::Printf(TEXT("%d"), N)});
			Burst(F.P, ArcPaint[F.Kind], 14);
			Noise(TEXT("ArcBoom"), .32f, FMath::FRandRange(.9f, 1.15f));
			bGone = true;
			break;
		}
		if (!bGone && BonusV != 0.f && FMath::Abs(BonusX - S.P.X) < 9.f && S.P.Y < 27.f && S.P.Y > 14.f)
		{
			const int32 N = 100 * FMath::RandRange(1, 3) * (1 + FMath::Min(4, Row / 6));
			Score += N;
			Pops.Add({FVector2f(BonusX, 22), 1.f, FString::FromInt(N)});
			Burst(FVector2f(BonusX, 20), FLinearColor(1.f, .8f, .2f), 34);
			Noise(TEXT("ArcWave"), .5f, 1.3f);
			BonusV = 0.f;
			BonusWait = FMath::FRandRange(14.f, 26.f);
			bGone = true;
		}
		if (!bGone && S.P.Y > ArcDeskY && Chip(S.P, 0)) { bGone = true; Row = 0; }
		if (!bGone && S.P.Y < 10.f) { bGone = true; Row = 0; }
		if (bGone) Mine.RemoveAt(i);
	}
	for (int32 i = Theirs.Num() - 1; i >= 0; --i)
	{
		FShot& S = Theirs[i];
		S.P.Y += S.V * Dt;
		if (Chip(S.P, 1) || S.P.Y > ArcFloor + 8.f) { Theirs.RemoveAt(i); continue; }
		if (FMath::Abs(S.P.X - X) < 7.f && FMath::Abs(S.P.Y - ArcFloor) < 6.f && Safe <= 0.f) { Lose(); return; }
	}
}

void STCArcade::Tick(const FGeometry& G, const double T, const float Dt)
{
	Clock = T;
	// always the same steps, whatever the picture does
	Rest = FMath::Min(Rest + Dt, .1f);
	while (Rest >= 1.f / 120.f) { Rest -= 1.f / 120.f; Step(1.f / 120.f); }
}

FReply STCArcade::OnKeyDown(const FGeometry& G, const FKeyEvent& E)
{
	const FKey K = E.GetKey();
	const UTCSettings& S = UTCSettings::Get();
	if (K == S.Key(TEXT("Left")) || K == EKeys::Left) { bLeft = true; return FReply::Handled(); }
	if (K == S.Key(TEXT("Right")) || K == EKeys::Right) { bRight = true; return FReply::Handled(); }
	if (K == EKeys::SpaceBar || K == EKeys::Up || K == S.Key(TEXT("Forward")))
	{
		if ((Now == EStep::Title && Since > .3f) || (Now == EStep::Over && Since > 1.2f)) { if (!E.IsRepeat()) Start(); }
		else bFire = true;
		return FReply::Handled();
	}
	if (K == S.Key(TEXT("Use")) && !E.IsRepeat() && Since > .3f) { if (ATCPlayerController* PC = Owner.Get()) PC->Close(); return FReply::Handled(); }
	return FReply::Unhandled();
}

FReply STCArcade::OnKeyUp(const FGeometry& G, const FKeyEvent& E)
{
	const FKey K = E.GetKey();
	const UTCSettings& S = UTCSettings::Get();
	if (K == S.Key(TEXT("Left")) || K == EKeys::Left) bLeft = false;
	else if (K == S.Key(TEXT("Right")) || K == EKeys::Right) bRight = false;
	else if (K == EKeys::SpaceBar || K == EKeys::Up || K == S.Key(TEXT("Forward"))) bFire = false;
	else return FReply::Unhandled();
	return FReply::Handled();
}

FReply STCArcade::OnMouseButtonDown(const FGeometry& G, const FPointerEvent& E)
{
	if ((Now == EStep::Title && Since > .3f) || (Now == EStep::Over && Since > 1.2f)) Start();
	else bFire = true;
	return FReply::Handled().SetUserFocus(AsShared());
}

FReply STCArcade::OnMouseButtonUp(const FGeometry& G, const FPointerEvent& E) { bFire = false; return FReply::Handled(); }

int32 STCArcade::OnPaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 L, const FWidgetStyle& St, bool bEn) const
{
	const ATCPlayerController* PC = Owner.Get();
	if (!PC) return L;
	const TSharedRef<FSlateFontMeasure> Fm = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	const FSlateBrush* Flat = TCS::White1();
	auto Fill = [&](int32 Ly, double Ax, double Ay, double Bw, double Bh, const FLinearColor& C) { FSlateDrawElement::MakeBox(Out, L + Ly, G.ToPaintGeometry(FVector2D(Bw, Bh), FSlateLayoutTransform(FVector2D(Ax, Ay))), Flat, ESlateDrawEffect::None, C); };
	auto Round = [&](int32 Ly, double Ax, double Ay, double Bw, double Bh, const FLinearColor& C, float R) { const FSlateBrush* B = TCS::Box(C, R); FSlateDrawElement::MakeBox(Out, L + Ly, G.ToPaintGeometry(FVector2D(Bw, Bh), FSlateLayoutTransform(FVector2D(Ax, Ay))), B, ESlateDrawEffect::None, TCS::Tinted(B)); };
	auto Print = [&](int32 Ly, const FString& S, double Px, double Py, int32 Size, const FLinearColor& C, float Al = 0.f)
	{
		const FSlateFontInfo F = TCS::Font(Size, true);
		const FVector2D W = Fm->Measure(S, F);
		FSlateDrawElement::MakeText(Out, L + Ly, G.ToPaintGeometry(FVector2D(1, 1), FSlateLayoutTransform(FVector2D(Px - W.X * Al, Py))), S, F, ESlateDrawEffect::None, C);
	};
	const FVector2D J = Shake > 0.f ? FVector2D(FMath::Sin(Clock * 90) * 6 * Shake, FMath::Cos(Clock * 77) * 5 * Shake) : FVector2D::ZeroVector;
	const FVector2D O = ArcAt + J;
	// a picture made of pixels; neighbours in a row become one box
	auto Pixels = [&](int32 Ly, const TCHAR* const* S, int32 Rows, const FVector2f& P, const FLinearColor& C, float Px = 1.f)
	{
		const int32 W = FCString::Strlen(S[0]);
		const double X0 = O.X + (P.X - W * Px * .5f) * ArcScale, Y0 = O.Y + (P.Y - Rows * Px * .5f) * ArcScale;
		for (int32 y = 0; y < Rows; ++y) for (int32 x = 0; x < W;)
		{
			if (S[y][x] != '#') { ++x; continue; }
			int32 e = x;
			while (e < W && S[y][e] == '#') ++e;
			Fill(Ly, X0 + x * Px * ArcScale, Y0 + y * Px * ArcScale, (e - x) * Px * ArcScale, Px * ArcScale, C);
			x = e;
		}
	};
	const FLinearColor Teal(.12f, .95f, .85f), Soft(.35f, .55f, .60f), Bright(.92f, .97f, 1.f), Gold(1.f, .78f, .22f);
	// ---- the cabinet round the screen
	Round(0, 0, 0, 1060, 800, FLinearColor(.055f, .012f, .075f, 1.f), 22.f);
	Round(1, 8, 8, 1044, 784, FLinearColor(.012f, .010f, .020f, 1.f), 17.f);
	Round(2, ArcAt.X - 10, ArcAt.Y - 10, ArcW * ArcScale + 20, ArcH * ArcScale + 20, FLinearColor(.0f, .055f, .055f, 1.f), 14.f);
	Round(3, ArcAt.X, ArcAt.Y, ArcW * ArcScale, ArcH * ArcScale, FLinearColor(.003f, .006f, .012f, 1.f), 10.f);
	// stars
	for (int32 i = 0; i < 70; ++i)
	{
		const double Sx = FMath::Frac(i * .618034) * ArcW, Sy = FMath::Frac(i * .3819 + Clock * (.008 + .012 * (i % 3))) * ArcH;
		Fill(4, ArcAt.X + Sx * ArcScale, ArcAt.Y + Sy * ArcScale, 2 + i % 2, 2 + i % 2, FLinearColor(.25f, .35f, .45f, .35f + .3f * (i % 3)));
	}
	Fill(4, O.X + 6, O.Y + (ArcFloor + 9) * ArcScale, ArcW * ArcScale - 12, 3, FLinearColor(.05f, .55f, .50f));
	const TArray<FTCScore> Top = TCScores::Top(ATCGameState::Get(PC), ETCGame::Arcade);
	const int32 Best = FMath::Max(Score, Top.Num() ? Top[0].Points : 0);
	const double Mx = ArcAt.X + ArcW * ArcScale * .5;
	auto Table = [&](double Y)
	{
		Print(7, TEXT("BEST OF THE OFFICE"), Mx, Y, 15, Gold, .5f);
		if (Top.Num() == 0) Print(7, TEXT("nobody yet"), Mx, Y + 34, 15, Soft, .5f);
		for (int32 i = 0; i < Top.Num() && i < 5; ++i)
		{
			const bool bMe = PC->PlayerState && Top[i].Name == PC->PlayerState->GetPlayerName();
			const double Yy = Y + 34 + i * 27;
			Print(7, FString::Printf(TEXT("%d"), i + 1), Mx - 210, Yy, 15, Soft);
			Print(7, Top[i].Name.ToUpper(), Mx - 170, Yy, 15, bMe ? Teal : Bright);
			Print(7, FString::Printf(TEXT("%06d"), Top[i].Points), Mx + 210, Yy, 15, bMe ? Teal : Bright, 1.f);
		}
	};
	if (Now == EStep::Title)
	{
		Print(7, TEXT("TROLL"), Mx, ArcAt.Y + 60, 74, Bright, .5f);
		Print(7, TEXT("ATTACK"), Mx, ArcAt.Y + 150, 74, Teal, .5f);
		const int32 Fr = int32(Clock * 2) & 1;
		Pixels(6, ArcDocile[Fr], 10, FVector2f(118, 108), ArcPaint[0], 1.4f);
		Pixels(6, ArcHostile[Fr], 10, FVector2f(160, 108), ArcPaint[1], 1.4f);
		Pixels(6, ArcTangled[Fr], 10, FVector2f(202, 108), ArcPaint[2], 1.4f);
		Print(7, TEXT("10"), O.X + 118 * ArcScale, O.Y + 119 * ArcScale, 14, Soft, .5f);
		Print(7, TEXT("20"), O.X + 160 * ArcScale, O.Y + 119 * ArcScale, 14, Soft, .5f);
		Print(7, TEXT("30"), O.X + 202 * ArcScale, O.Y + 119 * ArcScale, 14, Soft, .5f);
		Table(ArcAt.Y + 410);
		if (FMath::Frac(Clock * 1.2) < .65) Print(7, TEXT("PRESS SPACE"), Mx, ArcAt.Y + 640, 26, Gold, .5f);
	}
	else
	{
		for (const FFoe& F : Foes) if (F.b) Pixels(6, F.Kind == 0 ? ArcDocile[Frame] : F.Kind == 1 ? ArcHostile[Frame] : ArcTangled[Frame], 10, F.P, ArcPaint[F.Kind]);
		if (BonusV != 0.f) Pixels(6, ArcBig, 10, FVector2f(BonusX, 20), Gold);
		for (int32 d = 0; d < 4; ++d) for (int32 y = 0; y < 9; ++y) for (int32 x = 0; x < 14;)
		{
			if (!Desk[d][y][x]) { ++x; continue; }
			int32 e = x;
			while (e < 14 && Desk[d][y][e]) ++e;
			Fill(5, O.X + (ArcDeskX(d) + x * ArcCell) * ArcScale, O.Y + (ArcDeskY + y * ArcCell) * ArcScale, (e - x) * ArcCell * ArcScale, ArcCell * ArcScale, y < 2 ? FLinearColor(.62f, .38f, .18f) : FLinearColor(.36f, .20f, .09f));
			x = e;
		}
		if (Now == EStep::Play && (Safe <= 0.f || FMath::Frac(Clock * 8) < .6)) Pixels(6, ArcMan, 10, FVector2f(X, ArcFloor), Teal);
		for (const FShot& S : Mine) Fill(6, O.X + (S.P.X - .6f) * ArcScale, O.Y + (S.P.Y - 4) * ArcScale, 4, 8 * ArcScale * .5, Bright);
		for (const FShot& S : Theirs) for (int32 k = 0; k < 4; ++k) Fill(6, O.X + (S.P.X - .6f + ((k + int32(Clock * 14)) % 2 ? 1.f : -1.f)) * ArcScale, O.Y + (S.P.Y - 4 + k * 2) * ArcScale, 4, 6, FLinearColor(1.f, .42f, .30f));
		for (const FBit& B : Bits) Fill(6, O.X + B.P.X * ArcScale, O.Y + B.P.Y * ArcScale, 4, 4, B.C.CopyWithNewOpacity(FMath::Min(1.f, B.T * 5.f)));
		for (const FPop& P : Pops) Print(7, P.S, O.X + P.P.X * ArcScale, O.Y + P.P.Y * ArcScale, P.S.StartsWith(TEXT("W")) ? 34 : 15, Gold.CopyWithNewOpacity(FMath::Min(1.f, P.T * 4.f)), .5f);
		Print(7, FString::Printf(TEXT("%06d"), Score), ArcAt.X + 18, ArcAt.Y + 8, 22, Bright);
		Print(7, FString::Printf(TEXT("BEST %06d"), Best), Mx, ArcAt.Y + 12, 15, Soft, .5f);
		for (int32 i = 0; i < Lives; ++i) Pixels(6, ArcMan, 10, FVector2f(ArcW - 12 - i * 17, 10), Teal * .8f, .9f);
		if (Row >= 6) Print(7, FString::Printf(TEXT("x%d"), 1 + FMath::Min(4, Row / 6)), ArcAt.X + 150, ArcAt.Y + 8, 22, Gold);
	}
	if (Now == EStep::Over)
	{
		Fill(6, ArcAt.X, ArcAt.Y + 170, ArcW * ArcScale, 440, FLinearColor(0, 0, 0, .80f));
		Print(7, TEXT("GAME OVER"), Mx, ArcAt.Y + 190, 54, FLinearColor(1.f, .28f, .18f), .5f);
		Print(7, FString::Printf(TEXT("%06d"), Score), Mx, ArcAt.Y + 268, 34, Bright, .5f);
		if (PC->LastPlace > 0) Print(7, PC->LastPlace == 1 ? FString(TEXT("NEW HIGH SCORE")) : FString::Printf(TEXT("NUMBER %d OF THE OFFICE"), PC->LastPlace), Mx, ArcAt.Y + 320, 18, Gold, .5f);
		Table(ArcAt.Y + 366);
		if (Since > 1.2f && FMath::Frac(Clock * 1.2) < .65) Print(7, TEXT("SPACE: AGAIN"), Mx, ArcAt.Y + 566, 20, Gold, .5f);
	}
	// lines of an old tube, and the glass over it
	for (int32 y = 0; y < int32(ArcH * ArcScale); y += 6) Fill(8, ArcAt.X, ArcAt.Y + y, ArcW * ArcScale, 2, FLinearColor(0, 0, 0, .20f));
	Fill(8, ArcAt.X, ArcAt.Y + FMath::Frac(Clock * .11) * ArcH * ArcScale, ArcW * ArcScale, 34, FLinearColor(1, 1, 1, .012f));
	const UTCSettings& K = UTCSettings::Get();
	Print(9, FString::Printf(TEXT("%s / %s  move      SPACE  fire      %s  leave"), *K.KeyName(TEXT("Left")), *K.KeyName(TEXT("Right")), *K.KeyName(TEXT("Use"))), Mx, 767, 12, Soft, .5f);
	return L + 10;
}
