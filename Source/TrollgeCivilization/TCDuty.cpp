#include "TCDuty.h"
#include "TCFun.h"
#include "TCProfile.h"
#include "TrollgeCivilization.h"
#include "NavigationData.h"
#include "NavigationSystem.h"
#include "TCBuildable.h"
#include "TCCatalog.h"
#include "TCCharacter.h"
#include "TCCommand.h"
#include "TCFx.h"
#include "TCGameState.h"
#include "TCNpc.h"
#include "TCOffice.h"
#include "TCPlayerController.h"
#include "TCSeat.h"
#include "TCStyle.h"
#include "TCTrollge.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerState.h"
#include "Net/UnrealNetwork.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	const TCHAR* const DutyDesk = TEXT("Duty/SM_Duty_Desk");
	const TCHAR* const DutyShelf = TEXT("Duty/SM_Duty_Shelf");
	const TCHAR* const DutyTables[] = {TEXT("Furniture/SM_Fur_ConferenceTable"), TEXT("Furniture/SM_Fur_ConferenceTableLong")};
	const TCHAR* const DutyBottle = TEXT("Furniture/SM_Fur_Extinguisher");

	bool DutySame(const TCHAR* A, const TCHAR* B) { return A && FCString::Strcmp(A, B) == 0; }
	FString DutyName(const ATCCharacter* C) { return C && C->GetPlayerState() ? C->GetPlayerState()->GetPlayerName() : FString(); }
	FString DutyFloor(int32 F) { return F < 0 ? FString::Printf(TEXT("basement %d"), -F) : F == 0 ? FString(TEXT("the ground floor")) : FString(TEXT("the upper floor")); }
	/** How often before there is a trophy for it. */
	int32 DutyFirst(ETCDeed D) { return D == ETCDeed::Work ? 20 : D == ETCDeed::Radio ? 8 : D == ETCDeed::Listen ? 3 : 1; }
	/** Which of the twelve places on the shelf: 4 across, bottom row first. */
	const int32 DutySlot[] = {5, 8, 9, 6, 4, 10, 7, 1, 2, 11};

	/** Where somebody passes a box, in its own space; negative = not at all. */
	double DutyRay(const FVector& O, const FVector& D, const FVector& Lo, const FVector& Hi, double Far)
	{
		double In = 0.0, Out = Far;
		for (int32 k = 0; k < 3; ++k)
		{
			if (FMath::Abs(D[k]) < 1e-6) { if (O[k] < Lo[k] || O[k] > Hi[k]) return -1.0; continue; }
			double A = (Lo[k] - O[k]) / D[k], B = (Hi[k] - O[k]) / D[k];
			if (A > B) Swap(A, B);
			In = FMath::Max(In, A);
			Out = FMath::Min(Out, B);
			if (In > Out) return -1.0;
		}
		return In;
	}
	/** The door of a room, and the way out of it. */
	bool DutyDoor(const ATCOffice* O, int32 Room, FVector& P, FVector& Way)
	{
		const FTCRoom* R = O->Rooms.FindByPredicate([Room](const FTCRoom& Q) { return Q.Id == Room; });
		if (!R) return false;
		for (const FTCDoorDef& D : O->Plan.Doors)
		{
			int32 F, X, Y, Dir;
			TCPlan::Unpack(D.Edge, F, X, Y, Dir);
			if (F != R->Floor) continue;
			const bool bA = R->Contains(X, Y), bB = R->Contains(X + (Dir == 0), Y + (Dir == 1));
			if (bA == bB) continue;
			P = D.P;
			Way = (Dir == 0 ? FVector(1, 0, 0) : FVector(0, 1, 0)) * (bA ? 1.0 : -1.0);
			return true;
		}
		return false;
	}
}

// ================================================================== words and places
namespace TCDuty
{
	const TCHAR* ThemeName(ETCTheme T)
	{
		static const TCHAR* const N[] = {TEXT("nothing in particular"), TEXT("Money"), TEXT("Research"), TEXT("Defense"), TEXT("Morale"), TEXT("Upkeep")};
		return N[FMath::Min(int32(T), 5)];
	}
	FString ThemeGain(ETCTheme T, float P)
	{
		switch (T)
		{
		case ETCTheme::Money: return FString::Printf(TEXT("+%.0f %% income"), 45.f * P);
		case ETCTheme::Research: return FString::Printf(TEXT("+%.0f %% research"), 35.f * P);
		case ETCTheme::Defense: return FString::Printf(TEXT("guards and soldiers: +%.0f %% damage, %.0f %% less hurt"), 25.f * P, 20.f * P);
		case ETCTheme::Morale: return FString::Printf(TEXT("+%.1f sanity an hour for everybody"), 1.8f * P);
		case ETCTheme::Upkeep: return FString::Printf(TEXT("+%.0f %% building, repairs and materials"), 60.f * P);
		default: return FString();
		}
	}
	const TCHAR* TroubleName(ETCTrouble T)
	{
		static const TCHAR* const N[] = {TEXT("Fire"), TEXT("Burst pipe"), TEXT("Burning fuse box")};
		return N[FMath::Min(int32(T), 2)];
	}
	const TCHAR* DeedName(ETCDeed D)
	{
		static const TCHAR* const N[] = {TEXT("Raids survived"), TEXT("Missions led to success"), TEXT("Ruins that are lived in again"), TEXT("Tangled ones brought down"), TEXT("Trollge caught alive"), TEXT("Fires, floods and sparks dealt with"), TEXT("Lives saved"), TEXT("Pieces of work done at the desk and in the lab"), TEXT("Problems solved"), TEXT("Voices found on the radio")};
		return N[FMath::Min(int32(D), 9)];
	}
	const TCHAR* DeedMesh(ETCDeed D)
	{
		static const TCHAR* const N[] = {TEXT("Duty/SM_Tro_Raid"), TEXT("Duty/SM_Tro_Mission"), TEXT("Duty/SM_Tro_Reclaim"), TEXT("Duty/SM_Tro_Tangled"), TEXT("Duty/SM_Tro_Capture"), TEXT("Duty/SM_Tro_Fix"), TEXT("Duty/SM_Tro_Medic"), TEXT("Duty/SM_Tro_Work"), TEXT("Duty/SM_Tro_Listen"), TEXT("Duty/SM_Tro_Radio")};
		return N[FMath::Min(int32(D), 9)];
	}

	float Focus(const UObject* Ctx, ETCTheme T)
	{
		const ATCGameState* GS = ATCGameState::Get(Ctx);
		return GS && GS->Today.Theme == T && T != ETCTheme::None && GS->Hours < GS->Today.Until ? GS->Today.Power : 0.f;
	}

	const FTCDirector* Find(const ATCGameState* GS, const FString& Name)
	{
		return GS && !Name.IsEmpty() ? GS->Directors.FindByPredicate([&](const FTCDirector& D) { return D.Name == Name; }) : nullptr;
	}

	const ETCRole Team[5] = {ETCRole::Manager, ETCRole::MilitaryDirector, ETCRole::Researcher, ETCRole::Counselor, ETCRole::Engineer};

	void BestTeam(const TArray<FTCPerson>& All, const FTCPerson* Out[10], TFunctionRef<bool(const FTCPerson&)> May)
	{
		auto Fit = [](const FTCPerson* P) { return P ? P->Sanity + P->Energy : -1.f; };
		for (int32 k = 0; k < 5; ++k)
		{
			const FTCPerson*& A = Out[k * 2];
			const FTCPerson*& B = Out[k * 2 + 1];
			A = B = nullptr;
			for (const FTCPerson& P : All)
			{
				if (P.Role != Team[k] || P.Squad || P.Lab || P.bRoad || P.Order != ETCTask::Idle || P.Health < 40.f || !May(P)) continue;
				if (Fit(&P) > Fit(A)) { B = A; A = &P; }
				else if (Fit(&P) > Fit(B)) B = &P;
			}
		}
	}

	double TableHalf(const TCHAR* Mesh) { return !Mesh ? 0.0 : DutySame(Mesh, DutyTables[0]) ? 178.0 : DutySame(Mesh, DutyTables[1]) ? 380.0 : 0.0; }

	bool TableNear(const ATCOffice* O, const FVector& At, double Far, FTransform& Out, double& Half)
	{
		if (!O || !O->IsReady()) return false;
		const FTCRoom* R = O->RoomAt(At);
		double Best = Far * Far;
		bool bAny = false;
		auto Look = [&](const FVector& P, float Yaw, double H)
		{
			const double D = FVector::DistSquared2D(P, At);
			if (D > Best || FMath::Abs(P.Z - At.Z) > 260.0 || O->RoomAt(P + FVector(0, 0, 40)) != R) return;
			Best = D;
			Half = H;
			Out = FTransform(FRotator(0, Yaw, 0), P);
			bAny = true;
		};
		for (const FTCPiece& P : O->Plan.Pieces) if (const double H = TableHalf(P.Mesh); H > 0.0) Look(O->ToWorld(P.T.GetLocation()), float(P.T.Rotator().Yaw), H);
		for (TActorIterator<ATCBuildable> It(O->GetWorld()); It; ++It) if (!It->bHeld && It->Def) if (const double H = TableHalf(*It->Def->Mesh); H > 0.0) Look(It->GetActorLocation(), float(It->GetActorRotation().Yaw), H);
		return bAny;
	}

	bool BoardAt(const ATCOffice* O, const FTransform& Table, double Half, FTransform& Out)
	{
		const FTCRoom* R = O->RoomAt(O->ToWorld(Table.GetLocation() + FVector(0, 0, 40)));
		if (!R) return false;
		const FBox2D In(FVector2D(R->X * 400.0 + 62.0, R->Y * 400.0 + 62.0), FVector2D((R->X + R->W) * 400.0 - 62.0, (R->Y + R->H) * 400.0 - 62.0));
		for (int32 k = 0; k < 6; ++k)
		{
			const double Off = Half + 122.0 - (k / 2) * 22.0;
			Out = FTransform(FRotator(0, k % 2 ? 0 : 180, 0), FVector(k % 2 ? -Off : Off, 0, 0)) * Table;
			const FVector At = Out.GetLocation();
			if (!In.IsInside(FVector2D(At))) continue;
			bool b = true;
			for (const FTCDoorDef& D : O->Plan.Doors) if (FVector::DistSquared(D.P, At) < FMath::Square(135.0)) { b = false; break; }
			if (b) for (const FTCPiece& Q : O->Plan.Pieces)
			{
				if (!Q.Key || TableHalf(Q.Mesh) > 0.0 || Q.Kind == 0) continue;
				if (FVector::DistSquared(Q.T.GetLocation(), At) < FMath::Square(Q.Kind == 1 ? 78.0 : 62.0)) { b = false; break; }
			}
			if (b) return true;
		}
		return false;
	}

	ETCShift WorkAt(const UObject* Ctx, const FVector& Seat)
	{
		const ATCOffice* O = ATCOffice::Closest(Ctx, Seat, 14000.f);
		if (!O || !O->IsHQ() || !O->IsReady()) return ETCShift::None;
		auto Of = [](ETCSpot T, ETCRoom R)
		{
			if (T == ETCSpot::Desk) return R == ETCRoom::Meeting ? ETCShift::None : ETCShift::Desk;
			if (T == ETCSpot::Lab) return ETCShift::Lab;
			if (T == ETCSpot::Console) return R == ETCRoom::Radio ? ETCShift::Radio : ETCShift::Desk;
			return ETCShift::None;
		};
		const FVector L = O->ToLocal(Seat);
		for (const FTCSpotDef& S : O->Plan.Spots)
		{
			if (!S.Seat || FVector::DistSquared2D(S.P, L) > FMath::Square(48.0) || FMath::Abs(S.P.Z - L.Z) > 90.0) continue;
			if (const ETCShift K = Of(S.Type, S.RoomType); K != ETCShift::None) return K;
		}
		for (const FTCPiece& P : O->Plan.Pieces) if (DutySame(P.Mesh, DutyDesk) && FVector::DistSquared2D(P.T.GetLocation(), L) < FMath::Square(135.0) && FMath::Abs(P.T.GetLocation().Z - L.Z) < 90.0) return ETCShift::Desk;
		// desks that were carried somewhere else, or bought
		for (TActorIterator<ATCBuildable> It(O->GetWorld()); It; ++It)
		{
			const ATCBuildable* B = *It;
			if (B->bHeld || !B->Def || FVector::DistSquared(B->GetActorLocation(), Seat) > FMath::Square(320.0)) continue;
			const FTransform Flat(FRotator(0, B->GetActorRotation().Yaw, 0), B->GetActorLocation());
			for (const FTCKit& K : B->Kit)
			{
				if (K.Kind != 1 || FVector::DistSquared2D(Flat.TransformPosition(K.P), Seat) > FMath::Square(48.0)) continue;
				if (const ETCShift W = Of(ETCSpot(K.Type), K.Room); W != ETCShift::None) return W;
			}
			if (!B->Key && (B->Id == TEXT("Computer") || B->Id == TEXT("Fur_Cubicle") || B->Id == TEXT("Duty_Desk")) && FVector::DistSquared2D(B->GetActorLocation(), Seat) < FMath::Square(135.0)) return ETCShift::Desk;
			if (B->Key && B->Id == TEXT("Duty_Desk") && FVector::DistSquared2D(B->GetActorLocation(), Seat) < FMath::Square(135.0)) return ETCShift::Desk;
			if (!B->Key && B->Id == TEXT("Fur_RadioConsole") && FVector::DistSquared2D(B->GetActorLocation(), Seat) < FMath::Square(135.0)) return ETCShift::Radio;
		}
		return ETCShift::None;
	}

	bool OwnDesk(const ATCCharacter* C)
	{
		if (!C || !C->Sit.b) return false;
		const ATCGameState* GS = ATCGameState::Get(C);
		const ATCOffice* O = GS ? GS->HQ() : nullptr;
		const FTCDirector* D = Find(GS, DutyName(C));
		const FTCRoom* R = O && D && D->Room ? O->RoomAt(C->Sit.P + FVector(0, 0, 40)) : nullptr;
		return R && R->Id == D->Room && WorkAt(C, C->Sit.P) == ETCShift::Desk;
	}

	FTransform Cabinet(int32 Floor) { return FTransform(FRotator::ZeroRotator, FVector(408.0, -345.0, Floor * double(TC::Storey))); }

