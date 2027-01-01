#include "Components/PangeaCompanionCommandComponent.h"

#include "AbilitySystemComponent.h"
#include "Engine/Level.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "TimerManager.h"
#include "WorldPartition/WorldPartitionRuntimeCellInterface.h"
#include "WorldPartition/WorldPartitionSubsystem.h"

#include "ACFAIController.h"
#include "ATSBaseTargetComponent.h"
#include "Actors/ACFCharacter.h"
#include "Characters/PDDinosaurBase.h"
#include "Commands/PangeaCompanionCommands.h"
#include "Components/ACFAbilitySystemComponent.h"
#include "Components/ACFCommandsManagerComponent.h"
#include "Components/ACFInteractionComponent.h"
#include "Components/ACFInventoryComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Definitions/PangeaCreatureDefinition.h"
#include "Game/ACFFunctionLibrary.h"
#include "Interfaces/ACFEntityInterface.h"
#include "Items/ACFItem.h"
#include "Progression/PangeaProgressionLibrary.h"
#include "Settings/PangeaCompanionSettings.h"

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

		if (UWorldPartitionSubsystem* const WorldPartition = GetWorld()->GetSubsystem<UWorldPartitionSubsystem>())
		{
			WorldPartition->RegisterStreamingSourceProvider(this);
		}
	}
}

void UPangeaCompanionCommandComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorld()->GetTimerManager().ClearTimer(RefreshTimer);
	SetWheelOpen(false);

	if (UWorldPartitionSubsystem* const WorldPartition = GetWorld()->GetSubsystem<UWorldPartitionSubsystem>())
	{
		WorldPartition->UnregisterStreamingSourceProvider(this);
	}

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

	// A recipient that is dead or lives at the stable now would swallow every further order.
	if (Recipient.IsValid() && !GetCompanions().Contains(Recipient.Get()))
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

		if (Creature->IsTamed())
		{
			RememberHome(*Creature);
		}
	}

	const double Now = GetWorld()->GetTimeSeconds();
	const float Minutes = (Now - LastRefreshSeconds) / 60.0;
	LastRefreshSeconds = Now;
	for (FCompanion& Companion : Companions)
	{
		UpdateCompanion(Companion);
		if (IsHelping(Companion.Creature.Get()))
		{
			Companion.Creature->ChangeAffection(GetDefault<UPangeaCompanionSettings>()->AffectionPerMinute * Minutes);
		}
	}

	RefreshPacked();
	UpdateEffects();
}

void UPangeaCompanionCommandComponent::RememberHome(const APDDinosaurBase& Creature)
{
	// Creatures spawned at runtime live in the persistent level, which never unloads.
	const ULevel* const Level = Creature.GetLevel();
	const IWorldPartitionCell* const Cell = Level != nullptr ? Level->GetWorldPartitionRuntimeCell() : nullptr;
	if (Cell != nullptr)
	{
		CompanionHomes.AddUnique(Cell->GetContentBounds().GetCenter());
	}
}

bool UPangeaCompanionCommandComponent::GetStreamingSources(TArray<FWorldPartitionStreamingSource>& StreamingSources) const
{
	const auto AddPlace = [&StreamingSources](const FVector& Place, const float Radius)
	{
		// The number keeps the names unique, as the engine requires.
		FWorldPartitionStreamingSource& Source = StreamingSources.Emplace_GetRef(FName(TEXT("PangeaCompanion"), StreamingSources.Num() + 1),
			Place,
			FRotator::ZeroRotator,
			EStreamingSourceTargetState::Activated,
			false,
			EStreamingSourcePriority::Low,
			false);
		FStreamingSourceShape& Shape = Source.Shapes.AddDefaulted_GetRef();
		Shape.bUseGridLoadingRange = false;
		Shape.Radius = Radius;
	};

	const float HomeRadius = 100.0f;
	for (const FVector& Home : CompanionHomes)
	{
		AddPlace(Home, HomeRadius);
	}

	// A companion that waits far away needs ground under its feet.
	const float GroundRadius = 5000.0f;
	for (const FCompanion& Companion : Companions)
	{
		if (Companion.Creature.IsValid())
		{
			AddPlace(Companion.Creature->GetActorLocation(), GroundRadius);
			if (Companion.Creature->IsAtStable())
			{
				AddPlace(Companion.Creature->GetStableSpot(), GroundRadius);
			}
		}
	}

	return !StreamingSources.IsEmpty();
}

