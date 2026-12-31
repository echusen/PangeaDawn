#include "AI/PangeaCreatureStates.h"

#include "Components/CapsuleComponent.h"
#include "GameFramework/PlayerController.h"
#include "NavigationSystem.h"
#include "Navigation/PathFollowingComponent.h"

#include "ACFAIController.h"
#include "ACFCCTypes.h"
#include "Characters/PDDinosaurBase.h"
#include "Components/ACFCharacterMovementComponent.h"
#include "Components/PangeaSensesComponent.h"
#include "Definitions/PangeaSensesFragment.h"
#include "Settings/PangeaSensesSettings.h"
#include "Subsystems/PangeaSensesSubsystem.h"

#pragma region Common

void UPangeaCreatureState::OnStateEnter_Implementation(const FGameplayTag PreviousState)
{
	Super::OnStateEnter_Implementation(PreviousState);

	SecondsInState = 0.0f;
	CurrentDestination = FVector::ZeroVector;
	SecondsBlocked = 0.0f;
	bWalkAfterTurn = false;
	bTurning = false;
	GetAIController()->SetIsPausedBK(true);
	GetAIController()->StopMovement();
}

void UPangeaCreatureState::OnStateExit_Implementation(const FGameplayTag NextState)
{
	Super::OnStateExit_Implementation(NextState);

	bWalkAfterTurn = false;
	bTurning = false;
	GetAIController()->StopMovement();
	GetAIController()->SetIsPausedBK(false);
	if (const AACFCharacter* const Creature = GetControlledCharacter())
	{
		Creature->GetACFCharacterMovementComponent()->SetLocomotionState(ELocomotionState::EWalk);
	}
}

bool UPangeaCreatureState::GoTo(const FVector& Destination, const ELocomotionState Pace)
{
	const bool bTurnsFirst = bWalkAfterTurn;
	WalkPace = Pace;
	if (!bTurnsFirst)
	{
		SetPace(Pace);
	}

	const double SamePlace = 100.0;
	if (IsMoving() && FVector::DistSquared(Destination, CurrentDestination) < FMath::Square(SamePlace))
	{
		return true;
	}

	CurrentDestination = Destination;
	SecondsBlocked = 0.0f;
	bWalkAfterTurn = false;
	if (!StartWalk())
	{
		bTurning = false;
		return false;
	}

	// One that already walks turns on the way.
	const AACFCharacter& Creature = *GetControlledCharacter();
	const double Yaw = (Destination - Creature.GetActorLocation()).Rotation().Yaw;
	const double SharpAngle = 60.0;
	// ACF slows a sprint to a jog when the body faces sideways, so a flight out of a walk also starts with a turn.
	const double Standing = Pace == ELocomotionState::ESprint ? 1.1 * GetMovement().GetCharacterMaxSpeedByState(ELocomotionState::EWalk) : 50.0;
	if ((bTurnsFirst || Creature.GetVelocity().Size2D() < Standing) && FMath::Abs(FMath::FindDeltaAngleDegrees(Creature.GetActorRotation().Yaw, Yaw)) > SharpAngle)
	{
		// It turns in small steps. At a run it would first run towards what it flees from.
		GetAIController()->StopMovement();
		SetPace(ELocomotionState::EWalk);
		Face(Destination, Pace != ELocomotionState::EWalk);
		bWalkAfterTurn = true;
	}
	else
	{
		bTurning = false;
		SetPace(Pace);
	}

	return true;
}

void UPangeaCreatureState::SetPace(const ELocomotionState Pace) const
{
	GetMovement().SetLocomotionState(Pace);
}

UACFCharacterMovementComponent& UPangeaCreatureState::GetMovement() const
{
	return *GetControlledCharacter()->GetACFCharacterMovementComponent();
}

bool UPangeaCreatureState::StartWalk() const
{
	const float AcceptanceRadius = 80.0f;
	const bool bStopOnOverlap = true;
	const bool bUsePathfinding = true;
	const bool bProjectToNavigation = true;
	return GetAIController()->MoveToLocation(CurrentDestination, AcceptanceRadius, bStopOnOverlap, bUsePathfinding, bProjectToNavigation)
		== EPathFollowingRequestResult::RequestSuccessful;
}

