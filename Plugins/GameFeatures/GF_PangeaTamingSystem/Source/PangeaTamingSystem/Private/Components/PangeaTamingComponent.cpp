// Fill out your copyright notice in the Description page of Project Settings.

#include "Components/PangeaTamingComponent.h"

#include "AbilitySystemBlueprintLibrary.h"
#include "AIController.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "BrainComponent.h"
#include "CommonActivatableWidget.h"
#include "Engine/GameInstance.h"

#include "Actors/ACFCharacter.h"
#include "ANSUIPlayerSubsystem.h"
#include "ARSLevelingComponent.h"
#include "Components/ACFInteractionComponent.h"
#include "Components/ACFInventoryComponent.h"
#include "Components/ACFTeamComponent.h"
#include "DataAssets/TameSpeciesConfig.h"
#include "Definitions/PangeaCreatureDefinition.h"
#include "Definitions/PangeaTamingFragment.h"
#include "Game/ACFFunctionLibrary.h"
#include "Game/ACFPlayerController.h"
#include "Interfaces/PDDefinitionProviderInterface.h"
#include "Progression/PangeaProgressionLibrary.h"
#include "UI/TamingWidget.h"

UPangeaTamingComponent::UPangeaTamingComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UPangeaTamingComponent::BeginPlay()
{
	Super::BeginPlay();

	ResolveConfigFromDefinition();
	ResolveConfigFromOwnerClass();

	OnTameStateChanged.AddUniqueDynamic(this, &UPangeaTamingComponent::HandleTameStateChanged);
	InitializeStartupTameState();
}

void UPangeaTamingComponent::ResolveConfigFromDefinition()
{
	if (TameSpeciesConfig != nullptr)
	{
		return;
	}

	AActor* const Owner = GetOwner();
	if (Owner == nullptr || !Owner->GetClass()->ImplementsInterface(UPDDefinitionProviderInterface::StaticClass()))
	{
		return;
	}

	UPangeaCreatureDefinition* const Definition = IPDDefinitionProviderInterface::Execute_GetCreatureDefinition(Owner);
	if (Definition == nullptr)
	{
		return;
	}

	if (const UPangeaTamingFragment* TamingFragment = Definition->GetFragment<UPangeaTamingFragment>())
	{
		TameSpeciesConfig = TamingFragment->TameSpeciesConfig;
	}
}

void UPangeaTamingComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ClearTameTags();

	if (UTamingWidget* Widget = Cast<UTamingWidget>(ActiveMinigameWidget))
	{
		Widget->OnResult.RemoveDynamic(this, &UPangeaTamingComponent::OnMinigameResult);

		if (GetWorld() != nullptr && GetWorld()->GetGameInstance() != nullptr)
		{
			if (UANSUIPlayerSubsystem* UI = GetWorld()->GetGameInstance()->GetSubsystem<UANSUIPlayerSubsystem>())
			{
				UI->RemoveInGameWidget(Widget, false, false);
			}
		}
	}

	ActiveMinigameWidget = nullptr;
	Super::EndPlay(EndPlayReason);
}

void UPangeaTamingComponent::ResolveConfigFromOwnerClass()
{
	if (TameSpeciesConfig != nullptr || OwnerClassConfigMap.IsEmpty())
	{
		return;
	}

	AActor* const Owner = GetOwner();
	if (Owner == nullptr)
	{
		return;
	}

	for (UClass* CurrentClass = Owner->GetClass(); CurrentClass != nullptr && CurrentClass != AActor::StaticClass();
		CurrentClass = CurrentClass->GetSuperClass())
	{
		for (const TPair<TSoftClassPtr<AActor>, TObjectPtr<UTameSpeciesConfig>>& Entry : OwnerClassConfigMap)
		{
			UClass* const MappedClass = Entry.Key.LoadSynchronous();
			if (MappedClass == CurrentClass && Entry.Value != nullptr)
			{
				TameSpeciesConfig = Entry.Value;
				return;
			}
		}
	}
}

// ------------------------------------------------------------
// --------------------- PREREQUISITES ------------------------
// ------------------------------------------------------------

