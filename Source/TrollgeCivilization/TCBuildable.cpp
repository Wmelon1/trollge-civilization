#include "TCBuildable.h"
#include "TrollgeCivilization.h"
#include "TCCharacter.h"
#include "TCFx.h"
#include "TCGameState.h"
#include "TCNpc.h"
#include "TCOffice.h"
#include "TCProjectile.h"
#include "TCSky.h"
#include "TCTrollge.h"
#include "Components/AudioComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"

ATCBuildable::ATCBuildable()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetReplicateMovement(true);
	SetNetUpdateFrequency(8.f);
	SetNetCullDistanceSquared(FMath::Square(60000.f));
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
	Mesh->SetMobility(EComponentMobility::Movable);
	Mesh->SetCollisionProfileName(TEXT("BlockAll"));
	Mesh->SetCollisionObjectType(ECC_WorldDynamic);
	Mesh->BodyInstance.MassScale = .12f;                           // furniture is hollow, not solid water
	Mesh->SetLinearDamping(.22f);
	Mesh->SetAngularDamping(.9f);
	Mesh->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Mesh->SetCanEverAffectNavigation(true);
	Head = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Head"));
	Head->SetupAttachment(Mesh);
	Head->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Head->SetCanEverAffectNavigation(false);
}

void ATCBuildable::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ATCBuildable, Id);
	DOREPLIFETIME(ATCBuildable, Finish);
	DOREPLIFETIME(ATCBuildable, bLoose);
	DOREPLIFETIME(ATCBuildable, HpPct);
	DOREPLIFETIME(ATCBuildable, bOn);
	DOREPLIFETIME(ATCBuildable, bPowered);
	DOREPLIFETIME(ATCBuildable, Office);
	DOREPLIFETIME(ATCBuildable, Aim);
	DOREPLIFETIME(ATCBuildable, State);
	DOREPLIFETIME(ATCBuildable, Key);
	DOREPLIFETIME(ATCBuildable, Kit);
}

ATCBuildable* ATCBuildable::Place(UWorld* W, FName Id, const FTransform& T, uint8 Finish, ATCOffice* Office, bool bLoose, uint32 Key, const TArray<FTCKit>* Kit, uint8 State)
{
	const FTCObjectDef* D = TCCat::Object(Id);
	if (!W || !D) return nullptr;
	FActorSpawnParameters SP;
	SP.bDeferConstruction = true;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ATCBuildable* B = W->SpawnActor<ATCBuildable>(ATCBuildable::StaticClass(), T, SP);
	B->Id = Id;
	B->Finish = Finish;
	B->Office = Office;
	B->bLoose = bLoose;
	B->Key = Key;
	if (Kit) B->Kit = *Kit;
	B->State = State;
	B->FinishSpawning(T);
	return B;
}

void ATCBuildable::BeginPlay()
{
	Super::BeginPlay();
	Build();
	if (HasAuthority())
	{
		const ATCGameState* GS = ATCGameState::Get(this);
		if (Def) Hp = Def->Hp * (GS && GS->HasTech(TEXT("def_walls")) && Def->bPart ? 1.6f : 1.f);
		if (Office) Office->RegisterObject(this);
		if (ATCGameState* G = ATCGameState::Get(this)) if (Def && !Key && (IsTurret() || Def->Func == ETCFunc::Generator || Def->Func == ETCFunc::Speaker)) G->RegisterTarget(this);
		if (bLoose) OnRep_Loose();
	}
}

void ATCBuildable::EndPlay(const EEndPlayReason::Type Reason)
{
	if (HasAuthority() && Office)
	{
		Office->UnregisterObject(this);
		if (State && Def && Def->Func == ETCFunc::Cell && Reason == EEndPlayReason::Destroyed) Office->LoseSpecimen(State - 1);
	}
	if (Office) Office->Moved.Remove(this);
	Super::EndPlay(Reason);
}

void ATCBuildable::OnRep_Look() { Build(); }

