// Copyright (C) Developed by Pask, Published by Dark Tower Interactive SRL 2026. All Rights Reserved.

#include "CCMGameplayTags.h"

namespace FCameraTags
{
	UE_DEFINE_GAMEPLAY_TAG(CameraTarget, "Camera.SelectTarget");
	UE_DEFINE_GAMEPLAY_TAG(CameraItem, "Camera.Item");
	UE_DEFINE_GAMEPLAY_TAG(CameraAttack, "Camera.Attack");
	UE_DEFINE_GAMEPLAY_TAG(CameraZone, "Camera.Zone");
	UE_DEFINE_GAMEPLAY_TAG(CameraAbility, "Camera.Ability");
	UE_DEFINE_GAMEPLAY_TAG(CameraCharacterPreview, "Camera.CharacterPreview");

	// The camera presets a player can pick in the settings menu: what the choice is remembered by.
	UE_DEFINE_GAMEPLAY_TAG(CameraDistanceVeryClose, "Camera.Distance.VeryClose");
	UE_DEFINE_GAMEPLAY_TAG(CameraDistanceClose, "Camera.Distance.Close");
	UE_DEFINE_GAMEPLAY_TAG(CameraDistanceMedium, "Camera.Distance.Medium");
	UE_DEFINE_GAMEPLAY_TAG(CameraDistanceFar, "Camera.Distance.Far");
	UE_DEFINE_GAMEPLAY_TAG(CameraDistanceVeryFar, "Camera.Distance.VeryFar");

}

