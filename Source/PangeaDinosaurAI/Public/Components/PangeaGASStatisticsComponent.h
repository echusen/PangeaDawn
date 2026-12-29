#pragma once

#include "CoreMinimal.h"
#include "ACFGASStatisticsComponent.h"
#include "PangeaGASStatisticsComponent.generated.h"

/**
 * ACF's profile owns the initial stat pass; legacy creatures retain their auto-init setting.
 * Only a tamed creature gains experience. Every level raises its strength, endurance and constitution.
 */
UCLASS(BlueprintType, ClassGroup=(Pangea))
class PANGEADINOSAURAI_API UPangeaGASStatisticsComponent : public UACFGASStatisticsComponent
{
	GENERATED_BODY()

public:
	/** Ignores experience while the creature is not tamed or has reached MaxTamedLevel. */
	virtual void AddExp_Implementation(int32 Exp) override;

	/** Server only. Takes away Share, from 0 to 1, of the experience gained since the last level. The level stays. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Pangea|Leveling")
	void LoseExperience(float Share);

protected:
	virtual void BeginPlay() override;

	/** Strength a tamed creature gains per level. Raises its damage. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pangea|Leveling", meta = (ClampMin = "0.0"))
	float StrengthPerLevel = 1.0f;

	/** Endurance a tamed creature gains per level. Raises its stamina. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pangea|Leveling", meta = (ClampMin = "0.0"))
	float EndurancePerLevel = 1.0f;

	/** Constitution a tamed creature gains per level. Raises its health. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pangea|Leveling", meta = (ClampMin = "0.0"))
	float ConstitutionPerLevel = 1.0f;

	/** Level n needs n times this experience to reach the next level. Not used when Exp For Next Level Curve is set. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pangea|Leveling", meta = (ClampMin = "1"))
	int32 ExperiencePerLevel = 100;

	/** A tamed creature stops gaining experience at this level. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pangea|Leveling", meta = (ClampMin = "1", ClampMax = "254"))
	int32 MaxTamedLevel = 10;
};
