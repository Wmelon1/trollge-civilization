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
#include "TCNvidia.h"
#include "TCOffice.h"
#include "TCSeat.h"
#include "TCShift.h"
#include "TCRope.h"
#include "TCPlayerController.h"
#include "TCSave.h"
#include "TCSettings.h"
#include "TCVehicle.h"
#include "Components/StaticMeshComponent.h"
#include "Containers/Ticker.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "AI/Navigation/NavigationElement.h"
#include "NavigationOctree.h"
#include "NavMesh/RecastHelpers.h"
#include "NavMesh/RecastNavMeshGenerator.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"
#include "DynamicRHI.h"
#include "RHI.h"
#include "RenderTimer.h"
#include "ImageUtils.h"
#include "Misc/FileHelper.h"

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

// ---- picture: DLSS and friends. Like the settings page, but nothing is stored
static FAutoConsoleCommandWithWorldAndArgs CDlss(TEXT("tc.dlss"), TEXT("tc.dlss <0 off|1 auto|2 quality|3 balanced|4 performance|5 ultra|6 DLAA> [ray reconstruction 0|1]"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	UTCSettings& S = UTCSettings::Get();
	S.Dlss = int32(Arg(A, 0, 1));
	S.bRayRec = Arg(A, 1, 0) > 0;
	S.Apply(W);
}));
static FAutoConsoleCommandWithWorldAndArgs CFrameGen(TEXT("tc.framegen"), TEXT("tc.framegen <0 off|1 auto|2..6> [reflex 0|1|2]"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	UTCSettings& S = UTCSettings::Get();
	S.FrameGen = int32(Arg(A, 0, 1));
	S.Reflex = int32(Arg(A, 1, 1));
	S.Apply(W);
}));
static FAutoConsoleCommandWithWorldAndArgs CQuality(TEXT("tc.quality"), TEXT("tc.quality <0 low .. 4 cinematic>"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W) { UTCSettings& S = UTCSettings::Get(); S.Quality = int32(Arg(A, 0, 3)); S.Apply(W); }));
static FAutoConsoleCommandWithWorldAndArgs CVSync(TEXT("tc.vsync"), TEXT("tc.vsync <0|1>"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W) { UTCSettings& S = UTCSettings::Get(); S.bVSync = Arg(A, 0, 1) > 0; S.Apply(W); }));
static FAutoConsoleCommandWithWorldAndArgs CPicture(TEXT("tc.picture"), TEXT("log how the picture is made"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	UE_LOG(LogTC, Display, TEXT("TCTEST picture %s: %s | can: DLSS %d, Ray Reconstruction %d, Frame Generation %d up to %dx, Reflex %d (0 = yes), V-Sync %d"), A.Num() ? *A[0] : TEXT(""), *TCPictureLine(), int32(TCNv::Dlss()), int32(TCNv::RayRec()), int32(TCNv::FrameGen()), TCNv::MaxFactor(), int32(TCNv::Reflex()), TCNv::VSyncOk());
}));
static FAutoConsoleCommandWithWorldAndArgs CTurn(TEXT("tc.turn"), TEXT("tc.turn <degrees per second> <seconds>: look around at an even pace"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	TWeakObjectPtr<APlayerController> PC = W->GetFirstPlayerController();
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([PC, V = Arg(A, 0, 60), Left = Arg(A, 1, 2)](float Dt) mutable
	{
		if (!PC.IsValid() || Left <= 0.f) return false;
		Left -= Dt;
		PC->SetControlRotation(PC->GetControlRotation() + FRotator(0, V * Dt, 0));
		return true;
	}));
}));
static FAutoConsoleCommandWithWorldAndArgs CPile(TEXT("tc.leavepile"), TEXT("tc.leavepile <0|1>: do not work off waiting frames"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W) { TCNv::bLeavePile = Arg(A, 0, 1) > 0; }));
static FAutoConsoleCommandWithWorldAndArgs CHitch(TEXT("tc.hitch"), TEXT("tc.hitch <ms>: hold the game up once"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W) { FPlatformProcess::Sleep(Arg(A, 0, 200) / 1000.f); }));
static FAutoConsoleCommandWithWorldAndArgs CDelay(TEXT("tc.delay"), TEXT("tc.delay <name> <seconds>: log delay, drawn and shown frames four times a second"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([N = A.Num() ? A[0] : FString(), Left = Arg(A, 1, 3), T = 0.f](float Dt) mutable
	{
		extern ENGINE_API float GAverageFPS;
		T += .25f;
		const TCNv::FNow Q = TCNv::Now();
		UE_LOG(LogTC, Display, TEXT("TCTEST delay %s %.2f s: %.0f ms, %.0f drawn, %.1fx"), *N, T, Q.LatencyMs, GAverageFPS, Q.Factor);
		return T < Left;
	}), .25f);
}));
static FAutoConsoleCommandWithWorldAndArgs CFocus(TEXT("tc.focus"), TEXT("tc.focus <0|1>: act as if the window were in front (frames are only generated then)"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	if (Arg(A, 0, 1) > 0) FApp::SetHasFocusFunction([] { return true; });
	else FApp::SetHasFocusFunction(nullptr);
}));
static FAutoConsoleCommandWithWorldAndArgs CStats(TEXT("tc.stats"), TEXT("tc.stats <0|1> [1 number the frames]: the F3 display"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W) { GTCNumberFrames = Arg(A, 1, 0) > 0; if (ATCPlayerController* C = Cast<ATCPlayerController>(W->GetFirstPlayerController())) C->bStats = Arg(A, 0, 1) > 0; }));

static ATCCharacter* MeOf(UWorld* W) { APlayerController* PC = W ? W->GetFirstPlayerController() : nullptr; return PC ? Cast<ATCCharacter>(PC->GetPawn()) : nullptr; }

static FAutoConsoleCommandWithWorldAndArgs CTp(TEXT("tc.tp"), TEXT("tc.tp <x> <y> <z|-1 ground> [yaw] [pitch]"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	if (ATCCharacter* C = MeOf(W))
	{
		FVector P(Arg(A, 0, 0), Arg(A, 1, 0), Arg(A, 2, -1));
		if (P.Z == -1) P.Z = UTCTerrain::Get(W)->Height(P.X, P.Y) + 95;
		if (!C->HasAuthority()) C->ServerTestMove(P);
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
static FAutoConsoleCommandWithWorldAndArgs CFresh(TEXT("tc.fresh"), TEXT("tc.fresh <slot>: saves the world as if no Director had ever been there"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W) { const bool b = UTCSaveGame::Store(W, A.Num() ? A[0] : TEXT("Fresh"), true); UE_LOG(LogTC, Display, TEXT("TCTEST fresh %d"), b); }));
static FAutoConsoleCommandWithWorldAndArgs CAway(TEXT("tc.away"), TEXT("tc.away <hours>: the world goes on while nobody plays"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W) { NewObject<UTCSaveGame>()->Away(W, Arg(A, 0, 8)); }));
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
static FAutoConsoleCommandWithWorldAndArgs CProbe(TEXT("tc.probe"), TEXT("tc.probe <x> <y> <z> [office] in office space: what is below this point, per channel"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCGameState* G = GSOf(W);
	if (!G || !G->HQ()) return;
	const FVector P = (G->Offices.IsValidIndex(int32(Arg(A, 3, 0))) ? G->Offices[int32(Arg(A, 3, 0))].Get() : G->HQ())->ToWorld(FVector(Arg(A, 0, 0), Arg(A, 1, 0), Arg(A, 2, 100)));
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
	int32 Shut = 0;
	for (const FTCRoom& R : O->Rooms)
	{
		bool bIn = R.Type == ETCRoom::Stairs;
		for (int32 y = 0; y < R.H * 4 && !bIn; ++y) for (int32 x = 0; x < R.W * 4 && !bIn; ++x)
		{
			const FVector E = O->ToWorld(FVector(R.X * 400.0 + 50 + x * 100, R.Y * 400.0 + 50 + y * 100, R.Floor * 440.0));
			FNavLocation At;
			if (!Nav->ProjectPointToNavigation(E, At, FVector(30, 30, 40))) continue;
			UNavigationPath* P = UNavigationSystemV1::FindPathToLocationSynchronously(W, S, At.Location);
			bIn = P && P->PathPoints.Num() && FVector::Dist(P->PathPoints.Last(), At.Location) < 60;
		}
		if (!bIn) { ++Shut; UE_LOG(LogTC, Display, TEXT("TCTEST ROOM SHUT: %s floor %d at %d %d, %d x %d in office %d"), TC::RoomName(R.Type), R.Floor, R.X, R.Y, R.W, R.H, Oi); }
	}
	UE_LOG(LogTC, Display, TEXT("TCTEST rooms %d of %d cannot be entered in office %d"), Shut, O->Rooms.Num(), Oi);
	for (const auto& B : Bad) UE_LOG(LogTC, Display, TEXT("TCTEST   %s: %d"), *B.Key, B.Value);
}));
static FAutoConsoleCommandWithWorldAndArgs CNavI(TEXT("tc.navinfo"), TEXT("what the walking mesh was made with"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	for (TActorIterator<ARecastNavMesh> It(W); It; ++It)
	{
		int32 Tiles = 0, Polys = 0, Most = 0;
		TMap<FIntPoint, int32> At;
		TArray<FNavTileRef> All;
		It->GetAllNavMeshTiles(All);
		for (const FNavTileRef Ref : All)
		{
			int32 X = 0, Y = 0, L = 0;
			if (!It->GetNavMeshTileXY(Ref, X, Y, L)) continue;
			++Tiles;
			Most = FMath::Max(Most, ++At.FindOrAdd(FIntPoint(X, Y)));
			TArray<FNavPoly> P;
			It->GetPolysInTile(Ref, P);
			Polys += P.Num();
		}
		UE_LOG(LogTC, Display, TEXT("TCTEST nav %s: tile %.0f, cell %.0f x %.0f, layers cut by %d, regions by %d, climb %.0f, radius %.0f, height %.0f | %d pieces in %d tiles, at most %d on top of each other, %d polygons"), *It->GetName(), It->TileSizeUU,
			It->GetCellSize(ENavigationDataResolution::Default), It->GetCellHeight(ENavigationDataResolution::Default), int32(It->LayerPartitioning), int32(It->RegionPartitioning), It->GetAgentMaxStepHeight(ENavigationDataResolution::Default), It->AgentRadius, It->AgentHeight, Tiles, At.Num(), Most, Polys);
	}
}));
static FAutoConsoleCommandWithWorldAndArgs CNavP(TEXT("tc.navpic"), TEXT("tc.navpic [office] [name]: draws the walking mesh of every floor into Saved/Shots. Green = can be reached from the front door, red = cannot, grey = what stands there, blue = borders of the tiles"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCGameState* G = GSOf(W);
	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(W);
	const int32 Oi = int32(Arg(A, 0, 0));
	const ARecastNavMesh* M = nullptr;
	for (TActorIterator<ARecastNavMesh> It(W); It; ++It) M = *It;
	if (!G || !Nav || !M || !G->Offices.IsValidIndex(Oi)) return;
	const ATCOffice* O = G->Offices[Oi];
	TSet<NavNodeRef> Seen;
	TArray<NavNodeRef> Open;
	FNavLocation S;
	if (Nav->ProjectPointToNavigation(O->ToWorld((O->Plan.Entrances.Num() ? O->Plan.Entrances[0] : FVector(0, 2000, 0)) + FVector(0, 0, 10)), S, FVector(60, 60, 60))) { Open.Add(S.NodeRef); Seen.Add(S.NodeRef); }
	while (Open.Num())
	{
		TArray<NavNodeRef> L;
		M->GetPolyNeighbors(Open.Pop(), L);
		for (const NavNodeRef Q : L) if (Q != INVALID_NAVNODEREF && !Seen.Contains(Q)) { Seen.Add(Q); Open.Add(Q); }
	}
	constexpr double Px = 10.0;
	const double X0 = O->Plan.Bounds.Min.X * 400.0 - 300, X1 = O->Plan.Bounds.Max.X * 400.0 + 300, Y0 = O->Plan.Bounds.Min.Y * 400.0 - 300, Y1 = O->Plan.Bounds.Max.Y * 400.0 + 500, T = M->GetTileSizeUU();
	const int32 Pw = int32((X1 - X0) / Px), Ph = int32((Y1 - Y0) / Px);
	for (int32 F = O->Plan.Lowest; F <= O->Plan.Highest; ++F)
	{
		TArray<FColor> C;
		C.SetNumUninitialized(Pw * Ph);
		int32 Good = 0, Bad = 0;
		for (int32 y = 0; y < Ph; ++y) for (int32 x = 0; x < Pw; ++x)
		{
			const FVector P = O->ToWorld(FVector(X0 + (x + .5) * Px, Y1 - (y + .5) * Px, F * 440.0));
			FHitResult H;
			const bool bHit = W->LineTraceSingleByChannel(H, P + FVector(0, 0, 190), P - FVector(0, 0, 30), ECC_Pawn, FCollisionQueryParams(SCENE_QUERY_STAT(NavPic), false));
			const double Up = bHit ? H.ImpactPoint.Z - P.Z : -30;
			const uint8 V = uint8(FMath::Clamp(30 + Up * 1.1, 12.0, 235.0));
			FColor Q(V, V, V);
			FNavLocation N;
			if (Nav->ProjectPointToNavigation(P, N, FVector(4, 4, 60)))
			{
				const bool bIn = Seen.Contains(N.NodeRef);
				const uint8 K = uint8(140 + (GetTypeHash(uint64(N.NodeRef)) * 37u) % 80);
				Q = bIn ? FColor(20, K, 60) : FColor(K + 30, 20, 30);
				++(bIn ? Good : Bad);
			}
			if (FMath::Floor(P.X / T) != FMath::Floor((P.X + Px) / T) || FMath::Floor(P.Y / T) != FMath::Floor((P.Y + Px) / T)) Q.B = 255;
			C[y * Pw + x] = Q;
		}
		TArray64<uint8> Png;
		FImageUtils::PNGCompressImageArray(Pw, Ph, C, Png);
		const FString Name = FString::Printf(TEXT("%sShots/nav_%s_%d_%d.png"), *FPaths::ProjectSavedDir(), A.IsValidIndex(1) ? *A[1] : TEXT("a"), Oi, F);
		FFileHelper::SaveArrayToFile(Png, *Name);
		UE_LOG(LogTC, Display, TEXT("TCTEST picture of office %d floor %d: %d x %d, %.1f m2 reached, %.1f m2 not"), Oi, F, Pw, Ph, Good * Px * Px * 1e-4, Bad * Px * Px * 1e-4);
	}
}));
static FAutoConsoleCommandWithWorldAndArgs CHintsOff(TEXT("tc.hints"), TEXT("tc.hints <0|1>: the hints at the bottom of the screen"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W) { UTCSettings::Get().bHints = Arg(A, 0, 1) > 0; }));
static FAutoConsoleCommandWithWorldAndArgs CFps(TEXT("tc.fps"), TEXT("tc.fps <0|1>: the FPS counter of the settings"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W) { UTCSettings::Get().bShowFps = Arg(A, 0, 1) > 0; UE_LOG(LogTC, Display, TEXT("TCTEST fps line: %s"), *TCFpsLine()); }));
extern bool GTCSafe;
static FAutoConsoleCommandWithWorldAndArgs CSafe(TEXT("tc.safe"), TEXT("tc.safe <0|1>: nothing hurts the players"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W) { GTCSafe = Arg(A, 0, 1) > 0; }));
static FAutoConsoleCommandWithWorldAndArgs CNavT(TEXT("tc.navtime"), TEXT("report how long the walking mesh takes from now on until it is finished"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	const double From = FPlatformTime::Seconds();
	TWeakObjectPtr<UWorld> Wp = W;
	TSharedRef<TPair<double, int32>> Seen = MakeShared<TPair<double, int32>>(0.0, 0);
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([From, Wp, Seen](float)
	{
		UNavigationSystemV1* Nav = Wp.IsValid() ? FNavigationSystem::GetCurrent<UNavigationSystemV1>(Wp.Get()) : nullptr;
		if (!Nav) return false;
		const double Now = FPlatformTime::Seconds();
		const int32 Left = Nav->GetNumRemainingBuildTasks();
		if (Left > 0) { Seen->Key = Now; Seen->Value = FMath::Max(Seen->Value, Left); }
		if (Seen->Value > 0 ? Now - Seen->Key < 1.6 : Now - From < 6) return true;
		UE_LOG(LogTC, Display, TEXT("TCTEST walking mesh: %.2f s until finished, at most %d pieces waiting"), Seen->Value ? Seen->Key - From : 0.0, Seen->Value);
		return false;
	}));
}));
static FAutoConsoleCommandWithWorldAndArgs CHost(TEXT("tc.host"), TEXT("tc.host <0|1> [slot]: start a world from the menu, 1 = LAN"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	if (UTCGameInstance* G = UTCGameInstance::Get(W)) { G->LoadSlot = A.IsValidIndex(1) ? A[1] : FString(); G->SaveSlot = A.IsValidIndex(1) ? A[1] : FString(TEXT("Test")); G->WorldName = TEXT("Test world"); G->StartWorld(Arg(A, 0, 1) > 0); }
}));
static FAutoConsoleCommandWithWorldAndArgs CFind(TEXT("tc.find"), TEXT("search LAN games"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W) { if (UTCGameInstance* G = UTCGameInstance::Get(W)) G->FindGames(); }));
static FAutoConsoleCommandWithWorldAndArgs CJoin(TEXT("tc.join"), TEXT("tc.join <index | address> [password]"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	UTCGameInstance* G = UTCGameInstance::Get(W);
	if (!G) return;
	for (const FTCServerRow& Q : G->Found) UE_LOG(LogTC, Display, TEXT("TCTEST found game '%s' host %s day %d players %d/%d ping %d"), *Q.Name, *Q.Host, Q.Day, Q.Players, Q.MaxPlayers, Q.Ping);
	if (A.Num() && (A[0].Contains(TEXT(".")) || A[0].Contains(TEXT(":")))) G->JoinIp(A[0], A.IsValidIndex(1) ? A[1] : FString()); else G->JoinFound(int32(Arg(A, 0, 0)));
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
static FAutoConsoleCommandWithWorldAndArgs CMix(TEXT("tc.mix"), TEXT("tc.mix <rooms> [seed] [office]: rooms of every kind and size, underground and beside the building, and some cleared again"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCGameState* G = GSOf(W);
	const int32 At = int32(Arg(A, 2, 0));
	ATCOffice* O = G && G->Offices.IsValidIndex(At) ? G->Offices[At] : nullptr;
	if (!O) return;
	const bool bOwn = G->Rules.bCreative;
	G->Rules.bCreative = true;                                             // every kind of room
	FRandomStream Rs(int32(Arg(A, 1, 1)) * 131 + 7);
	const TArray<FTCRoomDef>& Defs = TCCat::Rooms();
	FString Why, Kinds;
	int32 N = 0, Out = 0, Gone = 0;
	for (int32 i = 0; i < 4000 && N < int32(Arg(A, 0, 10)); ++i)
	{
		const FTCRoomDef& D = Defs[Rs.RandRange(0, Defs.Num() - 1)];
		if (!D.bBuildable) continue;
		FTCRoom R;
		if (i % 3 == 0)
		{
			// one of the shell outside, wherever it fits
			R.Type = D.Type; R.Floor = int8(Rs.RandRange(0, 1)); R.X = int16(Rs.RandRange(-14, 12)); R.Y = int16(Rs.RandRange(-11, 10)); R.W = uint8(D.MinW + Rs.RandRange(0, 2)); R.H = uint8(D.MinH + Rs.RandRange(0, 2));
			if (!TCPlan::CanPlace(O->Rooms, R, true, Why)) continue;
			++Out;
		}
		else if (D.Type == ETCRoom::Garage || !O->AutoPlace(D.Type, D.MinW + Rs.RandRange(0, 2), D.MinH + Rs.RandRange(0, 1), R)) continue;
		if (!O->AddRoom(R, true, Why)) { Out -= R.Floor >= 0; continue; }
		++N;
		Kinds += FString::Printf(TEXT("%s %dx%d, "), TC::RoomName(R.Type), R.W, R.H);
		if (N % 5 == 0) Gone += O->RemoveRoom(O->Rooms[Rs.RandRange(0, O->Rooms.Num() - 1)].Id, Why);
	}
	G->Rules.bCreative = bOwn;
	UE_LOG(LogTC, Display, TEXT("TCTEST mixed %d rooms, %d of them above ground, %d cleared: %d rooms now | %s"), N, Out, Gone, O->Rooms.Num(), *Kinds);
}));
static FAutoConsoleCommandWithWorldAndArgs CGrow(TEXT("tc.grow"), TEXT("tc.grow <rooms>: what the managers build underground in the course of weeks, all at once"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCGameState* G = GSOf(W);
	ATCOffice* O = G ? G->HQ() : nullptr;
	if (!O) return;
	const struct { ETCRoom T; int32 W, H; } K[] = {{ETCRoom::Recreation, 4, 3}, {ETCRoom::Dormitory, 4, 3}, {ETCRoom::Dormitory, 4, 3}, {ETCRoom::Lab, 4, 3}, {ETCRoom::Storage, 4, 2}, {ETCRoom::Dormitory, 4, 3}, {ETCRoom::Lab, 4, 3}, {ETCRoom::Recreation, 4, 3}, {ETCRoom::Dormitory, 4, 3}, {ETCRoom::Lab, 4, 3}};
	FString Why;
	const double T0 = FPlatformTime::Seconds();
	int32 N = 0, Halls = 0, Levels = 0;
	for (int32 Guard = 0; N < int32(Arg(A, 0, 10)) && Guard < 400; ++Guard)
	{
		FTCRoom R;
		const auto& Q = K[N % UE_ARRAY_COUNT(K)];
		if (O->AutoPlace(Q.T, Q.W, Q.H, R)) N += O->AddRoom(R, true, Why);
		else if (O->AutoPlace(ETCRoom::Corridor, 1, 4, R)) Halls += O->AddRoom(R, true, Why);
		else Levels += O->DigFloor(true, Why);
	}
	UE_LOG(LogTC, Display, TEXT("TCTEST grown by %d rooms, %d corridors, %d levels: %d rooms now, lowest level %d, %.0f ms each %s"), N, Halls, Levels, O->Rooms.Num(), TCPlan::Lowest(O->Rooms), (FPlatformTime::Seconds() - T0) * 1000.0 / FMath::Max(1, N + Halls), *Why);
}));
static FAutoConsoleCommandWithWorldAndArgs CGrowTest(TEXT("tc.growtest"), TEXT("tc.growtest <offices> [type 0-4] [specialty] [1: the fixed plan] [changes]: adds and clears rooms at random, on paper, and checks after every change that nothing got shut off"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCGameState* G = GSOf(W);
	ATCOffice* O = G ? G->HQ() : nullptr;
	if (!O) return;
	const TArray<FTCRoom> OwnRooms = O->Rooms;
	const int32 OwnLayout = O->Layout, Offices = int32(Arg(A, 0, 10)), Changes = int32(Arg(A, 4, 40)), Seed = TCPlan::FurnishSeed(O->Index);
	const ETCOfficeType OwnType = O->Type, T = ETCOfficeType(FMath::Clamp(int32(Arg(A, 1, 0)), 0, 4));
	const bool bOwn = G->Rules.bCreative;
	const FString Spec = A.IsValidIndex(2) ? A[2] : FString(TEXT("Command"));
	const TArray<FTCRoomDef>& Defs = TCCat::Rooms();
	G->Rules.bCreative = true;                                             // every kind of room
	O->Type = T;
	int32 Added[3] = {0}, Cleared = 0, Refused = 0, Dug = 0, Broken = 0, Lost = 0, Places = 0, Shut = 0, All = 0, Shown = 0, Differ = 0, Sites = 0, Seats = 0, Denied = 0;
	double Longest = 0, Sum = 0, Mending = 0;
	for (int32 k = 1; k <= Offices; ++k)
	{
		FRandomStream Rs(k * 7919 + 5);
		O->Layout = Arg(A, 3, 0) > 0 ? 0 : k * 317 % 999983 + 1;
		O->Rooms = TCPlan::Initial(T, Spec, 1, O->Layout);
		const double T1 = FPlatformTime::Seconds();
		TCPlan::Mend(O->Rooms, Seed, T, O->Layout);
		Mending += FPlatformTime::Seconds() - T1;
		for (int32 F = -1; F < 2; ++F) Seats += TCPlan::Walk(O->Rooms, F, Seed, T, O->Layout).Lost;
		for (int32 Step = 0; Step < Changes; ++Step)
		{
			const TArray<FTCRoom> Before = O->Rooms;
			const int32 What = Rs.RandRange(0, 9);
			int32 F = 99;
			FString Why, Did;
			const double T0 = FPlatformTime::Seconds();
			if (What < 4)                                                      // the managers
			{
				const FTCRoomDef& D = Defs[Rs.RandRange(0, Defs.Num() - 1)];
				FTCRoom R;
				if (!D.bBuildable || D.Type == ETCRoom::Garage) continue;
				if (!O->AutoPlace(D.Type, D.MinW + Rs.RandRange(0, 2), D.MinH + Rs.RandRange(0, 1), R) && !O->AutoPlace(ETCRoom::Corridor, 1, 4, R)) { Dug += O->DigFloor(true, Why); continue; }
				if (O->AddRoom(R, true, Why)) { F = R.Floor; ++Added[0]; Did = FString::Printf(TEXT("managers: %s %dx%d at %d %d %d"), TC::RoomName(R.Type), R.W, R.H, R.X, R.Y, R.Floor); }
			}
			else if (What < 8)                                                 // a Director, wherever it fits
			{
				for (int32 Try = 0; Try < 400 && F == 99; ++Try)
				{
					const FTCRoomDef& D = Defs[Rs.RandRange(0, Defs.Num() - 1)];
					FTCRoom R;
					R.Type = D.Type; R.Floor = int8(Rs.RandRange(TCPlan::Lowest(O->Rooms), 1)); R.X = int16(Rs.RandRange(-16, 14)); R.Y = int16(Rs.RandRange(-12, 11));
					const bool bTurn = Rs.RandRange(0, 1) > 0;
					R.W = uint8((bTurn ? D.MinH : D.MinW) + Rs.RandRange(0, 3)); R.H = uint8((bTurn ? D.MinW : D.MinH) + Rs.RandRange(0, 3));
					if (!TCPlan::CanPlace(O->Rooms, R, true, Why)) continue;
					const double T2 = FPlatformTime::Seconds();
					if (!O->AddRoom(R, true, Why)) { ++Denied; if (++Shown <= 400) UE_LOG(LogTC, Display, TEXT("TCTEST denied, office %d step %d: %s %dx%d at %d %d %d, %.0f ms"), k, Step, TC::RoomName(R.Type), R.W, R.H, R.X, R.Y, R.Floor, (FPlatformTime::Seconds() - T2) * 1000.0); continue; }
					F = R.Floor; ++Added[F < 0 ? 1 : 2];
					Did = FString::Printf(TEXT("Director: %s %dx%d at %d %d %d"), TC::RoomName(R.Type), R.W, R.H, R.X, R.Y, R.Floor);
				}
			}
			else
			{
				const FTCRoom Q = O->Rooms[Rs.RandRange(0, O->Rooms.Num() - 1)];
				if (Q.Type == ETCRoom::Stairs || Q.Type == ETCRoom::Lobby || (Q.Floor >= 0 && Q.Type == ETCRoom::Corridor)) continue;
				if (O->RemoveRoom(Q.Id, Why)) { F = Q.Floor; ++Cleared; Did = FString::Printf(TEXT("cleared: %s %dx%d at %d %d %d"), TC::RoomName(Q.Type), Q.W, Q.H, Q.X, Q.Y, Q.Floor); } else ++Refused;
			}
			const double Took = FPlatformTime::Seconds() - T0;
			Longest = FMath::Max(Longest, Took); Sum += Took;
			if (F == 99) continue;
			const TArray<int32> Was = TCPlan::Walk(Before, F, Seed, T, O->Layout).Hurt;
			FString Bad;
			const FTCPlanReport After = TCPlan::Walk(O->Rooms, F, Seed, T, O->Layout);
			for (int32 Id : After.Hurt) if (!Was.Contains(Id)) if (const FTCRoom* Q = O->Rooms.FindByPredicate([Id](const FTCRoom& X) { return X.Id == Id; })) Bad += FString::Printf(TEXT(" %s %dx%d at %d %d;"), TC::RoomName(Q->Type), Q->W, Q->H, Q->X, Q->Y);
			// the same while the room is still being built
			if (Did.StartsWith(TEXT("managers")) || Did.StartsWith(TEXT("Director")))
			{
				TArray<FTCRoom> Site = O->Rooms;
				Site.Last().Built = .01f;
				const FTCPlanReport Half = TCPlan::Walk(Site, F, Seed, T, O->Layout, true);
				for (int32 Id : Half.Hurt) if (!Was.Contains(Id))
				{
					++Sites;
					if (++Shown <= 400) UE_LOG(LogTC, Display, TEXT("TCTEST site, office %d step %d, %s (%s)"), k, Step, *Did, *FString::Join(Half.Notes, TEXT(", ")));
					break;
				}
			}
			if (Bad.IsEmpty()) continue;
			++Broken;
			if (++Shown <= 400) UE_LOG(LogTC, Display, TEXT("TCTEST office %d step %d, %s -> not reachable any more:%s (%s)"), k, Step, *Did, *Bad, *FString::Join(After.Notes, TEXT(", ")));
		}
		// the whole building at the end
		int32 Top = 0;
		for (const FTCRoom& Q : O->Rooms) { Top = FMath::Max(Top, int32(Q.Floor)); All += Q.Type != ETCRoom::Stairs; }
		int32 Above = 0;
		for (int32 F = TCPlan::Lowest(O->Rooms); F <= Top; ++F) { const FTCPlanReport Rep = TCPlan::Walk(O->Rooms, F, Seed, T, O->Layout); Lost += Rep.Lost; Places += Rep.Places; if (F >= 0) Above += Rep.Lost; }
		FTCLayout L;
		FTCPlanReport Rep;
		TCPlan::Build(O->Rooms, {}, Seed, T, false, L, O->Layout, &Rep);
		Shut += Rep.Shut;
		Differ += Rep.Lost != Above;                                       // one floor alone has to look the same as in the whole building
	}
	const FString Result = FString::Printf(TEXT("growtest %d offices of type %d: %d rooms by managers, %d underground and %d above by Directors, %d denied, %d cleared, %d refused, %d levels dug | %d changes shut something off, %d while building | %d places lost at the start, %.0f ms to mend | at the end %d rooms, %d shut, %d of %d places lost, %d differ | %.0f ms per change, at most %.0f ms"), Offices, int32(T), Added[0], Added[1], Added[2], Denied, Cleared, Refused, Dug, Broken, Sites, Seats, Mending * 1000.0 / FMath::Max(1, Offices), All, Shut, Lost, Places, Differ, Sum * 1000.0 / FMath::Max(1, Offices * Changes), Longest * 1000.0);
	UE_LOG(LogTC, Display, TEXT("TCTEST %s"), *Result);
	FFileHelper::SaveStringToFile(Result, *(FPaths::ProjectSavedDir() / TEXT("Shots/growtest.txt")));   // the finished game keeps no log
	O->Rooms = OwnRooms; O->Layout = OwnLayout; O->Type = OwnType; G->Rules.bCreative = bOwn;
}));
/** A floor drawn with letters: lower case halls, capital rooms, one letter per kind, numbers would not fit. */
static void DrawPlan(const TArray<FTCRoom>& Rooms, const FTCLayout& L, int32 Floor, TArray<FString>& Out)
{
	static const TCHAR K[] = TEXT("..=#OMCLHKBDAST WRvXcyPUbZNG");
	const FIntRect& B = L.Bounds;
	for (int32 y = B.Min.Y; y < B.Max.Y; ++y)
	{
		FString Up, Mid;
		for (int32 x = B.Min.X; x < B.Max.X; ++x)
		{
			const FTCRoom* R = Rooms.FindByPredicate([&](const FTCRoom& Q) { return Q.Floor == Floor && Q.Contains(x, y); });
			auto Same = [&](int32 X, int32 Y) { return R && R->Contains(X, Y); };
			const bool bUp = Same(x, y - 1), bUpWay = L.Ways.Contains(TCPlan::Edge(Floor, x, y - 1, 1)), bLeft = Same(x - 1, y), bLeftWay = L.Ways.Contains(TCPlan::Edge(Floor, x - 1, y, 0));
			Up += FString(TEXT("+")) + (bUp ? TEXT("  ") : bUpWay ? TEXT("''") : TEXT("--"));
			const TCHAR* N = !R ? TEXT("??") : R->Type == ETCRoom::Corridor ? TEXT("  ") : R->Type == ETCRoom::Lobby ? TEXT("::") : R->Type == ETCRoom::Stairs ? TEXT("##") : nullptr;
			FString Name = N ? FString(N) : FString(TC::RoomName(R->Type)).Left(2);
			if (!N && !(R->X == x && R->Y == y)) Name = TEXT("  ");
			Mid += (bLeft ? TEXT(" ") : bLeftWay ? TEXT(":") : TEXT("|")) + Name;
		}
		Out.Add(Up + TEXT("+"));
		Out.Add(Mid + TEXT("|"));
	}
}

