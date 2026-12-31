#include "TCCommand.h"
#include "TrollgeCivilization.h"
#include "TCBuildable.h"
#include "TCCatalog.h"
#include "TCCharacter.h"
#include "TCConvoy.h"
#include "TCFx.h"
#include "TCLab.h"
#include "TCNpc.h"
#include "TCOffice.h"
#include "TCTerrain.h"
#include "TCTrollge.h"
#include "TCVehicle.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Net/UnrealNetwork.h"

// ================================================================== loot
ATCLoot::ATCLoot()
{
	bReplicates = true;
	NetDormancy = DORM_Initial;
	SetNetCullDistanceSquared(FMath::Square(20000.f));
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
	Mesh->SetCollisionProfileName(TEXT("BlockAll"));
	Mesh->SetCollisionResponseToChannel(ECC_GameTraceChannel2, ECR_Ignore);
	Mesh->SetCanEverAffectNavigation(false);
}

void ATCLoot::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ATCLoot, Content);
	DOREPLIFETIME(ATCLoot, Mission);
	DOREPLIFETIME(ATCLoot, Look);
}

void ATCLoot::BeginPlay()
{
	Super::BeginPlay();
	OnRep_Look();
}

void ATCLoot::OnRep_Look()
{
	static const TCHAR* M[] = {TEXT("Objects/SM_Obj_Crate"), TEXT("Objects/SM_Obj_AmmoCrate"), TEXT("Objects/SM_Obj_Barrel"), TEXT("Weapons/SM_Wpn_Medkit")};
	Mesh->SetStaticMesh(TCCat::Mesh(M[Look % 4]));
	Mesh->SetRelativeScale3D(FVector(Look % 4 == 3 ? 1.6f : Look % 4 == 0 ? .7f : .9f));
}

FString ATCLoot::Describe() const
{
	return TC::Goods(Content);
}

FString ATCLoot::Take(ATCCharacter* Who)
{
	const ATCGameState* GS = ATCGameState::Get(this);
	const FString S = Describe();
	if (GS && GS->HQ()) GS->HQ()->Gain(Content);
	if (Mission) if (UTCCommand* C = UTCCommand::Get(this)) C->OnLoot(Mission);
	Destroy();
	return FString::Printf(TEXT("Collected %s. Runners will bring it home."), *S);
}

// ================================================================== command
UTCCommand* UTCCommand::Get(const UObject* Ctx)
{
	const UWorld* W = Ctx ? Ctx->GetWorld() : nullptr;
	return W ? W->GetSubsystem<UTCCommand>() : nullptr;
}

void UTCCommand::Tick(float Dt)
{
	Super::Tick(Dt);
	UWorld* W = GetWorld();
	ATCGameState* GS = W ? W->GetGameState<ATCGameState>() : nullptr;
	if (!GS || !GS->HasAuthority() || !GS->HQ()) return;
	if (!bHooked)
	{
		bHooked = true;
		GS->OnTrollKilled.AddUObject(this, &UTCCommand::OnKill);
	}
	SquadWait -= Dt;
	if (SquadWait <= 0.f)
	{
		SquadWait = .2f;
		TickSquads(.2f);
	}
	TickMissions(Dt);
	TickStrikes(Dt);
	for (ATCOffice* O : GS->Offices)
	{
		if (O && O->bActive && (O->Type == ETCOfficeType::Abandoned || O->Type == ETCOfficeType::Overrun) && !Ruins.Contains(O->Index)) StockRuin(O);
	}
}

// ------------------------------------------------------------------ squads
FVector UTCCommand::SlotPos(const UObject* Ctx, const FTCSquad& S, int32 Slot, int32 Count)
{
	Count = FMath::Max(1, Count);
	FVector2D O = FVector2D::ZeroVector;                                  // X forward, Y right
	const float Sp = 135.f;
	switch (S.Formation)
	{
	case ETCFormation::Phalanx:
	{
		const int32 W = FMath::Clamp(FMath::CeilToInt32(FMath::Sqrt(Count * 2.4f)), 1, 12);
		O = FVector2D(-(Slot / W) * 115.f, ((Slot % W) - (FMath::Min(Count, W) - 1) * .5f) * 95.f);
		break;
	}
	case ETCFormation::Line: O = FVector2D(0, (Slot - (Count - 1) * .5f) * Sp); break;
	case ETCFormation::Column: O = FVector2D(-(Slot / 2) * Sp, (Slot % 2 ? 1 : -1) * 70.f); break;
	case ETCFormation::Wedge: { const int32 K = (Slot + 1) / 2; O = FVector2D(-K * 120.f, (Slot % 2 ? 1 : -1) * K * 120.f); break; }
	case ETCFormation::Circle: { const float A = Slot * 2 * PI / Count, R = FMath::Max(190.f, Count * Sp / (2 * PI)); O = FVector2D(FMath::Cos(A), FMath::Sin(A)) * R; break; }
	default: { const float A = Slot * 2.39996f, R = 170.f * FMath::Sqrt(Slot + .6f); O = FVector2D(FMath::Cos(A), FMath::Sin(A)) * R; break; }
	}
	const FVector2D R = O.GetRotated(S.Yaw);
	FVector P(S.Anchor.X + R.X, S.Anchor.Y + R.Y, S.Anchor.Z);
	if (const UTCTerrain* T = UTCTerrain::Get(Ctx))
	{
		const float H = T->Height(P.X, P.Y);
		if (FMath::Abs(H - P.Z) < 400.f && !(FMath::Abs(P.X) < 5200 && FMath::Abs(P.Y) < 4200)) P.Z = H;
	}
	return P;
}

int32 UTCCommand::CreateSquad(const TArray<int32>& People, APawn* Leader)
{
	ATCGameState* GS = GetWorld()->GetGameState<ATCGameState>();
	static const TCHAR* Names[] = {TEXT("Alpha"), TEXT("Bravo"), TEXT("Charlie"), TEXT("Delta"), TEXT("Echo"), TEXT("Foxtrot"), TEXT("Golf"), TEXT("Hotel"), TEXT("India"), TEXT("Juliet"), TEXT("Kilo"), TEXT("Lima")};
	FTCSquad S;
	S.Id = NextSquad++;
	for (const TCHAR* N : Names)
	{
		if (!GS->Squads.ContainsByPredicate([N](const FTCSquad& Q) { return Q.Name == N; })) { S.Name = N; break; }
	}
	if (S.Name.IsEmpty()) S.Name = FString::Printf(TEXT("Squad %d"), S.Id);
	S.Order = Leader ? ETCSquadOrder::Follow : ETCSquadOrder::Hold;
	S.Leader = Leader;
	const FVector At = Leader ? Leader->GetActorLocation() - FVector(0, 0, 88) : GS->HQ()->ToWorld(FVector(0, 3300, 0));
	S.Anchor = At;
	S.Yaw = Leader ? Leader->GetActorRotation().Yaw : 90.f;
	GS->Squads.Add(S);
	for (int32 P : People) Join(S.Id, P);
	return S.Id;
}

