#include "TCConvoy.h"
#include "TrollgeCivilization.h"
#include "TCCatalog.h"
#include "TCCharacter.h"
#include "TCCommand.h"
#include "TCNpc.h"
#include "TCOffice.h"
#include "TCProfile.h"
#include "TCRope.h"
#include "TCTerrain.h"
#include "TCTrollge.h"
#include "TCVehicle.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"

UTCConvoys* UTCConvoys::Get(const UObject* Ctx)
{
	const UWorld* W = Ctx ? Ctx->GetWorld() : nullptr;
	return W ? W->GetSubsystem<UTCConvoys>() : nullptr;
}

ATCGameState* UTCConvoys::State() const { return GetWorld() ? GetWorld()->GetGameState<ATCGameState>() : nullptr; }
ATCOffice* UTCConvoys::Of(int32 I) const { const ATCGameState* GS = State(); return GS && GS->Offices.IsValidIndex(I) ? GS->Offices[I].Get() : nullptr; }

// ================================================================== for the tablet
TArray<ATCVehicle*> UTCConvoys::Ready(const UObject* Ctx, int32 Office)
{
	TArray<ATCVehicle*> L;
	const ATCGameState* GS = ATCGameState::Get(Ctx);
	const ATCOffice* O = GS && GS->Offices.IsValidIndex(Office) ? GS->Offices[Office].Get() : nullptr;
	if (!O) return L;
	for (TActorIterator<ATCVehicle> It(Ctx->GetWorld()); It; ++It)
	{
		ATCVehicle* V = *It;
		if (V->Base != Office || V->Haul || !V->bForWork || V->HpPct < .25f || V->Hold() < 1.f || V->NumRiders() > 0 || V->Cargo.Bulk() >= 1.f) continue;
		if (FVector::DistSquared2D(V->GetActorLocation(), O->GetActorLocation()) > FMath::Square(12000.0) || V->GetActorUpVector().Z < .5) continue;
		if (ATCRope::CountOn(V, V) > 0) continue;
		L.Add(V);
	}
	L.Sort([](const ATCVehicle& A, const ATCVehicle& B) { return A.Hold() > B.Hold(); });
	return L;
}

float UTCConvoys::Room(const UObject* Ctx, int32 Office)
{
	float N = 0.f;
	for (const ATCVehicle* V : Ready(Ctx, Office)) N += V->Hold();
	return N;
}

FString UTCConvoys::Names(const TArray<ATCVehicle*>& L)
{
	TArray<TPair<FString, int32>> N;
	for (const ATCVehicle* V : L)
	{
		if (!V || !V->Def) continue;
		const FString S = V->Def->Name;
		if (TPair<FString, int32>* Q = N.FindByPredicate([&](const TPair<FString, int32>& X) { return X.Key == S; })) ++Q->Value;
		else N.Add({S, 1});
	}
	FString S;
	for (const auto& Q : N) S += (S.IsEmpty() ? TEXT("") : TEXT(", ")) + (Q.Value > 1 ? FString::Printf(TEXT("%d x %s"), Q.Value, *Q.Key) : Q.Key);
	return S;
}

FString UTCConvoys::HoursText(float H) { return H < .75f ? FString(TEXT("less than an hour")) : FString::Printf(TEXT("about %d hour%s"), FMath::RoundToInt32(H), H < 1.5f ? TEXT("") : TEXT("s")); }

float UTCConvoys::Hours(const UObject* Ctx, int32 From, int32 To)
{
	const ATCGameState* GS = ATCGameState::Get(Ctx);
	UTCConvoys* C = Get(Ctx);
	if (!GS || !C) return 0.f;
	return float(C->Way(From, To).Length / 1650.0) * 24.f / (FMath::Max(1.f, GS->Rules.DayMinutes) * 60.f);
}

FString UTCConvoys::Describe(const UObject* Ctx, const FTCHaul& H)
{
	const ATCGameState* GS = ATCGameState::Get(Ctx);
	auto N = [GS](int32 I) { const ATCOffice* O = GS && GS->Offices.IsValidIndex(I) ? GS->Offices[I].Get() : nullptr; return O ? (O->IsHQ() ? FString(TEXT("the headquarters")) : O->OfficeName) : FString(TEXT("?")); };
	if (H.bAttacked && H.Step != ETCHaulStep::Done) return TEXT("UNDER ATTACK");
	switch (H.Step)
	{
	case ETCHaulStep::Wait: return H.Note.IsEmpty() ? FString(TEXT("getting ready")) : FString::Printf(TEXT("waiting: %s"), *H.Note);
	case ETCHaulStep::Board: return TEXT("soldiers are boarding");
	case ETCHaulStep::Out: return FString::Printf(TEXT("%s to %s, %s"), H.bAir ? TEXT("flying") : TEXT("driving"), *N(H.To), *HoursText(H.HoursLeft));
	case ETCHaulStep::Unload: return H.bFetch ? TEXT("loading") : TEXT("unloading");
	case ETCHaulStep::Back: return FString::Printf(TEXT("on the way back to %s, %s"), *N(H.From), *HoursText(H.HoursLeft));
	default: return H.Note;
	}
}

// ================================================================== the road
const UTCConvoys::FWay& UTCConvoys::Way(int32 From, int32 To)
{
	const int32 Key = From * 256 + To;
	if (const FWay* W = Ways.Find(Key)) return *W;
	FWay W;
	if (const UTCTerrain* T = UTCTerrain::Get(this))
	{
		W.P = T->RoadRoute(From, To);
		if (W.P.Num() < 2 && T->Sites.IsValidIndex(From) && T->Sites.IsValidIndex(To)) W.P = {T->Sites[From].Location, T->Sites[To].Location};
		for (int32 i = 1; i < W.P.Num(); ++i) W.Length += FVector::Dist2D(W.P[i], W.P[i - 1]);
		for (const FVector& P : W.P) for (int32 y = -1; y <= 1; ++y) for (int32 x = -1; x <= 1; ++x) W.Near.Add((FMath::FloorToInt32(P.Y / 14000.0) + y + 64) * 128 + FMath::FloorToInt32(P.X / 14000.0) + x + 64);
	}
	return Ways.Add(Key, MoveTemp(W));
}

int32 UTCConvoys::Danger(int32 From, int32 To, bool bAllEyes, FVector* Where)
{
	const ATCGameState* GS = State();
	if (!GS || !GS->Trolls) return 0;
	const FWay& W = Way(From, To);
	if (W.P.Num() < 2) return 0;
	int32 N = 0, First = MAX_int32;
	for (const FTCTroll& T : GS->Trolls->Trolls)
	{
		if (!ATCTrollgeManager::IsHostile(T.Phase) || T.Hp <= 0.f) continue;
		if (!W.Near.Contains((FMath::FloorToInt32(T.P.Y / 14000.0) + 64) * 128 + FMath::FloorToInt32(T.P.X / 14000.0) + 64)) continue;
		const bool bBig = T.Phase == ETCPhase::Tangled;
		double Best = FMath::Square(bBig ? 13000.0 : 9000.0);
		int32 At = INDEX_NONE;
		for (int32 i = 0; i < W.P.Num(); ++i)
		{
			const double D = FMath::Square(W.P[i].X - T.P.X) + FMath::Square(W.P[i].Y - T.P.Y);
			if (D < Best) { Best = D; At = i; }
		}
		if (At == INDEX_NONE) continue;
		// only what somebody has seen can be a reason to stay at home
		bool bSeen = false;
		for (const FVector& C : GS->Intel) if (FMath::Square(C.X - T.P.X) + FMath::Square(C.Y - T.P.Y) < C.Z * C.Z) { bSeen = true; break; }
		if (!bSeen && bAllEyes) for (const ATCOffice* O : GS->Offices) if (O && O->Stats.Pop > 0 && FVector::DistSquared2D(O->GetActorLocation(), FVector(T.P)) < FMath::Square(26000.0)) { bSeen = true; break; }
		if (!bSeen) for (const FWarning& Q : Warnings) if ((Q.bOurs || bAllEyes) && FMath::Square(Q.P.X - T.P.X) + FMath::Square(Q.P.Y - T.P.Y) < FMath::Square(18000.0)) { bSeen = true; break; }
		if (!bSeen) continue;
		N += bBig ? 4 : 1;
		if (At < First) { First = At; if (Where) *Where = FVector(T.P); }
	}
	return N;
}

void UTCConvoys::Warn(const FVector& P, bool bOurs)
{
	const float Until = State()->Hours + 9.f;
	for (FWarning& Q : Warnings) if (FVector::DistSquared2D(Q.P, P) < FMath::Square(12000.0)) { Q.Until = Until; Q.bOurs |= bOurs; return; }
	Warnings.Add({P, Until, bOurs});
}

