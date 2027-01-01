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
#include "Actors/PangeaTamingStruggle.h"
#include "ANSUIPlayerSubsystem.h"
#include "ARSLevelingComponent.h"
#include "Attributes/PangeaAttributeSet.h"
#include "Components/ACFInteractionComponent.h"
#include "Components/ACFInventoryComponent.h"
#include "Components/ACFTeamComponent.h"
#include "Components/PangeaCompanionCommandComponent.h"
#include "Data/ACFCharacterInitializerComponent.h"
#include "Definitions/PangeaCreatureDefinition.h"
#include "Definitions/PangeaTamingFragment.h"
#include "Game/ACFFunctionLibrary.h"
#include "Game/ACFPlayerController.h"
#include "Interfaces/ACFInteractableInterface.h"
#include "Interfaces/PDDefinitionProviderInterface.h"
#include "Progression/PangeaProgressionLibrary.h"
#include "Progression/PangeaStatLibrary.h"
#include "Settings/PangeaCompanionSettings.h"
#include "UI/TamingWidget.h"

UPangeaTamingComponent::UPangeaTamingComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UPangeaTamingComponent::BeginPlay()
{
	Super::BeginPlay();

	ResolveTamingRules();

	// An ACF spawner can give the creature another definition after it was spawned.
	if (UACFCharacterInitializerComponent* const Initializer = GetOwner()->FindComponentByClass<UACFCharacterInitializerComponent>())
	{
		Initializer->OnInitializationCompleted.AddUniqueDynamic(this, &UPangeaTamingComponent::HandleCharacterInitialized);
	}

	OnTameStateChanged.AddUniqueDynamic(this, &UPangeaTamingComponent::HandleTameStateChanged);
	InitializeStartupTameState();
}

void UPangeaTamingComponent::ResolveTamingRules()
{
	const AActor* const Owner = GetOwner();
	if (Owner == nullptr || !Owner->GetClass()->ImplementsInterface(UPDDefinitionProviderInterface::StaticClass()))
	{
		return;
	}

	const UPangeaCreatureDefinition* const Definition = IPDDefinitionProviderInterface::Execute_GetCreatureDefinition(Owner);
	TamingRules = Definition != nullptr ? Definition->GetFragment<UPangeaTamingFragment>() : nullptr;
}

void UPangeaTamingComponent::HandleCharacterInitialized(UACFCharacterDataAsset* CharacterData)
{
	const UPangeaTamingFragment* const OldRules = TamingRules;

	// The state tags belong to the old rules, so they go first.
	ClearStateTags();
	ResolveTamingRules();
	ApplyStateTags();

	if (TamingRules != OldRules)
	{
		OnTameStateChanged.Broadcast(TamedState);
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

	if (IsValid(ActiveStruggle))
	{
		// Gives the tamer their movement and camera back.
		ActiveStruggle->OnFinished.RemoveAll(this);
		ActiveStruggle->Destroy();
	}

	ActiveStruggle = nullptr;
	Super::EndPlay(EndPlayReason);
}

// ------------------------------------------------------------
// --------------------- PREREQUISITES ------------------------
// ------------------------------------------------------------

bool UPangeaTamingComponent::HasRequiredStats(AActor* Instigator, FText& OutReason) const
{
	if (TamingRules == nullptr || TamingRules->StatRequirements.IsEmpty())
	{
		return true;
	}

	const UAbilitySystemComponent* const ASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Instigator);
	if (ASC == nullptr)
	{
		return false;
	}

	for (const FTameStatRequirement& Req : TamingRules->StatRequirements)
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

	if (TamingRules == nullptr || !TamingRules->RequiredTamingItem)
	{
		return true;
	}

	const UACFInventoryComponent* const Inventory = Instigator->FindComponentByClass<UACFInventoryComponent>();
	return Inventory != nullptr && Inventory->HasAnyItemOfType(TamingRules->RequiredTamingItem)
		&& Inventory->GetTotalCountOfItemsByClass(TamingRules->RequiredTamingItem) >= TamingRules->RequiredItemCount;
}