void ATCBuildable::Build()
{
	if (Id.IsNone()) return;
	if (BuiltId != Id)
	{
		BuiltId = Id;
		Def = TCCat::Object(Id);
		if (!Def) return;
		Mesh->SetStaticMesh(TCCat::Mesh(Def->Mesh));
		const bool bHead = IsTurret() && Def->Func != ETCFunc::Tesla;
		if (bHead || Def->Func == ETCFunc::Searchlight || Def->Func == ETCFunc::Wind || Id == TEXT("Artillery"))
		{
			Head->SetStaticMesh(TCCat::Mesh(Def->Mesh + TEXT("_Head")));
			if (const UStaticMeshSocket* S = Mesh->GetStaticMesh() ? Mesh->GetStaticMesh()->FindSocket(TEXT("Head")) : nullptr) HeadAt = S->RelativeLocation;
			Head->SetRelativeLocation(HeadAt);
		}
		// fences and wire never block people's paths for the navigation; floors and walls do
		if (Def->Func == ETCFunc::Barbed || Def->Func == ETCFunc::Mine) Mesh->SetCollisionResponseToAllChannels(ECR_Overlap), Mesh->SetCollisionResponseToChannel(ECC_GameTraceChannel3, ECR_Block);
		if (Def->Func == ETCFunc::Comfort || Def->Func == ETCFunc::Bed || Def->Func == ETCFunc::Greenhouse) Mesh->SetCollisionResponseToChannel(ECC_GameTraceChannel2, ECR_Ignore);
		if (GetNetMode() != NM_DedicatedServer)
		{
			auto Point = [&](const FVector& At, const FLinearColor& C, float Lm, float R)
			{
				UPointLightComponent* L = NewObject<UPointLightComponent>(this);
				L->SetupAttachment(Mesh);
				L->SetRelativeLocation(At);
				L->SetIntensityUnits(ELightUnits::Lumens);
				L->SetIntensity(Lm);
				L->SetLightColor(C);
				L->SetAttenuationRadius(R);
				L->SetSourceRadius(8.f);
				L->RegisterComponent();
				L->MaxDrawDistance = R * 9.f;
				L->MaxDistanceFadeRange = R * 2.f;
				Glow.Add(L);
			};
			auto Spot = [&](USceneComponent* On, const FVector& At, const FRotator& Rt, const FLinearColor& C, float Lm, float R, float Cone)
			{
				USpotLightComponent* L = NewObject<USpotLightComponent>(this);
				L->SetupAttachment(On);
				L->SetRelativeLocationAndRotation(At, Rt);
				L->SetIntensityUnits(ELightUnits::Lumens);
				L->SetIntensity(Lm);
				L->SetLightColor(C);
				L->SetAttenuationRadius(R);
				L->SetOuterConeAngle(Cone);
				L->SetInnerConeAngle(Cone * .6f);
				L->SetVolumetricScatteringIntensity(1.6f);
				L->RegisterComponent();
				L->MaxDrawDistance = R * 7.f;
				L->MaxDistanceFadeRange = R;
				Glow.Add(L);
			};
			if (Id == TEXT("LampPost")) Point(FVector(66, 0, 345), FLinearColor(1.f, .72f, .42f), 5200, 1400);
			else if (Id == TEXT("Floodlight")) Spot(Mesh, FVector(20, 0, 218), FRotator(-14, 0, 0), FLinearColor(1.f, .95f, .86f), 26000, 3600, 52);
			else if (Id == TEXT("NeonSign")) Point(FVector(40, 0, 155), FLinearColor(1.f, .12f, .10f), 900, 600);
			else if (Def->Func == ETCFunc::Campfire) Point(FVector(0, 0, 115), FLinearColor(1.f, .42f, .12f), 2600, 900);
			else if (Def->Func == ETCFunc::Searchlight) Spot(Head, FVector(30, 0, 36), FRotator::ZeroRotator, FLinearColor(.86f, .93f, 1.f), 90000, 11000, 11);
			else if (Def->Func == ETCFunc::Shield) Point(FVector(0, 0, 142), FLinearColor(.2f, .8f, 1.f), 1800, 900);
			else if (Id == TEXT("Reactor")) Point(FVector(0, 0, 160), FLinearColor(.25f, .7f, 1.f), 2200, 800);
			else if (Id == TEXT("Singularity")) Point(FVector(0, 0, 350), FLinearColor(.5f, .15f, 1.f), 6000, 1500);
			else if (Def->Func == ETCFunc::Greenhouse) Point(FVector(0, 0, 230), FLinearColor(1.f, .85f, .7f), 1400, 520);
			const FName Snd = Def->Func == ETCFunc::Generator ? FName(TEXT("Generator")) : Def->Func == ETCFunc::Reactor ? FName(TEXT("Hum")) : Def->Func == ETCFunc::Campfire ? FName(TEXT("Fire")) : Def->Func == ETCFunc::Speaker ? FName(TEXT("Jukebox")) : NAME_None;
			if (!Snd.IsNone()) if (UTCFx* Fx = UTCFx::Get(this)) Hum = Fx->Loop(Snd, Mesh, Def->Func == ETCFunc::Speaker ? .6f : .4f, Def->Func == ETCFunc::Speaker ? 3000.f : 1600.f);
		}
	}
	if (!Def) return;
	// the chairs of a desk come along
	if (Key && Chairs.Num() == 0)
	{
		Mesh->SetCollisionResponseToChannel(ECC_GameTraceChannel2, ECR_Ignore);
		for (const FTCKit& K : Kit)
		{
			if (K.Kind) continue;
			UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
			C->SetCanEverAffectNavigation(false);
			C->SetStaticMesh(TCCat::Mesh(K.Name.ToString()));
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			C->SetupAttachment(Mesh);
			C->SetRelativeTransform(FTransform(FRotator(0, K.Yaw, 0), K.P / GetActorScale3D().X, FVector(K.Size / GetActorScale3D().X)));
			C->RegisterComponent();
			Chairs.Add(C);
		}
	}
	// finish
	UMaterialInterface* M = Finish > 0 && TCCat::Finishes().IsValidIndex(Finish - 1) ? TCCat::Material(TCCat::Finishes()[Finish - 1].Value) : nullptr;
	for (int32 i = 0; i < Mesh->GetNumMaterials(); ++i) Mesh->SetMaterial(i, Def->bPart ? M : nullptr);
	if (M && FString(TCCat::Finishes()[Finish - 1].Value).Contains(TEXT("Glass"))) Mesh->SetForceDisableNanite(true);
	// contained specimen
	if (Def->Func == ETCFunc::Cell && GetNetMode() != NM_DedicatedServer)
	{
		if (State > 0)
		{
			if (!Extra)
			{
				Extra = NewObject<UStaticMeshComponent>(this);
				Extra->SetCanEverAffectNavigation(false);
				Extra->SetupAttachment(Mesh);
				Extra->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				Extra->RegisterComponent();
				Extra->SetRelativeLocation(FVector(0, 0, 48));
				Extra->SetRelativeScale3D(FVector(.88f));
			}
			Extra->SetStaticMesh(TCCat::Mesh(FString::Printf(TEXT("Trollge/SM_Trollge_P%d"), FMath::Clamp(int32(State), 1, 3))));
		}
		else if (Extra) Extra->SetStaticMesh(nullptr);
	}
}

