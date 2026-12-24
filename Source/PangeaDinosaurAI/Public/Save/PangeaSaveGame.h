#pragma once

#include "CoreMinimal.h"
#include "ALSSaveGame.h"
#include "PangeaSaveGame.generated.h"

/**
 * Save game that keeps a mount the player rides while saving.
 *
 * ACF saves the pawn of the player controller as the player and skips it as a world actor. While riding that pawn is the
 * mount, so ACF loses the mount and treats the rider as a normal character. OnSaved corrects both records before ACF
 * writes the slot. Set in Project Settings, Ascent Load & Save (SaveGameClass).
 */
UCLASS()
class PANGEADINOSAURAI_API UPangeaSaveGame : public UALSSaveGame
{
	GENERATED_BODY()

protected:
	virtual void OnSaved_Implementation() override;
};
