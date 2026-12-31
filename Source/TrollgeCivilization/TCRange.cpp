#include "TCPlay.h"
#include "TrollgeCivilization.h"
#include "TCBuildable.h"
#include "TCCatalog.h"
#include "TCCharacter.h"
#include "TCDuty.h"
#include "TCFx.h"
#include "TCGameState.h"
#include "TCOffice.h"
#include "TCPet.h"
#include "TCPlayerController.h"
#include "TCProfile.h"
#include "TCStyle.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerState.h"
#include "Net/UnrealNetwork.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SSpacer.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	constexpr float RangeTime = 45.f, RangeReady = 3.f;
	bool PlayIs(const TCHAR* A, const TCHAR* B) { return A && FCString::Strcmp(A, B) == 0; }
	const TCHAR* const PlayTable = TEXT("Furniture/SM_Fur_PoolTable");
	const TCHAR* const PlayArcade = TEXT("Objects/SM_Obj_Arcade");
	/** How far along a look a box is, or a negative number. */
	double PlayRay(const FTransform& T, const FVector& From, const FVector& Dir, const FVector& Lo, const FVector& Hi, double Far)
	{
		const FVector A = T.InverseTransformPositionNoScale(From), D = T.InverseTransformVectorNoScale(Dir);
		double T0 = 0.0, T1 = Far;
		for (int32 k = 0; k < 3; ++k)
		{
			if (FMath::Abs(D[k]) < 1e-9) { if (A[k] < Lo[k] || A[k] > Hi[k]) return -1.0; continue; }
			double X = (Lo[k] - A[k]) / D[k], Y = (Hi[k] - A[k]) / D[k];
			if (X > Y) Swap(X, Y);
			T0 = FMath::Max(T0, X);
			T1 = FMath::Min(T1, Y);
			if (T0 > T1) return -1.0;
		}
		return T0;
	}
	FTransform PlayAt(const ATCOffice* O, const FTCPiece& P) { return FTransform(P.T.GetRotation(), O->ToWorld(P.T.GetLocation())); }
}

// ================================================================== the shooting range
ATCRange::ATCRange()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetNetCullDistanceSquared(FMath::Square(9000.f));
	SetNetUpdateFrequency(20.f);
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void ATCRange::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ATCRange, Room);
	DOREPLIFETIME(ATCRange, Up);
	DOREPLIFETIME(ATCRange, Stage);
	DOREPLIFETIME(ATCRange, Left);
	DOREPLIFETIME(ATCRange, Shooters);
}

/** Finds the troughs, the console and the board of its room; every machine for itself. */
void ATCRange::Look()
{
	const ATCGameState* GS = ATCGameState::Get(this);
	const ATCOffice* HQ = GS ? GS->HQ() : nullptr;
	if (!HQ || !HQ->IsReady() || Room == 0 || Serial == HQ->BuildSerial + 1) return;
	Serial = HQ->BuildSerial + 1;
	Hinge.Reset();
	bConsole = bBoard = false;
	for (const FTCPiece& P : HQ->Plan.Pieces)
	{
		if (!P.Key || int32(P.Key >> 22) != (Room & 0x3FF)) continue;
		if (PlayIs(P.Mesh, TEXT("Fun/SM_Rng_Base"))) Hinge.Add(PlayAt(HQ, P));
		else if (PlayIs(P.Mesh, TEXT("Fun/SM_Rng_Console"))) { Console = PlayAt(HQ, P); bConsole = true; }
		else if (PlayIs(P.Mesh, TEXT("Fun/SM_Rng_Board"))) { Board = PlayAt(HQ, P); bBoard = true; }
	}
	const int32 N = Hinge.Num();
	Row.Init(0.f, N); Lean.Init(1.f, N); Stay.Init(0.f, N); Wait.Init(0.f, N); Shock.Init(0.f, N); Shown.Init(0, N);
	if (HasAuthority()) Up.Init(0, N);
	for (int32 i = 0; i < N; ++i) Row[i] = bConsole ? float(FMath::Abs(FVector::DotProduct(Hinge[i].GetLocation() - Console.GetLocation(), Hinge[i].GetUnitAxis(EAxis::X)))) : 0.f;
	for (UStaticMeshComponent* C : Figure) if (C) C->DestroyComponent();
	for (UBoxComponent* C : Block) if (C) C->DestroyComponent();
	Figure.Reset();
	Block.Reset();
	if (Sign) { Sign->DestroyComponent(); Sign = nullptr; }
	Written = 0;
	for (int32 i = 0; i < N; ++i)
	{
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
		C->SetStaticMesh(TCCat::Mesh(TEXT("Fun/SM_Rng_Troll")));
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCanEverAffectNavigation(false);
		C->SetupAttachment(RootComponent);
		C->RegisterComponent();
		C->SetWorldTransform(FTransform(Hinge[i].GetRotation() * FQuat(FRotator(88, 0, 0)), Hinge[i].GetLocation() + FVector(0, 0, 4)));
		Figure.Add(C);
		// bullets stop here while it stands
		UBoxComponent* B = NewObject<UBoxComponent>(this);
		B->SetupAttachment(RootComponent);
		B->SetBoxExtent(FVector(3, 36, 81));
		B->SetCanEverAffectNavigation(false);
		B->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		B->SetCollisionResponseToAllChannels(ECR_Ignore);
		B->SetCollisionResponseToChannel(TC::Shot, ECR_Block);
		B->RegisterComponent();
		B->SetWorldTransform(FTransform(Hinge[i].GetRotation(), Hinge[i].GetLocation() + FVector(0, 0, 82)));
		Block.Add(B);
	}
}

