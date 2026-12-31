#include "TCHud.h"
#include "TCBuildable.h"
#include "TCCatalog.h"
#include "TCCharacter.h"
#include "TCCommand.h"
#include "TCDuty.h"
#include "TCNpc.h"
#include "TCOffice.h"
#include "TCPlayerController.h"
#include "TCPlay.h"
#include "TCSettings.h"
#include "TCSky.h"
#include "TCStyle.h"
#include "TCTrollge.h"
#include "TCVehicle.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerState.h"
#include "Rendering/DrawElements.h"
#include "RHI.h"
#include "RenderTimer.h"

using namespace TCS;

/** Small immediate-mode drawing helper in local slate units. */
struct STCHud::FPen
{
	const FGeometry& G;
	FSlateWindowElementList& Out;
	int32 L;
	FVector2D Z;
	float Alpha = 1.f;
	TSharedRef<FSlateFontMeasure> M = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	FPen(const FGeometry& InG, FSlateWindowElementList& InOut, int32 InL) : G(InG), Out(InOut), L(InL), Z(InG.GetLocalSize()) {}
	FLinearColor Fade(FLinearColor C) const { C.A *= Alpha; return C; }
	void Rect(double X, double Y, double W, double H, const FLinearColor& C)
	{
		if (W > 0 && H > 0) FSlateDrawElement::MakeBox(Out, L, G.ToPaintGeometry(FVector2D(W, H), FSlateLayoutTransform(FVector2D(X, Y))), White1(), ESlateDrawEffect::None, Fade(C));
	}
	void Round(double X, double Y, double W, double H, const FLinearColor& C, float R = 6)
	{
		FSlateDrawElement::MakeBox(Out, L, G.ToPaintGeometry(FVector2D(W, H), FSlateLayoutTransform(FVector2D(X, Y))), Box(FLinearColor::White, R), ESlateDrawEffect::None, Fade(C));
	}
	void Image(const FSlateBrush* B, double X, double Y, double W, double H, const FLinearColor& C = FLinearColor::White)
	{
		FSlateDrawElement::MakeBox(Out, L, G.ToPaintGeometry(FVector2D(W, H), FSlateLayoutTransform(FVector2D(X, Y))), B, ESlateDrawEffect::None, Tinted(B, Fade(C)));
	}
	void Lines(const TArray<FVector2D>& P, const FLinearColor& C, float W = 1.f)
	{
		TArray<FVector2f> Q;
		for (const FVector2D& X : P) Q.Add(FVector2f(X));
		FSlateDrawElement::MakeLines(Out, L, G.ToPaintGeometry(), Q, ESlateDrawEffect::None, Fade(C), true, W);
	}
	FVector2D Measure(const FString& S, int32 Size, bool bBold = false) const { return M->Measure(S, Font(Size, bBold)); }
	/** Align 0 left, .5 centre, 1 right. */
	double Text(const FString& S, double X, double Y, int32 Size, const FLinearColor& C, float Align = 0.f, bool bBold = false, bool bShadow = true)
	{
		const FSlateFontInfo F = Font(Size, bBold);
		const FVector2D W = Align > 0.f ? M->Measure(S, F) : FVector2D::ZeroVector;
		const FVector2D P(X - W.X * Align, Y);
		if (bShadow) FSlateDrawElement::MakeText(Out, L, G.ToPaintGeometry(FVector2D(1, 1), FSlateLayoutTransform(P + FVector2D(1, 1))), S, F, ESlateDrawEffect::None, Fade(FLinearColor(0, 0, 0, .75f * C.A)));
		FSlateDrawElement::MakeText(Out, L + 1, G.ToPaintGeometry(FVector2D(1, 1), FSlateLayoutTransform(P)), S, F, ESlateDrawEffect::None, Fade(C));
		return W.X;
	}
	void Arc(const FVector2D& C, double R, double From, double To, const FLinearColor& Col, float W = 2.f)
	{
		TArray<FVector2D> P;
		const int32 N = FMath::Max(3, int32(FMath::Abs(To - From) / .12));
		for (int32 i = 0; i <= N; ++i) { const double A = FMath::Lerp(From, To, double(i) / N); P.Add(C + FVector2D(FMath::Cos(A), FMath::Sin(A)) * R); }
		Lines(P, Col, W);
	}
	void Meter(double X, double Y, double W, double H, float V, const FLinearColor& C)
	{
		Rect(X, Y, W, H, FLinearColor(.01f, .014f, .016f, .72f));
		Rect(X, Y, W * FMath::Clamp(V, 0.f, 1.f), H, C);
	}
};

void STCHud::Construct(const FArguments& A, ATCPlayerController* PC)
{
	Owner = PC;
	SetCanTick(true);
	SetVisibility(EVisibility::HitTestInvisible);
}

STCHud::~STCHud() { if (Hooked.IsValid()) Hooked->OnAlert.Remove(Hook); }

void STCHud::OnAlert(const FTCAlertMsg& M)
{
	Feed.Insert({M, Now}, 0);
	if (Feed.Num() > 7) Feed.SetNum(7);
}

void STCHud::Tick(const FGeometry& G, const double T, const float Dt)
{
	const ATCPlayerController* PC = Owner.Get();
	if (!PC) return;
	Now = PC->GetWorld()->GetTimeSeconds();
	ATCGameState* GS = ATCGameState::Get(PC);
	if (GS && Hooked != GS)
	{
		Hooked = GS;
		Hook = GS->OnAlert.AddSP(this, &STCHud::OnAlert);
	}
	if (ATCPlayerController* Me2 = Owner.Get(); Me2->Toasts.Num() && Now - Me2->Toasts[0].At > 7.0)
	{
		Me2->Toasts.RemoveAt(0);
		if (Me2->Toasts.Num()) Me2->Toasts[0].At = Now;
	}
	if (const ATCCharacter* C = PC->Me())
	{
		// it is dark and nobody has found the flashlight yet
		DarkWait -= Dt;
		if (DarkWait <= 0.f)
		{
			DarkWait = .5f;
			bool bDark = false;
			if (!UTCSettings::Get().bLampFound && !C->bLamp && !C->Vehicle && !C->bDown && GS)
			{
				const ATCOffice* O = ATCOffice::Closest(C, C->GetActorLocation(), 9000.f);
				bDark = O && O->IsInside(C->GetActorLocation()) ? O->Type == ETCOfficeType::Abandoned || O->Type == ETCOfficeType::Overrun || O->Stats.PowerRatio < .3f : GS->Sky && GS->Sky->NightFactor > .75f && !(O && O->IsInside(C->GetActorLocation(), 900.f));
			}
			Dark = bDark ? Dark + .5f : 0.f;
		}
		if (C->Held != LastHeld) { LastHeld = C->Held; Swap = 2.6f; }
		Swap = FMath::Max(0.f, Swap - Dt);
		// ---- first steps, one line at a time
		if (UTCSettings::Get().bHints && !bHintDone && GS && GS->HQ())
		{
			const ATCOffice* O = GS->HQ();
			bool b = false;
			switch (Hint)
			{
			case 0: b = C->GetVelocity().Size2D() > 250 && Now > 8; break;
			case 1: b = O->IsInside(C->GetActorLocation()); break;
			case 2: b = PC->Panel == ETCPanel::Dialogue; break;
			case 3: b = PC->Panel == ETCPanel::Tablet; break;
			case 4: b = C->GetActorLocation().Z > O->GetActorLocation().Z + O->Plan.RoofZ; break;
			case 5: b = PC->Panel == ETCPanel::Spawn || !C->Build.Id.IsNone(); break;
			case 6: b = O->ObjectSum(uint8(ETCFunc::RadioTower)) > 0; break;
			case 7: b = PC->Panel == ETCPanel::Tablet && PC->Tab == ETCTab::Radio; break;
			case 8: b = GS->Squads.Num() > 0; break;
			case 9: b = C->Vehicle != nullptr; break;
			case 10: b = C->ViewMode() != 0 || Now - HintTime > 40; break;
			case 11: b = !GS->Rules.bCreative || C->bFly; break;
			case 12: b = ATCRope::All(C).Num() > 0; break;
			default: bHintDone = true; break;
			}
			if (b) { ++Hint; HintTime = Now; }
		}
	}
}

