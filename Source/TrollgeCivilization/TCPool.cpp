#include "TCPlay.h"
#include "TrollgeCivilization.h"
#include "TCCatalog.h"
#include "TCCharacter.h"
#include "TCFx.h"
#include "TCGameState.h"
#include "TCPlayerController.h"
#include "TCProfile.h"
#include "TCSettings.h"
#include "Camera/CameraTypes.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerState.h"
#include "Net/UnrealNetwork.h"

namespace
{
	// centimetres; the origin is the middle of the cloth
	constexpr double PoolX = 112.0, PoolY = 56.0, PoolR = 2.86, PoolCloth = 80.0, PoolStep = 1.0 / 480.0, PoolG = 981.0;
	constexpr double PoolFast = 640.0;
	struct FPoolHole { FVector2D P; double R; };
	const FPoolHole PoolHoles[6] = {{FVector2D(-113.8, -57.8), 6.6}, {FVector2D(0, -60.6), 6.2}, {FVector2D(113.8, -57.8), 6.6}, {FVector2D(-113.8, 57.8), 6.6}, {FVector2D(0, 60.6), 6.2}, {FVector2D(113.8, 57.8), 6.6}};
	// the ends of the cushions beside the pockets
	constexpr double PoolCorner = 8.3, PoolSide = 6.7;
	const FVector2D PoolSpot(-56.0, 0.0), PoolFoot(56.0, 0.0);
}

// ================================================================== the balls
void FTCPoolSim::Set(const TArray<FTCBall>& L)
{
	for (int32 i = 0; i < 16; ++i) { B[i] = FBall(); if (L.IsValidIndex(i)) { B[i].P = FVector2D(L[i].P); B[i].bIn = L[i].bIn; } }
	bMoving = false;
	T = Rest = 0.0;
}

void FTCPoolSim::Get(TArray<FTCBall>& L) const
{
	L.SetNum(16);
	for (int32 i = 0; i < 16; ++i) { L[i].P = FVector2f(B[i].P); L[i].bIn = B[i].bIn; }
}

void FTCPoolSim::Rack(TArray<FTCBall>& L)
{
	L.Reset();
	L.SetNum(16);
	L[0].P = FVector2f(PoolSpot);
	static const int32 Order[15] = {1, 9, 2, 10, 8, 3, 11, 7, 14, 4, 5, 13, 15, 6, 12};
	int32 n = 0;
	for (int32 r = 0; r < 5; ++r) for (int32 k = 0; k <= r; ++k)
		L[Order[n++]].P = FVector2f(FVector2D(PoolFoot.X + r * PoolR * 1.7340, (k - r * .5) * PoolR * 2.004));
}

void FTCPoolSim::Strike(const FTCStroke& S)
{
	const double A = FMath::DegreesToRadians(double(S.Yaw)), V = 30.0 + (PoolFast - 30.0) * FMath::Pow(double(FMath::Clamp(S.Power, 0.f, 1.f)), 1.5);
	const FVector2D D(FMath::Cos(A), FMath::Sin(A));
	// a tip that meets the ball above or below its middle makes it roll at once, or roll backwards
	const FVector2D Sp(FMath::Clamp(double(S.Spin.X), -1.0, 1.0), FMath::Clamp(double(S.Spin.Y), -1.0, 1.0));
	B[0].V = D * V;
	B[0].S = D * V * (Sp.Y * 1.05);
	B[0].W = -Sp.X * V * .9;
	bMoving = true;
	T = Rest = 0.0;
	FirstHit = 0;
	Noises.Add({3, B[0].P, float(FMath::Clamp(V / 420.0, .12, 1.0))});
}