	int32 ToolAt(const ATCOffice* O, const FVector& From, const FVector& Dir, double Far)
	{
		if (!O || !O->IsHQ() || !O->IsReady()) return 0;
		const FVector A = O->ToLocal(From);
		const int32 F = O->FloorAt(From.Z);
		if (F >= O->Plan.Lowest && F <= O->Plan.Highest)
		{
			const FTransform T = Cabinet(F);
			const FVector L = T.InverseTransformPosition(A), D = T.InverseTransformVector(Dir);
			if (FMath::Abs(L.Y) < 260.0 && L.X > 0.0 && L.X < 320.0)
			{
				if (DutyRay(L, D, FVector(-2, -29, 125), FVector(20, 29, 212), FMath::Min(Far + 24.0, 300.0)) >= 0.0) return 1;
				if (DutyRay(L, D, FVector(-2, -29, 84), FVector(20, 29, 125), FMath::Min(Far + 24.0, 300.0)) >= 0.0) return 2;
			}
		}
		auto Hits = [&](const FVector& P) { return FVector::DistSquared(P, A) < 90000.0 && ((P - A) | Dir) > 0.0 && ((P - A) | Dir) < Far + 24.0 && FMath::PointDistToLine(P, Dir, A) < 27.0; };
		for (const FTCPiece& P : O->Plan.Pieces) if (P.Key && DutySame(P.Mesh, DutyBottle) && Hits(P.T.GetLocation() + FVector(0, 0, 112))) return 1;
		return 0;
	}

	bool FreeBed(const ATCCharacter* C, FVector& At)
	{
		const ATCOffice* O = ATCOffice::Closest(C, C->GetActorLocation(), 9000.f);
		if (!O || !O->IsHQ() || !O->IsReady()) return false;
		const ATCGameState* GS = ATCGameState::Get(C);
		const FVector Me = C->GetActorLocation() - FVector(0, 0, 88) + C->GetActorForwardVector() * 60.0;
		double Best = FMath::Square(215.0);
		bool bAny = false;
		auto Look = [&](const FVector& P)
		{
			const double D = FVector::DistSquared2D(P, Me);
			if (D > Best || FMath::Abs(P.Z - Me.Z) > 150.0) return;
			for (TActorIterator<ATCNpc> It(C->GetWorld()); It; ++It) if (*It != C->Carry && !It->bDead && FVector::DistSquared2D(It->GetActorLocation(), P) < 4900.0 && FMath::Abs(It->GetActorLocation().Z - P.Z) < 60.0) return;
			Best = D;
			At = P;
			bAny = true;
		};
		for (const FTCSpotDef& S : O->Plan.Spots) if (S.Type == ETCSpot::Patient) Look(O->ToWorld(S.P));
		for (TActorIterator<ATCBuildable> It(C->GetWorld()); It; ++It)
		{
			if (It->bHeld || !It->Key || FVector::DistSquared(It->GetActorLocation(), Me) > 160000.0) continue;
			const FTransform Flat(FRotator(0, It->GetActorRotation().Yaw, 0), It->GetActorLocation());
			for (const FTCKit& K : It->Kit) if (K.Kind == 1 && ETCSpot(K.Type) == ETCSpot::Patient) Look(Flat.TransformPosition(K.P));
		}
		return GS && bAny;
	}
}

// ================================================================== something is wrong
ATCTroubleSpot::ATCTroubleSpot()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	bAlwaysRelevant = true;
	SetNetUpdateFrequency(8.f);
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Root);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCanEverAffectNavigation(false);
}

void ATCTroubleSpot::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ATCTroubleSpot, Kind);
	DOREPLIFETIME(ATCTroubleSpot, Left);
	DOREPLIFETIME(ATCTroubleSpot, bOver);
}

void ATCTroubleSpot::BeginPlay()
{
	Super::BeginPlay();
	OnRep_Kind();
}

void ATCTroubleSpot::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Noise) Noise->Stop();
	Super::EndPlay(Reason);
}

FVector ATCTroubleSpot::Heart() const
{
	const FVector F = GetActorForwardVector();
	return GetActorLocation() + (Kind == ETCTrouble::Fire ? FVector(0, 0, 72) : Kind == ETCTrouble::Pipe ? F * 13.0 + FVector(0, 0, 131) : F * 13.0 + FVector(0, 0, 136));
}

FName ATCTroubleSpot::Tool() const { return Kind == ETCTrouble::Fire ? FName(TEXT("Extinguisher")) : FName(TEXT("Wrench")); }

FString ATCTroubleSpot::Where() const
{
	const ATCOffice* O = ATCOffice::Closest(this, GetActorLocation(), 20000.f);
	const FTCRoom* R = O ? O->RoomAt(GetActorLocation() + GetActorForwardVector() * 40.0 + FVector(0, 0, 40)) : nullptr;
	return R ? FString::Printf(TEXT("%s, %s"), TC::RoomName(R->Type), *DutyFloor(R->Floor)) : FString(TEXT("the office"));
}

void ATCTroubleSpot::OnRep_Kind()
{
	if (GetNetMode() == NM_DedicatedServer) return;
	if (const ATCOffice* O = Kind == ETCTrouble::Fire ? ATCOffice::Closest(this, GetActorLocation(), 20000.f) : nullptr)
	{
		const FVector L = O->ToLocal(GetActorLocation());
		for (const FTCPiece& P : O->Plan.Pieces) if (P.Key && P.Mesh && FVector::DistSquared(P.T.GetLocation(), L) < 100.0) if (const UStaticMesh* M = TCCat::Mesh(P.Mesh)) { Body = M->GetBoundingBox(); Body.Max.Z = FMath::Min(Body.Max.Z, 215.0); break; }
	}
	Mesh->SetStaticMesh(Kind == ETCTrouble::Fire ? nullptr : TCCat::Mesh(Kind == ETCTrouble::Pipe ? TEXT("Duty/SM_Duty_Pipe") : TEXT("Duty/SM_Duty_Fuse")));
	bMade = false;
}

void ATCTroubleSpot::OnRep_Over()
{
	if (!bOver || GetNetMode() == NM_DedicatedServer) return;
	UTCFx* Fx = UTCFx::Get(this);
	if (!Fx) return;
	if (Kind == ETCTrouble::Fire) for (int32 i = 0; i < 10; ++i) Fx->Smoke(Heart() + FMath::VRand() * 40.0, 120.f, 2.6f, FLinearColor(.75f, .76f, .78f), .4f);
	Fx->PlayAt(Kind == ETCTrouble::Fire ? TEXT("Cryo") : TEXT("Clink"), Heart(), .7f, Kind == ETCTrouble::Fire ? .7f : 1.f, 2600.f);
}

void ATCTroubleSpot::Work(float Share, ATCCharacter* By)
{
	if (bOver || Share <= 0.f) return;
	Need = FMath::Max(0.f, Need - Share);
	Left = uint8(FMath::CeilToInt32(FMath::Min(Need, 1.f) * 100.f));
	if (By) Hands.FindOrAdd(By) += Share;
	if (Need > 0.f) return;
	bOver = true;
	SetLifeSpan(Kind == ETCTrouble::Fire ? 1.5f : 7.f);
	OnRep_Over();
	ForceNetUpdate();
	ATCGameState* GS = ATCGameState::Get(this);
	FString Who;
	for (const auto& H : Hands)
	{
		if (!H.Key.IsValid() || H.Value < .15f) continue;
		Who += (Who.IsEmpty() ? TEXT("") : TEXT(" and ")) + DutyName(H.Key.Get());
		if (UTCDuty* D = UTCDuty::Get(this)) D->Deed(H.Key.Get(), ETCDeed::Fix);
	}
	static const TCHAR* const Did[] = {TEXT("put out the fire"), TEXT("stopped the water"), TEXT("got the lights back on")};
	GS->Alert(ETCAlert::Good, FString::Printf(TEXT("%s %s: %s."), Who.IsEmpty() ? TEXT("The engineers") : *Who, Did[FMath::Min(int32(Kind), 2)], *Where()), GetActorLocation());
	// people saw who came running
	if (ATCOffice* O = GS->HQ(); O && !Who.IsEmpty()) for (FTCPerson& P : O->People) P.Sanity = FMath::Min(100.f, P.Sanity + 2.f);
}

void ATCTroubleSpot::Tick(float Dt)
{
	Super::Tick(Dt);
	if (HasAuthority() && !bOver)
	{
		Age += Dt;
		BurnWait -= Dt;
		if (BurnWait <= 0.f)
		{
			BurnWait = .5f;
			ATCGameState* GS = ATCGameState::Get(this);
			if (Kind == ETCTrouble::Fire)
			{
				for (TActorIterator<ATCCharacter> It(GetWorld()); It; ++It)
				{
					const FVector D = It->GetActorLocation() - Heart();
					if (It->bDown || It->Vehicle || D.SizeSquared2D() > FMath::Square(95.0) || FMath::Abs(D.Z) > 150.0) continue;
					FTCHit H;
					H.Damage = 4.f;
					H.Direction = D.GetSafeNormal2D();
					H.Location = Heart();
					It->TCDamage(H);
				}
				// nobody left who came to put it out: it burns until there is nothing more to burn
				if (Age > 260.f)
				{
					if (ATCOffice* O = GS->HQ()) { O->Stats.Condition = FMath::Max(0.f, O->Stats.Condition - 7.f); O->Stock[ETCRes::Materials] = FMath::Max(0.f, O->Stock[ETCRes::Materials] - 25.f); }
					GS->Alert(ETCAlert::Warning, FString::Printf(TEXT("The fire has burnt itself out: %s. The building took damage."), *Where()), GetActorLocation());
					bOver = true;
					OnRep_Over();
					SetLifeSpan(1.5f);
					return;
				}
			}
			for (const TWeakObjectPtr<ATCNpc>& N : GS->Npcs)
			{
				if (!N.IsValid() || N->Look.Role == ETCRole::Engineer) continue;
				const FVector D = N->GetActorLocation() - GetActorLocation();
				if (D.SizeSquared2D() < FMath::Square(Kind == ETCTrouble::Fire ? 270.0 : 130.0) && FMath::Abs(D.Z) < 200.0) N->Shy(GetActorLocation(), Kind == ETCTrouble::Fire);
			}
		}
	}
	if (GetNetMode() != NM_DedicatedServer) Picture(Dt);
}

void ATCTroubleSpot::Picture(float Dt)
{
	UTCFx* Fx = UTCFx::Get(this);
	if (!Fx) return;
	if (!bMade)
	{
		bMade = true;
		if (!Glow && Kind != ETCTrouble::Pipe)
		{
			Glow = NewObject<UPointLightComponent>(this);
			Glow->SetupAttachment(Root);
			Glow->SetIntensityUnits(ELightUnits::Lumens);
			Glow->SetIntensity(0.f);
			Glow->SetSourceRadius(5.f);
			Glow->SetSpecularScale(.3f);
			Glow->SetCastShadows(true);
			Glow->SetAttenuationRadius(Kind == ETCTrouble::Fire ? 900.f : 520.f);
			Glow->SetLightColor(Kind == ETCTrouble::Fire ? FLinearColor(1.f, .42f, .12f) : FLinearColor(.55f, .75f, 1.f));
			Glow->RegisterComponent();
			Glow->SetWorldLocation(Kind == ETCTrouble::Fire ? GetActorLocation() + GetActorForwardVector() * (Body.Max.X + 34.0) + FVector(0, 0, 105) : Heart() + GetActorForwardVector() * 24.0 + FVector(0, 0, 20));
		}
		if (Kind == ETCTrouble::Pipe && !Puddle)
		{
			Puddle = NewObject<UStaticMeshComponent>(this);
			Puddle->SetCanEverAffectNavigation(false);
			Puddle->SetStaticMesh(TCCat::Mesh(TEXT("Duty/SM_Duty_Puddle")));
			Puddle->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Puddle->SetCastShadow(false);
			Puddle->SetupAttachment(Root);
			Puddle->RegisterComponent();
		}
		if (Kind != ETCTrouble::Fuse) Noise = Fx->Loop(Kind == ETCTrouble::Fire ? TEXT("Fire") : TEXT("RainLoop"), Root, Kind == ETCTrouble::Fire ? .9f : .55f, 2600.f);
	}
	Fade = FMath::FInterpConstantTo(Fade, bOver ? 0.f : 1.f, Dt, bOver ? 1.4f : .7f);
	const float Now = GetWorld()->GetTimeSeconds(), Size = Fade * (.45f + .55f * Left / 100.f);
	const FVector At = Heart(), F = GetActorForwardVector(), S(-F.Y, F.X, 0);
	if (Noise) Noise->SetVolumeMultiplier((Kind == ETCTrouble::Fire ? .9f : .55f) * Size * Fx->MasterVolume);
	if (Puddle) Puddle->SetRelativeTransform(FTransform(FRotator(0, 40, 0), FVector(78, 0, .6), FVector(FMath::Max(.02f, FMath::Min(1.f, .25f + GetGameTimeSinceCreation() * .02f)), FMath::Max(.02f, FMath::Min(1.f, .25f + GetGameTimeSinceCreation() * .02f)), 1.f)));
	if (Glow)
	{
		const float Q = Kind == ETCTrouble::Fire ? .75f + .25f * FMath::PerlinNoise1D(Now * 7.f) + .12f * FMath::Sin(Now * 23.f) : 0.f;
		if (Kind == ETCTrouble::Fire) Glow->SetIntensity(5200.f * Q * Size);
		else Glow->SetIntensity(FMath::FInterpTo(Glow->Intensity, 0.f, Dt, 16.f));
	}
	if (Size < .03f) return;
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (PC && PC->PlayerCameraManager && FVector::DistSquared(PC->PlayerCameraManager->GetCameraLocation(), At) > FMath::Square(5200.0)) return;
	// so many a second, however slow the picture is
	FxLeft = FMath::Min(FxLeft + Dt, .14f);
	if (Kind == ETCTrouble::Fire)
	{
		// along the front of the thing that burns, and out of its top
		const FTransform X(GetActorRotation(), GetActorLocation());
		const double High = Body.Max.Z;
		for (; FxLeft > 0.f; FxLeft -= .0075f)
		{
			const bool bTop = FMath::FRand() < .42f;
			const double Y = TC::Rnd(-1, 1) * TC::Rnd(.3f, 1.f) * Body.Max.Y * .9;
			FTCParticle P;
			P.P = X.TransformPosition(bTop ? FVector(TC::Rnd(-.6f, 1.f) * Body.Max.X, Y, High - TC::Rnd(0, 14)) : FVector(Body.Max.X + TC::Rnd(2, 14), Y, TC::Rnd(.06f, .8f) * High));
			P.Shape = 2; P.V = FVector(TC::Rnd(-20, 20), TC::Rnd(-20, 20), TC::Rnd(90, 215) * (.55f + .45f * Size)); P.Drag = .7f; P.Life = TC::Rnd(.38f, .85f); P.S0 = TC::Rnd(17, 34) * (.45f + .55f * Size); P.S1 = TC::Rnd(5, 15);
			P.C = FLinearColor(1.f, TC::Rnd(.13f, .33f), .02f) * TC::Rnd(3.f, 8.f);
			Fx->Add(P);
			if (FMath::FRand() < .16f) Fx->Smoke(X.TransformPosition(FVector(TC::Rnd(-.5f, 1.f) * Body.Max.X, Y, High + 42.0)), 120.f * Size, 2.6f, FLinearColor(.030f, .029f, .028f), .30f);
			if (FMath::FRand() < .10f)
			{
				FTCParticle E;                                               // an ember
				E.Shape = 0; E.P = P.P; E.V = FVector(TC::Rnd(-60, 60), TC::Rnd(-60, 60), TC::Rnd(160, 340)); E.Drag = .5f; E.Life = TC::Rnd(.6f, 1.5f); E.S0 = 2.4f; E.S1 = .4f; E.C = FLinearColor(1.f, .45f, .1f) * 12.f;
				Fx->Add(E);
			}
		}
	}
	else if (Kind == ETCTrouble::Pipe)
	{
		for (; FxLeft > 0.f; FxLeft -= .0042f)
		{
			// one strong jet that swings a little, the rest sprays wherever the crack lets it
			const bool bJet = FMath::FRand() < .6f;
			const float Sw = .22f * FMath::Sin(Now * 1.9f);
			FTCParticle P;
			P.Shape = 1; P.bAdd = false; P.P = At + F * 5.0 + FVector(0, 0, TC::Rnd(-5, 5));
			P.V = (bJet ? (F + S * (Sw + TC::Rnd(-.07f, .07f))) * TC::Rnd(235, 285) + FVector(0, 0, TC::Rnd(75, 118)) : F * TC::Rnd(70, 290) + S * TC::Rnd(-190, 190) + FVector(0, 0, TC::Rnd(-30, 230))) * (.4f + .6f * Size);
			P.Grav = 980.f; P.Life = TC::Rnd(.52f, .64f); P.S0 = bJet ? 4.2f : 2.4f; P.S1 = 1.8f; P.Len = TC::Rnd(16, 34); P.C = FLinearColor(.82f, .92f, 1.f); P.Alpha = 2.2f;
			Fx->Add(P);
			if (FMath::FRand() < .10f)
			{
				FTCParticle M;
				M.Shape = 2; M.bAdd = false; M.P = At + F * 28.0 + FMath::VRand() * 16.0; M.V = F * 110.0 + FMath::VRand() * 45.0; M.Drag = 1.2f; M.Life = .8f; M.S0 = 18; M.S1 = 95; M.C = FLinearColor(.72f, .80f, .86f); M.Alpha = .10f;
				Fx->Add(M);
			}
			if (FMath::FRand() < .30f)
			{
				// where it comes down
				FTCParticle M;
				M.Shape = 1; M.bAdd = false; M.P = GetActorLocation() + F * TC::Rnd(115, 172) + S * (Sw * 150.f + TC::Rnd(-32, 32)) + FVector(0, 0, 3); M.V = FVector(TC::Rnd(-90, 90), TC::Rnd(-90, 90), TC::Rnd(70, 190)); M.Grav = 980.f; M.Life = TC::Rnd(.14f, .3f); M.S0 = 1.3f; M.S1 = .8f; M.Len = 7.f; M.C = FLinearColor(.82f, .92f, 1.f); M.Alpha = 1.8f;
				Fx->Add(M);
			}
		}
	}
	else if ((FxWait -= Dt) <= 0.f)
	{
		FxWait = TC::Rnd(.05f, .55f);
		const FVector Q = At + F * 4.0;
		Fx->Arc(Q, Q + F * TC::Rnd(4, 26) + S * TC::Rnd(-24, 24) + FVector(0, 0, TC::Rnd(-26, 20)), FLinearColor(.62f, .80f, 1.f) * 4.f, 1.6f);
		for (int32 i = 0; i < 9; ++i)
		{
			FTCParticle P;
			P.Shape = 1; P.P = Q; P.V = F * TC::Rnd(60, 260) + S * TC::Rnd(-150, 150) + FVector(0, 0, TC::Rnd(-40, 210)); P.Grav = 800.f; P.Life = P.Max = TC::Rnd(.25f, .6f); P.S0 = 1.3f; P.S1 = .4f; P.Len = 9.f; P.C = FLinearColor(1.f, .72f, .35f) * 14.f;
			Fx->Add(P);
		}
		if (Glow) Glow->SetIntensity(TC::Rnd(900, 3200) * Size);
		if (FMath::FRand() < .25f) Fx->Smoke(Q + FVector(0, 0, 25), 60.f, 1.8f, FLinearColor(.12f, .12f, .12f), .22f);
		Fx->PlayAt(TEXT("Zap"), Q, TC::Rnd(.18f, .4f), TC::Rnd(.9f, 1.5f), 1900.f);
	}
}

