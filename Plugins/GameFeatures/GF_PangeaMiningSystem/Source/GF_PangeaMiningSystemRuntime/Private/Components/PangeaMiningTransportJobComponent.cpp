#include "Components/PangeaMiningTransportJobComponent.h"

#include "ACFAIController.h"
#include "Actors/ACFCharacter.h"
#include "Components/ACFAIRoutineComponent.h"
#include "Components/MiningSiteComponent.h"
#include "Components/MiningSitePresentationCoordinatorComponent.h"
#include "Components/PangeaMiningConvoyComponent.h"
#include "Components/PangeaMiningTransportComponent.h"
#include "Data/ACFAIRoutineDataAsset.h"
#include "DataAssets/MiningSiteDefinition.h"
#include "DataAssets/MiningSitePresentationConfig.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "NavigationData.h"
#include "NavigationSystem.h"
#include "Runtime/PangeaMiningConvoyFormation.h"
#include "Tasks/AITask_MoveTo.h"
#include "Tasks/PangeaMiningTransportRoutineTask.h"

namespace PangeaMiningTransportJobComponentHelpers
{
/** Longest pause of a member that has to keep up with the convoy, in seconds. */
constexpr double FollowerRetryDelay = .5;

/** Side of the angle to the mine, as a cosine, below which the animal still has to turn round before it can walk back. */
constexpr double TurnedRoundDot = .25;

/**
 * The marker that leads the convoy round in a half circle at the start of the way back, or null when it can walk straight.
 * Without it the handler walks back through his own column and the animal spins on the spot.
 */
AActor* FindTurnMarker(const UPangeaMiningConvoyComponent& Convoy, const FPangeaMiningShipment& Trip)
{
	const AACFCharacter* const Draft = Convoy.GetDraftAnimal();
	AActor* const Marker = PangeaMiningConvoyFormation::FindMarker(Draft, PangeaMiningConvoyFormation::TurnMarkerTag);
	if (Trip.Phase != EPangeaMiningShipmentPhase::Returning || Marker == nullptr)
	{
		return nullptr;
	}

	const FVector Location = Draft->GetActorLocation();
	const bool bNearMine = FVector::DistSquared(Location, Trip.Origin) < FVector::DistSquared(Location, Trip.Destination);
	if (bNearMine || FVector::DotProduct(Draft->GetActorForwardVector(), (Trip.Origin - Location).GetSafeNormal2D()) >= TurnedRoundDot)
	{
		return nullptr;
	}

	// Only lead the animal where it has room. Raycast reports a hit when the way to the marker leaves the navmesh.
	const UNavigationSystemV1* const Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(Draft->GetWorld());
	const ANavigationData* const NavData = Navigation != nullptr ? Navigation->GetNavDataForProps(Draft->GetNavAgentPropertiesRef(), Location) : nullptr;
	FVector Hit;

	return NavData != nullptr && !NavData->Raycast(Draft->GetNavAgentLocation(), Marker->GetActorLocation(), Hit, nullptr) ? Marker : nullptr;
}

/** Who or what this member walks to. Null for the handler while he walks to the end of the leg. */
AActor* FindGoalActor(const UPangeaMiningConvoyComponent& Convoy, const FPangeaMiningShipment& Trip, const int32 Slot)
{
	if (Slot == INDEX_NONE)
	{
		return FindTurnMarker(Convoy, Trip);
	}

	AActor* const Handler = Convoy.GetCourier();
	if (Slot == UPangeaMiningConvoyComponent::DraftAnimalSlot)
	{
		return Handler;
	}

	const AActor* const Cart = Convoy.GetCart();
	AActor* const Marker = PangeaMiningConvoyFormation::FindMarker(Cart != nullptr ? Cart : Handler, PangeaMiningConvoyFormation::GetEscortMarkerTag(Slot));

	return Marker != nullptr ? Marker : Handler;
}

/**
 * Walking speed that keeps the column together: followers match their distance instead of running up and stopping again, and
 * the handler waits for the animal. Snapped to steps so that small changes in distance do not change the speed all the time.
 */
float GetTravelSpeed(const UPangeaMiningConvoyComponent& Convoy, const FPangeaMiningShipment& Trip, const AACFCharacter& Member, const int32 Slot)
{
	using namespace PangeaMiningConvoyFormation;
	const UPangeaMiningSettings* const Settings = GetDefault<UPangeaMiningSettings>();
	const double DraftGap = Settings->DraftGap;
	const double MinPace = Settings->SlowestPace;
	double Pace = 1.;

	if (Slot == INDEX_NONE)
	{
		if (const AACFCharacter* const Draft = Convoy.GetDraftAnimal(); IsValid(Draft))
		{
			Pace = FMath::GetMappedRangeValueClamped(FVector2D(DraftGap + HandlerWaitSlack, DraftGap + HandlerSlowestSlack),
				FVector2D(1., MinPace),
				FVector::Dist2D(Draft->GetActorLocation(), Member.GetActorLocation()));
		}

		if (const AActor* const TurnMarker = FindTurnMarker(Convoy, Trip); TurnMarker != nullptr)
		{
			Pace = FMath::Clamp(FVector::Dist2D(TurnMarker->GetActorLocation(), Member.GetActorLocation()) / TurnLag, MinPace, Pace);
		}
	}
	else if (const AActor* const Goal = FindGoalActor(Convoy, Trip, Slot); Goal != nullptr)
	{
		const double Distance = FVector::Dist2D(Goal->GetActorLocation(), Member.GetActorLocation());
		Pace = Slot == UPangeaMiningConvoyComponent::DraftAnimalSlot ? FMath::Clamp((Distance - DraftStopGap) / (DraftGap - DraftStopGap), MinPace, double(Settings->DraftCatchUpPace))
																	 : FMath::Clamp(Distance / EscortLag, MinPace, double(Settings->EscortCatchUpPace));
	}

	return Trip.Speed * FMath::GridSnap(Pace, .05);
}

/** Gives the direction back to the movement, unless combat has taken over the focus with a focus actor. */
void ClearFocalPoint(AAIController* const AI)
{
	if (IsValid(AI) && AI->GetFocusActorForPriority(EAIFocusPriority::Gameplay) == nullptr)
	{
		AI->ClearFocus(EAIFocusPriority::Gameplay);
	}
}
} // namespace PangeaMiningTransportJobComponentHelpers