void FTCPoolSim::Step()
{
	// ---- cloth: a ball slides until it rolls, and then it rolls for a long time
	bMoving = false;
	for (FBall& X : B)
	{
		if (X.bIn) continue;
		const FVector2D U = X.V - X.S;
		const double Slip = U.Size();
		if (Slip > .5)
		{
			const double D = FMath::Min(.20 * PoolG * PoolStep, Slip / 3.5);
			const FVector2D N = U / Slip;
			X.V -= N * D;
			X.S += N * (2.5 * D);
		}
		else
		{
			X.V = X.S = (X.V * 5.0 + X.S * 2.0) / 7.0;
			const double Sp = X.V.Size(), D = .0105 * PoolG * PoolStep;
			if (Sp <= D * 1.5) X.V = X.S = FVector2D::ZeroVector;
			else { X.V *= (Sp - D) / Sp; X.S = X.V; }
		}
		X.W = FMath::Sign(X.W) * FMath::Max(0.0, FMath::Abs(X.W) - 22.0 * PoolStep);
		X.P += X.V * PoolStep;
		if (!X.V.IsZero() || !X.S.IsZero()) bMoving = true;
	}
	// ---- each other
	for (int32 i = 0; i < 16; ++i) for (int32 k = i + 1; k < 16; ++k)
	{
		FBall &A = B[i], &C = B[k];
		if (A.bIn || C.bIn) continue;
		const FVector2D D = C.P - A.P;
		const double L2 = D.SizeSquared();
		if (L2 >= 4 * PoolR * PoolR || L2 < 1e-9) continue;
		const double L = FMath::Sqrt(L2);
		const FVector2D N = D / L;
		const double Deep = (2 * PoolR - L) * .5;
		A.P -= N * Deep;
		C.P += N * Deep;
		const double V = (A.V - C.V) | N;
		if (V <= 0.0) continue;
		const FVector2D J = N * (V * .5 * (1.0 + .955));
		A.V -= J;
		C.V += J;
		if (i == 0 && !FirstHit) FirstHit = k;
		if (V > 5.0) Noises.Add({0, A.P + N * PoolR, float(FMath::Clamp(V / 330.0, .04, 1.0))});
	}
	// ---- cushions, their ends, and the pockets
	for (FBall& X : B)
	{
		if (X.bIn) continue;
		for (int32 h = 0; h < 6; ++h)
		{
			const FVector2D D = X.P - PoolHoles[h].P;
			const bool bOut = h == 1 || h == 4 ? FMath::Abs(X.P.Y) > PoolY + 1.6 && FMath::Abs(X.P.X) < PoolSide + 2 : FMath::Abs(X.P.X) > PoolX + .8 && FMath::Abs(X.P.Y) > PoolY - PoolCorner - 2 && D.X * PoolHoles[h].P.X > -1e9 && FVector2D::DistSquared(X.P, PoolHoles[h].P) < 200.0;
			const bool bOut2 = !(h == 1 || h == 4) && FMath::Abs(X.P.Y) > PoolY + .8 && FVector2D::DistSquared(X.P, PoolHoles[h].P) < 200.0;
			if (D.SizeSquared() > FMath::Square(PoolHoles[h].R - 1.1) && !((bOut || bOut2) && D.SizeSquared() < 200.0)) continue;
			Noises.Add({2, PoolHoles[h].P, float(FMath::Clamp(X.V.Size() / 260.0, .25, 1.0))});
			X.bIn = true;
			X.Pocket = h;
			X.P = PoolHoles[h].P;
			X.V = X.S = FVector2D::ZeroVector;
			X.W = 0.0;
			break;
		}
		if (X.bIn) continue;
		auto Bounce = [&](const FVector2D& N, double E)
		{
			const double V = X.V | N;
			if (V >= 0.0) return;
			const FVector2D Tg(-N.Y, N.X);
			double Vt = X.V | Tg;
			// side makes it leave the cushion at another angle
			const double Push = FMath::Clamp((X.W - Vt) * .16, -.28 * FMath::Abs(V), .28 * FMath::Abs(V));
			Vt = Vt * .965 + Push;
			X.W -= Push * 1.6;
			X.V = N * (-V * E) + Tg * Vt;
			X.S = N * ((X.S | N) * -.25) + Tg * ((X.S | Tg) * .8);
			if (-V > 6.0) Noises.Add({1, X.P - N * PoolR, float(FMath::Clamp(-V / 330.0, .05, 1.0))});
		};
		const double Fast = X.V.Size(), E = FMath::GetMappedRangeValueClamped(FVector2D(60, 600), FVector2D(.84, .66), Fast);
		const bool bLong = FMath::Abs(X.P.X) < PoolX - PoolCorner && FMath::Abs(X.P.X) > PoolSide, bShort = FMath::Abs(X.P.Y) < PoolY - PoolCorner;
		if (bLong && FMath::Abs(X.P.Y) > PoolY - PoolR) { const double Sg = FMath::Sign(X.P.Y); X.P.Y = Sg * (PoolY - PoolR); Bounce(FVector2D(0, -Sg), E); }
		if (bShort && FMath::Abs(X.P.X) > PoolX - PoolR) { const double Sg = FMath::Sign(X.P.X); X.P.X = Sg * (PoolX - PoolR); Bounce(FVector2D(-Sg, 0), E); }
		// a pocket rattles
		const FVector2D Ends[2] = {FVector2D(FMath::Sign(X.P.X) * (FMath::Abs(X.P.X) < 40 ? PoolSide : PoolX - PoolCorner), FMath::Sign(X.P.Y) * PoolY), FVector2D(FMath::Sign(X.P.X) * PoolX, FMath::Sign(X.P.Y) * (PoolY - PoolCorner))};
		for (const FVector2D& Q : Ends)
		{
			const FVector2D D = X.P - Q;
			const double L = D.Size();
			if (L >= PoolR || L < 1e-6) continue;
			X.P = Q + D / L * PoolR;
			Bounce(D / L, .58);
		}
	}
	T += PoolStep;
	if (T > 30.0) { for (FBall& X : B) X.V = X.S = FVector2D::ZeroVector; bMoving = false; }
}

