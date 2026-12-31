#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "TCTypes.h"
#include "TCOffice.h"
#include "TCCommand.h"
#include "TCPlayerController.generated.h"

class ATCCharacter;
class ATCNpc;
class STCRoot;

UENUM()
enum class ETCTab : uint8 { Overview, People, Research, Office, Map, Squads, Missions, Radio, Transports, Vehicles, Log, Count };

UENUM()
enum class ETCPanel : uint8 { None, Tablet, Spawn, Dialogue, Loadout, Lift, Pause, Chat, Help, Briefing, Shift, Report, Arcade };

/** Local input, the user interface, and the requests a Director sends to the server. */
UCLASS()
class ATCPlayerController : public APlayerController
{
	GENERATED_BODY()
public:
	ATCPlayerController();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void PlayerTick(float Dt) override;
	virtual void UpdateCameraManager(float Dt) override;
	virtual void PawnLeavingGame() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	ATCCharacter* Me() const;

	/** Packed Trollge states (see ATCTrollgeManager::SendPackets). */
	UFUNCTION(Client, Unreliable) void ClientTrolls(const TArray<uint8>& Data);

	// ---- interface
	ETCPanel Panel = ETCPanel::None;
	ETCTab Tab = ETCTab::Overview;
	void Open(ETCPanel P);
	void OpenTab(ETCTab T);
	void Close();
	bool UiOpen() const { return Panel != ETCPanel::None; }
	TWeakObjectPtr<ATCNpc> TalkNpc;
	TWeakObjectPtr<ATCOffice> LiftOffice;
	/** Dialogue transcript: speaker, line. */
	TArray<TPair<FString, FString>> Talk;
	TArray<FString> TalkOptions;
	uint32 UiSerial = 0;
	void OpenDialogue(ATCNpc* N);
	/** The office whose tablet is shown (always the HQ for now). */
	ATCOffice* Home() const;
	FString LastReply;
	float LastReplyTime = -100.f;

	// ---- work on a chair (see TCDuty)
	void OpenShift(ETCShift K);
	ETCShift ShiftKind = ETCShift::None;
	/** What the last piece of work brought. */
	FString ShiftSay;
	float ShiftSayTime = -100.f;
	int32 ShiftDone = 0;
	UFUNCTION(Server, Reliable) void ServerShiftOn(ETCShift K);
	/** One piece of work is done. */
	UFUNCTION(Server, Reliable) void ServerShift(ETCShift K, uint8 Streak);
	UFUNCTION(Client, Reliable) void ClientShift(const FString& Text);
	UFUNCTION(Server, Reliable) void ServerBriefing(ETCTheme T);

	// ---- the morning report, achievements, games
	/** The last report this player has opened. */
	int32 ReadDay = 0;
	/** A click on a suggestion of the report. */
	UFUNCTION(Server, Reliable) void ServerTip(uint8 Index);
	UFUNCTION(Client, Reliable) void ClientAward(FName Id, int32 N, bool bMax);
	/** The office is lost: it goes into this player's memory. */
	UFUNCTION(Client, Reliable) void ClientFell(const FTCLost& L);
	/** A result of the arcade machine. */
	UFUNCTION(Server, Reliable) void ServerArcade(int32 Points);
	UFUNCTION(Client, Reliable) void ClientScore(ETCGame G, int32 Points, uint8 Place);
	/** The pool table: 1 leave it, 2 strike. */
	UFUNCTION(Server, Reliable) void ServerPool(uint8 What, float Yaw, float Power, FVector2f Spin);
	UFUNCTION(Server, Unreliable) void ServerPoolAim(float Yaw, uint8 Pull);
	/** Achievements just reached: name, what it unlocks, when. */
	struct FToast { FString Head, Text; double At = 0.0; };
	TArray<FToast> Toasts;
	/** What the last game brought, for the screen of the machine. */
	int32 LastPlace = 0;

