#include "TCAnim.h"
#include "TrollgeCivilization.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimNodeBase.h"
#include "AnimationRuntime.h"
#include "BonePose.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Misc/PackageName.h"
#include "TwoBoneIK.h"

// ------------------------------------------------------------------ clip library
UTCClips* UTCClips::Get(const UObject* Ctx)
{
	const UWorld* W = Ctx ? Ctx->GetWorld() : nullptr;
	const UGameInstance* GI = W ? W->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UTCClips>() : nullptr;
}

UAnimSequence* UTCClips::Load(FName Id, const FString& Path)
{
	FString Name;
	Path.Split(TEXT("/"), nullptr, &Name, ESearchCase::CaseSensitive, ESearchDir::FromEnd);
	if (!FPackageName::DoesPackageExist(Path))
	{
		return nullptr;
	}
	UAnimSequence* S = LoadObject<UAnimSequence>(nullptr, *(Path + TEXT(".") + Name));
	if (S)
	{
		Clips.Add(Id, S);
	}
	return S;
}

void UTCClips::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	const FString M = TEXT("/Game/Characters/Mannequins/Anims/");
	const TCHAR* Dirs[4] = {TEXT("Fwd"), TEXT("Right"), TEXT("Bwd"), TEXT("Left")};
	const TCHAR* Names[3] = {TEXT("Unarmed"), TEXT("Rifle"), TEXT("Pistol")};
	for (int32 s = 0; s < 3; ++s)
	{
		FSet& S = Sets[s];
		const FString N = Names[s];
		S.Idle = Load(FName(N + TEXT("_Idle")), M + (s == 0 ? FString(TEXT("Unarmed/MM_Idle")) : FString::Printf(TEXT("%s/MF_%s_Idle_ADS"), *N, *N)));
		S.Fall = Load(FName(N + TEXT("_Fall")), M + (s == 0 ? FString(TEXT("Unarmed/Jump/MM_Fall_Loop")) : FString::Printf(TEXT("%s/Jump/MM_%s_Jump_Fall_Loop"), *N, *N)));
		for (int32 d = 0; d < 4; ++d)
		{
			S.Walk[d] = Load(FName(FString::Printf(TEXT("%s_Walk_%s"), *N, Dirs[d])), FString::Printf(TEXT("%s%s/Walk/MF_%s_Walk_%s"), *M, *N, *N, Dirs[d]));
			S.Jog[d] = Load(FName(FString::Printf(TEXT("%s_Jog_%s"), *N, Dirs[d])), FString::Printf(TEXT("%s%s/Jog/MF_%s_Jog_%s"), *M, *N, *N, Dirs[d]));
		}
		auto Stride = [](const UAnimSequence* A, float Fallback)
		{
			if (!A)
			{
				return Fallback;
			}
			const float D = float(A->ExtractRootMotionFromRange(0.0, A->GetPlayLength(), FAnimExtractContext()).GetTranslation().Size2D());
			return D > 40.f ? D : Fallback;
		};
		S.WalkStride = Stride(S.Walk[0], 160.f);
		S.JogStride = Stride(S.Jog[0], 330.f);
		UE_LOG(LogTC, Display, TEXT("Clips %s: walk stride %.0f in %.2fs, jog stride %.0f in %.2fs"), *N, S.WalkStride, S.Walk[0] ? S.Walk[0]->GetPlayLength() : 0.f, S.JogStride, S.Jog[0] ? S.Jog[0]->GetPlayLength() : 0.f);
	}
	const TPair<const TCHAR*, const TCHAR*> Extra[] = {
		{TEXT("Rifle_Fire"), TEXT("Rifle/MM_Rifle_Fire")}, {TEXT("Rifle_Reload"), TEXT("Rifle/MM_Rifle_Reload")}, {TEXT("Rifle_Equip"), TEXT("Rifle/MM_Rifle_Equip")},
		{TEXT("Pistol_Fire"), TEXT("Pistol/MM_Pistol_Fire")}, {TEXT("Pistol_Reload"), TEXT("Pistol/MM_Pistol_Reload")}, {TEXT("Pistol_Equip"), TEXT("Pistol/MM_Pistol_Equip")},
		{TEXT("Melee_0"), TEXT("Unarmed/Attack/MM_Attack_01")}, {TEXT("Melee_1"), TEXT("Unarmed/Attack/MM_Attack_02")}, {TEXT("Melee_2"), TEXT("Unarmed/Attack/MM_Attack_03")},
		{TEXT("Hit_0"), TEXT("Rifle/HitReact/MM_HitReact_Front_Lgt_01")}, {TEXT("Hit_1"), TEXT("Rifle/HitReact/MM_HitReact_Front_Lgt_02")}, {TEXT("Hit_2"), TEXT("Rifle/HitReact/MM_HitReact_Front_Med_01")}, {TEXT("Hit_Heavy"), TEXT("Rifle/HitReact/MM_HitReact_Front_Hvy_01")},
		{TEXT("Death_0"), TEXT("Death/MM_Death_Back_01")}, {TEXT("Death_1"), TEXT("Death/MM_Death_Front_01")}, {TEXT("Death_2"), TEXT("Death/MM_Death_Front_02")}, {TEXT("Death_3"), TEXT("Death/MM_Death_Left_01")}, {TEXT("Death_4"), TEXT("Death/MM_Death_Right_01")}, {TEXT("Death_5"), TEXT("Death/MM_Death_Front_03")},
	};
	for (const auto& E : Extra)
	{
		Load(E.Key, M + E.Value);
	}
	const TCHAR* Own[] = {TEXT("Carry"), TEXT("Carried"), TEXT("SitIdle"), TEXT("SitType"), TEXT("SitTalk"), TEXT("SitEat"), TEXT("Sleep"), TEXT("Talk"), TEXT("TalkCalm"), TEXT("Work"), TEXT("Console"), TEXT("Farm"), TEXT("Repair"), TEXT("Treat"), TEXT("Salute"), TEXT("Cower"), TEXT("Panic"), TEXT("Drive"), TEXT("Gunner"), TEXT("Cheer"), TEXT("Think"), TEXT("CrossArms"), TEXT("Lean"), TEXT("Pushups"), TEXT("Wave"), TEXT("Point"), TEXT("Wounded"), TEXT("Pray"), TEXT("Cook"), TEXT("Radio"), TEXT("Clipboard"), TEXT("AtEase"), TEXT("Dance")};
	int32 Have = 0;
	for (const TCHAR* C : Own)
	{
		Have += Load(C, FString::Printf(TEXT("/Game/Characters/Anims/A_%s"), C)) ? 1 : 0;
	}
	UE_LOG(LogTC, Display, TEXT("Clips loaded: %d (%d own activities)"), Clips.Num(), Have);
}