int32 UTCCommand::Muster(APawn* Leader, int32 Count)
{
	ATCGameState* GS = GetWorld()->GetGameState<ATCGameState>();
	ATCOffice* HQ = GS->HQ();
	TArray<TPair<double, int32>> L;
	for (const FTCPerson& P : HQ->People)
	{
		if ((P.Role == ETCRole::Soldier || P.Role == ETCRole::Supersoldier || P.Role == ETCRole::Guard) && P.Squad == 0 && !P.bRoad && !P.Lab && P.Health > 40)
		{
			const ATCNpc* A = HQ->Actor(P.Id);
			if (A) L.Add({FVector::DistSquared(A->GetActorLocation(), Leader ? Leader->GetActorLocation() : HQ->GetActorLocation()) * (P.Role == ETCRole::Guard ? 9.0 : 1.0), P.Id});
		}
	}
	L.Sort([](const TPair<double, int32>& A, const TPair<double, int32>& B) { return A.Key < B.Key; });
	TArray<int32> Ids;
	for (int32 i = 0; i < L.Num() && i < Count; ++i) Ids.Add(L[i].Value);
	return Ids.Num() ? CreateSquad(Ids, Leader) : 0;
}

void UTCCommand::Join(int32 Squad, int32 Person)
{
	ATCGameState* GS = GetWorld()->GetGameState<ATCGameState>();
	FTCSquad* S = GS->Squad(Squad);
	FTCPerson* P = GS->HQ()->Person(Person);
	if (!S || !P || P->bRoad) return;                                     // out with a supply transport
	P->Squad = Squad;
	P->Order = ETCTask::Idle;
	if (P->Role == ETCRole::Civilian) GS->HQ()->Assign(Person, ETCRole::Soldier);
	if (ATCNpc* A = GS->HQ()->Actor(Person)) { A->SquadId = Squad; A->Replan(); }
}

void UTCCommand::Quit(int32 Person)
{
	ATCGameState* GS = GetWorld()->GetGameState<ATCGameState>();
	if (FTCPerson* P = GS->HQ()->Person(Person)) P->Squad = 0;
	if (ATCNpc* A = GS->HQ()->Actor(Person)) { A->SquadId = 0; A->Replan(); }
}

void UTCCommand::Disband(int32 Squad)
{
	ATCGameState* GS = GetWorld()->GetGameState<ATCGameState>();
	if (FTCSquad* S = GS->Squad(Squad)) if (S->Mission) return;
	for (FTCPerson& P : GS->HQ()->People) if (P.Squad == Squad) Quit(P.Id);
	GS->Squads.RemoveAll([Squad](const FTCSquad& S) { return S.Id == Squad; });
}

void UTCCommand::Order(int32 Squad, ETCSquadOrder O, const FVector& At, float Yaw, APawn* Leader)
{
	ATCGameState* GS = GetWorld()->GetGameState<ATCGameState>();
	FTCSquad* S = GS->Squad(Squad);
	if (!S || S->Mission) return;
	S->Order = O;
	if (O == ETCSquadOrder::Follow) S->Leader = Leader;
	else if (O == ETCSquadOrder::ReturnHome) { S->Anchor = GS->HQ()->ToWorld(FVector(0, 3300, 0)); S->Yaw = 90; }
	else if (O != ETCSquadOrder::Hold) { S->Anchor = At; S->Yaw = Yaw; }
	for (const TWeakObjectPtr<ATCNpc>& N : GS->Npcs)
	{
		if (N.IsValid() && N->SquadId == Squad)
		{
			N->Replan();
			if (N->Slot == 0)
			{
				static const TCHAR* L[] = {TEXT("On you, Director."), TEXT("Holding here."), TEXT("Moving."), TEXT("Moving, weapons free."), TEXT("CHARGE!"), TEXT("We'll defend it."), TEXT("Heading home.")};
				N->Say(L[int32(O)], 2.5f);
			}
			if (O == ETCSquadOrder::Follow && Leader)
			{
				const ATCCharacter* C = Cast<ATCCharacter>(Leader);
				if (C && !C->Vehicle && N->Vehicle) N->Vehicle->Leave(N.Get());
			}
		}
	}
}

void UTCCommand::SetFormation(int32 Squad, ETCFormation F)
{
	if (FTCSquad* S = GetWorld()->GetGameState<ATCGameState>()->Squad(Squad)) S->Formation = F;
}

void UTCCommand::TickSquads(float Dt)
{
	ATCGameState* GS = GetWorld()->GetGameState<ATCGameState>();
	ATCOffice* HQ = GS->HQ();
	for (int32 k = GS->Squads.Num() - 1; k >= 0; --k)
	{
		FTCSquad& S = GS->Squads[k];
		int32 N = 0;
		float Hp = 0;
		TArray<ATCNpc*> Men;
		for (FTCPerson& P : HQ->People)
		{
			if (P.Squad != S.Id) continue;
			++N;
			Hp += P.Health;
			if (ATCNpc* A = HQ->Actor(P.Id)) Men.Add(A);
		}
		if (N == 0)
		{
			if (S.Mission) if (FTCMission* M = GS->Mission(S.Mission)) FinishMission(*M, false);
			GS->Alert(ETCAlert::Warning, FString::Printf(TEXT("%s squad no longer exists."), *S.Name));
			GS->Squads.RemoveAt(k);
			continue;
		}
		S.Count = uint8(FMath::Min(255, N));
		S.Health = Hp / (N * 100.f);
		Men.Sort([](const ATCNpc& A, const ATCNpc& B) { return A.PersonId < B.PersonId; });
		for (int32 i = 0; i < Men.Num(); ++i) Men[i]->Slot = i;
		if (S.Order == ETCSquadOrder::Follow)
		{
			APawn* L = S.Leader;
			if (!L) { S.Order = ETCSquadOrder::Hold; continue; }
			const ATCCharacter* C = Cast<ATCCharacter>(L);
			ATCVehicle* V = C ? C->Vehicle.Get() : nullptr;
			if (V)
			{
				// mount up as long as there are seats
				S.Anchor = V->GetActorLocation() - V->GetActorForwardVector() * 700 - FVector(0, 0, 100);
				for (ATCNpc* M : Men)
				{
					if (!M->Vehicle && V->FreeSeat(false) > 0 && FVector::DistSquared2D(M->GetActorLocation(), V->GetActorLocation()) < FMath::Square(1100.f) && V->Speed() < 300.f) V->Enter(M);
				}
			}
			else
			{
				for (ATCNpc* M : Men) if (M->Vehicle && M->Vehicle->Speed() < 200.f && M->Vehicle->Altitude() < 350.f) M->Vehicle->Leave(M);
				const FVector P = L->GetActorLocation() - FVector(0, 0, 88);
				const FVector F = L->GetActorForwardVector().GetSafeNormal2D();
				const FVector Goal = P - F * 330.f;
				if (FVector::DistSquared2D(Goal, S.Anchor) > FMath::Square(150.f) || FMath::Abs(Goal.Z - S.Anchor.Z) > 100)
				{
					S.Anchor = Goal;
					S.Yaw = L->GetActorRotation().Yaw;
				}
			}
		}
	}
}