int32 STCHud::OnPaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 L, const FWidgetStyle& St, bool bEn) const
{
	const ATCPlayerController* PC = Owner.Get();
	const ATCCharacter* C = PC ? PC->Me() : nullptr;
	const ATCGameState* GS = PC ? ATCGameState::Get(PC) : nullptr;
	if (!C || !GS) return L;
	FPen P(G, Out, L);
	const bool bTablet = PC->Panel == ETCPanel::Tablet || PC->Panel == ETCPanel::Pause;
	if (C->bScoped && !bTablet) Scope(P);
	P.L = L + 2;
	if (!bTablet)
	{
		World(P, C);
		P.L += 2;
		if (!C->Pool) Compass(P, C);
		Status(P);
		if (C->Pool) { Games(P, C); }
		else if (!PC->UiOpen()) { Cross(P, C); Builder(P, C); Hints(P, C); Games(P, C); }
		if (C->Vehicle) Vehicle(P, C);
		else if (PC->Panel != ETCPanel::Dialogue && !C->Pool) Weapon(P, C);
		if (PC->Panel != ETCPanel::Dialogue && !C->Pool) Vitals(P, C);
	}
	P.L += 2;
	Alerts(P);
	// an achievement
	if (PC->Toasts.Num())
	{
		const ATCPlayerController::FToast& T = PC->Toasts[0];
		const float Age = float(Now - T.At), A = FMath::Clamp(Age * 3.f, 0.f, 1.f) * FMath::Clamp(7.f - Age, 0.f, 1.f);
		const double Wd = FMath::Max(P.Measure(T.Head, 19, true).X, P.Measure(T.Text, 12).X) + 60, X0 = P.Z.X * .5 - Wd * .5, Y0 = 132 - (1.f - FMath::Clamp(Age * 3.f, 0.f, 1.f)) * 24;
		P.Alpha = A;
		P.Round(X0, Y0, Wd, 86, FLinearColor(.02f, .055f, .055f, .95f), 9);
		P.Rect(X0 + 14, Y0 + 80, (Wd - 28) * FMath::Clamp(1.f - Age / 7.f, 0.f, 1.f), 2, Accent);
		P.Text(TEXT("ACHIEVEMENT"), P.Z.X * .5, Y0 + 9, 9, Accent, .5f, true);
		P.Text(T.Head, P.Z.X * .5, Y0 + 23, 19, White, .5f, true);
		P.Text(T.Text, P.Z.X * .5, Y0 + 54, 12, Dim, .5f);
		P.Alpha = 1.f;
	}
	if (C->bDown)
	{
		P.Rect(0, P.Z.Y * .36, P.Z.X, 150, FLinearColor(.05f, .0f, .0f, .72f));
		P.Text(TEXT("YOU ARE DOWN"), P.Z.X * .5, P.Z.Y * .36 + 26, 34, Bad, .5f, true);
		P.Text(FString::Printf(TEXT("You come round in %.0f seconds. A colleague can help you up sooner."), FMath::Max(0.f, C->DownLeft)), P.Z.X * .5, P.Z.Y * .36 + 88, 15, White, .5f);
	}
	// chat
	double Y = P.Z.Y - 330;
	for (int32 i = PC->ChatLog.Num() - 1; i >= 0; --i)
	{
		const float A = PC->Panel == ETCPanel::Chat ? 1.f : FMath::Clamp(9.f - float(Now - PC->ChatLog[i].Value), 0.f, 1.f);
		if (A <= 0) continue;
		P.Alpha = A;
		P.Text(PC->ChatLog[i].Key, 34, Y, 13, White);
		Y -= 22;
	}
	P.Alpha = 1.f;
	if (UTCSettings::Get().bShowFps)
	{
		// readable in front of a bright sky, too
		const FString S = TCFpsLine();
		const FVector2D W = P.Measure(S, 13, true);
		P.Round(P.Z.X - 34 - W.X, 20, W.X + 16, W.Y + 8, FLinearColor(.01f, .014f, .016f, .62f), 5);
		P.Text(S, P.Z.X - 26, 24, 13, Accent, 1.f, true);
	}
	if (PC->bStats)
	{
		extern ENGINE_API float GAverageFPS;
		extern ENGINE_API float GAverageMS;
		const FString S = FString::Printf(TEXT("%.0f fps  %.1f ms   game %.1f  render %.1f  gpu %.1f   Trollge %d (%.2f ms)   people %d"), GAverageFPS, GAverageMS, FPlatformTime::ToMilliseconds(GGameThreadTime), FPlatformTime::ToMilliseconds(GRenderThreadTime), FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()), GS->Trolls ? GS->Trolls->Num() : 0, GS->Trolls ? GS->Trolls->LastMs : 0.f, GS->Npcs.Num());
		P.Round(P.Z.X * .5 - 420, 108, 840, 46, FLinearColor(0, 0, 0, .6f), 4);
		P.Text(S, P.Z.X * .5, 112, 11, White, .5f, false, false);
		P.Text(TCPictureLine(), P.Z.X * .5, 132, 11, Accent, .5f, false, false);
	}
	return P.L + 3;
}

// ------------------------------------------------------------------ parts of the picture
void STCHud::Vitals(FPen& P, const ATCCharacter* C) const
{
	const double X = 34, Y = P.Z.Y - 92;
	const float Hp = C->Health / C->MaxHealth();
	const FLinearColor Hc = Hp < .3f ? FMath::Lerp(Bad, FLinearColor(1.f, .5f, .4f), .5f + .5f * FMath::Sin(Now * 7)) : Hp < .6f ? Warn : FLinearColor(.86f, .93f, .92f);
	P.Text(FString::Printf(TEXT("%d"), FMath::Max(0, FMath::CeilToInt32(C->Health))), X, Y - 6, 28, Hc, 0, true);
	P.Meter(X + 74, Y + 9, 210, 7, Hp, Hc);
	P.Meter(X + 74, Y + 20, 210, 3, C->Stamina / 100.f, FLinearColor(.35f, .62f, .75f, .9f));
	const TPair<const TCHAR*, float> N[] = {{TEXT("FOOD"), C->Food}, {TEXT("WATER"), C->Water}, {TEXT("SANITY"), C->Sanity}, {TEXT("ENERGY"), C->Energy}};
	const FLinearColor Col[] = {TC::ResColor(ETCRes::Food), TC::ResColor(ETCRes::Water), FLinearColor(.72f, .55f, .98f), FLinearColor(.95f, .86f, .45f)};
	for (int32 i = 0; i < 4; ++i)
	{
		const double Q = X + i * 72.0;
		const bool bLow = N[i].Value < 25;
		P.Text(N[i].Key, Q, Y + 36, 8, bLow ? Bad : Dim, 0, true, false);
		P.Meter(Q, Y + 50, 62, 4, N[i].Value / 100.f, bLow ? Bad : Col[i]);
	}
}