bool UPangeaTamingComponent::CheckTamePrerequisites(AActor* Instigator, FText& OutReason) const
{
	if (!IsValid(Instigator) || !CanBeTamed() || TamedState == ETameState::Tamed)
	{
		return false;
	}

	if (IsTooWild())
	{
		OutReason = NSLOCTEXT("PangeaTaming", "TooWild", "A grown one never trusts people. Steal an egg from a nest and raise it in the stable.");
		return false;
	}

	const UPangeaCompanionCommandComponent* const Commander = UPangeaCompanionCommandComponent::FindCommander(this);
	if (Commander != nullptr && !Commander->HasFreeCompanionSlot())
	{
		OutReason = NSLOCTEXT("PangeaTaming", "GroupFull", "You have no place for another companion. Leave one at the stable, or upgrade the stable.");
		return false;
	}

	// The creature itself knows whether it is hostile, in a fight or busy. Without a prompt there is no attempt either.
	APawn* const Tamer = Cast<APawn>(Instigator);
	if (Tamer != nullptr && GetOwner()->Implements<UACFInteractableInterface>() && !IACFInteractableInterface::Execute_CanBeInteracted(GetOwner(), Tamer))
	{
		OutReason = NSLOCTEXT("PangeaTaming", "Hostile", "It is too agitated to be tamed.");
		return false;
	}

	const UAbilitySystemComponent* const ASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Instigator);
	if (ASC != nullptr && TamingRules->FailTag.IsValid() && ASC->HasMatchingGameplayTag(TamingRules->FailTag))
	{
		OutReason = NSLOCTEXT("PangeaTaming", "TooSoon", "It does not trust you yet. Give it a moment.");
		return false;
	}

	if (!HasRequiredItem(Instigator))
	{
		OutReason = FText::Format(NSLOCTEXT("PangeaTaming", "NeedsItem", "You need {0} x{1} to tame this creature"),
			TamingRules->RequiredTamingItem->GetDefaultObject<UACFItem>()->GetItemName(),
			FText::AsNumber(TamingRules->RequiredItemCount));
		return false;
	}

	if (!HasRequiredStats(Instigator, OutReason))
	{
		return false;
	}

	if (TamingRules->FeedingsToTame > 0 || TamingRules->StruggleClass)
	{
		const ACharacter* const Character = Cast<ACharacter>(Instigator);
		if (Character != nullptr && !Character->bIsCrouched)
		{
			OutReason = NSLOCTEXT("PangeaTaming", "Crouch", "It is wary of you. Sneak up on it crouched, where it does not see you.");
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
	if (TamingRules == nullptr)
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
	if (TamingRules == nullptr)
	{
		return;
	}

	ClearStateTags();
	TamedState = ETameState::Wild;
	ApplyStateTags();
	ChangeTeam(TamingRules->WildTeamTag);
	OnTameStateChanged.Broadcast(TamedState);
}

void UPangeaTamingComponent::InitializeHostile()
{
	if (TamingRules == nullptr)
	{
		return;
	}

	ClearStateTags();
	TamedState = ETameState::Hostile;
	ApplyStateTags();
	ChangeTeam(TamingRules->HostileTeamTag);
	OnTameStateChanged.Broadcast(TamedState);
}

// ------------------------------------------------------------
// --------------------- TAME ATTEMPT -------------------------
// ------------------------------------------------------------

void UPangeaTamingComponent::StartTameAttempt(AActor* Instigator)
{
	FText BlockReason;
	if (!CheckTamePrerequisites(Instigator, BlockReason) || IsValid(ActiveMinigameWidget) || IsValid(ActiveStruggle))
	{
		UPangeaProgressionLibrary::ShowNotification(Instigator, BlockReason);
		return;
	}

	if (TamingRules->StruggleClass)
	{
		StartStruggle(Instigator);
		return;
	}

	if (TamingRules->FeedingsToTame > 0)
	{
		// The tamer already crouches with the food in hand; the tame action would make them stand up.
		StartMinigame(Instigator, GetOwner(), TamingRules->TameDuration);
		return;
	}

	if (const UAbilitySystemComponent* ASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Instigator))
	{
		if (TamingRules->InProgressTag.IsValid() && ASC->HasMatchingGameplayTag(TamingRules->InProgressTag))
		{
			return;
		}
	}

	CachedInstigator = Instigator;

	if (AACFCharacter* Character = Cast<AACFCharacter>(Instigator))
	{
		if (TamingRules->TameAbilityTag.IsValid())
		{
			Character->TriggerAction(TamingRules->TameAbilityTag, EActionPriority::EHigh, false);
		}
	}
}