void FTCPoolSim::Run(double Dt)
{
	Rest = FMath::Min(Rest + Dt, .25);
	while (bMoving && Rest >= PoolStep) { Rest -= PoolStep; Step(); }
}

int32 FTCPoolSim::Look(const FVector2D& Dir, FVector2D& At) const
{
	double Best = 1e9;
	int32 Hit = -1;
	const FVector2D P = B[0].P;
	for (int32 i = 1; i < 16; ++i)
	{
		if (B[i].bIn) continue;
		const FVector2D D = B[i].P - P;
		const double Al = D | Dir, Off2 = D.SizeSquared() - Al * Al;
		if (Al <= 0 || Off2 >= 4 * PoolR * PoolR) continue;
		const double L = Al - FMath::Sqrt(4 * PoolR * PoolR - Off2);
		if (L < Best) { Best = L; Hit = i; }
	}
	if (Hit < 0)
	{
		if (FMath::Abs(Dir.X) > 1e-6) Best = FMath::Min(Best, (FMath::Sign(Dir.X) * (PoolX - PoolR) - P.X) / Dir.X);
		if (FMath::Abs(Dir.Y) > 1e-6) Best = FMath::Min(Best, (FMath::Sign(Dir.Y) * (PoolY - PoolR) - P.Y) / Dir.Y);
	}
	At = P + Dir * FMath::Max(0.0, Best);
	return Hit;
}

// ================================================================== the table
ATCPool::ATCPool()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	bAlwaysRelevant = false;
	SetNetCullDistanceSquared(FMath::Square(9000.f));
	SetNetUpdateFrequency(20.f);
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetReplicatingMovement(true);
	FTCPoolSim::Rack(Balls);
	for (int32 i = 0; i < 16; ++i) { Drawn[i] = FVector2D(Balls[i].P); Turned[i] = FQuat::Identity; Sink[i] = 0.f; }
}

void ATCPool::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ATCPool, Balls);
	DOREPLIFETIME(ATCPool, Stroke);
	DOREPLIFETIME(ATCPool, Players);
	DOREPLIFETIME(ATCPool, Turn);
	DOREPLIFETIME(ATCPool, AimYaw);
	DOREPLIFETIME(ATCPool, AimPull);
	DOREPLIFETIME(ATCPool, Say);
}