void STCHud::Weapon(FPen& P, const ATCCharacter* C) const
{
	const FTCWeaponDef* W = C->Weapon();
	if (C->Carry)
	{
		P.Text(FString::Printf(TEXT("Carrying %s"), *C->Carry->PersonName), P.Z.X - 34, P.Z.Y - 102, 14, White, 1.f, true);
		P.Text(C->Carry->bBound ? FString(TEXT("the bleeding has stopped")) : FString(TEXT("to a bed in the infirmary, quickly")), P.Z.X - 34, P.Z.Y - 78, 11, C->Carry->bBound ? Dim : Warn, 1.f);
		if (!C->Carry->bBound) P.Meter(P.Z.X - 184, P.Z.Y - 56, 150, 4, C->Carry->BleedPct / 100.f, Bad);
		return;
	}
	if (!W) return;
	const double R = P.Z.X - 34, Y = P.Z.Y - 98;
	const FTCSlot* S = C->Slot();
	P.Text(W->Name, R, Y - 4, 13, White, 1.f, true);
	if (W->Mag > 0 && S)
	{
		const bool bLow = S->Mag <= W->Mag / 4;
		const FString Sp = FString::Printf(TEXT(" / %d"), S->Spare);
		const double Wd = P.Measure(Sp, 14).X;
		P.Text(Sp, R, Y + 26, 14, Dim, 1.f);
		P.Text(FString::Printf(TEXT("%d"), S->Mag), R - Wd, Y + 14, 27, bLow ? Bad : White, 1.f, true);
		if (C->IsReloading()) { P.Text(TEXT("RELOADING"), R, Y + 52, 9, Accent, 1.f, true); P.Meter(R - 130, Y + 66, 130, 3, C->ReloadFraction(), Accent); }
	}
	else
	{
		const UTCSettings& K = UTCSettings::Get();
		FString H;
		if (W->Kind == ETCWeaponKind::Manipulator) H = FString::Printf(TEXT("[%s] spawn menu   [%s] grab / place"), *K.KeyName(TEXT("Spawn")), *K.KeyName(TEXT("Fire")));
		else if (W->Kind == ETCWeaponKind::Rope) H = FString::Printf(TEXT("%s   [%s] change"), ATCRope::Styles()[C->RopeStyle % ATCRope::Styles().Num()].Name, *K.KeyName(TEXT("Melee")));
		else if (W->Kind == ETCWeaponKind::Scanner) H = TEXT("Hold fire on a Trollge to study it");
		else if (W->Kind == ETCWeaponKind::Medkit) H = TEXT("Left: treat others   Right: treat yourself");
		else if (W->Id == TEXT("Wrench")) H = FString::Printf(TEXT("[%s] hold: repair pipes and fuses"), *K.KeyName(TEXT("Use")));
		if (!H.IsEmpty()) P.Text(H, R, Y + 20, 10, Dim, 1.f);
	}
	// the bag, briefly after switching
	const float A = FMath::Clamp(Swap, 0.f, 1.f);
	if (A > 0)
	{
		const float Keep = P.Alpha;
		P.Alpha = A;
		double Yy = Y - 24 - C->Bag.Num() * 24;
		for (int32 i = 0; i < C->Bag.Num(); ++i)
		{
			const FTCWeaponDef* D = TCCat::Weapon(C->Bag[i].Id);
			const bool b = i == C->Held;
			if (b) P.Round(R - 218, Yy - 3, 224, 23, FLinearColor(.02f, .20f, .19f, .8f), 4);
			P.Text(D ? D->Name : TEXT("?"), R - 24, Yy, 11, b ? White : Dim, 1.f, b);
			P.Text(FString::Printf(TEXT("%d"), i + 1), R - 2, Yy, 11, b ? Accent : Dim, 1.f, true);
			Yy += 24;
		}
		P.Alpha = Keep;
	}
}

void STCHud::Cross(FPen& P, const ATCCharacter* C) const
{
	const FVector2D O = P.Z * .5;
	const FTCWeaponDef* W = C->Weapon();
	const int32 Mode = C->ViewMode();                                   // looking at your own face there is nothing to aim at
	if (C->Vehicle)
	{
		if (C->Vehicle->GunsOf(C->Seat).Num() && Mode != 2)
		{
			P.Arc(O, 17, 0, 6.2832, FLinearColor(1, 1, 1, .65f), 1.2f);
			P.Rect(O.X - 1, O.Y - 1, 2, 2, Bad);
		}
	}
	else if (W && !C->Sit.b && !C->bScoped && !C->bDown && !C->Carry && C->Busy == ETCHold::None)
	{
		const bool bSight = Mode == 0 && C->bAim && W->Kind != ETCWeaponKind::Medkit && W->Kind != ETCWeaponKind::Foam && !TCIsTool(W->Kind) && W->Kind != ETCWeaponKind::Throw && W->Kind != ETCWeaponKind::Melee && W->Kind != ETCWeaponKind::Designator;
		if (!bSight && Mode != 2)
		{
			const FLinearColor Cc(1, 1, 1, .8f), Sh(0, 0, 0, .5f);
			if (TCIsTool(W->Kind) || W->Kind == ETCWeaponKind::Melee || W->Kind == ETCWeaponKind::Medkit) { P.Rect(O.X - 2, O.Y - 2, 4, 4, Sh); P.Rect(O.X - 1, O.Y - 1, 2, 2, Cc); }
			else
			{
				const double Gp = 5 + C->SpreadNow() * 5.2, Ln = 7;
				for (int32 k = 0; k < 2; ++k)
				{
					const FLinearColor X = k ? Cc : Sh;
					const double T = k ? 1.6 : 3.2;
					P.Rect(O.X - T / 2, O.Y - Gp - Ln, T, Ln, X); P.Rect(O.X - T / 2, O.Y + Gp, T, Ln, X);
					P.Rect(O.X - Gp - Ln, O.Y - T / 2, Ln, T, X); P.Rect(O.X + Gp, O.Y - T / 2, Ln, T, X);
				}
			}
		}
		if (W->Kind == ETCWeaponKind::Scanner && C->ScanT > 0) { P.Arc(O, 26, -HALF_PI, -HALF_PI + 6.2832 * C->ScanT, Accent, 3); P.Text(TEXT("SCANNING"), O.X, O.Y + 36, 10, Accent, .5f, true); }
		if (W->Kind == ETCWeaponKind::Capture && Mode != 2)
		{
			const ATCTrollgeManager* TM = ATCTrollgeManager::Get(C);
			const ATCOffice* Of = Owner->Home();
			const int32 I = C->NetFoe && TM ? TM->IndexOf(C->NetFoe) : INDEX_NONE;
			FVector2D S;
			if (I != INDEX_NONE && Owner->ProjectWorldLocationToScreen(TM->AimPoint(I), S, false))
			{
				// corners around the one the net goes for
				S /= P.G.GetAccumulatedLayoutTransform().GetScale();
				const double D = FVector::Dist(TM->AimPoint(I), Owner->PlayerCameraManager->GetCameraLocation());
				const double H = FMath::Clamp(105.0 / FMath::Max(100.0, D) * P.Z.X * .5 / FMath::Tan(FMath::DegreesToRadians(Owner->PlayerCameraManager->GetFOVAngle() * .5)), 12.0, 420.0), Wd = H * .55, Ln = FMath::Max(6.0, H * .22);
				const FLinearColor Col = C->bNetOk ? Accent : Warn;
				for (int32 k = 0; k < 4; ++k)
				{
					const double X = k & 1 ? 1 : -1, Y = k & 2 ? 1 : -1;
					P.Lines({S + FVector2D(X * Wd, Y * (H - Ln)), S + FVector2D(X * Wd, Y * H), S + FVector2D(X * (Wd - Ln), Y * H)}, Col, 2.2f);
				}
				P.Text(C->NetSay, S.X, S.Y + H + 8, 12, Col, .5f, true);
			}
			if (Of) P.Text(Of->Stats.Cells ? FString::Printf(TEXT("%d of %d cells taken"), Of->Specimens.Num(), Of->Stats.Cells) : FString(TEXT("No containment cell: put one up, or order a Containment room")), P.Z.X - 34, P.Z.Y - 126, 11, Of->Stats.Cells > Of->Specimens.Num() ? Dim : Warn, 1.f);
		}
		if (W->Kind == ETCWeaponKind::Designator)
		{
			static const TCHAR* N[] = {TEXT("Move to"), TEXT("Attack-move"), TEXT("Charge"), TEXT("Defend here"), TEXT("Follow me"), TEXT("Hold"), TEXT("Artillery barrage"), TEXT("Orbital lance"), TEXT("Tactical missile"), TEXT("Singularity")};
			const ATCGameState* GS = ATCGameState::Get(C);
			const UTCCommand* Cm = UTCCommand::Get(C);
			double Y = O.Y - 5 * 22;
			for (int32 i = 0; i < 10; ++i, Y += 22)
			{
				const bool b = i == C->Designate;
				FString S = N[i];
				if (i >= 6 && GS) S += GS->SuperCooldown[i - 5] > 0 ? FString::Printf(TEXT("  %.1f h"), GS->SuperCooldown[i - 5]) : FString();
				if (b) P.Round(O.X + 210, Y - 2, 190, 21, FLinearColor(.25f, .03f, .02f, .8f), 4);
				P.Text(S, O.X + 220, Y, 11, b ? White : Dim, 0, b);
			}
			P.Text(FString::Printf(TEXT("[%s] or aim + wheel: change order"), *UTCSettings::Get().KeyName(TEXT("Grid"))), O.X + 220, Y + 6, 9, Dim);
			P.Arc(O, 22, 0, 6.2832, FLinearColor(1.f, .25f, .15f, .8f), 1.4f);
			if (C->bAim) { const double D = FVector::Dist(C->LookPoint(250000.f), C->GetActorLocation()) / 100; P.Text(FString::Printf(TEXT("%.0f m"), D), O.X, O.Y + 30, 12, White, .5f, true); }
		}
	}
	// hits given and taken
	const float Mt = float(Now) - C->MarkTime;
	if (Mt < .28f)
	{
		const float A = 1.f - Mt / .28f;
		const double A0 = 8 + Mt * 26, A1 = A0 + 9;
		FLinearColor Col = C->MarkKind == 2 ? Bad : C->MarkKind == 1 ? Warn : White;
		Col.A = A;
		for (int32 i = 0; i < 4; ++i) { const FVector2D D((i & 1 ? 1 : -1) * .7071, (i & 2 ? 1 : -1) * .7071); P.Lines({O + D * A0, O + D * A1}, Col, C->MarkKind == 2 ? 3.f : 2.f); }
	}
	const float Ht = float(Now) - C->HurtTime;
	if (Ht < 1.1f)
	{
		const FVector D = -C->HurtDir;
		const double Yaw = FMath::DegreesToRadians(FRotator::NormalizeAxis(D.Rotation().Yaw - C->GetControlRotation().Yaw + (Mode == 2 ? 180.f : 0.f))) - HALF_PI;
		FLinearColor Col = Bad;
		Col.A = 1.f - Ht / 1.1f;
		P.Arc(O, 120, Yaw - .32, Yaw + .32, Col, 7.f);
	}
	if (C->Busy != ETCHold::None)
	{
		const float V = C->BusyPct / 100.f;
		P.Arc(O, 30, 0, 6.2832, FLinearColor(0, 0, 0, .55f), 7.f);
		if (V > .01f) P.Arc(O, 30, -HALF_PI, -HALF_PI + 6.2832 * V, Accent, 5.f);
		P.Text(FString::Printf(TEXT("%d %%"), C->BusyPct), O.X, O.Y - 9, 12, White, .5f, true);
	}
	if (!C->Focus.Text.IsEmpty()) P.Text(C->Focus.Text, O.X, O.Y + (C->Vehicle ? 330 : 96), 14, White, .5f, true);
}

