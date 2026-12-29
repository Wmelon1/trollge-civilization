#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TCRope.generated.h"

class UInstancedStaticMeshComponent;
class UPhysicsConstraintComponent;
class USphereComponent;
class UStaticMeshComponent;
class ATCCharacter;

UENUM()
enum class ETCRopeEnd : uint8
{
	/** Ground, walls, trees: never moves. */
	World,
	/** An object or a vehicle. */
	Thing,
	/** An inhabitant or a Director. */
	Person,
	Troll,
	/** Still in the hands of whoever is shooting. */
	Hand
};

USTRUCT()
struct FTCRopeEnd
{
	GENERATED_BODY()
	UPROPERTY() ETCRopeEnd Kind = ETCRopeEnd::World;
	UPROPERTY() TObjectPtr<AActor> Actor = nullptr;
	UPROPERTY() uint32 Troll = 0;
	/** Where it is tied: in the world, or on the thing. */
	UPROPERTY() FVector_NetQuantize10 At = FVector::ZeroVector;
	/** Away from the surface, in the same space. */
	UPROPERTY() FVector_NetQuantizeNormal Out = FVector::UpVector;
	bool Same(const FTCRopeEnd& O) const { return Kind != ETCRopeEnd::World && Kind == O.Kind && Actor == O.Actor && Troll == O.Troll; }
};

/** What a crosshair rests on, for the interface. */
struct FTCRopeLook
{
	bool bHit = false;
	FTCRopeEnd End;
	FVector P = FVector::ZeroVector;
	FString Name;
	/** The rope under the crosshair. */
	TWeakObjectPtr<class ATCRope> Rope;
};

/**
 * One rope between two places, things, people or Trollge. It never gets longer than Length:
 * solid bodies hang on a physics joint, everybody who walks is held back, dragged along or lifted.
 * The server decides, every screen draws its own swinging line.
 */
UCLASS()
class ATCRope : public AActor
{
	GENERATED_BODY()
public:
	ATCRope();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float Dt) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	static constexpr int32 Most = 240;
	static constexpr float Shortest = 70.f, Longest = 15000.f, Reach = 9000.f;
	struct FStyle { const TCHAR* Name; const TCHAR* Bit; const TCHAR* Knot; float Width; };
	static const TArray<FStyle>& Styles();

	// ---- server
	static ATCRope* Tie(UWorld* W, const FTCRopeEnd& A, const FTCRopeEnd& B, float Length, uint8 Style, ATCCharacter* By);
	/** The loose end finds its place. */
	void Attach(const FTCRopeEnd& E, float Slack);
	/** Both ends let go, the rope falls down and is gone soon after. */
	void Cut(bool bSnapped = false);
	void SetLength(float L);

	// ---- queries
	static const TArray<ATCRope*>& All(const UObject* Ctx);
	static ATCRope* PendingOf(const ATCCharacter* C);
	static int32 CountOn(const UObject* Ctx, const AActor* A, uint32 Troll = 0);
	bool On(const AActor* A, uint32 Troll = 0) const;
	bool Pending() const { return B.Kind == ETCRopeEnd::Hand; }
	/** What this Director could tie a rope to right now, and which rope is under the crosshair. */
	static FTCRopeLook Look(const ATCCharacter* C);
	/** Tie point in the world. */
	FVector Spot(int32 E) const;
	bool Valid(int32 E) const;
	double Span() const { return FVector::Dist(Spot(0), Spot(1)); }
	bool Tight() const { return !Pending() && Span() > Length - 3.f; }
	/**
	 * For somebody who walks: how far this rope pulls right now. Mine/Other are the tie points, Share is the part of the
	 * correction that falls to him, Tow the speed at which the other end runs away. False while the rope hangs loose.
	 */
	bool Strain(const AActor* Who, uint32 Troll, FVector& Mine, FVector& Other, float& Share, FVector& Tow) const;

	UPROPERTY(ReplicatedUsing = OnRep_Ends) FTCRopeEnd A;
	UPROPERTY(ReplicatedUsing = OnRep_Ends) FTCRopeEnd B;
	UPROPERTY(Replicated) float Length = 0.f;
	UPROPERTY(Replicated) uint8 Style = 0;
	UPROPERTY(ReplicatedUsing = OnRep_Cut) uint8 CutKind = 0;
	UPROPERTY(Replicated) TObjectPtr<ATCCharacter> By;
	static float WeightOf(const AActor* Person);
	/** For test logs: state of the drawn line. */
	FString LineInfo() const;
	/** Middle of the hanging line. */
	FVector Mid() const { return Pts.Num() ? Pts[Pts.Num() / 2] : (Spot(0) + Spot(1)) * .5; }

private:
	struct FBody
	{
		UPrimitiveComponent* Prim = nullptr;       // moves by physics
		float Mass = 0.f;                          // 0 = cannot be moved
		bool bWalks = false;
	};
	FBody Body(int32 E) const;
	const FTCRopeEnd& End(int32 E) const { return E ? B : A; }
	UFUNCTION() void OnRep_Ends();
	UFUNCTION() void OnRep_Cut();
	void Solve(float Dt);
	void Bind(const FBody& X, const FBody& Y);
	void Unbind();
	void Draw(float Dt);
	void Fly(int32 E);
	/** Where the line leaves the knot; places the knot, too. */
	FVector Knot(int32 E, const FVector& Toward, float Dt);

	/** The rope is a chain of short pieces of real rope. */
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Bits;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Knots[2];
	UPROPERTY() TObjectPtr<UPhysicsConstraintComponent> Joint;
	UPROPERTY() TObjectPtr<USphereComponent> Post;
	TWeakObjectPtr<UPrimitiveComponent> Bound[2];
	int32 BoundKind = 0;
	float BoundLength = 0.f;
	FVector Was[2] = {FVector::ZeroVector, FVector::ZeroVector};
	FVector Speed[2] = {FVector::ZeroVector, FVector::ZeroVector};
	bool bWas = false;
	float Torn = 0.f, Check = 0.f;

	// ---- picture
	int32 FlyE = INDEX_NONE;
	float FlyT = 0.f, FlyL = 1.f;
	FVector FlyFrom = FVector::ZeroVector;
	bool bPendingWas = false, bShown = false;
	int32 Side[2] = {-1, -1};
	int32 KnotKind[2] = {-1, -1};
	float Creak = 0.f;
	/** The swinging line: a handful of weights on a string, drawn as a smooth curve. */
	void Swing(float Dt, const FVector& Pa, const FVector& Pb, float Rest, bool bFree, bool bFloor);
	void Lay(float Width, double Near);
	FVector At(double U) const;
	TArray<FVector> Pts, Old;
	TArray<float> Floor;
	TArray<FTransform> Drawn;
	FVector EndWas[2] = {FVector::ZeroVector, FVector::ZeroVector};
	float StepLeft = 0.f, RestWas = 0.f, WidthWas = 0.f;
	int32 FloorAt = 0, Still = 0;
};
