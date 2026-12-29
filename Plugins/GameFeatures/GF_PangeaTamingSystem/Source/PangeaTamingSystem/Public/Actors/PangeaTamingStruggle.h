#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraActor.h"

#include "Minigame/PangeaStruggleRound.h"

#include "PangeaTamingStruggle.generated.h"

class AACFCharacter;
class AACFPlayerController;
class UAnimInstance;
class UAnimMontage;
class UAnimSequence;
class UNiagaraSystem;
class UStaticMesh;
class UStaticMeshComponent;
struct FACFDamageEvent;

DECLARE_MULTICAST_DELEGATE(FPangeaStruggleHeldSignature);
DECLARE_MULTICAST_DELEGATE_OneParam(FPangeaStruggleFinishedSignature, bool /*bSuccess*/);

/**
 * Stages a taming struggle: the tamer walks up, grabs a small creature, holds on while it thrashes, and then feeds it or
 * is thrown off. Moves both bodies, plays their animations and is itself the camera. UPangeaTamingComponent spawns it,
 * runs the minigame while the creature is held, and decides about the tame when OnFinished fires.
 *
 * All tamer animations start and end in the same kneeling pose, so they can follow each other in any order. From the grab
 * on the creature hangs on the hands of the tamer: whatever the hands do, it follows in the same frame.
 *
 * Both characters get their movement, collision and input back, whatever ends the scene.
 */
UCLASS(Blueprintable)
class PANGEATAMINGSYSTEM_API APangeaTamingStruggle : public ACameraActor
{
	GENERATED_BODY()

public:
	APangeaTamingStruggle();

	virtual void Tick(float DeltaSeconds) override;

	/** Starts the scene. Returns false when one of the two cannot take part; the actor is of no use then. */
	bool Begin(AACFCharacter* InTamer, AACFCharacter* InCreature);

	/** Tells the scene how the held creature behaves. Called by the minigame page every frame. */
	void ShowRound(const FPangeaStruggleRound& Round);

	/** Ends the hold: true feeds the creature, false lets it break free. */
	void Release(bool bSuccess);

	/** The tamer has a firm hold; time to open the minigame. */
	FPangeaStruggleHeldSignature OnHeld;

	/** The scene is over, or something interrupted it. The actor destroys itself afterwards. */
	FPangeaStruggleFinishedSignature OnFinished;

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Tamer: from standing into the kneeling grip. The travel of its root bone moves the character. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Struggle|Tamer")
	TObjectPtr<UAnimSequence> GrabAnimation;

	/** Moment in GrabAnimation at which the hands reach the creature. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Struggle|Tamer", meta = (ClampMin = "0.0", Units = "s"))
	float GrabContact = 0.57f;

	/** Tamer: looping hold. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Struggle|Tamer")
	TObjectPtr<UAnimSequence> HoldAnimation;

	/** Tamer: dragged to a side by the creature. Holds its last pose until the pull ends. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Struggle|Tamer")
	TObjectPtr<UAnimSequence> PullLeftAnimation;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Struggle|Tamer")
	TObjectPtr<UAnimSequence> PullRightAnimation;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Struggle|Tamer")
	TObjectPtr<UAnimSequence> PullForwardAnimation;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Struggle|Tamer")
	TObjectPtr<UAnimSequence> PullBackAnimation;

	/** Tamer: shies back from a snap. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Struggle|Tamer")
	TObjectPtr<UAnimSequence> FlinchAnimation;

	/** Tamer: lets go, offers the food and stands up. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Struggle|Tamer")
	TObjectPtr<UAnimSequence> FeedAnimation;

	/** Tamer: thrown on the back, gets up again. The travel of its root bone moves the character. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Struggle|Tamer")
	TObjectPtr<UAnimSequence> ThrownOffAnimation;

	/** Creature: looping, fights the grip. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Struggle|Creature")
	TObjectPtr<UAnimSequence> ThrashAnimation;

	/** Creature: snaps at a tamer on its left or right after a mistake. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Struggle|Creature")
	TObjectPtr<UAnimSequence> SnapLeftAnimation;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Struggle|Creature")
	TObjectPtr<UAnimSequence> SnapRightAnimation;

	/** Creature: looping, steps around to face the tamer once it is free. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Struggle|Creature")
	TObjectPtr<UAnimSequence> TurnAnimation;

	/** Creature: takes the food and calms down. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Struggle|Creature")
	TObjectPtr<UAnimSequence> BefriendAnimation;

	/** Where in BefriendAnimation the scene starts. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Struggle|Creature", meta = (ClampMin = "0.0", Units = "s"))
	float BefriendStart = 0.0f;

	/** Slot both animation Blueprints use for full-body animations. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Struggle")
	FName AnimationSlot = TEXT("DefaultSlot");

	/** Distance from the tamer to the middle of the creature while it is held. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Struggle", meta = (ClampMin = "0.0", Units = "cm"))
	float HoldDistance = 47.0f;

	/** Height of the grip above the ground: the wrists of the tamer in the kneeling pose. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Struggle", meta = (ClampMin = "0.0", Units = "cm"))
	float GripHeight = 47.0f;

	/** Distance between the two while the creature eats: the reach of the offering hand plus the neck of the creature. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Struggle", meta = (ClampMin = "0.0", Units = "cm"))
	float FeedDistance = 135.0f;

	/** Food in the hand of the tamer. Optional. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Struggle")
	TObjectPtr<UStaticMesh> FoodMesh;

	/** Bone that carries the food, and where the food sits on it. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Struggle")
	FName FoodBone = TEXT("hand_r");

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Struggle")
	FTransform FoodOffset;

	/** Moments in FeedAnimation at which the food appears in the hand and is eaten. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Struggle", meta = (ClampMin = "0.0", Units = "s"))
	float FoodShown = 1.2f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Struggle", meta = (ClampMin = "0.0", Units = "s"))
	float FoodEaten = 3.9f;

	/** How far the creature runs after it broke free. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Struggle", meta = (ClampMin = "0.0", Units = "cm"))
	float EscapeDistance = 1200.0f;

	/** Dust at the creature's feet when it pulls. Optional. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Struggle")
	TObjectPtr<UNiagaraSystem> DustEffect;

private:
	enum class EPhase : uint8
	{
		None,
		Approach,
		Grab,
		Hold,
		Feed,
		ThrownOff,
		Done
	};

	UFUNCTION()
	void HandleDamage(const FACFDamageEvent& DamageEvent);

	void SetPhase(EPhase NewPhase);
	void Finish();

	/** Gives both characters their movement, collision, input and camera back. Safe to call twice. */
	void Restore();