void ATCBuildable::OnRep_Loose()
{
	if (HasAuthority()) Mesh->SetSimulatePhysics(bLoose && !bHeld);
	Mesh->SetCanEverAffectNavigation(!bLoose && !bHeld);               // paths are not planned around something in somebody's hands
}

void ATCBuildable::SetLoose(bool b)
{
	bLoose = b;
	OnRep_Loose();
	if (b) Mesh->WakeAllRigidBodies();
}

void ATCBuildable::SetFinish(uint8 F)
{
	if (!Def || !Def->bPart) return;
	Finish = F;
	Build();
}

void ATCBuildable::MoveTo(const FTransform& T)
{
	SetActorLocationAndRotation(T.GetLocation(), T.GetRotation(), false, nullptr, ETeleportType::TeleportPhysics);
	if (Office) Office->RegisterObject(this);
}

void ATCBuildable::TakeApart(bool bRefund)
{
	if (bRefund && Office && Def && !Key)
	{
		FTCStock S;
		S[ETCRes::Materials] = Def->Materials * .6f * HpPct / 100.f;
		S[ETCRes::Money] = Def->Money * .5f * HpPct / 100.f;
		Office->Gain(S);
	}
	Destroy();
}

void ATCBuildable::Fix(float Amount)
{
	if (!Def || Hp <= 0) return;
	Hp = FMath::Min(Def->Hp, Hp + Amount);
	HpPct = uint8(100 * Hp / Def->Hp);
}

FVector ATCBuildable::TCAimPoint() const { return Mesh->Bounds.Origin; }
float ATCBuildable::TCRadius() const { return FMath::Clamp(Mesh->Bounds.BoxExtent.Size2D() * .75f, 30.f, 500.f); }
float ATCBuildable::TCThreat() const { return IsTurret() ? 2.4f : Def && Def->Func == ETCFunc::Speaker && Works() ? 2.6f : 1.f; }

/** Barrier projectors soak up most of what is thrown at their surroundings. */
static float Shielding(const ATCOffice* O, const FVector& P)
{
	if (O)
	{
		for (const TWeakObjectPtr<ATCBuildable>& W : O->Objects)
		{
			const ATCBuildable* B = W.Get();
			if (B && B->Def && B->Def->Func == ETCFunc::Shield && B->Works() && FVector::DistSquared(B->GetActorLocation(), P) < FMath::Square(B->Def->Param * 100.f)) return .3f;
		}
	}
	return 1.f;
}

void ATCBuildable::TCDamage(const FTCHit& Hit)
{
	if (!HasAuthority() || Hp <= 0.f || !Def) return;
	const float D = Hit.Damage * Shielding(Office, GetActorLocation());
	Hp -= D;
	HpPct = uint8(FMath::Clamp(100.f * Hp / FMath::Max(1.f, Def->Hp), 0.f, 100.f));
	if (Hp <= 0.f)
	{
		if (Def->Func == ETCFunc::Mine || Def->Func == ETCFunc::Generator || Def->Func == ETCFunc::Reactor)
		{
			if (ATCTrollgeManager* TM = ATCTrollgeManager::Get(this)) TM->Explode(GetActorLocation(), Def->Func == ETCFunc::Reactor ? 1800.f : 500.f, 300.f, nullptr);
		}
		MulticastDestroyed();
		if (ATCGameState* GS = ATCGameState::Get(this)) if (Def->Money > 300 && !Key && Office && Office->IsHQ()) GS->Alert(ETCAlert::Warning, FString::Printf(TEXT("%s destroyed."), Def->Name), GetActorLocation());
		SetLifeSpan(.25f);
		SetActorEnableCollision(false);
	}
}

void ATCBuildable::MulticastDestroyed_Implementation()
{
	if (UTCFx* Fx = UTCFx::Get(this))
	{
		const FVector C = Mesh->Bounds.Origin;
		Fx->Dust(C, FMath::Clamp(Mesh->Bounds.SphereRadius / 80.f, .8f, 5.f));
		Fx->Impact(C, FVector::UpVector, ETCImpact::Metal, 3.f);
		if (Def && (IsTurret() || Def->Func == ETCFunc::Generator || Def->Func == ETCFunc::Mine || Def->Func == ETCFunc::Reactor)) Fx->Explosion(C, Def->Func == ETCFunc::Reactor ? 1500.f : 350.f);
		else Fx->PlayAt(TEXT("Thud"), C, 1.f, .8f, 5000.f);
	}
	SetActorHiddenInGame(true);
}

