#include "TCGameInstance.h"
#include "TrollgeCivilization.h"
#include "TCServer.h"
#include "TCSettings.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Online/OnlineSessionNames.h"
#include "OnlineSubsystem.h"
#include "OnlineSubsystemUtils.h"
#include "IPAddress.h"
#include "SocketSubsystem.h"

static const FName TCKeyName(TEXT("TCNAME"));
static const FName TCKeyDay(TEXT("TCDAY"));
static const FName TCKeyCount(TEXT("TCCOUNT"));

UTCGameInstance* UTCGameInstance::Get(const UObject* Ctx)
{
	const UWorld* W = Ctx ? Ctx->GetWorld() : nullptr;
	return W ? Cast<UTCGameInstance>(W->GetGameInstance()) : nullptr;
}

IOnlineSessionPtr UTCGameInstance::Sessions() const
{
	const IOnlineSubsystem* O = Online::GetSubsystem(GetWorld());
	return O ? O->GetSessionInterface() : nullptr;
}

void UTCGameInstance::Init()
{
	Super::Init();
	if (GEngine)
	{
		HNet = GEngine->OnNetworkFailure().AddUObject(this, &UTCGameInstance::OnNetFail);
		HTravel = GEngine->OnTravelFailure().AddUObject(this, &UTCGameInstance::OnTravelFail);
	}
}

void UTCGameInstance::Shutdown()
{
	if (GEngine)
	{
		GEngine->OnNetworkFailure().Remove(HNet);
		GEngine->OnTravelFailure().Remove(HTravel);
	}
	Super::Shutdown();
}

void UTCGameInstance::OnNetFail(UWorld* W, UNetDriver* D, ENetworkFailure::Type T, const FString& Err)
{
	// refused at the door: the server says why
	Message = T == ENetworkFailure::PendingConnectionFailure && !Err.IsEmpty() ? Err : FString::Printf(TEXT("Connection lost: %s"), Err.IsEmpty() ? ENetworkFailure::ToString(T) : *Err);
	Status.Empty();
	UE_LOG(LogTC, Display, TEXT("Network: %s"), *Message);
}

void UTCGameInstance::OnTravelFail(UWorld* W, ETravelFailure::Type T, const FString& Err)
{
	Message = FString::Printf(TEXT("Could not travel: %s"), Err.IsEmpty() ? ETravelFailure::ToString(T) : *Err);
	Status.Empty();
}

void UTCGameInstance::StartWorld(bool bHost)
{
	bHosting = bHost;
	Message.Empty();
	Status = bHost ? TEXT("Opening the office to the network...") : TEXT("Loading the world...");
	if (bHost)
	{
		if (IOnlineSessionPtr S = Sessions())
		{
			if (S->GetNamedSession(NAME_GameSession)) S->DestroySession(NAME_GameSession);
			FOnlineSessionSettings Q;
			Q.bIsLANMatch = true;
			Q.bShouldAdvertise = true;
			Q.bAllowJoinInProgress = true;
			Q.bUsesPresence = false;
			Q.bAllowInvites = false;
			Q.NumPublicConnections = 8;
			Q.Set(TCKeyName, FString::Printf(TEXT("%s's office"), *UTCSettings::Get().PlayerName), EOnlineDataAdvertisementType::ViaOnlineServiceAndPing);
			Q.Set(TCKeyDay, 1, EOnlineDataAdvertisementType::ViaOnlineServiceAndPing);
			Q.Set(TCKeyCount, 1, EOnlineDataAdvertisementType::ViaOnlineServiceAndPing);
			HCreate = S->AddOnCreateSessionCompleteDelegate_Handle(FOnCreateSessionCompleteDelegate::CreateUObject(this, &UTCGameInstance::OnCreated));
			if (S->CreateSession(0, NAME_GameSession, Q)) return;
			S->ClearOnCreateSessionCompleteDelegate_Handle(HCreate);
		}
		OnCreated(NAME_GameSession, false);
		return;
	}
	UGameplayStatics::OpenLevel(this, TEXT("/Game/Maps/TrollgeWorld"));
}

void UTCGameInstance::OnCreated(FName Name, bool bOk)
{
	if (IOnlineSessionPtr S = Sessions())
	{
		S->ClearOnCreateSessionCompleteDelegate_Handle(HCreate);
		if (bOk) S->StartSession(NAME_GameSession);
	}
	UE_LOG(LogTC, Display, TEXT("LAN session created: %d"), bOk);
	UGameplayStatics::OpenLevel(this, TEXT("/Game/Maps/TrollgeWorld"), true, TEXT("listen?bIsLanMatch=1"));
}

/** What a friend types when the list stays empty. Only shown on this computer. */
FString UTCGameInstance::MyAddress()
{
	ISocketSubsystem* S = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
	if (!S) return FString();
	bool bAll = false;
	const TSharedRef<FInternetAddr> A = S->GetLocalHostAddr(*GLog, bAll);
	return A->IsValid() ? A->ToString(false) : FString();
}

