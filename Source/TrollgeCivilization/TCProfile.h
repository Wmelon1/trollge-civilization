#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "TCFun.h"
#include "TCProfile.generated.h"

class ATCCharacter;
class SWidget;
class UMeshComponent;
struct FTCWeaponDef;

/** An achievement and what it unlocks. */
struct FTCAward
{
	FName Id;
	const TCHAR* Name;
	const TCHAR* Text;
	int32 Goal;
	/** 0 nothing, 1 a coat, 2 a name plate, 3 a weapon finish; and which. */
	uint8 Gift;
	uint8 Index;
	/** Also counts in sandbox worlds. */
	bool bSandbox;
};

/** What a player keeps between worlds: achievements, clothes, the offices they lost. One file next to the worlds, on their own computer. */
UCLASS()
class UTCProfile : public USaveGame
{
	GENERATED_BODY()
public:
	static UTCProfile* Get();
	void Store();
	UPROPERTY() TMap<FName, int32> Count;
	UPROPERTY() TArray<FName> Done;
	UPROPERTY() TArray<FTCLost> Lost;
	UPROPERTY() FTCStyle Style;
	bool Has(FName Id) const { return Done.Contains(Id); }
	/** May this be worn? Gift 1..3 as in FTCAward. */
	bool Owns(uint8 Gift, uint8 Index) const;
	/** Counts something. The achievement that was reached by it, or nullptr. */
	const FTCAward* Add(FName Id, int32 N, bool bMax);
	void Fell(const FTCLost& L);
};

namespace TCAwards
{
	const TArray<FTCAward>& All();
	const FTCAward* Find(FName Id);
	/** Server: tells the player's own computer. bMax: N is a record, not something to add. */
	void Give(const ATCCharacter* C, FName Id, int32 N = 1, bool bMax = false);
	void GiveAll(const UObject* Ctx, FName Id, int32 N = 1, bool bMax = false);
	/** Server: does this Director lead all three lists? */
	void Champion(const ATCCharacter* C);
	/** The page with achievements and wardrobe, for the menu and the game. */
	TSharedRef<SWidget> Page(TFunction<void()> Back, UWorld* W);
}

namespace TCStyles
{
	struct FCoat { const TCHAR* Name; const TCHAR* Mat; FLinearColor Tint; FLinearColor Show; };
	struct FPlate { const TCHAR* Name; const TCHAR* Metal; const TCHAR* Wood; FLinearColor Back; FLinearColor Text; };
	struct FFinish { const TCHAR* Name; const TCHAR* Body; const TCHAR* Metal; FLinearColor Show; };
	const TArray<FCoat>& Coats();
	const TArray<FPlate>& Plates();
	const TArray<FFinish>& Finishes();
	/** The coat on a body or on the arms in front of the eyes. */
	void Dress(UMeshComponent* M, uint8 Coat);
	/** The finish on a weapon; tools stay as they are. */
	void Paint(UStaticMeshComponent* M, const FTCWeaponDef* W, uint8 Finish);
}