// ------------------------------------------------------------------ body
void UTCAnim::SetActivity(FName Clip, bool bLoop, float Rate, float Blend)
{
	if (ActName == Clip)
	{
		return;
	}
	ActName = Clip;
	bActLoop = bLoop;
	ActRate = Rate;
	ActBlend = Blend;
	++ActSerial;
}

void UTCAnim::PlayShot(FName Clip, bool bUpper, float Rate, float Blend)
{
	ShotName = Clip;
	bShotUpper = bUpper;
	ShotRate = Rate;
	ShotBlend = Blend;
	++ShotSerial;
}

void FTCAnimProxy::PreUpdate(UAnimInstance* I, float Dt)
{
	FAnimInstanceProxy::PreUpdate(I, Dt);
	UTCAnim* A = CastChecked<UTCAnim>(I);
	In = A->In;
	if (!A->bKicked)
	{
		In.Kick = 0.f;
	}
	A->bKicked = false;
	if (!Lib)
	{
		Lib = UTCClips::Get(I);
		Phase = In.Seed / 255.f;
		IdleTime = In.Seed * .37f;
	}
	if (ActSerial != A->ActSerial)
	{
		ActSerial = A->ActSerial;
		OldAct = Act;
		OldAct.bOut = true;
		Act = FPlay();
		Act.Seq = Lib ? Lib->Find(A->ActName) : nullptr;
		Act.bLoop = A->bActLoop;
		Act.Rate = A->ActRate;
		Act.Blend = OldAct.Blend = FMath::Max(.01f, A->ActBlend);
		Act.Time = Act.Seq && Act.bLoop ? In.Seed / 255.f * Act.Seq->GetPlayLength() : 0.f;
	}
	if (UpSerial != A->UpSerial)
	{
		UpSerial = A->UpSerial;
		OldUp = Up2;
		OldUp.bOut = true;
		Up2 = FPlay();
		Up2.Seq = Lib ? Lib->Find(A->UpName) : nullptr;
		Up2.bUpper = true;
		Up2.Blend = OldUp.Blend = .3f;
	}
	if (ShotSerial != A->ShotSerial)
	{
		ShotSerial = A->ShotSerial;
		const float W = Shot.W;
		Shot = FPlay();
		Shot.Seq = Lib ? Lib->Find(A->ShotName) : nullptr;
		Shot.bLoop = false;
		Shot.bUpper = A->bShotUpper;
		Shot.Rate = A->ShotRate;
		Shot.Blend = FMath::Max(.01f, A->ShotBlend);
		Shot.W = W;
	}
}

static float Damp(float A, float T, float Speed, float Dt) { return FMath::Lerp(A, T, 1.f - FMath::Exp(-Speed * Dt)); }