void UTCGameInstance::UpdateSession()
{
	const ATCGameState* GS = ATCGameState::Get(GetWorld());
	IOnlineSessionPtr S = Sessions();
	if (!bHosting || !GS || !S.IsValid()) return;
	if (FOnlineSessionSettings* Q = S->GetSessionSettings(NAME_GameSession))
	{
		Q->Set(TCKeyDay, GS->Day(), EOnlineDataAdvertisementType::ViaOnlineServiceAndPing);
		Q->Set(TCKeyCount, GS->PlayerArray.Num(), EOnlineDataAdvertisementType::ViaOnlineServiceAndPing);
		S->UpdateSession(NAME_GameSession, *Q, false);
	}
}

void UTCGameInstance::ToMenu()
{
	if (IOnlineSessionPtr S = Sessions()) if (S->GetNamedSession(NAME_GameSession)) S->DestroySession(NAME_GameSession);
	bHosting = false;
	Status.Empty();
	UGameplayStatics::OpenLevel(this, TEXT("/Game/Maps/MainMenu"));
}

void UTCGameInstance::JoinIp(const FString& Ip, const FString& Password)
{
	FString A = Ip.TrimStartAndEnd();
	if (A.IsEmpty()) { Message = TEXT("Type the address of the host first, for example 192.168.1.20"); return; }
	Message.Empty();
	Status = FString::Printf(TEXT("Connecting to %s..."), *A);
	UTCSettings& S = UTCSettings::Get();
	FString Key = FTCServer::Key(Password);
	if (Key.IsEmpty() && A == S.LastAddress) Key = S.LastKey;
	S.LastAddress = A;
	S.LastKey = Key;
	S.Store();
	FString Url = FString::Printf(TEXT("%s?Name=%s"), *A, *S.PlayerName.Replace(TEXT(" "), TEXT("_")));
	if (!Key.IsEmpty()) Url += TEXT("?Pass=") + Key;
	if (APlayerController* PC = GetFirstLocalPlayerController()) PC->ClientTravel(Url, TRAVEL_Absolute);
}

void UTCGameInstance::FindGames()
{
	IOnlineSessionPtr S = Sessions();
	if (!S.IsValid() || bSearching) return;
	bSearching = true;
	Found.Reset();
	Search = MakeShared<FOnlineSessionSearch>();
	Search->bIsLanQuery = true;
	Search->MaxSearchResults = 40;
	Search->TimeoutInSeconds = 4.f;
	HFind = S->AddOnFindSessionsCompleteDelegate_Handle(FOnFindSessionsCompleteDelegate::CreateUObject(this, &UTCGameInstance::OnFound));
	if (!S->FindSessions(0, Search.ToSharedRef())) OnFound(false);
}

void UTCGameInstance::OnFound(bool bOk)
{
	bSearching = false;
	if (IOnlineSessionPtr S = Sessions()) S->ClearOnFindSessionsCompleteDelegate_Handle(HFind);
	Found.Reset();
	if (!Search.IsValid()) return;
	for (int32 i = 0; i < Search->SearchResults.Num(); ++i)
	{
		const FOnlineSessionSearchResult& R = Search->SearchResults[i];
		FTCServerRow& Q = Found.AddDefaulted_GetRef();
		Q.Index = i;
		R.Session.SessionSettings.Get(TCKeyName, Q.Name);
		R.Session.SessionSettings.Get(TCKeyDay, Q.Day);
		R.Session.SessionSettings.Get(TCKeyCount, Q.Players);
		Q.MaxPlayers = R.Session.SessionSettings.NumPublicConnections;
		Q.Host = R.Session.OwningUserName;
		int32 Dash = INDEX_NONE;
		if (Q.Host.FindLastChar(TEXT('-'), Dash) && Q.Host.Len() - Dash > 20) Q.Host.LeftInline(Dash);   // the computer name is enough
		Q.Ping = R.PingInMs;
		if (Q.Name.IsEmpty()) Q.Name = Q.Host;
	}
	UE_LOG(LogTC, Display, TEXT("LAN search: %d games"), Found.Num());
}

void UTCGameInstance::JoinFound(int32 I)
{
	IOnlineSessionPtr S = Sessions();
	if (!S.IsValid() || !Search.IsValid() || !Search->SearchResults.IsValidIndex(I)) return;
	Status = TEXT("Joining...");
	Message.Empty();
	if (S->GetNamedSession(NAME_GameSession)) S->DestroySession(NAME_GameSession);
	HJoin = S->AddOnJoinSessionCompleteDelegate_Handle(FOnJoinSessionCompleteDelegate::CreateUObject(this, &UTCGameInstance::OnJoined));
	S->JoinSession(0, NAME_GameSession, Search->SearchResults[I]);
}

void UTCGameInstance::OnJoined(FName Name, EOnJoinSessionCompleteResult::Type R)
{
	IOnlineSessionPtr S = Sessions();
	if (!S.IsValid()) return;
	S->ClearOnJoinSessionCompleteDelegate_Handle(HJoin);
	FString Url;
	if (R == EOnJoinSessionCompleteResult::Success && S->GetResolvedConnectString(NAME_GameSession, Url)) JoinIp(Url);
	else { Status.Empty(); Message = TEXT("The host did not answer."); }
}

FString UTCLocalPlayer::GetNickname() const
{
	const FString N = UTCSettings::Get().PlayerName.TrimStartAndEnd().Replace(TEXT("?"), TEXT("")).Replace(TEXT("="), TEXT(""));
	return N.IsEmpty() ? FString(TEXT("Director")) : N.Left(20);
}
