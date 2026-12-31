#include "TCShift.h"
#include "TCCharacter.h"
#include "TCFx.h"
#include "TCGameState.h"
#include "TCOffice.h"
#include "TCPlayerController.h"
#include "TCSettings.h"
#include "TCStyle.h"
#include "Engine/World.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/DrawElements.h"

TWeakPtr<STCShift> STCShift::Open;

namespace
{
	const FVector2D ShiftSize(1120, 640);
	/** Twelve samples, four across. */
	FVector2D ShiftCell(int32 i) { return FVector2D(58.0 + (i % 4) * 168.0, 118.0 + (i / 4) * 158.0); }
	const FVector2D ShiftYes(716, 200), ShiftNo(716, 292), ShiftBtn(346, 74);
	const FVector2D ShiftWave(58, 150), ShiftWaveSize(1004, 280);
	bool ShiftIn(const FVector2D& P, const FVector2D& A, const FVector2D& Z) { return P.X >= A.X && P.Y >= A.Y && P.X <= A.X + Z.X && P.Y <= A.Y + Z.Y; }
}

void STCShift::Construct(const FArguments& A, ATCPlayerController* PC, ETCShift K)
{
	Owner = PC;
	Kind = K;
	SetCanTick(true);
	Number = FMath::RandRange(1040, 8900);
	Next();
	Open = SharedThis(this);
}

STCShift::~STCShift() {}

void STCShift::Next()
{
	Stamp = 0.f;
	Hover = INDEX_NONE;
	Why.Reset();
	if (Kind == ETCShift::Desk)
	{
		static const TCHAR* const N[] = {TEXT("Coffee, emergency"), TEXT("Duct tape (again)"), TEXT("Window glass"), TEXT("Grin-proof blinds"), TEXT("Cat food (classified)"), TEXT("Door hinges"), TEXT("Soap, 40 bars"), TEXT("Candles"), TEXT("Board games"), TEXT("Boots, left only"), TEXT("Rope, 50 m"), TEXT("Printer paper"),
			TEXT("Tomato seeds"), TEXT("Chalk"), TEXT("Batteries"), TEXT("Wool blankets"), TEXT("Nails, bent"), TEXT("Radio fuses"), TEXT("Mouse traps"), TEXT("Tea, herbal"), TEXT("Ladder, long"), TEXT("Mops"), TEXT("Whistles"), TEXT("Yellow paint")};
		static const TCHAR* const F[] = {TEXT("Kitchen"), TEXT("Infirmary"), TEXT("Workshop"), TEXT("Night shift"), TEXT("Radio room"), TEXT("Guards, east door"), TEXT("Research, second desk"), TEXT("Nobody signed this")};
		Rows.Reset();
		Sum = 0;
		TArray<int32> Used;
		const int32 K = Streak >= 5 ? 4 : 3;
		while (Rows.Num() < K)
		{
			const int32 I = FMath::RandRange(0, UE_ARRAY_COUNT(N) - 1);
			if (Used.Contains(I)) continue;
			Used.Add(I);
			const int32 C = Streak < 2 ? FMath::RandRange(1, 12) * 5 : FMath::RandRange(4, 95);
			Rows.Add({N[I], C});
			Sum += C;
		}
		Total = Sum;
		if (FMath::FRand() < .5f)
		{
			static const int32 Off[] = {10, -10, 1, -1, 2, -2, 20, -20, 9, -9};
			Total += Off[FMath::RandRange(0, Streak < 2 ? 1 : UE_ARRAY_COUNT(Off) - 1)];
			if (Total <= 0) Total = Sum + 10;
		}
		From = F[FMath::RandRange(0, UE_ARRAY_COUNT(F) - 1)];
		Number += FMath::RandRange(1, 9);
	}
	else if (Kind == ETCShift::Lab)
	{
		Odd = FMath::RandRange(0, 11);
		Twist = FMath::RandRange(0, 3);
		Turn = FMath::FRandRange(-8.f, 8.f);
	}
	else
	{
		const float Was = Goal;
		do Goal = FMath::FRandRange(.06f, .94f); while (FMath::Abs(Goal - Was) < .16f);
		Seed = FMath::FRand() * 100.f;
		Lock = 0.f;
	}
}

