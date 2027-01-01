#include "TCVehicle.h"
#include "TCCommand.h"
#include "TrollgeCivilization.h"
#include "TCBuildable.h"
#include "TCCatalog.h"
#include "TCCharacter.h"
#include "TCFx.h"
#include "TCGameState.h"
#include "TCNpc.h"
#include "TCOffice.h"
#include "TCProjectile.h"
#include "TCRope.h"
#include "TCSky.h"
#include "TCTerrain.h"
#include "TCTrollge.h"
#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "Net/UnrealNetwork.h"

namespace
{
	FVector SocketAt(const UStaticMeshComponent* C, const TCHAR* N, const FVector& Else)
	{
		const UStaticMeshSocket* S = C && C->GetStaticMesh() ? C->GetStaticMesh()->FindSocket(N) : nullptr;
		return S ? S->RelativeLocation : Else;
	}
}

ATCVehicle::ATCVehicle()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	bAlwaysRelevant = true;
	SetReplicateMovement(true);
	SetNetUpdateFrequency(30.f);
	AutoPossessAI = EAutoPossessAI::Disabled;
	Body = CreateDefaultSubobject<UBoxComponent>(TEXT("Body"));
	RootComponent = Body;
	Body->InitBoxExtent(FVector(200, 100, 60));
	Body->SetCollisionProfileName(TEXT("BlockAll"));
	Body->SetCollisionObjectType(ECC_Vehicle);
	Body->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Body->SetCollisionResponseToChannel(ECC_GameTraceChannel3, ECR_Block);
	Body->SetCanEverAffectNavigation(false);
	Body->SetHiddenInGame(true);
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Body);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCanEverAffectNavigation(false);
}

void ATCVehicle::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ATCVehicle, Id);
	DOREPLIFETIME(ATCVehicle, HpPct);
	DOREPLIFETIME(ATCVehicle, Seats);
	DOREPLIFETIME(ATCVehicle, Drive);
	DOREPLIFETIME(ATCVehicle, Aim);
	DOREPLIFETIME(ATCVehicle, bEngine);
	DOREPLIFETIME(ATCVehicle, bLights);
	DOREPLIFETIME(ATCVehicle, Label);
	DOREPLIFETIME(ATCVehicle, Base);
	DOREPLIFETIME(ATCVehicle, bForWork);
	DOREPLIFETIME(ATCVehicle, Haul);
	DOREPLIFETIME(ATCVehicle, Cargo);
}

ATCVehicle* ATCVehicle::Spawn(UWorld* W, FName Id, const FVector& At, float Yaw)
{
	const FTCVehicleDef* D = TCCat::Vehicle(Id);
	if (!W || !D) return nullptr;
	FActorSpawnParameters SP;
	SP.bDeferConstruction = true;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FTransform T(FRotator(0, Yaw, 0), At + FVector(0, 0, D->BoxZ * 100 + 25));
	ATCVehicle* V = W->SpawnActor<ATCVehicle>(ATCVehicle::StaticClass(), T, SP);
	V->Id = Id;
	V->FinishSpawning(T);
	return V;
}

void ATCVehicle::BeginPlay()
{
	Super::BeginPlay();
	Setup();
	if (HasAuthority())
	{
		if (Def) Hp = Def->Hp;
		if (ATCGameState* GS = ATCGameState::Get(this)) GS->RegisterTarget(this);
	}
}

void ATCVehicle::EndPlay(const EEndPlayReason::Type Reason)
{
	if (HasAuthority()) for (AActor* A : TArray<TObjectPtr<AActor>>(Seats)) if (A) Leave(A);
	Super::EndPlay(Reason);
}

void ATCVehicle::OnRep_Id() { Setup(); }

void ATCVehicle::Setup()
{
	if (Id.IsNone() || BuiltId == Id) return;
	BuiltId = Id;
	Def = TCCat::Vehicle(Id);
	if (!Def) return;
	const FString B = FString::Printf(TEXT("Vehicles/SM_Veh_%s"), *Id.ToString());
	const float Cz = Def->BoxZ * 100.f;
	Body->SetBoxExtent(Def->Box * 50.f);
	Mesh->SetStaticMesh(TCCat::Mesh(B));
	Mesh->SetRelativeLocation(FVector(0, 0, -Cz));
	auto Part = [&](const FString& M, USceneComponent* On, const FVector& At) -> UStaticMeshComponent*
	{
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
		C->SetCanEverAffectNavigation(false);
		C->SetStaticMesh(TCCat::Mesh(M));
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetupAttachment(On);
		C->SetRelativeLocation(At);
		C->RegisterComponent();
		return C;
	};
	for (const FVector2D& W : Def->Wheels)
	{
		for (int32 s = -1; s <= 1; s += 2)
		{
			FWheel& Q = Wheel.AddDefaulted_GetRef();
			Q.P = FVector(W.X * 100, W.Y * 100 * s, Def->WheelRadius * 100);
			Q.bSteer = Def->Kind == ETCVehicleKind::Wheeled && W.X > (Def->Wheels.Num() > 2 ? .8f : 0.f);
			UStaticMeshComponent* C = Part(B + TEXT("_Wheel"), Mesh, Q.P);
			C->SetRelativeRotation(FRotator(0, s > 0 ? 0 : 180, 0));
			WheelMesh.Add(C);
		}
	}
	Aim.SetNum(Def->Guns.Num());
	AimShown.SetNum(Def->Guns.Num());
	Cool.Init(0.f, Def->Guns.Num());
	UStaticMeshComponent* Shared = nullptr;
	int32 Side = 0;
	for (int32 i = 0; i < Def->Guns.Num(); ++i)
	{
		const FTCVehicleGun& G = Def->Guns[i];
		if (G.bTurret)
		{
			if (!Shared)
			{
				Shared = Part(B + TEXT("_Turret"), Mesh, SocketAt(Mesh, TEXT("Turret"), G.Mount * 100));
				TurretMesh.Add(Shared);
				GunMesh.Add(Part(B + TEXT("_Gun"), Shared, SocketAt(Shared, TEXT("Gun"), FVector(40, 0, 20))));
			}
			else { UStaticMeshComponent* First = GunMesh[0]; TurretMesh.Add(Shared); GunMesh.Add(First); }
		}
		else
		{
			++Side;
			TurretMesh.Add(nullptr);
			const FVector At = SocketAt(Mesh, *FString::Printf(TEXT("Gun%d"), Side), G.Mount * 100);
			GunMesh.Add(G.Id == TEXT("Rockets") ? nullptr : Part(B + (Id == TEXT("Hovership") ? TEXT("_SideGun") : TEXT("_Gun")), Mesh, At));
		}
	}
	if (Def->Kind == ETCVehicleKind::Heli)
	{
		Rotor = Part(B + TEXT("_Rotor"), Mesh, SocketAt(Mesh, TEXT("Rotor"), Def->Rotor * 100));
		TailRotor = Part(B + TEXT("_TailRotor"), Mesh, SocketAt(Mesh, TEXT("TailRotor"), Def->TailRotor * 100));
	}
	for (int32 i = 0; i < Def->Seats; ++i) EyeAt.Add(SocketAt(Mesh, *FString::Printf(TEXT("Eye%d"), i), Def->DriverEye * 100));
	if (Id == TEXT("Quad")) EyeAt[0] = Def->DriverEye * 100;                 // sit back so the handlebars are in view
	if (GetNetMode() != NM_DedicatedServer)
	{
		for (int32 i = 0; i < 2; ++i)
		{
			const FString N = FString::Printf(TEXT("Light%d"), i);
			if (!Mesh->DoesSocketExist(*N)) continue;
			USpotLightComponent* L = NewObject<USpotLightComponent>(this);
			L->SetupAttachment(Mesh);
			L->SetRelativeLocationAndRotation(SocketAt(Mesh, *N, FVector::ZeroVector) + FVector(6, 0, 0), FRotator(IsAir() ? -26 : -5, 0, 0));
			L->SetIntensityUnits(ELightUnits::Lumens);
			L->SetIntensity(IsAir() ? 40000.f : 14000.f);
			L->SetAttenuationRadius(IsAir() ? 9000.f : 5200.f);
			L->SetOuterConeAngle(34.f);
			L->SetInnerConeAngle(14.f);
			L->SetLightColor(FLinearColor(1.f, .93f, .80f));
			L->SetVolumetricScatteringIntensity(1.2f);
			L->RegisterComponent();
			Beams.Add(L);
		}
		if (UTCFx* Fx = UTCFx::Get(this)) { Motor = Fx->Loop(Def->Engine, Body, .8f, IsAir() ? 22000.f : 9000.f); if (Motor) Motor->Stop(); }
	}
	// bumpers, axles and landing gear reach lower than the body: they are solid, too
	if (const UStaticMesh* M = Mesh->GetStaticMesh())
	{
		const FBox Bb = M->GetBoundingBox();
		const double Top = Cz - Def->Box.Z * 50.0 + 10.0, Low = IsAir() ? Bb.Min.Z + 1.0 : FMath::Max(24.0, Def->WheelRadius * 78.0);
		if (Top - Low > 16.0)
		{
			UPhysicalMaterial* Slip = NewObject<UPhysicalMaterial>(this);
			Slip->Friction = .08f;
			Slip->Restitution = 0.f;
			Slip->Density = .01f;
			Slip->bOverrideFrictionCombineMode = true;
			Slip->FrictionCombineMode = EFrictionCombineMode::Min;
			const double X0 = IsAir() ? -Def->Box.X * 32.0 : FMath::Max(Bb.Min.X - 6.0, -Def->Box.X * 64.0), X1 = IsAir() ? Def->Box.X * 32.0 : FMath::Min(Bb.Max.X + 6.0, Def->Box.X * 64.0);
			Skid = NewObject<UBoxComponent>(this);
			Skid->SetupAttachment(Body);
			Skid->InitBoxExtent(FVector((X1 - X0) * .5, IsAir() ? Def->Box.Y * 40.0 : FMath::Clamp(Bb.GetExtent().Y + 2.0, Def->Box.Y * 50.0, Def->Box.Y * 64.0), (Top - Low) * .5));
			Skid->SetRelativeLocation(FVector((X0 + X1) * .5, 0, (Top + Low) * .5 - Cz));
			Skid->SetCollisionProfileName(TEXT("BlockAll"));
			Skid->SetCollisionObjectType(ECC_Vehicle);
			Skid->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
			Skid->SetCanEverAffectNavigation(false);
			Skid->SetHiddenInGame(true);
			Skid->SetPhysMaterialOverride(Slip);
			Skid->RegisterComponent();
		}
	}
	Body->SetUseCCD(true);                                                 // a thin drone would pass through the ground between two steps
	Body->SetMassOverrideInKg(NAME_None, Def->Mass, true);
	Body->SetCenterOfMass(FVector(0, 0, IsAir() ? 0.f : -Def->Box.Z * 38.f - 18.f));
	Body->SetAngularDamping(IsAir() ? 2.2f : 1.1f);
	Body->SetLinearDamping(.04f);
	Body->SetSimulatePhysics(HasAuthority());
	if (Skid && HasAuthority() && !Skid->IsWelded()) Skid->WeldTo(Body);
	Body->SetMaxDepenetrationVelocity(NAME_None, 350.f);                   // rough ground pushes, it does not throw
	Body->SetPhysicsMaxAngularVelocityInDegrees(IsAir() ? 220.f : 260.f);
	if (HasAuthority() && Seats.Num() == 0) Seats.SetNum(Def->Seats);
	NetP = GetActorLocation();
	NetQ = GetActorQuat();
	OnRep_Cargo();
}

