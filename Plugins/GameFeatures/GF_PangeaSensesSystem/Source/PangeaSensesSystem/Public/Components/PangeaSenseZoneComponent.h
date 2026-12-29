#pragma once

#include "CoreMinimal.h"
#include "Components/SphereComponent.h"

#include "PangeaSenseZoneComponent.generated.h"

/** A place that changes what creatures sense about whoever is inside: tall grass, a cave, a waterfall, a swamp. */
UCLASS(ClassGroup = (Pangea), Blueprintable, meta = (BlueprintSpawnableComponent))
class PANGEASENSESSYSTEM_API UPangeaSenseZoneComponent : public USphereComponent
{
	GENERATED_BODY()

public:
	UPangeaSenseZoneComponent();

	bool Contains(const FVector& Location) const
	{
		return FVector::DistSquared(GetComponentLocation(), Location) < FMath::Square(GetScaledSphereRadius());
	}

	/** Below 1 hides people inside, for example tall grass or fog. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Senses", meta = (ClampMin = "0.0"))
	float SightScale = 1.0f;

	/** Below 1 drowns the noise made inside, for example at a waterfall. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Senses", meta = (ClampMin = "0.0"))
	float HearingScale = 1.0f;

	/** Below 1 covers the scent of people inside, for example in mud. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Senses", meta = (ClampMin = "0.0"))
	float SmellScale = 1.0f;

	/** Light inside from 0 (dark) to 1 (daylight). Below 0 uses the sun. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Senses", meta = (ClampMin = "-1.0", ClampMax = "1.0"))
	float Light = -1.0f;

	/** Creatures do not search in here. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Senses")
	bool bNoSearch = false;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
};
