#include "TCSoldier.h"
#include "TrollgeCivilization.h"
#include "TCAnim.h"
#include "TCCatalog.h"
#include "TCCharacter.h"
#include "TCCommand.h"
#include "TCFx.h"
#include "TCGameState.h"
#include "TCNpc.h"
#include "TCOffice.h"
#include "TCTerrain.h"
#include "TCTrollge.h"
#include "TCVehicle.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NavigationSystem.h"

UTCSoldier::UTCSoldier() { PrimaryComponentTick.bCanEverTick = false; }
ATCNpc* UTCSoldier::Npc() const { return Cast<ATCNpc>(GetOwner()); }

void UTCSoldier::Setup(uint64 Mods, bool bNew)
{
	const uint64 Was = S.Mods;
	S = TCLab::Sum(Mods);
	if (Was == Mods && Worn.Num()) return;
	if (!bNew) { Tall = S.Height; Bulk = S.Bulk; }
	if (GetNetMode() != NM_DedicatedServer) Wear();
	if (bNew) for (FWorn& W : Worn) if (W.Pop < .5f) W.Pop = 0.f; else W.Pop = 1.f;
	else for (FWorn& W : Worn) W.Pop = 1.f;
}

// ================================================================== the fighter (server)
AActor* UTCSoldier::Leader(const FTCPerson& P) const
{
	ATCNpc* N = Npc();
	if (P.Squad)
	{
		FTCSquad* Q = ATCGameState::Get(N)->Squad(P.Squad);
		return Q && Q->Order == ETCSquadOrder::Follow ? Q->Leader.Get() : nullptr;
	}
	return P.Order == ETCTask::Follow ? N->Leader.Get() : nullptr;
}

float UTCSoldier::Power(const FTCPerson& P) const
{
	const ATCGameState* GS = ATCGameState::Get(this);
	return (P.Health < 50.f && S.Has(ETCMod::Adrenal) ? 2.f : 1.f) * (GS->HasTech(TEXT("sup_titan")) ? 2.f : 1.f) * (GS->HasTech(TEXT("sup_training")) ? 1.2f : 1.f);
}

float UTCSoldier::Threat() const { return (1.15f + .10f * S.Num) * (S.Has(ETCMod::Pheromones) ? 4.f : 1.f); }

void UTCSoldier::Tell(ETCPower K, std::initializer_list<FVector> Pts) const
{
	TArray<FVector_NetQuantize> L;
	for (const FVector& P : Pts) L.Add(P);
	Npc()->MulticastPower(uint8(K), L);
}

TArray<int32> UTCSoldier::Foes(const FVector& C, float R, float Up) const
{
	TArray<int32> L;
	ATCTrollgeManager* TM = ATCTrollgeManager::Get(this);
	if (!TM) return L;
	TM->InRadius(C, R + 200.f, L);
	L.RemoveAll([&](int32 I)
	{
		const FTCTroll& T = TM->Trolls[I];
		if (!ATCTrollgeManager::IsHostile(T.Phase) || T.Hp <= 0.f || T.State == ETCTrollState::Reforming || T.State == ETCTrollState::Mutating) return true;
		const double H = ATCTrollgeManager::BodyHeight(T.Phase), Dz = C.Z - FMath::Clamp(C.Z, double(T.P.Z), T.P.Z + H);
		if (FMath::Square(FMath::Max(0.0, FVector::Dist2D(FVector(T.P), C) - (T.Phase == ETCPhase::Tangled ? 190.0 : 42.0))) + Dz * Dz > R * R) return true;
		const FVector A = C + FVector(0, 0, Up);
		return !TM->ClearLine(A, FVector(T.P.X, T.P.Y, FMath::Clamp(A.Z, T.P.Z + 40.0, T.P.Z + H - 30.0)), Npc(), nullptr, true);
	});
	L.Sort([&](int32 A, int32 B) { return FVector::DistSquared(FVector(TM->Trolls[A].P), C) < FVector::DistSquared(FVector(TM->Trolls[B].P), C); });
	return L;
}

bool UTCSoldier::Hurt(FTCPerson& P, int32 I, float Damage, uint32 Flags)
{
	ATCGameState* GS = ATCGameState::Get(this);
	const int32 Was = GS->Kills;
	Dealt += Damage * Power(P);
	GS->Trolls->Damage(I, Damage * Power(P), Npc()->TiePoint(), Npc(), Flags);
	if (GS->Kills == Was) return false;
	++P.Kills;
	P.Skill = FMath::Min(1.f, P.Skill + .012f);
	return true;
}

void UTCSoldier::Shove(int32 I, const FVector& Dir, double Cm)
{
	ATCTrollgeManager* TM = ATCTrollgeManager::Get(this);
	if (!TM->Trolls.IsValidIndex(I)) return;
	FTCTroll& T = TM->Trolls[I];
	T.Cooldown = FMath::Max(T.Cooldown, T.Phase == ETCPhase::Tangled ? .5f : .9f);
	if (T.Phase == ETCPhase::Tangled) Cm *= .25;
	const FVector A = FVector(T.P) + FVector(0, 0, 90), D = Dir.GetSafeNormal2D() * Cm;
	FHitResult H;
	if (!GetWorld()->LineTraceSingleByChannel(H, A, A + D + D.GetSafeNormal() * 45.0, ECC_GameTraceChannel2)) T.P += FVector3f(D);
}

float UTCSoldier::Soak(float Wound, const FTCHit& Hit)
{
	if (S.Has(ETCMod::Reflexes) && FMath::FRand() < .34f) { Tell(ETCPower::Dodge); return 0.f; }
	Wound *= S.Harm;
	ShieldWait = 6.f;
	if (S.Has(ETCMod::Barrier) && Shield > 0.f)
	{
		const float Take = FMath::Min(Shield, Wound);
		Shield -= Take;
		Wound -= Take;
		Tell(Shield > 0.f ? ETCPower::Block : ETCPower::Break, {Hit.Location.IsNearlyZero() ? Npc()->TiePoint() : Hit.Location});
	}
	if (S.Has(ETCMod::Thorns) && Hit.FromPhase != ETCPhase::Count) { ThornDue = 70.f + 25.f * S.Strength; ThornAt = Hit.Location; }        // not now: the Trollge are being moved right now
	Taken += Wound;
	return Wound;
}

bool UTCSoldier::Rise(FTCPerson& P)
{
	const ATCGameState* GS = ATCGameState::Get(this);
	if (!S.Has(ETCMod::Phoenix) || GS->Hours < P.Phoenix) return false;
	P.Phoenix = GS->Hours + 6.f;
	P.Health = 100.f;
	Shield = 60.f;
	BlastDue = 450.f;
	Tell(ETCPower::Rise);
	return true;
}