void STCShift::Judge(bool bRight, const FString& Reason)
{
	if (Stamp > 0.f || !Owner.IsValid()) return;
	bGood = bRight;
	Why = Reason;
	Stamp = bRight ? .62f : 1.7f;
	if (bRight)
	{
		Owner->ServerShift(Kind, uint8(FMath::Min(200, Streak)));
		++Streak;
		Best = FMath::Max(Best, Streak);
	}
	else Streak = 0;
	if (UTCFx* Fx = UTCFx::Get(Owner.Get())) Fx->Play2D(bRight ? (Kind == ETCShift::Radio ? TEXT("RadioBlip") : TEXT("Place")) : TEXT("Deny"), .45f, bRight ? 1.f + .03f * FMath::Min(Streak, 10) : 1.f);
}

void STCShift::Pick(int32 What)
{
	if (Stamp > 0.f) return;
	Chosen = What;
	if (Kind == ETCShift::Desk)
	{
		const bool bFits = Total == Sum;
		Judge(bFits == (What == 0), bFits == (What == 0) ? FString() : bFits ? FString::Printf(TEXT("It was right: %d."), Sum) : FString::Printf(TEXT("The items add up to %d, not %d."), Sum, Total));
	}
	else if (Kind == ETCShift::Lab) Judge(What == Odd, What == Odd ? FString() : FString(TEXT("That one was like the others.")));
}

void STCShift::Solve(bool bRight)
{
	const TSharedPtr<STCShift> S = Open.Pin();
	if (!S) return;
	if (S->Kind == ETCShift::Desk) S->Pick((S->Total == S->Sum) == bRight ? 0 : 1);
	else if (S->Kind == ETCShift::Lab) S->Pick(bRight ? S->Odd : (S->Odd + 1) % 12);
	else S->Dial = bRight ? S->Goal : 1.f - S->Goal;
}

void STCShift::Tick(const FGeometry& G, const double T, const float Dt)
{
	Now = T;
	if (Stamp > 0.f)
	{
		Stamp -= Dt;
		if (Stamp <= 0.f) Next();
		return;
	}
	if (Kind != ETCShift::Radio) return;
	const float Off = FMath::Abs(Dial - Goal);
	const bool bOn = Off < .016f;
	const float Was = Lock;
	Lock = FMath::Clamp(Lock + (bOn ? Dt / .85f : -Dt * 1.8f), 0.f, 1.f);
	if (bOn && int32(Was * 5) != int32(Lock * 5)) if (UTCFx* Fx = UTCFx::Get(Owner.Get())) Fx->Play2D(TEXT("Tick"), .25f, 1.f + Lock);
	if (Lock >= 1.f) Judge(true, FString());
}

int32 STCShift::FaceAt(const FVector2D& P) const
{
	for (int32 i = 0; i < 12; ++i) if (ShiftIn(P, ShiftCell(i), FVector2D(152, 144))) return i;
	return INDEX_NONE;
}

FReply STCShift::OnMouseButtonDown(const FGeometry& G, const FPointerEvent& E)
{
	const FVector2D P = G.AbsoluteToLocal(E.GetScreenSpacePosition());
	if (E.GetEffectingButton() == EKeys::LeftMouseButton && Stamp <= 0.f)
	{
		if (Kind == ETCShift::Desk) { if (ShiftIn(P, ShiftYes, ShiftBtn)) Pick(0); else if (ShiftIn(P, ShiftNo, ShiftBtn)) Pick(1); }
		else if (Kind == ETCShift::Lab) { if (const int32 I = FaceAt(P); I != INDEX_NONE) Pick(I); }
	}
	return FReply::Handled().SetUserFocus(AsShared());
}

FReply STCShift::OnMouseMove(const FGeometry& G, const FPointerEvent& E)
{
	const FVector2D P = G.AbsoluteToLocal(E.GetScreenSpacePosition());
	if (Kind == ETCShift::Radio && Stamp <= 0.f) Dial = float(FMath::Clamp((P.X - ShiftWave.X) / ShiftWaveSize.X, 0.0, 1.0));
	else if (Kind == ETCShift::Lab) Hover = FaceAt(P);
	else Hover = ShiftIn(P, ShiftYes, ShiftBtn) ? 0 : ShiftIn(P, ShiftNo, ShiftBtn) ? 1 : INDEX_NONE;
	return FReply::Handled();
}

