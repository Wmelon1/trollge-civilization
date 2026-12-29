#include "TCFx.h"
#include "TrollgeCivilization.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "Components/DecalComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"

namespace
{
	constexpr int32 MaxParts = 5200;
	FVector RandDir() { return FMath::VRand(); }
	float R(float A, float B) { return FMath::FRandRange(A, B); }
}

UTCFx* UTCFx::Get(const UObject* Ctx)
{
	const UWorld* W = Ctx ? Ctx->GetWorld() : nullptr;
	return W ? W->GetSubsystem<UTCFx>() : nullptr;
}

void UTCFx::Ensure()
{
	if (Holder)
	{
		return;
	}
	UWorld* W = GetWorld();
	FActorSpawnParameters SP;
	SP.ObjectFlags |= RF_Transient;
	Holder = W->SpawnActor<AActor>(SP);
	USceneComponent* Root = NewObject<USceneComponent>(Holder);
	Holder->SetRootComponent(Root);
	Root->RegisterComponent();
	UStaticMesh* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Meshes/Basic/SM_Plane.SM_Plane"));
	auto Make = [&](const TCHAR* Mat)
	{
		UInstancedStaticMeshComponent* C = NewObject<UInstancedStaticMeshComponent>(Holder);
		C->SetCanEverAffectNavigation(false);
		C->SetStaticMesh(Plane);
		C->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, Mat));
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCastShadow(false);
		C->bAffectDynamicIndirectLighting = false;
		C->NumCustomDataFloats = 6;
		C->bNeverDistanceCull = true;
		C->SetupAttachment(Root);
		C->RegisterComponent();
		return C;
	};
	Add_ = Make(TEXT("/Game/Materials/M_FXAdd.M_FXAdd"));
	Smoke_ = Make(TEXT("/Game/Materials/M_FXSmoke.M_FXSmoke"));
	Smoke_->SetTranslucentSortPriority(1);
	Add_->SetTranslucentSortPriority(2);
	for (int32 i = 0; i < 12; ++i)
	{
		UPointLightComponent* L = NewObject<UPointLightComponent>(Holder);
		L->SetMobility(EComponentMobility::Movable);
		L->SetCastShadows(false);
		L->SetIntensityUnits(ELightUnits::Candelas);
		L->SetVisibility(false);
		L->SetupAttachment(Root);
		L->RegisterComponent();
		Lights.Add(L);
		LightStates.AddDefaulted();
	}
	InkDecal = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_InkDecal.M_InkDecal"));
	HoleDecal = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_HoleDecal.M_HoleDecal"));
}

