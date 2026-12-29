#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"

#include "Types/PangeaSenseTypes.h"

#include "PangeaScentVisionComponent.generated.h"

class UMaterialInterface;
class UProceduralMeshComponent;

/**
 * Shows scent as smoke in the wind while the player uses the hunter senses. It draws exactly the scent that creatures smell,
 * so where the smoke goes, animals notice. A low tracking skill shows nothing, a higher one the player's own scent, then
 * the scent of others. Put it on the player pawn next to UPangeaHunterSenseComponent.
 */
UCLASS(ClassGroup = (Hunting), Blueprintable, meta = (BlueprintSpawnableComponent))
class GF_PANGEAHUNTINGSYSTEMRUNTIME_API UPangeaScentVisionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UPangeaScentVisionComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Characters whose scent is drawn at the moment. */
	UFUNCTION(BlueprintPure, Category = "Hunting|Scent")
	int32 GetVisiblePlumeCount() const
	{
		return DrawnPlumes;
	}

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/**
	 * Material of the ribbons. Vertex color is the color, its alpha the opacity. U is the time in tiles at which the scent
	 * left the body, so a pattern along U drifts with the wind; V goes across.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hunting|Scent")
	TSoftObjectPtr<UMaterialInterface> SmokeMaterial;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hunting|Scent")
	FLinearColor OwnColor = FLinearColor(0.45f, 0.9f, 0.8f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hunting|Scent")
	FLinearColor AnimalColor = FLinearColor(1.0f, 0.75f, 0.3f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hunting|Scent")
	FLinearColor EnemyColor = FLinearColor(1.0f, 0.2f, 0.12f);

	/** Scent farther away than this is not drawn. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hunting|Scent", meta = (ClampMin = "0.0", Units = "cm"))
	float ViewDistance = 5000.0f;

	/** Only the nearest characters are drawn. The cost depends on this number alone, however many creatures there are. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hunting|Scent", meta = (ClampMin = "1"))
	int32 MaxPlumes = 10;

private:
	struct FSource
	{
		TWeakObjectPtr<const AActor> Actor;
		FColor Color;
	};

	bool CanSeeScent() const;
	bool EnsureSmoke();

	/** Picks the characters whose scent is worth drawing: the hunter, wild animals and enemies. */
	void ChooseSources();
	void DrawScent(float Opacity);

	/** Turns one plume into a ribbon that faces Eye. */
	void AddRibbon(TArray<FPangeaScentPoint>& Points, const FColor& Color, const FVector& Eye, float Opacity);

	UPROPERTY(Transient)
	TObjectPtr<UProceduralMeshComponent> Smoke;

	TArray<FSource> Sources;
	float SecondsToChoose = 0.0f;
	int32 DrawnPlumes = 0;

	/** Buffers of the mesh, kept so that nothing is allocated per frame. */
	TArray<FVector> Vertices;
	TArray<FVector2D> Coordinates;
	TArray<FColor> Colors;
	TArray<FPangeaScentPoint> Plume;

	/** Ribbons the mesh has room for. */
	int32 Capacity = 0;

	/** 0 without the hunter senses, 1 when they are fully on. */
	float Focus = 0.0f;
};