static FAutoConsoleCommandWithWorldAndArgs CRooms(TEXT("tc.rooms"), TEXT("tc.rooms <floor> [office]: rooms, doors and whether each room can be entered"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCGameState* G = GSOf(W);
	if (!G || !G->HQ()) return;
	const int32 Oi = int32(Arg(A, 1, 0));
	const ATCOffice* O = G->Offices.IsValidIndex(Oi) ? G->Offices[Oi].Get() : G->HQ();
	const int32 F = int32(Arg(A, 0, -1));
	const FVector S = O->ToWorld((A.IsValidIndex(1) && O->Plan.Entrances.Num() ? O->Plan.Entrances[0] : FVector(600, 200, F * 440)) + FVector(0, 0, 10));
	{ TArray<FString> D; DrawPlan(O->Rooms, O->Plan, F, D); for (int32 k = 0; k < D.Num(); ++k) UE_LOG(LogTC, Display, TEXT("TCPLAN %d.%d.%02d %s"), O->Index, F, k, *D[k]); }
	auto Way = [&](const FVector& L) { UNavigationPath* P = UNavigationSystemV1::FindPathToLocationSynchronously(W, S, O->ToWorld(L)); const FVector E = P && P->PathPoints.Num() ? O->ToLocal(P->PathPoints.Last()) : FVector::ZeroVector; return FString::Printf(TEXT("%s (ends %.0f %.0f %.0f)"), P && P->IsValid() && !P->IsPartial() ? TEXT("ok") : TEXT("NO"), E.X, E.Y, E.Z); };
	for (const FTCRoom& R : O->Rooms) if (R.Floor == F) UE_LOG(LogTC, Display, TEXT("TCTEST room %d %s x %d y %d w %d h %d: %s"), R.Id, TC::RoomName(R.Type), R.X, R.Y, R.W, R.H, *Way(TCPlan::CellCenter(F, R.X, R.Y)));
	for (const FTCDoorDef& D : O->Plan.Doors) if (D.Floor == F) UE_LOG(LogTC, Display, TEXT("TCTEST door room %d at %.0f %.0f %.0f yaw %.0f: %s"), D.Room, D.P.X, D.P.Y, D.P.Z, D.Yaw, *Way(D.P));
}));
static FAutoConsoleCommandWithWorldAndArgs CNav(TEXT("tc.nav"), TEXT("tc.nav <x> <y> <z> [office]: navigation around an office-local point and what shapes it"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCGameState* G = GSOf(W);
	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(W);
	if (!G || !G->HQ() || !Nav) return;
	const int32 Oi = int32(Arg(A, 3, 0));
	const ATCOffice* O = G->Offices.IsValidIndex(Oi) ? G->Offices[Oi].Get() : G->HQ();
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
static FAutoConsoleCommandWithWorldAndArgs CNavB(TEXT("tc.navbuild"), TEXT("tc.navbuild [office] [half size]: rebuild navigation around an office"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCGameState* G = GSOf(W);
	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(W);
	const int32 Oi = int32(Arg(A, 0, 0));
	const float K = Arg(A, 1, 6000);
	if (G && Nav && G->Offices.IsValidIndex(Oi)) Nav->AddDirtyArea(FBox::BuildAABB(G->Offices[Oi]->GetActorLocation(), FVector(K, K, FMath::Min(K, 4000.f))), ENavigationDirtyFlag::All, TEXT("test"));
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
/** The flattest lane far from every guard: nobody else may do the killing. */
static FVector2D RangeSite(UWorld* World)
{
	FVector2D Site(0, 4700);
	const UTCTerrain* Ter = UTCTerrain::Get(World);
	if (!Ter) return Site;
	double Best = 1e18;
	for (double Q = 40000; Q < 90000; Q += 5000)
	{
		for (int32 a = 0; a < 36; ++a)
		{
			const FVector2D P(FMath::Cos(a * PI / 18) * Q, FMath::Sin(a * PI / 18) * Q);
			const double H0 = Ter->Height(P.X, P.Y);
			double Worst = 0;
			for (int32 k = 1; k < 24; ++k) Worst = FMath::Max(Worst, FMath::Abs(Ter->Height(P.X, P.Y + k * 550.0) - H0));
			if (Worst < Best) { Best = Worst; Site = P; }
		}
	}
	UE_LOG(LogTC, Display, TEXT("TCTEST range at %.0f %.0f, height changes %.0f cm along the lane"), Site.X, Site.Y, Best);
	return Site;
}
static FAutoConsoleCommandWithWorldAndArgs CRange(TEXT("tc.range"), TEXT("tc.range <weapon id|all>: fire every weapon at targets and report what it does"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* World)
{
	TSharedRef<FTCRange> R = MakeShared<FTCRange>();
	const TArray<FTCWeaponDef>& L = TCCat::Weapons();
	if (A.Num() && A[0] != TEXT("all")) R->Only = R->At = L.IndexOfByPredicate([&](const FTCWeaponDef& D) { return D.Id == FName(*A[0]); });
	if (R->At < 0) return;
	R->Site = RangeSite(World);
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
			const FVector Eye = C->ViewMode() == 1 ? C->AimFrom() : C->GetPawnViewLocation();                // through the crosshair, like a player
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
static FAutoConsoleCommandWithWorldAndArgs CView(TEXT("tc.view"), TEXT("tc.view <0 eyes|1 behind|2 front>: without saving it"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W) { UTCSettings::Get().View = int32(Arg(A, 0, 0)); }));
static FAutoConsoleCommandWithWorldAndArgs CFly(TEXT("tc.fly"), TEXT("tc.fly <0|1> [lift -1..1] [forward]: fly like a player in a sandbox world"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCCharacter* C = MeOf(W);
	ATCGameState* G = GSOf(W);
	if (!C || !G) return;
	if (A.Num()) C->SetFly(Arg(A, 0, 0) > 0);
	C->bForceLift = Arg(A, 1, 0) != 0;
	C->FlyLift = Arg(A, 1, 0);
	const FVector P = C->GetActorLocation();
	UE_LOG(LogTC, Display, TEXT("TCTEST fly %d allowed %d mode %d at %.0f %.0f, %.1f m up, speed %.0f, note '%s'"), C->bFly, C->CanFly(), int32(C->GetCharacterMovement()->MovementMode), P.X, P.Y, (P.Z - UTCTerrain::Get(W)->Height(P.X, P.Y)) / 100, C->GetVelocity().Size(), *C->Note);
}));
static FAutoConsoleCommandWithWorldAndArgs CSandbox(TEXT("tc.sandbox"), TEXT("tc.sandbox <0|1>"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W) { if (ATCGameState* G = GSOf(W)) G->Rules.bCreative = Arg(A, 0, 1) > 0; }));
static FAutoConsoleCommandWithWorldAndArgs CWalk(TEXT("tc.walk"), TEXT("tc.walk <forward> <right> [sprint]: keep walking, 0 0 stops"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W) { if (ATCCharacter* C = MeOf(W)) C->ForceMove = FVector(Arg(A, 0, 0), Arg(A, 1, 0), Arg(A, 2, 0)); }));
static FAutoConsoleCommandWithWorldAndArgs CPress(TEXT("tc.press"), TEXT("tc.press <key name> [seconds held]: a real key press"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	APlayerController* PC = W->GetFirstPlayerController();
	if (!PC || !A.Num()) return;
	const FKey K(*A[0]);
	PC->InputKey(FInputKeyEventArgs::CreateSimulated(K, IE_Pressed, 1.f));
	TWeakObjectPtr<APlayerController> P = PC;
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([P, K](float) { if (P.IsValid()) P->InputKey(FInputKeyEventArgs::CreateSimulated(K, IE_Released, 0.f)); return false; }), FMath::Max(.04f, Arg(A, 1, .05f)));
	const ATCCharacter* C = MeOf(W);
	UE_LOG(LogTC, Display, TEXT("TCTEST press %s (valid %d): view was %d, flying %d"), *K.ToString(), K.IsValid(), UTCSettings::Get().View, C && C->bFly);
}));
static FAutoConsoleCommandWithWorldAndArgs CUiKey(TEXT("tc.uikey"), TEXT("tc.uikey <key name>: a key press for the panel that is open, the way Windows sends it"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	if (!A.Num() || !FSlateApplication::IsInitialized()) return;
	const FKeyEvent E(FKey(*A[0]), FModifierKeysState(), 0, false, 0, 0);
	const bool b = FSlateApplication::Get().ProcessKeyDownEvent(E);
	FSlateApplication::Get().ProcessKeyUpEvent(E);
	const TSharedPtr<SWidget> F = FSlateApplication::Get().GetUserFocusedWidget(0);
	UE_LOG(LogTC, Display, TEXT("TCTEST uikey %s: %s, focus on %s"), *A[0], b ? TEXT("taken") : TEXT("nobody wanted it"), F ? *F->GetTypeAsString() : TEXT("nothing"));
}));
static FAutoConsoleCommandWithWorldAndArgs CShowV(TEXT("tc.viewstate"), TEXT("log view, flight and note"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W) { if (const ATCCharacter* C = MeOf(W)) UE_LOG(LogTC, Display, TEXT("TCTEST view %d shown %d flying %d mode %d, note '%s'"), UTCSettings::Get().View, C->ViewMode(), C->bFly, int32(C->GetCharacterMovement()->MovementMode), *C->Note); }));
static FAutoConsoleCommandWithWorldAndArgs CPlayers(TEXT("tc.players"), TEXT("where every Director is, as this computer sees it"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	for (TActorIterator<ATCCharacter> It(W); It; ++It)
	{
		const FVector P = It->GetActorLocation();
		UE_LOG(LogTC, Display, TEXT("TCTEST player %s%s at %.0f %.0f %.0f, %.1f m up, mode %d, flying %d, speed %.0f"), It->GetPlayerState() ? *It->GetPlayerState()->GetPlayerName() : TEXT("?"), It->IsLocallyControlled() ? TEXT(" (me)") : TEXT(""), P.X, P.Y, P.Z, (P.Z - UTCTerrain::Get(W)->Height(P.X, P.Y)) / 100, int32(It->GetCharacterMovement()->MovementMode), It->bFly, It->GetVelocity().Size());
	}
}));
static FAutoConsoleCommandWithWorldAndArgs CGun(TEXT("tc.gun"), TEXT("tc.gun <vehicle> [seat] [metres] [height]: fire a vehicle's guns at three Trollges through the crosshair of the current view"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* World)
{
	ATCCharacter* Me = MeOf(World);
	const UTCTerrain* Ter = UTCTerrain::Get(World);
	ATCGameState* Gs = GSOf(World);
	if (!A.Num() || !Me || !Ter || !Gs || !Gs->Trolls) return;
	const FVector2D S = RangeSite(World);
	const float Far = Arg(A, 2, 60), Up = Arg(A, 3, 0);
	const int32 Seat = int32(Arg(A, 1, 0));
	for (int32 i = Gs->Trolls->Trolls.Num() - 1; i >= 0; --i) if (FVector2D::Distance(FVector2D(FVector(Gs->Trolls->Trolls[i].P)), S) < 26000) Gs->Trolls->Remove(i);
	if (Me->Vehicle) Me->Vehicle->Leave(Me);
	for (TActorIterator<ATCVehicle> It(World); It; ++It) if (FVector2D::Distance(FVector2D(It->GetActorLocation()), S) < 9000) It->Destroy();
	ATCVehicle* V = ATCVehicle::Spawn(World, *A[0], Ter->Ground(S.X, S.Y, 10 + Up * 100), 90);
	if (!V) return;
	V->Enter(Me, 0);
	if (Seat > 0) Me->ServerSeat(int8(Seat));
	else if (V->GunsOf(0).Num() == 0 && V->Def->Guns.Num()) Me->ServerSeat(int8(V->Def->Guns[0].Seat));
	TSharedRef<FTCRange> R = MakeShared<FTCRange>();
	for (int32 i = 0; i < 3; ++i)
	{
		const int32 I = Gs->Trolls->Spawn(Ter->Ground(S.X + i * 160.f - 160.f, S.Y + Far * 100 + i * 90.f), ETCPhase::Docile);
		if (Gs->Trolls->Trolls.IsValidIndex(I)) R->Hp.Add(Gs->Trolls->Trolls[I].Id, Gs->Trolls->Trolls[I].Hp);
	}
	TWeakObjectPtr<UWorld> WW = World;
	const FString Name = A[0];
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([R, WW, Name, Far](float) -> bool
	{
		UWorld* W = WW.Get();
		ATCCharacter* C = W ? MeOf(W) : nullptr;
		ATCGameState* G = W ? GSOf(W) : nullptr;
		if (!C || !G || !G->Trolls || !C->GetController()) return false;
		R->T += W->GetDeltaSeconds();
		const FTCTroll* Best = nullptr;
		int32 Left = 0;
		for (const FTCTroll& T : G->Trolls->Trolls) if (R->Hp.Contains(T.Id) && T.Hp > 0) { ++Left; if (!Best) Best = &T; }
		if (Best) C->GetController()->SetControlRotation((G->Trolls->AimPoint(int32(Best - G->Trolls->Trolls.GetData())) - C->AimFrom()).Rotation());
		C->bForceFire = R->T > 2.f && Left > 0;
		for (const FTCTroll& T : G->Trolls->Trolls) if (float* H = R->Hp.Find(T.Id)) { if (T.Hp < *H) R->Damage += *H - T.Hp; *H = T.Hp; }
		if (R->Step == 1 && R->T > 3.f)
		{
			R->Step = 2;
			const TArray<int32> Gn = C->Vehicle ? C->Vehicle->GunsOf(C->Seat) : TArray<int32>();
			FTCTrollHit Th;
			const FVector M = Gn.Num() ? C->Vehicle->GunMuzzle(Gn[0]) : FVector::ZeroVector, L = C->LookPoint(90000.f);
			const bool bT = G->Trolls->RayCast(M, L + (L - M).GetSafeNormal() * 300.0, 14.f, Th);
			UE_LOG(LogTC, Display, TEXT("TCTEST gunstate %s: seat %d guns %d trigger %d wait %.2f ammo %.0f damage so far %.0f, muzzle %s look %s ray hits %d at %.0f"), *Name, int32(C->Seat), Gn.Num(), C->bForceFire, Gn.Num() ? C->Vehicle->GunWait(Gn[0]) : -1.f, G->HQ() ? G->HQ()->Stock[ETCRes::Ammo] : 0.f, R->Damage, *M.ToCompactString(), *L.ToCompactString(), bT, bT ? Th.Distance : 0.f);
		}
		if (Best && R->Step == 0 && R->T > 1.9f)
		{
			R->Step = 1;
			const FVector L = C->LookPoint(90000.f), T(Best->P);
			const FVector M = C->Vehicle && C->Vehicle->GunsOf(C->Seat).Num() ? C->Vehicle->GunMuzzle(C->Vehicle->GunsOf(C->Seat)[0]) : FVector::ZeroVector;
			FHitResult H;
			FCollisionQueryParams Q(SCENE_QUERY_STAT(TestGun), false, C);
			if (C->Vehicle) Q.AddIgnoredActor(C->Vehicle);
			const bool b = W->LineTraceSingleByChannel(H, M, L, TC::Shot, Q);
			UE_LOG(LogTC, Display, TEXT("TCTEST gunaim %s: crosshair rests %.0f cm from the target, muzzle %.0f cm away from it, in between %s at %.0f cm"), *Name, FMath::PointDistToSegment(L, T, T + FVector(0, 0, 200)), FVector::Dist(M, T), b ? *GetNameSafe(H.GetActor()) : TEXT("nothing"), b ? H.Distance : 0.f);
		}
		if (R->T < 8.f && Left > 0) return true;
		C->bForceFire = false;
		UE_LOG(LogTC, Display, TEXT("TCTEST gun %s seat %d view %d at %.0f m: %d of %d gone after %.1f s of fire, damage %.0f"), *Name, int32(C->Seat), C->ViewMode(), Far, R->Hp.Num() - Left, R->Hp.Num(), R->T - 2.f, R->Damage);
		return false;
	}));
}));
static FAutoConsoleCommandWithWorldAndArgs CDownMe(TEXT("tc.down"), TEXT("knock me down"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W) { if (ATCCharacter* C = MeOf(W)) C->GoDown(); }));
static FAutoConsoleCommandWithWorldAndArgs CDeaths(TEXT("tc.deaths"), TEXT("how low every fall ends: pelvis, head and feet in the last frame"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCCharacter* C = MeOf(W);
	const UTCClips* L = UTCClips::Get(W);
	if (!C || !L) return;
	const USkeleton* Sk = C->GetMesh()->GetSkeletalMeshAsset() ? C->GetMesh()->GetSkeletalMeshAsset()->GetSkeleton() : nullptr;
	if (!Sk) return;
	const FReferenceSkeleton& R = Sk->GetReferenceSkeleton();
	for (const TCHAR* N : {TEXT("Death_0"), TEXT("Death_1"), TEXT("Death_2"), TEXT("Death_3"), TEXT("Death_4"), TEXT("Death_5"), TEXT("Wounded"), TEXT("Sleep")})
	{
		const UAnimSequence* S = L->Find(N);
		if (!S) { UE_LOG(LogTC, Display, TEXT("TCTEST clip %s missing"), N); continue; }
		FString Out;
		for (double At : {.5, .9999})
		{
			Out += FString::Printf(TEXT(" | at %.2f s"), At * S->GetPlayLength());
			for (const TCHAR* B : {TEXT("pelvis"), TEXT("head"), TEXT("foot_l"), TEXT("foot_r"), TEXT("hand_r")})
			{
				int32 I = R.FindBoneIndex(B);
				FTransform T = FTransform::Identity;
				for (; I != INDEX_NONE; I = R.GetParentIndex(I)) { FTransform X; S->GetBoneTransform(X, FSkeletonPoseBoneIndex(I), FAnimExtractContext(At * S->GetPlayLength()), false); T = T * X; }
				const FVector P = T.GetLocation();
				Out += FString::Printf(TEXT(" %s (%.0f %.0f %.0f)"), B, P.X, P.Y, P.Z);
			}
		}
		UE_LOG(LogTC, Display, TEXT("TCTEST clip %s %.2f s%s"), N, S->GetPlayLength(), *Out);
	}
}));
static FAutoConsoleCommandWithWorldAndArgs CFell(TEXT("tc.fell"), TEXT("tc.fell [count] [test]: the nearest people drop dead in front of me"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCCharacter* C = MeOf(W);
	ATCGameState* G = GSOf(W);
	if (!C || !G) return;
	TArray<ATCNpc*> L;
	for (const auto& N : G->Npcs) if (N.IsValid() && !N->bDead && !N->Vehicle) L.Add(N.Get());
	L.Sort([&](const ATCNpc& X, const ATCNpc& Y) { return FVector::DistSquared(X.GetActorLocation(), C->GetActorLocation()) < FVector::DistSquared(Y.GetActorLocation(), C->GetActorLocation()); });
	for (int32 i = 0; i < FMath::Min(L.Num(), int32(Arg(A, 0, 1))); ++i)
	{
		FTCHit H;
		H.Damage = 9999.f;
		H.Direction = (L[i]->GetActorLocation() - C->GetActorLocation()).GetSafeNormal();
		L[i]->TCDamage(H);
		UE_LOG(LogTC, Display, TEXT("TCTEST fell %s dead %d at %.0f cm"), *L[i]->PersonName, L[i]->bDead, FVector::Dist(L[i]->GetActorLocation(), C->GetActorLocation()));
	}
}));

