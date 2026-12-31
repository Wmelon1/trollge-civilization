#pragma once

#include "CoreMinimal.h"
#include "TCTypes.h"
#include "TCFun.generated.h"

/** Games that keep a list of the best. Saved, so only ever add at the end. */
UENUM()
enum class ETCGame : uint8 { Arcade, Pool, Range, Count };

/** One line on a list of the best. */
USTRUCT()
struct FTCScore
{
	GENERATED_BODY()
	UPROPERTY() ETCGame Game = ETCGame::Arcade;
	UPROPERTY() FString Name;
	UPROPERTY() int32 Points = 0;
};

/** An office that did not make it. */
USTRUCT()
struct FTCLost
{
	GENERATED_BODY()
	UPROPERTY() FString Name;
	UPROPERTY() int32 Day = 0;
	/** The most people who ever lived there, and how many Trollge fell. */
	UPROPERTY() int32 People = 0;
	UPROPERTY() int32 Kills = 0;
	bool Is() const { return Day > 0; }
};

/** What a Director wears and carries: index into TCStyle's lists, 0 = as issued. */
USTRUCT()
struct FTCStyle
{
	GENERATED_BODY()
	UPROPERTY() uint8 Coat = 0;
	UPROPERTY() uint8 Plate = 0;
	UPROPERTY() uint8 Finish = 0;
	bool operator==(const FTCStyle& O) const { return Coat == O.Coat && Plate == O.Plate && Finish == O.Finish; }
};

/** A suggestion of the morning report, done with one click. */
UENUM()
enum class ETCTip : uint8 { Roles, Room, Research, Buy, Brief };

USTRUCT()
struct FTCTip
{
	GENERATED_BODY()
	UPROPERTY() ETCTip Kind = ETCTip::Roles;
	/** What the button says, and why. */
	UPROPERTY() FString Text;
	UPROPERTY() FString Why;
	UPROPERTY() ETCRole Role = ETCRole::Civilian;
	UPROPERTY() ETCRoom Room = ETCRoom::None;
	UPROPERTY() ETCRes Res = ETCRes::Food;
	UPROPERTY() FName Tech;
	UPROPERTY() int32 Office = 0;
	UPROPERTY() int32 N = 0;
	UPROPERTY() bool bDone = false;
};

/** Something that will run out. */
USTRUCT()
struct FTCLow
{
	GENERATED_BODY()
	UPROPERTY() FString What;
	/** Hours until then. */
	UPROPERTY() float Hours = 0.f;
	UPROPERTY() float Rate = 0.f;
};

/** What money is earned with and spent on. */
UENUM()
enum class ETCMoney : uint8 { Work, Shifts, Sales, Missions, StaffRooms, Rooms, StaffObjects, Objects, Vehicles, Buying, Lab, Other, Count };

/** One line of the accounts. */
USTRUCT()
struct FTCCash
{
	GENERATED_BODY()
	UPROPERTY() ETCMoney What = ETCMoney::Other;
	UPROPERTY() float Amount = 0.f;
};

/** One page at six in the morning. */
USTRUCT()
struct FTCReport
{
	GENERATED_BODY()
	UPROPERTY() int32 Day = 0;
	UPROPERTY() TArray<FString> News;
	UPROPERTY() TArray<FTCLow> Low;
	/** Money since the last report, and all of it together. */
	UPROPERTY() TArray<FTCCash> Cash;
	UPROPERTY() float CashSum = 0.f;
	UPROPERTY() TArray<FTCTip> Tips;
	UPROPERTY() FString Last;
};

/** How things stood when the last report was written. */
USTRUCT()
struct FTCSnap
{
	GENERATED_BODY()
	UPROPERTY() float Hours = -1.f;
	UPROPERTY() FTCStock Stock;
	UPROPERTY() int32 People = 0;
	UPROPERTY() int32 Deaths = 0;
	UPROPERTY() int32 Kills = 0;
	UPROPERTY() int32 Techs = 0;
	UPROPERTY() int32 Hauls = 0;
	UPROPERTY() int32 Lost = 0;
	UPROPERTY() TArray<int32> Rooms;
};

class ATCGameState;
class ATCCharacter;

namespace TCReport
{
	const TCHAR* CashName(ETCMoney K);
	/** Server, once a second: writes the page when it is time. bNow: at once (tests). */
	void Tick(ATCGameState* GS, bool bNow = false);
	/** Server: a click on a suggestion. Returns what is to be said about it. */
	FString Do(ATCCharacter* By, int32 Index);
	/** Server: takes note of how things stand. */
	void Remember(ATCGameState* GS);
}

namespace TCScores
{
	const TCHAR* Name(ETCGame G);
	/** The best of a game, best first. */
	TArray<FTCScore> Top(const ATCGameState* GS, ETCGame G);
	/** Server: enters a result. Place 1..5, 0 = not among them. */
	int32 Enter(ATCGameState* GS, ETCGame G, const FString& Name, int32 Points);
}