bool UTCConvoys::Watched(const FVector& P, double Range) const
{
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PC = It->Get();
		if (!PC) continue;
		FVector E;
		FRotator R;
		PC->GetPlayerViewPoint(E, R);
		if (FVector::DistSquared(E, P) < Range * Range || (PC->GetPawn() && FVector::DistSquared(PC->GetPawn()->GetActorLocation(), P) < Range * Range)) return true;
	}
	return false;
}

bool UTCConvoys::Free(const FVector& P, const FTCVehicleDef& D, const ATCVehicle* Me) const
{
	const ATCGameState* GS = State();
	for (const TWeakObjectPtr<AActor>& W : GS->TargetActors)
	{
		const ATCVehicle* V = Cast<ATCVehicle>(W.Get());
		if (V && V != Me && V->Def && FVector::DistSquared2D(V->GetActorLocation(), P) < FMath::Square(FMath::Max(D.Box.X, V->Def->Box.X) * 50.0 + 260.0)) return false;
	}
	// nor where somebody else is about to park, nor where something has been built
	for (const FTCHaul& H : GS->Hauls) for (const FTCHaulCar& C : H.List) if (C.Car && C.Car != Me && (C.Step == ETCHaulStep::Out || C.Step == ETCHaulStep::Unload) && FVector::DistSquared2D(C.Goal, P) < FMath::Square(D.Box.X * 50.0 + 400.0)) return false;
	FCollisionObjectQueryParams Q;
	Q.AddObjectTypesToQuery(ECC_WorldStatic);
	Q.AddObjectTypesToQuery(ECC_WorldDynamic);
	const FVector E(D.Box.X * 50.0, D.Box.X * 50.0, 60.0);
	return !GetWorld()->OverlapAnyTestByObjectType(P + FVector(0, 0, 150.0), FQuat::Identity, Q, FCollisionShape::MakeBox(E));
}

/** Where a visitor stops: in front of the building, beside the entrance. */
FVector UTCConvoys::Bay(const ATCOffice* O, const ATCVehicle* V) const
{
	const UTCTerrain* T = UTCTerrain::Get(this);
	const double Y = O->Plan.Bounds.Max.Y * 400.0 + (V->IsAir() ? 4200.0 : 2300.0);
	FVector First = FVector::ZeroVector;
	for (double Row : {0.0, 1300.0})
	{
		for (double X : {1300.0, -1300.0, 2600.0, -2600.0, 3900.0, -3900.0, 0.0})
		{
			const FVector W = O->ToWorld(FVector(X, Y + Row, 0));
			const FVector P = T ? T->Ground(W.X, W.Y) : W;
			if (First.IsZero()) First = P;
			if (V->Def && Free(P, *V->Def, V)) return P;
		}
	}
	return First;
}

// ================================================================== orders
/** Which vehicles of an office take how much of the load. Returns what they can carry of it. */
float UTCConvoys::Split(int32 Base, float Need, bool bDanger, bool bFetch, TArray<FPart>& Out) const
{
	TArray<ATCVehicle*> Road, Sky;
	float R = 0.f, S = 0.f;
	for (ATCVehicle* V : Ready(this, Base)) { (V->IsAir() ? Sky : Road).Add(V); (V->IsAir() ? S : R) += V->Hold(); }
	auto Pick = [&](const TArray<ATCVehicle*>& L, float N, bool bAir)
	{
		// the big ones first, and the last one no bigger than it has to be
		FPart P;
		P.Base = Base; P.bFetch = bFetch; P.bAir = bAir;
		TArray<ATCVehicle*> Rest = L;
		float Left = N;
		while (Left > .01f && Rest.Num())
		{
			int32 Best = 0;
			for (int32 i = 1; i < Rest.Num(); ++i) if (Rest[i]->Hold() >= Left && Rest[i]->Hold() < Rest[Best]->Hold()) Best = i;
			P.Take += FMath::Min(Left, Rest[Best]->Hold());
			Left -= Rest[Best]->Hold();
			P.Cars.Add(Rest[Best]);
			Rest.RemoveAt(Best);
		}
		if (P.Cars.Num()) Out.Add(P);
		return P.Take;
	};
	if (S >= Need && (bDanger || R < Need)) return Pick(Sky, Need, true);
	if (R >= Need) return Pick(Road, Need, false);
	const float A = Pick(Road, R, false);
	return A + (S > 0.f ? Pick(Sky, Need - A, true) : 0.f);
}

TArray<int32> UTCConvoys::Hands(ATCOffice* O, const FVector& Near, int32 Max) const
{
	TArray<TPair<double, int32>> L;
	for (const FTCPerson& P : O->People)
	{
		if (P.bRoad || P.Squad || P.Lab || P.Health < 45.f || P.Order != ETCTask::Idle) continue;
		const int32 Rank = P.Role == ETCRole::Soldier ? 0 : P.Role == ETCRole::Guard ? 1 : P.Role == ETCRole::Supersoldier ? 2 : O->IsHQ() ? 9 : P.Role == ETCRole::Engineer ? 3 : P.Role == ETCRole::Civilian ? 4 : 9;
		if (Rank > 8) continue;
		const ATCNpc* N = O->Actor(P.Id);
		if (O->bActive && (!N || N->bDead || N->bLimp || N->Vehicle || N->IsBusyFighting() || N->Tied())) continue;
		const FVector D = N ? N->GetActorLocation() - Near : FVector::ZeroVector;
		L.Add({Rank * 5000.0 + D.Size2D() + FMath::Abs(D.Z) * 4.0, P.Id});
	}
	L.Sort([](const TPair<double, int32>& A, const TPair<double, int32>& B) { return A.Key < B.Key; });
	TArray<int32> Out;
	for (int32 i = 0; i < L.Num() && i < Max; ++i) Out.Add(L[i].Value);
	return Out;
}

bool UTCConvoys::Order(int32 Giver, int32 Getter, const FTCStock& Goods, float Price, ETCDeal Deal, bool bDirector, FString& Say)
{
	ATCGameState* GS = State();
	ATCOffice *A = Of(Giver), *B = Of(Getter);
	if (!GS || !A || !B || A == B) return false;
	const float Need = FMath::Max(1.f, Goods.Bulk());
	FVector Where = FVector::ZeroVector;
	const int32 Risk = Danger(Giver, Getter, !bDirector, &Where);
	TArray<FPart> Parts;
	float Took = Split(Giver, Need, Risk >= TooMany, false, Parts);
	// what the giver cannot bring, the others fetch
	const bool bFetch = Took < Need - .01f && Deal != ETCDeal::Gift && Getter == 0;
	if (bFetch) Took += Split(Getter, Need - Took, Risk >= TooMany, true, Parts);
	if (Took < Need - .01f)
	{
		const FString What = TC::Goods(Goods);
		if (Took < 1.f) Say = Giver == 0 ? TEXT("None of our vehicles can carry supplies right now. They are all out, damaged or kept for the Directors. Order another one on the Vehicles page.") : bFetch ? TEXT("All their vehicles are out, and none of ours is free to fetch it. Wait, or order another one on the Vehicles page.") : TEXT("no vehicle");
		else if (Giver == 0) Say = FString::Printf(TEXT("%s will not fit: our free vehicles hold %s. Send less, or order bigger or more vehicles."), *What, *TC::Num(Took));
		else Say = FString::Printf(TEXT("%s will not fit: their free vehicles and ours hold %s together. Order less, or get bigger or more vehicles."), *What, *TC::Num(Took));
		return false;
	}
	if (bDirector)
	{
		int32 Cars = 0;
		for (const FPart& P : Parts) if (P.Base == 0) Cars += P.Cars.Num();
		if (Cars > 0 && Hands(Of(0), FVector::ZeroVector, Cars).Num() < Cars) { Say = Cars == 1 ? TEXT("We have the vehicle, but no free soldier or guard to drive it. Make some on the People page.") : TEXT("We have the vehicles, but not enough free soldiers and guards to drive them. Make some on the People page."); return false; }
	}
	// set aside what will change hands
	const bool bFree = GS->Rules.bCreative;
	if (!(bFree && Giver == 0)) A->Stock.Add(Goods, -1.f);
	if (Price > 0.f && !(bFree && Getter == 0)) { B->Stock.Add(FTCStock::Make(Price), -1.f); B->Book(ETCMoney::Buying, -Price); }

	FString Who;
	for (const FPart& P : Parts)
	{
		FTCHaul H;
		H.Id = NextHaul++;
		H.From = P.Base;
		H.To = P.Base == Giver ? Getter : Giver;
		H.bFetch = P.bFetch;
		H.bAir = P.bAir;
		H.Deal = Deal;
		H.Load = Goods.Share(P.Take / Need);
		H.Price = Price * P.Take / Need;
		H.bOurs = bDirector;
		H.bBold = !bDirector && FMath::FRand() < .12f;                    // usually they wait for a clear road
		H.Way = float(Way(H.From, H.To).Length);
		float Left = P.Take;
		for (ATCVehicle* V : P.Cars)
		{
			FTCHaulCar& C = H.List.AddDefaulted_GetRef();
			C.Car = V;
			C.Share = FMath::Min(Left, V->Hold()) / FMath::Max(.01f, P.Take);
			Left -= V->Hold();
			C.Home = V->GetActorLocation() - FVector(0, 0, V->Def->BoxZ * 100.0);
			C.HomeYaw = V->GetActorRotation().Yaw;
			V->Haul = H.Id;
		}
		H.At = P.Cars[0]->GetActorLocation();
		H.Cars = uint8(P.Cars.Num());
		H.HoursLeft = Hours(this, H.From, H.To) * (H.bFetch ? 2.f : 1.f);
		GS->Hauls.Add(H);
		const FString N = Names(P.Cars);
		UE_LOG(LogTC, Display, TEXT("ROAD day %d %.1f h: transport %d ordered, %d>%d, %s%s, %s, %d hostile seen"), GS->Day(), GS->HourOfDay(), H.Id, H.From, H.To, *TC::Goods(H.Load), H.bFetch ? TEXT(" (fetch)") : TEXT(""), *N, Risk);
		Who += P.bFetch ? FString::Printf(TEXT(" %s%s from our yard fetch%s it, %s there and back."), Parts.Num() > 1 ? TEXT("For the rest: ") : TEXT(""), *N, P.Cars.Num() == 1 ? TEXT("es") : TEXT(""), *HoursText(H.HoursLeft))
			: FString::Printf(TEXT(" On the way with %s: %s."), *N, *HoursText(H.HoursLeft));
	}
	if (Risk >= TooMany && Parts.ContainsByPredicate([](const FPart& P) { return !P.bAir; })) Who += FString::Printf(TEXT(" But %d hostile Trollge were seen on the road. They wait until it is clear."), Risk);
	Say = Who.TrimStart();
	return true;
}