// ------------------------------------------------------------------ ropes
static FString EndText(const FTCRopeEnd& E)
{
	const ATCNpc* N = Cast<ATCNpc>(E.Actor);
	const ATCVehicle* V = Cast<ATCVehicle>(E.Actor);
	const ATCBuildable* O = Cast<ATCBuildable>(E.Actor);
	return E.Kind == ETCRopeEnd::World ? FString(TEXT("world")) : E.Kind == ETCRopeEnd::Hand ? FString(TEXT("hand")) : E.Kind == ETCRopeEnd::Troll ? FString::Printf(TEXT("troll %u"), E.Troll) : N ? N->PersonName + (N->bLimp ? TEXT(" [limp]") : TEXT("")) : V ? V->Id.ToString() : O ? O->Id.ToString() + (O->bLoose ? TEXT(" [loose]") : TEXT("")) : GetNameSafe(E.Actor);
}
static FAutoConsoleCommandWithWorldAndArgs CRopes(TEXT("tc.ropes"), TEXT("tc.ropes [label]: every rope, its ends, length and span"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	const ATCCharacter* C = MeOf(W);
	int32 i = 0;
	for (const ATCRope* R : ATCRope::All(W)) UE_LOG(LogTC, Display, TEXT("TCTEST ropes %s #%d %s - %s length %.0f span %.0f%s%s at %s and %s"), A.Num() ? *A[0] : TEXT(""), i++, *EndText(R->A), *EndText(R->B), R->Length, R->Span(), R->Tight() ? TEXT(" tight") : TEXT(""), R->CutKind == 2 ? TEXT(" SNAPPED") : R->CutKind ? TEXT(" cut") : TEXT(""), *R->Spot(0).ToCompactString(), *R->Spot(1).ToCompactString());
	if (A.Num() > 1) for (const ATCRope* R : ATCRope::All(W)) UE_LOG(LogTC, Display, TEXT("TCTEST line %s"), *R->LineInfo());
	if (C && A.Num() > 1)
	{
		const FVector F = C->AimFrom(), D = C->AimDir();
		FString S;
		for (ECollisionChannel Ch : {ECC_GameTraceChannel2, ECC_GameTraceChannel3})
		{
			FHitResult H;
			FCollisionQueryParams Q(SCENE_QUERY_STAT(TestAim), false, C);
			const bool b = W->LineTraceSingleByChannel(H, F, F + D * 9000.0, Ch, Q);
			const UStaticMeshComponent* K = Cast<UStaticMeshComponent>(H.GetComponent());
			S += FString::Printf(TEXT(" | %d %s %s"), b, *H.ImpactPoint.ToCompactString(), K ? *GetNameSafe(K->GetStaticMesh()) : *GetNameSafe(H.GetActor()));
		}
		UE_LOG(LogTC, Display, TEXT("TCTEST look '%s' %s from %s dir %s%s"), *C->RopeLook.Name, *C->RopeLook.P.ToCompactString(), *F.ToCompactString(), *D.ToCompactString(), *S);
	}
	if (!i) UE_LOG(LogTC, Display, TEXT("TCTEST ropes %s none, note '%s'"), A.Num() ? *A[0] : TEXT(""), C ? *C->Note : TEXT(""));
}));
static FAutoConsoleCommandWithWorldAndArgs CAimAt(TEXT("tc.aimat"), TEXT("tc.aimat <person|troll|object|vehicle|rope|world> [n | x y z]: put the crosshair on the n-th nearest one"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCCharacter* C = MeOf(W);
	ATCGameState* G = GSOf(W);
	if (!C || !G || !A.Num()) return;
	const FVector Me = C->GetActorLocation();
	TArray<TPair<double, TFunction<FVector()>>> L;
	const FString& K = A[0];
	if (K == TEXT("person")) for (TActorIterator<ATCNpc> It(W); It; ++It) { TWeakObjectPtr<ATCNpc> N = *It; if (!It->bDead && !It->Vehicle) L.Add({FVector::Dist(It->GetActorLocation(), Me), [N] { return N.IsValid() ? N->TiePoint() : FVector::ZeroVector; }}); }
	if (K == TEXT("troll")) for (const FTCTroll& T : G->Trolls->Trolls) { const uint32 Id = T.Id; ATCTrollgeManager* TM = G->Trolls; L.Add({FVector::Dist(FVector(T.P), Me), [Id, TM] { const FTCTroll* Q = TM->At(TM->IndexOf(Id)); return Q ? FVector(Q->P) + FVector(0, 0, 115) : FVector::ZeroVector; }}); }
	if (K == TEXT("object")) for (TActorIterator<ATCBuildable> It(W); It; ++It) { TWeakObjectPtr<ATCBuildable> O = *It; L.Add({FVector::Dist(It->GetActorLocation(), Me), [O] { return O.IsValid() ? O->TCAimPoint() : FVector::ZeroVector; }}); }
	if (K == TEXT("vehicle")) for (TActorIterator<ATCVehicle> It(W); It; ++It) { TWeakObjectPtr<ATCVehicle> O = *It; L.Add({FVector::Dist(It->GetActorLocation(), Me), [O] { return O.IsValid() ? O->TCAimPoint() : FVector::ZeroVector; }}); }
	if (K == TEXT("rope")) for (ATCRope* R : ATCRope::All(W)) { TWeakObjectPtr<ATCRope> O = R; L.Add({0.0, [O] { return O.IsValid() ? O->Mid() : FVector::ZeroVector; }}); }
	if (K == TEXT("world")) { const FVector P(Arg(A, 1, 0), Arg(A, 2, 0), Arg(A, 3, 0)); L.Add({0.0, [P] { return P; }}); }
	L.StableSort([](const auto& X, const auto& Y) { return X.Key < Y.Key; });
	const int32 I = K == TEXT("world") ? 0 : int32(Arg(A, 1, 0));
	if (!L.IsValidIndex(I)) { UE_LOG(LogTC, Display, TEXT("TCTEST aimat %s: nothing there"), *K); return; }
	TFunction<FVector()> Where = L[I].Value;
	TWeakObjectPtr<ATCCharacter> Wc = C;
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Where, Wc, T = 0.f](float D) mutable -> bool
	{
		ATCCharacter* X = Wc.Get();
		if (!X || !X->GetController()) return false;
		const FVector P = Where();
		if (!P.IsZero()) X->GetController()->SetControlRotation((P - X->AimFrom()).Rotation());
		return (T += D) < .3f;
	}));
}));
static FAutoConsoleCommandWithWorldAndArgs CPerson(TEXT("tc.person"), TEXT("tc.person <x> <y> [n]: the n-th inhabitant stands there and waits"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCGameState* G = GSOf(W);
	int32 n = int32(Arg(A, 2, 0));
	if (!G) return;
	for (const auto& N : G->Npcs)
	{
		if (!N.IsValid() || N->bDead || N->Vehicle || N->Home != G->HQ() || TC::IsCombatRole(N->Look.Role) || n-- > 0) continue;
		const FVector P = UTCTerrain::Get(W)->Ground(Arg(A, 0, 0), Arg(A, 1, 0));
		N->OrderHold(P, false);
		N->SetActorLocation(P);
		UE_LOG(LogTC, Display, TEXT("TCTEST person %s stands at %s"), *N->PersonName, *P.ToCompactString());
		return;
	}
}));
static FAutoConsoleCommandWithWorldAndArgs CSend(TEXT("tc.send"), TEXT("tc.send <x> <y>: the nearest inhabitant walks there"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCGameState* G = GSOf(W);
	const ATCCharacter* C = MeOf(W);
	ATCNpc* Best = nullptr;
	if (G && C) for (const auto& N : G->Npcs) if (N.IsValid() && !N->bDead && !N->Vehicle && (!Best || FVector::DistSquared(N->GetActorLocation(), C->GetActorLocation()) < FVector::DistSquared(Best->GetActorLocation(), C->GetActorLocation()))) Best = N.Get();
	if (Best) Best->OrderHold(UTCTerrain::Get(W)->Ground(Arg(A, 0, 0), Arg(A, 1, 0)), false);
}));
static FAutoConsoleCommandWithWorldAndArgs CEnter(TEXT("tc.enter"), TEXT("tc.enter [seat]: get into the nearest vehicle"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCCharacter* C = MeOf(W);
	ATCVehicle* Best = nullptr;
	if (C) for (TActorIterator<ATCVehicle> It(W); It; ++It) if (!Best || FVector::DistSquared(It->GetActorLocation(), C->GetActorLocation()) < FVector::DistSquared(Best->GetActorLocation(), C->GetActorLocation())) Best = *It;
	if (Best) Best->Enter(C, int32(Arg(A, 0, 0)));
}));
/** person:n, troll:n, object:n, vehicle:n (n-th nearest), me, or world:x:y:z */
static bool TestEnd(UWorld* W, const FString& S, FTCRopeEnd& E)
{
	TArray<FString> P;
	S.ParseIntoArray(P, TEXT(":"));
	ATCCharacter* C = MeOf(W);
	ATCGameState* G = GSOf(W);
	if (!C || !G || !P.Num()) return false;
	const int32 N = P.Num() > 1 ? FCString::Atoi(*P[1]) : 0;
	const FVector Me = C->GetActorLocation();
	TArray<TPair<double, AActor*>> L;
	if (P[0] == TEXT("world"))
	{
		const FVector2D Q(FCString::Atof(*P[1]), FCString::Atof(*P[2]));
		E.Kind = ETCRopeEnd::World;
		E.At = FVector(Q.X, Q.Y, P.Num() > 3 ? FCString::Atof(*P[3]) : UTCTerrain::Get(W)->Height(Q.X, Q.Y));
		return true;
	}
	if (P[0] == TEXT("me")) { E.Kind = ETCRopeEnd::Person; E.Actor = C; return true; }
	if (P[0] == TEXT("troll"))
	{
		TArray<TPair<double, uint32>> T;
		for (const FTCTroll& Q : G->Trolls->Trolls) T.Add({FVector::Dist(FVector(Q.P), Me), Q.Id});
		T.Sort([](const auto& X, const auto& Y) { return X.Key < Y.Key; });
		if (!T.IsValidIndex(N)) return false;
		E.Kind = ETCRopeEnd::Troll;
		E.Troll = T[N].Value;
		return true;
	}
	if (P[0] == TEXT("person")) for (const auto& Q : G->Npcs) if (Q.IsValid() && !Q->bDead) L.Add({FVector::Dist(Q->GetActorLocation(), Me), Q.Get()});
	if (P[0] == TEXT("object")) for (TActorIterator<ATCBuildable> It(W); It; ++It) L.Add({FVector::Dist(It->GetActorLocation(), Me), *It});
	if (P[0] == TEXT("vehicle")) for (TActorIterator<ATCVehicle> It(W); It; ++It) L.Add({FVector::Dist(It->GetActorLocation(), Me), *It});
	L.Sort([](const auto& X, const auto& Y) { return X.Key < Y.Key; });
	if (!L.IsValidIndex(N)) return false;
	E.Kind = P[0] == TEXT("person") ? ETCRopeEnd::Person : ETCRopeEnd::Thing;
	E.Actor = L[N].Value;
	if (E.Kind == ETCRopeEnd::Thing)
	{
		// tied to the top of objects, to the tail of cars and the belly of aircraft
		const ATCVehicle* V = Cast<ATCVehicle>(E.Actor);
		const FBox B = E.Actor->GetComponentsBoundingBox(true);
		const FVector Wp = V ? E.Actor->GetActorTransform().TransformPosition(V->IsAir() ? FVector(0, 0, -90) : FVector(-V->Def->Box.X * 50, 0, 0)) : FVector(B.GetCenter().X, B.GetCenter().Y, B.Max.Z);
		E.At = E.Actor->GetActorTransform().InverseTransformPositionNoScale(Wp);
		E.Out = V ? (V->IsAir() ? -FVector::UpVector : -FVector::ForwardVector) : FVector::UpVector;
	}
	return true;
}
static FAutoConsoleCommandWithWorldAndArgs CTie(TEXT("tc.tie"), TEXT("tc.tie <end> <end> [length] [style]: person:n troll:n object:n vehicle:n me world:x:y:z"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	FTCRopeEnd X, Y;
	const bool b = A.Num() > 1 && TestEnd(W, A[0], X) && TestEnd(W, A[1], Y);
	const ATCRope* R = b ? ATCRope::Tie(W, X, Y, Arg(A, 2, 0), uint8(Arg(A, 3, 0)), nullptr) : nullptr;
	UE_LOG(LogTC, Display, TEXT("TCTEST tie %s"), R ? *FString::Printf(TEXT("%s - %s, %.0f cm"), *EndText(R->A), *EndText(R->B), R->Length) : TEXT("FAILED"));
}));
static FAutoConsoleCommandWithWorldAndArgs CLoose(TEXT("tc.loose"), TEXT("the nearest object may be moved"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	const ATCCharacter* C = MeOf(W);
	ATCBuildable* Best = nullptr;
	if (C) for (TActorIterator<ATCBuildable> It(W); It; ++It) if (!Best || FVector::DistSquared(It->GetActorLocation(), C->GetActorLocation()) < FVector::DistSquared(Best->GetActorLocation(), C->GetActorLocation())) Best = *It;
	if (Best) { Best->SetLoose(true); UE_LOG(LogTC, Display, TEXT("TCTEST loose %s, %.0f kg"), *Best->Id.ToString(), Best->Mesh->GetMass()); }
}));
static FAutoConsoleCommandWithWorldAndArgs CFront(TEXT("tc.front"), TEXT("tc.front <x> <y from> <y to>: horizontal rays at many heights, where the front of the office stops them on each channel"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	const ATCGameState* G = GSOf(W);
	if (!G || !G->HQ()) return;
	if (A.Num() > 4)
	{
		// one slanted ray: x, y0, y1, z0, z1
		for (ECollisionChannel Ch : {ECC_GameTraceChannel1, ECC_GameTraceChannel2, ECC_GameTraceChannel3})
		{
			FHitResult H;
			const bool b = W->LineTraceSingleByChannel(H, FVector(Arg(A, 0, 0), Arg(A, 1, 0), Arg(A, 3, 0)), FVector(Arg(A, 0, 0), Arg(A, 2, 0), Arg(A, 4, 0)), Ch);
			const UStaticMeshComponent* C = Cast<UStaticMeshComponent>(H.GetComponent());
			UE_LOG(LogTC, Display, TEXT("TCTEST ray channel %d: %d %s %s item %d"), int32(Ch), b, *H.ImpactPoint.ToCompactString(), C ? *GetNameSafe(C->GetStaticMesh()) : *GetNameSafe(H.GetActor()), H.Item);
		}
		return;
	}
	for (float Z = -10; Z < 960; Z += 22)
	{
		FString S;
		for (ECollisionChannel Ch : {ECC_GameTraceChannel1, ECC_GameTraceChannel2, ECC_GameTraceChannel3})
		{
			FHitResult H;
			const FVector X = G->HQ()->ToWorld(FVector(Arg(A, 0, 0), Arg(A, 1, 3300), Z)), Y = G->HQ()->ToWorld(FVector(Arg(A, 0, 0), Arg(A, 2, 0), Z));
			const bool b = W->LineTraceSingleByChannel(H, X, Y, Ch);
			const UStaticMeshComponent* C = Cast<UStaticMeshComponent>(H.GetComponent());
			S += b ? FString::Printf(TEXT(" | %.0f %s"), G->HQ()->ToLocal(H.ImpactPoint).Y, C ? *GetNameSafe(C->GetStaticMesh()) : *GetNameSafe(H.GetActor())) : FString(TEXT(" | -"));
		}
		UE_LOG(LogTC, Display, TEXT("TCTEST probe z %4.0f (shot | troll | interact)%s"), Z, *S);
	}
}));
static FAutoConsoleCommandWithWorldAndArgs CMany(TEXT("tc.manyropes"), TEXT("tc.manyropes <count>: swinging ropes between crates and posts in front of me"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	const ATCCharacter* C = MeOf(W);
	const ATCGameState* G = GSOf(W);
	if (!C || !G || !G->HQ()) return;
	const int32 N = int32(Arg(A, 0, 40));
	for (int32 i = 0; i < N; ++i)
	{
		const FVector P = C->GetActorLocation() + FRotator(0, C->GetControlRotation().Yaw, 0).RotateVector(FVector(500 + (i / 10) * 260, (i % 10 - 4.5) * 220, 0));
		const FVector Q = UTCTerrain::Get(W)->Ground(P.X, P.Y, 0);
		ATCBuildable* B = ATCBuildable::Place(W, TEXT("Crate"), FTransform(Q + FVector(0, 0, 260 + (i % 3) * 60)), 0, G->HQ(), true);
		if (!B) continue;
		FTCRopeEnd X, Y;
		X.Kind = ETCRopeEnd::Thing;
		X.Actor = B;
		X.At = FVector(0, 0, 60);
		Y.Kind = ETCRopeEnd::World;
		Y.At = Q;
		ATCRope::Tie(W, X, Y, 420, uint8(i % 4), nullptr);
	}
	UE_LOG(LogTC, Display, TEXT("TCTEST ropes in the world: %d"), ATCRope::All(W).Num());
}));
static FAutoConsoleCommandWithWorldAndArgs CCutFirst(TEXT("tc.manycut"), TEXT("cut the oldest rope"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W) { for (ATCRope* R : ATCRope::All(W)) if (!R->CutKind) { R->Cut(); break; } }));
static FAutoConsoleCommandWithWorldAndArgs COrbit(TEXT("tc.orbit"), TEXT("tc.orbit <dx> <dy> <dz> [look dz] [fov]: a camera beside my vehicle or me, for pictures; without numbers back to normal"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	const ATCCharacter* C = MeOf(W);
	APlayerController* PC = W->GetFirstPlayerController();
	if (!C || !PC) return;
	if (A.Num() < 3) { PC->SetViewTarget(PC->GetPawn()); return; }
	const FVector At = C->Vehicle ? C->Vehicle->GetActorLocation() : C->GetActorLocation(), P = At + FVector(Arg(A, 0, 0), Arg(A, 1, 0), Arg(A, 2, 0));
	ACameraActor* Cam = W->SpawnActor<ACameraActor>(P, (At + FVector(0, 0, Arg(A, 3, 0)) - P).Rotation());
	Cam->GetCameraComponent()->bConstrainAspectRatio = false;
	Cam->GetCameraComponent()->SetFieldOfView(Arg(A, 4, 70));
	PC->SetViewTarget(Cam);
}));