// ================================================================== the server's side
UTCDuty* UTCDuty::Get(const UObject* Ctx)
{
	const UWorld* W = Ctx ? Ctx->GetWorld() : nullptr;
	return W ? W->GetSubsystem<UTCDuty>() : nullptr;
}

void UTCDuty::Tick(float Dt)
{
	Super::Tick(Dt);
	const ATCGameState* GS = GetWorld()->GetGameState<ATCGameState>();
	if (!GS || !GS->HQ()) return;
	if (GetWorld()->GetNetMode() != NM_Client) TickServer(Dt);
	if (GetWorld()->GetNetMode() != NM_DedicatedServer)
	{
		ShowWait -= Dt;
		if (ShowWait <= 0.f) { ShowWait = .5f; Show(); }
	}
}

void UTCDuty::TickServer(float Dt)
{
	Second -= Dt;
	if (Second > 0.f) return;
	Second += 1.f;
	ATCGameState* GS = GetWorld()->GetGameState<ATCGameState>();
	ATCOffice* HQ = GS->HQ();
	const float H = GS->HoursPerSecond();
	TArray<ATCCharacter*> Here;
	for (TActorIterator<ATCCharacter> It(GetWorld()); It; ++It)
	{
		ATCCharacter* C = *It;
		if (!C->GetPlayerState() || !HQ->Owns(C->GetActorLocation())) continue;
		if (!C->bDown) Here.Add(C);
		// somebody at a desk does the work of a good clerk, whatever else they do there
		if (C->Shift == ETCShift::Desk) HQ->Work[int32(ETCRole::Manager)] += H * 1.2f;
		else if (C->Shift == ETCShift::Lab) HQ->Work[int32(ETCRole::Researcher)] += H * 1.2f;
		else if (C->Shift == ETCShift::Radio) HQ->Hurry(H * .5f);
	}
	GS->Today.Haggle = FMath::Max(0.f, GS->Today.Haggle - H / 24.f);
	TickPeople(Here);
	TickTroubles(1.f, Here);
	TickBriefing(1.f);
	TickCases(1.f, Here);
	TickLater(H);
	TickFate(Here);
	Slow -= 1.f;
	if (Slow <= 0.f && HQ->IsReady())
	{
		Slow = 3.f;
		for (ATCCharacter* C : Here) Lodge(C);
	}
	// borrowed tools go back on their hooks when nothing needs them and nobody holds them
	TArray<ATCTroubleSpot*> L;
	Troubles(this, L);
	for (TActorIterator<ATCCharacter> It(GetWorld()); It; ++It)
	{
		for (int32 i = It->Bag.Num() - 1; i >= 0; --i)
		{
			const FTCWeaponDef* W = TCCat::Weapon(It->Bag[i].Id);
			if (W && W->bBorrowed && i != It->Held && !L.ContainsByPredicate([&](const ATCTroubleSpot* X) { return X->Tool() == W->Id; })) It->DropTool(W->Id);
		}
	}
}

void UTCDuty::Met(FTCPerson& P, float Hours, float Cheer)
{
	const ATCGameState* GS = GetWorld()->GetGameState<ATCGameState>();
	P.Seen = GS->Hours;
	P.Drive = FMath::Max(P.Drive, Hours);
	if (Cheer > 0.f && GS->Hours - P.Talked > 8.f)
	{
		P.Talked = GS->Hours;
		P.Sanity = FMath::Min(100.f, P.Sanity + Cheer);
	}
}

/** Being seen, and lunch together. */
void UTCDuty::TickPeople(const TArray<ATCCharacter*>& Here)
{
	ATCGameState* GS = GetWorld()->GetGameState<ATCGameState>();
	ATCOffice* HQ = GS->HQ();
	const float Now = GS->Hours, H = GS->HoursPerSecond();
	int32 N24 = 0;
	for (FTCPerson& P : HQ->People)
	{
		if (P.Seen < 0.f || P.Seen > Now) P.Seen = Now;
		P.Drive = FMath::Max(0.f, P.Drive - H);
		ATCNpc* N = HQ->Actor(P.Id);
		if (N && !N->bDead && !N->bFallen) for (ATCCharacter* C : Here)
		{
			const FVector D = N->GetActorLocation() - (C->GetActorLocation() - FVector(0, 0, 88));
			if (FMath::Abs(D.Z) > 230.0 || D.SizeSquared2D() > FMath::Square(750.0)) continue;
			const float Gone = Now - P.Seen;
			P.Seen = Now;
			P.Drive = FMath::Max(P.Drive, .8f);
			if (Gone > 6.f && D.SizeSquared2D() < FMath::Square(430.0) && !HQ->bAlarm && N->Task != ETCTask::Sleep && !N->IsBusyFighting() && FMath::FRand() < .4f)
			{
				const float Hr = GS->HourOfDay();
				static const TCHAR* const L[] = {TEXT("Director!"), TEXT("Good to see you down here, Director."), TEXT("Look who is making the rounds."), TEXT("Director. All good here."), TEXT("You came by! Nice."), TEXT("Everything runs, Director.")};
				N->Say(Hr > 5.f && Hr < 11.f && FMath::RandBool() ? FString(TEXT("Good morning, Director.")) : Gone > 40.f ? FString(TEXT("We thought you had forgotten about us.")) : FString(L[FMath::RandRange(0, UE_ARRAY_COUNT(L) - 1)]), 3.f);
			}
			// the same table
			if (C->Sit.b && N->Task == ETCTask::Eat && !N->Activity.IsNone() && D.SizeSquared2D() < FMath::Square(330.0))
			{
				P.Drive = FMath::Max(P.Drive, 9.f);
				P.Sanity = FMath::Min(100.f, P.Sanity + 9.f * H);
				C->Sanity = FMath::Min(100.f, C->Sanity + 4.f * H);
				if (FMath::FRand() < .012f) N->Say(TEXT("Eating with us? The stew tastes better already."), 4.f);
			}
		}
		if (Now - P.Seen < 24.f) ++N24;
		else if (Now - P.Seen > 48.f) P.Sanity = FMath::Max(0.f, P.Sanity - .45f * H);
	}
	const uint8 M = uint8(HQ->People.Num() ? 100 * N24 / HQ->People.Num() : 100);
	if (M < 35 && GS->Today.Met >= 35 && Here.Num() == 0) GS->Alert(ETCAlert::Warning, TEXT("People ask where the Directors are. Whoever has not seen one for two days loses heart."));
	GS->Today.Met = M;
}

void UTCDuty::Skip(float Hours)
{
	ATCOffice* HQ = GetWorld()->GetGameState<ATCGameState>()->HQ();
	if (HQ) for (FTCPerson& P : HQ->People) { if (P.Seen >= 0.f) P.Seen += Hours; P.Talked += Hours; }
	if (NextTrouble >= 0.f) NextTrouble += Hours;
	if (NextCase >= 0.f) NextCase += Hours;
}

// ------------------------------------------------------------------ what Directors did
void UTCDuty::Deed(const ATCCharacter* C, ETCDeed D, int32 N)
{
	const FString Name = DutyName(C);
	ATCGameState* GS = GetWorld()->GetGameState<ATCGameState>();
	if (Name.IsEmpty() || D >= ETCDeed::Count) return;
	FTCDirector* Q = GS->Directors.FindByPredicate([&](const FTCDirector& X) { return X.Name == Name; });
	if (!Q) { Q = &GS->Directors.AddDefaulted_GetRef(); Q->Name = Name; }
	static const TCHAR* const Award[] = {TEXT("Raids"), TEXT("Mission"), nullptr, TEXT("Tangled"), TEXT("Capture"), TEXT("Fix"), TEXT("Medic"), nullptr, TEXT("Listen"), TEXT("Radio")};
	if (Award[int32(D)]) TCAwards::Give(C, Award[int32(D)], N);
	uint16& V = Q->Deeds[int32(D)];
	const int32 Was = V;
	V = uint16(FMath::Min(60000, Was + N));
	if (Was < DutyFirst(D) && V >= DutyFirst(D))
	{
		if (ATCPlayerController* PC = C->PC()) PC->ClientReply(FString::Printf(TEXT("A new trophy stands in your office: %s."), TCDuty::DeedName(D)), 2);
	}
	GS->ForceNetUpdate();
}

void UTCDuty::DeedForAll(ETCDeed D)
{
	const ATCOffice* HQ = GetWorld()->GetGameState<ATCGameState>()->HQ();
	if (HQ) for (TActorIterator<ATCCharacter> It(GetWorld()); It; ++It) if (HQ->Owns(It->GetActorLocation())) Deed(*It, D);
}

// ------------------------------------------------------------------ shifts
FString UTCDuty::Shift(ATCCharacter* C, ETCShift Kind, int32 Streak)
{
	ATCGameState* GS = GetWorld()->GetGameState<ATCGameState>();
	ATCOffice* HQ = GS->HQ();
	if (!C || !HQ || !C->Sit.b || Kind == ETCShift::None || TCDuty::WorkAt(C, C->Sit.P) != Kind) return FString();
	float& Last = LastPiece.FindOrAdd(C);
	const float T = GetWorld()->GetTimeSeconds();
	if (T - Last < 1.1f && Last > 0.f) return FString();
	Last = T;
	const float K = (1.f + .08f * FMath::Clamp(Streak, 0, 10)) * (TCDuty::OwnDesk(C) ? 1.25f : 1.f);
	if (Kind == ETCShift::Desk)
	{
		const float M = 10.f * K * (1.f + .45f * TCDuty::Focus(this, ETCTheme::Money));
		HQ->Stock[ETCRes::Money] += M;
		HQ->Book(ETCMoney::Shifts, M);
		Deed(C, ETCDeed::Work);
		TCAwards::Give(C, TEXT("Desk"), Streak + 1, true);
		return FString::Printf(TEXT("+%.0f money"), M);
	}
	if (Kind == ETCShift::Lab)
	{
		const float R = 1.9f * K * (1.f + .35f * TCDuty::Focus(this, ETCTheme::Research)) * FMath::Max(.3f, HQ->Stats.PowerRatio);
		GS->AddResearch(R);
		Deed(C, ETCDeed::Work);
		TCAwards::Give(C, TEXT("Lab"), Streak + 1, true);
		return FString::Printf(TEXT("+%.1f research"), R);
	}
	// somebody out there answers
	Deed(C, ETCDeed::Radio);
	const UTCCommand* Cmd = UTCCommand::Get(this);
	FString Why;
	const bool bTower = Cmd && Cmd->CanRadio(Why);
	TArray<ATCOffice*> L;
	if (bTower) for (ATCOffice* O : GS->Offices) if (O && !O->IsHQ() && O->bKnown && O->Stats.Pop > 0) L.Add(O);
	const float Dice = FMath::FRand();
	if (L.Num() && Dice < .62f)
	{
		ATCOffice* O = L[FMath::RandRange(0, L.Num() - 1)];
		O->Relation = FMath::Min(100.f, O->Relation + 2.f * K);
		GS->Today.Haggle = FMath::Min(1.f, GS->Today.Haggle + .08f * K);
		static const TCHAR* const Lines[] = {TEXT("Good to hear a voice."), TEXT("Still standing over there? So are we."), TEXT("We could trade. Fair prices, for you."), TEXT("Tell your cook we said hello."), TEXT("Quiet night here. Yours?")};
		return FString::Printf(TEXT("%s: \"%s\"  They like us better, prices are %.0f %% kinder today."), *O->OfficeName, Lines[FMath::RandRange(0, UE_ARRAY_COUNT(Lines) - 1)], 14.f * GS->Today.Haggle);
	}
	if (Dice < .86f)
	{
		HQ->Hurry(1.6f * K);
		static const TCHAR* const Lines[] = {TEXT("A family in a truck heard you. The next survivors are on their way sooner."), TEXT("\"Is that real? A real office?\" They start walking."), TEXT("Two students with a toy radio. They know where to go now.")};
		return Lines[FMath::RandRange(0, UE_ARRAY_COUNT(Lines) - 1)];
	}
	C->Sanity = FMath::Min(100.f, C->Sanity + 3.f);
	return bTower ? FString(TEXT("Only an old song. You listen to the end. It helps.")) : FString(TEXT("Music, then static. With a Radio Tower on the roof other offices would hear you."));
}

