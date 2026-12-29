#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"

#include "PangeaProneComponent.generated.h"

class AACFCharacter;
class UAnimMontage;
class UAnimSequenceBase;

/**
 * Lets the player lie down and crawl. Prone is a lower, slower crouch: ACF keeps handling the crouch itself, so standing
 * up with the crouch key works as usual. Put it on the player controller.
 */
UCLASS(ClassGroup = (Pangea), Blueprintable, meta = (BlueprintSpawnableComponent))
class PANGEADINOSAURAI_API UPangeaProneComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UPangeaProneComponent();

	/** Lies down, or gets up into a crouch. */
	UFUNCTION(BlueprintCallable, Category = "Pangea|Prone")
	void ToggleProne();

	UFUNCTION(BlueprintPure, Category = "Pangea|Prone")
	bool IsProne() const
	{
		return Body.IsValid();
	}

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Looping, lies still. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pangea|Prone")
	TObjectPtr<UAnimSequenceBase> IdleAnimation;

	/** Looping, crawls in place. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pangea|Prone")
	TObjectPtr<UAnimSequenceBase> CrawlAnimation;

	/** Ground speed that CrawlAnimation shows at its normal rate. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pangea|Prone", meta = (ClampMin = "1.0", Units = "cm/s"))
	float CrawlAnimationSpeed = 22.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pangea|Prone", meta = (ClampMin = "0.0", Units = "cm/s"))
	float CrawlSpeed = 50.0f;

	/** Radius and half height of the capsule while prone. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pangea|Prone", meta = (ClampMin = "20.0", Units = "cm"))
	float CapsuleSize = 34.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pangea|Prone")
	FName AnimationSlot = TEXT("DefaultSlot");

private:
	void LieDown(AACFCharacter& Character);

	/** Returns to a crouch. Without the room for it the player stays prone. */
	void GetUp();

	/** Gives the character its own crouch size and speed back. */
	void Restore();

	/** Foot placement expects standing legs. On a lying body it pulls the knees up to the back. */
	static void SetFootPlacement(const AACFCharacter& Character, bool bEnabled);

	void PlayLoop(UAnimSequenceBase* Animation);

	/** The prone character. */
	TWeakObjectPtr<AACFCharacter> Body;

	TWeakObjectPtr<UAnimSequenceBase> PlayedAnimation;
	TWeakObjectPtr<UAnimMontage> PlayedMontage;
	float CrouchedHalfHeightBefore = 0.0f;
	float CrouchedSpeedBefore = 0.0f;
	float SecondsFalling = 0.0f;
};
