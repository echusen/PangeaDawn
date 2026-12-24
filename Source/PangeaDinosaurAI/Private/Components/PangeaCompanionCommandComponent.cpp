#include "Components/PangeaCompanionCommandComponent.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "TimerManager.h"

#include "ACFAIController.h"
#include "ATSBaseTargetComponent.h"
#include "Actors/ACFCharacter.h"
#include "Characters/PDDinosaurBase.h"
#include "Commands/PangeaCompanionCommands.h"
#include "Components/ACFCommandsManagerComponent.h"
#include "Game/ACFFunctionLibrary.h"
#include "Interfaces/ACFEntityInterface.h"
#include "Progression/PangeaProgressionLibrary.h"

namespace PangeaCompanionOrders
{
	static FGameplayTag GetCommandTag(const EPangeaCompanionOrder Order)
	{
		switch (Order)
		{
			case EPangeaCompanionOrder::Follow:
				return FGameplayTag::RequestGameplayTag(TEXT("AICommand.FollowMe"));
			case EPangeaCompanionOrder::GoThere:
				return FGameplayTag::RequestGameplayTag(TEXT("AICommand.GoThere"));
			case EPangeaCompanionOrder::Stay:
				return FGameplayTag::RequestGameplayTag(TEXT("AICommand.StayThere"));
			default:
				return FGameplayTag::RequestGameplayTag(TEXT("AICommand.AttackMyTarget"));
		}
	}

	/** Replaces ACF's stock commands: they skip creatures that wait and are missing on mounts. */
	static void Brief(UACFCommandsManagerComponent& Commands)
	{
		Commands.AddCommand(GetCommandTag(EPangeaCompanionOrder::Follow), UPangeaFollowCommand::StaticClass());
		Commands.AddCommand(GetCommandTag(EPangeaCompanionOrder::GoThere), UPangeaGoThereCommand::StaticClass());
		Commands.AddCommand(GetCommandTag(EPangeaCompanionOrder::Stay), UPangeaStayCommand::StaticClass());
		Commands.AddCommand(GetCommandTag(EPangeaCompanionOrder::Attack), UPangeaAttackCommand::StaticClass());
	}

	static void Execute(const AACFAIController& Controller, const EPangeaCompanionOrder Order)
	{
		UACFCommandsManagerComponent* const Commands = Controller.GetCommandManager();
		Commands->TriggerCommand(GetCommandTag(Order));

		// ACF only queues a command and leaves the rest to the behavior tree, which ignores the queue in some states.
		while (Commands->HasPendingCommands())
		{
			Commands->ExecutePendingCommand();
		}
	}
} // namespace PangeaCompanionOrders

UPangeaCompanionCommandComponent::UPangeaCompanionCommandComponent()
{
	// Ticks only while the wheel is open; everything else runs on a slow timer.
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UPangeaCompanionCommandComponent::BeginPlay()
{
	Super::BeginPlay();

	if (GetPlayer() == nullptr)
	{
		UE_LOG(LogTemp, Warning, TEXT("%s needs a player controller as its owner, not %s."), *GetName(), *GetNameSafe(GetOwner()));
		return;
	}

	if (GetOwner()->HasAuthority())
	{
		const float RefreshSeconds = 0.5f;
		GetWorld()->GetTimerManager().SetTimer(RefreshTimer, this, &UPangeaCompanionCommandComponent::RefreshCompanions, RefreshSeconds, true, 0.0f);
	}
}

void UPangeaCompanionCommandComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorld()->GetTimerManager().ClearTimer(RefreshTimer);
	SetWheelOpen(false);

	if (AACFCharacter* const Leader = ObservedLeader.Get())
	{
		Leader->OnDamageInflicted.RemoveDynamic(this, &UPangeaCompanionCommandComponent::HandleLeaderInflictedDamage);
		Leader->OnDamageReceived.RemoveDynamic(this, &UPangeaCompanionCommandComponent::HandleLeaderReceivedDamage);
	}

	Super::EndPlay(EndPlayReason);
}

APlayerController* UPangeaCompanionCommandComponent::GetPlayer() const
{
	return Cast<APlayerController>(GetOwner());
}

APawn* UPangeaCompanionCommandComponent::GetLeader() const
{
	const APlayerController* const Player = GetPlayer();
	return Player != nullptr ? Player->GetPawn() : nullptr;
}

// ------------------------------------------------------------
// ---------------------- COMPANIONS --------------------------
// ------------------------------------------------------------