bool ATCRange::Holds(const AActor* A) const
{
	const ATCGameState* GS = ATCGameState::Get(this);
	const ATCOffice* HQ = GS ? GS->HQ() : nullptr;
	const FTCRoom* R = HQ && A ? HQ->RoomAt(A->GetActorLocation()) : nullptr;
	return R && R->Id == Room;
}

void ATCRange::Start(ATCCharacter* By)
{
	if (!By || !HasAuthority() || Stage == 1 || Stage == 2) return;
	if (Hinge.Num() == 0) { By->ClientNote(TEXT("There is not a single target left in here."), 1); return; }
	Stage = 1;
	Clock = RangeReady;
	Left = uint8(RangeReady);
	Shooters.Reset();
	Bags.Reset();
	Up.Init(0, Hinge.Num());
	OnRep_Stage();
	ForceNetUpdate();
}

void ATCRange::Shot(ATCCharacter* By)
{
	if (Stage != 2 || !By || !By->GetPlayerState()) return;
	FTCShooter* S = Shooters.FindByPredicate([By](const FTCShooter& X) { return X.Who == By; });
	if (!S)
	{
		S = &Shooters.AddDefaulted_GetRef();
		S->Who = By;
		S->Name = By->GetPlayerState()->GetPlayerName();
	}
	if (!Bags.Contains(By)) Bags.Add(By, By->Bag);                      // practice does not cost any ammunition
	++S->Shots;
}

void ATCRange::Hit(ATCCharacter* By, const FVector& At)
{
	if (Stage != 2) return;
	int32 Best = INDEX_NONE;
	double D = 16.0;
	for (int32 i = 0; i < Hinge.Num(); ++i)
	{
		if (!Up.IsValidIndex(i) || !Up[i]) continue;
		const FVector L = Hinge[i].InverseTransformPositionNoScale(At);
		const double Off = FMath::Max3(FMath::Abs(L.X) - 4.0, FMath::Abs(L.Y) - 38.0, FMath::Max(-L.Z, L.Z - 170.0));
		if (Off < D) { D = Off; Best = i; }
	}
	if (Best == INDEX_NONE) return;
	Shot(By);
	FTCShooter* S = Shooters.FindByPredicate([By](const FTCShooter& X) { return X.Who == By; });
	if (!S) return;
	--S->Shots;                                                          // counted with the shot itself already
	const double Z = Hinge[Best].InverseTransformPositionNoScale(At).Z;
	const int32 N = Up[Best] == 2 ? -25 : (Z > 104.0 ? 20 : 10) + (Row[Best] > 1100.f ? 5 : 0);
	S->Points = FMath::Max(0, S->Points + N);
	S->Hits += N > 0;
	Up[Best] = 0;
	Wait[Best] = TC::Rnd(.4, 1.3);
	MulticastHit(uint8(Best), int16(N));
	if (N > 0) By->ClientMark(Z > 104.0 ? 1 : 0);
	else By->ClientNote(TEXT("He only wanted to bring the invoices. -25"), 1);
	ForceNetUpdate();
}

