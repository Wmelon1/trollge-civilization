#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "TCAutomation.generated.h"

/**
 * Scripted test runs: -TCScript=<file>. One step per line:
 *   until <players2|trouble|fixed|fallen|carry|helped|asks|brief> <seconds at most> | wait <seconds> | cam <x> <y> <z> <pitch> <yaw> [fov] | uncam | shot <name> | cmd <console command> | log <text> | quit
 * Screenshots land in Saved/Shots.
 */
UCLASS()
class UTCAutomation : public UTickableWorldSubsystem
{
	GENERATED_BODY()
public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UTCAutomation, STATGROUP_Tickables); }

private:
	TArray<FString> Steps;
	int32 Index = 0;
	float Wait = 0.f, UntilLeft = 0.f;
	FString Until;
	bool Holds(const FString& What) const;
	UPROPERTY() TObjectPtr<class ACameraActor> Cam;
};