void UPangeaTamingComponent::StartStruggle(AActor* Instigator)
{
	CachedInstigator = Instigator;

	APangeaTamingStruggle* const Scene = GetWorld()->SpawnActor<APangeaTamingStruggle>(TamingRules->StruggleClass);
	if (Scene == nullptr)
	{
		return;
	}

	SetHoldingStill(true);
	if (!Scene->Begin(Cast<AACFCharacter>(Instigator), Cast<AACFCharacter>(GetOwner())))
	{
		SetHoldingStill(false);
		Scene->Destroy();
		UPangeaProgressionLibrary::ShowNotification(Instigator, NSLOCTEXT("PangeaTaming", "NoRoom", "You cannot get a hold of it here"));
		return;
	}

	ActiveStruggle = Scene;
	Scene->OnHeld.AddUObject(this, &UPangeaTamingComponent::HandleStruggleHeld);
	Scene->OnFinished.AddUObject(this, &UPangeaTamingComponent::HandleStruggleFinished);
}

void UPangeaTamingComponent::HandleStruggleHeld()
{
	UTamingWidget* const Widget = OpenMinigamePage();
	if (Widget == nullptr)
	{
		ActiveStruggle->Release(false);
		return;
	}

	FPangeaStruggleRound Round;
	Round.PullsNeeded = TamingRules->HitsToCalm;
	Round.MissesAllowed = GetMistakesAllowed();
	Round.SecondsPerPull = TamingRules->SecondsPerPull * UPangeaStatLibrary::GetTamingEase(CachedInstigator.Get(), GetOwner());
	Widget->StartStruggle(Round, ActiveStruggle);
}

void UPangeaTamingComponent::HandleStruggleFinished(const bool bSuccess)
{
	ActiveStruggle = nullptr;

	// An interruption, for example a hit, ends the scene while the page is still open. The page then resolves the attempt.
	if (ActiveMinigameWidget != nullptr)
	{
		OnMinigameResult(false);
		return;
	}

	SetHoldingStill(false);
	OnTameResolved(bSuccess, TamedRole);
}

void UPangeaTamingComponent::AcceptFeeding()
{
	NextFeedingTime = GetWorld()->GetTimeSeconds() + TamingRules->FeedingInterval;
	ConsumeTameItems();
	UPangeaProgressionLibrary::ShowNotification(CachedInstigator.Get(),
		FText::Format(NSLOCTEXT("PangeaTaming", "Fed", "It eats from your hand ({0}/{1})"),
			FText::AsNumber(FeedingsDone),
			FText::AsNumber(TamingRules->FeedingsToTame)));
}

// ------------------------------------------------------------
// --------------------- TAME RESULTS -------------------------
// ------------------------------------------------------------

void UPangeaTamingComponent::OnTameResolved(bool bSuccess, ETamedRole DesiredRole)
{
	if (TamingRules == nullptr || TamedState == ETameState::Tamed)
	{
		return;
	}

	// Recheck the item at completion; it may have been spent during the minigame.
	bSuccess = bSuccess && CachedInstigator.IsValid() && HasRequiredItem(CachedInstigator.Get());

	ClearTameTags();

	if (!bSuccess)
	{
		TransitionToFailedState(CachedInstigator.Get());
		TameAttemptEnded.Broadcast(false);
		return;
	}

	++FeedingsDone;
	if (FeedingsDone < TamingRules->FeedingsToTame)
	{
		AcceptFeeding();
		return;
	}

	// A successful tame consumes the last portion itself.
	TransitionToTamedState(DesiredRole);
	TameAttemptEnded.Broadcast(true);
}

void UPangeaTamingComponent::BecomeTame(AActor* Tamer)
{
	if (!CanBeTamed() || TamedState == ETameState::Tamed)
	{
		return;
	}

	CachedInstigator = Tamer;
	EnterTamedState(TamedRole);
	OnTameStateChanged.Broadcast(TamedState);
}

