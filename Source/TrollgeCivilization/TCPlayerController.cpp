#include "TCPlayerController.h"
#include "TCSave.h"
#include "TrollgeCivilization.h"
#include "TCBuildable.h"
#include "TCCatalog.h"
#include "TCCharacter.h"
#include "TCConvoy.h"
#include "TCDialogue.h"
#include "TCDuty.h"
#include "TCFx.h"
#include "TCGameState.h"
#include "TCLab.h"
#include "TCNpc.h"
#include "TCNvidia.h"
#include "TCPlay.h"
#include "TCProfile.h"
#include "Camera/PlayerCameraManager.h"
#include "TCSettings.h"
#include "TCTerrain.h"
#include "TCTrollge.h"
#include "TCUI.h"
#include "TCVehicle.h"
#include "Components/SpotLightComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerState.h"
#include "Net/UnrealNetwork.h"

ATCPlayerController::ATCPlayerController()
{
	PrimaryActorTick.bCanEverTick = true;
	bShouldPerformFullTickWhenPaused = false;
}

void ATCPlayerController::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const { Super::GetLifetimeReplicatedProps(OutLifetimeProps); }

ATCCharacter* ATCPlayerController::Me() const { return Cast<ATCCharacter>(GetPawn()); }
ATCOffice* ATCPlayerController::Home() const { const ATCGameState* GS = ATCGameState::Get(this); return GS ? GS->HQ() : nullptr; }

FTCSquad* ATCPlayerController::CurrentSquad() const
{
	ATCGameState* GS = ATCGameState::Get(this);
	if (!GS || GS->Squads.Num() == 0) return nullptr;
	if (FTCSquad* S = GS->Squad(ActiveSquad)) if (!S->Mission) return S;
	for (FTCSquad& S : GS->Squads) if (S.Leader == GetPawn() && !S.Mission) return &S;
	for (FTCSquad& S : GS->Squads) if (!S.Mission) return &S;
	return nullptr;
}

void ATCPlayerController::BeginPlay()
{
	Super::BeginPlay();
	if (IsLocalController())
	{
		UTCSettings::Get().Apply(GetWorld());
		if (UGameViewportClient* V = GetWorld()->GetGameViewport())
		{
			Root = SNew(STCRoot).PC(this);
			V->AddViewportWidgetContent(Root.ToSharedRef(), 10);
		}
		ApplyMode();
	}
}

void ATCPlayerController::PawnLeavingGame()
{
	UTCSaveGame::Remember(Me());
	Super::PawnLeavingGame();
}

void ATCPlayerController::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Root.IsValid())
	{
		if (UGameViewportClient* V = GetWorld()->GetGameViewport()) V->RemoveViewportWidgetContent(Root.ToSharedRef());
		Root.Reset();
	}
	Super::EndPlay(Reason);
}

void ATCPlayerController::ClientTrolls_Implementation(const TArray<uint8>& Data)
{
	if (ATCTrollgeManager* M = ATCTrollgeManager::Get(this)) M->ReceivePacket(Data);
}

// ------------------------------------------------------------------ panels
void ATCPlayerController::ApplyMode()
{
	const bool bUi = UiOpen();
	bShowMouseCursor = bUi;
	if (bUi)
	{
		FInputModeGameAndUI M;
		M.SetLockMouseToViewportBehavior(EMouseLockMode::LockInFullscreen);
		M.SetHideCursorDuringCapture(false);
		if (Root.IsValid()) M.SetWidgetToFocus(Root->FocusTarget());
		SetInputMode(M);
	}
	else
	{
		SetInputMode(FInputModeGameOnly());
		FlushPressedKeys();
	}
	if (ATCCharacter* C = Me())
	{
		C->SetTrigger(false);
		C->SetAlt(false);
	}
}

void ATCPlayerController::Open(ETCPanel P)
{
	if (Panel == P && P != ETCPanel::Dialogue) { Close(); return; }
	if (Panel == ETCPanel::Shift) ServerShiftOn(ETCShift::None);
	if (Panel == ETCPanel::Dialogue && TalkNpc.IsValid()) ServerEndTalk(TalkNpc.Get());
	Panel = P;
	if (P == ETCPanel::Briefing) PeopleWait = 0.f;
	++UiSerial;
	if (Root.IsValid()) Root->Rebuild();
	ApplyMode();
	if (UTCFx* Fx = UTCFx::Get(this)) Fx->Play2D(TEXT("UiOpen"), .35f);
}

void ATCPlayerController::OpenAwards()
{
	Panel = ETCPanel::None;
	if (Root.IsValid()) Root->bAwards = true;
	Open(ETCPanel::Pause);
}

void ATCPlayerController::OpenTab(ETCTab T)
{
	Tab = T;
	if (Panel == ETCPanel::Tablet) { ++UiSerial; if (Root.IsValid()) Root->Rebuild(); }
	else Open(ETCPanel::Tablet);
	if (T == ETCTab::People || T == ETCTab::Squads) ServerWantPeople();
}

