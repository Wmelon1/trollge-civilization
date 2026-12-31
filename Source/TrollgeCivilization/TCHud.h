#pragma once

#include "CoreMinimal.h"
#include "Widgets/SLeafWidget.h"
#include "TCGameState.h"

class ATCPlayerController;
class ATCCharacter;

/** Everything drawn over the world while playing. One widget, painted by hand. */
class STCHud : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(STCHud) {}
	SLATE_END_ARGS()
	void Construct(const FArguments& A, ATCPlayerController* PC);
	virtual ~STCHud();
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(1920, 1080); }
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 L, const FWidgetStyle& S, bool bEn) const override;
	virtual void Tick(const FGeometry& G, const double T, const float Dt) override;

private:
	struct FPen;
	void Vitals(FPen& P, const ATCCharacter* C) const;
	void Weapon(FPen& P, const ATCCharacter* C) const;
	void Cross(FPen& P, const ATCCharacter* C) const;
	void Compass(FPen& P, const ATCCharacter* C) const;
	void Status(FPen& P) const;
	void Alerts(FPen& P) const;
	void World(FPen& P, const ATCCharacter* C) const;
	void Vehicle(FPen& P, const ATCCharacter* C) const;
	void Roper(FPen& P, const ATCCharacter* C) const;
	void Builder(FPen& P, const ATCCharacter* C) const;
	void Scope(FPen& P) const;
	void Hints(FPen& P, const ATCCharacter* C) const;
	/** Pool and the shooting range. */
	void Games(FPen& P, const ATCCharacter* C) const;
	void OnAlert(const FTCAlertMsg& M);
	TWeakObjectPtr<ATCPlayerController> Owner;
	struct FFeed { FTCAlertMsg M; double T = 0; };
	mutable TArray<FFeed> Feed;
	FDelegateHandle Hook;
	TWeakObjectPtr<ATCGameState> Hooked;
	double Now = 0;
	float Swap = 0.f;
	int32 LastHeld = -1;
	int32 Hint = 0;
	double HintTime = 0;
	bool bHintDone = false;
	/** Seconds spent in the dark without a light. */
	float Dark = 0.f, DarkWait = 0.f;
};