	void RestoreCreature();
	void LetCreatureRun();
	bool CanContinue() const;
	void UpdateTamer(float DeltaSeconds);
	void UpdateCreature(float DeltaSeconds);

	/** Where the held creature is: on the ground under the hands of the tamer, lifted when the hands go up. */
	FTransform GetHeldTransform() const;

	/** Moves the creature on after it is set free, from the grip to its place in front of the food. */
	void UpdateFeeding();

	/** Yaw in which the creature finds level, free ground to eat on, as close to Facing as possible. */
	float FindFeedingYaw() const;
	void UpdateCamera(float DeltaSeconds);

	/** Picks the side with the most room for the camera. */
	void PickCameraSide();

	/** Shakes camera and controller. */
	void Jolt(float Strength);

	/** Plays a full-body clip. It holds its last pose until the next one replaces it, so nothing shows in between. */
	UAnimMontage* Play(const AACFCharacter& Character, UAnimSequence* Animation, float Blend, bool bLoop = false, float Start = 0.0f) const;

	/** Clip that fits a pull in Direction, X forward and Y right in the tamer's view. */
	UAnimSequence* GetPullAnimation(const FVector2D& Direction) const;

	/** Plays a clip of the tamer. A loop that already runs goes on. */
	void PlayTamer(UAnimSequence* Animation, float Blend, bool bLoop = false);

	/** How far the root bone of a tamer clip has travelled at Time, turned into the scene. */
	FVector GetTravel(const UAnimSequence* Animation, double Time) const;

	/** Position in the clip the tamer plays. */
	float GetClipTime() const;

	static UAnimInstance* GetAnimInstance(const AACFCharacter& Character);

	/** Height of the ground at Spot. Returns false when there is none near it. */
	bool FindGround(const FVector& Spot, double& OutHeight) const;

	/** Puts a character on the ground at Spot. */
	void Place(AACFCharacter& Character, const FVector& Spot, const FRotator& Rotation) const;

	UPROPERTY(VisibleAnywhere, Category = "Struggle")
	TObjectPtr<UStaticMeshComponent> Food;

	TWeakObjectPtr<AACFCharacter> Tamer;
	TWeakObjectPtr<AACFCharacter> Creature;
	TWeakObjectPtr<AACFPlayerController> LockedPlayer;

	EPhase Phase = EPhase::None;
	float PhaseSeconds = 0.0f;
	bool bSucceeded = false;
	bool bTamerFrozen = false;
	bool bCreatureFrozen = false;
	bool bGrabbed = false;
	bool bBefriending = false;

	/** Direction from the tamer to the creature. */
	FRotator Facing = FRotator::ZeroRotator;

	/** Where both stood when the current phase began, and where they stand during the hold. */
	FTransform TamerStart;
	FTransform CreatureStart;
	FVector TamerSpot = FVector::ZeroVector;
	FVector CreatureSpot = FVector::ZeroVector;

	/** Yaw of the held creature relative to Facing: 90 or -90, whichever needs the smaller turn. */
	float SidewaysYaw = 90.0f;

	/** The tamer turns from the first to the second yaw while the creature steps around. */
	float HoldYaw = 0.0f;
	float FeedYaw = 0.0f;

	/** What the tamer plays, and the montage it plays in. */
	TWeakObjectPtr<UAnimSequence> TamerClip;
	TWeakObjectPtr<UAnimMontage> TamerMontage;
	TWeakObjectPtr<UAnimMontage> CreatureMontage;

	/** Direction the creature pulls in: X forward and Y right in the tamer's view. Zero during a rest. */
	FVector2D WantedPull = FVector2D::ZeroVector;

	/** Tilt of the held creature on top of what the hands do. Follows WantedPull like a spring. */
	FVector2D Pull = FVector2D::ZeroVector;
	FVector2D PullSpeed = FVector2D::ZeroVector;
	bool bWasPulling = false;
	int32 SeenHits = 0;
	int32 SeenMisses = 0;

	/** Camera position around the scene. */
	float CameraYaw = 0.0f;
	float CameraSeconds = 0.0f;
	float CameraDistance = 300.0f;
	float CameraHeight = 110.0f;
	float Trauma = 0.0f;
};
