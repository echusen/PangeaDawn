#pragma once

#include "CoreMinimal.h"
#include "Commands/ACFBaseCommand.h"

#include "PangeaCompanionCommands.generated.h"

class UPangeaCompanionCommandComponent;

/**
 * Base of the ACF commands behind the companion orders. A command only switches the creature's AI over and then finishes,
 * so a new order can replace it at any time.
 */
UCLASS(Abstract)
class PANGEADINOSAURAI_API UPangeaCompanionCommand : public UACFBaseCommand
{
	GENERATED_BODY()

protected:
	virtual void ExecuteCommand_Implementation(AACFAIController* Controller) override;

	/** Applies the order. Returns false when it cannot be carried out. */
	virtual bool Apply(AACFAIController& Controller, const UPangeaCompanionCommandComponent& Commander);
};

/** Follows the player. */
UCLASS()
class PANGEADINOSAURAI_API UPangeaFollowCommand : public UPangeaCompanionCommand
{
	GENERATED_BODY()

protected:
	virtual bool Apply(AACFAIController& Controller, const UPangeaCompanionCommandComponent& Commander) override;
};

/** Waits on the spot. */
UCLASS()
class PANGEADINOSAURAI_API UPangeaStayCommand : public UPangeaCompanionCommand
{
	GENERATED_BODY()

protected:
	virtual bool Apply(AACFAIController& Controller, const UPangeaCompanionCommandComponent& Commander) override;
};

/** Walks to the creature's destination and waits there. */
UCLASS()
class PANGEADINOSAURAI_API UPangeaGoThereCommand : public UPangeaCompanionCommand
{
	GENERATED_BODY()

protected:
	virtual bool Apply(AACFAIController& Controller, const UPangeaCompanionCommandComponent& Commander) override;
};

/** Attacks the commander's current target. */
UCLASS()
class PANGEADINOSAURAI_API UPangeaAttackCommand : public UPangeaCompanionCommand
{
	GENERATED_BODY()

protected:
	virtual bool Apply(AACFAIController& Controller, const UPangeaCompanionCommandComponent& Commander) override;
};