void UTCCommand::SendAway(FTCSquad& S, bool bAway)
{
	ATCGameState* GS = GetWorld()->GetGameState<ATCGameState>();
	ATCOffice* HQ = GS->HQ();
	for (FTCPerson& P : HQ->People)
	{
		if (P.Squad != S.Id) continue;
		if (bAway)
		{
			if (ATCNpc* A = HQ->Actor(P.Id)) { HQ->Actors.Remove(P.Id); A->Destroy(); }
		}
		else if (!HQ->Actor(P.Id))
		{
			const FVector At = FVector(S.Anchor) + FVector(TC::Rnd(-300, 300), TC::Rnd(-300, 300), 0);
			P.Food = FMath::Max(P.Food, 25.f);
			P.Water = FMath::Max(P.Water, 25.f);
			FActorSpawnParameters SP;
			SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			ATCNpc* N = GetWorld()->SpawnActor<ATCNpc>(UTCTerrain::Get(this)->Ground(At.X, At.Y), FRotator::ZeroRotator, SP);
			N->Init(HQ, P);
			HQ->Actors.Add(P.Id, N);
		}
	}
}

// ------------------------------------------------------------------ missions
void UTCCommand::OfferMissions()
{
	ATCGameState* GS = GetWorld()->GetGameState<ATCGameState>();
	const UTCTerrain* T = UTCTerrain::Get(this);
	int32 Open = 0;
	for (const FTCMission& M : GS->Missions) Open += M.State == 0;
	if (Open >= 6 || !T) return;
	const float Day = GS->Day();
	FTCMission M;
	M.Id = NextMission++;
	auto PickOffice = [&](TFunctionRef<bool(const ATCOffice*)> F) -> ATCOffice*
	{
		TArray<ATCOffice*> L;
		for (ATCOffice* O : GS->Offices) if (O && !O->IsHQ() && F(O) && !GS->Missions.ContainsByPredicate([O](const FTCMission& Q) { return Q.Office == O->Index && Q.State < 2; })) L.Add(O);
		return L.Num() ? L[FMath::RandRange(0, L.Num() - 1)] : nullptr;
	};
	auto Wild = [&](float Min, float Max)
	{
		for (int32 i = 0; i < 30; ++i)
		{
			const float A = FMath::FRand() * 2 * PI, D = TC::Rnd(Min, Max);
			const FVector2D P(FMath::Cos(A) * D, FMath::Sin(A) * D);
			if (!T->InLake(P.X, P.Y) && T->Slope(P.X, P.Y) < .4f) return T->Ground(P.X, P.Y);
		}
		return T->Ground(Min, 0);
	};
	const float K = FMath::FRand();
	const float Diff = 1.f + Day * .07f;
	if (K < .28f)
	{
		ATCOffice* O = PickOffice([](const ATCOffice* Q) { return Q->Type == ETCOfficeType::Abandoned || Q->Type == ETCOfficeType::Overrun; });
		if (!O) return;
		M.Kind = TEXT("Scavenge"); M.Office = O->Index; M.Loc = O->GetActorLocation(); M.Goal = 5; M.HoursLeft = 40;
		M.Title = FString::Printf(TEXT("Scavenge %s"), *O->OfficeName);
		M.Status = TEXT("Search the ruins for five supply caches.");
		M.Reward = FTCStock::Make(FMath::RandRange(150, 500), FMath::RandRange(40, 160), FMath::RandRange(20, 90), FMath::RandRange(10, 50), FMath::RandRange(120, 320), FMath::RandRange(60, 260));
		M.Odds = .72f;
	}
	else if (K < .5f)
	{
		M.Kind = TEXT("Hunt"); M.Loc = Wild(40000, 150000); M.Goal = FMath::RoundToInt32(TC::Rnd(6, 11) * Diff); M.HoursLeft = 30;
		M.Title = TEXT("Thin the herd");
		M.Status = FString::Printf(TEXT("Destroy %d Trollge around the marked area."), M.Goal);
		M.Reward = FTCStock::Make(FMath::RandRange(300, 700) * Diff, 0, 0, 0, FMath::RandRange(40, 120), FMath::RandRange(80, 200), 0, 1 + FMath::RandRange(0, 2));
		M.Odds = .62f;
	}
	else if (K < .72f)
	{
		M.Kind = TEXT("Rescue"); M.Loc = T->NearestRoadPoint(Wild(50000, 190000)); M.Goal = FMath::RandRange(2, 6); M.HoursLeft = 16;
		M.Title = TEXT("Survivors on the road");
		M.Status = FString::Printf(TEXT("%d people are hiding near the road. Bring them home."), M.Goal);
		M.Reward = FTCStock::Make(120, 0, 0, 0, 0, 0);
		M.Odds = .66f;
	}
	else if (K < .86f)
	{
		ATCOffice* O = PickOffice([](const ATCOffice* Q) { return Q->bKnown && Q->Stats.Pop > 0; });
		if (!O) return;
		M.Kind = TEXT("Deliver"); M.Office = O->Index; M.Loc = O->GetActorLocation(); M.Goal = 1; M.HoursLeft = 34;
		M.Title = FString::Printf(TEXT("Supply run to %s"), *O->OfficeName);
		M.Status = TEXT("Drive or fly there with a vehicle. 60 food and 60 water are loaded on departure.");
		M.Reward = FTCStock::Make(FMath::RandRange(500, 1100), 0, 0, FMath::RandRange(0, 40), FMath::RandRange(60, 220), FMath::RandRange(0, 200));
		M.Odds = .82f;
	}
	else
	{
		ATCOffice* O = PickOffice([](const ATCOffice* Q) { return Q->Type == ETCOfficeType::Abandoned || Q->Type == ETCOfficeType::Overrun; });
		if (!O || Day < 3) return;
		M.Kind = TEXT("Reclaim"); M.Office = O->Index; M.Loc = O->GetActorLocation(); M.Goal = FMath::RoundToInt32(8 * Diff); M.HoursLeft = 60;
		M.Title = FString::Printf(TEXT("Reclaim %s"), *O->OfficeName);
		M.Status = FString::Printf(TEXT("Destroy %d Trollge around the building so settlers can move in."), M.Goal);
		M.Reward = FTCStock::Make(800, 0, 0, 0, 200, 0, 0, 3);
		M.Odds = .45f;
	}
	GS->Missions.Add(M);
}