void ATCPlayerController::Close()
{
	if (Panel == ETCPanel::None) return;
	if (Panel == ETCPanel::Shift) ServerShiftOn(ETCShift::None);
	if (Panel == ETCPanel::Dialogue && TalkNpc.IsValid()) ServerEndTalk(TalkNpc.Get());
	Panel = ETCPanel::None;
	TalkNpc.Reset();
	++UiSerial;
	if (Root.IsValid()) Root->Rebuild();
	ApplyMode();
	if (UTCFx* Fx = UTCFx::Get(this)) Fx->Play2D(TEXT("UiClose"), .3f);
}

void ATCPlayerController::OpenShift(ETCShift K)
{
	if (K == ETCShift::None) return;
	ShiftKind = K;
	ShiftSay.Reset();
	ShiftDone = 0;
	Open(ETCPanel::Shift);
	ServerShiftOn(K);
}

void ATCPlayerController::ServerShiftOn_Implementation(ETCShift K)
{
	ATCCharacter* C = Me();
	if (!C) return;
	C->Shift = K != ETCShift::None && C->Sit.b && TCDuty::WorkAt(C, C->Sit.P) == K ? K : ETCShift::None;
	C->ForceNetUpdate();
}

void ATCPlayerController::ServerShift_Implementation(ETCShift K, uint8 Streak)
{
	UTCDuty* D = UTCDuty::Get(this);
	const FString S = D ? D->Shift(Me(), K, Streak) : FString();
	if (!S.IsEmpty()) ClientShift(S);
}

void ATCPlayerController::ClientShift_Implementation(const FString& Text)
{
	ShiftSay = Text;
	ShiftSayTime = GetWorld()->GetTimeSeconds();
	++ShiftDone;
}

void ATCPlayerController::ServerBriefing_Implementation(ETCTheme T)
{
	UTCDuty* D = UTCDuty::Get(this);
	const FString S = D ? D->CallBriefing(Me(), T) : FString();
	if (!S.IsEmpty()) ClientReply(S, 1);
	else ClientReply(TEXT("They are on their way. Take a seat, there are chairs for every Director."), 0);
}

void ATCPlayerController::OpenDialogue(ATCNpc* N)
{
	if (!N) return;
	TalkNpc = N;
	Talk.Reset();
	TalkOptions.Reset();
	Panel = ETCPanel::None;
	Open(ETCPanel::Dialogue);
	ServerTalk(N, FString());
}

// ------------------------------------------------------------------ input
void ATCPlayerController::PlayerTick(float Dt)
{
	Super::PlayerTick(Dt);
	if (!IsLocalController()) return;
	UTCSettings::Get().Watch();
	// the world goes on behind the tablet, and so do the generated frames: every restart costs a moment of late controls
	TCNv::Tick(Panel == ETCPanel::Pause);
	ReadInput(Dt);
	if (Panel == ETCPanel::Report) if (const ATCGameState* GS = ATCGameState::Get(this)) ReadDay = GS->Report.Day;
	if (ATCCharacter* C = Me(); C && Dressed != C && (DressWait += Dt) > .5f)
	{
		Dressed = C;
		DressWait = 0.f;
		C->ServerStyle(UTCProfile::Get()->Style);
	}
	if (Panel == ETCPanel::Briefing || (Panel == ETCPanel::Tablet && (Tab == ETCTab::People || Tab == ETCTab::Squads)))
	{
		PeopleWait -= Dt;
		if (PeopleWait <= 0.f) { PeopleWait = 1.5f; ServerWantPeople(); }
	}
	if (Panel == ETCPanel::Dialogue && (!TalkNpc.IsValid() || TalkNpc->bDead)) Close();
	if (Panel == ETCPanel::Shift && (!Me() || !Me()->Sit.b)) Close();
}

void ATCPlayerController::UpdateCameraManager(float Dt)
{
	Super::UpdateCameraManager(Dt);
	if (!PlayerCameraManager || !IsLocalController()) return;
	// another view, a teleport, a new life: tell the upscaler that this picture has nothing to do with the last one, or it blends the two
	const FVector Eye = PlayerCameraManager->GetCameraLocation();
	const FRotator Gaze = PlayerCameraManager->GetCameraRotation();
	const double Step = FVector::Dist(Eye, LastEye);
	const double Turn = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Gaze.Vector() | LastGaze.Vector(), -1.0, 1.0)));
	if ((Step > 120.0 && Step > 15000.0 * Dt) || Turn > 70.0) PlayerCameraManager->SetGameCameraCutThisFrame();
	LastEye = Eye;
	LastGaze = Gaze;
}