// ------------------------------------------------------------------ supplies
float ATCVehicle::Hold() const { return Def ? Def->Cargo : 0.f; }

void ATCVehicle::SetCargo(const FTCStock& S)
{
	Cargo = S;
	OnRep_Cargo();
	ForceNetUpdate();
}

/** The bed fills up with crates, barrels and ammunition boxes according to what is on board. */
void ATCVehicle::OnRep_Cargo()
{
	if (!Def || GetNetMode() == NM_DedicatedServer) return;
	for (UStaticMeshComponent* C : Crates) if (C) C->DestroyComponent();
	Crates.Reset();
	const float All = Cargo.Bulk();
	if (All < 1.f || Def->Crates.Num() == 0) return;
	const int32 N = FMath::Clamp(FMath::CeilToInt32(Def->Crates.Num() * All / FMath::Max(1.f, Def->Cargo)), 1, Def->Crates.Num());
	for (int32 i = 0; i < N; ++i)
	{
		// the i-th crate stands for the i-th part of the load
		float At = (i + .5f) / N * All;
		int32 R = 1;
		for (; R < 7; ++R) { const float B = R == 6 ? 0.f : Cargo.V[R]; if (At <= B) break; At -= B; }
		const bool bWater = R == int32(ETCRes::Water), bAmmo = R == int32(ETCRes::Ammo);
		UStaticMesh* M = TCCat::Mesh(bWater ? TEXT("Objects/SM_Obj_Barrel") : bAmmo ? TEXT("Objects/SM_Obj_AmmoCrate") : TEXT("Objects/SM_Obj_Crate"));
		if (!M) continue;
		const FVector4f& Q = Def->Crates[i];
		const FVector Z = M->GetBoundingBox().GetSize();
		const double K = Q.W * 100.0 / FMath::Max(1.0, FMath::Max(Z.X, Z.Y));
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
		C->SetCanEverAffectNavigation(false);
		C->SetStaticMesh(M);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetupAttachment(Mesh);
		C->SetRelativeTransform(FTransform(FRotator(0, (i * 47) % 14 - 7, 0), FVector(Q.X, Q.Y, Q.Z) * 100.0, FVector(K)));
		C->RegisterComponent();
		Crates.Add(C);
	}
}

bool ATCVehicle::IsAir() const { return Def && (Def->Kind == ETCVehicleKind::Heli || Def->Kind == ETCVehicleKind::Hover || Def->Kind == ETCVehicleKind::Drone); }
FVector ATCVehicle::TCAimPoint() const { return GetActorLocation(); }
float ATCVehicle::TCRadius() const { return Def ? Def->Box.Y * 55.f + 60.f : 150.f; }
float ATCVehicle::Altitude() const
{
	const UTCTerrain* T = UTCTerrain::Get(this);
	const FVector P = GetActorLocation();
	return T && Def ? float(P.Z - Def->BoxZ * 100 - T->Height(P.X, P.Y)) : 0.f;
}

// ------------------------------------------------------------------ seats
int32 ATCVehicle::NumRiders() const
{
	int32 N = 0;
	for (const AActor* A : Seats) N += A != nullptr;
	return N;
}

int32 ATCVehicle::FreeSeat(bool bDriver) const
{
	for (int32 i = bDriver ? 0 : 1; i < Seats.Num(); ++i) if (!Seats[i]) return i;
	return INDEX_NONE;
}

bool ATCVehicle::Enter(AActor* Who, int32 Wish)
{
	if (!HasAuthority() || !Who || Hp <= 0.f || SeatOf(Who) != INDEX_NONE) return false;
	const bool bPlayer = Who->IsA<ATCCharacter>();
	int32 S = Seats.IsValidIndex(Wish) && !Seats[Wish] ? Wish : FreeSeat(bPlayer);
	if (S == INDEX_NONE && bPlayer)
	{
		// a Director outranks the driver
		for (int32 i = 0; i < Seats.Num(); ++i) if (ATCNpc* N = Cast<ATCNpc>(Seats[i])) { Leave(N); S = i; break; }
	}
	if (S == INDEX_NONE) return false;
	Seats[S] = Who;
	bAuto = false;
	SetRail(false);
	SetActorTickInterval(0.f);                                           // a parked one hardly ticks at all
	WatchT = 0.f;
	if (ATCCharacter* C = Cast<ATCCharacter>(Who)) C->EnterVehicle(this, S);
	else if (ATCNpc* N = Cast<ATCNpc>(Who)) N->Board(this, S);
	PlaceRider(Who, S);
	if (S == 0) bEngine = true;
	Idle = 0;
	OnRep_Seats();
	ForceNetUpdate();
	return true;
}

FVector ATCVehicle::ExitPoint(int32 Seat) const
{
	const FVector C = GetActorLocation(), R = GetActorRightVector().GetSafeNormal2D(), F = GetActorForwardVector().GetSafeNormal2D();
	const float W = Def ? Def->Box.Y * 50 + 85 : 200.f, L = Def ? Def->Box.X * 50 + 110 : 300.f;
	const float Along = Seat < 2 ? 40.f : -40.f - (Seat / 2) * 70.f;
	const UTCTerrain* T = UTCTerrain::Get(this);
	const FVector Try[] = {C + (Seat % 2 ? R : -R) * W + F * Along, C + (Seat % 2 ? -R : R) * W + F * Along, C - F * L, C + F * L};
	for (const FVector& P : Try)
	{
		FHitResult H;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(VehExit), false, this);
		const FVector Top(P.X, P.Y, C.Z + 60);
		if (GetWorld()->LineTraceTestByChannel(C + FVector(0, 0, 40), Top, ECC_Visibility, Q)) continue;
		if (GetWorld()->LineTraceSingleByChannel(H, Top, Top - FVector(0, 0, 900), ECC_Visibility, Q)) return H.ImpactPoint;
		if (T && C.Z - T->Height(P.X, P.Y) < 900) return T->Ground(P.X, P.Y);
		return Top;
	}
	return C + FVector(0, 0, 220);
}

void ATCVehicle::Leave(AActor* Who)
{
	const int32 S = SeatOf(Who);
	if (!HasAuthority() || S == INDEX_NONE) return;
	Seats[S] = nullptr;
	const FVector At = ExitPoint(S);
	if (S == 0) { Drive = FTCDrive(); Drive.bBrake = true; bEngine = IsAir() && Altitude() > 250; }
	Who->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	if (ATCCharacter* C = Cast<ATCCharacter>(Who)) C->LeaveVehicle(At);
	else if (ATCNpc* N = Cast<ATCNpc>(Who)) N->Unboard(At);
	OnRep_Seats();
	ForceNetUpdate();
}

void ATCVehicle::SwitchSeat(AActor* Who, int32 To)
{
	const int32 S = SeatOf(Who);
	if (!HasAuthority() || S == INDEX_NONE || !Seats.IsValidIndex(To) || To == S) return;
	AActor* Other = Seats[To];
	if (Other && Other->IsA<ATCCharacter>()) return;
	Seats[To] = Who;
	Seats[S] = Other;
	if (ATCCharacter* C = Cast<ATCCharacter>(Who)) C->Seat = int8(To);
	if (ATCNpc* N = Cast<ATCNpc>(Other)) { N->Seat = int8(S); PlaceRider(N, S); }
	PlaceRider(Who, To);
	if (S == 0) { Drive = FTCDrive(); }
	OnRep_Seats();
	ForceNetUpdate();
}

void ATCVehicle::DeployAll(bool bGuard)
{
	// squads take up position beside the vehicle instead of climbing back in after their leader
	TSet<int32> Out;
	for (const AActor* A : Seats) if (const ATCNpc* N = Cast<ATCNpc>(A)) if (N->SquadId) Out.Add(N->SquadId);
	int32 k = 0;
	for (int32 SquadNo : Out)
	{
		const FVector Side = GetActorRightVector() * ((k & 1 ? -1.0 : 1.0) * (TCRadius() + 500.0)) + GetActorForwardVector() * (300.0 * (k / 2));
		const UTCTerrain* T = UTCTerrain::Get(this);
		const FVector P = GetActorLocation() + Side;
		if (UTCCommand* C = UTCCommand::Get(this)) C->Order(SquadNo, ETCSquadOrder::MoveTo, T ? T->Ground(P.X, P.Y) : P, GetActorRotation().Yaw);
		++k;
	}
	for (int32 i = 0; i < Seats.Num(); ++i)
	{
		if (ATCNpc* N = Cast<ATCNpc>(Seats[i]))
		{
			Leave(N);
			if (bGuard && !N->SquadId) N->OrderHold(N->GetActorLocation(), true);
		}
	}
}

void ATCVehicle::PlaceRider(AActor* A, int32 S)
{
	if (!A || !Def || Def->Kind == ETCVehicleKind::Drone) return;
	const bool bInside = Id == TEXT("Tank") || (Id == TEXT("APC") && S != 1);
	const bool bStand = GunsOf(S).Num() > 0 && S != 0;
	const FVector Eye = EyeAt.IsValidIndex(S) ? EyeAt[S] : FVector(0, 0, 150);
	const float Up = A->IsA<ATCCharacter>() ? 88.f : 0.f;
	A->AttachToComponent(Mesh, FAttachmentTransformRules::KeepWorldTransform);
	A->SetActorRelativeLocation(Eye - FVector(4, 0, (bStand ? 158.f : 117.f) - Up));
	const float Yaw = !bStand && S > 1 && (Id == TEXT("Truck") || Id == TEXT("APC") || Id == TEXT("Hovership")) ? (Eye.Y > 0 ? -90.f : 90.f) : 0.f;
	A->SetActorRelativeRotation(FRotator(0, Yaw, 0));
	A->SetActorHiddenInGame(bInside);
}

void ATCVehicle::OnRep_Seats()
{
	for (int32 i = 0; i < Seats.Num(); ++i) if (Seats[i]) PlaceRider(Seats[i], i);
}

FTransform ATCVehicle::EyeTransform(int32 S) const
{
	const FVector E = EyeAt.IsValidIndex(S) ? EyeAt[S] : EyeAt.Num() ? EyeAt[0] : FVector(0, 0, 150);
	return FTransform(FQuat::Identity, E) * Mesh->GetComponentTransform();
}