FReply STCShift::OnKeyDown(const FGeometry& G, const FKeyEvent& E)
{
	const FKey K = E.GetKey();
	const UTCSettings& S = UTCSettings::Get();
	if (K == S.Key(TEXT("Forward")) || K == S.Key(TEXT("Back")) || K == S.Key(TEXT("Jump")))
	{
		// any step gets you up, here too
		if (ATCPlayerController* PC = Owner.Get()) { PC->Close(); if (ATCCharacter* C = PC->Me()) C->ServerStand(); }
		return FReply::Handled();
	}
	if (Kind == ETCShift::Desk)
	{
		if (K == S.Key(TEXT("Left")) || K == EKeys::Left || K == EKeys::One) { Pick(0); return FReply::Handled(); }
		if (K == S.Key(TEXT("Right")) || K == EKeys::Right || K == EKeys::Two) { Pick(1); return FReply::Handled(); }
	}
	if (Kind == ETCShift::Radio && (K == EKeys::Left || K == EKeys::Right || K == S.Key(TEXT("Left")) || K == S.Key(TEXT("Right")))) { Dial = FMath::Clamp(Dial + (K == EKeys::Left || K == S.Key(TEXT("Left")) ? -.008f : .008f), 0.f, 1.f); return FReply::Handled(); }
	return FReply::Unhandled();
}