// ------------------------------------------------------------------ emergencies
void UTCDuty::Troubles(const UObject* Ctx, TArray<ATCTroubleSpot*>& Out)
{
	Out.Reset();
	if (const UWorld* W = Ctx ? Ctx->GetWorld() : nullptr) for (TActorIterator<ATCTroubleSpot> It(W); It; ++It) if (!It->bOver) Out.Add(*It);
}

ATCTroubleSpot* UTCDuty::StartTrouble(ETCTrouble K, bool bNear)
{
	ATCGameState* GS = GetWorld()->GetGameState<ATCGameState>();
	ATCOffice* HQ = GS->HQ();
	if (!HQ || !HQ->IsReady()) return nullptr;
	struct FPlace { FVector P = FVector::ZeroVector; float Yaw = 0.f; double Near = 0.0; };
	TArray<FPlace> L;
	const APawn* Who = GetWorld()->GetFirstPlayerController() ? GetWorld()->GetFirstPlayerController()->GetPawn() : nullptr;
	for (const FTCPiece& P : HQ->Plan.Pieces)
	{
		if (!P.Key || !P.Mesh) continue;
		const FString M(P.Mesh);
		bool b = false;
		if (K == ETCTrouble::Fire) { for (const TCHAR* X : {TEXT("_Computer"), TEXT("_Stove"), TEXT("_ServerRack"), TEXT("_FumeHood"), TEXT("_Printer"), TEXT("_Couch"), TEXT("_Bookshelf"), TEXT("_Vending"), TEXT("_ShelfBox")}) b |= M.EndsWith(X); }
		else for (const TCHAR* X : {TEXT("_Poster"), TEXT("_Clock"), TEXT("_Extinguisher")}) b |= M.Contains(X);
		if (!b) continue;
		const FTCRoom* R = HQ->RoomAt(HQ->ToWorld(P.T.GetLocation() + P.T.GetUnitAxis(EAxis::X) * 40.0 + FVector(0, 0, 40)));
		if (!R || R->Built < 1.f || R->Type == ETCRoom::Bunker || R->Type == ETCRoom::SoldierLab || R->Type == ETCRoom::Director) continue;
		const FVector At = HQ->ToWorld(P.T.GetLocation());
		L.Add({At, float(P.T.Rotator().Yaw), Who ? FVector::Dist(Who->GetActorLocation(), At) + FMath::Abs(Who->GetActorLocation().Z - At.Z) * 6.0 : 0.0});
	}
	if (bNear) L.Sort([](const FPlace& A, const FPlace& B) { return A.Near < B.Near; });
	else for (int32 i = L.Num() - 1; i > 0; --i) L.Swap(i, FMath::RandRange(0, i));
	FCollisionQueryParams Q(SCENE_QUERY_STAT(TroublePlace), false);
	for (int32 i = 0; i < FMath::Min(40, L.Num()); ++i)
	{
		// somebody has to be able to stand in front of it, and to get there
		FVector Stand = FVector::ZeroVector;
		bool bOk = false;
		if (K == ETCTrouble::Fire)
		{
			for (int32 a = 0; a < 8 && !bOk; ++a)
			{
				const FVector D = FRotator(0, L[i].Yaw + a * 45.f, 0).Vector();
				bOk = HQ->Reachable(L[i].P + D * 165.0, Stand);
			}
		}
		else
		{
			const FVector D = FRotator(0, L[i].Yaw, 0).Vector();
			bOk = HQ->Reachable(L[i].P + D * 95.0, Stand) && FVector::DistSquared2D(Stand, L[i].P) < FMath::Square(150.0)
				&& !GetWorld()->OverlapBlockingTestByChannel(L[i].P + D * 48.0 + FVector(0, 0, 110), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(26.f, 74.f), Q);
		}
		if (!bOk) continue;
		FActorSpawnParameters SP;
		SP.bDeferConstruction = true;
		SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		const FTransform T(FRotator(0, L[i].Yaw, 0), L[i].P);
		ATCTroubleSpot* X = GetWorld()->SpawnActor<ATCTroubleSpot>(ATCTroubleSpot::StaticClass(), T, SP);
		X->Kind = K;
		X->Stand = Stand;
		X->FinishSpawning(T);
		GS->Alert(ETCAlert::Danger, FString::Printf(TEXT("%s: %s. %s hangs beside every elevator."), K == ETCTrouble::Fire ? TEXT("Fire") : K == ETCTrouble::Pipe ? TEXT("A water pipe has burst") : TEXT("A fuse box is burning out and the lights fail"), *X->Where(), K == ETCTrouble::Fire ? TEXT("An extinguisher") : TEXT("A wrench")), L[i].P);
		return X;
	}
	return nullptr;
}

void UTCDuty::TickTroubles(float S, const TArray<ATCCharacter*>& Here)
{
	ATCGameState* GS = GetWorld()->GetGameState<ATCGameState>();
	ATCOffice* HQ = GS->HQ();
	TArray<ATCTroubleSpot*> L;
	Troubles(this, L);
	bDark = false;
	for (const ATCTroubleSpot* X : L)
	{
		if (X->Kind == ETCTrouble::Pipe) { HQ->Stock[ETCRes::Water] = FMath::Max(0.f, HQ->Stock[ETCRes::Water] - 1.1f * S); HQ->Stats.Condition = FMath::Max(0.f, HQ->Stats.Condition - .012f * S); }
		else if (X->Kind == ETCTrouble::Fire) HQ->Stats.Condition = FMath::Max(0.f, HQ->Stats.Condition - .045f * S);
		else bDark = true;
	}
	const float Now = GS->Hours;
	if (NextTrouble < 0.f) NextTrouble = Now + TC::Rnd(7, 13);
	if (Now < NextTrouble) return;
	// never while something else is going on, and never behind the Directors' backs
	if (Here.Num() == 0 || HQ->bAlarm || L.Num() || GS->Today.Stage || GS->Threat > .3f) { NextTrouble = Now + TC::Rnd(1, 2.5); return; }
	const float Dice = FMath::FRand();
	StartTrouble(Dice < .4f ? ETCTrouble::Fire : Dice < .75f ? ETCTrouble::Pipe : ETCTrouble::Fuse);
	// a neglected building breaks more often
	NextTrouble = Now + TC::Rnd(16, 36) * (GS->Rules.bCreative ? 1.f : FMath::Lerp(.55f, 1.f, FMath::Clamp(HQ->Stats.Condition / 90.f, 0.f, 1.f)));
}

ATCTroubleSpot* UTCDuty::JobFor(const ATCNpc* N) const
{
	const ATCGameState* GS = GetWorld()->GetGameState<ATCGameState>();
	TArray<ATCTroubleSpot*> L;
	Troubles(this, L);
	for (ATCTroubleSpot* X : L)
	{
		// they need a moment to hear about it; the two closest go
		if (X->Age < 22.f) continue;
		int32 Closer = 0;
		const double Me = FVector::DistSquared(N->GetActorLocation(), X->Stand);
		for (const TWeakObjectPtr<ATCNpc>& Q : GS->Npcs)
		{
			if (!Q.IsValid() || Q.Get() == N || Q->bDead || Q->bFallen || Q->Vehicle || Q->SquadId || Q->Home != N->Home || Q->Look.Role != ETCRole::Engineer) continue;
			const FTCPerson* P = Q->Data();
			if (P && P->Health > 35.f && P->Order == ETCTask::Idle && FVector::DistSquared(Q->GetActorLocation(), X->Stand) < Me) ++Closer;
		}
		if (Closer < 2) return X;
	}
	return nullptr;
}

void UTCDuty::Spray(ATCCharacter* C, const FVector& From, const FVector& Dir)
{
	TArray<ATCTroubleSpot*> L;
	Troubles(this, L);
	for (ATCTroubleSpot* X : L)
	{
		if (X->Kind != ETCTrouble::Fire) continue;
		const FVector D = X->Heart() - From;
		const double Along = D | Dir;
		if (Along < 0.0 || Along > 700.0 || (D - Dir * Along).Size() > 95.0 + Along * .12) continue;
		FHitResult H;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(Foam), false, C);
		if (GetWorld()->LineTraceSingleByChannel(H, From, X->Heart(), ECC_GameTraceChannel2, Q) && FVector::DistSquared(H.ImpactPoint, X->Heart()) > FMath::Square(150.0)) continue;
		X->Work(.1f / 4.2f, C);
	}
}

FString UTCDuty::TakeTool(ATCCharacter* C, int32 Which)
{
	const FName Id = Which == 1 ? FName(TEXT("Extinguisher")) : FName(TEXT("Wrench"));
	const FTCWeaponDef* W = TCCat::Weapon(Id);
	if (!C || !W) return FString();
	FTCSlot* S = C->Bag.FindByPredicate([Id](const FTCSlot& Q) { return Q.Id == Id; });
	if (S && C->Weapon() == W && (W->Mag <= 0 || S->Mag >= W->Mag)) { C->DropTool(Id); return FString::Printf(TEXT("The %s hangs in its place again."), *FString(W->Name).ToLower()); }
	const bool bFresh = S == nullptr;
	if (!S) { S = &C->Bag.AddDefaulted_GetRef(); S->Id = Id; }
	S->Mag = int16(W->Mag);
	C->TakeUp(Id);
	return bFresh ? FString::Printf(TEXT("You take the %s."), *FString(W->Name).ToLower()) : FString(TEXT("A full one."));
}

// ------------------------------------------------------------------ the wounded
bool UTCDuty::MayFall(const ATCNpc* N) const
{
	const ATCGameState* GS = GetWorld()->GetGameState<ATCGameState>();
	if (!N || N->Home != GS->HQ() || N->Vehicle || FMath::FRand() > .6f) return false;
	int32 Lying = 0;
	for (const TWeakObjectPtr<ATCNpc>& Q : GS->Npcs) Lying += Q.IsValid() && Q->bFallen && !Q->bDead;
	if (Lying >= 8) return false;
	// only where a Director could still come in time: a battle nobody attends ends like it always did
	for (TActorIterator<ATCCharacter> It(GetWorld()); It; ++It) if (It->GetPlayerState() && FVector::DistSquared(It->GetActorLocation(), N->GetActorLocation()) < FMath::Square(16000.0)) return true;
	return false;
}

// ------------------------------------------------------------------ the morning briefing
bool UTCDuty::BriefingOpen(const UObject* Ctx, FString& Why)
{
	const ATCGameState* GS = ATCGameState::Get(Ctx);
	const ATCOffice* HQ = GS ? GS->HQ() : nullptr;
	if (!HQ) return false;
	if (GS->Today.Stage) { Why = TEXT("The briefing is about to begin."); return false; }
	if (GS->Today.Day == GS->Day()) { Why = GS->Hours < GS->Today.Until ? FString::Printf(TEXT("Today is about %s."), *FString(TCDuty::ThemeName(GS->Today.Theme)).ToLower()) : FString(TEXT("There was a briefing today already.")); return false; }
	if (HQ->bAlarm) { Why = TEXT("Not during an alarm."); return false; }
	const float H = GS->HourOfDay();
	if (H < 5.f || H > 12.f) { Why = TEXT("Briefings are held in the morning, from 5 to 12."); return false; }
	return true;
}