void UTCSoldier::Seek(float Dt, const FTCPerson& P)
{
	SeekWait -= Dt;
	if (SeekWait > 0.f) return;
	SeekWait = TC::Rnd(.25f, .4f);
	ATCNpc* N = Npc();
	ATCGameState* GS = ATCGameState::Get(N);
	ATCTrollgeManager* TM = GS->Trolls;
	const FVector At = N->GetActorLocation();
	// how far from where he should be he may go for a fight
	FVector Base = At;
	float Leash = 900.f;
	if (const AActor* L = Leader(P)) { Base = L->GetActorLocation(); Leash = 4500.f; }
	else if (P.Squad)
	{
		const FTCSquad* Q = GS->Squad(P.Squad);
		if (Q && (Q->Order == ETCSquadOrder::AttackMove || Q->Order == ETCSquadOrder::Charge)) Leash = 9000.f;
		else if (Q && Q->Order != ETCSquadOrder::MoveTo && Q->Order != ETCSquadOrder::ReturnHome) { Base = UTCCommand::SlotPos(N, *Q, N->Slot, Q->Count); Leash = 2800.f; }
	}
	else if (P.Order == ETCTask::Hold || P.Order == ETCTask::Guard || P.Order == ETCTask::Patrol) { Base = P.OrderAt; Leash = 2800.f; }
	else if (P.Order == ETCTask::Idle && N->Home) { Base = N->Home->GetActorLocation(); Leash = N->Home->bAlarm || N->IsResponding() ? 13000.f : 8000.f; }
	const uint32 Was = Foe;
	Foe = 0;
	double Least = 1e18;
	for (auto It = Skip.CreateIterator(); It; ++It) if (It.Value() < GetWorld()->GetTimeSeconds()) It.RemoveCurrent();
	TArray<int32> L;
	TM->InRadius(At, S.Has(ETCMod::Hawk) ? 9000.f : 5500.f, L);
	for (int32 I : L)
	{
		const FTCTroll& T = TM->Trolls[I];
		if (!ATCTrollgeManager::IsHostile(T.Phase) || T.Hp <= 0.f || T.State == ETCTrollState::Reforming || T.State == ETCTrollState::Mutating || Skip.Contains(T.Id)) continue;
		if (FVector::Dist2D(FVector(T.P), Base) > Leash) continue;
		const double D = (FVector::Dist2D(FVector(T.P), At) + FMath::Abs(T.P.Z - At.Z) * 2.5) * (T.Id == Was ? .7 : 1.0) * (T.Target.Get() == N ? .8 : 1.0);
		if (D < Least) { Least = D; Foe = T.Id; }
	}
	bSee = false;
	if (Foe)
	{
		const FVector Eye = At + FVector(0, 0, 160.f * S.Height);
		FVector Q;
		bSee = TM->ClearShot(Eye, TM->IndexOf(Foe), Q, N);
		if (Was != Foe) Stuck = 0.f;
	}
}

/** Everything that hurts, each with its own pause. */
void UTCSoldier::Attack(FTCPerson& P, int32 I)
{
	using E = ETCMod;
	ATCNpc* N = Npc();
	ATCGameState* GS = ATCGameState::Get(N);
	ATCTrollgeManager* TM = GS->Trolls;
	const FVector At = N->GetActorLocation(), Eye = At + FVector(0, 0, 160.f * S.Height), Chest = At + FVector(0, 0, 110.f * S.Height);
	const FTCTroll& T = TM->Trolls[I];
	const FVector To(T.P), Aim = TM->AimPoint(I), Dir = (Aim - Eye).GetSafeNormal();
	const double Body = T.Phase == ETCPhase::Tangled ? 190.0 : 42.0, D = FVector::Dist2D(To, At) - Body, Dz = FMath::Clamp(Chest.Z, To.Z, To.Z + ATCTrollgeManager::BodyHeight(T.Phase)) - Chest.Z;
	auto Ready = [this](EWait W, float Next) { if (Wait[W] > 0.f) return false; Wait[W] = Next * TC::Rnd(.9f, 1.15f) / FMath::Sqrt(S.Rate); return true; };

	if (bSee)
	{
		if (S.Has(E::Laser) && D < 6000.0 && Ready(WLaser, 2.5f))
		{
			const FVector End = Eye + Dir * FMath::Max(300.0, FVector::Dist(Eye, Aim) + 250.0);
			for (int32 J : Foes(Eye + (End - Eye) * .5, float(FVector::Dist(Eye, End) * .5) + 60.f))
			{
				const FVector Q = TM->AimPoint(J), C = FMath::ClosestPointOnSegment(Q, Eye, End);
				if (J == I || FVector::Dist(Q, C) < (TM->Trolls[J].Phase == ETCPhase::Tangled ? 230.0 : 75.0)) Hurt(P, J, 260.f, TCDmg_Fire);
			}
			Tell(ETCPower::Laser, {End});
			return;
		}
		if (S.Has(E::Lightning) && D < 2200.0 && Ready(WBolt, 2.6f))
		{
			TArray<FVector_NetQuantize> Pts;
			TSet<int32> Done;
			int32 Cur = I;
			float Dmg = 130.f;
			for (int32 k = 0; k < 7 && Cur != INDEX_NONE; ++k)
			{
				Done.Add(Cur);
				const FVector Q = TM->AimPoint(Cur);
				Pts.Add(Q);
				const TArray<int32> Next = Foes(Q, 800.f);
				Hurt(P, Cur, Dmg, TCDmg_Shock);
				Dmg *= .9f;
				Cur = INDEX_NONE;
				for (int32 J : Next) if (!Done.Contains(J) && TM->Trolls[J].Hp > 0.f) { Cur = J; break; }
			}
			N->MulticastPower(uint8(ETCPower::Bolt), Pts);
			return;
		}
		if (S.Has(E::Breath) && D < 1000.0 && BreathLeft <= 0.f && Ready(WBreath, 5.f)) { BreathLeft = 1.4f; BreathWait = 0.f; }
		if (S.Has(E::Scream) && D < 1600.0 && Ready(WScream, 6.5f))
		{
			for (int32 J : Foes(At, 1800.f, 130.f))
			{
				const FVector Q = FVector(TM->Trolls[J].P) - At;
				if ((Q.GetSafeNormal2D() | Dir.GetSafeNormal2D()) < .62) continue;
				Shove(J, Q, 260.0);
				TM->Trolls[J].Cooldown += 1.2f;
				Hurt(P, J, 90.f);
			}
			TM->AddSlowField(At + Dir.GetSafeNormal2D() * 900.0, 950.f, .75f);
			Tell(ETCPower::Scream, {Eye + Dir * 900.0});
			return;
		}
		if (S.Has(E::Gravity) && D < 1500.0 && Ready(WGravity, 8.f))
		{
			const TArray<int32> L = Foes(To, 900.f, 110.f);
			for (int32 J : L)
			{
				FTCTroll& Q = TM->Trolls[J];
				const FVector3f Way = FVector3f(To) - Q.P;
				if (Q.Phase != ETCPhase::Tangled) Q.P += FVector3f(Way.X, Way.Y, 0) * .82f;
				Q.Cooldown = FMath::Max(Q.Cooldown, 1.4f);
			}
			for (int32 J : L) Hurt(P, J, TM->Trolls[J].Phase == ETCPhase::Tangled ? 520.f : 280.f);
			Tell(ETCPower::Gravity, {To + FVector(0, 0, 110)});
			return;
		}
	}
	if (S.Has(E::Slam) && D < 360.0 && FMath::Abs(Dz) < 200.0 && Ready(WSlam, 4.5f))
	{
		for (int32 J : Foes(At, 680.f, 110.f)) { Shove(J, FVector(TM->Trolls[J].P) - At, 210.0); Hurt(P, J, 150.f * FMath::Sqrt(S.Strength), TCDmg_Blast); }
		Tell(ETCPower::Slam);
		Wait[WSwing] = .5f;
		return;
	}
	if (S.Has(E::Tendrils) && D < 900.0 && Ready(WTendril, .5f))
	{
		TArray<FVector_NetQuantize> Pts;
		const TArray<int32> L = Foes(Chest, 900.f);
		for (int32 k = 0; k < FMath::Min(3, L.Num()); ++k) { Pts.Add(TM->AimPoint(L[k])); Hurt(P, L[k], 75.f + 8.f * S.Strength); }
		if (Pts.Num()) N->MulticastPower(uint8(ETCPower::Tendril), Pts);
	}
	if (D < Reach() && FMath::Abs(Dz) < 150.f * S.Height && Wait[WSwing] <= 0.f)
	{
		Wait[WSwing] = .72f / S.Rate;
		const bool bMany = S.Has(E::Blades) || S.Strength >= 3.f;
		const uint32 Fl = S.Has(E::Torch) ? TCDmg_Fire : 0;
		int32 n = 0;
		for (int32 J : Foes(Chest, Reach() + 40.f))
		{
			const FVector Q = FVector(TM->Trolls[J].P) - At;
			if (J != I && (!bMany || (Q.GetSafeNormal2D() | (To - At).GetSafeNormal2D()) < .1)) continue;
			Shove(J, Q, FMath::Min(320.f, 16.f * S.Mass * FMath::Sqrt(S.Strength)));
			Hurt(P, J, S.Punch(), Fl);
			if (++n >= 5) break;
		}
		Tell(ETCPower::Swing, {Aim});
	}
}