FString UTCCommand::StartMission(int32 Id, int32 Squad, bool bPlayerLed)
{
	ATCGameState* GS = GetWorld()->GetGameState<ATCGameState>();
	FTCMission* M = GS->Mission(Id);
	if (!M || M->State != 0) return TEXT("That mission is no longer available.");
	FTCSquad* S = GS->Squad(Squad);
	if (!bPlayerLed)
	{
		if (!S) return TEXT("Choose a squad for this mission first.");
		if (S->Mission) return TEXT("That squad is already on a mission.");
		if (S->Count < 3) return TEXT("Nobody goes out there with fewer than three people.");
	}
	if (M->Kind == TEXT("Deliver") && !GS->HQ()->Spend(FTCStock::Make(0, 60, 60))) return TEXT("We need 60 food and 60 water to load up.");
	M->State = 1;
	M->bPlayerLed = bPlayerLed;
	M->Squad = bPlayerLed ? 0 : Squad;
	const UTCTerrain* T = UTCTerrain::Get(this);
	if (bPlayerLed)
	{
		if (M->Kind == TEXT("Hunt") || M->Kind == TEXT("Reclaim"))
		{
			// make sure there is something to hunt
			const int32 Have = GS->Trolls->CountNear(M->Loc, 9000.f, true);
			for (int32 i = Have; i < M->Goal + 2; ++i)
			{
				const FVector P = FVector(M->Loc) + FVector(TC::Rnd(-4200, 4200), TC::Rnd(-4200, 4200), 0);
				GS->Trolls->Spawn(T->Ground(P.X, P.Y), ETCPhase::Hostile);
			}
		}
		else if (M->Kind == TEXT("Rescue"))
		{
			for (int32 i = 0; i < M->Goal; ++i)
			{
				const FVector P = FVector(M->Loc) + FVector(TC::Rnd(-350, 350), TC::Rnd(-350, 350), 0);
				const FVector At = T->Ground(P.X, P.Y);
				const int32 Pid = GS->HQ()->AddPerson(ETCRole::Civilian, true, &At);
				if (ATCNpc* A = GS->HQ()->Actor(Pid)) { A->OrderHold(At, false); A->Say(TEXT("Over here! Please!"), 6.f); }
				if (FTCPerson* Q = GS->HQ()->Person(Pid)) { Q->Food = 30; Q->Water = 25; Q->Sanity = 35; Q->Trust = -float(M->Id); }
			}
			for (int32 i = 0; i < 4 + GS->Day() / 3; ++i)
			{
				const FVector P = FVector(M->Loc) + FMath::VRand().GetSafeNormal2D() * TC::Rnd(3500, 6000);
				GS->Trolls->Spawn(T->Ground(P.X, P.Y), ETCPhase::Hostile);
			}
		}
		else if (M->Kind == TEXT("Scavenge"))
		{
			ATCOffice* O = GS->Offices.IsValidIndex(M->Office) ? GS->Offices[M->Office].Get() : nullptr;
			for (int32 i = 0; O && i < M->Goal; ++i)
			{
				const FTCRoom* R = nullptr;
				TArray<const FTCRoom*> L;
				for (const FTCRoom& Q : O->Rooms) if (Q.Floor >= 0 && Q.Type != ETCRoom::Stairs && Q.Type != ETCRoom::Corridor && Q.Type != ETCRoom::Restroom) L.Add(&Q);
				if (L.Num()) R = L[(i * 7 + Id) % L.Num()];
				if (!R) break;
				ATCLoot* X = GetWorld()->SpawnActor<ATCLoot>(O->ToWorld(TCPlan::CellCenter(R->Floor, R->X + (i % R->W), R->Y + (i % R->H)) + FVector(90, 60, 2)), FRotator(0, i * 40, 0));
				X->Mission = Id;
				X->Look = uint8(i % 2);
				X->Content = FTCStock::Make(20, 10, 10, 4, 20, 20);
				X->OnRep_Look();
			}
		}
		GS->Alert(ETCAlert::Mission, FString::Printf(TEXT("Mission started: %s. %s"), *M->Title, *M->Status), M->Loc);
	}
	else
	{
		const float Dist = FVector::Dist2D(M->Loc, GS->HQ()->GetActorLocation());
		float Power = 0;
		for (const FTCPerson& P : GS->HQ()->People) if (P.Squad == Squad) Power += (P.Mods ? 2.5f + 1.7f * TCLab::Count(P.Mods) : P.Role == ETCRole::Supersoldier ? 6.f : 1.f) * (.6f + P.Skill) * P.Health / 100.f;
		M->Odds = FMath::Clamp(M->Odds * .55f + Power * .055f - GS->Day() * .008f, .08f, .97f);
		M->HoursLeft = 2.5f + Dist / 42000.f + M->Goal * .22f;
		M->Progress = 0.f;
		S->Mission = Id;
		S->Order = ETCSquadOrder::MoveTo;
		const FVector D = (FVector(M->Loc) - GS->HQ()->GetActorLocation()).GetSafeNormal2D();
		S->Anchor = T->Ground(D.X * 9500, D.Y * 9500);
		S->Yaw = D.Rotation().Yaw;
		GS->Alert(ETCAlert::Mission, FString::Printf(TEXT("%s squad is leaving for: %s (%.0f%% chance)"), *S->Name, *M->Title, M->Odds * 100), M->Loc);
	}
	return TEXT("");
}

void UTCCommand::CancelMission(int32 Id)
{
	ATCGameState* GS = GetWorld()->GetGameState<ATCGameState>();
	if (FTCMission* M = GS->Mission(Id))
	{
		if (M->State == 0) GS->Missions.RemoveAll([Id](const FTCMission& Q) { return Q.Id == Id; });
		else if (M->State == 1) FinishMission(*M, false);
	}
}

void UTCCommand::OnLoot(int32 Id)
{
	ATCGameState* GS = GetWorld()->GetGameState<ATCGameState>();
	if (FTCMission* M = GS->Mission(Id))
	{
		if (M->State != 1) return;
		++M->Count;
		if (M->Count >= M->Goal) FinishMission(*M, true);
	}
}

void UTCCommand::OnKill(ETCPhase P, const FVector& At, AActor* Killer, bool bFinal)
{
	ATCGameState* GS = GetWorld()->GetGameState<ATCGameState>();
	if (P == ETCPhase::Tangled) if (const ATCCharacter* C = Cast<ATCCharacter>(Killer)) if (UTCDuty* D = UTCDuty::Get(this)) D->Deed(C, ETCDeed::Tangled);
	for (FTCMission& M : GS->Missions)
	{
		if (M.State == 1 && M.bPlayerLed && (M.Kind == TEXT("Hunt") || M.Kind == TEXT("Reclaim")) && FVector::DistSquared2D(M.Loc, At) < FMath::Square(16000.f))
		{
			++M.Count;
			if (M.Count >= M.Goal) { FinishMission(M, true); break; }
		}
	}
}

