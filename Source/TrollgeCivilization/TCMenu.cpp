#include "TCMenu.h"
#include "TCCatalog.h"
#include "TCGameInstance.h"
#include "TCNvidia.h"
#include "TCProfile.h"
#include "TCSave.h"
#include "TCSettings.h"
#include "TCStyle.h"
#include "TCUI.h"
#include "TCUpdate.h"
#include "Camera/CameraComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SSpacer.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

using namespace TCS;

// ================================================================== the stage
ATCMenuStage::ATCMenuStage()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(RootComponent);
	Camera->SetRelativeLocationAndRotation(FVector(-620, 60, 128), FRotator(1.5f, 0, 0));
	Camera->SetFieldOfView(62.f);
	Camera->bConstrainAspectRatio = false;
	auto* Moon = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Moon"));
	Moon->SetupAttachment(RootComponent);
	Moon->SetRelativeRotation(FRotator(-24, -148, 0));
	Moon->SetIntensity(.85f);
	Moon->SetLightColor(FLinearColor(.50f, .66f, 1.f));
	Moon->bAtmosphereSunLight = true;
	Moon->VolumetricScatteringIntensity = 1.5f;
	CreateDefaultSubobject<USkyAtmosphereComponent>(TEXT("Air"))->SetupAttachment(RootComponent);
	auto* Sky = CreateDefaultSubobject<USkyLightComponent>(TEXT("Sky"));
	Sky->SetupAttachment(RootComponent);
	Sky->bRealTimeCapture = true;
	Sky->SetIntensity(2.6f);
	auto* Fog = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("Fog"));
	Fog->SetupAttachment(RootComponent);
	Fog->SetFogDensity(.055f);
	Fog->SetFogHeightFalloff(.09f);
	Fog->SetVolumetricFog(true);
	Fog->SetVolumetricFogExtinctionScale(1.7f);
	Fog->SetVolumetricFogScatteringDistribution(.55f);
	auto* Post = CreateDefaultSubobject<UPostProcessComponent>(TEXT("Post"));
	Post->SetupAttachment(RootComponent);
	Post->bUnbound = true;
	FPostProcessSettings& S = Post->Settings;
	S.bOverride_AutoExposureMinBrightness = S.bOverride_AutoExposureMaxBrightness = S.bOverride_AutoExposureBias = true;
	S.AutoExposureMinBrightness = -2.2f;
	S.AutoExposureMaxBrightness = -.6f;
	S.AutoExposureBias = .1f;
	S.bOverride_VignetteIntensity = S.bOverride_FilmGrainIntensity = S.bOverride_BloomIntensity = true;
	S.VignetteIntensity = .75f;
	S.FilmGrainIntensity = .16f;
	S.BloomIntensity = .9f;
	Red = CreateDefaultSubobject<UPointLightComponent>(TEXT("Red"));
	Red->SetupAttachment(RootComponent);
	Red->SetRelativeLocation(FVector(260, 420, 230));
	Red->SetIntensityUnits(ELightUnits::Lumens);
	Red->SetIntensity(6500.f);
	Red->SetLightColor(FLinearColor(1.f, .10f, .05f));
	Red->SetAttenuationRadius(1500.f);
	Red->SetVolumetricScatteringIntensity(3.f);
	auto* Key = CreateDefaultSubobject<USpotLightComponent>(TEXT("Key"));
	Key->SetupAttachment(RootComponent);
	Key->SetRelativeLocationAndRotation(FVector(-560, 20, 330), FRotator(-14.5f, 24.5f, 0));
	Key->SetIntensityUnits(ELightUnits::Lumens);
	Key->SetIntensity(330.f);
	Key->SetInnerConeAngle(4.f);
	Key->SetLightColor(FLinearColor(.72f, .86f, 1.f));
	Key->SetOuterConeAngle(13.f);
	Key->SetAttenuationRadius(1800.f);
}