void UTCSoldier::Aura(float Dt, FTCPerson& P)
{
	ATCNpc* N = Npc();
	ATCTrollgeManager* TM = ATCTrollgeManager::Get(N);
	const FVector At = N->GetActorLocation(), Mid = At + FVector(0, 0, 100);
	if (ThornDue > 0.f)
	{
		const TArray<int32> L = Foes(Mid, 520.f);
		if (L.Num()) { const FVector Q = TM->AimPoint(L[0]); Hurt(P, L[0], ThornDue); Tell(ETCPower::Thorn, {Q}); }
		ThornDue = 0.f;
	}
	if (BlastDue > 0.f)
	{
		for (int32 J : Foes(Mid, 900.f)) { Shove(J, FVector(TM->Trolls[J].P) - At, 300.0); Hurt(P, J, BlastDue, TCDmg_Fire | TCDmg_Blast); }
		BlastDue = 0.f;
	}
	if (BreathLeft > 0.f)
	{
		BreathLeft -= Dt;
		BreathWait -= Dt;
		if (BreathWait <= 0.f)
		{
			BreathWait = .2f;
			const FVector Eye = At + FVector(0, 0, 150.f * S.Height);
			const int32 I = Foe ? TM->IndexOf(Foe) : INDEX_NONE;
			const FVector Dir = I != INDEX_NONE ? (TM->AimPoint(I) - Eye).GetSafeNormal() : N->GetActorForwardVector();
			for (int32 J : Foes(At, 1100.f, 130.f)) if (((TM->AimPoint(J) - Eye).GetSafeNormal() | Dir) > .82) Hurt(P, J, 38.f, TCDmg_Fire);
			Tell(ETCPower::Breath, {Eye + Dir * 1000.0});
		}
	}
	AuraWait -= Dt;
	if (AuraWait > 0.f) return;
	AuraWait = .5f;
	if (S.Has(ETCMod::Torch)) for (int32 J : Foes(Mid, 330.f)) Hurt(P, J, 45.f, TCDmg_Fire);
	if (S.Has(ETCMod::Frost)) { TM->AddSlowField(At, 650.f, .6f); for (int32 J : Foes(Mid, 650.f)) Hurt(P, J, 12.f, TCDmg_Cryo); }
}

// ------------------------------------------------------------------ getting around
bool UTCSoldier::OpenSky(const FVector& At, double Up) const
{
	FHitResult H;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(SoldierSky), false, Npc());
	return !GetWorld()->LineTraceSingleByChannel(H, At + FVector(0, 0, 90), At + FVector(0, 0, 90 + Up), ECC_GameTraceChannel2, Q);
}

bool UTCSoldier::Jump(const FVector& Goal)
{
	ATCNpc* N = Npc();
	if (Wait[WJump] > 0.f || N->Tied()) return false;
	const FVector A = N->GetActorLocation();
	const double D = FVector::Dist2D(A, Goal);
	const double Rise = 150.0 + D * .19 + FMath::Max(0.0, Goal.Z - A.Z) * .55;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(SoldierJump), false, N);
	FHitResult H;
	FVector Prev = A + FVector(0, 0, 90);
	for (int32 k = 1; k <= 7; ++k)
	{
		const double q = k / 7.0;
		const FVector P = FMath::Lerp(A, Goal, q) + FVector(0, 0, 90 + 4 * Rise * q * (1 - q));
		if (GetWorld()->LineTraceSingleByChannel(H, Prev, P, ECC_GameTraceChannel2, Q)) { Wait[WJump] = .8f; return false; }
		Prev = P;
	}
	if (N->Spot != INDEX_NONE) N->LeaveSpot();
	N->StopMove();
	JumpA = A;
	JumpB = Goal;
	JumpH = float(Rise);
	JumpLen = FMath::Clamp(float(.42 + D / 2700.0), .5f, 1.8f);
	JumpT = 0.f;
	Wait[WJump] = 3.6f;
	N->AirMode = 1;
	N->Activity = NAME_None;
	Tell(ETCPower::Jump);
	return true;
}

void UTCSoldier::TickJump(float Dt, FTCPerson& P)
{
	ATCNpc* N = Npc();
	JumpT = FMath::Min(1.f, JumpT + Dt / JumpLen);
	const FVector Was = N->GetActorLocation(), To = FMath::Lerp(JumpA, JumpB, double(JumpT)) + FVector(0, 0, 4.0 * JumpH * JumpT * (1.0 - JumpT));
	N->SetActorLocation(To);
	N->Vel = FVector((To - Was).X, (To - Was).Y, 0) / FMath::Max(Dt, .001f);
	N->Face((JumpB - JumpA).Rotation().Yaw, Dt, 720.f);
	if (JumpT < 1.f) return;
	JumpT = -1.f;
	N->AirMode = 0;
	N->SetActorLocation(FVector(JumpB.X, JumpB.Y, N->FloorAt(JumpB, JumpB.Z)));
	N->Vel = FVector::ZeroVector;
	for (int32 J : Foes(JumpB, 480.f, 110.f)) { Shove(J, FVector(ATCTrollgeManager::Get(N)->Trolls[J].P) - JumpB, 180.0); Hurt(P, J, 120.f * FMath::Sqrt(S.Strength), TCDmg_Blast); }
	Tell(ETCPower::Land);
	Wait[WSwing] = .15f;
}

bool UTCSoldier::Blink(const FVector& Goal)
{
	ATCNpc* N = Npc();
	if (Wait[WBlink] > 0.f || N->Tied()) return false;
	Wait[WBlink] = 1.f;
	const FVector A = N->GetActorLocation();
	FNavLocation L;
	const UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	FVector To = Goal;
	if (Nav && Nav->ProjectPointToNavigation(Goal, L, FVector(170, 170, 220))) To = L.Location;
	else if (!OpenSky(Goal, 400.0)) return false;
	To.Z = N->FloorAt(To, To.Z);
	if (N->Spot != INDEX_NONE) N->LeaveSpot();
	N->StopMove();
	N->SetActorLocation(To);
	N->NetMove.P = To;
	N->Vel = FVector::ZeroVector;
	Wait[WBlink] = 4.f;
	Wait[WSwing] = FMath::Min(Wait[WSwing], .1f);
	Tell(ETCPower::Blink, {A + FVector(0, 0, 100), To + FVector(0, 0, 100)});
	N->ForceNetUpdate();
	return true;
}

void UTCSoldier::Down()
{
	if (!bFly) return;
	ATCNpc* N = Npc();
	bFly = false;
	N->AirMode = 0;
	N->Vel = FVector::ZeroVector;
	Wait[WFly] = 1.5f;
	N->Replan();
}