void FTCAnimProxy::Update(float Dt)
{
	if (!Lib)
	{
		return;
	}
	const float Speed = In.Move.Size();
	for (int32 i = 0; i < 3; ++i)
	{
		StanceW[i] = FMath::FInterpConstantTo(StanceW[i], int32(In.Stance) == i ? 1.f : 0.f, Dt, 5.f);
	}
	const UTCClips::FSet& S = Lib->Sets[int32(In.Stance)];
	const float WalkN = S.Walk[0] ? S.WalkStride / S.Walk[0]->GetPlayLength() : 160.f;
	const float JogN = S.Jog[0] ? S.JogStride / S.Jog[0]->GetPlayLength() : 450.f;
	MoveW = Damp(MoveW, Speed < 8.f ? 0.f : FMath::Clamp(Speed / WalkN, .52f, 1.f), 9.f, Dt);
	JogW = Damp(JogW, FMath::SmoothStep(WalkN * 1.15f, FMath::Lerp(WalkN, JogN, .75f), Speed), 7.f, Dt);
	AirW = Damp(AirW, In.bAir ? 1.f : 0.f, 9.f, Dt);
	CrouchW = Damp(CrouchW, In.Crouch, 9.f, Dt);
	KickNow = FMath::Max(Damp(KickNow, 0.f, 13.f, Dt), In.Kick);
	HandW = Damp(HandW, In.bLeftHand ? 1.f : 0.f, 12.f, Dt);
	LowW = Damp(LowW, In.Low, In.Low < LowW ? 18.f : 5.f, Dt);           // up in a flash, down at leisure
	PitchNow = Damp(PitchNow, In.AimPitch, 14.f, Dt);
	YawNow = Damp(YawNow, In.LookYaw, 5.f, Dt);
	HeadPitch = Damp(HeadPitch, In.LookPitch, 5.f, Dt);
	Breath += Dt * (1.4f + In.Seed / 255.f * .5f);
	IdleTime += Dt;
	if (Speed > 5.f)
	{
		const float A = FMath::Atan2(In.Move.Y, In.Move.X);
		float Sum = 0.f, T[4];
		for (int32 i = 0; i < 4; ++i)
		{
			T[i] = FMath::Max(0.f, FMath::Cos(A - i * HALF_PI));
			Sum += T[i];
		}
		for (int32 i = 0; i < 4; ++i)
		{
			DirW[i] = Damp(DirW[i], T[i] / FMath::Max(.01f, Sum), 9.f, Dt);
		}
	}
	const float Stride = FMath::Lerp(S.WalkStride * FMath::Clamp(MoveW, .52f, 1.f), S.JogStride, JogW);
	Phase = FMath::Frac(Phase + Dt * FMath::Clamp(Speed / FMath::Max(60.f, Stride), 0.f, 2.6f));
	auto Step = [Dt](FPlay& P, bool bHold)
	{
		if (!P.Seq)
		{
			P.W = Damp(P.W, 0.f, 10.f, Dt);
			return;
		}
		const float L = P.Seq->GetPlayLength();
		P.Time += Dt * P.Rate;
		bool bEnd = false;
		if (P.bLoop)
		{
			P.Time = FMath::Fmod(P.Time, FMath::Max(.01f, L));
		}
		else if (P.Time > L - P.Blend * P.Rate && !bHold)
		{
			bEnd = true;
		}
		P.Time = FMath::Min(P.Time, L);
		P.W = FMath::Clamp(P.W + (P.bOut || bEnd ? -1.f : 1.f) * Dt / P.Blend, 0.f, 1.f);
		if (P.W <= 0.f && (P.bOut || bEnd))
		{
			P.Seq = nullptr;
		}
	};
	Step(Act, true);
	Step(OldAct, true);
	Step(OldUp, true);
	Step(Up2, true);
	Step(Shot, false);
}