// ================================================================== floor plans, names, supply transports
#include "TCConvoy.h"
#include "TCNames.h"

static FAutoConsoleCommandWithWorldAndArgs CLayouts(TEXT("tc.layouts"), TEXT("tc.layouts <count> [office type 0-4] [specialty] [draw n]: roll random floor plans and check every one of them"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	const int32 Count = int32(Arg(A, 0, 100)), Ty = FMath::Clamp(int32(Arg(A, 1, 0)), 0, 4), Draw = int32(Arg(A, 3, 0));
	const ETCOfficeType T = ETCOfficeType(Ty);
	const FString Spec = A.IsValidIndex(2) ? A[2] : FString(TEXT("Command"));
	auto Tally = [](const FTCLayout& L) { int32 N[int32(ETCSpot::Count)] = {0}; for (const FTCSpotDef& S : L.Spots) ++N[int32(S.Type)]; FString S; for (int32 i = 0; i < int32(ETCSpot::Count); ++i) S += FString::Printf(TEXT("%d "), N[i]); return S; };
	{
		// the fixed plan, for comparison
		const TArray<FTCRoom> R = TCPlan::Initial(T, Spec, 1, 0);
		FTCLayout L;
		FTCPlanReport Q;
		TCPlan::Build(R, {}, TCPlan::FurnishSeed(0), T, false, L, 0, &Q);
		UE_LOG(LogTC, Display, TEXT("TCTEST fixed plan: %d rooms, %d places, %d beds, shut %d, blocked %d, lost %d of %d | spots desk lab console bed eat relax patient treat cook grow bench counsel client command post toilet train stand shelter: %s"), R.Num(), L.Spots.Num(), TCPlan::CountBeds(L), Q.Shut, Q.Blocked, Q.Lost, Q.Places, *Tally(L));
	}
	int32 Bad = 0, None = 0, Holes = 0, Overlap = 0, Tries = 0, Misfit = 0, Unreach = 0, Lack = 0, Lost = 0, Places = 0, Doors0 = 0, RoomsMin = 999, RoomsMax = 0, BedsMin = 9999, BedsMax = 0, Far = 0;
	int32 Meets = 0, LongOnes = 0, Chairs = 0, Bosses = 0, OwnDoors = 0, Boards = 0;
	TSet<uint32> Kinds;
	TMap<FString, int32> Why;
	double Worst = 0, T0 = FPlatformTime::Seconds();
	for (int32 i = 1; i <= Count; ++i)
	{
		const double T1 = FPlatformTime::Seconds();
		FTCRollStats St;
		const int32 Layout = i * 317 % 999983 + 1;
		const TArray<FTCRoom> R = TCPlan::Random(T, Spec, 1, Layout, &St);
		Worst = FMath::Max(Worst, FPlatformTime::Seconds() - T1);
		Tries += St.Tries; Misfit += St.Misfits; Unreach += St.Unreachable; Lack += St.Lacking;
		for (const auto& Q : St.Why) Why.FindOrAdd(Q.Key) += Q.Value;
		if (R.Num() == 0) { ++None; continue; }
		FTCLayout L;
		FTCPlanReport Q;
		TCPlan::Build(R, {}, TCPlan::FurnishSeed(0), T, false, L, Layout, &Q);
		// every square of the shell belongs to exactly one room
		const int32 X0 = Ty == 0 ? -9 : -6, Y0 = Ty == 0 ? -6 : -4;
		int32 Top = 0;
		for (const FTCRoom& X : R) Top = FMath::Max(Top, int32(X.Floor));
		uint32 H = 0;
		for (int32 f = 0; f <= Top; ++f) for (int32 y = Y0; y < -Y0; ++y) for (int32 x = X0; x < -X0; ++x)
		{
			int32 N = 0;
			for (const FTCRoom& X : R) if (X.Floor == f && X.Contains(x, y)) { ++N; H = HashCombineFast(H, uint32(X.Type) * 131 + uint32(X.X + 20) * 7 + uint32(X.Y + 20)); }
			Holes += N == 0; Overlap += N > 1;
		}
		for (const FTCRoom& X : R) if (X.X < X0 || X.Y < Y0 || X.X + X.W > -X0 || X.Y + X.H > -Y0) ++Far;
		Kinds.Add(H);
		Bad += Q.Shut > 0 || Q.Blocked > 0 || Q.CutOff >= 5.f;
		Lost += Q.Lost; Places += Q.Places;
		int32 Entry = 0;
		for (const FTCDoorDef& D : L.Doors) Entry += D.Kind == 1;
		Doors0 += Entry != (Ty == 0 ? 4 : 2);
		// the meeting room with its long table, and the Director's office with a single door
		for (const FTCRoom& X : R)
		{
			Meets += X.Type == ETCRoom::Meeting;
			Bosses += X.Type == ETCRoom::Director;
			if (X.Type == ETCRoom::Director) for (const FTCDoorDef& D : L.Doors)
			{
				int32 F, Cx, Cy, Dir;
				TCPlan::Unpack(D.Edge, F, Cx, Cy, Dir);
				OwnDoors += F == X.Floor && X.Contains(Cx, Cy) != X.Contains(Cx + (Dir == 0), Cy + (Dir == 1));
			}
		}
		for (const FTCPiece& P : L.Pieces) if (P.Key && P.Mesh)
		{
			if (TCDuty::TableHalf(P.Mesh) > 200.0) ++LongOnes;
			else if (FCString::Strcmp(P.Mesh, TEXT("Furniture/SM_Fur_OfficeChair")) == 0) for (const FTCPiece& Tb : L.Pieces) if (Tb.Key == P.Host && TCDuty::TableHalf(Tb.Mesh) > 0.0) { ++Chairs; break; }
		}
		int32 Above = 0;
		for (const FTCRoom& X : R) Above += X.Floor >= 0;
		RoomsMin = FMath::Min(RoomsMin, Above); RoomsMax = FMath::Max(RoomsMax, Above);
		const int32 Beds = TCPlan::CountBeds(L);
		BedsMin = FMath::Min(BedsMin, Beds); BedsMax = FMath::Max(BedsMax, Beds);
		if (i <= Draw)
		{
			UE_LOG(LogTC, Display, TEXT("TCTEST plan %d: layout %d, %d tries, %d beds, lost %d of %d | %s"), i, Layout, St.Tries, Beds, Q.Lost, Q.Places, *Tally(L));
			for (int32 f = 0; f <= Top; ++f) { TArray<FString> D; DrawPlan(R, L, f, D); for (int32 k = 0; k < D.Num(); ++k) UE_LOG(LogTC, Display, TEXT("TCPLAN %d.%d.%02d %s"), i, f, k, *D[k]); }
		}
	}
	UE_LOG(LogTC, Display, TEXT("TCTEST %d plans of type %d %s: %d different, none found %d, not reachable %d, holes %d, overlaps %d, outside %d, wrong front doors %d, places lost %d of %d | %d-%d rooms, %d-%d beds | %.1f tries each (misfits %d, unreachable %d, lacking %d) %.1f ms each, worst %.0f ms"),
		Count, Ty, *Spec, Kinds.Num(), None, Bad, Holes, Overlap, Far, Doors0, Lost, Places, RoomsMin, RoomsMax, BedsMin, BedsMax, float(Tries) / FMath::Max(1, Count), Misfit, Unreach, Lack, (FPlatformTime::Seconds() - T0) * 1000.0 / FMath::Max(1, Count), Worst * 1000.0);
	UE_LOG(LogTC, Display, TEXT("TCTEST   %d meeting rooms, %d with the long table, %.1f chairs at each table | %d Director's offices with %d doors"), Meets, LongOnes, float(Chairs) / FMath::Max(1, Meets), Bosses, OwnDoors);
	for (const auto& Q : Why) UE_LOG(LogTC, Display, TEXT("TCTEST   turned down %d times for: %s"), Q.Value, *Q.Key);
}));

static FAutoConsoleCommandWithWorldAndArgs CNames(TEXT("tc.names"), TEXT("tc.names <worlds>: names a new world could get"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	const UTCTerrain* T = UTCTerrain::Get(W);
	int32 Twice = 0, Longest = 0;
	for (int32 k = 0; T && k < int32(Arg(A, 0, 3)); ++k)
	{
		FRandomStream R(k * 7717 + 5);
		TArray<FString> Taken, Mine;
		for (const FTCSiteDef& S : T->Sites) Taken.Add(S.Name);
		for (const FTCSiteDef& S : T->Sites) Mine.Add(TCNames::Office(S.Type, S.Specialty, R, Taken));
		for (const FString& N : Mine) Longest = FMath::Max(Longest, N.Len());
		Twice += Mine.Num() - TSet<FString>(Mine).Num();
		if (k < 6) UE_LOG(LogTC, Display, TEXT("TCTEST names %d: %s"), k, *FString::Join(Mine, TEXT(" | ")));
	}
	UE_LOG(LogTC, Display, TEXT("TCTEST names: %d used twice in one world, longest has %d letters"), Twice, Longest);
}));

