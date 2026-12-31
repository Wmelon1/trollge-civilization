#pragma once

#include "CoreMinimal.h"
#include "TCTypes.h"

class ATCNpc;
class ATCCharacter;

/** Conversation with inhabitants: understands typed sentences and buttons alike, and acts on what is asked. */
namespace TCDialogue
{
	/** The room somebody talks about. Every room has to be understood by its own name (tc.words). */
	ETCRoom Room(const FString& Text);
	/** Server. Empty text = greeting. */
	FString Reply(ATCNpc* N, ATCCharacter* Who, const FString& Text, TArray<FString>& Options);
}