void FTCAnimProxy::CacheIndices(const FBoneContainer& BC)
{
	if (Serial == BC.GetSerialNumber() && NumBones == BC.GetCompactPoseNumBones())
	{
		return;
	}
	Serial = BC.GetSerialNumber();
	NumBones = BC.GetCompactPoseNumBones();
	static const TCHAR* N[MaxB] = {TEXT("pelvis"), TEXT("spine_01"), TEXT("spine_02"), TEXT("spine_03"), TEXT("spine_04"), TEXT("spine_05"), TEXT("neck_01"), TEXT("neck_02"), TEXT("head"), TEXT("hand_r"), TEXT("upperarm_l"), TEXT("lowerarm_l"), TEXT("hand_l"), TEXT("thigh_l"), TEXT("calf_l"), TEXT("foot_l"), TEXT("thigh_r"), TEXT("calf_r"), TEXT("foot_r"), TEXT("upperarm_r")};
	for (int32 i = 0; i < MaxB; ++i)
	{
		const int32 MI = BC.GetPoseBoneIndexForBoneName(N[i]);
		B[i] = MI != INDEX_NONE ? BC.MakeCompactPoseIndex(FMeshPoseBoneIndex(MI)).GetInt() : INDEX_NONE;
	}
	for (int32 k = 0; k < 3; ++k)
	{
		if (B[Neck1 + k] == INDEX_NONE) continue;
		FTransform T = BC.GetRefPoseTransform(FCompactPoseBoneIndex(B[Neck1 + k]));
		for (FCompactPoseBoneIndex P = BC.GetParentBoneIndex(FCompactPoseBoneIndex(B[Neck1 + k])); P.IsValid(); P = BC.GetParentBoneIndex(P)) T = T * BC.GetRefPoseTransform(P);
		Straight[k] = T.GetRotation();
	}
	Upper.Init(0.f, NumBones);
	Grow.Init(FVector3f(-1.f), NumBones);
	Up.Init(INDEX_NONE, NumBones);
	for (int32 i = 0; i < NumBones; ++i)
	{
		const FCompactPoseBoneIndex P = i > 0 ? BC.GetParentBoneIndex(FCompactPoseBoneIndex(i)) : FCompactPoseBoneIndex(INDEX_NONE);
		TCBulk::Of(BC.GetReferenceSkeleton().GetBoneName(BC.MakeMeshPoseIndex(FCompactPoseBoneIndex(i)).GetInt()), Grow[i]);
		Up[i] = P.IsValid() ? P.GetInt() : INDEX_NONE;
		const float Above = P.IsValid() ? Upper[P.GetInt()] : 0.f;
		Upper[i] = i == B[Spine1] ? .25f : i == B[Spine2] ? .5f : i == B[Spine3] ? .85f : Above > .8f ? 1.f : Above;
	}
}

// ------------------------------------------------------------------ muscles
bool TCBulk::Of(FName Bone, FVector3f& G)
{
	static const TMap<FName, FVector3f> M = {
		{TEXT("spine_02"), {0, .06f, .08f}}, {TEXT("spine_03"), {0, .14f, .16f}}, {TEXT("spine_04"), {0, .26f, .26f}}, {TEXT("spine_05"), {0, .32f, .32f}}, {TEXT("neck_01"), {0, .34f, .34f}}, {TEXT("neck_02"), {0, .24f, .24f}}, {TEXT("head"), {0, 0, 0}},
		{TEXT("clavicle_l"), {.08f, .34f, .34f}}, {TEXT("clavicle_r"), {.08f, .34f, .34f}}, {TEXT("upperarm_l"), {0, .47f, .47f}}, {TEXT("upperarm_r"), {0, .47f, .47f}}, {TEXT("lowerarm_l"), {0, .37f, .37f}}, {TEXT("lowerarm_r"), {0, .37f, .37f}}, {TEXT("hand_l"), {.14f, .16f, .16f}}, {TEXT("hand_r"), {.14f, .16f, .16f}},
		{TEXT("thigh_l"), {0, .32f, .32f}}, {TEXT("thigh_r"), {0, .32f, .32f}}, {TEXT("calf_l"), {0, .28f, .28f}}, {TEXT("calf_r"), {0, .28f, .28f}}, {TEXT("foot_l"), {.06f, .10f, .10f}}, {TEXT("foot_r"), {.06f, .10f, .10f}}};
	const FVector3f* F = M.Find(Bone);
	if (F) G = *F;
	return F != nullptr;
}

FVector TCBulk::Axes(FName Bone, float Bulk)
{
	FVector3f G;
	return Of(Bone, G) ? FVector(FVector3f(1.f) + G * Bulk) : FVector::OneVector;
}

float TCBulk::Mean(FName Bone, float Bulk)
{
	FVector3f G;
	return Bulk > 0.f && Of(Bone, G) ? 1.f + Bulk * (G.Y + G.Z) * .5f * .74f : 1.f;
}

static void SamplePose(const UAnimSequence* S, float Time, bool bLoop, FPoseContext& Out)
{
	FAnimationPoseData D(Out);
	S->GetAnimationPose(D, FAnimExtractContext(double(Time), false, {}, bLoop));
	// characters are moved by the game, never by the clip
	const FCompactPoseBoneIndex Root(0);
	Out.Pose[Root] = S->IsValidAdditive() ? FTransform(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector) : Out.Pose.GetRefPose(Root);
}

