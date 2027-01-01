#include "TCNpc.h"
#include "TCSeat.h"
#include "TrollgeCivilization.h"
#include "TCBuildable.h"
#include "TCCatalog.h"
#include "TCCharacter.h"
#include "TCCommand.h"
#include "TCFx.h"
#include "TCGameState.h"
#include "TCLab.h"
#include "TCOffice.h"
#include "TCProjectile.h"
#include "TCSettings.h"
#include "TCRope.h"
#include "TCSoldier.h"
#include "TCTerrain.h"
#include "TCTrollge.h"
#include "TCVehicle.h"
#include "Animation/AnimSequence.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/PackageName.h"
#include "NavigationData.h"
#include "NavigationSystem.h"
#include "Net/UnrealNetwork.h"
#include "PhysicsEngine/PhysicsAsset.h"

namespace
{
	const TCHAR* MeshOf(ETCRole R, uint8 Seed)
	{
		switch (R)
		{
		case ETCRole::Researcher: return TEXT("Researcher");
		case ETCRole::Doctor: return TEXT("Doctor");
		case ETCRole::MilitaryDirector: return TEXT("Military");
		case ETCRole::Manager: return TEXT("Manager");
		case ETCRole::Guard: return TEXT("Guard");
		case ETCRole::Soldier: return TEXT("Soldier");
		case ETCRole::Supersoldier: return TEXT("Super");
		case ETCRole::Engineer: return TEXT("Engineer");
		case ETCRole::Farmer: return TEXT("Farmer");
		case ETCRole::Cook: return TEXT("Cook");
		case ETCRole::RadioOperator: return TEXT("Radio");
		case ETCRole::Counselor: return TEXT("Counselor");
		default: { static const TCHAR* C[] = {TEXT("CivA"), TEXT("CivB"), TEXT("CivC")}; return C[Seed % 3]; }
		}
	}
	bool ShouldSleep(int32 Id, ETCRole R, float H)
	{
		const bool bNightShift = (Id % 4) == 0 && (TC::IsCombatRole(R) || R == ETCRole::Doctor || R == ETCRole::RadioOperator || R == ETCRole::Researcher || R == ETCRole::Engineer);
		return bNightShift ? H > 9.5f && H < 17.f : H > 22.5f || H < 5.8f;
	}
	bool ShouldWork(int32 Id, ETCRole R, float H)
	{
		if (ShouldSleep(Id, R, H)) return false;
		const bool bNightShift = (Id % 4) == 0 && (TC::IsCombatRole(R) || R == ETCRole::Doctor || R == ETCRole::RadioOperator || R == ETCRole::Researcher || R == ETCRole::Engineer);
		return bNightShift ? H > 20.f || H < 7.5f : H > 7.2f && H < 18.6f + (Id % 3) * .5f;
	}
}

float ATCNpc::HealthScale(const UObject* Ctx, ETCRole R, uint64 Mods)
{
	const ATCGameState* GS = ATCGameState::Get(Ctx);
	float K = Mods ? 3.f * TCLab::Sum(Mods).Hp : R == ETCRole::Supersoldier ? 9.f : R == ETCRole::Soldier ? 1.7f : R == ETCRole::Guard ? 1.35f : 1.f;
	if (GS && TC::IsCombatRole(R) && GS->HasTech(TEXT("sup_armor"))) K *= 1.4f;
	if (GS && R == ETCRole::Supersoldier && GS->HasTech(TEXT("sup_titan"))) K *= 2.f;
	return K;
}

FString ATCNpc::RandomName(bool bFemale, int32 Seed)
{
	static const TCHAR* M[] = {TEXT("James"), TEXT("Marcus"), TEXT("Elias"), TEXT("Noah"), TEXT("Theo"), TEXT("Viktor"), TEXT("Samir"), TEXT("Diego"), TEXT("Kenji"), TEXT("Owen"), TEXT("Felix"), TEXT("Andre"), TEXT("Tomas"), TEXT("Idris"), TEXT("Leon"), TEXT("Mateo"), TEXT("Rafael"), TEXT("Hugo"), TEXT("Anton"), TEXT("Caleb"), TEXT("Jonas"), TEXT("Kofi"), TEXT("Liam"), TEXT("Dmitri"), TEXT("Arjun"), TEXT("Pavel"), TEXT("Silas"), TEXT("Omar"), TEXT("Walter"), TEXT("Quentin"), TEXT("Emil"), TEXT("Ray")};
	static const TCHAR* F[] = {TEXT("Ada"), TEXT("Maya"), TEXT("Elena"), TEXT("Priya"), TEXT("Sofia"), TEXT("Amara"), TEXT("Hana"), TEXT("Ingrid"), TEXT("Lucia"), TEXT("Nadia"), TEXT("Grace"), TEXT("Yuki"), TEXT("Clara"), TEXT("Zoe"), TEXT("Rosa"), TEXT("Fatima"), TEXT("Iris"), TEXT("Tessa"), TEXT("Mira"), TEXT("Joan"), TEXT("Vera"), TEXT("Leila"), TEXT("Nora"), TEXT("Esther"), TEXT("Bianca"), TEXT("Chloe"), TEXT("Dana"), TEXT("Freya"), TEXT("June"), TEXT("Paula"), TEXT("Selma"), TEXT("Wren")};
	static const TCHAR* L[] = {TEXT("Hale"), TEXT("Okafor"), TEXT("Reyes"), TEXT("Lindqvist"), TEXT("Tanaka"), TEXT("Moreau"), TEXT("Petrov"), TEXT("Alvarez"), TEXT("Novak"), TEXT("Whitfield"), TEXT("Haddad"), TEXT("Mensah"), TEXT("Castellan"), TEXT("Brandt"), TEXT("Osei"), TEXT("Kowalski"), TEXT("Sorensen"), TEXT("Iyer"), TEXT("Calloway"), TEXT("Dubois"), TEXT("Marsh"), TEXT("Volkov"), TEXT("Santos"), TEXT("Kim"), TEXT("Ferreira"), TEXT("Grant"), TEXT("Ashby"), TEXT("Nakamura"), TEXT("Bellamy"), TEXT("Rojas"), TEXT("Thorne"), TEXT("Vance"), TEXT("Adeyemi"), TEXT("Lang"), TEXT("Mercer"), TEXT("Quill"), TEXT("Rahman"), TEXT("Stone"), TEXT("Weiss"), TEXT("Yates")};
	FRandomStream R(Seed);
	return FString::Printf(TEXT("%s %s"), bFemale ? F[R.RandRange(0, 31)] : M[R.RandRange(0, 31)], L[R.RandRange(0, 39)]);
}

ATCNpc::ATCNpc()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetNetUpdateFrequency(12.f);
	SetNetCullDistanceSquared(FMath::Square(17000.f));
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Capsule = CreateDefaultSubobject<UCapsuleComponent>(TEXT("Capsule"));
	Capsule->SetupAttachment(RootComponent);
	Capsule->InitCapsuleSize(34.f, 92.f);
	Capsule->SetRelativeLocation(FVector(0, 0, 92));
	Capsule->SetCollisionObjectType(ECC_Pawn);
	Capsule->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Capsule->SetCollisionResponseToAllChannels(ECR_Ignore);
	Capsule->SetCollisionResponseToChannel(ECC_GameTraceChannel3, ECR_Block);
	Capsule->SetCanEverAffectNavigation(false);
	Mesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(RootComponent);
	Mesh->SetRelativeRotation(FRotator(0, -90, 0));
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCanEverAffectNavigation(false);
	Mesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
	Mesh->bEnableUpdateRateOptimizations = true;
	Mesh->SetGenerateOverlapEvents(false);
	Mesh->bReceivesDecals = false;
	Mesh->SetCullDistance(16000.f);
	// skinned bodies would be rebuilt for ray tracing every frame; screen traces ground them well enough
	Mesh->bVisibleInRayTracing = false;
	Gun = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Gun"));
	Gun->SetupAttachment(Mesh);
	Gun->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Gun->SetCanEverAffectNavigation(false);
	Gun->SetCullDistance(9000.f);
	Gun->bVisibleInRayTracing = false;
}

void ATCNpc::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ATCNpc, Look);
	DOREPLIFETIME(ATCNpc, PersonName);
	DOREPLIFETIME(ATCNpc, PersonId);
	DOREPLIFETIME(ATCNpc, Home);
	DOREPLIFETIME(ATCNpc, HealthPct);
	DOREPLIFETIME(ATCNpc, SanityPct);
	DOREPLIFETIME(ATCNpc, Task);
	DOREPLIFETIME(ATCNpc, SquadId);
	DOREPLIFETIME(ATCNpc, bDead);
	DOREPLIFETIME(ATCNpc, bLimp);
	DOREPLIFETIME(ATCNpc, LimpAt);
	DOREPLIFETIME(ATCNpc, LimpUp);
	DOREPLIFETIME(ATCNpc, Activity);
	DOREPLIFETIME(ATCNpc, bAiming);
	DOREPLIFETIME(ATCNpc, Vehicle);
	DOREPLIFETIME(ATCNpc, Seat);
	DOREPLIFETIME(ATCNpc, NetMove);
	DOREPLIFETIME(ATCNpc, AirMode);
	DOREPLIFETIME(ATCNpc, ShieldPct);
	DOREPLIFETIME(ATCNpc, bFallen);
	DOREPLIFETIME(ATCNpc, bBound);
	DOREPLIFETIME(ATCNpc, BleedPct);
	DOREPLIFETIME(ATCNpc, CarriedBy);
	DOREPLIFETIME(ATCNpc, bAsks);
}

void ATCNpc::BeginPlay()
{
	Super::BeginPlay();
	ShowP = PrevShow = GetActorLocation();
	ShowYaw = GetActorRotation().Yaw;
	if (ATCGameState* GS = ATCGameState::Get(this))
	{
		if (HasAuthority())
		{
			GS->RegisterTarget(this);
			GS->Npcs.Add(this);
		}
	}
	ThinkIn = FMath::FRand() * 1.5f;
	TalkWait = TC::Rnd(5.f, 40.f);
}

void ATCNpc::EndPlay(const EEndPlayReason::Type Reason)
{
	if (HasAuthority())
	{
		LeaveSpot();
		if (ATCGameState* GS = ATCGameState::Get(this)) GS->Npcs.RemoveSwap(this);
		if (Vehicle) Vehicle->Leave(this);
	}
	Super::EndPlay(Reason);
}

FTCPerson* ATCNpc::Data() const { return Home ? Home->Person(PersonId) : nullptr; }
UTCAnim* ATCNpc::Anim() const { return Cast<UTCAnim>(Mesh->GetAnimInstance()); }
float ATCNpc::TCThreat() const { return Sup ? Sup->Threat() : TC::IsCombatRole(Look.Role) ? 1.15f : 1.f; }
FVector ATCNpc::TCAimPoint() const { return GetActorLocation() + FVector(0, 0, 125.f * (Sup ? Sup->Tall : 1.f)); }

void ATCNpc::Init(ATCOffice* InHome, const FTCPerson& P)
{
	Home = InHome;
	PersonId = P.Id;
	PersonName = P.Name;
	SetOwner(InHome);
	ApplyRole(P);
}

void ATCNpc::ApplyRole(const FTCPerson& P)
{
	const ATCGameState* GS = ATCGameState::Get(this);
	FTCNpcLook L;
	L.Role = P.Role;
	L.bFemale = P.bFemale && (P.Role != ETCRole::Supersoldier || P.Mods);
	L.Seed = P.Look;
	L.Mods = P.Mods;
	L.bTroll = P.bTroll;
	switch (P.Role)
	{
	case ETCRole::Guard: L.Weapon = P.Look % 3 == 0 ? TEXT("Shotgun") : P.Look % 3 == 1 ? TEXT("SMG") : TEXT("Pistol"); break;
	case ETCRole::Soldier: L.Weapon = GS && GS->HasTech(TEXT("wpn_heavy")) && P.Look % 5 == 0 ? TEXT("LMG") : GS && GS->HasTech(TEXT("wpn_rail")) && P.Look % 5 == 1 ? TEXT("Railgun") : TEXT("Rifle"); break;
	case ETCRole::Supersoldier: L.Weapon = P.Mods ? TCLab::Weapon(P.Mods) : FName(TEXT("Minigun")); break;
	case ETCRole::MilitaryDirector: L.Weapon = TEXT("Pistol"); break;
	default: break;
	}
	SquadId = P.Squad;
	HealthPct = uint8(FMath::Clamp(P.Health, 0.f, 100.f));
	if (!(L == Look) || !bLooked)
	{
		Look = L;
		if (!P.Lab)
		{
			LeaveSpot();
			StopMove();
			Replan();
		}
		OnRep_Look();
		ForceNetUpdate();
	}
}

void ATCNpc::OnRep_Look()
{
	bLooked = true;
	Mesh->SetVisibility(!Look.bTroll);
	if (Look.bTroll && !Ink1 && GetNetMode() != NM_DedicatedServer)
	{
		// he only ever moves; everybody else has arms and legs that do things
		auto Make = [&](const TCHAR* M) { UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this); C->SetStaticMesh(TCCat::Mesh(M)); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetCanEverAffectNavigation(false); C->SetupAttachment(RootComponent); C->RegisterComponent(); return C; };
		Ink1 = Make(TEXT("Trollge/SM_Trollge_P1"));
		Tie = Make(TEXT("Fun/SM_Troy_Outfit"));
	}
	const bool bSuper = Look.Role == ETCRole::Supersoldier && !Look.Mods;
	// whoever comes out of the lab keeps the body and the clothes he went in with
	const FString N = FString::Printf(TEXT("SK_%s_%s"), MeshOf(Look.Mods ? ETCRole::Civilian : Look.Role, Look.Seed), Look.bFemale && !bSuper ? TEXT("F") : TEXT("M"));
	USkeletalMesh* SM = LoadObject<USkeletalMesh>(nullptr, *FString::Printf(TEXT("/Game/Characters/People/%s.%s"), *N, *N));
	if (!SM) return;
	const bool bSame = Mesh->GetSkeletalMeshAsset() == SM && Sup != nullptr;
	if (!bSame)
	{
		Mesh->SetSkeletalMeshAsset(SM);
		Mesh->SetAnimInstanceClass(UTCAnim::StaticClass());
	}
	Size0 = bSuper ? 1.24f : 1.f + ((Look.Seed * 37) % 100 - 50) * .0008f;
	if (Look.Mods)
	{
		if (!Sup) { Sup = NewObject<UTCSoldier>(this); Sup->RegisterComponent(); }
		Sup->Setup(Look.Mods, Home && Home->LabActor.IsValid() && Home->LabActor->Subject == this);
	}
	else if (Sup) { Sup->DestroyComponent(); Sup = nullptr; Skin(NAME_None); }
	Mesh->SetRelativeScale3D(FVector(Size0 * (Sup ? Sup->Tall : 1.f)));
	const float Big = Sup ? Sup->S.Height : 1.f;
	Capsule->SetCapsuleSize(34.f * FMath::Sqrt(Big) * (Sup ? 1.f + Sup->S.Bulk * .15f : 1.f), 92.f * Big);
	Capsule->SetRelativeLocation(FVector(0, 0, 92.f * Big));
	FRandomStream R(Look.Seed * 131 + Look.bFemale);
	// skin and hair variety
	static const FLinearColor Tones[] = {{.72f, .47f, .36f}, {.62f, .38f, .27f}, {.80f, .56f, .45f}, {.45f, .26f, .16f}, {.30f, .165f, .10f}, {.55f, .33f, .21f}, {.19f, .10f, .062f}, {.68f, .44f, .30f}};
	static const FLinearColor Hairs[] = {{.018f, .012f, .009f}, {.045f, .024f, .013f}, {.10f, .052f, .024f}, {.24f, .135f, .055f}, {.38f, .26f, .13f}, {.16f, .05f, .02f}, {.30f, .29f, .28f}, {.012f, .010f, .010f}};
	const FLinearColor Tone = Tones[R.RandRange(0, 7)] * R.FRandRange(.9f, 1.1f), Hair = Hairs[R.RandRange(0, 7)];
	const TArray<FName> Slots = Mesh->GetMaterialSlotNames();
	for (int32 i = 0; i < Slots.Num() && !bSame; ++i)
	{
		const FString S = Slots[i].ToString();
		const bool bSkin = S == TEXT("Skin"), bHair = S == TEXT("Hair");
		const bool bCloth = (Look.Role == ETCRole::Civilian || Look.Mods) && (S.StartsWith(TEXT("Fabric")) || S == TEXT("Jersey"));
		if (!bSkin && !bHair && !bCloth) continue;
		if (UMaterialInstanceDynamic* MID = Mesh->CreateDynamicMaterialInstance(i, SM->GetMaterials()[i].MaterialInterface))
		{
			if (bSkin)
			{
				MID->SetVectorParameterValue(TEXT("Tone"), Tone);
				MID->SetVectorParameterValue(TEXT("HairColor"), Hair);
				MID->SetScalarParameterValue(TEXT("Stubble"), Look.bFemale ? 0.f : R.FRandRange(0.f, .95f));
				MID->SetScalarParameterValue(TEXT("Freckles"), R.FRand() < .25f ? R.FRandRange(.3f, .8f) : 0.f);
			}
			else if (bHair) MID->SetVectorParameterValue(TEXT("HairColor"), Hair);
			else
			{
				FLinearColor C;
				if (MID->GetVectorParameterValue(TEXT("Tint"), C)) MID->SetVectorParameterValue(TEXT("Tint"), FMath::Lerp(C, FLinearColor::MakeFromHSV8(uint8(R.RandRange(0, 255)), uint8(R.RandRange(30, 150)), uint8(R.RandRange(40, 170))), .75f));
			}
		}
	}
	Gun->AttachToComponent(Mesh, FAttachmentTransformRules::KeepRelativeTransform, TEXT("hand_r"));
	const FTCWeaponDef* W = TCCat::Weapon(Look.Weapon);
	Gun->SetStaticMesh(W ? TCCat::Mesh(FString::Printf(TEXT("Weapons/SM_Wpn_%s"), *Look.Weapon.ToString())) : nullptr);
	Gun->SetRelativeTransform(TCGrip::WeaponInHand(W && W->bPistolPose ? ETCStance::Pistol : ETCStance::Rifle));
	if (UTCAnim* A = Anim())
	{
		A->In.Seed = Look.Seed;
		if (W)
		{
			const UStaticMeshSocket* L = Gun->GetStaticMesh() ? Gun->GetStaticMesh()->FindSocket(TEXT("Left")) : nullptr;
			A->In.bLeftHand = L != nullptr && !W->bPistolPose;
			if (L) A->In.LeftFromRight = TCGrip::LeftFromRight(W->bPistolPose ? ETCStance::Pistol : ETCStance::Rifle, L->RelativeLocation);
		}
	}
}