void STCHud::Compass(FPen& P, const ATCCharacter* C) const
{
	const double W = FMath::Min(620.0, P.Z.X * .4), X0 = P.Z.X * .5 - W / 2, Y = 26;
	const float Yaw = C->GetControlRotation().Yaw;
	const double Px = W / 120.0;
	P.Round(X0 - 10, Y - 8, W + 20, 34, FLinearColor(.01f, .014f, .017f, .52f), 6);
	static const TCHAR* N[] = {TEXT("E"), TEXT("SE"), TEXT("S"), TEXT("SW"), TEXT("W"), TEXT("NW"), TEXT("N"), TEXT("NE")};
	for (int32 a = 0; a < 360; a += 15)
	{
		const float D = FRotator::NormalizeAxis(a - Yaw);
		if (FMath::Abs(D) > 58) continue;
		const double X = P.Z.X * .5 + D * Px;
		const float Fd = 1.f - FMath::Pow(FMath::Abs(D) / 60.f, 3.f);
		if (a % 45 == 0) P.Text(N[a / 45], X, Y - 4, a % 90 == 0 ? 13 : 10, FLinearColor(1, 1, 1, (a % 90 == 0 ? 1.f : .7f) * Fd), .5f, true);
		else P.Rect(X, Y + 3, 1, 7, FLinearColor(1, 1, 1, .4f * Fd));
	}
	P.Rect(P.Z.X * .5 - 1, Y + 16, 2, 7, Accent);
	const ATCGameState* GS = ATCGameState::Get(C);
	const FVector Me = C->Vehicle ? C->Vehicle->GetActorLocation() : C->GetActorLocation();
	auto Mark = [&](const FVector& At, const FLinearColor& Col, const FString& T, float MinD)
	{
		const FVector D = At - Me;
		const double Ds = D.Size2D();
		if (Ds < MinD) return;
		const float A = FRotator::NormalizeAxis(FMath::RadiansToDegrees(FMath::Atan2(D.Y, D.X)) - Yaw);
		const double X = P.Z.X * .5 + FMath::Clamp(A, -58.f, 58.f) * Px;
		P.Round(X - 4, Y + 19, 8, 8, Col, 4);
		if (FMath::Abs(A) < 9) P.Text(FString::Printf(TEXT("%s  %.0f m"), *T, Ds / 100), X, Y + 31, 10, Col, .5f, true);
	};
	if (const ATCOffice* H = GS->HQ()) Mark(H->GetActorLocation(), Accent, TEXT("Headquarters"), 6000);
	for (const ATCOffice* O : GS->Offices) if (O && !O->IsHQ() && O->bKnown && FVector::DistSquared2D(O->GetActorLocation(), Me) < FMath::Square(160000.0)) Mark(O->GetActorLocation(), O->Stats.Pop > 0 ? FLinearColor(.6f, .75f, .85f) : Dim, O->OfficeName, 5000);
	for (const FTCMission& M : GS->Missions) if (M.State == 1 && M.bPlayerLed) Mark(M.Loc, TC::AlertColor(ETCAlert::Mission), M.Title, 2500);
	for (const FTCHaul& H : GS->Hauls)
	{
		// our transports: red while they are attacked, otherwise only when they are close
		if (!H.bOurs || H.Step < ETCHaulStep::Out || H.Step == ETCHaulStep::Done || (C->Vehicle && C->Vehicle->Haul == H.Id)) continue;
		if (H.bAttacked || FVector::DistSquared2D(H.At, Me) < FMath::Square(90000.0)) Mark(H.At, H.bAttacked ? Bad : FLinearColor(.95f, .72f, .25f), TEXT("Supply transport"), 1500);
	}
	TArray<ATCTroubleSpot*> Tr;
	UTCDuty::Troubles(C, Tr);
	for (const ATCTroubleSpot* X : Tr) Mark(X->Heart(), Bad, TCDuty::TroubleName(X->Kind), 300);
	for (TActorIterator<ATCNpc> It(C->GetWorld()); It; ++It) if (It->bFallen && !It->bDead && !It->CarriedBy) Mark(It->GetActorLocation(), It->bBound ? Warn : Bad, TEXT("Badly hurt"), 300);
	if (const APlayerState* Ps = C->GetPlayerState()) if (const FTCDirector* Me1 = TCDuty::Find(GS, Ps->GetPlayerName()); Me1 && Me1->Room && !Me1->bMoved && GS->HQ()) if (const FTCRoom* Rm = GS->HQ()->Rooms.FindByPredicate([Me1](const FTCRoom& Q) { return Q.Id == Me1->Room; }))
		Mark(GS->HQ()->ToWorld(TCPlan::CellCenter(Rm->Floor, Rm->X + Rm->W / 2, Rm->Y + Rm->H / 2)), Accent, Rm->Floor < 0 ? *FString::Printf(TEXT("Your office, basement %d"), -Rm->Floor) : Rm->Floor ? TEXT("Your office, upper floor") : TEXT("Your office, ground floor"), 100);
	for (const FFeed& F : Feed) if (F.M.Type == ETCAlert::Danger && Now - F.T < 14 && !F.M.Loc.IsZero()) Mark(F.M.Loc, Bad, TEXT("Threat"), 1500);
}

