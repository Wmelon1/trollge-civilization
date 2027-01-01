#include "TrollgeCivilization.h"
#include "TCArcade.h"
#include "TCCatalog.h"
#include "TCCharacter.h"
#include "TCDialogue.h"
#include "TCDuty.h"
#include "TCFun.h"
#include "TCGameState.h"
#include "TCNpc.h"
#include "TCOffice.h"
#include "TCPet.h"
#include "TCPlay.h"
#include "TCPlayerController.h"
#include "TCProfile.h"
#include "TCSettings.h"
#include "TCTrollge.h"
#include "TCUpdate.h"
#include "TCVehicle.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Containers/Ticker.h"
#include "DynamicRHI.h"
#include "RenderTimer.h"
#include "RenderingThread.h"

/** Commands for the scripted tests of everything that is not work. */
namespace
{
	ATCCharacter* FunMe(UWorld* W) { return W && W->GetFirstPlayerController() ? Cast<ATCCharacter>(W->GetFirstPlayerController()->GetPawn()) : nullptr; }
	float FunArg(const TArray<FString>& A, int32 I, float D) { return A.IsValidIndex(I) ? FCString::Atof(*A[I]) : D; }
	ATCPool* FunTable(UWorld* W)
	{
		const ATCCharacter* C = FunMe(W);
		if (C && C->Pool) return C->Pool;
		ATCPool* Best = nullptr;
		for (TActorIterator<ATCPool> It(W); It; ++It) if (!Best || (C && FVector::DistSquared(It->GetActorLocation(), C->GetActorLocation()) < FVector::DistSquared(Best->GetActorLocation(), C->GetActorLocation()))) Best = *It;
		return Best;
	}
	void FunStand(ATCCharacter* C, const FVector& At, const FVector& Look)
	{
		if (!C->HasAuthority()) C->ServerTestMove(At + FVector(0, 0, 92));
		C->TeleportTo(At + FVector(0, 0, 92), FRotator(0, (Look - At).Rotation().Yaw, 0), false, true);
		if (AController* K = C->GetController()) K->SetControlRotation((Look - (At + FVector(0, 0, 155))).Rotation());
	}
	/** A camera of its own, looking at something. */
	void FunCam(UWorld* W, const FVector& From, const FVector& At, float Fov)
	{
		static TWeakObjectPtr<ACameraActor> Cam;
		if (!Cam.IsValid()) { Cam = W->SpawnActor<ACameraActor>(); Cam->GetCameraComponent()->bConstrainAspectRatio = false; }
		Cam->SetActorLocationAndRotation(From, (At - From).Rotation());
		Cam->GetCameraComponent()->SetFieldOfView(Fov);
		if (APlayerController* PC = W->GetFirstPlayerController()) PC->SetViewTarget(Cam.Get());
	}
}
#define FUN(Var, Name, Help) static FAutoConsoleCommandWithWorldAndArgs Var(TEXT(Name), TEXT(Help), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)

