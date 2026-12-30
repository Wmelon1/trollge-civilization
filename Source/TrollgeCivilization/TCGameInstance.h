#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "Interfaces/OnlineSessionInterface.h"
#include "OnlineSessionSettings.h"
#include "TCGameState.h"
#include "Engine/LocalPlayer.h"
#include "TCGameInstance.generated.h"

/** One LAN game found on the network. */
struct FTCServerRow
{
	FString Name;
	FString Host;
	int32 Players = 0;
	int32 MaxPlayers = 0;
	int32 Day = 0;
	int32 Ping = 0;
	int32 Index = 0;
};

/** Survives map changes: chosen rules, save slot, LAN sessions. */
/** Carries the name from the settings into every game this computer joins or hosts. */
UCLASS()
class UTCLocalPlayer : public ULocalPlayer
{
	GENERATED_BODY()
public:
	virtual FString GetNickname() const override;
};

UCLASS()
class UTCGameInstance : public UGameInstance
{
	GENERATED_BODY()
public:
	virtual void Init() override;
	virtual void Shutdown() override;
	static UTCGameInstance* Get(const UObject* Ctx);

	/** Rules for the next world, set by the menu. */
	FTCRules NextRules;
	/** Slot to load, empty = fresh world. */
	FString LoadSlot;
	/** Slot the running world saves into. */
	FString SaveSlot;
	FString WorldName;
	bool bHosting = false;
	static FString MyAddress();
	FString Status;
	/** Shown once in the main menu (disconnects, errors). */
	FString Message;

	void StartWorld(bool bHost);
	void ToMenu();
	/** Without a password the one that worked for this address the last time is used. */
	void JoinIp(const FString& Ip, const FString& Password = FString());
	void FindGames();
	void JoinFound(int32 Index);
	void UpdateSession();
	TArray<FTCServerRow> Found;
	bool bSearching = false;

private:
	void OnCreated(FName Name, bool bOk);
	void OnFound(bool bOk);
	void OnJoined(FName Name, EOnJoinSessionCompleteResult::Type R);
	void OnNetFail(UWorld* W, UNetDriver* D, ENetworkFailure::Type T, const FString& Err);
	void OnTravelFail(UWorld* W, ETravelFailure::Type T, const FString& Err);
	IOnlineSessionPtr Sessions() const;
	TSharedPtr<FOnlineSessionSearch> Search;
	FDelegateHandle HCreate, HFind, HJoin, HNet, HTravel;
};
