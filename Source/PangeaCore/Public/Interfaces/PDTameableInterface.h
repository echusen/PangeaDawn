// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Types/TamingTypes.h"
#include "UObject/Interface.h"
#include "PDTameableInterface.generated.h"

/** Broadcast when an attempt ends for good: true when the creature is tame, false when it was lost. Not for a feeding that still leaves some to go. */
DECLARE_MULTICAST_DELEGATE_OneParam(FPangeaTameAttemptEnded, bool);

// This class does not need to be modified.
UINTERFACE()
class UPDTameableInterface : public UInterface
{
	GENERATED_BODY()
};

/**
 * 
 */
class PANGEACORE_API IPDTameableInterface
{
	GENERATED_BODY()

	// Add interface functions to this class. This is the class that will be inherited to implement this interface.
public:
	virtual ETameState GetTameState() const = 0;

	/** True once somebody has fed it, so it no longer runs from a crouched person. */
	virtual bool KnowsFood() const
	{
		return false;
	}
	virtual ETamedRole GetTamedRole() const = 0;

	/** How much a tamed creature likes its owner, from 0 to 100. */
	virtual float GetAffection() const
	{
		return 100.0f;
	}

	virtual void ChangeAffection(float Amount)
	{
	}

	/** Petter strokes the tamed creature. */
	virtual void Pet(APawn* Petter)
	{
	}

	virtual bool CanBeTamed() const = 0;

	/** True for a wild creature that no feeding can win over. Only one that hatched in the player's stable becomes tame. */
	virtual bool IsTooWild() const
	{
		return false;
	}

	virtual void StartTameAttempt(AActor* Instigator) = 0;
	virtual void HandleLoadedActor() = 0;

	/** Tames the creature for Tamer without an attempt, food or reward. */
	virtual void BecomeTame(AActor* Tamer) = 0;

	/** Lets other systems follow the attempts, for example a quest. */
	virtual FPangeaTameAttemptEnded& OnTameAttemptEnded() = 0;
	
};
