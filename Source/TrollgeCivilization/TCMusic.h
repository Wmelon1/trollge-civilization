#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "TCMusic.generated.h"

class UAudioComponent;

/** Ambience and music that follow the time of day, the weather, the place and the danger. */
UCLASS()
class UTCMusic : public UTickableWorldSubsystem
{
	GENERATED_BODY()
public:
	virtual bool DoesSupportWorldType(const EWorldType::Type T) const override { return T == EWorldType::Game || T == EWorldType::PIE; }
	virtual void Tick(float Dt) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UTCMusic, STATGROUP_Tickables); }

private:
	void Mix(int32 Track, float Goal, float Dt, float Speed);
	UPROPERTY() TArray<TObjectPtr<UAudioComponent>> Comp;
	TArray<float> Vol;
	float Danger = 0.f, Rest = 40.f, Playing = 0.f;
	bool bNight = false;
};