void UPangeaCompanionCommandComponent::RefreshCompanions()
{
	UpdateLeader();

	Companions.RemoveAll(
		[](const FCompanion& Companion)
		{
			const APDDinosaurBase* const Creature = Companion.Creature.Get();
			return Creature == nullptr || !Creature->IsAlive() || !Creature->IsTamed();
		});

	// A dead recipient would swallow every further order.
	if (Recipient.IsValid() && !Companions.ContainsByPredicate([this](const FCompanion& Companion) { return Companion.Creature == Recipient; }))
	{
		Recipient = nullptr;
	}

	for (APDDinosaurBase* const Creature : TActorRange<APDDinosaurBase>(GetWorld()))
	{
		const bool bKnown = Companions.ContainsByPredicate([Creature](const FCompanion& Companion) { return Companion.Creature == Creature; });
		if (!bKnown && Creature->IsTamed() && Creature->IsAlive())
		{
			Companions.AddDefaulted_GetRef().Creature = Creature;
		}
	}

	for (FCompanion& Companion : Companions)
	{
		UpdateCompanion(Companion);
	}
}

void UPangeaCompanionCommandComponent::UpdateLeader()
{
	AACFCharacter* const Leader = Cast<AACFCharacter>(GetLeader());
	if (Leader == ObservedLeader.Get())
	{
		return;
	}

	if (AACFCharacter* const OldLeader = ObservedLeader.Get())
	{
		OldLeader->OnDamageInflicted.RemoveDynamic(this, &UPangeaCompanionCommandComponent::HandleLeaderInflictedDamage);
		OldLeader->OnDamageReceived.RemoveDynamic(this, &UPangeaCompanionCommandComponent::HandleLeaderReceivedDamage);
	}

	ObservedLeader = Leader;
	if (Leader != nullptr)
	{
		Leader->OnDamageInflicted.AddUniqueDynamic(this, &UPangeaCompanionCommandComponent::HandleLeaderInflictedDamage);
		Leader->OnDamageReceived.AddUniqueDynamic(this, &UPangeaCompanionCommandComponent::HandleLeaderReceivedDamage);
	}
}

void UPangeaCompanionCommandComponent::UpdateCompanion(FCompanion& Companion) const
{
	APDDinosaurBase& Creature = *Companion.Creature;
	AACFAIController* const AIController = Cast<AACFAIController>(Creature.GetController());
	if (AIController == nullptr)
	{
		// The player rides it. Once they dismount it follows again, whatever its order was before.
		if (Creature.IsPlayerControlled() && Creature.GetCompanionOrder() != EPangeaCompanionOrder::Follow)
		{
			Creature.SetCompanionOrder(EPangeaCompanionOrder::Follow);
		}

		Companion.BriefedController = nullptr;
		return;
	}

	if (Companion.BriefedController != AIController)
	{
		PangeaCompanionOrders::Brief(*AIController->GetCommandManager());
		// ACF drops targets and calls followers back much closer than an order reaches.
		AIController->SetLoseTargetDistance(CatchUpDistance);
		AIController->SetMaxDistanceFromHome(CatchUpDistance);
		Companion.BriefedController = AIController;
		Companion.Revision = INDEX_NONE;
	}

	const bool bWorking = Creature.IsAtWork();
	if (Companion.Revision != Creature.GetOrderRevision())
	{
		Companion.Revision = Creature.GetOrderRevision();
		PangeaCompanionOrders::Execute(*AIController, bWorking ? EPangeaCompanionOrder::GoThere : Creature.GetCompanionOrder());
	}

	APawn* const Leader = GetLeader();
	if (bWorking || Creature.GetCompanionOrder() != EPangeaCompanionOrder::Follow || Leader == nullptr)
	{
		return;
	}

	if (AIController->GetLeadActorBK() != Leader)
	{
		AIController->SetLeadActorBK(Leader);
	}

	if (FVector::DistSquared(Creature.GetActorLocation(), Leader->GetActorLocation()) > FMath::Square(CatchUpDistance))
	{
		AIController->SetTarget(nullptr);
		AIController->TeleportNearLead();
	}
}

TArray<APDDinosaurBase*> UPangeaCompanionCommandComponent::GetCompanions() const
{
	TArray<APDDinosaurBase*> Result;
	for (const FCompanion& Companion : Companions)
	{
		APDDinosaurBase* const Creature = Companion.Creature.Get();
		if (Creature != nullptr && Creature->IsAlive())
		{
			Result.Add(Creature);
		}
	}

	return Result;
}