static FAutoConsoleCommandWithWorldAndArgs CHaul(TEXT("tc.haul"), TEXT("tc.haul <giver> <getter> <resource 1-7> <amount> [bold 0|1] [director 0|1]: send supplies from one office to another"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	UTCConvoys* C = UTCConvoys::Get(W);
	ATCGameState* G = GSOf(W);
	if (!C || !G) return;
	FTCStock S;
	S.V[FMath::Clamp(int32(Arg(A, 2, 1)), 0, 7)] = Arg(A, 3, 100);
	FString Say;
	const bool b = C->Order(int32(Arg(A, 0, 1)), int32(Arg(A, 1, 0)), S, 0.f, ETCDeal::Gift, Arg(A, 5, 0) > 0, Say);
	if (b && Arg(A, 4, 0) > 0) C->GoNow(G->Hauls.Last().Id);
	UE_LOG(LogTC, Display, TEXT("TCTEST haul %s: %s"), b ? TEXT("ordered") : TEXT("refused"), *Say);
}));

static FAutoConsoleCommandWithWorldAndArgs CHauls(TEXT("tc.hauls"), TEXT("every supply transport and what it is doing"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCGameState* G = GSOf(W);
	if (!G) return;
	UE_LOG(LogTC, Display, TEXT("TCTEST hauls: %d listed, %d arrived, %d vehicles lost, day %d %.1f h, %d hostile"), G->Hauls.Num(), G->HaulsDone, G->HaulsLost, G->Day(), G->HourOfDay(), G->Census[1] + G->Census[3]);
	for (const FTCHaul& H : G->Hauls)
	{
		FString S;
		for (const FTCHaulCar& C : H.List) S += FString::Printf(TEXT(" [%s step %d act %d crew %d hp %.0f%% cargo %.0f rail %d auto %d tries %d left %.0f m at %.0f %.0f v %.0f]"), C.Car && C.Car->Def ? C.Car->Def->Name : TEXT("gone"), int32(C.Step), C.Act, C.Crew.Num(), C.Car ? C.Car->HpPct * 100 : 0.f, C.Car ? C.Car->Cargo.Bulk() : 0.f, C.Car && C.Car->bRail, C.Car && C.Car->bAuto, C.Car ? C.Car->AutoTries : 0, C.Car ? C.Car->RouteLeft() / 100 : 0.0, C.Car ? C.Car->GetActorLocation().X : 0.0, C.Car ? C.Car->GetActorLocation().Y : 0.0, C.Car ? C.Car->Speed() * .036f : 0.f);
		UE_LOG(LogTC, Display, TEXT("TCTEST haul %d %d>%d %s %s: %s%s"), H.Id, H.From, H.To, *TC::Goods(H.Load), H.bFetch ? TEXT("(fetch)") : TEXT(""), *UTCConvoys::Describe(W, H), *S);
	}
}));

static FAutoConsoleCommandWithWorldAndArgs CMishap(TEXT("tc.mishap"), TEXT("tc.mishap [office] [resource]: an office runs short of something"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W) { if (UTCConvoys* C = UTCConvoys::Get(W)) C->Mishap(A.Num() ? int32(Arg(A, 0, 1)) : INDEX_NONE, A.Num() > 1 ? ETCRes(int32(Arg(A, 1, 2))) : ETCRes::Count); }));
static FAutoConsoleCommandWithWorldAndArgs CBusy(TEXT("tc.busy"), TEXT("tc.busy <n>: how much goes wrong in the other offices today"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W) { if (UTCConvoys* C = UTCConvoys::Get(W)) C->Busy = Arg(A, 0, 3); }));
static FAutoConsoleCommandWithWorldAndArgs CRisk(TEXT("tc.risk"), TEXT("hostile Trollge seen on every road from the HQ, and the length of the road"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	UTCConvoys* C = UTCConvoys::Get(W);
	const ATCGameState* G = GSOf(W);
	FString S;
	for (int32 i = 1; C && G && i < G->Offices.Num(); ++i) S += FString::Printf(TEXT(" %d:%d/%.1fh/%.0f"), i, C->Danger(0, i, false), UTCConvoys::Hours(W, 0, i), UTCConvoys::Room(W, i));
	UE_LOG(LogTC, Display, TEXT("TCTEST risk office:seen/hours/room%s | ours %.0f, eyes %d"), *S, UTCConvoys::Room(W, 0), G ? G->Intel.Num() : 0);
}));
static FAutoConsoleCommandWithWorldAndArgs CNeed(TEXT("tc.offices"), TEXT("stock and shortages of every office"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	const ATCGameState* G = GSOf(W);
	for (const ATCOffice* O : G ? G->Offices : TArray<TObjectPtr<ATCOffice>>()) if (O) UE_LOG(LogTC, Display, TEXT("TCTEST office %d %s (%s, %s): %d people, relation %.0f, %s | short of: %s | layout %d, %d rooms, %d beds"), O->Index, *O->OfficeName, TC::OfficeTypeName(O->Type), *O->Specialty, O->Stats.Pop, O->Relation, *TC::Goods(O->Stock), *O->Shortages(), O->Layout, O->Rooms.Num(), TCPlan::CountBeds(O->Plan));
}));
static FAutoConsoleCommandWithWorldAndArgs CClear(TEXT("tc.clear"), TEXT("tc.clear [1 = and nobody comes back]: no Trollge anywhere"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCGameState* G = GSOf(W);
	if (!G || !G->Trolls) return;
	for (int32 i = G->Trolls->Trolls.Num() - 1; i >= 0; --i) G->Trolls->Remove(i);
	if (Arg(A, 0, 0) > 0) { G->Rules.Growth = 0.f; G->Rules.TrollCap = 0; G->Trolls->NextRaidHours = 1e6f; }
}));
static FAutoConsoleCommandWithWorldAndArgs CAmbush(TEXT("tc.ambush"), TEXT("tc.ambush <count> [phase 0-3] [metres ahead] [spread cm] [n-th newest transport]: Trollge on the road in front of a transport"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCGameState* G = GSOf(W);
	const UTCTerrain* T = UTCTerrain::Get(W);
	int32 Nth = int32(Arg(A, 4, 0));
	for (int32 h = G->Hauls.Num() - 1; h >= 0; --h)
	{
		FTCHaul& H = G->Hauls[h];
		if (H.Step == ETCHaulStep::Done || H.List.Num() == 0 || !H.List[0].Car || !H.List[0].Car->bAuto || Nth-- > 0) continue;
		const ATCVehicle* V = H.List[0].Car;
		FVector P = V->GetActorLocation();
		double Left = Arg(A, 2, 200) * 100.0;
		for (int32 i = 0; i < V->Route.Num() && Left > 0; ++i) { const double D = FVector::Dist2D(P, V->Route[i]); P = D > Left ? P + (V->Route[i] - P).GetSafeNormal2D() * Left : V->Route[i]; Left -= D; }
		for (int32 i = 0; i < int32(Arg(A, 0, 5)); ++i) { const FVector2D O = FVector2D(FMath::VRand()) * Arg(A, 3, 900); G->Trolls->Spawn(T->Ground(P.X + O.X, P.Y + O.Y), ETCPhase(FMath::Clamp(int32(Arg(A, 1, 1)), 0, 3))); }
		UE_LOG(LogTC, Display, TEXT("TCTEST ambush: %d of phase %d in front of transport %d at %.0f %.0f"), int32(Arg(A, 0, 5)), int32(Arg(A, 1, 1)), H.Id, P.X, P.Y);
		return;
	}
	UE_LOG(LogTC, Display, TEXT("TCTEST ambush: nobody is on the road"));
}));
static FAutoConsoleCommandWithWorldAndArgs CAsk(TEXT("tc.ask"), TEXT("tc.ask radio <office> <kind> <resource> <amount> | haul <n-th of ours> <0 back 1 leave anyway> | work <0|1>: press the buttons of the tablet, also as a guest"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCPlayerController* PC = Cast<ATCPlayerController>(W->GetFirstPlayerController());
	ATCGameState* G = GSOf(W);
	if (!PC || !G || A.Num() < 2) return;
	if (A[0] == TEXT("radio")) PC->ServerRadio(int32(Arg(A, 1, 1)), ETCRadio(int32(Arg(A, 2, 0))), ETCRes(int32(Arg(A, 3, 1))), Arg(A, 4, 50));
	else if (A[0] == TEXT("haul")) { int32 N = int32(Arg(A, 1, 0)); for (const FTCHaul& H : G->Hauls) if (H.bOurs && H.Step != ETCHaulStep::Done && N-- == 0) PC->ServerHaul(H.Id, uint8(Arg(A, 2, 0))); }
	else if (A[0] == TEXT("work")) for (TActorIterator<ATCVehicle> It(W); It; ++It) if (It->Base == 0 && It->Hold() > 0.f) { PC->ServerForWork(*It, Arg(A, 1, 1) > 0); break; }
}));
static FAutoConsoleCommandWithWorldAndArgs CWork(TEXT("tc.work"), TEXT("which of our vehicles may be used for transports, and what they carry"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	for (TActorIterator<ATCVehicle> It(W); It; ++It) if (It->Base == 0) UE_LOG(LogTC, Display, TEXT("TCTEST vehicle %s for work %d, transport %d, holds %.0f, cargo %.0f, crates %d, riders %d, at %.0f %.0f"), *It->Id.ToString(), It->bForWork, It->Haul, It->Hold(), It->Cargo.Bulk(), It->CratesShown(), It->NumRiders(), It->GetActorLocation().X, It->GetActorLocation().Y);
}));
static FAutoConsoleCommandWithWorldAndArgs CHaunts(TEXT("tc.haunts"), TEXT("where angry Trollge gather at the roads"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W) { if (ATCGameState* G = GSOf(W)) UE_LOG(LogTC, Display, TEXT("TCTEST haunts:%s"), *G->Trolls->HauntLine()); }));
static FAutoConsoleCommandWithWorldAndArgs CChase(TEXT("tc.chase"), TEXT("tc.chase <n-th newest transport, -1 = stop> [metres behind] [metres to the right] [metres up] [metres ahead to look at]: a camera that follows a transport"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	static TWeakObjectPtr<ACameraActor> Cam;
	static TWeakObjectPtr<ATCVehicle> Car;
	static FVector Off;
	static float Ahead = 0.f;
	APlayerController* PC = W->GetFirstPlayerController();
	int32 Nth = int32(Arg(A, 0, 0));
	Car.Reset();
	if (Nth < 0) { if (PC && PC->GetPawn()) PC->SetViewTarget(PC->GetPawn()); return; }
	const ATCGameState* G = GSOf(W);
	for (int32 h = G->Hauls.Num() - 1; h >= 0; --h) if (G->Hauls[h].Step != ETCHaulStep::Done && G->Hauls[h].List.Num() && G->Hauls[h].List[0].Car && Nth-- == 0) { Car = G->Hauls[h].List[0].Car.Get(); break; }
	if (!Car.IsValid() || !PC) return;
	Off = FVector(-Arg(A, 1, 11), Arg(A, 2, 3), Arg(A, 3, 4)) * 100.0;
	Ahead = Arg(A, 4, 6) * 100.f;
	const bool bNew = !Cam.IsValid();
	if (bNew) { Cam = W->SpawnActor<ACameraActor>(); Cam->GetCameraComponent()->bConstrainAspectRatio = false; }
	Cam->GetCameraComponent()->SetFieldOfView(80);
	PC->SetViewTarget(Cam.Get());
	if (bNew) FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([](float)
	{
		if (!Cam.IsValid()) return false;
		if (!Car.IsValid()) return true;
		const FRotator Y(0, Car->GetActorRotation().Yaw, 0);
		const FVector C = Car->GetActorLocation();
		FVector P = C + Y.RotateVector(Off);
		if (const UTCTerrain* T = UTCTerrain::Get(Car.Get())) P.Z = FMath::Max(P.Z, double(T->Height(P.X, P.Y)) + 90.0);
		Cam->SetActorLocationAndRotation(P, (C + Y.Vector() * Ahead + FVector(0, 0, 60) - P).Rotation());
		return true;
	}));
}));
static FAutoConsoleCommandWithWorldAndArgs CAround(TEXT("tc.around"), TEXT("tc.around [n-th newest transport] [lines]: what the closest hostile Trollge around a transport are up to"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCGameState* G = GSOf(W);
	int32 Nth = int32(Arg(A, 0, 0));
	for (int32 h = G->Hauls.Num() - 1; h >= 0; --h)
	{
		FTCHaul& H = G->Hauls[h];
		if (H.List.Num() == 0 || !H.List[0].Car || Nth-- > 0) continue;
		const ATCVehicle* V = H.List[0].Car;
		TArray<int32> L;
		G->Trolls->InRadius(V->GetActorLocation(), 2500.f, L);
		L.RemoveAll([&](int32 I) { return !ATCTrollgeManager::IsHostile(G->Trolls->Trolls[I].Phase); });
		L.Sort([&](int32 X, int32 Y) { return FVector::DistSquared2D(FVector(G->Trolls->Trolls[X].P), V->GetActorLocation()) < FVector::DistSquared2D(FVector(G->Trolls->Trolls[Y].P), V->GetActorLocation()); });
		UE_LOG(LogTC, Display, TEXT("TCTEST around transport %d (%s, hp %.0f%%, v %.0f, stall %.1f): %d hostile within 25 m"), H.Id, *V->Id.ToString(), V->HpPct * 100, V->Speed() * .036f, V->Stall(), L.Num());
		FString Crew;
		for (const TObjectPtr<AActor>& S : V->Seats) if (S) { const ATCNpc* N = Cast<ATCNpc>(S); Crew += FString::Printf(TEXT(" %s(vehicle %s)"), *S->GetName(), N ? *GetNameSafe(N->Vehicle) : TEXT("-")); }
		UE_LOG(LogTC, Display, TEXT("TCTEST    this is %s, seats:%s | sensed here:%s"), *V->GetName(), *Crew, *G->Trolls->Sensed(V->GetActorLocation(), 2500.f));
		for (int32 k = 0; k < L.Num() && k < int32(Arg(A, 1, 5)); ++k)
		{
			const FTCTroll& T = G->Trolls->Trolls[L[k]];
			const FVector D = V->GetActorTransform().InverseTransformPosition(FVector(T.P));
			UE_LOG(LogTC, Display, TEXT("TCTEST    at %.0f %.0f %.0f state %d target %s cool %.1f think %.1f near %d freeze %.1f slow %.1f hp %.0f stuck %.1f"), D.X, D.Y, D.Z, int32(T.State), *GetNameSafe(T.Target.Get()), T.Cooldown, T.Think, T.bNear, T.Freeze, T.Slow, T.Hp, T.Stuck);
		}
		return;
	}
}));
static FAutoConsoleCommandWithWorldAndArgs CStairs(TEXT("tc.stairs"), TEXT("tc.stairs [office] [draw 0|1]: is there a walking mesh on every flight, and where does a walk from the front door to each floor end"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCGameState* G = GSOf(W);
	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(W);
	const int32 Oi = int32(Arg(A, 0, 0));
	if (!G || !Nav || !G->Offices.IsValidIndex(Oi)) return;
	const ATCOffice* O = G->Offices[Oi];
	auto On = [&](const FVector& L) { FNavLocation N; return Nav->ProjectPointToNavigation(O->ToWorld(L), N, FVector(9, 9, 40)); };
	for (int32 F = O->Plan.Lowest; F <= O->Plan.Highest; ++F)
	{
		// the lower flight climbs west at y 300, the upper one comes back east at y 100
		const double Z = F * 440.0;
		if (Arg(A, 1, 0) > 0) for (double Y = 390; Y > 0; Y -= 20)
		{
			FString S;
			for (double X = -390; X < 400; X += 20) { const double K = FMath::Clamp((195 - X) / 378, 0.0, 1.0); S += On(FVector(X, Y, Z + (Y > 200 ? K * 220 : 440 - K * 220))) ? TEXT("o") : TEXT("."); }
			UE_LOG(LogTC, Display, TEXT("TCTEST flight %d.%d y %3.0f %s"), Oi, F, Y, *S);
		}
		const FVector From = O->ToWorld((O->Plan.Entrances.Num() ? O->Plan.Entrances[0] : FVector(0, 2000, 0)) + FVector(0, 0, 10)), To = O->ToWorld(FVector(600, 200, Z + 10));
		UNavigationPath* P = UNavigationSystemV1::FindPathToLocationSynchronously(W, From, To);
		const FVector E = P && P->PathPoints.Num() ? O->ToLocal(P->PathPoints.Last()) : FVector::ZeroVector;
		UE_LOG(LogTC, Display, TEXT("TCTEST stairs of office %d at z %.0f: walk to floor %d ends at %.0f %.0f %.0f%s, building %d"), Oi, O->GetActorLocation().Z, F, E.X, E.Y, E.Z, FVector::Dist(E, FVector(600, 200, Z)) < 150 ? TEXT(" (there)") : TEXT(" (NOT there)"), Nav->IsNavigationBuildInProgress());
	}
}));