// ------------------------------------------------------------------ speech
void ATCNpc::Say(const FString& Text, float Seconds)
{
	if (HasAuthority()) MulticastSay(Text, Seconds);
}

void ATCNpc::MulticastSay_Implementation(const FString& Text, float Seconds)
{
	Bubble = Text;
	BubbleUntil = GetWorld()->GetTimeSeconds() + Seconds;
}

FString ATCNpc::Describe() const
{
	return FString::Printf(TEXT("%s\n%s - %s"), *PersonName, TC::RoleName(Look.Role), TC::TaskName(Task));
}

void ATCNpc::Chatter(float Dt, const FTCPerson& P)
{
	TalkWait -= Dt;
	if (TalkWait > 0.f || Task == ETCTask::Sleep || TalkTo.IsValid()) return;
	TalkWait = TC::Rnd(25.f, 80.f);
	if (bChair || bAsks || bFallen) return;                                // there is something more important to say
	bool bHeard = false;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		if (It->Get() && It->Get()->GetPawn() && FVector::DistSquared(It->Get()->GetPawn()->GetActorLocation(), GetActorLocation()) < FMath::Square(1300.f)) bHeard = true;
	}
	if (!bHeard) return;
	const ATCGameState* GS = ATCGameState::Get(this);
	TArray<FString> L;
	if (P.bTroll)
	{
		static const TCHAR* const Q[] = {TEXT("..."), TEXT("Problem?"), TEXT("... :)"), TEXT("Synergy."), TEXT("Per my last e-mail.")};
		Say(Q[FMath::RandRange(0, FMath::FRand() < .7f ? 1 : UE_ARRAY_COUNT(Q) - 1)], 4.f);
		TalkWait = TC::Rnd(45.f, 120.f);
		return;
	}
	// everybody likes the new one
	for (const auto& A : Home->Actors)
	{
		const ATCNpc* O = A.Value.Get();
		if (!O || !O->Look.bTroll || FVector::DistSquared(O->GetActorLocation(), GetActorLocation()) > FMath::Square(900.f) || FMath::FRand() < .4f) continue;
		static const TCHAR* const Q[] = {TEXT("Troy is such a hard worker."), TEXT("Did Troy get a haircut? No? Something is different."), TEXT("Morning, Troy. ...He never says much."), TEXT("Troy has the best posture in the whole office."), TEXT("I asked Troy for a stapler. He just looked at me. Then there was a stapler."),
			TEXT("Tall guy, Troy. Basketball?"), TEXT("Troy did my whole inbox. I did not even ask."), TEXT("Is it cold in here, or is it Troy's desk?"), TEXT("Troy always smiles. We need more people like that.")};
		Say(Q[FMath::RandRange(0, UE_ARRAY_COUNT(Q) - 1)], 4.5f);
		return;
	}
	if (P.Food < 30) L.Append({TEXT("I haven't eaten in hours."), TEXT("Is there anything left in the kitchen?")});
	if (P.Water < 30) L.Append({TEXT("My throat is sandpaper."), TEXT("We need more water.")});
	if (P.Sanity < 35) L.Append({TEXT("It smiled at me. Through the window. It just smiled."), TEXT("Do you hear the humming too?"), TEXT("I counted them last night. There were more this morning."), TEXT("We are all just waiting our turn.")});
	if (P.Health < 55) L.Append({TEXT("I should see a doctor."), TEXT("It's only a scratch. I hope.")});
	if (GS->IsNight()) L.Append({TEXT("They wander closer at night."), TEXT("Keep the lights on. Please.")});
	if (GS->Weather == ETCWeather::InkRain) L.Append({TEXT("The rain is black. The rain is black!"), TEXT("Nobody goes outside until this stops.")});
	switch (P.Role)
	{
	case ETCRole::Researcher: L.Append({TEXT("The ink rearranges itself when nobody is looking."), TEXT("Phase three is the key. Why would it calm down after dying?"), TEXT("If I had one more sample..."), TEXT("Never shoot a reformed one unless you mean it.")}); break;
	case ETCRole::Doctor: L.Append({TEXT("Wash your hands. Both of them."), TEXT("Medicine is running lower than I like."), TEXT("Next patient, please.")}); break;
	case ETCRole::Guard: L.Append({TEXT("Doors are holding. For now."), TEXT("All quiet on this side."), TEXT("ID please. Kidding. I know everyone left.")}); break;
	case ETCRole::Soldier: L.Append({TEXT("Give me a line and I'll hold it."), TEXT("Aim for the grin."), TEXT("Ready when you are, Director.")}); break;
	case ETCRole::Supersoldier: L.Append({TEXT("Point me at them."), TEXT("I don't get tired any more. It's strange.")}); break;
	case ETCRole::Engineer: L.Append({TEXT("If it moves and shouldn't: tape. If it doesn't and should: oil."), TEXT("That generator is older than me."), TEXT("Who parked a forklift in the lab?")}); break;
	case ETCRole::Farmer: L.Append({TEXT("Tomatoes don't care about the apocalypse."), TEXT("More greenhouses, more breakfast.")}); break;
	case ETCRole::Cook: L.Append({TEXT("Today's special: beans. Again."), TEXT("Nobody complains about my soup twice.")}); break;
	case ETCRole::Manager: L.Append({TEXT("I have a spreadsheet for this."), TEXT("We are over budget and under siege."), TEXT("Meeting at nine. If there is a nine.")}); break;
	case ETCRole::MilitaryDirector: L.Append({TEXT("Their raids have a pattern. They always have a pattern."), TEXT("A phalanx on open ground beats any wall.")}); break;
	case ETCRole::RadioOperator: L.Append({TEXT("Static... static... wait. No. Static."), TEXT("Other offices are out there. Give me a taller tower.")}); break;
	case ETCRole::Counselor: L.Append({TEXT("Breathe in. Four seconds. Out."), TEXT("My door is always open. The bunker's isn't.")}); break;
	default: L.Append({TEXT("I used to complain about Mondays."), TEXT("Can I help with anything?"), TEXT("My cat is out there somewhere. She'll be fine."), TEXT("Is it true they were people once?")}); break;
	}
	Say(L[FMath::RandRange(0, L.Num() - 1)], 4.5f);
}

// ------------------------------------------------------------------ orders
void ATCNpc::OrderFollow(APawn* Who)
{
	QuitLab();
	if (FTCPerson* P = Data()) { P->Order = ETCTask::Follow; }
	Leader = Who;
	LeaveSpot();
	Replan();
}

void ATCNpc::OrderHold(const FVector& At, bool bGuard)
{
	QuitLab();
	bRegard = false;
	if (FTCPerson* P = Data()) { P->Order = bGuard ? ETCTask::Guard : ETCTask::Hold; P->OrderAt = At; }
	LeaveSpot();
	Replan();
}

void ATCNpc::OrderPatrol(const FVector& At)
{
	QuitLab();
	if (FTCPerson* P = Data()) { P->Order = ETCTask::Patrol; P->OrderAt = At; }
	LeaveSpot();
	Replan();
}

void ATCNpc::OrderBoard(ATCVehicle* V, bool bDrive, const FVector& Goal)
{
	QuitLab();
	if (FTCPerson* P = Data()) P->Order = ETCTask::Board;
	WantVehicle = V;
	bWantDrive = bDrive;
	WantGoal = Goal;
	LeaveSpot();
	Replan();
}

void ATCNpc::OrderAct(FName Clip, float Seconds)
{
	OrderHold(GetActorLocation(), false);
	ActClip = Clip;
	ActLeft = Seconds;
	Activity = Clip;
}

void ATCNpc::OrderGo(const FVector& At, const FString& Why) { OrderHold(At, false); }

void ATCNpc::OrderAttend(const FVector& At, const FVector& To, FName Clip, float Seconds, const FTCSeat* On)
{
	OrderHold(At, false);
	ActClip = Clip;
	ActLeft = Seconds;
	Regard = To;
	bRegard = true;
	bChair = On != nullptr;
	if (On) { ChairAt = On->P; ChairYaw = On->Yaw; }
}

void ATCNpc::MakeRoom(int32 Room)
{
	const FTCPerson* P = Data();
	if (!P || bDead || bFallen || Spot == INDEX_NONE || !Home || !Home->Spots.IsValidIndex(Spot) || Home->Spots[Spot].Room != Room || P->Order != ETCTask::Idle) return;
	LeaveSpot();
	Replan();
}

// ------------------------------------------------------------------ somebody with a problem
void ATCNpc::Visit(ATCCharacter* To)
{
	Asking = To;
	bAsks = true;
	LeaveSpot();
	Replan();
	ForceNetUpdate();
}

void ATCNpc::EndVisit()
{
	if (!bAsks) return;
	Asking.Reset();
	bAsks = false;
	StopMove();
	Replan();
	ForceNetUpdate();
}

void ATCNpc::Shy(const FVector& From, bool bFire)
{
	const FTCPerson* P = Data();
	if (!P || bDead || bFallen || Vehicle || P->Lab || P->Squad || bAsks || TalkTo.IsValid() || IsBusyFighting() || P->Order != ETCTask::Idle || (Task == ETCTask::Wander && !Arrived())) return;
	if (Spot != INDEX_NONE && Home) Home->SkipSpot(Spot);
	LeaveSpot();
	Task = ETCTask::Wander;
	bPlanned = true;
	StayLeft = .25f;
	const FVector D = (GetActorLocation() - From).GetSafeNormal2D();
	MoveTo(Home ? Home->HallPoint(Home->FloorAt(GetActorLocation().Z)) : GetActorLocation() + D * 600.0, 80.f, bFire ? 330.f : 190.f);
	if (FMath::FRand() < .5f) Say(bFire ? (FMath::RandBool() ? TEXT("FIRE!") : TEXT("Somebody get the extinguisher!")) : (FMath::RandBool() ? TEXT("My shoes!") : TEXT("Can somebody turn that off?")), 3.f);
}

// ------------------------------------------------------------------ too badly hurt to stand
void ATCNpc::FallDown()
{
	FTCPerson* P = Data();
	if (!P || bDead || bFallen) return;
	QuitLab();
	EndVisit();
	EndTalk();
	LeaveSpot();
	StopMove();
	P->Health = 1.f;
	HealthPct = 1;
	bAiming = false;
	Vel = FVector::ZeroVector;
	Task = ETCTask::Heal;
	Activity = TEXT("Death_1");
	FellFor = 0.f;
	Bleed = 150.f;
	BleedPct = 100;
	MoanWait = 3.f;
	bBound = false;
	bFallen = true;
	OnRep_Fallen();
	ForceNetUpdate();
	if (ATCGameState* GS = ATCGameState::Get(this)) GS->Alert(ETCAlert::Danger, FString::Printf(TEXT("%s, %s, is badly hurt and cannot get up. Carry them to a bed in the infirmary."), *PersonName, TC::RoleName(P->Role)), GetActorLocation());
}

void ATCNpc::OnRep_Fallen()
{
	// people step over somebody who lies there; the look finds them without a capsule
	Capsule->SetCollisionEnabled(bFallen ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryOnly);
	if (bFallen && GetGameTimeSinceCreation() < 1.f) FellFor = 9.f;
}

void ATCNpc::OnRep_Carried()
{
	if (CarriedBy) AddTickPrerequisiteActor(CarriedBy);
	else { ShowP = NetMove.P; ShowYaw = FRotator::DecompressAxisFromByte(NetMove.Yaw); PrevShow = ShowP; }
}

void ATCNpc::Ride()
{
	if (!CarriedBy) return;
	const FRotator R(0, CarriedBy->GetActorRotation().Yaw, 0);
	const FVector P = CarriedBy->GetActorLocation() + R.Vector() * 45.0 + FVector(0, 0, 118.0 - CarriedBy->GetSimpleCollisionHalfHeight());
	SetActorLocationAndRotation(P, FRotator(0, R.Yaw + 90.f, 0));
	ShowP = PrevShow = P;
	ShowYaw = R.Yaw + 90.f;
	SmoothVel = Vel = FVector::ZeroVector;
}

void ATCNpc::TickFallen(float Dt)
{
	FTCPerson* P = Data();
	if (!P) return;
	FellFor += Dt;
	P->Health = 1.f;
	if (CarriedBy && (CarriedBy->bDown || CarriedBy->Carry != this)) PutDown(CarriedBy->GetActorLocation(), CarriedBy->GetActorRotation().Yaw);
	Activity = CarriedBy ? FName(TEXT("Carried")) : FellFor < 1.05f ? FName(TEXT("Death_1")) : FName(TEXT("Wounded"));
	if (!bBound)
	{
		// in somebody's arms it hurts less to wait
		Bleed -= Dt * (CarriedBy ? .5f : 1.f);
		BleedPct = uint8(FMath::Clamp(FMath::CeilToInt32(Bleed / 1.5f), 0, 100));
		if (Bleed <= 0.f)
		{
			FTCHit H;
			DeathCause = TEXT("bled to death waiting for help");
			Die(H);
			return;
		}
	}
	MoanWait -= Dt;
	if (MoanWait <= 0.f)
	{
		MoanWait = TC::Rnd(9.f, 18.f);
		static const TCHAR* const L[] = {TEXT("Director... over here..."), TEXT("I can't feel my legs."), TEXT("Is it over? Did we hold?"), TEXT("Help me... please."), TEXT("Tell them I was brave.")};
		static const TCHAR* const On[] = {TEXT("Thank you... thank you..."), TEXT("You are stronger than you look, Director."), TEXT("Don't drop me."), TEXT("Is it far?")};
		Say(CarriedBy ? On[FMath::RandRange(0, 3)] : L[FMath::RandRange(0, 4)], 3.5f);
	}
}