void UPangeaCreatureState::Halt()
{
	if (IsMoving())
	{
		bWalkAfterTurn = false;
		bTurning = false;
		GetAIController()->StopMovement();
	}
}

bool UPangeaCreatureState::IsMoving() const
{
	return bWalkAfterTurn || GetAIController()->GetMoveStatus() != EPathFollowingStatus::Idle;
}

double UPangeaCreatureState::GetDistanceLeft() const
{
	return FVector::Dist2D(CurrentDestination, GetControlledCharacter()->GetActorLocation());
}

bool UPangeaCreatureState::IsUnderway(const float DeltaTime)
{
	if (!IsMoving())
	{
		return false;
	}

	// Two of a pack that want to stand on the same spot push each other without end. A turn takes its time.
	const double SlowestWalk = 30.0;
	const float BlockedSeconds = 1.5f;
	SecondsBlocked = !bTurning && GetControlledCharacter()->GetVelocity().Size2D() < SlowestWalk ? SecondsBlocked + DeltaTime : 0.0f;
	if (SecondsBlocked < BlockedSeconds)
	{
		return true;
	}

	Halt();
	return false;
}

void UPangeaCreatureState::Face(const FVector& Location, const bool bAlarmed)
{
	bTurnAlarmed = bAlarmed;
	const AACFCharacter& Creature = *GetControlledCharacter();
	TurnYaw = (Location - Creature.GetActorLocation()).Rotation().Yaw;
	const double Facing = 3.0;
	if (!bTurning && FMath::Abs(FMath::FindDeltaAngleDegrees(Creature.GetActorRotation().Yaw, TurnYaw)) > Facing)
	{
		bTurning = true;
		bStepping = false;
		TurnSpeed = 0.0f;
	}
}

void UPangeaCreatureState::Turn(const float DeltaTime)
{
	if (!bTurning)
	{
		return;
	}

	AACFCharacter& Creature = *GetControlledCharacter();
	const FRotator Current = Creature.GetActorRotation();
	const double Left = FMath::FindDeltaAngleDegrees(Current.Yaw, TurnYaw);

	// Swings in and out instead of starting and stopping at full speed. A heavy species has a low rotation rate.
	const bool bFlees = bWalkAfterTurn && WalkPace == ELocomotionState::ESprint;
	const float Haste = bFlees ? GetDefault<UPangeaSensesSettings>()->FleeTurnSpeed : 1.0f;
	const float Calm = bTurnAlarmed || bFlees ? 1.0f : 0.5f;
	const float Fastest = Haste * Calm * static_cast<float>(Creature.GetCharacterMovement()->RotationRate.Yaw);
	const float SlowDown = 3.0f * Haste;
	const float SpeedUp = 4.0f;
	const float Wanted = FMath::Clamp(static_cast<float>(Left) * SlowDown, -Fastest, Fastest);
	TurnSpeed = FMath::FInterpConstantTo(TurnSpeed, Wanted, DeltaTime, SpeedUp * Fastest);
	Creature.SetActorRotation(FRotator(Current.Pitch, Current.Yaw + TurnSpeed * DeltaTime, Current.Roll));

	// No species has clips for turning on the spot. Walking the curve moves the feet.
	const double Glance = 35.0;
	const double Settled = 12.0;
	bStepping = FMath::Abs(Left) > (bStepping ? Settled : Glance);
	const double Sideways = 90.0;
	if (bFlees && FMath::Abs(Left) < Sideways)
	{
		// The danger is behind it now: it runs through the rest of the curve.
		SetPace(ELocomotionState::ESprint);
		Creature.AddMovementInput(Creature.GetActorForwardVector());
	}
	else if (bStepping)
	{
		const float SmallSteps = 0.7f;
		Creature.AddMovementInput(Creature.GetActorForwardVector(), SmallSteps);
	}

	const double FarEnough = 40.0;
	const double Done = 1.5;
	if (bWalkAfterTurn && FMath::Abs(Left) < FarEnough)
	{
		bWalkAfterTurn = false;
		bTurning = false;
		SetPace(WalkPace);
		StartWalk();
	}
	else if (FMath::Abs(Left) < Done)
	{
		bTurning = false;
	}
}