void ATCRange::MulticastHit_Implementation(uint8 I, int16 N)
{
	if (!Hinge.IsValidIndex(I)) return;
	Shock[I] = 1.f;
	LastPoints = N;
	LastTime = GetWorld()->GetTimeSeconds();
	if (UTCFx* Fx = UTCFx::Get(this)) Fx->PlayAt(N > 0 ? TEXT("RangeHit") : TEXT("RangeBuzz"), Hinge[I].GetLocation() + FVector(0, 0, 110), .8f, TC::Rnd(.95, 1.05), 4000.f);
}

void ATCRange::OnRep_Stage()
{
	UTCFx* Fx = UTCFx::Get(this);
	if (!Fx) return;
	const FVector P = bConsole ? Console.GetLocation() + FVector(0, 0, 120) : GetActorLocation();
	if (Stage == 2) Fx->PlayAt(TEXT("RangeBuzz"), P, .7f, 1.5f, 3500.f);
	else if (Stage == 3) Fx->PlayAt(TEXT("RangeBuzz"), P, .8f, .8f, 3500.f);
	BeepAt = 99;
}

bool ATCRange::Best(FVector& At) const
{
	for (int32 i = 0; i < Hinge.Num(); ++i) if (Up.IsValidIndex(i) && Up[i] == 1 && Lean.IsValidIndex(i) && Lean[i] < .15f) { At = Hinge[i].TransformPositionNoScale(FVector(2, 0, 130)); return true; }
	return false;
}

void ATCRange::TickServer(float Dt)
{
	if (Stage == 0) return;
	Clock -= Dt;
	const uint8 L = uint8(FMath::Max(0, FMath::CeilToInt32(Clock)));
	if (L != Left) Left = L;
	if (Stage == 1 && Clock <= 0.f) { Stage = 2; Clock = RangeTime; Next = 0.f; OnRep_Stage(); ForceNetUpdate(); }
	else if (Stage == 2 && Clock <= 0.f)
	{
		Stage = 3;
		Clock = 9.f;
		Up.Init(0, Hinge.Num());
		for (auto& B : Bags) if (ATCCharacter* C = B.Key.Get())
		{
			// the boxes on the bench are free
			for (FTCSlot& S : C->Bag) if (const FTCSlot* W = B.Value.FindByPredicate([&](const FTCSlot& X) { return X.Id == S.Id; })) { S.Mag = FMath::Max(S.Mag, W->Mag); S.Spare = FMath::Max(S.Spare, W->Spare); }
			C->ForceNetUpdate();
		}
		Bags.Reset();
		Shooters.StableSort([](const FTCShooter& A, const FTCShooter& B) { return A.Points > B.Points; });
		for (const FTCShooter& S : Shooters)
		{
			if (!IsValid(S.Who)) continue;
			const int32 At = TCScores::Enter(ATCGameState::Get(this), ETCGame::Range, S.Name, S.Points);
			TCAwards::Give(S.Who, TEXT("Range"), S.Points, true);
			if (At) TCAwards::Champion(S.Who);
			S.Who->ClientNote(FString::Printf(TEXT("%d points, %d of %d shots hit.%s"), S.Points, S.Hits, FMath::Max(S.Hits, S.Shots), At == 1 ? TEXT(" The best of the office!") : At ? *FString::Printf(TEXT(" Number %d on the board."), At) : TEXT("")), At ? 2 : 0);
			S.Who->Sanity = FMath::Min(100.f, S.Who->Sanity + 3.f);
		}
		OnRep_Stage();
		ForceNetUpdate();
	}
	else if (Stage == 3 && Clock <= 0.f) { Stage = 0; OnRep_Stage(); ForceNetUpdate(); }
	if (Stage != 2) return;
	// ---- targets: more of them and shorter towards the end
	const float K = 1.f - Clock / RangeTime;
	int32 Now = 0;
	for (int32 i = 0; i < Up.Num(); ++i)
	{
		Wait[i] = FMath::Max(0.f, Wait[i] - Dt);
		if (!Up[i]) continue;
		++Now;
		Stay[i] -= Dt;
		if (Stay[i] <= 0.f) { Up[i] = 0; Wait[i] = TC::Rnd(.4, 1.2); ForceNetUpdate(); }
	}
	Next -= Dt;
	const int32 Most = FMath::Min(Up.Num(), 2 + int32(K * 2.2f) + FMath::Max(0, Shooters.Num() - 1));
	if (Next > 0.f || Now >= Most || Clock < 1.f) return;
	Next = FMath::Lerp(.75f, .32f, K) * TC::Rnd(.7, 1.3);
	TArray<int32> Free;
	for (int32 i = 0; i < Up.Num(); ++i) if (!Up[i] && Wait[i] <= 0.f) Free.Add(i);
	if (Free.Num() == 0) return;
	const int32 I = Free[FMath::RandRange(0, Free.Num() - 1)];
	Up[I] = FMath::FRand() < .17f ? 2 : 1;
	Stay[I] = FMath::Lerp(2.7f, 1.45f, K) * TC::Rnd(.85, 1.2) * (Row[I] > 1100.f ? 1.2f : 1.f);
	ForceNetUpdate();
}