bool UTCSoldier::Fly(float Dt, FTCPerson& P, int32 I)
{
	ATCNpc* N = Npc();
	ATCTrollgeManager* TM = ATCTrollgeManager::Get(N);
	const UTCTerrain* Ter = UTCTerrain::Get(N);
	const AActor* L = Leader(P);
	const FTCTroll* T = TM->At(I);
	const FVector At = N->GetActorLocation();
	if (N->Tied()) { N->AirMode = 0; bFly = false; return false; }
	FVector Goal = At;
	double Stop = 260.0;
	bool bAloft = false;
	if (T) { Goal = FVector(T->P); Stop = Reach() * .8 + (T->Phase == ETCPhase::Tangled ? 190.0 : 42.0); }
	else if (L)
	{
		const ATCCharacter* C = Cast<ATCCharacter>(L);
		bAloft = C && ((C->Vehicle && C->Vehicle->IsAir() && C->Vehicle->Altitude() > 350.f) || (C->bFly && L->GetActorLocation().Z - Ter->Height(L->GetActorLocation().X, L->GetActorLocation().Y) > 500.0));
		Goal = L->GetActorLocation() - FVector(0, 0, 88) - L->GetActorForwardVector() * (C && C->Vehicle ? 1100.0 : 260.0) + L->GetActorRightVector() * ((N->PersonId % 5) - 2) * 160.0;
		if (bAloft) Goal.Z += 100;
	}
	const double D = FVector::Dist2D(At, Goal);
	FHitResult H;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(SoldierFly), false, N);
	const double Fl = GetWorld()->LineTraceSingleByChannel(H, At + FVector(0, 0, 90), At - FVector(0, 0, 6000), ECC_GameTraceChannel2, Q) ? H.ImpactPoint.Z : double(Ter->Height(At.X, At.Y));
	const double High = FMath::Max(Fl, Goal.Z) + FMath::Min(780.0, 160.0 + D * .35);
	const double WantZ = bAloft ? Goal.Z : D < Stop * 1.6 ? (T ? Goal.Z + 20.0 : Fl) : High;
	const float Fast = (D > 3500.0 ? 3000.f : 1500.f) * FMath::Sqrt(S.Speed);
	FVector Want = (Goal - At).GetSafeNormal2D() * (D < Stop ? 0.0 : FMath::Min(double(Fast), (D - Stop) * 2.0 + 180.0));
	Want.Z = FMath::Clamp((WantZ - At.Z) * 2.4, -1500.0, 1300.0);
	// something in the way: over it
	const FVector Ahead = Want.GetSafeNormal2D() * FMath::Max(120.0, Want.Size2D() * .45);
	if (!Ahead.IsNearlyZero() && GetWorld()->LineTraceSingleByChannel(H, At + FVector(0, 0, 90), At + FVector(0, 0, 90) + Ahead, ECC_GameTraceChannel2, Q)) { Want.X *= .1; Want.Y *= .1; Want.Z = 1100.0; }
	FlyV = FMath::VInterpTo(FlyV, Want, Dt, 3.4f);
	FVector To = At + FlyV * Dt;
	const bool bRoof = FlyV.Z > 0 && GetWorld()->LineTraceSingleByChannel(H, At + FVector(0, 0, 90), To + FVector(0, 0, 210), ECC_GameTraceChannel2, Q);
	if (bRoof) { To.Z = At.Z; FlyV.Z = 0; }
	To.Z = FMath::Max(To.Z, FMath::Max(Fl, double(Ter->Height(To.X, To.Y))));
	N->SetActorLocation(To);
	N->Vel = FlyV;
	if (T) { N->Face((Goal - At).Rotation().Yaw, Dt, 540.f); if (D < 6000.0) Attack(P, I); }
	else if (FlyV.SizeSquared2D() > 10000.0) N->Face(FlyV.Rotation().Yaw, Dt, 300.f);
	const bool bLow = To.Z - Fl < 45.0;
	if (bLow && !bAloft && D < Stop * 1.8 + 60.0) Down();
	if (!T && !L && bLow) Down();
	return true;
}

/** Keeps up with whoever he follows in his own ways. */
bool UTCSoldier::Chase(float Dt, FTCPerson& P)
{
	ATCNpc* N = Npc();
	const AActor* L = Leader(P);
	if (!L || N->Tied()) return false;
	const FVector At = N->GetActorLocation(), G = L->GetActorLocation() - FVector(0, 0, 88);
	const double D = FVector::Dist2D(At, G), Dz = G.Z - At.Z;
	if (S.Has(ETCMod::Wings) && Wait[WFly] <= 0.f && (D > 2300.0 || Dz > 500.0) && OpenSky(At, 900.0)) { bFly = true; FlyV = FVector(0, 0, 500); N->AirMode = 2; N->StopMove(); return true; }
	const ATCCharacter* C = Cast<ATCCharacter>(L);
	if ((C && C->Vehicle) || (C && C->bFly) || (D < 1600.0 && FMath::Abs(Dz) < 280.0)) return false;
	FVector To = G - L->GetActorForwardVector().GetSafeNormal2D() * 170.0 + L->GetActorRightVector().GetSafeNormal2D() * ((N->PersonId % 3) - 1) * 130.0;
	To.Z = N->FloorAt(To, G.Z);
	if (FMath::Abs(To.Z - G.Z) > 160.0) To = G;
	if (S.Has(ETCMod::Springs) && D < 5200.0 && Jump(To)) return true;
	if (S.Has(ETCMod::Blink) && D < 6000.0) Blink(To);
	return false;
}

bool UTCSoldier::Act(float Dt, FTCPerson& P, bool bShooting)
{
	ATCNpc* N = Npc();
	ATCGameState* GS = ATCGameState::Get(N);
	ATCTrollgeManager* TM = GS ? GS->Trolls : nullptr;
	if (!TM) return false;
	for (float& W : Wait) W -= Dt;
	ShieldWait -= Dt;
	if (S.Has(ETCMod::Regen)) P.Health = FMath::Min(100.f, P.Health + 2.4f * Dt);
	if (S.Has(ETCMod::Barrier)) { if (ShieldWait <= 0.f) Shield = FMath::Min(60.f, Shield + 12.f * Dt); N->ShieldPct = uint8(Shield / 60.f * 100.f); }
	if (P.Lab || N->bLimp || N->TalkTo.IsValid()) { if (bFly) Down(); if (JumpT >= 0.f) TickJump(Dt, P); return false; }
	Aura(Dt, P);
	if (JumpT >= 0.f) { TickJump(Dt, P); return true; }
	Seek(Dt, P);
	const int32 I = Foe ? TM->IndexOf(Foe) : INDEX_NONE;
	const FTCTroll* T = TM->At(I);
	if (T && (T->Hp <= 0.f || !ATCTrollgeManager::IsHostile(T->Phase))) T = nullptr;
	if (bFly) return Fly(Dt, P, T ? I : INDEX_NONE);
	if (!T) return Chase(Dt, P);

	const FVector At = N->GetActorLocation(), To(T->P);
	const double Body = T->Phase == ETCPhase::Tangled ? 190.0 : 42.0, D = FVector::Dist2D(To, At) - Body, Dz = To.Z - At.Z;
	const float Near = Reach();
	const bool bGun = !N->Look.Weapon.IsNone();
	if (D < 6500.0) Attack(P, I);
	// with a gun he keeps his place and shoots; fists have to get there
	if (bGun && (bShooting || !bSee) && D > Near * 1.3f) return bShooting && !N->SquadId ? false : Chase(Dt, P);
	N->Task = ETCTask::Fight;
	N->Activity = NAME_None;
	if (N->Spot != INDEX_NONE) N->LeaveSpot();
	if (D < Near * .85f && FMath::Abs(Dz) < 240.0)
	{
		N->StopMove();
		N->Vel = FMath::VInterpTo(N->Vel, FVector::ZeroVector, Dt, 10.f);
		N->Face((To - At).Rotation().Yaw, Dt, 640.f);
		Stuck = 0.f;
		return true;
	}
	const FVector Way = (To - At).GetSafeNormal2D();
	if (S.Has(ETCMod::Springs) && D > 550.0 && D < 4600.0 && Jump(FVector(To.X, To.Y, To.Z) - Way * (Body + 95.0))) return true;
	if (S.Has(ETCMod::Blink) && D > 500.0 && D < 3500.0 && Blink(To + Way * (Body + 110.0))) return true;
	if (S.Has(ETCMod::Wings) && Wait[WFly] <= 0.f && D > 1300.0 && OpenSky(At, 900.0)) { bFly = true; FlyV = FVector(0, 0, 500); N->AirMode = 2; N->StopMove(); return true; }
	N->MoveTo(To - Way * (Body + Near * .4), FMath::Max(40.f, Near * .35f), N->RunSpeed() * (P.Health < 50.f && S.Has(ETCMod::Adrenal) ? 1.6f : 1.f));
	N->StepMove(Dt);
	// no way there: somebody else's problem for a while
	Stuck = FVector::DistSquared2D(LastAt, At) < FMath::Square(40.f * Dt) ? Stuck + Dt : FMath::Max(0.f, Stuck - Dt);
	LastAt = At;
	if (Stuck > 2.5f || N->PathFails > 5) { Skip.Add(Foe, GetWorld()->GetTimeSeconds() + 7.0); Foe = 0; Stuck = 0.f; N->PathFails = 0; N->Replan(); }
	return true;
}

