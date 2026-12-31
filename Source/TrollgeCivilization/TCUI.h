#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SLeafWidget.h"
#include "TCOffice.h"

class ATCPlayerController;
class SBox;
class STCHud;
template <typename T> class SListView;

/** Tactical map: terrain picture, offices, herds, squads, missions. Drag to pan, wheel to zoom, click to select, right click to send the squad. */
class STCMap : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(STCMap) {}
	SLATE_END_ARGS()
	void Construct(const FArguments& A, ATCPlayerController* PC, TFunction<void(int32)> OnOffice);
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(700, 700); }
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 L, const FWidgetStyle& S, bool bEn) const override;
	virtual FReply OnMouseButtonDown(const FGeometry& G, const FPointerEvent& E) override;
	virtual FReply OnMouseButtonUp(const FGeometry& G, const FPointerEvent& E) override;
	virtual FReply OnMouseMove(const FGeometry& G, const FPointerEvent& E) override;
	virtual FReply OnMouseWheel(const FGeometry& G, const FPointerEvent& E) override;
	int32 Selected = INDEX_NONE;

private:
	FVector2D ToScreen(const FGeometry& G, const FVector& W) const;
	FVector ToWorld(const FGeometry& G, const FVector2D& S) const;
	TWeakObjectPtr<ATCPlayerController> Owner;
	TFunction<void(int32)> Pick;
	FVector2D Center = FVector2D(.5, .5);
	double Zoom = 1.6;
	bool bDrag = false;
	double Moved = 0;
	FVector2D Mouse = FVector2D(-1, -1);
	/** Roads of the transports under way, by haul. */
	mutable TMap<int32, TArray<FVector>> Roads;
};

/** Floor plan editor: drag a rectangle to order a room. */
class STCPlanView : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(STCPlanView) {}
	SLATE_END_ARGS()
	void Construct(const FArguments& A, ATCPlayerController* PC);
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(700, 560); }
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 L, const FWidgetStyle& S, bool bEn) const override;
	virtual FReply OnMouseButtonDown(const FGeometry& G, const FPointerEvent& E) override;
	virtual FReply OnMouseButtonUp(const FGeometry& G, const FPointerEvent& E) override;
	virtual FReply OnMouseMove(const FGeometry& G, const FPointerEvent& E) override;
	virtual void OnMouseLeave(const FPointerEvent& E) override { Hover = FIntPoint(999, 999); }
	int32 Floor = 0;
	ETCRoom Type = ETCRoom::Dormitory;
	static FLinearColor RoomColor(ETCRoom T);

private:
	FIntPoint CellAt(const FGeometry& G, const FVector2D& S) const;
	FTCRoom Draft() const;
	double Scale(const FGeometry& G) const;
	FIntPoint Half() const { return Floor >= 0 ? FIntPoint(15, 12) : FIntPoint(21, 17); }
	TWeakObjectPtr<ATCPlayerController> Owner;
	FIntPoint Hover = FIntPoint(999, 999), Start = FIntPoint(999, 999);
	bool bDrag = false;
};

/** Root of the in-game interface: HUD plus whatever panel is open. */
class STCRoot : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(STCRoot) : _PC(nullptr) {}
		SLATE_ARGUMENT(ATCPlayerController*, PC)
	SLATE_END_ARGS()
	void Construct(const FArguments& A);
	/** The open panel or tab changed. */
	void Rebuild();
	/** Data for the open panel arrived. */
	void Refresh();
	bool IsTyping() const;
	TSharedPtr<SWidget> FocusTarget();
	virtual bool SupportsKeyboardFocus() const override { return true; }

	/** Tests: the pause menu shows achievements and clothes at once. */
	bool bAwards = false;

private:
	TSharedRef<SWidget> Tablet();
	TSharedRef<SWidget> TabOverview();
	TSharedRef<SWidget> TabPeople();
	TSharedRef<SWidget> TabResearch();
	TSharedRef<SWidget> TabOffice();
	TSharedRef<SWidget> TabMap();
	TSharedRef<SWidget> TabSquads();
	TSharedRef<SWidget> TabMissions();
	TSharedRef<SWidget> TabRadio();
	TSharedRef<SWidget> TabTransports();
	TSharedRef<SWidget> TabVehicles();
	TSharedRef<SWidget> TabLog();
	TSharedRef<SWidget> Spawn();
	TSharedRef<SWidget> Dialogue();
	TSharedRef<SWidget> Loadout();
	TSharedRef<SWidget> Lift();
	TSharedRef<SWidget> Pause();
	TSharedRef<SWidget> Chat();
	TSharedRef<SWidget> Help();
	TSharedRef<SWidget> Briefing();
	TSharedRef<SWidget> ShiftScreen();
	TSharedRef<SWidget> ReportPage();
	TSharedRef<SWidget> ArcadeScreen();
	void SyncPeople();
	TWeakObjectPtr<ATCPlayerController> Owner;
	TSharedPtr<SBox> Holder;
	TSharedPtr<SWidget> Focus;
	TFunction<void()> OnRefresh;
	TArray<TSharedPtr<FTCPerson>> People;
	TSharedPtr<SListView<TSharedPtr<FTCPerson>>> PeopleList;
	int32 RoleFilter = -1;
	// kept between openings
	FString Category = TEXT("Parts");
	int32 RadioOffice = INDEX_NONE;
	ETCRes RadioRes = ETCRes::Food;
	float RadioAmount = 100.f;
	int32 MapOffice = INDEX_NONE;
	bool bSettings = false;
	/** The report on the screen, to notice a new one. */
	uint32 ReportSign = 0;
	TArray<FName> Wanted;
	/** Somebody clicked a tenth weapon. */
	bool bBagFull = false;
	int32 PlanFloor = 0;
	ETCRoom PlanType = ETCRoom::Dormitory;
	FString FindText;
	/** What the transports page shows right now, to notice when it has to be drawn anew. */
	uint32 RoadSign = 0;
	uint32 RoadState() const;
};

/** Settings page shared by the main menu and the pause menu. */
TSharedRef<SWidget> TCSettingsPage(TFunction<void()> Back, UWorld* World);
