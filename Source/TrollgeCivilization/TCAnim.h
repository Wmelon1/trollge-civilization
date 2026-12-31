#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "TCAnim.generated.h"

class UAnimSequence;

UENUM()
enum class ETCStance : uint8 { Unarmed, Rifle, Pistol, Count };

/** Keeps every animation clip loaded and knows how fast each cycle really walks. */
UCLASS()
class UTCClips : public UGameInstanceSubsystem
{
	GENERATED_BODY()
public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	static UTCClips* Get(const UObject* Ctx);
	UAnimSequence* Find(FName Id) const { const TObjectPtr<UAnimSequence>* S = Clips.Find(Id); return S ? S->Get() : nullptr; }

	struct FSet
	{
		const UAnimSequence* Idle = nullptr;
		/** Forward, right, back, left. */
		const UAnimSequence* Walk[4] = {};
		const UAnimSequence* Jog[4] = {};
		const UAnimSequence* Fall = nullptr;
		/** cm travelled per cycle. */
		float WalkStride = 150.f;
		float JogStride = 330.f;
	};
	FSet Sets[int32(ETCStance::Count)];

private:
	UAnimSequence* Load(FName Id, const FString& Path);
	UPROPERTY() TMap<FName, TObjectPtr<UAnimSequence>> Clips;
};

/** Everything the pose needs to know; filled by the owner on the game thread. */
struct FTCAnimInput
{
	/** Velocity in body space, cm/s: X forward, Y right. */
	FVector2f Move = FVector2f::ZeroVector;
	float AimPitch = 0.f;
	/** Head turn relative to the body. */
	float LookYaw = 0.f;
	float LookPitch = 0.f;
	float Crouch = 0.f;
	ETCStance Stance = ETCStance::Unarmed;
	bool bAir = false;
	/** Left hand glued to the weapon: position/rotation relative to the right hand bone. */
	bool bLeftHand = false;
	FTransform LeftFromRight = FTransform::Identity;
	/** Recoil impulse, decays by itself. */
	float Kick = 0.f;
	/** 1 = nobody is aiming, the weapon is carried low across the body. */
	float Low = 0.f;
	/** Muscles out of the Soldier Lab: 0 = as modelled. */
	float Bulk = 0.f;
	uint8 Seed = 0;
};

USTRUCT()
struct FTCAnimProxy : public FAnimInstanceProxy
{
	GENERATED_BODY()
	FTCAnimProxy() {}
	FTCAnimProxy(UAnimInstance* I) : FAnimInstanceProxy(I) {}
	virtual void PreUpdate(UAnimInstance* I, float Dt) override;
	virtual void Update(float Dt) override;
	virtual bool Evaluate(FPoseContext& Output) override;

private:
	void CacheIndices(const FBoneContainer& B);
	FTCAnimInput In;
	const UTCClips* Lib = nullptr;
	struct FPlay
	{
		const UAnimSequence* Seq = nullptr;
		float Time = 0.f, Rate = 1.f, W = 0.f, Blend = .2f;
		bool bLoop = true, bUpper = false, bOut = false;
	};
	FPlay Act, OldAct, Shot, Up2, OldUp;
	uint32 ActSerial = 0, ShotSerial = 0, UpSerial = 0;
	float Phase = 0.f, MoveW = 0.f, JogW = 0.f, AirW = 0.f, IdleTime = 0.f, CrouchW = 0.f, KickNow = 0.f, HandW = 0.f, PitchNow = 0.f, YawNow = 0.f, HeadPitch = 0.f, Breath = 0.f, LowW = 0.f;
	float DirW[4] = {1, 0, 0, 0};
	float StanceW[3] = {1, 0, 0};
	uint16 Serial = 0;
	int32 NumBones = 0;
	enum EB { Pelvis, Spine1, Spine2, Spine3, Spine4, Spine5, Neck1, Neck2, Head, HandR, UpArmL, LoArmL, HandL, ThighL, CalfL, FootL, ThighR, CalfR, FootR, UpArmR, MaxB };
	int32 B[MaxB];
	TArray<float> Upper;
	/** Thicker limbs (TCBulk) by bone, and every bone's parent. */
	TArray<FVector3f> Grow;
	TArray<int32> Up;
	/** Neck and head of the reference pose, looking straight ahead. */
	FQuat Straight[3] = {FQuat::Identity, FQuat::Identity, FQuat::Identity};
};