	// ---- requests
	UFUNCTION(Server, Reliable) void ServerTalk(ATCNpc* N, const FString& Text);
	UFUNCTION(Server, Reliable) void ServerEndTalk(ATCNpc* N);
	UFUNCTION(Client, Reliable) void ClientTalk(const FString& Reply, const TArray<FString>& Options);
	UFUNCTION(Server, Reliable) void ServerResearch(FName Id, uint8 Mode);
	UFUNCTION(Server, Reliable) void ServerAutoResearch(bool b);
	UFUNCTION(Server, Reliable) void ServerRoom(FTCRoom R);
	UFUNCTION(Server, Reliable) void ServerDig();
	UFUNCTION(Server, Reliable) void ServerDemolish(int32 RoomId);
	UFUNCTION(Server, Reliable) void ServerAssign(int32 Person, ETCRole NewRole);
	UFUNCTION(Server, Reliable) void ServerAutopilot(FTCAutopilot A);
	UFUNCTION(Server, Reliable) void ServerAlarm(bool b);
	UFUNCTION(Server, Reliable) void ServerMuster(int32 Count);
	UFUNCTION(Server, Reliable) void ServerSquad(int32 Squad, ETCSquadOrder O, FVector_NetQuantize At, float Yaw);
	UFUNCTION(Server, Reliable) void ServerFormation(int32 Squad, ETCFormation F);
	UFUNCTION(Server, Reliable) void ServerDisband(int32 Squad);
	UFUNCTION(Server, Reliable) void ServerSquadAdd(int32 Squad, int32 Person);
	UFUNCTION(Server, Reliable) void ServerMission(int32 Id, int32 Squad, bool bLead);
	UFUNCTION(Server, Reliable) void ServerCancelMission(int32 Id);
	UFUNCTION(Server, Reliable) void ServerRadio(int32 Office, ETCRadio What, ETCRes Res, float Amount);
	UFUNCTION(Server, Reliable) void ServerVehicle(FName Id);
	/** A supply transport: 0 call it off, 1 leave although the road is dangerous. */
	UFUNCTION(Server, Reliable) void ServerHaul(int32 Id, uint8 What);
	/** May soldiers take this vehicle for supply transports? */
	UFUNCTION(Server, Reliable) void ServerForWork(ATCVehicle* V, bool b);
	UFUNCTION(Server, Reliable) void ServerSuper(int32 Kind, FVector_NetQuantize At, float Yaw);
	/** Sends somebody to the pedestal of the Soldier Lab. */
	UFUNCTION(Server, Reliable) void ServerToLab(int32 Person);
	UFUNCTION(Server, Reliable) void ServerCheat(const FString& Cmd);
	UFUNCTION(Client, Reliable) void ClientReply(const FString& Text, uint8 Tone);
	/** People list of the HQ, sent on demand while the tablet shows it. */
	UFUNCTION(Server, Reliable) void ServerWantPeople();
	UFUNCTION(Client, Reliable) void ClientPeople(const TArray<FTCPerson>& P, bool bFirst, bool bLast);
	TArray<FTCPerson> PeopleNext;
	TArray<FTCPerson> PeopleView;
	float PeopleTime = -100.f;
	UFUNCTION(Server, Reliable) void ServerChat(const FString& Text);
	/** Somebody takes the wheel of the vehicle I sit in and brings us to that office. */
	UFUNCTION(Server, Reliable) void ServerAutoDrive(int32 Office);
	UFUNCTION(NetMulticast, Reliable) void MulticastChat(const FString& From, const FString& Text);
	UFUNCTION(Client, Reliable) void ClientChat(const FString& From, const FString& Text);
	TArray<TPair<FString, float>> ChatLog;

	/** Squad the quick commands talk to (0 = first one). */
	int32 ActiveSquad = 0;
	FTCSquad* CurrentSquad() const;
	bool bStats = false;
	/** Where the eye was in the last picture, to notice jumps. */
	FVector LastEye = FVector::ZeroVector;
	FRotator LastGaze = FRotator::ZeroRotator;

	/** Pause menu, page with achievements and clothes. */
	void OpenAwards();

private:
	void ReadInput(float Dt);
	void ApplyMode();
	TSharedPtr<STCRoot> Root;
	float PeopleWait = 0.f;
	/** Last press of the jump key, for double taps. */
	double JumpTap = 0.0;
	int32 LastSlot = 0;
	/** The body that has got its clothes. */
	TWeakObjectPtr<ATCCharacter> Dressed;
	float DressWait = 0.f;
};
