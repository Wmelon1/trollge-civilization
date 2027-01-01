#include "TCGameMode.h"
#include "TrollgeCivilization.h"
#include "TCBuildable.h"
#include "TCCharacter.h"
#include "TCGameInstance.h"
#include "TCGameState.h"
#include "TCMenu.h"
#include "TCNames.h"
#include "TCOffice.h"
#include "TCProfile.h"
#include "TCPlayerController.h"
#include "TCSave.h"
#include "TCServer.h"
#include "TCSettings.h"
#include "TCTerrain.h"
#include "TCTrollge.h"
#include "TCVehicle.h"
#include "TCDuty.h"
#include "Engine/NetDriver.h"
#include "Engine/World.h"
#include "GameFramework/GameSession.h"
#include "GameFramework/WorldSettings.h"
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

void ATCGameMode::InitGame(const FString& MapName, const FString& Options, FString& Error)
{
	Super::InitGame(MapName, Options, Error);
	UTCGameInstance* GI = UTCGameInstance::Get(this);
	if (!FTCServer::Is() || !GI) return;
	const FTCServer& S = FTCServer::Get();
	if (GameSession) GameSession->MaxPlayers = S.MaxPlayers;
	GI->NextRules = S.Rules;
	GI->SaveSlot = S.World;
	GI->WorldName = S.Name;
	GI->LoadSlot = UGameplayStatics::DoesSaveGameExist(S.World, 0) ? S.World : FString();
	FTCServer::Backup(S.World);
}

void ATCGameMode::PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& Id, FString& Error)
{
	Super::PreLogin(Options, Address, Id, Error);
	if (!FTCServer::Is()) return;
	const FString& P = FTCServer::Get().Password;
	if (Error.IsEmpty() && !P.IsEmpty() && UGameplayStatics::ParseOption(Options, TEXT("Pass")) != FTCServer::Key(P)) Error = TEXT("This server needs a password, or the one you typed is wrong.");
	if (Error.IsEmpty() && !bReady) Error = TEXT("The server is still starting. Try again in a moment.");
	UE_LOG(LogTC, Display, TEXT("%s knocks (%s): %s"), *UGameplayStatics::ParseOption(Options, TEXT("Name")).Left(24), *Address, Error.IsEmpty() ? TEXT("welcome") : *Error);
}

APlayerController* ATCGameMode::Login(UPlayer* NewPlayer, ENetRole InRole, const FString& Portal, const FString& Options, const FUniqueNetIdRepl& Id, FString& Error)
{
	if (FTCServer::Is()) Wake();
	return Super::Login(NewPlayer, InRole, Portal, Options, Id, Error);
}

/** Nobody is here: the world stands still, so nobody dies and no raid comes. */
void ATCGameMode::Rest()
{
	UTCGameInstance* GI = UTCGameInstance::Get(this);
	if (bResting || !GI) return;
	// a world somebody has just left, or a brand new one; one that was only loaded keeps the time in its file
	const bool bSave = bVisited || !UGameplayStatics::DoesSaveGameExist(GI->SaveSlot, 0);
	if (bVisited) AloneSince = FDateTime::UtcNow();
	if (bSave) UTCSaveGame::Store(GetWorld(), GI->SaveSlot);
	bVisited = false;
	bResting = true;
	Pauser = GetWorld()->SpawnActor<APlayerState>();
	if (GameState) GameState->RemovePlayerState(Pauser);
	GetWorldSettings()->SetPauserPlayerState(Pauser);
	if (UNetDriver* D = GetWorld()->GetNetDriver()) D->SetNetServerMaxTickRate(10);
	UE_LOG(LogTC, Display, TEXT("Nobody is here. The world rests."));
}