FText UPangeaCompanionCommandComponent::GetActivityText(const APDDinosaurBase* Creature) const
{
	if (!IsValid(Creature))
	{
		return FText::GetEmpty();
	}

	if (Creature->IsPlayerControlled())
	{
		return NSLOCTEXT("PangeaCompanions", "Riding", "Riding");
	}

	if (Creature->IsAtWork())
	{
		return NSLOCTEXT("PangeaCompanions", "Working", "At work");
	}

	const AACFAIController* const AIController = Cast<AACFAIController>(Creature->GetController());
	if (AIController != nullptr && AIController->IsInBattle())
	{
		return NSLOCTEXT("PangeaCompanions", "Fighting", "Fighting");
	}

	if (Creature->GetCompanionOrder() == EPangeaCompanionOrder::Follow)
	{
		return NSLOCTEXT("PangeaCompanions", "Following", "Following");
	}

	const float StandingSpeed = 20.0f;
	return Creature->GetVelocity().SizeSquared() > FMath::Square(StandingSpeed) ? NSLOCTEXT("PangeaCompanions", "Moving", "On its way")
																				: NSLOCTEXT("PangeaCompanions", "Waiting", "Waiting");
}

// ------------------------------------------------------------
// ------------------------ ORDERS ----------------------------
// ------------------------------------------------------------

int32 UPangeaCompanionCommandComponent::GiveOrder(const EPangeaCompanionOrder Order)
{
	const APawn* const Leader = GetLeader();
	if (Leader == nullptr || !GetOwner()->HasAuthority())
	{
		return 0;
	}

	TArray<APDDinosaurBase*> Recipients;
	for (APDDinosaurBase* const Creature : GetCompanions())
	{
		const bool bFree = !Creature->IsAtWork() && Cast<AACFAIController>(Creature->GetController()) != nullptr;
		const bool bAddressed = Recipient.IsValid()
			? Creature == Recipient
			: FVector::DistSquared(Creature->GetActorLocation(), Leader->GetActorLocation()) <= FMath::Square(CommandRange);
		if (bFree && bAddressed)
		{
			Recipients.Add(Creature);
		}
	}

	if (Recipients.IsEmpty())
	{
		Notify(Recipient.IsValid() ? NSLOCTEXT("PangeaCompanions", "Busy", "It cannot obey right now")
								   : NSLOCTEXT("PangeaCompanions", "NobodyNear", "No companion is close enough to hear you"));
		return 0;
	}

	if (Order == EPangeaCompanionOrder::Attack)
	{
		AttackTarget = FindPointedTarget();
		if (!AttackTarget.IsValid())
		{
			Notify(NSLOCTEXT("PangeaCompanions", "NoTarget", "Look at the creature they should attack"));
			return 0;
		}

		for (const APDDinosaurBase* const Creature : Recipients)
		{
			PangeaCompanionOrders::Execute(*CastChecked<AACFAIController>(Creature->GetController()), Order);
		}

		return Recipients.Num();
	}

	FVector Place = FVector::ZeroVector;
	if (Order == EPangeaCompanionOrder::GoThere && !FindPointedPlace(Place))
	{
		Notify(NSLOCTEXT("PangeaCompanions", "NoPlace", "Look at the ground where they should go"));
		return 0;
	}

	for (int32 Index = 0; Index < Recipients.Num(); ++Index)
	{
		// Several creatures stand in a circle around the place instead of pushing each other off it.
		const float Spacing = Recipients.Num() > 1 ? 350.0f : 0.0f;
		const FVector Offset = FRotator(0.0, 360.0 * Index / Recipients.Num(), 0.0).RotateVector(FVector::ForwardVector) * Spacing;
		Recipients[Index]->SetCompanionOrder(Order, Place + Offset);
	}

	RefreshCompanions(); // Obey now instead of at the next refresh.
	return Recipients.Num();
}