void ATCPlayerController::ReadInput(float Dt)
{
	const UTCSettings& S = UTCSettings::Get();
	auto Down = [&](const TCHAR* A) { const FKey K = S.Key(A); return K.IsValid() && IsInputKeyDown(K); };
	auto Hit = [&](const TCHAR* A) { const FKey K = S.Key(A); return K.IsValid() && WasInputKeyJustPressed(K); };
	auto Up = [&](const TCHAR* A) { const FKey K = S.Key(A); return K.IsValid() && WasInputKeyJustReleased(K); };
	ATCCharacter* C = Me();
	if (C) C->bUseDown = !UiOpen() && (Down(TEXT("Use")) || IsInputKeyDown(EKeys::Gamepad_FaceButton_Left));

	// ---- interface keys work everywhere except while typing
	const bool bTyping = Root.IsValid() && Root->IsTyping();
	if (WasInputKeyJustPressed(EKeys::Escape)) { if (UiOpen()) Close(); else Open(ETCPanel::Pause); return; }
	if (!bTyping)
	{
		if (Hit(TEXT("Tablet"))) { if (Panel == ETCPanel::Tablet) Close(); else Open(ETCPanel::Tablet); return; }
		if (Hit(TEXT("Map"))) { if (Panel == ETCPanel::Tablet && Tab == ETCTab::Map) Close(); else OpenTab(ETCTab::Map); return; }
		if (Hit(TEXT("Report")) && Panel != ETCPanel::Arcade) { if (Panel == ETCPanel::Report) Close(); else Open(ETCPanel::Report); return; }
		if (Hit(TEXT("Spawn"))) { if (Panel == ETCPanel::Spawn) Close(); else Open(ETCPanel::Spawn); return; }
		if (Hit(TEXT("Help"))) { if (Panel == ETCPanel::Help) Close(); else Open(ETCPanel::Help); return; }
		if (Hit(TEXT("Chat")) && !UiOpen()) { Open(ETCPanel::Chat); return; }
		if (WasInputKeyJustPressed(EKeys::F3)) bStats = !bStats;
		if (C && Hit(TEXT("View"))) C->CycleView();
	}
	if (!C) return;
	if (UiOpen())
	{
		// the world keeps turning, but the hands are busy
		C->bSprint = false;
		C->FlyLift = 0.f;
		return;
	}

	// ---- at the pool table the hands do something else
	if (IsValid(C->Pool)) { C->Pool->Input(C, this, Dt); return; }

	// ---- looking
	float MX = 0, MY = 0;
	GetInputMouseDelta(MX, MY);
	const FTCWeaponDef* W = C->Weapon();
	const float Zoom = C->bAim && W ? S.AimSensitivity * FMath::Clamp(W->ZoomFov / 75.f, .16f, 1.f) : 1.f;
	const float Sens = S.Sensitivity * 1.15f * Zoom;
	const FVector2D Stick(GetInputAnalogKeyState(EKeys::Gamepad_RightX), GetInputAnalogKeyState(EKeys::Gamepad_RightY));
	FRotator R = GetControlRotation();
	R.Yaw += MX * Sens + (FMath::Abs(Stick.X) > .15f ? Stick.X * 150.f * Dt * Zoom : 0.f);
	R.Pitch = FMath::Clamp(FRotator::NormalizeAxis(R.Pitch) + (MY * Sens + (FMath::Abs(Stick.Y) > .15f ? Stick.Y * 110.f * Dt * Zoom : 0.f)) * (S.bInvertY ? -1.f : 1.f), -88.f, 88.f);
	R.Roll = 0;
	{
		// pulling against the recoil counts as compensation, it is not taken back afterwards
		const FRotator Mv = (R - GetControlRotation()).GetNormalized();
		if (Mv.Pitch < 0) C->Climb.Y = FMath::Max(0.0, C->Climb.Y + Mv.Pitch);
		if (FMath::Abs(Mv.Yaw) > .01) C->Climb.X = 0;
	}
	if (FMath::Abs(MX) + FMath::Abs(MY) > .01f || Stick.SizeSquared() > .03) C->LookIdle = 0.f;
	SetControlRotation(R);

	const float LX = GetInputAnalogKeyState(EKeys::Gamepad_LeftX), LY = GetInputAnalogKeyState(EKeys::Gamepad_LeftY);
	const float Fw = FMath::Clamp((Down(TEXT("Forward")) ? 1.f : 0.f) - (Down(TEXT("Back")) ? 1.f : 0.f) + (FMath::Abs(LY) > .2f ? LY : 0.f), -1.f, 1.f);
	const float Rt = FMath::Clamp((Down(TEXT("Right")) ? 1.f : 0.f) - (Down(TEXT("Left")) ? 1.f : 0.f) + (FMath::Abs(LX) > .2f ? LX : 0.f), -1.f, 1.f);
	const bool bJump = Down(TEXT("Jump")) || IsInputKeyDown(EKeys::Gamepad_FaceButton_Bottom);
#if !UE_BUILD_SHIPPING
	if (!C->ForceMove.IsZero()) { C->AddMovementInput(FRotator(0, R.Yaw, 0).Vector(), C->ForceMove.X); C->AddMovementInput(FRotationMatrix(FRotator(0, R.Yaw, 0)).GetUnitAxis(EAxis::Y), C->ForceMove.Y); }
#endif

	if (Hit(TEXT("Use")) || WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Left)) C->UsePress();

	// ---- squad shortcuts
	if (Hit(TEXT("Muster"))) ServerMuster(6);
	if (FTCSquad* Sq = CurrentSquad())
	{
		const FVector P = C->GetActorLocation() - FVector(0, 0, 88);
		if (Hit(TEXT("SquadFollow"))) ServerSquad(Sq->Id, Sq->Order == ETCSquadOrder::Follow ? ETCSquadOrder::Hold : ETCSquadOrder::Follow, P, R.Yaw);
		if (Hit(TEXT("SquadGo"))) { const FVector T = C->LookPoint(60000.f); ServerSquad(Sq->Id, ETCSquadOrder::AttackMove, T, (T - P).Rotation().Yaw); if (UTCFx* Fx = UTCFx::Get(this)) Fx->Ring(T + FVector(0, 0, 15), 240.f, .6f, FLinearColor(.3f, 1.f, .4f) * 3.f); }
		if (Hit(TEXT("SquadCharge"))) { const FVector T = C->LookPoint(60000.f); ServerSquad(Sq->Id, ETCSquadOrder::Charge, T, (T - P).Rotation().Yaw); }
		if (Hit(TEXT("SquadForm"))) ServerFormation(Sq->Id, ETCFormation((int32(Sq->Formation) + 1) % int32(ETCFormation::Count)));
	}

	// ---- in a vehicle
	if (C->Vehicle)
	{
		FTCDrive& D = C->WantDrive;
		if (!C->bForceDrive)
		{
			D.Throttle = Fw;
			D.Steer = Rt;
			D.Lift = (bJump ? 1.f : 0.f) - (Down(TEXT("Crouch")) ? 1.f : 0.f);
			D.bBrake = bJump && !C->Vehicle->IsAir();
		}
		C->SetTrigger(Down(TEXT("Fire")) || Hit(TEXT("Fire")) || C->bForceFire);
		if (Hit(TEXT("Aim"))) C->SetAlt(true);
		if (Up(TEXT("Aim"))) C->SetAlt(false);
		if (Hit(TEXT("Seat"))) C->ServerSeat(-1);
		if (Hit(TEXT("Deploy"))) C->ServerDeploy(true);
		for (int32 i = 0; i < 9; ++i) { static const FKey N[] = {EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine}; if (WasInputKeyJustPressed(N[i])) C->ServerSeat(int8(i)); }
		return;
	}

	// ---- on a chair: any step gets up, everything else waits
	if (C->Sit.b)
	{
		const bool bStep = Hit(TEXT("Forward")) || Hit(TEXT("Back")) || Hit(TEXT("Left")) || Hit(TEXT("Right")) || Hit(TEXT("Jump")) || Hit(TEXT("Crouch")) || WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Bottom);
		if (bStep) C->ServerStand();
		C->SetTrigger(false);
		C->SetAlt(false);
		C->bSprint = false;
		if (Hit(TEXT("Lamp"))) { C->bLamp = !C->bLamp; C->ServerPose(false, false, C->bLamp); C->Lamp->SetVisibility(C->bLamp); }
		return;
	}

	// ---- on foot
	const FRotationMatrix M(FRotator(0, R.Yaw, 0));
	if (Fw != 0) C->AddMovementInput(M.GetUnitAxis(EAxis::X), Fw);
	if (Rt != 0) C->AddMovementInput(M.GetUnitAxis(EAxis::Y), Rt);
	if (Hit(TEXT("Jump")) || WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Bottom))
	{
		// in a sandbox world two quick taps switch flying on and off
		const double T = FPlatformTime::Seconds();
		const bool bTwice = T - JumpTap < .36;
		JumpTap = bTwice ? 0.0 : T;
		if (bTwice && C->CanFly()) C->SetFly(!C->bFly);
		else if (C->bFly) {}
		else if (C->bIsCrouched) C->UnCrouch();
		else C->Jump();
	}
	if (Up(TEXT("Jump"))) C->StopJumping();
	if (!C->bForceLift) C->FlyLift = C->bFly ? (bJump ? 1.f : 0.f) - (Down(TEXT("Crouch")) ? 1.f : 0.f) : 0.f;
	const bool bTool = W && W->Kind == ETCWeaponKind::Manipulator, bRope = W && W->Kind == ETCWeaponKind::Rope;
	if (Hit(TEXT("Crouch")) && !C->bFly) { if (C->bIsCrouched) C->UnCrouch(); else C->Crouch(); }
	const bool bWantSprint = Down(TEXT("Sprint")) && (C->bFly || (Fw > .3f && C->Stamina > 2.f && !C->bIsCrouched));
	const bool bWasAim = C->bAim, bWasSprint = C->bSprint, bWasLamp = C->bLamp;
	C->bSprint = !C->Carry && ((bWantSprint && (C->bFly || bWasSprint || C->Stamina >= 18.f)) || C->ForceMove.Z > 0);
	if (Down(TEXT("Sprint")) && Fw > .3f && C->bIsCrouched) C->UnCrouch();
	C->SetTrigger(C->bForceFire || Down(TEXT("Fire")) || Hit(TEXT("Fire")) ||        // a quick click between two frames counts
		 GetInputAnalogKeyState(EKeys::Gamepad_RightTriggerAxis) > .4f);
	const bool bAlt = C->bForceAim || Down(TEXT("Aim")) || Hit(TEXT("Aim")) || GetInputAnalogKeyState(EKeys::Gamepad_LeftTriggerAxis) > .4f;
	C->SetAlt(bAlt);
	if (Hit(TEXT("Lamp"))) { C->bLamp = !C->bLamp; C->ServerPose(C->bAim, C->bSprint, C->bLamp); C->Lamp->SetVisibility(C->bLamp); if (UTCFx* Fx = UTCFx::Get(this)) Fx->Play2D(TEXT("Tick"), .4f, .8f); if (!S.bLampFound) { UTCSettings::Get().bLampFound = true; UTCSettings::Get().Store(); } }
	if (bWasAim != C->bAim || bWasSprint != C->bSprint || bWasLamp != C->bLamp) C->ServerPose(C->bAim, C->bSprint, C->bLamp);
	if (bTool)
	{
		for (const TCHAR* A : {TEXT("Reload"), TEXT("Tilt"), TEXT("Grid"), TEXT("Physics"), TEXT("Copy"), TEXT("Delete"), TEXT("Melee")}) if (Hit(A)) C->BuildKey(A);
	}
	else if (bRope)
	{
		for (const TCHAR* A : {TEXT("Reload"), TEXT("Physics"), TEXT("Melee")}) if (Hit(A)) C->RopeKey(A);
	}
	else
	{
		if (Hit(TEXT("Reload")) || WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Right)) C->Reload();
		if (Hit(TEXT("Melee"))) C->Melee();
	}
	// ---- picking weapons
	const float Wh = (WasInputKeyJustPressed(EKeys::MouseScrollUp) ? 1.f : 0.f) - (WasInputKeyJustPressed(EKeys::MouseScrollDown) ? 1.f : 0.f);
	if (Wh != 0)
	{
		if (bTool && (!C->Build.Id.IsNone() || C->Build.Held.IsValid())) C->BuildWheel(Wh, Down(TEXT("Sprint")));
		else if (bRope && C->RopeWheel(Wh)) {}
		else if (W && W->Kind == ETCWeaponKind::Designator && C->bAim) C->Designate = (C->Designate - int32(Wh) + 10) % 10;
		else C->Cycle(Wh > 0 ? -1 : 1);
	}
	static const FKey N[] = {EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine};
	for (int32 i = 0; i < 9; ++i) if (WasInputKeyJustPressed(N[i])) C->Select(i);
	if (WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Top)) C->Cycle(1);
	if (W && W->Kind == ETCWeaponKind::Designator && Hit(TEXT("Grid"))) C->Designate = (C->Designate + 1) % 10;
}