void UTCCommand::FinishMission(FTCMission& M, bool bWon)
{
	ATCGameState* GS = GetWorld()->GetGameState<ATCGameState>();
	ATCOffice* HQ = GS->HQ();
	if (M.State >= 2) return;
	M.State = bWon ? 2 : 3;
	M.HoursLeft = 5.f;                                                    // stays listed for a while
	if (FTCSquad* S = GS->Squad(M.Squad))
	{
		// the price of going outside
		TArray<int32> Men;
		for (const FTCPerson& P : HQ->People) if (P.Squad == S->Id) Men.Add(P.Id);
		const float Risk = bWon ? .06f : .34f;
		int32 Lost = 0;
		for (int32 Id : Men)
		{
			if (FTCPerson* P = HQ->Person(Id))
			{
				P->Health = FMath::Max(10.f, P->Health - TC::Rnd(0, bWon ? 35 : 75));
				P->Skill = FMath::Min(1.f, P->Skill + .05f);
				if (FMath::FRand() < Risk && Men.Num() - Lost > 1) { ++Lost; HQ->OnPersonDied(Id, M.Loc, false, TEXT("did not come back from the mission")); }
			}
		}
		S->Mission = 0;
		S->Order = ETCSquadOrder::ReturnHome;
		SendAway(*S, false);
		S->Anchor = HQ->ToWorld(FVector(0, 3300, 0));
		S->Yaw = 90.f;
	}
	if (bWon)
	{
		HQ->Gain(M.Reward);
		HQ->Book(ETCMoney::Missions, M.Reward[ETCRes::Money]);
		// whoever was out there remembers it
		if (UTCDuty* D = UTCDuty::Get(this); D && M.bPlayerLed) for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
		{
			const ATCCharacter* C = It->Get() ? Cast<ATCCharacter>(It->Get()->GetPawn()) : nullptr;
			if (!C || FVector::DistSquared2D(C->GetActorLocation(), M.Loc) > FMath::Square(40000.0)) continue;
			D->Deed(C, ETCDeed::Mission);
			if (M.Kind == TEXT("Reclaim")) D->Deed(C, ETCDeed::Reclaim);
		}
		HQ->Stock[ETCRes::Samples] += 0.f;
		ATCOffice* O = GS->Offices.IsValidIndex(M.Office) ? GS->Offices[M.Office].Get() : nullptr;
		if (M.Kind == TEXT("Deliver") && O) O->Relation = FMath::Min(100.f, O->Relation + 18.f);
		if (M.Kind == TEXT("Rescue") && !M.bPlayerLed)
		{
			for (int32 i = 0; i < M.Goal; ++i) { const FVector At = HQ->ToWorld(FVector(TC::Rnd(-400, 400), 5000, 0)); HQ->AddPerson(ETCRole::Civilian, true, &At); }
		}
		if (M.Kind == TEXT("Reclaim") && O)
		{
			O->Type = ETCOfficeType::Struggling;
			O->Stats.Pop = 12;
			O->Relation = 88.f;
			O->bKnown = true;
			O->Broken.Reset();
			O->Stock = FTCStock::Make(300, 160, 160, 20, 200, 200);
			O->MarkDirty();
			if (O->bActive) for (int32 i = 0; i < 12; ++i) O->AddPerson(i < 3 ? ETCRole::Guard : i == 3 ? ETCRole::Manager : ETCRole::Civilian);
		}
		FString R;
		for (int32 i = 0; i < 8; ++i) if (M.Reward.V[i] > 0) R += FString::Printf(TEXT(" +%s %s"), *TC::Num(M.Reward.V[i]), *FString(TC::ResName(ETCRes(i))).ToLower());
		GS->Alert(ETCAlert::Good, FString::Printf(TEXT("Mission accomplished: %s.%s"), *M.Title, *R), M.Loc);
	}
	else GS->Alert(ETCAlert::Warning, FString::Printf(TEXT("Mission failed: %s."), *M.Title), M.Loc);
}

void UTCCommand::TickMissions(float Dt)
{
	ATCGameState* GS = GetWorld()->GetGameState<ATCGameState>();
	const float H = Dt * GS->HoursPerSecond();
	OfferWait -= H;
	if (OfferWait <= 0.f)
	{
		OfferWait = TC::Rnd(1.5f, 4.f);
		// a new game starts with a few leads instead of an empty board
		const bool bFresh = GS->Missions.Num() == 0 && GS->Day() < 2;
		OfferMissions();
		for (int32 i = 0; bFresh && i < 14 && GS->Missions.Num() < 3; ++i) OfferMissions();
	}
	for (int32 i = GS->Missions.Num() - 1; i >= 0; --i)
	{
		FTCMission& M = GS->Missions[i];
		M.HoursLeft -= H;
		if (M.State != 1)
		{
			if (M.HoursLeft <= 0.f) GS->Missions.RemoveAt(i);
			continue;
		}
		if (!M.bPlayerLed)
		{
			FTCSquad* S = GS->Squad(M.Squad);
			if (!S) continue;
			M.Progress = FMath::Min(1.f, M.Progress + H / FMath::Max(.5f, M.HoursLeft + H));
			if (S->Order == ETCSquadOrder::MoveTo)
			{
				// vanish over the hill once everybody is far enough out
				bool bOut = true;
				for (const FTCPerson& P : GS->HQ()->People)
				{
					if (P.Squad != S->Id) continue;
					const ATCNpc* A = GS->HQ()->Actor(P.Id);
					if (A && FVector::DistSquared2D(A->GetActorLocation(), S->Anchor) > FMath::Square(1500.f)) bOut = false;
				}
				if (bOut || M.Progress > .35f) { SendAway(*S, true); S->Order = ETCSquadOrder::Hold; }
			}
			if (M.HoursLeft <= 0.f) FinishMission(M, FMath::FRand() < M.Odds);
			continue;
		}
		M.Progress = float(M.Count) / FMath::Max(1, M.Goal);
		if (M.Kind == TEXT("Rescue"))
		{
			int32 Alive = 0, Safe = 0;
			for (FTCPerson& P : GS->HQ()->People)
			{
				if (P.Trust != -float(M.Id)) continue;
				++Alive;
				ATCNpc* A = GS->HQ()->Actor(P.Id);
				if (!A) continue;
				if (GS->HQ()->Owns(A->GetActorLocation())) { ++Safe; P.Trust = .8f; A->OrderFree(); A->Say(TEXT("Real walls! Thank you, Director."), 5.f); ++M.Count; }
				else if (P.Order == ETCTask::Hold)
				{
					for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
					{
						APawn* Pw = It->Get() ? It->Get()->GetPawn() : nullptr;
						if (Pw && FVector::DistSquared(Pw->GetActorLocation(), A->GetActorLocation()) < FMath::Square(1600.f)) { A->OrderFollow(Pw); A->Say(TEXT("A Director? Get us out of here!"), 4.f); break; }
					}
				}
			}
			if (Alive - Safe == 0) { FinishMission(M, M.Count > 0); continue; }
		}
		else if (M.Kind == TEXT("Deliver"))
		{
			for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
			{
				const ATCCharacter* C = It->Get() ? Cast<ATCCharacter>(It->Get()->GetPawn()) : nullptr;
				if (C && C->Vehicle && FVector::DistSquared2D(C->GetActorLocation(), M.Loc) < FMath::Square(6500.f)) { M.Count = 1; FinishMission(M, true); break; }
			}
			if (M.State != 1) continue;
		}
		if (M.HoursLeft <= 0.f) FinishMission(M, false);
	}
}