void STCHud::Status(FPen& P) const
{
	const ATCPlayerController* PC = Owner.Get();
	const ATCGameState* GS = ATCGameState::Get(PC);
	const ATCOffice* H = GS->HQ();
	const double X = 34;
	double Y = 24;
	const float Hr = GS->HourOfDay();
	P.Text(FString::Printf(TEXT("DAY %d"), GS->Day()), X, Y, 15, White, 0, true);
	P.Text(FString::Printf(TEXT("%02d:%02d   %s"), int32(Hr), int32(FMath::Frac(Hr) * 60), TC::WeatherName(GS->Weather)), X + 82, Y + 2, 12, GS->IsNight() ? FLinearColor(.55f, .68f, .95f) : White);
	if (!H) return;
	Y += 28;
	struct R { ETCRes Id; float V, D; };
	const FTCOfficeStats& S = H->Stats;
	const R L[] = {{ETCRes::Food, H->Stock[ETCRes::Food], S.Rate[ETCRes::Food]}, {ETCRes::Water, H->Stock[ETCRes::Water], S.Rate[ETCRes::Water]}, {ETCRes::Medicine, H->Stock[ETCRes::Medicine], S.Rate[ETCRes::Medicine]}, {ETCRes::Ammo, H->Stock[ETCRes::Ammo], S.Rate[ETCRes::Ammo]}, {ETCRes::Materials, H->Stock[ETCRes::Materials], S.Rate[ETCRes::Materials]}, {ETCRes::Money, H->Stock[ETCRes::Money], S.Rate[ETCRes::Money]}};
	double Xx = X;
	for (const R& I : L)
	{
		const bool bLow = (I.Id == ETCRes::Food || I.Id == ETCRes::Water) && I.V < S.Pop * 2.f;
		P.Round(Xx, Y + 5, 7, 7, TC::ResColor(I.Id), 3);
		P.Text(TC::Num(I.V), Xx + 11, Y, 11, bLow ? Bad : White, 0, true);
		Xx += 62;
	}
	Y += 22;
	const bool bPow = S.PowerRatio > .97f;
	P.Text(FString::Printf(TEXT("%d people   %s   building %d%%"), S.Pop, bPow ? *FString::Printf(TEXT("power %.0f/%.0f kW"), S.PowerUse, S.PowerMake) : TEXT("POWER SHORTAGE"), int32(S.Condition)), X, Y, 10, bPow && S.Condition > 45 ? Dim : Warn);
	if (GS->Today.Stage)
	{
		Y += 19;
		P.Text(GS->Today.Stage == 1 ? FString::Printf(TEXT("briefing: %d of %d are at the table"), GS->Today.Here, GS->Today.Called) : FString(TEXT("briefing")), X, Y, 11, Accent, 0, true);
	}
	else if (GS->Today.Theme != ETCTheme::None && GS->Hours < GS->Today.Until)
	{
		Y += 19;
		P.Text(FString::Printf(TEXT("today: %s   %s"), *FString(TCDuty::ThemeName(GS->Today.Theme)).ToLower(), *TCDuty::ThemeGain(GS->Today.Theme, GS->Today.Power)), X, Y, 10, Accent);
	}
	if (GS->Report.Day == GS->Day() && PC->ReadDay != GS->Report.Day && Hr < 13.f)
	{
		Y += 21;
		const FString S2 = FString::Printf(TEXT("[%s]  Morning report"), *UTCSettings::Get().KeyName(TEXT("Report")));
		const FVector2D M2 = P.Measure(S2, 11, true);
		P.Round(X - 6, Y - 3, M2.X + 12, M2.Y + 6, FLinearColor(.02f, .20f, .19f, .85f), 4);
		P.Text(S2, X, Y, 11, White, 0, true);
	}
	TArray<ATCTroubleSpot*> Tr;
	UTCDuty::Troubles(PC, Tr);
	for (const ATCTroubleSpot* X1 : Tr)
	{
		Y += 22;
		const FString S1 = FString::Printf(TEXT("%s: %s"), *FString(TCDuty::TroubleName(X1->Kind)).ToUpper(), *X1->Where());
		const FVector2D M1 = P.Measure(S1, 11, true);
		P.Round(X - 6, Y - 3, M1.X + 12, M1.Y + 6, FLinearColor(.42f, .03f, .01f, .62f + .2f * FMath::Sin(Now * 5)), 4);
		P.Text(S1, X, Y, 11, White, 0, true);
	}
	if (H->bAlarm)
	{
		const float A = .55f + .45f * FMath::Sin(Now * 6);
		P.Round(P.Z.X * .5 - 130, 78, 260, 26, FLinearColor(.5f, .02f, .01f, .8f * A), 5);
		P.Text(S.Attackers > 0 ? FString::Printf(TEXT("ALARM   %d hostile near the office"), S.Attackers) : FString(TEXT("ALARM")), P.Z.X * .5, 82, 12, White, .5f, true);
	}
}

void STCHud::Alerts(FPen& P) const
{
	double Y = 104;
	const double R = P.Z.X - 34;
	for (int32 i = 0; i < Feed.Num(); ++i)
	{
		const float Age = float(Now - Feed[i].T);
		const float Life = Feed[i].M.Type == ETCAlert::Danger || Feed[i].M.Type == ETCAlert::Mission ? 13.f : 9.f;
		const float A = FMath::Clamp(Life - Age, 0.f, 1.f) * FMath::Clamp(Age * 5.f, 0.f, 1.f);
		if (A <= 0) continue;
		P.Alpha = A;
		// wrap to a readable column
		TArray<FString> Words, Lines;
		Feed[i].M.Text.ParseIntoArrayWS(Words);
		FString L;
		for (const FString& W : Words)
		{
			const FString T = L.IsEmpty() ? W : L + TEXT(" ") + W;
			if (P.Measure(T, 12).X > 360 && !L.IsEmpty()) { Lines.Add(L); L = W; }
			else L = T;
		}
		if (!L.IsEmpty()) Lines.Add(L);
		const FLinearColor C = TC::AlertColor(Feed[i].M.Type);
		const double H = Lines.Num() * 18 + 14, X = R - 392 + (1.f - FMath::Clamp(Age * 4.f, 0.f, 1.f)) * 60;
		P.Round(X, Y, 392, H, FLinearColor(.012f, .017f, .021f, .80f), 6);
		P.Rect(X, Y + 5, 3, H - 10, C);
		for (int32 k = 0; k < Lines.Num(); ++k) P.Text(Lines[k], X + 15, Y + 6 + k * 18, 12, White, 0, false, false);
		Y += H + 7;
		if (Y > P.Z.Y * .62) break;
	}
	P.Alpha = 1.f;
	// answers to what you just did
	const ATCCharacter* C = Owner->Me();
	const float N = C ? float(Now) - C->NoteTime : 99.f;
	if (C && N < 4.2f && !C->Note.IsEmpty())
	{
		P.Alpha = FMath::Clamp(4.2f - N, 0.f, 1.f);
		P.Text(C->Note, P.Z.X * .5, P.Z.Y * .5 + 132, 15, C->NoteTone == 1 ? Warn : C->NoteTone == 2 ? FLinearColor(.55f, .90f, 1.f) : White, .5f, true);
		P.Alpha = 1.f;
	}
}