bool UPangeaTamingComponent::HasRequiredStats(AActor* Instigator, FText& OutReason) const
{
	if (TameSpeciesConfig == nullptr || TameSpeciesConfig->StatRequirements.IsEmpty())
	{
		return true;
	}

	const UAbilitySystemComponent* const ASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Instigator);
	if (ASC == nullptr)
	{
		return false;
	}

	for (const FTameStatRequirement& Req : TameSpeciesConfig->StatRequirements)
	{
		if (!Req.Attribute.IsValid())
		{
			continue;
		}

		const float Value = ASC->GetNumericAttribute(Req.Attribute);
		if (Value < Req.MinValue)
		{
			const FString Label = Req.DisplayTag.IsValid() ? Req.DisplayTag.ToString() : Req.Attribute.GetName();
			UE_LOG(LogTemp, Warning, TEXT("[Taming] Stat check failed %s: %.2f < %.2f"), *Label, Value, Req.MinValue);
			OutReason = FText::Format(NSLOCTEXT("PangeaTaming", "NeedsStat", "You need {0} {1} to tame this creature"),
				FText::FromString(FName::NameToDisplayString(Req.Attribute.GetName(), false)),
				FText::AsNumber(FMath::CeilToInt(Req.MinValue)));

			return false;
		}
	}

	return true;
}

bool UPangeaTamingComponent::HasRequiredItem(AActor* Instigator) const
{
	if (!IsValid(Instigator))
	{
		return false;
	}

	if (TameSpeciesConfig == nullptr || !TameSpeciesConfig->RequiredTamingItem)
	{
		return true;
	}

	const UACFInventoryComponent* const Inventory = Instigator->FindComponentByClass<UACFInventoryComponent>();
	return Inventory != nullptr && Inventory->HasAnyItemOfType(TameSpeciesConfig->RequiredTamingItem)
		&& Inventory->GetTotalCountOfItemsByClass(TameSpeciesConfig->RequiredTamingItem) >= TameSpeciesConfig->RequiredItemCount;
}

bool UPangeaTamingComponent::CheckTamePrerequisites(AActor* Instigator, FText& OutReason) const
{
	if (!IsValid(Instigator) || !CanBeTamed() || TamedState == ETameState::Tamed)
	{
		return false;
	}

	const UAbilitySystemComponent* const ASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Instigator);
	if (ASC != nullptr && TameSpeciesConfig->FailTag.IsValid() && ASC->HasMatchingGameplayTag(TameSpeciesConfig->FailTag))
	{
		OutReason = NSLOCTEXT("PangeaTaming", "TooSoon", "It does not trust you yet. Give it a moment.");
		return false;
	}

	if (!HasRequiredItem(Instigator))
	{
		OutReason = FText::Format(NSLOCTEXT("PangeaTaming", "NeedsItem", "You need {0} x{1} to tame this creature"),
			TameSpeciesConfig->RequiredTamingItem->GetDefaultObject<UACFItem>()->GetItemName(),
			FText::AsNumber(TameSpeciesConfig->RequiredItemCount));
		return false;
	}

	if (!HasRequiredStats(Instigator, OutReason))
	{
		return false;
	}

	if (TameSpeciesConfig->FeedingsToTame > 0)
	{
		const ACharacter* const Character = Cast<ACharacter>(Instigator);
		if (Character != nullptr && !Character->bIsCrouched)
		{
			OutReason = NSLOCTEXT("PangeaTaming", "Crouch", "It is wary of you. Approach it crouched.");
			return false;
		}

		if (GetWorld()->GetTimeSeconds() < NextFeedingTime)
		{
			OutReason = NSLOCTEXT("PangeaTaming", "StillEating", "It is still eating");
			return false;
		}
	}

	return true;
}

// ------------------------------------------------------------
// --------------------- INITIALIZATION -----------------------
// ------------------------------------------------------------

void UPangeaTamingComponent::InitializeStartupTameState()
{
	if (TameSpeciesConfig == nullptr)
	{
		return;
	}

	if (TamedState == ETameState::Wild || TamedState == ETameState::Hostile || TamedState == ETameState::Tamed)
	{
		ClearStateTags();
		ApplyStateTags();
		OnTameStateChanged.Broadcast(TamedState);
	}
}

