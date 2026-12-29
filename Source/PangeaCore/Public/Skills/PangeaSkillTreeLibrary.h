#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"

#include "PangeaSkillTreeLibrary.generated.h"

class UACFSkillTreeWidget;

/** Helpers for the skill tree page. */
UCLASS()
class PANGEACORE_API UPangeaSkillTreeLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Moves the skills of Widget to where they are in the graph editor, stretched over the whole widget. Call it after Build
	 * From Nodes: ACF places a skill below its first parent only, so skills with several parents overlap.
	 * @param NodeSize  Width and height of one skill.
	 */
	UFUNCTION(BlueprintCallable, Category = "Pangea|Skills")
	static void ArrangeByGraph(UACFSkillTreeWidget* Widget, float NodeSize = 56.0f);
};