void ATCRange::Tick(float Dt)
{
	Super::Tick(Dt);
	LookWait -= Dt;
	if (LookWait <= 0.f) { LookWait = .5f; Look(); }
	if (HasAuthority()) TickServer(Dt);
	for (int32 i = 0; i < Figure.Num(); ++i)
	{
		const uint8 U = Up.IsValidIndex(i) ? Up[i] : 0;
		if (U && U != Shown[i])
		{
			Shown[i] = U;
			Figure[i]->SetStaticMesh(TCCat::Mesh(U == 2 ? TEXT("Fun/SM_Rng_Clerk") : TEXT("Fun/SM_Rng_Troll")));
			if (UTCFx* Fx = UTCFx::Get(this)) Fx->PlayAt(TEXT("RangeUp"), Hinge[i].GetLocation(), .5f, TC::Rnd(.92, 1.08), 3000.f);
		}
		else if (!U && Lean[i] > .97f) Shown[i] = 0;
		const float Was = Lean[i];
		Lean[i] = FMath::FInterpConstantTo(Lean[i], U ? 0.f : 1.f, Dt, U ? 7.5f : 5.f);
		Shock[i] = FMath::Max(0.f, Shock[i] - Dt * 3.f);
		const bool bUp = U && Lean[i] < .4f;
		// a target that lies down is not there
		if (const bool bSeen = U || Lean[i] < .985f; Figure[i]->IsVisible() != bSeen) Figure[i]->SetVisibility(bSeen);
		const ECollisionEnabled::Type Q = bUp ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision;
		if (Block.IsValidIndex(i) && Block[i]->GetCollisionEnabled() != Q) Block[i]->SetCollisionEnabled(Q);
		if (GetNetMode() == NM_DedicatedServer || (Was == Lean[i] && Shock[i] <= 0.f)) continue;
		// overshoots a little when it snaps up
		const double A = 88.0 * FMath::Square(double(Lean[i])) - (U ? 7.0 * FMath::Sin(Lean[i] * PI) : 0.0) + 5.0 * Shock[i] * FMath::Sin(Shock[i] * 30.0);
		Figure[i]->SetWorldTransform(FTransform(Hinge[i].GetRotation() * FQuat(FRotator(A, 0, 0)), Hinge[i].GetLocation() + FVector(0, 0, 4)));
	}
	if (GetNetMode() == NM_DedicatedServer) return;
	if (Stage == 1 || (Stage == 2 && Left <= 5)) if (Left != BeepAt)
	{
		BeepAt = Left;
		if (UTCFx* Fx = UTCFx::Get(this); Fx && bConsole) Fx->PlayAt(TEXT("Beep"), Console.GetLocation() + FVector(0, 0, 120), .6f, Stage == 1 ? 1.f : 1.4f, 3000.f);
	}
	Write();
}

