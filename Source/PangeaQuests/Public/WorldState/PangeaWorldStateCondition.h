#pragma once

#include "CoreMinimal.h"
#include "AGSCondition.h"
#include "GameplayTagContainer.h"
#include "PangeaWorldStateCondition.generated.h"

/** Comparison used by UPangeaWorldStateCondition. */
UENUM(BlueprintType)
enum class EPangeaWorldStateComparison : uint8
{
	/** The value equals Value. */
	Equal,

	/** The value differs from Value. */
	NotEqual,

	/** The value is Value or more. */
	AtLeast,

	/** The value is below Value. */
	Below
};

/**
 * Passes when a world-state value (UPangeaWorldStateSubsystem) compares true against a number.
 *
 * Use it on dialogue lines and quest nodes that depend on an earlier choice. For a dialogue answer, put it on the arrow
 * that leads to the answer: ACF ignores conditions on the answer itself. Keys that were never written read as 0,
 * so "ScaredWomanReassured AtLeast 1" fails until the flag is raised.
 */
UCLASS(Blueprintable,
	BlueprintType,
	EditInlineNew,
	CollapseCategories,
	meta = (DisplayName = "Pangea World State", Keywords = "Flag Counter Variable Choice Quest Dialogue"))
class PANGEAQUESTS_API UPangeaWorldStateCondition : public UAGSCondition
{
	GENERATED_BODY()

protected:
	virtual bool VerifyCondition_Implementation(APlayerController* PlayerController) const override;

	/** World-state key to read. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pangea|World State", meta = (Categories = "Pangea.WorldState"))
	FGameplayTag Key;

	/** How the key's value is compared with Value. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pangea|World State")
	EPangeaWorldStateComparison Comparison = EPangeaWorldStateComparison::AtLeast;

	/** Number the key's value is compared with. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pangea|World State")
	int32 Value = 1;
};