// ================================================================== what it looks like
namespace
{
	/** Parts are modelled in place on the male body in its bind pose, so a part hangs on its bone the way the body stood there. */
	const TMap<FName, FTransform>& BindPose()
	{
		static TMap<FName, FTransform> M;
		if (M.Num() == 0)
		{
			if (const USkeletalMesh* SM = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Characters/People/SK_CivA_M.SK_CivA_M")))
			{
				const FReferenceSkeleton& R = SM->GetRefSkeleton();
				TArray<FTransform> C = R.GetRefBonePose();
				for (int32 i = 0; i < C.Num(); ++i)
				{
					const int32 Up = R.GetParentIndex(i);
					if (Up != INDEX_NONE) C[i] = C[i] * C[Up];
					M.Add(R.GetBoneName(i), C[i]);
				}
			}
		}
		return M;
	}
	struct FPartDef { ETCMod Mod; const TCHAR* Mesh; const TCHAR* Bone; int32 Kind = 0; const TCHAR* Mat = nullptr; };
	const FPartDef PartList[] = {
		{ETCMod::Vitality, TEXT("Vials"), TEXT("spine_04")}, {ETCMod::SecondHeart, TEXT("CoreRed"), TEXT("spine_04")}, {ETCMod::Phoenix, TEXT("CoreFire"), TEXT("spine_04")},
		{ETCMod::Fibres, TEXT("StreaksL"), TEXT("thigh_l")}, {ETCMod::Fibres, TEXT("StreaksR"), TEXT("thigh_r")},
		{ETCMod::Plating, TEXT("Chest"), TEXT("spine_04")}, {ETCMod::Plating, TEXT("ShoulderL"), TEXT("upperarm_l")}, {ETCMod::Plating, TEXT("ShoulderR"), TEXT("upperarm_r")}, {ETCMod::Plating, TEXT("ForeL"), TEXT("lowerarm_l")}, {ETCMod::Plating, TEXT("ForeR"), TEXT("lowerarm_r")}, {ETCMod::Plating, TEXT("ShinL"), TEXT("calf_l")}, {ETCMod::Plating, TEXT("ShinR"), TEXT("calf_r")},
		{ETCMod::Diamond, TEXT("Crystals"), TEXT("spine_05")}, {ETCMod::Diamond, TEXT("CrystalArmL"), TEXT("lowerarm_l")}, {ETCMod::Diamond, TEXT("CrystalArmR"), TEXT("lowerarm_r")},
		{ETCMod::Regen, TEXT("Tanks"), TEXT("spine_04")}, {ETCMod::Thorns, TEXT("Spikes"), TEXT("spine_04")}, {ETCMod::Barrier, TEXT("Emitter"), TEXT("pelvis")}, {ETCMod::Adrenal, TEXT("Injector"), TEXT("thigh_r")}, {ETCMod::Metabolism, TEXT("Battery"), TEXT("pelvis")},
		{ETCMod::Breath, TEXT("Muzzle"), TEXT("head")}, {ETCMod::Laser, TEXT("Eyes"), TEXT("head"), 0, TEXT("MI_EmitRed")}, {ETCMod::Hawk, TEXT("Eyes"), TEXT("head"), 5, TEXT("MI_EmitCyan")},
		{ETCMod::Lightning, TEXT("CoilArmL"), TEXT("lowerarm_l")}, {ETCMod::Lightning, TEXT("CoilArmR"), TEXT("lowerarm_r")}, {ETCMod::Slam, TEXT("FistL"), TEXT("hand_l")}, {ETCMod::Slam, TEXT("FistR"), TEXT("hand_r"), 4},
		{ETCMod::Scream, TEXT("Throat"), TEXT("neck_01")}, {ETCMod::Gravity, TEXT("HaloHandL"), TEXT("hand_l"), 3}, {ETCMod::Gravity, TEXT("HaloHandR"), TEXT("hand_r"), 3},
		{ETCMod::Face, TEXT("FaceMask"), TEXT("head")}, {ETCMod::Blades, TEXT("BladeL"), TEXT("lowerarm_l")}, {ETCMod::Blades, TEXT("BladeR"), TEXT("lowerarm_r")},
		{ETCMod::Springs, TEXT("SpringL"), TEXT("calf_l")}, {ETCMod::Springs, TEXT("SpringR"), TEXT("calf_r")}, {ETCMod::Wings, TEXT("WingL"), TEXT("spine_05"), 1}, {ETCMod::Wings, TEXT("WingR"), TEXT("spine_05"), 2},
		{ETCMod::Blink, TEXT("Bracer"), TEXT("lowerarm_l")}, {ETCMod::Reflexes, TEXT("Implant"), TEXT("head")}, {ETCMod::Pheromones, TEXT("Gland"), TEXT("neck_01")},
	};
}

void UTCSoldier::Wear()
{
	ATCNpc* N = Npc();
	const TMap<FName, FTransform>& Bind = BindPose();
	TMap<FString, float> Had;
	for (const FWorn& W : Worn) if (W.C.IsValid()) Had.Add(W.C->GetStaticMesh() ? W.C->GetStaticMesh()->GetName() : FString(), 1.f);
	for (UStaticMeshComponent* C : Keep) if (C) C->DestroyComponent();
	Keep.Reset();
	Worn.Reset();
	auto Make = [&](const FString& Mesh, USceneComponent* On, FName Bone)
	{
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(N);
		C->SetCanEverAffectNavigation(false);
		C->SetStaticMesh(TCCat::Mesh(TEXT("Lab/SM_Lab_") + Mesh));
		C->SetMobility(EComponentMobility::Movable);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetGenerateOverlapEvents(false);
		C->SetCullDistance(12000.f);
		C->bVisibleInRayTracing = false;
		C->SetupAttachment(On, Bone);
		C->RegisterComponent();
		Keep.Add(C);
		return C;
	};
	for (const FPartDef& D : PartList)
	{
		if (!S.Has(D.Mod) || (D.Kind == 5 && S.Has(ETCMod::Laser))) continue;
		const FTransform* B = Bind.Find(D.Bone);
		if (!B) continue;
		UStaticMeshComponent* C = Make(D.Mesh, N->Mesh, D.Bone);
		C->SetUsingAbsoluteScale(true);
		if (D.Mat) if (UMaterialInterface* M = TCCat::Material(D.Mat)) C->SetMaterial(0, M);
		FWorn& W = Worn.AddDefaulted_GetRef();
		W.C = C;
		W.Bone = D.Bone;
		W.Kind = D.Kind;
		W.Rel = B->Inverse();
		W.Pop = Had.Contains(TEXT("SM_Lab_") + FString(D.Mesh)) ? 1.f : 0.f;
		C->SetRelativeTransform(FTransform(W.Rel.GetRotation(), W.Rel.GetTranslation(), FVector(.01f)));
	}
	if (S.Has(ETCMod::Barrier))
	{
		Bubble = Make(TEXT("Bubble"), N->GetRootComponent(), NAME_None);
		Bubble->SetCastShadow(false);
		BubbleSkin = UMaterialInstanceDynamic::Create(TCCat::Material(TEXT("M_LabBarrier")), this);
		if (BubbleSkin) Bubble->SetMaterial(0, BubbleSkin);
	}
	else Bubble = nullptr;
	if (S.Has(ETCMod::Tendrils) && !Ink)
	{
		Ink = NewObject<UInstancedStaticMeshComponent>(N);
		Ink->SetCanEverAffectNavigation(false);
		Ink->SetStaticMesh(TCCat::Mesh(TEXT("Lab/SM_Lab_Tendril")));
		Ink->SetMobility(EComponentMobility::Movable);
		Ink->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Ink->SetCullDistances(9000, 11000);
		Ink->bVisibleInRayTracing = false;
		Ink->SetUsingAbsoluteLocation(true);
		Ink->SetUsingAbsoluteRotation(true);
		Ink->SetUsingAbsoluteScale(true);
		Ink->SetupAttachment(N->GetRootComponent());
		Ink->RegisterComponent();
		for (int32 i = 0; i < 64; ++i) Ink->AddInstance(FTransform(FVector(0, 0, -1e5)));
	}
	if (S.Has(ETCMod::Torch) && !Glow)
	{
		Glow = NewObject<UPointLightComponent>(N);
		Glow->SetupAttachment(N->GetRootComponent());                    // in front of him: inside the body it would only blind
		Glow->SetRelativeLocation(FVector(85, 0, 150));
		Glow->SetIntensityUnits(ELightUnits::Lumens);
		Glow->SetIntensity(800.f);
		Glow->SetLightColor(FLinearColor(1.f, .42f, .10f));
		Glow->SetAttenuationRadius(900.f);
		Glow->SetSourceRadius(30.f);
		Glow->SetCastShadows(false);
		Glow->RegisterComponent();
		Glow->MaxDrawDistance = 9000.f;
		Glow->MaxDistanceFadeRange = 1500.f;
	}
	N->Skin(S.Has(ETCMod::Diamond) ? FName(TEXT("MI_LabDiamond")) : S.Has(ETCMod::Frost) ? FName(TEXT("MI_LabFrost")) : S.Has(ETCMod::Veil) ? FName(TEXT("MI_LabVeil")) : FName());
}

void UTCSoldier::OnComponentDestroyed(bool bHierarchy)
{
	for (UStaticMeshComponent* C : Keep) if (C) C->DestroyComponent();
	Keep.Reset();
	if (Ink) Ink->DestroyComponent();
	if (Glow) Glow->DestroyComponent();
	Super::OnComponentDestroyed(bHierarchy);
}

void UTCSoldier::Fade()
{
	bFaded = true;
	if (Ink) Ink->SetVisibility(false);
	if (Bubble) Bubble->SetVisibility(false);
	if (Glow) Glow->SetVisibility(false);
	Npc()->Skin(NAME_None);
}

/** Four arms of ink that grow out of his back, sway, and strike. */
void UTCSoldier::ShowTendrils(float Dt)
{
	const ATCNpc* N = Npc();
	const float T = GetWorld()->GetTimeSeconds();
	const FTransform B = N->Mesh->GetSocketTransform(TEXT("spine_04"));
	const FVector F = N->GetActorForwardVector(), R = N->GetActorRightVector(), U = FVector::UpVector;
	const FVector Root0 = B.GetLocation() - F * 9.0 * Tall;
	TArray<FTransform> X;
	X.Reserve(64);
	for (int32 a = 0; a < 4; ++a)
	{
		const float Side = a % 2 ? 1.f : -1.f, High = a < 2 ? 1.f : 0.f, q = a * 1.7f;
		StrikeT[a] = FMath::Max(0.f, StrikeT[a] - Dt * 2.6f);
		const float Hit = FMath::Sin(FMath::Min(1.f, StrikeT[a]) * PI);
		const FVector A = Root0 + (R * Side * 9.0 + U * (High * 16.0 - 4.0)) * Tall;
		const FVector Rest = A + (R * Side * (62.0 + 16.0 * FMath::Sin(T * 1.1f + q)) + U * (High ? 74.0 + 14.0 * FMath::Sin(T * .9f + q) : 6.0 + 18.0 * FMath::Sin(T * 1.3f + q)) + F * (High ? 26.0 + 22.0 * FMath::Sin(T * .8f + q * 2) : -34.0)) * Tall;
		const FVector End = FMath::Lerp(Rest, Strike[a], double(Hit));
		const FVector C1 = A + (-F * 52.0 + R * Side * 46.0 + U * (High * 44.0 + 10.0)) * Tall, C2 = FMath::Lerp(Rest + (-F * 28.0 + U * 26.0 * (High ? 1 : -.4)) * Tall, (A + End) * .5 + U * 90.0 + R * Side * 60.0, double(Hit));
		FVector Prev = A;
		for (int32 k = 1; k <= 16; ++k)
		{
			const double t = k / 16.0, s = 1 - t;
			const FVector P = A * s * s * s + C1 * 3 * s * s * t + C2 * 3 * s * t * t + End * t * t * t + (R * FMath::Sin(T * 3.1f + k * .7f + q) + U * FMath::Cos(T * 2.7f + k * .8f + q)) * 3.2 * t;
			const FVector D = P - Prev;
			const double Thick = FMath::Lerp(1.15, .22, FMath::Pow(t, 1.3)) * Tall;
			X.Add(FTransform(D.ToOrientationQuat(), (P + Prev) * .5, FVector(FMath::Max(.05, D.Size() / 19.0), Thick, Thick)));
			Prev = P;
		}
	}
	Ink->BatchUpdateInstancesTransforms(0, X, true, true, true);
}

void UTCSoldier::Show(float Dt)
{
	ATCNpc* N = Npc();
	if (bFaded || !N->Mesh) return;
	const float T = GetWorld()->GetTimeSeconds();
	const FVector At = N->GetActorLocation();
	Tall = FMath::FInterpTo(Tall, N->Fits(S.Height), Dt, 2.2f);
	Bulk = FMath::FInterpTo(Bulk, S.Bulk, Dt, 2.f);
	UTCFx* Fx = UTCFx::Get(N);
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const FVector Cam = PC && PC->PlayerCameraManager ? PC->PlayerCameraManager->GetCameraLocation() : FVector::ZeroVector;
	const bool bNear = FVector::DistSquared(Cam, At) < FMath::Square(7000.0) && N->Mesh->WasRecentlyRendered(.4f);
	const bool bIn = N->Vehicle != nullptr;
	const float Size = float(N->Mesh->GetRelativeScale3D().Z);

	// ---- what he wears
	const bool bFlying = N->AirMode == 2;
	Spread = FMath::FInterpTo(Spread, bFlying ? 1.f : N->AirMode == 1 ? .55f : 0.f, Dt, 5.f);
	const float Rate = bFlying ? FMath::GetMappedRangeValueClamped(FVector2f(200, 1800), FVector2f(9.5f, 5.f), float(N->GetVelocityShown().Size())) : 1.1f;
	Flap = FMath::Fmod(Flap + Dt * Rate, 2 * PI);
	TurnT += Dt;
	for (FWorn& W : Worn)
	{
		UStaticMeshComponent* C = W.C.Get();
		if (!C) continue;
		W.Pop = FMath::Min(1.f, W.Pop + Dt * 2.4f);
		const float P = W.Pop < 1.f ? 1.f - FMath::Pow(1.f - W.Pop, 3.f) * FMath::Cos(W.Pop * 9.f) : 1.f;
		// things grow around their bone, not around the feet they were modelled above
		const float K0 = Size * TCBulk::Mean(W.Bone, Bulk), K = FMath::Max(.01f, P) * K0;
		const FVector Off = FVector(1.0 / Size) / TCBulk::Axes(W.Bone, Bulk);
		auto Put = [&](const FTransform& T, const FVector& Scale, float About) { C->SetRelativeTransform(FTransform(T.GetRotation(), T.GetTranslation() * Off * About, Scale)); };
		if (W.Kind == 1 || W.Kind == 2)
		{
			// folded: narrow and swept back; open: beating
			const float s = W.Kind == 1 ? 1.f : -1.f, Beat = FMath::Sin(Flap);
			const float Up = FMath::Lerp(-16.f + 2.f * FMath::Sin(T * 1.3f), 14.f + Beat * 34.f, Spread), Back = FMath::Lerp(34.f, 6.f - 8.f * FMath::Cos(Flap), Spread);
			// the body faces +Y here and its left is +X
			const FQuat Q = FQuat(FVector::UpVector, FMath::DegreesToRadians(-s * Back)) * FQuat(FVector(0, 1, 0), FMath::DegreesToRadians(-s * Up));
			const FTransform Joint(Q, FVector(s * 8.0, -12.5, 136.0));
			Put(Joint * W.Rel, FVector(FMath::Lerp(.30f, .86f, Spread), 1.f, FMath::Lerp(.92f, .86f, Spread)) * K, K0);
		}
		else if (W.Kind == 3)
		{
			const FVector Hand = BindPose().FindRef(W.Bone).GetLocation();
			const FQuat Q = FQuat(FVector(.3, .5, .8).GetSafeNormal(), T * (W.Bone == TEXT("hand_l") ? 2.2 : -2.5));
			const FVector O = Hand + (Hand.X > 0 ? FVector(3.2, 4.6, -5.5) : FVector(-3.2, 4.6, -5.5));
			Put(FTransform(Q, O - Q.RotateVector(O)) * W.Rel, FVector(K), K);
		}
		else Put(W.Rel, FVector(K), K);
		const bool bShow = !bIn && !(W.Kind == 4 && N->Gun->IsVisible() && N->Gun->GetStaticMesh());
		if (C->IsVisible() != (bShow || W.Kind == 0)) C->SetVisibility(bShow || W.Kind == 0);
	}
	if (Ink)
	{
		const bool bShow = !bIn && bNear;
		if (Ink->IsVisible() != bShow) Ink->SetVisibility(bShow);
		if (bShow) ShowTendrils(Dt);
	}
	BubbleHit = FMath::Max(0.f, BubbleHit - Dt * 2.4f);
	if (Bubble)
	{
		const float A = N->ShieldPct / 100.f;
		const bool bShow = !bIn && N->ShieldPct > 1;
		if (Bubble->IsVisible() != bShow) Bubble->SetVisibility(bShow);
		Bubble->SetRelativeLocation(FVector(0, 0, 96.f * Size));
		Bubble->SetRelativeScale3D(FVector(.80f, .80f, 1.10f) * Size);
		if (BubbleSkin) { BubbleSkin->SetScalarParameterValue(TEXT("Amount"), .12f + .30f * A); BubbleSkin->SetScalarParameterValue(TEXT("Hit"), BubbleHit); }
	}
	if (!Fx || !bNear || bIn) return;

	// ---- fire, frost, darkness, sparks
	auto Bone = [N](const TCHAR* B) { return N->Mesh->GetSocketLocation(B); };
	if (Glow) Glow->SetIntensity(800.f * (.8f + .3f * FMath::PerlinNoise1D(T * 7.f + N->PersonId)));
	FlameWait -= Dt;
	if (FlameWait <= 0.f)
	{
		FlameWait = .04f;
		static const TCHAR* Around[] = {TEXT("hand_l"), TEXT("hand_r"), TEXT("upperarm_l"), TEXT("upperarm_r"), TEXT("head"), TEXT("spine_03"), TEXT("calf_l"), TEXT("calf_r"), TEXT("thigh_l"), TEXT("thigh_r"), TEXT("lowerarm_l"), TEXT("lowerarm_r")};
		const FVector P = Bone(Around[FMath::RandRange(0, 11)]) + FMath::VRand() * 9.0 * Size;
		if (S.Has(ETCMod::Torch))
		{
			FTCParticle Q;
			for (int32 i = 0; i < 4; ++i)
			{
				Q.Shape = 2; Q.P = Bone(Around[FMath::RandRange(0, 11)]) + FMath::VRand() * 8.0 * Size; Q.V = N->GetVelocityShown() * .5 + FVector(TC::Rnd(-14, 14), TC::Rnd(-14, 14), TC::Rnd(90, 210)); Q.Drag = .7f; Q.Life = TC::Rnd(.28f, .55f); Q.S0 = TC::Rnd(13, 24) * Size; Q.S1 = 3; Q.Seed = FMath::FRand(); Q.C = FLinearColor(1.f, TC::Rnd(.13f, .27f), .015f) * TC::Rnd(3.5f, 7.f);
				Fx->Add(Q);
			}
			if (FMath::FRand() < .2f) Fx->Smoke(P + FVector(0, 0, 60) * Size, 46 * Size, .9f, FLinearColor(.02f, .02f, .02f), .28f);
		}
		if (S.Has(ETCMod::Frost) && FMath::FRand() < .45f)
		{
			FTCParticle Q;
			Q.Shape = 2; Q.P = P - FVector(0, 0, 20); Q.V = FVector(TC::Rnd(-40, 40), TC::Rnd(-40, 40), TC::Rnd(-60, -15)); Q.Drag = 1.2f; Q.Life = TC::Rnd(.7f, 1.3f); Q.S0 = 14; Q.S1 = 62 * Size; Q.C = FLinearColor(.45f, .8f, 1.f) * TC::Rnd(.14f, .32f);
			Fx->Add(Q);
		}
		if (S.Has(ETCMod::Veil) && FMath::FRand() < .5f) Fx->Smoke(P - FVector(0, 0, 40), 64 * Size, 1.1f, FLinearColor(.004f, .004f, .007f), .5f);
	}
	SparkWait -= Dt;
	if (SparkWait <= 0.f)
	{
		SparkWait = TC::Rnd(.25f, .9f);
		if (S.Has(ETCMod::Lightning)) { const FVector P = Bone(FMath::RandBool() ? TEXT("lowerarm_l") : TEXT("lowerarm_r")); Fx->Arc(P, P + FMath::VRand() * 34.0 * Size, FLinearColor(.4f, .65f, 1.f) * 1.8f, 1.3f); }
	}
	// the floor feels it
	if (S.Height > 1.4f && N->AirMode == 0)
	{
		StepLeft -= float(FVector::Dist2D(At, WasAt));
		if (StepLeft <= 0.f) { StepLeft = 125.f * Tall; Fx->PlayAt(TEXT("Thud"), At, .30f, TC::Rnd(.55f, .7f), 2600.f); if (Tall > 1.4f) Fx->Dust(At, .35f); }
	}
	WasAt = At;
	if (LaserLeft > 0.f)
	{
		LaserLeft -= Dt;
		const FVector H = Bone(TEXT("head")) + FVector(0, 0, 6.5) * Size, F = N->GetActorForwardVector() * 10.5 * Size, R = N->GetActorRightVector() * 3.4 * Size;
		for (int32 s = -1; s <= 1; s += 2) Fx->Beam(H + F + R * s, LaserAt + R * s, FLinearColor(1.f, .05f, .03f) * 2.6f, 5.f, .04f);
	}
}

void UTCSoldier::OnPower(uint8 Kind, const TArray<FVector_NetQuantize>& Pts)
{
	ATCNpc* N = Npc();
	UTCFx* Fx = UTCFx::Get(N);
	if (!Fx || bFaded) return;
	const FVector At = N->GetActorLocation(), P0 = Pts.Num() ? FVector(Pts[0]) : N->TiePoint(), F = N->GetActorForwardVector();
	const float Sz = Tall;
	UTCAnim* A = N->Body();
	switch (ETCPower(Kind))
	{
	case ETCPower::Swing:
		if (A) A->PlayShot(*FString::Printf(TEXT("Melee_%d"), FMath::RandRange(0, 2)), N->GetVelocityShown().SizeSquared2D() > 10000.0, 1.5f * S.Rate, .05f);
		Fx->PlayAt(TEXT("Swing"), At + FVector(0, 0, 120), .6f, TC::Rnd(.7f, .9f), 2500.f);
		Fx->Impact(FMath::Lerp(N->TiePoint(), P0, .7), -F, ETCImpact::Ink, S.Strength > 3.f ? 2.4f : 1.4f);
		if (S.Strength > 3.f) Fx->PlayAt(TEXT("Thud"), P0, .8f, TC::Rnd(.7f, .85f), 5000.f);
		if (S.Has(ETCMod::Blades)) Fx->Beam(N->TiePoint() + F * 60 - N->GetActorRightVector() * 130, N->TiePoint() + F * 170 + N->GetActorRightVector() * 120, FLinearColor(.9f, .85f, .7f) * .25f, 5.f, .09f);
		break;
	case ETCPower::Slam: case ETCPower::Land:
		if (A && ETCPower(Kind) == ETCPower::Slam) A->PlayShot(TEXT("Melee_2"), false, 1.5f, .05f);
		Fx->Dust(At + F * 60, 2.2f);
		Fx->Ring(At + FVector(0, 0, 12), ETCPower(Kind) == ETCPower::Slam ? 700.f : 480.f, .5f, FLinearColor(1.f, .7f, .35f) * 1.6f);
		Fx->Decal(At + F * 50, FVector::UpVector, 190.f, false);
		Fx->PlayAt(TEXT("Slam"), At, 1.f, TC::Rnd(.7f, .85f), 9000.f);
		break;
	case ETCPower::Jump: Fx->Dust(At, 1.f); Fx->PlayAt(TEXT("Throw"), At, .8f, .6f, 4000.f); break;
	case ETCPower::Blink:
		for (const FVector_NetQuantize& Q : Pts)
		{
			const FVector P(Q);
			Fx->Ring(P, 170.f, .35f, FLinearColor(.6f, .2f, 1.f) * 3.f);
			Fx->Light(P, FLinearColor(.6f, .2f, 1.f), 130.f, 900.f, .25f);
			for (int32 i = 0; i < 9; ++i) { FTCParticle Q2; Q2.Shape = 0; Q2.P = P + FMath::VRand() * 55.0; Q2.V = FMath::VRand() * 160.0; Q2.Life = TC::Rnd(.25f, .5f); Q2.S0 = 11; Q2.S1 = 1; Q2.C = FLinearColor(.6f, .22f, 1.f) * 5.f; Fx->Add(Q2); }
		}
		Fx->PlayAt(TEXT("Zap"), P0, .7f, 1.5f, 4000.f);
		break;
	case ETCPower::Breath:
	{
		const FVector M = N->Mesh->GetSocketLocation(TEXT("head")) + F * 16.0 * Sz, D = (P0 - M).GetSafeNormal();
		for (int32 i = 0; i < 9; ++i) Fx->Flame(M + D * 20.0, (D + FMath::VRand() * .12) * TC::Rnd(900.f, 1700.f));
		if (BubbleHit <= 0.f || !Bubble) Fx->PlayAt(TEXT("Flame"), M, .8f, .85f, 4000.f);
		break;
	}
	case ETCPower::Laser: LaserLeft = .42f; LaserAt = P0; Fx->Impact(P0, -F, ETCImpact::Ink, 1.6f); Fx->Light(P0, FLinearColor(1.f, .1f, .05f), 90.f, 700.f, .4f); Fx->PlayAt(TEXT("Laser"), N->TiePoint(), .9f, .7f, 8000.f); break;
	case ETCPower::Bolt:
	{
		if (A) A->PlayShot(TEXT("Melee_0"), true, 1.6f, .05f);
		FVector Prev = N->Mesh->GetSocketLocation(TEXT("hand_r"));
		for (const FVector_NetQuantize& Q : Pts) { Fx->Arc(Prev, Q, FLinearColor(.5f, .75f, 1.f) * 4.f, 6.f); Prev = Q; }
		Fx->PlayAt(TEXT("Tesla"), At, .95f, TC::Rnd(.95f, 1.1f), 9000.f);
		break;
	}
	case ETCPower::Scream:
	{
		const FVector M = N->Mesh->GetSocketLocation(TEXT("head")), D = (P0 - M).GetSafeNormal();
		for (int32 i = 0; i < 7; ++i) { FTCParticle Q; Q.Shape = 3; Q.P = M + D * (40.0 + i * 30.0); Q.V = D * (1500.0 + i * 130.0); Q.Life = .75f; Q.S0 = 18.f; Q.S1 = 420.f; Q.C = FLinearColor(.75f, .85f, 1.f) * .55f; Fx->Add(Q); }
		Fx->PlayAt(TEXT("TrollRoar"), M, .9f, 1.7f, 12000.f);
		break;
	}
	case ETCPower::Gravity:
		if (A) A->PlayShot(TEXT("Melee_1"), true, 1.2f, .05f);
		Fx->Beam(N->Mesh->GetSocketLocation(TEXT("hand_l")), P0, FLinearColor(.55f, .15f, 1.f) * 1.6f, 7.f, .35f);
		for (int32 i = 0; i < 34; ++i) { const FVector O = FMath::VRand() * TC::Rnd(250.f, 850.f); FTCParticle Q; Q.Shape = 1; Q.Len = 60; Q.P = P0 + O; Q.V = -O * 2.6; Q.Life = .38f; Q.S0 = 7; Q.S1 = 2; Q.C = FLinearColor(.55f, .18f, 1.f) * 4.f; Fx->Add(Q); }
		Fx->Ring(P0 - FVector(0, 0, 95), 820.f, .45f, FLinearColor(.55f, .15f, 1.f) * 3.f);
		Fx->Light(P0, FLinearColor(.55f, .15f, 1.f), 260.f, 1600.f, .5f);
		Fx->PlayAt(TEXT("Railgun"), P0, .8f, .45f, 9000.f);
		break;
	case ETCPower::Tendril:
		for (int32 i = 0; i < Pts.Num() && i < 4; ++i)
		{
			int32 Best = 0;
			for (int32 k = 1; k < 4; ++k) if (StrikeT[k] < StrikeT[Best]) Best = k;
			Strike[Best] = Pts[i];
			StrikeT[Best] = 1.f;
			Fx->Ink(Pts[i], FVector::UpVector, 1.f);
		}
		Fx->PlayAt(TEXT("Ink"), P0, .7f, TC::Rnd(.8f, 1.2f), 3000.f);
		break;
	case ETCPower::Block: BubbleHit = 1.f; Fx->PlayAt(TEXT("Zap"), At, .3f, 1.8f, 2500.f); break;
	case ETCPower::Break: BubbleHit = 1.f; Fx->Ring(N->TiePoint(), 260.f, .4f, FLinearColor(.2f, .8f, 1.f) * 3.f); Fx->PlayAt(TEXT("Glass"), At, .7f, 1.3f, 4000.f); break;
	case ETCPower::Rise:
		Fx->Explosion(At + FVector(0, 0, 90), 850.f);
		for (int32 i = 0; i < 40; ++i) { const float G = i / 40.f * 6.283f; Fx->Flame(At + FVector(0, 0, 60), FVector(FMath::Cos(G), FMath::Sin(G), TC::Rnd(.1f, 1.f)) * TC::Rnd(500.f, 1100.f)); }
		Fx->Light(At + FVector(0, 0, 150), FLinearColor(1.f, .5f, .12f), 700.f, 3000.f, 1.2f);
		if (A) A->PlayShot(TEXT("Hit_Heavy"), false, .8f, .1f);
		break;
	case ETCPower::Dodge: Fx->Dust(At, .4f); Fx->PlayAt(TEXT("Swing"), At, .4f, 1.4f, 2000.f); break;
	case ETCPower::Thorn: Fx->Impact(P0, F, ETCImpact::Ink, 1.6f); Fx->PlayAt(TEXT("TrollHit"), P0, .6f, 1.2f, 3000.f); break;
	default: break;
	}
}