void UPangeaTamingComponent::EnterTamedState(const ETamedRole DesiredRole)
{
	// --- Update tame state ---
	ClearStateTags();
	TamedState = ETameState::Tamed;
	ApplyStateTags();
	ChangeTeam(TamingRules->TamedTeamTag);

	// --- Determine and apply final role ---
	SetTamedRole(DetermineFinalRole(DesiredRole));

	// --- Apply abilities and effects ---
	GrantTamedAbilities();
	ApplyTameSuccessEffects();
}

void UPangeaTamingComponent::TransitionToTamedState(ETamedRole DesiredRole)
{
	if (TamingRules == nullptr)
	{
		return;
	}

	EnterTamedState(DesiredRole);
	ConsumeTameItems();
	UPangeaProgressionLibrary::AwardExperience(
		CachedInstigator.Get(), TamingRules->TameExperience, NSLOCTEXT("PangeaTaming", "Tamed", "Creature tamed"));

	// --- Broadcast event ---
	OnTameStateChanged.Broadcast(TamedState);

	const TCHAR* RoleName = TEXT("Unknown");

	if (TamedRole == ETamedRole::Mount)
	{
		RoleName = TEXT("Mount");
	}
	else if (TamedRole == ETamedRole::Companion)
	{
		RoleName = TEXT("Companion");
	}

	UE_LOG(LogTemp, Log, TEXT("[TamingComponent] %s transitioned to Tamed (Role: %s)"), *GetNameSafe(GetOwner()), RoleName);
}

