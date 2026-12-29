#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"

#include "PangeaEvidenceComponent.generated.h"

/** Put it on anything a hunting creature should go and look at once: a bait, an open door, a broken fence. Dead creatures need none. */
UCLASS(ClassGroup = (Pangea), Blueprintable, meta = (BlueprintSpawnableComponent))
class PANGEASENSESSYSTEM_API UPangeaEvidenceComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	/** Creatures notice it within this distance: by sight, or by its smell when bSmells is set. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Senses", meta = (ClampMin = "0.0", Units = "cm"))
	float Range = 1200.0f;

	/** Noticed without being seen, like meat used as bait. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Senses")
	bool bSmells = false;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
};
