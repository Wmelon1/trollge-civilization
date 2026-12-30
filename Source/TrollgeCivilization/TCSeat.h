#pragma once

#include "CoreMinimal.h"

class ATCCharacter;

/** A place on a chair, an armchair, a couch or a bench, wherever it stands: part of an office or carried somewhere else. */
struct FTCSeat
{
	/** On the floor below whoever sits there. */
	FVector P = FVector::ZeroVector;
	float Yaw = 0.f;
};

namespace TCSeats
{
	/** Every seat within R of a point. */
	void Near(const UObject* Ctx, const FVector& At, double R, TArray<FTCSeat>& Out);
	/** The one somebody looks at, nothing solid nearer than Far. */
	bool Look(const UObject* Ctx, const FVector& From, const FVector& Dir, double Far, FTCSeat& Out);
	/** A Director sits there; with bStaff, or one of the staff. */
	bool Taken(const UWorld* W, const FVector& P, bool bStaff, const ATCCharacter* Except = nullptr);
}
