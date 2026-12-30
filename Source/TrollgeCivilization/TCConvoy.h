#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "TCGameState.h"
#include "TCConvoy.generated.h"

class ATCNpc;
class ATCOffice;
class ATCVehicle;
struct FTCVehicleDef;

/**
 * Supplies between offices travel on the road: soldiers walk to free vehicles, load up, drive there, unload and drive back.
 * Whoever sends something brings it; what does not fit is fetched by the other side. Goods and money are set aside when the
 * order is made and change hands on arrival. Trollge on the way can stop all of it.
 * The other offices trade among themselves too, but only when one of them runs short of something.
 */
UCLASS()
class UTCConvoys : public UTickableWorldSubsystem
{
	GENERATED_BODY()
public:
	static UTCConvoys* Get(const UObject* Ctx);
	virtual bool DoesSupportWorldType(const EWorldType::Type T) const override { return T == EWorldType::Game || T == EWorldType::PIE; }
	virtual void Tick(float Dt) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UTCConvoys, STATGROUP_Tickables); }

	// ---- for the tablet, on every computer
	/** Vehicles of an office that stand at home and may carry supplies. */
	static TArray<ATCVehicle*> Ready(const UObject* Ctx, int32 Office);
	/** Supplies they can carry together. */
	static float Room(const UObject* Ctx, int32 Office);
	/** "Supply Truck, 2 x Pickup Truck" */
	static FString Names(const TArray<ATCVehicle*>& L);
	/** Game hours on the road between two offices. */
	static float Hours(const UObject* Ctx, int32 From, int32 To);
	static FString HoursText(float H);
	/** What a transport is doing, in a few words. */
	static FString Describe(const UObject* Ctx, const FTCHaul& H);
	/** So many hostile Trollge on a road (a Tangled one counts four times) keep a transport at home. */
	static constexpr int32 TooMany = 3;

	// ---- server
	/** Sends supplies from one office to another. Goods and money are set aside at once. False: Say holds the reason. */
	bool Order(int32 Giver, int32 Getter, const FTCStock& Goods, float Price, ETCDeal Deal, bool bDirector, FString& Say);
	void Cancel(int32 Id);
	/** They leave although the road is dangerous. */
	void GoNow(int32 Id);
	/** Hostile Trollge that were seen on the road between two offices. bAllEyes: also by offices we have no contact with. */
	int32 Danger(int32 From, int32 To, bool bAllEyes, FVector* Where = nullptr);
	/** After loading a world: the crews find back to their seats. */
	void Restore();
	/** The world went on without anybody watching. */
	void Away(float Hours);
	/** Every office got its first vehicles. */
	bool bFleets = false;
	/** How many transports the other offices start on a day like this (tests: set it). */
	float Busy = 1.f;
	int32 NextHaul = 1;
	/** Somebody was attacked here: for some hours the others count what may still be there. bOurs: we heard it on the radio. */
	void Warn(const FVector& P, bool bOurs);
	/** Something goes wrong in an office, and now it is short of something. */
	void Mishap(int32 Office = INDEX_NONE, ETCRes What = ETCRes::Count);

private:
	/** The road between two offices: points every 18 m, and the squares of the map it runs through. */
	struct FWay
	{
		TArray<FVector> P;
		TSet<int32> Near;
		double Length = 0;
	};
	const FWay& Way(int32 From, int32 To);
	TMap<int32, FWay> Ways;
	struct FWarning { FVector P = FVector::ZeroVector; float Until = 0.f; bool bOurs = false; };
	TArray<FWarning> Warnings;

	struct FPart { int32 Base = 0; bool bFetch = false, bAir = false; TArray<ATCVehicle*> Cars; float Take = 0.f; };
	float Split(int32 Base, float Need, bool bDanger, bool bFetch, TArray<FPart>& Out) const;
	/** Who could drive. Offices without visitors always find somebody. */
	TArray<int32> Hands(ATCOffice* O, const FVector& Near, int32 Max) const;
	ATCOffice* Of(int32 Index) const;
	ATCGameState* State() const;

	void TickHaul(FTCHaul& H, float Dt);
	void TickWait(FTCHaul& H, float Dt);
	void TickCar(FTCHaul& H, FTCHaulCar& C, int32 Nth, float Dt);
	void Sum(FTCHaul& H);
	bool Muster(FTCHaul& H);
	/** Puts the crew straight into the seats. */
	void Man(ATCOffice* O, FTCHaulCar& C);
	void SetOff(FTCHaul& H, FTCHaulCar& C);
	void Exchange(FTCHaul& H, FTCHaulCar& C);
	void TurnBack(FTCHaul& H, FTCHaulCar& C);
	void ComeHome(FTCHaul& H, FTCHaulCar& C);
	void Lose(FTCHaul& H, FTCHaulCar& C, bool bWreck);
	/** The deal is off for this vehicle: goods that never left and money that was set aside go back. */
	void Undo(FTCHaul& H, FTCHaulCar& C, bool bGoods);
	/** One vehicle stays at home after all. */
	void Scratch(FTCHaul& H, FTCHaulCar& C);
	void Dismiss(ATCOffice* O, FTCHaulCar& C);
	void Adopt(FTCHaul& H, FTCHaulCar& C);
	void DropLoad(ATCVehicle* V);
	FVector Bay(const ATCOffice* O, const ATCVehicle* V) const;
	bool Free(const FVector& P, const FTCVehicleDef& D, const ATCVehicle* Me) const;
	bool Watched(const FVector& P, double Range) const;
	void Skip(float Seconds);

	// ---- the other offices
	void Barter();
	void Restock(bool bFirst);
	static TArray<FName> Fleet(const ATCOffice* O);
	void SlowTick(float Dt);
	/** Survivors of other offices who are on foot far from home. */
	TArray<TWeakObjectPtr<ATCNpc>> Strays;
	TMap<int32, float> Pleas;

	float Acc = 0.f, Slow = 0.f, BarterWait = .8f, StockWait = 2.f, HoursWas = -1.f;
	int32 DayWas = -1, RiskAt = 0;
};