void ATCPool::BeginPlay()
{
	Super::BeginPlay();
	Sim.Set(Balls);
	Done = Stroke.Serial;
	if (GetNetMode() == NM_DedicatedServer) return;
	auto Make = [&](const FString& M) -> UStaticMeshComponent*
	{
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
		C->SetStaticMesh(TCCat::Mesh(M));
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCanEverAffectNavigation(false);
		C->SetupAttachment(RootComponent);
		C->SetCullDistance(6000.f);
		C->RegisterComponent();
		return C;
	};
	for (int32 i = 0; i < 16; ++i)
	{
		Ball.Add(Make(FString::Printf(TEXT("Fun/SM_Fun_Ball%02d"), i)));
		FRandomStream R(i * 77 + 5);
		Turned[i] = FQuat(FRotator(R.FRandRange(-180, 180), R.FRandRange(-180, 180), R.FRandRange(-180, 180)));
		Drawn[i] = FVector2D(Balls[i].P);
	}
	Cue = Make(TEXT("Fun/SM_Fun_Cue"));
	Cue->SetVisibility(false);
	for (int32 i = 0; i < 3; ++i)
	{
		UStaticMeshComponent* G = Make(i == 2 ? TEXT("Fun/SM_Fun_Ball00") : TEXT("Basic/SM_Cube"));
		G->SetCastShadow(false);
		G->SetMaterial(0, TCCat::Material(i == 2 ? TEXT("MI_Glass") : TEXT("MI_EmitWhite")));
		G->SetVisibility(false);
		Guide.Add(G);
	}
	Picture(0.f);
}

void ATCPool::EndPlay(const EEndPlayReason::Type Reason)
{
	if (HasAuthority()) for (const FTCPoolPlayer& P : Players) if (IsValid(P.Who) && P.Who->Pool == this) { P.Who->Pool = nullptr; P.Who->OnRep_Pool(); }
	Super::EndPlay(Reason);
}

FVector ATCPool::World(const FVector2D& P, double Up) const { return GetActorTransform().TransformPosition(FVector(P.X, P.Y, PoolCloth + PoolR + Up)); }

void ATCPool::Join(ATCCharacter* C)
{
	if (!C || !C->GetPlayerState() || C->Pool) return;
	if (Players.Num() >= 8) { C->ClientNote(TEXT("Eight people round one table is enough."), 1); return; }
	FTCPoolPlayer& P = Players.AddDefaulted_GetRef();
	P.Who = C;
	P.Name = C->GetPlayerState()->GetPlayerName();
	if (Players.Num() == 1) { Turn = 0; Say = TEXT("Every ball is a point, and another turn."); }
	C->Pool = this;
	C->OnRep_Pool();
	C->ForceNetUpdate();
	ForceNetUpdate();
}

void ATCPool::Leave(ATCCharacter* C)
{
	const int32 I = Players.IndexOfByPredicate([C](const FTCPoolPlayer& P) { return P.Who == C; });
	if (C && C->Pool == this) { C->Pool = nullptr; C->OnRep_Pool(); C->ForceNetUpdate(); }
	if (I == INDEX_NONE) return;
	const bool bHis = Turn == I;
	Players.RemoveAt(I);
	if (Players.Num() == 0) { Turn = 0; Say.Empty(); }
	else if (I < Turn || Turn >= Players.Num()) Turn = uint8(bHis ? 0 : Turn - 1);
	AimPull = 0;
	ForceNetUpdate();
}

void ATCPool::Shoot(ATCCharacter* C, float Yaw, float Power, const FVector2f& Spin)
{
	if (!HasAuthority() || !MyTurn(C) || !bSettled || !FMath::IsFinite(Yaw) || !FMath::IsFinite(Power) || Spin.ContainsNaN()) return;
	Stroke.Yaw = Yaw;
	Stroke.Power = FMath::Clamp(Power, .02f, 1.f);
	Stroke.Spin = Spin;
	++Stroke.Serial;
	AimYaw = Yaw;
	AimPull = 0;
	bSettled = false;
	OnRep_Stroke();
	ForceNetUpdate();
}

void ATCPool::OnRep_Stroke()
{
	if (Stroke.Serial == Done || !HasActorBegunPlay()) return;
	Done = Stroke.Serial;
	Sim.Set(Balls);
	StrikeT = .09f;
	bSettled = false;
}

void ATCPool::OnRep_Balls()
{
	// a stroke under way ends in the same picture
	if (!Rolling()) Sim.Set(Balls);
}

