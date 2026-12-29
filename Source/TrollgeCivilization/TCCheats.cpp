#include "TrollgeCivilization.h"
#include "TCGameState.h"
#include "TCTerrain.h"
#include "TCTrollge.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"

/** Developer console commands, also used by the scripted tests. */
static ATCGameState* GSOf(UWorld* W) { return W ? W->GetGameState<ATCGameState>() : nullptr; }
static float Arg(const TArray<FString>& A, int32 I, float D) { return A.IsValidIndex(I) ? FCString::Atof(*A[I]) : D; }

static FAutoConsoleCommandWithWorldAndArgs CTime(TEXT("tc.time"), TEXT("tc.time <hour 0-24>"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	if (ATCGameState* G = GSOf(W)) G->SetHour(Arg(A, 0, 12));
}));
static FAutoConsoleCommandWithWorldAndArgs CScale(TEXT("tc.timescale"), TEXT("clock speed"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	if (ATCGameState* G = GSOf(W)) G->TimeScale = Arg(A, 0, 1);
}));
static FAutoConsoleCommandWithWorldAndArgs CWeather(TEXT("tc.weather"), TEXT("0 clear 1 cloudy 2 fog 3 rain 4 storm 5 ink"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	if (ATCGameState* G = GSOf(W)) G->Weather = ETCWeather(FMath::Clamp(int32(Arg(A, 0, 0)), 0, 5));
}));
static FAutoConsoleCommandWithWorldAndArgs CTroll(TEXT("tc.troll"), TEXT("tc.troll <phase 0-3> <x> <y> [count] [spread]"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCGameState* G = GSOf(W);
	const UTCTerrain* T = UTCTerrain::Get(W);
	if (G && G->Trolls && T)
	{
		const int32 N = FMath::Max(1, int32(Arg(A, 3, 1)));
		for (int32 i = 0; i < N; ++i)
		{
			const FVector2D O = N > 1 ? FVector2D(FMath::VRand()) * Arg(A, 4, 600) : FVector2D::ZeroVector;
			const int32 I = G->Trolls->Spawn(T->Ground(Arg(A, 1, 0) + O.X, Arg(A, 2, 0) + O.Y), ETCPhase(FMath::Clamp(int32(Arg(A, 0, 0)), 0, 3)));
			if (A.IsValidIndex(5)) { G->Trolls->Trolls[I].Yaw = Arg(A, 5, 0); }
		}
	}
}));
static FAutoConsoleCommandWithWorldAndArgs CRaid(TEXT("tc.raid"), TEXT("tc.raid <size> [office] [bearing]"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCGameState* G = GSOf(W);
	if (G && G->Trolls) G->Trolls->StartRaid(int32(Arg(A, 1, 0)), int32(Arg(A, 0, 20)), Arg(A, 2, -1));
}));
static FAutoConsoleCommandWithWorldAndArgs CBoom(TEXT("tc.boom"), TEXT("tc.boom <x> <y> <radius m> <damage>"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCGameState* G = GSOf(W);
	const UTCTerrain* T = UTCTerrain::Get(W);
	if (G && G->Trolls && T)
	{
		const FVector P = T->Ground(Arg(A, 0, 0), Arg(A, 1, 0), 50);
		G->Trolls->Explode(P, Arg(A, 2, 8) * 100, Arg(A, 3, 500), nullptr);
		G->MulticastSuper(1, P);
	}
}));
static FAutoConsoleCommandWithWorldAndArgs CCensus(TEXT("tc.census"), TEXT("log the Trollge census"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	if (ATCGameState* G = GSOf(W))
	{
		UE_LOG(LogTC, Display, TEXT("TCTEST census docile %d hostile %d reformed %d tangled %d | groups %d kills %d | day %d %.1fh | sim %.2f ms"), G->Census[0], G->Census[1], G->Census[2], G->Census[3], G->Trolls ? G->Trolls->Groups.Num() : 0, G->Kills, G->Day(), G->HourOfDay(), G->Trolls ? G->Trolls->LastMs : 0.f);
	}
}));
static FAutoConsoleCommandWithWorldAndArgs CGround(TEXT("tc.ground"), TEXT("log ground height"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	if (const UTCTerrain* T = UTCTerrain::Get(W))
	{
		FHitResult H;
		const FVector P = T->Ground(Arg(A, 0, 0), Arg(A, 1, 0));
		const bool b = W->LineTraceSingleByChannel(H, P + FVector(0, 0, 3000), P - FVector(0, 0, 3000), ECC_WorldStatic);
		UE_LOG(LogTC, Display, TEXT("TCTEST ground data %.1f physics %.1f (%s)"), P.Z, b ? H.ImpactPoint.Z : -99999.0, b && H.GetActor() ? *H.GetActor()->GetName() : TEXT("none"));
	}
}));

#include "TCAnim.h"
#include "TCBuildable.h"
#include "TCCharacter.h"
#include "TCCatalog.h"
#include "TCCommand.h"
#include "TCDialogue.h"
#include "TCGameInstance.h"
#include "TCMenu.h"
#include "TCNpc.h"
#include "TCOffice.h"
#include "TCPlayerController.h"
#include "TCSave.h"
#include "TCVehicle.h"
#include "Components/StaticMeshComponent.h"
#include "Containers/Ticker.h"
#include "Camera/CameraComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "AI/Navigation/NavigationElement.h"
#include "NavigationOctree.h"
#include "NavMesh/RecastHelpers.h"
#include "NavMesh/RecastNavMeshGenerator.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerState.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"
#include "DynamicRHI.h"
#include "RHI.h"
#include "RenderTimer.h"

/** Every own animation side by side. */
static FAutoConsoleCommandWithWorldAndArgs CPoses(TEXT("tc.poses"), TEXT("tc.poses <x> <y> [z]"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	static const TCHAR* C[] = {TEXT("SitIdle"), TEXT("SitType"), TEXT("SitTalk"), TEXT("SitEat"), TEXT("Sleep"), TEXT("Wounded"), TEXT("Talk"), TEXT("TalkCalm"), TEXT("Work"), TEXT("Console"), TEXT("Clipboard"), TEXT("Farm"), TEXT("Repair"), TEXT("Treat"), TEXT("Salute"), TEXT("Cower"), TEXT("Panic"), TEXT("Drive"), TEXT("Gunner"), TEXT("Cheer"), TEXT("Think"), TEXT("CrossArms"), TEXT("Lean"), TEXT("Pushups"), TEXT("Wave"), TEXT("Point"), TEXT("Pray"), TEXT("Cook"), TEXT("Radio"), TEXT("AtEase"), TEXT("Dance"), TEXT("")};
	const UTCTerrain* T = UTCTerrain::Get(W);
	for (int32 i = 0; i < 32; ++i)
	{
		FVector P(Arg(A, 0, 0) + (i % 8) * 190.f, Arg(A, 1, 0) + (i / 8) * 260.f, 0);
		P.Z = A.IsValidIndex(2) ? Arg(A, 2, 0) : T->Height(P.X, P.Y);
		ATCNpc* N = W->SpawnActor<ATCNpc>(P, FRotator(0, 90, 0));
		N->PersonName = C[i];
		N->Look.Role = i == 29 ? ETCRole::Soldier : ETCRole(i % 13 == 7 ? 0 : i % 13);
		N->Look.bFemale = i % 2 == 1;
		N->Look.Seed = uint8(i * 37);
		if (i == 29) N->Look.Weapon = TEXT("Rifle");
		N->Activity = C[i];
		N->ApplyLook();
	}
}));

static FAutoConsoleCommandWithWorldAndArgs CPerf(TEXT("tc.perf"), TEXT("log frame times"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	extern ENGINE_API float GAverageFPS;
	extern ENGINE_API float GAverageMS;
	UE_LOG(LogTC, Display, TEXT("TCTEST perf %s: %.1f fps (%.1f ms) game %.1f render %.1f gpu %.1f ms"), A.Num() ? *A[0] : TEXT(""), GAverageFPS, GAverageMS, FPlatformTime::ToMilliseconds(GGameThreadTime), FPlatformTime::ToMilliseconds(GRenderThreadTime), FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()));
}));

static ATCCharacter* MeOf(UWorld* W) { APlayerController* PC = W ? W->GetFirstPlayerController() : nullptr; return PC ? Cast<ATCCharacter>(PC->GetPawn()) : nullptr; }

