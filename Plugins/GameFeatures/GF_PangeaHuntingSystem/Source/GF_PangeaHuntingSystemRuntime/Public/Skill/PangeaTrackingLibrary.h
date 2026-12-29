#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Kismet/BlueprintFunctionLibrary.h"

#include "PangeaTrackingLibrary.generated.h"

/**
 * The player's tracking skill. It grows by tracking: reading prints and clues, scanning dung heaps, identifying creatures.
 * It is stored in the world state, so it is saved with the game.
 */
UCLASS()
class GF_PANGEAHUNTINGSYSTEMRUNTIME_API UPangeaTrackingLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Tracking skill from practice alone, from 0 to 10. */
	UFUNCTION(BlueprintPure, Category = "Hunting|Skill", meta = (WorldContext = "WorldContextObject"))
	static int32 GetTrackingSkill(const UObject* WorldContextObject);

	/** Tracking skill of Hunter: practice plus what the Tracking attribute adds. */
	UFUNCTION(BlueprintPure, Category = "Hunting|Skill")
	static int32 GetTrackingSkillOf(const AActor* Hunter);

	/** Server only. Counts Amount deeds for Hunter and announces a new level. */
	UFUNCTION(BlueprintCallable, Category = "Hunting|Skill")
	static void PracticeTracking(AActor* Hunter, int32 Amount = 1);

	/** Level N needs N times N deeds in total. */
	static int32 GetSkillForDeeds(int32 Deeds);

	/** World-state key of the skill. Dung heaps read it too. */
	static FGameplayTag GetSkillKey();
};