/** Body animation without any blueprint: directional locomotion, activities, one-shots, aiming and hand IK. */
UCLASS()
class UTCAnim : public UAnimInstance
{
	GENERATED_BODY()
public:
	FTCAnimInput In;
	/** Looping (or held) full-body clip; NAME_None returns to locomotion. */
	void SetActivity(FName Clip, bool bLoop = true, float Rate = 1.f, float Blend = .35f);
	FName Activity() const { return ActName; }
	void PlayShot(FName Clip, bool bUpper = true, float Rate = 1.f, float Blend = .12f);
	/** Arms and chest hold this pose while the legs keep walking; NAME_None lets go. */
	void SetUpper(FName Clip) { if (UpName != Clip) { UpName = Clip; ++UpSerial; } }
	void Kick(float Amount) { In.Kick = Amount; bKicked = true; }

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override { return new FTCAnimProxy(this); }
	friend struct FTCAnimProxy;
	FName ActName, ShotName, UpName;
	bool bActLoop = true, bShotUpper = true, bKicked = false;
	float ActRate = 1.f, ActBlend = .35f, ShotRate = 1.f, ShotBlend = .12f;
	uint32 ActSerial = 0, ShotSerial = 0, UpSerial = 0;
};

/** First person arms: both hands are placed directly, elbows follow. */
struct FTCArmsInput
{
	/** Hand bone transforms in component space. */
	FTransform Right = FTransform::Identity;
	FTransform Left = FTransform::Identity;
	ETCStance Fingers = ETCStance::Rifle;
	/** 0 = open hand, 1 = grip pose. */
	float GripR = 1.f, GripL = 1.f;
	/** Barrel direction in component space. */
	FVector Fwd = FVector(0, 1, 0);
	bool bLeft = true;
};

USTRUCT()
struct FTCArmsProxy : public FAnimInstanceProxy
{
	GENERATED_BODY()
	FTCArmsProxy() {}
	FTCArmsProxy(UAnimInstance* I) : FAnimInstanceProxy(I) {}
	virtual void PreUpdate(UAnimInstance* I, float Dt) override;
	virtual bool Evaluate(FPoseContext& Output) override;

private:
	FTCArmsInput In;
	const UTCClips* Lib = nullptr;
};

UCLASS()
class UTCArmsAnim : public UAnimInstance
{
	GENERATED_BODY()
public:
	FTCArmsInput In;

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override { return new FTCArmsProxy(this); }
};

/** How hands hold weapons (measured from the mocap aim poses). */
namespace TCGrip
{
	/** Weapon (X barrel, Z up, origin at the grip) relative to bone hand_r. */
	inline FTransform WeaponInHand(ETCStance S)
	{
		return FTransform(S == ETCStance::Pistol ? FQuat(0.07038, 0.00094, -0.99715, -0.02712) : FQuat(-0.09268, -0.14915, 0.98091, 0.08353), FVector(-7.012, 2.049, 0));
	}
	/** Bone hand_l relative to the weapon, palm on the weapon's Left socket. */
	inline FTransform LeftInWeapon(ETCStance S, const FVector& Socket)
	{
		const FQuat Q = S == ETCStance::Pistol ? FQuat(0.94731, 0.27203, 0.12510, -0.11382) : FQuat(0.90028, 0.26262, -0.11087, -0.32900);
		const FVector Palm = Socket + (S == ETCStance::Pistol ? FVector(1.5, -2.8, -1.2) : FVector(0, -2.6, 0.4));
		return FTransform(Q, Palm - Q.RotateVector(FVector(7.52, -2.529, 0)));
	}
	inline FTransform LeftFromRight(ETCStance S, const FVector& Socket) { return LeftInWeapon(S, Socket) * WeaponInHand(S); }
}

/** How muscles spread over the body. X runs along a bone, so limbs get thicker, not longer. */
namespace TCBulk
{
	/** Growth of a bone for Bulk = 1; false: it is as thick as the bone it hangs on. */
	bool Of(FName Bone, FVector3f& G);
	/** The scale of a bone along its three axes. */
	FVector Axes(FName Bone, float Bulk);
	/** Average thickness at a bone, for things worn there. */
	float Mean(FName Bone, float Bulk);
}

/** Real falls: the clip trips somebody up, physics lays the body down. */
namespace TCFall
{
	/** False when too many bodies are falling already: try again a little later. */
	bool Start(USkeletalMeshComponent* M, const FVector& Push);
	/** Lies still from now on and costs nothing. */
	void Settle(USkeletalMeshComponent* M);
	void Stop(USkeletalMeshComponent* M, USceneComponent* Parent, const FTransform& Relative);
}