void ATCNpc::PickUp(ATCCharacter* By)
{
	if (!bFallen || CarriedBy || bDead || !By) return;
	CarriedBy = By;
	OnRep_Carried();
	Activity = TEXT("Carried");
	ForceNetUpdate();
}

void ATCNpc::PutDown(const FVector& At, float Yaw)
{
	if (CarriedBy) { RemoveTickPrerequisiteActor(CarriedBy); if (CarriedBy->Carry == this) CarriedBy->LetGo(); }
	CarriedBy = nullptr;
	const FVector D = FRotator(0, Yaw, 0).Vector();
	FVector P = At + D * 55.0;
	FHitResult H;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(NpcPutDown), false, this);
	if (GetWorld()->LineTraceSingleByChannel(H, At, P, ECC_GameTraceChannel2, Q)) P = At;
	P.Z = FloorAt(P, At.Z);
	SetActorLocationAndRotation(P, FRotator(0, Yaw + 90.f, 0));
	NetMove.P = P;
	NetMove.Yaw = FRotator::CompressAxisToByte(Yaw + 90.f);
	OnRep_Carried();
	Activity = TEXT("Wounded");
	ForceNetUpdate();
}

bool ATCNpc::LieDown(int32 S)
{
	FTCPerson* P = Data();
	if (!P || bDead || !Home || !Home->Spots.IsValidIndex(S) || !Home->Claim(S, this)) return false;
	if (CarriedBy) { RemoveTickPrerequisiteActor(CarriedBy); if (CarriedBy->Carry == this) CarriedBy->LetGo(); }
	CarriedBy = nullptr;
	bFallen = bBound = false;
	OnRep_Fallen();
	const FTCSpotDef& D = Home->Spots[S];
	P->Health = FMath::Max(P->Health, 14.f);
	P->Order = ETCTask::Idle;
	HealthPct = uint8(P->Health);
	Spot = S;
	SpotSerial = Home->PlanSerial;
	SpotTask = Task = ETCTask::Heal;
	bAtSpot = bPlanned = true;
	StayLeft = 16.f;
	Travel = 0.f;
	Activity = D.Anim;
	SetActorLocationAndRotation(Home->ToWorld(D.P), FRotator(0, D.Yaw, 0));
	NetMove.P = GetActorLocation();
	NetMove.Yaw = FRotator::CompressAxisToByte(D.Yaw);
	OnRep_Carried();
	ForceNetUpdate();
	return true;
}

void ATCNpc::GetUp(float H)
{
	FTCPerson* P = Data();
	if (!P || !bFallen || bDead) return;
	if (CarriedBy) PutDown(CarriedBy->GetActorLocation(), CarriedBy->GetActorRotation().Yaw);
	bFallen = bBound = false;
	OnRep_Fallen();
	P->Health = H;
	HealthPct = uint8(H);
	Activity = NAME_None;
	Task = ETCTask::Idle;
	Replan();
	ForceNetUpdate();
}

void ATCNpc::OrderWork(ETCRoom Room)
{
	QuitLab();
	if (FTCPerson* P = Data()) { P->Order = ETCTask::Idle; P->OrderRoom = Room; }
	LeaveSpot();
	Replan();
}

void ATCNpc::OrderFree()
{
	QuitLab();
	if (FTCPerson* P = Data()) { P->Order = ETCTask::Idle; P->OrderRoom = ETCRoom::None; }
	Leader.Reset();
	LeaveSpot();
	Replan();
}

bool ATCNpc::OrderNeed(ETCTask T)
{
	QuitLab();
	if (FTCPerson* P = Data()) P->Order = ETCTask::Idle;
	Leader.Reset();
	LeaveSpot();
	bPlanned = true;
	const bool b = GoToSpot(T, [T](const FTCSpotDef& S)
	{
		switch (T)
		{
		case ETCTask::Eat: return S.Type == ETCSpot::Eat;
		case ETCTask::Sleep: return S.Type == ETCSpot::Bed;
		case ETCTask::Heal: return S.Type == ETCSpot::Patient;
		default: return S.Type == ETCSpot::Relax || S.Type == ETCSpot::Client;
		}
	}, T == ETCTask::Sleep ? 6.f : T == ETCTask::Heal ? 8.f : 1.2f);
	if (!b) Replan();
	return b;
}

void ATCNpc::BeginTalk(ATCCharacter* With)
{
	TalkTo = With;
	if (!bAtSpot && !bOnChair) StopMove();
}

void ATCNpc::EndTalk()
{
	TalkTo.Reset();
	if (!bAtSpot && !bOnChair) Activity = NAME_None;
}

void ATCNpc::Board(ATCVehicle* V, int32 InSeat)
{
	LeaveSpot();
	StopMove();
	Vehicle = V;
	Seat = int8(InSeat);
	Task = ETCTask::Board;
	OnRep_Vehicle();
	ForceNetUpdate();
}

void ATCNpc::Unboard(const FVector& At)
{
	Vehicle = nullptr;
	Seat = -1;
	Activity = NAME_None;
	if (FTCPerson* P = Data()) if (P->Order == ETCTask::Board) P->Order = ETCTask::Idle;
	OnRep_Vehicle();
	SetActorLocation(At);
	ShowP = At;
	NetMove.P = At;
	Replan();
	ForceNetUpdate();
}

void ATCNpc::OnRep_Vehicle()
{
	if (!Vehicle) DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
}

void ATCNpc::Heal(float Amount)
{
	if (FTCPerson* P = Data())
	{
		P->Health = FMath::Min(100.f, P->Health + Amount);
		HealthPct = uint8(P->Health);
	}
}

// ------------------------------------------------------------------ damage
void ATCNpc::TCDamage(const FTCHit& Hit)
{
	FTCPerson* P = Data();
	if (!HasAuthority() || bDead || !P || P->bTroll) return;
	const ATCGameState* GS = ATCGameState::Get(this);
	if (bFallen) { if (Hit.bExplosive && Hit.Damage > 45.f) Die(Hit); return; }
	float D = Hit.Damage / HealthScale(this, P->Role, P->Mods);
	if (Home && Home->IsHQ() && TC::IsCombatRole(P->Role)) D *= 1.f - .2f * TCDuty::Focus(this, ETCTheme::Defense);
	if (SquadId && GS->HasTech(TEXT("sup_phalanx"))) D *= .65f;
	if (Vehicle) D *= .35f;
	if (Sup) { D = Sup->Soak(D, Hit); RegenWait = 8.f; if (D <= 0.f) return; }
	P->Health -= D;
	P->Sanity = FMath::Max(0.f, P->Sanity - D * .25f);
	HealthPct = uint8(FMath::Clamp(P->Health, 0.f, 100.f));
	RegenWait = 8.f;
	MulticastHurt(GetActorLocation() + FVector(0, 0, 120), 0);
	if (Home) { Home->SetAlarm(true); Home->Distress(GetActorLocation()); }
	if (P->Health <= 0.f)
	{
		if (Sup && Sup->Rise(*P)) { HealthPct = 100; return; }
		if (GS->HasTech(TEXT("life_surgery")) && FMath::FRand() < .5f)
		{
			P->Health = 9.f;
			FearLeft = 14.f;
			Say(TEXT("I'm hit! Medic!"), 4.f);
			return;
		}
		if (const UTCDuty* Du = UTCDuty::Get(this); Du && !Sup && !AirMode && Du->MayFall(this)) { FallDown(); return; }
		Die(Hit);
		return;
	}
	if (!TC::IsCombatRole(P->Role))
	{
		FearLeft = 9.f;
		LeaveSpot();
		Replan();
		if (FMath::FRand() < .3f) Say(FMath::RandBool() ? TEXT("HELP!") : TEXT("Get it off me!"), 2.5f);
	}
}

void ATCNpc::Die(const FTCHit& Hit)
{
	const ATCGameState* GS = ATCGameState::Get(this);
	bDead = true;
	EndVisit();
	if (CarriedBy) { PutDown(CarriedBy->GetActorLocation(), CarriedBy->GetActorRotation().Yaw); }
	if (AirMode) { AirMode = 0; SetActorLocation(FVector(GetActorLocation().X, GetActorLocation().Y, UTCTerrain::Get(this)->Height(GetActorLocation().X, GetActorLocation().Y))); }
	Task = ETCTask::Dead;
	LeaveSpot();
	StopMove();
	if (Vehicle) Vehicle->Leave(this);
	const bool bTurns = GS->Rules.bInfection && !Sup && !GS->HasTech(TEXT("bio_vaccine")) && Hit.FromPhase != ETCPhase::Count && FMath::FRand() < .5f;
	FellFrom = Hit.Direction;
	DeadFor = bTurns ? -1000.f : 0.f;                                     // negative: rises soon
	if (Home) Home->OnPersonDied(PersonId, GetActorLocation(), bTurns, !DeathCause.IsEmpty() ? DeathCause : Hit.FromPhase == ETCPhase::Tangled ? FString(TEXT("was torn apart by a Tangled one")) : Hit.FromPhase != ETCPhase::Count ? FString(TEXT("was killed by a Trollge")) : FString(TEXT("has died")));
	OnRep_Dead();
	ForceNetUpdate();
}

void ATCNpc::OnRep_Dead()
{
	if (!bDead) return;
	Capsule->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (Sup) Sup->Fade();
	FallStep = 0;
	if (bFallen)
	{
		// lay there already
		GetWorldTimerManager().SetTimer(FallTimer, this, &ATCNpc::Fall, .05f, false);
		return;
	}
	if (UTCAnim* A = Anim())
	{
		A->In.bLeftHand = A->In.bAir = false;
		A->SetActivity(*FString::Printf(TEXT("Death_%d"), Look.Seed % 6), false, 1.f, .12f);
	}
	GetWorldTimerManager().SetTimer(FallTimer, this, &ATCNpc::Fall, .40f, false);
}

void ATCNpc::Fall()
{
	const bool bDone = FallStep == 0 ? TCFall::Start(Mesh, GetActorForwardVector() * -40.0 + FellFrom.GetSafeNormal2D() * 90.0) : (TCFall::Settle(Mesh), true);
	FallStep += bDone;
	if (FallStep < 2) GetWorldTimerManager().SetTimer(FallTimer, this, &ATCNpc::Fall, FallStep ? 5.f : .3f, false);
}

void ATCNpc::MulticastHurt_Implementation(FVector_NetQuantize At, uint8 Kind)
{
	if (UTCAnim* A = Anim()) if (!bDead) A->PlayShot(*FString::Printf(TEXT("Hit_%d"), FMath::RandRange(0, 2)));
	if (UTCFx* Fx = UTCFx::Get(this)) Fx->Impact(At, FVector::UpVector, ETCImpact::Flesh, 1.f);
}

// ------------------------------------------------------------------ legs
float ATCNpc::RunSpeed() const
{
	const ATCGameState* GS = ATCGameState::Get(this);
	return (Sup ? Sup->S.Speed : 1.f) * (Look.Role == ETCRole::Supersoldier ? 620.f : 470.f) * (GS && TC::IsCombatRole(Look.Role) && GS->HasTech(TEXT("sup_exo")) ? 1.25f : 1.f);
}

bool ATCNpc::MoveTo(const FVector& Goal, float Accept, float Speed)
{
	WantSpeed = Speed;
	const FVector P = GetActorLocation();
	if (FVector::DistSquaredXY(P, Goal) < Accept * Accept && FMath::Abs(P.Z - Goal.Z) < 160)
	{
		StopMove();
		return true;
	}
	const bool bSame = FVector::DistSquared(Goal, PathGoal) < FMath::Square(90.f);
	if ((bSame && (bPathing || Path.Num()) && PathAge < 6.f) || (bPathing && PathAge < 1.5f)) return false;
	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	const ANavigationData* Data0 = Nav ? Nav->GetDefaultNavDataInstance() : nullptr;
	PathGoal = Goal;
	PathAge = 0.f;
	if (!Data0) return false;
	FNavLocation A, B;
	const FVector E(120, 120, 160);
	const bool bA = Nav->ProjectPointToNavigation(P, A, E, Data0), bB = Nav->ProjectPointToNavigation(Goal, B, FVector(180, 180, 200), Data0);
	if (!bA || !bB)
	{
		// open country without a mesh: walk straight over the terrain
		Path = {P, Goal};
		PathI = 1;
		bPathing = false;
		++PathFails;
		return false;
	}
	FPathFindingQuery Q(this, *Data0, A.Location, B.Location);
	Q.SetAllowPartialPaths(true);
	bPathing = true;
	PathId = Nav->FindPathAsync(Data0->GetConfig(), Q, FNavPathQueryDelegate::CreateUObject(this, &ATCNpc::OnPath));
	return false;
}

void ATCNpc::OnPath(uint32 Id, ENavigationQueryResult::Type Result, FNavPathSharedPtr P)
{
	if (Id != PathId) return;
	bPathing = false;
	if (P.IsValid() && P->IsValid() && P->GetPathPoints().Num() > 1)
	{
		Path.Reset();
		for (const FNavPathPoint& Q : P->GetPathPoints()) Path.Add(Q.Location);
		PathI = 1;
		StuckTime = 0.f;
		PathFails = FVector::DistSquared(Path.Last(), PathGoal) > FMath::Square(260.f) ? PathFails + 1 : 0;
	}
	else
	{
		++PathFails;
		Path = {GetActorLocation(), PathGoal};
		PathI = 1;
	}
}

void ATCNpc::Face(float Yaw, float Dt, float Rate)
{
	FRotator R = GetActorRotation();
	R.Yaw = FMath::FixedTurn(R.Yaw, Yaw, Rate * Dt);
	SetActorRotation(R);
}