FString UTCDuty::CallBriefing(ATCCharacter* C, ETCTheme T)
{
	FString Why;
	if (!C || T == ETCTheme::None || T >= ETCTheme::Count) return Why;
	if (!BriefingOpen(this, Why)) return Why;
	ATCGameState* GS = GetWorld()->GetGameState<ATCGameState>();
	ATCOffice* HQ = GS->HQ();
	const FVector Me = C->GetActorLocation() - FVector(0, 0, 88);
	const FTCRoom* R = HQ->RoomAt(C->GetActorLocation());
	if (!R) return TEXT("Hold it inside, where everybody can hear you.");
	// around the table if there is one, otherwise around the Director
	Table = Me;
	FTransform X(FRotator(0, C->GetActorRotation().Yaw, 0), Me);
	double Half = 60.0, Wide = 60.0;
	const bool bTable = TCDuty::TableNear(HQ, C->GetActorLocation(), 1500.0, X, Half);
	if (bTable)
	{
		Table = X.GetLocation();
		Wide = Half > 200.0 ? 88.0 : 72.0;
	}
	// who comes: the best two of every kind
	const FTCPerson* Best[10];
	TCDuty::BestTeam(HQ->People, Best, [&](const FTCPerson& P)
	{
		const ATCNpc* N = HQ->Actor(P.Id);
		return N && !N->bDead && !N->bFallen && !N->Vehicle && !N->bAsks && N->Task != ETCTask::Heal && !N->IsBusyFighting();
	});
	int32 Num = 0;
	for (const FTCPerson* P : Best) Num += P != nullptr;
	if (Num < 2) return TEXT("Neither managers nor researchers, counselors or engineers have time right now. Try again a little later.");
	// whoever else sits in here gets up
	for (int32 i = 0; i < HQ->Spots.Num(); ++i) if (HQ->Spots[i].Room == R->Id) HQ->SkipSpot(i);
	for (const auto& A : HQ->Actors) if (ATCNpc* N = A.Value.Get()) N->MakeRoom(R->Id);
	// the chairs, from the board to the head. The one at the head is for whoever leads the meeting
	struct FChair { FVector P = FVector::ZeroVector, Back = FVector::ZeroVector; FTCSeat Q; bool bUsed = false; };
	TArray<FChair> Chairs;
	if (bTable)
	{
		TArray<FTCSeat> All;
		TCSeats::Near(this, Table, Half + 190.0, All);
		for (const FTCSeat& Q : All)
		{
			FChair Ch;
			Ch.Q = Q;
			Ch.P = X.InverseTransformPosition(Q.P);
			const FVector Back = Q.P - FRotator(0, Q.Yaw, 0).Vector() * 62.0;
			if (FMath::Abs(Ch.P.X) > Half + 85.0 || FMath::Abs(Ch.P.Y) > Wide + 80.0 || FMath::Abs(Ch.P.Y) < 45.0 || FMath::Abs(Ch.P.Z) > 60.0 || TCSeats::Taken(GetWorld(), Q.P, false)) continue;
			if (HQ->Reachable(Back, Ch.Back) && FVector::DistSquared2D(Back, Ch.Back) < FMath::Square(75.0)) Chairs.Add(Ch);
		}
		Chairs.Sort([](const FChair& P, const FChair& Q) { return FMath::Abs(P.P.X - Q.P.X) > 25.0 ? P.P.X > Q.P.X : P.P.Y > Q.P.Y; });
	}
	int32 Sits[10];
	for (int32 i = 0; i < 10; ++i)
	{
		// at the long table everybody has a card
		Sits[i] = !Best[i] || Half < 200.0 ? INDEX_NONE : Chairs.IndexOfByPredicate([i](const FChair& Ch) { return !Ch.bUsed && FMath::Abs(Ch.P.X - (4.5 - i / 2) * 74.0) < 25.0 && (Ch.P.Y > 0.0) == (i % 2 == 0); });
		if (Sits[i] != INDEX_NONE) Chairs[Sits[i]].bUsed = true;
	}
	for (int32 i = 0; i < 10; ++i)
	{
		if (!Best[i] || Sits[i] != INDEX_NONE) continue;
		Sits[i] = Chairs.IndexOfByPredicate([](const FChair& Ch) { return !Ch.bUsed; });
		if (Sits[i] != INDEX_NONE) Chairs[Sits[i]].bUsed = true;
	}
	// places to stand behind them, for those who find no chair
	TArray<FVector> Places;
	for (int32 k = 0; k < 2; ++k) for (int32 i = 0; i < 14; ++i)
	{
		const double A = (i + .5 * k) * 2.0 * PI / 14.0, Off = (bTable ? 175.0 : 145.0) + 80.0 * k;
		const FVector P = X.TransformPosition(FVector(FMath::Cos(A) * (Half + Off), FMath::Sin(A) * (Wide + Off), 0));
		const FTCRoom* In = HQ->RoomAt(P + FVector(0, 0, 60));
		FVector Q;
		if (!In || In->Id != R->Id || FVector::DistSquared2D(P, Me) < 8100.0 || !HQ->Reachable(P, Q) || FVector::DistSquared2D(P, Q) > 3600.0) continue;
		if (!Places.ContainsByPredicate([&](const FVector& O) { return FVector::DistSquared2D(O, Q) < FMath::Square(68.0); })) Places.Add(Q);
	}
	Guests.Reset();
	static const TCHAR* const Clip[] = {TEXT("CrossArms"), TEXT("Clipboard"), TEXT("Think"), TEXT("CrossArms"), TEXT("TalkCalm")};
	for (int32 i = 0; i < 10; ++i)
	{
		ATCNpc* N = Best[i] ? HQ->Actor(Best[i]->Id) : nullptr;
		if (!N) continue;
		if (Sits[i] != INDEX_NONE) N->OrderAttend(Chairs[Sits[i]].Back, Table, TEXT("SitIdle"), 120.f, &Chairs[Sits[i]].Q);
		else if (Places.Num()) N->OrderAttend(Places.Pop(), Table, Clip[i % UE_ARRAY_COUNT(Clip)], 120.f);
		else continue;
		Guests.Add(Best[i]->Id);
	}
	if (Guests.Num() < 2) { for (int32 Id : Guests) if (ATCNpc* N = HQ->Actor(Id)) N->OrderFree(); Guests.Reset(); return TEXT("There is no room here for a briefing. Hold it at the table in the Meeting Room."); }
	Plan = T;
	Speaker = C;
	BriefT = 0.f;
	Spoken = 0;
	GS->Today.Stage = 1;
	GS->Today.Here = 0;
	GS->Today.Called = uint8(Guests.Num());
	GS->Alert(ETCAlert::Info, FString::Printf(TEXT("Briefing: the best %d of the office are on their way to the %s."), Guests.Num(), TC::RoomName(R->Type)), Table);
	return FString();
}

void UTCDuty::TickBriefing(float S)
{
	ATCGameState* GS = GetWorld()->GetGameState<ATCGameState>();
	ATCOffice* HQ = GS->HQ();
	FTCToday& D = GS->Today;
	if (!D.Stage) return;
	auto Over = [&] { for (int32 Id : Guests) if (ATCNpc* N = HQ->Actor(Id)) if (FTCPerson* P = N->Data()) if (P->Order == ETCTask::Hold) N->OrderFree(); D.Stage = 0; Guests.Reset(); };
	if (HQ->bAlarm) { Over(); GS->Alert(ETCAlert::Warning, TEXT("The briefing is broken off. Everybody to their posts!")); return; }
	BriefT += S;
	TArray<ATCNpc*> Here;
	for (int32 Id : Guests)
	{
		ATCNpc* N = HQ->Actor(Id);
		const FTCPerson* P = N ? N->Data() : nullptr;
		if (P && !N->bDead && P->Order == ETCTask::Hold && (N->OnChair() || FVector::DistSquared2D(N->GetActorLocation(), P->OrderAt) < FMath::Square(100.0)) && FMath::Abs(N->GetActorLocation().Z - P->OrderAt.Z) < 150.0) Here.Add(N);
	}
	D.Here = uint8(Here.Num());
	if (D.Stage == 1)
	{
		// all ten if possible; nobody waits for the last one forever
		if (Here.Num() < Guests.Num() && BriefT < (Here.Num() * 5 >= Guests.Num() * 4 ? 42.f : 75.f)) return;
		if (Here.Num() < 2) { Over(); GS->Alert(ETCAlert::Warning, TEXT("Hardly anybody made it to the briefing. Call it again.")); return; }
		D.Stage = 2;
		BriefT = 0.f;
		Spoken = 0;
	}
	static const float When[] = {.5f, 3.9f, 7.3f};
	if (Spoken < 3 && BriefT >= When[Spoken] && Here.Num())
	{
		// a manager opens it, whoever knows most about the subject answers, and somebody else always has something to add
		const ETCRole Expert = Plan == ETCTheme::Money ? ETCRole::Manager : Plan == ETCTheme::Research ? ETCRole::Researcher : Plan == ETCTheme::Defense ? ETCRole::MilitaryDirector : Plan == ETCTheme::Morale ? ETCRole::Counselor : ETCRole::Engineer;
		auto Who = [&](ETCRole R, bool bNot) -> ATCNpc*
		{
			TArray<ATCNpc*> L;
			for (ATCNpc* N : Here) if ((N->Look.Role == R) != bNot && !(bNot && N->Look.Role == ETCRole::Manager)) L.Add(N);
			return L.Num() ? L[FMath::RandRange(0, L.Num() - 1)] : nullptr;
		};
		ATCNpc* N = Spoken == 0 ? Here[0] : Who(Expert, Spoken == 2);
		if (!N) N = Here[(Spoken * 3) % Here.Num()];
		static const TCHAR* const Open[] = {TEXT("Everybody here? Good. Director, the floor is yours."), TEXT("Quiet, please. The Director has something to say."), TEXT("Coffee is on the table, so listen closely.")};
		static const TCHAR* const On[6][3] = {{TEXT(""), TEXT(""), TEXT("")},
			{TEXT("Money, then. I will find every open invoice."), TEXT("No more free pens. Understood."), TEXT("We can sell the spare chairs. Not these. Other chairs.")},
			{TEXT("The labs are ready. We were this close."), TEXT("Then nobody touches the centrifuge but me."), TEXT("Results by tonight, Director. Or smoke.")},
			{TEXT("Double watch at the doors, then."), TEXT("Rifles cleaned by noon."), TEXT("Let them come. No. Rather not. But if.")},
			{TEXT("A good day, just for once. I will see to it."), TEXT("I will talk the cook into dessert."), TEXT("Music at lunch. I have waited months to say that.")},
			{TEXT("Every pipe, every hinge. Got it."), TEXT("I have waited weeks to fix that door."), TEXT("I need the long ladder and nobody asking questions.")}};
		FString Say = Spoken == 0 ? FString(Open[FMath::RandRange(0, 2)]) : FString(On[FMath::Min(int32(Plan), 5)][FMath::RandRange(0, 2)]);
		if (Spoken == 2) switch (N->Look.Role)
		{
		case ETCRole::MilitaryDirector: Say = FMath::RandBool() ? TEXT("My people will hold whatever you need, Director.") : TEXT("Short meetings win wars."); break;
		case ETCRole::Researcher: Say = FMath::RandBool() ? TEXT("Statistically, that is a good idea.") : TEXT("Can I take a donut for the lab?"); break;
		case ETCRole::Counselor: Say = FMath::RandBool() ? TEXT("And please, everybody, drink some water.") : TEXT("Thank you for asking us, Director."); break;
		case ETCRole::Engineer: Say = FMath::RandBool() ? TEXT("Who tightened this chair? Good work.") : TEXT("The table wobbles. I will fix it after."); break;
		default: Say = FMath::RandBool() ? TEXT("I will write that down. Twice.") : TEXT("Is this in the budget? It is? Good."); break;
		}
		N->Say(Say, 3.2f);
		for (ATCNpc* Q : Here) Q->Gesture(Q == N ? TEXT("SitTalk") : TEXT("SitIdle"));
		++Spoken;
	}
	if (BriefT < 10.6f) return;
	D.Theme = Plan;
	D.Day = GS->Day();
	D.Until = GS->Day() * 24.f + 20.f;
	D.Power = .4f + .06f * FMath::Min(10, Here.Num());
	if (Here.Num() >= 10 && Speaker.IsValid()) TCAwards::Give(Speaker.Get(), TEXT("Brief"));
	GS->Alert(ETCAlert::Good, FString::Printf(TEXT("Today is about %s: %s until 20:00. %d of 10 were at the table."), *FString(TCDuty::ThemeName(Plan)).ToLower(), *TCDuty::ThemeGain(Plan, D.Power), Here.Num()), Table);
	for (ATCNpc* N : Here) { if (FTCPerson* P = N->Data()) Met(*P, 10.f, 5.f); N->OrderAct(TEXT("Cheer"), 2.4f); }
	for (TActorIterator<ATCCharacter> It(GetWorld()); It; ++It) if (FVector::DistSquared(It->GetActorLocation(), Table) < FMath::Square(900.0)) It->Sanity = FMath::Min(100.f, It->Sanity + 6.f);
	Guests.RemoveAll([&](int32 Id) { return Here.ContainsByPredicate([Id](const ATCNpc* N) { return N->PersonId == Id; }); });
	Over();
	GS->ForceNetUpdate();
}

// ------------------------------------------------------------------ rooms of their own
bool UTCDuty::Claim(ATCCharacter* C, int32 Room)
{
	ATCGameState* GS = GetWorld()->GetGameState<ATCGameState>();
	const ATCOffice* HQ = GS->HQ();
	const FString Name = DutyName(C);
	if (Name.IsEmpty() || !HQ->Rooms.ContainsByPredicate([Room](const FTCRoom& R) { return R.Id == Room && R.Type == ETCRoom::Director && R.Built >= 1.f; })) return false;
	if (GS->Directors.ContainsByPredicate([&](const FTCDirector& D) { return D.Room == Room && D.Name != Name; })) return false;
	FTCDirector* Q = GS->Directors.FindByPredicate([&](const FTCDirector& X) { return X.Name == Name; });
	if (!Q) { Q = &GS->Directors.AddDefaulted_GetRef(); Q->Name = Name; }
	Q->Room = Room;
	Q->bMoved = false;
	GS->ForceNetUpdate();
	return true;
}

void UTCDuty::Lodge(ATCCharacter* C)
{
	ATCGameState* GS = GetWorld()->GetGameState<ATCGameState>();
	ATCOffice* HQ = GS->HQ();
	const FString Name = DutyName(C);
	if (Name.IsEmpty()) return;
	auto Room = [&](int32 Id) { return HQ->Rooms.FindByPredicate([Id](const FTCRoom& R) { return R.Id == Id && R.Type == ETCRoom::Director; }); };
	FTCDirector* D = GS->Directors.FindByPredicate([&](const FTCDirector& X) { return X.Name == Name; });
	if (D && D->Room && Room(D->Room))
	{
		const FTCRoom* In = D->bMoved ? nullptr : HQ->RoomAt(C->GetActorLocation());
		if (In && In->Id == D->Room)
		{
			D->bMoved = true;
			C->ClientNote(TEXT("Your own office. Sit down at the desk to work; people come here with their problems. Trophies go on the shelf."), 2);
			GS->ForceNetUpdate();
		}
		return;
	}
	const bool bFirst = !D || D->Room == 0;
	if (D) D->Room = 0;
	// one that nobody has yet, otherwise a new one in the basement
	int32 Id = 0;
	for (const FTCRoom& R : HQ->Rooms) if (R.Type == ETCRoom::Director && R.Built >= 1.f && !GS->Directors.ContainsByPredicate([&](const FTCDirector& X) { return X.Room == R.Id; }) && (!Id || R.Floor > Room(Id)->Floor)) Id = R.Id;
	if (!Id)
	{
		if (!bFirst) return;                                               // cleared on purpose: order a new one
		int32 Taken = 0;
		for (const FTCDirector& X : GS->Directors) Taken += X.Room != 0;
		if (Taken >= 12 || GetWorld()->GetTimeSeconds() < NoRoom) return;
		FTCRoom R;
		FString Why;
		if (!HQ->AutoPlace(ETCRoom::Director, 2, 2, R) || !HQ->AddRoom(R, true, Why)) { NoRoom = GetWorld()->GetTimeSeconds() + 60.f; return; }
		Id = HQ->Rooms.Last().Id;
	}
	if (!Claim(C, Id)) return;
	const FTCRoom* R = Room(Id);
	if (ATCPlayerController* PC = C->PC()) PC->ClientReply(FString::Printf(TEXT("You have an office of your own: %s. Your name is on the door."), *DutyFloor(R ? R->Floor : 0)), 2);
}