void UPangeaCompanionCommandComponent::RefreshPacked()
{
	Packed.RemoveAll([](const TWeakObjectPtr<APDDinosaurBase>& Creature) { return !Creature.IsValid() || !Creature->IsPacked(); });

	for (APDDinosaurBase* const Creature : TActorRange<APDDinosaurBase>(GetWorld()))
	{
		if (Creature->IsPacked() && !Packed.Contains(Creature))
		{
			Packed.Add(Creature);
			Notify(FText::Format(NSLOCTEXT("PangeaCompanions", "WentDown", "{0} is down. Help it here, or rest at the camp."), Creature->GetCharacterName()));
		}

		if (Creature->IsPacked())
		{
			UpdateRevivePrompt(*Creature);
		}
	}
}

void UPangeaCompanionCommandComponent::UpdateRevivePrompt(APDDinosaurBase& Creature) const
{
	UACFInteractionComponent* const Interaction = GetLeader() != nullptr ? GetLeader()->FindComponentByClass<UACFInteractionComponent>() : nullptr;
	if (Interaction == nullptr)
	{
		return;
	}

	const FBoxSphereBounds Body = Creature.GetMesh()->Bounds;
	const double Reach = Interaction->GetScaledSphereRadius() + Body.SphereRadius;
	if (!Creature.IsHidden() && FVector::DistSquared(Body.Origin, Interaction->GetComponentLocation()) <= FMath::Square(Reach))
	{
		Interaction->RegisterInteractable(&Creature);
	}
	else
	{
		Interaction->UnregisterInteractable(&Creature);
	}
}

TArray<APDDinosaurBase*> UPangeaCompanionCommandComponent::GetPackedCompanions() const
{
	TArray<APDDinosaurBase*> Result;
	for (const TWeakObjectPtr<APDDinosaurBase>& Creature : Packed)
	{
		if (Creature.IsValid() && Creature->IsPacked())
		{
			Result.Add(Creature.Get());
		}
	}

	return Result;
}

int32 UPangeaCompanionCommandComponent::RevivePackedCompanions()
{
	APawn* const Leader = GetLeader();
	if (Leader == nullptr || !GetOwner()->HasAuthority())
	{
		return 0;
	}

	RefreshPacked();
	const TArray<APDDinosaurBase*> Creatures = GetPackedCompanions();
	for (APDDinosaurBase* const Creature : Creatures)
	{
		ReturnToField(*Creature, Leader->GetNavAgentLocation(), 1.0f);
	}

	RefreshCompanions();
	return Creatures.Num();
}

bool UPangeaCompanionCommandComponent::ReviveWithItem(APDDinosaurBase* Creature)
{
	const APawn* const Leader = GetLeader();
	const UPangeaCompanionSettings* const Settings = GetDefault<UPangeaCompanionSettings>();
	const TSubclassOf<UACFItem> ItemClass = Settings->ReviveItem.LoadSynchronous();
	if (!IsValid(Creature) || !Creature->IsPacked() || Creature->IsHidden() || ItemClass == nullptr || Leader == nullptr || !GetOwner()->HasAuthority())
	{
		return false;
	}

	UACFInventoryComponent* const Inventory = Leader->FindComponentByClass<UACFInventoryComponent>();
	const TArray<FBaseItem> Cost = { FBaseItem(ItemClass, Settings->ReviveItemCount) };
	if (Inventory == nullptr || !Inventory->HasEnoughItemsOfType(Cost))
	{
		Notify(FText::Format(NSLOCTEXT("PangeaCompanions", "NeedsItem", "You need {0} x {1} to revive {2} here"),
			ItemClass.GetDefaultObject()->GetItemName(),
			FText::AsNumber(Settings->ReviveItemCount),
			Creature->GetCharacterName()));
		return false;
	}

	Inventory->ConsumeItems(Cost);
	if (UACFInteractionComponent* const Interaction = Leader->FindComponentByClass<UACFInteractionComponent>())
	{
		// Back on its feet it touches the interaction sphere again by itself.
		Interaction->UnregisterInteractable(Creature);
	}

	ReturnToField(*Creature, Creature->GetMesh()->Bounds.Origin, Settings->ReviveItemHealth);
	RefreshCompanions();
	return true;
}