// ------------------------------------------------------------------ using it
FString ATCBuildable::Prompt() const
{
	if (!Def) return FString();
	switch (Def->Func)
	{
	case ETCFunc::Ammo: return TEXT("Refill ammunition");
	case ETCFunc::WeaponRack: return TEXT("Change loadout");
	case ETCFunc::Bed: return TEXT("Rest");
	case ETCFunc::MedStation: return TEXT("Treat wounds");
	case ETCFunc::Computer: case ETCFunc::Lab: return TEXT("Open research");
	case ETCFunc::RadioTower: return TEXT("Open radio");
	case ETCFunc::VehiclePad: case ETCFunc::Helipad: return TEXT("Order a vehicle");
	case ETCFunc::Superweapon: return TEXT("Superweapon status");
	case ETCFunc::Comfort: return Id == TEXT("Statue") ? TEXT("Remember them") : TEXT("Relax");
	case ETCFunc::Campfire: return TEXT("Warm up");
	case ETCFunc::Cell: return !bPowered ? FString(TEXT("Containment cell: no power")) : State ? FString::Printf(TEXT("Watch the %s Trollge"), *FString(TC::PhaseName(ETCPhase(State - 1))).ToLower()) : FString(TEXT("Containment cell: empty"));
	case ETCFunc::Speaker: return bOn ? TEXT("Stop the music") : TEXT("Play music");
	case ETCFunc::Kitchen: return TEXT("Eat something");
	case ETCFunc::RainCollector: case ETCFunc::Purifier: case ETCFunc::Tank: return TEXT("Drink");
	case ETCFunc::Greenhouse: case ETCFunc::FarmPlot: case ETCFunc::Coop: return TEXT("Pick something to eat");
	case ETCFunc::Generator: case ETCFunc::Light: case ETCFunc::Searchlight: case ETCFunc::Turret: case ETCFunc::FlameTurret: case ETCFunc::Tesla: case ETCFunc::Sonic: case ETCFunc::Shield: case ETCFunc::Repeller: case ETCFunc::Siren: case ETCFunc::Reactor: return bOn ? TEXT("Switch off") : TEXT("Switch on");
	default: return FString();
	}
}

FString ATCBuildable::Use(ATCCharacter* Who)
{
	if (!Def || !Who) return FString();
	ATCOffice* O = Office ? Office.Get() : ATCOffice::Closest(this, GetActorLocation());
	switch (Def->Func)
	{
	case ETCFunc::Ammo: return Who->Resupply(O);
	case ETCFunc::MedStation:
		if (O && O->Stock[ETCRes::Medicine] < 1) return TEXT("Out of medicine.");
		if (Who->Health >= Who->MaxHealth()) return TEXT("You are in good shape.");
		if (O) O->Stock[ETCRes::Medicine] -= 1;
		Who->Health = FMath::Min(Who->MaxHealth(), Who->Health + 55);
		return TEXT("Patched up.");
	case ETCFunc::Bed: Who->Energy = FMath::Min(100.f, Who->Energy + 45); Who->Sanity = FMath::Min(100.f, Who->Sanity + 6); return TEXT("You rest for a moment.");
	case ETCFunc::Comfort: case ETCFunc::Campfire:
		if (HeadAt.X > GetWorld()->GetTimeSeconds()) return TEXT("Maybe later.");
		HeadAt.X = GetWorld()->GetTimeSeconds() + 20;
		Who->Sanity = FMath::Min(100.f, Who->Sanity + 4 + Def->Param * 3);
		return Id == TEXT("Statue") ? TEXT("You read every name.") : TEXT("For a moment, it is an ordinary day.");
	case ETCFunc::Kitchen: case ETCFunc::Greenhouse: case ETCFunc::FarmPlot: case ETCFunc::Coop:
		if (O && O->Stock[ETCRes::Food] < 1) return TEXT("There is nothing left to eat.");
		if (O) O->Stock[ETCRes::Food] -= 1;
		Who->Food = FMath::Min(100.f, Who->Food + 34);
		return TEXT("You eat.");
	case ETCFunc::RainCollector: case ETCFunc::Purifier: case ETCFunc::Tank:
		if (O && O->Stock[ETCRes::Water] < 1) return TEXT("Dry.");
		if (O) O->Stock[ETCRes::Water] -= 1;
		Who->Water = FMath::Min(100.f, Who->Water + 45);
		return TEXT("You drink.");
	case ETCFunc::Cell: return !bPowered ? TEXT("It needs 8 kW. Build generators, solar arrays or batteries.") : State ? TEXT("It is watching you too.") : TEXT("Empty. Catch one with the net gun from the weapon rack.");
	default:
		if (!Prompt().IsEmpty()) { bOn = !bOn; ForceNetUpdate(); return bOn ? TEXT("Switched on.") : TEXT("Switched off."); }
		return FString();
	}
}

const FTCKit* ATCBuildable::UseNear(const FVector& At) const
{
	const FTransform Flat(FRotator(0, GetActorRotation().Yaw, 0), GetActorLocation());
	for (const FTCKit& K : Kit) if (K.Kind == 2 && FVector::DistSquared(Flat.TransformPosition(K.P), At) < FMath::Square(K.Size)) return &K;
	return nullptr;
}