int32 STCShift::OnPaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 L, const FWidgetStyle& St, bool bEn) const
{
	const ATCPlayerController* PC = Owner.Get();
	if (!PC) return L;
	const TSharedRef<FSlateFontMeasure> Fm = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	auto Plate = [&](int32 Ly, const FVector2D& P, const FVector2D& Z, const FLinearColor& C, float R = 6.f) { FSlateDrawElement::MakeBox(Out, L + Ly, G.ToPaintGeometry(FVector2D(Z), FSlateLayoutTransform(P)), TCS::Box(FLinearColor::White, R), ESlateDrawEffect::None, C); };
	auto Print = [&](int32 Ly, const FString& S, const FVector2D& P, int32 Size, const FLinearColor& C, float Align = 0.f, bool bBold = false) -> double
	{
		const FSlateFontInfo F = TCS::Font(Size, bBold);
		const FVector2D W = Fm->Measure(S, F);
		FSlateDrawElement::MakeText(Out, L + Ly, G.ToPaintGeometry(FVector2D(1, 1), FSlateLayoutTransform(P - FVector2D(W.X * Align, 0))), S, F, ESlateDrawEffect::None, C);
		return W.X;
	};
	auto Stroke = [&](int32 Ly, const TArray<FVector2f>& P, const FLinearColor& C, float W) { FSlateDrawElement::MakeLines(Out, L + Ly, G.ToPaintGeometry(), P, ESlateDrawEffect::None, C, true, W); };
	const FLinearColor Dark(.010f, .015f, .019f, .97f), Edge(.05f, .30f, .29f, 1.f), Fg(.90f, .94f, .95f), Soft(.42f, .50f, .54f), Cy(.10f, .78f, .72f), Ok(.22f, .80f, .36f), No(1.f, .22f, .14f);

	// ---- the screen
	Plate(0, FVector2D(-10, -10), ShiftSize + FVector2D(20, 20), FLinearColor(.004f, .005f, .006f, .96f), 18.f);
	Plate(1, FVector2D(0, 0), ShiftSize, Edge, 12.f);
	Plate(2, FVector2D(2, 2), ShiftSize - FVector2D(4, 4), Dark, 11.f);
	static const TCHAR* const Head[] = {TEXT(""), TEXT("ACCOUNTS"), TEXT("SAMPLE CHECK"), TEXT("RADIO WATCH")};
	static const TCHAR* const Task[] = {TEXT(""), TEXT("Do the items add up to the total?"), TEXT("Eleven samples are alike. Which one is not?"), TEXT("Move the mouse until the static clears, then hold still.")};
	const int32 Kd = FMath::Clamp(int32(Kind), 0, 3);
	Print(3, Head[Kd], FVector2D(58, 28), 20, Cy, 0.f, true);
	Print(3, Task[Kd], FVector2D(58, 64), 14, Fg);
	Print(3, FString::Printf(TEXT("%d in a row"), Streak), FVector2D(1062, 28), 16, Streak >= 5 ? Ok : Fg, 1.f, true);
	Print(3, FString::Printf(TEXT("each one %+.0f %%"), 8.f * FMath::Min(Streak, 10)), FVector2D(1062, 58), 11, Soft, 1.f);

	if (Kind == ETCShift::Desk)
	{
		// ---- an invoice on paper
		const FVector2D A(58, 112), Z(600, 430);
		Plate(3, A + FVector2D(6, 8), Z, FLinearColor(0, 0, 0, .5f), 3.f);
		Plate(4, A, Z, FLinearColor(.80f, .78f, .71f), 3.f);
		const FLinearColor Pen(.018f, .020f, .026f), Faint(.25f, .24f, .21f);
		Print(5, FString::Printf(TEXT("INVOICE  No. %d"), Number), A + FVector2D(30, 22), 17, Pen, 0.f, true);
		Print(5, From, A + FVector2D(Z.X - 30, 25), 13, Faint, 1.f);
		Plate(5, A + FVector2D(30, 60), FVector2D(Z.X - 60, 2), Pen, 0.f);
		for (int32 i = 0; i < Rows.Num(); ++i)
		{
			const double Y = 82 + i * 52;
			Print(5, Rows[i].N, A + FVector2D(30, Y), 18, Pen);
			Print(5, FString::Printf(TEXT("%d"), Rows[i].C), A + FVector2D(Z.X - 30, Y), 20, Pen, 1.f, true);
			Plate(5, A + FVector2D(30, Y + 36), FVector2D(Z.X - 60, 1), FLinearColor(.45f, .43f, .38f), 0.f);
		}
		Plate(5, A + FVector2D(30, 322), FVector2D(Z.X - 60, 2), Pen, 0.f);
		Print(5, TEXT("Total"), A + FVector2D(30, 342), 24, Pen, 0.f, true);
		Print(5, FString::Printf(TEXT("%d"), Total), A + FVector2D(Z.X - 30, 338), 30, Pen, 1.f, true);
		auto Knob = [&](const FVector2D& P, const FString& S, const FString& Key, const FLinearColor& C, bool bHot)
		{
			Plate(3, P, ShiftBtn, C * (bHot ? .95f : .55f), 8.f);
			Plate(4, P + FVector2D(2, 2), ShiftBtn - FVector2D(4, 4), FLinearColor(C.R * .16f, C.G * .16f, C.B * .16f, 1.f), 7.f);
			Print(5, S, P + FVector2D(24, 21), 20, Fg, 0.f, true);
			Print(5, Key, P + FVector2D(ShiftBtn.X - 22, 26), 13, Soft, 1.f, true);
		};
		const UTCSettings& Set = UTCSettings::Get();
		Knob(ShiftYes, TEXT("Approve"), Set.KeyName(TEXT("Left")), Ok, Hover == 0);
		Knob(ShiftNo, TEXT("Send back"), Set.KeyName(TEXT("Right")), No, Hover == 1);
		if (Stamp > 0.f)
		{
			// the stamp comes down on the paper
			const FLinearColor C = Chosen == 0 ? FLinearColor(.03f, .32f, .09f) : FLinearColor(.50f, .03f, .02f);
			const FString S = Chosen == 0 ? TEXT("APPROVED") : TEXT("SENT BACK");
			const FSlateFontInfo F = TCS::Font(44, true);
			const FVector2D W = Fm->Measure(S, F);
			const FSlateRenderTransform X(FQuat2D(FMath::DegreesToRadians(-13.f)));
			FSlateDrawElement::MakeText(Out, L + 7, G.ToPaintGeometry(FVector2f(W), FSlateLayoutTransform(FVector2f(A + FVector2D(150, 190))), X, FVector2f(.5f, .5f)), S, F, ESlateDrawEffect::None, C);
		}
	}
	else if (Kind == ETCShift::Lab)
	{
		const FSlateBrush* Face = TCS::Texture(TEXT("/Game/Textures/Trollge/T_TrollFace_p1"));
		for (int32 i = 0; i < 12; ++i)
		{
			const FVector2D P = ShiftCell(i);
			const bool bHot = Hover == i && Stamp <= 0.f, bShow = Stamp > 0.f && (i == Odd || i == Chosen);
			Plate(3, P, FVector2D(152, 144), bShow ? (i == Odd ? Ok : No) : bHot ? Cy : FLinearColor(.07f, .10f, .11f), 6.f);
			Plate(4, P + FVector2D(2, 2), FVector2D(148, 140), FLinearColor(.006f, .008f, .010f), 5.f);
			// the later, the smaller the difference
			const float Ease = FMath::Clamp(Streak / 8.f, 0.f, 1.f);
			FScale2D Sc(1.f, 1.f);
			float Ang = Turn;
			FLinearColor Tint(.95f, .02f, 0.f);
			if (i == Odd)
			{
				if (Twist == 0) Sc = FScale2D(-1.f, 1.f);
				else if (Twist == 1) Ang += FMath::Lerp(28.f, 11.f, Ease) * (Turn > 0.f ? -1.f : 1.f);
				else if (Twist == 2) Sc = FScale2D(1.f, FMath::Lerp(.62f, .84f, Ease));
				else Tint = FLinearColor(FMath::Lerp(.22f, .5f, Ease), .02f, 0.f);
			}
			const FSlateRenderTransform X(::Concatenate(Sc, FQuat2D(FMath::DegreesToRadians(Ang))));
			if (Face) FSlateDrawElement::MakeBox(Out, L + 5, G.ToPaintGeometry(FVector2f(104, 104), FSlateLayoutTransform(FVector2f(P + FVector2D(24, 21))), X, FVector2f(.5f, .5f)), Face, ESlateDrawEffect::None, Tint);
			Print(6, FString::Printf(TEXT("%02d"), i + 1), P + FVector2D(9, 6), 9, Soft, 0.f, true);
		}
		// notes beside the grid
		Print(3, TEXT("Infrared, slice 0.4 mm"), FVector2D(752, 124), 13, Soft);
		Print(3, TEXT("Look for a sample that is"), FVector2D(752, 160), 13, Fg);
		static const TCHAR* const Hint[] = {TEXT("mirrored"), TEXT("turned"), TEXT("squeezed"), TEXT("colder than the rest")};
		for (int32 i = 0; i < 4; ++i) Print(3, Hint[i], FVector2D(772, 188 + i * 25), 13, Cy);
	}
	else
	{
		// ---- the receiver
		Plate(3, ShiftWave - FVector2D(2, 2), ShiftWaveSize + FVector2D(4, 4), FLinearColor(.05f, .16f, .15f), 8.f);
		Plate(4, ShiftWave, ShiftWaveSize, FLinearColor(.003f, .012f, .012f), 7.f);
		for (int32 i = 1; i < 10; ++i) Plate(4, ShiftWave + FVector2D(ShiftWaveSize.X * i / 10, 6), FVector2D(1, ShiftWaveSize.Y - 12), FLinearColor(.02f, .07f, .07f), 0.f);
		const float Off = FMath::Abs(Dial - Goal), Clear = Stamp > 0.f ? 1.f : FMath::Clamp(1.f - Off / .20f, 0.f, 1.f), Sharp = Clear * Clear;
		TArray<FVector2f> P;
		for (int32 i = 0; i <= 240; ++i)
		{
			const float X = i / 240.f, T = float(FMath::Fmod(Now, 600.0));
			const float Voice = FMath::Sin(X * 34.f - T * 5.f) * (.35f + .65f * FMath::Abs(FMath::Sin(X * 5.f - T * 1.7f + Seed))) * .72f;
			const float Hiss = FMath::PerlinNoise1D(X * 210.f + T * 41.f + Seed) * 1.35f + FMath::PerlinNoise1D(X * 61.f - T * 27.f) * .5f;
			P.Add(FVector2f(float(ShiftWave.X + X * ShiftWaveSize.X), float(ShiftWave.Y + ShiftWaveSize.Y * .5 + (Voice * Sharp + Hiss * (1.f - Sharp)) * ShiftWaveSize.Y * .36)));
		}
		Stroke(5, P, FMath::Lerp(FLinearColor(.32f, .36f, .36f), FLinearColor(.20f, 1.f, .72f), Sharp), 2.f);
		// the dial below it
		const double Dy = 470;
		Plate(4, FVector2D(ShiftWave.X, Dy), FVector2D(ShiftWaveSize.X, 3), FLinearColor(.16f, .20f, .21f), 0.f);
		for (int32 i = 0; i <= 50; ++i) Plate(4, FVector2D(ShiftWave.X + ShiftWaveSize.X * i / 50.0 - .5, Dy - (i % 5 ? 8 : 15)), FVector2D(1.4, i % 5 ? 8 : 15), i % 5 ? FLinearColor(.18f, .23f, .24f) : Soft, 0.f);
		for (int32 i = 0; i <= 10; ++i) Print(5, FString::Printf(TEXT("%d"), 88 + i * 2), FVector2D(ShiftWave.X + ShiftWaveSize.X * i / 10.0, Dy + 9), 10, Soft, .5f);
		Plate(6, FVector2D(ShiftWave.X + ShiftWaveSize.X * Dial - 1.5, Dy - 26), FVector2D(3, 36), FLinearColor(1.f, .30f, .12f), 1.f);
		if (Lock > 0.f && Stamp <= 0.f) Plate(6, FVector2D(ShiftWave.X, ShiftWave.Y + ShiftWaveSize.Y - 6), FVector2D(ShiftWaveSize.X * Lock, 4), Ok, 0.f);
		if (Sharp > .55f && Stamp <= 0.f) Print(6, TEXT("There is somebody. Hold still."), ShiftWave + FVector2D(ShiftWaveSize.X * .5, 14), 13, Cy, .5f, true);
	}
	// ---- what it brought
	const float Age = PC->GetWorld() ? PC->GetWorld()->GetTimeSeconds() - PC->ShiftSayTime : 99.f;
	const double Fx0 = Kind == ETCShift::Radio ? 58.0 : Kind == ETCShift::Lab ? 752.0 : 716.0, Fy = Kind == ETCShift::Radio ? 532.0 : 404.0;
	if (Stamp > 0.f && !bGood) Print(6, Why, FVector2D(Fx0, Fy), 15, No, 0.f, true);
	else if (!PC->ShiftSay.IsEmpty() && Age < (Kind == ETCShift::Radio ? 9.f : 4.f)) Print(6, PC->ShiftSay, FVector2D(Fx0, Fy), Kind == ETCShift::Radio ? 14 : 19, Ok, 0.f, true);
	const ATCOffice* HQ = PC->Home();
	const ATCGameState* GS = ATCGameState::Get(PC);
	if (HQ && GS)
	{
		const FString S = Kind == ETCShift::Desk ? FString::Printf(TEXT("%s money in the box"), *TC::Num(HQ->Stock[ETCRes::Money])) : Kind == ETCShift::Lab ? FString::Printf(TEXT("%.0f points into the current project"), GS->TechProgress) : FString::Printf(TEXT("prices %.0f %% kinder today"), 14.f * GS->Today.Haggle);
		Print(6, S, FVector2D(Fx0, Fy + 34), 13, Soft);
		if (HQ->bAlarm) Print(6, TEXT("ALARM! The office is under attack."), FVector2D(ShiftSize.X * .5, 588), 16, No, .5f, true);
	}
	if (TCDuty::OwnDesk(PC->Me())) Print(6, TEXT("Your own desk: +25 %"), FVector2D(Fx0, Fy + 58), 13, Cy);
	Print(6, TEXT("[Esc] close     any step gets you up"), FVector2D(58, 600), 11, Soft);
	return L + 8;
}