/** Names, speech bubbles and markers glued to things in the world. */
void STCHud::World(FPen& P, const ATCCharacter* C) const
{
	const ATCPlayerController* PC = Owner.Get();
	const ATCGameState* GS = ATCGameState::Get(PC);
	const float Sc = P.G.GetAccumulatedLayoutTransform().GetScale();
	const FVector Cam = PC->PlayerCameraManager->GetCameraLocation();
	auto Project = [&](const FVector& W, FVector2D& S) { FVector2D Q; if (!PC->ProjectWorldLocationToScreen(W, Q, false)) return false; S = Q / Sc; return S.X > -200 && S.Y > -100 && S.X < P.Z.X + 200 && S.Y < P.Z.Y + 100; };
	for (TActorIterator<ATCNpc> It(PC->GetWorld()); It; ++It)
	{
		const ATCNpc* N = *It;
		if (N->bDead) continue;
		if (N->bFallen)
		{
			// somebody waits for help: seen through every wall
			FVector2D S0;
			const FVector At = N->GetActorLocation() + FVector(0, 0, 62);
			const double Far = FVector::Dist(At, Cam);
			if (N->CarriedBy || Far > 14000.0 || !Project(At, S0)) continue;
			const FLinearColor Rd = N->bBound ? Warn : FMath::Lerp(Bad, FLinearColor(1.f, .55f, .5f), .5f + .5f * FMath::Sin(float(Now) * 6.f));
			P.Round(S0.X - 13, S0.Y - 13, 26, 26, FLinearColor(1, 1, 1, .92f), 6);
			P.Round(S0.X - 9, S0.Y - 3, 18, 6, Rd, 1.5f);
			P.Round(S0.X - 3, S0.Y - 9, 6, 18, Rd, 1.5f);
			P.Text(Far > 900.0 ? FString::Printf(TEXT("%s   %.0f m"), *N->PersonName, Far / 100) : N->PersonName, S0.X, S0.Y + 17, 11, White, .5f, true);
			if (!N->bBound) P.Meter(S0.X - 30, S0.Y + 35, 60, 4, N->BleedPct / 100.f, Bad);
			if (!N->Bubble.IsEmpty() && Far < 1700.0)
			{
				const FVector2D Mb = P.Measure(N->Bubble, 12);
				P.Round(S0.X - Mb.X / 2 - 12, S0.Y - 50, Mb.X + 24, 28, FLinearColor(.012f, .017f, .021f, .82f), 9);
				P.Text(N->Bubble, S0.X, S0.Y - 45, 12, White, .5f, false, false);
			}
			continue;
		}
		if (N->bAsks && PC->TalkNpc != N)
		{
			FVector2D S0;
			const FVector At = N->GetActorLocation() + FVector(0, 0, 226);
			if (FVector::DistSquared(At, Cam) < FMath::Square(4500.0) && Project(At, S0))
			{
				const double Up = 3.0 * FMath::Sin(Now * 4.0);
				P.Round(S0.X - 11, S0.Y - 26 + Up, 22, 26, FLinearColor(.98f, .72f, .16f, .95f), 6);
				P.Text(TEXT("!"), S0.X, S0.Y - 25 + Up, 15, FLinearColor(.03f, .02f, .0f), .5f, true, false);
			}
		}
		const FVector H = N->GetActorLocation() + FVector(0, 0, 198);
		const double D = FVector::DistSquared(H, Cam);
		if (D > FMath::Square(2600.0)) continue;
		const bool bTalk = !N->Bubble.IsEmpty() && D < FMath::Square(1700.0) && PC->TalkNpc != N;
		const bool bName = C->Focus.Actor == N || D < FMath::Square(420.0) || (N->SquadId && D < FMath::Square(1800.0));
		if (!bTalk && !bName) continue;
		if (FMath::Abs(H.Z - 60 - Cam.Z) > 260) continue;
		FHitResult Hr;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(HudSee), false, C);
		if (PC->GetWorld()->LineTraceSingleByChannel(Hr, Cam, H - FVector(0, 0, 25), ECC_Visibility, Q)) continue;
		FVector2D S;
		if (!Project(H, S)) continue;
		const float Fd = FMath::Clamp(1.3f - float(FMath::Sqrt(D)) / 1900.f, .25f, 1.f);
		if (bName)
		{
			FLinearColor Rc = TC::RoleColor(N->Look.Role);
			Rc.A = Fd;
			P.Text(N->PersonName, S.X, S.Y - 14, 11, FLinearColor(1, 1, 1, Fd), .5f, true);
			P.Text(TC::RoleName(N->Look.Role), S.X, S.Y + 1, 9, Rc, .5f);
			if (N->HealthPct < 95) P.Meter(S.X - 24, S.Y + 15, 48, 3, N->HealthPct / 100.f, Level(N->HealthPct / 100.f));
		}
		if (bTalk)
		{
			const FVector2D M = P.Measure(N->Bubble, 12);
			const double Yb = S.Y - (bName ? 50 : 30);
			P.Round(S.X - M.X / 2 - 12, Yb - 5, M.X + 24, 28, FLinearColor(.012f, .017f, .021f, .82f * Fd), 9);
			P.Text(N->Bubble, S.X, Yb, 12, FLinearColor(.96f, .98f, .98f, Fd), .5f, false, false);
		}
	}
	// colleagues
	for (TActorIterator<ATCCharacter> It(PC->GetWorld()); It; ++It)
	{
		if (*It == C || !It->GetPlayerState()) continue;
		FVector2D S;
		if (Project(It->GetActorLocation() + FVector(0, 0, 118), S)) P.Text(It->GetPlayerState()->GetPlayerName() + (It->bDown ? TEXT("  (DOWN)") : TEXT("")), S.X, S.Y - 12, 12, It->bDown ? Bad : Accent, .5f, true);
	}
	// what burns, leaks or throws sparks
	TArray<ATCTroubleSpot*> Tr;
	UTCDuty::Troubles(PC, Tr);
	for (const ATCTroubleSpot* X : Tr)
	{
		FVector2D S;
		const double D = FVector::Dist(X->Heart(), Cam);
		if (!Project(X->Heart() + FVector(0, 0, 70), S)) continue;
		P.Text(FString::Printf(TEXT("%s   %.0f m"), TCDuty::TroubleName(X->Kind), D / 100), S.X, S.Y - 14, 11, Bad, .5f, true);
		P.Meter(S.X - 32, S.Y + 5, 64, 4, X->Left / 100.f, Warn);
	}
	// missions in the world
	for (const FTCMission& M : GS->Missions)
	{
		if (M.State != 1 || !M.bPlayerLed) continue;
		FVector2D S;
		const double D = FVector::Dist(M.Loc, Cam);
		if (Project(FVector(M.Loc) + FVector(0, 0, 500 + D * .02), S))
		{
			const FLinearColor Col = TC::AlertColor(ETCAlert::Mission);
			P.Lines({S + FVector2D(0, -9), S + FVector2D(8, 0), S + FVector2D(0, 9), S + FVector2D(-8, 0), S + FVector2D(0, -9)}, Col, 2.f);
			P.Text(FString::Printf(TEXT("%s   %d/%d   %.0f m"), *M.Title, M.Count, M.Goal, D / 100), S.X, S.Y + 12, 11, Col, .5f, true);
		}
	}
	// squad anchor
	for (const FTCSquad& Q : GS->Squads)
	{
		if (Q.Mission || Q.Order == ETCSquadOrder::Follow) continue;
		FVector2D S;
		const double D = FVector::Dist(Q.Anchor, Cam);
		if (D < 60000 && D > 700 && Project(FVector(Q.Anchor) + FVector(0, 0, 250), S)) P.Text(FString::Printf(TEXT("%s  %d  %s"), *Q.Name, Q.Count, TC::OrderName(Q.Order)), S.X, S.Y, 10, FLinearColor(.5f, .95f, .55f, .8f), .5f, true);
	}
}

void STCHud::Vehicle(FPen& P, const ATCCharacter* C) const
{
	const ATCVehicle* V = C->Vehicle;
	if (!V || !V->Def) return;
	const double R = P.Z.X - 34, Y = P.Z.Y - 124;
	P.Text(V->Def->Name, R, Y, 14, White, 1.f, true);
	if (V->Cargo.Bulk() >= 1.f) P.Text(FString::Printf(TEXT("on board: %s"), *TC::Goods(V->Cargo)), R, Y - 22, 11, FLinearColor(.95f, .8f, .45f), 1.f, true);
	P.Text(FString::Printf(TEXT("%.0f km/h"), V->Speed() * .036f), R, Y + 22, 26, White, 1.f, true);
	if (V->IsAir()) P.Text(FString::Printf(TEXT("%.0f m above ground"), FMath::Max(0.f, V->Altitude() / 100)), R - 170, Y + 34, 12, Accent, 1.f);
	P.Meter(R - 210, Y + 62, 210, 6, V->HpPct, Level(V->HpPct));
	P.Text(FString::Printf(TEXT("seat %d of %d   aboard %d"), C->Seat + 1, V->Seats.Num(), V->NumRiders()), R, Y + 72, 10, Dim, 1.f);
	const TArray<int32> G = V->GunsOf(C->Seat);
	for (int32 i = 0; i < G.Num(); ++i)
	{
		const FTCVehicleGun& D = V->Def->Guns[G[i]];
		const float W = FMath::Clamp(1.f - V->GunWait(G[i]) / (60.f / D.Rpm), 0.f, 1.f);
		P.Text(FString::Printf(TEXT("%s  %s"), i ? TEXT("RMB") : TEXT("LMB"), *D.Id.ToString()), P.Z.X * .5 + 60 + i * 130, P.Z.Y * .5 + 40, 10, White);
		P.Meter(P.Z.X * .5 + 60 + i * 130, P.Z.Y * .5 + 56, 90, 3, W, Accent);
	}
	const UTCSettings& K = UTCSettings::Get();
	P.Text(FString::Printf(TEXT("[%s] leave   [%s] seat   [%s] everyone out%s"), *K.KeyName(TEXT("Use")), *K.KeyName(TEXT("Seat")), *K.KeyName(TEXT("Deploy")), V->IsAir() ? *FString::Printf(TEXT("   [%s/%s] up / down"), *K.KeyName(TEXT("Jump")), *K.KeyName(TEXT("Crouch"))) : TEXT("")), P.Z.X * .5, P.Z.Y - 46, 11, Dim, .5f);
}