bool UPangeaCompanionCommandComponent::FindPointedPlace(FVector& OutPlace) const
{
	FVector ViewLocation;
	FRotator ViewRotation;
	GetPlayer()->GetPlayerViewPoint(ViewLocation, ViewRotation);

	FCollisionQueryParams Params(SCENE_QUERY_STAT(PangeaPointedPlace), false);
	Params.AddIgnoredActor(GetLeader());
	TArray<AActor*> Carried;
	GetLeader()->GetAttachedActors(Carried);
	Params.AddIgnoredActors(Carried);
	for (const APDDinosaurBase* const Creature : GetCompanions())
	{
		Params.AddIgnoredActor(Creature);
	}

	FHitResult Hit;
	if (!GetWorld()->LineTraceSingleByChannel(Hit, ViewLocation, ViewLocation + ViewRotation.Vector() * PointingRange, ECC_Visibility, Params))
	{
		return false;
	}

	OutPlace = Hit.ImpactPoint;
	return true;
}

AActor* UPangeaCompanionCommandComponent::FindPointedTarget() const
{
	// A locked target is the clearest answer.
	const APawn* const Leader = GetLeader();
	for (const AActor* const Holder : { static_cast<const AActor*>(GetOwner()), static_cast<const AActor*>(Leader) })
	{
		const UATSBaseTargetComponent* const Targeting = Holder->FindComponentByClass<UATSBaseTargetComponent>();
		if (Targeting != nullptr && IsValid(Targeting->GetCurrentTarget()))
		{
			return Targeting->GetCurrentTarget();
		}
	}

	FVector ViewLocation;
	FRotator ViewRotation;
	GetPlayer()->GetPlayerViewPoint(ViewLocation, ViewRotation);
	const FVector ViewDirection = ViewRotation.Vector();
	const FGameplayTag LeaderTeam = IACFEntityInterface::Execute_GetEntityCombatTeam(Leader);

	AActor* Best = nullptr;
	const float PointingAngle = 14.0f;
	double BestCosine = FMath::Cos(FMath::DegreesToRadians(PointingAngle));
	for (AACFCharacter* const Character : TActorRange<AACFCharacter>(GetWorld()))
	{
		const FVector ToCharacter = Character->GetActorLocation() - ViewLocation;
		const double Cosine = ToCharacter.GetSafeNormal() | ViewDirection;
		if (Character == Leader || !Character->IsAlive() || Cosine <= BestCosine || ToCharacter.SizeSquared() > FMath::Square(PointingRange))
		{
			continue;
		}

		const APDDinosaurBase* const Creature = Cast<APDDinosaurBase>(Character);
		const bool bWildCreature = Creature != nullptr && !Creature->IsTamed();
		if (bWildCreature || UACFFunctionLibrary::AreEnemyTeams(this, LeaderTeam, IACFEntityInterface::Execute_GetEntityCombatTeam(Character)))
		{
			Best = Character;
			BestCosine = Cosine;
		}
	}

	return Best;
}

void UPangeaCompanionCommandComponent::HandleLeaderInflictedDamage(const FACFDamageEvent& DamageEvent)
{
	JoinFight(DamageEvent.DamageReceiver);
}

void UPangeaCompanionCommandComponent::HandleLeaderReceivedDamage(const FACFDamageEvent& DamageEvent)
{
	JoinFight(DamageEvent.DamageDealer);
}

void UPangeaCompanionCommandComponent::JoinFight(AActor* const Enemy)
{
	const AACFCharacter* const EnemyCharacter = Cast<AACFCharacter>(Enemy);
	const APDDinosaurBase* const EnemyCreature = Cast<APDDinosaurBase>(Enemy);
	const APawn* const Leader = GetLeader();
	if (EnemyCharacter == nullptr || !EnemyCharacter->IsAlive() || Leader == nullptr || Enemy == Leader || (EnemyCreature != nullptr && EnemyCreature->IsTamed()))
	{
		return;
	}

	AttackTarget = Enemy;
	for (const APDDinosaurBase* const Creature : GetCompanions())
	{
		AACFAIController* const AIController = Cast<AACFAIController>(Creature->GetController());
		if (AIController != nullptr && !Creature->IsAtWork() && Creature->GetCompanionOrder() == EPangeaCompanionOrder::Follow
			&& AIController->GetCommandManager()->HasCommandWithTag(PangeaCompanionOrders::GetCommandTag(EPangeaCompanionOrder::Attack))
			&& !AIController->HasValidEnemyTarget()
			&& FVector::DistSquared(Creature->GetActorLocation(), Leader->GetActorLocation()) <= FMath::Square(CommandRange))
		{
			PangeaCompanionOrders::Execute(*AIController, EPangeaCompanionOrder::Attack);
		}
	}
}

// ------------------------------------------------------------
// ------------------------ WHEEL -----------------------------
// ------------------------------------------------------------