TArray<int32> ATCVehicle::GunsOf(int32 S) const
{
	TArray<int32> L;
	if (Def) for (int32 i = 0; i < Def->Guns.Num(); ++i) if (Def->Guns[i].Seat == S) L.Add(i);
	return L;
}

// ------------------------------------------------------------------ guns
FVector ATCVehicle::GunMuzzle(int32 G) const
{
	if (!Def || !Def->Guns.IsValidIndex(G)) return GetActorLocation();
	const FTCVehicleGun& D = Def->Guns[G];
	if (D.Id == TEXT("Rockets"))
	{
		const bool bL = (GFrameCounter / 6) % 2 == 0;
		return Mesh->GetComponentTransform().TransformPosition(SocketAt(Mesh, bL ? TEXT("Gun1") : TEXT("Gun2"), D.Mount * 100) + FVector(70, 0, 0));
	}
	const UStaticMeshComponent* C = GunMesh.IsValidIndex(G) ? GunMesh[G].Get() : nullptr;
	if (!C) return GetActorLocation();
	const FVector M = SocketAt(C, TEXT("Muzzle"), FVector(120, 0, 0));
	return C->GetComponentTransform().TransformPosition(G > 0 && Def->Guns[0].bTurret && D.bTurret ? FVector(60, 24, 6) : M);
}

bool ATCVehicle::GunReady(int32 G) const { return Cool.IsValidIndex(G) && Cool[G] <= 0.f; }

void ATCVehicle::FireGun(int32 G, const FVector& Target, AActor* By)
{
	if (!HasAuthority() || !Def || !Def->Guns.IsValidIndex(G) || !GunReady(G) || Hp <= 0.f) return;
	const FTCVehicleGun& D = Def->Guns[G];
	ATCGameState* GS = ATCGameState::Get(this);
	const int32 Rounds = D.Rpm > 900 ? 3 : 1;
	Cool[G] = 60.f / D.Rpm * Rounds;
	ATCOffice* HQ = GS->HQ();
	const float Cost = (D.Splash > 4 ? 6.f : D.Splash > 0 ? 1.2f : .12f) * Rounds;
	if (HQ && !GS->Rules.bCreative)
	{
		if (HQ->Stock[ETCRes::Ammo] < Cost) { Cool[G] = .6f; return; }
		HQ->Stock[ETCRes::Ammo] -= Cost;
	}
	const FVector M = GunMuzzle(G);
	FVector Dir = (Target - M).GetSafeNormal();
	const float Buff = GS->HasTech(TEXT("wpn_ap")) ? 1.25f : 1.f;
	if (D.Id == TEXT("Cannon"))
	{
		ATCProjectile::Launch(GetWorld(), ATCProjectile::Shell, M + Dir * 40, Dir * 21000.f, D.Damage, D.Splash * 100, this);
		Body->AddImpulseAtLocation(-Dir * Def->Mass * 90.f, M);
		MulticastFire(uint8(G), M + Dir * 5000);
		GS->Trolls->AlertArea(M, 9000.f, this);
		return;
	}
	if (D.Id == TEXT("Rockets"))
	{
		Dir = (Dir + FMath::VRand() * .012f).GetSafeNormal();
		ATCProjectile::Launch(GetWorld(), ATCProjectile::Rocket, M, Dir * 9500.f + Velocity, D.Damage, D.Splash * 100, this);
		MulticastFire(uint8(G), M + Dir * 5000);
		return;
	}
	FVector End = Target;
	for (int32 k = 0; k < Rounds; ++k)
	{
		const FVector Q = (Dir + FMath::VRand() * (D.Splash > 0 ? .004f : .010f)).GetSafeNormal();
		const float R = 60000.f;
		FHitResult H;
		FCollisionQueryParams QP(SCENE_QUERY_STAT(VehGun), false, this);
		End = GetWorld()->LineTraceSingleByChannel(H, M, M + Q * R, TC::Shot, QP) ? H.ImpactPoint : M + Q * R;
		FTCTrollHit T;
		const bool bT = GS->Trolls->RayCast(M, End, 14.f, T);
		if (bT) End = T.Point;
		if (D.Splash > 0) GS->Trolls->Explode(End, D.Splash * 100, D.Damage * Buff, this);
		else if (bT) GS->Trolls->Damage(T.Index, D.Damage * Buff, M, this, T.bHead ? TCDmg_Head : 0);
	}
	MulticastFire(uint8(G), End);
	if (FMath::FRand() < .1f) GS->Trolls->AlertArea(M, 5000.f, this);
}

void ATCVehicle::MulticastFire_Implementation(uint8 G, FVector_NetQuantize End)
{
	UTCFx* Fx = UTCFx::Get(this);
	if (!Fx || !Def || !Def->Guns.IsValidIndex(G)) return;
	const FTCVehicleGun& D = Def->Guns[G];
	const FVector M = GunMuzzle(G), Dir = (FVector(End) - M).GetSafeNormal();
	if (!HasAuthority() && Cool.IsValidIndex(G)) Cool[G] = 60.f / D.Rpm * (D.Rpm > 900 ? 3 : 1);
	if (D.Id == TEXT("Cannon")) { Fx->Muzzle(M, Dir, 6.f, FLinearColor(1.f, .6f, .25f)); Fx->Smoke(M, 260, 1.6f, FLinearColor(.5f, .48f, .45f), .5f); Fx->Ring(M, 380, .25f, FLinearColor(1.f, .8f, .5f)); Fx->PlayAt(TEXT("Cannon"), M, 1.f, .7f, 40000.f); }
	else if (D.Id == TEXT("Rockets")) { Fx->Muzzle(M, Dir, 2.f, FLinearColor(1.f, .6f, .3f)); Fx->PlayAt(TEXT("Rocket"), M, .9f, 1.1f, 18000.f); }
	else
	{
		Fx->Muzzle(M, Dir, D.Splash > 0 ? 2.2f : 1.2f, FLinearColor(1.f, .7f, .3f));
		Fx->Tracer(M, End, FLinearColor(1.f, .62f, .25f), D.Splash > 0 ? 5.f : 2.5f);
		if (D.Splash > 0) Fx->Explosion(End, D.Splash * 90); else Fx->Impact(End, -Dir, ETCImpact::Dirt, 1.f);
		Fx->PlayAt(D.Splash > 0 ? FName(TEXT("Cannon")) : D.Id == TEXT("Minigun") ? FName(TEXT("Minigun")) : FName(TEXT("LMG")), M, .75f, D.Splash > 0 ? 1.45f : TC::Rnd(.9f, 1.f), 14000.f);
	}
}

void ATCVehicle::AutoTo(const FVector& P, float Stop)
{
	AutoGoal = P;
	AutoStop = Stop;
	bAuto = true;
	AutoTries = 0;
	AutoStuck = AutoBack = 0.f;
	Dodge = DodgeNow = 0.f;
	LaneFree = LaneSpeed = 1e9f;
	WatchT = 0.f;
	Route.Reset();
	const UTCTerrain* T = UTCTerrain::Get(this);
	if (IsAir() || !T) return;
	auto Near = [T](const FVector& Q) { int32 B = 0; for (int32 i = 1; i < T->Sites.Num(); ++i) if (FVector::DistSquared2D(T->Sites[i].Location, Q) < FVector::DistSquared2D(T->Sites[B].Location, Q)) B = i; return B; };
	const FVector At = GetActorLocation();
	const int32 To = Near(P);
	// leave from whichever neighbouring site gives the shortest way to a road
	TArray<FVector> Best;
	double BestL = 1e18;
	for (int32 From = 0; From < T->Sites.Num(); ++From)
	{
		TArray<FVector> R = T->RoadRoute(From, To);
		if (R.Num() < 2) continue;
		int32 K = 0;
		for (int32 i = 1; i < R.Num(); ++i) if (FVector::DistSquared2D(R[i], At) < FVector::DistSquared2D(R[K], At)) K = i;
		// across country is slow, and the further it is the worse the ground gets
		const double Off = FVector::Dist2D(R[K], At);
		double Ln = Off * 2.2 + FMath::Max(0.0, Off - 12000.0) * 7.0;
		for (int32 i = K + 1; i < R.Num(); ++i) Ln += FVector::Dist2D(R[i], R[i - 1]);
		if (Ln < BestL) { BestL = Ln; Best = R; Best.RemoveAt(0, K); }
	}
	TArray<FVector> L = {At};
	if (Best.Num() > 1 && FVector::Dist2D(At, P) > 9000.f) L.Append(Best);
	L.Add(P);
	// roads run to the middle of every site: swing around the buildings instead
	const double Ring = 6300.0;
	for (const FTCSiteDef& S : T->Sites)
	{
		const FVector C = S.Location;
		int32 A = INDEX_NONE, B = INDEX_NONE;
		for (int32 i = 0; i < L.Num(); ++i) if (FVector::DistSquared2D(L[i], C) < FMath::Square(Ring)) { if (A == INDEX_NONE) A = i; B = i; }
		if (A == INDEX_NONE) continue;
		const FVector In = A > 0 ? L[A - 1] : L[0], Out = B < L.Num() - 1 ? L[B + 1] : L.Last();
		const double A0 = FMath::Atan2(In.Y - C.Y, In.X - C.X), A1 = FMath::Atan2(Out.Y - C.Y, Out.X - C.X);
		const double Turn = FMath::FindDeltaAngleRadians(A0, A1);
		const int32 N = FMath::CeilToInt32(FMath::Abs(Turn) / .42);
		TArray<FVector> Arc;
		for (int32 k = 0; k <= N; ++k)
		{
			const double Q = A0 + Turn * k / FMath::Max(1, N);
			Arc.Add(T->Ground(C.X + FMath::Cos(Q) * Ring, C.Y + FMath::Sin(Q) * Ring));
		}
		const int32 From = A == 0 ? 1 : A, To2 = B == L.Num() - 1 ? L.Num() - 1 : B + 1;
		if (To2 > From) L.RemoveAt(From, To2 - From);
		L.Insert(Arc, From);
	}
	L.RemoveAt(0);
	// keep to the right, somebody may come the other way
	TArray<FVector> Mid = L;
	for (int32 i = 0; i < L.Num() - 1; ++i)
	{
		const FVector D = (Mid[i + 1] - (i ? Mid[i - 1] : At)).GetSafeNormal2D();
		L[i] += FVector(-D.Y, D.X, 0) * 175.0;
	}
	Route = MoveTemp(L);
}

double ATCVehicle::RouteLeft() const
{
	const FVector P = GetActorLocation();
	if (Route.Num() == 0) return FVector::Dist2D(P, AutoGoal);
	double L = FVector::Dist2D(P, Route[0]);
	for (int32 i = 1; i < Route.Num(); ++i) L += FVector::Dist2D(Route[i], Route[i - 1]);
	return L;
}

float ATCVehicle::RoadSpeed(const FTCVehicleDef& D)
{
	const bool bFlies = D.Kind == ETCVehicleKind::Heli || D.Kind == ETCVehicleKind::Hover;
	return D.MaxSpeed * 100.f * (bFlies ? .72f : .62f);
}