void ATCNpc::StepMove(float Dt)
{
	PathAge += Dt;
	const FVector P = GetActorLocation();
	if (!Path.IsValidIndex(PathI))
	{
		Vel = FMath::VInterpTo(Vel, FVector::ZeroVector, Dt, 10.f);
		if (Path.Num()) StopMove();
		return;
	}
	FVector T = Path[PathI];
	FVector D = T - P;
	D.Z = 0;
	double L = D.Size();
	const bool bLast = PathI == Path.Num() - 1;
	if (L < (bLast ? 14.0 : 42.0))
	{
		++PathI;
		if (bLast) StopMove();
		return;
	}
	D /= L;
	// give way to each other
	FVector Push = FVector::ZeroVector;
	if (Home)
	{
		int32 N = 0;
		for (const auto& A : Home->Actors)
		{
			const ATCNpc* O = A.Value.Get();
			if (!O || O == this || O->bAtSpot || O->bOnChair || O->bDead) continue;
			const FVector Q = P - O->GetActorLocation();
			const double S = Q.SizeSquared2D();
			if (S < 4900 && S > 1 && FMath::Abs(Q.Z) < 120)
			{
				Push += FVector(Q.X, Q.Y, 0) / FMath::Sqrt(S) * (1.0 - FMath::Sqrt(S) / 70.0);
				if (++N > 3) break;
			}
		}
	}
	const FVector Dir = (D + Push * .55).GetSafeNormal2D();
	const float Speed = bLast ? FMath::Min(WantSpeed, float(L) * 3.f + 60.f) : WantSpeed;
	Vel = FMath::VInterpTo(Vel, Dir * Speed, Dt, 7.f);
	FVector N = P + (Vel * Dt).GetClampedToMaxSize2D(L);                // never past the corner, however long the step
	const UTCTerrain* Ter = UTCTerrain::Get(this);
	FHitResult H;
	FCollisionQueryParams QP(SCENE_QUERY_STAT(NpcFloor), false, this);
	if (GetWorld()->LineTraceSingleByChannel(H, N + FVector(0, 0, 95), N - FVector(0, 0, 190), ECC_GameTraceChannel2, QP) && H.ImpactNormal.Z > .5f && !H.bStartPenetrating) N.Z = FMath::FInterpTo(P.Z, H.ImpactPoint.Z, Dt, 22.f);
	// pushed into a wall by somebody: a wall is no floor, or they would climb up inside it
	else if (H.bStartPenetrating) N.Z = Home && Home->IsInside(P, 60.f) ? FMath::FInterpTo(P.Z, Home->GetActorLocation().Z + Home->FloorAt(P.Z) * double(TC::Storey), Dt, 9.f) : P.Z;
	else if (Ter) N.Z = FMath::Max(Ter->Height(N.X, N.Y), float(P.Z) - 600.f * Dt);
	SetActorLocation(N);
	if (!bAiming) Face(Vel.Rotation().Yaw, Dt, 420.f);
	// stuck?
	if (FVector::DistSquared2D(N, LastP) < FMath::Square(WantSpeed * Dt * .25f)) StuckTime += Dt;
	else StuckTime = FMath::Max(0.f, StuckTime - Dt);
	LastP = P;
	if (RopeTight > 0.f)
	{
		// straining against the rope does not help: give up for a while, and say so
		RopeHeld += Dt;
		StuckTime = 0.f;
		if (RopeHeld > 2.4f)
		{
			RopeHeld = 0.f;
			ThinkIn = TC::Rnd(4.f, 8.f);
			if (Spot != INDEX_NONE) LeaveSpot();
			StopMove();
			if (RopeTalk <= 0.f)
			{
				static const TCHAR* Lines[] = {TEXT("Director, the rope ends here."), TEXT("I would love to work, but I am tied up. Literally."), TEXT("Could somebody untie me, please?"), TEXT("Is this one of those team-building exercises?"), TEXT("This knot is excellent. Unfortunately."), TEXT("I had plans today. They were further away than this.")};
				RopeTalk = TC::Rnd(20.f, 45.f);
				Say(Lines[FMath::RandRange(0, UE_ARRAY_COUNT(Lines) - 1)], 4.f);
			}
		}
	}
	if (StuckTime > 1.6f || PathAge > 45.f)
	{
		StuckTime = 0.f;
		++PathFails;
		StopMove();
	}
}

// ------------------------------------------------------------------ mind
bool ATCNpc::GoToSpot(ETCTask T, TFunctionRef<bool(const FTCSpotDef&)> Filter, float Stay)
{
	if (!Home) return false;
	const int32 S = Home->FindSpot(Filter, GetActorLocation(), 900.f);
	if (S == INDEX_NONE || !Home->Claim(S, this)) return false;
	LeaveSpot();
	Home->Claim(S, this);
	Spot = S;
	SpotSerial = Home->PlanSerial;
	SpotTask = T;
	StayLeft = Stay;
	bAtSpot = false;
	Travel = 0.f;
	Task = T;
	MoveTo(Home->ToWorld(Home->Spots[S].Entry), 30.f, 150.f + (Look.Seed % 50));
	return true;
}

void ATCNpc::LeaveSpot()
{
	if (Spot != INDEX_NONE && Home)
	{
		if (SpotSerial == Home->PlanSerial)
		{
			if (bAtSpot && Home->Spots.IsValidIndex(Spot) && !bDead) SetActorLocation(Home->ToWorld(Home->Spots[Spot].Entry));
			Home->Release(Spot, this);
		}
	}
	if (bOnChair && !bDead) SetActorLocation(ChairFrom);
	bChair = bOnChair = false;
	Spot = INDEX_NONE;
	bAtSpot = false;
	if (!bDead) Activity = NAME_None;
}

void ATCNpc::Needs(float Dt, FTCPerson& P)
{
	const ATCGameState* GS = ATCGameState::Get(this);
	const float H = Dt * GS->HoursPerSecond();
	if (P.bTroll)
	{
		// he never eats, and nobody wonders about it
		P.Food = P.Water = P.Energy = P.Sanity = P.Health = 100.f;
		HealthPct = SanityPct = 100;
		return;
	}
	if (Sup && Sup->S.Has(ETCMod::Metabolism)) { P.Food = P.Water = P.Energy = 100.f; P.Sanity = FMath::Max(P.Sanity, 85.f); }
	const bool bSleep = bAtSpot && SpotTask == ETCTask::Sleep;
	P.Food = FMath::Max(0.f, P.Food - (bSleep ? 1.6f : 3.6f) * H * (GS->HasTech(TEXT("life_rations")) ? .8f : 1.f));
	P.Water = FMath::Max(0.f, P.Water - (bSleep ? 2.f : 4.4f) * H);
	// nobody starves next to a full pantry: a cold ration in the hallway
	if ((P.Food < 9.f || P.Water < 9.f) && Home)
	{
		FTCStock& St = Home->Stock;
		if (P.Food < 9.f && St[ETCRes::Food] >= 1.f) { St[ETCRes::Food] -= 1.f; P.Food += 34.f; P.Sanity = FMath::Max(0.f, P.Sanity - 2.f); }
		if (P.Water < 9.f && St[ETCRes::Water] >= 1.f) { St[ETCRes::Water] -= 1.f; P.Water += 34.f; }
	}
	P.Energy = FMath::Clamp(P.Energy + (bSleep ? 13.f : -4.6f) * H, 0.f, 100.f);
	float San = bSleep ? 1.3f : -.35f;
	if (GS->IsNight() && !Home->IsInside(GetActorLocation(), 0.f)) San -= 1.2f;
	if (GS->Weather == ETCWeather::InkRain) San -= .8f;
	if (Home->bAlarm) San -= TC::IsCombatRole(P.Role) ? .5f : 2.f;
	if (P.Food < 20 || P.Water < 20) San -= 2.f;
	P.Sanity = FMath::Clamp(P.Sanity + San * H, 0.f, 100.f);
	if (P.Food <= 0.f || P.Water <= 0.f)
	{
		P.Health -= (P.Water <= 0.f ? 7.f : 3.f) * H;
		if (P.Health <= 0.f)
		{
			FTCHit Hit;
			DeathCause = P.Water <= 0.f ? TEXT("died of thirst") : TEXT("starved");
			Die(Hit);
			return;
		}
	}
	RegenWait -= Dt;
	if (RegenWait <= 0.f && P.Health < 100.f)
	{
		float R = P.Food > 30 ? .8f : 0.f;                                 // per hour
		if (GS->HasTech(TEXT("life_nano"))) R += 14.f;
		if (TC::IsCombatRole(P.Role) && GS->HasTech(TEXT("sup_serum"))) R += 90.f;
		P.Health = FMath::Min(100.f, P.Health + R * H);
	}
	const uint8 Hp = uint8(FMath::Clamp(P.Health, 0.f, 100.f)), Sn = uint8(P.Sanity);
	if (HealthPct != Hp) HealthPct = Hp;
	if (SanityPct != Sn) SanityPct = Sn;
}

/** What being at the current place does. */
void ATCNpc::DoSpot(float Dt, FTCPerson& P)
{
	const ATCGameState* GS = ATCGameState::Get(this);
	const float H = Dt * GS->HoursPerSecond();
	StayLeft -= H;
	const FTCSpotDef& S = Home->Spots[Spot];
	switch (SpotTask)
	{
	case ETCTask::Work:
	{
		const float Eff = (P.bTroll ? 3.f : 1.f) * (P.Drive > 0.f ? 1.2f : 1.f) * (.55f + P.Skill * .9f) * FMath::GetMappedRangeValueClamped(FVector2f(10, 60), FVector2f(.35f, 1.f), P.Sanity) * FMath::GetMappedRangeValueClamped(FVector2f(0, 30), FVector2f(.4f, 1.f), P.Energy);
		if (P.Role == ETCRole::Engineer && S.Type == ETCSpot::Bench)
		{
			const FTCRoom* R = Home->Rooms.FindByPredicate([&](const FTCRoom& Q) { return Q.Id == S.Room; });
			if (R && R->Built < 1.f) Home->BuildWork += H * Eff * 1.6f;
			else Home->Work[int32(P.Role)] += H * Eff;
		}
		else Home->Work[int32(P.Role)] += H * Eff;
		P.Skill = FMath::Min(1.f, P.Skill + .0045f * H);
		if (P.Role == ETCRole::Doctor || P.Role == ETCRole::Counselor)
		{
			// help whoever lies or sits close by
			for (const auto& A : Home->Actors)
			{
				ATCNpc* O = A.Value.Get();
				if (!O || O == this || !O->bAtSpot || FVector::DistSquared(O->GetActorLocation(), GetActorLocation()) > FMath::Square(1500.f)) continue;
				FTCPerson* Q = O->Data();
				if (!Q) continue;
				if (P.Role == ETCRole::Doctor && O->SpotTask == ETCTask::Heal && Q->Health < 100 && Home->Stock[ETCRes::Medicine] > 0)
				{
					Q->Health = FMath::Min(100.f, Q->Health + 34.f * Eff * H * (GS->HasTech(TEXT("life_triage")) ? 1.4f : 1.f));
					Home->Stock[ETCRes::Medicine] = FMath::Max(0.f, Home->Stock[ETCRes::Medicine] - 1.1f * H);
					break;
				}
				if (P.Role == ETCRole::Counselor) Q->Sanity = FMath::Min(100.f, Q->Sanity + 9.f * Eff * H * (GS->HasTech(TEXT("life_therapy")) ? 2.f : 1.f));
			}
		}
		break;
	}
	case ETCTask::Eat:
		if (Home->Stock[ETCRes::Food] > 0) P.Food = FMath::Min(100.f, P.Food + 130.f * H);
		if (Home->Stock[ETCRes::Water] > 0) P.Water = FMath::Min(100.f, P.Water + 150.f * H);
		P.Sanity = FMath::Min(100.f, P.Sanity + 3.f * H);
		if (P.Food > 96 && P.Water > 96) StayLeft = 0.f;
		break;
	case ETCTask::Heal:
		P.Health = FMath::Min(100.f, P.Health + 5.f * H);
		if (P.Health > 92) StayLeft = 0.f;
		break;
	case ETCTask::Relax: P.Sanity = FMath::Min(100.f, P.Sanity + (S.Type == ETCSpot::Client ? 7.f : 5.f) * H); break;
	case ETCTask::Sleep: if (P.Energy > 97 && !ShouldSleep(P.Id, P.Role, GS->HourOfDay())) StayLeft = 0.f; break;
	default: break;
	}
}

void ATCNpc::PlanRoutine()
{
	FTCPerson* P = Data();
	if (!P) return;
	const ATCGameState* GS = ATCGameState::Get(this);
	const float H = GS->HourOfDay();
	bPlanned = true;
	const ETCRole R = P->Role;
	if (P->Lab)
	{
		const bool bThere = P->Lab == 2;
		if (Home->LabActor.IsValid() && GoToSpot(ETCTask::Lab, [](const FTCSpotDef& S) { return S.Type == ETCSpot::Subject; }, 1e6f))
		{
			const FTCSpotDef& S = Home->Spots[Spot];
			// the office was rebuilt around him, or the world was just loaded
			if (bThere) { StopMove(); bAtSpot = true; SetActorLocationAndRotation(Home->ToWorld(S.P), FRotator(0, S.Yaw, 0)); Activity = S.Anim; Home->LabActor->Arrived(this); }
			else WantSpeed = 240.f;
			return;
		}
		QuitLab();
		Say(TEXT("I can't get into that lab. Maybe that's for the best."), 4.f);
	}
	const bool bTireless = P->bTroll || (Sup && Sup->S.Has(ETCMod::Metabolism));
	const bool bOff = GS->Hours < P->OffUntil;                           // a day off, granted by a Director
	if (P->Health < 48 && GoToSpot(ETCTask::Heal, [](const FTCSpotDef& S) { return S.Type == ETCSpot::Patient; }, 12.f)) return;
	const bool bCanEat = Home->Stock[ETCRes::Food] > 0 || Home->Stock[ETCRes::Water] > 0;
	const bool bMeal = (H > 6.4f && H < 8.6f) || (H > 11.8f && H < 13.6f) || (H > 18.f && H < 20.5f);
	if (bCanEat && (P->Food < 34 || P->Water < 34 || (bMeal && P->Food < 78)) && GoToSpot(ETCTask::Eat, [](const FTCSpotDef& S) { return S.Type == ETCSpot::Eat; }, .7f)) return;
	if (!bTireless && (ShouldSleep(P->Id, R, H) || P->Energy < 9 || (bOff && P->Energy < 60)) && GoToSpot(ETCTask::Sleep, [&](const FTCSpotDef& S) { return S.Type == ETCSpot::Bed && (TC::IsCombatRole(R) ? true : S.RoomType != ETCRoom::Barracks); }, 7.5f)) return;
	if (P->Sanity < 34 && GoToSpot(ETCTask::Relax, [](const FTCSpotDef& S) { return S.Type == ETCSpot::Client || S.Type == ETCSpot::Relax; }, 2.f)) return;
	if (!bOff && (bTireless || ShouldWork(P->Id, R, H) || P->OrderRoom != ETCRoom::None))
	{
		const ETCRoom Only = P->OrderRoom;
		auto Job = [&](TFunctionRef<bool(const FTCSpotDef&)> F, float Stay) { return GoToSpot(ETCTask::Work, [&](const FTCSpotDef& S) { return (Only == ETCRoom::None || S.RoomType == Only) && F(S); }, Stay); };
		bool b = false;
		switch (R)
		{
		case ETCRole::Researcher: b = Job([](const FTCSpotDef& S) { return S.Type == ETCSpot::Lab; }, TC::Rnd(1.f, 3.f)); break;
		case ETCRole::Doctor: b = Job([](const FTCSpotDef& S) { return S.Type == ETCSpot::Treat; }, TC::Rnd(.6f, 1.6f)); break;
		case ETCRole::Manager: b = Job([](const FTCSpotDef& S) { return (S.Type == ETCSpot::Desk && S.RoomType != ETCRoom::Meeting) || (S.Type == ETCSpot::Console && S.RoomType == ETCRoom::Command); }, TC::Rnd(1.f, 3.f)); break;
		case ETCRole::MilitaryDirector: b = Job([](const FTCSpotDef& S) { return S.Type == ETCSpot::Command; }, TC::Rnd(.8f, 2.f)); break;
		case ETCRole::Guard: b = FMath::FRand() < .55f && Job([](const FTCSpotDef& S) { return S.Type == ETCSpot::Post; }, TC::Rnd(1.f, 2.5f)); break;
		case ETCRole::Soldier: case ETCRole::Supersoldier: b = FMath::FRand() < .4f && Job([](const FTCSpotDef& S) { return S.Type == ETCSpot::Train || S.Type == ETCSpot::Post; }, TC::Rnd(.5f, 1.4f)); break;
		case ETCRole::Engineer:
			b = Job([&](const FTCSpotDef& S) { if (S.Type != ETCSpot::Bench) return false; const FTCRoom* Q = Home->Rooms.FindByPredicate([&](const FTCRoom& X) { return X.Id == S.Room; }); return Q && Q->Built < 1.f; }, TC::Rnd(1.f, 2.5f)) || Job([](const FTCSpotDef& S) { return S.Type == ETCSpot::Bench; }, TC::Rnd(1.f, 2.5f));
			break;
		case ETCRole::Farmer: b = Job([](const FTCSpotDef& S) { return S.Type == ETCSpot::Grow; }, TC::Rnd(.7f, 1.8f)); break;
		case ETCRole::Cook: b = Job([](const FTCSpotDef& S) { return S.Type == ETCSpot::Cook; }, TC::Rnd(1.f, 2.f)); break;
		case ETCRole::RadioOperator: b = Job([](const FTCSpotDef& S) { return S.Type == ETCSpot::Console && S.RoomType == ETCRoom::Radio; }, TC::Rnd(1.f, 3.f)); break;
		case ETCRole::Counselor: b = Job([](const FTCSpotDef& S) { return S.Type == ETCSpot::Counsel; }, TC::Rnd(1.f, 2.5f)); break;
		default: b = Job([](const FTCSpotDef& S) { return S.Type == ETCSpot::Desk || S.Type == ETCSpot::Stand || (S.Type == ETCSpot::Console && S.RoomType == ETCRoom::Lobby); }, TC::Rnd(.6f, 1.6f)); break;
		}
		if (b) return;
		if (TC::IsCombatRole(R))
		{
			// walk a round: corridors, entrances, roof
			FVector G;
			const float K = FMath::FRand();
			const FIntRect& B = Home->Plan.Bounds;
			if (K < .35f) G = Home->ToWorld(FVector(TC::Rnd(B.Min.X * 400 + 200, B.Max.X * 400 - 200), TC::Rnd(B.Min.Y * 400 + 200, B.Max.Y * 400 - 200), Home->Plan.RoofZ));
			else if (K < .6f && Home->Plan.Entrances.Num()) G = Home->ToWorld(Home->Plan.Entrances[0] + FVector(TC::Rnd(-1600, 1600), TC::Rnd(100, 1200), 0));
			else G = Home->HallPoint(FMath::RandRange(0, Home->Plan.Highest));
			Task = ETCTask::Patrol;
			StayLeft = TC::Rnd(.15f, .5f);
			MoveTo(G, 90.f, 165.f);
			return;
		}
	}
	if (FMath::FRand() < .72f && GoToSpot(ETCTask::Relax, [](const FTCSpotDef& S) { return S.Type == ETCSpot::Relax || S.Type == ETCSpot::Stand || (S.Type == ETCSpot::Desk && S.RoomType == ETCRoom::Meeting); }, TC::Rnd(.5f, 1.5f))) return;
	Task = ETCTask::Wander;
	StayLeft = TC::Rnd(.1f, .4f);
	MoveTo(Home->HallPoint(FMath::RandRange(0, Home->Plan.Highest)), 90.f, 130.f);
}