void UPangeaTamingComponent::InitializeWild()
{
	if (TameSpeciesConfig == nullptr)
	{
		return;
	}

	ClearStateTags();
	TamedState = ETameState::Wild;
	ApplyStateTags();
	ChangeTeam(TameSpeciesConfig->WildTeamTag);
	OnTameStateChanged.Broadcast(TamedState);
}

void UPangeaTamingComponent::InitializeHostile()
{
	if (TameSpeciesConfig == nullptr)
	{
		return;
	}

	ClearStateTags();
	TamedState = ETameState::Hostile;
	ApplyStateTags();
	ChangeTeam(TameSpeciesConfig->HostileTeamTag);
	OnTameStateChanged.Broadcast(TamedState);
}

// ------------------------------------------------------------
// --------------------- TAME ATTEMPT -------------------------
// ------------------------------------------------------------

void UPangeaTamingComponent::StartTameAttempt(AActor* Instigator)
{
	FText BlockReason;
	if (!CheckTamePrerequisites(Instigator, BlockReason) || IsValid(ActiveMinigameWidget))
	{
		UPangeaProgressionLibrary::ShowNotification(Instigator, BlockReason);
		return;
	}

	if (TameSpeciesConfig->FeedingsToTame > 0)
	{
		// The tamer already crouches with the food in hand; the tame action would make them stand up.
		StartMinigame(Instigator, GetOwner(), TameSpeciesConfig->TameDuration);
		return;
	}

	if (const UAbilitySystemComponent* ASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Instigator))
	{
		if (TameSpeciesConfig->InProgressTag.IsValid() && ASC->HasMatchingGameplayTag(TameSpeciesConfig->InProgressTag))
		{
			return;
		}
	}

	CachedInstigator = Instigator;

	if (AACFCharacter* Character = Cast<AACFCharacter>(Instigator))
	{
		if (TameSpeciesConfig->TameAbilityTag.IsValid())
		{
			Character->TriggerAction(TameSpeciesConfig->TameAbilityTag, EActionPriority::EHigh, false);
		}
	}
}

void UPangeaTamingComponent::AcceptFeeding()
{
	NextFeedingTime = GetWorld()->GetTimeSeconds() + TameSpeciesConfig->FeedingInterval;
	ConsumeTameItems();
	UPangeaProgressionLibrary::ShowNotification(CachedInstigator.Get(),
		FText::Format(NSLOCTEXT("PangeaTaming", "Fed", "It eats from your hand ({0}/{1})"),
			FText::AsNumber(FeedingsDone),
			FText::AsNumber(TameSpeciesConfig->FeedingsToTame)));
}

// ------------------------------------------------------------
// --------------------- TAME RESULTS -------------------------
// ------------------------------------------------------------

void UPangeaTamingComponent::OnTameResolved(bool bSuccess, ETamedRole DesiredRole)
{
	if (TameSpeciesConfig == nullptr || TamedState == ETameState::Tamed)
	{
		return;
	}

	// Recheck the item at completion; it may have been spent during the minigame.
	bSuccess = bSuccess && CachedInstigator.IsValid() && HasRequiredItem(CachedInstigator.Get());

	ClearTameTags();

	if (!bSuccess)
	{
		TransitionToFailedState(CachedInstigator.Get());
		return;
	}

	++FeedingsDone;
	if (FeedingsDone < TameSpeciesConfig->FeedingsToTame)
	{
		AcceptFeeding();
		return;
	}

	// A successful tame consumes the last portion itself.
	TransitionToTamedState(DesiredRole);
}