float ATCVehicle::Forward(float Seconds)
{
	if (!bAuto || !Def) return Seconds;
	const double V = RoadSpeed(*Def);
	const ATCGameState* GS = ATCGameState::Get(this);
	double Left = Seconds * V;
	FVector P = GetActorLocation(), D = GetActorForwardVector();
	auto Step = [&](const FVector& To) -> bool
	{
		const double L = FVector::Dist2D(To, P);
		const double K = FMath::Min(L, Left);
		if (L > 1.0) D = (To - P).GetSafeNormal2D();
		P += D * K;
		Left -= K;
		return Left > .01;
	};
	while (Left > .01 && Route.Num() > 1)
	{
		if (!Step(Route[0])) break;
		Route.RemoveAt(0);
		// a pack beside the road is not slept through
		if (!IsAir() && GS && GS->Trolls && GS->Trolls->CountNear(P, 6500.f, true) >= 3) { Left = 0.0; break; }
	}
	if (Left > .01 && Route.Num() <= 1 && Step(AutoGoal)) { Route.Reset(); bAuto = false; }
	SetRail(true);
	RailV = bAuto ? float(V) : 0.f;
	Settle(P, D.Rotation().Yaw);
	if (!bAuto) SetRail(false);
	return float(Left / V);
}

void ATCVehicle::Sunk(float& Wh, float& Hull, FString& What) const
{
	Wh = Hull = 0.f;
	if (!Def) return;
	const UTCTerrain* Ter = UTCTerrain::Get(this);
	const FTransform T = Mesh->GetComponentTransform();
	FString On;
	auto Deep = [&](const FVector& P)
	{
		On = TEXT("ground");
		FHitResult H;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(VehSunk), true, this);
		const FVector Top(P.X, P.Y, FMath::Max(P.Z + 60.0, GetActorLocation().Z + 30.0));
		if (GetWorld()->LineTraceSingleByChannel(H, Top, P - FVector(0, 0, 5), ECC_Visibility, Q) && !H.bStartPenetrating && H.ImpactNormal.Z > .3f && !Cast<APawn>(H.GetActor()))
		{
			const UStaticMeshComponent* C = Cast<UStaticMeshComponent>(H.GetComponent());
			On = C && C->GetStaticMesh() ? C->GetStaticMesh()->GetName() : GetNameSafe(H.GetComponent());
			return float(H.ImpactPoint.Z - P.Z);
		}
		return Ter ? FMath::Max(0.f, float(Ter->Height(P.X, P.Y) - P.Z)) : 0.f;
	};
	for (const FWheel& W : Wheel)
	{
		const FVector C = T.TransformPosition(W.P + FVector(0, 0, FMath::Clamp(W.Shown, -16.f, 34.f)));
		const float D = Deep(C - FVector(0, 0, Def->WheelRadius * 100.0));
		if (D > FMath::Max(Wh, Hull)) What = FString::Printf(TEXT("wheel at %.0f %.0f, %s, spring %.0f ground %d, body %.0f up, pitch %.0f roll %.0f, %.0f km/h"), W.P.X, W.P.Y, *On, W.Comp, W.bGround, GetActorLocation().Z - Ter->Height(GetActorLocation().X, GetActorLocation().Y), GetActorRotation().Pitch, GetActorRotation().Roll, Velocity.Size() * .036);
		Wh = FMath::Max(Wh, D);
	}
#if WITH_EDITOR
	if (const UStaticMesh* M = Mesh->GetStaticMesh())
	{
		const FPositionVertexBuffer& V = M->GetRenderData()->LODResources[0].VertexBuffers.PositionVertexBuffer;
		const uint32 N = V.GetNumVertices(), K = FMath::Max(1u, N / 400u);
		for (uint32 i = 0; i < N; i += K)
		{
			const FVector P = FVector(V.VertexPosition(i));
			if (P.Z > Def->BoxZ * 100.f) continue;
			const FVector Wp = T.TransformPosition(P);
			const float D = Deep(Wp);
			if (D > FMath::Max(Wh, Hull)) What = FString::Printf(TEXT("body at %.0f %.0f %.0f, %s"), P.X, P.Y, P.Z, *On);
			Hull = FMath::Max(Hull, D);
		}
	}
#endif
}

// ------------------------------------------------------------------ far away from every Director
void ATCVehicle::SetRail(bool b)
{
	if (bRail == b || !HasAuthority() || !Def) return;
	bRail = b;
	const FVector F = GetActorForwardVector();
	if (b)
	{
		RailV = FMath::Max(0.f, float(FVector::DotProduct(Velocity, F)));
		Body->SetSimulatePhysics(false);
	}
	else
	{
		Body->SetSimulatePhysics(true);
		Velocity = LastV = F * RailV;
		Body->SetPhysicsLinearVelocity(Velocity);
		Body->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
		Idle = 0.f;
	}
}

void ATCVehicle::Settle(const FVector& P, float Yaw)
{
	const UTCTerrain* T = UTCTerrain::Get(this);
	if (!T || !Def) return;
	const FVector F = FRotator(0, Yaw, 0).Vector(), R(-F.Y, F.X, 0);
	FRotator Q(0, Yaw, 0);
	double Z;
	if (IsAir()) Z = P.Z;
	else
	{
		const double A = Def->Box.X * 35.0, B = Def->Box.Y * 40.0;
		const double Hf = T->Height(P.X + F.X * A, P.Y + F.Y * A), Hb = T->Height(P.X - F.X * A, P.Y - F.Y * A), Hr = T->Height(P.X + R.X * B, P.Y + R.Y * B), Hl = T->Height(P.X - R.X * B, P.Y - R.Y * B);
		Q = FRotator(FMath::RadiansToDegrees(FMath::Atan2(Hf - Hb, 2.0 * A)), Yaw, FMath::RadiansToDegrees(FMath::Atan2(Hl - Hr, 2.0 * B)));
		Z = (Hf + Hb + Hr + Hl) * .25 + Def->BoxZ * 100.0 * Q.Quaternion().GetUpVector().Z;
	}
	SetActorLocationAndRotation(FVector(P.X, P.Y, Z), Q, false, nullptr, ETeleportType::TeleportPhysics);
}

/** Every now and then: who could see it? Decides how much work goes into it. */
void ATCVehicle::Rescue()
{
	const UTCTerrain* T = UTCTerrain::Get(this);
	const FVector P = GetActorLocation();
	if (!T || bRail || P.Z > T->Height(P.X, P.Y) - 250.0) return;
	// a garage or a tunnel has a floor; below the world there is nothing
	FHitResult H;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(VehLost), false, this);
	if (P.Z > T->Height(P.X, P.Y) - 20000.0 && GetWorld()->LineTraceSingleByChannel(H, P, P - FVector(0, 0, 4000), ECC_Visibility, Q)) return;
	const double E = TC::WorldHalf - 3000.0;
	FVector To(FMath::Clamp(P.X, -E, E), FMath::Clamp(P.Y, -E, E), 0);
	const ATCOffice* O = ATCOffice::Closest(this, To, 9000.f);
	if (O || T->InLake(To.X, To.Y) || T->Slope(To.X, To.Y) > .5f) To = T->NearestRoadPoint(To);
	if (O && FVector::DistSquared2D(To, O->GetActorLocation()) < FMath::Square(5000.0)) To = O->ToWorld(FVector(0, 5200, 0));
	// not on top of another one
	for (int32 i = 0; i < 12 && GetWorld()->OverlapAnyTestByObjectType(T->Ground(To.X, To.Y, 250), FQuat::Identity, FCollisionObjectQueryParams(ECC_Vehicle), FCollisionShape::MakeSphere(float(Def->Box.X) * 50.f), Q); ++i) To += FVector(Def->Box.X * 60.0 + 200.0, 0, 0);
	UE_LOG(LogTC, Warning, TEXT("%s was below the world at %.0f %.0f %.0f, back on the ground at %.0f %.0f"), *Id.ToString(), P.X, P.Y, P.Z, To.X, To.Y);
	SetActorLocationAndRotation(T->Ground(To.X, To.Y, float(Def->BoxZ) * 100.f + 25.f), FRotator(0, GetActorRotation().Yaw, 0), false, nullptr, ETeleportType::TeleportPhysics);
	Body->SetPhysicsLinearVelocity(FVector::ZeroVector);
	Body->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
	Velocity = LastV = FVector::ZeroVector;
	Idle = 0.f;
	ForceNetUpdate();
}

void ATCVehicle::Watch()
{
	Rescue();
	const FVector P = GetActorLocation();
	double D = 1e18;
	bool bPlayer = false;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PC = It->Get();
		if (!PC) continue;
		FVector E;
		FRotator R;
		PC->GetPlayerViewPoint(E, R);
		D = FMath::Min(D, FVector::DistSquared(E, P));
		if (PC->GetPawn()) D = FMath::Min(D, FVector::DistSquared(PC->GetPawn()->GetActorLocation(), P));
	}
	for (const AActor* A : Seats) bPlayer |= A && A->IsA<ATCCharacter>();
	const bool bDriven = Seats.Num() && Cast<ATCNpc>(Seats[0]) && bAuto;
	SetRail(bDriven && !bPlayer && Id != TEXT("Drone") && (GlideT > 0.f || D > FMath::Square(bRail ? 21000.0 : 26000.0)) && ATCRope::CountOn(this, this) == 0);
	const bool bParked = !bRail && NumRiders() == 0 && !bEngine && Idle > 8.f && D > FMath::Square(15000.0);
	SetActorTickInterval(bParked ? .5f : 0.f);
	const float Net = bParked ? 1.f : bRail ? 6.f : 30.f;
	if (GetNetUpdateFrequency() != Net) SetNetUpdateFrequency(Net);
}

float ATCVehicle::Cruise(float V, float& Ang, FVector& Aim2)
{
	// follow the road points, look further ahead when fast
	const FVector At = GetActorLocation();
	while (Route.Num() > 1 && FVector::DistSquared2D(Route[0], At) < FMath::Square(700.f + V * .55f)) Route.RemoveAt(0);
	Aim2 = Route.Num() ? Route[0] : AutoGoal;
	Ang = FRotator::NormalizeAxis((Aim2 - At).Rotation().Yaw - GetActorRotation().Yaw);
	float Bend = FMath::Abs(Ang);
	if (Route.Num() > 2) Bend = FMath::Max(Bend, float(FMath::Abs(FRotator::NormalizeAxis((Route[2] - Route[1]).Rotation().Yaw - (Route[1] - At).Rotation().Yaw))));
	return Def->MaxSpeed * 100.f * FMath::GetMappedRangeValueClamped(FVector2f(6.f, 55.f), FVector2f(.72f, .22f), Bend) * FMath::Clamp(float(FVector::Dist2D(AutoGoal, At)) / 5000.f, .18f, 1.f);
}