bool ATCNpc::Combat(float Dt, FTCPerson& P)
{
	ATCGameState* GS = ATCGameState::Get(this);
	ATCTrollgeManager* TM = GS->Trolls;
	const FTCWeaponDef* W = Look.bTroll ? nullptr : TCCat::Weapon(Look.Weapon);
	if (!W || !TM) return false;
	const bool bCrouched = false;
	SeeWait -= Dt;
	ShotWait -= Dt;
	const FVector Eye = GetActorLocation() + FVector(0, 0, bCrouched ? 110 : 150);
	const bool bHawk = Sup && Sup->S.Has(ETCMod::Hawk);
	const float Range = FMath::Min(W->Range * (bHawk ? 160.f : 100.f), P.Role == ETCRole::Supersoldier ? (bHawk ? 17000.f : 11000.f) : P.Role == ETCRole::Soldier ? 9000.f : 6000.f);
	if (SeeWait <= 0.f)
	{
		SeeWait = TC::Rnd(.28f, .5f);
		FVector At;
		FoeId = TM->PickFoe(Eye, Range, FoeId, LookFrom, 4, [&](int32 I) { return FVector::Dist(FVector(TM->Trolls[I].P), Eye); }, [&](int32 I) { return TM->ClearShot(Eye, I, At, this, Vehicle); });
		bFoeSeen = FoeId != 0;
	}
	const int32 I = FoeId ? TM->IndexOf(FoeId) : INDEX_NONE;
	const FTCTroll* T = TM->At(I);
	if (!T || !bFoeSeen || T->Hp <= 0 || !ATCTrollgeManager::IsHostile(T->Phase))
	{
		if (bAiming) bAiming = false;
		return false;
	}
	if (!bAiming)
	{
		bAiming = true;
		if (FMath::FRand() < .16f)
		{
			static const TCHAR* L[] = {TEXT("Contact!"), TEXT("Trollge, dead ahead!"), TEXT("Open fire!"), TEXT("Eyes on target!")};
			Say(L[FMath::RandRange(0, 3)], 2.f);
		}
	}
	FVector Aim = TM->AimPoint(I);
	FVector D = Aim - Eye;
	Face(D.Rotation().Yaw, Dt, 540.f);
	NetMove.Pitch = uint8(FMath::Clamp(128.f + D.Rotation().Pitch * 1.4f, 0.f, 255.f));
	if (ShotWait <= 0.f && FMath::Abs(FRotator::NormalizeAxis(D.Rotation().Yaw - GetActorRotation().Yaw)) < 14.f)
	{
		// the last look is up to half a second old: nobody fires at a wall because somebody ran behind it
		if (!TM->ClearShot(Eye, I, Aim, this, Vehicle))
		{
			bFoeSeen = false;
			SeeWait = 0.f;
			return true;
		}
		D = Aim - Eye;
		const bool bVet = GS->HasTech(TEXT("sup_training"));
		const bool bDry = Home && Home->Stock[ETCRes::Ammo] <= 0.f && Home->IsHQ();
		if (W->Kind != ETCWeaponKind::Hitscan) { if (bDry) ShotWait = 1.5f; FireHeavy(*W, P, I, Eye, Aim); return true; }
		if (Burst <= 0) Burst = W->bAuto ? FMath::RandRange(4, P.Role == ETCRole::Supersoldier ? 26 : 8) : FMath::RandRange(1, 3);
		const int32 Rounds = W->Rpm > 900 ? 3 : 1;
		Burst -= Rounds;
		ShotWait = 60.f / W->Rpm * Rounds * (W->bAuto ? 1.f : 1.7f) + (Burst <= 0 ? TC::Rnd(.35f, 1.f) * (bVet ? .7f : 1.f) * (bDry ? 3.f : 1.f) : 0.f);
		const float Dist = D.Size();
		float Hit = FMath::Clamp(.42f + P.Skill * .45f + (bVet ? .08f : 0.f) - Dist / (Range * 2.2f) + (T->Phase == ETCPhase::Tangled ? .3f : 0.f) + (bHawk ? .3f : 0.f), .08f, .97f);
		TArray<FVector_NetQuantize> Ends;
		float Dmg = 0.f;
		bool bHead = false;
		for (int32 k = 0; k < Rounds * FMath::Max(1, W->Pellets / 3); ++k)
		{
			const bool b = FMath::FRand() < Hit;
			Ends.Add(b ? Aim : Eye + (D.GetSafeNormal() + FMath::VRand() * .035f).GetSafeNormal() * Dist * 1.25f);
			if (b)
			{
				Dmg += W->Damage * (W->Pellets > 1 ? 3 : 1);
				bHead |= FMath::FRand() < .08f + P.Skill * .16f;
			}
		}
		if (TM->bTally)
		{
			// tests: is there really nothing between the shooter and the target at this moment?
			FHitResult X;
			FCollisionQueryParams Qx(SCENE_QUERY_STAT(NpcTally), false, this);
			if (Vehicle) Qx.AddIgnoredActor(Vehicle);
			const FVector Mz = Eye;
			FString By = TEXT("clear");
			if (GetWorld()->LineTraceSingleByChannel(X, Mz, Aim, TC::Shot, Qx)) By = X.GetComponent() && Cast<UStaticMeshComponent>(X.GetComponent()) ? TEXT("through ") + GetNameSafe(Cast<UStaticMeshComponent>(X.GetComponent())->GetStaticMesh()) : TEXT("through ") + GetNameSafe(X.GetActor());
			else if (GetWorld()->LineTraceSingleByChannel(X, Mz, Aim, ECC_GameTraceChannel2, Qx)) By = TEXT("through a window pane");
			const FVector TP(T->P);
			TM->Tally.FindOrAdd(FString::Printf(TEXT("~shots from %s at one %s, %s"), Home && Home->IsInside(GetActorLocation(), 0.f) ? TEXT("inside") : GetActorLocation().Z - Home->GetActorLocation().Z > 700 ? TEXT("the roof") : TEXT("outside"), Home && Home->IsInside(TP, 0.f) ? TEXT("inside") : TP.Z - Home->GetActorLocation().Z > 700 ? TEXT("on the roof") : TEXT("outside"), *By)) += 1.f;
			if (Home && Home->IsInside(GetActorLocation(), 0.f) && !Home->IsInside(TP, 0.f) && FMath::FRand() < .12f)
			{
				const FVector A = Home->ToLocal(Eye), B = Home->ToLocal(Aim);
				UE_LOG(LogTC, Display, TEXT("TCTEST    from inside out: %s %.0f %.0f %.0f -> %.0f %.0f %.0f"), *PersonName, A.X, A.Y, A.Z, B.X, B.Y, B.Z);
			}
		}
		if (Dmg > 0.f)
		{
			Dmg *= (bVet ? 1.2f : 1.f) * (GS->HasTech(TEXT("wpn_ap")) ? 1.25f : 1.f) * (P.Role == ETCRole::Supersoldier ? (GS->HasTech(TEXT("sup_titan")) ? 3.2f : 2.f) : 1.f) * (Home && Home->IsHQ() ? 1.f + .25f * TCDuty::Focus(this, ETCTheme::Defense) : 1.f);
			const int32 KillsWas = GS->Kills;
			TM->Damage(I, Dmg, Eye, this, bHead ? TCDmg_Head : 0);
			if (GS->Kills > KillsWas)
			{
				++P.Kills;
				P.Skill = FMath::Min(1.f, P.Skill + .012f);
				FoeId = 0;
				SeeWait = 0.f;
			}
		}
		if (Home && Home->IsHQ()) Home->Stock[ETCRes::Ammo] = FMath::Max(0.f, Home->Stock[ETCRes::Ammo] - Rounds * .12f * W->AmmoCost);
		MulticastShoot(Ends);
		GS->Trolls->AlertArea(Eye, 2600.f, this);
	}
	return true;
}

void ATCNpc::MulticastShoot_Implementation(const TArray<FVector_NetQuantize>& Ends)
{
	const FTCWeaponDef* W = TCCat::Weapon(Look.Weapon);
	UTCFx* Fx = UTCFx::Get(this);
	if (!W || !Fx || Ends.Num() == 0) return;
	const FVector M = Gun->DoesSocketExist(TEXT("Muzzle")) ? Gun->GetSocketLocation(TEXT("Muzzle")) : GetActorLocation() + FVector(0, 0, 145) + GetActorForwardVector() * 60;
	const FVector Dir = (FVector(Ends[0]) - M).GetSafeNormal();
	if (W->Kind == ETCWeaponKind::Flame)
	{
		for (int32 i = 0; i < 5; ++i) Fx->Flame(M, (Dir + FMath::VRand() * .10f) * TC::Rnd(1200.f, 1900.f));
		if (FMath::FRand() < .35f) Fx->PlayAt(W->Sound, M, .5f, TC::Rnd(.95f, 1.05f), 4000.f);
		return;
	}
	Fx->Muzzle(M, Dir, W->Kind == ETCWeaponKind::Hitscan ? .8f : 1.8f, W->Tracer);
	if (W->Kind == ETCWeaponKind::Beam) Fx->Beam(M, Ends[0], W->Tracer * 4.f, 12.f, .4f);
	else if (W->Kind == ETCWeaponKind::Hitscan) for (const FVector_NetQuantize& E : Ends) Fx->Tracer(M, E, W->Tracer, 1.6f);
	Fx->PlayAt(W->Sound, M, .75f, TC::Rnd(.94f, 1.06f), 9000.f);
	if (UTCAnim* A = Anim())
	{
		A->Kick(.55f);
		A->PlayShot(W->bPistolPose ? TEXT("Pistol_Fire") : TEXT("Rifle_Fire"), true, 1.4f, .04f);
	}
}