void UPangeaTamingComponent::TransitionToTamedState(ETamedRole DesiredRole)
{
	if (TameSpeciesConfig == nullptr)
	{
		return;
	}

	// --- Update tame state ---
	ClearStateTags();
	TamedState = ETameState::Tamed;
	ApplyStateTags();
	ChangeTeam(TameSpeciesConfig->TamedTeamTag);

	// --- Determine and apply final role ---
	const ETamedRole FinalRole = DetermineFinalRole(DesiredRole);
	SetTamedRole(FinalRole);

	// --- Apply abilities, items, and effects ---
	GrantTamedAbilities();
	ApplyTameSuccessEffects();
	ConsumeTameItems();
	UPangeaProgressionLibrary::AwardExperience(
		CachedInstigator.Get(), TameSpeciesConfig->TameExperience, NSLOCTEXT("PangeaTaming", "Tamed", "Creature tamed"));

	// --- Broadcast event ---
	OnTameStateChanged.Broadcast(TamedState);

	const TCHAR* RoleName = TEXT("Unknown");

	if (FinalRole == ETamedRole::Mount)
	{
		RoleName = TEXT("Mount");
	}
	else if (FinalRole == ETamedRole::Companion)
	{
		RoleName = TEXT("Companion");
	}

	UE_LOG(LogTemp, Log, TEXT("[TamingComponent] %s transitioned to Tamed (Role: %s)"), *GetNameSafe(GetOwner()), RoleName);
}

void UPangeaTamingComponent::TransitionToFailedState(AActor* Instigator)
{
	if (TameSpeciesConfig == nullptr || Instigator == nullptr)
	{
		return;
	}

	AddTagToActor(Instigator, TameSpeciesConfig->FailTag);
	StartTameCooldown(Instigator);

	UPangeaProgressionLibrary::ShowNotification(Instigator,
		FeedingsDone > 0 ? NSLOCTEXT("PangeaTaming", "StartledFed", "You startled it, but it has not forgotten your food. Give it a moment.")
						 : NSLOCTEXT("PangeaTaming", "Startled", "You startled it. Give it a moment."));

	if (TameSpeciesConfig->bRunAwayOnFail && TameSpeciesConfig->RunawayActionTag.IsValid())
	{
		if (AACFCharacter* Dino = Cast<AACFCharacter>(GetOwner()))
		{
			Dino->TriggerAction(TameSpeciesConfig->RunawayActionTag, EActionPriority::EHigh, false);
		}
	}

	UE_LOG(LogTemp, Warning, TEXT("[TamingComponent] %s: Tame failed."), *GetNameSafe(GetOwner()));
}

void UPangeaTamingComponent::HandleTameStateChanged(ETameState NewState)
{
	const APawn* const Tamer = Cast<APawn>(CachedInstigator.Get());
	APlayerController* Controller = Tamer != nullptr ? Cast<APlayerController>(Tamer->GetController()) : nullptr;

	// Restoring an existing single-player save has no current taming instigator.
	if (Controller == nullptr && GetNetMode() == NM_Standalone)
	{
		Controller = UACFFunctionLibrary::GetLocalACFPlayerController(GetWorld());
	}

	// The player's UPangeaCompanionCommandComponent finds tamed creatures by itself. Do not add them to ACF's companion
	// group: that initializes the character from its profile again and resets its team, level and health.
	if (NewState == ETameState::Tamed && Controller != nullptr && GetOwner()->HasAuthority())
	{
		if (UARSLevelingComponent* Leveling = GetOwner()->FindComponentByClass<UARSLevelingComponent>())
		{
			Leveling->OnCharacterLevelUp.AddUniqueDynamic(this, &UPangeaTamingComponent::HandleLevelUp);
		}

		Controller->OnPossessedPawnChanged.AddUniqueDynamic(this, &UPangeaTamingComponent::HandleTamerPawnChanged);
		HandleTamerPawnChanged(nullptr, Controller->GetPawn());
	}

	// Do not forcibly register distant dinosaurs or steal another player's interaction.
	if (Controller != nullptr && Controller->GetPawn() != nullptr)
	{
		if (UACFInteractionComponent* Interaction = Controller->GetPawn()->FindComponentByClass<UACFInteractionComponent>())
		{
			// ACF keeps the old prompt while the best interactable stays the same actor, so "Tame" would remain on screen.
			if (Interaction->GetCurrentBestInteractableActor() == GetOwner())
			{
				Interaction->UnregisterInteractable(GetOwner());
				Interaction->RegisterInteractable(GetOwner());
			}
			else
			{
				Interaction->RefreshInteractions();
			}
		}
	}
}