void ATCVehicle::Rail(float Dt)
{
	const UTCTerrain* T = UTCTerrain::Get(this);
	if (!T) return;
	FVector P = GetActorLocation();
	float Yaw = GetActorRotation().Yaw;
	bool bThere = false;
	if (IsAir())
	{
		RotorSpeed = 1.f;
		const FVector D = AutoGoal - P;
		const double L = D.Size2D();
		const double Floor = T->Height(P.X, P.Y) + Def->BoxZ * 100.0;
		if (L > 300) Yaw = FMath::FixedTurn(Yaw, D.Rotation().Yaw, 45.f * Dt);
		const bool bHigh = P.Z - Floor > 1500 || L < 2600;
		const float Go = bHigh && FMath::Abs(FRotator::NormalizeAxis(D.Rotation().Yaw - Yaw)) < 40.f ? Def->MaxSpeed * 85.f * FMath::Clamp(float(L) / 9000.f, .07f, 1.f) : 0.f;
		RailV = FMath::FInterpConstantTo(RailV, L < 350 ? 0.f : Go, Dt, Def->Accel * 70.f);
		P += FRotator(0, Yaw, 0).Vector() * RailV * Dt;
		P.Z = FMath::FInterpConstantTo(P.Z, Floor + (L > 2500 ? 6500.0 : 0.0), Dt, 1100.f);
		bThere = L < 900 && P.Z - Floor < 6;
	}
	else
	{
		float Ang;
		FVector Aim2;
		const float Go = Cruise(RailV, Ang, Aim2), L = FVector::Dist2D(AutoGoal, P);
		const float Want = L < AutoStop || StallT > 0.f ? 0.f : Go * Held(Dt);
		RailV = FMath::FInterpConstantTo(RailV, Want, Dt, (Want > RailV ? Def->Accel * .7f : 9.f) * 100.f);
		if (RailV > 40.f) Yaw += FMath::Clamp(Ang, -1.f, 1.f) * FMath::Min(FMath::Abs(Ang), (30.f + FMath::Min(60.f, RailV * .06f)) * Dt);
		P += FRotator(0, Yaw, 0).Vector() * RailV * Dt;
		bThere = L < AutoStop && RailV < 60.f;
	}
	Settle(P, Yaw);
	Velocity = GetActorForwardVector() * RailV;
	Body->ComponentVelocity = Velocity;                                   // for the other computers
	Bump(Dt);
	if (bThere) { bAuto = false; Route.Reset(); RailV = 0.f; if (IsAir()) bEngine = false; SetRail(false); }
}

/** Whatever stands in the way gets hit, and that hurts both sides. */
void ATCVehicle::Bump(float Dt)
{
	RamWait -= Dt;
	ATCGameState* GS = ATCGameState::Get(this);
	if (RamWait > 0.f || !GS->Trolls) return;
	RamWait = .08f;
	const bool bSupplies = OnSupplyRun();
	const float V = Velocity.Size();
	int32 Giants = 0;
	const int32 N = GS->Trolls->Ram(GetActorLocation(), GetActorForwardVector(), Def->Box.X * 50, Def->Box.Y * 50, Velocity, this, bRail, &Giants);
	if (N <= 0) return;
	const float Loss = bSupplies ? FMath::Min(.65f, (N * 600.f + Giants * 5000.f) / Def->Mass) : FMath::Min(.5f, N * 260.f / Def->Mass);
	if (bRail) RailV *= 1.f - Loss;
	else Body->AddImpulse(-Velocity * Def->Mass * Loss);
	FTCHit H;
	H.Damage = N * FMath::Clamp(9.f - Def->Mass / 3000.f, 1.f, 9.f);
	if (bSupplies && V > 700.f && StallT <= -2.f)
	{
		// a loaded truck is no battering ram: bodies under the wheels throw it off, and nobody drives through a giant
		const float Slip = .28f * FMath::Pow(2100.f / Def->Mass, .7f);
		if (Giants || FMath::FRand() > FMath::Pow(1.f - Slip, float(N)))
		{
			StallT = TC::Rnd(4.f, 7.f);
			H.Damage += V * (Giants ? .12f : .03f);
			if (bRail) RailV = 0.f;
			else Body->SetPhysicsLinearVelocity(Velocity * .25f);
		}
	}
	TCDamage(H);
}

float ATCVehicle::Held(float Dt)
{
	Claws *= FMath::Exp(-Dt / 1.6f);
	return 1.f / (1.f + Claws * ClawHold / Def->Mass);
}

bool ATCVehicle::OnSupplyRun() const
{
	if (!Haul || Seats.Num() == 0 || !Cast<ATCNpc>(Seats[0])) return false;
	for (const AActor* A : Seats) if (A && A->IsA<ATCCharacter>()) return false;
	return true;
}

/** What is in front of the driver, and would it be better a little to the side? */
void ATCVehicle::LookDownLane(const FVector& Ahead, float V)
{
	const ATCGameState* GS = ATCGameState::Get(this);
	const UTCTerrain* T = UTCTerrain::Get(this);
	if (!GS || !T) return;
	const FVector P = GetActorLocation(), F = Ahead.GetSafeNormal2D(), R(-F.Y, F.X, 0);
	const double Nose = Def->Box.X * 50.0, Half = Def->Box.Y * 50.0 + 45.0, Far = 700.0 + V * 1.7;
	struct FThing { double X, Y, R; bool bAlive; };
	TArray<FThing, TInlineAllocator<24>> Things;
	LaneSpeed = 1e9f;
	for (const TWeakObjectPtr<AActor>& W : GS->TargetActors)
	{
		const AActor* A = W.Get();
		if (!A || A == this || A->GetAttachParentActor()) continue;        // passengers count with their vehicle
		const FVector D = A->GetActorLocation() - P;
		if (D.SizeSquared2D() > FMath::Square(Far + Nose + 900.0) || FMath::Abs(D.Z) > 420.0) continue;
		double X = FVector::DotProduct(D, F) - Nose, Y = FVector::DotProduct(D, R), Rad = 60.0;
		if (const ATCVehicle* O = Cast<ATCVehicle>(A))
		{
			if (!O->Def) continue;
			const FVector Of = O->GetActorForwardVector();
			const double C = FMath::Abs(FVector::DotProduct(Of, F)), S = FMath::Abs(FVector::DotProduct(Of, R));
			X -= O->Def->Box.X * 50.0 * C + O->Def->Box.Y * 50.0 * S;
			Rad = O->Def->Box.Y * 50.0 * C + O->Def->Box.X * 50.0 * S + 20.0;
			const float Vo = FVector::DotProduct(O->Velocity, F);
			// somebody drives in front: follow, do not overtake
			if (X > -50.0 && FMath::Abs(Y) < Half + Rad && Vo > 180.f) { LaneSpeed = FMath::Min(LaneSpeed, Vo + float(X - 1000.0) * .5f); continue; }
		}
		else if (!Cast<ATCNpc>(A) && !Cast<ATCCharacter>(A)) continue;     // doors and the like are found by the rays below
		if (X < -Nose || X > Far || FMath::Abs(Y) > 950.0) continue;
		Things.Add({FMath::Max(0.0, X), Y, Rad, !A->IsA<ATCVehicle>()});
	}
	if (GS->Trolls)
	{
		TArray<int32> L;
		GS->Trolls->InRadius(P + F * (Nose + Far * .5), Far * .5 + 500.0, L);
		for (int32 I : L)
		{
			// the calm ones are driven around, the others over
			const FTCTroll& Q = GS->Trolls->Trolls[I];
			if (ATCTrollgeManager::IsHostile(Q.Phase)) continue;
			const FVector D = FVector(Q.P) - P;
			const double X = FVector::DotProduct(D, F) - Nose, Y = FVector::DotProduct(D, R);
			if (X > -100.0 && X < Far && FMath::Abs(Y) < 950.0) Things.Add({FMath::Max(0.0, X), Y, 65.0, false});
		}
	}
	FCollisionQueryParams Skip(SCENE_QUERY_STAT(VehLane), false, this);
	for (const AActor* A : Seats) if (A) Skip.AddIgnoredActor(A);
	float Best = -1e9f;
	const float Was = Dodge;
	for (const double O : {0.0, 230.0, -230.0, 470.0, -470.0})
	{
		double Free = Far;
		bool bAlive = false;
		for (const FThing& Q : Things) if (FMath::Abs(Q.Y - O) < Half + Q.R && Q.X < Free) { Free = Q.X; bAlive = Q.bAlive; }
		for (int32 s = -1; s <= 1; s += 2)
		{
			// walls, barriers, trees: two rays at the height of the bumper
			const FVector A = P + R * (O * .35 + s * Half * .7) + F * (Nose * .6), B = P + R * (O + s * Half * .7) + F * (Nose + FMath::Min(Free, 1700.0));
			FHitResult H;
			if (GetWorld()->LineTraceSingleByChannel(H, FVector(A.X, A.Y, T->Height(A.X, A.Y) + 70.0), FVector(B.X, B.Y, T->Height(B.X, B.Y) + 70.0), ECC_Vehicle, Skip) && H.ImpactNormal.Z < .5f && !Cast<ATCNpc>(H.GetActor()) && !Cast<ATCCharacter>(H.GetActor()))
			{
				const ATCVehicle* O2 = Cast<ATCVehicle>(H.GetActor());
				if (O2 && FVector::DotProduct(O2->Velocity, F) > 180.0) continue;
				const double X = FMath::Max(0.0, H.Distance - Nose * .4);
				if (X < Free) { Free = X; bAlive = false; }
			}
		}
		const float Score = float(Free - FMath::Abs(O) * .9 - (O < 0 ? 60.0 : 0.0) - FMath::Abs(O - Was) * .25);
		if (Score > Best) { Best = Score; Dodge = float(O); LaneFree = Free >= Far ? 1e9f : float(Free); bYield = bAlive && Free < 450.0; }
	}
}

bool ATCVehicle::SendDriver(const FVector& Goal, ATCNpc* Prefer)
{
	if (!HasAuthority() || !Def || Id == TEXT("Drone")) return false;
	ATCCharacter* Me = Seats.Num() ? Cast<ATCCharacter>(Seats[0]) : nullptr;
	if (Me)
	{
		const int32 S = FreeSeat(false);
		if (S == INDEX_NONE) return false;
		SwitchSeat(Me, S);
	}
	if (!Seats[0])
	{
		ATCNpc* Best = Prefer && Prefer->Vehicle != this ? Prefer : nullptr;
		for (int32 i = 1; i < Seats.Num() && !Best; ++i) if (ATCNpc* N = Cast<ATCNpc>(Seats[i])) { SwitchSeat(N, 0); break; }
		if (!Seats[0])
		{
			const ATCGameState* GS = ATCGameState::Get(this);
			double D = FMath::Square(6000.0);
			if (!Best) for (const TWeakObjectPtr<ATCNpc>& N : GS->Npcs)
			{
				if (!N.IsValid() || N->bDead || N->Vehicle || !N->Home || !N->Home->IsHQ() || N->IsBusyFighting()) continue;
				const double Q = FVector::DistSquared(N->GetActorLocation(), GetActorLocation());
				if (Q < D) { D = Q; Best = N.Get(); }
			}
			if (!Best) { if (Me) SwitchSeat(Me, 0); return false; }            // nobody there: the wheel stays mine
			if (FVector::DistSquared(Best->GetActorLocation(), GetActorLocation()) > FMath::Square(900.f)) { Best->OrderBoard(this, true, Goal); return true; }
			if (!Enter(Best, 0)) { if (Me) SwitchSeat(Me, 0); return false; }
		}
	}
	AutoTo(Goal);
	return true;
}