void ATCNpc::Think(float Dt)
{
	FTCPerson* P = Data();
	if (!P || !Home) return;
	ATCGameState* GS = ATCGameState::Get(this);
	const FVector At = GetActorLocation();
	const bool bArmed = TC::IsCombatRole(P->Role);
	if (P->Lab && (P->Squad || P->Order != ETCTask::Idle)) QuitLab();

	// ---- talking to a Director
	if (TalkTo.IsValid())
	{
		if (FVector::DistSquared(TalkTo->GetActorLocation(), At) > FMath::Square(600.f)) EndTalk();
		else
		{
			if (!bAtSpot && !bOnChair) Activity = SanityPct < 35 ? TEXT("CrossArms") : TEXT("Talk");
			return;
		}
	}
	// ---- squad duty
	if (P->Squad && P->Order != ETCTask::Board)
	{
		FTCSquad* S = GS->Squad(P->Squad);
		if (!S) { P->Squad = SquadId = 0; Replan(); }
		else
		{
			if (Spot != INDEX_NONE) LeaveSpot();
			SquadId = P->Squad;
			Task = bAiming ? ETCTask::Fight : ETCTask::Squad;
			FVector G = UTCCommand::SlotPos(this, *S, Slot, S->Count);
			// the leader waits in a vehicle: climb in
			if (const ATCCharacter* Lead = S->Order == ETCSquadOrder::Follow ? Cast<ATCCharacter>(S->Leader) : nullptr)
			{
				ATCVehicle* V = Lead->Vehicle;
				if (V && V->Hp > 0.f && V->Speed() < 350.f && V->FreeSeat(false) != INDEX_NONE && FVector::DistSquared(V->GetActorLocation(), At) < FMath::Square(9000.f))
				{
					Activity = NAME_None;
					if (FVector::Dist2D(V->GetActorLocation(), At) < 430.f + V->TCRadius()) { V->Enter(this, V->FreeSeat(false)); return; }
					MoveTo(V->GetActorLocation(), 220.f, RunSpeed());
					return;
				}
			}
			if (S->Order == ETCSquadOrder::Charge && FoeId)
			{
				const int32 I = GS->Trolls->IndexOf(FoeId);
				if (const FTCTroll* T = GS->Trolls->At(I)) if (FVector::DistSquared(FVector(T->P), At) > FMath::Square(900.f)) G = FVector(T->P);
			}
			const float D = FVector::Dist2D(G, At);
			const float Tol = S->Order == ETCSquadOrder::Follow ? 90.f : 45.f;
			if (D > Tol && !(bAiming && S->Order == ETCSquadOrder::AttackMove))
			{
				Activity = NAME_None;
				if (PathFails > 3 && D > 1500.f && !bAiming && !Tied()) { PathFails = 0; SetActorLocation(UTCTerrain::Get(this)->Ground(G.X, G.Y)); }
				MoveTo(G, Tol * .6f, D > 420.f || S->Order == ETCSquadOrder::Charge ? RunSpeed() : D > 170 ? 300.f : 170.f);
			}
			else
			{
				StopMove();
				if (!bAiming) Post = FVector(S->Yaw, 0, 0), bHasPost = true;
				Activity = NAME_None;
			}
			return;
		}
	}
	// ---- fear
	if (!bArmed && !P->Lab && GS->Trolls)
	{
		const int32 I = GS->Trolls->Nearest(At, 1900.f, true);
		if (I != INDEX_NONE && FMath::Abs(GS->Trolls->Trolls[I].P.Z - At.Z) < 330.f) FearLeft = FMath::Max(FearLeft, 6.f);
		if (FearLeft > 0.f)
		{
			if (Task != ETCTask::Flee || Arrived())
			{
				LeaveSpot();
				Task = ETCTask::Flee;
				if (!GoToSpot(ETCTask::Flee, [&](const FTCSpotDef& S) { return S.Type == ETCSpot::Shelter; }, .5f))
				{
					const FVector Away = I != INDEX_NONE ? (At - FVector(GS->Trolls->Trolls[I].P)).GetSafeNormal2D() : FVector(FMath::VRand().GetSafeNormal2D());
					MoveTo(At + Away * 1500.f, 80.f, RunSpeed());
				}
			}
			WantSpeed = RunSpeed();
			return;
		}
	}
	if (Home->bAlarm && !bArmed && !P->Lab && Task != ETCTask::Flee && P->Order == ETCTask::Idle && P->Role != ETCRole::Doctor && P->Role != ETCRole::Engineer)
	{
		if (Spot == INDEX_NONE || SpotTask != ETCTask::Hold)
		{
			if (GoToSpot(ETCTask::Hold, [](const FTCSpotDef& S) { return S.Type == ETCSpot::Shelter; }, 1.2f)) { WantSpeed = 330.f; return; }
		}
		else { WantSpeed = 330.f; return; }
	}
	// ---- a problem only a Director can solve
	if (bAsks)
	{
		ATCCharacter* To = Asking.Get();
		if (!To || P->Squad || P->Order != ETCTask::Idle) EndVisit();
		else
		{
			if (Spot != INDEX_NONE) LeaveSpot();
			Task = ETCTask::Talk;
			// in front of the desk, or a few steps away
			const FVector Floor = To->GetActorLocation() - FVector(0, 0, 88);
			const FVector G = To->Sit.b ? Floor + FRotator(0, To->Sit.Yaw, 0).Vector() * 225.0 : Floor;
			const float D = FVector::Dist2D(G, At), Dz = FMath::Abs(G.Z - At.Z), Near = To->Sit.b ? 95.f : 200.f;
			if (D > Near + 25.f || Dz > 170.f) { Activity = NAME_None; MoveTo(G, Near * .8f, D > 1100.f || Dz > 170.f ? 330.f : 200.f); }
			else
			{
				StopMove();
				Regard = To->GetActorLocation();
				bRegard = true;
				Activity = SanityPct < 40 ? TEXT("CrossArms") : TEXT("Clipboard");
			}
			return;
		}
	}
	// ---- personal orders
	if (P->Order == ETCTask::Follow)
	{
		APawn* L = Leader.Get();
		if (!L) { P->Order = ETCTask::Idle; Replan(); return; }
		Task = ETCTask::Follow;
		const ATCCharacter* C = Cast<ATCCharacter>(L);
		if (C && C->Vehicle && !Vehicle)
		{
			if (FVector::DistSquared(C->Vehicle->GetActorLocation(), At) < FMath::Square(900.f) && C->Vehicle->FreeSeat(false) > 0) { C->Vehicle->Enter(this); return; }
		}
		const float D = FVector::Dist2D(L->GetActorLocation(), At);
		if (D > 260.f || FMath::Abs(L->GetActorLocation().Z - 90 - At.Z) > 200) MoveTo(L->GetActorLocation() - FVector(0, 0, 88) - L->GetActorForwardVector() * 150.f + L->GetActorRightVector() * ((PersonId % 5) - 2) * 85.f, 90.f, D > 600 ? RunSpeed() : 260.f);
		else StopMove();
		return;
	}
	if (P->Order == ETCTask::Hold || P->Order == ETCTask::Guard)
	{
		Task = P->Order;
		if (bChair)
		{
			// a chair at the table is kept for them, unless a Director was faster
			const double Off = FVector::Dist2D(P->OrderAt, At);
			const bool bLevel = FMath::Abs(P->OrderAt.Z - At.Z) < 150.0;
			if (bOnChair) { ActLeft -= .4f; if (ActLeft <= 0.f && !P->Squad) OrderFree(); return; }
			if (TCSeats::Taken(GetWorld(), ChairAt, false)) bChair = false;
			else if (bLevel && (Off < 60.0 || (Off < 220.0 && Arrived())))
			{
				StopMove();
				ChairFrom = At;
				bOnChair = true;
				SetActorLocationAndRotation(FVector(ChairAt.X, ChairAt.Y, At.Z), FRotator(0, ChairYaw, 0));
				Activity = ActClip;
				return;
			}
			else { MoveTo(P->OrderAt, 35.f, Off > 500.0 ? 330.f : 170.f); return; }
		}
		if (FVector::Dist2D(P->OrderAt, At) > 110.f) MoveTo(P->OrderAt, 60.f, FVector::Dist2D(P->OrderAt, At) > 900 ? 330.f : 180.f);
		else
		{
			StopMove();
			Activity = bAiming ? FName() : ActLeft > 0.f ? ActClip : FName(TEXT("AtEase"));
			if (ActLeft > 0.f) { ActLeft -= .4f; if (ActLeft <= 0.f && !P->Squad) OrderFree(); }
		}
		return;
	}
	if (P->Order == ETCTask::Board)
	{
		Task = ETCTask::Board;
		ATCVehicle* V = WantVehicle.Get();
		if (!V || V->Hp <= 0.f || Vehicle) { if (!Vehicle) OrderFree(); return; }
		const float D = FVector::Dist2D(V->GetActorLocation(), At);
		if (D < 420.f + V->TCRadius())
		{
			const int32 Seat0 = bWantDrive && !V->Seats[0] ? 0 : V->FreeSeat(false);
			if (Seat0 == INDEX_NONE) { Say(TEXT("No seat left."), 3.f); OrderFree(); return; }
			if (V->Enter(this, Seat0) && Seat0 == 0 && !WantGoal.IsNearlyZero()) V->AutoTo(WantGoal);
			return;
		}
		MoveTo(V->GetActorLocation(), 200.f, RunSpeed() * .8f);
		return;
	}
	if (P->Order == ETCTask::Patrol)
	{
		Task = ETCTask::Patrol;
		if (Arrived()) { const float A = FMath::FRand() * 6.283f; MoveTo(P->OrderAt + FVector(FMath::Cos(A), FMath::Sin(A), 0) * TC::Rnd(300, 1500), 80.f, 170.f); }
		return;
	}
	// ---- somebody nearby is in trouble, or something got inside
	RespondLeft -= .4f;
	if (P->Lab) RespondLeft = 0.f;
	if (bArmed && !bAiming && !P->Lab && Home->bIntruder && P->Health > 25) { RespondAt = Home->Intruder; RespondLeft = 3.f; }
	if (bArmed && RespondLeft > 0.f && P->Health > 25)
	{
		LeaveSpot();
		Task = ETCTask::Guard;
		if (!bAiming)
		{
			if (FVector::Dist2D(RespondAt, At) > 260.f || FMath::Abs(RespondAt.Z - At.Z) > 200.f) MoveTo(RespondAt, 180.f, RunSpeed());
			else StopMove();
		}
		return;
	}
	// ---- defenders man the roof and the doors
	if (Home->bAlarm && bArmed && !P->Lab && Home->Auto.bDefend)
	{
		if (!bAiming && (Task != ETCTask::Guard || Arrived()))
		{
			LeaveSpot();
			Task = ETCTask::Guard;
			const int32 I = GS->Trolls->Nearest(Home->GetActorLocation(), 14000.f, true);
			FVector Dir = I != INDEX_NONE ? (FVector(GS->Trolls->Trolls[I].P) - Home->GetActorLocation()).GetSafeNormal2D() : FVector(0, 1, 0);
			const FIntRect& B = Home->Plan.Bounds;
			FVector G;
			if (PersonId % 5 < 3)
			{
				const double Hx = (B.Max.X - B.Min.X) * 200 - 130, Hy = (B.Max.Y - B.Min.Y) * 200 - 130;
				const double K = FMath::Min(Hx / FMath::Max(.01, FMath::Abs(Dir.X)), Hy / FMath::Max(.01, FMath::Abs(Dir.Y)));
				const FVector C((B.Max.X + B.Min.X) * 200, (B.Max.Y + B.Min.Y) * 200, Home->Plan.RoofZ);
				FVector E = C + Dir * K;
				const FVector Side(-Dir.Y, Dir.X, 0);
				E += (FMath::Abs(Dir.X) * Hy > FMath::Abs(Dir.Y) * Hx ? FVector(0, 1, 0) : FVector(1, 0, 0)) * ((PersonId % 13) - 6) * 170.0;
				E.X = FMath::Clamp(E.X, C.X - Hx, C.X + Hx);
				E.Y = FMath::Clamp(E.Y, C.Y - Hy, C.Y + Hy);
				G = Home->ToWorld(E);
			}
			else G = Home->ToWorld((Home->Plan.Entrances.Num() ? Home->Plan.Entrances[PersonId % Home->Plan.Entrances.Num()] : FVector(0, 2000, 0)) + FVector(TC::Rnd(-350, 350), -760, 0));
			MoveTo(G, 60.f, RunSpeed() * .85f);
		}
		return;
	}
	// ---- repairs come before the routine
	if (P->Role == ETCRole::Doctor && P->Health > 35 && Home->IsHQ() && !Home->bAlarm)
	{
		// whoever still lies there after the fight, once nobody else is on the way
		ATCNpc* Best = nullptr;
		double BD = FMath::Square(15000.0);
		for (const TWeakObjectPtr<ATCNpc>& Q : GS->Npcs)
		{
			if (!Q.IsValid() || !Q->bFallen || Q->bDead || Q->CarriedBy || Q->Home != Home || Q->FellFor < 25.f) continue;
			const double D = FVector::DistSquared(Q->GetActorLocation(), At);
			if (D < BD) { BD = D; Best = Q.Get(); }
		}
		if (Best)
		{
			if (Task != ETCTask::Repair) { LeaveSpot(); Task = ETCTask::Repair; HelpT = 0.f; }
			if (BD < FMath::Square(150.0))
			{
				StopMove();
				Regard = Best->GetActorLocation();
				bRegard = true;
				Activity = TEXT("Treat");
				HelpT += .4f;
				if (HelpT > 6.f) { HelpT = 0.f; Best->GetUp(22.f); Best->Say(TEXT("I can walk. I think I can walk."), 3.5f); Replan(); }
			}
			else { Activity = NAME_None; MoveTo(Best->GetActorLocation(), 90.f, 380.f); }
			return;
		}
		if (Task == ETCTask::Repair) { Activity = NAME_None; Replan(); }
	}
	if (P->Role == ETCRole::Engineer && P->Health > 35)
	{
		const UTCDuty* Duty = Home->IsHQ() ? UTCDuty::Get(this) : nullptr;
		if (ATCTroubleSpot* X = Duty ? Duty->JobFor(this) : nullptr)
		{
			if (Task != ETCTask::Repair) { LeaveSpot(); Task = ETCTask::Repair; }
			if (FVector::Dist2D(X->Stand, At) < 120.f && FMath::Abs(X->Stand.Z - At.Z) < 170.f)
			{
				StopMove();
				Regard = X->Heart();
				bRegard = true;
				Activity = TEXT("Repair");
				X->Work(.4f / 55.f, nullptr);
			}
			else { Activity = NAME_None; MoveTo(X->Stand, 55.f, 400.f); }
			return;
		}
		FVector RAt;
		uint32 Edge;
		if (Home->FindRepair(RAt, Edge) && (PersonId % 2 == 0 || Home->Broken.Num() > 3))
		{
			if (Task != ETCTask::Repair) { LeaveSpot(); Task = ETCTask::Repair; }
			if (FVector::Dist2D(RAt, At) < 170.f)
			{
				StopMove();
				Activity = TEXT("Repair");
				Home->Repair(Edge, .5f);
			}
			else { Activity = NAME_None; MoveTo(RAt, 80.f, 260.f); }
			return;
		}
		if (Task == ETCTask::Repair) Replan();
	}
	// ---- the ordinary day
	if (Spot != INDEX_NONE && SpotSerial != Home->PlanSerial)
	{
		Spot = INDEX_NONE;
		bAtSpot = false;
		Activity = NAME_None;
		Replan();
	}
	if (Spot != INDEX_NONE)
	{
		const FTCSpotDef& S = Home->Spots[Spot];
		if (!bAtSpot)
		{
			const FVector E = Home->ToWorld(S.Entry);
			Travel += .4f;
			const double Off = FVector::Dist2D(E, At);
			const bool bLevel = FMath::Abs(E.Z - At.Z) < 150;
			// a Director took the chair in the meantime
			if (bLevel && Off < 280. && TCSeats::Taken(GetWorld(), Home->ToWorld(S.P), false)) { LeaveSpot(); Replan(); }
			else if (bLevel && (Off < 75. || (Off < 280. && Travel > 1.f && Arrived())))
			{
				StopMove();
				bAtSpot = true;
				SetActorLocationAndRotation(Home->ToWorld(S.P), FRotator(0, S.Yaw, 0));
				Activity = SpotTask == ETCTask::Hold && S.Type == ETCSpot::Shelter ? FName(P->Sanity < 45 ? TEXT("Cower") : TEXT("CrossArms")) : S.Anim;
				if (S.Type == ETCSpot::Subject)
				{
					P->Lab = 2;
					if (Home->LabActor.IsValid()) Home->LabActor->Arrived(this);
					static const TCHAR* L[] = {TEXT("So... this is it. Will it hurt?"), TEXT("Everyone behind the glass looks very interested."), TEXT("I always wanted to be taller."), TEXT("Do what you have to do, Director."), TEXT("Where did the last one go?")};
					if (!P->Mods) Say(L[FMath::RandRange(0, UE_ARRAY_COUNT(L) - 1)], 4.f);
				}
			}
			else if (Tied() && (PathFails > 3 || Travel > 75.f)) { LeaveSpot(); Replan(); }
			else if (PathFails > 3 || Travel > 75.f)
			{
				// no way through: appear there unless a Director is watching
				PathFails = 0;
				bool bSeen = false;
				for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It) if (It->Get() && It->Get()->GetPawn() && FVector::DistSquared(It->Get()->GetPawn()->GetActorLocation(), At) < FMath::Square(1800.f)) bSeen = true;
				Travel = 0.f;
				if (!bSeen) SetActorLocation(E);
				else { Home->SkipSpot(Spot); LeaveSpot(); Replan(); }
			}
			else MoveTo(E, 40.f, WantSpeed);
			return;
		}
		if (StayLeft <= 0.f || (SpotTask == ETCTask::Hold && !Home->bAlarm))
		{
			LeaveSpot();
			Replan();
		}
		return;
	}
	if (!bPlanned) { PlanRoutine(); return; }
	StayLeft -= .4f * GS->HoursPerSecond();
	if (Arrived() || PathFails > 3)
	{
		PathFails = 0;
		if (StayLeft <= 0.f) Replan();
		else if (Activity.IsNone() && Task != ETCTask::Wander) Activity = TEXT("AtEase");
	}
	else if (Activity == TEXT("AtEase")) Activity = NAME_None;
}

// ------------------------------------------------------------------ frame
double GTCPeopleSeconds = 0.0;