void ATCMenuStage::BeginPlay()
{
	Super::BeginPlay();
	auto Mesh = [&](const TCHAR* M, const FVector& P, float Yaw, float Sc = 1.f) -> UStaticMeshComponent*
	{
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
		C->SetStaticMesh(TCCat::Mesh(M));
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetupAttachment(RootComponent);
		C->RegisterComponent();
		C->SetRelativeTransform(FTransform(FRotator(0, Yaw, 0), P, FVector(Sc)));
		return C;
	};
	UStaticMeshComponent* G = Mesh(TEXT("Nature/SM_Rock_A"), FVector::ZeroVector, 0);
	G->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Meshes/Basic/SM_Plane.SM_Plane")));
	G->SetRelativeScale3D(FVector(400));
	if (UMaterialInterface* M = TCCat::Material(TEXT("MI_Soil"))) G->SetMaterial(0, M);
	// meadow
	FRandomStream R(77);
	const TCHAR* Gr[] = {TEXT("Nature/SM_Grass_A"), TEXT("Nature/SM_Grass_B"), TEXT("Nature/SM_Grass_C"), TEXT("Nature/SM_GrassDry_A")};
	for (int32 k = 0; k < 4; ++k)
	{
		UInstancedStaticMeshComponent* C = NewObject<UInstancedStaticMeshComponent>(this);
		C->SetStaticMesh(TCCat::Mesh(Gr[k]));
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCastShadow(k == 0);
		C->SetupAttachment(RootComponent);
		TArray<FTransform> X;
		for (int32 i = 0; i < 5200; ++i)
		{
			const float D = FMath::Pow(R.FRand(), .62f) * 4200.f, A = R.FRandRange(-.72f, .72f);
			X.Add(FTransform(FRotator(0, R.FRandRange(0, 360), 0), FVector(-620 + FMath::Cos(A) * D, 60 + FMath::Sin(A) * D, 0), FVector(R.FRandRange(.8f, 1.5f))));
		}
		C->AddInstances(X, false);
		C->RegisterComponent();
	}
	const TCHAR* Tr[] = {TEXT("Nature/SM_Pine_A"), TEXT("Nature/SM_Pine_B"), TEXT("Nature/SM_PineDead_A"), TEXT("Nature/SM_OakDead_A")};
	for (int32 i = 0; i < 46; ++i)
	{
		const float A = R.FRandRange(-.8f, .8f), D = R.FRandRange(1500, 5200);
		if (FMath::Abs(A) < .10f && D < 3500) continue;
		Mesh(Tr[R.RandRange(0, 3)], FVector(-620 + FMath::Cos(A) * D, 60 + FMath::Sin(A) * D, -5), R.FRandRange(0, 360), R.FRandRange(.8f, 1.3f));
	}
	auto Troll = [&](int32 P, const FVector& At, float Yaw) { UStaticMeshComponent* C = Mesh(*FString::Printf(TEXT("Trollge/SM_Trollge_P%d"), P), At, Yaw); Trolls.Add(C); Base.Add(At); };
	Troll(2, FVector(-30, 260, 0), 196);
	Troll(1, FVector(640, -260, 0), 172);
	Troll(1, FVector(900, 560, 0), 204);
	Troll(3, FVector(1150, 60, 0), 180);
	Troll(4, FVector(2100, 900, 0), 205);
	Troll(1, FVector(1500, -760, 0), 160);
	Troll(2, FVector(1900, -160, 0), 178);
}

void ATCMenuStage::Tick(float Dt)
{
	Super::Tick(Dt);
	T += Dt;
	Camera->SetRelativeLocation(FVector(-620 + 26 * FMath::Sin(T * .11f), 60 + 40 * FMath::Sin(T * .083f), 128 + 7 * FMath::Sin(T * .17f)));
	Camera->SetRelativeRotation(FRotator(1.5f + .5f * FMath::Sin(T * .13f), 1.4f * FMath::Sin(T * .09f), .4f * FMath::Sin(T * .07f)));
	Red->SetIntensity(6500.f * (.75f + .5f * FMath::PerlinNoise1D(T * 1.4f)));
	for (int32 i = 0; i < Trolls.Num(); ++i)
	{
		// they do not walk. they are simply closer every time you look
		const float K = i == 0 ? 0.f : FMath::Fmod(T * (3.f + i), 420.f);
		Trolls[i]->SetRelativeLocation(Base[i] + FVector(-K, 0, 1.5f * FMath::Sin(T * .8f + i)));
	}
}