// ================================================================== people with problems
namespace
{
	struct FDutyCase { ETCRole Role; const TCHAR* Call; const TCHAR* Line; const TCHAR* Opt[3]; };
	/** Role Count = anybody. {B}: somebody else, {O}: another office. */
	const FDutyCase DutyCases[] = {
		{ETCRole::Count, TEXT("Director? We have a problem. Two of us."), TEXT("It is {B} and me. One more word about that coffee machine and somebody gets hurt. You have to settle this, Director."), {TEXT("Kitchen duty. Both of you, together."), TEXT("Stay out of each other's way."), TEXT("Settle it outside.")}},
		{ETCRole::Count, TEXT("Do you have a minute, Director?"), TEXT("I have not slept in three days. I read the same line again and again. Could I have the day off?"), {TEXT("Take the day. You earned it."), TEXT("Finish the shift, then rest."), TEXT("We are all tired. Back to work.")}},
		{ETCRole::Guard, TEXT("Director, there is somebody at the gate."), TEXT("A man, alone. Says he walked for four days. He coughs into his sleeve, and the sleeve is black. What do we do?"), {TEXT("Let him in."), TEXT("Quarantine first. Use what medicine it takes."), TEXT("Send him away.")}},
		{ETCRole::Cook, TEXT("Director. In private, please."), TEXT("Somebody takes rations at night. It is {B}. I saw the crumbs. What do I do about it?"), {TEXT("Nothing. They were hungry."), TEXT("An extra shift in the kitchen."), TEXT("Say it in front of everybody.")}},
		{ETCRole::Engineer, TEXT("Director! I have an idea. A small one."), TEXT("I could get a quarter more out of the generators. The manual says not to. The manual also says 2009."), {TEXT("Do it."), TEXT("Only as far as it is safe."), TEXT("Leave it alone.")}},
		{ETCRole::Researcher, TEXT("Director, we need your signature."), TEXT("We have a theory about the smile. It is brilliant, or it burns down the lab. May we?"), {TEXT("Go ahead."), TEXT("Use a real sample, not a theory. (1 sample)"), TEXT("Not today.")}},
		{ETCRole::Cook, TEXT("Director! What do you think about cake?"), TEXT("It is somebody's birthday. It always is. I could cook a real dinner for everybody. It would take sixty rations."), {TEXT("Make it a feast. (60 food)"), TEXT("A cake will do. (20 food)"), TEXT("We can't afford it.")}},
		{ETCRole::Soldier, TEXT("Permission to speak, Director?"), TEXT("The others want to clear the road tonight. Five of us, two hours. We only need your word, and ammunition."), {TEXT("Go, and come back. (50 ammo)"), TEXT("Take the night off instead."), TEXT("Stay at your posts.")}},
		{ETCRole::RadioOperator, TEXT("Director, a call. It sounds bad."), TEXT("{O} is on the line. Children with fever, they say, and no medicine left. They ask for fifteen doses."), {TEXT("Send them. (15 medicine)"), TEXT("Sell them."), TEXT("We need it ourselves.")}},
		{ETCRole::Count, TEXT("Director, please don't be angry."), TEXT("There is a cat in the storage. Nobody knows how she got in. The night shift has named her already. Can she stay?"), {TEXT("She stays."), TEXT("She can stay if she hunts mice."), TEXT("Put her outside.")}},
		{ETCRole::Count, TEXT("Director! We have a question. A big one."), TEXT("{B} and I want to marry. Here, now, while there is a here. You are a Director. That counts, doesn't it?"), {TEXT("It does. Today, with everybody. (30 food)"), TEXT("It does. Short and quiet."), TEXT("When all this is over.")}},
		{ETCRole::Counselor, TEXT("Director, I am worried about some people."), TEXT("Eleven of them hear the basement whisper. It is the pipes. I think. What do I tell them?"), {TEXT("The truth: it is the pipes."), TEXT("Paint it, light it up. (40 materials)"), TEXT("Nothing. It will pass.")}},
		{ETCRole::Guard, TEXT("Director. About the night watch."), TEXT("I found {B} asleep at the door. Third time. At that door, Director."), {TEXT("Let them sleep, double the watch."), TEXT("A warning. The last one."), TEXT("Off the guard. Today.")}},
	};
	const int32 DutyNumCases = UE_ARRAY_COUNT(DutyCases);
}

bool UTCDuty::StartCase(ATCCharacter* To, int32 Kind)
{
	ATCGameState* GS = GetWorld()->GetGameState<ATCGameState>();
	ATCOffice* HQ = GS->HQ();
	if (!To || !HQ || Cases.ContainsByPredicate([To](const FCase& Q) { return Q.To == To; })) return false;
	auto Free = [&](const FTCPerson& P)
	{
		const ATCNpc* N = HQ->Actor(P.Id);
		return N && !N->bDead && !N->bFallen && !P.bTroll && !N->Vehicle && !N->bAsks && !P.Squad && !P.Lab && !P.bRoad && P.Order == ETCTask::Idle && P.Health > 45.f && N->Task != ETCTask::Sleep && N->Task != ETCTask::Heal && !N->IsBusyFighting() && FMath::Abs(N->GetActorLocation().Z - To->GetActorLocation().Z) < 1500.0;
	};
	const bool bVaccine = GS->HasTech(TEXT("bio_vaccine"));
	for (int32 Try = 0; Try < 24; ++Try)
	{
		const int32 K = Kind >= 0 ? FMath::Min(Kind, DutyNumCases - 1) : FMath::RandRange(0, DutyNumCases - 1);
		if (K == 2 && (HQ->Stats.Beds <= HQ->People.Num() || (bVaccine && Kind < 0))) continue;
		if (K == 5 && HQ->Cells(ETCRoom::Lab) == 0) continue;
		if (K == 8 && (HQ->Stock[ETCRes::Medicine] < 20.f || !GS->Offices.ContainsByPredicate([](const ATCOffice* O) { return O && !O->IsHQ() && O->bKnown && O->Stats.Pop > 0; }))) { if (Kind >= 0) return false; continue; }
		if (K == 9 && Cat) { if (Kind >= 0) return false; continue; }
		TArray<TPair<double, int32>> A;
		for (const FTCPerson& P : HQ->People)
		{
			if (!Free(P) || (DutyCases[K].Role != ETCRole::Count ? P.Role != DutyCases[K].Role : P.Role == ETCRole::Supersoldier)) continue;
			A.Add({FVector::Dist(HQ->Actor(P.Id)->GetActorLocation(), To->GetActorLocation()) + TC::Rnd(0, 2500), P.Id});
		}
		if (A.Num() == 0) { if (Kind >= 0) return false; continue; }
		A.Sort([](const TPair<double, int32>& X, const TPair<double, int32>& Y) { return X.Key < Y.Key; });
		FCase Q;
		Q.Kind = K;
		Q.A = A[0].Value;
		Q.To = To;
		// the other one: a colleague of the right kind
		TArray<int32> B;
		for (const FTCPerson& P : HQ->People) if (P.Id != Q.A && !P.Mods && (K != 12 || P.Role == ETCRole::Guard)) B.Add(P.Id);
		if (K == 8) { B.Reset(); for (const ATCOffice* O : GS->Offices) if (O && !O->IsHQ() && O->bKnown && O->Stats.Pop > 0) B.Add(O->Index); }
		if (B.Num() == 0) continue;
		Q.B = B[FMath::RandRange(0, B.Num() - 1)];
		Cases.Add(Q);
		HQ->Actor(Q.A)->Visit(To);
		return true;
	}
	return false;
}

void UTCDuty::Close(int32 I, bool bPolite)
{
	ATCOffice* HQ = GetWorld()->GetGameState<ATCGameState>()->HQ();
	const FCase Q = Cases[I];
	Cases.RemoveAt(I);
	ATCNpc* N = HQ->Actor(Q.A);
	if (!N) return;
	N->EndVisit();
	if (!bPolite) return;
	N->Say(TEXT("You are busy. Never mind, Director."), 3.5f);
	if (FTCPerson* P = N->Data()) { P->Sanity = FMath::Max(0.f, P->Sanity - 4.f); P->Trust = FMath::Max(0.f, P->Trust - .05f); }
}

void UTCDuty::TickCases(float S, const TArray<ATCCharacter*>& Here)
{
	ATCGameState* GS = GetWorld()->GetGameState<ATCGameState>();
	ATCOffice* HQ = GS->HQ();
	for (int32 i = Cases.Num() - 1; i >= 0; --i)
	{
		FCase& Q = Cases[i];
		ATCNpc* N = HQ->Actor(Q.A);
		ATCCharacter* C = Q.To.Get();
		if (!N || N->bDead || N->bFallen || !N->bAsks || HQ->bAlarm || !C || C->bDown || !HQ->Owns(C->GetActorLocation())) { Close(i, false); continue; }
		Q.T += S;
		const FVector D = N->GetActorLocation() - (C->GetActorLocation() - FVector(0, 0, 88));
		if (!Q.bThere)
		{
			if (D.SizeSquared2D() < FMath::Square(330.0) && FMath::Abs(D.Z) < 150.0) { Q.bThere = true; Q.T = 0.f; N->Say(DutyCases[Q.Kind].Call, 6.f); }
			else if (Q.T > 130.f) Close(i, false);
		}
		else if (Q.bOpen) { if (!N->IsTalking()) { Q.bOpen = false; Q.T = 40.f; } }
		else if (Q.T > 100.f) Close(i, true);
		else if (int32(Q.T) % 25 == 24) N->Say(TEXT("Director? Only a minute."), 3.f);
	}
	const float Now = GS->Hours, Hr = GS->HourOfDay();
	if (NextCase < 0.f) NextCase = Now + TC::Rnd(2.5, 5);
	if (Now < NextCase) return;
	if (HQ->bAlarm || GS->Today.Stage || Hr < 6.f || Hr > 22.5f || Cases.Num() >= FMath::Max(1, Here.Num())) { NextCase = Now + .5f; return; }
	// rather to somebody who sits at their own desk, the door is open there
	TArray<ATCCharacter*> L;
	bool bDesk = false;
	for (ATCCharacter* C : Here)
	{
		if (C->Vehicle || C->Carry || C->bFly || !HQ->IsInside(C->GetActorLocation())) continue;
		const bool b = TCDuty::OwnDesk(C);
		bDesk |= b;
		for (int32 k = 0; k < (b ? 5 : 1); ++k) L.Add(C);
	}
	if (L.Num() == 0) { NextCase = Now + .5f; return; }
	// the cat does not wait for weeks
	ATCCharacter* Whom = L[FMath::RandRange(0, L.Num() - 1)];
	if (Cat || GS->Day() < 2 || FMath::FRand() > .4f || !StartCase(Whom, 9)) StartCase(Whom);
	NextCase = Now + (bDesk ? TC::Rnd(2.5, 5) : TC::Rnd(7, 14));
}

bool UTCDuty::Answer(ATCNpc* N, ATCCharacter* Who, const FString& Said, FString& Reply, TArray<FString>& Options)
{
	const int32 I = Cases.IndexOfByPredicate([N](const FCase& Q) { return Q.A == N->PersonId; });
	if (I == INDEX_NONE || !N->bAsks) return false;
	const ATCGameState* GS = GetWorld()->GetGameState<ATCGameState>();
	const FDutyCase& D = DutyCases[Cases[I].Kind];
	auto Ask = [&] { Options.Reset(); for (const TCHAR* O : D.Opt) Options.Add(O); };
	if (Said.TrimStartAndEnd().IsEmpty())
	{
		Cases[I].bOpen = Cases[I].bThere = true;
		Reply = D.Line;
		if (const FTCPerson* B = Cases[I].Kind == 8 ? nullptr : N->Home->Person(Cases[I].B)) Reply = Reply.Replace(TEXT("{B}"), *B->Name);
		else Reply = Reply.Replace(TEXT("{B}"), TEXT("one of the others"));
		if (GS->Offices.IsValidIndex(Cases[I].B) && GS->Offices[Cases[I].B]) Reply = Reply.Replace(TEXT("{O}"), *GS->Offices[Cases[I].B]->OfficeName);
		Ask();
		return true;
	}
	for (int32 k = 0; k < 3; ++k)
	{
		if (!Said.TrimStartAndEnd().Equals(D.Opt[k], ESearchCase::IgnoreCase)) continue;
		FCase Q = Cases[I];
		Cases.RemoveAt(I);
		N->EndVisit();
		Reply = Settle(Q, N, Who, k);
		Options = {TEXT("Goodbye")};
		if (FTCPerson* P = N->Data()) Met(*P, 8.f, 0.f);
		Deed(Who, ETCDeed::Listen);
		return true;
	}
	if (Said.Contains(TEXT("bye"))) return false;
	Reply = TEXT("Please, Director. I need a decision.");
	Ask();
	return true;
}