/** Soldiers on the guns pick their own targets; an AI pilot flies to its goal. */
void ATCVehicle::AiCrew(float Dt)
{
	ATCGameState* GS = ATCGameState::Get(this);
	AiWait -= Dt;
	for (int32 G = 0; G < Def->Guns.Num(); ++G)
	{
		const int32 S = Def->Guns[G].Seat;
		if (!Seats.IsValidIndex(S) || !Seats[S] || !Seats[S]->IsA<ATCNpc>()) continue;
		const FVector M = GunMuzzle(G);
		if (AiWait <= 0.f)
		{
			const ATCTrollgeManager* TM = GS->Trolls;
			AiFoeId = TM->PickFoe(M, 16000.f, AiFoeId, AiFrom, 4, [&](int32 I) { return FVector::Dist(FVector(TM->Trolls[I].P), M); }, [&](int32 I) { return TM->ClearLine(M, TM->AimPoint(I), this); });
		}
		AiFoe = AiFoeId ? GS->Trolls->IndexOf(AiFoeId) : INDEX_NONE;
		if (AiFoe != INDEX_NONE && GS->Trolls->At(AiFoe))
		{
			const FVector T = GS->Trolls->AimPoint(AiFoe);
			const FRotator R = (GetActorQuat().Inverse() * (T - M).ToOrientationQuat()).Rotator();
			const bool bSide = !Def->Guns[G].bTurret;
			// side gunners cannot shoot through their own cabin
			if (bSide && FMath::Sign(R.Yaw) != FMath::Sign(SocketAt(Mesh, *FString::Printf(TEXT("Gun%d"), G + (Def->Guns[0].bTurret ? 0 : 1)), FVector(0, G % 2 ? 1 : -1, 0)).Y)) continue;
			Aim[G].Yaw = FMath::FixedTurn(Aim[G].Yaw, float(R.Yaw), 160.f * Dt);
			Aim[G].Pitch = FMath::FInterpConstantTo(Aim[G].Pitch, float(R.Pitch), Dt, 120.f);
			if (FMath::Abs(FRotator::NormalizeAxis(R.Yaw - Aim[G].Yaw)) < 5.f && GunReady(G) && (Def->Guns[G].Id != TEXT("Cannon") || FVector::Dist(M, T) > 1500)) FireGun(G, T + FMath::VRand() * 30, Seats[S]);
		}
	}
	if (AiWait <= 0.f) AiWait = .4f;
	if (bAuto && !bRail && Seats.Num() && Seats[0] && Seats[0]->IsA<ATCNpc>())
	{
		const FVector D = AutoGoal - GetActorLocation();
		const float L = D.Size2D();
		Drive.Yaw = L > 500 ? D.Rotation().Yaw : Drive.Yaw;
		if (IsAir())
		{
			Drive.Throttle = FMath::Clamp(L / 9000.f, 0.f, 1.f) * (FMath::Abs(FRotator::NormalizeAxis(Drive.Yaw - GetActorRotation().Yaw)) < 40 ? 1.f : .1f);
			const float Want = L > 2500 ? 6500.f : 0.f;
			Drive.Lift = FMath::Clamp((Want - Altitude()) / 900.f, -.8f, 1.f);
			if (L < 900 && Altitude() < 60) bAuto = false;
		}
		else
		{
			const FVector At = GetActorLocation();
			const float V = Velocity.Size2D();
			float Ang;
			FVector Aim2;
			float Go = Cruise(V, Ang, Aim2);
			LookT -= Dt;
			if (LookT <= 0.f) { LookT = .18f; LookDownLane(Aim2 - At, V); }
			DodgeNow = FMath::FInterpConstantTo(DodgeNow, Dodge, Dt, 420.f);
			if (FMath::Abs(DodgeNow) > 5.f)
			{
				const FVector F = (Aim2 - At).GetSafeNormal2D();
				Aim2 = At + F * FMath::Clamp((Aim2 - At).Size2D(), 600.0, 1600.0) + FVector(-F.Y, F.X, 0) * DodgeNow;
				Ang = FRotator::NormalizeAxis((Aim2 - At).Rotation().Yaw - GetActorRotation().Yaw);
			}
			// slow enough to stop in front of whatever is there
			Go = FMath::Min(Go * Held(Dt), FMath::Max(0.f, LaneSpeed));
			if (LaneFree < 1e8f) Go = FMath::Min(Go, FMath::Sqrt(2.f * 420.f * FMath::Max(0.f, LaneFree - 230.f)));
			AutoStuck = V < 90.f && !bYield ? AutoStuck + Dt : FMath::Max(0.f, AutoStuck - Dt * 2.f);
			if (AutoStuck > 3.f) { AutoStuck = 0.f; AutoBack = 1.8f; ++AutoTries; }
			if (AutoBack > 0.f)
			{
				AutoBack -= Dt;
				Drive.Throttle = -.8f; Drive.Steer = Ang > 0 ? -1.f : 1.f; Drive.bBrake = false;
			}
			else
			{
				Drive.Steer = FMath::Clamp(Ang / 26.f, -1.f, 1.f);
				Drive.bBrake = V > Go * 1.25f || Go < 40.f;
				Drive.Throttle = V < Go ? .9f : 0.f;
			}
			if (StallT > 0.f) { Drive.bBrake = true; Drive.Throttle = AutoStuck = AutoBack = 0.f; }
			if (L < AutoStop) { Drive.bBrake = true; Drive.Throttle = 0.f; if (V < 120.f) { bAuto = false; Route.Reset(); } }
		}
	}
}

// ------------------------------------------------------------------ motion
namespace { constexpr float SpringRest = 13.f, SpringTravel = 34.f, SpringDroop = 16.f; }

bool ATCVehicle::Probe(const FWheel& W, const FTransform& T, float& Comp, FHitResult& Best) const
{
	const double R = Def->WheelRadius * 100.0, High = 110.0;
	const FVector Up = T.GetUnitAxis(EAxis::Z), Hub = T.TransformPosition(W.P);
	FVector Fw = T.GetUnitAxis(EAxis::X);
	if (W.bSteer) Fw = Fw.RotateAngleAxis(SteerNow, Up);
	const UTCTerrain* Ter = UTCTerrain::Get(this);
	FCollisionQueryParams Q(SCENE_QUERY_STAT(Wheel), false, this);
	bool bAny = false;
	// five places of the tread, the lowest point first
	static const double At[] = {0.0, .42, -.42, .78, -.78};
	for (const double O : At)
	{
		const double Drop = R * (1.0 - FMath::Sqrt(1.0 - O * O)), Len = SpringTravel + R + SpringDroop - Drop;
		FHitResult H;
		float C = -1.f;
		// from high up, so that it never starts below the ground; if something hangs over the wheel, once more from underneath it
		for (const double Hi : {High, 0.0})
		{
			const FVector A = Hub + Fw * (O * R) + Up * (SpringTravel + Hi);
			if (!GetWorld()->LineTraceSingleByChannel(H, A, A - Up * (Len + Hi), ECC_Visibility, Q)) break;
			if (H.bStartPenetrating) continue;
			C = float(Len + Hi - H.Distance);
			// ground counts however deep it is; anything else that high is a wall, and walls are for the bumper
			if (C <= SpringTravel + R * 1.1 || (Ter && FMath::Abs(Ter->Height(H.ImpactPoint.X, H.ImpactPoint.Y) - H.ImpactPoint.Z) < 30.0)) break;
			C = -1.f;
		}
		if (C < 0.f) continue;
		if (bAny && C <= Comp) continue;
		bAny = true;
		Comp = C;
		Best = H;
	}
	if (!bAny && Ter)
	{
		// so deep that every look began under the surface
		const FVector Low = Hub - Up * R;
		const double D = Ter->Height(Low.X, Low.Y) - Low.Z;
		FHitResult H;
		if (D > SpringTravel && D < 400.0 && !GetWorld()->LineTraceSingleByChannel(H, Low, Low - FVector(0, 0, 600), ECC_Visibility, Q))
		{
			bAny = true;
			Comp = float(D) + SpringDroop;
			Best = FHitResult();
			Best.ImpactPoint = Ter->Ground(Low.X, Low.Y);
			Best.ImpactNormal = Ter->Normal(Low.X, Low.Y);
		}
	}
	return bAny;
}