void ATCNpc::Ease(float Dt)
{
	const UTCSettings& S = UTCSettings::Get();
	EaseWait -= Dt;
	if (EaseWait > 0.f && EaseNow <= 0.f) return;                       // whoever runs slowly looks every time whether that is still all right
	EaseWait = .4f + .2f * FMath::FRand();
	const bool bAny = S.bCalmCrowd || S.bFewBodies;
	if (!bAny && EaseNow <= 0.f && !bFewNow && bShade) return;
	double D2 = 1e18, Mine = 1e18;
	FVector Cam = FVector::ZeroVector;
	const AActor* Eyes = nullptr;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PC = It->Get();
		if (!PC) continue;
		const double Q = PC->GetPawn() ? FVector::DistSquared(PC->GetPawn()->GetActorLocation(), GetActorLocation()) : 1e18;
		D2 = FMath::Min(D2, Q);
		if (PC->IsLocalController())
		{
			Cam = PC->PlayerCameraManager ? PC->PlayerCameraManager->GetCameraLocation() : PC->GetPawn() ? PC->GetPawn()->GetActorLocation() : Cam;
			Mine = FVector::DistSquared(Cam, GetActorLocation());
			Eyes = PC->GetPawn();
		}
	}
	D2 = FMath::Min(D2, Mine);
	// ---- thinking and walking
	float Want = 0.f;
	EaseWhy = bDead ? TEXT('D') : bFallen || CarriedBy ? TEXT('F') : Vehicle ? TEXT('V') : bLimp ? TEXT('L') : Sup ? TEXT('U') : TalkTo.IsValid() ? TEXT('T') : SquadId ? TEXT('Q') : bAsks ? TEXT('A') : bAiming || IsBusyFighting() || (Home && Home->bAlarm && TCCat::Weapon(Look.Weapon)) ? TEXT('B') : D2 <= FMath::Square(500.0) ? TEXT('N') : TEXT('S');
	const bool bBusy = bDead || bFallen || CarriedBy || Vehicle || bLimp || Sup || RopeTight > 0.f || TalkTo.IsValid() || SquadId || bAsks || bAiming || IsBusyFighting()
		|| (Home && Home->bAlarm && TCCat::Weapon(Look.Weapon));          // whoever has to defend the place reacts at once
	if (S.bCalmCrowd && !bBusy && D2 > FMath::Square(500.0))
	{
		// on the screen, that is: a shadow behind a wall does not count
		const float Then = GetWorld()->GetTimeSeconds() - .4f;
		const bool bSeen = Mesh->GetLastRenderTimeOnScreen() > Then || (Ink1 && Ink1->GetLastRenderTimeOnScreen() > Then);
		if (!bSeen) Want = D2 > FMath::Square(6000.0) ? .25f : D2 > FMath::Square(1200.0) ? .14f : .06f;
		else if (D2 > FMath::Square(3500.0)) Want = .04f;
		else
		{
			// the picture only knows roughly who is hidden: behind a wall or on another floor is enough
			auto Blocked = [&](const FVector& At)
			{
				FHitResult H;
				FCollisionQueryParams Qp(SCENE_QUERY_STAT(NpcEase), false, this);
				if (Eyes) Qp.AddIgnoredActor(Eyes);
				return GetWorld()->LineTraceSingleByChannel(H, Cam, At, TC::Shot, Qp) && H.Distance < FVector::Dist(Cam, At) - 60.0;
			};
			const FVector Side = FVector::CrossProduct(GetActorLocation() - Cam, FVector::UpVector).GetSafeNormal() * 45.0;
			if (Blocked(GetActorLocation() + FVector(0, 0, 165)) && Blocked(GetActorLocation() + FVector(0, 0, 90) + Side) && Blocked(GetActorLocation() + FVector(0, 0, 90) - Side)) Want = .06f;
		}
	}
	if (Want != EaseNow)
	{
		EaseNow = Want;
		SetActorTickInterval(Want);
		Mesh->SetComponentTickInterval(Want);
	}
	// ---- bodies and shadows
	if (bFewNow != S.bFewBodies)
	{
		bFewNow = S.bFewBodies;
		Mesh->SetCullDistance(bFewNow ? 6500.f : 16000.f);
		Gun->SetCullDistance(bFewNow ? 3000.f : 9000.f);
	}
	const bool b = !bFewNow || Mine < FMath::Square(bShade ? 1100.0 : 900.0);
	if (b != bShade) { bShade = b; Mesh->SetCastShadow(b); Gun->SetCastShadow(b); }
}

void ATCNpc::Tick(float Dt)
{
	struct FClock { double T = FPlatformTime::Seconds(); ~FClock() { GTCPeopleSeconds += FPlatformTime::Seconds() - T; } } Clock;
	if (GetNetMode() != NM_DedicatedServer) Ease(Dt);
	Super::Tick(Dt);
	const float Now = GetWorld()->GetTimeSeconds();
	if (HasAuthority())
	{
		if (bDead)
		{
			const bool bRise = DeadFor < -500.f;
			DeadFor += Dt;
			if (bRise && DeadFor > -991.f)
			{
				if (const ATCGameState* GS = ATCGameState::Get(this)) if (GS->Trolls) { GS->Trolls->Spawn(GetActorLocation(), FMath::FRand() < .6f ? ETCPhase::Hostile : ETCPhase::Docile); GS->Trolls->MulticastFx(4, GetActorLocation(), 1.4f); }
				Destroy();
				return;
			}
			if (DeadFor > 60.f) Destroy();
		}
		else if (bFallen) TickFallen(Dt);
		else if (FTCPerson* P = Data())
		{
			Needs(Dt, *P);
			if (bDead) return;
			RopeTight = FMath::Max(0.f, RopeTight - Dt);
			RopeTalk -= Dt;
			Drag = FMath::FInterpTo(Drag, 0.f, Dt, 3.f);
			if (bLimp)
			{
				if (Vehicle) GoLimp(false);
				else
				{
					TickLimp(Dt);
					bAiming = false;
					Activity = NAME_None;
					NetMove.P = GetActorLocation();
					Vel = SmoothVel = FVector::ZeroVector;
					if (UTCAnim* A = Anim()) { A->In.Move = FVector2f::ZeroVector; A->In.Stance = ETCStance::Unarmed; A->In.bLeftHand = false; A->SetActivity(NAME_None); }
					Gun->SetVisibility(false);
					if (!Bubble.IsEmpty() && Now > BubbleUntil) Bubble.Empty();
					return;
				}
			}
			FearLeft -= Dt;
			const bool bFight = Combat(Dt, *P);
			ThinkIn -= Dt;
			if (Vehicle)
			{
				Activity = Vehicle->GunsOf(Seat).Num() && Seat != 0 ? FName(TEXT("Gunner")) : Seat == 0 ? FName(TEXT("Drive")) : FName(TEXT("SitIdle"));
				Task = ETCTask::Board;
				if (ThinkIn <= 0.f)
				{
					// get out when the leader does, or when the squad is sent somewhere
					ThinkIn = 1.f;
					const ATCGameState* GS = ATCGameState::Get(this);
					FTCSquad* S = P->Squad ? const_cast<ATCGameState*>(GS)->Squad(P->Squad) : nullptr;
					const ATCCharacter* Lead = S ? Cast<ATCCharacter>(S->Leader) : P->Order == ETCTask::Follow ? Cast<ATCCharacter>(Leader.Get()) : nullptr;
					const bool bStill = Vehicle->Speed() < 200.f && Vehicle->Altitude() < 350.f;
					const bool bLeft = Lead && Lead->Vehicle != Vehicle && (!S || S->Order == ETCSquadOrder::Follow);
					const bool bSent = S && S->Order != ETCSquadOrder::Follow && S->Order != ETCSquadOrder::Hold && P->Order != ETCTask::Board;
					const bool bHome = !S && P->Order == ETCTask::Idle && Home && Home->Owns(GetActorLocation());      // nothing left to do in here
					if (bStill && !Vehicle->bAuto && (bLeft || bSent || bHome)) { Vehicle->Leave(this); return; }
				}
			}
			else
			{
				if (bOnChair && (bFight || P->Order != ETCTask::Hold)) LeaveSpot();
				if (ThinkIn <= 0.f && !bSupMoved)
				{
					ThinkIn = TC::Rnd(.3f, .5f);
					Think(ThinkIn);
				}
				bSupMoved = Sup && Sup->Act(Dt, *P, bFight);
				if (bSupMoved) {}
				else if (bFight && !SquadId && !P->Lab && P->Order != ETCTask::Follow)
				{
					// stand and shoot, step back when they get close
					Task = ETCTask::Fight;
					if (Spot != INDEX_NONE) LeaveSpot();
					Activity = NAME_None;
					const FTCTroll* T = ATCGameState::Get(this)->Trolls->At(ATCGameState::Get(this)->Trolls->IndexOf(FoeId));
					if (T && FVector::DistSquared(FVector(T->P), GetActorLocation()) < FMath::Square(420.f))
					{
						const FVector Back = (GetActorLocation() - FVector(T->P)).GetSafeNormal2D() * 170.f * Dt;
						FHitResult H;
						if (!GetWorld()->LineTraceSingleByChannel(H, GetActorLocation() + FVector(0, 0, 70), GetActorLocation() + FVector(0, 0, 70) + Back.GetSafeNormal() * 60, ECC_GameTraceChannel2)) { SetActorLocation(GetActorLocation() + Back); Vel = Back / Dt; }
					}
					else Vel = FVector::ZeroVector;
					StopMove();
				}
				else
				{
					if (bAtSpot) { if (Home && Home->Spots.IsValidIndex(Spot) && SpotSerial == Home->PlanSerial) DoSpot(Dt, *P); Vel = FVector::ZeroVector; }
					else if (bOnChair) Vel = FVector::ZeroVector;
					else StepMove(Dt);
					if (!bAtSpot && !bOnChair && Arrived())
					{
						if (TalkTo.IsValid()) Face((TalkTo->GetActorLocation() - GetActorLocation()).Rotation().Yaw, Dt);
						else if (SquadId && bHasPost && !bAiming) Face(Post.X, Dt, 200.f);
						else if (bRegard && !bAiming && (bAsks || P->Order == ETCTask::Hold || Task == ETCTask::Repair)) Face((Regard - GetActorLocation()).Rotation().Yaw, Dt, 260.f);
					}
				}
			}
			Chatter(Dt, *P);
		}
		NetWait -= Dt;
		if (NetWait <= 0.f && !Vehicle)
		{
			NetWait = .09f;
			NetMove.P = GetActorLocation();
			NetMove.Yaw = FRotator::CompressAxisToByte(GetActorRotation().Yaw);
			if (!bAiming) NetMove.Pitch = 128;
		}
		SmoothVel = Vel;
	}
	else if (!Vehicle)
	{
		const FVector T(NetMove.P);
		const float K = 1.f - FMath::Exp(-11.f * Dt);
		ShowP = FVector::DistSquared(ShowP, T) > FMath::Square(500.f) ? T : FMath::Lerp(ShowP, T, K);
		ShowYaw += FMath::FindDeltaAngleDegrees(ShowYaw, FRotator::DecompressAxisFromByte(NetMove.Yaw)) * K;
		SetActorLocationAndRotation(ShowP, FRotator(0, ShowYaw, 0));
		SmoothVel = FMath::VInterpTo(SmoothVel, (ShowP - PrevShow) / FMath::Max(Dt, .001f), Dt, 9.f);
		PrevShow = ShowP;
		if (bLimp) { SmoothVel = FVector::ZeroVector; PoseLimp(Dt); }
	}
	if (bFallen && CarriedBy) Ride();
	if (GetNetMode() == NM_DedicatedServer) return;

	// ---- picture
	PoseBody(Dt);
	if (UTCAnim* A = Anim())
	{
		if (!bDead)
		{
			const FVector L = GetActorRotation().UnrotateVector(SmoothVel);
			const FTCWeaponDef* W = TCCat::Weapon(Look.Weapon);
			A->In.Move = Vehicle ? FVector2f::ZeroVector : FVector2f(L.X, L.Y);
			A->In.bAir = AirMode != 0 || LiftNow > 8.f;
			A->In.Bulk = Sup ? Sup->Bulk : 0.f;
			A->In.Stance = W && (bAiming || SquadId || Task == ETCTask::Patrol || Task == ETCTask::Guard) ? (W->bPistolPose ? ETCStance::Pistol : ETCStance::Rifle) : ETCStance::Unarmed;
			A->In.AimPitch = bAiming ? (NetMove.Pitch - 128.f) / 1.4f : 0.f;
			A->In.Low = bAiming ? 0.f : 1.f;
			A->In.bLeftHand = W && !W->bPistolPose && A->In.Stance == ETCStance::Rifle && Activity.IsNone();
			A->SetActivity(Activity);
			Gun->SetVisibility(W && (A->In.Stance != ETCStance::Unarmed || Activity == TEXT("AtEase")) && !(Vehicle && Activity == TEXT("Drive")));
			// look at whoever is close
			const APlayerController* PC = GetWorld()->GetFirstPlayerController();
			const APawn* Me = PC ? PC->GetPawn() : nullptr;
			float LY = 0.f, LP = 0.f;
			if (Me && !bAiming && !bFallen && Activity != TEXT("Sleep") && Activity != TEXT("Wounded"))
			{
				const FVector D = Me->GetActorLocation() + FVector(0, 0, 60) - (GetActorLocation() + FVector(0, 0, 160));
				const float Y = FRotator::NormalizeAxis(D.Rotation().Yaw - GetActorRotation().Yaw);
				if (D.SizeSquared() < FMath::Square(TalkTo.IsValid() ? 700.f : 330.f) && FMath::Abs(Y) < 95.f) { LY = Y; LP = D.Rotation().Pitch; }
			}
			A->In.LookYaw = LY;
			A->In.LookPitch = LP;
		}
	}
	if (!Bubble.IsEmpty() && Now > BubbleUntil) Bubble.Empty();
}

void ATCNpc::OnRep_Move() {}

// ------------------------------------------------------------------ the Soldier Lab
void ATCNpc::GoToLab()
{
	FTCPerson* P = Data();
	if (!P) return;
	P->Lab = 1;
	P->Order = ETCTask::Idle;
	P->Squad = SquadId = 0;
	Leader.Reset();
	LeaveSpot();
	StopMove();
	Replan();
}

void ATCNpc::QuitLab()
{
	FTCPerson* P = Data();
	if (!P || !P->Lab) return;
	P->Lab = 0;
	LeaveSpot();
	if (Home && Home->LabActor.IsValid()) Home->LabActor->Left(this);
	Replan();
}

void ATCNpc::MulticastPower_Implementation(uint8 Kind, const TArray<FVector_NetQuantize>& Pts) { if (Sup) Sup->OnPower(Kind, Pts); }

float ATCNpc::Fits(float Tall) const
{
	if (Vehicle) return FMath::Min(Tall, 1.12f);
	if (Tall <= 1.34f || (Home && Home->LabActor.IsValid() && Home->LabActor->Subject == this)) return Tall;
	const ATCOffice* O = ATCOffice::Closest(this, GetActorLocation(), 12000.f);
	return O && O->IsInside(GetActorLocation(), 60.f) ? 1.34f : Tall;
}

/** Height, floating over the pedestal, leaning into the flight, and the thin shell of light or ice around the body. */
void ATCNpc::PoseBody(float Dt)
{
	if (Ink1)
	{
		// there is a chair for him. He stands behind it
		Aside = FMath::FInterpTo(Aside, Activity.ToString().StartsWith(TEXT("Sit")) ? -58.f : 0.f, Dt, 3.f);
		for (UStaticMeshComponent* C : {Ink1.Get(), Tie.Get()}) if (!FMath::IsNearlyEqual(float(C->GetRelativeLocation().X), Aside, .05f)) C->SetRelativeLocation(FVector(Aside, 0, 0));
	}
	if (Sup) Sup->Show(Dt);
	LiftNow = FMath::FInterpTo(LiftNow, LiftWant, Dt, LiftWant > LiftNow ? 2.2f : 7.f);
	GlowNow = FMath::FInterpTo(GlowNow, GlowWant, Dt, 5.f);
	LiftWant = GlowWant = 0.f;
	if (GlowNow > .02f)
	{
		if (!GlowSkin) GlowSkin = UMaterialInstanceDynamic::Create(TCCat::Material(TEXT("MI_LabGlow")), this);
		if (GlowSkin)
		{
			GlowSkin->SetVectorParameterValue(TEXT("Color"), GlowColor);
			GlowSkin->SetScalarParameterValue(TEXT("Amount"), GlowNow);
			if (Mesh->GetOverlayMaterial() != GlowSkin) { Mesh->SetOverlayMaterial(GlowSkin); bSkinDirty = true; }
		}
	}
	else if (bSkinDirty)
	{
		bSkinDirty = false;
		Mesh->SetOverlayMaterial(SkinName.IsNone() ? nullptr : TCCat::Material(SkinName.ToString()));
	}
	const float Size = Size0 * (Sup ? Sup->Tall : 1.f);
	if (!FMath::IsNearlyEqual(float(Mesh->GetRelativeScale3D().Z), Size, .001f)) Mesh->SetRelativeScale3D(FVector(Size));
	if (bLimp || bDead) return;
	const float Fwd = float(SmoothVel | GetActorForwardVector());
	LeanNow = FMath::FInterpTo(LeanNow, AirMode == 2 ? FMath::Clamp(Fwd / 1700.f, -.35f, 1.f) * 58.f : AirMode == 1 ? 12.f : 0.f, Dt, 4.f);
	const bool bPose = LiftNow > .1f || FMath::Abs(LeanNow) > .2f;
	if (!bPose && !bPosed) return;
	bPosed = bPose;
	const FQuat Q(FRotator(bPose ? -LeanNow : 0.f, 0, 0));
	const FVector C(0, 0, 105.f * Size);
	Mesh->SetRelativeLocationAndRotation(C - Q.RotateVector(C) + FVector(0, 0, bPose && LiftNow > .1f ? LiftNow + 3.f * FMath::Sin(GetWorld()->GetTimeSeconds() * 2.3f) * LiftNow / 40.f : 0.f), Q * FQuat(FRotator(0, -90, 0)));
}