static FAutoConsoleCommandWithWorldAndArgs CTp(TEXT("tc.tp"), TEXT("tc.tp <x> <y> <z|-1 ground> [yaw] [pitch]"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	if (ATCCharacter* C = MeOf(W))
	{
		FVector P(Arg(A, 0, 0), Arg(A, 1, 0), Arg(A, 2, -1));
		if (P.Z == -1) P.Z = UTCTerrain::Get(W)->Height(P.X, P.Y) + 95;
		C->TeleportTo(P, FRotator(0, Arg(A, 3, 0), 0), false, true);
		C->GetController()->SetControlRotation(FRotator(Arg(A, 4, 0), Arg(A, 3, 0), 0));
	}
}));
static FAutoConsoleCommandWithWorldAndArgs CHold(TEXT("tc.hold"), TEXT("tc.hold <weapon id>"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCCharacter* C = MeOf(W);
	if (!C || !A.Num()) return;
	const FName Id(*A[0]);
	int32 I = C->Bag.IndexOfByPredicate([Id](const FTCSlot& S) { return S.Id == Id; });
	if (I == INDEX_NONE) { FTCSlot S; S.Id = Id; S.Mag = 100; S.Spare = 500; I = C->Bag.Add(S); }
	C->Select(I);
}));
static FAutoConsoleCommandWithWorldAndArgs CAim(TEXT("tc.aim"), TEXT("tc.aim <0|1>"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W) { if (ATCCharacter* C = MeOf(W)) { C->bForceAim = Arg(A, 0, 0) > 0; } }));
static FAutoConsoleCommandWithWorldAndArgs CFire(TEXT("tc.fire"), TEXT("tc.fire <0|1>"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W) { if (ATCCharacter* C = MeOf(W)) { C->bForceFire = Arg(A, 0, 0) > 0; } }));
static FAutoConsoleCommandWithWorldAndArgs CReload(TEXT("tc.reload"), TEXT("reload"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W) { if (ATCCharacter* C = MeOf(W)) C->Reload(); }));
static FAutoConsoleCommandWithWorldAndArgs CGrant(TEXT("tc.grant"), TEXT("tc.grant <tech|all>"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCGameState* G = GSOf(W);
	if (!G || !A.Num()) return;
	if (A[0] == TEXT("all")) { for (const FTCTechDef& D : TCCat::Techs()) G->GrantTech(D.Id, true); }
	else G->GrantTech(*A[0]);
}));
static FAutoConsoleCommandWithWorldAndArgs CGive(TEXT("tc.give"), TEXT("tc.give <amount of everything>"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W) { ATCGameState* G = GSOf(W); if (G && G->HQ()) for (int32 i = 0; i < 8; ++i) G->HQ()->Stock.V[i] += Arg(A, 0, 1000); }));
static FAutoConsoleCommandWithWorldAndArgs CVeh(TEXT("tc.vehicle"), TEXT("tc.vehicle <id> <x> <y> [yaw] [enter]"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	if (!A.Num()) return;
	const FVector P = UTCTerrain::Get(W)->Ground(Arg(A, 1, 0), Arg(A, 2, 5000), 10);
	ATCVehicle* V = ATCVehicle::Spawn(W, *A[0], P, Arg(A, 3, 0));
	if (V && Arg(A, 4, 0) > 0) if (ATCCharacter* C = MeOf(W)) { if (C->Vehicle) C->Vehicle->Leave(C); V->Enter(C, 0); }
}));
static FAutoConsoleCommandWithWorldAndArgs CDrive(TEXT("tc.drive"), TEXT("tc.drive <throttle> <steer> <lift> [yaw]"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	if (ATCCharacter* C = MeOf(W)) { C->bForceDrive = true; C->WantDrive.Throttle = Arg(A, 0, 0); C->WantDrive.Steer = Arg(A, 1, 0); C->WantDrive.Lift = Arg(A, 2, 0); if (A.IsValidIndex(3) && C->GetController()) C->GetController()->SetControlRotation(FRotator(-6, Arg(A, 3, 0), 0)); }
}));
static FAutoConsoleCommandWithWorldAndArgs CObj(TEXT("tc.place"), TEXT("tc.place <id> <x> <y> [z above HQ base] [yaw]"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCGameState* G = GSOf(W);
	if (G && G->HQ() && A.Num()) ATCBuildable::Place(W, *A[0], FTransform(FRotator(0, Arg(A, 4, 0), 0), G->HQ()->ToWorld(FVector(Arg(A, 1, 0), Arg(A, 2, 0), Arg(A, 3, 880)))), 0, G->HQ());
}));
static FAutoConsoleCommandWithWorldAndArgs CPeople(TEXT("tc.people"), TEXT("log what the inhabitants are doing"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCGameState* G = GSOf(W);
	if (!G || !G->HQ()) return;
	TMap<FString, int32> T;
	int32 Far = 0;
	for (const auto& N : G->Npcs) if (N.IsValid() && N->Home == G->HQ()) { T.FindOrAdd(FString::Printf(TEXT("%s/%s"), TC::TaskName(N->Task), *N->Activity.ToString()))++; if (!G->HQ()->Owns(N->GetActorLocation())) ++Far; }
	FString S;
	T.ValueSort([](int32 X, int32 Y) { return X > Y; });
	for (const auto& X : T) S += FString::Printf(TEXT("%s x%d, "), *X.Key, X.Value);
	const FTCOfficeStats& St = G->HQ()->Stats;
	UE_LOG(LogTC, Display, TEXT("TCTEST people %d (away %d): %s"), G->HQ()->People.Num(), Far, *S);
	UE_LOG(LogTC, Display, TEXT("TCTEST office money %.0f food %.0f(%+.1f) water %.0f(%+.1f) med %.0f mat %.0f(%+.1f) ammo %.0f(%+.1f) power %.0f/%.0f kW stored %.0f | research %.1f/h %s %.0f | sanity %.0f hunger %.0f beds %d condition %.0f"), G->HQ()->Stock.V[0], G->HQ()->Stock.V[1], St.Rate.V[1], G->HQ()->Stock.V[2], St.Rate.V[2], G->HQ()->Stock.V[3], G->HQ()->Stock.V[4], St.Rate.V[4], G->HQ()->Stock.V[5], St.Rate.V[5], St.PowerMake, St.PowerUse, G->HQ()->Stock.V[6], St.ResearchRate, *G->CurrentTech.ToString(), G->TechProgress, St.Sanity, St.Hunger, St.Beds, St.Condition);
}));
static FAutoConsoleCommandWithWorldAndArgs CSquad(TEXT("tc.squad"), TEXT("tc.squad <count> <order> <x> <y> [formation] [yaw]"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCGameState* G = GSOf(W);
	UTCCommand* C = UTCCommand::Get(W);
	const int32 Id = Arg(A, 0, 0) > 0 ? C->Muster(MeOf(W), int32(Arg(A, 0, 6))) : G->Squads.Num() ? G->Squads[0].Id : 0;
	if (A.IsValidIndex(4)) C->SetFormation(Id, ETCFormation(int32(Arg(A, 4, 0))));
	C->Order(Id, ETCSquadOrder(int32(Arg(A, 1, 0))), UTCTerrain::Get(W)->Ground(Arg(A, 2, 0), Arg(A, 3, 0)), Arg(A, 5, 90), MeOf(W));
	UE_LOG(LogTC, Display, TEXT("TCTEST squad %d"), Id);
}));
static FAutoConsoleCommandWithWorldAndArgs CSay(TEXT("tc.talk"), TEXT("tc.talk <role> <text...>"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCGameState* G = GSOf(W);
	ATCCharacter* Me = MeOf(W);
	if (!G || !Me || !A.Num()) return;
	FString T;
	for (int32 i = 1; i < A.Num(); ++i) T += A[i] + TEXT(" ");
	for (const auto& N : G->Npcs)
	{
		if (!N.IsValid() || N->bDead || N->Home != G->HQ() || int32(N->Look.Role) != int32(Arg(A, 0, 0))) continue;
		TArray<FString> O;
		const FString R = TCDialogue::Reply(N.Get(), Me, T, O);
		UE_LOG(LogTC, Display, TEXT("TCTEST talk [%s] \"%s\" -> %s"), TC::RoleName(N->Look.Role), *T, *R);
		return;
	}
}));
static FAutoConsoleCommandWithWorldAndArgs CUi(TEXT("tc.ui"), TEXT("tc.ui <panel> [tab]"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	if (ATCPlayerController* PC = Cast<ATCPlayerController>(W->GetFirstPlayerController()))
	{
		if (Arg(A, 0, 0) <= 0) PC->Close();
		else if (A.IsValidIndex(1)) { PC->Panel = ETCPanel::None; PC->OpenTab(ETCTab(int32(Arg(A, 1, 0)))); }
		else { PC->Panel = ETCPanel::None; PC->Open(ETCPanel(int32(Arg(A, 0, 1)))); }
	}
}));
static FAutoConsoleCommandWithWorldAndArgs CSave(TEXT("tc.save"), TEXT("tc.save <slot>"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W) { const bool b = UTCSaveGame::Store(W, A.Num() ? A[0] : TEXT("Test")); UE_LOG(LogTC, Display, TEXT("TCTEST save %d"), b); }));
static FAutoConsoleCommandWithWorldAndArgs CSuper(TEXT("tc.super"), TEXT("tc.super <1-4> <x> <y>"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W) { const FString R = UTCCommand::Get(W)->FireSuper(int32(Arg(A, 0, 1)), UTCTerrain::Get(W)->Ground(Arg(A, 1, 0), Arg(A, 2, 0)), 0, nullptr); UE_LOG(LogTC, Display, TEXT("TCTEST super: %s"), *R); }));
static FAutoConsoleCommandWithWorldAndArgs CBuild(TEXT("tc.build"), TEXT("tc.build <object id>"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W) { if (ATCCharacter* C = MeOf(W)) C->BuildSelect(A.Num() ? FName(*A[0]) : NAME_None); }));
static FAutoConsoleCommandWithWorldAndArgs CRoom(TEXT("tc.room"), TEXT("tc.room <type> <floor> <x> <y> <w> <h>"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCGameState* G = GSOf(W);
	FTCRoom R;
	R.Type = ETCRoom(int32(Arg(A, 0, 7))); R.Floor = int8(Arg(A, 1, -1)); R.X = int16(Arg(A, 2, 0)); R.Y = int16(Arg(A, 3, 0)); R.W = uint8(Arg(A, 4, 2)); R.H = uint8(Arg(A, 5, 2));
	FString Why;
	const bool b = G->HQ()->AddRoom(R, true, Why);
	UE_LOG(LogTC, Display, TEXT("TCTEST room %s: %d %s"), TC::RoomName(R.Type), b, *Why);
}));
static FAutoConsoleCommandWithWorldAndArgs CState(TEXT("tc.state"), TEXT("log the player, the vehicle and the objects placed"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCCharacter* C = MeOf(W);
	const UTCTerrain* T = UTCTerrain::Get(W);
	if (!C || !T) return;
	const FVector P = C->Vehicle ? C->Vehicle->GetActorLocation() : C->GetActorLocation();
	int32 Obj = 0;
	for (TActorIterator<ATCBuildable> It(W); It; ++It) ++Obj;
	UE_LOG(LogTC, Display, TEXT("TCTEST state %s at %.0f %.0f, %.1f m above ground, health %.0f, %s%s, up %.2f, objects %d"), A.Num() ? *A[0] : TEXT(""), P.X, P.Y, (P.Z - T->Height(P.X, P.Y)) / 100, C->Health,
		C->Vehicle ? *C->Vehicle->Id.ToString() : TEXT("on foot"), C->Vehicle ? *FString::Printf(TEXT(" %.0f km/h hp %.0f riders %d"), C->Vehicle->Speed() * .036f, C->Vehicle->Hp, C->Vehicle->NumRiders()) : TEXT(""),
		C->Vehicle ? C->Vehicle->GetActorUpVector().Z : C->GetActorUpVector().Z, Obj);
}));
static FAutoConsoleCommandWithWorldAndArgs CStuck(TEXT("tc.stuck"), TEXT("tc.stuck <seconds>: log people who are on the way for longer"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCGameState* G = GSOf(W);
	int32 N = 0;
	if (G) for (const auto& Q : G->Npcs) if (Q.IsValid() && !Q->bDead && Q->TravelTime() > Arg(A, 0, 25)) { ++N; UE_LOG(LogTC, Display, TEXT("TCTEST stuck %s"), *Q->TravelInfo()); }
	UE_LOG(LogTC, Display, TEXT("TCTEST stuck total %d"), N);
}));
static FAutoConsoleCommandWithWorldAndArgs CProbe(TEXT("tc.probe"), TEXT("tc.probe <x> <y> <z> in HQ space: what is below this point, per channel"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCGameState* G = GSOf(W);
	if (!G || !G->HQ()) return;
	const FVector P = G->HQ()->ToWorld(FVector(Arg(A, 0, 0), Arg(A, 1, 0), Arg(A, 2, 100)));
	const TPair<const TCHAR*, ECollisionChannel> Ch[] = {{TEXT("visibility"), ECC_Visibility}, {TEXT("shot"), ECC_GameTraceChannel1}, {TEXT("trollge"), ECC_GameTraceChannel2}, {TEXT("pawn"), ECC_Pawn}};
	for (const auto& C : Ch)
	{
		FHitResult H;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(Probe), false);
		const bool b = W->LineTraceSingleByChannel(H, P, P - FVector(0, 0, 400), C.Value, Q);
		UE_LOG(LogTC, Display, TEXT("TCTEST probe %s: %s"), C.Key, b ? *FString::Printf(TEXT("%s [%s] at z %.1f, normal %.2f"), *GetNameSafe(H.GetComponent()), *GetNameSafe(H.GetComponent() && Cast<UStaticMeshComponent>(H.GetComponent()) ? Cast<UStaticMeshComponent>(H.GetComponent())->GetStaticMesh() : nullptr), H.ImpactPoint.Z - G->HQ()->GetActorLocation().Z, H.ImpactNormal.Z) : TEXT("nothing"));
	}
}));
static FAutoConsoleCommandWithWorldAndArgs CPath(TEXT("tc.path"), TEXT("tc.path <ax ay az bx by bz> in HQ space: print the walking path"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCGameState* G = GSOf(W);
	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(W);
	if (!G || !G->HQ() || !Nav) return;
	const FVector S = G->HQ()->ToWorld(FVector(Arg(A, 0, 0), Arg(A, 1, 0), Arg(A, 2, 0))), E = G->HQ()->ToWorld(FVector(Arg(A, 3, 0), Arg(A, 4, 0), Arg(A, 5, 0)));
	UNavigationPath* P = UNavigationSystemV1::FindPathToLocationSynchronously(W, S, E);
	FString T;
	if (P) for (const FVector& Q : P->PathPoints) { const FVector L = G->HQ()->ToLocal(Q); T += FString::Printf(TEXT("(%.0f %.0f %.0f) "), L.X, L.Y, L.Z); }
	UE_LOG(LogTC, Display, TEXT("TCTEST path valid %d partial %d: %s"), P && P->IsValid(), P && P->IsPartial(), *T);
}));
static FAutoConsoleCommandWithWorldAndArgs CTrack(TEXT("tc.track"), TEXT("tc.track <x y z>: send the first free civilian there and log the walk"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCGameState* G = GSOf(W);
	static TWeakObjectPtr<ATCNpc> Who;
	if (!G || !G->HQ()) return;
	if (A.Num() >= 3)
	{
		for (const auto& Q : G->Npcs) if (Q.IsValid() && !Q->bDead && Q->Home == G->HQ() && Q->Look.Role == ETCRole::Civilian) { Who = Q; break; }
		if (Who.IsValid()) Who->OrderHold(G->HQ()->ToWorld(FVector(Arg(A, 0, 0), Arg(A, 1, 0), Arg(A, 2, 0))), false);
	}
	if (Who.IsValid()) { const FVector L = G->HQ()->ToLocal(Who->GetActorLocation()); UE_LOG(LogTC, Display, TEXT("TCTEST track %s at %.0f %.0f %.0f"), *Who->PersonName, L.X, L.Y, L.Z); }
}));
static FAutoConsoleCommandWithWorldAndArgs CSpots(TEXT("tc.spots"), TEXT("tc.spots [office]: check that every place can be reached from the entrance"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCGameState* G = GSOf(W);
	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(W);
	const int32 Oi = int32(Arg(A, 0, 0));
	if (!G || !Nav || !G->Offices.IsValidIndex(Oi)) return;
	const ATCOffice* O = G->Offices[Oi];
	const FVector S = O->ToWorld((O->Plan.Entrances.Num() ? O->Plan.Entrances[0] : FVector(0, 2000, 0)) + FVector(0, 0, 10));
	TMap<FString, int32> Bad;
	int32 N = 0;
	for (int32 i = 0; i < O->Spots.Num(); ++i)
	{
		const FTCSpotDef& Q = O->Spots[i];
		const FVector E = O->ToWorld(Q.Entry);
		UNavigationPath* P = UNavigationSystemV1::FindPathToLocationSynchronously(W, S, E);
		const FVector L = P && P->PathPoints.Num() ? P->PathPoints.Last() : S;
		const double Off = FVector::Dist2D(L, E), Dz = FMath::Abs(L.Z - E.Z);
		if (!P || !P->IsValid() || Off > 150 || Dz > 150)
		{
			++N;
			int32& K = Bad.FindOrAdd(FString::Printf(TEXT("%s floor %d type %d"), TC::RoomName(Q.RoomType), Q.Floor, int32(Q.Type)));
			if (++K <= 2) UE_LOG(LogTC, Display, TEXT("TCTEST spot %s type %d entry %.0f %.0f %.0f -> path ends %.0f away, %.0f higher"), TC::RoomName(Q.RoomType), int32(Q.Type), Q.Entry.X, Q.Entry.Y, Q.Entry.Z, Off, L.Z - E.Z);
		}
	}
	UE_LOG(LogTC, Display, TEXT("TCTEST spots %d of %d cannot be reached in %s"), N, O->Spots.Num(), *O->OfficeName);
	for (const auto& B : Bad) UE_LOG(LogTC, Display, TEXT("TCTEST   %s: %d"), *B.Key, B.Value);
}));
static FAutoConsoleCommandWithWorldAndArgs CHost(TEXT("tc.host"), TEXT("tc.host <0|1> [slot]: start a world from the menu, 1 = LAN"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	if (UTCGameInstance* G = UTCGameInstance::Get(W)) { G->LoadSlot = A.IsValidIndex(1) ? A[1] : FString(); G->SaveSlot = A.IsValidIndex(1) ? A[1] : FString(TEXT("Test")); G->WorldName = TEXT("Test world"); G->StartWorld(Arg(A, 0, 1) > 0); }
}));
static FAutoConsoleCommandWithWorldAndArgs CFind(TEXT("tc.find"), TEXT("search LAN games"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W) { if (UTCGameInstance* G = UTCGameInstance::Get(W)) G->FindGames(); }));
static FAutoConsoleCommandWithWorldAndArgs CJoin(TEXT("tc.join"), TEXT("tc.join <index | address>"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	UTCGameInstance* G = UTCGameInstance::Get(W);
	if (!G) return;
	for (const FTCServerRow& Q : G->Found) UE_LOG(LogTC, Display, TEXT("TCTEST found game '%s' host %s day %d players %d/%d ping %d"), *Q.Name, *Q.Host, Q.Day, Q.Players, Q.MaxPlayers, Q.Ping);
	if (A.Num() && A[0].Contains(TEXT("."))) G->JoinIp(A[0]); else G->JoinFound(int32(Arg(A, 0, 0)));
}));
static FAutoConsoleCommandWithWorldAndArgs CNet(TEXT("tc.net"), TEXT("log what this computer knows about the shared world"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCGameState* G = GSOf(W);
	const ATCCharacter* C = MeOf(W);
	if (!G) return;
	int32 N = 0, V = 0, B = 0, Trl = 0;
	for (TActorIterator<ATCNpc> It(W); It; ++It) ++N;
	for (TActorIterator<ATCVehicle> It(W); It; ++It) ++V;
	for (TActorIterator<ATCBuildable> It(W); It; ++It) ++B;
	if (G->Trolls) Trl = G->Trolls->Trolls.Num();
	FString P;
	for (const APlayerState* S : G->PlayerArray) if (S) P += S->GetPlayerName() + TEXT(" ");
	UE_LOG(LogTC, Display, TEXT("TCTEST net mode %d players [%s] me at %s | npcs %d vehicles %d objects %d trollge %d offices %d rooms %d | day %d %.1fh food %.0f"), int32(W->GetNetMode()), *P, C ? *C->GetActorLocation().ToCompactString() : TEXT("nowhere"), N, V, B, Trl, G->Offices.Num(), G->HQ() ? G->HQ()->Rooms.Num() : 0, G->Day(), G->HourOfDay(), G->HQ() ? G->HQ()->Stock.V[1] : 0.f);
}));
static FAutoConsoleCommandWithWorldAndArgs CGoto(TEXT("tc.goto"), TEXT("tc.goto <use type 1-12 | npc role | object id | vehicle id>: stand in front of it and look at it"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCGameState* G = GSOf(W);
	ATCCharacter* C = MeOf(W);
	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(W);
	if (!G || !G->HQ() || !C || !A.Num()) return;
	FVector T = FVector::ZeroVector;
	double Back = 130.0;
	if (A[0].IsNumeric())
	{
		const FTCUseDef* U = G->HQ()->Plan.Uses.FindByPredicate([&](const FTCUseDef& X) { return int32(X.Type) == FCString::Atoi(*A[0]); });
		if (!U) { UE_LOG(LogTC, Display, TEXT("TCTEST goto: no such place")); return; }
		T = G->HQ()->ToWorld(U->P);
	}
	else if (A[0] == TEXT("npc")) { for (const auto& N : G->Npcs) if (N.IsValid() && !N->bDead && int32(N->Look.Role) == int32(Arg(A, 1, 0))) { T = N->GetActorLocation() + FVector(0, 0, 120); break; } }
	else
	{
		for (TActorIterator<ATCBuildable> It(W); It && T.IsZero(); ++It) if (It->Id == FName(*A[0])) { T = It->GetComponentsBoundingBox().GetCenter(); Back = It->GetComponentsBoundingBox().GetExtent().Size2D() + 90; }
		for (TActorIterator<ATCVehicle> It(W); It && T.IsZero(); ++It) if (It->Id == FName(*A[0])) { T = It->GetActorLocation() + FVector(0, 0, 40); Back = 260; }
	}
	FNavLocation Best;
	bool b = false;
	for (int32 k = 0; k < 16 && !b; ++k)
	{
		const double An = k * PI / 8;
		const FVector P = T + FVector(FMath::Cos(An), FMath::Sin(An), 0) * Back;
		FHitResult H;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(Goto), false, C);
		if (!Nav || !Nav->GetDefaultNavDataInstance())
		{
			// joined players have no walk mesh: any open spot will do
			FHitResult D;
			Best.Location = W->LineTraceSingleByChannel(D, P + FVector(0, 0, 40), P - FVector(0, 0, 400), ECC_Visibility, Q) ? FVector(D.ImpactPoint) : P;
			b = !W->LineTraceSingleByChannel(H, Best.Location + FVector(0, 0, 150), T + (Best.Location + FVector(0, 0, 150) - T).GetSafeNormal() * 60, ECC_Visibility, Q);
			continue;
		}
		if (Nav->ProjectPointToNavigation(P, Best, FVector(45, 45, 260)) && FMath::Abs(Best.Location.Z - T.Z) < 260 && !W->LineTraceSingleByChannel(H, Best.Location + FVector(0, 0, 150), T + (Best.Location + FVector(0, 0, 150) - T).GetSafeNormal() * 60, ECC_Visibility, Q)) b = true;
	}
	const FVector At = (b ? FVector(Best.Location) : T + FVector(Back, 0, 0)) + FVector(0, 0, 92);
	if (!C->HasAuthority()) C->ServerTestMove(At);
	else C->SetActorLocation(At, false, nullptr, ETeleportType::TeleportPhysics);
	if (C->GetController()) C->GetController()->SetControlRotation((T - At - FVector(0, 0, 70)).Rotation());
}));
static FAutoConsoleCommandWithWorldAndArgs CInteract(TEXT("tc.interact"), TEXT("press the use key and log what happens"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCCharacter* C = MeOf(W);
	ATCPlayerController* PC = Cast<ATCPlayerController>(W->GetFirstPlayerController());
	if (!C || !PC) return;
	const FString T = C->Focus.Text;
	C->Interact();
	UE_LOG(LogTC, Display, TEXT("TCTEST interact '%s' -> panel %d tab %d | health %.0f food %.0f water %.0f energy %.0f sanity %.0f | vehicle %s | note '%s'"), *T, int32(PC->Panel), int32(PC->Tab), C->Health, C->Food, C->Water, C->Energy, C->Sanity, C->Vehicle ? *C->Vehicle->Id.ToString() : TEXT("-"), *C->Note);
}));
static FAutoConsoleCommandWithWorldAndArgs CSayTo(TEXT("tc.say"), TEXT("tc.say <text>: say it to the person in the open conversation"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	if (ATCPlayerController* PC = Cast<ATCPlayerController>(W->GetFirstPlayerController())) if (PC->TalkNpc.IsValid()) PC->ServerTalk(PC->TalkNpc.Get(), FString::Join(A, TEXT(" ")));
}));
static FAutoConsoleCommandWithWorldAndArgs CRadio(TEXT("tc.radio"), TEXT("tc.radio <office> <0 status 1 aid 2 gift 3 buy 4 sell 5 reinforce 6 invite 7 joint attack> [resource] [amount]"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCGameState* G = GSOf(W);
	const int32 O = int32(Arg(A, 0, 1));
	if (!G || !G->Offices.IsValidIndex(O)) return;
	const FString R = UTCCommand::Get(W)->Radio(O, ETCRadio(int32(Arg(A, 1, 0))), ETCRes(int32(Arg(A, 2, 1))), Arg(A, 3, 50), MeOf(W));
	UE_LOG(LogTC, Display, TEXT("TCTEST radio %s [%s, %d people, relation %.0f]: %s"), *G->Offices[O]->OfficeName, TC::OfficeTypeName(G->Offices[O]->Type), G->Offices[O]->Stats.Pop, G->Offices[O]->Relation, *R);
}));
static FAutoConsoleCommandWithWorldAndArgs CMission(TEXT("tc.mission"), TEXT("tc.mission [index] [squad 0 = first] [lead 0|1]: list missions or start one"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCGameState* G = GSOf(W);
	if (!G) return;
	for (int32 i = 0; i < G->Missions.Num(); ++i) { const FTCMission& M = G->Missions[i]; UE_LOG(LogTC, Display, TEXT("TCTEST mission %d '%s' %s state %d led %d progress %d/%d, %.1f h left, at %.0f %.0f"), i, *M.Title, *M.Kind.ToString(), M.State, M.bPlayerLed, M.Count, M.Goal, M.HoursLeft, M.Loc.X, M.Loc.Y); }
	if (A.Num() && G->Missions.IsValidIndex(int32(Arg(A, 0, 0))))
	{
		const bool bLead = Arg(A, 2, 0) > 0;
		const int32 Sq = G->Squads.Num() ? G->Squads[0].Id : 0;
		const FString R = UTCCommand::Get(W)->StartMission(G->Missions[int32(Arg(A, 0, 0))].Id, Sq, bLead);
		UE_LOG(LogTC, Display, TEXT("TCTEST start: %s"), *R);
	}
	for (const FTCSquad& S : G->Squads) UE_LOG(LogTC, Display, TEXT("TCTEST squad %s: %d people, order %d, mission %d, at %.0f %.0f"), *S.Name, S.Count, int32(S.Order), S.Mission, S.Anchor.X, S.Anchor.Y);
}));
static FAutoConsoleCommandWithWorldAndArgs CDeploy(TEXT("tc.deploy"), TEXT("everyone out of my vehicle"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W) { if (ATCCharacter* C = MeOf(W)) C->ServerDeploy(true); }));
static FAutoConsoleCommandWithWorldAndArgs CBoard(TEXT("tc.board"), TEXT("the first squad boards the vehicle I sit in"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCGameState* G = GSOf(W);
	const ATCCharacter* C = MeOf(W);
	if (!G || !C || !C->Vehicle || !G->Squads.Num()) return;
	int32 N = 0;
	for (const auto& Q : G->Npcs) if (Q.IsValid() && Q->SquadId == G->Squads[0].Id && !Q->Vehicle) { Q->OrderBoard(C->Vehicle, false); ++N; }
	UE_LOG(LogTC, Display, TEXT("TCTEST %d soldiers boarding the %s"), N, *C->Vehicle->Id.ToString());
}));
static FAutoConsoleCommandWithWorldAndArgs CVisit(TEXT("tc.visit"), TEXT("tc.visit <office> [inside 0|1]: stand at the door of an office"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCGameState* G = GSOf(W);
	ATCCharacter* C = MeOf(W);
	const int32 I = int32(Arg(A, 0, 1));
	if (!G || !C || !G->Offices.IsValidIndex(I)) return;
	const ATCOffice* O = G->Offices[I];
	const FVector E = O->Plan.Entrances.Num() ? O->Plan.Entrances[0] : FVector(0, 1400, 0);
	C->SetActorLocation(O->ToWorld(FVector(E.X, E.Y + (Arg(A, 1, 0) > 0 ? -120 : 900), 100)), false, nullptr, ETeleportType::TeleportPhysics);
	if (C->GetController()) C->GetController()->SetControlRotation(FRotator(-3, -90, 0));
	int32 N = 0;
	for (const auto& Q : G->Npcs) if (Q.IsValid() && Q->Home == O) ++N;
	UE_LOG(LogTC, Display, TEXT("TCTEST visit %s (%s, %s): %d people, %d here, %d rooms, %d places, ready %d"), *O->OfficeName, TC::OfficeTypeName(O->Type), *O->Specialty, O->Stats.Pop, N, O->Rooms.Num(), O->Spots.Num(), O->IsReady());
}));
static FAutoConsoleCommandWithWorldAndArgs CLoot(TEXT("tc.loot"), TEXT("walk to every loot cache nearby and take it"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCCharacter* C = MeOf(W);
	if (!C) return;
	int32 N = 0;
	TArray<ATCLoot*> L;
	for (TActorIterator<ATCLoot> It(W); It; ++It) if (FVector::DistSquared2D(It->GetActorLocation(), C->GetActorLocation()) < FMath::Square(12000.f)) L.Add(*It);
	for (ATCLoot* Q : L) { const FString D = Q->Describe(); C->SetActorLocation(Q->GetActorLocation() + FVector(60, 0, 95), false, nullptr, ETeleportType::TeleportPhysics); C->ServerUseActor(Q); UE_LOG(LogTC, Display, TEXT("TCTEST loot: %s -> %s"), *D, *C->Note); ++N; }
	UE_LOG(LogTC, Display, TEXT("TCTEST looted %d"), N);
}));
static FAutoConsoleCommandWithWorldAndArgs CMenu(TEXT("tc.menu"), TEXT("tc.menu <0 home 1 worlds 2 new 3 join 4 settings>"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W) { if (ATCMenuController* C = Cast<ATCMenuController>(W->GetFirstPlayerController())) C->OpenPage(int32(Arg(A, 0, 0))); }));
static FAutoConsoleCommandWithWorldAndArgs CLook(TEXT("tc.look"), TEXT("tc.look <yaw> <pitch>"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W) { if (APlayerController* PC = W->GetFirstPlayerController()) PC->SetControlRotation(FRotator(Arg(A, 1, 0), Arg(A, 0, 0), 0)); }));
static FAutoConsoleCommandWithWorldAndArgs CKey(TEXT("tc.key"), TEXT("tc.key <Reload|Tilt|Grid|Copy|Remove|Melee|Physics>: build tool key"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W) { if (ATCCharacter* C = MeOf(W)) if (A.Num()) { C->BuildKey(FName(*A[0])); UE_LOG(LogTC, Display, TEXT("TCTEST key %s: grid %d yaw %.0f pitch %.0f id %s"), *A[0], C->Build.bGrid, C->Build.Yaw, C->Build.Pitch, *C->Build.Id.ToString()); } }));
static FAutoConsoleCommandWithWorldAndArgs CObjs(TEXT("tc.objects"), TEXT("tc.objects <id>: where are they"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	int32 N = 0;
	for (TActorIterator<ATCBuildable> It(W); It; ++It) if (!A.Num() || It->Id == FName(*A[0])) { ++N; const FVector P = It->GetActorLocation(); UE_LOG(LogTC, Display, TEXT("TCTEST object %s at %.0f %.0f %.0f rot %s loose %d finish %d hp %.0f"), *It->Id.ToString(), P.X, P.Y, P.Z, *It->GetActorRotation().ToCompactString(), It->bLoose, It->Finish, It->Hp); }
	UE_LOG(LogTC, Display, TEXT("TCTEST objects %d"), N);
}));
static FAutoConsoleCommandWithWorldAndArgs CSuperS(TEXT("tc.supersoldier"), TEXT("turn the first soldier into a supersoldier"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCGameState* G = GSOf(W);
	ATCPlayerController* PC = Cast<ATCPlayerController>(W->GetFirstPlayerController());
	if (!G || !G->HQ() || !PC) return;
	for (const FTCPerson& P : G->HQ()->People) if (P.Role == ETCRole::Soldier) { PC->ServerSuperSoldier(P.Id); break; }
	UE_LOG(LogTC, Display, TEXT("TCTEST supersoldiers %d: %s"), G->HQ()->CountRole(ETCRole::Supersoldier), *PC->LastReply);
}));
static FAutoConsoleCommandWithWorldAndArgs COrderV(TEXT("tc.order"), TEXT("tc.order <vehicle id>: buy it like on the tablet"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCPlayerController* PC = Cast<ATCPlayerController>(W->GetFirstPlayerController());
	if (!PC || !A.Num()) return;
	PC->ServerVehicle(*A[0]);
	UE_LOG(LogTC, Display, TEXT("TCTEST order %s: %s"), *A[0], *PC->LastReply);
}));
static FAutoConsoleCommandWithWorldAndArgs CDig(TEXT("tc.dig"), TEXT("tc.dig <levels>: dig basement levels and fill them with rooms"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCGameState* G = GSOf(W);
	if (!G || !G->HQ()) return;
	FString Why;
	const ETCRoom L[] = {ETCRoom::Dormitory, ETCRoom::Lab, ETCRoom::Hydroponics, ETCRoom::PowerPlant, ETCRoom::WaterPlant, ETCRoom::Containment, ETCRoom::Bunker, ETCRoom::Storage, ETCRoom::SuperweaponLab, ETCRoom::Recreation};
	for (int32 i = 0; i < int32(Arg(A, 0, 1)); ++i)
	{
		const bool b = G->HQ()->DigFloor(true, Why);
		int32 N = 0;
		for (int32 k = 0; k < 10; ++k) { FTCRoom R; if (G->HQ()->AutoPlace(L[k], 4, 3, R)) { R.Built = 1.f; if (G->HQ()->AddRoom(R, true, Why)) ++N; } }
		UE_LOG(LogTC, Display, TEXT("TCTEST dig %d (%s), %d rooms added, lowest level %d, rooms %d"), b, *Why, N, TCPlan::Lowest(G->HQ()->Rooms), G->HQ()->Rooms.Num());
	}
}));
static FAutoConsoleCommandWithWorldAndArgs CRooms(TEXT("tc.rooms"), TEXT("tc.rooms <floor>: rooms, doors and whether each room can be entered"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCGameState* G = GSOf(W);
	if (!G || !G->HQ()) return;
	const ATCOffice* O = G->HQ();
	const int32 F = int32(Arg(A, 0, -1));
	const FVector S = O->ToWorld(FVector(456, 420, F * 440 + 10));
	auto Way = [&](const FVector& L) { UNavigationPath* P = UNavigationSystemV1::FindPathToLocationSynchronously(W, S, O->ToWorld(L)); const FVector E = P && P->PathPoints.Num() ? O->ToLocal(P->PathPoints.Last()) : FVector::ZeroVector; return FString::Printf(TEXT("%s (ends %.0f %.0f %.0f)"), P && P->IsValid() && !P->IsPartial() ? TEXT("ok") : TEXT("NO"), E.X, E.Y, E.Z); };
	for (const FTCRoom& R : O->Rooms) if (R.Floor == F) UE_LOG(LogTC, Display, TEXT("TCTEST room %d %s x %d y %d w %d h %d: %s"), R.Id, TC::RoomName(R.Type), R.X, R.Y, R.W, R.H, *Way(TCPlan::CellCenter(F, R.X, R.Y)));
	for (const FTCDoorDef& D : O->Plan.Doors) if (D.Floor == F) UE_LOG(LogTC, Display, TEXT("TCTEST door room %d at %.0f %.0f %.0f yaw %.0f: %s"), D.Room, D.P.X, D.P.Y, D.P.Z, D.Yaw, *Way(D.P));
}));
static FAutoConsoleCommandWithWorldAndArgs CNav(TEXT("tc.nav"), TEXT("tc.nav <x> <y> <z>: navigation around an office-local point and what shapes it"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCGameState* G = GSOf(W);
	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(W);
	if (!G || !G->HQ() || !Nav) return;
	const ATCOffice* O = G->HQ();
	const FVector L(Arg(A, 0, 0), Arg(A, 1, 0), Arg(A, 2, 0));
	UE_LOG(LogTC, Display, TEXT("TCTEST nav around %.0f %.0f %.0f (rows y +120..-120, columns x -120..120), building %d"), L.X, L.Y, L.Z, Nav->IsNavigationBuildInProgress());
	for (int32 y = 6; y >= -6; --y)
	{
		FString S;
		for (int32 x = -6; x <= 6; ++x)
		{
			FNavLocation N;
			S += Nav->ProjectPointToNavigation(O->ToWorld(L + FVector(x * 20, y * 20, 10)), N, FVector(6, 6, 60)) ? TEXT("o") : TEXT(".");
		}
		UE_LOG(LogTC, Display, TEXT("TCTEST nav row %+4d %s"), y * 20, *S);
	}
	TArray<FNavigationOctreeElement> El;
	FNavigationOctreeFilter Fi;
	Fi.bIncludeGeometry = Fi.bIncludeMetaAreas = true;
	Nav->FindElementsInNavOctree(FBox::BuildAABB(O->ToWorld(L + FVector(0, 0, 90)), FVector(45, 45, 70)), Fi, El);
	for (const FNavigationOctreeElement& E : El)
	{
		const UObject* Ow = E.GetSourceElement()->GetWeakUObject().Get();
		const UStaticMeshComponent* C = Cast<UStaticMeshComponent>(Ow);
		int32 Hit = 0;
		if (const UInstancedStaticMeshComponent* I = Cast<UInstancedStaticMeshComponent>(Ow))
		{
			for (int32 k = 0; k < I->GetInstanceCount(); ++k) { FTransform T; I->GetInstanceTransform(k, T, true); if (I->GetStaticMesh() && I->GetStaticMesh()->GetBounds().GetBox().TransformBy(T).Intersect(FBox::BuildAABB(O->ToWorld(L + FVector(0, 0, 90)), FVector(45, 45, 70)))) ++Hit; }
			if (!Hit) continue;
		}
		UE_LOG(LogTC, Display, TEXT("TCTEST nav element %s [%s] of %s, %d instances here"), *GetNameSafe(Ow), C ? *GetNameSafe(C->GetStaticMesh()) : TEXT("-"), Ow ? *GetNameSafe(Ow->GetOuter()) : TEXT("-"), Hit);
		if (!C) continue;
		const FNavigationRelevantData& D = *E.Data;
		TArray<FTransform> Tr;
		if (D.NavDataPerInstanceTransformDelegate.IsBound()) D.NavDataPerInstanceTransformDelegate.Execute(FBox::BuildAABB(O->ToWorld(L + FVector(0, 0, 90)), FVector(45, 45, 70)), Tr);
		UE_LOG(LogTC, Display, TEXT("TCTEST nav data %d bytes, lazy %d, %d transforms"), D.CollisionData.Num(), D.IsPendingLazyGeometryGathering(), Tr.Num());
		if (D.CollisionData.Num())
		{
			const FRecastGeometryCache R(D.CollisionData.GetData());
			for (const FTransform& T : Tr) UE_LOG(LogTC, Display, TEXT("TCTEST nav instance at %s"), *T.ToHumanReadableString().Replace(TEXT("\n"), TEXT(" ")));
			for (int32 v = 0; v < R.Header.NumVerts; ++v) UE_LOG(LogTC, Display, TEXT("TCTEST nav vertex %s"), *Recast2UnrealPoint(&R.Verts[v * 3]).ToCompactString());
		}
	}
}));
static FAutoConsoleCommandWithWorldAndArgs CNavB(TEXT("tc.navbuild"), TEXT("rebuild navigation around the office"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCGameState* G = GSOf(W);
	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(W);
	if (G && G->HQ() && Nav) Nav->AddDirtyArea(FBox::BuildAABB(G->HQ()->GetActorLocation(), FVector(6000, 6000, 4000)), ENavigationDirtyFlag::All, TEXT("test"));
}));
// ------------------------------------------------------------------ shooting range
struct FTCRange
{
	int32 At = 0;
	int32 Only = INDEX_NONE;
	int32 Step = 0;
	float T = 0.f, Pulse = 0.f, Dist = 0.f, Damage = 0.f, Health = 100.f, Frozen = 0.f;
	int32 Kills = 0, Mag = 0, Spec = 0;
	double Research = 0;
	TMap<uint32, float> Hp;
	FVector2D Site = FVector2D(0, 4700);
};
static FAutoConsoleCommandWithWorldAndArgs CRange(TEXT("tc.range"), TEXT("tc.range <weapon id|all>: fire every weapon at targets and report what it does"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* World)
{
	TSharedRef<FTCRange> R = MakeShared<FTCRange>();
	const TArray<FTCWeaponDef>& L = TCCat::Weapons();
	if (A.Num() && A[0] != TEXT("all")) R->Only = R->At = L.IndexOfByPredicate([&](const FTCWeaponDef& D) { return D.Id == FName(*A[0]); });
	if (R->At < 0) return;
	// the flattest lane far from every guard: nobody else may do the killing
	if (const UTCTerrain* Ter = UTCTerrain::Get(World))
	{
		double Best = 1e18;
		for (double Q = 40000; Q < 90000; Q += 5000)
		{
			for (int32 a = 0; a < 36; ++a)
			{
				const FVector2D P(FMath::Cos(a * PI / 18) * Q, FMath::Sin(a * PI / 18) * Q);
				const double H0 = Ter->Height(P.X, P.Y);
				double Worst = 0;
				for (int32 k = 1; k < 24; ++k) Worst = FMath::Max(Worst, FMath::Abs(Ter->Height(P.X, P.Y + k * 550.0) - H0));
				if (Worst < Best) { Best = Worst; R->Site = P; }
			}
		}
		UE_LOG(LogTC, Display, TEXT("TCTEST range at %.0f %.0f, height changes %.0f cm along the lane"), R->Site.X, R->Site.Y, Best);
	}
	TWeakObjectPtr<UWorld> WW = World;
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([R, WW](float Dt) -> bool
	{
		UWorld* W = WW.Get();
		ATCCharacter* C = W ? MeOf(W) : nullptr;
		ATCGameState* G = W ? GSOf(W) : nullptr;
		const UTCTerrain* Ter = W ? UTCTerrain::Get(W) : nullptr;
		if (!C || !G || !G->Trolls || !Ter) return false;
		const TArray<FTCWeaponDef>& L = TCCat::Weapons();
		if (R->At >= L.Num()) { UE_LOG(LogTC, Display, TEXT("TCTEST range finished")); return false; }
		const FTCWeaponDef& D = L[R->At];
		using K = ETCWeaponKind;
		ATCTrollgeManager* TM = G->Trolls;
		R->T += W->GetDeltaSeconds();
		const FVector Me(R->Site.X, R->Site.Y, Ter->Height(R->Site.X, R->Site.Y) + 95);
		auto Clear = [&]() { for (int32 i = TM->Trolls.Num() - 1; i >= 0; --i) if (FVector::Dist2D(FVector(TM->Trolls[i].P), Me) < 26000) TM->Remove(i); };
		if (R->Step == 0)
		{
			Clear();
			R->Dist = D.Kind == K::Melee ? 1.7f : D.Kind == K::Flame || D.Kind == K::Cryo ? 9.f : D.Id == TEXT("Sniper") ? 120.f : D.Id == TEXT("Railgun") ? 90.f : D.Id == TEXT("Shotgun") ? 10.f : D.Id == TEXT("Pistol") || D.Id == TEXT("SMG") ? 18.f : D.Id == TEXT("Frag") || D.Id == TEXT("Tesla") || D.Kind == K::Capture || D.Kind == K::Scanner ? 14.f : 32.f;
			R->Hp.Reset(); R->Damage = R->Frozen = 0.f;
			for (int32 i = 0; i < 3 && D.Kind != K::Medkit && D.Kind != K::Designator && D.Kind != K::Manipulator; ++i)
			{
				const int32 I = TM->Spawn(Ter->Ground(R->Site.X + i * 55.f - 55.f, R->Site.Y + R->Dist * 100 + i * 90.f), ETCPhase::Docile);
				if (TM->Trolls.IsValidIndex(I)) { TM->Trolls[I].Yaw = 270; R->Hp.Add(TM->Trolls[I].Id, TM->Trolls[I].Hp); }
			}
			C->Health = D.Kind == K::Medkit ? 40.f : C->MaxHealth();
			C->TeleportTo(Me, FRotator(0, 90, 0), false, true);
			C->GetController()->SetControlRotation(FRotator(0, 90, 0));
			int32 I = C->Bag.IndexOfByPredicate([&](const FTCSlot& S) { return S.Id == D.Id; });
			if (I == INDEX_NONE) { FTCSlot S; S.Id = D.Id; S.Mag = D.Mag; S.Spare = D.Mag * 6; I = C->Bag.Add(S); }
			C->Select(I);
			R->Kills = G->Kills; R->Mag = C->Bag[I].Mag + C->Bag[I].Spare; R->Health = C->Health;
			R->Spec = G->HQ() ? G->HQ()->Specimens.Num() : 0;
			R->Step = 1; R->T = 0.f;
			return true;
		}
		// aim at the nearest target that is left
		const FTCTroll* Best = nullptr;
		double Bd = 1e18;
		for (const FTCTroll& T : TM->Trolls)
		{
			if (float* H = R->Hp.Find(T.Id)) { if (T.Hp < *H) { R->Damage += *H - T.Hp; *H = T.Hp; } R->Frozen = FMath::Max(R->Frozen, T.Freeze); }
			const double Q = FVector::Dist2D(FVector(T.P), C->GetActorLocation());
			if (Q < Bd && Q < 15000 && T.Hp > 0) { Bd = Q; Best = &T; }
		}
		if (Best)
		{
			const FVector Eye = C->GetPawnViewLocation();
			const double Time = D.Speed > 0 ? Bd / (D.Speed * 100.0) : 0.0;
			const double Drop = (D.Kind == K::Throw ? 490.0 : D.Id == TEXT("GrenadeLauncher") ? 390.0 : D.Kind == K::Capture ? 210.0 : 0.0) * Time * Time;
			const FVector Aim = FVector(Best->P) + FVector(0, 0, D.Kind == K::Throw ? 40 : 118) + FVector(0, 0, Drop);
			if (R->T > 2.5f && R->T - W->GetDeltaSeconds() <= 2.5f)
			{
				const FVector Cam = C->Camera->GetComponentLocation(), F = C->Camera->GetForwardVector();
				FTCTrollHit T;
				FHitResult B;
				FCollisionQueryParams Q(SCENE_QUERY_STAT(TestShot), false, C);
				const bool bT = TM->RayCast(Cam, Cam + F * 20000, 5.f, T), bB = W->LineTraceSingleByChannel(B, Cam, Cam + F * 20000, TC::Shot, Q);
				TArray<int32> Nr;
				TM->InRadius(FVector(Best->P), 300, Nr);
				FString Tries;
				for (float Len : {1000.f, 1500.f, 2000.f, 3500.f, 8000.f, 20000.f}) for (float Fat : {5.f, 80.f, 300.f}) { FTCTrollHit Q2; const bool bQ = TM->RayCast(Cam, Cam + F * Len, Fat, Q2); Tries += FString::Printf(TEXT(" %.0f/%.0f:%d(%.0f)"), Len, Fat, bQ, bQ ? Q2.Distance : 0.f); }
				UE_LOG(LogTC, Display, TEXT("TCTEST best phase %d state %d hp %.0f near %d index %d of %d tries%s"), int32(Best->Phase), int32(Best->State), Best->Hp, Nr.Num(), int32(Best - TM->Trolls.GetData()), TM->Trolls.Num(), *Tries);
				UE_LOG(LogTC, Display, TEXT("TCTEST aim %s: eye %s camera %s, off by %.2f deg, target %s at %.0f cm hits %d, world %s [%s] at %.0f"), *D.Id.ToString(), *Eye.ToCompactString(), *Cam.ToCompactString(), FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(F, (Aim - Cam).GetSafeNormal()), -1.0, 1.0))),
					*FVector(Best->P).ToCompactString(), Bd, bT, bB ? *GetNameSafe(B.GetActor()) : TEXT("-"), bB ? *GetNameSafe(B.GetComponent()) : TEXT("-"), bB ? B.Distance : 0.f);
			}
			C->GetController()->SetControlRotation((Aim - Eye).Rotation());
		}
		if (R->T > 1.2f)
		{
			R->Pulse += W->GetDeltaSeconds();
			const bool bHold = D.bAuto ? true : FMath::Fmod(R->Pulse, .5f) < .22f;
			C->bForceFire = D.Kind == K::Medkit || D.Kind == K::Manipulator ? false : bHold;
			C->bForceAim = D.Kind == K::Medkit || D.Kind == K::Scanner || D.Kind == K::Hitscan || D.Kind == K::Beam;
		}
		if (R->T > (D.Kind == K::Capture || D.Kind == K::Throw || D.Id == TEXT("RocketLauncher") ? 7.5f : 5.2f))
		{
			C->bForceFire = C->bForceAim = false;
			const FTCSlot* S = C->Bag.FindByPredicate([&](const FTCSlot& Q) { return Q.Id == D.Id; });
			int32 Gone = 0;
			for (const TPair<uint32, float>& H : R->Hp) if (!TM->Trolls.ContainsByPredicate([&](const FTCTroll& T) { return T.Id == H.Key && T.Hp > 0 && T.Phase == ETCPhase::Docile; })) { ++Gone; }
			UE_LOG(LogTC, Display, TEXT("TCTEST range %-16s at %5.1f m: kills +%d, targets gone %d of %d, damage seen %.0f, ammo used %d, frozen %.1f, specimens +%d, my health %.0f -> %.0f%s, note '%s'"), *D.Id.ToString(), R->Dist, G->Kills - R->Kills, Gone, R->Hp.Num(), R->Damage,
				S ? R->Mag - S->Mag - S->Spare : 0, R->Frozen, (G->HQ() ? G->HQ()->Specimens.Num() : 0) - R->Spec, R->Health, C->Health, C->bDown ? TEXT(" DOWN") : TEXT(""), *C->Note);
			R->Step = 0; R->T = 0.f; R->Pulse = 0.f;
			++R->At;
			if (R->Only != INDEX_NONE) { Clear(); return false; }
		}
		return true;
	}));
}));
static FAutoConsoleCommandWithWorldAndArgs CRayTest(TEXT("tc.raytest"), TEXT("shoot test rays at every Trollge from eight sides"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCGameState* G = GSOf(W);
	if (!G || !G->Trolls) return;
	int32 All = 0, Hit = 0;
	for (int32 i = 0; i < G->Trolls->Trolls.Num(); ++i)
	{
		const FVector P = G->Trolls->AimPoint(i);
		FString S;
		for (int32 a = 0; a < 8; ++a)
		{
			const FVector From = P + FVector(FMath::Cos(a * PI / 4), FMath::Sin(a * PI / 4), .02) * 1500.0;
			FTCTrollHit H;
			const bool b = G->Trolls->RayCast(From, P + (P - From) * 2.0, 5.f, H);
			++All; Hit += b;
			S += b ? TEXT("o") : TEXT(".");
		}
		if (i < 60) UE_LOG(LogTC, Display, TEXT("TCTEST ray %d at %.0f %.0f phase %d hp %.0f: %s"), i, P.X, P.Y, int32(G->Trolls->Trolls[i].Phase), G->Trolls->Trolls[i].Hp, *S);
	}
	UE_LOG(LogTC, Display, TEXT("TCTEST rays %d of %d hit"), Hit, All);
}));
static FAutoConsoleCommandWithWorldAndArgs CSiege(TEXT("tc.siege"), TEXT("tc.siege [note]: how the defence is going"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCGameState* G = GSOf(W);
	if (!G || !G->Trolls || !G->HQ()) return;
	const ATCOffice* O = G->HQ();
	int32 Near[4] = {}, In[4] = {}, Below = 0;
	TArray<int32> L;
	G->Trolls->InRadius(O->GetActorLocation(), 12000.f, L);
	FString Where;
	for (int32 I : L)
	{
		const FTCTroll& T = G->Trolls->Trolls[I];
		++Near[int32(T.Phase)];
		if (!O->IsInside(FVector(T.P), 0.f)) continue;
		++In[int32(T.Phase)];
		const FVector Q = O->ToLocal(FVector(T.P));
		if (Q.Z < -100) ++Below;
		if (In[0] + In[1] + In[2] + In[3] <= 5) Where += FString::Printf(TEXT(" (%.0f %.0f %.0f p%d s%d)"), Q.X, Q.Y, Q.Z, int32(T.Phase), int32(T.State));
	}
	int32 Door = 0, Fight = 0, Hurt = 0, Safe = 0;
	for (TActorIterator<ATCDoor> It(W); It; ++It) if (It->bBroken && FVector::Dist2D(It->GetActorLocation(), O->GetActorLocation()) < 8000) ++Door;
	for (TActorIterator<ATCNpc> It(W); It; ++It) { if (It->IsBusyFighting()) ++Fight; if (O->IsSheltered(It->GetActorLocation())) ++Safe; }
	for (const FTCPerson& P : O->People) if (P.Health < 60) ++Hurt;
	UE_LOG(LogTC, Display, TEXT("TCTEST siege %s: near %d/%d/%d/%d inside %d/%d/%d/%d (%d below), walls broken %d, doors %d, building %.0f%%, alarm %d, people %d fighting %d sheltered %d hurt %d, lost %d, killed %d%s"), A.Num() ? *A[0] : TEXT(""), Near[0], Near[1], Near[2], Near[3], In[0], In[1], In[2], In[3], Below,
		O->Broken.Num(), Door, O->Stats.Condition, O->bAlarm, O->People.Num(), Fight, Safe, Hurt, G->Deaths, G->Kills, *Where);
}));
static FAutoConsoleCommandWithWorldAndArgs CTrollAt(TEXT("tc.trollat"), TEXT("tc.trollat <phase 0-3> <x> <y> <z> [count]: spawn inside the office"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCGameState* G = GSOf(W);
	if (!G || !G->Trolls || !G->HQ()) return;
	for (int32 i = 0; i < FMath::Max(1, int32(Arg(A, 4, 1))); ++i) G->Trolls->Spawn(G->HQ()->ToWorld(FVector(Arg(A, 1, 0) + (i % 4) * 70, Arg(A, 2, 0) + (i / 4) * 70, Arg(A, 3, 0))), ETCPhase(FMath::Clamp(int32(Arg(A, 0, 0)), 0, 3)));
}));
static FAutoConsoleCommandWithWorldAndArgs CQuest(TEXT("tc.quest"), TEXT("tc.quest <Scavenge|Hunt|Rescue|Deliver|Reclaim>: offer that mission, lead it myself and stand there"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCGameState* G = GSOf(W);
	ATCCharacter* C = MeOf(W);
	UTCCommand* Cmd = UTCCommand::Get(W);
	if (!G || !C || !Cmd || !A.Num()) return;
	int32 Id = 0;
	for (int32 i = 0; i < 400 && !Id; ++i)
	{
		G->Missions.RemoveAll([](const FTCMission& M) { return M.State == 0; });
		Cmd->OfferMissions();
		for (const FTCMission& M : G->Missions) if (M.Kind == FName(*A[0]) && M.State == 0) Id = M.Id;
	}
	const FString R = Id ? Cmd->StartMission(Id, 0, true) : TEXT("never offered");
	const FTCMission* M = G->Mission(Id);
	UE_LOG(LogTC, Display, TEXT("TCTEST quest %s: '%s' at %.0f %.0f office %d goal %d | %s"), *A[0], M ? *M->Title : TEXT("-"), M ? M->Loc.X : 0, M ? M->Loc.Y : 0, M ? M->Office : -1, M ? M->Goal : 0, *R);
	if (!M) return;
	const FVector P = UTCTerrain::Get(W)->Ground(M->Loc.X + 900, M->Loc.Y + 2600, 95);
	if (C->Vehicle) C->Vehicle->SetActorLocation(P + FVector(0, 0, 120), false, nullptr, ETeleportType::TeleportPhysics);
	else C->SetActorLocation(P, false, nullptr, ETeleportType::TeleportPhysics);
	if (C->GetController()) C->GetController()->SetControlRotation((FVector(M->Loc) - P).GetSafeNormal2D().Rotation());
}));
static FAutoConsoleCommandWithWorldAndArgs CQuests(TEXT("tc.quests"), TEXT("state of the missions under way"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCGameState* G = GSOf(W);
	if (G) for (const FTCMission& M : G->Missions) if (M.State) UE_LOG(LogTC, Display, TEXT("TCTEST quest state %s '%s': %s, %d of %d, %.1f h | office pop %d type %d"), *M.Kind.ToString(), *M.Title, M.State == 1 ? TEXT("active") : M.State == 2 ? TEXT("DONE") : TEXT("FAILED"), M.Count, M.Goal, M.HoursLeft, G->Offices.IsValidIndex(M.Office) ? G->Offices[M.Office]->Stats.Pop : 0, G->Offices.IsValidIndex(M.Office) ? int32(G->Offices[M.Office]->Type) : -1);
}));
static FAutoConsoleCommandWithWorldAndArgs CHunt(TEXT("tc.hunt"), TEXT("shoot every hostile Trollge within 100 m of the newest mission"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCGameState* G = GSOf(W);
	ATCCharacter* C = MeOf(W);
	if (!G || !G->Missions.Num() || !C) return;
	const FVector P = G->Missions.Last().Loc;
	int32 N = 0;
	for (int32 k = 0; k < 3; ++k)
	{
		TArray<int32> L;
		G->Trolls->InRadius(P, 10000.f, L);
		for (int32 I : L) if (ATCTrollgeManager::IsHostile(G->Trolls->Trolls[I].Phase)) { G->Trolls->Damage(I, 5000.f, C->GetActorLocation(), C); ++N; }
	}
	UE_LOG(LogTC, Display, TEXT("TCTEST hunt: %d hit"), N);
}));
static FAutoConsoleCommandWithWorldAndArgs CRescue(TEXT("tc.rescue"), TEXT("drive to the people waiting for rescue"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCGameState* G = GSOf(W);
	ATCCharacter* C = MeOf(W);
	if (!G || !C) return;
	for (const auto& Q : G->Npcs)
	{
		const FTCPerson* P = Q.IsValid() ? G->HQ()->Person(Q->PersonId) : nullptr;
		if (!P || P->Trust >= 0) continue;
		const FVector At = UTCTerrain::Get(W)->Ground(Q->GetActorLocation().X + 500, Q->GetActorLocation().Y, C->Vehicle ? 190 : 95);
		if (C->Vehicle) C->Vehicle->SetActorLocation(At, false, nullptr, ETeleportType::TeleportPhysics); else C->SetActorLocation(At, false, nullptr, ETeleportType::TeleportPhysics);
		UE_LOG(LogTC, Display, TEXT("TCTEST rescue: %s waits at %.0f %.0f, order %d"), *P->Name, Q->GetActorLocation().X, Q->GetActorLocation().Y, int32(P->Order));
		break;
	}
}));
static FAutoConsoleCommandWithWorldAndArgs CHome(TEXT("tc.home"), TEXT("me and my vehicle back to the yard"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCGameState* G = GSOf(W);
	ATCCharacter* C = MeOf(W);
	if (!G || !C) return;
	const FVector P = UTCTerrain::Get(W)->Ground(0, 6200, C->Vehicle ? 190 : 95);
	if (C->Vehicle) C->Vehicle->SetActorLocation(P, false, nullptr, ETeleportType::TeleportPhysics); else C->SetActorLocation(P, false, nullptr, ETeleportType::TeleportPhysics);
}));
static FAutoConsoleCommandWithWorldAndArgs CColony(TEXT("tc.colony"), TEXT("one line about how the colony is doing"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCGameState* G = GSOf(W);
	if (!G || !G->HQ()) return;
	const ATCOffice* O = G->HQ();
	FString St, Rl;
	for (int32 i = 0; i < 8; ++i) St += FString::Printf(TEXT(" %s %.0f"), *FString(TC::ResName(ETCRes(i))).Left(4), O->Stock.V[i]);
	for (int32 r = 0; r < 13; ++r) if (const int32 N = O->CountRole(ETCRole(r))) Rl += FString::Printf(TEXT(" %s %d"), *FString(TC::RoleName(ETCRole(r))).Left(6), N);
	TMap<FName, int32> Ob;
	for (const auto& B : O->Objects) if (B.IsValid()) ++Ob.FindOrAdd(B->Id);
	FString Os;
	for (const auto& Q : Ob) Os += FString::Printf(TEXT(" %s x%d"), *Q.Key.ToString(), Q.Value);
	int32 Alive = 0;
	for (const ATCOffice* Q : G->Offices) if (Q && !Q->IsHQ() && Q->Stats.Pop > 0) ++Alive;
	UE_LOG(LogTC, Display, TEXT("TCTEST colony day %d %.0fh: %d people (beds %d), lost %d, killed %d, techs %d, rooms %d low %d, power %.0f/%.0f, cond %.0f, sanity %.0f, food rate %.1f water %.1f |%s |%s |%s | trollge %d/%d/%d/%d, next raid %.0f h, offices alive %d"), G->Day(), G->HourOfDay(), O->People.Num(), O->Stats.Beds, G->Deaths, G->Kills, G->Techs.Num(), O->Rooms.Num(), TCPlan::Lowest(O->Rooms), O->Stats.PowerUse, O->Stats.PowerMake, O->Stats.Condition, O->Stats.Sanity, O->Stats.AvgFood, O->Stats.AvgWater, *St, *Rl, *Os, G->Census[0], G->Census[1], G->Census[2], G->Census[3], G->Trolls->NextRaidHours, Alive);
}));
static FAutoConsoleCommandWithWorldAndArgs CNeeds(TEXT("tc.needs"), TEXT("tc.needs <0-100> [sanity]: set my needs"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	if (ATCCharacter* C = MeOf(W)) { C->Food = C->Water = C->Energy = Arg(A, 0, 100); C->Sanity = Arg(A, 1, Arg(A, 0, 100)); C->Health = C->MaxHealth(); }
}));
static FAutoConsoleCommandWithWorldAndArgs CAutoD(TEXT("tc.autodrive"), TEXT("tc.autodrive <office>: let somebody drive or fly me there"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCPlayerController* PC = Cast<ATCPlayerController>(W->GetFirstPlayerController());
	if (!PC) return;
	PC->ServerAutoDrive(int32(Arg(A, 0, 1)));
	UE_LOG(LogTC, Display, TEXT("TCTEST autodrive: %s"), *PC->LastReply);
}));
