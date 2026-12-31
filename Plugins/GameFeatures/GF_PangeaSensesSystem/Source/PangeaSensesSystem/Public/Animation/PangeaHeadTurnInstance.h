#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"

#include "PangeaHeadTurnInstance.generated.h"

class UPangeaSensesComponent;
class USkeletalMesh;

/**
 * Turns the neck and the head of a creature to what its senses noticed, after all of its other animations. Works with every
 * skeleton that has a bone with "head" in its name, so no species needs a look animation of its own.
 *
 * The engine passes the finished pose only to an Animation Blueprint, so one without a skeleton, whose graph is Input Pose to
 * Output Pose, derives from this class. The Creature Senses page of the Project Settings names it.
 */
UCLASS()
class PANGEASENSESSYSTEM_API UPangeaHeadTurnInstance : public UAnimInstance
{
	GENERATED_BODY()

protected:
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;

private:
	/** Finds the neck again after the creature got another mesh. */
	void UpdateNeck();

	/** Attacks and hits move the head themselves; a bite that bends aside would miss. */
	bool IsMontagePlaying() const;

	/** Where the head should look, relative to the body. False when it should just follow the animation. */
	bool FindLook(FRotator& OutLook) const;

	TWeakObjectPtr<const UPangeaSensesComponent> Senses;

	/** The mesh the neck belongs to. */
	TWeakObjectPtr<const USkeletalMesh> NeckMesh;

	/** The turn does not move this bone, so angles measured from it hold still while the head moves. */
	FName NeckBone;

	FRotator Look = FRotator::ZeroRotator;

	/** From 0, only the animation, to 1, only the look. */
	float Weight = 0.0f;
};
