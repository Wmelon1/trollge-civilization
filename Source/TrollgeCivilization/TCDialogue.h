#pragma once

#include "CoreMinimal.h"

class ATCNpc;
class ATCCharacter;

/** Conversation with inhabitants: understands typed sentences and buttons alike, and acts on what is asked. */
namespace TCDialogue
{
	/** Server. Empty text = greeting. */
	FString Reply(ATCNpc* N, ATCCharacter* Who, const FString& Text, TArray<FString>& Options);
}