void UPangeaCreatureState::LookAround(const FVector& Forward, const float Seconds)
{
	const float SecondsPerSide = 1.4f;
	const double SideAngle = FMath::FloorToInt(Seconds / SecondsPerSide) % 2 == 0 ? 30.0 : -30.0;
	const double Reach = 1000.0;
	Face(GetControlledCharacter()->GetActorLocation() + Forward.GetSafeNormal2D().RotateAngleAxis(SideAngle, FVector::UpVector) * Reach);
}

#pragma endregion

#pragma region Investigate

void UPangeaInvestigateState::OnStateEnter_Implementation(const FGameplayTag PreviousState)
{
	Super::OnStateEnter_Implementation(PreviousState);
	Goal = FVector::ZeroVector;
	SecondsThere = 0.0f;
	TrailTime = 0.0f;
	bGoing = false;
	bStrolling = false;
}

void UPangeaInvestigateState::Think(UPangeaSensesComponent& Senses, const float DeltaTime)
{
	FPangeaBelief* const Focus = Senses.GetFocus();
	if (Focus == nullptr)
	{
		return;
	}

	// A scent makes it curious. Somebody it sees or hears makes it turn at once.
	SecondsInState += DeltaTime;
	const UPangeaSensesSettings* const Settings = GetDefault<UPangeaSensesSettings>();
	const bool bSees = Focus->IsActive(EPangeaSense::Sight);
	const bool bAlarmed = !Focus->IsOnlySmelled();
	if (Senses.GetInstinct() == EPangeaInstinct::Watch)
	{
		Halt();
		Face(Focus->LastKnownLocation, bAlarmed);
		if (!bAlarmed)
		{
			Focus->bScentSettled |= SecondsInState > Senses.GetRules()->WatchSeconds;
			return;
		}

		Focus->GlancedSeconds += DeltaTime;
		if (Focus->GlancedSeconds > Senses.GetRules()->GlanceSeconds)
		{
			const float Closest = 1.0f;
			Focus->GlancedSeconds = 0.0f;
			Focus->GlancedFrom = FMath::Max(Closest, static_cast<float>(FVector::Dist(Focus->LastKnownLocation, GetControlledCharacter()->GetActorLocation())));
		}

		return;
	}

	if (SecondsInState < Senses.GetRules()->HesitationSeconds * (bSees ? Settings->HesitationInView : 1.0f))
	{
		Face(Focus->LastKnownLocation, bAlarmed);
		return;
	}

	// A new sign from somewhere else starts the walk again.
	const double NewSignDistance = 200.0;
	const bool bHurries = bSees || Focus->State == EPangeaBeliefState::Detected;
	if (!bGoing || (bStrolling && bHurries) || FVector::DistSquared(Goal, Focus->LastKnownLocation) > FMath::Square(NewSignDistance))
	{
		Goal = Focus->LastKnownLocation;
		SecondsThere = 0.0f;
		bStrolling = !bHurries;
		bGoing = GoTo(Goal, bHurries ? ELocomotionState::EJog : ELocomotionState::EWalk);
		if (bGoing)
		{
			return;
		}

		// No path: it looks from here.
		bGoing = true;
	}

	if (IsUnderway(DeltaTime))
	{
		return;
	}

	// The air led it here; from here on the ground smells of the target.
	const float NoseReach = Settings->TrailReach;
	FVector Place;
	const bool bSmells = !bSees && Focus->StrongestSense == EPangeaSense::Smell && Focus->Target.IsValid();
	if (bSmells && GetWorld()->GetSubsystem<UPangeaSensesSubsystem>()->FollowTrail(*Focus->Target, GetControlledCharacter()->GetActorLocation(), NoseReach, TrailTime, Place, TrailTime)
		&& GoTo(Place, Focus->Relation == EPangeaRelation::Enemy ? ELocomotionState::EJog : ELocomotionState::EWalk))
	{
		SecondsThere = 0.0f;
		return;
	}

	if (SecondsThere <= 0.0f)
	{
		ArrivalDirection = GetControlledCharacter()->GetActorForwardVector();
	}

	SecondsThere += DeltaTime;
	LookAround(ArrivalDirection, SecondsThere);
	if (SecondsThere > Senses.GetRules()->LookAroundSeconds)
	{
		Senses.GiveUp(*Focus);
	}
}

#pragma endregion

#pragma region Search

