// Copyright (C) Developed by Pask, Published by Dark Tower Interactive SRL 2026. All Rights Reserved. 

#pragma once

#include "CoreMinimal.h"
#include <Components/SplineComponent.h>
#include "CCMTypes.h"
#include "CCMCameraSplineComponent.generated.h"

/**
 * 
 */
UCLASS(ClassGroup = (ACF), Blueprintable, meta = (BlueprintSpawnableComponent))
class CINEMATICCAMERAMANAGER_API UCCMCameraSplineComponent : public USplineComponent
{
	GENERATED_BODY()

public: 

	UFUNCTION(BlueprintPure, Category = CCM)
	FORCEINLINE FName GetCameraSequenceName() const {
		return SequenceName;
	}

	UFUNCTION(BlueprintPure, Category = CCM)
	FORCEINLINE FCCMCameraSequenceSettings GetCameraSequenceSettings() const {
		return SequenceSettings;
	}

	UFUNCTION(BlueprintPure, Category = CCM)
	class AActor* GetSequenceLookAtPointLocation() const;

	UFUNCTION(BlueprintCallable, Category = CCM)
	class AActor* GetLookAtPointLocationByName(const FName& lookAtPointName) const;

	/* Checks if the camera can travel this whole spline without ending up inside the level geometry,
	by sweeping a sphere of PathProbeRadius along it on PathProbeChannel. False means the shot would
	clip through something and should be played without moving the camera */
	UFUNCTION(BlueprintPure, Category = CCM)
	bool IsSequencePathClear() const;

protected:

	UPROPERTY(EditDefaultsOnly, Category = CCM)
	FName SequenceName;

	UPROPERTY(EditDefaultsOnly, Category = CCM)
	FCCMCameraSequenceSettings SequenceSettings;

	/* When false this spline is always considered playable and no collision check is done */
	UPROPERTY(EditDefaultsOnly, Category = "CCM|Path Collisions")
	bool bCheckPathCollisions = true;

	/* Radius, in cm, of the sphere swept along the spline: the room the camera needs around itself */
	UPROPERTY(EditDefaultsOnly, Category = "CCM|Path Collisions", meta = (EditCondition = bCheckPathCollisions, ClampMin = "1.0"))
	float PathProbeRadius = 20.f;

	/* Distance, in cm, between two samples along the spline. Smaller is more accurate and more expensive */
	UPROPERTY(EditDefaultsOnly, Category = "CCM|Path Collisions", meta = (EditCondition = bCheckPathCollisions, ClampMin = "10.0"))
	float PathProbeStep = 100.f;

	/* Channel the sphere is swept on. Camera by default, the same one the spring arm probes with */
	UPROPERTY(EditDefaultsOnly, Category = "CCM|Path Collisions", meta = (EditCondition = bCheckPathCollisions))
	TEnumAsByte<ECollisionChannel> PathProbeChannel = ECC_Camera;

};
