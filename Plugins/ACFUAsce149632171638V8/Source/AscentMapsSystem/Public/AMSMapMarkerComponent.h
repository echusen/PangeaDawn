// Copyright (C) Developed by Pask, Published by Dark Tower Interactive SRL 2026. All Rights Reserved.

#pragma once

#include "Components/ActorComponent.h"
#include "Components/WidgetComponent.h"
#include "CoreMinimal.h"
#include "GameplayTagContainer.h"

#include "AMSMapMarkerComponent.generated.h"

class UAMSMarkerWidget;

/*What a marker draws on the map*/
UENUM(BlueprintType)
enum class EAMSMarkerShape : uint8 {
    EIcon = 0 UMETA(DisplayName = "Icon Only"),
    EArea = 1 UMETA(DisplayName = "Icon and Area"),
};

/**
 * Marker shown on the map and on the compass. It can also cover a circular area of the map,
 * painted around its icon: the radius is expressed in world units, so the circle keeps its
 * size in the world while the map is zoomed.
 */
UCLASS(ClassGroup = (ANS), meta = (BlueprintSpawnableComponent))
class ASCENTMAPSSYSTEM_API UAMSMapMarkerComponent : public UWidgetComponent {
    GENERATED_BODY()

public:
    // Sets default values for this component's properties
    UAMSMapMarkerComponent();

protected:
    // Called when the game starts
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

    /*Texture to be used to render this marker*/
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = ACF)
    UTexture2D* MarkerTexture;

    /*Useful to categorize and filter the various markers*/
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = ACF, meta = (Categories = "Marker"))
    FGameplayTagContainer MarkerCategory;

    /*Localized name of the marker used for UI*/
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = ACF)
    FText MarkerName;

    /*ID of the marker, used the gather markers by name*/
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = ACF)
    FString MarkerID = "Default Name";

    /*Indicates if this marker should rotate as the referenced actor
    when placed on the map*/
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = ACF)
    bool bShouldRotate = false;

    /*Indicates if we have to enable also the widget in this component in the world */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = ACF)
    bool bActivateWorldWidget = true;

    /*Seconds between two refreshes of the in-world widget (UpdateWorldIcon on the marker widget).
    Unlike a looping timer, a tick interval never catches up on slow frames. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = ACF, meta = (ClampMin = "0.0"))
    float WorldWidgetUpdateInterval = 0.1f;

    /*If this marker is only an icon on the map, or an icon with a circular area around it*/
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = ACF)
    EAMSMarkerShape MarkerShape = EAMSMarkerShape::EIcon;

    /*Radius of the area painted around this marker, in world units*/
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = ACF, meta = (ClampMin = "0.0", UIMin = "0.0", EditCondition = "MarkerShape == EAMSMarkerShape::EArea", EditConditionHides))
    float AreaRadius = 1000.f;

    /*Color of the area painted around this marker. Its alpha is not used: the
    transparency comes from Area Opacity*/
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = ACF, meta = (EditCondition = "MarkerShape == EAMSMarkerShape::EArea", EditConditionHides))
    FLinearColor AreaColor = FLinearColor(0.1f, 0.5f, 1.f, 1.f);

    /*Opacity of the area painted around this marker, 0 invisible, 1 fully opaque*/
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = ACF, meta = (ClampMin = "0.0", ClampMax = "1.0", EditCondition = "MarkerShape == EAMSMarkerShape::EArea", EditConditionHides))
    float AreaOpacity = 0.35f;

