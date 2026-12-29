#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"

#include "PangeaNoiseLibrary.generated.h"

/** Source may be null for a noise nobody made, for example a rock that falls by itself. */
DECLARE_MULTICAST_DELEGATE_FourParams(FPangeaNoiseSignature, const UWorld& /*World*/, AActor* /*Source*/, const FVector& /*Location*/, float /*Range*/);

/** Lets any feature make a noise without knowing who listens. Steps and fights are heard without it. */
UCLASS()
class PANGEACORE_API UPangeaNoiseLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Server only. Creatures within Range hear it and may come to look. Source is who made it; leave it empty when nobody did. */
	UFUNCTION(BlueprintCallable, Category = "Pangea|Senses", meta = (WorldContext = "WorldContextObject"))
	static void MakeNoise(const UObject* WorldContextObject, AActor* Source, FVector Location, float Range = 1500.0f);

	static FPangeaNoiseSignature& OnNoise();
};