UPangeaMiningTransportJobComponent::UPangeaMiningTransportJobComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = .1f;
}

bool UPangeaMiningTransportJobComponent::Configure(UPangeaMiningConvoyComponent* InConvoy, AACFCharacter* Pawn, int32 Slot)
{
	AACFAIController* const AI = Cast<AACFAIController>(GetOwner());
	UPangeaMiningTransportComponent* const Transport = IsValid(InConvoy) ? InConvoy->GetTransport() : nullptr;
	UACFAIRoutineComponent* const Schedule = AI != nullptr ? AI->FindComponentByClass<UACFAIRoutineComponent>() : nullptr;

	if (RuntimeRoutine != nullptr || AI == nullptr || !AI->HasAuthority() || !IsValid(Pawn) || AI->GetPawn() != Pawn || Transport == nullptr
		|| !Transport->HasActiveShipment() || Transport->IsAwaitingRestore() || Schedule == nullptr || !AI->GetBehaviorTree()
		|| AI->GetOwner() != InConvoy->GetOwner())
	{
		return false;
	}

	const FPangeaMiningShipment Trip = Transport->GetShipment();
	const bool bDraft = Slot == UPangeaMiningConvoyComponent::DraftAnimalSlot;
	if (bDraft ? Trip.DraftAnimalClass.IsNull() : (Slot < INDEX_NONE || Slot >= Trip.EscortCount || Trip.LostEscortSlots.Contains(Slot)))
	{
		return false;
	}

	Convoy = InConvoy;
	Character = Pawn;
	ManifestId = Trip.Id;
	EscortSlot = Slot;
	Routine = Schedule;
	OriginalRoutine = Schedule->GetRoutineDataAsset();

	if (const UMiningSiteComponent* Site = InConvoy->GetOwner()->FindComponentByClass<UMiningSiteComponent>();
		Site != nullptr && Site->SiteDefinition != nullptr)
	{
		if (const UMiningSitePresentationConfig* Config = Cast<UMiningSitePresentationConfig>(Site->SiteDefinition->PresentationConfig.LoadSynchronous()))
		{
			NavigationTimeout = FMath::IsFinite(Config->NavigationTimeoutSeconds) ? FMath::Max(1.f, Config->NavigationTimeoutSeconds) : 120.f;
			RetryDelay = FMath::IsFinite(Config->BlockedRetryDelaySeconds) ? FMath::Max(.1f, Config->BlockedRetryDelaySeconds) : 3.f;
		}
	}

	RuntimeRoutine = NewObject<UACFAIRoutineDataAsset>(this, NAME_None, RF_Transient);
	FAIRoutineTask Entry;
	Entry.TaskTime = FRoutineTime::FromMinutes(0);
	Entry.RoutineTask = NewObject<UPangeaMiningTransportRoutineTask>(RuntimeRoutine, NAME_None, RF_Transient);
	RuntimeRoutine->DailyTasks.Add(Entry);
	Schedule->StopAll();
	Schedule->SetRoutineDataAsset(RuntimeRoutine);
	AI->OnAIStateChanged.AddUniqueDynamic(this, &ThisClass::HandleAIStateChanged);

	// Never attach the humanoid presentation agent (or its montages) to a dinosaur.
	if (UMiningSitePresentationCoordinatorComponent* Coordinator = InConvoy->GetOwner()->FindComponentByClass<UMiningSitePresentationCoordinatorComponent>();
		Coordinator != nullptr && !bDraft)
	{
		Coordinator->ApplyRoutineTravelSpeed(
			Pawn, Slot == INDEX_NONE ? EMiningPresentationRole::Courier : EMiningPresentationRole::Guard, Trip.Speed * (Slot == INDEX_NONE ? 1.f : 1.1f));
	}

	return true;
}