// ================================================================== the life of a transport
void UTCConvoys::Tick(float Dt)
{
	Super::Tick(Dt);
	ATCGameState* GS = State();
	if (!GS || !GS->HasAuthority() || !GS->HQ()) return;
	// somebody slept until dawn: the night passed on the roads, too
	if (HoursWas >= 0.f && GS->Hours - HoursWas > .75f) Skip((GS->Hours - HoursWas) / (24.f / (FMath::Max(1.f, GS->Rules.DayMinutes) * 60.f)));
	HoursWas = GS->Hours;
	Acc += Dt;
	if (Acc < .2f) return;
	const float Step = Acc;
	Acc = 0.f;
	for (int32 i = GS->Hauls.Num() - 1; i >= 0; --i)
	{
		TickHaul(GS->Hauls[i], Step);
		if (GS->Hauls[i].Step == ETCHaulStep::Done && GS->Hauls[i].Arrived > (GS->Hauls[i].bOurs ? 2.f : .7f)) GS->Hauls.RemoveAt(i);
	}
	Slow += Step;
	if (Slow >= 1.f) { SlowTick(Slow); Slow = 0.f; }
}

void UTCConvoys::TickHaul(FTCHaul& H, float Dt)
{
	ATCGameState* GS = State();
	if (H.Step == ETCHaulStep::Done) { H.Arrived += Dt * GS->HoursPerSecond(); return; }
	if (!Of(H.From) || !Of(H.To)) { H.Step = ETCHaulStep::Done; return; }
	H.AlarmWait -= Dt;
	if (H.Step == ETCHaulStep::Wait) TickWait(H, Dt);
	else for (int32 i = 0; i < H.List.Num(); ++i) TickCar(H, H.List[i], i, Dt);
	Sum(H);
}

/** The short version for tablets and maps. */
void UTCConvoys::Sum(FTCHaul& H)
{
	const ATCGameState* GS = State();
	int32 Cars = 0, Crew = 0;
	ETCHaulStep S = ETCHaulStep::Done;
	const FTCHaulCar* Lead = nullptr;
	bool bHit = false;
	for (const FTCHaulCar& C : H.List)
	{
		if (C.Step == ETCHaulStep::Done || !C.Car) continue;
		++Cars;
		Crew += C.Crew.Num();
		bHit |= C.Look > 0.f;
		if (!Lead || C.Step < Lead->Step) Lead = &C;
		S = FMath::Min(S, C.Step);
	}
	H.Step = S;
	H.Cars = uint8(Cars);
	H.Crew = uint8(Crew);
	H.bAttacked = bHit;
	if (Lead)
	{
		H.At = Lead->Car->GetActorLocation();
		const float Per = GS->HoursPerSecond() / FMath::Max(100.f, ATCVehicle::RoadSpeed(*Lead->Car->Def));
		const bool bMoves = S == ETCHaulStep::Out || S == ETCHaulStep::Back;
		const float Left = bMoves ? float(Lead->Car->RouteLeft()) : S < ETCHaulStep::Out ? H.Way : 0.f;
		H.Progress = bMoves ? FMath::Clamp(1.f - Left / FMath::Max(1.f, H.Way), 0.f, 1.f) : S == ETCHaulStep::Unload ? 1.f : 0.f;
		H.HoursLeft = (Left + (H.bFetch && S <= ETCHaulStep::Unload ? H.Way : 0.f)) * Per;
	}
	else if (H.Step == ETCHaulStep::Done)
	{
		H.Progress = 1.f;
		H.HoursLeft = 0.f;
		if (H.Note.IsEmpty() || !H.bCalledOff) H.Note = H.Lost == 0 ? (H.bCalledOff ? TEXT("called off") : TEXT("done, everybody is home")) : H.Lost >= H.List.Num() ? TEXT("lost on the road") : FString::Printf(TEXT("%d of %d vehicles came back"), H.List.Num() - H.Lost, H.List.Num());
	}
}

void UTCConvoys::TickWait(FTCHaul& H, float Dt)
{
	ATCGameState* GS = State();
	ATCOffice *F = Of(H.From), *T = Of(H.To);
	H.Waited += Dt * GS->HoursPerSecond();
	H.Look -= Dt;
	if (H.Look > 0.f) return;
	H.Look = 2.5f;
	if (!T->IsHQ() && T->Stats.Pop <= 0) { const FString N = T->OfficeName; Cancel(H.Id); if (H.bOurs) GS->Alert(ETCAlert::Warning, FString::Printf(TEXT("%s does not answer any more. The supply transport stays at home."), *N)); return; }
	// a Director may have taken one of the vehicles for a ride
	for (FTCHaulCar& C : H.List)
	{
		const bool bGone = !IsValid(C.Car) || C.Car->Hp <= 0.f || C.Car->NumRiders() > 0 || FVector::DistSquared2D(C.Car->GetActorLocation(), F->GetActorLocation()) > FMath::Square(12000.0);
		if (!bGone) continue;
		ATCVehicle* New = nullptr;
		for (ATCVehicle* V : Ready(this, H.From)) if (V->IsAir() == H.bAir && V->Hold() >= C.Share * H.Load.Bulk() - .5f && (!New || V->Hold() < New->Hold())) New = V;
		if (!New) { H.Note = TEXT("a vehicle is missing"); return; }
		if (IsValid(C.Car) && C.Car->Haul == H.Id) C.Car->Haul = 0;
		C.Car = New;
		C.Home = New->GetActorLocation() - FVector(0, 0, New->Def->BoxZ * 100.0);
		C.HomeYaw = New->GetActorRotation().Yaw;
		New->Haul = H.Id;
	}
	FVector Where = FVector::ZeroVector;
	const int32 N = H.bAir ? 0 : Danger(H.From, H.To, !H.bOurs, &Where);
	const ATCOffice* Siege = F->bAlarm ? F : T->bAlarm ? T : nullptr;
	if (!H.bBold && (N >= TooMany || Siege))
	{
		H.Note = Siege ? FString::Printf(TEXT("%s is under attack"), Siege->IsHQ() ? TEXT("the headquarters") : *Siege->OfficeName) : FString::Printf(TEXT("%d hostile Trollge seen on the road"), N);
		if (H.bOurs && !H.bTold)
		{
			H.bTold = true;
			GS->Alert(ETCAlert::Warning, FString::Printf(TEXT("The supply transport %s %s waits: %s."), H.From == 0 ? TEXT("to") : TEXT("from"), H.From == 0 ? *T->OfficeName : *F->OfficeName, *H.Note), Where);
		}
		// among themselves they give up after a while and look for another way
		if (!H.bOurs && H.Waited > 8.f) Cancel(H.Id);
		return;
	}
	if (!Muster(H)) { H.Note = TEXT("nobody free to drive"); return; }
	UE_LOG(LogTC, Display, TEXT("ROAD day %d %.1f h: transport %d leaves after %.1f h, %d hostile seen%s"), GS->Day(), GS->HourOfDay(), H.Id, H.Waited, N, H.bBold ? TEXT(", bold") : TEXT(""));
	if (H.bOurs && H.bTold) GS->Alert(ETCAlert::Radio, FString::Printf(TEXT("%s, the supply transport %s %s sets out."), H.bBold ? TEXT("Against all advice") : TEXT("The road is clear"), H.From == 0 ? TEXT("to") : TEXT("from"), H.From == 0 ? *T->OfficeName : *F->OfficeName));
	H.Note.Empty();
}