void ATCGameMode::Wake()
{
	AloneFor = 0.f;
	bVisited = true;
	if (bResting)
	{
		bResting = false;
		GetWorldSettings()->SetPauserPlayerState(nullptr);
		if (Pauser) Pauser->Destroy();
		Pauser = nullptr;
		if (UNetDriver* D = GetWorld()->GetNetDriver()) D->SetNetServerMaxTickRate(FTCServer::Get().TickRate);
		UE_LOG(LogTC, Display, TEXT("Somebody is coming. The world goes on."));
	}
	if (AloneSince > FDateTime::MinValue()) UTCSaveGame::CatchUp(GetWorld(), AloneSince);
	AloneSince = FDateTime::MinValue();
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
	const bool bLoad = GI && !GI->LoadSlot.IsEmpty(), bServer = FTCServer::Is();
	if (bServer) if (UNetDriver* D = GetWorld()->GetNetDriver()) D->SetNetServerMaxTickRate(FTCServer::Get().TickRate);
	const bool bLoaded = bLoad && UTCSaveGame::Load(GetWorld(), GI->LoadSlot, bServer ? &AloneSince : nullptr);
	if (bServer && bLoad && !bLoaded)
	{
		// never write over a world that could not be read
		UE_LOG(LogTC, Error, TEXT("The world %s could not be read. The server stops, copies are in Saved/Backups."), *GI->LoadSlot);
		GI->SaveSlot.Empty();
		FPlatformMisc::RequestExit(false);
		return;
	}
	if (bLoaded)
	{
		if (bServer && FTCServer::Get().ChangeGrowth >= 0.f && FTCServer::Get().Change < 0) GS->Rules.Growth = FTCServer::Get().ChangeGrowth;
		if (UTCDuty* Du = bServer && FTCServer::Get().bRehire ? UTCDuty::Get(this) : nullptr) Du->bTroyBack = true;
		if (bServer && FTCServer::Get().ChangeCap > 0) GS->Rules.TrollCap = FMath::Max(200, FTCServer::Get().ChangeCap);
		if (bServer && FTCServer::Get().Change >= 0)
		{
			const int32 Was = GS->Rules.Difficulty;
			GS->Rules.SetDifficulty(uint8(FTCServer::Get().Change));
			if (FTCServer::Get().ChangeGrowth >= 0.f) GS->Rules.Growth = FTCServer::Get().ChangeGrowth;
			UE_LOG(LogTC, Display, TEXT("Difficulty of this world: %d, was %d (health %.2f, damage %.2f, growth %.2f, at most %d Trollge)"), GS->Rules.Difficulty, Was, GS->Rules.TrollHealth, GS->Rules.TrollDamage, GS->Rules.Growth, GS->Rules.TrollCap);
		}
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
	// the last office that did not make it is remembered in this one
	if (const UTCProfile* P = UTCProfile::Get(); P->Lost.Num()) GS->Memory = P->Lost.Last();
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
	if (FTCServer::Is())
	{
		AloneFor = GetNumPlayers() > 0 ? 0.f : AloneFor + Dt;
		if (AloneFor > FTCServer::Get().RestAfter) { Rest(); return; }
		BackupWait -= Dt;
		if (BackupWait <= 0.f) { BackupWait = 86400.f; FTCServer::Backup(FTCServer::Get().World); }
		if (!bVisited) return;                                             // nothing has happened yet that would be worth saving
		// a line now and then that tells whether the machine keeps up
		ReportT += Dt;
		++ReportN;
		if (ReportT >= 300.f)
		{
			const ATCGameState* GS = GetGameState<ATCGameState>();
			UE_LOG(LogTC, Display, TEXT("%d here, day %d, %d people, %d Trollge, %.0f of %d steps per second"), GetNumPlayers(), GS->Day(), GS->HQ() ? GS->HQ()->People.Num() : 0, GS->Trolls ? GS->Trolls->Num() : 0, ReportN / ReportT, FTCServer::Get().TickRate);
			ReportT = 0.f;
			ReportN = 0;
		}
	}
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
	// a resting server has saved already, and the file knows since when nobody has been here
	if (bReady && GI && !GI->SaveSlot.IsEmpty() && Reason != EEndPlayReason::Destroyed && (!FTCServer::Is() || bVisited)) UTCSaveGame::Store(GetWorld(), GI->SaveSlot);
	Super::EndPlay(Reason);
}