bool FTCAnimProxy::Evaluate(FPoseContext& Output)
{
	if (!Lib)
	{
		Output.ResetToRefPose();
		return true;
	}
	CacheIndices(Output.Pose.GetBoneContainer());
	const float FullAct = Act.Seq ? Act.W : 0.f;
	float Sum = 0.f;
	auto Add = [&](const UAnimSequence* S, float Time, float W)
	{
		if (!S || W < .015f)
		{
			return;
		}
		if (Sum <= 0.f)
		{
			SamplePose(S, Time, true, Output);
			Sum = W;
			return;
		}
		FPoseContext T(Output);
		SamplePose(S, Time, true, T);
		Sum += W;
		FAnimationPoseData A(Output), C(T);
		FAnimationRuntime::BlendTwoPosesTogetherInPlace(A, C, 1.f - W / Sum);
	};
	if (FullAct < .995f)
	{
		for (int32 s = 0; s < 3; ++s)
		{
			const float SW = StanceW[s];
			if (SW < .015f)
			{
				continue;
			}
			const UTCClips::FSet& S = Lib->Sets[s];
			const float Ground = SW * (1.f - AirW);
			if (S.Idle)
			{
				Add(S.Idle, FMath::Fmod(IdleTime, S.Idle->GetPlayLength()), Ground * (1.f - MoveW));
			}
			if (S.Fall)
			{
				Add(S.Fall, FMath::Fmod(IdleTime, S.Fall->GetPlayLength()), SW * AirW);
			}
			for (int32 d = 0; d < 4; ++d)
			{
				if (DirW[d] > .03f && MoveW > .02f)
				{
					if (S.Walk[d]) Add(S.Walk[d], Phase * S.Walk[d]->GetPlayLength(), Ground * MoveW * DirW[d] * (1.f - JogW));
					if (S.Jog[d]) Add(S.Jog[d], Phase * S.Jog[d]->GetPlayLength(), Ground * MoveW * DirW[d] * JogW);
				}
			}
		}
	}
	if (Sum <= 0.f)
	{
		Output.ResetToRefPose();
	}
	auto Layer = [&](const FPlay& P)
	{
		if (!P.Seq || P.W < .01f)
		{
			return;
		}
		const float W = FMath::SmoothStep(0.f, 1.f, P.W);
		FPoseContext T(Output, P.Seq->IsValidAdditive());
		SamplePose(P.Seq, P.Time, P.bLoop, T);
		if (P.Seq->IsValidAdditive())
		{
			FAnimationPoseData A(Output), C(T);
			FAnimationRuntime::AccumulateAdditivePose(A, C, W, P.Seq->GetAdditiveAnimType());
		}
		else if (P.bUpper)
		{
			TArray<float> PB = Upper;
			for (float& F : PB) F *= W;
			FCompactPose R;
			R.CopyBonesFrom(Output.Pose);
			FAnimationRuntime::BlendTwoPosesTogetherPerBone(R, T.Pose, PB, Output.Pose);
		}
		else
		{
			FAnimationPoseData A(Output), C(T);
			FAnimationRuntime::BlendTwoPosesTogetherInPlace(A, C, 1.f - W);
		}
	};
	Layer(OldAct);
	Layer(Act);
	Layer(OldUp);
	Layer(Up2);
	Layer(Shot);

	// ---- procedural touches in component space (mannequin faces +Y, left is +X)
	const bool bAim = In.Stance != ETCStance::Unarmed && FullAct < .5f;
	FCSPose<FCompactPose> CS;
	CS.InitPose(Output.Pose);
	auto CI = [](int32 I) { return FCompactPoseBoneIndex(I); };
	auto Rotate = [&](int32 Bone, const FQuat& Q)
	{
		if (Bone != INDEX_NONE)
		{
			FTransform T = CS.GetComponentSpaceTransform(CI(Bone));
			T.SetRotation((Q * T.GetRotation()).GetNormalized());
			CS.SetComponentSpaceTransform(CI(Bone), T);
		}
	};
	const FVector RightAx(1, 0, 0);
	const FVector FootLP = B[FootL] != INDEX_NONE ? CS.GetComponentSpaceTransform(CI(B[FootL])).GetLocation() : FVector::ZeroVector;
	const FVector FootRP = B[FootR] != INDEX_NONE ? CS.GetComponentSpaceTransform(CI(B[FootR])).GetLocation() : FVector::ZeroVector;
	const FQuat FootLQ = B[FootL] != INDEX_NONE ? CS.GetComponentSpaceTransform(CI(B[FootL])).GetRotation() : FQuat::Identity;
	const FQuat FootRQ = B[FootR] != INDEX_NONE ? CS.GetComponentSpaceTransform(CI(B[FootR])).GetRotation() : FQuat::Identity;
	if (CrouchW > .02f && B[Pelvis] != INDEX_NONE && FullAct < .5f)
	{
		FTransform T = CS.GetComponentSpaceTransform(CI(B[Pelvis]));
		T.AddToTranslation(FVector(0, -8.f, -40.f) * CrouchW);
		CS.SetComponentSpaceTransform(CI(B[Pelvis]), T);
		auto Leg = [&](int32 Th, int32 Ca, int32 Fo, const FVector& P, const FQuat& Q)
		{
			if (Th == INDEX_NONE || Ca == INDEX_NONE || Fo == INDEX_NONE) return;
			FTransform A = CS.GetComponentSpaceTransform(CI(Th)), M = CS.GetComponentSpaceTransform(CI(Ca)), E = CS.GetComponentSpaceTransform(CI(Fo));
			AnimationCore::SolveTwoBoneIK(A, M, E, M.GetLocation() + FVector(0, 80, 10), P, false, 1.0, 1.0);
			E.SetRotation(Q);
			CS.SetComponentSpaceTransform(CI(Th), A);
			CS.SetComponentSpaceTransform(CI(Ca), M);
			CS.SetComponentSpaceTransform(CI(Fo), E);
		};
		Leg(B[ThighL], B[CalfL], B[FootL], FootLP, FootLQ);
		Leg(B[ThighR], B[CalfR], B[FootR], FootRP, FootRQ);
		Rotate(B[Spine1], FQuat(RightAx, FMath::DegreesToRadians(-14.f * CrouchW)));
	}
	const float Br = FMath::Sin(Breath) * .45f * (1.f - MoveW);
	const float SpinePitch = (bAim ? PitchNow * (1.f - .7f * LowW) : PitchNow * .25f) + KickNow * 5.f + Br;
	for (int32 i = Spine2; i <= Spine5; ++i)
	{
		Rotate(B[i], FQuat(RightAx, FMath::DegreesToRadians(SpinePitch * .25f)));
	}
	if (LowW > .02f && bAim)
	{
		// eyes off the sight, chin up
		for (int32 k = 0; k < 3; ++k)
		{
			if (B[Neck1 + k] == INDEX_NONE) continue;
			FTransform T = CS.GetComponentSpaceTransform(CI(B[Neck1 + k]));
			T.SetRotation(FQuat::Slerp(T.GetRotation(), Straight[k], LowW * (k == 2 ? .94f : .55f)).GetNormalized());
			CS.SetComponentSpaceTransform(CI(B[Neck1 + k]), T);
		}
	}
	const float Yaw = FMath::Clamp(YawNow, -72.f, 72.f), Pit = FMath::Clamp(HeadPitch + PitchNow * (bAim ? .6f * LowW : .5f), -40.f, 40.f);
	if (FMath::Abs(Yaw) > .5f || FMath::Abs(Pit) > .5f)
	{
		for (int32 i = Neck1; i <= Head; ++i)
		{
			// positive yaw looks to the character's right
			Rotate(B[i], FQuat(FVector::UpVector, FMath::DegreesToRadians(Yaw * .333f)) * FQuat(RightAx, FMath::DegreesToRadians(Pit * .333f)));
		}
	}
	if (LowW > .02f && bAim)
	{
		// both arms turn about the shoulders, so the hands stay together on the weapon
		const bool bPistol = In.Stance == ETCStance::Pistol;
		const float K = LowW * (1.f - .45f * JogW) * (1.f - .4f * AirW) * (Shot.Seq && Shot.bUpper && !Shot.Seq->IsValidAdditive() ? 1.f - Shot.W : 1.f);
		const FQuat Q = FQuat(FVector::UpVector, FMath::DegreesToRadians(bPistol ? 0.f : -15.f * K)) * FQuat(RightAx, FMath::DegreesToRadians((bPistol ? -52.f : -42.f) * K));
		Rotate(B[UpArmR], Q);
		Rotate(B[UpArmL], Q);
	}
	if (HandW > .02f && B[HandR] != INDEX_NONE && B[HandL] != INDEX_NONE && !In.LeftFromRight.ContainsNaN())
	{
		const FTransform Goal = In.LeftFromRight * CS.GetComponentSpaceTransform(CI(B[HandR]));
		FTransform A = CS.GetComponentSpaceTransform(CI(B[UpArmL])), M = CS.GetComponentSpaceTransform(CI(B[LoArmL])), E = CS.GetComponentSpaceTransform(CI(B[HandL]));
		const float W = HandW * (Shot.Seq && Shot.bUpper && Shot.Time > .01f && !Shot.Seq->IsValidAdditive() ? 1.f - Shot.W : 1.f) * (1.f - FullAct);
		const FVector Eff = FMath::Lerp(E.GetLocation(), Goal.GetLocation(), W);
		const FQuat Rot = FQuat::Slerp(E.GetRotation(), Goal.GetRotation(), W);
		AnimationCore::SolveTwoBoneIK(A, M, E, M.GetLocation() + FVector(30, -10, -40), Eff, false, 1.0, 1.0);
		E.SetRotation(Rot);
		CS.SetComponentSpaceTransform(CI(B[UpArmL]), A);
		CS.SetComponentSpaceTransform(CI(B[LoArmL]), M);
		CS.SetComponentSpaceTransform(CI(B[HandL]), E);
	}
	FCSPose<FCompactPose>::ConvertComponentPosesToLocalPosesSafe(CS, Output.Pose);
	Output.Pose.NormalizeRotations();
	if (In.Bulk > .01f)
	{
		// every bone's own thickness, whatever the one above it has
		TArray<FVector3f, TInlineAllocator<128>> K;
		K.SetNumUninitialized(NumBones);
		for (int32 i = 0; i < NumBones; ++i)
		{
			const FVector3f Above = Up[i] != INDEX_NONE ? K[Up[i]] : FVector3f(1.f);
			K[i] = Grow[i].X < 0.f ? Above : FVector3f(1.f) + Grow[i] * In.Bulk;
			FTransform& T = Output.Pose[FCompactPoseBoneIndex(i)];
			T.SetScale3D(T.GetScale3D() * FVector(K[i] / Above));
		}
	}
	return true;
}