// ================================================================== controller
void ATCMenuController::BeginPlay()
{
	Super::BeginPlay();
	UTCSettings::Get().Apply(GetWorld());
	Stage = GetWorld()->SpawnActor<ATCMenuStage>();
	SetViewTarget(Stage);
	SAssignNew(Menu, STCMenu, GetWorld());
	if (UGameViewportClient* V = GetWorld()->GetGameViewport()) V->AddViewportWidgetContent(Menu.ToSharedRef(), 5);
	bShowMouseCursor = true;
	FInputModeUIOnly M;
	SetInputMode(M);
}

void ATCMenuController::PlayerTick(float Dt)
{
	Super::PlayerTick(Dt);
	UTCSettings::Get().Watch();
	TCNv::Tick(true);
}

void ATCMenuController::OpenPage(int32 Page) { if (Menu.IsValid()) Menu->Show(Page); }

void ATCMenuController::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Menu.IsValid()) if (UGameViewportClient* V = GetWorld()->GetGameViewport()) V->RemoveViewportWidgetContent(Menu.ToSharedRef());
	Menu.Reset();
	Super::EndPlay(Reason);
}

// ================================================================== menu
#define VBOX SNew(SVerticalBox)
#define HBOX SNew(SHorizontalBox)
#define VAUTO + SVerticalBox::Slot().AutoHeight()
#define VFILL + SVerticalBox::Slot().FillHeight(1.f)
#define HAUTO + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
#define HFILL + SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)

void STCMenu::Construct(const FArguments& A, UWorld* W)
{
	World = W;
	UTCGameInstance* GI = UTCGameInstance::Get(W);
	ChildSlot
	[
		SNew(SOverlay)
		+ SOverlay::Slot()[SAssignNew(Holder, SBox)]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0, 0, 0, 46)
		[
			LiveColor([GI] { return GI ? (!GI->Status.IsEmpty() ? GI->Status : GI->Message) : FString(); }, [GI] { return GI && !GI->Status.IsEmpty() ? Accent : Warn; }, 15, true)
		]
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(0, 24, 34, 0)
		[
			Live([] { return UTCSettings::Get().bShowFps ? TCFpsLine() : FString(); }, 13, Accent, true)
		]
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(0, 0, 40, 40)[FTCUpdate::Card()]
	];
	FTCUpdate::Get().Look();
	Show(0);
}

void STCMenu::Show(int32 P)
{
	TSharedRef<SWidget> W = SNullWidget::NullWidget;
	switch (P)
	{
	case 1: W = Worlds(); break;
	case 2: W = NewWorld(); break;
	case 3: W = Join(); break;
	case 4: W = SNew(SBox).HAlign(HAlign_Center).VAlign(VAlign_Center)[TCSettingsPage([this] { Show(0); }, World.Get())]; break;
	case 5: W = Credits(); break;
	case 6: W = SNew(SBox).HAlign(HAlign_Center).VAlign(VAlign_Center)[TCAwards::Page([this] { Show(0); }, World.Get())]; break;
	default: W = Home(); break;
	}
	Holder->SetContent(W);
}

TSharedRef<SWidget> STCMenu::Home()
{
	UTCSettings* S = &UTCSettings::Get();
	auto Big = [](const FString& T, TFunction<void()> F, const FButtonStyle* St = nullptr) { return SNew(SBox).HeightOverride(46)[Btn(T, F, St ? St : &Button(), 16)]; };
	UWorld* W = World.Get();
	return SNew(SBox).HAlign(HAlign_Left).VAlign(VAlign_Center).Padding(FMargin(110, 0, 0, 0))
	[
		SNew(SBox).WidthOverride(400)
		[
			VBOX
			VAUTO[SNew(STextBlock).Text(FText::FromString(TEXT("TROLLGE"))).Font(Font(58, true)).ColorAndOpacity(FLinearColor::White).ShadowOffset(FVector2D(2, 3)).ShadowColorAndOpacity(FLinearColor(0, 0, 0, .8f))]
			VAUTO.Padding(4, -12, 0, 34)[SNew(STextBlock).Text(FText::FromString(TEXT("CIVILIZATION"))).Font([] { FSlateFontInfo F = Font(25, false); F.LetterSpacing = 420; return F; }()).ColorAndOpacity(Accent)]
			VAUTO.Padding(0, 0, 0, 9)[Big(TEXT("Play"), [this] { bHost = false; Show(1); }, &Primary())]
			VAUTO.Padding(0, 0, 0, 9)[Big(TEXT("Host a LAN game"), [this] { bHost = true; Show(1); })]
			VAUTO.Padding(0, 0, 0, 9)[Big(TEXT("Join a game"), [this] { Show(3); if (UTCGameInstance* GI = UTCGameInstance::Get(World.Get())) GI->FindGames(); })]
			VAUTO.Padding(0, 0, 0, 9)[Big(TEXT("Settings"), [this] { Show(4); })]
			VAUTO.Padding(0, 0, 0, 9)[Big(TEXT("Achievements and clothes"), [this] { Show(6); })]
			VAUTO.Padding(0, 0, 0, 9)[Big(TEXT("Credits"), [this] { Show(5); })]
			VAUTO.Padding(0, 0, 0, 26)[Big(TEXT("Quit"), [W] { UKismetSystemLibrary::QuitGame(W, W->GetFirstPlayerController(), EQuitPreference::Quit, false); })]
			VAUTO.Padding(2, 0, 0, 5)[Text(TEXT("Your name"), 11, Dim, true)]
			VAUTO[SNew(SEditableTextBox).Style(&Edit()).Text(FText::FromString(S->PlayerName)).OnTextChanged_Lambda([S](const FText& T) { S->PlayerName = T.ToString().Left(24); }).OnTextCommitted_Lambda([S](const FText&, ETextCommit::Type) { S->Store(); })]
		]
	];
}