FUN(FunReport, "tc.report", "tc.report [tip]: writes the morning report now, or clicks a suggestion")
{
	ATCGameState* GS = W->GetGameState<ATCGameState>();
	if (A.Num()) { UE_LOG(LogTC, Display, TEXT("TCTEST tip %s: %s"), *A[0], *TCReport::Do(FunMe(W), FCString::Atoi(*A[0]))); return; }
	TCReport::Tick(GS, true);
	for (const FString& S : GS->Report.News) UE_LOG(LogTC, Display, TEXT("TCTEST report: %s"), *S);
	for (const FTCCash& C : GS->Report.Cash) UE_LOG(LogTC, Display, TEXT("TCTEST report money: %s %+.0f"), TCReport::CashName(C.What), C.Amount);
	UE_LOG(LogTC, Display, TEXT("TCTEST report money: together %+.0f"), GS->Report.CashSum);
	for (const FTCLow& L : GS->Report.Low) UE_LOG(LogTC, Display, TEXT("TCTEST report low: %s in %.1f h"), *L.What, L.Hours);
	for (const FTCTip& T : GS->Report.Tips) UE_LOG(LogTC, Display, TEXT("TCTEST report tip: %s (%s)"), *T.Text, *T.Why);
}));
FUN(FunAward, "tc.award", "tc.award <id> [n]: an achievement for me; without arguments a list")
{
	const UTCProfile* P = UTCProfile::Get();
	if (A.Num()) if (const ATCCharacter* C = FunMe(W)) TCAwards::Give(C, FName(*A[0]), int32(FunArg(A, 1, 1)), A.IsValidIndex(2));
	FString S;
	for (const auto& Q : P->Count) S += FString::Printf(TEXT(" %s %d%s"), *Q.Key.ToString(), Q.Value, P->Has(Q.Key) ? TEXT("*") : TEXT(""));
	UE_LOG(LogTC, Display, TEXT("TCTEST awards %d:%s | lost offices %d"), P->Done.Num(), *S, P->Lost.Num());
}));
FUN(FunStyle, "tc.style", "tc.style <coat> <plate> <finish>: puts it on, unlocked or not")
{
	FTCStyle S;
	S.Coat = uint8(FunArg(A, 0, 0)); S.Plate = uint8(FunArg(A, 1, 0)); S.Finish = uint8(FunArg(A, 2, 0));
	if (ATCCharacter* C = FunMe(W)) C->ServerStyle(S);
}));
FUN(FunWardrobe, "tc.wardrobe", "achievements and clothes")
{
	if (ATCCharacter* C = FunMe(W)) if (C->PC()) C->PC()->OpenAwards();
}));
FUN(FunArcade, "tc.arcade", "tc.arcade <0 state | 1 plays by itself | 2 open it | 3 lose>")
{
	const int32 K = int32(FunArg(A, 0, 0));
	if (K == 1) STCArcade::bSelf = !STCArcade::bSelf;
	else if (K == 2) { if (ATCCharacter* C = FunMe(W)) if (C->PC()) C->PC()->Open(ETCPanel::Arcade); }
	else if (K == 3) STCArcade::Stop();
	UE_LOG(LogTC, Display, TEXT("TCTEST arcade: %s"), *STCArcade::State());
}));
FUN(FunPool, "tc.pool", "tc.pool <go | join | leave | aim | shoot [yaw power] | good | sim | state>")
{
	ATCPool* T = FunTable(W);
	ATCCharacter* C = FunMe(W);
	const FString K = A.Num() ? A[0] : FString(TEXT("state"));
	if (!T || !C) { UE_LOG(LogTC, Display, TEXT("TCTEST pool: no table")); return; }
	if (K == TEXT("go")) { const FVector P = T->GetActorTransform().TransformPosition(FVector(FunArg(A, 1, -190), FunArg(A, 2, 0), 0)); FunStand(C, P, T->GetActorLocation() + FVector(0, 0, 80)); }
	else if (K == TEXT("join")) C->ServerDuty(9, T, FVector::ZeroVector);
	else if (K == TEXT("leave")) C->PC()->ServerPool(1, 0, 0, FVector2f::ZeroVector);
	else if (K == TEXT("aim")) { float Y, P; if (T->Advice(Y, P)) T->MyYaw = Y; T->MyPitch = FunArg(A, 1, 24); T->MyPower = FunArg(A, 2, 0); }
	else if (K == TEXT("shoot")) { T->MyYaw = FunArg(A, 1, 0); C->PC()->ServerPool(2, FunArg(A, 1, 0), FunArg(A, 2, .8f), FVector2f(FunArg(A, 3, 0), FunArg(A, 4, 0))); }
	else if (K == TEXT("good")) { float Y = 0, P = .5f; const bool b = T->Advice(Y, P); if (!b) { Y = FMath::FRandRange(-180.f, 180.f); P = .6f; } T->MyYaw = Y; C->PC()->ServerPool(2, Y, P, FVector2f(0, .2f)); }
	else if (K == TEXT("sim"))
	{
		// the same stroke twice has to end the same way, and nothing may leave the table
		int32 In = 0, Out = 0, Differ = 0;
		double Long = 0.0, Ms = FPlatformTime::Seconds();
		for (int32 i = 0; i < 40; ++i)
		{
			TArray<FTCBall> L, R[2];
			FTCPoolSim::Rack(L);
			FTCStroke S;
			S.Yaw = FMath::FRandRange(-180.f, 180.f) * (i % 2 ? 1.f : .03f); S.Power = FMath::FRandRange(.2f, 1.f); S.Spin = FVector2f(FMath::FRandRange(-.8f, .8f), FMath::FRandRange(-.8f, .8f));
			for (int32 k = 0; k < 2; ++k)
			{
				FTCPoolSim Q;
				Q.Set(L);
				Q.Strike(S);
				while (Q.bMoving) Q.Run(k ? .016 : .033);
				Q.Get(R[k]);
				Long = FMath::Max(Long, Q.T);
			}
			for (int32 b = 0; b < 16; ++b)
			{
				In += R[0][b].bIn;
				Out += !R[0][b].bIn && (FMath::Abs(R[0][b].P.X) > 112.f || FMath::Abs(R[0][b].P.Y) > 56.f);
				Differ += R[0][b].bIn != R[1][b].bIn || (R[0][b].P - R[1][b].P).Size() > .01f;
			}
		}
		UE_LOG(LogTC, Display, TEXT("TCTEST pool sim: 40 strokes, %d balls in pockets, %d outside, %d differ, longest %.1f s, %.0f ms"), In, Out, Differ, Long, (FPlatformTime::Seconds() - Ms) * 1000.0);
	}
	FString S;
	int32 In = 0;
	for (int32 i = 1; i < 16; ++i) In += T->Balls[i].bIn;
	for (const FTCPoolPlayer& P : T->Players) S += FString::Printf(TEXT(" [%s %d, run %d, best %d]"), *P.Name, P.Points, P.Run, P.Best);
	uint32 H = 0;
	for (const FTCBall& B : T->Balls) H = HashCombineFast(H, GetTypeHash(FIntPoint(FMath::RoundToInt32(B.P.X * 10), FMath::RoundToInt32(B.P.Y * 10))) + B.bIn);
	UE_LOG(LogTC, Display, TEXT("TCTEST pool %s: turn %d%s, %d down, white %.1f %.1f, balls %08x, %s, say '%s'"), *K, T->Turn, *S, In, T->Balls[0].P.X, T->Balls[0].P.Y, H, T->Rolling() ? TEXT("rolling") : TEXT("still"), *T->Say);
}));
FUN(FunRange, "tc.lane", "tc.lane <go | start | shoot | state>")
{
	ATCRange* R = nullptr;
	for (TActorIterator<ATCRange> It(W); It; ++It) R = *It;
	ATCCharacter* C = FunMe(W);
	const FString K = A.Num() ? A[0] : FString(TEXT("state"));
	if (!R || !C) { UE_LOG(LogTC, Display, TEXT("TCTEST range: there is none")); return; }
	if (K == TEXT("go"))
	{
		// behind the first bench, looking down the lane
		for (const FTCPiece& P : W->GetGameState<ATCGameState>()->HQ()->Plan.Pieces) if (P.Mesh && FCString::Strstr(P.Mesh, TEXT("SM_Rng_Counter")) && int32(P.Key >> 22) == (R->Room & 0x3FF))
		{
			const FTransform T(P.T.GetRotation(), W->GetGameState<ATCGameState>()->HQ()->ToWorld(P.T.GetLocation()));
			FunStand(C, T.TransformPosition(FVector(FunArg(A, 1, -85), FunArg(A, 2, 0), 0)), T.TransformPosition(FVector(900, FunArg(A, 2, 0), 110)));
			break;
		}
	}
	else if (K == TEXT("start")) C->ServerDuty(11, R, FVector::ZeroVector);
	else if (K == TEXT("shoot"))
	{
		FVector At;
		if (R->Best(At)) { if (AController* Q = C->GetController()) Q->SetControlRotation((At - C->AimFrom()).Rotation()); C->bForceFire = true; FTimerHandle H; W->GetTimerManager().SetTimer(H, FTimerDelegate::CreateWeakLambda(C, [C] { C->bForceFire = false; }), .09f, false); }
	}
	FString S;
	for (const FTCShooter& X : R->Shooters) S += FString::Printf(TEXT(" [%s %d, %d/%d]"), *X.Name, X.Points, X.Hits, X.Shots);
	UE_LOG(LogTC, Display, TEXT("TCTEST range %s: room %d, %d targets, stage %d, %d s%s, mag %d spare %d"), *K, R->Room, R->Targets(), R->Stage, R->Left, *S, C->Slot() ? C->Slot()->Mag : 0, C->Slot() ? C->Slot()->Spare : 0);
}));
FUN(FunCat, "tc.cat", "tc.cat <stay | out | 0-6 [bearing] | skip | cam | pet | see | state>")
{
	UTCDuty* D = UTCDuty::Get(W);
	const FString K = A.Num() ? A[0] : FString(TEXT("state"));
	if (K == TEXT("stay") || K == TEXT("out")) { D->Cat = K == TEXT("stay") ? 1 : 2; D->bCat = true; UTCPlay::Get(W)->Sync(); }
	ATCCat* C = nullptr;
	for (TActorIterator<ATCCat> It(W); It; ++It) C = *It;
	if (!C) { UE_LOG(LogTC, Display, TEXT("TCTEST cat: there is none")); return; }
	bool b = true;
	if (K == TEXT("pet")) { if (ATCCharacter* Me = FunMe(W)) Me->ServerDuty(12, C, FVector::ZeroVector); }
	else if (K == TEXT("see")) { if (ATCCharacter* Me = FunMe(W)) FunStand(Me, FVector(C->GetActorLocation().X, C->GetActorLocation().Y, W->GetGameState<ATCGameState>()->HQ()->GetActorLocation().Z + W->GetGameState<ATCGameState>()->HQ()->FloorAt(C->GetActorLocation().Z + 20) * double(TC::Storey)) + FRotator(0, C->GetActorRotation().Yaw + FunArg(A, 1, 0), 0).Vector() * FunArg(A, 2, 130), C->GetActorLocation() + FVector(0, 0, 15)); }
	else if (K == TEXT("cam")) FunCam(W, C->GetActorLocation() + FRotator(0, C->GetActorRotation().Yaw + FunArg(A, 1, 30), 0).Vector() * FunArg(A, 2, 95) + FVector(0, 0, FunArg(A, 3, 45)), C->GetActorLocation() + FVector(0, 0, 14), FunArg(A, 4, 50));
	else if (K == TEXT("skip")) C->Skip();
	else if (FChar::IsDigit(K[0])) { b = false; for (int32 i = 0; i < 12 && !b; ++i) b = C->Send(FCString::Atoi(*K), FunArg(A, 1, 0)); }
	UE_LOG(LogTC, Display, TEXT("TCTEST cat %s %s: %s"), *K, b ? TEXT("ok") : TEXT("FAILED"), *C->State());
}));
FUN(FunTroy, "tc.troy", "tc.troy <hire | see | say words | state>")
{
	UTCDuty* D = UTCDuty::Get(W);
	const FString K = A.Num() ? A[0] : FString(TEXT("state"));
	ATCOffice* HQ = W->GetGameState<ATCGameState>()->HQ();
	const bool bHired = K == TEXT("hire") && D->Hire();                  // a log line is not there in the finished game
	if (K == TEXT("hire")) UE_LOG(LogTC, Display, TEXT("TCTEST troy hired %d"), bHired);
	ATCNpc* N = nullptr;
	for (TActorIterator<ATCNpc> It(W); It; ++It) if (It->Look.bTroll) N = *It;
	if (!N) { UE_LOG(LogTC, Display, TEXT("TCTEST troy: not here, state %d, day %d"), D->Troy, D->TroyDay); return; }
	if (K == TEXT("see")) FunStand(FunMe(W), N->GetActorLocation() + FRotator(0, N->GetActorRotation().Yaw + FunArg(A, 1, 25), 0).Vector() * FunArg(A, 2, 220), N->GetActorLocation() + FVector(0, 0, 120));
	if (K == TEXT("cam")) FunCam(W, N->GetActorLocation() + FRotator(0, N->GetActorRotation().Yaw + FunArg(A, 1, 30), 0).Vector() * FunArg(A, 2, 230) + FVector(0, 0, FunArg(A, 3, 150)), N->GetActorLocation() + FVector(0, 0, 118), FunArg(A, 4, 70));
	FString Said;
	if (K == TEXT("say")) { FString S; for (int32 i = 1; i < A.Num(); ++i) S += (i > 1 ? TEXT(" ") : TEXT("")) + A[i]; TArray<FString> O; Said = TCDialogue::Reply(N, FunMe(W), S, O); }
	const FTCPerson* P = HQ->Person(N->PersonId);
	UE_LOG(LogTC, Display, TEXT("TCTEST troy %s: %s, %s, food %.0f energy %.0f, %s, at %s%s%s"), *K, *N->PersonName, TC::TaskName(N->Task), P ? P->Food : -1.f, P ? P->Energy : -1.f, *N->Activity.ToString(), *N->GetActorLocation().ToCompactString(), Said.IsEmpty() ? TEXT("") : TEXT(" | "), *Said);
}));
FUN(FunFall, "tc.fall", "tc.fall [1]: everybody in the office is gone; 1 = only remember an office for this world")
{
	ATCGameState* GS = W->GetGameState<ATCGameState>();
	if (FunArg(A, 0, 0) > 0) { GS->Memory.Name = TEXT("Harlow Data Center"); GS->Memory.Day = 41; GS->Memory.People = 212; GS->Memory.Kills = 1893; return; }
	ATCOffice* HQ = GS->HQ();
	for (const auto& Q : HQ->Actors) if (Q.Value.IsValid()) Q.Value->Destroy();
	HQ->Actors.Reset();
	HQ->People.Reset();
}));
FUN(FunWords, "tc.words", "every room has to be understood by its own name")
{
	int32 Bad1 = 0;
	for (int32 i = int32(ETCRoom::Corridor); i < int32(ETCRoom::Count); ++i)
	{
		const ETCRoom R = ETCRoom(i);
		if (R == ETCRoom::Stairs) continue;
		for (const TCHAR* F : {TEXT("build a %s"), TEXT("we need a new %s, please")})
		{
			const FString S = FString(F).Replace(TEXT("%s"), *FString(TC::RoomName(R)).ToLower());
			if (TCDialogue::Room(S) != R) { ++Bad1; UE_LOG(LogTC, Display, TEXT("TCTEST words: '%s' is understood as %s"), *S, TC::RoomName(TCDialogue::Room(S))); }
		}
	}
	UE_LOG(LogTC, Display, TEXT("TCTEST words: %d misunderstood"), Bad1);
}));
FUN(FunOpt, "tc.opt", "tc.opt <crowd|bodies|light|shadows|air|coarse|preset> <value>: a performance option, not stored")
{
	UTCSettings& S = UTCSettings::Get();
	const FString K = A.Num() ? A[0] : FString();
	const int32 V = int32(FunArg(A, 1, 1));
	if (K == TEXT("crowd")) S.bCalmCrowd = V > 0;
	else if (K == TEXT("bodies")) S.bFewBodies = V > 0;
	else if (K == TEXT("light")) S.bPlainLight = V > 0;
	else if (K == TEXT("shadows")) S.bPlainShadows = V > 0;
	else if (K == TEXT("air")) S.bClearAir = V > 0;
	else if (K == TEXT("coarse")) S.Coarse = V;
	else if (K == TEXT("preset")) S.Preset(V);
	S.Apply(W);
}));
extern double GTCPeopleSeconds;
FUN(FunPerf, "tc.cost", "tc.cost <label>: milliseconds over the next 3 seconds: frame, game, render thread, graphics card")
{
	struct FSum { double T0 = 0, G = 0, R = 0, P = 0; int32 N = 0; FString L; };
	TSharedRef<FSum> S = MakeShared<FSum>();
	S->T0 = FPlatformTime::Seconds();
	const double P0 = GTCPeopleSeconds;
	TWeakObjectPtr<UWorld> Ww = W;
	S->L = A.Num() ? A[0] : TEXT("");
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([S, P0, Ww](float)
	{
		S->G += FPlatformTime::ToMilliseconds(GGameThreadTime);
		S->R += FPlatformTime::ToMilliseconds(GRenderThreadTime);
		S->P += FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles());
		++S->N;
		const double T = FPlatformTime::Seconds() - S->T0;
		if (T < 3.0) return true;
		int32 Slow = 0;
		TMap<TCHAR, int32> Why;
		if (const ATCGameState* GS = Ww.IsValid() ? ATCGameState::Get(Ww.Get()) : nullptr) for (const TWeakObjectPtr<ATCNpc>& Q : GS->Npcs) if (Q.IsValid()) { if (Q->GetActorTickInterval() > 0.f) ++Slow; else ++Why.FindOrAdd(Q->EaseWhy); }
		FString Ws;
		for (const auto& X : Why) Ws += FString::Printf(TEXT(" %c%d"), X.Key, X.Value);
		UE_LOG(LogTC, Display, TEXT("TCTEST perf %-22s %5.1f fps  frame %5.2f  game %5.2f  render %5.2f  gpu %5.2f  people %5.2f  trollge %5.2f  slowed %d, full:%s"), *S->L, S->N / T, T * 1000 / S->N, S->G / S->N, S->R / S->N, S->P / S->N, (GTCPeopleSeconds - P0) * 1000 / S->N, Ww.IsValid() && ATCGameState::Get(Ww.Get())->Trolls ? ATCGameState::Get(Ww.Get())->Trolls->LastMs : 0.f, Slow, *Ws);
		return false;
	}));
}));
FUN(FunScores, "tc.scores", "the lists of the best")
{
	const ATCGameState* GS = W->GetGameState<ATCGameState>();
	for (int32 g = 0; g < int32(ETCGame::Count); ++g) { FString S; for (const FTCScore& X : TCScores::Top(GS, ETCGame(g))) S += FString::Printf(TEXT(" %s %d,"), *X.Name, X.Points); UE_LOG(LogTC, Display, TEXT("TCTEST scores %s:%s"), TCScores::Name(ETCGame(g)), *S); }
}));
FUN(FunRoom, "tc.addroom", "tc.addroom <name of a room> [w h]: finds a place for it and builds it at once")
{
	ATCOffice* HQ = W->GetGameState<ATCGameState>()->HQ();
	const ETCRoom T = A.Num() ? TCDialogue::Room(A[0].Replace(TEXT("_"), TEXT(" "))) : ETCRoom::Range;
	const FTCRoomDef* D = TCCat::Room(T);
	FTCRoom R;
	FString Why = TEXT("no space");
	bool b = false;
	for (int32 k = 0; k < 4 && !b && D; ++k)
	{
		if (HQ->AutoPlace(T, int32(FunArg(A, 1, D->MinW)), int32(FunArg(A, 2, D->MinH)), R)) b = HQ->AddRoom(R, true, Why);
		else if (HQ->AutoPlace(ETCRoom::Corridor, 1, 4, R)) HQ->AddRoom(R, true, Why);
		else HQ->DigFloor(true, Why);
	}
	UE_LOG(LogTC, Display, TEXT("TCTEST addroom %s: %s, floor %d at %d %d, %d x %d"), TC::RoomName(T), b ? TEXT("ok") : *Why, R.Floor, R.X, R.Y, R.W, R.H);
}));
FUN(FunView, "tc.roomview", "tc.roomview <name of a room> [corner 0-3] [height] [fov]: a camera in the corner of a room, for pictures")
{
	const ATCOffice* HQ = W->GetGameState<ATCGameState>()->HQ();
	const ETCRoom T = A.Num() ? TCDialogue::Room(A[0].Replace(TEXT("_"), TEXT(" "))) : ETCRoom::Range;
	for (const FTCRoom& R : HQ->Rooms) if (R.Type == T && R.Built >= 1.f)
	{
		const int32 K = int32(FunArg(A, 1, 0));
		const FVector Lo(R.X * TC::Cell + 45, R.Y * TC::Cell + 45, 0), Hi((R.X + R.W) * TC::Cell - 45, (R.Y + R.H) * TC::Cell - 45, 0);
		const FVector P = HQ->ToWorld(FVector(K & 1 ? Hi.X : Lo.X, K & 2 ? Hi.Y : Lo.Y, R.Floor * TC::Storey + FunArg(A, 2, 285))), C = HQ->ToWorld(FVector((Lo.X + Hi.X) * .5, (Lo.Y + Hi.Y) * .5, R.Floor * TC::Storey + 90));
		const FRotator Q = (C - P).Rotation();
		if (ATCCharacter* Me = FunMe(W)) { Me->TeleportTo(FVector(C.X, C.Y, C.Z + 20), FRotator::ZeroRotator, false, true); }
		UE_LOG(LogTC, Display, TEXT("TCTEST cam %.0f %.0f %.0f %.1f %.1f"), P.X, P.Y, P.Z, Q.Pitch, Q.Yaw);
		FunCam(W, P, C, FunArg(A, 3, 92));
		return;
	}
}));
FUN(FunEyes, "tc.eyes", "back to my own eyes")
{
	if (APlayerController* PC = W->GetFirstPlayerController()) PC->SetViewTarget(PC->GetPawn());
}));
FUN(FunUpdate, "tc.update", "tc.update <0 state | 1 install>: the updater, with -TCUpdate=http://127.0.0.1:<port>/latest.json")
{
	FTCUpdate& U = FTCUpdate::Get();
	const int32 K = int32(FunArg(A, 0, 0));
	UE_LOG(LogTC, Display, TEXT("TCTEST update: step %d %s %s"), int32(U.Step), *U.Version, *U.Why);
	if (K == 1) U.Install();
}));
FUN(FunCrowd, "tc.crowd", "tc.crowd <people> [savings]: fills the office; without arguments: how many this computer knows about")
{
	ATCOffice* HQ = W->GetGameState<ATCGameState>()->HQ();
	while (HQ->HasAuthority() && HQ->People.Num() < int32(FunArg(A, 0, 0))) HQ->AddPerson(ETCRole(HQ->People.Num() % 12), true);
	if (A.IsValidIndex(1)) HQ->Auto.Savings = int32(FunArg(A, 1, 300));
	int32 N = 0;
	for (TActorIterator<ATCNpc> It(W); It; ++It) ++N;
	const ATCPlayerController* PC = Cast<ATCPlayerController>(W->GetFirstPlayerController());
	extern ENGINE_API float GAverageFPS;
	UE_LOG(LogTC, Display, TEXT("TCTEST crowd: pop %d, beds %d, bodies here %d, on my list %d, civilians %d, money %.0f, savings %d, %.0f fps"), HQ->Stats.Pop, HQ->Stats.Beds, N, PC ? PC->PeopleView.Num() : -1, HQ->Stats.Roles[0], HQ->Stock[ETCRes::Money], HQ->Auto.Savings, GAverageFPS);
}));
#undef FUN
static FAutoConsoleCommandWithWorldAndArgs FunHeroes(TEXT("tc.heroes"), TEXT("everybody from the Soldier Lab: where they are and what they do"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	const ATCOffice* HQ = W->GetGameState<ATCGameState>()->HQ();
	for (const FTCPerson& P : HQ->People) if (P.Mods || P.Role == ETCRole::Supersoldier)
	{
		const ATCNpc* N = HQ->Actor(P.Id);
		UE_LOG(LogTC, Display, TEXT("TCTEST hero %s id %d: %d upgrades, health %.0f, order %s at %s, squad %d, lab %d, road %d | body %s, %s, task %s, vehicle %s seat %d, dead %d fallen %d limp %d air %d, HQ at %s"), *P.Name, P.Id, FMath::CountBits64(P.Mods), P.Health, TC::TaskName(P.Order), *P.OrderAt.ToCompactString(), P.Squad, P.Lab, P.bRoad,
			N ? TEXT("yes") : TEXT("NO"), N ? *N->GetActorLocation().ToCompactString() : TEXT("-"), N ? TC::TaskName(N->Task) : TEXT("-"), N && N->Vehicle ? *N->Vehicle->GetName() : TEXT("none"), N ? N->Seat : -1, N && N->bDead, N && N->bFallen, N && N->bLimp, N ? N->AirMode : 0, *HQ->GetActorLocation().ToCompactString());
	}
	for (const FTCSquad& S : W->GetGameState<ATCGameState>()->Squads) UE_LOG(LogTC, Display, TEXT("TCTEST squad %d %s: %d people, order %d, anchor %s, mission %d"), S.Id, *S.Name, S.Count, int32(S.Order), *S.Anchor.ToCompactString(), S.Mission);
}));