/** Server: everything lies still. */
void ATCPool::Settle()
{
	bSettled = true;
	TArray<FTCBall> Was = Balls;
	Sim.Get(Balls);
	if (!Players.IsValidIndex(Turn)) { if (Balls[0].bIn) FTCPoolSim::Rack(Balls); Sim.Set(Balls); ForceNetUpdate(); return; }
	FTCPoolPlayer& P = Players[Turn];
	int32 N = 0, Left = 0;
	for (int32 i = 1; i < 16; ++i) { N += Balls[i].bIn && !Was[i].bIn; Left += !Balls[i].bIn; }
	const bool bFoul = Balls[0].bIn;
	bool bNext = N == 0 || bFoul;
	if (bFoul)
	{
		P.Points = FMath::Max(0, P.Points - 1);
		Say = FString::Printf(TEXT("%s: the white ball does not count. -1"), *P.Name);
		// back on its spot, or beside it
		Balls[0].bIn = false;
		FVector2D S = PoolSpot;
		for (int32 k = 0; k < 60; ++k)
		{
			S = PoolSpot + FVector2D(-(k / 10) * 3.0, (k % 2 ? 1 : -1) * ((k % 10 + 1) / 2) * 6.0);
			bool bFree = true;
			for (int32 i = 1; i < 16; ++i) bFree &= Balls[i].bIn || FVector2D::DistSquared(FVector2D(Balls[i].P), S) > FMath::Square(2 * PoolR + .2);
			if (bFree) break;
		}
		Balls[0].P = FVector2f(S);
	}
	else if (N)
	{
		P.Points += N;
		P.Run += N;
		P.Best = FMath::Max(P.Best, P.Run);
		Say = N > 1 ? FString::Printf(TEXT("%s: %d at once! %d in a row"), *P.Name, N, P.Run) : P.Run > 1 ? FString::Printf(TEXT("%s: %d in a row"), *P.Name, P.Run) : FString::Printf(TEXT("%s pots one"), *P.Name);
		TCAwards::Give(P.Who, TEXT("Pool"), P.Run, true);
	}
	else Say = FString();
	if (bNext)
	{
		if (P.Run > 0)
		{
			const int32 At = TCScores::Enter(ATCGameState::Get(this), ETCGame::Pool, P.Name, P.Run);
			if (At) TCAwards::Champion(P.Who);
		}
		P.Run = 0;
		Turn = uint8((Turn + 1) % Players.Num());
		if (Players.Num() > 1) Say = (Say.IsEmpty() ? FString() : Say + TEXT("   ")) + FString::Printf(TEXT("%s is next"), *Players[Turn].Name);
	}
	if (Left == 0)
	{
		const FTCPoolPlayer* Top = &Players[0];
		for (const FTCPoolPlayer& Q : Players) if (Q.Points > Top->Points) Top = &Q;
		Say = Players.Num() > 1 ? FString::Printf(TEXT("%s wins with %d. New rack!"), *Top->Name, Top->Points) : FString::Printf(TEXT("The table is clear: %d. New rack!"), Top->Points);
		if (Players.Num() > 1) for (FTCPoolPlayer& Q : Players) Q.Points = 0;
		const FTCBall White = Balls[0];
		FTCPoolSim::Rack(Balls);
		if (FVector2D(White.P).X < 30.f) Balls[0].P = White.P;
	}
	Sim.Set(Balls);
	ForceNetUpdate();
}