void UPangeaTamingComponent::HandleTamerPawnChanged(APawn* OldPawn, APawn* NewPawn)
{
	// The tamer possesses a mount while riding. Listening to another creature could pass experience around in a circle.
	if (NewPawn == nullptr || NewPawn->FindComponentByClass<UPangeaTamingComponent>() != nullptr)
	{
		return;
	}

	if (UARSLevelingComponent* Leveling = NewPawn->FindComponentByClass<UARSLevelingComponent>())
	{
		Leveling->OnCurrentExpValueChanged.AddUniqueDynamic(this, &UPangeaTamingComponent::HandleTamerExperienceGained);
	}
}

void UPangeaTamingComponent::HandleTamerExperienceGained(int32 CurrentExperience, int32 Gained)
{
	const AACFCharacter* const Creature = Cast<AACFCharacter>(GetOwner());
	const APlayerController* const Controller = UACFFunctionLibrary::GetLocalACFPlayerController(GetWorld());
	const APawn* const Tamer = Controller != nullptr ? Controller->GetPawn() : nullptr;
	UARSLevelingComponent* const Leveling = GetOwner()->FindComponentByClass<UARSLevelingComponent>();
	if (Creature == nullptr || !Creature->IsAlive() || Tamer == nullptr || Leveling == nullptr)
	{
		return;
	}

	if (FVector::DistSquared(Creature->GetActorLocation(), Tamer->GetActorLocation()) <= FMath::Square(SharedExperienceRadius))
	{
		Leveling->AddExp(Gained);
	}
}

void UPangeaTamingComponent::HandleLevelUp(int32 NewLevel)
{
	const AACFCharacter* const Creature = Cast<AACFCharacter>(GetOwner());
	if (Creature != nullptr)
	{
		UPangeaProgressionLibrary::ShowNotification(UACFFunctionLibrary::GetLocalACFPlayerController(GetWorld()),
			FText::Format(NSLOCTEXT("PangeaTaming", "LevelUp", "{0} reached level {1}"), Creature->GetCharacterName(), FText::AsNumber(NewLevel)));
	}
}

void UPangeaTamingComponent::HandleLoadedActor()
{
	ResolveConfigFromDefinition();
	ResolveConfigFromOwnerClass();

	if (GetTameState() == ETameState::Tamed)
	{
		// Restoration is not a second tame: never consume items or stack success effects.
		ClearStateTags();
		ApplyStateTags();

		if (TameSpeciesConfig != nullptr)
		{
			ChangeTeam(TameSpeciesConfig->TamedTeamTag);
		}

		SetTamedRole(GetTamedRole());
		GrantTamedAbilities();
		OnTameStateChanged.Broadcast(TamedState);
	}
	else
	{
		InitializeStartupTameState();
	}
}

// ------------------------------------------------------------
// --------------------- COOLDOWN -----------------------------
// ------------------------------------------------------------

void UPangeaTamingComponent::StartTameCooldown(AActor* Instigator)
{
	if (TameSpeciesConfig == nullptr || Instigator == nullptr)
	{
		return;
	}

	const float Cooldown = FMath::Max(0.1f, TameSpeciesConfig->RetryTameCooldown);
	const FGameplayTag FailTag = TameSpeciesConfig->FailTag;

	// The tag belongs to the instigator; its cleanup must survive this dinosaur's despawn.
	if (UWorld* World = GetWorld())
	{
		FTimerHandle Handle;
		const TWeakObjectPtr<AActor> WeakInstigator(Instigator);
		World->GetTimerManager().SetTimer(Handle,
			FTimerDelegate::CreateWeakLambda(Instigator,
				[WeakInstigator, FailTag]()
		{
			if (AActor* Actor = WeakInstigator.Get())
			{
				FGameplayTagContainer Tags;

				if (FailTag.IsValid())
				{
					Tags.AddTag(FailTag);
				}

				UAbilitySystemBlueprintLibrary::RemoveLooseGameplayTags(Actor, Tags);
			}
		}),
			Cooldown,
			false);
	}
}

// ------------------------------------------------------------
// --------------------- MINIGAME -----------------------------
// ------------------------------------------------------------

