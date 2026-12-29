#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"

#include "PangeaTamingSettings.generated.h"

/** Rules of the taming rounds that every species shares. Hits, mistakes and speed of one species are in its creature definition. Edit it in the Project Settings under Pangea; every value applies at once. */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Taming Minigames"))
class PANGEATAMINGSYSTEM_API UPangeaTamingSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override
	{
		return TEXT("Pangea");
	}

	/** The calm zone keeps this share of its width after every hit. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Calming", meta = (ClampMin = "0.1", ClampMax = "1.0"))
	float ZoneShrinkPerHit = 0.85f;

	/** Rest between two pulls. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Struggle", meta = (ClampMin = "0.0", Units = "s"))
	float RestSeconds = 0.55f;

	/** The time to answer keeps this share after every pull the tamer survived. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Struggle", meta = (ClampMin = "0.1", ClampMax = "1.0"))
	float PullTimePerHit = 0.93f;
};