/** The board on the wall. */
void ATCRange::Write()
{
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!bBoard || !PC || !PC->PlayerCameraManager || FVector::DistSquared(PC->PlayerCameraManager->GetCameraLocation(), Board.GetLocation()) > FMath::Square(3500.0)) return;
	const ATCGameState* GS = ATCGameState::Get(this);
	const TArray<FTCScore> Top = TCScores::Top(GS, ETCGame::Range);
	uint32 H = 7 + Stage * 131 + (Stage == 2 ? Left : 0);
	for (const FTCScore& S : Top) H = HashCombineFast(H, GetTypeHash(S.Name) + S.Points);
	for (const FTCShooter& S : Shooters) H = HashCombineFast(H, GetTypeHash(S.Name) + S.Points * 3);
	if (H == Written && Sign) { if (Paints < 5 && FMath::FRand() < .1f) { ++Paints; Sign->RequestRedraw(); } return; }
	Written = H;
	Paints = 0;
	const FLinearColor Chalk(.86f, .88f, .84f), Pale(.42f, .45f, .43f), Red(1.f, .30f, .20f), Gold(1.f, .72f, .20f);
	auto Txt = [](const FString& S, int32 Size, const FLinearColor& C) { return SNew(STextBlock).Font(TCS::Font(Size, true)).Text(FText::FromString(S)).ColorAndOpacity(C); };
	TSharedRef<SVerticalBox> V = SNew(SVerticalBox);
	V->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 18)[Txt(TEXT("SHOOTING RANGE"), 50, Gold)];
	for (int32 i = 0; i < 5; ++i)
	{
		const bool b = Top.IsValidIndex(i);
		V->AddSlot().AutoHeight().Padding(0, 0, 0, 7)[SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(64)[Txt(FString::FromInt(i + 1), 38, Pale)]]
			+ SHorizontalBox::Slot().FillWidth(1.f)[Txt(b ? Top[i].Name.Left(18) : FString(TEXT(". . .")), 38, b ? Chalk : Pale)]
			+ SHorizontalBox::Slot().AutoWidth()[Txt(b ? FString::FromInt(Top[i].Points) : FString(), 38, Chalk)]];
	}
	V->AddSlot().FillHeight(1.f)[SNew(SSpacer)];
	FString Now = TEXT("PRESS THE BUTTON");
	if (Stage == 1) Now = TEXT("GET READY");
	else if (Stage >= 2)
	{
		Now = Stage == 2 ? FString::Printf(TEXT("0:%02d"), Left) : FString(TEXT("TIME"));
		for (int32 i = 0; i < Shooters.Num() && i < 3; ++i) Now += FString::Printf(TEXT("   %s %d"), *Shooters[i].Name.Left(12), Shooters[i].Points);
	}
	V->AddSlot().AutoHeight().HAlign(HAlign_Center)[Txt(Now, 38, Red)];
	const TSharedRef<SWidget> W = SNew(SBox).WidthOverride(1000).HeightOverride(690).Padding(FMargin(48, 30))[V];
	if (Sign) { Sign->SetSlateWidget(W); Sign->RequestRedraw(); }
	else Sign = UTCPlay::Sheet(this, W, FTransform(Board.GetRotation(), Board.TransformPositionNoScale(FVector(5.9, 0, 172))), FVector2D(1000, 690), 146.0, false, 1.4f);
}

// ================================================================== all of them
UTCPlay* UTCPlay::Get(const UObject* Ctx)
{
	const UWorld* W = Ctx ? Ctx->GetWorld() : nullptr;
	return W ? W->GetSubsystem<UTCPlay>() : nullptr;
}

UWidgetComponent* UTCPlay::Sheet(AActor* On, const TSharedRef<SWidget>& W, const FTransform& T, const FVector2D& Px, double Cm, bool bSolid, float Glow)
{
	if (!On || !FSlateApplication::IsInitialized()) return nullptr;
	UWidgetComponent* C = NewObject<UWidgetComponent>(On);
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
	C->SetupAttachment(On->GetRootComponent());
	C->SetWorldTransform(FTransform(T.GetRotation(), T.GetLocation(), FVector(Cm / Px.X)));
	C->SetCullDistance(3200.f);
	C->RegisterComponent();
	C->RequestRedraw();
	return C;
}