void UPangeaTamingComponent::StartMinigame(AActor* Instigator, AActor* Target, float Duration)
{
	FText BlockReason;
	if (Target != GetOwner() || !CheckTamePrerequisites(Instigator, BlockReason) || IsValid(ActiveMinigameWidget))
	{
		return;
	}

	CachedInstigator = Instigator;
	APawn* const Pawn = Cast<APawn>(Instigator);
	APlayerController* const PC = Pawn != nullptr ? Cast<APlayerController>(Pawn->GetController()) : nullptr;

	if (PC == nullptr || !PC->IsLocalController() || PC->GetLocalPlayer() == nullptr)
	{
		UE_LOG(LogTemp, Warning, TEXT("[TamingComponent] No valid PlayerController for CreateWidget."));
		ClearTameTags();

		return;
	}

	UANSUIPlayerSubsystem* const UI = PC->GetGameInstance()->GetSubsystem<UANSUIPlayerSubsystem>();
	UCommonActivatableWidget* const Page = UI != nullptr ? UI->SpawnWidgetByTag(FGameplayTag::RequestGameplayTag(TEXT("UI.Widget.Pangea.Taming"))) : nullptr;
	if (UTamingWidget* Widget = Cast<UTamingWidget>(Page))
	{
		FPangeaTamingRound Round;
		Round.HitsNeeded = TameSpeciesConfig->HitsToCalm;
		Round.MissesAllowed = TameSpeciesConfig->MistakesAllowed;
		Round.ZoneSize = TameSpeciesConfig->CalmZoneSize;
		Round.MarkerSpeed = TameSpeciesConfig->MarkerSpeed;

		Widget->OnResult.AddDynamic(this, &UPangeaTamingComponent::OnMinigameResult);
		ActiveMinigameWidget = Widget;
		SetHoldingStill(true);
		Widget->StartRound(Round,
			Duration,
			TameSpeciesConfig->FeedingsToTame > 0
				? FText::Format(NSLOCTEXT("PangeaTaming", "FeedingTitle", "Feeding {0} of {1}"),
					  FText::AsNumber(FeedingsDone + 1),
					  FText::AsNumber(TameSpeciesConfig->FeedingsToTame))
				: NSLOCTEXT("PangeaTaming", "CalmingTitle", "Calm the creature"));
		UE_LOG(LogTemp, Log, TEXT("[TamingComponent] Minigame started for %s"), *GetNameSafe(Target));
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("[TamingComponent] Failed to create TamingWidget instance."));
		ClearTameTags();
	}
}

void UPangeaTamingComponent::OnMinigameResult(bool bSuccess)
{
	if (ActiveMinigameWidget == nullptr)
	{
		return;
	}

	SetHoldingStill(false);

	// Release our reference before deactivation so cancellation cannot re-enter.
	UTamingWidget* const Widget = Cast<UTamingWidget>(ActiveMinigameWidget);
	ActiveMinigameWidget = nullptr;

	if (Widget != nullptr)
	{
		Widget->OnResult.RemoveDynamic(this, &UPangeaTamingComponent::OnMinigameResult);

		if (UANSUIPlayerSubsystem* UI = GetWorld()->GetGameInstance()->GetSubsystem<UANSUIPlayerSubsystem>())
		{
			UI->RemoveInGameWidget(Widget, false, false);
		}
	}

	if (bSuccess)
	{
		UE_LOG(LogTemp, Log, TEXT("[TamingComponent] Minigame succeeded for %s"), *GetNameSafe(GetOwner()));
		OnTameResolved(true, TamedRole);
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("[TamingComponent] Minigame failed for %s"), *GetNameSafe(GetOwner()));
		OnTameResolved(false, TamedRole);
	}
}

void UPangeaTamingComponent::SetHoldingStill(const bool bHoldStill) const
{
	const APawn* const Creature = Cast<APawn>(GetOwner());
	AAIController* const AIController = Creature != nullptr ? Cast<AAIController>(Creature->GetController()) : nullptr;
	UBrainComponent* const Brain = AIController != nullptr ? AIController->GetBrainComponent() : nullptr;
	if (Brain == nullptr)
	{
		return;
	}

	const FString Reason(TEXT("Taming minigame"));
	if (bHoldStill)
	{
		AIController->StopMovement();
		Brain->PauseLogic(Reason);
	}
	else
	{
		Brain->ResumeLogic(Reason);
	}
}

