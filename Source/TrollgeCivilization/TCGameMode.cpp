#include "TCGameMode.h"
#include "TrollgeCivilization.h"
#include "TCBuildable.h"
#include "TCCharacter.h"
#include "TCGameInstance.h"
#include "TCGameState.h"
#include "TCMenu.h"
#include "TCNames.h"
#include "TCOffice.h"
#include "TCPlayerController.h"
#include "TCSave.h"
#include "TCSettings.h"
#include "TCTerrain.h"
#include "TCTrollge.h"
#include "TCVehicle.h"
#include "Engine/World.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"

ATCGameMode::ATCGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	GameStateClass = ATCGameState::StaticClass();
	PlayerControllerClass = ATCPlayerController::StaticClass();
	DefaultPawnClass = ATCCharacter::StaticClass();
}

ATCMenuGameMode::ATCMenuGameMode()
{
	PlayerControllerClass = ATCMenuController::StaticClass();
	DefaultPawnClass = nullptr;
}

FString ATCGameMode::InitNewPlayer(APlayerController* PC, const FUniqueNetIdRepl& Id, const FString& Options, const FString& Portal)
{
	const FString E = Super::InitNewPlayer(PC, Id, Options, Portal);
	FString N = UGameplayStatics::ParseOption(Options, TEXT("Name")).Replace(TEXT("_"), TEXT(" ")).Left(24);
	if (N.IsEmpty() && PC->IsLocalController()) N = UTCSettings::Get().PlayerName;
	if (!N.IsEmpty()) ChangeName(PC, N, false);
	return E;
}

void ATCGameMode::StartPlay()
{
	ATCGameState* GS = GetGameState<ATCGameState>();
	UTCGameInstance* GI = UTCGameInstance::Get(this);
	if (GI) GS->Rules = GI->NextRules;
	FString Opt;
	if (FParse::Value(FCommandLine::Get(), TEXT("-TCCreative="), Opt)) GS->Rules.bCreative = Opt == TEXT("1");
	GS->Trolls = GetWorld()->SpawnActor<ATCTrollgeManager>();
	Super::StartPlay();
	const bool bLoad = GI && !GI->LoadSlot.IsEmpty();
	if (bLoad && UTCSaveGame::Load(GetWorld(), GI->LoadSlot))
	{
		GI->SaveSlot = GI->LoadSlot;
		GI->LoadSlot.Empty();
		// the host was spawned before the file was read
		for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It) if (It->Get()) UTCSaveGame::Welcome(Cast<ATCCharacter>(It->Get()->GetPawn()));
	}
	else { UTCSaveGame::Forget(); NewWorld(); }
	bReady = true;
	SaveWait = AutoSave;
	// people who were spawned before the world was ready
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It) if (It->Get() && !It->Get()->GetPawn()) RestartPlayer(It->Get());
}