/** Every vehicle gets a driver, and then company as long as there is somebody left. */
bool UTCConvoys::Muster(FTCHaul& H)
{
	ATCOffice* O = Of(H.From);
	const int32 Cars = H.List.Num();
	int32 Want = 0;
	for (const FTCHaulCar& C : H.List) Want += FMath::Min(C.Car->Def->Seats, C.Car->Def->Cargo >= 400.f ? 3 : 2);
	TArray<int32> L = Hands(O, H.List[0].Car->GetActorLocation(), Want);
	if (!O->bActive)
	{
		// nobody is looking: whoever is there gets in. The head count already includes them
		while (L.Num() < Want && O->Stats.Pop > L.Num() + 4) L.Add(O->AddPerson(ETCRole::Soldier, false));
	}
	if (L.Num() < Cars) return false;
	for (FTCHaulCar& C : H.List) C.Crew.Reset();
	for (int32 i = 0; i < L.Num(); ++i)
	{
		FTCHaulCar& C = H.List[i % Cars];
		if (C.Crew.Num() >= C.Car->Def->Seats) continue;
		C.Crew.Add(L[i]);
		if (FTCPerson* P = O->Person(L[i])) P->bRoad = true;
	}
	for (FTCHaulCar& C : H.List)
	{
		C.Step = ETCHaulStep::Board;
		C.T = C.Look = 0.f;
		C.Act = 0;
		for (int32 k = 0; k < C.Crew.Num(); ++k) if (ATCNpc* N = O->Actor(C.Crew[k]))
		{
			N->OrderBoard(C.Car, k == 0);
			if (k == 0) N->Say(H.bFetch ? TEXT("Supply run. Let's go!") : TEXT("Delivery's on us. Mount up!"), 3.f);
		}
	}
	H.Step = ETCHaulStep::Board;
	return true;
}

void UTCConvoys::Man(ATCOffice* O, FTCHaulCar& C)
{
	for (int32 k = C.Crew.Num() - 1; k >= 0; --k) if (!O->Person(C.Crew[k])) C.Crew.RemoveAt(k);
	for (int32 k = 0; k < C.Crew.Num(); ++k)
	{
		FTCPerson* P = O->Person(C.Crew[k]);
		ATCNpc* N = O->Actor(P->Id);
		if (!N) N = O->Embody(*P, C.Car->GetActorLocation() + FVector(0, 0, 100));
		P->bRoad = true;
		P->Order = ETCTask::Board;
		if (N->Vehicle != C.Car)
		{
			if (N->Vehicle) N->Vehicle->Leave(N);
			P->Order = ETCTask::Board;
			C.Car->Enter(N, C.Car->Seats[0] ? C.Car->FreeSeat(false) : 0);
		}
	}
}

void UTCConvoys::SetOff(FTCHaul& H, FTCHaulCar& C)
{
	ATCOffice* T = Of(H.To);
	if (!H.bFetch) C.Car->SetCargo(H.Load.Share(C.Share));
	C.Step = ETCHaulStep::Out;
	C.T = 0.f;
	C.HpWas = C.Car->HpPct;
	C.Goal = Bay(T, C.Car);
	if (Cast<ATCCharacter>(C.Car->Seats[0])) State()->Alert(ETCAlert::Radio, FString::Printf(TEXT("You are at the wheel of the supply transport. Bring it to %s and stop in front of the entrance."), T->IsHQ() ? TEXT("the headquarters") : *T->OfficeName), C.Goal);
	else C.Car->AutoTo(C.Goal, 480.f);
}