void ATCPool::Tick(float Dt)
{
	Super::Tick(Dt);
	if (StrikeT > 0.f)
	{
		StrikeT -= Dt;
		if (StrikeT <= 0.f) { StrikeT = 0.f; Sim.Strike(Stroke); }
	}
	else if (Sim.bMoving) Sim.Run(Dt);
	if (HasAuthority())
	{
		if (!bSettled && !Rolling()) Settle();
		for (int32 i = Players.Num() - 1; i >= 0; --i)
		{
			ATCCharacter* C = Players[i].Who;
			if (!IsValid(C)) { Players.RemoveAt(i); if (Turn >= Players.Num()) Turn = 0; ForceNetUpdate(); }
			else if (C->bDown || C->Vehicle || C->Sit.b || C->Carry || !C->Reach(GetActorLocation() + FVector(0, 0, 88), 700.f)) Leave(C);
		}
		// nobody plays any more: somebody tidies up
		IdleT = Players.Num() ? 0.f : IdleT + Dt;
		if (IdleT > 180.f && bSettled) { IdleT = 0.f; TArray<FTCBall> L; FTCPoolSim::Rack(L); if (FVector2f::DistSquared(L[1].P, Balls[1].P) > 1.f || Balls[1].bIn || FVector2f::DistSquared(L[0].P, Balls[0].P) > 1.f) { Balls = L; Sim.Set(L); ForceNetUpdate(); } }
	}
	if (GetNetMode() != NM_DedicatedServer) Picture(Dt);
}

void ATCPool::Place(int32 I, const FVector2D& P)
{
	// what a ball travels it also turns
	const FVector2D D = P - Drawn[I];
	const double L = D.Size();
	if (L > .001 && L < 60.0) Turned[I] = FQuat(FVector(-D.Y, D.X, 0) / L, L / PoolR) * Turned[I];
	Drawn[I] = P;
}

void ATCPool::Picture(float Dt)
{
	UTCFx* Fx = UTCFx::Get(this);
	for (const FTCPoolSim::FNoise& N : Sim.Noises)
	{
		static const TCHAR* const Name[] = {TEXT("PoolHit"), TEXT("PoolRail"), TEXT("PoolPocket"), TEXT("PoolCue")};
		if (Fx) Fx->PlayAt(Name[N.Kind], World(N.P), N.Loud * .9f, TC::Rnd(.94, 1.06), 1800.f);
	}
	Sim.Noises.Reset();
	if (Ball.Num() < 16) return;
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const ATCCharacter* Me = PC ? Cast<ATCCharacter>(PC->GetPawn()) : nullptr;
	for (int32 i = 0; i < 16; ++i)
	{
		const FTCPoolSim::FBall& X = Sim.B[i];
		Place(i, X.P);
		Sink[i] = X.bIn ? FMath::Min(1.f, Sink[i] + Dt * 5.f) : 0.f;
		const bool b = Sink[i] < 1.f;
		if (Ball[i]->IsVisible() != b) Ball[i]->SetVisibility(b);
		if (b) Ball[i]->SetRelativeLocationAndRotation(FVector(X.P.X, X.P.Y, PoolCloth + PoolR - Sink[i] * Sink[i] * 16.0), Turned[i]);
	}
	const FTCPoolPlayer* P = Current();
	const bool bMine = P && Me && P->Who == Me, bCue = P && !Sim.bMoving && !Sim.B[0].bIn;
	Cue->SetVisibility(bCue);
	const bool bAim = bCue && bMine && StrikeT <= 0.f;
	for (UStaticMeshComponent* G : Guide) G->SetVisibility(false);
	if (!bCue) return;
	const float Yaw = StrikeT > 0.f ? Stroke.Yaw : bMine ? MyYaw : AimYaw;
	const float Pull = StrikeT > 0.f ? Stroke.Power * (StrikeT / .09f) : bMine ? MyPower : AimPull / 255.f;
	Swing = FMath::FInterpTo(Swing, Pull, Dt, StrikeT > 0.f ? 60.f : 14.f);
	const FVector2D D(FMath::Cos(FMath::DegreesToRadians(double(Yaw))), FMath::Sin(FMath::DegreesToRadians(double(Yaw))));
	const FVector2D O = Sim.B[0].P;
	// over the cushion behind the white ball
	double Behind = 1e9;
	if (FMath::Abs(D.X) > 1e-6) Behind = FMath::Min(Behind, (O.X + FMath::Sign(D.X) * PoolX) / D.X);
	if (FMath::Abs(D.Y) > 1e-6) Behind = FMath::Min(Behind, (O.Y + FMath::Sign(D.Y) * PoolY) / D.Y);
	const double Tilt = FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan2(4.6, FMath::Max(1.0, Behind))), 4.0, 32.0);
	const FVector2f Sp = bMine ? MySpin : FVector2f::ZeroVector;
	const FVector Tip = FVector(O.X - D.Y * -Sp.X * -1.5, O.Y + D.X * -Sp.X * 1.5, PoolCloth + PoolR + Sp.Y * 1.5);
	const FRotator R(-Tilt, Yaw, 0);
	Cue->SetRelativeLocationAndRotation(Tip - R.Vector() * (PoolR + .9 + Swing * 21.0), R);
	if (!bAim) return;
	// where it goes, and where the first ball goes
	FVector2D At;
	const int32 Hit = Sim.Look(D, At);
	auto Line3 = [&](int32 I, const FVector2D& A, const FVector2D& B, double Wide)
	{
		const FVector2D M = (A + B) * .5, V = B - A;
		if (V.Size() < .5) return;
		Guide[I]->SetVisibility(true);
		Guide[I]->SetRelativeTransform(FTransform(FRotator(0, FMath::RadiansToDegrees(FMath::Atan2(V.Y, V.X)), 0), FVector(M.X, M.Y, PoolCloth + .12), FVector(V.Size(), Wide, .06) / 100.0));
	};
	Line3(0, O + D * (PoolR + .5), At, .28);
	if (Hit > 0)
	{
		const FVector2D N = (Sim.B[Hit].P - At).GetSafeNormal();
		Line3(1, Sim.B[Hit].P + N * PoolR, Sim.B[Hit].P + N * (PoolR + 6.0 + 26.0 * FMath::Max(0.0, N | D)), .28);
	}
	Guide[2]->SetVisibility(true);
	Guide[2]->SetRelativeLocation(FVector(At.X, At.Y, PoolCloth + PoolR));
	Guide[2]->SetRelativeScale3D(FVector(.98));
}