void UTCCommand::StockRuin(ATCOffice* O)
{
	Ruins.Add(O->Index);
	FRandomStream R(O->Index * 77 + 9);
	const UTCTerrain* T = UTCTerrain::Get(this);
	ATCGameState* GS = GetWorld()->GetGameState<ATCGameState>();
	for (const FTCRoom& Q : O->Rooms)
	{
		if (Q.Type == ETCRoom::Stairs || Q.Type == ETCRoom::Corridor || Q.Type == ETCRoom::Restroom || R.FRand() > .55f) continue;
		const FVector P = O->ToWorld(TCPlan::CellCenter(Q.Floor, Q.X + R.RandRange(0, Q.W - 1), Q.Y + R.RandRange(0, Q.H - 1)) + FVector(R.FRandRange(-120, 120), R.FRandRange(-120, 120), 2));
		ATCLoot* L = GetWorld()->SpawnActor<ATCLoot>(P, FRotator(0, R.FRandRange(0, 360), 0));
		const float K = R.FRand();
		L->Look = K < .4f ? 0 : K < .65f ? 1 : K < .8f ? 2 : 3;
		L->Content = K < .4f ? FTCStock::Make(R.RandRange(10, 80), R.RandRange(10, 50), R.RandRange(0, 40), 0, R.RandRange(20, 70)) : K < .65f ? FTCStock::Make(0, 0, 0, 0, 0, R.RandRange(40, 160)) : K < .8f ? FTCStock::Make(0, 0, R.RandRange(20, 60), 0, R.RandRange(10, 40)) : FTCStock::Make(0, 0, 0, R.RandRange(8, 30));
		L->OnRep_Look();
	}
	for (int32 i = 0; i < 5 + GS->Day() / 2; ++i)
	{
		const FVector P = O->ToWorld(FVector(R.FRandRange(-3000, 3000), R.FRandRange(1900, 3400) * (R.FRand() < .5f ? 1 : -1), 0));
		GS->Trolls->Spawn(T->Ground(P.X, P.Y), R.FRand() < .55f ? ETCPhase::Hostile : ETCPhase::Docile);
	}
}

// ------------------------------------------------------------------ radio
bool UTCCommand::CanRadio(FString& Why) const
{
	const ATCGameState* GS = GetWorld()->GetGameState<ATCGameState>();
	const ATCOffice* HQ = GS ? GS->HQ() : nullptr;
	if (!HQ) return false;
	if (HQ->Stats.PowerRatio < .2f) { Why = TEXT("No power for the radio."); return false; }
	if (HQ->ObjectSum(uint8(ETCFunc::RadioTower)) <= 0.f && !GS->Rules.bCreative) { Why = TEXT("Build a Radio Tower on the roof to reach other offices."); return false; }
	return true;
}

float UTCCommand::Price(ETCRes R, bool bBuy, const ATCOffice* From)
{
	static const float P[] = {1.f, 1.6f, 1.2f, 7.f, 2.4f, .7f, 1.f, 120.f};
	const float Rel = From ? From->Relation / 100.f : .5f;
	const ATCGameState* G = From ? ATCGameState::Get(From) : nullptr;
	const float Nice = G ? .14f * G->Today.Haggle : 0.f;                   // goodwill from the radio shift
	return P[int32(R)] * (bBuy ? FMath::Lerp(1.7f, 1.05f, Rel) * (1.f - Nice) : FMath::Lerp(.45f, .85f, Rel) * (1.f + Nice));
}