bool UPangeaMiningTransportJobComponent::CanExecute() const
{
	const AACFAIController* const AI = Cast<AACFAIController>(GetOwner());
	const UPangeaMiningTransportComponent* const Transport = Convoy.IsValid() ? Convoy->GetTransport() : nullptr;

	return AI != nullptr && AI->HasAuthority() && Character.IsValid() && AI->GetPawn() == Character.Get() && Character->IsAlive() && Transport != nullptr
		&& Transport->IsHybridEnabled() && !Transport->IsAwaitingRestore() && Transport->HasActiveShipment() && Transport->GetShipment().Id == ManifestId
		&& Routine.IsValid() && Routine->GetRoutineDataAsset() == RuntimeRoutine && !AI->IsExecutingCommand()
		&& AI->GetAIState().MatchesTagExact(FGameplayTag::RequestGameplayTag(TEXT("AIState.Routine")));
}

void UPangeaMiningTransportJobComponent::BeginRoutineJob(UACFTask* Task)
{
	if (RuntimeRoutine != nullptr && !RuntimeRoutine->DailyTasks.IsEmpty() && RuntimeRoutine->DailyTasks[0].RoutineTask == Task)
	{
		RequestedTask = Task;
	}
}

void UPangeaMiningTransportJobComponent::EndRoutineJob(UACFTask* Task)
{
	if (RequestedTask != Task)
	{
		return;
	}

	RequestedTask = nullptr;
	CancelOperation();
}

void UPangeaMiningTransportJobComponent::HandleAIStateChanged(FGameplayTag State)
{
	if (!CanExecute())
	{
		CancelOperation(); // Never stop the BT or someone else's MoveTo.
	}
}