void UTCPlay::Tick(float Dt)
{
	Super::Tick(Dt);
	if (GetWorld()->GetNetMode() == NM_Client) return;
	Wait -= Dt;
	if (Wait <= 0.f) { Wait = 1.5f; Sync(); }
}

void UTCPlay::Sync()
{
	const ATCGameState* GS = GetWorld()->GetGameState<ATCGameState>();
	if (!GS || !GS->HQ()) return;
	struct FWant { FTransform T; int32 Office = 0; uint32 Key = 0; AActor* Host = nullptr; bool b = false; };
	TArray<FWant> L;
	for (const ATCOffice* O : GS->Offices)
	{
		if (!O || !O->IsReady()) continue;
		bool bNear = O->IsHQ();
		for (TActorIterator<ATCCharacter> It(GetWorld()); It && !bNear; ++It) bNear = FVector::DistSquared2D(It->GetActorLocation(), O->GetActorLocation()) < FMath::Square(12000.0);
		if (bNear) for (const FTCPiece& P : O->Plan.Pieces) if (P.Key && PlayIs(P.Mesh, PlayTable)) L.Add({PlayAt(O, P), O->Index, P.Key, nullptr, false});
	}
	for (TActorIterator<ATCBuildable> It(GetWorld()); It; ++It)
		if (It->Id == TEXT("Fur_PoolTable") && !It->bHeld && It->Hp > 0.f && It->GetActorUpVector().Z > .97) L.Add({FTransform(FRotator(0, It->GetActorRotation().Yaw, 0), It->GetActorLocation()), 0, 0, *It, false});
	for (TActorIterator<ATCPool> It(GetWorld()); It; ++It)
	{
		FWant* W = L.FindByPredicate([&](const FWant& X) { return X.Key == It->Key && X.Host == It->Host.Get() && (X.Host || X.Office == It->Office) && FVector::DistSquared(X.T.GetLocation(), It->GetActorLocation()) < 4.0; });
		if (W && !W->b) W->b = true;
		else It->Destroy();                                              // the table was carried away
	}
	for (const FWant& W : L) if (!W.b) if (ATCPool* P = GetWorld()->SpawnActorDeferred<ATCPool>(ATCPool::StaticClass(), W.T))
	{
		P->Office = W.Office;
		P->Key = W.Key;
		P->Host = W.Host;
		P->FinishSpawning(W.T);
	}
	// ---- the cat, once somebody has said that she may stay
	const UTCDuty* Du = UTCDuty::Get(this);
	ATCCat* Cat = nullptr;
	for (TActorIterator<ATCCat> It(GetWorld()); It; ++It) Cat = *It;
	if (Cat && (!Du || Du->Cat != 1)) Cat->Destroy();
	else if (!Cat && Du && Du->Cat == 1 && GS->HQ()->IsReady())
	{
		for (const FTCSpotDef& S : GS->HQ()->Spots) if (S.Type == ETCSpot::Stand && S.Floor <= 0)
		{
			GetWorld()->SpawnActor<ATCCat>(GS->HQ()->ToWorld(S.P), FRotator(0, S.Yaw, 0));
			break;
		}
	}
	// ---- ranges
	TSet<int32> Have;
	for (TActorIterator<ATCRange> It(GetWorld()); It; ++It)
	{
		if (GS->HQ()->Rooms.ContainsByPredicate([&](const FTCRoom& R) { return R.Id == It->Room && R.Type == ETCRoom::Range && R.Built >= 1.f; })) Have.Add(It->Room);
		else It->Destroy();
	}
	if (GS->HQ()->IsReady()) for (const FTCRoom& R : GS->HQ()->Rooms) if (R.Type == ETCRoom::Range && R.Built >= 1.f && !Have.Contains(R.Id))
	{
		const FTransform T(GS->HQ()->ToWorld(FVector((R.X + R.W * .5) * TC::Cell, (R.Y + R.H * .5) * TC::Cell, R.Floor * TC::Storey + 100.0)));
		if (ATCRange* N = GetWorld()->SpawnActorDeferred<ATCRange>(ATCRange::StaticClass(), T)) { N->Room = R.Id; N->FinishSpawning(T); }
	}
}