// ------------------------------------------------------------
// --------------------- STATE & ROLE -------------------------
// ------------------------------------------------------------

void UPangeaTamingComponent::SetTamedRole(ETamedRole NewRole)
{
	if (TameSpeciesConfig == nullptr)
	{
		return;
	}

	if (NewRole != ETamedRole::None)
	{
		NewRole = DetermineFinalRole(NewRole);
	}

	TamedRole = NewRole;
	ApplyRoleTag(NewRole);
	OnTameRoleSelected.Broadcast(TamedRole);

	if (APawn* Pawn = Cast<APawn>(GetOwner()))
	{
		switch (NewRole)
		{
			case ETamedRole::Mount:
				if (TameSpeciesConfig->TamedMountAIController)
				{
					SwitchAIController(TameSpeciesConfig->TamedMountAIController);
				}
				break;

			case ETamedRole::Companion:
				if (TameSpeciesConfig->TamedCompanionAIController)
				{
					SwitchAIController(TameSpeciesConfig->TamedCompanionAIController);
				}
				break;

			default:
				ClearRoleTags();
				break;
		}
	}
}

bool UPangeaTamingComponent::CanBeTamed() const
{
	return TameSpeciesConfig != nullptr && (TameSpeciesConfig->bCanBeMount || TameSpeciesConfig->bCanBeCompanion);
}

ETamedRole UPangeaTamingComponent::DetermineFinalRole(ETamedRole DesiredRole) const
{
	if (TameSpeciesConfig == nullptr)
	{
		return ETamedRole::None;
	}

	if ((DesiredRole == ETamedRole::Mount && TameSpeciesConfig->bCanBeMount) || (DesiredRole == ETamedRole::Companion && TameSpeciesConfig->bCanBeCompanion))
	{
		return DesiredRole;
	}

	if (TameSpeciesConfig->bCanBeMount && !TameSpeciesConfig->bCanBeCompanion)
	{
		return ETamedRole::Mount;
	}

	if (!TameSpeciesConfig->bCanBeMount && TameSpeciesConfig->bCanBeCompanion)
	{
		return ETamedRole::Companion;
	}

	if (TameSpeciesConfig->bCanBeMount && TameSpeciesConfig->bCanBeCompanion)
	{
		return ETamedRole::Mount; // default fallback
	}

	return ETamedRole::None;
}

// ------------------------------------------------------------
// --------------------- TAG MANAGEMENT -----------------------
// ------------------------------------------------------------

void UPangeaTamingComponent::ClearStateTags()
{
	if (TameSpeciesConfig == nullptr)
	{
		return;
	}

	RemoveTagFromActor(GetOwner(), TameSpeciesConfig->WildStateTag);
	RemoveTagFromActor(GetOwner(), TameSpeciesConfig->HostileStateTag);
	RemoveTagFromActor(GetOwner(), TameSpeciesConfig->TamedStateTag);
}

void UPangeaTamingComponent::ClearRoleTags()
{
	if (TameSpeciesConfig == nullptr)
	{
		return;
	}

	RemoveTagFromActor(GetOwner(), TameSpeciesConfig->MountRoleTag);
	RemoveTagFromActor(GetOwner(), TameSpeciesConfig->CompanionRoleTag);
}

void UPangeaTamingComponent::ClearTameTags()
{
	if (TameSpeciesConfig == nullptr)
	{
		return;
	}

	RemoveTagFromActor(CachedInstigator.Get(), TameSpeciesConfig->InProgressTag);
	RemoveTagFromActor(GetOwner(), TameSpeciesConfig->InProgressTag);
}

void UPangeaTamingComponent::ApplyStateTags()
{
	if (TameSpeciesConfig == nullptr)
	{
		return;
	}

	switch (TamedState)
	{
		case ETameState::Wild:
			AddTagToActor(GetOwner(), TameSpeciesConfig->WildStateTag);
			break;
		case ETameState::Hostile:
			AddTagToActor(GetOwner(), TameSpeciesConfig->HostileStateTag);
			break;
		case ETameState::Tamed:
			AddTagToActor(GetOwner(), TameSpeciesConfig->TamedStateTag);
			break;
		default:
			break;
	}
}