FString UTCCommand::Radio(int32 OfficeId, ETCRadio What, ETCRes Res, float Amount, ATCCharacter* Who)
{
	ATCGameState* GS = GetWorld()->GetGameState<ATCGameState>();
	FString Why;
	const bool bThere = Who && GS->Offices.IsValidIndex(OfficeId) && GS->Offices[OfficeId] && GS->Offices[OfficeId]->Owns(Who->GetActorLocation());
	if (!bThere && !CanRadio(Why)) return Why;
	if (!GS->Offices.IsValidIndex(OfficeId) || OfficeId == 0) return TEXT("...static...");
	ATCOffice* O = GS->Offices[OfficeId];
	ATCOffice* HQ = GS->HQ();
	if (!O->bKnown) O->bKnown = true;
	if (O->Stats.Pop <= 0) return FString::Printf(TEXT("%s does not answer. Only static, and something that might be breathing."), *O->OfficeName);
	const FString N = O->OfficeName;
	Amount = FMath::Clamp(Amount, 0.f, 5000.f);
	const FString RN = FString(TC::ResName(Res)).ToLower();
	UTCConvoys* Road = UTCConvoys::Get(this);
	FTCStock S;
	S[Res] = 1.f;
	const float Size = FMath::Max(.001f, S.Bulk());                       // room one of these takes on a vehicle
	// what our stores can still take, counting what is on the way already
	float Space = 1e9f;
	if (Res != ETCRes::Money && Res != ETCRes::Samples)
	{
		Space = FMath::Max(HQ->Stats.Cap, 200.f) * (Res == ETCRes::Ammo ? 3.f : 1.f) - HQ->Stock[Res];
		for (const FTCHaul& H : GS->Hauls) if (H.Step != ETCHaulStep::Done && H.Receiver() == 0) Space -= H.Load[Res];
	}
	// a Director who came with a vehicle takes the goods along at once
	ATCVehicle* Mine = nullptr;
	if (bThere) for (TActorIterator<ATCVehicle> It(GetWorld()); It; ++It) if (It->Base == 0 && !It->Haul && It->Hp > 0.f && O->Owns(It->GetActorLocation()) && (!Mine || It->Hold() - It->Cargo.Bulk() > Mine->Hold() - Mine->Cargo.Bulk())) Mine = *It;
	auto Take = [&](float N) -> FString
	{
		if (!Mine || Mine->Hold() - Mine->Cargo.Bulk() < N * Size - .5f) return FString();
		FTCStock C = Mine->Cargo;
		C[Res] += N;
		Mine->SetCargo(C);
		O->Stock[Res] -= N;
		return FString::Printf(TEXT("It is on your %s. Drive it home, the stores will take it."), Mine->Def->Name);
	};
	FString How;
	switch (What)
	{
	case ETCRadio::Status:
		return FString::Printf(TEXT("%s here. %d souls, food for %d days. %s"), *N, O->Stats.Pop, int32(O->Stock[ETCRes::Food] / FMath::Max(1.f, O->Stats.Pop * 2.9f)),
			O->bAlarm ? TEXT("We are under attack, make it quick!") : O->Relation > 70 ? TEXT("Good to hear a friendly voice, Director.") : O->Relation < 30 ? TEXT("What do you want this time?") : TEXT("Nothing on fire today."));
	case ETCRadio::AskAid:
	{
		if (O->Relation < 45) return FString::Printf(TEXT("%s: We barely know you. Help us first, then ask."), *N);
		const float Can = O->Stock[Res] * FMath::GetMappedRangeValueClamped(FVector2f(45, 100), FVector2f(.05f, .4f), O->Relation);
		float Give = FMath::FloorToFloat(FMath::Min3(Amount, Can, Space));
		if (Space < 1.f) return FString::Printf(TEXT("Our stores are full. There is no room for more %s."), *RN);
		if (Give < 1.f) return FString::Printf(TEXT("%s: We have no %s to spare. Sorry."), *N, *RN);
		// nobody gives away more than fits on the vehicles
		const float Fit = FMath::FloorToFloat((UTCConvoys::Room(this, OfficeId) + UTCConvoys::Room(this, 0)) / Size);
		if (Fit >= 1.f && !(Mine && Mine->Hold() - Mine->Cargo.Bulk() >= Give * Size - .5f)) Give = FMath::Min(Give, Fit);
		const float Left = O->Stock[Res] - Give;
		How = Take(Give);
		S[Res] = Give;
		if (How.IsEmpty() && !Road->Order(OfficeId, 0, S, 0.f, ETCDeal::Aid, true, How)) return FString::Printf(TEXT("%s would help, but: %s"), *N, *How);
		O->Relation = FMath::Max(0.f, O->Relation - 6.f - Give / FMath::Max(30.f, Left + 1.f) * 5.f);
		return FString::Printf(TEXT("%s: We can send %s %s. Don't make it a habit. %s"), *N, *TC::Num(Give), *RN, *How);
	}
	case ETCRadio::Gift:
	{
		S[Res] = Amount;
		if (Amount < 1.f || (!HQ->Stock.Covers(S) && !GS->Rules.bCreative)) return TEXT("We don't have that much ourselves.");
		if (!Road->Order(0, OfficeId, S, 0.f, ETCDeal::Gift, true, How)) return How;
		return FString::Printf(TEXT("%s: %s %s? You have no idea what this means to us. We'll keep the gate open. %s"), *N, *TC::Num(Amount), *RN, *How);
	}
	case ETCRadio::Buy:
	{
		const float Have = FMath::FloorToFloat(FMath::Min(Amount, O->Stock[Res] * .7f));
		const float Cost = Have * Price(Res, true, O);
		if (Res == ETCRes::Money) return FString::Printf(TEXT("%s: You want to buy money? Let us know how that works out."), *N);
		if (Have < 1.f) return FString::Printf(TEXT("%s: We are out of %s."), *N, *RN);
		if (Have > Space) return FString::Printf(TEXT("Our stores can only take %s more %s. Order less, or build storage rooms."), *TC::Num(FMath::Max(0.f, FMath::FloorToFloat(Space))), *RN);
		if (HQ->Stock[ETCRes::Money] < Cost && !GS->Rules.bCreative) return FString::Printf(TEXT("%s: That would be %s money. You don't have it."), *N, *TC::Num(Cost));
		How = Take(Have);
		if (!How.IsEmpty())
		{
			HQ->Spend(FTCStock::Make(Cost), ETCMoney::Buying);
			O->Stock[ETCRes::Money] += Cost;
			O->Relation = FMath::Min(100.f, O->Relation + 1.f);
			return FString::Printf(TEXT("%s: Deal. %s %s for %s. %s"), *N, *TC::Num(Have), *RN, *TC::Num(Cost), *How);
		}
		S[Res] = Have;
		if (!Road->Order(OfficeId, 0, S, Cost, ETCDeal::Trade, true, How)) return How;
		return FString::Printf(TEXT("%s: Deal. %s %s for %s, you pay when it arrives. %s"), *N, *TC::Num(Have), *RN, *TC::Num(Cost), *How);
	}
	case ETCRadio::Sell:
	{
		const float Pay = Amount * Price(Res, false, O);
		S[Res] = Amount;
		if (Res == ETCRes::Money) return FString::Printf(TEXT("%s: Selling money? Send it as a gift if you have too much of it."), *N);
		if (O->Stock[ETCRes::Money] < Pay) return FString::Printf(TEXT("%s: We can't afford that. %s money is all we have."), *N, *TC::Num(O->Stock[ETCRes::Money]));
		if (Amount < 1.f || (!HQ->Stock.Covers(S) && !GS->Rules.bCreative)) return TEXT("We don't have that much to sell.");
		if (!Road->Order(0, OfficeId, S, Pay, ETCDeal::Trade, true, How)) return How;
		return FString::Printf(TEXT("%s: Sold. You get %s when it is here. %s"), *N, *TC::Num(Pay), *How);
	}
	case ETCRadio::Reinforce:
	{
		if (O->Relation < 68) return FString::Printf(TEXT("%s: Our people stay behind our walls. Earn it."), *N);
		if (O->Stats.Pop < 24) return FString::Printf(TEXT("%s: We can't spare a single rifle."), *N);
		const int32 K = O->Type == ETCOfficeType::Military ? 6 : 3;
		O->Stats.Pop -= K;
		O->Relation -= 16;
		const FVector D = (O->GetActorLocation() - HQ->GetActorLocation()).GetSafeNormal2D();
		for (int32 i = 0; i < K; ++i)
		{
			const FVector At = UTCTerrain::Get(this)->Ground(D.X * 9000 + TC::Rnd(-300, 300), D.Y * 9000 + TC::Rnd(-300, 300));
			HQ->AddPerson(ETCRole::Soldier, true, &At);
		}
		return FString::Printf(TEXT("%s: %d soldiers are on their way. Bring them back in one piece."), *N, K);
	}
	case ETCRadio::Invite:
	{
		if (O->Type != ETCOfficeType::Struggling) return FString::Printf(TEXT("%s: Move in with you? We like our own coffee machine."), *N);
		const int32 K = FMath::Min(O->Stats.Pop, FMath::Max(0, HQ->Stats.Beds - HQ->People.Num()));
		if (K <= 0) return TEXT("There are no free beds at home. Build dormitories first.");
		O->Stats.Pop -= K;
		for (int32 i = 0; i < K; ++i)
		{
			const FVector At = UTCTerrain::Get(this)->Ground(TC::Rnd(-500, 500), 9000 + TC::Rnd(-500, 500));
			HQ->AddPerson(i % 6 == 0 ? ETCRole::Farmer : ETCRole::Civilian, true, &At);
		}
		return FString::Printf(TEXT("%s: %d of us are packing. Please keep the lights on."), *N, K);
	}
	case ETCRadio::JointAttack:
	{
		if (O->Relation < 60) return FString::Printf(TEXT("%s: Not with you. Not yet."), *N);
		int32 K = 0;
		const float Fire = O->Stats.Pop * (O->Type == ETCOfficeType::Military ? .5f : .18f);
		for (int32 i = 0; i < Fire; ++i)
		{
			const int32 I = GS->Trolls->Nearest(O->GetActorLocation(), 90000.f, true);
			if (I == INDEX_NONE) break;
			GS->Trolls->Damage(I, 400.f, O->GetActorLocation(), nullptr, 0);
			++K;
		}
		O->Stats.Pop = FMath::Max(4, O->Stats.Pop - FMath::RandRange(0, 3));
		O->Relation -= 8;
		return K ? FString::Printf(TEXT("%s: Our teams swept the hills. %d Trollge down."), *N, K) : FString::Printf(TEXT("%s: We looked everywhere. Nothing hostile near us."), *N);
	}
	default: return TEXT("...");
	}
}