void UTCConvoys::TickCar(FTCHaul& H, FTCHaulCar& C, int32 Nth, float Dt)
{
	if (C.Step == ETCHaulStep::Done || C.Step == ETCHaulStep::Wait) return;
	ATCGameState* GS = State();
	ATCOffice *F = Of(H.From), *T = Of(H.To);
	ATCVehicle* V = C.Car;
	if (!IsValid(V) || V->Hp <= 0.f) { Lose(H, C, true); return; }
	C.T += Dt;
	C.Look = FMath::Max(0.f, C.Look - Dt);
	const FVector At = V->GetActorLocation();
	const bool bDirector = V->Seats.Num() && Cast<ATCCharacter>(V->Seats[0]) != nullptr;

	// ---- getting in
	if (C.Step == ETCHaulStep::Board)
	{
		if (!F->bActive) { if (C.T > 5.f + Nth * 5.f) { Man(F, C); if (C.Crew.Num()) SetOff(H, C); else Scratch(H, C); } return; }
		bool bAll = true;
		for (int32 k = C.Crew.Num() - 1; k >= 0; --k)
		{
			FTCPerson* P = F->Person(C.Crew[k]);
			ATCNpc* N = F->Actor(C.Crew[k]);
			if (!P || (N && N->bDead)) { C.Crew.RemoveAt(k); continue; }
			if (N && N->Vehicle == V) continue;
			bAll = false;
			if (C.T > 40.f && N && !Watched(N->GetActorLocation(), 3500.0)) { P->Order = ETCTask::Board; V->Enter(N, V->Seats[0] ? V->FreeSeat(false) : 0); }
			else if (C.T > 90.f) { P->bRoad = false; if (N) N->OrderFree(); C.Crew.RemoveAt(k); }
			else if (N && P->Order != ETCTask::Board && !N->IsBusyFighting()) N->OrderBoard(V, k == 0);
		}
		if (C.Crew.Num() == 0)
		{
			const TArray<int32> L = Hands(F, At, 2);
			if (L.Num() == 0 && C.T > 90.f) { Scratch(H, C); if (H.bOurs) GS->Alert(ETCAlert::Warning, TEXT("A supply transport stays at home: nobody is left to drive it.")); return; }
			for (int32 Id : L) { C.Crew.Add(Id); F->Person(Id)->bRoad = true; if (ATCNpc* N = F->Actor(Id)) N->OrderBoard(V, C.Crew.Num() == 1); }
			return;
		}
		if (bAll && C.T > 2.f + Nth * 5.f) SetOff(H, C);
		return;
	}

	// ---- on the road
	if (C.Step == ETCHaulStep::Out || C.Step == ETCHaulStep::Back)
	{
		if (!V->Seats[0])
		{
			// whoever is still on board takes the wheel
			for (int32 i = 1; i < V->Seats.Num(); ++i) if (ATCNpc* N = Cast<ATCNpc>(V->Seats[i])) if (N->Home == F && C.Crew.Contains(N->PersonId)) { V->SwitchSeat(N, 0); break; }
			if (!V->Seats[0])
			{
				// ... or climbs back in when the fight is over
				bool bAlive = false;
				for (int32 Id : C.Crew) if (ATCNpc* N = F->Actor(Id)) if (!N->bDead) { bAlive = true; FTCPerson* P = F->Person(Id); if (P && P->Order != ETCTask::Board && !N->IsBusyFighting()) N->OrderBoard(V, true); }
				if (!bAlive || C.T > 240.f)
				{
					if (H.bOurs) GS->Alert(ETCAlert::Danger, FString::Printf(TEXT("The %s of the supply transport stands abandoned on the road%s."), V->Def->Name, V->Cargo.Bulk() >= 1.f ? *FString::Printf(TEXT(", still loaded with %s"), *TC::Goods(V->Cargo)) : TEXT("")), At);
					Lose(H, C, false);
				}
				return;
			}
			C.T = 0.f;
		}
		// the office they come from has fallen: the headquarters are the only home left
		if (!F->IsHQ() && F->Stats.Pop <= 0 && C.Act != 77)
		{
			C.Act = 77;
			C.Step = ETCHaulStep::Back;
			C.Home = Bay(Of(0), V);
			C.HomeYaw = 90.f;
			Undo(H, C, false);
			V->AutoTo(C.Home, 480.f);
		}
		else if (C.Step == ETCHaulStep::Out && !T->IsHQ() && T->Stats.Pop <= 0)
		{
			if (H.bOurs) GS->Alert(ETCAlert::Warning, FString::Printf(TEXT("%s has fallen. The supply transport turns around."), *T->OfficeName), At);
			TurnBack(H, C);
			return;
		}
		// ---- trouble
		if (V->HpPct < C.HpWas - .015f)
		{
			C.Look = 8.f;
			if (GS->Trolls->CountNear(At, 5000.f, true) >= TooMany) Warn(At, H.bOurs || H.From == 0 || H.To == 0 || F->bKnown || T->bKnown);
			if (H.AlarmWait <= 0.f && (H.bOurs || H.To == 0) && GS->Trolls->CountNear(At, 3500.f, true) > 0)
			{
				H.AlarmWait = 60.f;
				GS->Alert(ETCAlert::Danger, FString::Printf(TEXT("The supply transport %s %s is under attack! %d Trollge around it."), H.From == 0 ? TEXT("to") : TEXT("from"), H.From == 0 ? *T->OfficeName : *F->OfficeName, GS->Trolls->CountNear(At, 5000.f, true)), At);
			}
		}
		C.HpWas = V->HpPct;
		const FVector Goal = C.Step == ETCHaulStep::Out ? C.Goal : C.Home;
		const ATCOffice* End = C.Step == ETCHaulStep::Out ? T : C.Act == 77 ? Of(0) : F;
		const double Left = FVector::Dist2D(At, Goal);
		bool bThere = !V->bAuto && Left < 1500.0 && V->Speed() < 200.f && V->Altitude() < 250.f;
		if (bDirector) bThere = V->Speed() < 120.f && V->Altitude() < 150.f && End->Owns(At);
		// walls and wrecks: close enough counts as arrived, far away they squeeze past
		else if (V->AutoTries >= 3 && End->Owns(At)) bThere = true;
		else if (V->AutoTries >= 5) { V->AutoTries = 0; V->Glide(7.f); }
		if (bThere)
		{
			V->bAuto = false;
			C.T = 0.f;
			C.Act = C.Act == 77 ? 77 : 0;
			if (C.Step == ETCHaulStep::Out) C.Step = ETCHaulStep::Unload;
			else if (C.Act == 77) Adopt(H, C);
			else ComeHome(H, C);
			return;
		}
		if (!V->bAuto && !bDirector && C.T > 1.5f) { C.T = 0.f; V->AutoTo(Goal, 480.f); }
		return;
	}

	// ---- in front of the other office
	auto Crew = [&](int32 k) -> ATCNpc* { ATCNpc* N = C.Crew.IsValidIndex(k) ? F->Actor(C.Crew[k]) : nullptr; return N && !N->bDead ? N : nullptr; };
	const int32 First = C.Crew.Num() > 1 ? 1 : 0;                           // the driver stays at the wheel when there is help
	auto Leave = [&]
	{
		C.Step = ETCHaulStep::Back;
		C.T = 0.f;
		C.Act = 0;
		if (bDirector) GS->Alert(ETCAlert::Radio, TEXT("Unloaded. Now bring the vehicle home, or hand the wheel to the crew."), C.Home);
		else V->AutoTo(C.Home, 480.f);
	};
	if (C.Act == 0)
	{
		C.Act = 9;
		if (!V->IsAir() && Watched(At, 15000.0) && GS->Trolls->CountNear(At, 4000.f, true) == 0)
		{
			// people are watching: do it properly
			C.Act = 1;
			const FVector B = V->GetActorForwardVector().GetSafeNormal2D(), R(-B.Y, B.X, 0);
			for (int32 k = First; k < C.Crew.Num(); ++k) if (ATCNpc* N = Crew(k)) if (N->Vehicle == V)
			{
				V->Leave(N);
				const FVector P = At - B * (V->Def->Box.X * 50.0 + 95.0) + R * ((k - First) * 110.0 - 55.0);
				const UTCTerrain* Ter = UTCTerrain::Get(this);
				N->OrderHold(Ter ? Ter->Ground(P.X, P.Y) : P, false);
				if (k == First) N->Say(H.bFetch ? TEXT("We're here to pick something up.") : T->IsHQ() ? TEXT("Delivery for the Directors!") : TEXT("Supplies! Where do you want them?"), 4.f);
			}
		}
	}
	else if (C.Act == 1 && C.T > 4.f)
	{
		C.Act = 2;
		for (int32 k = First; k < C.Crew.Num(); ++k) if (ATCNpc* N = Crew(k)) if (!N->Vehicle && !N->IsBusyFighting()) { N->SetActorRotation(FRotator(0, (At - N->GetActorLocation()).Rotation().Yaw, 0)); N->OrderAct(TEXT("Work"), 6.f); }
	}
	else if (C.Act == 2 && C.T > 10.f)
	{
		Exchange(H, C);
		C.Act = 3;
		for (int32 k = First; k < C.Crew.Num(); ++k) if (ATCNpc* N = Crew(k)) if (!N->Vehicle) N->OrderBoard(V, k == 0);
	}
	else if (C.Act == 3)
	{
		bool bAll = true;
		for (int32 k = C.Crew.Num() - 1; k >= 0; --k)
		{
			ATCNpc* N = Crew(k);
			if (!N) { C.Crew.RemoveAt(k); continue; }
			if (N->Vehicle == V) continue;
			bAll = false;
			FTCPerson* P = F->Person(C.Crew[k]);
			if (P && P->Order != ETCTask::Board && !N->IsBusyFighting()) N->OrderBoard(V, k == 0);
			if (P && C.T > 28.f) { P->Order = ETCTask::Board; V->Enter(N, V->Seats[0] ? V->FreeSeat(false) : 0); }
		}
		if (bAll) Leave();
	}
	else if (C.Act == 9 && C.T > 7.f) { Exchange(H, C); Leave(); }
}

/** Goods against money. */
void UTCConvoys::Exchange(FTCHaul& H, FTCHaulCar& C)
{
	if (C.bPaid) return;
	C.bPaid = true;
	ATCGameState* GS = State();
	ATCOffice *F = Of(H.From), *T = Of(H.To);
	const float Pay = H.Price * C.Share;
	const FTCStock Load = H.bFetch ? H.Load.Share(C.Share) : C.Car->Cargo;
	ATCOffice* Giver = H.bFetch ? T : F;
	if (Pay > 0.f) { if (Giver->IsHQ()) { Giver->Gain(FTCStock::Make(Pay)); Giver->Book(ETCMoney::Sales, Pay); } else Giver->Stock[ETCRes::Money] += Pay; }
	if (H.bFetch) C.Car->SetCargo(Load);
	else
	{
		if (T->IsHQ()) T->Gain(Load);
		else T->Stock.Add(Load);
		C.Car->SetCargo(FTCStock());
	}
	{
		// friendship grows when help arrives, not when it is promised
		ATCOffice* Friend = H.From == 0 ? T : H.To == 0 ? F : nullptr;
		if (Friend && H.bOurs && H.Deal != ETCDeal::Aid)
		{
			float Up = C.Share;
			if (H.Deal == ETCDeal::Gift)
			{
				float Worth = 0.f;
				for (int32 i = 0; i < 8; ++i) Worth += Load.V[i] * UTCCommand::Price(ETCRes(i), false, Friend);
				Up = FMath::Clamp(Worth / 45.f, 1.f, 25.f) * (Friend->Type == ETCOfficeType::Struggling ? 1.6f : 1.f);
			}
			Friend->Relation = FMath::Min(100.f, Friend->Relation + Up);
		}
	}
	const FString What = TC::Goods(Load);
	if (H.bOurs)
	{
		if (H.bFetch) GS->Alert(ETCAlert::Radio, FString::Printf(TEXT("Loaded %s at %s. Our people are on the way home."), *What, *T->OfficeName), C.Car->GetActorLocation());
		else if (T->IsHQ()) GS->Alert(ETCAlert::Good, FString::Printf(TEXT("The transport from %s is here: %s."), *F->OfficeName, *What), C.Car->GetActorLocation());
		else GS->Alert(ETCAlert::Good, FString::Printf(TEXT("%s has received %s.%s"), *T->OfficeName, *What, Pay > 0.f ? *FString::Printf(TEXT(" They paid %s."), *TC::Num(Pay)) : H.Deal == ETCDeal::Gift ? TEXT(" They will not forget it.") : TEXT("")), C.Car->GetActorLocation());
	}
	if (!H.bFetch) ++GS->HaulsDone;
	if (H.bOurs) TCAwards::GiveAll(this, TEXT("Haul"));
}

void UTCConvoys::Undo(FTCHaul& H, FTCHaulCar& C, bool bGoods)
{
	if (C.bPaid) return;
	C.bPaid = true;
	ATCOffice *Giver = Of(H.Giver()), *Getter = Of(H.Receiver());
	if (H.Price > 0.f) { Getter->Stock[ETCRes::Money] += H.Price * C.Share; Getter->Book(ETCMoney::Buying, H.Price * C.Share); }
	if (bGoods) { if (Giver->IsHQ()) Giver->Gain(H.Load.Share(C.Share)); else Giver->Stock.Add(H.Load.Share(C.Share)); }
}

void UTCConvoys::Scratch(FTCHaul& H, FTCHaulCar& C)
{
	Undo(H, C, true);
	Dismiss(Of(H.From), C);
	if (IsValid(C.Car)) { C.Car->SetCargo(FTCStock()); if (C.Car->Haul == H.Id) C.Car->Haul = 0; }
	C.Step = ETCHaulStep::Done;
}

