#pragma once

#include "CoreMinimal.h"

namespace TCNames
{
	/** A name for an office that nobody has heard before, fitting what is done there. Taken: names already in use, the new one is added. */
	FString Office(const FString& Type, const FString& Specialty, FRandomStream& R, TArray<FString>& Taken);
}