void ATCNpc::FireHeavy(const FTCWeaponDef& W, FTCPerson& P, int32 I, const FVector& Eye, const FVector& Aim)
{
	ATCGameState* GS = ATCGameState::Get(this);
	ATCTrollgeManager* TM = GS->Trolls;
	const FTCTroll& T = TM->Trolls[I];
	const float K = GS->HasTech(TEXT("sup_titan")) ? 2.6f : 1.6f;
	const FVector M = Eye + (Aim - Eye).GetSafeNormal() * 70.0 - FVector(0, 0, 18);
	const int32 KillsWas = GS->Kills;
	FVector End = Aim;
	if (W.Kind == ETCWeaponKind::Projectile)
	{
		const bool bPlasma = W.Id == TEXT("Plasma");
		// too close for a rocket: that is what fists are for
		if (!bPlasma && FVector::DistSquared(Aim, Eye) < FMath::Square(800.0)) { ShotWait = .3f; return; }
		if (Burst <= 0) Burst = bPlasma ? FMath::RandRange(4, 7) : 1;
		--Burst;
		ShotWait = 60.f / W.Rpm + (Burst <= 0 ? TC::Rnd(.8f, 1.5f) : 0.f);
		const FVector Ahead = Aim + FVector(T.Vel) * FVector::Dist(Aim, M) / (W.Speed * 100.f);
		const FVector Dir = ((Ahead - M).GetSafeNormal() + FMath::VRand() * .008).GetSafeNormal();
		ATCProjectile::Launch(GetWorld(), bPlasma ? ATCProjectile::Plasma : ATCProjectile::Rocket, M, Dir * W.Speed * 100.f, W.Damage * K, W.Splash * 100.f, this);
	}
	else if (W.Kind == ETCWeaponKind::Flame)
	{
		ShotWait = .15f;
		TArray<int32> L;
		TM->InRadius(Eye, W.Range * 100.f + 100.f, L);
		const FVector Dir = (Aim - Eye).GetSafeNormal();
		for (int32 J : L) if (ATCTrollgeManager::IsHostile(TM->Trolls[J].Phase) && ((TM->AimPoint(J) - Eye).GetSafeNormal() | Dir) > .93 && (J == I || TM->ClearLine(Eye, TM->AimPoint(J), this, Vehicle))) TM->Damage(J, W.Damage * 2.2f * K, Eye, this, TCDmg_Fire);
		End = Eye + Dir * W.Range * 100.f;
	}
	else
	{
		// through everybody in the line, up to the first wall
		ShotWait = 60.f / W.Rpm * TC::Rnd(1.f, 1.3f);
		const FVector Dir = (Aim - Eye).GetSafeNormal();
		TArray<int32> L;
		TM->InRadius(Eye, FMath::Min(W.Range * 100.f, 12000.f), L);
		End = Eye + Dir * 12000.0;
		for (int32 J : L)
		{
			if (!ATCTrollgeManager::IsHostile(TM->Trolls[J].Phase)) continue;
			const FVector Q = TM->AimPoint(J);
			if (J == I || (((Q - Eye) | Dir) > 0.0 && FMath::PointDistToLine(Q, Dir, Eye) < (TM->Trolls[J].Phase == ETCPhase::Tangled ? 210.0 : 60.0) && TM->ClearLine(Eye, Q, this, Vehicle))) TM->Damage(J, W.Damage * K, Eye, this, 0);
		}
	}
	if (GS->Kills > KillsWas) { P.Kills += GS->Kills - KillsWas; P.Skill = FMath::Min(1.f, P.Skill + .012f); }
	if (Home && Home->IsHQ()) Home->Stock[ETCRes::Ammo] = FMath::Max(0.f, Home->Stock[ETCRes::Ammo] - .12f * W.AmmoCost);
	MulticastShoot({End});
	TM->AlertArea(Eye, 2600.f, this);
}

FString ATCNpc::TravelInfo() const
{
	if (Spot == INDEX_NONE || bAtSpot || !Home || !Home->Spots.IsValidIndex(Spot)) return FString();
	const FTCSpotDef& S = Home->Spots[Spot];
	const FVector E = Home->ToWorld(S.Entry), P = GetActorLocation(), L = Home->ToLocal(P);
	return FString::Printf(TEXT("%s %s -> spot type %d in %s, entry %.0f %.0f %.0f, me %.0f %.0f %.0f, off %.0f, travel %.0f s, path %d/%d%s, fails %d, stuck %.1f, speed %.0f"), *PersonName, TC::TaskName(Task), int32(S.Type), TC::RoomName(S.RoomType), S.Entry.X, S.Entry.Y, S.Entry.Z, L.X, L.Y, L.Z,
		FVector::Dist2D(E, P), Travel, PathI, Path.Num(), bPathing ? TEXT(" pathing") : TEXT(""), PathFails, StuckTime, Vel.Size());
}

// ------------------------------------------------------------------ tied up
float ATCNpc::TieHeight() const { return 124.f * float(Mesh->GetRelativeScale3D().Z); }

FVector ATCNpc::TiePoint() const
{
	if (bLimp) return HasAuthority() ? LimpP : ShowLimp;
	return GetActorLocation() + FVector(0, 0, Vehicle ? 60.f : TieHeight());
}

bool ATCNpc::Tied() const { return ATCRope::CountOn(this, this) > 0; }

float ATCNpc::FloorAt(const FVector& N, float Z) const
{
	FHitResult H;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(NpcFloor), false, this);
	if (GetWorld()->LineTraceSingleByChannel(H, FVector(N.X, N.Y, Z + 95), FVector(N.X, N.Y, Z - 400), ECC_GameTraceChannel2, Q) && H.ImpactNormal.Z > .5f && !H.bStartPenetrating) return H.ImpactPoint.Z;
	if (H.bStartPenetrating) return Z;
	const UTCTerrain* T = UTCTerrain::Get(this);
	return T ? T->Height(N.X, N.Y) : Z;
}

void ATCNpc::RopePull(const FVector& Delta, const FVector& Dir, float Dt)
{
	if (bDead || bFallen || Vehicle || Dt <= 0.f) return;
	RopeTight = .3f;
	LimpPull = Dir;
	if (bLimp) { LimpP += Delta; PoseLimp(0.f); return; }
	Drag = FMath::Lerp(Drag, float(Delta.Size()) / Dt, FMath::Min(1.f, Dt * 9.f));
	const FVector P = GetActorLocation();
	FVector N = P + Delta;
	const float F = FloorAt(N, P.Z);
	if (Drag > 620.f || (Delta.Z > 0 && N.Z > F + 16.f))
	{
		// faster than anybody can run, or off the floor
		GoLimp(true);
		LimpP += Delta;
		return;
	}
	if (Delta.SizeSquared2D() > 9.0 && bOnChair) LeaveSpot();
	if (Delta.SizeSquared2D() > 9.0 && Spot != INDEX_NONE) { if (Look.Mods || Task == ETCTask::Lab) QuitLab(); LeaveSpot(); }
	FHitResult H;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(NpcRope), false, this);
	const FVector Up(0, 0, 75), Way = Delta.GetSafeNormal2D();
	if (GetWorld()->LineTraceSingleByChannel(H, P + Up, FVector(N.X, N.Y, P.Z) + Up + Way * 24.0, ECC_GameTraceChannel2, Q) && H.ImpactNormal.Z < .5f)
	{
		// round the corner rather than through the wall
		const FVector Wall = FVector(H.ImpactNormal).GetSafeNormal2D();
		const FVector S = FVector(Delta.X, Delta.Y, 0) - Wall * FMath::Min(0.0, FVector(Delta.X, Delta.Y, 0) | Wall);
		N = P + S;
		if (GetWorld()->LineTraceTestByChannel(P + Up, N + Up + S.GetSafeNormal() * 24.0, ECC_GameTraceChannel2, Q)) return;
	}
	N.Z = N.Z > F ? FMath::FInterpTo(P.Z, F, Dt, 22.f) : F;
	SetActorLocation(N);
}

void ATCNpc::GoLimp(bool b)
{
	if (bLimp == b) return;
	if (b)
	{
		LimpP = TiePoint();
		LimpWas = LimpP - Vel * LimpDt;
		LimpUp = ShowUp = FVector::UpVector;
		LimpCalm = 0.f;
		if (Task == ETCTask::Lab) QuitLab();
		if (Spot != INDEX_NONE) LeaveSpot();
		StopMove();
		static const TCHAR* L[] = {TEXT("Aaah!"), TEXT("Not like this!"), TEXT("Put me down!"), TEXT("Director?! DIRECTOR!"), TEXT("Whoa, whoa, whoa!")};
		if (RopeTalk <= 0.f) { RopeTalk = 12.f; Say(L[FMath::RandRange(0, UE_ARRAY_COUNT(L) - 1)], 2.6f); }
	}
	else
	{
		if (!Vehicle) SetActorLocation(FVector(LimpP.X, LimpP.Y, FloorAt(LimpP, LimpP.Z)));
		Vel = FVector::ZeroVector;
		Drag = 0.f;
		ThinkIn = TC::Rnd(.8f, 1.6f);
	}
	bLimp = b;
	LimpAt = LimpP;
	OnRep_Limp();
	ForceNetUpdate();
}

/** A weight on a string: falls, swings, scrapes over the ground. The rope corrects the position after us, that is where the swing comes from. */
void ATCNpc::TickLimp(float Dt)
{
	const float R = 20.f;
	FVector V = ((LimpP - LimpWas) / FMath::Max(LimpDt, .004f)).GetClampedToMaxSize(7000.0);
	V *= FMath::Exp(-.22f * Dt);
	V.Z -= 980.0 * Dt;
	const FVector From = LimpP;
	FVector To = From + V * Dt;
	bool bFloor = false;
	FHitResult H;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(NpcLimp), false, this);
	FCollisionResponseParams Rs;
	Rs.CollisionResponse.SetResponse(ECC_Pawn, ECR_Ignore);
	Rs.CollisionResponse.SetResponse(ECC_Vehicle, ECR_Ignore);
	if (GetWorld()->SweepSingleByChannel(H, From, To, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(R), Q, Rs))
	{
		if (H.bStartPenetrating) To = From + H.Normal * FMath::Min(double(H.PenetrationDepth) + .5, 12.0);
		else
		{
			const double Vn = V | H.Normal;
			if (Vn < -1150.0)
			{
				FTCHit D;
				D.Damage = float(-Vn - 1150.0) * .06f;
				D.Direction = -H.Normal;
				TCDamage(D);
				if (bDead) return;
			}
			V -= H.Normal * Vn * 1.12;
			To = H.Location + H.Normal * .4 + (V - H.Normal * (V | H.Normal)) * Dt * (1.f - H.Time);
		}
		bFloor = H.Normal.Z > .5;
	}
	if (const UTCTerrain* T = UTCTerrain::Get(this)) { const double Gz = T->Height(To.X, To.Y) + R; if (To.Z < Gz && To.Z > Gz - 180.0) { To.Z = Gz; V.Z = FMath::Max(0.0, V.Z); bFloor = true; } }
	if (bFloor) { const double K = FMath::Exp(-2.4 * Dt); V.X *= K; V.Y *= K; }
	LimpP = To;
	LimpWas = To - V * Dt;
	LimpDt = Dt;
	// the body lines up with the pull, and lies down when nobody pulls
	FVector Up = LimpUp;
	const FVector Flat = FVector(Up.X, Up.Y, 0).GetSafeNormal();
	const FVector Want = RopeTight > 0.f ? LimpPull : bFloor ? (Flat.IsNearlyZero() ? GetActorForwardVector() : Flat) : Up;
	Up = FMath::VInterpNormalRotationTo(Up, Want.GetSafeNormal(), Dt, 260.f);
	LimpUp = Up.IsNearlyZero() ? FVector::UpVector : Up;
	LimpAt = LimpP;
	SetActorLocation(FVector(LimpP.X, LimpP.Y, FMath::Max(LimpP.Z - TieHeight(), double(FloorAt(LimpP, LimpP.Z)))));
	PoseLimp(Dt);
	LimpCalm = bFloor && V.SizeSquared() < FMath::Square(150.0) ? LimpCalm + Dt : 0.f;
	if (LimpCalm > 1.1f) GoLimp(false);
}

void ATCNpc::PoseLimp(float Dt)
{
	if (GetNetMode() == NM_DedicatedServer) return;
	if (HasAuthority()) { ShowLimp = LimpP; ShowUp = LimpUp; }
	else
	{
		const double K = 1.0 - FMath::Exp(-13.0 * Dt);
		ShowLimp = FVector::DistSquared(ShowLimp, FVector(LimpAt)) > 640000.0 ? FVector(LimpAt) : FMath::Lerp(ShowLimp, FVector(LimpAt), K);
		ShowUp = FMath::Lerp(ShowUp, FVector(LimpUp), K).GetSafeNormal();
	}
	const FQuat Tilt = FQuat::FindBetweenNormals(FVector::UpVector, ShowUp.IsNearlyZero() ? FVector::UpVector : ShowUp);
	Mesh->SetWorldLocationAndRotation(ShowLimp - Tilt.RotateVector(FVector(0, 0, TieHeight())), Tilt * GetActorQuat() * FQuat(FRotator(0, -90, 0)));
}

void ATCNpc::OnRep_Limp()
{
	if (GetNetMode() == NM_DedicatedServer) return;
	if (bLimp)
	{
		ShowLimp = HasAuthority() ? LimpP : FVector(LimpAt);
		ShowUp = LimpUp;
		if (!Mesh->GetPhysicsAsset()) return;
		Mesh->SetCollisionObjectType(ECC_PhysicsBody);
		Mesh->SetCollisionResponseToAllChannels(ECR_Ignore);
		Mesh->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
		Mesh->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Block);
		Mesh->SetCollisionEnabled(ECollisionEnabled::PhysicsOnly);
		Mesh->SetEnableGravity(true);
		for (const TCHAR* B : {TEXT("thigh_l"), TEXT("thigh_r"), TEXT("upperarm_l"), TEXT("upperarm_r"), TEXT("neck_01")})
		{
			Mesh->SetAllBodiesBelowSimulatePhysics(B, true, true);
			Mesh->SetAllBodiesBelowPhysicsBlendWeight(B, 1.f, false, true);
		}
	}
	else if (!bDead)
	{
		Mesh->SetAllBodiesSimulatePhysics(false);
		Mesh->SetAllBodiesPhysicsBlendWeight(0.f);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetRelativeLocationAndRotation(FVector::ZeroVector, FRotator(0, -90, 0));
	}
}