void ATCBuildable::Spots(TArray<FTCSpotDef>& Out) const
{
	if (!Def || Hp <= 0 || bLoose || bHeld) return;
	if (Key)
	{
		// exactly what people did there before
		const FTransform Flat(FRotator(0, GetActorRotation().Yaw, 0), GetActorLocation());
		if (GetActorUpVector().Z < .97) return;
		for (const FTCKit& K : Kit)
		{
			if (K.Kind != 1) continue;
			FTCSpotDef& Q = Out.AddDefaulted_GetRef();
			Q.Type = ETCSpot(K.Type); Q.P = Flat.TransformPosition(K.P); Q.Entry = Flat.TransformPosition(K.Entry); Q.Yaw = FRotator::NormalizeAxis(GetActorRotation().Yaw + K.Yaw); Q.Anim = K.Name; Q.RoomType = K.Room;
		}
		return;
	}
	auto Add = [&](ETCSpot T, double X, double Y, float Face, const TCHAR* Anim, ETCRoom Room, double Up = 0, double Ex = 0, double Ey = 0)
	{
		FTCSpotDef S;
		const FTransform X0 = FTransform(FRotator(0, GetActorRotation().Yaw, 0), GetActorLocation());
		S.Type = T;
		S.P = X0.TransformPosition(FVector(X, Y, Up));
		S.Entry = X0.TransformPosition(FVector(X + Ex, Y + Ey, 0));
		S.Yaw = GetActorRotation().Yaw + Face;
		S.Anim = Anim;
		S.RoomType = Room;
		Out.Add(S);
	};
	switch (Def->Func)
	{
	case ETCFunc::Computer: if (Id == TEXT("Computer")) Add(ETCSpot::Lab, 82, 0, 180, TEXT("Work"), ETCRoom::Lab); break;
	case ETCFunc::Lab: Add(ETCSpot::Lab, 78, -40, 180, TEXT("Work"), ETCRoom::Lab); Add(ETCSpot::Lab, 78, 45, 180, TEXT("Clipboard"), ETCRoom::Lab); break;
	case ETCFunc::Bed:
		if (Id == TEXT("Bed")) { Add(ETCSpot::Bed, 0, 0, 0, TEXT("Sleep"), ETCRoom::Dormitory, 56, -60, -85); Add(ETCSpot::Bed, 0, 0, 0, TEXT("Sleep"), ETCRoom::Dormitory, 146, -60, -85); }
		else for (int32 i = 0; i < 4; ++i) Add(ETCSpot::Bed, -20, -96 + i * 64, 0, TEXT("Sleep"), ETCRoom::Dormitory, 6, 260, 96 - i * 64);
		break;
	case ETCFunc::Greenhouse: Add(ETCSpot::Grow, -150, 0, 90, TEXT("Work"), ETCRoom::Hydroponics, 14, 560, 0); Add(ETCSpot::Grow, 90, 0, -90, TEXT("Work"), ETCRoom::Hydroponics, 14, 320, 0); break;
	case ETCFunc::FarmPlot: Add(ETCSpot::Grow, 0, -235, 90, TEXT("Farm"), ETCRoom::Hydroponics); Add(ETCSpot::Grow, 60, 235, -90, TEXT("Farm"), ETCRoom::Hydroponics); break;
	case ETCFunc::Coop: Add(ETCSpot::Grow, 170, 0, 180, TEXT("Farm"), ETCRoom::Hydroponics); break;
	case ETCFunc::Kitchen: Add(ETCSpot::Cook, 92, -25, 180, TEXT("Cook"), ETCRoom::Cafeteria); break;
	case ETCFunc::Workshop: Add(ETCSpot::Bench, 88, 0, 180, TEXT("Repair"), ETCRoom::Workshop); break;
	case ETCFunc::MedStation: Add(ETCSpot::Treat, 85, 0, 180, TEXT("Work"), ETCRoom::Infirmary); break;
	case ETCFunc::Generator: Add(ETCSpot::Bench, 0, 95, -90, TEXT("Repair"), ETCRoom::PowerPlant); break;
	case ETCFunc::Cell: Add(ETCSpot::Lab, 190, 0, 180, TEXT("Clipboard"), ETCRoom::Containment); break;
	case ETCFunc::Campfire: for (int32 i = 0; i < 3; ++i) { const double A = i * 2.1; Add(ETCSpot::Relax, FMath::Cos(A) * 110, FMath::Sin(A) * 110, FMath::RadiansToDegrees(A) + 180, i ? TEXT("Talk") : TEXT("CrossArms"), ETCRoom::Recreation); } break;
	case ETCFunc::Speaker: Add(ETCSpot::Relax, 180, 60, 200, TEXT("Dance"), ETCRoom::Recreation); Add(ETCSpot::Relax, 190, -80, 160, TEXT("Dance"), ETCRoom::Recreation); break;
	case ETCFunc::Comfort:
		if (Id == TEXT("Couch")) { Add(ETCSpot::Relax, 12, -43, 0, TEXT("SitIdle"), ETCRoom::Recreation, 0, 60); Add(ETCSpot::Relax, 12, 43, 0, TEXT("SitTalk"), ETCRoom::Recreation, 0, 60); }
		else if (Id == TEXT("Bench")) { Add(ETCSpot::Relax, 2, -40, 0, TEXT("SitIdle"), ETCRoom::Recreation, 0, 60); Add(ETCSpot::Relax, 2, 40, 0, TEXT("SitTalk"), ETCRoom::Recreation, 0, 60); }
		else if (Id == TEXT("Table")) for (int32 s = -1; s <= 1; s += 2) for (int32 k = -1; k <= 1; k += 2) Add(ETCSpot::Eat, s * 73, k * 45, s > 0 ? 180 : 0, TEXT("SitEat"), ETCRoom::Cafeteria, 0, s * 50);
		else if (Id == TEXT("Arcade")) Add(ETCSpot::Relax, 82, 0, 180, TEXT("Console"), ETCRoom::Recreation);
		else if (Id == TEXT("Statue")) Add(ETCSpot::Relax, 190, 0, 180, TEXT("Pray"), ETCRoom::Recreation);
		break;
	default: break;
	}
}

// ------------------------------------------------------------------ turrets
FVector ATCBuildable::MuzzlePoint() const
{
	if (Def && Def->Func == ETCFunc::Tesla) return GetActorLocation() + FVector(0, 0, 330);
	if (!Head->GetStaticMesh()) return Mesh->Bounds.Origin;
	const FBox B = Head->GetStaticMesh()->GetBoundingBox();
	return Head->GetComponentTransform().TransformPosition(FVector(B.Max.X + 4, 0, B.Max.Z * .5));
}

FVector ATCBuildable::SightPoint() const { return GetActorLocation() + HeadAt + FVector(0, 0, Def && Def->Func == ETCFunc::Tesla ? 320 : 35); }

bool ATCBuildable::TooLow(const FVector& P) const
{
	// 25 degrees down and no further, measured from the height of a gun, so that a tall Tesla tower on the ground keeps its feet clean
	const FVector A = GetActorLocation() + FVector(0, 0, 130);
	return A.Z - P.Z > .466 * FVector::Dist2D(A, P);
}