void UPangeaSearchState::OnStateEnter_Implementation(const FGameplayTag PreviousState)
{
	Super::OnStateEnter_Implementation(PreviousState);
	SecondsThere = 0.0f;
	TrailTime = 0.0f;
	bOnTrail = false;
}

void UPangeaSearchState::Think(UPangeaSensesComponent& Senses, const float DeltaTime)
{
	FPangeaBelief* const Focus = Senses.GetFocus();
	if (Focus == nullptr)
	{
		return;
	}

	const bool bFirst = SecondsInState <= 0.0f;
	SecondsInState += DeltaTime;
	if (Focus->SecondsInState > Senses.GetRules()->SearchSeconds)
	{
		Senses.GiveUp(*Focus);
		return;
	}

	if (bFirst && GoTo(Senses.Predict(*Focus), ELocomotionState::EJog))
	{
		return;
	}

	if (IsUnderway(DeltaTime))
	{
		return;
	}

	if (SecondsThere <= 0.0f)
	{
		ArrivalDirection = GetControlledCharacter()->GetActorForwardVector();
	}

	// On a scent it hardly stops.
	SecondsThere += DeltaTime;
	const float LookSeconds = bOnTrail ? 0.2f : 2.6f;
	if (SecondsThere < LookSeconds)
	{
		LookAround(ArrivalDirection, SecondsThere);
		return;
	}

	SecondsThere = ChooseNextPlace(Senses) ? 0.0f : 0.01f;
}

bool UPangeaSearchState::ChooseNextPlace(UPangeaSensesComponent& Senses)
{
	const FPangeaBelief& Focus = *Senses.GetFocus();
	const UPangeaSensesFragment& Rules = *Senses.GetRules();
	const UPangeaSensesSubsystem& World = *GetWorld()->GetSubsystem<UPangeaSensesSubsystem>();
	const FVector Here = GetControlledCharacter()->GetActorLocation();

	const float NoseReach = GetDefault<UPangeaSensesSettings>()->TrailReach;
	FVector Place;
	if (Rules.Nose > 0.0f && Focus.Target.IsValid())
	{
		// The first sniff finds only what is left from about the time of the loss, not the whole way of the target.
		const float LostTime = static_cast<float>(GetWorld()->GetTimeSeconds()) - Focus.SecondsInState;
		const float Lead = 4.0f;
		bOnTrail = World.FollowTrail(*Focus.Target, Here, NoseReach, FMath::Max(TrailTime, LostTime - Lead), Place, TrailTime);
		if (bOnTrail)
		{
			return GoTo(Place, ELocomotionState::EJog);
		}
	}

	const UNavigationSystemV1* const Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	if (Navigation == nullptr)
	{
		return false;
	}

	// Each of a pack takes its own side of the last known place.
	const double SideAngle = 80.0 * Senses.GetFlank();
	const FVector Ahead = (Focus.LastKnownLocation - Here).GetSafeNormal2D().RotateAngleAxis(SideAngle, FVector::UpVector);
	const FVector Center = Focus.LastKnownLocation + Ahead * 0.4 * Rules.SearchRadius;

	// Any of these can lie in a wall or on a roof, where nothing around it can be reached.
	const FVector Centers[] = { Center, Center, Focus.LastKnownLocation, Here };
	for (const FVector& Around : Centers)
	{
		FNavLocation Point;
		if (Navigation->GetRandomReachablePointInRadius(Around, Rules.SearchRadius, Point) && World.IsSearchAllowed(Point.Location)
			&& GoTo(Point.Location, ELocomotionState::EWalk))
		{
			return true;
		}
	}

	return false;
}

#pragma endregion

#pragma region Stalk

