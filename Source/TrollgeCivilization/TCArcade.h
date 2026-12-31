#pragma once

#include "CoreMinimal.h"
#include "Widgets/SLeafWidget.h"

class ATCPlayerController;

/** TROLL ATTACK, the machine in the recreation room: they come down in rows, and all you have is a desk. */
class STCArcade : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(STCArcade) {}
	SLATE_END_ARGS()
	void Construct(const FArguments& A, ATCPlayerController* PC);
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(1060, 800); }
	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 L, const FWidgetStyle& S, bool bEn) const override;
	virtual void Tick(const FGeometry& G, const double T, const float Dt) override;
	virtual FReply OnKeyDown(const FGeometry& G, const FKeyEvent& E) override;
	virtual FReply OnKeyUp(const FGeometry& G, const FKeyEvent& E) override;
	virtual FReply OnMouseButtonDown(const FGeometry& G, const FPointerEvent& E) override;
	virtual FReply OnMouseButtonUp(const FGeometry& G, const FPointerEvent& E) override;
	virtual void OnFocusLost(const FFocusEvent& E) override { bLeft = bRight = bFire = false; }
	/** Tests: the machine plays by itself; lines about how it went. */
	static bool bSelf;
	static FString State();
	static void Stop();

private:
	enum class EStep : uint8 { Title, Play, Dead, Over };
	struct FFoe { FVector2f P; uint8 Kind = 0; bool b = false; };
	struct FShot { FVector2f P; float V = 0.f; };
	struct FBit { FVector2f P, V; float T = 0.f; FLinearColor C; };
	struct FPop { FVector2f P; float T = 0.f; FString S; };
	void Start();
	void Wave();
	void Step(float Dt);
	void Lose();
	void Burst(const FVector2f& P, const FLinearColor& C, int32 N);
	/** Something hit a desk there: a piece breaks off. */
	bool Chip(const FVector2f& P, int32 Size);
	void Noise(const TCHAR* Name, float Vol = .5f, float Pitch = 1.f) const;
	TWeakObjectPtr<ATCPlayerController> Owner;
	EStep Now = EStep::Title;
	double Clock = 0.0;
	float Rest = 0.f, Since = 0.f;
	bool bLeft = false, bRight = false, bFire = false, bSent = false;
	float X = 160.f, Cool = 0.f, Safe = 0.f, March = 0.f, FoeCool = 0.f, BonusWait = 14.f, BonusX = -100.f, BonusV = 0.f, Shake = 0.f;
	int32 Score = 0, Lives = 3, Level1 = 0, Row = 0, Frame = 0, Dir = 1, Beat = 0;
	TArray<FFoe> Foes;
	TArray<FShot> Mine, Theirs;
	TArray<FBit> Bits;
	TArray<FPop> Pops;
	/** Four desks of 14 by 9 cells. */
	bool Desk[4][9][14];
	static TWeakPtr<STCArcade> Open;
};