void UPangeaCompanionCommandComponent::ReturnToField(APDDinosaurBase& Creature, const FVector& Place, const float HealthShare) const
{
	Creature.Unpack(Place, HealthShare);
	if (AACFAIController* const AIController = Cast<AACFAIController>(Creature.GetController()))
	{
		AIController->SetLeadActorBK(GetLeader());
	}

	Notify(FText::Format(NSLOCTEXT("PangeaCompanions", "Revived", "{0} is back on its feet."), Creature.GetCharacterName()));
}

bool UPangeaCompanionCommandComponent::IsHelping(const APDDinosaurBase* Creature) const
{
	const APawn* const Leader = GetLeader();
	return IsValid(Creature) && Leader != nullptr && Creature->IsTamed() && Creature->IsAlive() && !Creature->IsAtWork() && !Creature->IsAtStable()
		&& FVector::DistSquared(Creature->GetActorLocation(), Leader->GetActorLocation()) <= FMath::Square(GetDefault<UPangeaCompanionSettings>()->CommandRange);
}

void UPangeaCompanionCommandComponent::UpdateEffects()
{
	// While riding, the leader is the mount. The rider keeps what they had.
	const AACFCharacter* const Player = Cast<AACFCharacter>(GetLeader());
	if (Player == nullptr || Player->IsA<APDDinosaurBase>())
	{
		return;
	}

	TSet<TSubclassOf<UGameplayEffect>> Wanted;
	for (const APDDinosaurBase* const Creature : GetCompanions())
	{
		const UPangeaCreatureDefinition* const Definition = IPDDefinitionProviderInterface::Execute_GetCreatureDefinition(Creature);
		if (Definition != nullptr && Definition->CompanionEffect && IsHelping(Creature))
		{
			Wanted.Add(Definition->CompanionEffect);
		}
	}

	UAbilitySystemComponent* const AbilitySystem = Player->GetActionsComponent();
	for (auto Iterator = Effects.CreateIterator(); Iterator; ++Iterator)
	{
		// A respawn or a load can also drop an effect.
		const bool bActive = EffectTarget == AbilitySystem && AbilitySystem->GetActiveGameplayEffect(Iterator.Value()) != nullptr;
		if (bActive && Wanted.Contains(Iterator.Key()))
		{
			continue;
		}

		if (EffectTarget.IsValid())
		{
			EffectTarget->RemoveActiveGameplayEffect(Iterator.Value());
		}

		Iterator.RemoveCurrent();
	}

	EffectTarget = AbilitySystem;
	for (const TSubclassOf<UGameplayEffect>& Effect : Wanted)
	{
		if (!Effects.Contains(Effect))
		{
			Effects.Add(Effect, AbilitySystem->ApplyGameplayEffectToSelf(Effect.GetDefaultObject(), 1.0f, AbilitySystem->MakeEffectContext()));
		}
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
		// ACF calls followers back much closer than an order reaches.
		AIController->SetMaxDistanceFromHome(GetDefault<UPangeaCompanionSettings>()->CatchUpDistance);
		Companion.BriefedController = AIController;
		Companion.Revision = INDEX_NONE;
	}

	const bool bWorking = Creature.IsAtWork();
	if (Companion.Revision != Creature.GetOrderRevision())
	{
		Companion.Revision = Creature.GetOrderRevision();
		const UPangeaCompanionSettings& Settings = *GetDefault<UPangeaCompanionSettings>();
		// ACF drops targets much closer than an order reaches. At the stable a predator far away is no reason to run out of the gate,
		// and behind the closed fence none is.
		const float GuardDistance = Creature.IsSheltered() ? 0.0f : Settings.StableGuardDistance;
		AIController->SetLoseTargetDistance(Creature.IsAtStable() && !bWorking ? GuardDistance : Settings.CatchUpDistance);
		PangeaCompanionOrders::Execute(*AIController, bWorking || Creature.IsAtStable() ? EPangeaCompanionOrder::GoThere : Creature.GetCompanionOrder());
	}

	if (Creature.IsAtStable() && !bWorking)
	{
		KeepAtStable(Companion, *AIController);
		return;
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

	if (FVector::DistSquared(Creature.GetActorLocation(), Leader->GetActorLocation()) > FMath::Square(GetDefault<UPangeaCompanionSettings>()->CatchUpDistance))
	{
		AIController->SetTarget(nullptr);
		AIController->TeleportNearLead();
	}

	StepApart(Creature);
}

void UPangeaCompanionCommandComponent::StepApart(APDDinosaurBase& Creature) const
{
	for (const FCompanion& Companion : Companions)
	{
		const APDDinosaurBase* const Other = Companion.Creature.Get();
		if (Other == nullptr || Other == &Creature || !Other->IsAlive())
		{
			continue;
		}

		const double Touching = Creature.GetSimpleCollisionRadius() + Other->GetSimpleCollisionRadius();
		if (FVector::Dist(Creature.GetActorLocation(), Other->GetActorLocation()) < 0.5 * Touching)
		{
			const float Room = 300.0f;
			Creature.PlaceAt(Creature.GetActorLocation(), Touching + Room);
			return;
		}
	}
}

TArray<APDDinosaurBase*> UPangeaCompanionCommandComponent::GetCompanions() const
{
	TArray<APDDinosaurBase*> Result;
	for (const FCompanion& Companion : Companions)
	{
		APDDinosaurBase* const Creature = Companion.Creature.Get();
		if (Creature != nullptr && Creature->IsAlive() && !Creature->IsAtStable())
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

	if (Creature->IsPacked())
	{
		return NSLOCTEXT("PangeaCompanions", "Packed", "Down. Rest at the camp");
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

	if (Creature->IsAtStable())
	{
		return NSLOCTEXT("PangeaCompanions", "AtStable", "At the stable");
	}

	if (Creature->GetAffection() < GetDefault<UPangeaCompanionSettings>()->ObeyAffection)
	{
		return NSLOCTEXT("PangeaCompanions", "Sulking", "Sulking");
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
			: FVector::DistSquared(Creature->GetActorLocation(), Leader->GetActorLocation()) <= FMath::Square(GetDefault<UPangeaCompanionSettings>()->CommandRange);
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

	const float ObeyAffection = GetDefault<UPangeaCompanionSettings>()->ObeyAffection;
	const auto Refuses = [ObeyAffection](const APDDinosaurBase* Creature) { return Creature->GetAffection() < ObeyAffection; };
	if (Order != EPangeaCompanionOrder::Follow && Recipients.RemoveAll(Refuses) > 0)
	{
		Notify(NSLOCTEXT("PangeaCompanions", "Refuses", "A companion refuses. Pet it or spend time with it."));
		if (Recipients.IsEmpty())
		{
			return 0;
		}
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
		const float Spacing = Recipients.Num() > 1 ? GetDefault<UPangeaCompanionSettings>()->SpacingAtPlace : 0.0f;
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

	const float PointingRange = GetDefault<UPangeaCompanionSettings>()->PointingRange;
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
	const UPangeaCompanionSettings* const Settings = GetDefault<UPangeaCompanionSettings>();
	double BestCosine = FMath::Cos(FMath::DegreesToRadians(Settings->PointingAngle));
	for (AACFCharacter* const Character : TActorRange<AACFCharacter>(GetWorld()))
	{
		const FVector ToCharacter = Character->GetActorLocation() - ViewLocation;
		const double Cosine = ToCharacter.GetSafeNormal() | ViewDirection;
		if (Character == Leader || !Character->IsAlive() || Cosine <= BestCosine || ToCharacter.SizeSquared() > FMath::Square(Settings->PointingRange))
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
			&& FVector::DistSquared(Creature->GetActorLocation(), Leader->GetActorLocation()) <= FMath::Square(GetDefault<UPangeaCompanionSettings>()->CommandRange))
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
		Notify(Packed.IsEmpty() ? NSLOCTEXT("PangeaCompanions", "None", "You have no companions yet. Tame a creature first.")
								: NSLOCTEXT("PangeaCompanions", "AllDown", "Your companions are down. Rest at the camp to revive them."));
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