void STCHud::Roper(FPen& P, const ATCCharacter* C) const
{
	const UTCSettings& K = UTCSettings::Get();
	const FTCRopeLook& L = C->RopeLook;
	const double X = P.Z.X * .5 + 46, Y = P.Z.Y * .5 + 18, By = P.Z.Y - 46;
	const TCHAR* Kind = ATCRope::Styles()[C->RopeStyle % ATCRope::Styles().Num()].Name;
	if (const ATCRope* R = ATCRope::PendingOf(C))
	{
		const double D = L.bHit ? FVector::Dist(R->Spot(0), L.P) / 100 : R->Span() / 100;
		const bool bSame = L.bHit && L.End.Same(R->A);
		P.Text(!L.bHit ? FString(TEXT("Out of reach")) : bSame ? L.Name + TEXT(" (first end)") : L.Name, X, Y, 14, L.bHit && !bSame ? White : Warn, 0, true);
		P.Text(FString::Printf(TEXT("%s, %.1f m%s"), Kind, D, C->RopeSlack > 0 ? *FString::Printf(TEXT(" + %.1f m slack"), C->RopeSlack / 100) : TEXT("")), X, Y + 21, 11, Dim);
		P.Text(FString::Printf(TEXT("[%s] tie the second end   [%s] tie it to yourself   [wheel] slack   [%s] let go"), *K.KeyName(TEXT("Fire")), *K.KeyName(TEXT("Aim")), *K.KeyName(TEXT("Reload"))), P.Z.X * .5, By, 11, White, .5f);
		return;
	}
	const ATCRope* R = C->Reeling.IsValid() ? C->Reeling.Get() : L.Rope.Get();
	if (R)
	{
		P.Text(ATCRope::Styles()[R->Style % ATCRope::Styles().Num()].Name, X, Y, 14, White, 0, true);
		P.Text(FString::Printf(TEXT("%.1f m%s"), R->Length / 100, R->Tight() ? TEXT(", tight") : TEXT("")), X, Y + 21, 11, Dim);
		P.Text(FString::Printf(TEXT("[%s] hold to wind in   [wheel] longer / shorter   [%s] cut"), *K.KeyName(TEXT("Aim")), *K.KeyName(TEXT("Reload"))), P.Z.X * .5, By, 11, White, .5f);
		return;
	}
	if (L.bHit) P.Text(L.Name, X, Y, 12, Dim, 0, true);
	const bool bTied = L.bHit && L.End.Kind != ETCRopeEnd::World && ATCRope::CountOn(C, L.End.Actor, L.End.Troll) > 0;
	FString S = FString::Printf(TEXT("[%s] shoot the first end   [%s] %s"), *K.KeyName(TEXT("Fire")), *K.KeyName(TEXT("Melee")), Kind);
	if (bTied) S += FString::Printf(TEXT("   [%s] untie"), *K.KeyName(TEXT("Reload")));
	else if (C->MyRope()) S += FString::Printf(TEXT("   [%s] hold to climb   [%s] untie yourself"), *K.KeyName(TEXT("Aim")), *K.KeyName(TEXT("Reload")));
	if (Cast<ATCBuildable>(L.End.Actor)) S += FString::Printf(TEXT("   [%s] physics"), *K.KeyName(TEXT("Physics")));
	P.Text(S, P.Z.X * .5, By, 11, Dim, .5f);
}

void STCHud::Builder(FPen& P, const ATCCharacter* C) const
{
	const FTCWeaponDef* W = C->Weapon();
	if (W && W->Kind == ETCWeaponKind::Rope && !C->Vehicle && !C->Sit.b) { Roper(P, C); return; }
	if (!W || W->Kind != ETCWeaponKind::Manipulator || C->Vehicle || C->Sit.b) return;
	const UTCSettings& K = UTCSettings::Get();
	const FTCBuildState& B = C->Build;
	const FTCObjectDef* D = TCCat::Object(B.Id);
	const double X = P.Z.X * .5 + 46, Y = P.Z.Y * .5 + 18;
	if (D)
	{
		P.Text(D->Name, X, Y, 14, B.bValid ? White : Bad, 0, true);
		P.Text(FString::Printf(TEXT("%.0f materials%s   %s   %s"), D->Materials, D->Money > 0 ? *FString::Printf(TEXT(", %.0f money"), D->Money) : TEXT(""), B.bGrid ? TEXT("grid") : TEXT("free"), B.bPhysics ? TEXT("loose") : TEXT("frozen")), X, Y + 21, 11, Dim);
		if (!B.Problem.IsEmpty()) P.Text(B.Problem, X, Y + 38, 11, Warn);
		P.Text(FString::Printf(TEXT("[LMB] place  [RMB] cancel  [wheel/%s] turn  [%s] tilt  [%s] grid  [%s] finish  [%s] physics"), *K.KeyName(TEXT("Reload")), *K.KeyName(TEXT("Tilt")), *K.KeyName(TEXT("Grid")), *K.KeyName(TEXT("Melee")), *K.KeyName(TEXT("Physics"))), P.Z.X * .5, P.Z.Y - 46, 11, Dim, .5f);
	}
	else if (B.Held.IsValid()) P.Text(FString::Printf(TEXT("Moving %s   release to place   [wheel] %s"), B.Held->Def ? B.Held->Def->Name : TEXT("part"), B.bGrid ? TEXT("turn") : TEXT("distance")), P.Z.X * .5, P.Z.Y - 46, 11, White, .5f);
	else if (const ATCBuildable* L = B.Look.Get())
	{
		P.Text(L->Def ? L->Def->Name : TEXT("Part"), X, Y, 14, White, 0, true);
		P.Text(FString::Printf(TEXT("%d%%%s%s"), L->HpPct, L->bOn ? TEXT("") : TEXT("   off"), L->bPowered ? TEXT("") : TEXT("   no power")), X, Y + 21, 11, Dim);
		P.Text(FString::Printf(TEXT("[LMB] move  [%s] copy  [%s] take apart  [%s] finish  [%s] physics"), *K.KeyName(TEXT("Copy")), *K.KeyName(TEXT("Delete")), *K.KeyName(TEXT("Melee")), *K.KeyName(TEXT("Physics"))), P.Z.X * .5, P.Z.Y - 46, 11, Dim, .5f);
	}
	else if (B.Piece)
	{
		P.Text(B.PieceName, X, Y, 14, White, 0, true);
		P.Text(TEXT("office furniture"), X, Y + 21, 11, Dim);
		P.Text(FString::Printf(TEXT("[LMB] move  [%s] copy  [%s] take away  [%s] physics"), *K.KeyName(TEXT("Copy")), *K.KeyName(TEXT("Delete")), *K.KeyName(TEXT("Physics"))), P.Z.X * .5, P.Z.Y - 46, 11, Dim, .5f);
	}
}

void STCHud::Scope(FPen& P) const
{
	const FVector2D O = P.Z * .5;
	const double R = P.Z.Y * .43;
	const int32 N = 90;
	// everything outside the tube
	P.Rect(0, 0, O.X - R, P.Z.Y, FLinearColor::Black);
	P.Rect(O.X + R, 0, P.Z.X - O.X - R, P.Z.Y, FLinearColor::Black);
	for (int32 i = 0; i < N; ++i)
	{
		const double X = -R + 2 * R * i / N, W = 2 * R / N + .7, H = FMath::Sqrt(FMath::Max(0.0, R * R - FMath::Square(X + W * .5)));
		P.Rect(O.X + X, 0, W, O.Y - H, FLinearColor::Black);
		P.Rect(O.X + X, O.Y + H, W, P.Z.Y - O.Y - H, FLinearColor::Black);
	}
	P.L += 1;
	P.Arc(O, R, 0, 6.2832, FLinearColor(0, 0, 0, 1), 9);
	P.Rect(O.X - R, O.Y - .7, R - 9, 1.4, FLinearColor(0, 0, 0, .9f)); P.Rect(O.X + 9, O.Y - .7, R - 9, 1.4, FLinearColor(0, 0, 0, .9f));
	P.Rect(O.X - .7, O.Y + 9, 1.4, R - 9, FLinearColor(0, 0, 0, .9f)); P.Rect(O.X - .7, O.Y - R, 1.4, R - 9, FLinearColor(0, 0, 0, .9f));
	for (int32 i = 1; i < 6; ++i) { P.Rect(O.X - 6, O.Y + i * 34, 12, 1.4, FLinearColor(0, 0, 0, .9f)); P.Rect(O.X + i * 34, O.Y - 5, 1.4, 10, FLinearColor(0, 0, 0, .9f)); P.Rect(O.X - i * 34, O.Y - 5, 1.4, 10, FLinearColor(0, 0, 0, .9f)); }
	P.Rect(O.X - 1.2, O.Y - 1.2, 2.4, 2.4, Bad);
	const ATCCharacter* C = Owner->Me();
	P.Text(FString::Printf(TEXT("%.0f m"), FVector::Dist(C->LookPoint(200000.f), C->GetActorLocation()) / 100), O.X + 60, O.Y + R * .62, 12, FLinearColor(.9f, .2f, .15f), 0, true, false);
}

