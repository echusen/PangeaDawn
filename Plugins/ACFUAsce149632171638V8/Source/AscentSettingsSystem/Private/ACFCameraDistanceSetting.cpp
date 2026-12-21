// Copyright (C) Developed by Pask, Published by Dark Tower Interactive SRL 2026. All Rights Reserved.

#include "ACFCameraDistanceSetting.h"

#include "AUTGameUserSettings.h"
#include "CCMCameraFunctionLibrary.h"
#include "CCMPlayerCameraManager.h"

#define LOCTEXT_NAMESPACE "CCMSettings"

UACFCameraDistanceSetting::UACFCameraDistanceSetting()
{
	DisplayName = LOCTEXT("CameraDistance", "Camera Distance");
}

EAUTSettingRow UACFCameraDistanceSetting::GetRowType_Implementation() const
{
	return EAUTSettingRow::EOptions;
}

bool UACFCameraDistanceSetting::IsAvailable_Implementation() const
{
	const ACCMPlayerCameraManager* cameramanager = GetCameraManager();
	if (!cameramanager)
	{
		return false;
	}
	return cameramanager->GetCameraPresetNames().Num() > 0;
}

TArray<FText> UACFCameraDistanceSetting::GetOptions_Implementation() const
{
	const ACCMPlayerCameraManager* cameramanager = GetCameraManager();
	if (!cameramanager)
	{
		return TArray<FText>();
	}
	return cameramanager->GetCameraPresetNames();
}

int32 UACFCameraDistanceSetting::GetSelectedOption_Implementation() const
{
	const ACCMPlayerCameraManager* cameramanager = GetCameraManager();
	if (!cameramanager)
	{
		return INDEX_NONE;
	}
	return cameramanager->GetCameraPreset();
}

void UACFCameraDistanceSetting::ApplySavedDistance()
{
	ACCMPlayerCameraManager* cameramanager = GetCameraManager();
	UAUTGameUserSettings* settings = GetGameUserSettings();
	if (!cameramanager || !settings)
	{
		return;
	}

	// No tag is a player who never picked one, and the camera is already at the distance it was
	// authored with, so there is nothing to put back. A tag the camera manager no longer offers is
	// left alone by the camera manager itself.
	const FGameplayTag savedTag = settings->GetCameraDistanceTag();
	if (!savedTag.IsValid())
	{
		return;
	}
	cameramanager->SetCameraPresetByTag(savedTag);
}

void UACFCameraDistanceSetting::ApplySetting_Implementation()
{
	// While the game starts there is no world, and so no camera to move.
	if (!GetWorld())
	{
		return;
	}
	ApplySavedDistance();
}

void UACFCameraDistanceSetting::SetSelectedOption_Implementation(int32 NewIndex)
{
	ACCMPlayerCameraManager* cameramanager = GetCameraManager();
	if (!cameramanager)
	{
		return;
	}
	if (!cameramanager->SetCameraPreset(NewIndex))
	{
		return;
	}

	// The camera module knows nothing about where settings live, so remembering the choice between
	// sessions is this entry's job. It is remembered by the distance's tag, not its place in the
	// list. Only the value is written; the menu flushes the file on its way out.
	UAUTGameUserSettings* settings = GetGameUserSettings();
	if (settings)
	{
		settings->SetCameraDistanceTag(cameramanager->GetCameraPresetTag());
	}
}

ACCMPlayerCameraManager* UACFCameraDistanceSetting::GetCameraManager() const
{
	return UCCMCameraFunctionLibrary::GetLocalCinematicCameraManager(this);
}

#undef LOCTEXT_NAMESPACE