// ------------------------------------------------------------------ report, achievements, games
void ATCPlayerController::ServerTip_Implementation(uint8 Index)
{
	const FString S = TCReport::Do(Me(), Index);
	if (!S.IsEmpty()) ClientReply(S, 0);
}

void ATCPlayerController::ClientAward_Implementation(FName Id, int32 N, bool bMax)
{
	const FTCAward* A = UTCProfile::Get()->Add(Id, N, bMax);
	if (!A) return;
	static const TCHAR* const Gift[] = {TEXT(""), TEXT("coat"), TEXT("name plate"), TEXT("weapon finish")};
	const FString What = A->Gift == 1 ? TCStyles::Coats()[A->Index].Name : A->Gift == 2 ? TCStyles::Plates()[A->Index].Name : A->Gift == 3 ? TCStyles::Finishes()[A->Index].Name : TEXT("");
	Toasts.Add({A->Name, A->Gift ? FString::Printf(TEXT("New %s: %s. Change clothes in the pause menu."), Gift[A->Gift], *What) : FString(A->Text), GetWorld()->GetTimeSeconds()});
	if (UTCFx* Fx = UTCFx::Get(this)) Fx->Play2D(TEXT("Research"), .6f, 1.15f);
	UE_LOG(LogTC, Display, TEXT("Achievement: %s"), A->Name);
}