void ATCBuildable::TickTurret(float Dt)
{
	ATCGameState* GS = ATCGameState::Get(this);
	ATCTrollgeManager* TM = GS ? GS->Trolls : nullptr;
	if (!TM || !Works()) return;
	SeekWait -= Dt;
	FireWait -= Dt;
	const float Range = Def->Range * 100.f * (GS->HasTech(TEXT("def_ai")) ? 1.3f : 1.f) * (GS->IsNight() ? .85f : 1.f);
	const FVector Eye = SightPoint();
	if (SeekWait <= 0.f)
	{
		SeekWait = TC::Rnd(.22f, .34f);
		const double Min = Def->Id == TEXT("TurretMissile") ? 1200.0 : 0.0;
		const bool bBig = Def->Id == TEXT("TurretRail") || Def->Id == TEXT("TurretCannon");
		FoeId = TM->PickFoe(Eye, Range, FoeId, LookFrom, 5, [&](int32 I)
		{
			const double D = FVector::Dist(FVector(TM->Trolls[I].P), Eye);
			return D < Min || TooLow(TM->AimPoint(I)) ? -1.0 : D * (bBig && TM->Trolls[I].Phase == ETCPhase::Tangled ? .3 : 1.0);
		}, [&](int32 I) { return TM->ClearLine(Eye, TM->AimPoint(I), this); });
	}
	const int32 I = FoeId ? TM->IndexOf(FoeId) : INDEX_NONE;
	const FTCTroll* T = TM->At(I);
	if (!T || T->Hp <= 0 || !ATCTrollgeManager::IsHostile(T->Phase))
	{
		FoeId = 0;
		Aim.X += FMath::Sin(GetWorld()->GetTimeSeconds() * .35f + GetUniqueID() % 7) * 16.f * Dt;
		Aim.Y = FMath::FInterpTo(Aim.Y, 0.f, Dt, 1.f);
		return;
	}
	const FVector P = TM->AimPoint(I);
	// the last look is up to a third of a second old, and they are quick
	auto InView = [&] { if (!TooLow(P) && TM->ClearLine(Eye, P, this)) return true; FoeId = 0; SeekWait = 0.f; return false; };
	if (Def->Func == ETCFunc::Tesla)
	{
		if (FireWait <= 0.f && InView())
		{
			FireWait = 60.f / Def->Rpm;
			// chain through the crowd
			TArray<FVector_NetQuantize> Pts = {MuzzlePoint()};
			TSet<int32> Done;
			int32 Cur = I;
			for (int32 k = 0; k < 8 && Cur != INDEX_NONE; ++k)
			{
				Done.Add(Cur);
				const FVector At = TM->AimPoint(Cur);
				Pts.Add(At);
				TArray<int32> L;
				TM->InRadius(At, 900.f, L);
				TM->Damage(Cur, Def->Param * FMath::Pow(.86f, float(k)), At, this, TCDmg_Shock);
				Cur = INDEX_NONE;
				for (int32 J : L) if (!Done.Contains(J) && TM->Trolls.IsValidIndex(J) && ATCTrollgeManager::IsHostile(TM->Trolls[J].Phase) && TM->Trolls[J].Hp > 0 && TM->ClearLine(At, TM->AimPoint(J), this)) { Cur = J; break; }
			}
			MulticastArc(Pts);
		}
		return;
	}
	const FVector D = P - (Head->GetComponentLocation() + FVector(0, 0, 30));
	const FRotator R = (GetActorQuat().Inverse() * D.ToOrientationQuat()).Rotator();
	const float Slew = Def->Id == TEXT("TurretRail") ? 70.f : 210.f;
	Aim.X = FMath::FixedTurn(Aim.X, float(R.Yaw), Slew * Dt);
	Aim.Y = FMath::FInterpConstantTo(Aim.Y, FMath::Clamp(float(R.Pitch), -30.f, 75.f), Dt, Slew);
	const bool bOnTarget = FMath::Abs(FRotator::NormalizeAxis(R.Yaw - Aim.X)) < 6.f && FMath::Abs(R.Pitch - Aim.Y) < 8.f;
	if (FireWait > 0.f || !bOnTarget || !InView()) return;
	if (TM->bTally) { float& Low = TM->Tally.FindOrAdd(TEXT("~steepest shot of a sentry, degrees down")); Low = FMath::Max(Low, float(-(P - Head->GetComponentLocation()).Rotation().Pitch)); }
	const int32 Rounds = Def->Rpm > 900 ? 3 : 1;
	FireWait = 60.f / Def->Rpm * Rounds;
	const FVector M = MuzzlePoint();
	const bool bAmmo = !Office || !Office->IsHQ() || Office->Stock[ETCRes::Ammo] > 0;
	const bool bBullets = Def->Id != TEXT("TurretLaser") && Def->Func != ETCFunc::FlameTurret;
	if (bBullets && !bAmmo) { FireWait = 1.f; return; }
	if (bBullets && Office && Office->IsHQ()) Office->Stock[ETCRes::Ammo] = FMath::Max(0.f, Office->Stock[ETCRes::Ammo] - Rounds * (Def->Splash > 0 ? .8f : .09f));
	if (Def->Id == TEXT("TurretMissile"))
	{
		for (int32 k = 0; k < 2; ++k)
		{
			const FVector Dir = (Head->GetForwardVector() + FVector(0, 0, .55f) + Head->GetRightVector() * (k ? .18f : -.18f)).GetSafeNormal();
			ATCProjectile::Launch(GetWorld(), ATCProjectile::Missile, M + Head->GetRightVector() * (k ? 40 : -40), Dir * 2600.f, Def->Param, Def->Splash * 100, this, FoeId);
		}
		MulticastFire(M + Head->GetForwardVector() * 300, 1);
		return;
	}
	if (Def->Func == ETCFunc::FlameTurret)
	{
		TArray<int32> L;
		TM->InRadius(M, Range, L);
		const FVector F = Head->GetForwardVector();
		TArray<uint32> Ids;
		for (int32 J : L) if (FVector::DotProduct((TM->AimPoint(J) - M).GetSafeNormal(), F) > .86f && TM->ClearLine(Eye, TM->AimPoint(J), this)) Ids.Add(TM->Trolls[J].Id);
		for (uint32 X : Ids) { const int32 J = TM->IndexOf(X); if (J != INDEX_NONE) TM->Damage(J, Def->Param, M, this, TCDmg_Fire); }
		MulticastFire(M + F * Range, 2);
		return;
	}
	const float Dist = D.Size();
	const float Acc = Def->Id == TEXT("TurretLaser") || Def->Id == TEXT("TurretRail") ? 1.f : FMath::Clamp(1.05f - Dist / (Range * 1.7f), .3f, .97f);
	const bool bHit = FMath::FRand() < Acc;
	const FVector End = bHit ? P : P + FMath::VRand() * 120.f;
	if (Def->Splash > 0) TM->Explode(End, Def->Splash * 100, Def->Param, this);
	else if (bHit) TM->Damage(I, Def->Param * Rounds * (GS->HasTech(TEXT("wpn_ap")) && bBullets ? 1.25f : 1.f), M, this, Def->Id == TEXT("TurretLaser") ? TCDmg_Fire : 0);
	MulticastFire(End, Def->Id == TEXT("TurretLaser") ? 3 : Def->Id == TEXT("TurretRail") ? 4 : Def->Splash > 0 ? 5 : 0);
}