FString UTCDuty::Settle(FCase& Q, ATCNpc* N, ATCCharacter* Who, int32 Choice)
{
	ATCGameState* GS = GetWorld()->GetGameState<ATCGameState>();
	ATCOffice* HQ = GS->HQ();
	FTCPerson* A = HQ->Person(Q.A);
	FTCPerson* B = Q.Kind == 8 ? nullptr : HQ->Person(Q.B);
	auto Mind = [](FTCPerson* P, float San, float Tr, float Hp = 0.f) { if (!P) return; P->Sanity = FMath::Clamp(P->Sanity + San, 0.f, 100.f); P->Trust = FMath::Clamp(P->Trust + Tr, 0.f, 1.f); P->Health = FMath::Clamp(P->Health + Hp, 12.f, 100.f); };
	auto All = [&](float San) { for (FTCPerson& P : HQ->People) P.Sanity = FMath::Clamp(P.Sanity + San, 0.f, 100.f); };
	auto Take = [&](ETCRes R, float V) { float& X = HQ->Stock[R]; const bool b = X >= V || GS->Rules.bCreative; if (b) X = FMath::Max(0.f, X - V); return b; };
	const bool bLuck = FMath::FRand() < .62f;
	switch (Q.Kind)
	{
	case 0:
		if (Choice == 0) { Laters.Add({1.2f, bLuck ? 0 : 1, Q.A}); return TEXT("Together? With... Fine. Fine! You are the Director."); }
		if (Choice == 1) { Mind(A, -3, .02f); Mind(B, -3, 0); return TEXT("I can do that. The building is big enough. Barely."); }
		Mind(bLuck ? A : B, 6, 0, -25); Mind(bLuck ? B : A, 6, 0); All(-1);
		return TEXT("You mean it? All right, then. After lunch, behind the garage.");
	case 1:
		if (Choice == 0) { Mind(A, 26, .2f); if (A) { A->OffUntil = GS->Hours + 11.f; A->Energy = FMath::Max(A->Energy, 45.f); } N->Replan(); return TEXT("Really? Thank you, Director. I am going to lie down and hear nothing at all."); }
		if (Choice == 1) { Mind(A, 6, .06f); Laters.Add({3.f, 2, Q.A}); return TEXT("Three more hours. I can count to three. Thank you."); }
		Mind(A, -14, -.2f);
		return TEXT("Yes, Director. Of course, Director.");
	case 2:
		if (Choice == 0)
		{
			const FVector At = HQ->ToWorld(FVector(TC::Rnd(-300, 300), 5200, 0));
			const int32 Id = HQ->AddPerson(ETCRole::Civilian, true, &At);
			if (FTCPerson* P = HQ->Person(Id)) { P->Skill = .65f; P->Health = 55.f; }
			if (!bLuck && !GS->HasTech(TEXT("bio_vaccine"))) Laters.Add({TC::Rnd(1.5, 3.5), 3, Id});
			return TEXT("I will open the gate. I hope you are right about him.");
		}
		if (Choice == 1)
		{
			if (!Take(ETCRes::Medicine, 6.f)) { All(-1); return TEXT("With what? The cabinet is empty. He heard me say that. He left by himself."); }
			Laters.Add({3.f, FMath::FRand() < .85f ? 4 : 5, 0});
			return TEXT("The shed behind the office, a blanket and six doses. We will know in three hours.");
		}
		All(-2);
		return TEXT("He thanked us, Director. That was the worst part.");
	case 3:
		if (Choice == 0) { Mind(B, 10, .15f); Mind(A, -4, 0); Take(ETCRes::Food, FMath::Min(10.f, HQ->Stock[ETCRes::Food])); return TEXT("Hungry. Yes. Aren't we all. I will leave a plate out, then."); }
		if (Choice == 1) { Mind(B, -4, -.02f); Mind(A, 4, .05f); HQ->Stock[ETCRes::Food] += 15.f; return TEXT("Potatoes. Hundreds of potatoes. Good."); }
		Mind(B, -20, -.3f); All(1);
		return TEXT("In front of everybody... As you say, Director. It will not happen again.");
	case 4:
		if (Choice == 0) { Boost = .25f; BoostFor = 24.f; if (FMath::FRand() < .42f) Laters.Add({TC::Rnd(3, 9), 6, 0}); return TEXT("Ha! You will not regret it. If you do, there is a wrench beside the elevator."); }
		if (Choice == 1) { Boost = .08f; BoostFor = 24.f; Mind(A, 2, .03f); return TEXT("Eight percent, then. The boring kind of heroism."); }
		Mind(A, -2, 0); HQ->Stats.Condition = FMath::Min(100.f, HQ->Stats.Condition + 2.f);
		return TEXT("Probably wise. I will oil the hinges instead.");
	case 5:
		if (Choice == 0)
		{
			if (bLuck) { const float R = TC::Rnd(55, 95); GS->AddResearch(R); GS->Alert(ETCAlert::Research, FString::Printf(TEXT("The theory about the smile was brilliant: +%.0f research."), R)); return TEXT("It works! It works! Look at the numbers! Nobody touch anything!"); }
			Laters.Add({.12f, 7, 0});
			return TEXT("Starting now. If it smells funny, that is normal. I think that is normal.");
		}
		if (Choice == 1)
		{
			if (HQ->Stock[ETCRes::Samples] < 1.f) return TEXT("We would, but the sample cabinet is empty. Somebody has to go outside and scan or catch one.");
			HQ->Stock[ETCRes::Samples] -= 1.f;
			GS->AddResearch(65.f);
			return TEXT("Slower, safer, and it does not smile back. +65 research.");
		}
		Mind(A, -4, -.02f);
		return TEXT("Not today. I will write it down. Again.");
	case 6:
		if (Choice == 0) { if (!Take(ETCRes::Food, 60.f)) return TEXT("Sixty? We don't even have sixty left. Another time."); All(11); return TEXT("Then get out of my kitchen, I have work to do! Everybody will remember this evening."); }
		if (Choice == 1) { if (!Take(ETCRes::Food, 20.f)) return TEXT("Not even enough for a cake. Another time."); All(4); return TEXT("One cake, eighty forks. It will be fine."); }
		Mind(A, -5, -.02f); All(-1);
		return TEXT("No. I understand. Soup, then. Again.");
	case 7:
		if (Choice == 0)
		{
			if (!Take(ETCRes::Ammo, 50.f)) return TEXT("With empty magazines? We will stay, Director.");
			Laters.Add({2.f, bLuck ? 8 : 9, Q.A});
			return TEXT("Yes, Director! Back before the coffee is cold.");
		}
		if (Choice == 1) { for (FTCPerson& P : HQ->People) if (TC::IsCombatRole(P.Role)) P.Sanity = FMath::Min(100.f, P.Sanity + 7.f); return TEXT("Off? The whole night? They will not believe me."); }
		Mind(A, -3, 0);
		return TEXT("At our posts. Understood.");
	case 8:
	{
		UTCCommand* Cmd = UTCCommand::Get(this);
		if (Choice < 2 && Cmd) return Cmd->Radio(Q.B, Choice == 0 ? ETCRadio::Gift : ETCRadio::Sell, ETCRes::Medicine, 15.f, Who);
		if (GS->Offices.IsValidIndex(Q.B) && GS->Offices[Q.B]) GS->Offices[Q.B]->Relation = FMath::Max(0.f, GS->Offices[Q.B]->Relation - 8.f);
		return TEXT("I told them. They did not hang up. They just stopped talking.");
	}
	case 9:
		bCat = true;
		Cat = Choice < 2 ? 1 : 2;
		if (Choice == 0) { Take(ETCRes::Food, FMath::Min(5.f, HQ->Stock[ETCRes::Food])); All(6); return TEXT("Really? You are the best Director we have ever had! She is asleep on your chair, by the way."); }
		if (Choice == 1) { HQ->Stock[ETCRes::Food] += 10.f; All(3); return TEXT("She will hunt! She has already looked at a mouse. Once."); }
		All(-6);
		return TEXT("Outside. With them. I will... I will tell the night shift.");
	case 10:
		if (Choice == 0) { if (!Take(ETCRes::Food, 30.f)) return TEXT("There is not enough food for a party. We will wait a few days. We are good at waiting."); Mind(A, 30, .2f); Mind(B, 30, .2f); All(6); GS->Alert(ETCAlert::Good, FString::Printf(TEXT("%s and %s are married. The whole office was there."), A ? *A->Name : TEXT("Two of us"), B ? *B->Name : TEXT("somebody"))); return TEXT("Today! Did you hear that? TODAY!"); }
		if (Choice == 1) { Mind(A, 18, .1f); Mind(B, 18, .1f); All(1); return TEXT("Short and quiet is perfect. Thank you. Husband and wife. It sounds like before."); }
		Mind(A, -10, -.08f); Mind(B, -10, -.05f);
		return TEXT("When it is over. Yes. When it is over.");
	case 11:
		if (Choice == 0) { All(bLuck ? 3.f : -2.f); return bLuck ? TEXT("I showed them the valve. They laughed. It is good to hear that.") : TEXT("I told them. Then the pipes said something back. That did not help."); }
		if (Choice == 1) { if (!Take(ETCRes::Materials, 40.f)) return TEXT("There is no paint left, and hardly a lamp. I will tell them something nice."); All(5); return TEXT("Yellow. The whole corridor in yellow. They will hate it and sleep well."); }
		All(-3);
		return TEXT("Nothing. All right. I will leave my door open tonight.");
	default:
		if (Choice == 0) { Mind(B, 12, .1f); Mind(A, -2, 0); return TEXT("Double the watch. So I stand there, too. Fine."); }
		if (Choice == 1) { Mind(B, -4, 0); if (B) B->Skill = FMath::Min(1.f, B->Skill + .06f); return TEXT("The last one. I will say it slowly."); }
		if (B) HQ->Assign(B->Id, ETCRole::Civilian);
		Mind(B, -8, -.1f);
		return TEXT("I will take the rifle back myself. Thank you, Director.");
	}
}

/** What became of a decision, some hours later. */
void UTCDuty::TickLater(float H)
{
	BoostFor -= H;
	if (BoostFor <= 0.f) Boost = 0.f;
	ATCGameState* GS = GetWorld()->GetGameState<ATCGameState>();
	ATCOffice* HQ = GS->HQ();
	for (int32 i = Laters.Num() - 1; i >= 0; --i)
	{
		Laters[i].T -= H;
		if (Laters[i].T > 0.f) continue;
		const FLater L = Laters[i];
		Laters.RemoveAt(i);
		FTCPerson* P = HQ->Person(L.Who);
		ATCNpc* N = HQ->Actor(L.Who);
		switch (L.What)
		{
		case 0: if (P) { P->Sanity = FMath::Min(100.f, P->Sanity + 10.f); P->Trust = FMath::Min(1.f, P->Trust + .1f); GS->Alert(ETCAlert::Good, FString::Printf(TEXT("%s was heard laughing over the dishes. The coffee machine is forgiven."), *P->Name)); HQ->Stock[ETCRes::Food] += 12.f; } break;
		case 1: if (P) { P->Health = FMath::Max(15.f, P->Health - 14.f); P->Sanity = FMath::Max(0.f, P->Sanity - 6.f); GS->Alert(ETCAlert::Warning, FString::Printf(TEXT("Plates were thrown in the kitchen. %s needs a bandage."), *P->Name)); } break;
		case 2: if (P) { P->OffUntil = GS->Hours + 7.f; P->Sanity = FMath::Min(100.f, P->Sanity + 12.f); if (N) N->Replan(); } break;
		case 3:
			if (N && P && !N->bDead && GS->Trolls)
			{
				const FVector At = N->GetActorLocation();
				const FString Name = P->Name;
				HQ->People.RemoveAll([&](const FTCPerson& X) { return X.Id == L.Who; });
				HQ->Actors.Remove(L.Who);
				N->Destroy();
				GS->Trolls->Spawn(At, ETCPhase::Hostile);
				GS->Trolls->MulticastFx(4, At, 1.4f);
				GS->Alert(ETCAlert::Danger, FString::Printf(TEXT("%s, the man from the gate, has turned. It is inside!"), *Name), At);
				HQ->SetAlarm(true);
			}
			break;
		case 4:
		{
			const FVector At = HQ->ToWorld(FVector(TC::Rnd(-300, 300), 4600, 0));
			const int32 Id = HQ->AddPerson(ETCRole::Civilian, true, &At);
			if (FTCPerson* X = HQ->Person(Id)) { X->Skill = .65f; X->Sanity = 80.f; X->Trust = .8f; GS->Alert(ETCAlert::Good, FString::Printf(TEXT("The man from the gate is healthy. His name is %s, and he can do more than most."), *X->Name)); }
			break;
		}
		case 5: for (FTCPerson& X : HQ->People) X.Sanity = FMath::Max(0.f, X.Sanity - 1.f); GS->Alert(ETCAlert::Warning, TEXT("The man from the gate did not survive the night. But he was warm.")); break;
		case 6: if (!HQ->bAlarm) { GS->Alert(ETCAlert::Warning, TEXT("The generators ran too hot. The engineer says sorry.")); StartTrouble(ETCTrouble::Fuse); } break;
		case 7: StartTrouble(ETCTrouble::Fire); break;
		case 8: HQ->Stock[ETCRes::Samples] += 3.f; HQ->Stock[ETCRes::Materials] += 40.f; GS->Alert(ETCAlert::Good, TEXT("The patrol is back, all five of them: 3 samples, 40 materials, and a very long story.")); break;
		case 9: if (P) { P->Health = FMath::Max(12.f, P->Health - 58.f); GS->Alert(ETCAlert::Warning, FString::Printf(TEXT("The patrol is back early. %s is hurt and needs the infirmary."), *P->Name)); if (N) N->Replan(); } break;
		default: break;
		}
	}
}

// ================================================================== what is written down
void UTCDuty::TickFate(const TArray<ATCCharacter*>& Here)
{
	ATCGameState* GS = GetWorld()->GetGameState<ATCGameState>();
	ATCOffice* HQ = GS->HQ();
	if (bTroyBack && HQ->IsReady())
	{
		bTroyBack = false;
		if (Troy == 2 && Hire()) GS->Alert(ETCAlert::Good, TEXT("Troy is back at his desk. Nobody remembers that he was gone."));
	}
	// the new colleague is simply there one morning
	if (Troy == 0)
	{
		if (TroyDay == 0) TroyDay = GS->Day() < 4 ? FMath::RandRange(4, 9) : GS->Day() + FMath::RandRange(1, 3);
		const float Hr = GS->HourOfDay();
		if (GS->Day() >= TroyDay && Hr > 5.7f && Hr < 9.f && HQ->People.Num() >= 10 && !HQ->bAlarm && HQ->IsReady()) Hire();
	}
	TCReport::Tick(GS);
	const int32 N = HQ->People.Num();
	GS->PeakPeople = FMath::Max(GS->PeakPeople, N);
	// nobody is left: the office is lost, and every Director remembers it
	Empty = N == 0 ? Empty + 1.f : 0.f;
	if (Empty >= 5.f && GS->PeakPeople >= 10)
	{
		FTCLost L;
		L.Name = HQ->OfficeName;
		L.Day = GS->Day();
		L.People = GS->PeakPeople;
		L.Kills = GS->Kills;
		GS->PeakPeople = 0;
		for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It) if (ATCPlayerController* PC = Cast<ATCPlayerController>(It->Get())) PC->ClientFell(L);
		if (GetWorld()->GetNetMode() == NM_DedicatedServer) UTCProfile::Get()->Fell(L);
		TCAwards::GiveAll(this, TEXT("Fallen"));
		GS->Alert(ETCAlert::Danger, FString::Printf(TEXT("%s has fallen on day %d. %d people lived here once. Its picture will hang in the next office you start."), *L.Name, L.Day, L.People));
		UE_LOG(LogTC, Display, TEXT("The office %s is lost on day %d"), *L.Name, L.Day);
	}
	if (GS->Day() != AwardDay && GetWorld()->GetNumPlayerControllers() > 0 && Here.Num())
	{
		AwardDay = GS->Day();
		if (AwardDay >= 3) TCAwards::GiveAll(this, TEXT("Day2"));
		if (AwardDay >= 7) TCAwards::GiveAll(this, TEXT("Week"));
		if (AwardDay >= 30) TCAwards::GiveAll(this, TEXT("Month"));
		if (N >= 150) TCAwards::GiveAll(this, TEXT("Crowd"));
		if (Troy == 1 && AwardDay - TroySince >= 3) TCAwards::GiveAll(this, TEXT("Troy"));
	}
}

bool UTCDuty::Hire()
{
	ATCGameState* GS = GetWorld()->GetGameState<ATCGameState>();
	ATCOffice* HQ = GS->HQ();
	if (Troy == 1 || !HQ->IsReady()) return false;
	// behind the reception, where nobody looks
	const FVector At = HQ->HallPoint(0);
	const int32 Id = HQ->AddPerson(ETCRole::Manager, true, &At);
	FTCPerson* P = HQ->Person(Id);
	ATCNpc* N = HQ->Actor(Id);
	if (!P) return false;
	P->Name = TEXT("Troy L. Gee");
	P->bTroll = true;
	P->bFemale = false;
	P->Skill = .9f;
	P->Trust = 1.f;
	P->Food = P->Water = P->Energy = P->Sanity = P->Health = 100.f;
	if (N) { N->PersonName = P->Name; N->ApplyRole(*P); N->ForceNetUpdate(); }
	Troy = 1;
	TroySince = GS->Day();
	UE_LOG(LogTC, Display, TEXT("The new colleague starts on day %d"), TroySince);
	return true;
}

void UTCDuty::Styled(const ATCCharacter* C, const FTCStyle& S)
{
	const FString Name = DutyName(C);
	ATCGameState* GS = GetWorld()->GetGameState<ATCGameState>();
	if (Name.IsEmpty() || !GS) return;
	FTCDirector* Q = GS->Directors.FindByPredicate([&](const FTCDirector& X) { return X.Name == Name; });
	if (!Q) { Q = &GS->Directors.AddDefaulted_GetRef(); Q->Name = Name; }
	if (Q->Plate == S.Plate) return;
	Q->Plate = S.Plate;
	GS->ForceNetUpdate();
}

