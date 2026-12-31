#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TCPet.generated.h"

class ATCCharacter;
class ATCNpc;
class ATCOffice;
class UStaticMeshComponent;

/** The office cat. The night shift calls her Problem. She sleeps on keyboards, and she knows from where they will come. */
UCLASS()
class ATCCat : public AActor
{
	GENERATED_BODY()
public:
	ATCCat();
	virtual void BeginPlay() override;
	virtual void Tick(float Dt) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** 0 on her feet, 1 sitting, 2 asleep, 3 hissing. */
	UPROPERTY(Replicated) uint8 Pose = 0;
	UPROPERTY(Replicated) FVector_NetQuantize10 At = FVector::ZeroVector;
	UPROPERTY(Replicated) uint8 Yaw = 0;
	/** Being petted. */
	UPROPERTY(Replicated) bool bPurr = false;
	FString Prompt() const;
	/** Server. */
	void Pet(ATCCharacter* By);
	/** Server, tests: 0 a keyboard, 1 a seat, 2 a Director, 3 somebody of the staff, 4 a rug, 5 Troy, 6 the raid (bearing). */
	bool Send(int32 What, float Bearing = 0.f);
	FString State() const;
	/** Tests: she has walked long enough. */
	void Skip() { if (Doing == 1 && Path.Num()) { SetActorLocation(Path.Last()); PathI = Path.Num(); } }
	UFUNCTION(NetMulticast, Unreliable) void MulticastSound(uint8 Kind);

private:
	void Think(float Dt);
	void Step(float Dt);
	void Picture(float Dt);
	bool Go(const FVector& Floor);
	void Down();
	struct FAim
	{
		bool b = false;
		/** The way there, and the place itself, which may be a jump away. */
		FVector Floor = FVector::ZeroVector, Perch = FVector::ZeroVector;
		float Yaw = 0.f, Stay = 20.f;
		uint8 Pose = 1;
		bool bJump = false, bRun = false;
		TWeakObjectPtr<AActor> Watch;
	} Aim;
	TArray<FVector> Path;
	int32 PathI = 0;
	/** 0 waits, 1 walks, 2 in the air, 3 is there. */
	uint8 Doing = 0;
	float Wait = 2.f, HopT = 0.f, HissT = 0.f, Slow = 0.f, NetWait = 0.f, PurrT = 0.f, Stuck = 0.f;
	FVector HopA = FVector::ZeroVector, HopB = FVector::ZeroVector;
	bool bUp = false, bWarned = false;
	FVector Ground = FVector::ZeroVector;
	TSet<int32> Known;
	FString From;
	TMap<TWeakObjectPtr<ATCCharacter>, double> Petted;

	// ---- the picture
	FVector ShowP = FVector::ZeroVector;
	float ShowYaw = 0.f, Phase = 0.f, HeadYaw = 0.f, HeadPitch = 0.f, BlinkT = 2.f;
	int32 Frame = -1, Head = -1;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Face;
};