void ATCBuildable::MulticastFire_Implementation(FVector_NetQuantize End, uint8 Kind)
{
	UTCFx* Fx = UTCFx::Get(this);
	if (!Fx || !Def) return;
	const FVector M = MuzzlePoint(), D = (FVector(End) - M).GetSafeNormal();
	Heat = 1.f;
	switch (Kind)
	{
	case 1: Fx->Muzzle(M, D, 2.f, FLinearColor(1.f, .6f, .3f)); Fx->PlayAt(TEXT("Rocket"), M, .9f, 1.f, 12000.f); break;
	case 2: for (int32 i = 0; i < 3; ++i) Fx->Flame(M, (D + FMath::VRand() * .10f) * TC::Rnd(1300.f, 1900.f)); if (SleepWait <= 0.f) { SleepWait = .5f; Fx->PlayAt(TEXT("Flame"), M, .8f, 1.f, 4000.f); } break;
	case 3: Fx->Beam(M, End, FLinearColor(1.f, .10f, .06f) * 3.f, 5.f, .09f); Fx->Impact(End, -D, ETCImpact::Ink, .7f); Fx->PlayAt(TEXT("Laser"), M, .45f, TC::Rnd(.95f, 1.05f), 5000.f); break;
	case 4: Fx->Beam(M, End, FLinearColor(.25f, .65f, 1.f) * 5.f, 16.f, .5f); Fx->Muzzle(M, D, 3.5f, FLinearColor(.4f, .7f, 1.f)); Fx->Explosion(End, 200.f); Fx->PlayAt(TEXT("Railgun"), M, 1.f, .8f, 26000.f); break;
	case 5: Fx->Muzzle(M, D, 2.2f, FLinearColor(1.f, .7f, .35f)); Fx->Tracer(M, End, FLinearColor(1.f, .6f, .25f), 4.f); Fx->Explosion(End, 240.f); Fx->PlayAt(TEXT("Cannon"), M, .8f, 1.2f, 14000.f); break;
	default: Fx->Muzzle(M, D, 1.f, FLinearColor(1.f, .75f, .35f)); Fx->Tracer(M, End, FLinearColor(1.f, .75f, .35f), 2.f); Fx->Impact(End, -D, ETCImpact::Dirt, .8f); Fx->PlayAt(Def->Sound, M, .7f, TC::Rnd(.94f, 1.06f), 9000.f); break;
	}
}

void ATCBuildable::MulticastArc_Implementation(const TArray<FVector_NetQuantize>& Pts)
{
	UTCFx* Fx = UTCFx::Get(this);
	if (!Fx || Pts.Num() < 2) return;
	for (int32 i = 1; i < Pts.Num(); ++i) Fx->Arc(Pts[i - 1], Pts[i], FLinearColor(.5f, .75f, 1.f) * 4.f, 6.f);
	Fx->Light(Pts[0], FLinearColor(.5f, .75f, 1.f), 5000.f, 1800.f, .2f);
	Fx->PlayAt(TEXT("Tesla"), Pts[0], .9f, TC::Rnd(.9f, 1.1f), 9000.f);
}