// ------------------------------------------------------------------ first person arms
void FTCArmsProxy::PreUpdate(UAnimInstance* I, float Dt)
{
	FAnimInstanceProxy::PreUpdate(I, Dt);
	In = CastChecked<UTCArmsAnim>(I)->In;
	if (!Lib)
	{
		Lib = UTCClips::Get(I);
	}
}

bool FTCArmsProxy::Evaluate(FPoseContext& Output)
{
	const UAnimSequence* S = Lib ? Lib->Sets[int32(In.Fingers)].Idle : nullptr;
	if (!S || In.Right.ContainsNaN() || In.Left.ContainsNaN() || In.Fwd.ContainsNaN())
	{
		Output.ResetToRefPose();
		return true;
	}
	SamplePose(S, 0.f, true, Output);
	const FBoneContainer& BC = Output.Pose.GetBoneContainer();
	auto Find = [&BC](const TCHAR* N) -> int32
	{
		const int32 MI = BC.GetPoseBoneIndexForBoneName(N);
		return MI != INDEX_NONE ? BC.MakeCompactPoseIndex(FMeshPoseBoneIndex(MI)).GetInt() : INDEX_NONE;
	};
	// open hands: slide the fingers back towards the relaxed reference pose
	const FCompactPose& Ref = Output.Pose;
	const int32 Hands[2] = {Find(TEXT("hand_r")), Find(TEXT("hand_l"))};
	const float Grip[2] = {In.GripR, In.GripL};
	for (int32 i = 0; i < Output.Pose.GetNumBones(); ++i)
	{
		for (int32 h = 0; h < 2; ++h)
		{
			if (Grip[h] < .99f && Hands[h] != INDEX_NONE && i > Hands[h])
			{
				FCompactPoseBoneIndex P(i);
				bool bChild = false;
				for (FCompactPoseBoneIndex Q = BC.GetParentBoneIndex(P); Q.IsValid(); Q = BC.GetParentBoneIndex(Q))
				{
					if (Q.GetInt() == Hands[h])
					{
						bChild = true;
						break;
					}
				}
				if (bChild)
				{
					Output.Pose[P].SetRotation(FQuat::Slerp(Ref.GetRefPose(P).GetRotation(), Output.Pose[P].GetRotation(), Grip[h]));
				}
			}
		}
	}
	FCSPose<FCompactPose> CS;
	CS.InitPose(Output.Pose);
	auto Arm = [&](const TCHAR* Side, const FTransform& Goal, float Out)
	{
		const FString Sd = Side;
		const int32 U = Find(*(TEXT("upperarm_") + Sd)), L = Find(*(TEXT("lowerarm_") + Sd)), H = Find(*(TEXT("hand_") + Sd));
		if (U == INDEX_NONE || L == INDEX_NONE || H == INDEX_NONE)
		{
			return;
		}
		const FCompactPoseBoneIndex Ui(U), Li(L), Hi(H);
		FTransform A = CS.GetComponentSpaceTransform(Ui), M = CS.GetComponentSpaceTransform(Li), E = CS.GetComponentSpaceTransform(Hi);
		const FQuat Before = M.GetRotation().Inverse() * Goal.GetRotation();
		// reach: let the shoulder follow a hand that is further away than the arm is long
		const double Len = FVector::Dist(A.GetLocation(), M.GetLocation()) + FVector::Dist(M.GetLocation(), E.GetLocation()) - .6;
		const FVector D = Goal.GetLocation() - A.GetLocation();
		if (D.Size() > Len)
		{
			A.AddToTranslation(D.GetSafeNormal() * (D.Size() - Len));
			M.AddToTranslation(D.GetSafeNormal() * (D.Size() - Len));
			E.AddToTranslation(D.GetSafeNormal() * (D.Size() - Len));
		}
		AnimationCore::SolveTwoBoneIK(A, M, E, A.GetLocation() + FVector(Out * 42.f, 8.f, -70.f), Goal.GetLocation(), false, 1.0, 1.0);
		E.SetRotation(Goal.GetRotation());
		CS.SetComponentSpaceTransform(Ui, A);
		CS.SetComponentSpaceTransform(Li, M);
		// forearm twist follows the wrist
		const FVector Ax = M.GetRotation().UnrotateVector((E.GetLocation() - M.GetLocation()).GetSafeNormal());
		const FQuat RefHand = Output.Pose.GetRefPose(Hi).GetRotation();
		const FQuat Rel = M.GetRotation().Inverse() * E.GetRotation() * RefHand.Inverse();
		FQuat Swing, Twist;
		Rel.ToSwingTwist(Ax, Swing, Twist);
		for (int32 k = 1; k <= 2; ++k)
		{
			const int32 T = Find(*FString::Printf(TEXT("lowerarm_twist_0%d_%s"), k, Side));
			if (T != INDEX_NONE)
			{
				const FCompactPoseBoneIndex Ti(T);
				FTransform X = CS.GetLocalSpaceTransform(Ti);
				const FTransform Rf = Output.Pose.GetRefPose(Ti);
				X.SetRotation((FQuat::Slerp(FQuat::Identity, Twist, k == 1 ? .72f : .36f) * Rf.GetRotation()).GetNormalized());
				CS.SetComponentSpaceTransform(Ti, X * M);
			}
		}
		CS.SetComponentSpaceTransform(Hi, E);
	};
	Arm(TEXT("r"), In.Right, -1.f);
	if (In.bLeft)
	{
		Arm(TEXT("l"), In.Left, 1.f);
		if (In.Fingers == ETCStance::Rifle)
		{
			// the captured hold has the thumb standing up; lay it over the handguard
			static const TCHAR* Th[] = {TEXT("thumb_01_l"), TEXT("thumb_02_l"), TEXT("thumb_03_l")};
			static const float Dg[] = {-46.f, -26.f, -14.f};
			for (int32 k = 0; k < 3; ++k)
			{
				const int32 T = Find(Th[k]);
				if (T == INDEX_NONE) continue;
				const FCompactPoseBoneIndex Ti(T);
				FTransform X = CS.GetComponentSpaceTransform(Ti);
				X.SetRotation((FQuat(In.Fwd, FMath::DegreesToRadians(Dg[k] * In.GripL)) * X.GetRotation()).GetNormalized());
				CS.SetComponentSpaceTransform(Ti, X);
			}
		}
	}
	FCSPose<FCompactPose>::ConvertComponentPosesToLocalPosesSafe(CS, Output.Pose);
	Output.Pose.NormalizeRotations();
	return true;
}

