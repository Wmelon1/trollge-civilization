#include "TCSeat.h"
#include "TCBuildable.h"
#include "TCCharacter.h"
#include "TCGameState.h"
#include "TCNpc.h"
#include "TCOffice.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"

/** Where people sit on this furniture, relative to it: x, y and the way they face. */
static TConstArrayView<FVector> SeatsOf(const FString& Mesh)
{
	static const FVector One[] = {{0, 0, 0}}, Arm[] = {{8, 0, 0}}, Couch[] = {{12, -43, 0}, {12, 43, 0}}, Bench[] = {{2, -40, 0}, {2, 40, 0}};
	static const FVector Long[] = {{-72, -80, 0}, {-72, 0, 0}, {-72, 80, 0}, {72, -80, 180}, {72, 0, 180}, {72, 80, 180}}, Picnic[] = {{-73, -45, 0}, {-73, 45, 0}, {73, -45, 180}, {73, 45, 180}};
	if (Mesh.EndsWith(TEXT("SM_Fur_Chair")) || Mesh.EndsWith(TEXT("SM_Fur_OfficeChair")) || Mesh.EndsWith(TEXT("SM_Duty_Chair"))) return One;
	if (Mesh.EndsWith(TEXT("SM_Fur_Armchair"))) return Arm;
	if (Mesh.EndsWith(TEXT("SM_Obj_Couch"))) return Couch;
	if (Mesh.EndsWith(TEXT("SM_Obj_Bench"))) return Bench;
	if (Mesh.EndsWith(TEXT("SM_Fur_CafeteriaTable"))) return Long;
	if (Mesh.EndsWith(TEXT("SM_Obj_Table"))) return Picnic;
	return {};
}

void TCSeats::Near(const UObject* Ctx, const FVector& At, double R, TArray<FTCSeat>& Out)
{
	const UWorld* W = Ctx ? Ctx->GetWorld() : nullptr;
	if (!W) return;
	auto Add = [&](TConstArrayView<FVector> S, const FTransform& T)
	{
		if (T.GetUnitAxis(EAxis::Z).Z < .97) return;                         // tipped over
		const FTransform Flat(FRotator(0, T.Rotator().Yaw, 0), T.GetLocation());
		for (const FVector& Q : S)
		{
			FTCSeat X;
			X.P = Flat.TransformPosition(FVector(Q.X, Q.Y, 0));
			X.Yaw = float(FRotator::NormalizeAxis(Flat.Rotator().Yaw + Q.Z));
			if (FVector::DistSquared(X.P, At) < R * R) Out.Add(X);
		}
	};
	const double Wide = FMath::Square(R + 130.0);
	if (const ATCOffice* O = ATCOffice::Closest(Ctx, At, 14000.f); O && O->IsReady())
	{
		static TMap<const void*, TConstArrayView<FVector>> Known;
		const FVector L = O->ToLocal(At);
		for (const FTCPiece& P : O->Plan.Pieces)
		{
			if (!P.Key || FVector::DistSquared(P.T.GetLocation(), L) > Wide) continue;
			const TConstArrayView<FVector>* S = Known.Find(P.Mesh);
			if (!S) S = &Known.Add(P.Mesh, SeatsOf(P.Mesh));
			if (S->Num()) Add(*S, FTransform(P.T.GetRotation(), O->ToWorld(P.T.GetLocation())));
		}
	}
	for (TActorIterator<ATCBuildable> It(W); It; ++It)
	{
		const ATCBuildable* B = *It;
		if (B->bHeld || !B->Mesh || FVector::DistSquared(B->GetActorLocation(), At) > Wide) continue;
		if (const UStaticMesh* M = B->Mesh->GetStaticMesh()) Add(SeatsOf(M->GetName()), B->GetActorTransform());
		for (const UStaticMeshComponent* C : B->Chairs) if (C && C->GetStaticMesh()) Add(SeatsOf(C->GetStaticMesh()->GetName()), C->GetComponentTransform());
	}
}

bool TCSeats::Look(const UObject* Ctx, const FVector& From, const FVector& Dir, double Far, FTCSeat& Out)
{
	TArray<FTCSeat> L;
	Near(Ctx, From + Dir * 130.0 - FVector(0, 0, 60), 260.0, L);
	double Best = 1e18;
	for (const FTCSeat& S : L)
	{
		// from the edge of the seat to the top of the back
		const FVector F = FRotator(0, S.Yaw, 0).Vector();
		FVector A, B;
		FMath::SegmentDistToSegmentSafe(From, From + Dir * FMath::Min(Far + 25.0, 300.0), S.P + F * 12.0 + FVector(0, 0, 38), S.P - F * 14.0 + FVector(0, 0, 78), A, B);
		const double D = FVector::Dist(A, B);
		if (D < 27.0 && D < Best) { Best = D; Out = S; }
	}
	return Best < 1e17;
}

bool TCSeats::Taken(const UWorld* W, const FVector& P, bool bStaff, const ATCCharacter* Except)
{
	if (!W) return false;
	for (TActorIterator<ATCCharacter> It(W); It; ++It) if (*It != Except && It->Sit.b && FVector::DistSquared(It->Sit.P, P) < FMath::Square(38.0)) return true;
	const ATCGameState* GS = bStaff ? W->GetGameState<ATCGameState>() : nullptr;
	if (GS) for (const auto& N : GS->Npcs) if (N.IsValid() && !N->bDead && FVector::DistSquared(N->GetActorLocation(), P) < FMath::Square(38.0)) return true;
	return false;
}