public:
    /**
     * Gets the icon widget associated with this marker.
     * @return Pointer to the UAMSMarkerWidget.
     */
    UFUNCTION(BlueprintPure, Category = ACF)
    UAMSMarkerWidget* GetIconWidget() const
    {
        return iconWidget;
    }

    /**
     * Adds a marker to the system.
     */
    UFUNCTION(BlueprintCallable, Category = ACF)
    void AddMarker();

    /**
     * Removes the marker from the system.
     */
    UFUNCTION(BlueprintCallable, Category = ACF)
    void RemoveMarker();

    /**
     * Gets the texture assigned to the marker.
     * @return Pointer to the UTexture2D used for the marker.
     */
    UFUNCTION(BlueprintPure, Category = ACF)
    UTexture2D* GetMarkerTexture() const { return MarkerTexture; }

    /**
     * Gets the location of the owner of this marker.
     * @return The FVector representing the location.
     */
    UFUNCTION(BlueprintPure, Category = ACF)
    FVector GetOwnerLocation() const;

    /**
     * Checks if the marker is currently marked.
     * @return True if marked, false otherwise.
     */
    UFUNCTION(BlueprintPure, Category = ACF)
    bool IsMarked() const;

    /**
     * Sets the texture for the marker.
     * @param val Pointer to the new UTexture2D texture.
     */
    UFUNCTION(BlueprintCallable, Category = ACF)
    void SetMarkerTexture(UTexture2D* val) { MarkerTexture = val; }

    /**
     * Gets the category tag associated with the marker.
     * @return The FGameplayTag representing the marker category.
     */
    UFUNCTION(BlueprintPure, Category = ACF)
    FGameplayTagContainer GetMarkerCategory() const { return MarkerCategory; }

    /**
     * Gets the ID of the marker.
     * @return The marker id as an FString.
     */
    UFUNCTION(BlueprintPure, Category = ACF)
    FString GetMarkerID() const
    {
        return MarkerID;
    }

    /**
     * Gets the name of the marker.
     * @return The marker name as a localizable FText.
     */
    UFUNCTION(BlueprintPure, Category = ACF)
    FText GetMarkerName() const
    {
        return MarkerName;
    }

    /**
     * Sets the name of the marker.
     * @param inName The new marker name.
     */
    UFUNCTION(BlueprintCallable, Category = ACF)
    void SetMarkerName(FText inName)
    {
        MarkerName = inName;
    }

    /**
     * Sets the ID of the marker.
     * @param inID The new marker ID.
     */
    UFUNCTION(BlueprintCallable, Category = ACF)
    void SetMarkerID(const FString& inID)
    {
        MarkerID = inID;
    }

    /**
     * Sets the category tag of the marker.
     * @param val The new FGameplayTag category.
     */
    UFUNCTION(BlueprintCallable, Category = ACF)
    void AddMarkerCategory(FGameplayTag val)
    {
        MarkerCategory.AddTag(val);
    }

    /**
     * Gets the rotation of the owner.
     * @return The FRotator representing the owner's rotation.
     */
    UFUNCTION(BlueprintCallable, BlueprintPure, Category = ACF)
    FRotator GetOwnerRotation() const;

    /**
     * Checks if the marker should rotate.
     * @return True if the marker should rotate, false otherwise.
     */
    UFUNCTION(BlueprintPure, Category = ACF)
    bool GetShouldRotate() const { return bShouldRotate; }

    /**
     * Checks if the quest associated with this marker is being tracked.
     * @return True if the quest is tracked, false otherwise.
     */
    UFUNCTION(BlueprintPure, Category = ACF)
    bool GetTracked() const { return bTracked; }

    /**
     * Sets whether the quest associated with this marker is tracked.
     * @param val True to track the quest, false otherwise.
     */
    UFUNCTION(BlueprintCallable, Category = ACF)
    void SetTracked(bool val);

    /**
     * Determines if the marker should be shown on the compass.
     * @return True if it should be displayed, false otherwise.
     */
    UFUNCTION(BlueprintPure, Category = ACF)
    bool ShowOnCompass() const ;

    /**
     * Sets whether the marker should rotate.
     * @param val True to enable rotation, false otherwise.
     */
    UFUNCTION(BlueprintCallable, Category = ACF)
    void SetShouldRotate(bool val) { bShouldRotate = val; }

    /**
     * Checks if the world widget is activated for this marker.
     * @return True if the world widget is active, false otherwise.
     */
    UFUNCTION(BlueprintPure, Category = ACF)
    bool GetActivateWorldWidget() const { return bActivateWorldWidget; }

    /**
     * Sets whether the world widget should be activated.
     * @param val True to activate the world widget, false otherwise.
     */
    UFUNCTION(BlueprintCallable, Category = ACF)
    void SetActivateWorldWidget(bool val) { bActivateWorldWidget = val; }

    /**
     * Gets what this marker draws on the map.
     * @return The marker shape.
     */
    UFUNCTION(BlueprintPure, Category = ACF)
    EAMSMarkerShape GetMarkerShape() const { return MarkerShape; }

    /**
     * Sets what this marker draws on the map. Applied at the next map refresh.
     * @param inShape The new marker shape.
     */
    UFUNCTION(BlueprintCallable, Category = ACF)
    void SetMarkerShape(EAMSMarkerShape inShape) { MarkerShape = inShape; }

    /**
     * Gets the radius of the painted area.
     * @return The radius in world units.
     */
    UFUNCTION(BlueprintPure, Category = ACF)
    float GetAreaRadius() const { return AreaRadius; }

    /**
     * Gets the color of the painted area, without its opacity.
     * @return The area color.
     */
    UFUNCTION(BlueprintPure, Category = ACF)
    FLinearColor GetAreaColor() const { return AreaColor; }

    /**
     * Gets the opacity of the painted area.
     * @return The opacity, from 0 to 1.
     */
    UFUNCTION(BlueprintPure, Category = ACF)
    float GetAreaOpacity() const { return AreaOpacity; }

    /**
     * Gets the color the map widget tints the area with, opacity included.
     * @return The area color with the opacity as alpha.
     */
    UFUNCTION(BlueprintPure, Category = ACF)
    FLinearColor GetAreaDisplayColor() const;

    /**
     * Sets the radius of the painted area. Applied at the next map refresh.
     * @param inRadius The new radius in world units.
     */
    UFUNCTION(BlueprintCallable, Category = ACF)
    void SetAreaRadius(float inRadius);

    /**
     * Sets the color of the painted area. Applied at the next map refresh.
     * @param inColor The new area color.
     */
    UFUNCTION(BlueprintCallable, Category = ACF)
    void SetAreaColor(const FLinearColor& inColor) { AreaColor = inColor; }

    /**
     * Sets the opacity of the painted area. Applied at the next map refresh.
     * @param inOpacity The new opacity, from 0 to 1.
     */
    UFUNCTION(BlueprintCallable, Category = ACF)
    void SetAreaOpacity(float inOpacity);

private:
    TObjectPtr<UAMSMarkerWidget> iconWidget;

    // Id this component is target of a quest
    bool bTracked;
};