void UPangeaMiningTransportJobComponent::Present(EMiningPresentationState State, const FVector& Focus)
{
	if (EscortSlot == UPangeaMiningConvoyComponent::DraftAnimalSlot)
	{
		UCharacterMovementComponent* const Movement = Character.IsValid() ? Character->GetCharacterMovement() : nullptr;
		if (Movement == nullptr)
		{
			return;
		}

		if (State == EMiningPresentationState::Traveling && CanExecute())
		{
			if (!bOwnsDraftSpeed)
			{
				DraftOriginalSpeed = Movement->MaxWalkSpeed;
			}

			DraftAppliedSpeed = PangeaMiningTransportJobComponentHelpers::GetTravelSpeed(*Convoy, Convoy->GetTransport()->GetShipment(), *Character, EscortSlot);
			Movement->MaxWalkSpeed = DraftAppliedSpeed;
			bOwnsDraftSpeed = true;
		}
		else
		{
			if (bOwnsDraftSpeed && FMath::IsNearlyEqual(Movement->MaxWalkSpeed, DraftAppliedSpeed))
			{
				Movement->MaxWalkSpeed = DraftOriginalSpeed;
			}

			bOwnsDraftSpeed = false;
		}

		return;
	}

	if (Convoy.IsValid() && Character.IsValid())
	{
		if (UMiningSitePresentationCoordinatorComponent* Coordinator = Convoy->GetOwner()->FindComponentByClass<UMiningSitePresentationCoordinatorComponent>())
		{
			Coordinator->ApplyRoutinePresentation(
				Character.Get(), EscortSlot == INDEX_NONE ? EMiningPresentationRole::Courier : EMiningPresentationRole::Guard, State, Focus);
		}
	}
}

void UPangeaMiningTransportJobComponent::CancelOperation()
{
	UAITask_MoveTo* const Pending = MoveTask;
	MoveTask = nullptr;

	if (Pending != nullptr)
	{
		Pending->OnMoveTaskFinished.RemoveAll(this);
	}

	if (IsValid(Pending) && !Pending->IsFinished())
	{
		Pending->ExternalCancel();
	}

	if (bHolding)
	{
		PangeaMiningTransportJobComponentHelpers::ClearFocalPoint(Cast<AAIController>(GetOwner()));
	}

	bMoveFinished = bMoveSucceeded = bHolding = false;
	Present(EMiningPresentationState::Idle, Character.IsValid() ? Character->GetActorLocation() : FVector::ZeroVector);
}

void UPangeaMiningTransportJobComponent::Block(const TCHAR* Reason)
{
	CancelOperation();
	BlockedReason = Reason;
	RetryAt = GetWorld()->GetTimeSeconds()
		+ (EscortSlot == INDEX_NONE ? double(RetryDelay) : FMath::Min(double(RetryDelay), PangeaMiningTransportJobComponentHelpers::FollowerRetryDelay));
}

void UPangeaMiningTransportJobComponent::BeginHold(EMiningPresentationState State, const FVector& Focus)
{
	float Duration = 1.f;

	if (UMiningSitePresentationCoordinatorComponent* Coordinator = Convoy->GetOwner()->FindComponentByClass<UMiningSitePresentationCoordinatorComponent>())
	{
		Duration = Coordinator->GetRoutinePresentationDuration(Character.Get(), State, Duration);
	}

	bHolding = true;
	HoldState = State;
	Deadline = GetWorld()->GetTimeSeconds() + FMath::Max(.1f, Duration);
	Present(State, Focus);

	// Handle the cargo where it is: at the cart while loading, at the stockpile while unloading.
	const AActor* const Cargo = State == EMiningPresentationState::Loading ? Convoy->GetCart() : Convoy->GetTransport()->GetShipment().DestinationActor.Get();
	if (AAIController* const AI = Cast<AAIController>(GetOwner()); IsValid(AI) && IsValid(Cargo))
	{
		AI->SetFocalPoint(Cargo->GetActorLocation());
	}
}

void UPangeaMiningTransportJobComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction)
{
	Super::TickComponent(DeltaTime, TickType, TickFunction);

	if (RuntimeRoutine == nullptr)
	{
		return;
	}

	if (!CanExecute())
	{
		if (MoveTask != nullptr || bHolding)
		{
			CancelOperation();
		}

		return;
	}

	Routine->UpdateByTime(); // ACF, not this component, starts/ends the schedule entry.
	if (RequestedTask == nullptr)
	{
		return;
	}

	const double Now = GetWorld()->GetTimeSeconds();
	if (Now < RetryAt)
	{
		return;
	}

	UPangeaMiningTransportComponent* const Transport = Convoy->GetTransport();
	const FPangeaMiningShipment Trip = Transport->GetShipment();
	const bool bEscort = EscortSlot != INDEX_NONE;
	const FVector Goal = PangeaMiningConvoyFormation::GetLegGoal(Trip);
	AACFCharacter* const Lead = Convoy->GetCourier();
	if (bEscort && (!IsValid(Lead) || !Lead->IsAlive()))
	{
		CancelOperation();
		return;
	}

	if (bHolding)
	{
		if (Now < Deadline)
		{
			return;
		}

		const bool bUnload = HoldState == EMiningPresentationState::Unloading;
		bHolding = false;
		PangeaMiningTransportJobComponentHelpers::ClearFocalPoint(Cast<AAIController>(GetOwner()));

		if (bUnload)
		{
			if (!Transport->CompletePhysicalLeg(Character.Get(), ManifestId))
			{
				Block(TEXT("Physical arrival no longer matches manifest/endpoint"));
				return;
			}

			// A full/missing destination retains cargo. Wait before another complete
			// unload animation/attempt; retries can never manufacture more items.
			RetryAt = Now + RetryDelay;
		}
		else
		{
			bLoaded = true;
		}

		Present(EMiningPresentationState::Idle, Goal);
		return;
	}

	if (bMoveFinished || (MoveTask != nullptr && MoveTask->IsFinished()))
	{
		const bool bSuccess = bMoveFinished ? bMoveSucceeded : MoveTask->WasMoveSuccessful();

		if (MoveTask != nullptr)
		{
			MoveTask->OnMoveTaskFinished.RemoveAll(this);
		}

		MoveTask = nullptr;
		bMoveFinished = false;

		if (!bSuccess)
		{
			Block(TEXT("No complete convoy navigation path"));
			return;
		}
	}

	AActor* const GoalActor = PangeaMiningTransportJobComponentHelpers::FindGoalActor(*Convoy, Trip, EscortSlot);

	if (MoveTask != nullptr && !bEscort && MoveTask->GetMoveRequestRef().GetGoalActor() != GoalActor)
	{
		// The half circle starts or ends here. Change the goal without a stop: cancelling a move resets the velocity.
		UCharacterMovementComponent* const Movement = Character->GetCharacterMovement();
		const FVector Velocity = Movement->Velocity;
		UAITask_MoveTo* const Previous = MoveTask;
		MoveTask = nullptr;
		Previous->OnMoveTaskFinished.RemoveAll(this);
		Previous->ExternalCancel();
		Movement->Velocity = Velocity;
	}

	const float TravelSpeed = PangeaMiningTransportJobComponentHelpers::GetTravelSpeed(*Convoy, Trip, *Character, EscortSlot);

	if (MoveTask != nullptr)
	{
		if (Now >= Deadline)
		{
			Block(TEXT("Convoy path-following timed out; no teleport or invisible delivery"));
		}
		else if (!FMath::IsNearlyEqual(Character->GetCharacterMovement()->MaxWalkSpeed, TravelSpeed, .1f))
		{
			// ACF locomotion initialization can finish after our first travel frame.
			// Reapply only while THIS requested routine owns an active MoveTo; never
			// force duty speed during combat, commands, holds or another schedule.
			if (EscortSlot == UPangeaMiningConvoyComponent::DraftAnimalSlot)
			{
				Present(EMiningPresentationState::Traveling, Lead->GetActorLocation());
			}
			else if (UMiningSitePresentationCoordinatorComponent* Coordinator =
						 Convoy->GetOwner()->FindComponentByClass<UMiningSitePresentationCoordinatorComponent>())
			{
				Coordinator->ApplyRoutineTravelSpeed(
					Character.Get(), bEscort ? EMiningPresentationRole::Guard : EMiningPresentationRole::Courier, TravelSpeed);
			}
		}

		return;
	}

	if (!bEscort && !bLoaded && Trip.Phase == EPangeaMiningShipmentPhase::Outbound
		&& FVector::DistSquared(Character->GetActorLocation(), Trip.Origin) <= FMath::Square(250.))
	{
		BeginHold(EMiningPresentationState::Loading, Goal);
		return;
	}

	const bool bDraft = EscortSlot == UPangeaMiningConvoyComponent::DraftAnimalSlot;
	const bool bTurning = !bEscort && GoalActor != nullptr;
	const FVector Target = GoalActor != nullptr ? GoalActor->GetActorLocation() : Goal;
	double Radius = 180.;

	if (bEscort)
	{
		// Markers lie on the ground, so compare the escorts in 2D below.
		Radius = bDraft || GoalActor == Lead ? PangeaMiningConvoyFormation::DraftRestartDistance : PangeaMiningConvoyFormation::EscortRestartDistance;
	}

	const FVector Feet = Character->GetNavAgentLocation();
	const double Distance = bEscort ? FVector::Dist2D(Feet, Target) : FVector::Dist(Character->GetActorLocation(), Target);

	if (!bTurning && Distance <= Radius)
	{
		if (bEscort)
		{
			Present(EMiningPresentationState::Guarding, Lead->GetActorLocation());
		}
		else if (!Convoy->IsDraftReadyForArrival(Goal))
		{
			// No teleport, unload animation, or virtual fallback while the cart's
			// animal is blocked, fighting, commanded or still catching up.
			Present(EMiningPresentationState::Idle, Goal);
			BlockedReason = TEXT("Waiting for draft animal and cart at endpoint");
			RetryAt = Now + FMath::Min(double(RetryDelay), PangeaMiningTransportJobComponentHelpers::FollowerRetryDelay);
		}
		else if (Trip.Phase == EPangeaMiningShipmentPhase::Returning)
		{
			if (!Transport->CompletePhysicalLeg(Character.Get(), ManifestId))
			{
				Block(TEXT("Return endpoint rejected"));
			}
		}
		else
		{
			BeginHold(EMiningPresentationState::Unloading, Goal);
		}

		return;
	}

	FAIMoveRequest Request;

	if (GoalActor != nullptr)
	{
		Request.SetGoalActor(GoalActor);
	}
	else
	{
		Request.SetGoalLocation(Goal);
	}

	Request.SetUsePathfinding(true);
	Request.SetAllowPartialPath(false);
	float AcceptanceRadius = 60.f;

	if (GoalActor != nullptr)
	{
		AcceptanceRadius = GoalActor == Lead ? 200.f : 30.f;
	}

	Request.SetAcceptanceRadius(AcceptanceRadius);
	Request.SetReachTestIncludesAgentRadius(!bTurning);
	AACFAIController* const AI = CastChecked<AACFAIController>(GetOwner());
	MoveTask = UAITask::NewAITask<UAITask_MoveTo>(*AI, EAITaskPriority::High);
	if (MoveTask == nullptr)
	{
		Block(TEXT("Cannot allocate owned convoy move task"));
		return;
	}

	MoveTask->SetUp(AI, Request);
	MoveTask->OnMoveTaskFinished.AddWeakLambda(this,
		[this](TEnumAsByte<EPathFollowingResult::Type> Result, AAIController*)
	{
		bMoveSucceeded = Result == EPathFollowingResult::Success;
		bMoveFinished = true;
	});
	BlockedReason.Reset();
	Deadline = Now + NavigationTimeout;
	Present(EMiningPresentationState::Traveling, Target);
	MoveTask->ReadyForActivation();
}

void UPangeaMiningTransportJobComponent::ReleaseAssignment()
{
	if (AACFAIController* AI = Cast<AACFAIController>(GetOwner()))
	{
		AI->OnAIStateChanged.RemoveDynamic(this, &ThisClass::HandleAIStateChanged);
	}

	RequestedTask = nullptr;
	CancelOperation();

	if (Routine.IsValid() && RuntimeRoutine != nullptr && Routine->GetRoutineDataAsset() == RuntimeRoutine)
	{
		Routine->StopAll();
		Routine->SetRoutineDataAsset(OriginalRoutine);
	}

	Routine.Reset();
	RuntimeRoutine = OriginalRoutine = nullptr;
	Character.Reset();
	Convoy.Reset();
	ManifestId.Invalidate();
}

void UPangeaMiningTransportJobComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	ReleaseAssignment();
	Super::EndPlay(Reason);
}