// ================================================================== hands and eyes
void ATCPool::Input(ATCCharacter* C, ATCPlayerController* PC, float Dt)
{
	const UTCSettings& S = UTCSettings::Get();
	auto Down = [&](const TCHAR* A) { const FKey K = S.Key(A); return K.IsValid() && PC->IsInputKeyDown(K); };
	auto Hit = [&](const TCHAR* A) { const FKey K = S.Key(A); return K.IsValid() && PC->WasInputKeyJustPressed(K); };
	if (Hit(TEXT("Use"))) { MyPower = 0.f; bHold = false; PC->ServerPool(1, 0.f, 0.f, FVector2f::ZeroVector); return; }
	float MX = 0, MY = 0;
	PC->GetInputMouseDelta(MX, MY);
	const float Sens = S.Sensitivity * 1.15f * (Down(TEXT("Aim")) ? .12f : .55f);
	MyPitch = FMath::Clamp(MyPitch - MY * Sens * (S.bInvertY ? -1.f : 1.f), 9.f, 78.f);
	if (!MyTurn(C)) { MyOrbit += MX * Sens; MyPower = 0.f; bHold = false; return; }
	// the closer the other ball is to its limit, the finer the hand has to be
	if (!bHold || Down(TEXT("Aim"))) MyYaw = FRotator::NormalizeAxis(MyYaw + MX * Sens * .6f);
	const float Wh = (PC->WasInputKeyJustPressed(EKeys::MouseScrollUp) ? 1.f : 0.f) - (PC->WasInputKeyJustPressed(EKeys::MouseScrollDown) ? 1.f : 0.f);
	MySpin.Y = FMath::Clamp(MySpin.Y + Wh * .2f, -.8f, .8f);
	MySpin.X = FMath::Clamp(MySpin.X + ((Down(TEXT("Right")) ? 1.f : 0.f) - (Down(TEXT("Left")) ? 1.f : 0.f)) * Dt * 1.2f, -.8f, .8f);
	if (Hit(TEXT("Back"))) MySpin = FVector2f::ZeroVector;
	if (MySpin.Size() > .8f) MySpin = MySpin.GetSafeNormal() * .8f;
	const bool bFire = Down(TEXT("Fire"));
	if (bFire && !bHold && Hit(TEXT("Fire"))) { bHold = true; Kick = 0.f; }
	if (bHold && bFire)
	{
		// back and forth, let go at the right moment
		Kick += Dt * .85f;
		const float K = FMath::Fmod(Kick, 2.f);
		MyPower = K < 1.f ? K : 2.f - K;
	}
	else if (bHold)
	{
		bHold = false;
		if (MyPower > .03f) PC->ServerPool(2, MyYaw, MyPower, MySpin);
		MyPower = 0.f;
		MySpin = FVector2f::ZeroVector;
		MyOrbit = 0.f;
		return;
	}
	SendWait -= Dt;
	if (SendWait <= 0.f) { SendWait = .1f; PC->ServerPoolAim(MyYaw, uint8(MyPower * 255.f)); }
}