void UPangeaTamingComponent::TransitionToFailedState(AActor* Instigator)
{
	if (TamingRules == nullptr || Instigator == nullptr)
	{
		return;
	}

	AddTagToActor(Instigator, TamingRules->FailTag);
	StartTameCooldown(Instigator);

	UPangeaProgressionLibrary::ShowNotification(Instigator,
		FeedingsDone > 0 ? NSLOCTEXT("PangeaTaming", "StartledFed", "You startled it, but it has not forgotten your food. Give it a moment.")
						 : NSLOCTEXT("PangeaTaming", "Startled", "You startled it. Give it a moment."));

	if (TamingRules->bRunAwayOnFail && TamingRules->RunawayActionTag.IsValid())
	{
		if (AACFCharacter* Dino = Cast<AACFCharacter>(GetOwner()))
		{
			Dino->TriggerAction(TamingRules->RunawayActionTag, EActionPriority::EHigh, false);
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

float UPangeaTamingComponent::GetAffection() const
{
	return Affection >= 0.0f ? Affection : GetDefault<UPangeaCompanionSettings>()->StartAffection;
}

void UPangeaTamingComponent::ChangeAffection(const float Amount)
{
	const float Highest = 100.0f;
	Affection = FMath::Clamp(GetAffection() + Amount, 0.0f, Highest);
}

void UPangeaTamingComponent::Pet(APawn* Petter)
{
	const AACFCharacter* const Creature = Cast<AACFCharacter>(GetOwner());
	if (Creature == nullptr || TamedState != ETameState::Tamed || !Creature->HasAuthority())
	{
		return;
	}

	const double Now = GetWorld()->GetTimeSeconds();
	if (Now < NextPettingTime)
	{
		UPangeaProgressionLibrary::ShowNotification(
			Petter, FText::Format(NSLOCTEXT("PangeaTaming", "PettedEnough", "{0} is content for now"), Creature->GetCharacterName()));
		return;
	}

	const UPangeaCompanionSettings* const Settings = GetDefault<UPangeaCompanionSettings>();
	NextPettingTime = Now + Settings->PettingPause;
	ChangeAffection(Settings->PettingAffection);
	UPangeaProgressionLibrary::ShowNotification(Petter,
		FText::Format(NSLOCTEXT("PangeaTaming", "Petted", "{0} likes that. Affection {1}"),
			Creature->GetCharacterName(),
			FText::AsNumber(FMath::RoundToInt32(GetAffection()))));
}

void UPangeaTamingComponent::HandleLoadedActor()
{
	ResolveTamingRules();

	if (GetTameState() == ETameState::Tamed)
	{
		// Restoration is not a second tame: never consume items or stack success effects.
		ClearStateTags();
		ApplyStateTags();

		if (TamingRules != nullptr)
		{
			ChangeTeam(TamingRules->TamedTeamTag);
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
	if (TamingRules == nullptr || Instigator == nullptr)
	{
		return;
	}

	const float Cooldown = FMath::Max(0.1f, TamingRules->RetryTameCooldown);
	const FGameplayTag FailTag = TamingRules->FailTag;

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
	if (UTamingWidget* const Widget = OpenMinigamePage())
	{
		FPangeaTamingRound Round;
		Round.HitsNeeded = TamingRules->HitsToCalm;
		Round.MissesAllowed = GetMistakesAllowed();
		const float WidestZone = 0.9f;
		Round.ZoneSize = FMath::Min(WidestZone, TamingRules->CalmZoneSize * UPangeaStatLibrary::GetTamingEase(Instigator, GetOwner()));
		Round.MarkerSpeed = TamingRules->MarkerSpeed;

		const int32 Bonus = Round.MissesAllowed - TamingRules->MistakesAllowed;
		if (Bonus > 0)
		{
			UPangeaProgressionLibrary::ShowNotification(Instigator,
				FText::Format(NSLOCTEXT("PangeaTaming", "LargeTamingBonus", "It feels at ease with you: +{0} mistake forgiven."), FText::AsNumber(Bonus)));
		}

		SetHoldingStill(true);
		Widget->StartRound(Round,
			Duration,
			TamingRules->FeedingsToTame > 0
				? FText::Format(NSLOCTEXT("PangeaTaming", "FeedingTitle", "Feeding {0} of {1}"),
					  FText::AsNumber(FeedingsDone + 1),
					  FText::AsNumber(TamingRules->FeedingsToTame))
				: NSLOCTEXT("PangeaTaming", "CalmingTitle", "Calm the creature"));
		UE_LOG(LogTemp, Log, TEXT("[TamingComponent] Minigame started for %s"), *GetNameSafe(Target));
	}
}

int32 UPangeaTamingComponent::GetMistakesAllowed() const
{
	const FGameplayAttribute LargeTaming = GetDefault<UPangeaAttributeSet>()->LargeTamingAttribute();
	return TamingRules->MistakesAllowed + (TamingRules->bLargeCreature ? UPangeaProgressionLibrary::GetBonus(CachedInstigator.Get(), LargeTaming) : 0);
}

UTamingWidget* UPangeaTamingComponent::OpenMinigamePage()
{
	const APawn* const Pawn = Cast<APawn>(CachedInstigator.Get());
	const APlayerController* const PC = Pawn != nullptr ? Cast<APlayerController>(Pawn->GetController()) : nullptr;

	if (PC == nullptr || !PC->IsLocalController() || PC->GetLocalPlayer() == nullptr)
	{
		UE_LOG(LogTemp, Warning, TEXT("[TamingComponent] No valid PlayerController for CreateWidget."));
		ClearTameTags();

		return nullptr;
	}

	UANSUIPlayerSubsystem* const UI = PC->GetGameInstance()->GetSubsystem<UANSUIPlayerSubsystem>();
	UCommonActivatableWidget* const Page = UI != nullptr ? UI->SpawnWidgetByTag(FGameplayTag::RequestGameplayTag(TEXT("UI.Widget.Pangea.Taming"))) : nullptr;
	UTamingWidget* const Widget = Cast<UTamingWidget>(Page);
	if (Widget == nullptr)
	{
		UE_LOG(LogTemp, Warning, TEXT("[TamingComponent] Failed to create TamingWidget instance."));
		ClearTameTags();

		return nullptr;
	}

	Widget->OnResult.AddDynamic(this, &UPangeaTamingComponent::OnMinigameResult);
	ActiveMinigameWidget = Widget;

	return Widget;
}

void UPangeaTamingComponent::OnMinigameResult(bool bSuccess)
{
	if (ActiveMinigameWidget == nullptr)
	{
		return;
	}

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

	if (IsValid(ActiveStruggle))
	{
		// The scene still shows how the struggle ends; HandleStruggleFinished resolves the attempt.
		ActiveStruggle->Release(bSuccess);
		return;
	}

	SetHoldingStill(false);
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
	if (TamingRules == nullptr)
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
				if (TamingRules->TamedMountAIController)
				{
					SwitchAIController(TamingRules->TamedMountAIController);
				}
				break;

			case ETamedRole::Companion:
				if (TamingRules->TamedCompanionAIController)
				{
					SwitchAIController(TamingRules->TamedCompanionAIController);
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
	return TamingRules != nullptr && (TamingRules->bCanBeMount || TamingRules->bCanBeCompanion);
}

bool UPangeaTamingComponent::IsTooWild() const
{
	return TamingRules != nullptr && TamingRules->bOnlyRaised && TamedState != ETameState::Tamed;
}

ETamedRole UPangeaTamingComponent::DetermineFinalRole(ETamedRole DesiredRole) const
{
	if (TamingRules == nullptr)
	{
		return ETamedRole::None;
	}

	if ((DesiredRole == ETamedRole::Mount && TamingRules->bCanBeMount) || (DesiredRole == ETamedRole::Companion && TamingRules->bCanBeCompanion))
	{
		return DesiredRole;
	}

	if (TamingRules->bCanBeMount && !TamingRules->bCanBeCompanion)
	{
		return ETamedRole::Mount;
	}

	if (!TamingRules->bCanBeMount && TamingRules->bCanBeCompanion)
	{
		return ETamedRole::Companion;
	}

	if (TamingRules->bCanBeMount && TamingRules->bCanBeCompanion)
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
	if (TamingRules == nullptr)
	{
		return;
	}

	RemoveTagFromActor(GetOwner(), TamingRules->WildStateTag);
	RemoveTagFromActor(GetOwner(), TamingRules->HostileStateTag);
	RemoveTagFromActor(GetOwner(), TamingRules->TamedStateTag);
}

void UPangeaTamingComponent::ClearRoleTags()
{
	if (TamingRules == nullptr)
	{
		return;
	}

	RemoveTagFromActor(GetOwner(), TamingRules->MountRoleTag);
	RemoveTagFromActor(GetOwner(), TamingRules->CompanionRoleTag);
}

void UPangeaTamingComponent::ClearTameTags()
{
	if (TamingRules == nullptr)
	{
		return;
	}

	RemoveTagFromActor(CachedInstigator.Get(), TamingRules->InProgressTag);
	RemoveTagFromActor(GetOwner(), TamingRules->InProgressTag);
}

void UPangeaTamingComponent::ApplyStateTags()
{
	if (TamingRules == nullptr)
	{
		return;
	}

	switch (TamedState)
	{
		case ETameState::Wild:
			AddTagToActor(GetOwner(), TamingRules->WildStateTag);
			break;
		case ETameState::Hostile:
			AddTagToActor(GetOwner(), TamingRules->HostileStateTag);
			break;
		case ETameState::Tamed:
			AddTagToActor(GetOwner(), TamingRules->TamedStateTag);
			break;
		default:
			break;
	}
}

void UPangeaTamingComponent::ApplyRoleTag(ETamedRole Role)
{
	if (TamingRules == nullptr)
	{
		return;
	}

	ClearRoleTags();

	if (Role == ETamedRole::Mount)
	{
		AddTagToActor(GetOwner(), TamingRules->MountRoleTag);
	}
	else if (Role == ETamedRole::Companion)
	{
		AddTagToActor(GetOwner(), TamingRules->CompanionRoleTag);
	}
}

// ------------------------------------------------------------
// --------------------- EFFECTS & ITEMS ----------------------
// ------------------------------------------------------------

void UPangeaTamingComponent::ApplyTameSuccessEffects() const
{
	if (UAbilitySystemComponent* ASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(GetOwner()))
	{
		for (const TSubclassOf<UGameplayEffect>& GEClass : TamingRules->EffectsOnTameSuccess)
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
	if (TamingRules == nullptr || !CachedInstigator.IsValid() || !TamingRules->RequiredTamingItem || TamingRules->RequiredItemCount <= 0)
	{
		return;
	}

	if (UACFInventoryComponent* Inv = CachedInstigator->FindComponentByClass<UACFInventoryComponent>())
	{
		// ACF inventory entries are GUID-identified. A class-only temporary item cannot be removed.
		Inv->ConsumeItems({ FBaseItem(TamingRules->RequiredTamingItem, TamingRules->RequiredItemCount) });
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
	if (TamingRules == nullptr)
	{
		return;
	}

	if (UAbilitySystemComponent* ASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(GetOwner()))
	{
		for (const TSubclassOf<UGameplayAbility>& Ability : TamingRules->AbilitiesGrantedWhenTamed)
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
