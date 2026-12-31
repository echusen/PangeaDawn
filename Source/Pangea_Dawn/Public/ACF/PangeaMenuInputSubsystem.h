#pragma once

#include "CoreMinimal.h"
#include "Subsystems/LocalPlayerSubsystem.h"
#include "PangeaMenuInputSubsystem.generated.h"

/**
 * Gives the controls back after an ACF pop-up. Pop-ups switch CommonUI to menu input, and nothing switches it back
 * when they close, so the player could no longer move or open a menu.
 */
UCLASS()
class PANGEA_DAWN_API UPangeaMenuInputSubsystem : public ULocalPlayerSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

private:
	/** Returns to normal input when menu input is still set but no page is active. */
	void ReleaseLeftoverMenuInput();

	FDelegateHandle BoundActionsHandle;
};