void UTCConvoys::TurnBack(FTCHaul& H, FTCHaulCar& C)
{
	// what is on board comes home with them; what they wanted to fetch stays where it is
	Undo(H, C, H.bFetch);
	C.Step = ETCHaulStep::Back;
	C.T = 0.f;
	C.Act = 0;
	if (!Cast<ATCCharacter>(C.Car->Seats[0])) C.Car->AutoTo(C.Home, 480.f);
}

void UTCConvoys::ComeHome(FTCHaul& H, FTCHaulCar& C)
{
	ATCGameState* GS = State();
	ATCOffice* F = Of(H.From);
	ATCVehicle* V = C.Car;
	const FTCStock Load = V->Cargo;
	if (Load.Bulk() >= .5f)
	{
		if (F->IsHQ()) F->Gain(Load);
		else F->Stock.Add(Load);
		V->SetCargo(FTCStock());
		if (H.bFetch) ++GS->HaulsDone;
	}
	UE_LOG(LogTC, Display, TEXT("ROAD day %d %.1f h: transport %d home, %s, condition %.0f%%, crew %d"), GS->Day(), GS->HourOfDay(), H.Id, V->Def->Name, V->HpPct * 100, C.Crew.Num());
	Dismiss(F, C);
	V->Haul = 0;
	V->bAuto = false;
	C.Step = ETCHaulStep::Done;
	if (!Watched(V->GetActorLocation(), 20000.0)) V->Settle(C.Home, C.HomeYaw);
	if (H.bOurs && F->IsHQ())
	{
		const FString N = Of(H.To)->OfficeName;
		if (Load.Bulk() >= .5f) GS->Alert(ETCAlert::Good, FString::Printf(TEXT("The %s is back from %s with %s."), V->Def->Name, *N, *TC::Goods(Load)), V->GetActorLocation());
		else GS->Alert(ETCAlert::Info, FString::Printf(TEXT("The %s is back from %s. Crew and vehicle are ready for the next run."), V->Def->Name, *N), V->GetActorLocation());
	}
}

/** The crew gets out and goes back to its life. */
void UTCConvoys::Dismiss(ATCOffice* O, FTCHaulCar& C)
{
	for (int32 Id : C.Crew)
	{
		FTCPerson* P = O->Person(Id);
		ATCNpc* N = O->Actor(Id);
		if (P) { P->bRoad = false; P->Order = ETCTask::Idle; P->Food = FMath::Max(P->Food, 30.f); P->Water = FMath::Max(P->Water, 30.f); }
		if (!N) continue;
		if (N->Vehicle) N->Vehicle->Leave(N);
		if (N->bDead) continue;
		if (O->IsHQ() || O->bActive) N->OrderFree();
		else Strays.Add(N);                                              // nobody is there to see them: they walk in and are gone
	}
	C.Crew.Reset();
}

/** Part of the load can be saved by whoever comes along. */
void UTCConvoys::DropLoad(ATCVehicle* V)
{
	const FTCStock S = V->Cargo;
	V->SetCargo(FTCStock());
	const UTCTerrain* T = UTCTerrain::Get(this);
	if (S.Bulk() < 1.f || !T) return;
	int32 k = 0;
	const float A0 = FMath::FRand() * 6.283f;
	for (int32 i = 0; i < 8; ++i)
	{
		if (S.V[i] < 1.f) continue;
		// big loads break up into several crates
		const int32 N = FMath::Clamp(FMath::CeilToInt32(S.V[i] / 180.f), 1, 3);
		for (int32 j = 0; j < N; ++j, ++k)
		{
			const float A = A0 + k * 1.1f, D = V->Def->Box.X * 50.f + TC::Rnd(160, 420);
			const FVector P = V->GetActorLocation() + FVector(FMath::Cos(A), FMath::Sin(A), 0) * D;
			ATCLoot* L = GetWorld()->SpawnActor<ATCLoot>(T->Ground(P.X, P.Y, 2), FRotator(0, TC::Rnd(0, 360), 0));
			L->Look = i == int32(ETCRes::Ammo) ? 1 : i == int32(ETCRes::Water) ? 2 : i == int32(ETCRes::Medicine) ? 3 : 0;
			L->Content.V[i] = FMath::Max(1.f, FMath::RoundToFloat(S.V[i] / N * TC::Rnd(.55f, .8f)));
			L->OnRep_Look();
		}
	}
}

void UTCConvoys::Lose(FTCHaul& H, FTCHaulCar& C, bool bWreck)
{
	ATCGameState* GS = State();
	ATCOffice *F = Of(H.From), *T = Of(H.To);
	ATCVehicle* V = IsValid(C.Car) ? C.Car.Get() : nullptr;
	const FString Car = V && V->Def ? V->Def->Name : TEXT("vehicle");
	const FVector At = V ? V->GetActorLocation() : FVector(H.At);
	const FTCStock Load = V ? V->Cargo : FTCStock();
	const bool bLoaded = Load.Bulk() >= 1.f, bWasPaid = C.bPaid;
	UE_LOG(LogTC, Display, TEXT("ROAD day %d %.1f h: transport %d %s, %s on the way %s, %.0f%% of the way, %d Trollge near, crew %d"), GS->Day(), GS->HourOfDay(), H.Id, bWreck ? TEXT("destroyed") : TEXT("abandoned"), *Car, C.Step == ETCHaulStep::Back ? TEXT("back") : TEXT("out"), H.Progress * 100, GS->Trolls->CountNear(At, 5000.f, true), C.Crew.Num());
	if (GS->Trolls->CountNear(At, 6000.f, true) > 0) Warn(At, H.bOurs || H.From == 0 || H.To == 0 || F->bKnown || T->bKnown);
	if (V && bWreck) DropLoad(V);
	Undo(H, C, H.bFetch);                                                // nobody pays for what never arrives
	Dismiss(F, C);
	if (V) { V->Haul = 0; if (!bWreck && V->Base > 0) V->Base = -1; }        // whoever finds it may keep it
	C.bLost = true;
	C.Step = ETCHaulStep::Done;
	++H.Lost;
	++GS->HaulsLost;
	if (bWreck && H.To == 0 && F != Of(0)) F->Relation = FMath::Max(0.f, F->Relation - 3.f);
	const FString Rest = bLoaded && bWreck ? TEXT(" Part of the load is still lying there.") : TEXT("");
	if (!bWreck) return;
	if (H.bOurs)
	{
		if (H.From == 0) GS->Alert(ETCAlert::Danger, FString::Printf(TEXT("We lost the %s on the road %s %s%s.%s"), *Car, C.bPaid && bWasPaid ? TEXT("back from") : TEXT("to"), *T->OfficeName, bLoaded ? *FString::Printf(TEXT(" with %s"), *TC::Goods(Load)) : TEXT(""), *Rest), At);
		else GS->Alert(ETCAlert::Danger, FString::Printf(TEXT("The %s from %s did not make it.%s%s"), *Car, *F->OfficeName, H.Price > 0.f && !bWasPaid ? TEXT(" You do not pay for what never arrived.") : TEXT(""), *Rest), At);
	}
	else if (F->bKnown || T->bKnown) GS->Alert(ETCAlert::Radio, FString::Printf(TEXT("%s has lost a %s on the road to %s.%s"), F->bKnown ? *F->OfficeName : TEXT("An unknown office"), *Car, T->bKnown ? *T->OfficeName : TEXT("somewhere"), *Rest), At);
}

/** Survivors without a home stay with us, and so does what they came in. */
void UTCConvoys::Adopt(FTCHaul& H, FTCHaulCar& C)
{
	ATCGameState* GS = State();
	ATCOffice *F = Of(H.From), *Hq = Of(0);
	ATCVehicle* V = C.Car;
	int32 N = 0;
	for (int32 Id : C.Crew)
	{
		FTCPerson* P = F->Person(Id);
		ATCNpc* A = F->Actor(Id);
		if (!P || !A || A->bDead) continue;
		FTCPerson Q = *P;
		if (A->Vehicle) A->Vehicle->Leave(A);
		F->People.RemoveAll([Id](const FTCPerson& X) { return X.Id == Id; });
		F->Actors.Remove(Id);
		Q.Id = Hq->AddPerson(Q.Role, false);
		Q.bRoad = false;
		Q.Order = ETCTask::Idle;
		FTCPerson* M = Hq->Person(Q.Id);
		*M = Q;
		A->Init(Hq, *M);
		Hq->Actors.Add(Q.Id, A);
		A->OrderFree();
		A->Say(TEXT("There is nothing left to go back to. Is there room for us?"), 6.f);
		++N;
	}
	C.Crew.Reset();
	Hq->Gain(V->Cargo);
	V->SetCargo(FTCStock());
	V->Haul = 0;
	V->Base = 0;
	C.Step = ETCHaulStep::Done;
	GS->Alert(ETCAlert::Good, FString::Printf(TEXT("%d survivor%s of %s reached us in their %s. They stay."), N, N == 1 ? TEXT("") : TEXT("s"), *F->OfficeName, V->Def->Name), V->GetActorLocation());
}