void ATCPool::View(const ATCCharacter* C, float Dt, FMinimalViewInfo& Out)
{
	const FTransform T = GetActorTransform();
	FVector P, At;
	if (MyTurn(C))
	{
		// behind the cue, looking along it
		const FVector O = World(Sim.B[0].P), D = T.TransformVectorNoScale(FRotator(0, MyYaw, 0).Vector());
		const double A = FMath::DegreesToRadians(double(MyPitch)), Far = 78.0 + MyPitch * 1.5;
		P = O - D * (FMath::Cos(A) * Far) + FVector(0, 0, FMath::Sin(A) * Far + 6.0);
		At = O + D * (46.0 - MyPitch * .4) + FVector(0, 0, 2.0);
	}
	else
	{
		const FTCPoolPlayer* Q = Current();
		const float Base = Q && Q->Who == C ? Stroke.Yaw : AimYaw * .15f;
		const FVector D = T.TransformVectorNoScale(FRotator(0, Base + MyOrbit, 0).Vector());
		const double A = FMath::DegreesToRadians(FMath::Clamp(double(MyPitch) + 22.0, 34.0, 80.0));
		P = World(FVector2D::ZeroVector) - D * (FMath::Cos(A) * 235.0) + FVector(0, 0, FMath::Sin(A) * 215.0);
		At = World(FVector2D::ZeroVector);
	}
	if (!bCam) { bCam = true; CamP = P; CamAt = At; }
	const float K = MyTurn(C) ? 11.f : 4.f;
	CamP = FMath::VInterpTo(CamP, P, Dt, K);
	CamAt = FMath::VInterpTo(CamAt, At, Dt, K);
	Out.Location = CamP;
	Out.Rotation = (CamAt - CamP).Rotation();
	Out.FOV = 62.f;
	Out.bUseFirstPersonParameters = false;
}

bool ATCPool::Advice(float& Yaw, float& Power) const
{
	double Best = 0.0;
	const FVector2D O = Sim.B[0].P;
	for (int32 i = 1; i < 16; ++i)
	{
		if (Sim.B[i].bIn) continue;
		for (const FPoolHole& H : PoolHoles)
		{
			const FVector2D Goal = H.P * FVector2D(.985, .97), Way = Goal - Sim.B[i].P, N = Way.GetSafeNormal(), G = Sim.B[i].P - N * 2 * PoolR, D = (G - O).GetSafeNormal();
			const double Cut = D | N;
			if (Cut < .25) continue;
			// side pockets only take what comes from the front
			if (FMath::Abs(H.P.X) < 1 && FMath::Abs(N.Y) < .6) continue;
			bool bFree = true;
			for (int32 k = 1; k < 16 && bFree; ++k)
			{
				if (Sim.B[k].bIn || k == i) continue;
				bFree &= FMath::PointDistToSegment(FVector(Sim.B[k].P, 0), FVector(Sim.B[i].P, 0), FVector(Goal, 0)) > 2 * PoolR + .1 && FMath::PointDistToSegment(FVector(Sim.B[k].P, 0), FVector(O, 0), FVector(G, 0)) > 2 * PoolR + .1;
			}
			if (!bFree) continue;
			const double Score = Cut / (1.0 + (Way.Size() + (G - O).Size()) / 160.0);
			if (Score <= Best) continue;
			Best = Score;
			Yaw = float(FMath::RadiansToDegrees(FMath::Atan2(D.Y, D.X)));
			Power = float(FMath::Clamp(.26 + (Way.Size() / Cut + (G - O).Size() * .5) / 420.0, .3, .75));
		}
	}
	return Best > 0.0;
}