void UTCDuty::ReportExtras(FTCReport& R)
{
	const ATCGameState* GS = GetWorld()->GetGameState<ATCGameState>();
	const int32 Day = GS->Day();
	if (Troy == 1 && TroySince == Day) R.News.Add(TEXT("A new colleague starts today: Troy L. Gee, administration. He has already done the work of the week."));
	else if (Troy == 1)
	{
		static const TCHAR* const L[] = {TEXT("Troy finished the filing for this month. And for next month."), TEXT("Troy worked through the night again. Nobody has seen him eat."), TEXT("Troy has been voted most punctual. He was already there."), TEXT("The cafeteria has a plate left over every day. It is Troy's."),
			TEXT("Troy was asked how he does it. He said: \"Problem?\""), TEXT("Somebody left a chair for Troy. He stands behind it.")};
		if (Day - TroySince <= 2 || FMath::FRand() < .45f) R.News.Add(L[(Day + GS->Kills) % UE_ARRAY_COUNT(L)]);
	}
	if (Cat == 1 && FMath::FRand() < .5f)
	{
		static const TCHAR* const L[] = {TEXT("The cat slept on a keyboard. We sent 4,000 letters j to the archive."), TEXT("The cat brought a mouse. It was a computer mouse."), TEXT("The cat was promoted by the night shift. Nobody knows to what.")};
		R.News.Add(L[Day % UE_ARRAY_COUNT(L)]);
	}
}

// ================================================================== the picture
void UTCDuty::Clear()
{
	for (UStaticMeshComponent* C : Things) if (C) C->DestroyComponent();
	for (UWidgetComponent* C : Signs) if (C) C->DestroyComponent();
	Things.Reset();
	Signs.Reset();
	Infos.Reset();
}

const UTCDuty::FInfo* UTCDuty::InfoAt(const FVector& From, const FVector& Dir, double Far) const
{
	const FInfo* Best = nullptr;
	double D = Far + 40.0;
	for (const FInfo& I : Infos)
	{
		const double T = DutyRay(From, Dir, I.Box.Min, I.Box.Max, D);
		if (T >= 0.0 && T < D) { D = T; Best = &I; }
	}
	return Best;
}

void UTCDuty::Show()
{
	ATCGameState* GS = GetWorld()->GetGameState<ATCGameState>();
	const ATCOffice* HQ = GS->HQ();
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!HQ || !HQ->IsReady() || !PC || !PC->PlayerCameraManager) return;
	if (FVector::DistSquared2D(PC->PlayerCameraManager->GetCameraLocation(), HQ->GetActorLocation()) > FMath::Square(16000.0)) return;
	// fonts arrive a moment late: paint every sign a few times
	for (UWidgetComponent* W : Signs) if (W && ShowTime < 6) W->RequestRedraw();
	++ShowTime;
	// where the shelves stand now
	TMap<int32, FTransform> Shelf;
	for (const FTCPiece& P : HQ->Plan.Pieces) if (DutySame(P.Mesh, DutyShelf)) Shelf.Add(int32(P.Key >> 22), FTransform(P.T.GetRotation(), HQ->ToWorld(P.T.GetLocation())));
	for (TActorIterator<ATCBuildable> It(GetWorld()); It; ++It)
	{
		if (It->Id != TEXT("Duty_Shelf")) continue;
		const FTCRoom* R = It->Key ? nullptr : HQ->RoomAt(It->GetActorLocation() + FVector(0, 0, 60));
		const int32 Room = It->Key ? int32(It->Key >> 22) : R ? R->Id : 0;
		if (Room && !It->bHeld && !Shelf.Contains(Room)) Shelf.Add(Room, FTransform(It->GetActorRotation(), It->GetActorLocation()));
	}
	uint32 H = HashCombineFast(HQ->BuildSerial, GetTypeHash(int32(GS->Today.Theme)) + GS->Today.Day * 31 + int32(GS->Today.Power * 100) + (GS->Hours < GS->Today.Until ? 7 : 0));
	for (const FTCDirector& D : GS->Directors)
	{
		H = HashCombineFast(H, HashCombineFast(GetTypeHash(D.Name), D.Room * 16 + D.Plate));
		for (int32 i = 0; i < int32(ETCDeed::Count); ++i) H = HashCombineFast(H, D.Deeds[i]);
	}
	H = HashCombineFast(H, GetTypeHash(GS->Memory.Name) + GS->Memory.Day);
	for (const auto& S : Shelf) H = HashCombineFast(H, HashCombineFast(uint32(S.Key), GetTypeHash(FIntVector(S.Value.GetLocation() / 2.0)) + int32(S.Value.Rotator().Yaw)));
	if (H == Shown && Holder) return;
	Shown = H;
	ShowTime = 0;
	Clear();
	if (!Holder)
	{
		FActorSpawnParameters SP;
		SP.ObjectFlags |= RF_Transient;
		Holder = GetWorld()->SpawnActor<AActor>(SP);
		USceneComponent* Rt = NewObject<USceneComponent>(Holder, TEXT("Root"));
		Holder->SetRootComponent(Rt);
		Rt->RegisterComponent();
	}
	auto Put = [&](const TCHAR* M, const FTransform& T, float Far) -> UStaticMeshComponent*
	{
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(Holder);
		C->SetCanEverAffectNavigation(false);
		C->SetStaticMesh(TCCat::Mesh(M));
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetupAttachment(Holder->GetRootComponent());
		C->SetWorldTransform(T);
		C->SetCullDistance(Far);
		C->RegisterComponent();
		Things.Add(C);
		return C;
	};
	auto Sign = [&](const TSharedRef<SWidget>& W, const FTransform& T, const FVector2D& Px, double Cm, bool bSolid, float Glow)
	{
		if (!FSlateApplication::IsInitialized()) return;
		UWidgetComponent* C = NewObject<UWidgetComponent>(Holder);
		C->SetCanEverAffectNavigation(false);
		C->SetWidgetSpace(EWidgetSpace::World);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetGenerateOverlapEvents(false);
		C->SetCastShadow(false);
		C->SetTwoSided(false);
		C->SetBlendMode(bSolid ? EWidgetBlendMode::Opaque : EWidgetBlendMode::Transparent);
		C->SetBackgroundColor(bSolid ? FLinearColor::Black : FLinearColor::Transparent);
		C->SetTintColorAndOpacity(FLinearColor(Glow, Glow, Glow, 1.f));
		C->SetDrawSize(Px);
		C->SetPivot(FVector2D(.5, .5));
		C->SetWindowFocusable(false);
		C->SetManuallyRedraw(true);
		C->SetSlateWidget(W);
		C->SetupAttachment(Holder->GetRootComponent());
		C->SetWorldTransform(FTransform(T.GetRotation(), T.GetLocation(), FVector(Cm / Px.X)));
		C->SetCullDistance(3200.f);
		C->RegisterComponent();
		C->RequestRedraw();
		Signs.Add(C);
	};
	// ---- tools beside every elevator
	for (int32 F = HQ->Plan.Lowest; F <= HQ->Plan.Highest; ++F)
	{
		const FTransform T = TCDuty::Cabinet(F);
		Put(TEXT("Duty/SM_Duty_Cabinet"), FTransform(T.GetRotation(), HQ->ToWorld(T.GetLocation())), 7000.f);
	}
	// ---- names on the doors, trophies on the shelves
	for (const FTCRoom& R : HQ->Rooms)
	{
		if (R.Type != ETCRoom::Director || R.Built < 1.f) continue;
		const FTCDirector* D = GS->Directors.FindByPredicate([&](const FTCDirector& X) { return X.Room == R.Id; });
		FVector P, Way;
		if (DutyDoor(HQ, R.Id, P, Way))
		{
			// the walls of the basement are thicker, and so are the frames of its doors
			const FTransform T(FRotator(0, Way.Rotation().Yaw, 0), HQ->ToWorld(P + FVector(-Way.Y, Way.X, 0) * (R.Floor < 0 ? 122.0 : 101.0) + Way * (R.Floor < 0 ? 16.1 : 7.6) + FVector(0, 0, 153)));
			UStaticMeshComponent* C = Put(TEXT("Duty/SM_Duty_Nameplate"), T, 5000.f);
			const FString Name = D ? D->Name : FString(TEXT("FREE"));
			const TArray<TCStyles::FPlate>& Pls = TCStyles::Plates();
			const TCStyles::FPlate& Pl = Pls[D && Pls.IsValidIndex(D->Plate) ? D->Plate : 0];
			if (Pl.Wood) C->SetMaterialByName(TEXT("WoodDark"), TCCat::Material(Pl.Wood));
			if (Pl.Metal) C->SetMaterialByName(TEXT("Brass"), TCCat::Material(Pl.Metal));
			Sign(SNew(SBox).WidthOverride(808).HeightOverride(228).Padding(FMargin(26, 14))
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[SNew(STextBlock).Font(TCS::Font(26, true)).Text(FText::FromString(D ? TEXT("DIRECTOR") : TEXT("DIRECTOR'S OFFICE"))).ColorAndOpacity(Pl.Text * .7f)]
					+ SVerticalBox::Slot().FillHeight(1.f).HAlign(HAlign_Fill).VAlign(VAlign_Fill)[SNew(SScaleBox).Stretch(EStretch::ScaleToFit)[SNew(STextBlock).Font(TCS::Font(72, true)).Text(FText::FromString(Name)).ColorAndOpacity(Pl.Text)]]
				], FTransform(T.GetRotation(), T.TransformPosition(FVector(1.98, 0, 0))), FVector2D(808, 228), 40.4, true, 2.4f);
			FInfo& I = Infos.AddDefaulted_GetRef();
			I.Box = C->Bounds.GetBox().ExpandBy(4.0);
			I.Room = R.Id;
			I.Text = D ? FString::Printf(TEXT("%s's office"), *D->Name) : FString();
		}
		const FTransform* S = Shelf.Find(R.Id);
		if (!S || !D) continue;
		for (int32 i = 0; i < int32(ETCDeed::Count); ++i)
		{
			if (D->Deeds[i] < DutyFirst(ETCDeed(i))) continue;
			const int32 K = DutySlot[i];
			static const double Rows[] = {86.2, 127.2, 168.2};
			UStaticMeshComponent* C = Put(TCDuty::DeedMesh(ETCDeed(i)), FTransform(FRotator(0, 6.f * (i % 3 - 1), 0), FVector(2, -72.0 + 48.0 * (K % 4), Rows[K / 4])) * *S, 3000.f);
			FInfo& I = Infos.AddDefaulted_GetRef();
			I.Box = C->Bounds.GetBox();
			I.Text = FString::Printf(TEXT("%s: %d"), TCDuty::DeedName(ETCDeed(i)), D->Deeds[i]);
		}
	}
	// ---- the office that came before this one, in the lobby
	if (GS->Memory.Is()) for (const FTCPiece& P : HQ->Plan.Pieces)
	{
		if (!P.Key || !P.Mesh || !FCString::Strstr(P.Mesh, TEXT("SM_Fur_Poster"))) continue;
		const FTCRoom* R = HQ->RoomAt(HQ->ToWorld(P.T.GetLocation() + P.T.GetUnitAxis(EAxis::X) * 40.0 + FVector(0, 0, 60)));
		if (!R || R->Type != ETCRoom::Lobby) continue;
		const FTransform W(P.T.GetRotation(), HQ->ToWorld(P.T.GetLocation()));
		UStaticMeshComponent* C = Put(TEXT("Fun/SM_Fun_Portrait"), W, 9000.f);
		const FTCLost& L = GS->Memory;
		Sign(SNew(SBox).WidthOverride(1080).HeightOverride(210).Padding(FMargin(20, 8))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().FillHeight(1.f).HAlign(HAlign_Fill)[SNew(SScaleBox).Stretch(EStretch::ScaleToFit)[SNew(STextBlock).Font(TCS::Font(80, true)).Text(FText::FromString(L.Name)).ColorAndOpacity(FLinearColor(.02f, .010f, .003f))]]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[SNew(STextBlock).Font(TCS::Font(44, true)).Text(FText::FromString(FString::Printf(TEXT("%d days, %d people"), L.Day, L.People))).ColorAndOpacity(FLinearColor(.03f, .015f, .005f))]
			], FTransform(W.GetRotation(), W.TransformPositionNoScale(FVector(1.85, 0, 109))), FVector2D(1080, 210), 54.0, false, 1.f);
		FInfo& I = Infos.AddDefaulted_GetRef();
		I.Box = C->Bounds.GetBox();
		I.Text = FString::Printf(TEXT("%s. It stood for %d days, %d people lived there, %d Trollge fell."), *L.Name, L.Day, L.People, L.Kills);
		break;
	}
	// ---- the plan of the day, on an easel at the end of the meeting table
	for (const FTCPiece& P : HQ->Plan.Pieces)
	{
		const double Half = TCDuty::TableHalf(P.Mesh);
		if (Half <= 0.0) continue;
		const FTCRoom* R = HQ->RoomAt(HQ->ToWorld(P.T.GetLocation() + FVector(0, 0, 40)));
		if (!R || R->Type != ETCRoom::Meeting) continue;
		FTransform T;
		if (TCDuty::BoardAt(HQ, FTransform(P.T.GetRotation(), P.T.GetLocation()), Half, T))
		{
			const FVector At = T.GetLocation();
			const FTransform W(T.GetRotation(), HQ->ToWorld(At));
			Put(TEXT("Duty/SM_Duty_Board"), W, 5000.f);
			const bool bNow = GS->Today.Theme != ETCTheme::None && GS->Hours < GS->Today.Until;
			const FLinearColor Pen(.012f, .03f, .16f), Red(.42f, .012f, .01f);
			Sign(SNew(SBox).WidthOverride(1040).HeightOverride(740).Padding(FMargin(50, 40))
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).Font(TCS::Font(44, true)).Text(FText::FromString(TEXT("TODAY"))).ColorAndOpacity(Pen)]
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 24, 0, 0)[SNew(STextBlock).Font(TCS::Font(bNow ? 92 : 50, true)).Text(FText::FromString(bNow ? FString(TCDuty::ThemeName(GS->Today.Theme)).ToUpper() : FString(TEXT("What is today about?")))).ColorAndOpacity(Red)]
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 24, 0, 0)[SNew(STextBlock).AutoWrapText(true).Font(TCS::Font(36)).Text(FText::FromString(bNow ? TCDuty::ThemeGain(GS->Today.Theme, GS->Today.Power) + TEXT("\nuntil 20:00") : FString(TEXT("Briefing every morning, 5 to 12.\nPlease bring your own chair.")))).ColorAndOpacity(Pen)]
				], FTransform(FQuat(W.GetRotation()) * FQuat(FRotator(3.2, 0, 0)), W.TransformPosition(FVector(-2.1, 0, 124.2))), FVector2D(1040, 740), 104.0, false, 1.f);
		}
		break;
	}
}
