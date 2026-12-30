#include "TCAutomation.h"
#include "TrollgeCivilization.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

bool UTCAutomation::ShouldCreateSubsystem(UObject* Outer) const
{
	FString F;
	const UWorld* W = Cast<UWorld>(Outer);
	return Super::ShouldCreateSubsystem(Outer) && W && W->IsGameWorld() && FParse::Value(FCommandLine::Get(), TEXT("-TCScript="), F);
}

void UTCAutomation::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	FString F;
	FParse::Value(FCommandLine::Get(), TEXT("-TCScript="), F);
	FFileHelper::LoadFileToStringArray(Steps, *F);
	UE_LOG(LogTC, Display, TEXT("TCTEST script %s: %d steps, map %s"), *F, Steps.Num(), *InWorld.GetMapName());
}

void UTCAutomation::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	UWorld* W = GetWorld();
	APlayerController* PC = W ? W->GetFirstPlayerController() : nullptr;
	if (!PC)
	{
		return;
	}
	if (Cam && PC->GetViewTarget() != Cam && Cam->ActorHasTag(TEXT("on")))
	{
		PC->SetViewTarget(Cam);
	}
	Wait -= DeltaTime;
	while (Wait <= 0.f && Steps.IsValidIndex(Index))
	{
		FString Line = Steps[Index++].TrimStartAndEnd();
		if (Line.IsEmpty() || Line.StartsWith(TEXT("#")))
		{
			continue;
		}
		if (Line.StartsWith(TEXT("@")))
		{
			// @MapName step: only while that map is running (scripts start over after travelling)
			FString On, Do;
			if (!Line.Mid(1).Split(TEXT(" "), &On, &Do) || !W->GetMapName().Contains(On))
			{
				continue;
			}
			Line = Do;
		}
		FString Op, Rest;
		if (!Line.Split(TEXT(" "), &Op, &Rest))
		{
			Op = Line;
		}
		TArray<FString> A;
		Rest.ParseIntoArrayWS(A);
		if (Op == TEXT("wait"))
		{
			Wait = FCString::Atof(*Rest);
		}
		else if (Op == TEXT("cam") && A.Num() >= 5)
		{
			if (!Cam)
			{
				Cam = W->SpawnActor<ACameraActor>();
				Cam->GetCameraComponent()->bConstrainAspectRatio = false;
			}
			Cam->SetActorLocationAndRotation(FVector(FCString::Atod(*A[0]), FCString::Atod(*A[1]), FCString::Atod(*A[2])), FRotator(FCString::Atod(*A[3]), FCString::Atod(*A[4]), 0));
			Cam->GetCameraComponent()->SetFieldOfView(A.Num() > 5 ? FCString::Atof(*A[5]) : 80.f);
			Cam->Tags.AddUnique(TEXT("on"));
			PC->SetViewTarget(Cam);
		}
		else if (Op == TEXT("uncam"))
		{
			if (Cam)
			{
				Cam->Tags.Reset();
			}
			PC->SetViewTarget(PC->GetPawn());
		}
		else if (Op == TEXT("shot"))
		{
			FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Shots") / Rest + TEXT(".png"), true, false);
			Wait = 0.35f;
		}
		else if (Op == TEXT("cmd"))
		{
			// a server made for release takes no commands from the players who are connected
			if (IsRunningDedicatedServer()) IConsoleManager::Get().ProcessUserConsoleInput(*Rest, *GLog, PC->GetWorld());
			else PC->ConsoleCommand(Rest, true);
		}
		else if (Op == TEXT("log"))
		{
			UE_LOG(LogTC, Display, TEXT("TCTEST %s"), *Rest);
		}
		else if (Op == TEXT("quit"))
		{
			UE_LOG(LogTC, Display, TEXT("TCTEST done"));
			FPlatformMisc::RequestExit(false);
			return;
		}
	}
}
