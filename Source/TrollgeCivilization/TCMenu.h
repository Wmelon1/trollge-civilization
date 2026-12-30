#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameFramework/PlayerController.h"
#include "Widgets/SCompoundWidget.h"
#include "TCMenu.generated.h"

class SBox;
class STCMenu;
class UStaticMeshComponent;
class UInstancedStaticMeshComponent;
class UCameraComponent;
class USpotLightComponent;
class UPointLightComponent;

/** The picture behind the main menu: a foggy night, the office lights far away, and somebody standing in the grass. */
UCLASS()
class ATCMenuStage : public AActor
{
	GENERATED_BODY()
public:
	ATCMenuStage();
	virtual void BeginPlay() override;
	virtual void Tick(float Dt) override;
	UPROPERTY() TObjectPtr<UCameraComponent> Camera;

private:
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Trolls;
	UPROPERTY() TObjectPtr<UPointLightComponent> Red;
	TArray<FVector> Base;
	float T = 0.f;
};

UCLASS()
class ATCMenuController : public APlayerController
{
	GENERATED_BODY()
public:
	virtual void BeginPlay() override;
	virtual void PlayerTick(float Dt) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	void OpenPage(int32 Page);

private:
	TSharedPtr<STCMenu> Menu;
	UPROPERTY() TObjectPtr<ATCMenuStage> Stage;
};

/** Main menu: worlds, LAN, settings. */
class STCMenu : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(STCMenu) {}
	SLATE_END_ARGS()
	void Construct(const FArguments& A, UWorld* W);
	void Show(int32 Page);

private:
	TSharedRef<SWidget> Home();
	TSharedRef<SWidget> Worlds();
	TSharedRef<SWidget> NewWorld();
	TSharedRef<SWidget> Join();
	TSharedRef<SWidget> Credits();
	TWeakObjectPtr<UWorld> World;
	TSharedPtr<SBox> Holder;
	FString Ip, Pass, WorldName = TEXT("New beginning");
	bool bHost = false;
	int32 Rows = -1;
};