void ATCPlayerController::ClientFell_Implementation(const FTCLost& L) { UTCProfile::Get()->Fell(L); }

void ATCPlayerController::ServerArcade_Implementation(int32 Points)
{
	ATCCharacter* C = Me();
	ATCGameState* GS = ATCGameState::Get(this);
	if (!C || !GS || !PlayerState || Points <= 0 || Points > 400000) return;
	ClientScore(ETCGame::Arcade, Points, uint8(TCScores::Enter(GS, ETCGame::Arcade, PlayerState->GetPlayerName(), Points)));
	TCAwards::Give(C, TEXT("Arcade"), Points, true);
	TCAwards::Champion(C);
}

void ATCPlayerController::ServerPool_Implementation(uint8 What, float Yaw, float Power, FVector2f Spin)
{
	ATCCharacter* C = Me();
	if (!C || !IsValid(C->Pool)) return;
	if (What == 1) C->Pool->Leave(C);
	else if (What == 2) C->Pool->Shoot(C, Yaw, Power, Spin);
}

void ATCPlayerController::ServerPoolAim_Implementation(float Yaw, uint8 Pull)
{
	const ATCCharacter* C = Me();
	if (!C || !IsValid(C->Pool) || !C->Pool->MyTurn(C)) return;
	C->Pool->AimYaw = Yaw;
	C->Pool->AimPull = Pull;
}

