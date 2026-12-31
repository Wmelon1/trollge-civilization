#pragma once

#include "CoreMinimal.h"
#include "Widgets/SLeafWidget.h"
#include "TCDuty.h"

class ATCPlayerController;

/** The screen in front of a Director who works: invoices at the desk, samples in the lab, voices on the radio. */
class STCShift : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(STCShift) {}
	SLATE_END_ARGS()
	void Construct(const FArguments& A, ATCPlayerController* PC, ETCShift Kind);
	virtual ~STCShift();
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(1120, 640); }
	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 L, const FWidgetStyle& S, bool bEn) const override;
	virtual void Tick(const FGeometry& G, const double T, const float Dt) override;
	virtual FReply OnMouseButtonDown(const FGeometry& G, const FPointerEvent& E) override;
	virtual FReply OnMouseMove(const FGeometry& G, const FPointerEvent& E) override;
	virtual FReply OnKeyDown(const FGeometry& G, const FKeyEvent& E) override;
	/** Tests: does the piece of work on the screen, right or wrong. */
	static void Solve(bool bRight);

private:
	void Next();
	void Judge(bool bRight, const FString& Why);
	void Pick(int32 What);
	int32 FaceAt(const FVector2D& P) const;
	TWeakObjectPtr<ATCPlayerController> Owner;
	ETCShift Kind = ETCShift::Desk;
	double Now = 0.0;
	int32 Streak = 0, Best = 0;
	/** After an answer: how long it is still shown, and whether it was right. */
	float Stamp = 0.f;
	bool bGood = false;
	int32 Chosen = 0;
	FString Why;
	// ---- the desk
	struct FRow { FString N; int32 C = 0; };
	TArray<FRow> Rows;
	int32 Total = 0, Sum = 0, Number = 0;
	FString From;
	// ---- the lab
	int32 Odd = 0, Twist = 0, Hover = INDEX_NONE;
	float Turn = 0.f;
	// ---- the radio
	float Goal = .5f, Dial = .1f, Lock = 0.f, Seed = 0.f;
	static TWeakPtr<STCShift> Open;
};