void UTCConvoys::Cancel(int32 Id)
{
	ATCGameState* GS = State();
	FTCHaul* H = GS ? GS->Haul(Id) : nullptr;
	if (!H || H->Step == ETCHaulStep::Done) return;
	H->bCalledOff = true;
	UE_LOG(LogTC, Display, TEXT("ROAD day %d %.1f h: transport %d called off after %.1f h, %s"), GS->Day(), GS->HourOfDay(), H->Id, H->Waited, *H->Note);
	for (FTCHaulCar& C : H->List)
	{
		if (C.Step == ETCHaulStep::Out && IsValid(C.Car)) { TurnBack(*H, C); continue; }
		if (C.Step == ETCHaulStep::Wait || C.Step == ETCHaulStep::Board) Scratch(*H, C);
	}
	H->Note = TEXT("called off");
	Sum(*H);
}

void UTCConvoys::GoNow(int32 Id)
{
	ATCGameState* GS = State();
	if (FTCHaul* H = GS ? GS->Haul(Id) : nullptr) { H->bBold = true; H->Look = 0.f; }
}

// ================================================================== when time jumps
void UTCConvoys::Skip(float Sec)
{
	ATCGameState* GS = State();
	for (FTCHaul& H : GS->Hauls)
	{
		H.Waited += Sec * GS->HoursPerSecond();
		for (FTCHaulCar& C : H.List)
		{
			if (!IsValid(C.Car) || C.Car->Hp <= 0.f || !Of(H.From) || !Of(H.To)) continue;
			float Left = Sec;
			if (C.Step == ETCHaulStep::Board) { Man(Of(H.From), C); if (C.Crew.Num() == 0) continue; SetOff(H, C); Left -= 20.f; }
			if (Cast<ATCCharacter>(C.Car->Seats[0]) || !Cast<ATCNpc>(C.Car->Seats[0])) continue;
			if (C.Step == ETCHaulStep::Out && Left > 0.f)
			{
				Left = C.Car->Forward(Left);
				if (C.Car->bAuto) continue;
				C.Step = ETCHaulStep::Unload;
				C.Act = 9;
				C.T = 0.f;
			}
			if (C.Step == ETCHaulStep::Unload && Left > 10.f)
			{
				Man(Of(H.From), C);
				Exchange(H, C);
				C.Step = ETCHaulStep::Back;
				C.T = 0.f;
				C.Act = 0;
				C.Car->AutoTo(C.Home, 480.f);
				Left -= 10.f;
			}
			if (C.Step == ETCHaulStep::Back && Left > 0.f && C.Car->bAuto) C.Car->Forward(Left);
		}
	}
}

void UTCConvoys::Away(float H)
{
	ATCGameState* GS = State();
	if (!GS) return;
	for (int32 i = GS->Hauls.Num() - 1; i >= 0; --i)
	{
		FTCHaul& Q = GS->Hauls[i];
		if (Q.Step == ETCHaulStep::Done) { GS->Hauls.RemoveAt(i); continue; }
		const float Trip = Hours(this, Q.From, Q.To) * 2.f + .5f;
		if (H < Trip) continue;
		// long enough for the whole trip: it went well, or it did not
		for (FTCHaulCar& C : Q.List)
		{
			if (C.Step == ETCHaulStep::Done || !IsValid(C.Car)) continue;
			ATCOffice* F = Of(Q.From);
			if (!Q.bFetch && !C.bPaid) C.Car->SetCargo(Q.Load.Share(C.Share));
			if (FMath::FRand() < .93f || C.Step == ETCHaulStep::Wait)
			{
				Exchange(Q, C);
				if (C.Car->Cargo.Bulk() >= .5f) { if (F->IsHQ()) F->Gain(C.Car->Cargo); else F->Stock.Add(C.Car->Cargo); C.Car->SetCargo(FTCStock()); }
				Dismiss(F, C);
				C.Car->Haul = 0;
				C.Car->Settle(C.Home, C.HomeYaw);
				C.Step = ETCHaulStep::Done;
			}
			else { Lose(Q, C, true); C.Car->Destroy(); }
		}
		GS->Hauls.RemoveAt(i);
	}
}

void UTCConvoys::Restore()
{
	ATCGameState* GS = State();
	if (!GS) return;
	TSet<TPair<int32, int32>> Out;
	for (int32 i = GS->Hauls.Num() - 1; i >= 0; --i)
	{
		FTCHaul& H = GS->Hauls[i];
		NextHaul = FMath::Max(NextHaul, H.Id + 1);
		H.Way = float(Way(H.From, H.To).Length);
		bool bWait = true;
		for (const FTCHaulCar& C : H.List) bWait &= C.Step <= ETCHaulStep::Board;
		for (FTCHaulCar& C : H.List)
		{
			if (C.Step == ETCHaulStep::Done) continue;
			if (C.Step <= ETCHaulStep::Board && !bWait) { C.Crew.Reset(); Scratch(H, C); continue; }      // the others are gone already
			if (!IsValid(C.Car)) { Undo(H, C, C.Step <= ETCHaulStep::Board || H.bFetch); C.Step = ETCHaulStep::Done; C.bLost = true; continue; }
			C.Car->Haul = H.Id;
			C.HpWas = C.Car->HpPct;
			if (C.Step <= ETCHaulStep::Board) { C.Step = ETCHaulStep::Wait; C.Crew.Reset(); }
			else
			{
				if (C.Step == ETCHaulStep::Unload) C.Step = C.bPaid ? ETCHaulStep::Back : ETCHaulStep::Out;
				for (int32 Id : C.Crew) Out.Add({H.From, Id});
				Man(Of(H.From), C);
				if (C.Crew.Num()) C.Car->AutoTo(C.Step == ETCHaulStep::Out ? C.Goal : C.Home, 480.f);
			}
		}
		if (bWait) H.Step = ETCHaulStep::Wait;
	}
	for (ATCOffice* O : GS->Offices) if (O) for (FTCPerson& P : O->People) if (P.bRoad && !Out.Contains({O->Index, P.Id})) { P.bRoad = false; P.Order = ETCTask::Idle; }
}

// ================================================================== the other offices
TArray<FName> UTCConvoys::Fleet(const ATCOffice* O)
{
	if (O->IsHQ() || O->Stats.Pop <= 0) return {};
	switch (O->Type)
	{
	case ETCOfficeType::Military: return {TEXT("Truck"), TEXT("Humvee")};
	case ETCOfficeType::Struggling: return {TEXT("Pickup")};
	case ETCOfficeType::Bustling:
		if (O->Specialty == TEXT("Trade")) return {TEXT("Truck"), TEXT("Truck"), TEXT("Pickup")};
		if (O->Specialty == TEXT("Medical")) return {TEXT("Ambulance"), TEXT("Pickup"), TEXT("Pickup")};
		return {TEXT("Truck"), TEXT("Pickup")};
	default: return {};
	}
}

void UTCConvoys::Restock(bool bFirst)
{
	ATCGameState* GS = State();
	const UTCTerrain* T = UTCTerrain::Get(this);
	if (!T) return;
	for (ATCOffice* O : GS->Offices)
	{
		if (!O || O->IsHQ()) continue;
		TArray<FName> Want = Fleet(O);
		for (TActorIterator<ATCVehicle> It(GetWorld()); It; ++It) if (It->Base == O->Index && It->Hp > 0.f) Want.RemoveSingle(It->Id);
		for (const FName& Id : Want)
		{
			const FTCVehicleDef* D = TCCat::Vehicle(Id);
			if (!D) continue;
			if (!bFirst)
			{
				// a lost one is replaced when they can afford it, and not on the same day
				if (O->Stock[ETCRes::Money] < D->Money * .6f || FMath::FRand() > .10f) continue;
				O->Stock[ETCRes::Money] -= D->Money * .5f;
			}
			for (int32 i = 0; i < 8; ++i)
			{
				const FVector W = O->ToWorld(FVector((i % 2 ? -1.0 : 1.0) * (1500.0 + (i / 2) * 560.0), O->Plan.Bounds.Max.Y * 400.0 + 620.0 + D->Box.X * 50.0, 0));
				const FVector P = T->Ground(W.X, W.Y);
				if (!Free(P, *D, nullptr) || (!bFirst && Watched(P, 20000.0))) continue;
				if (ATCVehicle* V = ATCVehicle::Spawn(GetWorld(), Id, P, 90.f)) V->Base = O->Index;
				break;
			}
		}
	}
}