void ATCPlayerController::ClientScore_Implementation(ETCGame, int32, uint8 Place) { LastPlace = Place; }

// ------------------------------------------------------------------ requests
void ATCPlayerController::ServerTalk_Implementation(ATCNpc* N, const FString& Text)
{
	ATCCharacter* C = Me();
	if (!N || !C || N->bDead || !C->Reach(N->GetActorLocation(), 900.f)) { ClientTalk(TEXT("..."), {}); return; }
	N->BeginTalk(C);
	TArray<FString> Opt;
	const FString R = TCDialogue::Reply(N, C, Text.Left(300), Opt);
	ClientTalk(R, Opt);
}

void ATCPlayerController::ServerEndTalk_Implementation(ATCNpc* N) { if (N) N->EndTalk(); }

void ATCPlayerController::ClientTalk_Implementation(const FString& Reply, const TArray<FString>& Options)
{
	if (Panel != ETCPanel::Dialogue) return;
	Talk.Add({TalkNpc.IsValid() ? TalkNpc->PersonName : FString(TEXT("?")), Reply});
	TalkOptions = Options;
	++UiSerial;
	if (Root.IsValid()) Root->Refresh();
}

void ATCPlayerController::ServerResearch_Implementation(FName Id, uint8 Mode)
{
	ATCGameState* GS = ATCGameState::Get(this);
	if (Mode == 0) GS->QueueTech(Id, false);
	else if (Mode == 1) GS->QueueTech(Id, true);
	else GS->UnqueueTech(Id);
}
void ATCPlayerController::ServerAutoResearch_Implementation(bool b) { ATCGameState::Get(this)->bAutoResearch = b; }

void ATCPlayerController::ServerRoom_Implementation(FTCRoom R)
{
	FString Why;
	if (Home()->AddRoom(R, false, Why)) ClientReply(FString::Printf(TEXT("Construction of the %s has started. Engineers will finish it."), TC::RoomName(R.Type)), 0);
	else ClientReply(Why, 1);
}
void ATCPlayerController::ServerDig_Implementation()
{
	FString Why;
	if (Home()->DigFloor(false, Why)) ClientReply(TEXT("A new basement level has been opened."), 0);
	else ClientReply(Why, 1);
}
void ATCPlayerController::ServerDemolish_Implementation(int32 Id)
{
	FString Why;
	if (Home()->RemoveRoom(Id, Why)) ClientReply(TEXT("Room cleared."), 0);
	else ClientReply(Why, 1);
}
void ATCPlayerController::ServerAssign_Implementation(int32 P, ETCRole NewRole)
{
	if (NewRole >= ETCRole::Count || NewRole == ETCRole::Supersoldier) return;
	const FTCPerson* Q = Home()->Person(P);
	if (Q && Q->Mods) { ClientReply(TEXT("Whoever comes out of the Soldier Lab stays a soldier."), 1); return; }
	if (Q && Q->bTroll) { ClientReply(TEXT("Troy looks at the new contract. Then at you. The old one is back in the drawer."), 1); return; }
	Home()->Assign(P, NewRole);
	ServerWantPeople_Implementation();
}
void ATCPlayerController::ServerAutopilot_Implementation(FTCAutopilot A) { A.Savings = FMath::Clamp(A.Savings, 0, 1000000); Home()->Auto = A; }
void ATCPlayerController::ServerAlarm_Implementation(bool b) { Home()->SetAlarm(b); }

void ATCPlayerController::ServerMuster_Implementation(int32 Count)
{
	const int32 Id = UTCCommand::Get(this)->Muster(GetPawn(), FMath::Clamp(Count, 1, 40));
	if (const FTCSquad* S = ATCGameState::Get(this)->Squad(Id)) ClientReply(FString::Printf(TEXT("%s squad reports to you: %d soldiers."), *S->Name, S->Count ? S->Count : Count), 0);
	else ClientReply(TEXT("No free soldiers. Turn civilians into soldiers on the People page."), 1);
}
void ATCPlayerController::ServerSquad_Implementation(int32 Sq, ETCSquadOrder O, FVector_NetQuantize At, float Yaw) { UTCCommand::Get(this)->Order(Sq, O, At, Yaw, GetPawn()); }
void ATCPlayerController::ServerFormation_Implementation(int32 Sq, ETCFormation F) { UTCCommand::Get(this)->SetFormation(Sq, F); }
void ATCPlayerController::ServerDisband_Implementation(int32 Sq) { UTCCommand::Get(this)->Disband(Sq); }
void ATCPlayerController::ServerSquadAdd_Implementation(int32 Sq, int32 P)
{
	UTCCommand* C = UTCCommand::Get(this);
	if (Sq < 0) C->Quit(P);
	else if (Sq == 0) C->CreateSquad({P}, GetPawn());
	else C->Join(Sq, P);
	ServerWantPeople_Implementation();
}
void ATCPlayerController::ServerMission_Implementation(int32 Id, int32 Sq, bool bLead)
{
	const FString R = UTCCommand::Get(this)->StartMission(Id, Sq, bLead);
	if (!R.IsEmpty()) ClientReply(R, 1);
}
void ATCPlayerController::ServerCancelMission_Implementation(int32 Id) { UTCCommand::Get(this)->CancelMission(Id); }
void ATCPlayerController::ServerRadio_Implementation(int32 Office, ETCRadio What, ETCRes Res, float Amount) { ClientReply(UTCCommand::Get(this)->Radio(Office, What, Res, Amount, Me()), 2); }