// ------------------------------------------------------------------ falls
bool TCFall::Start(USkeletalMeshComponent* M, const FVector& Push)
{
	if (!M || !M->GetPhysicsAsset() || M->IsSimulatingPhysics()) return true;
	static TArray<double> Until;
	const double Now = FPlatformTime::Seconds();
	Until.RemoveAll([Now](double T) { return T < Now; });
	if (Until.Num() >= 18) return false;
	Until.Add(Now + 4.0);
	M->SetCollisionObjectType(ECC_PhysicsBody);
	M->SetCollisionResponseToAllChannels(ECR_Ignore);
	M->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	M->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Block);
	M->SetCollisionEnabled(ECollisionEnabled::PhysicsOnly);
	M->SetEnableGravity(true);
	M->SetSimulatePhysics(true);
	M->SetAllBodiesPhysicsBlendWeight(1.f);
	M->SetPhysicsLinearVelocity(Push);
	M->WakeAllRigidBodies();
	return true;
}

void TCFall::Settle(USkeletalMeshComponent* M)
{
	if (!M || !M->IsSimulatingPhysics()) return;
	M->bPauseAnims = true;
	M->bNoSkeletonUpdate = true;
	M->PutAllRigidBodiesToSleep();
}

void TCFall::Stop(USkeletalMeshComponent* M, USceneComponent* Parent, const FTransform& Relative)
{
	if (!M) return;
	M->bPauseAnims = false;
	M->bNoSkeletonUpdate = false;
	if (!M->IsSimulatingPhysics()) return;
	M->SetSimulatePhysics(false);
	M->SetAllBodiesPhysicsBlendWeight(0.f);
	M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	M->AttachToComponent(Parent, FAttachmentTransformRules::KeepWorldTransform);
	M->SetRelativeTransform(Relative);
}