TSharedRef<SWidget> STCMenu::Worlds()
{
	UTCSaveIndex* I = UTCSaveIndex::Get();
	I->Saves.Sort([](const FTCSaveInfo& A, const FTCSaveInfo& B) { return A.When > B.When; });
	TSharedRef<SVerticalBox> L = VBOX;
	static const TCHAR* Df[] = {TEXT("Calm"), TEXT("Normal"), TEXT("Hard"), TEXT("Nightmare")};
	for (const FTCSaveInfo& Q : I->Saves)
	{
		const FTCSaveInfo S = Q;
		L->AddSlot().AutoHeight().Padding(0, 0, 0, 9)
		[Framed(HBOX
			HFILL[VBOX VAUTO[Text(S.Name, 17, White, true)] VAUTO.Padding(0, 3, 0, 0)[Text(FString::Printf(TEXT("Day %d   %d people   %d Trollge   %s%s"), S.Day, S.Population, S.Trollge, Df[FMath::Min<int32>(S.Difficulty, 3)], S.bCreative ? TEXT(", sandbox") : TEXT("")), 12, Dim)] VAUTO[Text(S.When.ToString(TEXT("%d.%m.%Y  %H:%M")), 11, Dim)]]
			HAUTO.Padding(0, 0, 8, 0)[Btn(TEXT("Delete"), [this, S] { UTCSaveIndex* X = UTCSaveIndex::Get(); X->Saves.RemoveAll([&](const FTCSaveInfo& Y) { return Y.Slot == S.Slot; }); X->Store(); UGameplayStatics::DeleteGameInSlot(S.Slot, 0); Show(1); }, &Ghost(), 12)]
			HAUTO[Btn(bHost ? TEXT("Host") : TEXT("Continue"), [this, S] { if (UTCGameInstance* GI = UTCGameInstance::Get(World.Get())) { GI->LoadSlot = S.Slot; GI->SaveSlot = S.Slot; GI->WorldName = S.Name; GI->StartWorld(bHost); } }, &Primary(), 14)], Card, 14)];
	}
	if (I->Saves.Num() == 0) L->AddSlot().AutoHeight().Padding(0, 10)[Text(TEXT("No worlds yet. Start the first one."), 14, Dim)];
	return SNew(SBox).HAlign(HAlign_Center).VAlign(VAlign_Center)[SNew(SBox).WidthOverride(820).HeightOverride(720)[SNew(SBorder).BorderImage(Box(Panel, 12.f, Line, 1.5f)).Padding(26)[VBOX
		VAUTO.Padding(0, 0, 0, 18)[HBOX HFILL[Text(bHost ? TEXT("Host a LAN game") : TEXT("Your worlds"), 24, White, true)] HAUTO.Padding(0, 0, 8, 0)[Btn(TEXT("New world"), [this] { Show(2); }, &Primary(), 14)] HAUTO[Btn(TEXT("Back"), [this] { Show(0); }, nullptr, 14)]]
		VFILL[SNew(SScrollBox) + SScrollBox::Slot()[L]]]]];
}