/** Things break, spoil and burn. That is what fills the roads on some days, and leaves them empty on others. */
void UTCConvoys::Mishap(int32 Office, ETCRes What)
{
	ATCGameState* GS = State();
	TArray<ATCOffice*> L;
	for (ATCOffice* O : GS->Offices) if (O && !O->IsHQ() && O->Stats.Pop > 0 && (Office == INDEX_NONE || O->Index == Office)) L.Add(O);
	if (L.Num() == 0) return;
	ATCOffice* O = L[FMath::RandRange(0, L.Num() - 1)];
	static const struct { ETCRes R; const TCHAR* Text; } K[] = {
		{ETCRes::Water, TEXT("a water main burst, the tanks are almost empty")}, {ETCRes::Water, TEXT("ink got into the tanks, the water had to be thrown away")},
		{ETCRes::Food, TEXT("the cold store failed, most of the food is spoiled")}, {ETCRes::Food, TEXT("a fire in the kitchen reached the pantry")},
		{ETCRes::Medicine, TEXT("half the building is ill, the medicine is running out")}, {ETCRes::Materials, TEXT("part of the roof came down, they need materials for repairs")},
		{ETCRes::Ammo, TEXT("they fought all night and are out of ammunition")}};
	constexpr int32 Kinds = UE_ARRAY_COUNT(K);
	int32 I = FMath::RandRange(0, Kinds - 1);
	if (What != ETCRes::Count) for (I = 0; I < Kinds - 1 && K[I].R != What; ++I) {}
	const float Was = O->Stock[K[I].R];
	O->Stock[K[I].R] *= TC::Rnd(.02f, .12f);
	UE_LOG(LogTC, Display, TEXT("ROAD day %d %.1f h: mishap in office %d, %s %.0f -> %.0f, short of %.0f"), GS->Day(), GS->HourOfDay(), O->Index, TC::ResName(K[I].R), Was, O->Stock[K[I].R], O->Lack(K[I].R));
	if (O->bKnown) GS->Alert(ETCAlert::Radio, FString::Printf(TEXT("%s reports: %s."), *O->OfficeName, K[I].Text), O->GetActorLocation());
}

/** Whoever runs short asks the others, the closest one with something to spare sends a transport. */
void UTCConvoys::Barter()
{
	ATCGameState* GS = State();
	int32 Under = 0;
	for (const FTCHaul& H : GS->Hauls) Under += !H.bOurs && H.Step != ETCHaulStep::Done;
	TArray<int32> Turn;
	for (int32 i = 1; i < GS->Offices.Num(); ++i) Turn.Add(i);
	for (int32 i = Turn.Num() - 1; i > 0; --i) Turn.Swap(i, FMath::RandRange(0, i));
	for (int32 B : Turn)
	{
		ATCOffice* O = Of(B);
		if (!O || O->Stats.Pop <= 0 || O->bAlarm) continue;
		for (ETCRes R : {ETCRes::Water, ETCRes::Food, ETCRes::Medicine, ETCRes::Ammo, ETCRes::Materials})
		{
			const float Lack = O->Lack(R);
			if (Lack < 10.f || Under >= 12) continue;
			if (GS->Hauls.ContainsByPredicate([&](const FTCHaul& H) { return H.Step != ETCHaulStep::Done && H.Receiver() == B && H.Load[R] > 0.f && H.Step <= ETCHaulStep::Unload; })) continue;
			ATCOffice* Best = nullptr;
			float Amount = 0.f;
			double Close = 1e18;
			for (int32 A : Turn)
			{
				ATCOffice* S = Of(A);
				if (!S || S == O || S->Stats.Pop < 12 || S->bAlarm) continue;
				const float Can = FMath::Min3(Lack, S->Spare(R) * .6f, Room(this, A));
				if (Can < FMath::Min(Lack * .35f, 40.f)) continue;
				const double D = Way(A, B).Length * (1.0 + .5 * (1.0 - Can / Lack));
				if (D < Close) { Close = D; Best = S; Amount = FMath::RoundToFloat(Can); }
			}
			if (Best)
			{
				FTCStock G;
				G[R] = Amount;
				const float Price = FMath::Min(O->Stock[ETCRes::Money] * .5f, Amount * UTCCommand::Price(R, false, nullptr));
				FString Say;
				if (Order(Best->Index, B, G, Price, Price > 1.f ? ETCDeal::Trade : ETCDeal::Aid, false, Say)) ++Under;
			}
			else if (O->bKnown && (R == ETCRes::Food || R == ETCRes::Water || R == ETCRes::Medicine) && Pleas.FindRef(B) < GS->Hours)
			{
				Pleas.Add(B, GS->Hours + 26.f);
				GS->Alert(ETCAlert::Radio, FString::Printf(TEXT("%s is running out of %s and nobody near them can help. A supply transport from us would not be forgotten."), *O->OfficeName, *O->Shortages()), O->GetActorLocation());
			}
		}
	}
}

void UTCConvoys::SlowTick(float Dt)
{
	ATCGameState* GS = State();
	const float H = Dt * GS->HoursPerSecond();
	// the first vehicles, as soon as every building stands
	if (!bFleets)
	{
		for (const ATCOffice* O : GS->Offices) if (O && O->Plan.Entrances.Num() == 0) return;
		bFleets = true;
		Restock(true);
	}
	if (GS->Day() != DayWas)
	{
		// no day is like the other: on some nothing happens at all, on others everybody needs something
		const bool bFirst = DayWas < 0;
		DayWas = GS->Day();
		float K = FMath::FRand();
		if (!bFirst && Busy <= 0.f && K < .18f) K = .5f;                   // but not two empty ones in a row
		Busy = K < .18f ? 0.f : K < .45f ? 1.5f : K < .78f ? 4.f : 8.f;
	}
	if (Busy > 0.f && FMath::FRand() < Busy / 24.f * H) Mishap();
	BarterWait -= H;
	if (BarterWait <= 0.f) { BarterWait = TC::Rnd(.3f, .8f); Barter(); }
	StockWait -= H;
	if (StockWait <= 0.f) { StockWait = 4.f; Restock(false); }
	// ---- the state of our roads, one after the other
	if (GS->RoadRisk.Num() != GS->Offices.Num()) GS->RoadRisk.Init(0, GS->Offices.Num());
	for (int32 k = 0; k < 4 && GS->Offices.Num() > 1; ++k)
	{
		RiskAt = RiskAt % (GS->Offices.Num() - 1) + 1;
		const uint8 N = uint8(FMath::Min(250, Danger(0, RiskAt, false)));
		if (GS->RoadRisk[RiskAt] != N) GS->RoadRisk[RiskAt] = N;
	}
	Warnings.RemoveAll([GS](const FWarning& Q) { return GS->Hours > Q.Until; });
	// ---- people who walk home from a wreck, out of sight
	for (int32 i = Strays.Num() - 1; i >= 0; --i)
	{
		ATCNpc* N = Strays[i].Get();
		if (N && !N->bDead && N->Home && !N->Home->bActive && Watched(N->GetActorLocation(), 16000.0)) continue;
		if (N && !N->bDead && N->Home && !N->Home->bActive) { N->Home->Actors.Remove(N->PersonId); N->Destroy(); }
		Strays.RemoveAtSwap(i);
	}
	// ---- vehicles that Directors move around
	for (TActorIterator<ATCVehicle> It(GetWorld()); It; ++It)
	{
		ATCVehicle* V = *It;
		if (V->Hp <= 0.f || !V->Def || V->Haul) continue;
		const bool bDirector = V->Seats.Num() && Cast<ATCCharacter>(V->Seats[0]);
		if (V->Cargo.Bulk() >= 1.f && V->Speed() < 100.f && GS->HQ()->Owns(V->GetActorLocation()) && V->Base <= 0)
		{
			GS->Alert(ETCAlert::Good, FString::Printf(TEXT("The stores took in %s from the %s."), *TC::Goods(V->Cargo), V->Def->Name), V->GetActorLocation());
			GS->HQ()->Gain(V->Cargo);
			V->SetCargo(FTCStock());
		}
		if (V->Base == 0 || !bDirector) { if (V->Base > 0 && Of(V->Base) && Of(V->Base)->Stats.Pop <= 0) V->Base = -1; continue; }
		ATCOffice* O = Of(V->Base);
		if (!O || O->Stats.Pop <= 0) { V->Base = 0; GS->Alert(ETCAlert::Info, FString::Printf(TEXT("Nobody misses this %s any more. It is ours now."), V->Def->Name)); }
		else if (FVector::DistSquared2D(V->GetActorLocation(), O->GetActorLocation()) > FMath::Square(16000.0))
		{
			V->Base = 0;
			O->Relation = FMath::Max(0.f, O->Relation - 18.f);
			GS->Alert(ETCAlert::Radio, FString::Printf(TEXT("%s: Is that our %s you are driving off with? We thought we were friends."), *O->OfficeName, V->Def->Name));
		}
	}
}