// ------------------------------------------------------------------ the Soldier Lab and movable furniture
#include "TCLab.h"
#include "TCSoldier.h"
static ATCSoldierLab* LabOf(UWorld* W) { ATCGameState* G = GSOf(W); return G && G->HQ() ? G->HQ()->LabActor.Get() : nullptr; }
static ATCNpc* Crafted(UWorld* W, int32 I = 0)
{
	ATCGameState* G = GSOf(W);
	if (ATCSoldierLab* L = LabOf(W)) if (L->Subject) return L->Subject;
	if (G) for (const TWeakObjectPtr<ATCNpc>& N : G->Npcs) if (N.IsValid() && N->Look.Mods && I-- == 0) return N.Get();
	return nullptr;
}
static FAutoConsoleCommandWithWorldAndArgs CLab(TEXT("tc.lab"), TEXT("tc.lab [paid 0|1]: the technology and a finished Soldier Lab in the basement"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCGameState* G = GSOf(W);
	ATCOffice* O = G ? G->HQ() : nullptr;
	if (!O) return;
	if (!G->HasTech(TEXT("sup_soldier"))) W->Exec(W, TEXT("tc.grant sup_soldier"));
	FTCRoom R;
	FString Why;
	for (int32 k = 0; k < 4 && !O->AutoPlace(ETCRoom::SoldierLab, 3, 3, R); ++k)
	{
		if (O->AutoPlace(ETCRoom::Corridor, 1, 4, R)) O->AddRoom(R, true, Why);
		else O->DigFloor(true, Why);
	}
	const bool b = O->AutoPlace(ETCRoom::SoldierLab, 3, 3, R) && O->AddRoom(R, Arg(A, 0, 0) <= 0, Why);
	FTCRoom Two = R;
	Two.X += 5;
	FString No;
	const bool bTwo = TCPlan::CanPlace(O->Rooms, Two, true, No);
	UE_LOG(LogTC, Display, TEXT("TCTEST lab %s at %d %d floor %d %s | a second one: %d (%s)"), b ? TEXT("built") : TEXT("NOT built"), R.X, R.Y, R.Floor, *Why, bTwo, *No);
}));
static FAutoConsoleCommandWithWorldAndArgs CLabPress(TEXT("tc.labpress"), TEXT("tc.labpress <button 0-41> ...: press buttons as the player would (reach is not checked)"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCSoldierLab* L = LabOf(W);
	if (!L) { UE_LOG(LogTC, Display, TEXT("TCTEST labpress: no lab")); return; }
	for (const FString& S : A)
	{
		bool bOk = false;
		const float Was = L->Office->Stock[ETCRes::Money];
		const FString Say = L->Press(FCString::Atoi(*S), nullptr, bOk);
		UE_LOG(LogTC, Display, TEXT("TCTEST labpress %s: %d, %s (money %.0f -> %.0f, queue %d)"), *S, bOk, *Say, Was, L->Office->Stock[ETCRes::Money], L->Queue.Num());
	}
}));
static FAutoConsoleCommandWithWorldAndArgs CLabNow(TEXT("tc.labnow"), TEXT("tc.labnow [mods...]: somebody stands on the pedestal at once, with these upgrades done"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCSoldierLab* L = LabOf(W);
	ATCGameState* G = GSOf(W);
	if (!L || !G) return;
	ATCNpc* N = L->Subject;
	if (!N)
	{
		for (FTCPerson& P : G->HQ()->People)
		{
			ATCNpc* Q = P.Role == ETCRole::Civilian && !P.Lab ? G->HQ()->Actor(P.Id) : nullptr;
			FString Why;
			if (!Q || Q->bDead || !L->Invite(Q, Why)) continue;
			P.Lab = 2;
			Q->Replan();
			N = Q;
			break;
		}
	}
	FTCPerson* P = N ? N->Data() : nullptr;
	if (!P) { UE_LOG(LogTC, Display, TEXT("TCTEST labnow: nobody")); return; }
	for (const FString& S : A) P->Mods |= TCLab::Bit(FMath::Clamp(FCString::Atoi(*S), 0, 39));
	if (P->Mods) { P->Role = ETCRole::Supersoldier; P->Skill = .7f; P->Health = 100.f; N->ApplyRole(*P); }
	UE_LOG(LogTC, Display, TEXT("TCTEST labnow %s: %s"), *N->PersonName, *TCLab::Names(P->Mods));
}));
static FAutoConsoleCommandWithWorldAndArgs CLabStat(TEXT("tc.labstat"), TEXT("tc.labstat [label]: who is in the lab and what the soldiers from it are doing"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCGameState* G = GSOf(W);
	if (!G) return;
	const ATCSoldierLab* L = LabOf(W);
	UE_LOG(LogTC, Display, TEXT("TCTEST labstat %s: lab %d, on the pedestal %s, coming %s, queue %d, progress %.2f"), A.Num() ? *A[0] : TEXT(""), L != nullptr, L && L->Subject ? *L->Subject->PersonName : TEXT("-"), L && L->Coming ? *L->Coming->PersonName : TEXT("-"), L ? L->Queue.Num() : 0, L ? L->Progress() : 0.f);
	for (TActorIterator<ATCNpc> It(W); It; ++It)
	{
		if (!It->Look.Mods) continue;
		const FTCSum S = TCLab::Sum(It->Look.Mods);
		const FTCPerson* P = It->Data();
		const FVector Q = G->HQ()->ToLocal(It->GetActorLocation());
		UE_LOG(LogTC, Display, TEXT("TCTEST  soldier %s: role %s, %d upgrades, health %d%% of %.0f, strength %.1f, height %.2f (shown %.2f), bulk %.2f, gun %s, task %s, air %d, shield %d, squad %d, lab %d, kills %d, at %.0f %.0f %.0f, dead %d, dealt %.0f, wounds %.0f%%"),
			*It->PersonName, TC::RoleName(It->Look.Role), S.Num, It->HealthPct, 100.f * ATCNpc::HealthScale(*It, It->Look.Role, It->Look.Mods), S.Strength, S.Height, It->Sup ? It->Sup->Tall : 0.f, It->Sup ? It->Sup->Bulk : 0.f, *It->Look.Weapon.ToString(), TC::TaskName(It->Task), It->AirMode, It->ShieldPct, It->SquadId, P ? P->Lab : -1, P ? P->Kills : 0, Q.X, Q.Y, Q.Z, It->bDead, It->Sup ? It->Sup->Dealt : 0.f, It->Sup ? It->Sup->Taken : 0.f);
	}
}));
static FAutoConsoleCommandWithWorldAndArgs CLabView(TEXT("tc.labview"), TEXT("tc.labview <x> <y> <z> <to x> <to y> <to z>: stand in the lab and look at a point, in cm (X into the chamber, Y to the right)"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	const ATCSoldierLab* L = LabOf(W);
	APlayerController* PC = W->GetFirstPlayerController();
	APawn* Me = PC ? PC->GetPawn() : nullptr;
	if (!L || !Me) return;
	const FTransform T = L->GetActorTransform();
	const FVector At = T.TransformPosition(FVector(Arg(A, 0, -480), Arg(A, 1, 0), Arg(A, 2, 92))), To = T.TransformPosition(FVector(Arg(A, 3, 200), Arg(A, 4, 0), Arg(A, 5, 130)));
	if (!Me->HasAuthority()) if (ATCCharacter* C = Cast<ATCCharacter>(Me)) C->ServerTestMove(At);
	Me->TeleportTo(At, FRotator(0, (To - At).Rotation().Yaw, 0), false, true);
	PC->SetControlRotation((To - (At + FVector(0, 0, 64))).Rotation());
}));
static FAutoConsoleCommandWithWorldAndArgs CLabAim(TEXT("tc.labaim"), TEXT("tc.labaim <button 0-41>: stand at the console and look at this button"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	const ATCSoldierLab* L = LabOf(W);
	APlayerController* PC = W->GetFirstPlayerController();
	ATCCharacter* C = PC ? Cast<ATCCharacter>(PC->GetPawn()) : nullptr;
	if (!L || !C) return;
	const FTransform T = L->GetActorTransform();
	const FVector B = L->ButtonAt(FMath::Clamp(int32(Arg(A, 0, 0)), 0, 41)), Q = T.InverseTransformPosition(B), At = T.TransformPosition(FVector(-445, Q.Y, 92));
	if (!C->HasAuthority()) C->ServerTestMove(At);
	C->TeleportTo(At, FRotator(0, T.Rotator().Yaw, 0), false, true);
	PC->SetControlRotation((B - (At + FVector(0, 0, 64))).Rotation());
}));
static FAutoConsoleCommandWithWorldAndArgs CSoldierAt(TEXT("tc.soldierat"), TEXT("tc.soldierat <x> <y> [n] [follow|squad|free]: the n-th soldier from the lab stands there, in HQ space"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCGameState* G = GSOf(W);
	ATCNpc* N = Crafted(W, int32(Arg(A, 2, 0)));
	APlayerController* PC = W->GetFirstPlayerController();
	if (!G || !N) return;
	const FVector P = G->HQ()->ToWorld(FVector(Arg(A, 0, 0), Arg(A, 1, 0), 0)), At = UTCTerrain::Get(W)->Ground(P.X, P.Y);
	const FString How = A.IsValidIndex(3) ? A[3] : FString(TEXT("hold"));
	if (How == TEXT("follow")) N->OrderFollow(PC->GetPawn());
	else if (How == TEXT("squad")) UTCCommand::Get(W)->CreateSquad({N->PersonId}, PC->GetPawn());
	else if (How == TEXT("free")) N->OrderFree();
	else N->OrderHold(At, true);
	N->SetActorLocationAndRotation(At, FRotator(0, 90, 0));
	UE_LOG(LogTC, Display, TEXT("TCTEST soldierat %s %s"), *N->PersonName, *How);
}));
static FAutoConsoleCommandWithWorldAndArgs CLabRid(TEXT("tc.labrid"), TEXT("tc.labrid: soldiers from the lab vanish without a trace"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCGameState* G = GSOf(W);
	if (!G || !G->HQ()) return;
	for (int32 i = G->HQ()->People.Num() - 1; i >= 0; --i)
	{
		if (!G->HQ()->People[i].Mods) continue;
		const int32 Id = G->HQ()->People[i].Id;
		if (ATCNpc* N = G->HQ()->Actor(Id)) { N->QuitLab(); N->Destroy(); }
		G->HQ()->Actors.Remove(Id);
		G->HQ()->People.RemoveAt(i);
	}
}));
static FAutoConsoleCommandWithWorldAndArgs CLabDo(TEXT("tc.labdo"), TEXT("tc.labdo <follow|squad|free> [n]: tell whoever is on the pedestal (or the n-th soldier from the lab) to do this, without moving them"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCNpc* N = Crafted(W, int32(Arg(A, 1, 0)));
	APawn* Me = W->GetFirstPlayerController() ? W->GetFirstPlayerController()->GetPawn() : nullptr;
	if (!N || !Me || !A.Num()) return;
	const float Was = N->Home->Stock[ETCRes::Money];
	if (A[0] == TEXT("follow")) N->OrderFollow(Me);
	else if (A[0] == TEXT("squad")) UTCCommand::Get(W)->CreateSquad({N->PersonId}, Me);
	else N->OrderFree();
	UE_LOG(LogTC, Display, TEXT("TCTEST labdo %s %s, money %.0f -> %.0f"), *N->PersonName, *A[0], Was, N->Home->Stock[ETCRes::Money]);
}));
static FAutoConsoleCommandWithWorldAndArgs CDuel(TEXT("tc.duel"), TEXT("tc.duel <phase> <count> <distance m> <seconds> <mods...>: a new soldier with these upgrades far out in the open against so many Trollge; the result is logged"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCGameState* G = GSOf(W);
	ATCOffice* O = G ? G->HQ() : nullptr;
	const UTCTerrain* T = UTCTerrain::Get(W);
	if (!O || !T || A.Num() < 5) return;
	static int32 N = 0;
	const FVector P = O->GetActorLocation() + FVector(-52000 + 9000 * (N % 12), 60000 + 9000 * (N / 12), 0), At = T->Ground(P.X, P.Y);
	++N;
	const int32 Id = O->AddPerson(ETCRole::Civilian, false);
	FTCPerson* Q = O->Person(Id);
	for (int32 i = 4; i < A.Num(); ++i) Q->Mods |= TCLab::Bit(FMath::Clamp(FCString::Atoi(*A[i]), 0, 39));
	Q->Role = ETCRole::Supersoldier;
	Q->Skill = .55f;
	Q->Health = 100.f;
	Q->Order = ETCTask::Guard;
	Q->OrderAt = At;
	ATCNpc* S = O->Embody(*Q, At);
	const ETCPhase Ph = ETCPhase(FMath::Clamp(int32(Arg(A, 0, 1)), 0, 3));
	const int32 C = int32(Arg(A, 1, 1));
	TArray<uint32> Ids;
	for (int32 i = 0; i < C; ++i) { const float a = i * 2.4f; const FVector X = At + FVector(FMath::Cos(a), FMath::Sin(a), 0) * (Arg(A, 2, 25) * 100.f + i * 12.f); Ids.Add(G->Trolls->Trolls[G->Trolls->Spawn(T->Ground(X.X, X.Y), Ph)].Id); }
	const TWeakObjectPtr<ATCNpc> S0 = S;
	const TSharedRef<float> Won = MakeShared<float>(-1.f);
	const double T0 = W->GetTimeSeconds();
	for (float t = 1.f; t <= Arg(A, 3, 30); t += 1.f)
	{
		FTimerHandle H;
		const bool bLast = t + 1.f > Arg(A, 3, 30);
		W->GetTimerManager().SetTimer(H, FTimerDelegate::CreateLambda([=]
		{
			int32 Left = 0;
			for (uint32 X : Ids) { const int32 I = G->Trolls->IndexOf(X); if (I != INDEX_NONE && ATCTrollgeManager::IsHostile(G->Trolls->Trolls[I].Phase) && G->Trolls->Trolls[I].Hp > 0.f) ++Left; }
			if (Left == 0 && *Won < 0.f) *Won = float(W->GetTimeSeconds() - T0);
			if (bLast) UE_LOG(LogTC, Display, TEXT("TCTEST duel vs %d x %s: %s, %d left, %s, health %d%%, wounds %.0f%%, dealt %.0f, kills %d | %s"), C, TC::PhaseName(Ph), *Won >= 0.f ? *FString::Printf(TEXT("won after %.0f s"), *Won) : TEXT("not won"), Left, S0.IsValid() && !S0->bDead ? TEXT("alive") : TEXT("DEAD"),
				S0.IsValid() ? S0->HealthPct : 0, S0.IsValid() && S0->Sup ? S0->Sup->Taken : 0.f, S0.IsValid() && S0->Sup ? S0->Sup->Dealt : 0.f, S0.IsValid() && S0->Data() ? S0->Data()->Kills : -1, S0.IsValid() ? *TCLab::Names(S0->Look.Mods) : TEXT("gone"));
		}), t, false);
	}
}));
static FAutoConsoleCommandWithWorldAndArgs CPieces(TEXT("tc.pieces"), TEXT("tc.pieces: can every piece of furniture in every office be told apart and taken?"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCGameState* G = GSOf(W);
	if (!G) return;
	int32 All = 0, Twice = 0, NoObject = 0, Fixed = 0;
	TMap<FString, int32> Left;
	for (const ATCOffice* O : G->Offices)
	{
		if (!O) continue;
		FTCLayout L;
		TCPlan::Build(O->Rooms, {}, TCPlan::FurnishSeed(O->Index), O->Type, O->IsHQ(), L, O->Layout);
		TSet<uint32> Seen;
		for (const FTCPiece& P : L.Pieces)
		{
			if (!P.Key) { if (P.Kind) { ++Fixed; ++Left.FindOrAdd(P.Mesh); } continue; }
			++All;
			bool b = false;
			Seen.Add(P.Key, &b);
			Twice += b;
			NoObject += TCCat::ByMesh(P.Mesh).IsNone();
		}
	}
	FString S;
	for (const auto& X : Left) S += FString::Printf(TEXT(" %s x%d"), *X.Key, X.Value);
	UE_LOG(LogTC, Display, TEXT("TCTEST pieces: %d movable in %d offices, %d with the same number, %d unknown, %d fixed:%s"), All, G->Offices.Num(), Twice, NoObject, Fixed, *S);
}));
static FAutoConsoleCommandWithWorldAndArgs CClaws(TEXT("tc.claws"), TEXT("tc.claws <hold> <harm>: how well Trollge stop transports"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCVehicle::ClawHold = Arg(A, 0, ATCVehicle::ClawHold); ATCVehicle::ClawHarm = Arg(A, 1, ATCVehicle::ClawHarm);
}));
static FAutoConsoleCommandWithWorldAndArgs CDeadZone(TEXT("tc.deadzone"), TEXT("tc.deadzone: from how far away the sentries of the HQ can hit what comes straight at them, in metres from the sentry"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCGameState* G = GSOf(W);
	const UTCTerrain* T = UTCTerrain::Get(W);
	if (!G || !G->HQ() || !G->Trolls || !T) return;
	for (TActorIterator<ATCBuildable> It(W); It; ++It)
	{
		if (!It->IsTurret() || It->Office != G->HQ()) continue;
		const FVector At = It->GetActorLocation(), Fwd = It->GetActorForwardVector().GetSafeNormal2D(), L = G->HQ()->ToLocal(At);
		FString S;
		for (double H : {120.0, 300.0})
		{
			int32 Sight = 0, Both = 0;
			for (int32 d = 90; d > 0; --d)
			{
				const FVector P = T->Ground(At.X + Fwd.X * d * 100, At.Y + Fwd.Y * d * 100) + FVector(0, 0, H);
				const bool bSee = G->Trolls->ClearLine(It->SightPoint(), P, *It);
				if (bSee) Sight = d;
				if (bSee && !It->TooLow(P)) Both = d;
			}
			S += FString::Printf(TEXT(" | %s: in sight from %d m, hit from %d m"), H < 200 ? TEXT("hostile") : TEXT("Tangled"), Sight, Both);
		}
		UE_LOG(LogTC, Display, TEXT("TCTEST deadzone %s at %.0f %.0f %.0f%s"), It->Def->Name, L.X, L.Y, L.Z, *S);
	}
}));
static FAutoConsoleCommandWithWorldAndArgs CChair(TEXT("tc.chair"), TEXT("tc.chair <n> [radius]: stand in front of the n-th closest free seat and look at it"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCCharacter* C = MeOf(W);
	if (!C) return;
	TArray<FTCSeat> L;
	TCSeats::Near(C, C->GetActorLocation(), Arg(A, 1, 2500), L);
	L.RemoveAll([&](const FTCSeat& S) { return TCSeats::Taken(W, S.P, true, C); });
	L.Sort([&](const FTCSeat& X, const FTCSeat& Y) { return FVector::DistSquared(X.P, C->GetActorLocation()) < FVector::DistSquared(Y.P, C->GetActorLocation()); });
	const int32 n = int32(Arg(A, 0, 0));
	UE_LOG(LogTC, Display, TEXT("TCTEST chair: %d free seats around"), L.Num());
	if (!L.IsValidIndex(n)) return;
	const FTCSeat& S = L[n];
	const FVector F = FRotator(0, S.Yaw, 0).Vector(), R(-F.Y, F.X, 0);
	for (const FVector& D : {F * 95, F * 80 + R * 60, F * 80 - R * 60, R * 95, -R * 95, -F * 100})
	{
		const FVector P = S.P + D + FVector(0, 0, 92);
		if (W->OverlapBlockingTestByChannel(P + FVector(0, 0, 4), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(33.f, 84.f))) continue;
		C->SetActorLocation(P, false, nullptr, ETeleportType::TeleportPhysics);
		if (!C->HasAuthority()) C->ServerTestMove(P);
		C->GetController()->SetControlRotation((S.P + FVector(0, 0, 52) - P - FVector(0, 0, 72)).Rotation());
		return;
	}
	UE_LOG(LogTC, Display, TEXT("TCTEST chair: no room in front of it"));
}));
static FAutoConsoleCommandWithWorldAndArgs CSit(TEXT("tc.sit"), TEXT("tc.sit [label]: who sits where"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	for (TActorIterator<ATCCharacter> It(W); It; ++It)
	{
		const UTCAnim* An = Cast<UTCAnim>(It->GetMesh()->GetAnimInstance());
		UE_LOG(LogTC, Display, TEXT("TCTEST sit %s: %s%s sitting %d at %s, body %s yaw %.0f, mode %d, focus '%s'"), A.Num() ? *A[0] : TEXT(""), It->GetPlayerState() ? *It->GetPlayerState()->GetPlayerName() : TEXT("?"), It->IsLocallyControlled() ? TEXT(" (me)") : TEXT(""), It->Sit.b, *FVector(It->Sit.P).ToCompactString(), *It->GetActorLocation().ToCompactString(), It->GetActorRotation().Yaw, int32(It->GetCharacterMovement()->MovementMode), It->IsLocallyControlled() ? *It->Focus.Text : TEXT("-"));
	}
}));
static FAutoConsoleCommandWithWorldAndArgs CLoadout(TEXT("tc.loadout"), TEXT("tc.loadout <weapon ids...>: take these from the rack, like the button does"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	TArray<FName> L;
	for (const FString& S : A) L.Add(*S);
	if (ATCCharacter* C = MeOf(W)) C->ServerLoadout(L);
}));
static FAutoConsoleCommandWithWorldAndArgs CCells(TEXT("tc.cells"), TEXT("tc.cells [label]: living Trollge in tubes and cells, and what the net gun aims at"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	const ATCGameState* G = GSOf(W);
	const ATCOffice* O = G ? G->HQ() : nullptr;
	if (!O) return;
	FString S, B;
	for (uint8 P : O->Specimens) S += FString::Printf(TEXT(" %d"), P);
	for (TActorIterator<ATCBuildable> It(W); It; ++It) if (It->Def && It->Def->Func == ETCFunc::Cell) B += FString::Printf(TEXT(" [%s%s]"), It->State ? *FString::FromInt(It->State - 1) : TEXT("empty"), It->Works() ? TEXT("") : TEXT(", no power"));
	const ATCCharacter* C = MeOf(W);
	UE_LOG(LogTC, Display, TEXT("TCTEST cells %s: %d of %d taken (phases%s), %d outside the tubes, objects%s; aim '%s', note '%s'"), A.Num() ? *A[0] : TEXT(""), O->Specimens.Num(), O->Stats.Cells, *S, O->SpecOut, *B, C && C->NetFoe ? *C->NetSay : TEXT("-"), C ? *C->Note : TEXT("-"));
}));
// ------------------------------------------------------------------ Directors at work
static FAutoConsoleCommandWithWorldAndArgs CTrouble(TEXT("tc.trouble"), TEXT("tc.trouble <0 fire|1 pipe|2 fuses> [1 = close to me]: something breaks in the office"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	UTCDuty* D = UTCDuty::Get(W);
	const ATCTroubleSpot* X = D && W->GetNetMode() != NM_Client ? D->StartTrouble(ETCTrouble(FMath::Clamp(int32(Arg(A, 0, 0)), 0, 2)), Arg(A, 1, 0) > 0) : nullptr;
	const ATCOffice* O = GSOf(W)->HQ();
	UE_LOG(LogTC, Display, TEXT("TCTEST trouble: %s"), X ? *FString::Printf(TEXT("%s in %s at %s, stand %s"), TCDuty::TroubleName(X->Kind), *X->Where(), *O->ToLocal(X->GetActorLocation()).ToCompactString(), *O->ToLocal(X->Stand).ToCompactString()) : TEXT("no place for it"));
}));
static FAutoConsoleCommandWithWorldAndArgs CGoTrouble(TEXT("tc.gotrouble"), TEXT("tc.gotrouble [cm]: stand in front of the first emergency and look at it"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCCharacter* C = MeOf(W);
	TArray<ATCTroubleSpot*> L;
	UTCDuty::Troubles(W, L);
	if (!C || !L.Num()) { UE_LOG(LogTC, Display, TEXT("TCTEST gotrouble: nothing is wrong")); return; }
	const FVector H = L[0]->Heart(), F = L[0]->GetActorForwardVector();
	FVector P = L[0]->Stand.IsZero() ? L[0]->GetActorLocation() + F * 120.0 : L[0]->Stand;
	if (Arg(A, 0, 0) > 0) P = L[0]->GetActorLocation() + (P - L[0]->GetActorLocation()).GetSafeNormal2D() * Arg(A, 0, 0);
	P.Z = L[0]->GetActorLocation().Z + 95;
	if (!C->HasAuthority()) C->ServerTestMove(P);
	C->TeleportTo(P, FRotator(0, (H - P).Rotation().Yaw, 0), false, true);
	C->GetController()->SetControlRotation((H - P - FVector(0, 0, 72)).Rotation());
}));
static FAutoConsoleCommandWithWorldAndArgs CDuty(TEXT("tc.duty"), TEXT("tc.duty [label]: everything about Directors at work, as this computer knows it"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	const ATCGameState* G = GSOf(W);
	const ATCOffice* O = G->HQ();
	const TCHAR* Nm = A.Num() ? *A[0] : TEXT("");
	TArray<ATCTroubleSpot*> L;
	UTCDuty::Troubles(W, L);
	FString T, F, As;
	for (const ATCTroubleSpot* X : L) T += FString::Printf(TEXT(" [%s %d%%]"), TCDuty::TroubleName(X->Kind), X->Left);
	for (TActorIterator<ATCNpc> It(W); It; ++It) { if (It->bFallen && !It->bDead) F += FString::Printf(TEXT(" [%s %d%%%s%s]"), *It->PersonName, It->BleedPct, It->bBound ? TEXT(" bound") : TEXT(""), It->CarriedBy ? TEXT(" carried") : TEXT("")); if (It->bAsks) As += FString::Printf(TEXT(" [%s, %s]"), *It->PersonName, TC::RoleName(It->Look.Role)); }
	UE_LOG(LogTC, Display, TEXT("TCTEST duty %s: hour %.1f, money %.0f, research %.1f, water %.0f, power %.2f, condition %.1f, pop %d beds %d drip %d | today %d until %.1f power %.2f stage %d here %d met %d haggle %.2f | troubles%s | hurt%s | asking%s"), Nm, G->Hours, O->Stock[ETCRes::Money], G->TechProgress, O->Stock[ETCRes::Water], O->Stats.PowerRatio, O->Stats.Condition, O->Stats.Pop, O->Stats.Beds, O->Stats.Drip,
		int32(G->Today.Theme), G->Today.Until, G->Today.Power, G->Today.Stage, G->Today.Here, G->Today.Met, G->Today.Haggle, *T, *F, *As);
	for (const FTCDirector& D : G->Directors)
	{
		FString S;
		for (uint16 V : D.Deeds) S += FString::Printf(TEXT(" %d"), V);
		const FTCRoom* R = O->Rooms.FindByPredicate([&](const FTCRoom& Q) { return Q.Id == D.Room; });
		UE_LOG(LogTC, Display, TEXT("TCTEST duty %s: Director %s, room %d (floor %d, %d %d), moved in %d, deeds%s"), Nm, *D.Name, D.Room, R ? R->Floor : -99, R ? R->X : 0, R ? R->Y : 0, D.bMoved, *S);
	}
	for (TActorIterator<ATCCharacter> It(W); It; ++It) UE_LOG(LogTC, Display, TEXT("TCTEST duty %s: %s%s holds %s, shift %d, busy %d %d%%, carries %s, sits %d; focus '%s', note '%s'"), Nm, It->GetPlayerState() ? *It->GetPlayerState()->GetPlayerName() : TEXT("?"), It->IsLocallyControlled() ? TEXT(" (me)") : TEXT(""), It->Weapon() ? *It->Weapon()->Id.ToString() : TEXT("-"), int32(It->Shift), int32(It->Busy), It->BusyPct, It->Carry ? *It->Carry->PersonName : TEXT("-"), It->Sit.b, *It->Focus.Text, *It->Note);
}));
static FAutoConsoleCommandWithWorldAndArgs CGoCab(TEXT("tc.gotool"), TEXT("tc.gotool <1 extinguisher|2 wrench> [floor]: in front of the tools beside the elevator"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCCharacter* C = MeOf(W);
	const ATCOffice* O = GSOf(W)->HQ();
	const FVector T = O->ToWorld(TCDuty::Cabinet(int32(Arg(A, 1, 0))).GetLocation()), P = T + FVector(170, 0, 95);
	if (!C->HasAuthority()) C->ServerTestMove(P);
	C->TeleportTo(P, FRotator(0, 180, 0), false, true);
	C->GetController()->SetControlRotation((T + FVector(8, 0, Arg(A, 0, 1) > 1 ? 104 : 160) - P - FVector(0, 0, 72)).Rotation());
}));
static FAutoConsoleCommandWithWorldAndArgs CFallen(TEXT("tc.fallen"), TEXT("tc.fallen [n]: the closest n people are badly hurt and cannot get up"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	const ATCCharacter* C = MeOf(W);
	const FVector At = C ? C->GetActorLocation() : GSOf(W)->HQ()->GetActorLocation();
	TArray<TPair<double, ATCNpc*>> L;
	for (const auto& N : GSOf(W)->Npcs) if (N.IsValid() && !N->bDead && !N->bFallen && !N->Vehicle && N->Home == GSOf(W)->HQ()) L.Add({FVector::DistSquared(N->GetActorLocation(), At), N.Get()});
	L.Sort([](const TPair<double, ATCNpc*>& X, const TPair<double, ATCNpc*>& Y) { return X.Key < Y.Key; });
	for (int32 i = 0; i < FMath::Min(L.Num(), FMath::Max(1, int32(Arg(A, 0, 1)))); ++i) L[i].Value->FallDown();
}));
static FAutoConsoleCommandWithWorldAndArgs CGoFallen(TEXT("tc.gofallen"), TEXT("tc.gofallen [1 = or whoever lies in a bed]: stand beside somebody who is hurt and look at them"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCCharacter* C = MeOf(W);
	for (TActorIterator<ATCNpc> It(W); It; ++It)
	{
		if (It->bDead || It->CarriedBy || !(It->bFallen || (Arg(A, 0, 0) > 0 && It->Task == ETCTask::Heal && It->Activity == TEXT("Wounded")))) continue;
		const FVector T = It->GetActorLocation();
		FVector P = T + It->GetActorRightVector() * 125.0 + FVector(0, 0, It->bFallen ? 92 : 20);
		for (int32 k = 0; k < 8 && It->bFallen; ++k)
		{
			const FVector Q = T + FRotator(0, It->GetActorRotation().Yaw + 90.f + k * 45.f, 0).Vector() * 120.0 + FVector(0, 0, 92);
			FHitResult H;
			if (W->OverlapBlockingTestByChannel(Q, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(33.f, 84.f)) || W->LineTraceSingleByChannel(H, Q + FVector(0, 0, 72), T + FVector(0, 0, 20), ECC_Visibility)) continue;
			P = Q;
			break;
		}
		if (!C->HasAuthority()) C->ServerTestMove(P);
		C->TeleportTo(P, FRotator(0, (T - P).Rotation().Yaw, 0), false, true);
		C->GetController()->SetControlRotation((T + FVector(0, 0, It->bFallen ? 16 : 30) - P - FVector(0, 0, 72)).Rotation());
		return;
	}
	UE_LOG(LogTC, Display, TEXT("TCTEST gofallen: nobody"));
}));
static FAutoConsoleCommandWithWorldAndArgs CGoBed(TEXT("tc.gobed"), TEXT("tc.gobed: in front of a free bed in the infirmary"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCCharacter* C = MeOf(W);
	const ATCOffice* O = GSOf(W)->HQ();
	for (const FTCSpotDef& S : O->Plan.Spots)
	{
		if (S.Type != ETCSpot::Patient) continue;
		bool bFree = true;
		for (TActorIterator<ATCNpc> It(W); It; ++It) bFree &= FVector::DistSquared2D(It->GetActorLocation(), O->ToWorld(S.P)) > 10000.0;
		if (!bFree) continue;
		const FVector P = O->ToWorld(S.Entry) + FVector(0, 0, 95), T = O->ToWorld(S.P);
		if (!C->HasAuthority()) C->ServerTestMove(P);
		C->TeleportTo(P, FRotator(0, (T - P).Rotation().Yaw, 0), false, true);
		C->GetController()->SetControlRotation((T - P - FVector(0, 0, 72)).Rotation());
		return;
	}
}));
static FAutoConsoleCommandWithWorldAndArgs CWorkSeat(TEXT("tc.workseat"), TEXT("tc.workseat <1 desk|2 lab|3 radio|4 my own desk>: in front of a free chair for this work"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCCharacter* C = MeOf(W);
	const ATCGameState* G = GSOf(W);
	const ATCOffice* O = G->HQ();
	const int32 K = int32(Arg(A, 0, 1));
	TArray<FTCSeat> L;
	TCSeats::Near(W, C->GetActorLocation(), 60000, L);
	const FTCDirector* Me = C->GetPlayerState() ? TCDuty::Find(G, C->GetPlayerState()->GetPlayerName()) : nullptr;
	for (const FTCSeat& S : L)
	{
		const FTCRoom* R = O->RoomAt(S.P + FVector(0, 0, 40));
		if (TCSeats::Taken(W, S.P, true, C) || (K == 4 ? !Me || !R || R->Id != Me->Room : R && R->Type == ETCRoom::Director) || int32(TCDuty::WorkAt(W, S.P)) != (K == 4 ? 1 : K)) continue;
		const FVector F = FRotator(0, S.Yaw, 0).Vector(), Rt(-F.Y, F.X, 0);
		for (const FVector& D : {Rt * 95, -Rt * 95, -F * 100, F * 80 + Rt * 60})
		{
			const FVector P = S.P + D + FVector(0, 0, 92);
			if (W->OverlapBlockingTestByChannel(P + FVector(0, 0, 4), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(33.f, 84.f))) continue;
			if (!C->HasAuthority()) C->ServerTestMove(P);
			C->SetActorLocation(P, false, nullptr, ETeleportType::TeleportPhysics);
			C->GetController()->SetControlRotation((S.P + FVector(0, 0, 52) - P - FVector(0, 0, 72)).Rotation());
			UE_LOG(LogTC, Display, TEXT("TCTEST workseat %d: %s"), K, *O->ToLocal(S.P).ToCompactString());
			return;
		}
	}
	UE_LOG(LogTC, Display, TEXT("TCTEST workseat %d: none"), K);
}));
static FAutoConsoleCommandWithWorldAndArgs CSolve(TEXT("tc.solve"), TEXT("tc.solve [0 = wrong on purpose]: the piece of work on the screen"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W) { STCShift::Solve(Arg(A, 0, 1) > 0); }));
static FAutoConsoleCommandWithWorldAndArgs CBrief(TEXT("tc.brief"), TEXT("tc.brief <1-5>: the briefing is about this; 0 = go to the table"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCCharacter* C = MeOf(W);
	const ATCOffice* O = GSOf(W)->HQ();
	if (int32(Arg(A, 0, 0)) > 0) { C->PC()->ServerBriefing(ETCTheme(int32(Arg(A, 0, 1)))); return; }
	for (const FTCPiece& P : O->Plan.Pieces)
	{
		const double Half = TCDuty::TableHalf(P.Mesh);
		if (Half <= 0.0) continue;
		const FVector T = O->ToWorld(P.T.GetLocation()), Q = T + P.T.GetRotation().RotateVector(FVector(-Half - 92.0, -70, 95));
		if (!C->HasAuthority()) C->ServerTestMove(Q);
		C->TeleportTo(Q, FRotator(0, (T - Q).Rotation().Yaw, 0), false, true);
		C->GetController()->SetControlRotation((T + FVector(0, 0, 74) - P.T.GetRotation().RotateVector(FVector(Half - 70.0, 0, 0)) - Q - FVector(0, 0, 72)).Rotation());
		return;
	}
	UE_LOG(LogTC, Display, TEXT("TCTEST brief: no table"));
}));
static FAutoConsoleCommandWithWorldAndArgs CTeam(TEXT("tc.team"), TEXT("tc.team [label]: who is at the briefing, and who would be the best of every kind"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	const ATCOffice* O = GSOf(W)->HQ();
	for (int32 k = 0; k < 5; ++k)
	{
		TArray<const FTCPerson*> L;
		for (const FTCPerson& P : O->People) if (P.Role == TCDuty::Team[k]) L.Add(&P);
		L.Sort([](const FTCPerson& P, const FTCPerson& Q) { return P.Sanity + P.Energy > Q.Sanity + Q.Energy; });
		FString S;
		for (int32 i = 0; i < FMath::Min(5, L.Num()); ++i)
		{
			const ATCNpc* N = O->Actor(L[i]->Id);
			S += FString::Printf(TEXT(" | %s %.0f%s%s"), *L[i]->Name, L[i]->Sanity + L[i]->Energy, !N ? TEXT(" (away)") : N->OnChair() ? TEXT(" SITS") : L[i]->Order == ETCTask::Hold ? TEXT(" COMES") : TEXT(""), N ? *FString::Printf(TEXT(" [%s %s]"), TC::TaskName(N->Task), *N->Activity.ToString()) : TEXT(""));
			if (N && N->OnChair()) S += FString::Printf(TEXT(" at %s"), *O->ToLocal(N->GetActorLocation()).ToCompactString());
		}
		UE_LOG(LogTC, Display, TEXT("TCTEST team %s: %s%s"), A.Num() ? *A[0] : TEXT(""), TC::RoleName(TCDuty::Team[k]), *S);
	}
}));
static FAutoConsoleCommandWithWorldAndArgs CCase(TEXT("tc.case"), TEXT("tc.case [kind 0-12]: somebody comes to me with a problem"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCCharacter* C = MeOf(W);
	if (!C) for (TActorIterator<ATCCharacter> It(W); It; ++It) C = *It;
	const bool b = C && UTCDuty::Get(W)->StartCase(C, int32(Arg(A, 0, -1)));
	UE_LOG(LogTC, Display, TEXT("TCTEST case: %s"), b ? TEXT("on the way") : TEXT("nobody fits"));
}));
static FAutoConsoleCommandWithWorldAndArgs CGoPeer(TEXT("tc.gopeer"), TEXT("tc.gopeer [cm] [degrees]: in front of the other Director, looking at them"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCCharacter* C = MeOf(W);
	for (TActorIterator<ATCCharacter> It(W); It; ++It)
	{
		if (*It == C) continue;
		const FVector T = It->GetActorLocation() + FVector(0, 0, 20);
		FVector P = T;
		for (int32 k = 0; k < 8; ++k)
		{
			P = T + FRotator(0, It->GetActorRotation().Yaw + Arg(A, 1, 35) + k * 45.f, 0).Vector() * Arg(A, 0, 300);
			FHitResult H;
			if (!W->LineTraceSingleByChannel(H, T, P, ECC_Visibility)) break;
		}
		if (!C->HasAuthority()) C->ServerTestMove(P);
		C->TeleportTo(P, FRotator(0, (T - P).Rotation().Yaw, 0), false, true);
		C->GetController()->SetControlRotation((T - P - FVector(0, 0, 72)).Rotation());
		return;
	}
}));
static FAutoConsoleCommandWithWorldAndArgs CGoCase(TEXT("tc.gocase"), TEXT("tc.gocase [1 = only turn around]: in front of somebody who came with a problem"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCCharacter* C = MeOf(W);
	for (TActorIterator<ATCNpc> It(W); It; ++It)
	{
		if (!It->bAsks) continue;
		const FVector T = It->GetActorLocation() + FVector(0, 0, 150);
		if (Arg(A, 0, 0) < 1)
		{
			const FVector P = It->GetActorLocation() + It->GetActorForwardVector() * 150.0 + FVector(0, 0, 95);
			if (!C->HasAuthority()) C->ServerTestMove(P);
			C->TeleportTo(P, FRotator(0, (T - P).Rotation().Yaw, 0), false, true);
		}
		C->GetController()->SetControlRotation((T - C->GetPawnViewLocation()).Rotation());
		UE_LOG(LogTC, Display, TEXT("TCTEST gocase: %s, %s, %.0f cm away, says '%s'"), *It->PersonName, TC::RoleName(It->Look.Role), FVector::Dist(It->GetActorLocation(), C->GetActorLocation()), *It->Bubble);
		return;
	}
	UE_LOG(LogTC, Display, TEXT("TCTEST gocase: nobody asks"));
}));
static FAutoConsoleCommandWithWorldAndArgs CDeedT(TEXT("tc.deeds"), TEXT("tc.deeds <n>: I have done everything n times"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W) { for (int32 i = 0; i < int32(ETCDeed::Count); ++i) for (TActorIterator<ATCCharacter> It(W); It; ++It) UTCDuty::Get(W)->Deed(*It, ETCDeed(i), int32(Arg(A, 0, 1))); }));
static FAutoConsoleCommandWithWorldAndArgs CMyRoom(TEXT("tc.myroom"), TEXT("tc.myroom [0 inside|1 at the door|2 at the shelf]: go to my own office"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCCharacter* C = MeOf(W);
	const ATCGameState* G = GSOf(W);
	const ATCOffice* O = G->HQ();
	const FTCDirector* D = TCDuty::Find(G, C->GetPlayerState()->GetPlayerName());
	const FTCRoom* R = D ? O->Rooms.FindByPredicate([&](const FTCRoom& Q) { return Q.Id == D->Room; }) : nullptr;
	if (!R) { UE_LOG(LogTC, Display, TEXT("TCTEST myroom: none")); return; }
	const int32 K = int32(Arg(A, 0, 0));
	FVector P = O->ToWorld(TCPlan::CellCenter(R->Floor, R->X, R->Y)) + FVector(0, 0, 95), T = P + FVector(100, 0, 0);
	if (K == 1) for (const FTCDoorDef& Q : O->Plan.Doors)
	{
		int32 F, X, Y, Dir;
		TCPlan::Unpack(Q.Edge, F, X, Y, Dir);
		const bool bA = R->Contains(X, Y), bB = R->Contains(X + (Dir == 0), Y + (Dir == 1));
		if (F != R->Floor || bA == bB) continue;
		const FVector Way = (Dir == 0 ? FVector(1, 0, 0) : FVector(0, 1, 0)) * (bA ? 1.0 : -1.0), Side(-Way.Y, Way.X, 0);
		P = O->ToWorld(Q.P + Way * 185.0 + Side * 60.0) + FVector(0, 0, 95);
		T = O->ToWorld(Q.P + Side * 70.0) + FVector(0, 0, 150);
	}
	if (K == 0) for (const FTCPiece& Q : O->Plan.Pieces) if (Q.Mesh && FString(Q.Mesh).EndsWith(TEXT("Duty_Desk")) && int32(Q.Key >> 22) == (R->Id & 1023)) { T = O->ToWorld(Q.T.GetLocation()) + FVector(0, 0, 80); P = O->ToWorld(Q.T.TransformPosition(FVector(255, 175, 95))); }
	if (K == 2) for (const FTCPiece& Q : O->Plan.Pieces) if (Q.Mesh && FString(Q.Mesh).EndsWith(TEXT("Duty_Shelf")) && int32(Q.Key >> 22) == (R->Id & 1023)) { T = O->ToWorld(Q.T.GetLocation()) + FVector(0, 0, 140); P = O->ToWorld(Q.T.TransformPosition(FVector(215, 0, 95))); }
	if (!C->HasAuthority()) C->ServerTestMove(P);
	C->TeleportTo(P, FRotator(0, (T - P).Rotation().Yaw, 0), false, true);
	C->GetController()->SetControlRotation((T - P - FVector(0, 0, 72)).Rotation());
}));
static FAutoConsoleCommandWithWorldAndArgs CBag(TEXT("tc.bag"), TEXT("tc.bag [label]: rounds loaded and in reserve of every Director, as this computer knows them"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	for (TActorIterator<ATCCharacter> It(W); It; ++It)
	{
		FString S;
		for (int32 i = 0; i < It->Bag.Num(); ++i) S += FString::Printf(TEXT(" %s%s %d/%d"), i == It->Held ? TEXT("*") : TEXT(""), *It->Bag[i].Id.ToString(), It->Bag[i].Mag, It->Bag[i].Spare);
		UE_LOG(LogTC, Display, TEXT("TCTEST bag %s %s%s:%s"), A.Num() ? *A[0] : TEXT("-"), It->GetPlayerState() ? *It->GetPlayerState()->GetPlayerName() : TEXT("?"), It->IsLocallyControlled() ? TEXT(" (me)") : TEXT(""), *S);
	}
}));
static FAutoConsoleCommandWithWorldAndArgs CSlope(TEXT("tc.slope"), TEXT("tc.slope <hostile> <tangled>: how quickly the damage falls the more shooters there are, on the difficulty of this world"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	using M = ATCTrollgeManager;
	M::SlopeHostile = Arg(A, 0, M::SlopeHostile); M::SlopeTangled = Arg(A, 1, M::SlopeTangled);
	const uint8 Df = GSOf(W) ? GSOf(W)->Rules.Difficulty : 1;
	FString S;
	for (int32 n : {1, 2, 3, 5, 8, 12, 20, 40}) S += FString::Printf(TEXT("  %d: %.0f/%.0f%%"), n, 100 * M::Softened(n, ETCPhase::Hostile, Df), 100 * M::Softened(n, ETCPhase::Tangled, Df));
	UE_LOG(LogTC, Display, TEXT("TCTEST slope, hostile/tangled by shooters:%s"), *S);
}));
static FAutoConsoleCommandWithWorldAndArgs CWhoKills(TEXT("tc.whokills"), TEXT("tc.whokills <x> <y> <count> <seconds> [phase]: Tangled ones at this place in HQ space; how long they last and who hurts them"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCGameState* G = GSOf(W);
	const UTCTerrain* T = UTCTerrain::Get(W);
	ATCOffice* O = G && G->Offices.IsValidIndex(int32(Arg(A, 5, 0))) ? G->Offices[int32(Arg(A, 5, 0))].Get() : nullptr;
	if (!O || !G->Trolls || !T) return;
	TArray<uint32> Ids;
	const int32 N = FMath::Max(1, int32(Arg(A, 2, 1)));
	const ETCPhase Ph = ETCPhase(FMath::Clamp(int32(Arg(A, 4, 3)), 0, 3));
	for (int32 i = 0; i < N; ++i)
	{
		const FVector P = O->ToWorld(FVector(Arg(A, 0, 0) + (i - N / 2) * 700, Arg(A, 1, 12000), 0));
		Ids.Add(G->Trolls->Trolls[G->Trolls->Spawn(T->Ground(P.X, P.Y), Ph)].Id);
	}
	G->Trolls->Tally.Reset();
	G->Trolls->bTally = true;
	const int32 PopWas = O->People.Num();
	const TSharedRef<TArray<float>> Hit = MakeShared<TArray<float>>(), Dead = MakeShared<TArray<float>>(), Close = MakeShared<TArray<float>>();
	Hit->Init(-1.f, N); Dead->Init(-1.f, N); Close->Init(1e9f, N);
	const double T0 = W->GetTimeSeconds();
	const float Sec = Arg(A, 3, 60);
	for (float t = .1f; t <= Sec; t += .1f)
	{
		FTimerHandle H;
		const bool bLast = t + .1f > Sec;
		W->GetTimerManager().SetTimer(H, FTimerDelegate::CreateLambda([=]
		{
			const float Now = float(W->GetTimeSeconds() - T0);
			for (int32 i = 0; i < N; ++i)
			{
				const int32 I = G->Trolls->IndexOf(Ids[i]);
				const FTCTroll* Q = G->Trolls->At(I);
				const bool bLives = Q && Q->Hp > 0.f && Q->Phase == Ph;
				if (bLives && FMath::Fmod(Now, 1.f) < .1f)
				{
					const FVector X = O->ToLocal(FVector(Q->P));
					UE_LOG(LogTC, Display, TEXT("TCTEST    %d at %.0f s: %.0f %.0f %.0f, state %d, %.0f health%s"), i, Now, X.X, X.Y, X.Z, int32(Q->State), Q->Hp, O->IsInside(FVector(Q->P), 0.f) ? TEXT(", INSIDE") : TEXT(""));
				}
				if (bLives)
				{
					if ((*Hit)[i] < 0.f && Q->Hp < Q->MaxHp) (*Hit)[i] = Now;
					const FIntRect& B = O->Plan.Bounds;
					const FVector L = O->ToLocal(FVector(Q->P));
					const double Dx = FMath::Max3(B.Min.X * 400.0 - L.X, 0.0, L.X - B.Max.X * 400.0), Dy = FMath::Max3(B.Min.Y * 400.0 - L.Y, 0.0, L.Y - B.Max.Y * 400.0);
					(*Close)[i] = FMath::Min((*Close)[i], float(FMath::Sqrt(Dx * Dx + Dy * Dy) / 100.0));
				}
				else if ((*Dead)[i] < 0.f) (*Dead)[i] = Now;
			}
			if (!bLast) return;
			G->Trolls->bTally = false;
			FString S;
			for (int32 i = 0; i < N; ++i) S += FString::Printf(TEXT(" [first hit after %.1f s, %s, came as close as %.0f m]"), (*Hit)[i], (*Dead)[i] < 0.f ? TEXT("still alive") : *FString::Printf(TEXT("dead %.1f s later"), (*Dead)[i] - FMath::Max(0.f, (*Hit)[i])), (*Close)[i]);
			UE_LOG(LogTC, Display, TEXT("TCTEST whokills:%s | people %d -> %d"), *S, PopWas, O->People.Num());
			float Life = 0.f; int32 Fell = 0, Hits = 0;
			for (int32 i = 0; i < N; ++i) if ((*Hit)[i] >= 0.f) { ++Hits; if ((*Dead)[i] >= 0.f) { ++Fell; Life += (*Dead)[i] - (*Hit)[i]; } }
			UE_LOG(LogTC, Display, TEXT("TCTEST lasted %.1f s on average after the first hit (%d of %d hit ones fell) | people %d -> %d"), Life / FMath::Max(1, Fell), Fell, Hits, PopWas, O->People.Num());
			float Sum = 0.f;
			for (const auto& X : G->Trolls->Tally) if (!X.Key.StartsWith(TEXT("~"))) Sum += X.Value;
			TArray<TPair<FString, float>> L;
			for (const auto& X : G->Trolls->Tally) L.Add({X.Key, X.Value});
			L.Sort([](const auto& X, const auto& Y) { return X.Value > Y.Value; });
			for (const auto& X : L) if (X.Key.StartsWith(TEXT("~"))) UE_LOG(LogTC, Display, TEXT("TCTEST    %s: %.0f"), *X.Key.Mid(1), X.Value) else UE_LOG(LogTC, Display, TEXT("TCTEST    %s: %.0f damage, %.0f%%"), *X.Key, X.Value, 100.f * X.Value / FMath::Max(1.f, Sum));
		}), t, false);
	}
}));
static FAutoConsoleCommandWithWorldAndArgs CLoners(TEXT("tc.loners"), TEXT("tc.loners <label> [seconds to watch]: how docile Trollge are spread, and how long the lonely ones stand still"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCGameState* G = GSOf(W);
	if (!G || !G->Trolls) return;
	auto Report = [G](const FString& Label)
	{
		int32 N[2] = {0, 0}, Alone[2] = {0, 0}, Seek = 0, Herd = 0;
		double Sum[2] = {0, 0};
		for (const FTCTroll& T : G->Trolls->Trolls)
		{
			if (T.Phase != ETCPhase::Docile || T.Hp <= 0.f) continue;
			double L = 1e18;
			for (const FTCTroll& Q : G->Trolls->Trolls) if (Q.Id != T.Id && Q.Phase == ETCPhase::Docile && Q.Hp > 0.f) L = FMath::Min(L, FVector::DistSquared2D(FVector(T.P), FVector(Q.P)));
			L = FMath::Sqrt(L);
			++N[T.bLoner];
			Alone[T.bLoner] += L > 11000.0;
			Sum[T.bLoner] += FMath::Min(L, 1e6);
			Seek += T.bLoner && T.bSeek;
			Herd += T.Group != INDEX_NONE;
		}
		UE_LOG(LogTC, Display, TEXT("TCTEST loners %s: %d wander alone (%d further than 110 m from the next, %.0f m on average, %d on the way to somebody), %d as before (%d in herds, %d further than 110 m)"), *Label, N[1], Alone[1], N[1] ? Sum[1] / N[1] / 100.0 : 0.0, Seek, N[0], Herd, Alone[0]);
	};
	Report(A.Num() ? A[0] : FString());
	const float Sec = Arg(A, 1, 0);
	if (Sec <= 0.f) return;
	struct FWatch { FVector3f P; float Still = 0.f; };
	const TSharedRef<TMap<uint32, FWatch>> Was = MakeShared<TMap<uint32, FWatch>>();
	const TSharedRef<TArray<float>> Breaks = MakeShared<TArray<float>>();
	for (float t = .1f; t <= Sec; t += .1f)
	{
		FTimerHandle H;
		const bool bLast = t + .1f > Sec;
		W->GetTimerManager().SetTimer(H, FTimerDelegate::CreateLambda([=]
		{
			for (const FTCTroll& T : G->Trolls->Trolls)
			{
				if (!T.bLoner || T.Phase != ETCPhase::Docile || !T.bNear) continue;
				FWatch* Q = Was->Find(T.Id);
				if (!Q) { Was->Add(T.Id, {T.P, -100.f}); continue; }                    // only breaks seen from the start count
				if (FVector3f::DistSquared2D(Q->P, T.P) < 4.f) Q->Still += .1f;
				else { if (Q->Still > .35f) Breaks->Add(Q->Still); Q->Still = 0.f; }
				Q->P = T.P;
			}
			if (!bLast) return;
			Breaks->Sort();
			double S = 0;
			for (float B : *Breaks) S += B;
			UE_LOG(LogTC, Display, TEXT("TCTEST loners watched for %.0f s: %d of them near, %d breaks, shortest %.1f s, middle %.1f s, longest %.1f s"), Sec, Was->Num(), Breaks->Num(), Breaks->Num() ? (*Breaks)[0] : 0.f, Breaks->Num() ? (*Breaks)[Breaks->Num() / 2] : 0.f, Breaks->Num() ? Breaks->Last() : 0.f);
		}), t, false);
	}
}));
static FAutoConsoleCommandWithWorldAndArgs CFloaters(TEXT("tc.floaters"), TEXT("tc.floaters <seconds>: watch for people inside the HQ who do not stand on the floor"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	const TSharedRef<TMap<FString, int32>> Seen = MakeShared<TMap<FString, int32>>();
	for (float t = .5f; t <= Arg(A, 0, 30); t += .5f)
	{
		FTimerHandle H;
		const bool bLast = t + .5f > Arg(A, 0, 30);
		W->GetTimerManager().SetTimer(H, FTimerDelegate::CreateLambda([=]
		{
			const ATCGameState* G = GSOf(W);
			for (const TWeakObjectPtr<ATCNpc>& N : G->Npcs)
			{
				if (!N.IsValid() || N->bDead || N->bLimp || N->Vehicle || N->AirMode || N->Activity != NAME_None) continue;
				const FVector L = G->HQ()->ToLocal(N->GetActorLocation());
				if (!G->HQ()->IsInside(N->GetActorLocation()) || (FMath::Abs(L.X) < 430 && FMath::Abs(L.Y) < 430)) continue;        // the stairs
				const double Off = L.Z - FMath::FloorToDouble((L.Z + 40.0) / 440.0) * 440.0;
				if (Off < 28.0) continue;
				int32& C = Seen->FindOrAdd(N->PersonName);
				if (C++ == 0)
				{
					FHitResult Hit;
					FCollisionQueryParams Q(SCENE_QUERY_STAT(Floaters), false, N.Get());
					const FVector P = N->GetActorLocation();
					const bool b = W->LineTraceSingleByChannel(Hit, P + FVector(0, 0, 95), P - FVector(0, 0, 190), ECC_GameTraceChannel2, Q);
					UE_LOG(LogTC, Display, TEXT("TCTEST floater %s %s at %.0f %.0f, %.0f cm up, over %s %s inside %d | %s"), *N->PersonName, TC::TaskName(N->Task), L.X, L.Y, Off, b ? *GetNameSafe(Hit.GetActor()) : TEXT("nothing"), b && Hit.GetComponent() && Cast<UStaticMeshComponent>(Hit.GetComponent()) ? *GetNameSafe(Cast<UStaticMeshComponent>(Hit.GetComponent())->GetStaticMesh()) : TEXT("-"), Hit.bStartPenetrating, *N->TravelInfo());
				}
			}
			if (bLast) { int32 S = 0; for (const auto& X : *Seen) S += X.Value; UE_LOG(LogTC, Display, TEXT("TCTEST floaters: %d people, %d sightings"), Seen->Num(), S); }
		}), t, false);
	}
}));
static FAutoConsoleCommandWithWorldAndArgs CFacePiece(TEXT("tc.facepiece"), TEXT("tc.facepiece <mesh name part> [distance] [n-th closest] [height]: stand in front of a piece of office furniture and look at it"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	APlayerController* PC = W->GetFirstPlayerController();
	ATCCharacter* C = PC ? Cast<ATCCharacter>(PC->GetPawn()) : nullptr;
	const ATCOffice* O = C ? ATCOffice::Closest(W, C->GetActorLocation()) : nullptr;
	if (!O || !A.Num()) return;
	TArray<TPair<double, const FTCPiece*>> L;
	for (const FTCPiece& P : O->Plan.Pieces) if (P.Key && FString(P.Mesh).Contains(A[0])) L.Add({FVector::DistSquared(O->ToWorld(P.T.GetLocation()), C->GetActorLocation()), &P});
	L.Sort([](const auto& X, const auto& Y) { return X.Key < Y.Key; });
	const int32 N = int32(Arg(A, 2, 0));
	if (!L.IsValidIndex(N)) return;
	const FTCPiece& P = *L[N].Value;
	const FVector At = O->ToWorld(P.T.GetLocation() + P.T.GetRotation().RotateVector(FVector(Arg(A, 1, 260), 0, 0)));
	if (!C->HasAuthority()) C->ServerTestMove(At + FVector(0, 0, 92));
	C->TeleportTo(At + FVector(0, 0, 92), FRotator::ZeroRotator, false, true);
	const UStaticMesh* M = TCCat::Mesh(P.Mesh);
	const FVector To = O->ToWorld(P.T.TransformPosition(M ? M->GetBoundingBox().GetCenter() : FVector::ZeroVector)) + FVector(0, 0, Arg(A, 3, 0));
	PC->SetControlRotation((To - (At + FVector(0, 0, 156))).Rotation());
	UE_LOG(LogTC, Display, TEXT("TCTEST facepiece %s at %s"), P.Mesh, *P.T.GetLocation().ToCompactString());
}));
static FAutoConsoleCommandWithWorldAndArgs CToolState(TEXT("tc.tool"), TEXT("tc.tool [label]: what the manipulation gun sees and holds"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	const ATCCharacter* C = MeOf(W);
	if (!C) return;
	const FTCBuildState& B = C->Build;
	UE_LOG(LogTC, Display, TEXT("TCTEST tool %s: weapon %s, piece %u %s, look %s, held %s at %s"), A.Num() ? *A[0] : TEXT(""), C->Slot() ? *C->Slot()->Id.ToString() : TEXT("-"), B.Piece, B.Piece ? *B.PieceName : TEXT("-"), B.Look.IsValid() ? *B.Look->Id.ToString() : TEXT("-"), B.Held.IsValid() ? *B.Held->Id.ToString() : TEXT("-"), B.Held.IsValid() ? *B.Held->GetActorLocation().ToCompactString() : TEXT("-"));
}));
static FAutoConsoleCommandWithWorldAndArgs CTake(TEXT("tc.take"), TEXT("tc.take <mesh name part> <dx> <dy> [turn] [how 0-2]: take the piece of furniture closest to me and put it down somewhere else, through the server calls of the tool"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	ATCGameState* G = GSOf(W);
	ATCCharacter* C = W->GetFirstPlayerController() ? Cast<ATCCharacter>(W->GetFirstPlayerController()->GetPawn()) : nullptr;
	ATCOffice* O = C ? ATCOffice::Closest(W, C->GetActorLocation()) : nullptr;
	if (!O || !A.Num()) return;
	const FTCPiece* Best = nullptr;
	double Least = 1e18;
	for (const FTCPiece& P : O->Plan.Pieces)
	{
		if (!P.Key || !FString(P.Mesh).Contains(A[0])) continue;
		const double D = FVector::DistSquared(O->ToWorld(P.T.GetLocation()), C->GetActorLocation());
		if (D < Least) { Least = D; Best = &P; }
	}
	if (!Best) { UE_LOG(LogTC, Display, TEXT("TCTEST take: no %s here"), *A[0]); return; }
	const uint32 Key = Best->Key;
	const FTransform T = Best->T;
	const int32 SpotsWas = O->Spots.Num(), PiecesWas = O->Plan.Pieces.Num();
	const double T0 = FPlatformTime::Seconds();
	C->ServerTakePiece_Implementation(O, Key, uint8(Arg(A, 4, 0)));
	const double Ms = (FPlatformTime::Seconds() - T0) * 1000.0;
	ATCBuildable* B = C->Handed;
	if (B && B->Key == Key) C->ServerMoveObject_Implementation(B, FTransform(T.GetRotation() * FQuat(FRotator(0, Arg(A, 3, 0), 0)), O->ToWorld(T.GetLocation() + FVector(Arg(A, 1, 0), Arg(A, 2, 0), 0))), true, false);
	UE_LOG(LogTC, Display, TEXT("TCTEST take %s: %s, pieces %d -> %d, places %d -> %d (its own %d), %.1f ms"), *A[0], B && B->Key == Key ? *B->Id.ToString() : TEXT("gone"), PiecesWas, O->Plan.Pieces.Num(), SpotsWas, O->Spots.Num(), B ? B->Kit.Num() : 0, Ms);
}));