void ATCGameMode::NewWorld()
{
	ATCGameState* GS = GetGameState<ATCGameState>();
	const UTCTerrain* T = UTCTerrain::Get(this);
	GS->SetTotalHours(24.f + 8.5f);
	// rooms, names and what is in store are rolled anew for every world
	int32 Seed = 0;
	if (!FParse::Value(FCommandLine::Get(), TEXT("-TCSeed="), Seed) || Seed == 0) Seed = FMath::RandRange(1, 2000000000);
	FRandomStream Dice(Seed);
	TArray<FString> Taken;
	for (int32 i = 0; T && i < T->Sites.Num(); ++i) Taken.Add(T->Sites[i].Name);
	const double T0 = FPlatformTime::Seconds();
	for (int32 i = 0; T && i < T->Sites.Num(); ++i)
	{
		const FTCSiteDef& S = T->Sites[i];
		const FVector At = ATCOffice::Footing(S.Location);
		ATCOffice* O = GetWorld()->SpawnActor<ATCOffice>(At, FRotator::ZeroRotator);
		const ETCOfficeType Ty = S.Type == TEXT("HQ") ? ETCOfficeType::HQ : S.Type == TEXT("Bustling") ? ETCOfficeType::Bustling : S.Type == TEXT("Struggling") ? ETCOfficeType::Struggling : S.Type == TEXT("Military") ? ETCOfficeType::Military : ETCOfficeType::Abandoned;
		const int32 Layout = Dice.RandRange(1, 999999);
		const FString Name = TCNames::Office(S.Type, S.Specialty, Dice, Taken);
		O->Setup(i, GS->Rules.bOriginalNames ? S.Name : Name, Ty, S.Specialty, S.Population, Layout);
		if (!GS->Offices.Contains(O)) GS->Offices.Add(O);
	}
	UE_LOG(LogTC, Display, TEXT("New world, seed %d: offices planned in %.0f ms"), Seed, (FPlatformTime::Seconds() - T0) * 1000.0);
	// what the first weeks left on the roof and in the yard
	if (ATCOffice* H = GS->HQ())
	{
		const double Z = 880;
		auto Put = [&](const TCHAR* Id, double X, double Y, float Yaw, double Up = 880) { ATCBuildable::Place(GetWorld(), Id, FTransform(FRotator(0, Yaw, 0), H->ToWorld(FVector(X, Y, Up))), 0, H); };
		Put(TEXT("Generator"), -2900, -1700, 90);
		Put(TEXT("SolarPanel"), -2300, -1700, 90); Put(TEXT("SolarPanel"), -1800, -1700, 90); Put(TEXT("SolarPanel"), -1300, -1700, 90);
		Put(TEXT("WaterTank"), -2900, -700, 0); Put(TEXT("RainCollector"), -2400, -700, 0); Put(TEXT("RainCollector"), -2000, -700, 0);
		Put(TEXT("Greenhouse"), 2500, -1500, 0); Put(TEXT("Greenhouse"), 2500, -900, 0); Put(TEXT("FarmPlot"), 1700, -1500, 0); Put(TEXT("Purifier"), -1500, -700, 0);
		Put(TEXT("TurretMG"), -3200, 2100, 90); Put(TEXT("TurretMG"), 3200, 2100, 90); Put(TEXT("TurretMG"), 0, -2150, -90);
		Put(TEXT("LampPost"), 1100, 1500, 180); Put(TEXT("LampPost"), -1100, 1500, 0); Put(TEXT("Siren"), 700, -500, 0);
		Put(TEXT("Bench"), 1500, 1700, 90); Put(TEXT("Campfire"), 1500, 1950, 0); Put(TEXT("Crate"), -900, -900, 15); Put(TEXT("Table"), 2300, 1000, 0);
		Put(TEXT("LampPost"), 900, 3500, 180, -20); Put(TEXT("LampPost"), -900, 3500, 0, -20); Put(TEXT("Barrier"), 1500, 4300, 90, -20); Put(TEXT("Barrier"), -1500, 4300, 90, -20); Put(TEXT("Sandbags"), 600, 4200, 90, -20); Put(TEXT("Sandbags"), -600, 4200, 90, -20);
		ATCVehicle::Spawn(GetWorld(), TEXT("Humvee"), H->ToWorld(FVector(2300, 3600, -20)), 100);
		ATCVehicle::Spawn(GetWorld(), TEXT("Pickup"), H->ToWorld(FVector(-2300, 3600, -20)), 80);
		ATCVehicle::Spawn(GetWorld(), TEXT("Quad"), H->ToWorld(FVector(-1500, 3700, -20)), 85);
	}
	GS->Trolls->SeedPopulation(GS->Rules.StartTrolls, GS->Rules.Difficulty >= 2 ? 8 : 4);
	GS->Alert(ETCAlert::Mission, TEXT("Welcome, Director. This is the last office of its kind. Build a Radio Tower on the roof to find out who else is alive."));
}

void ATCGameMode::PostLogin(APlayerController* PC)
{
	Super::PostLogin(PC);
	if (ATCGameState* GS = GetGameState<ATCGameState>())
	{
		// two Directors with the same name would share their saved belongings
		if (PC->PlayerState)
		{
			const FString Base = PC->PlayerState->GetPlayerName();
			FString N = Base;
			for (int32 k = 2; GS->PlayerArray.ContainsByPredicate([&](const APlayerState* S) { return S && S != PC->PlayerState && S->GetPlayerName() == N; }); ++k) N = FString::Printf(TEXT("%s %d"), *Base, k);
			if (N != Base) ChangeName(PC, N, true);
		}
		if (bReady) GS->Alert(ETCAlert::Good, FString::Printf(TEXT("%s has joined as a Director."), PC->PlayerState ? *PC->PlayerState->GetPlayerName() : TEXT("Someone")));
		if (ATCCharacter* C = Cast<ATCCharacter>(PC->GetPawn())) { C->Outfit = uint8(GS->PlayerArray.Num()); if (PC->IsLocalController()) C->bFemale = UTCSettings::Get().bFemale; }
	}
	if (UTCGameInstance* GI = UTCGameInstance::Get(this)) GI->UpdateSession();
}

void ATCGameMode::Logout(AController* C)
{
	Super::Logout(C);
	if (UTCGameInstance* GI = UTCGameInstance::Get(this)) GI->UpdateSession();
}

void ATCGameMode::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!bReady) return;
	SaveWait -= Dt;
	if (SaveWait <= 0.f)
	{
		SaveWait = AutoSave;
		UTCGameInstance* GI = UTCGameInstance::Get(this);
		if (GI && !GI->SaveSlot.IsEmpty()) UTCSaveGame::Store(GetWorld(), GI->SaveSlot);
	}
	SessionWait -= Dt;
	if (SessionWait <= 0.f)
	{
		SessionWait = 20.f;
		if (UTCGameInstance* GI = UTCGameInstance::Get(this)) GI->UpdateSession();
	}
}

void ATCGameMode::EndPlay(const EEndPlayReason::Type Reason)
{
	UTCGameInstance* GI = UTCGameInstance::Get(this);
	if (bReady && GI && !GI->SaveSlot.IsEmpty() && Reason != EEndPlayReason::Destroyed) UTCSaveGame::Store(GetWorld(), GI->SaveSlot);
	Super::EndPlay(Reason);
}
