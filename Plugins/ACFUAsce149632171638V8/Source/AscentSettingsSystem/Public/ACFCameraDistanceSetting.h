// Copyright (C) Developed by Pask, Published by Dark Tower Interactive SRL 2026. All Rights Reserved.

#pragma once

#include "AUTSettingEntry.h"
#include "CoreMinimal.h"

#include "ACFCameraDistanceSetting.generated.h"

/**
 * How far the third person camera sits, as the list of distances the camera manager offers in its
 * Camera Presets. The row is left out of the menu when the game offers no distance to pick.
 */
UCLASS(meta = (DisplayName = "Camera Distance"))
class ASCENTSETTINGSSYSTEM_API UACFCameraDistanceSetting : public UAUTSettingEntry {
	GENERATED_BODY()

public:
	UACFCameraDistanceSetting();

	virtual EAUTSettingRow GetRowType_Implementation() const override;
	virtual bool IsAvailable_Implementation() const override;
	virtual TArray<FText> GetOptions_Implementation() const override;
	virtual int32 GetSelectedOption_Implementation() const override;
	virtual void SetSelectedOption_Implementation(int32 NewIndex) override;

	/**
	 * Puts the camera back on the distance the player picked in an earlier session. Call it once the
	 * local player camera exists - from the player controller's Begin Play - because the camera
	 * module does not remember the choice by itself.
	 */
	UFUNCTION(BlueprintCallable, Category = "ACF|Settings", meta = (DisplayName = "Apply Saved Camera Distance"))
	void ApplySavedDistance();

	/** Registered on the game settings, this puts the saved distance back on every apply, so no game has to call Apply Saved Camera Distance. */
	virtual void ApplySetting_Implementation() override;

private:
	/** The camera manager of the local player, null outside of a running game. */
	class ACCMPlayerCameraManager* GetCameraManager() const;
};
