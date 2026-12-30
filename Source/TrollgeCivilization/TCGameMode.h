#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "TCGameMode.generated.h"

UCLASS()
class ATCGameMode : public AGameModeBase
{
	GENERATED_BODY()
public:
	ATCGameMode();
	virtual void InitGame(const FString& MapName, const FString& Options, FString& Error) override;
	virtual void PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& Id, FString& Error) override;
	virtual APlayerController* Login(UPlayer* NewPlayer, ENetRole InRole, const FString& Portal, const FString& Options, const FUniqueNetIdRepl& Id, FString& Error) override;
	virtual void StartPlay() override;
	virtual void Tick(float Dt) override;
	virtual void PostLogin(APlayerController* PC) override;
	virtual void Logout(AController* C) override;
	virtual FString InitNewPlayer(APlayerController* PC, const FUniqueNetIdRepl& Id, const FString& Options, const FString& Portal) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	/** Seconds between automatic saves. */
	float AutoSave = 240.f;

private:
	void NewWorld();
	float SaveWait = 240.f, SessionWait = 10.f;
	bool bReady = false;

	// ---- dedicated server: the world rests while nobody is there
	void Rest();
	void Wake();
	bool bResting = false;
	float AloneFor = 0.f, BackupWait = 86400.f, ReportT = 0.f;
	int32 ReportN = 0;
	/** Since when nobody has been here; the staff's work for that time is added when somebody comes back. */
	FDateTime AloneSince = FDateTime::MinValue();
	/** Somebody has been here since the server started. */
	bool bVisited = false;
	UPROPERTY() TObjectPtr<class APlayerState> Pauser;
};

UCLASS()
class ATCMenuGameMode : public AGameModeBase
{
	GENERATED_BODY()
public:
	ATCMenuGameMode();
};