void ATCPlayerController::ServerVehicle_Implementation(FName Id)
{
	const FTCVehicleDef* D = TCCat::Vehicle(Id);
	ATCGameState* GS = ATCGameState::Get(this);
	ATCOffice* O = GS->HQ();
	if (!D || !O) return;
	if (!GS->HasTech(D->Tech)) { const FTCTechDef* T = TCCat::Tech(D->Tech); ClientReply(FString::Printf(TEXT("Research %s first."), T ? T->Name : TEXT("it")), 1); return; }
	const bool bAir = D->Kind == ETCVehicleKind::Heli || D->Kind == ETCVehicleKind::Hover || D->Kind == ETCVehicleKind::Drone;
	const float K = O->HasRoom(ETCRoom::Garage) ? .8f : 1.f;
	// pads first, otherwise the yard in front of the entrance
	FVector At = O->ToWorld(FVector(TC::Rnd(-1800, 1800), 4400, 0));
	float Yaw = 90.f;
	bool bPad = false;
	const float Clear = D->Box.X * 60.f + 200.f;
	auto Blocked = [&](const FVector& P) { for (const TWeakObjectPtr<AActor>& W : GS->TargetActors) { const ATCVehicle* V = Cast<ATCVehicle>(W.Get()); if (V && FVector::DistSquared2D(V->GetActorLocation(), P) < FMath::Square(Clear)) return true; } return false; };
	for (const TWeakObjectPtr<ATCBuildable>& B : O->Objects)
	{
		if (B.IsValid() && B->Def && B->Def->Func == (bAir ? ETCFunc::Helipad : ETCFunc::VehiclePad) && !Blocked(B->GetActorLocation())) { At = B->GetActorLocation() + FVector(0, 0, 40); Yaw = B->GetActorRotation().Yaw; bPad = true; break; }
	}
	if (!bPad)
	{
		for (int32 i = 0; i < 14; ++i)
		{
			const FVector P = O->ToWorld(FVector((i % 7 - 3) * 1300.0, 4600 + (i / 7) * 1500.0, 0));
			if (!Blocked(P)) { At = P; break; }
		}
		if (const UTCTerrain* T = UTCTerrain::Get(this)) At = T->Ground(At.X, At.Y, 5);
	}
	if (!GS->Rules.bCreative && !O->Spend(FTCStock::Make(D->Money * K, 0, 0, 0, D->Materials * K), ETCMoney::Vehicles)) { ClientReply(TEXT("Not enough money or materials."), 1); return; }
	if (ATCVehicle::Spawn(GetWorld(), Id, At, Yaw)) ClientReply(FString::Printf(TEXT("%s is ready %s."), D->Name, bPad ? TEXT("on its pad") : TEXT("in the yard south of the entrance")), 0);
}

void ATCPlayerController::ServerHaul_Implementation(int32 Id, uint8 What)
{
	UTCConvoys* C = UTCConvoys::Get(this);
	const FTCHaul* H = ATCGameState::Get(this)->Haul(Id);
	if (!C || !H || !H->bOurs) return;
	if (What == 1) { C->GoNow(Id); ClientReply(TEXT("They leave as soon as everybody is on board. May the road be kind to them."), 0); }
	else { const bool bOut = H->Step == ETCHaulStep::Out; C->Cancel(Id); ClientReply(bOut ? TEXT("The transport turns around.") : TEXT("The transport is called off."), 0); }
}
void ATCPlayerController::ServerForWork_Implementation(ATCVehicle* V, bool b) { if (V && V->Base == 0) V->bForWork = b; }

void ATCPlayerController::ServerSuper_Implementation(int32 Kind, FVector_NetQuantize At, float Yaw)
{
	const FString R = UTCCommand::Get(this)->FireSuper(Kind, At, Yaw, GetPawn());
	if (!R.IsEmpty()) ClientReply(R, 1);
}