// ------------------------------------------------------------------ fields, mines, lights
void ATCBuildable::TickField(float Dt)
{
	FieldWait -= Dt;
	if (FieldWait > 0.f) return;
	FieldWait = .4f;
	ATCTrollgeManager* TM = ATCTrollgeManager::Get(this);
	if (!TM || !Works()) return;
	const FVector P = GetActorLocation();
	switch (Def->Func)
	{
	case ETCFunc::Sonic: TM->AddSlowField(P, Def->Param * 100.f, Def->Param2); break;
	case ETCFunc::Barbed:
	{
		TArray<int32> L;
		TM->InRadius(P, 190.f, L);
		TM->AddSlowField(P, 200.f, .55f);
		TArray<uint32> Ids;
		for (int32 I : L) if (ATCTrollgeManager::IsHostile(TM->Trolls[I].Phase)) Ids.Add(TM->Trolls[I].Id);
		for (uint32 X : Ids) { const int32 I = TM->IndexOf(X); if (I != INDEX_NONE) TM->Damage(I, Def->Param * .4f, P, nullptr, 0); Hp -= 1.f; }
		if (Hp <= 0) { FTCHit H; H.Damage = 1; Hp = .5f; TCDamage(H); }
		break;
	}
	case ETCFunc::Repeller:
	{
		TArray<int32> L;
		TM->InRadius(P, Def->Param * 100.f, L);
		for (int32 I : L)
		{
			FTCTroll& T = TM->Trolls[I];
			if (T.Phase == ETCPhase::Docile && T.Group == INDEX_NONE)
			{
				const FVector2D D = (FVector2D(T.P.X, T.P.Y) - FVector2D(P)).GetSafeNormal();
				T.Goal = FVector2f(T.P.X, T.P.Y) + FVector2f(D) * 6000.f;
			}
		}
		break;
	}
	case ETCFunc::Mine:
		if (TM->Nearest(P, 260.f, true) != INDEX_NONE)
		{
			TM->Explode(P, Def->Param2 * 100.f, Def->Param, this);
			FTCHit H;
			H.Damage = 9999;
			TCDamage(H);
		}
		break;
	case ETCFunc::MedStation:
		if (Office)
		{
			for (const auto& A : Office->Actors)
			{
				if (A.Value.IsValid() && A.Value->HealthPct < 95 && FVector::DistSquared(A.Value->GetActorLocation(), P) < FMath::Square(420.f) && Office->Stock[ETCRes::Medicine] > 0)
				{
					A.Value->Heal(.35f);
					Office->Stock[ETCRes::Medicine] -= .004f;
				}
			}
		}
		break;
	default: break;
	}
}

void ATCBuildable::Visuals(float Dt)
{
	const ATCGameState* GS = ATCGameState::Get(this);
	const bool bLive = Works();
	const float T = GetWorld()->GetTimeSeconds();
	SleepWait -= Dt;
	Heat = FMath::Max(0.f, Heat - Dt * 7.f);
	if (Head->GetStaticMesh())
	{
		if (Def->Func == ETCFunc::Wind)
		{
			Spin = FMath::FInterpTo(Spin, bLive ? (GS && GS->Weather == ETCWeather::Storm ? 260.f : 110.f) : 0.f, Dt, .6f);
			Head->AddLocalRotation(FRotator(0, 0, Spin * Dt));
		}
		else if (Def->Func == ETCFunc::Searchlight) Head->SetRelativeRotation(FRotator(-7, FMath::Sin(T * .32f + GetUniqueID() % 9) * 62.f, 0));
		else
		{
			AimShown.X += FMath::FindDeltaAngleDegrees(AimShown.X, Aim.X) * FMath::Min(1.f, Dt * 14.f);
			AimShown.Y = FMath::FInterpTo(AimShown.Y, Aim.Y, Dt, 14.f);
			const FRotator R(AimShown.Y, AimShown.X, 0);
			Head->SetRelativeLocationAndRotation(HeadAt - R.Vector() * Heat * (Def->Splash > 0 || Def->Id == TEXT("TurretRail") ? 18.f : 4.f), R);
		}
	}
	const float Night = GS && GS->Sky ? GS->Sky->NightFactor : 0.f;
	for (ULocalLightComponent* L : Glow)
	{
		const bool bAlways = Def->Func == ETCFunc::Campfire || Def->Func == ETCFunc::Shield || Def->Func == ETCFunc::Reactor || Id == TEXT("NeonSign") || Id == TEXT("Singularity");
		const bool bShow = bLive && (bAlways || Night > .25f || (Office && Office->IsInside(GetActorLocation())));
		if (L->IsVisible() != bShow) L->SetVisibility(bShow);
		if (bShow && Def->Func == ETCFunc::Campfire) L->SetIntensity(2600.f * (.75f + .35f * FMath::PerlinNoise1D(T * 6.f + GetUniqueID() % 31)));
	}
	if (Def->Func == ETCFunc::Campfire && bLive && SleepWait <= 0.f)
	{
		SleepWait = .09f;
		if (UTCFx* Fx = UTCFx::Get(this)) Fx->Flame(GetActorLocation() + FVector(TC::Rnd(-12, 12), TC::Rnd(-12, 12), 70), FVector(0, 0, TC::Rnd(60, 130)));
	}
	if (Extra && Extra->GetStaticMesh()) Extra->SetRelativeLocationAndRotation(FVector(0, 0, 50 + 5 * FMath::Sin(T)), FRotator(0, T * 10, 0));
	if (Hum) { const bool bPlay = bLive; if (Hum->IsPlaying() != bPlay) bPlay ? Hum->Play() : Hum->Stop(); }
}

void ATCBuildable::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!Def) { Build(); return; }
	if (Key && !bListed && Office) { bListed = true; Office->Moved.AddUnique(this); }
	if (HasAuthority() && Hp > 0.f)
	{
		if (IsTurret()) TickTurret(Dt);
		else TickField(Dt);
	}
	if (GetNetMode() != NM_DedicatedServer) Visuals(Dt);
	// parts have nothing to do each frame
	if (Def->bPart && !bLoose) SetActorTickInterval(1.f);
}