// ------------------------------------------------------------------ superweapons
bool UTCCommand::HasSuper(int32 Kind) const
{
	const ATCGameState* GS = GetWorld()->GetGameState<ATCGameState>();
	if (!GS || !GS->HQ()) return false;
	for (const TWeakObjectPtr<ATCBuildable>& B : GS->HQ()->Objects)
	{
		if (B.IsValid() && B->Def && B->Def->Func == ETCFunc::Superweapon && int32(B->Def->Param) == Kind && B->Works()) return true;
	}
	return false;
}

FString UTCCommand::FireSuper(int32 Kind, const FVector& At, float Yaw, AActor* By)
{
	ATCGameState* GS = GetWorld()->GetGameState<ATCGameState>();
	static const TCHAR* Names[] = {TEXT(""), TEXT("Artillery"), TEXT("Orbital lance"), TEXT("Tactical missile"), TEXT("Singularity")};
	if (Kind < 1 || Kind > 4) return TEXT("");
	if (!HasSuper(Kind)) return FString::Printf(TEXT("%s: nothing on the roof can do that. Build and power it first."), Names[Kind]);
	if (GS->SuperCooldown[Kind] > 0.f && !GS->Rules.bCreative) return FString::Printf(TEXT("%s ready in %.1f hours."), Names[Kind], GS->SuperCooldown[Kind]);
	if (Kind == 1 && FVector::Dist2D(At, GS->HQ()->GetActorLocation()) > 400000.f) return TEXT("Out of artillery range.");
	if (Kind == 3 && FVector::Dist2D(At, GS->HQ()->GetActorLocation()) < 20000.f) return TEXT("Launch refused: the office is inside the blast radius.");
	static const float Hours[] = {0, 1.f, 4.f, 10.f, 15.f};
	GS->SuperCooldown[Kind] = Hours[Kind] * (GS->HQ()->HasRoom(ETCRoom::SuperweaponLab) ? .5f : 1.f);
	FStrike S;
	S.Kind = Kind;
	S.P = At;
	S.Dir = FRotator(0, Yaw, 0).Vector();
	S.Next = Kind == 1 ? 3.f : Kind == 2 ? 2.5f : Kind == 3 ? 7.f : 3.f;
	S.By = By;
	Strikes.Add(S);
	GS->Alert(ETCAlert::Danger, Kind == 1 ? TEXT("Artillery: shells in the air. Clear the area!") : Kind == 2 ? TEXT("Orbital lance aligning. Do not look up.") : Kind == 3 ? TEXT("Tactical missile launched. Seven seconds to impact.") : TEXT("Singularity opening. Anything that is ink will follow it."), At);
	return TEXT("");
}

void UTCCommand::HurtPeople(const FVector& At, float Radius, float Damage, AActor* By)
{
	ATCGameState* GS = GetWorld()->GetGameState<ATCGameState>();
	TArray<TWeakObjectPtr<AActor>> L = GS->TargetActors;
	for (const TWeakObjectPtr<AActor>& W : L)
	{
		AActor* A = W.Get();
		ITCTarget* T = Cast<ITCTarget>(A);
		if (!T || !T->TCIsAlive()) continue;
		const float D = FVector::Dist(A->GetActorLocation(), At) - T->TCRadius();
		if (D > Radius) continue;
		FTCHit H;
		H.Damage = Damage * FMath::Lerp(1.f, .2f, FMath::Clamp(D / Radius, 0.f, 1.f));
		H.Location = At;
		H.Direction = (A->GetActorLocation() - At).GetSafeNormal();
		H.Instigator = By;
		H.bExplosive = true;
		T->TCDamage(H);
	}
}

void UTCCommand::TickStrikes(float Dt)
{
	ATCGameState* GS = GetWorld()->GetGameState<ATCGameState>();
	const UTCTerrain* Ter = UTCTerrain::Get(this);
	for (int32 i = Strikes.Num() - 1; i >= 0; --i)
	{
		FStrike& S = Strikes[i];
		S.T += Dt;
		if (S.T < S.Next) continue;
		bool bDone = false;
		if (S.Kind == 1)
		{
			const FVector2D O = FVector2D(FMath::VRand()) * 1500.0;
			const FVector P = Ter->Ground(S.P.X + O.X, S.P.Y + O.Y, 40);
			GS->Trolls->Explode(P, 1250.f, 620.f, S.By.Get(), TCDmg_Blast | TCDmg_Full);
			HurtPeople(P, 800.f, 110.f, S.By.Get());
			GS->MulticastSuper(1, P);
			S.Next = S.T + TC::Rnd(.45f, .9f);
			bDone = ++S.Shots >= 6;
		}
		else if (S.Kind == 2)
		{
			const FVector C = S.P + S.Dir * (S.Shots - 9) * 420.0;
			const FVector P = Ter->Ground(C.X, C.Y, 40);
			GS->Trolls->Explode(P, 1150.f, 1500.f, S.By.Get(), TCDmg_Fire | TCDmg_Full);
			HurtPeople(P, 600.f, 160.f, S.By.Get());
			GS->MulticastSuper(2, P);
			S.Next = S.T + .28f;
			bDone = ++S.Shots >= 19;
		}
		else if (S.Kind == 3)
		{
			GS->Trolls->Explode(S.P, 14000.f, 9000.f, S.By.Get(), TCDmg_Blast | TCDmg_Fire | TCDmg_Full);
			HurtPeople(S.P, 9000.f, 700.f, S.By.Get());
			GS->MulticastSuper(3, S.P);
			bDone = true;
		}
		else
		{
			// drag everything inwards, then erase what arrives
			TArray<int32> L;
			GS->Trolls->InRadius(S.P, 9000.f, L);
			TArray<uint32> Gone;
			for (int32 I : L)
			{
				FTCTroll& T = GS->Trolls->Trolls[I];
				const FVector D = S.P - FVector(T.P);
				const float R = D.Size2D();
				if (R < 330.f) Gone.Add(T.Id);
				else
				{
					const FVector N = FVector(T.P) + D.GetSafeNormal2D() * FMath::Min(R, FMath::Lerp(620.f, 210.f, R / 9000.f));
					T.P = FVector3f(N.X, N.Y, Ter->Height(N.X, N.Y));
					T.Slow = .9f;
				}
			}
			for (uint32 Id : Gone)
			{
				const int32 I = GS->Trolls->IndexOf(Id);
				if (I != INDEX_NONE) GS->Trolls->Damage(I, 99999.f, S.P, S.By.Get(), TCDmg_Erase);
			}
			if (S.Shots % 4 == 0) GS->MulticastSuper(4, S.P);
			S.Next = S.T + .15f;
			bDone = ++S.Shots >= 70;
		}
		if (bDone) Strikes.RemoveAt(i);
	}
}
