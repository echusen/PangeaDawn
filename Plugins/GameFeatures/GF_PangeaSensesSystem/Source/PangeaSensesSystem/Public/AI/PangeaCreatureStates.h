#pragma once

#include "CoreMinimal.h"
#include "States/ACFAIState.h"

#include "PangeaCreatureStates.generated.h"

class APDDinosaurBase;
class UACFCharacterMovementComponent;
class UPangeaSensesComponent;
enum class ELocomotionState : uint8;

/**
 * An ACF AI state that moves the creature by itself instead of through the behavior tree, which waits meanwhile.
 * The senses component calls Think, because ACF ticks its states only about once a second.
 */
UCLASS(Abstract)
class PANGEASENSESSYSTEM_API UPangeaCreatureState : public UACFAIState
{
	GENERATED_BODY()

public:
	virtual void Think(UPangeaSensesComponent& Senses, float DeltaTime)
	{
	}

	/** Turns the body. Has to run every frame while IsTurning, or the turn shows as jumps. */
	void Turn(float DeltaTime);

	bool IsTurning() const
	{
		return bTurning;
	}

protected:
	virtual void OnStateEnter_Implementation(FGameplayTag PreviousState) override;
	virtual void OnStateExit_Implementation(FGameplayTag NextState) override;

	/**
	 * Walks to Destination unless it is already on its way there. When that lies behind it, it walks a curve first.
	 * Returns false when no path leads there.
	 */
	bool GoTo(const FVector& Destination, ELocomotionState Pace);
	void Halt();
	bool IsMoving() const;
	double GetDistanceLeft() const;

	/** Like IsMoving, but gives up a walk that something blocks. */
	bool IsUnderway(float DeltaTime);

	/** Lets a standing creature turn to Location, faster when something alarmed it. For more than a glance it takes a few steps in a curve. */
	void Face(const FVector& Location, bool bAlarmed = false);

	/** Looks left and right around Forward. */
	void LookAround(const FVector& Forward, float Seconds);

	float SecondsInState = 0.0f;

private:
	bool StartWalk() const;
	void SetPace(ELocomotionState Pace) const;
	UACFCharacterMovementComponent& GetMovement() const;

	FVector CurrentDestination = FVector::ZeroVector;
	float SecondsBlocked = 0.0f;

	/** The turn in progress: where to, how fast right now in degrees per second, and whether the feet move. */
	double TurnYaw = 0.0;
	float TurnSpeed = 0.0f;
	bool bTurning = false;
	bool bStepping = false;
	bool bTurnAlarmed = false;

	/** The walk that starts once the creature has turned far enough. */
	bool bWalkAfterTurn = false;
	ELocomotionState WalkPace{};
};

/** Looks at a suspicious sign for a moment, then goes there and looks around. A scent leads it on along the ground trail. */
UCLASS(meta = (DisplayName = "Pangea Investigate"))
class PANGEASENSESSYSTEM_API UPangeaInvestigateState : public UPangeaCreatureState
{
	GENERATED_BODY()

public:
	virtual void Think(UPangeaSensesComponent& Senses, float DeltaTime) override;

protected:
	virtual void OnStateEnter_Implementation(FGameplayTag PreviousState) override;

private:
	FVector Goal = FVector::ZeroVector;
	FVector ArrivalDirection = FVector::ForwardVector;
	float SecondsThere = 0.0f;
	float TrailTime = 0.0f;
	bool bGoing = false;

	/** It walks although it could not see anybody yet; at first sight it speeds up. */
	bool bStrolling = false;
};

/** Runs to where the enemy probably went, follows its scent, then looks at places nearby. */
UCLASS(meta = (DisplayName = "Pangea Search"))
class PANGEASENSESSYSTEM_API UPangeaSearchState : public UPangeaCreatureState
{
	GENERATED_BODY()

public:
	virtual void Think(UPangeaSensesComponent& Senses, float DeltaTime) override;

protected:
	virtual void OnStateEnter_Implementation(FGameplayTag PreviousState) override;

private:
	/** Picks the next place to look at. */
	bool ChooseNextPlace(UPangeaSensesComponent& Senses);

	float SecondsThere = 0.0f;
	float TrailTime = 0.0f;
	FVector ArrivalDirection = FVector::ForwardVector;
	bool bOnTrail = false;
};

/** Comes closer out of the prey's sight and stands still while the prey looks. The attack follows from close by. */
UCLASS(meta = (DisplayName = "Pangea Stalk"))
class PANGEASENSESSYSTEM_API UPangeaStalkState : public UPangeaCreatureState
{
	GENERATED_BODY()

public:
	virtual void Think(UPangeaSensesComponent& Senses, float DeltaTime) override;
};

/** Runs away from the danger. */
UCLASS(meta = (DisplayName = "Pangea Flee"))
class PANGEASENSESSYSTEM_API UPangeaFleeState : public UPangeaCreatureState
{
	GENERATED_BODY()

public:
	virtual void Think(UPangeaSensesComponent& Senses, float DeltaTime) override;

protected:
	virtual void OnStateEnter_Implementation(FGameplayTag PreviousState) override;

private:
	float SecondsToRepath = 0.0f;
};
