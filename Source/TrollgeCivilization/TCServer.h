#pragma once

#include "CoreMinimal.h"
#include "TCGameState.h"

/** A dedicated server: nobody sits in front of it. What it does is written in Saved/Server.ini, made with a password of its own at the first start. */
struct FTCServer
{
	/** Name of the world and of the file it is saved in. */
	FString Name, World;
	FString Password;
	int32 MaxPlayers = 4;
	/** How often per second the world is computed. */
	int32 TickRate = 30;
	/** Seconds without a Director before the world rests. */
	float RestAfter = 60.f;
	/** Only for a world that does not exist yet. */
	/** Difficulty for a world that already exists; -1 = it keeps its own. */
	int32 Change = -1;
	/** The same for how fast they multiply and how many there can be; -1 = as it is. */
	float ChangeGrowth = -1.f;
	int32 ChangeCap = -1;
	/** Troy was fired and is wanted back. */
	bool bRehire = false;
	FTCRules Rules;

	static bool Is();
	static const FTCServer& Get();
	/** Travels over the network instead of the password itself. */
	static FString Key(const FString& Password);
	/** Folder for copies of the world. */
	static void Backup(const FString& Slot);
};
