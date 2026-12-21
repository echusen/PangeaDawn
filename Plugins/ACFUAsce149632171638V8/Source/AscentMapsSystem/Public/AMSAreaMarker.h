// Copyright (C) Developed by Pask, Published by Dark Tower Interactive SRL 2026. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"

#include "AMSAreaMarker.generated.h"

class UAMSMapMarkerComponent;
class USphereComponent;

/**
 * Actor whose marker paints a circular area on the map around its own position.
 * Place it in the world and tune radius, color and opacity on its MarkerComp: the sphere
 * drawn around it shows the same radius in the viewport, to size the area by eye.
 */
UCLASS()
class ASCENTMAPSSYSTEM_API AAMSAreaMarker : public AActor {
    GENERATED_BODY()

public:
    // Sets default values for this actor's properties
    AAMSAreaMarker();

    /**
     * Gets the component that handles this marker and its area on the map.
     * @return The marker component.
     */
    UFUNCTION(BlueprintPure, Category = ACF)
    UAMSMapMarkerComponent* GetAreaMarkerComponent() const { return MarkerComp; }

    /**
     * Gets the sphere that shows the radius of the area in the viewport.
     * @return The area bounds component.
     */
    UFUNCTION(BlueprintPure, Category = ACF)
    USphereComponent* GetAreaBoundsComponent() const { return AreaBounds; }

    /**
     * Resizes the sphere shown in the viewport to the radius of the area on the marker component.
     * Call it after changing the radius from code.
     */
    UFUNCTION(BlueprintCallable, Category = ACF)
    void UpdateAreaBounds();

    /**
     * Shows or hides this area on the map. A quest does not need it: like any other marker, the
     * quest marker manager turns the area on while it is the target of a tracked objective.
     * @param bInActive True to paint the area on the map, false to take it off.
     */
    UFUNCTION(BlueprintCallable, Category = ACF)
    void SetAreaActive(bool bInActive);

    /**
     * Checks if this area is currently shown on the map.
     * @return True if the area is on the map.
     */
    UFUNCTION(BlueprintPure, Category = ACF)
    bool IsAreaActive() const;

protected:
    // Called when the game starts or when spawned
    virtual void BeginPlay() override;

    virtual void OnConstruction(const FTransform& Transform) override;

    // Sphere drawn around the marker with the radius of its area, to place and size it in the
    // viewport. It has no collision and it is never rendered in game.
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = ACF)
    TObjectPtr<USphereComponent> AreaBounds;

    // Component that handles display and logic for this marker and its area on the map
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = ACF)
    TObjectPtr<UAMSMapMarkerComponent> MarkerComp;

    /*If the area is painted on the map as soon as the level starts, whether a quest targets it or
    not. Off by default: like any other marker, the area shows up while it is the target of a
    tracked quest objective*/
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = ACF)
    bool bStartActive = false;

#if WITH_EDITOR
    virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif
};