void ATCVehicle::Wheels(float Dt)
{
	const float G = 980.f, Rest = SpringRest;
	const int32 N = Wheel.Num();
	if (N == 0) return;
	const float M = Def->Mass;
	const FTransform T = Mesh->GetComponentTransform();
	const FVector Up = GetActorUpVector();
	const float K = M * G / (N * Rest), C = 2.f * .42f * FMath::Sqrt(K * M / N);
	Velocity = Body->GetPhysicsLinearVelocity();
	const float Vf = FVector::DotProduct(Velocity, GetActorForwardVector());
	const float Max = Def->MaxSpeed * 100.f;
	const float SteerMax = FMath::Lerp(36.f, 7.f, FMath::Clamp(FMath::Abs(Vf) / Max, 0.f, 1.f));
	SteerNow = FMath::FInterpTo(SteerNow, Drive.Steer * SteerMax, Dt, 6.f);
	const bool bTrack = Def->Kind == ETCVehicleKind::Tracked;
	int32 Touch = 0;
	for (FWheel& W : Wheel)
	{
		FHitResult H;
		float Comp = 0.f;                                                   // 0 at full droop
		W.bGround = Probe(W, T, Comp, H);
		if (!W.bGround) { W.Comp = FMath::FInterpTo(W.Comp, -16.f, Dt, 8.f); continue; }
		++Touch;
		const FVector V = Body->GetPhysicsLinearVelocityAtPoint(H.ImpactPoint);
		const float Vn = FVector::DotProduct(V, Up);
		const float Load = FMath::Clamp(K * (Comp - 3.f) - C * Vn, 0.f, M * G * 1.4f);
		W.Comp = Comp - SpringDroop;
		// the spring is at its end: from here on the wheel itself carries, it does not sink in
		if (const float Deep = Comp - 33.f; Deep > 0.f)
		{
			const float Out = FMath::Min(Deep * 14.f, 650.f);
			if (Vn < Out) Body->AddImpulseAtLocation(Up * (Out - Vn) * M / N * .8f, H.ImpactPoint);
		}
		FVector Fwd = GetActorForwardVector();
		if (W.bSteer) Fwd = Fwd.RotateAngleAxis(SteerNow, Up);
		Fwd = FVector::VectorPlaneProject(Fwd, H.ImpactNormal).GetSafeNormal();
		const FVector Side = FVector::CrossProduct(H.ImpactNormal, Fwd);
		const float Vs = FVector::DotProduct(V, Side), Vl = FVector::DotProduct(V, Fwd);
		const float Grip = Load * (bTrack ? 1.5f : 1.15f);
		const float Fs = FMath::Clamp(-Vs * M / N * 9.f, -Grip, Grip);
		float Fl = 0.f;
		if (Drive.bBrake || !bEngine) Fl = FMath::Clamp(-Vl * M / N * 7.f, -Grip * .9f, Grip * .9f);
		else if (FMath::Abs(Drive.Throttle) > .02f)
		{
			const float Lim = Drive.Throttle > 0 ? Max : Max * .35f;
			const float Room = 1.f - FMath::Clamp(FMath::Abs(Vl) / Lim, 0.f, 1.f) * (Vl * Drive.Throttle > 0 ? 1.f : -.6f);
			Fl = Drive.Throttle * Def->Accel * 100.f * M / N * Room * 1.35f;
			Fl = FMath::Clamp(Fl, -Grip, Grip);
		}
		else Fl = FMath::Clamp(-Vl * M / N * .55f, -Grip, Grip);
		// forces act a little below the centre of mass, so bodies lean without tipping over
		const FVector At = FMath::Lerp(H.ImpactPoint, H.ImpactPoint + Up * FVector::DotProduct(Body->GetCenterOfMass() - H.ImpactPoint, Up), .72);
		Body->AddForceAtLocation(Up * Load, H.ImpactPoint);
		Body->AddForceAtLocation(Side * Fs + Fwd * Fl, At);
	}
	if (bTrack && Touch > 1)
	{
		const float Want = Drive.Steer * FMath::DegreesToRadians(Def->Turn) * (Vf < -60 ? -1.f : 1.f);
		FVector W = Body->GetPhysicsAngularVelocityInRadians();
		const float Now = FVector::DotProduct(W, Up);
		W += Up * (Want - Now) * FMath::Min(1.f, Dt * 7.f);
		Body->SetPhysicsAngularVelocityInRadians(W);
	}
	// put it back on its wheels when it ended up on the roof
	if (Up.Z < .58f && Velocity.Size() < 120.f)
	{
		StuckT += Dt;
		if (StuckT > 2.2f)
		{
			StuckT = 0.f;
			Body->SetWorldLocationAndRotation(GetActorLocation() + FVector(0, 0, 160), FRotator(0, GetActorRotation().Yaw, 0), false, nullptr, ETeleportType::TeleportPhysics);
		}
	}
	else StuckT = 0.f;
}

void ATCVehicle::Fly(float Dt)
{
	Velocity = Body->GetPhysicsLinearVelocity();
	const float M = Def->Mass, Max = Def->MaxSpeed * 100.f, Acc = Def->Accel * 100.f;
	const bool bHover = Def->Kind == ETCVehicleKind::Hover, bDrone = Def->Kind == ETCVehicleKind::Drone;
	const bool bPilot = Seats.Num() && Seats[0];
	const float Alt = Altitude();
	// the lowest it will be above the ground during the next two seconds
	float Room = Alt;
	if (const UTCTerrain* Ter = UTCTerrain::Get(this)) for (const float S : {.5f, 1.f, 1.5f, 2.f}) { const FVector Q = GetActorLocation() + Velocity * FVector(S, S, 0); Room = FMath::Min(Room, float(GetActorLocation().Z - Def->BoxZ * 100 - Ter->Height(Q.X, Q.Y))); }
	RotorSpeed = FMath::FInterpConstantTo(RotorSpeed, bEngine ? 1.f : 0.f, Dt, bEngine ? .45f : .22f);
	if (!bEngine && RotorSpeed < .05f && !bPilot) return;
	const float Power = FMath::SmoothStep(.35f, .95f, RotorSpeed);
	if (Power <= 0.f) return;
	const float Yaw = GetActorRotation().Yaw;
	const FVector F = FRotator(0, Yaw, 0).Vector(), R = FRotationMatrix(FRotator(0, Yaw, 0)).GetUnitAxis(EAxis::Y);
	FVector Want = F * Drive.Throttle * Max * (Drive.Throttle < 0 ? .45f : 1.f) + R * Drive.Steer * Max * .42f;
	float Lift = Drive.Lift * (bHover ? 1500.f : bDrone ? 1100.f : 1700.f);
	if (!bPilot) { Want = FVector::ZeroVector; Lift = Alt > 220 ? -900.f : -260.f; if (Alt < 25) bEngine = false; }
	const FVector P = GetActorLocation();
	if (P.Z > 95000) Lift = FMath::Min(Lift, 0.f);
	// keep a safety cushion above ground at speed
	if (Room < 700 && Velocity.Size2D() > 1500 && Lift <= 0) Lift = FMath::Clamp((700 - Room) * 1.4f, Lift, 2200.f);
	Want.Z = Lift;
	FVector A = (Want - Velocity) * FVector(1.1, 1.1, 2.6);
	const FVector A2 = FVector(A.X, A.Y, 0).GetClampedToMaxSize(Acc);
	A = FVector(A2.X, A2.Y, FMath::Clamp(A.Z, -1100.f, 1500.f));
	const bool bLanded = Alt < 18.f && Lift <= 0.f && Drive.Throttle == 0.f;
	if (bLanded) A = FVector(-Velocity.X * 2, -Velocity.Y * 2, -500);
	Body->AddForce((A + FVector(0, 0, 980.f)) * M * Power);
	// attitude: lean into the acceleration, face where the pilot looks
	const float Lean = bHover ? .010f : bDrone ? .028f : .020f;
	const FVector L = FRotator(0, Yaw, 0).UnrotateVector(A2 + FVector(Velocity.X, Velocity.Y, 0) * .22f);
	const float Pt = bLanded ? 0.f : FMath::Clamp(-L.X * Lean, -24.f, 20.f), Rl = bLanded ? 0.f : FMath::Clamp(L.Y * Lean, -26.f, 26.f);
	const float Yt = bPilot && !bLanded ? FMath::FixedTurn(Yaw, Drive.Yaw, Def->Turn * .55f) : Yaw;
	const FQuat QT = FRotator(Pt, Yt, Rl).Quaternion(), D = QT * GetActorQuat().Inverse();
	FVector Ax;
	double An;
	D.GetShortestArcWith(FQuat::Identity).ToAxisAndAngle(Ax, An);
	if (An > PI) An -= 2 * PI;
	const FVector Wt = Ax * An * (bHover ? 1.7f : 2.6f);
	const FVector W = Body->GetPhysicsAngularVelocityInRadians();
	Body->SetPhysicsAngularVelocityInRadians(FMath::Lerp(W, Wt, FMath::Min(1.f, Dt * 5.f * Power)));
}

void ATCVehicle::Physics(float Dt)
{
	const bool bAwake = NumRiders() > 0 || bEngine;
	Idle = bAwake ? 0.f : Idle + Dt;
	if (Idle > 6.f && Velocity.Size() < 12.f)
	{
		if (Body->IsAnyRigidBodyAwake()) { Body->PutAllRigidBodiesToSleep(); }
		Velocity = FVector::ZeroVector;
		return;
	}
	{
		// nothing in this world may catapult a vehicle: a wild jump in speed is undone
		const FVector Vn = Body->GetPhysicsLinearVelocity();
		const double Top = FMath::Max(3000.0, Def->MaxSpeed * 100.0 * 1.5);
		const bool bJump = (Vn - LastV).SizeSquared() > FMath::Square(2200.0) && Vn.Size() > LastV.Size() + 700.0;      // being stopped by a tree is all right
		if (!bJump && Vn.SizeSquared() > FMath::Square(Top)) Body->SetPhysicsLinearVelocity(Vn.GetClampedToMaxSize(Top));      // too fast is only held back; braking hard again and again shook it to pieces
		if (bJump)
		{
			TArray<FOverlapResult> R;
			GetWorld()->OverlapMultiByChannel(R, Body->GetComponentLocation(), Body->GetComponentQuat(), ECC_Vehicle, FCollisionShape::MakeBox(Body->GetScaledBoxExtent() + FVector(15)), FCollisionQueryParams(SCENE_QUERY_STAT(VehJump), false, this));
			FString S;
			for (const FOverlapResult& X : R) if (X.GetActor()) S += FString::Printf(TEXT("%s.%s[%d] "), *X.GetActor()->GetName(), X.GetComponent() ? *X.GetComponent()->GetName() : TEXT("?"), X.ItemIndex);
			UE_LOG(LogTC, Warning, TEXT("%s jumped from %.0f to %.0f km/h at %.0f %.0f %.0f: %s"), *Id.ToString(), LastV.Size() * .036, Vn.Size() * .036, GetActorLocation().X, GetActorLocation().Y, GetActorLocation().Z, *S);
			Body->SetPhysicsLinearVelocity(LastV.GetClampedToMaxSize(Top) * .4);
			Body->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
		}
		LastV = Body->GetPhysicsLinearVelocity();
	}
	if (IsAir()) Fly(Dt);
	else Wheels(Dt);
	Bump(Dt);
	// drowned engines
	const UTCTerrain* T = UTCTerrain::Get(this);
	float Sf = 0;
	const FVector P = GetActorLocation();
	if (!IsAir() && T && T->InLake(P.X, P.Y, &Sf) && P.Z < Sf - 60) { FTCHit H; H.Damage = 60.f * Dt; TCDamage(H); }
}

void ATCVehicle::OnRep_ReplicatedMovement()
{
	const FRepMovement& R = GetReplicatedMovement();
	NetP = R.Location;
	NetQ = R.Rotation.Quaternion();
	NetV = R.LinearVelocity;
	NetAge = 0.f;
	if (!bNet) { bNet = true; SetActorLocationAndRotation(NetP, NetQ); }
}

void ATCVehicle::Fix(float A)
{
	if (!Def || Hp <= 0) return;
	Hp = FMath::Min(Def->Hp, Hp + A);
	HpPct = Hp / Def->Hp;
}

void ATCVehicle::TCDamage(const FTCHit& Hit)
{
	if (!HasAuthority() || Hp <= 0.f || !Def) return;
	// heavy armour shrugs off claws
	const float Armor = Id == TEXT("Tank") ? .28f : Id == TEXT("APC") || Id == TEXT("Bus") || Id == TEXT("Hovership") ? .5f : 1.f;
	if (Hit.FromPhase != ETCPhase::Count && OnSupplyRun()) Claws += Hit.FromPhase == ETCPhase::Tangled ? 4.f : 1.f;
	Hp -= Hit.Damage * (Hit.bExplosive ? 1.f : Armor) * (Hit.FromPhase != ETCPhase::Count && OnSupplyRun() ? ClawHarm : 1.f);
	HpPct = FMath::Clamp(Hp / Def->Hp, 0.f, 1.f);
	if (Hp <= 0.f)
	{
		TArray<TObjectPtr<AActor>> L = Seats;
		for (AActor* A : L)
		{
			if (!A) continue;
			Leave(A);
			FTCHit H;
			H.Damage = 45;
			H.Direction = FVector::UpVector;
			if (ITCTarget* T = Cast<ITCTarget>(A)) T->TCDamage(H);
		}
		if (ATCGameState* GS = ATCGameState::Get(this))
		{
			if (GS->Trolls) GS->Trolls->Explode(GetActorLocation(), 650.f, 260.f, nullptr);
			// supply transports and other offices report their losses themselves (TCConvoy)
			if (Base == 0 && !Haul) GS->Alert(ETCAlert::Warning, FString::Printf(TEXT("We lost a %s."), Def->Name), GetActorLocation());
		}
		MulticastWreck();
		SetLifeSpan(22.f);
	}
}

