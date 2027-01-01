#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"

#include "PangeaBreedingSettings.generated.h"

/** Life at the stable, and how children take after their parents, for every species. Chances of one species are in its creature definition. Edit it in the Project Settings under Pangea; every value applies at once. */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Breeding"))
class PANGEABREEDINGSYSTEM_API UPangeaBreedingSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override
	{
		return TEXT("Pangea");
	}

	/** Every so many seconds one creature of the stable walks to another place in the yard. With 0 they stand still. Applies when the level starts. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Stable", meta = (ClampMin = "0.0", Units = "s"))
	float StrollSeconds = 12.0f;

	/** A child takes at least this share of its looks from the second parent. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Appearance", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SmallestInheritance = 0.3f;

	/** A child takes at most this share of its looks from the second parent. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Appearance", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float LargestInheritance = 0.7f;

	/** Weakest change of color when a mutation happens. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Appearance", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SmallestColorMutation = 0.02f;

	/** A trait can end up this share above or below the average of the parents. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Traits", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float TraitVariation = 0.05f;
};