void UPangeaTamingComponent::ApplyRoleTag(ETamedRole Role)
{
	if (TameSpeciesConfig == nullptr)
	{
		return;
	}

	ClearRoleTags();

	if (Role == ETamedRole::Mount)
	{
		AddTagToActor(GetOwner(), TameSpeciesConfig->MountRoleTag);
	}
	else if (Role == ETamedRole::Companion)
	{
		AddTagToActor(GetOwner(), TameSpeciesConfig->CompanionRoleTag);
	}
}

// ------------------------------------------------------------
// --------------------- EFFECTS & ITEMS ----------------------
// ------------------------------------------------------------

void UPangeaTamingComponent::ApplyTameSuccessEffects() const
{
	if (UAbilitySystemComponent* ASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(GetOwner()))
	{
		for (const TSubclassOf<UGameplayEffect>& GEClass : TameSpeciesConfig->EffectsOnTameSuccess)
		{
			if (GEClass)
			{
				ASC->ApplyGameplayEffectToSelf(GEClass->GetDefaultObject<UGameplayEffect>(), 1.f, ASC->MakeEffectContext());
			}
		}
	}
}

void UPangeaTamingComponent::ConsumeTameItems() const
{
	if (TameSpeciesConfig == nullptr || !CachedInstigator.IsValid() || !TameSpeciesConfig->RequiredTamingItem || TameSpeciesConfig->RequiredItemCount <= 0)
	{
		return;
	}

	if (UACFInventoryComponent* Inv = CachedInstigator->FindComponentByClass<UACFInventoryComponent>())
	{
		// ACF inventory entries are GUID-identified. A class-only temporary item cannot be removed.
		Inv->ConsumeItems({ FBaseItem(TameSpeciesConfig->RequiredTamingItem, TameSpeciesConfig->RequiredItemCount) });
	}
}

// ------------------------------------------------------------
// --------------------- UTILITIES ----------------------------
// ------------------------------------------------------------

void UPangeaTamingComponent::ChangeTeam(const FGameplayTag& TeamTag)
{
	if (UACFTeamComponent* TeamComp = GetOwner()->FindComponentByClass<UACFTeamComponent>())
	{
		if (TeamTag.IsValid())
		{
			TeamComp->SetTeam(TeamTag);

			// Persist the selected team for SaveGame
			//ChangedTeam = TeamTag;
		}
	}
}

void UPangeaTamingComponent::GrantTamedAbilities() const
{
	if (TameSpeciesConfig == nullptr)
	{
		return;
	}

	if (UAbilitySystemComponent* ASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(GetOwner()))
	{
		for (const TSubclassOf<UGameplayAbility>& Ability : TameSpeciesConfig->AbilitiesGrantedWhenTamed)
		{
			if (Ability && GetOwner()->HasAuthority() && ASC->FindAbilitySpecFromClass(Ability) == nullptr)
			{
				ASC->GiveAbility(FGameplayAbilitySpec(Ability, 1, INDEX_NONE));
			}
		}
	}
}

void UPangeaTamingComponent::SwitchAIController(TSubclassOf<AAIController> NewControllerClass)
{
	APawn* const Pawn = Cast<APawn>(GetOwner());
	if (Pawn == nullptr || !Pawn->HasAuthority() || !NewControllerClass)
	{
		return;
	}

	// ACF spawns this class when the player dismounts; without it a tamed mount would get its wild controller back.
	Pawn->AIControllerClass = NewControllerClass;

	// Never destroy a player's controller (including when a tamed mount is possessed).
	if (Pawn->GetController() != nullptr && (!Pawn->GetController()->IsA<AAIController>() || Pawn->GetController()->IsA(NewControllerClass)))
	{
		return;
	}

	if (AController* Old = Pawn->GetController())
	{
		Old->UnPossess();
		Old->Destroy();
	}

	if (AAIController* NewAIC = Pawn->GetWorld()->SpawnActor<AAIController>(NewControllerClass, Pawn->GetActorLocation(), Pawn->GetActorRotation()))
	{
		NewAIC->Possess(Pawn);

		//CurrentAIControllerClass = NewControllerClass;
	}
}