void ATCVehicle::MulticastWreck_Implementation()
{
	if (UTCFx* Fx = UTCFx::Get(this)) Fx->Explosion(GetActorLocation(), 750.f);
	if (Motor) Motor->Stop();
	for (USpotLightComponent* L : Beams) L->SetVisibility(false);
	if (UMaterialInterface* M = TCCat::Material(TEXT("MI_MetalRust")))
	{
		for (UStaticMeshComponent* C : TInlineComponentArray<UStaticMeshComponent*>(this)) for (int32 i = 0; i < C->GetNumMaterials(); ++i) C->SetMaterial(i, M);
	}
	bEngine = false;
}

void ATCVehicle::Visuals(float Dt)
{
	const float Fw = FVector::DotProduct(Velocity, GetActorForwardVector());
	if (!HasAuthority() && Wheel.Num())
	{
		SteerNow = FMath::FInterpTo(SteerNow, Drive.Steer * FMath::Lerp(36.f, 7.f, FMath::Clamp(FMath::Abs(Fw) / (Def->MaxSpeed * 100), 0.f, 1.f)), Dt, 6.f);
		const FTransform T = Mesh->GetComponentTransform();
		StillT = Velocity.SizeSquared() > 100.0 ? 0.f : StillT + Dt;
		if (StillT < 1.5f) for (FWheel& W : Wheel)                            // a parked one stands as it stands
		{
			FHitResult H;
			float Comp = 0.f;
			W.bGround = Probe(W, T, Comp, H);
			W.Comp = W.bGround ? Comp - SpringDroop : -SpringDroop;
		}
	}
	if (HasAuthority() && !bRail && Velocity.SizeSquared() > 2500.0 && Dt > 0.f)
	{
		// the physics moves it on before the picture is drawn: put the wheels where the ground will be then
		const FTransform Was = Mesh->GetComponentTransform();
		const FVector Wv = Body->GetPhysicsAngularVelocityInRadians();
		const FVector Vn = Body->GetPhysicsLinearVelocity();
		const FTransform Nt(FQuat(Wv.GetSafeNormal(), Wv.Size() * Dt) * Was.GetRotation(), Was.GetLocation() + Vn * Dt);
		for (FWheel& W : Wheel)
		{
			FHitResult H;
			float Comp = 0.f;
			W.Shown = Probe(W, Nt, Comp, H) ? Comp - SpringDroop : W.Comp;
		}
	}
	else for (FWheel& W : Wheel) W.Shown = W.Comp;
	for (int32 i = 0; i < Wheel.Num(); ++i)
	{
		FWheel& W = Wheel[i];
		W.Spin = FMath::Fmod(W.Spin + Fw * Dt / (Def->WheelRadius * 100) * 57.2958f, 360.f);
		if (!WheelMesh[i]) continue;
		const bool bLeft = W.P.Y < 0;
		WheelMesh[i]->SetRelativeLocation(W.P + FVector(0, 0, FMath::Clamp(W.Shown, -16.f, 34.f)));
		const FQuat St = FRotator(0, (W.bSteer ? SteerNow : 0.f) + (bLeft ? 180.f : 0.f), 0).Quaternion();
		WheelMesh[i]->SetRelativeRotation(St * FRotator(bLeft ? W.Spin : -W.Spin, 0, 0).Quaternion());
	}
	if (!HasAuthority()) RotorSpeed = FMath::FInterpConstantTo(RotorSpeed, bEngine ? 1.f : 0.f, Dt, bEngine ? .45f : .22f);
	RotorAngle = FMath::Fmod(RotorAngle + RotorSpeed * 1500.f * Dt, 360.f);
	if (Rotor) Rotor->SetRelativeRotation(FRotator(0, RotorAngle, 0));
	if (TailRotor) TailRotor->SetRelativeRotation(FRotator(-RotorAngle * 2.f, 0, 0));
	for (int32 i = 0; i < Def->Guns.Num(); ++i)
	{
		FTCGunAim& S = AimShown[i];
		if (!Aim.IsValidIndex(i)) continue;
		S.Yaw += FMath::FindDeltaAngleDegrees(S.Yaw, Aim[i].Yaw) * FMath::Min(1.f, Dt * 12.f);
		S.Pitch = FMath::FInterpTo(S.Pitch, Aim[i].Pitch, Dt, 12.f);
		if (Def->Guns[i].bTurret)
		{
			if (i > 0 && TurretMesh[i] == TurretMesh[0]) continue;
			if (TurretMesh[i]) TurretMesh[i]->SetRelativeRotation(FRotator(0, S.Yaw, 0));
			if (GunMesh[i]) GunMesh[i]->SetRelativeRotation(FRotator(FMath::Clamp(S.Pitch, -60.f, 70.f), 0, 0));
		}
		else if (GunMesh[i]) GunMesh[i]->SetRelativeRotation(FRotator(S.Pitch, S.Yaw, 0));
	}
	const ATCGameState* GS = ATCGameState::Get(this);
	const bool bBeam = bEngine && bLights && Hp > 0 && GS && GS->Sky && GS->Sky->NightFactor > .2f;
	for (USpotLightComponent* L : Beams) if (L->IsVisible() != bBeam) L->SetVisibility(bBeam);
	if (Motor)
	{
		if (bEngine && !Motor->IsPlaying()) Motor->Play();
		if (!bEngine && RotorSpeed < .1f && Motor->IsPlaying()) Motor->Stop();
		const float S = FMath::Clamp(Velocity.Size() / (Def->MaxSpeed * 100), 0.f, 1.2f);
		Motor->SetPitchMultiplier(IsAir() ? .55f + .4f * RotorSpeed + .15f * S : .7f + .75f * S + .15f * FMath::Abs(Drive.Throttle));
		Motor->SetVolumeMultiplier((IsAir() ? RotorSpeed : .6f + .4f * FMath::Abs(Drive.Throttle)) * .8f);
	}
	SmokeWait -= Dt;
	if (SmokeWait <= 0.f && GetNetMode() != NM_DedicatedServer)
	{
		SmokeWait = .12f;
		UTCFx* Fx = UTCFx::Get(this);
		if (Fx && HpPct < .4f && HpPct > 0.f) Fx->Smoke(GetActorLocation() + GetActorForwardVector() * Def->Box.X * 35 + FVector(0, 0, 60), 70, 2.2f, FLinearColor(.05f, .05f, .05f), .5f);
		if (Fx && !IsAir() && Velocity.Size() > 700 && Wheel.Num())
		{
			const FWheel& W = Wheel[FMath::RandRange(0, Wheel.Num() - 1)];
			if (W.bGround) Fx->Smoke(Mesh->GetComponentTransform().TransformPosition(W.P - FVector(30, 0, Def->WheelRadius * 90)), 60, 1.5f, FLinearColor(.42f, .36f, .28f), .16f);
		}
		if (Fx && IsAir() && Altitude() < 900 && RotorSpeed > .7f && Def->Kind != ETCVehicleKind::Drone) { const float A = FMath::FRand() * 6.28f; Fx->Smoke(GetActorLocation() + FVector(FMath::Cos(A) * 700, FMath::Sin(A) * 700, -Altitude() - Def->BoxZ * 100 + 30), 130, 1.6f, FLinearColor(.45f, .40f, .32f), .12f); }
	}
}

void ATCVehicle::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!Def) { Setup(); return; }
	for (float& C : Cool) C -= Dt;
	if (HasAuthority())
	{
		if (Hp > 0.f)
		{
			if (Seats.Num() && Seats[0] && !bEngine) bEngine = true;
			WatchT -= Dt;
			GlideT -= Dt;
			StallT -= Dt;
			if (WatchT <= 0.f) { WatchT = .4f; Watch(); }
			AiCrew(Dt);
			if (bRail) Rail(Dt);
			else Physics(Dt);
			Healing -= Dt;
			if (Healing <= 0.f)
			{
				Healing = 1.f;
				ATCGameState* GS = ATCGameState::Get(this);
				if (Id == TEXT("Ambulance") && GS->HQ() && GS->HQ()->Stock[ETCRes::Medicine] > 0)
				{
					for (AActor* A : Seats)
					{
						if (ATCNpc* N = Cast<ATCNpc>(A)) N->Heal(3.f);
						if (ATCCharacter* C = Cast<ATCCharacter>(A)) C->Health = FMath::Min(C->MaxHealth(), C->Health + 3.f);
					}
				}
				if (HpPct < 1.f && GS->HQ() && GS->HQ()->Owns(GetActorLocation()) && Velocity.Size() < 100)
				{
					bool bPad = GS->HQ()->HasRoom(ETCRoom::Garage);
					for (const TWeakObjectPtr<ATCBuildable>& B : GS->HQ()->Objects) if (B.IsValid() && B->Def && (B->Def->Func == ETCFunc::Helipad || B->Def->Func == ETCFunc::VehiclePad) && FVector::DistSquared2D(B->GetActorLocation(), GetActorLocation()) < FMath::Square(1300.f)) bPad = true;
					if (bPad) Fix(Def->Hp * .02f);
				}
			}
		}
	}
	else if (bNet)
	{
		NetAge += Dt;
		const FVector T = NetP + NetV * FMath::Min(NetAge, .25f);
		Velocity = NetV;
		const FVector P = GetActorLocation();
		SetActorLocationAndRotation(FVector::DistSquared(P, T) > FMath::Square(1500.f) ? T : FMath::Lerp(P, T, FMath::Min(1.f, Dt * 14.f)), FQuat::Slerp(GetActorQuat(), NetQ, FMath::Min(1.f, Dt * 12.f)));
		WatchT -= Dt;
		if (WatchT <= 0.f)
		{
			WatchT = .5f;
			const APlayerController* PC = GetWorld()->GetFirstPlayerController();
			FVector E = P;
			FRotator R;
			if (PC) PC->GetPlayerViewPoint(E, R);
			SetActorTickInterval(NumRiders() == 0 && NetV.SizeSquared() < 100.0 && FVector::DistSquared(E, P) > FMath::Square(15000.0) ? .5f : 0.f);
		}
	}
	if (GetNetMode() != NM_DedicatedServer) Visuals(Dt);
}