void UPangeaCompanionCommandComponent::OpenWheel()
{
	if (GetCompanions().IsEmpty())
	{
		Notify(NSLOCTEXT("PangeaCompanions", "None", "You have no companions yet. Tame a creature first."));
		return;
	}

	SetWheelOpen(true);
}

void UPangeaCompanionCommandComponent::CloseWheel()
{
	EPangeaCompanionOrder Order;
	const bool bGiveOrder = GetPointedOrder(Order);
	SetWheelOpen(false);

	if (bGiveOrder)
	{
		GiveOrder(Order);
	}
}

void UPangeaCompanionCommandComponent::SetWheelOpen(const bool bOpen)
{
	APlayerController* const Player = GetPlayer();
	if (Player == nullptr || bWheelOpen == bOpen)
	{
		return;
	}

	bWheelOpen = bOpen;
	WheelPointer = FVector2D::ZeroVector;
	// The mouse points at the wheel meanwhile. The engine counts these calls, so opening and closing must stay paired.
	Player->SetIgnoreLookInput(bOpen);
	SetComponentTickEnabled(bOpen);
}

void UPangeaCompanionCommandComponent::TickComponent(const float DeltaTime, const ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const APlayerController* const Player = GetPlayer();
	if (Player == nullptr || !bWheelOpen)
	{
		return;
	}

	float MouseX = 0.0f;
	float MouseY = 0.0f;
	Player->GetInputMouseDelta(MouseX, MouseY);
	const float MouseSensitivity = 0.06f;
	WheelPointer = (WheelPointer + FVector2D(MouseX, MouseY) * MouseSensitivity).GetClampedToMaxSize(1.0);

	float StickX = 0.0f;
	float StickY = 0.0f;
	Player->GetInputAnalogStickState(EControllerAnalogStick::CAS_RightStick, StickX, StickY);
	const FVector2D Stick(StickX, StickY);
	const float StickDeadZone = 0.5f;
	if (Stick.Size() > StickDeadZone)
	{
		WheelPointer = Stick;
	}

	if (Player->WasInputKeyJustPressed(EKeys::Q) || Player->WasInputKeyJustPressed(EKeys::Gamepad_DPad_Down))
	{
		SelectNextRecipient();
	}
}

void UPangeaCompanionCommandComponent::SelectNextRecipient()
{
	const TArray<APDDinosaurBase*> Creatures = GetCompanions();
	const int32 NextIndex = Recipient.IsValid() ? Creatures.IndexOfByKey(Recipient.Get()) + 1 : 0;
	Recipient = Creatures.IsValidIndex(NextIndex) ? Creatures[NextIndex] : nullptr;
}

bool UPangeaCompanionCommandComponent::GetPointedOrder(EPangeaCompanionOrder& OutOrder) const
{
	return bWheelOpen && GetOrderAt(WheelPointer, OutOrder);
}

bool UPangeaCompanionCommandComponent::GetOrderAt(const FVector2D& Pointer, EPangeaCompanionOrder& OutOrder)
{
	const float MiddleSize = 0.4f;
	if (Pointer.Size() < MiddleSize)
	{
		return false;
	}

	// Clockwise from the top, in the order of the enum: Follow up, GoThere right, Stay down, Attack left.
	const double Degrees = FMath::RadiansToDegrees(FMath::Atan2(Pointer.X, Pointer.Y));
	const int32 OrderCount = 4;
	const int32 Index = (FMath::RoundToInt32(Degrees * OrderCount / 360.0) + OrderCount) % OrderCount;
	OutOrder = static_cast<EPangeaCompanionOrder>(Index);
	return true;
}

FText UPangeaCompanionCommandComponent::GetOrderText(const EPangeaCompanionOrder Order)
{
	switch (Order)
	{
		case EPangeaCompanionOrder::Follow:
			return NSLOCTEXT("PangeaCompanions", "OrderFollow", "Follow me");
		case EPangeaCompanionOrder::GoThere:
			return NSLOCTEXT("PangeaCompanions", "OrderGoThere", "Go there");
		case EPangeaCompanionOrder::Stay:
			return NSLOCTEXT("PangeaCompanions", "OrderStay", "Stay");
		default:
			return NSLOCTEXT("PangeaCompanions", "OrderAttack", "Attack");
	}
}

void UPangeaCompanionCommandComponent::Notify(const FText& Message) const
{
	UPangeaProgressionLibrary::ShowNotification(GetOwner(), Message);
}