void UPangeaStalkState::Think(UPangeaSensesComponent& Senses, const float DeltaTime)
{
	FPangeaBelief* const Focus = Senses.GetFocus();
	const APawn* const Prey = Focus != nullptr ? Cast<APawn>(Focus->Target.Get()) : nullptr;
	if (Prey == nullptr)
	{
		return;
	}

	SecondsInState += DeltaTime;
	Focus->StalkSeconds += DeltaTime;

	// A player looks where the camera looks, everyone else where the body points.
	const FVector ToCreature = GetControlledCharacter()->GetActorLocation() - Prey->GetActorLocation();
	const APlayerController* const Player = Cast<APlayerController>(Prey->GetController());
	const FVector View = Player != nullptr ? Player->GetControlRotation().Vector() : Prey->GetActorForwardVector();
	const double WatchedAngle = GetDefault<UPangeaSensesSettings>()->WatchedAngle;
	const bool bWatched = (View.GetSafeNormal2D() | ToCreature.GetSafeNormal2D()) > FMath::Cos(FMath::DegreesToRadians(WatchedAngle));
	Focus->WatchedSeconds = bWatched ? Focus->WatchedSeconds + DeltaTime : 0.0f;

	// Prey that runs nearby wakes the chase in every hunter.
	const UPangeaSensesFragment& Rules = *Senses.GetRules();
	const double SneakDistance = 1.8 * Rules.AmbushDistance;
	const bool bBolts = ToCreature.Size() < SneakDistance && Focus->LastKnownVelocity.Size() > GetDefault<UPangeaSensesSettings>()->VibrationSpeed;
	if (bBolts || ToCreature.Size() < Rules.AmbushDistance || Focus->WatchedSeconds > Rules.StaredownSeconds || Focus->StalkSeconds > Rules.MaxStalkSeconds)
	{
		Focus->bStalkOver = true;
		return;
	}

	if (bWatched)
	{
		Halt();
		Face(Prey->GetActorLocation());
		return;
	}

	// Towards the prey's back, a pack from different sides.
	const double BehindAngle = 70.0 * Senses.GetFlank();
	const FVector Behind = -View.GetSafeNormal2D().RotateAngleAxis(BehindAngle, FVector::UpVector);
	const FVector Goal = Prey->GetActorLocation() + Behind * 0.7 * Rules.AmbushDistance;
	const ELocomotionState Pace = ToCreature.Size() > SneakDistance ? ELocomotionState::EJog : ELocomotionState::EWalk;
	if (!GoTo(Goal, Pace) && !GoTo(Prey->GetActorLocation(), Pace))
	{
		Focus->bStalkOver = true;
	}
}

#pragma endregion

#pragma region Flee

void UPangeaFleeState::OnStateEnter_Implementation(const FGameplayTag PreviousState)
{
	Super::OnStateEnter_Implementation(PreviousState);
	SecondsToRepath = 0.0f;
}

void UPangeaFleeState::Think(UPangeaSensesComponent& Senses, const float DeltaTime)
{
	const FPangeaBelief* const Focus = Senses.GetFocus();
	SecondsToRepath -= DeltaTime;

	// The next stretch is planned well before the end of this one, or it would brake there and start again.
	const double Step = 0.5 * Senses.GetRules()->FleeDistance;
	const float RepathSeconds = 1.5f;
	const float ShortestStretch = 0.5f;
	const float RepathAt = GetDistanceLeft() < 0.5 * Step ? RepathSeconds - ShortestStretch : 0.0f;
	if (Focus == nullptr || (SecondsToRepath > RepathAt && IsMoving()))
	{
		return;
	}

	SecondsToRepath = RepathSeconds;
	const AACFCharacter& Creature = *GetControlledCharacter();
	const FVector Here = Creature.GetActorLocation();
	FVector Away = (Here - Focus->LastKnownLocation).GetSafeNormal2D();
	if (Away.IsNearlyZero())
	{
		Away = Creature.GetActorForwardVector();
	}

	// Straight away first, then more and more to the side: a cliff or a wall must not stop it.
	const UNavigationSystemV1* const Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	// From a scent it runs sideways: straight away would keep it in the wind that carries the scent.
	const bool bScent = Focus->StrongestSense == EPangeaSense::Smell;
	const TArray<double, TInlineAllocator<5>> Angles = bScent ? TArray<double, TInlineAllocator<5>>{ 65.0, -65.0, 30.0, -30.0, 0.0 }
															 : TArray<double, TInlineAllocator<5>>{ 0.0, 40.0, -40.0, 80.0, -80.0 };
	for (const double Angle : Angles)
	{
		FNavLocation Point;
		const FVector Goal = Here + Away.RotateAngleAxis(Angle, FVector::UpVector) * Step;
		const FVector Extent(400.0, 400.0, 1000.0);
		if (Navigation != nullptr && Navigation->ProjectPointToNavigation(Goal, Point, Extent) && GoTo(Point.Location, ELocomotionState::ESprint))
		{
			return;
		}
	}
}

#pragma endregion