void UTCFx::Add(const FTCParticle& P)
{
	if (GetWorld()->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	if (Parts.Num() < MaxParts)
	{
		FTCParticle& Q = Parts.Add_GetRef(P);
		Q.Max = FMath::Max(Q.Life, 0.01f);
		Q.Seed = FMath::FRand() * 10.f;
	}
}

void UTCFx::Tick(float Dt)
{
	Super::Tick(Dt);
	for (int32 i = Delayed.Num() - 1; i >= 0; --i)
	{
		Delayed[i].T -= Dt;
		if (Delayed[i].T <= 0.f)
		{
			const FDelayed D = Delayed[i];
			Delayed.RemoveAtSwap(i);
			Play2D(D.N, D.V, D.P);
		}
	}
	if (!Holder && Parts.Num() == 0)
	{
		return;
	}
	Ensure();
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const FVector Cam = PC && PC->PlayerCameraManager ? PC->PlayerCameraManager->GetCameraLocation() : FVector::ZeroVector;
	const FRotationMatrix CamM(PC && PC->PlayerCameraManager ? PC->PlayerCameraManager->GetCameraRotation() : FRotator::ZeroRotator);
	const FVector CR = CamM.GetUnitAxis(EAxis::Y), CU = CamM.GetUnitAxis(EAxis::Z), CF = CamM.GetUnitAxis(EAxis::X);

	TArray<FTransform> XA, XS;
	TArray<float> DA, DS;
	XA.Reserve(Parts.Num());
	for (int32 i = Parts.Num() - 1; i >= 0; --i)
	{
		FTCParticle& P = Parts[i];
		P.Life -= Dt;
		if (P.Life <= 0.f)
		{
			Parts.RemoveAtSwap(i, EAllowShrinking::No);
			continue;
		}
		P.V *= FMath::Max(0.f, 1.f - P.Drag * Dt);
		P.V.Z -= P.Grav * Dt;
		P.P += P.V * Dt;
		const float T = 1.f - P.Life / P.Max;
		const float S = FMath::Lerp(P.S0, P.S1, FMath::Sqrt(T));
		float A = P.Alpha * (P.bAdd ? FMath::Square(1.f - T) : FMath::Min(1.f, T * 8.f) * (1.f - T));
		FTransform X;
		if (P.Shape == 1)
		{
			const FVector Ax = P.Axis.IsNearlyZero() ? P.V.GetSafeNormal() : P.Axis;
			const FVector Side = FVector::CrossProduct(Ax, (Cam - P.P).GetSafeNormal()).GetSafeNormal();
			const float L = P.Len > 0 ? P.Len : FMath::Max(S * 2.f, float(P.V.Size()) * 0.03f);
			X = FTransform(FRotationMatrix::MakeFromXY(Ax, Side.IsNearlyZero() ? CR : Side).ToQuat(), P.P, FVector(L / 100.f, S / 100.f, 1.f));
		}
		else if (P.bFlat)
		{
			X = FTransform(FQuat::Identity, P.P, FVector(S / 50.f, S / 50.f, 1.f));
		}
		else
		{
			const float Rot = P.Seed + T * (P.bAdd ? 0.f : 0.8f);
			const FVector Rt = CR * FMath::Cos(Rot) + CU * FMath::Sin(Rot);
			X = FTransform(FRotationMatrix::MakeFromXZ(Rt, -CF).ToQuat(), P.P, FVector(S / 50.f, S / 50.f, 1.f));
		}
		TArray<FTransform>& XX = P.bAdd ? XA : XS;
		TArray<float>& DD = P.bAdd ? DA : DS;
		XX.Add(X);
		DD.Append({P.C.R, P.C.G, P.C.B, A, P.Seed, float(P.Shape)});
	}
	auto Push = [](UInstancedStaticMeshComponent* C, TArray<FTransform>& X, TArray<float>& D)
	{
		const int32 Have = C->GetInstanceCount();
		if (X.Num() == 0 && Have == 0)
		{
			return;
		}
		if (X.Num() > Have)
		{
			TArray<FTransform> More;
			More.Init(FTransform(FQuat::Identity, FVector(0, 0, -1e6), FVector::ZeroVector), FMath::Max(256, X.Num() - Have));
			C->AddInstances(More, false, true, false);
		}
		const int32 N = C->GetInstanceCount();
		const int32 Live = X.Num();
		while (X.Num() < N)
		{
			X.Add(FTransform(FQuat::Identity, FVector(0, 0, -1e6), FVector::ZeroVector));
		}
		if (Live > 0)
		{
			C->SetCustomData(0, Live - 1, D, false);
		}
		C->BatchUpdateInstancesTransforms(0, X, true, true, true);
	};
	Push(Add_, XA, DA);
	Push(Smoke_, XS, DS);

	for (int32 i = 0; i < Lights.Num(); ++i)
	{
		FLightState& L = LightStates[i];
		if (L.Life > 0.f)
		{
			L.Life -= Dt;
			const float K = FMath::Max(0.f, L.Life / L.Max);
			Lights[i]->SetIntensity(L.I * K * K);
			Lights[i]->SetVisibility(L.Life > 0.f);
		}
	}
}

void UTCFx::Light(const FVector& L, const FLinearColor& C, float Intensity, float Radius, float Life)
{
	Ensure();
	int32 Best = 0;
	for (int32 i = 1; i < Lights.Num(); ++i)
	{
		if (LightStates[i].Life < LightStates[Best].Life)
		{
			Best = i;
		}
	}
	LightStates[Best] = {Life, FMath::Max(Life, 0.01f), Intensity};
	Lights[Best]->SetWorldLocation(L);
	Lights[Best]->SetLightColor(C);
	Lights[Best]->SetAttenuationRadius(Radius);
	Lights[Best]->SetIntensity(Intensity);
	Lights[Best]->SetVisibility(true);
}

void UTCFx::Muzzle(const FVector& L, const FVector& Dir, float Scale, const FLinearColor& C)
{
	FTCParticle P;
	P.P = L + Dir * 6 * Scale;
	P.Shape = 4; P.Life = .045f; P.S0 = 14 * Scale; P.S1 = 26 * Scale; P.C = C * 9.f;
	Add(P);
	P.Shape = 1; P.Axis = Dir; P.Len = 46 * Scale; P.P = L + Dir * 24 * Scale; P.S0 = 9 * Scale; P.S1 = 14 * Scale; P.C = C * 7.f;
	Add(P);
	FTCParticle S;
	S.bAdd = false; S.Shape = 2; S.P = L + Dir * 14; S.V = Dir * R(60, 160) + FVector(0, 0, 30); S.Drag = 3; S.Life = R(.35f, .7f); S.S0 = 5 * Scale; S.S1 = 26 * Scale; S.C = FLinearColor(.5f, .5f, .5f); S.Alpha = .14f;
	Add(S);
	Light(L + Dir * 20, C, 34.f * Scale, 650.f * Scale, .06f);
}

void UTCFx::Tracer(const FVector& A, const FVector& B, const FLinearColor& C, float Width, float Life)
{
	const FVector D = B - A;
	const float L = D.Size();
	if (L < 250.f)
	{
		return;
	}
	FTCParticle P;
	P.Shape = 1; P.Axis = D / L; P.Len = FMath::Min(L * .5f, 900.f); P.P = A + P.Axis * R(.25f, .7f) * L; P.V = P.Axis * 9000.f; P.Life = FMath::Min(Life, L / 18000.f + .02f); P.S0 = P.S1 = Width; P.C = C * 6.f;
	Add(P);
}

void UTCFx::Beam(const FVector& A, const FVector& B, const FLinearColor& C, float Width, float Life)
{
	const FVector D = B - A;
	const float L = D.Size();
	FTCParticle P;
	P.Shape = 1; P.Axis = D.GetSafeNormal(); P.Len = L; P.P = (A + B) * .5; P.Life = Life; P.S0 = Width; P.S1 = Width * .3f; P.C = C * 8.f;
	Add(P);
	P.S0 = Width * 4.f; P.S1 = Width * 6.f; P.C = C * 1.2f;
	Add(P);
}

void UTCFx::Arc(const FVector& A, const FVector& B, const FLinearColor& C, float Width)
{
	const FVector D = B - A;
	const int32 N = FMath::Clamp(int32(D.Size() / 90.f), 3, 16);
	FVector Prev = A;
	for (int32 i = 1; i <= N; ++i)
	{
		const FVector Q = i == N ? B : A + D * (float(i) / N) + RandDir() * FMath::Min(60.f, float(D.Size()) * .08f);
		Beam(Prev, Q, C, Width, .09f);
		Prev = Q;
	}
	Light(B, C, 40, 700, .1f);
}

void UTCFx::Impact(const FVector& L, const FVector& N, ETCImpact Type, float Scale)
{
	if (Type == ETCImpact::Ink)
	{
		Ink(L, N, Scale * .6f);
		return;
	}
	const bool bMetal = Type == ETCImpact::Metal;
	const FLinearColor DustC = Type == ETCImpact::Dirt ? FLinearColor(.24f, .18f, .12f) : Type == ETCImpact::Wood ? FLinearColor(.36f, .26f, .16f) : Type == ETCImpact::Flesh ? FLinearColor(.18f, .02f, .02f) : FLinearColor(.48f, .47f, .45f);
	for (int32 i = 0; i < (bMetal ? 7 : 3); ++i)
	{
		FTCParticle P;
		P.Shape = 1; P.P = L; P.V = (N + RandDir() * .8f).GetSafeNormal() * R(250, 900); P.Grav = 980; P.Life = R(.12f, .4f); P.S0 = 1.6f * Scale; P.S1 = .6f; P.C = FLinearColor(1.f, .55f, .18f) * (bMetal ? 7.f : 2.5f);
		Add(P);
	}
	for (int32 i = 0; i < 3; ++i)
	{
		FTCParticle P;
		P.bAdd = false; P.Shape = 2; P.P = L + N * 4; P.V = (N + RandDir() * .4f) * R(40, 160); P.Drag = 3; P.Life = R(.4f, .9f); P.S0 = 6 * Scale; P.S1 = R(18, 34) * Scale; P.C = DustC; P.Alpha = .4f;
		Add(P);
	}
	if (Type != ETCImpact::Flesh)
	{
		Decal(L, N, R(5, 8) * Scale, false);
	}
}

void UTCFx::Explosion(const FVector& L, float Rad)
{
	const float S = Rad / 500.f;
	FTCParticle P;
	P.P = L; P.Life = .16f; P.S0 = Rad * .5f; P.S1 = Rad * 1.1f; P.C = FLinearColor(1.f, .72f, .35f) * 10.f;
	Add(P);
	for (int32 i = 0; i < 16; ++i)
	{
		FTCParticle F;
		F.Shape = 2; F.P = L + RandDir() * Rad * .15f; F.V = RandDir() * Rad * R(.6f, 2.f) + FVector(0, 0, Rad * .5f); F.Drag = 4; F.Life = R(.3f, .8f); F.S0 = Rad * .14f; F.S1 = Rad * R(.3f, .5f); F.C = FLinearColor(1.f, R(.28f, .5f), .06f) * R(3.f, 7.f);
		Add(F);
	}
	for (int32 i = 0; i < 14; ++i)
	{
		FTCParticle F;
		F.bAdd = false; F.Shape = 2; F.P = L + RandDir() * Rad * .2f; F.V = RandDir() * Rad * R(.2f, .9f) + FVector(0, 0, Rad * R(.3f, .9f)); F.Drag = 1.6f; F.Life = R(1.4f, 3.6f); F.S0 = Rad * .18f; F.S1 = Rad * R(.45f, .85f); const float G = R(.03f, .12f); F.C = FLinearColor(G, G * .95f, G * .9f); F.Alpha = .75f;
		Add(F);
	}
	for (int32 i = 0; i < 26; ++i)
	{
		FTCParticle F;
		F.Shape = 1; F.P = L; F.V = (RandDir() + FVector(0, 0, .5f)).GetSafeNormal() * R(700, 2600) * FMath::Sqrt(S); F.Grav = 980; F.Drag = .6f; F.Life = R(.4f, 1.3f); F.S0 = 3.5f; F.S1 = 1; F.C = FLinearColor(1.f, .5f, .14f) * 7.f;
		Add(F);
	}
	Ring(L + FVector(0, 0, 20), Rad * 1.6f, .35f, FLinearColor(1.f, .7f, .4f) * 1.4f);
	Light(L + FVector(0, 0, 80), FLinearColor(1.f, .58f, .22f), 900.f * S, Rad * 5.f, .45f);
	Decal(L, FVector::UpVector, Rad * .35f, true);
	PlayAt(Rad > 900 ? TEXT("ExplosionBig") : TEXT("Explosion"), L, 1.f, R(.88f, 1.1f), FMath::Max(16000.f, Rad * 26.f));
}

void UTCFx::Ink(const FVector& L, const FVector& Dir, float Scale)
{
	for (int32 i = 0; i < 5; ++i)
	{
		FTCParticle P;
		P.bAdd = false; P.Shape = 2; P.P = L; P.V = (Dir + RandDir() * .7f) * R(80, 380); P.Grav = 700; P.Drag = 1.5f; P.Life = R(.3f, .7f); P.S0 = 5 * Scale; P.S1 = R(10, 26) * Scale; P.C = FLinearColor(.004f, .004f, .005f); P.Alpha = 1.6f;
		Add(P);
	}
	if (FMath::FRand() < .35f)
	{
		Decal(L - FVector(0, 0, 60), FVector::UpVector, R(18, 46) * Scale, true);
	}
}

void UTCFx::InkBurst(const FVector& L, float Scale)
{
	for (int32 i = 0; i < 26; ++i)
	{
		FTCParticle P;
		P.bAdd = false; P.Shape = 2; P.P = L + RandDir() * 30 * Scale; P.V = (RandDir() + FVector(0, 0, .6f)) * R(120, 620) * FMath::Sqrt(Scale); P.Grav = 780; P.Drag = 1.1f; P.Life = R(.5f, 1.4f); P.S0 = 9 * Scale; P.S1 = R(20, 60) * Scale; P.C = FLinearColor(.003f, .003f, .004f); P.Alpha = 1.8f;
		Add(P);
	}
	Decal(L, FVector::UpVector, R(110, 170) * Scale, true);
	PlayAt(TEXT("Ink"), L, .9f, R(.8f, 1.15f), 5000);
}

void UTCFx::Flame(const FVector& L, const FVector& V)
{
	FTCParticle P;
	P.Shape = 2; P.P = L; P.V = V + RandDir() * 110; P.Drag = 1.3f; P.Grav = -160; P.Life = R(.35f, .75f); P.S0 = 7; P.S1 = R(60, 120); P.C = FLinearColor(1.f, R(.25f, .5f), .05f) * R(2.5f, 5.f);
	Add(P);
	if (FMath::FRand() < .25f)
	{
		Smoke(L + V * .3f, 90, 1.2f, FLinearColor(.03f, .03f, .03f), .4f);
	}
	if (FMath::FRand() < .15f)
	{
		Light(L + V * .25f, FLinearColor(1.f, .45f, .1f), 60, 900, .15f);
	}
}

void UTCFx::Frost(const FVector& L, const FVector& V)
{
	FTCParticle P;
	P.Shape = 2; P.P = L; P.V = V + RandDir() * 90; P.Drag = 1.5f; P.Life = R(.4f, .8f); P.S0 = 6; P.S1 = R(60, 110); P.C = FLinearColor(.45f, .8f, 1.f) * R(.5f, 1.1f);
	Add(P);
}

void UTCFx::Smoke(const FVector& L, float Size, float Life, const FLinearColor& C, float Alpha)
{
	FTCParticle P;
	P.bAdd = false; P.Shape = 2; P.P = L; P.V = FVector(R(-30, 30), R(-30, 30), R(60, 150)); P.Drag = .5f; P.Life = Life * R(.8f, 1.2f); P.S0 = Size * .35f; P.S1 = Size; P.C = C; P.Alpha = Alpha;
	Add(P);
}

void UTCFx::Ring(const FVector& L, float Radius, float Life, const FLinearColor& C)
{
	FTCParticle P;
	P.Shape = 3; P.bFlat = true; P.P = L; P.Life = Life; P.S0 = Radius * .15f; P.S1 = Radius; P.C = C;
	Add(P);
}

void UTCFx::Dust(const FVector& L, float Scale)
{
	for (int32 i = 0; i < 9; ++i)
	{
		FTCParticle P;
		P.bAdd = false; P.Shape = 2; P.P = L; const float A = i * .7f; P.V = FVector(FMath::Cos(A), FMath::Sin(A), .3f) * R(160, 420) * Scale; P.Drag = 2.4f; P.Life = R(.7f, 1.5f); P.S0 = 24 * Scale; P.S1 = R(80, 150) * Scale; P.C = FLinearColor(.34f, .28f, .20f); P.Alpha = .45f;
		Add(P);
	}
}

void UTCFx::Nuke(const FVector& L, float Rad)
{
	FTCParticle P;
	P.P = L + FVector(0, 0, Rad * .2f); P.Life = 1.6f; P.S0 = Rad * .6f; P.S1 = Rad * 2.4f; P.C = FLinearColor(1.f, .92f, .75f) * 24.f;
	Add(P);
	for (int32 i = 0; i < 150; ++i)
	{
		FTCParticle F;
		const bool bStem = i < 60;
		const float A = R(0, 6.28f);
		F.bAdd = i % 3 == 0; F.Shape = 2;
		F.P = L + FVector(FMath::Cos(A), FMath::Sin(A), 0) * (bStem ? Rad * R(.02f, .16f) : Rad * R(.1f, .5f)) + FVector(0, 0, bStem ? R(0, Rad * .9f) : Rad * R(.85f, 1.25f));
		F.V = FVector(FMath::Cos(A), FMath::Sin(A), 0) * Rad * (bStem ? .01f : .06f) + FVector(0, 0, Rad * R(.05f, .11f));
		F.Drag = .12f; F.Life = R(7.f, 16.f); F.S0 = Rad * .14f; F.S1 = Rad * R(.3f, .5f);
		F.C = F.bAdd ? FLinearColor(1.f, .38f, .08f) * R(1.f, 3.f) : FLinearColor(.12f, .10f, .09f); F.Alpha = F.bAdd ? .8f : .8f;
		Add(F);
	}
	Ring(L + FVector(0, 0, 200), Rad * 2.6f, 2.4f, FLinearColor(1.f, .85f, .6f) * 3.f);
	Light(L + FVector(0, 0, Rad * .5f), FLinearColor(1.f, .8f, .5f), 900000.f, Rad * 6.f, 5.f);
	Play2D(TEXT("ExplosionBig"), 1.f, .55f);
	Play2D(TEXT("Thunder"), 1.f, .6f, .6f);
}

void UTCFx::Decal(const FVector& L, const FVector& N, float Size, bool bInk)
{
	Ensure();
	UMaterialInterface* M = bInk ? InkDecal : HoleDecal;
	if (!M)
	{
		return;
	}
	const FRotator Rot = FRotationMatrix::MakeFromX(-N).Rotator() + FRotator(0, 0, R(0, 360));
	const FVector Sz(FMath::Max(14.f, Size * .6f), Size, Size);
	if (Decals.Num() < 160)
	{
		UDecalComponent* D = NewObject<UDecalComponent>(Holder);
		D->SetFadeScreenSize(.004f);
		D->SetupAttachment(Holder->GetRootComponent());
		D->RegisterComponent();
		Decals.Add(D);
		NextDecal = Decals.Num() - 1;
	}
	UDecalComponent* D = Decals[NextDecal];
	NextDecal = (NextDecal + 1) % 160;
	D->SetDecalMaterial(M);
	D->DecalSize = Sz;
	D->SetWorldLocationAndRotation(L, Rot);
	D->MarkRenderStateDirty();
}

USoundBase* UTCFx::Sound(FName Name)
{
	if (TObjectPtr<USoundBase>* S = Sounds.Find(Name))
	{
		return *S;
	}
	const FString P = FString::Printf(TEXT("/Game/Audio/S_%s"), *Name.ToString());
	USoundBase* S = FPackageName::DoesPackageExist(P) ? LoadObject<USoundBase>(nullptr, *(P + TEXT(".S_") + Name.ToString())) : nullptr;
	Sounds.Add(Name, S);
	return S;
}

USoundAttenuation* UTCFx::Attenuation(float Radius)
{
	const int32 K = FMath::RoundToInt(FMath::Loge(FMath::Max(Radius, 100.f)) * 4.f);
	if (TObjectPtr<USoundAttenuation>* A = Attens.Find(K))
	{
		return *A;
	}
	USoundAttenuation* A = NewObject<USoundAttenuation>(this);
	FSoundAttenuationSettings& S = A->Attenuation;
	S.bAttenuate = true;
	S.bSpatialize = true;
	S.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound;
	S.dBAttenuationAtMax = -46.f;
	S.AttenuationShape = EAttenuationShape::Sphere;
	S.AttenuationShapeExtents = FVector(FMath::Max(150.f, Radius * .06f));
	S.FalloffDistance = Radius;
	S.bAttenuateWithLPF = true;
	S.LPFRadiusMin = Radius * .25f;
	S.LPFRadiusMax = Radius;
	S.LPFFrequencyAtMax = 1400.f;
	S.bEnableOcclusion = false;
	Attens.Add(K, A);
	return A;
}

void UTCFx::Play2D(FName Name, float Vol, float Pitch, float Delay)
{
	if (Delay > 0.f)
	{
		Delayed.Add({Name, Vol, Pitch, Delay});
		return;
	}
	if (USoundBase* S = Sound(Name))
	{
		UGameplayStatics::PlaySound2D(this, S, Vol * MasterVolume, Pitch);
	}
}

void UTCFx::PlayAt(FName Name, const FVector& L, float Vol, float Pitch, float Radius)
{
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (PC && PC->PlayerCameraManager && FVector::DistSquared(PC->PlayerCameraManager->GetCameraLocation(), L) > FMath::Square(Radius * 1.1f))
	{
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	float& Last = LastPlayed.FindOrAdd(Name);
	if (Now - Last < .025f)
	{
		return;
	}
	Last = Now;
	if (USoundBase* S = Sound(Name))
	{
		UGameplayStatics::PlaySoundAtLocation(this, S, L, Vol * MasterVolume, Pitch, 0.f, Attenuation(Radius));
	}
}

UAudioComponent* UTCFx::Loop(FName Name, USceneComponent* Attach, float Vol, float Radius)
{
	USoundBase* S = Sound(Name);
	if (!S || !Attach)
	{
		return nullptr;
	}
	UAudioComponent* C = NewObject<UAudioComponent>(Attach->GetOwner());
	C->SetSound(S);
	C->bAutoDestroy = false;
	C->AttenuationSettings = Attenuation(Radius);
	C->SetVolumeMultiplier(Vol * MasterVolume);
	C->SetupAttachment(Attach);
	C->RegisterComponent();
	C->Play();
	return C;
}