TSharedRef<SWidget> STCMenu::NewWorld()
{
	UTCGameInstance* GI = UTCGameInstance::Get(World.Get());
	GI->NextRules = FTCRules();
	FTCRules* R = &GI->NextRules;
	auto Row = [](const FString& N, const FString& Sub, TSharedRef<SWidget> X) -> TSharedRef<SWidget> { return HBOX HAUTO[SNew(SBox).WidthOverride(270)[VBOX VAUTO[Text(N, 14)] VAUTO[Text(Sub, 10, Dim, false, true)]]] HFILL.Padding(16, 0, 0, 0)[X]; };
	auto Sld = [](TFunction<float()> G, TFunction<void(float)> S, float A, float B, TFunction<FString()> F) -> TSharedRef<SWidget> { return HBOX HFILL[SNew(SSlider).Style(&Slider()).IsFocusable(false).MinValue(A).MaxValue(B).Value_Lambda([G] { return G(); }).OnValueChanged_Lambda([S](float X) { S(X); })] HAUTO.Padding(14, 0, 0, 0)[SNew(SBox).WidthOverride(92)[Live([F] { return F(); }, 13, White, true)]]; };
	TSharedRef<SVerticalBox> V = VBOX;
	auto Add = [&](TSharedRef<SWidget> X) { V->AddSlot().AutoHeight().Padding(0, 0, 0, 17)[X]; };
	Add(Row(TEXT("Name"), TEXT("How this world is called in your list"), SNew(SEditableTextBox).Style(&Edit()).Text(FText::FromString(WorldName)).OnTextChanged_Lambda([this](const FText& T) { WorldName = T.ToString().Left(40); })));
	{
		TSharedRef<SHorizontalBox> Q = HBOX;
		static const TCHAR* N[] = {TEXT("Calm"), TEXT("Normal"), TEXT("Hard"), TEXT("Nightmare")};
		for (int32 i = 0; i < 4; ++i) Q->AddSlot().FillWidth(1.f).Padding(i ? 6 : 0, 0, 0, 0)[SNew(SButton).ButtonStyle(&Button()).HAlign(HAlign_Center).IsFocusable(false).OnClicked_Lambda([R, i] { Sound(); R->SetDifficulty(uint8(i)); return FReply::Handled(); })[LiveColor([i] { return FString(N[i]); }, [R, i] { return R->Difficulty == i ? Accent : White; }, 13, true)]];
		Add(Row(TEXT("Difficulty"), TEXT("Health, damage and growth of the Trollge, and how often they raid"), Q));
	}
	Add(Row(TEXT("Trollge at the start"), TEXT("They multiply from here"), Sld([R] { return float(R->StartTrolls); }, [R](float X) { R->StartTrolls = FMath::RoundToInt32(X); }, 4, 400, [R] { return FString::FromInt(R->StartTrolls); })));
	Add(Row(TEXT("How fast they multiply"), TEXT("1 = from dozens to thousands within a few weeks"), Sld([R] { return R->Growth; }, [R](float X) { R->Growth = FMath::RoundToFloat(X * 10) / 10; }, 0, 4, [R] { return FString::Printf(TEXT("x %.1f"), R->Growth); })));
	Add(Row(TEXT("Highest Trollge population"), TEXT("Lower it on slow computers"), Sld([R] { return float(R->TrollCap); }, [R](float X) { R->TrollCap = FMath::RoundToInt32(X / 100) * 100; }, 200, 6000, [R] { return FString::FromInt(R->TrollCap); })));
	Add(Row(TEXT("Length of a day"), TEXT("Real minutes per game day"), Sld([R] { return R->DayMinutes; }, [R](float X) { R->DayMinutes = FMath::RoundToFloat(X); }, 6, 90, [R] { return FString::Printf(TEXT("%.0f min"), R->DayMinutes); })));
	Add(Row(TEXT("While you are away"), TEXT("Game hours the staff work on for every real hour the game is closed"), Sld([R] { return R->OfflineHours; }, [R](float X) { R->OfflineHours = FMath::RoundToFloat(X); }, 0, 48, [R] { return R->OfflineHours > 0 ? FString::Printf(TEXT("%.0f h"), R->OfflineHours) : FString(TEXT("paused")); })));
	{
		TSharedRef<SHorizontalBox> Q = HBOX;
		static const TCHAR* N[] = {TEXT("New for this world"), TEXT("The original ones")};
		static const TCHAR* Tip[] = {TEXT("Every office gets a random name that fits what is done there."), TEXT("Northgate Office Park, Harlow Data Center, Fort Kessler Bunker and the others. The rooms inside are random either way.")};
		for (int32 i = 0; i < 2; ++i) Q->AddSlot().FillWidth(1.f).Padding(i ? 6 : 0, 0, 0, 0)[SNew(SButton).ButtonStyle(&Button()).HAlign(HAlign_Center).IsFocusable(false).ToolTipText(FText::FromString(Tip[i])).OnClicked_Lambda([R, i] { Sound(); R->bOriginalNames = i == 1; return FReply::Handled(); })[LiveColor([i] { return FString(N[i]); }, [R, i] { return R->bOriginalNames == (i == 1) ? Accent : White; }, 13, true)]];
		Add(Row(TEXT("Names of the offices"), TEXT("The rooms inside are different in every world"), Q));
	}
	Add(HBOX HFILL[Toggle(TEXT("The dead rise as Trollge"), [R] { return R->bInfection; }, [R](bool b) { R->bInfection = b; })] HFILL[Toggle(TEXT("Sandbox: everything unlocked and free"), [R] { return R->bCreative; }, [R](bool b) { R->bCreative = b; })]);
	return SNew(SBox).HAlign(HAlign_Center).VAlign(VAlign_Center)[SNew(SBox).WidthOverride(880)[SNew(SBorder).BorderImage(Box(Panel, 12.f, Line, 1.5f)).Padding(28)[VBOX
		VAUTO.Padding(0, 0, 0, 22)[HBOX HFILL[Text(TEXT("New world"), 24, White, true)] HAUTO[Btn(TEXT("Back"), [this] { Show(1); }, nullptr, 14)]]
		VAUTO[V]
		VAUTO.Padding(0, 6, 0, 0)[SNew(SBox).HeightOverride(48)[Btn(bHost ? TEXT("Create and host") : TEXT("Begin"), [this, GI]
		{
			GI->LoadSlot.Empty();
			GI->SaveSlot = FString::Printf(TEXT("World_%s"), *FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
			GI->WorldName = WorldName.IsEmpty() ? TEXT("Unnamed") : WorldName;
			GI->StartWorld(bHost);
		}, &Primary(), 17)]]]]];
}

TSharedRef<SWidget> STCMenu::Credits()
{
	TSharedRef<SVerticalBox> L = VBOX;
	auto Part = [&](const TCHAR* Head, const TCHAR* Body) { L->AddSlot().AutoHeight().Padding(0, 0, 12, 24)[VBOX VAUTO.Padding(0, 0, 0, 5)[Text(Head, 17, White, true)] VAUTO[Text(Body, 13, Dim, false, true)]]; };
	// NVIDIA's licence asks for its name here and on the splash screen (Content/Splash)
	if (TCNv::Dlss() != TCNv::ECan::NoPlugin) Part(TEXT("NVIDIA RTX\x2122"), TEXT("This game uses NVIDIA DLSS Super Resolution, DLAA, DLSS Ray Reconstruction, DLSS Frame Generation and NVIDIA Reflex Low Latency.\n\x00A9 NVIDIA Corporation. All rights reserved. NVIDIA, NVIDIA RTX, GeForce RTX and DLSS are trademarks of NVIDIA Corporation in the United States and other countries."));
	Part(TEXT("Unreal\x00AE Engine"), TEXT("Made with Unreal Engine 5.9. Unreal is a trademark or registered trademark of Epic Games, Inc. in the United States of America and elsewhere. The character animations come from its template."));
	Part(TEXT("Poly Haven"), TEXT("Surface textures from polyhaven.com, given to everyone under CC0."));
	Part(TEXT("Blender"), TEXT("Models made in Blender. The people start from Blender's Human Base Meshes, CC0."));
	return SNew(SBox).HAlign(HAlign_Center).VAlign(VAlign_Center)[SNew(SBox).WidthOverride(820).HeightOverride(560)[SNew(SBorder).BorderImage(Box(Panel, 12.f, Line, 1.5f)).Padding(26)[VBOX
		VAUTO.Padding(0, 0, 0, 22)[HBOX HFILL[Text(TEXT("Credits"), 24, White, true)] HAUTO[Btn(TEXT("Back"), [this] { Show(0); }, nullptr, 14)]]
		VFILL[SNew(SScrollBox) + SScrollBox::Slot()[L]]]]];
}

TSharedRef<SWidget> STCMenu::Join()
{
	UTCGameInstance* GI = UTCGameInstance::Get(World.Get());
	UTCSettings* S = &UTCSettings::Get();
	if (Ip.IsEmpty()) Ip = S->LastAddress;
	Pass.Empty();
	TFunction<void()> Go = [this, GI] { GI->JoinIp(Ip, Pass); };
	TSharedPtr<SVerticalBox> L;
	SAssignNew(L, SVerticalBox);
	auto Fill = [L, GI]
	{
		L->ClearChildren();
		for (const FTCServerRow& Q : GI->Found)
		{
			const int32 I = Q.Index;
			L->AddSlot().AutoHeight().Padding(0, 0, 0, 8)[Framed(HBOX HFILL[VBOX VAUTO[Text(Q.Name, 16, White, true)] VAUTO[Text(FString::Printf(TEXT("%s   day %d   %d of %d players   %d ms"), *Q.Host, Q.Day, Q.Players, Q.MaxPlayers, Q.Ping), 12, Dim)]] HAUTO[Btn(TEXT("Join"), [GI, I] { GI->JoinFound(I); }, &Primary(), 14)], Card, 13)];
		}
		if (GI->Found.Num() == 0) L->AddSlot().AutoHeight().Padding(0, 12)[GI->bSearching ? Text(TEXT("Searching the local network..."), 13, Dim) : Text(TEXT("Nobody is hosting on this network right now.\n\nIf a friend is, a firewall may be in the way. Allow the game in the firewall on both computers, or type the address from the host's pause menu below. Servers on the internet never show up here: type their address."), 13, Dim, false, true)];
	};
	Fill();
	RegisterActiveTimer(.3f, FWidgetActiveTimerDelegate::CreateLambda([this, Fill, GI](double, float) { const int32 N = GI->bSearching ? -2 : GI->Found.Num(); if (N != Rows) { Rows = N; Fill(); } return EActiveTimerReturnType::Continue; }));
	return SNew(SBox).HAlign(HAlign_Center).VAlign(VAlign_Center)[SNew(SBox).WidthOverride(820).HeightOverride(640)[SNew(SBorder).BorderImage(Box(Panel, 12.f, Line, 1.5f)).Padding(26)[VBOX
		VAUTO.Padding(0, 0, 0, 18)[HBOX HFILL[Text(TEXT("Join a game"), 24, White, true)] HAUTO.Padding(0, 0, 8, 0)[Btn(TEXT("Search again"), [GI] { GI->FindGames(); }, nullptr, 14)] HAUTO[Btn(TEXT("Back"), [this] { Show(0); }, nullptr, 14)]]
		VFILL[SNew(SScrollBox) + SScrollBox::Slot()[L.ToSharedRef()]]
		VAUTO.Padding(0, 14, 0, 0)[HBOX HFILL.Padding(0, 0, 8, 0)[SNew(SEditableTextBox).Style(&Edit()).Text(FText::FromString(Ip)).HintText(FText::FromString(TEXT("Or type an address: 192.168.1.20 or play.example.com:7777"))).OnTextChanged_Lambda([this](const FText& T) { Ip = T.ToString(); }).OnTextCommitted_Lambda([Go](const FText&, ETextCommit::Type C) { if (C == ETextCommit::OnEnter) Go(); })]
			HAUTO.Padding(0, 0, 8, 0)[SNew(SBox).WidthOverride(210)[SNew(SEditableTextBox).Style(&Edit()).IsPassword(true).HintText_Lambda([this, S] { return FText::FromString(!S->LastKey.IsEmpty() && Ip == S->LastAddress ? TEXT("Password (remembered)") : TEXT("Password, if there is one")); }).OnTextChanged_Lambda([this](const FText& T) { Pass = T.ToString(); }).OnTextCommitted_Lambda([Go](const FText&, ETextCommit::Type C) { if (C == ETextCommit::OnEnter) Go(); })]]
			HAUTO[Btn(TEXT("Connect"), Go, &Primary(), 14)]]]]];
}