void STCHud::Games(FPen& P, const ATCCharacter* C) const
{
	const UTCSettings& K = UTCSettings::Get();
	const double Mx = P.Z.X * .5;
	if (const ATCPool* T = IsValid(C->Pool) ? C->Pool.Get() : nullptr)
	{
		// ---- who plays, and how it stands
		const double W = 250, X0 = Mx - T->Players.Num() * W * .5;
		for (int32 i = 0; i < T->Players.Num(); ++i)
		{
			const FTCPoolPlayer& Q = T->Players[i];
			const bool b = i == T->Turn;
			P.Round(X0 + i * W + 4, 24, W - 8, 58, b ? FLinearColor(.02f, .22f, .20f, .92f) : FLinearColor(.012f, .017f, .021f, .80f), 7);
			P.Text(Q.Name.Left(16), X0 + i * W + 18, 33, 14, b ? White : Dim, 0, true);
			P.Text(Q.Best > 0 ? FString::Printf(TEXT("best run %d"), Q.Best) : FString(TEXT("no ball yet")), X0 + i * W + 18, 55, 10, Dim);
			P.Text(FString::Printf(TEXT("%d"), Q.Points), X0 + (i + 1) * W - 20, 31, 27, b ? Accent : White, 1.f, true);
		}
		if (!T->Say.IsEmpty())
		{
			const double Wd = P.Measure(T->Say, 15, true).X;
			P.Round(Mx - Wd * .5 - 16, 94, Wd + 32, 32, FLinearColor(0, 0, 0, .55f), 6);
			P.Text(T->Say, Mx, 100, 15, White, .5f, true);
		}
		const bool bMine = T->MyTurn(C);
		if (bMine)
		{
			// how hard
			const double Bw = 420, Y = P.Z.Y - 92;
			P.Round(Mx - Bw * .5 - 6, Y - 6, Bw + 12, 26, FLinearColor(0, 0, 0, .60f), 6);
			P.Rect(Mx - Bw * .5, Y, Bw, 14, FLinearColor(1, 1, 1, .08f));
			if (T->MyPower > 0) P.Rect(Mx - Bw * .5, Y, Bw * T->MyPower, 14, FMath::Lerp(Accent, Bad, FMath::Square(T->MyPower)));
			// where the tip meets the ball
			const FVector2D O(Mx + Bw * .5 + 56, Y + 7);
			P.Round(O.X - 27, O.Y - 27, 54, 54, FLinearColor(.86f, .86f, .82f, .96f), 27);
			P.Round(O.X + T->MySpin.X * 26 - 5, O.Y - T->MySpin.Y * 26 - 5, 10, 10, FLinearColor(.75f, .03f, .02f, 1.f), 5);
		}
		const FString H = bMine ? FString::Printf(TEXT("Mouse: aim   [%s] fine   hold [%s] and let go: strike   wheel, %s, %s: spin   [%s] leave"), *K.KeyName(TEXT("Aim")), *K.KeyName(TEXT("Fire")), *K.KeyName(TEXT("Left")), *K.KeyName(TEXT("Right")), *K.KeyName(TEXT("Use")))
			: FString::Printf(TEXT("%s   [%s] leave"), T->Rolling() ? TEXT("...") : T->Current() ? *FString::Printf(TEXT("%s plays"), *T->Current()->Name) : TEXT(""), *K.KeyName(TEXT("Use")));
		P.Text(H, Mx, P.Z.Y - 50, 12, White, .5f);
		return;
	}
	const ATCRange* R = nullptr;
	for (TActorIterator<ATCRange> It(C->GetWorld()); It; ++It) if (It->Stage && It->Holds(C)) R = *It;
	if (!R) return;
	const FString T1 = R->Stage == 1 ? FString::Printf(TEXT("%d"), R->Left) : R->Stage == 3 ? FString(TEXT("TIME")) : FString::Printf(TEXT("0:%02d"), R->Left);
	P.Round(Mx - 80, 78, 160, 50, FLinearColor(0, 0, 0, .62f), 7);
	P.Text(T1, Mx, 82, 28, R->Stage == 2 && R->Left <= 10 ? Bad : White, .5f, true);
	double Y = 138;
	for (const FTCShooter& S : R->Shooters)
	{
		P.Text(FString::Printf(TEXT("%s   %d"), *S.Name, S.Points), Mx, Y, 17, S.Who == C ? Accent : White, .5f, true);
		Y += 26;
	}
	const float A = float(Now) - R->LastTime;
	if (R->LastPoints && A < .9f)
	{
		P.Alpha = FMath::Clamp((.9f - A) * 2.5f, 0.f, 1.f);
		P.Text(FString::Printf(TEXT("%+d"), R->LastPoints), Mx + 34, P.Z.Y * .5 - 40 - A * 46, 22, R->LastPoints < 0 ? Bad : Good, 0, true);
		P.Alpha = 1.f;
	}
}

void STCHud::Hints(FPen& P, const ATCCharacter* C) const
{
	const bool bDark = Dark > 1.5f && Dark < 40.f;
	if (!UTCSettings::Get().bHints || (bHintDone && !bDark) || C->bDown) return;
	const UTCSettings& K = UTCSettings::Get();
	FString S;
	if (bDark) S = FString::Printf(TEXT("It is dark. Press %s for the flashlight."), *K.KeyName(TEXT("Lamp")));
	else switch (Hint)
	{
	case 0: S = FString::Printf(TEXT("Move with %s %s %s %s. Hold %s to run."), *K.KeyName(TEXT("Forward")), *K.KeyName(TEXT("Left")), *K.KeyName(TEXT("Back")), *K.KeyName(TEXT("Right")), *K.KeyName(TEXT("Sprint"))); break;
	case 1: S = TEXT("Go inside. This office is yours to run."); break;
	case 2: S = FString::Printf(TEXT("Talk to someone with %s. Type anything: 'follow me', 'build a lab', 'how are you?'"), *K.KeyName(TEXT("Use"))); break;
	case 3: S = FString::Printf(TEXT("Open your tablet with %s: people, research, rooms, map, squads, radio."), *K.KeyName(TEXT("Tablet"))); break;
	case 4: S = TEXT("Take the stairs or the elevator up to the roof."); break;
	case 5: S = FString::Printf(TEXT("Press %s for the spawn menu and pick something to build."), *K.KeyName(TEXT("Spawn"))); break;
	case 6: S = TEXT("Build a Radio Tower (Science & Comms) to contact other offices."); break;
	case 7: S = TEXT("Open Radio on your tablet and call somebody."); break;
	case 8: S = FString::Printf(TEXT("Gather soldiers with %s. %s follow or hold, %s send them, %s formation."), *K.KeyName(TEXT("Muster")), *K.KeyName(TEXT("SquadFollow")), *K.KeyName(TEXT("SquadGo")), *K.KeyName(TEXT("SquadForm"))); break;
	case 9: S = TEXT("A Humvee, a pickup and a quad are parked in front of the entrance."); break;
	case 10: S = FString::Printf(TEXT("Press %s to see yourself from behind or from the front, also in vehicles."), *K.KeyName(TEXT("View"))); break;
	case 11: S = FString::Printf(TEXT("This is a sandbox world: tap %s twice to fly."), *K.KeyName(TEXT("Jump"))); break;
	case 12: S = TEXT("The rope gun ties two things together: shoot one, then the other. It works on people, too."); break;
	default: return;
	}
	const float A = bDark ? 1.f : FMath::Clamp(float(Now - HintTime) * 1.5f, 0.f, 1.f);
	P.Alpha = A;
	const double W = P.Measure(S, 13).X;
	P.Round(P.Z.X * .5 - W / 2 - 18, P.Z.Y - 106, W + 36, 32, FLinearColor(.012f, .03f, .032f, .82f), 7);
	P.Rect(P.Z.X * .5 - W / 2 - 18, P.Z.Y - 100, 3, 20, Accent);
	P.Text(S, P.Z.X * .5, P.Z.Y - 100, 13, White, .5f, false, false);
	P.Alpha = 1.f;
}