void ATCPlayerController::ServerToLab_Implementation(int32 Id)
{
	const ATCGameState* GS = ATCGameState::Get(this);
	ATCOffice* O = GS->HQ();
	ATCSoldierLab* L = O ? O->LabActor.Get() : nullptr;
	if (!L) { ClientReply(GS->HasTech(TEXT("sup_soldier")) ? TEXT("Build a Soldier Lab in the basement first.") : TEXT("Research Soldier Labs first."), 1); return; }
	ATCNpc* N = O->Actor(Id);
	if (const FTCPerson* Q = O->Person(Id); Q && Q->bTroll) { ClientReply(TEXT("The doctors looked at his file, then at each other, and said no."), 1); return; }
	FString Why = TEXT("Not in the office right now.");
	if (N && L->Invite(N, Why)) ClientReply(FString::Printf(TEXT("%s is on the way to the Soldier Lab."), *N->PersonName), 0);
	else ClientReply(Why, 1);
	ServerWantPeople_Implementation();
}

void ATCPlayerController::ServerCheat_Implementation(const FString& Cmd)
{
	if (ATCGameState::Get(this)->Rules.bCreative) ConsoleCommand(Cmd, true);
}

void ATCPlayerController::ClientReply_Implementation(const FString& Text, uint8 Tone)
{
	LastReply = Text;
	LastReplyTime = GetWorld()->GetTimeSeconds();
	if (ATCCharacter* C = Me()) C->ClientNote_Implementation(Text, Tone);
	if (UTCFx* Fx = UTCFx::Get(this)) Fx->Play2D(Tone == 1 ? TEXT("Deny") : Tone == 2 ? TEXT("RadioBlip") : TEXT("Beep"), .4f);
}

void ATCPlayerController::ServerWantPeople_Implementation()
{
	// one message holds 64 KB at most: a big office comes in several
	const ATCOffice* O = Home();
	if (O) for (int32 i = 0; i == 0 || i < O->People.Num(); i += 60) ClientPeople(TArray<FTCPerson>(O->People.GetData() + i, FMath::Min(60, O->People.Num() - i)), i == 0, i + 60 >= O->People.Num());
}
void ATCPlayerController::ClientPeople_Implementation(const TArray<FTCPerson>& P, bool bFirst, bool bLast)
{
	if (bFirst) PeopleNext.Reset();
	PeopleNext.Append(P);
	if (!bLast) return;
	PeopleView = MoveTemp(PeopleNext);
	PeopleTime = GetWorld()->GetTimeSeconds();
	++UiSerial;
	if (Root.IsValid()) Root->Refresh();
}

void ATCPlayerController::ServerChat_Implementation(const FString& Text)
{
	const FString N = PlayerState ? PlayerState->GetPlayerName() : TEXT("Director");
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It) if (ATCPlayerController* P = Cast<ATCPlayerController>(It->Get())) P->ClientChat(N, Text.Left(200));
	// people listen: whoever is called by name, or the one behind the wheel
	ATCCharacter* C = Me();
	const ATCGameState* GS = ATCGameState::Get(this);
	if (!C || !GS) return;
	ATCNpc* To = nullptr;
	double Best = FMath::Square(1600.0);
	for (const TWeakObjectPtr<ATCNpc>& Q : GS->Npcs)
	{
		if (!Q.IsValid() || Q->bDead) continue;
		FString First, Rest;
		if (!Q->PersonName.Split(TEXT(" "), &First, &Rest)) First = Q->PersonName;
		const double D = FVector::DistSquared(Q->GetActorLocation(), C->GetActorLocation());
		if (D < Best && First.Len() > 2 && Text.Contains(First)) { Best = D; To = Q.Get(); }
	}
	if (!To && C->Vehicle && C->Seat != 0 && C->Vehicle->Seats.Num()) To = Cast<ATCNpc>(C->Vehicle->Seats[0]);
	if (To)
	{
		TArray<FString> O;
		const FString R = TCDialogue::Reply(To, C, Text.Left(200), O);
		To->Say(R, 6.f);
		if (To->Vehicle) ClientChat(To->PersonName, R);
	}
}

void ATCPlayerController::ServerAutoDrive_Implementation(int32 Office)
{
	ATCCharacter* C = Me();
	const ATCGameState* GS = ATCGameState::Get(this);
	if (!C || !GS || !GS->Offices.IsValidIndex(Office) || !GS->Offices[Office]) return;
	if (!C->Vehicle) { ClientReply(TEXT("Get into a vehicle first."), 1); return; }
	const FVector To = GS->Offices[Office]->ToWorld(FVector(0, C->Vehicle->IsAir() ? 6200 : 5200, 0));
	if (C->Vehicle->SendDriver(To)) ClientReply(FString::Printf(TEXT("Your driver heads for %s."), GS->Offices[Office]->bKnown || GS->Offices[Office]->IsHQ() ? *GS->Offices[Office]->OfficeName : TEXT("the unknown building")), 0);
	else ClientReply(TEXT("Nobody nearby can drive. Bring someone along."), 1);
}
void ATCPlayerController::MulticastChat_Implementation(const FString& From, const FString& Text) {}
void ATCPlayerController::ClientChat_Implementation(const FString& From, const FString& Text)
{
	ChatLog.Add({FString::Printf(TEXT("%s: %s"), *From, *Text), GetWorld()->GetTimeSeconds()});
	if (ChatLog.Num() > 8) ChatLog.RemoveAt(0);
}