ATCRange* UTCPlay::RangeOf(const ATCCharacter* C)
{
	if (C) for (TActorIterator<ATCRange> It(C->GetWorld()); It; ++It) if (It->Holds(C)) return *It;
	return nullptr;
}

bool UTCPlay::FocusAt(const ATCCharacter* C, const FVector& From, const FVector& Dir, double Far, const FString& Key, FTCFocus& F)
{
	double Best = FMath::Min(Far + 40.0, 330.0);
	auto Take = [&](const FTransform& T, const FVector& Lo, const FVector& Hi) { const double D = PlayRay(T, From, Dir, Lo, Hi, Best); if (D < 0.0) return false; Best = D; return true; };
	bool b = false;
	for (TActorIterator<ATCCat> It(C->GetWorld()); It; ++It)
	{
		if (FVector::DistSquared(It->GetActorLocation(), From) > FMath::Square(360.0)) continue;
		if (!Take(FTransform(It->GetActorRotation(), It->GetActorLocation()), FVector(-24, -15, -2), FVector(28, 15, 38))) continue;
		F.Duty = 12; F.Actor = *It; b = true;
		F.Text = FString::Printf(TEXT("[%s] %s"), *Key, *It->Prompt());
	}
	if (b) return true;
	for (TActorIterator<ATCPool> It(C->GetWorld()); It; ++It)
	{
		if (FVector::DistSquared(It->GetActorLocation(), From) > FMath::Square(520.0)) continue;
		if (!Take(FTransform(It->GetActorRotation(), It->GetActorLocation()), FVector(-128, -70, 20), FVector(128, 70, 96))) continue;
		F.Duty = 9; F.Actor = *It; b = true;
		F.Text = It->Players.Num() == 0 ? FString::Printf(TEXT("[%s] Play pool"), *Key) : FString::Printf(TEXT("[%s] Play pool with %s%s"), *Key, *It->Players[0].Name, It->Players.Num() > 1 ? TEXT(" and the others") : TEXT(""));
	}
	for (TActorIterator<ATCRange> It(C->GetWorld()); It; ++It)
	{
		if (!It->bConsole || FVector::DistSquared(It->Console.GetLocation(), From) > FMath::Square(420.0)) continue;
		if (!Take(It->Console, FVector(-20, -28, 40), FVector(26, 28, 134))) continue;
		F.Duty = 11; F.Actor = *It; b = true;
		F.Text = It->Stage == 1 || It->Stage == 2 ? FString(TEXT("A round is going on")) : FString::Printf(TEXT("[%s] Start the clock: 45 seconds, spare the clerks"), *Key);
	}
	// the machine: part of an office, or carried somewhere else
	auto Machine = [&](const FTransform& T)
	{
		if (FVector::DistSquared(T.GetLocation(), From) > FMath::Square(420.0) || !Take(T, FVector(-47, -41, 40), FVector(48, 41, 192))) return;
		F.Duty = 10; F.Actor = nullptr; F.DutyAt = T.GetLocation(); b = true;
		F.Text = FString::Printf(TEXT("[%s] Play TROLL ATTACK"), *Key);
	};
	if (const ATCOffice* O = ATCOffice::Closest(C, From, 14000.f); O && O->IsReady())
	{
		for (const FTCPiece& P : O->Plan.Pieces) if (P.Key && PlayIs(P.Mesh, PlayArcade)) Machine(PlayAt(O, P));
	}
	for (TActorIterator<ATCBuildable> It(C->GetWorld()); It; ++It) if (It->Id == TEXT("Arcade") && !It->bHeld) Machine(FTransform(It->GetActorRotation(), It->GetActorLocation()));
	return b;
}

void UTCPlay::Use(ATCCharacter* C, uint8 What, AActor* On)
{
	if (!C || !On || !C->Reach(On->GetActorLocation(), What == 11 ? 3000.f : 460.f)) return;
	if (ATCPool* P = What == 9 ? Cast<ATCPool>(On) : nullptr) { if (!C->Sit.b && !C->Carry) P->Join(C); }
	else if (ATCRange* R = What == 11 ? Cast<ATCRange>(On) : nullptr) { if (R->Holds(C)) R->Start(C); }
	else if (ATCCat* K = What == 12 ? Cast<ATCCat>(On) : nullptr) K->Pet(C);
}
