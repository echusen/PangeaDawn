// Copyright (C) Developed by Pask, Published by Dark Tower Interactive SRL 2024. All Rights Reserved.

#include "UI/PangeaBreedingStableWidget.h"

#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Components/WidgetSwitcher.h"
#include "Engine/GameInstance.h"

#include "Actors/PangeaEggActor.h"
#include "ANSNavPageWidget.h"
#include "ANSUIPlayerSubsystem.h"
#include "Components/PangeaBreedableComponent.h"
#include "Components/PangeaBreedingStableComponent.h"
#include "Helpers/PangeaBreedingLibrary.h"

UPangeaBreedingStableWidget::UPangeaBreedingStableWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SetIsFocusable(true);
}

void UPangeaBreedingStableWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (CreaturesTab != nullptr && BreedingTab != nullptr)
	{
		CreaturesTab->OnClicked.AddUniqueDynamic(this, &UPangeaBreedingStableWidget::ShowCreatures);
		BreedingTab->OnClicked.AddUniqueDynamic(this, &UPangeaBreedingStableWidget::ShowBreeding);
		ShowCreatures();
	}

	if (UANSNavPageWidget* Page = GetTypedOuter<UANSNavPageWidget>())
	{
		Page->OnDeactivated().RemoveAll(this);
		Page->OnDeactivated().AddWeakLambda(this,
			[this]()
		{
			if (IsValid(CurrentStable))
			{
				CurrentStable->OnEggSpawned.RemoveAll(this);
			}
		});
	}

	if (CurrentStable != nullptr)
	{
		// Bind UI to stable events
		CurrentStable->RefreshContainedBreedables();
		CurrentStable->OnEggSpawned.AddUniqueDynamic(this, &UPangeaBreedingStableWidget::OnEggSpawned);
	}
}

void UPangeaBreedingStableWidget::ShowCreatures()
{
	ShowView(0);
}

void UPangeaBreedingStableWidget::ShowBreeding()
{
	ShowView(1);
}

void UPangeaBreedingStableWidget::ShowView(const int32 Index)
{
	if (Views == nullptr)
	{
		return;
	}

	Views->SetActiveWidgetIndex(Index);
	const FLinearColor Chosen(0.85f, 0.58f, 0.2f);
	const FLinearColor Other(0.28f, 0.36f, 0.5f);
	CreaturesTab->SetBackgroundColor(Index == 0 ? Chosen : Other);
	BreedingTab->SetBackgroundColor(Index == 1 ? Chosen : Other);
}

void UPangeaBreedingStableWidget::WatchParents()
{
	TArray<UPangeaBreedableComponent*> Males;
	TArray<UPangeaBreedableComponent*> Females;
	CurrentStable->GetBreedablesByGender(Males, Females);
	SelectedMale = Males.Contains(SelectedMale) ? SelectedMale : nullptr;
	SelectedFemale = Females.Contains(SelectedFemale) ? SelectedFemale : nullptr;

	TArray<TWeakObjectPtr<UPangeaBreedableComponent>> Parents(Males);
	Parents.Append(Females);
	if (Parents != ShownParents)
	{
		ShownParents = Parents;
		OnParentsChanged();
	}
}

void UPangeaBreedingStableWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	UANSNavPageWidget* const Page = GetTypedOuter<UANSNavPageWidget>();
	if (Page != nullptr && !Page->IsActivated())
	{
		return;
	}

	if (!IsValid(CurrentStable))
	{
		if (Page != nullptr)
		{
			Page->RemoveSelf();
		}

		return;
	}

	// Context is supplied by SetupWithActor after ANS has constructed the page.
	CurrentStable->OnEggSpawned.AddUniqueDynamic(this, &UPangeaBreedingStableWidget::OnEggSpawned);
	WatchParents();
	FString Reason;
	const bool bValidPair = ValidateParentPair(SelectedMale, SelectedFemale, Reason);

	if (UButton* Button = Cast<UButton>(GetWidgetFromName(TEXT("B_BreedButton"))))
	{
		Button->SetIsEnabled(bValidPair);
		Button->SetToolTipText(FText::FromString(bValidPair ? TEXT("Breed selected parents") : Reason));
	}

	if (UTextBlock* const Hint = Cast<UTextBlock>(GetWidgetFromName(TEXT("BreedHint"))))
	{
		Hint->SetText(GetHint(bValidPair, Reason));
	}

	if (UTextBlock* Summary = Cast<UTextBlock>(GetWidgetFromName(TEXT("SelectionSummary"))))
	{
		Summary->SetText(FText::Format(NSLOCTEXT("PangeaUI", "ParentSelection", "Male: {0}   |   Female: {1}"),
			IsValid(SelectedMale) ? FText::FromName(SelectedMale->BuildParentSnapshot().SpeciesID) : NSLOCTEXT("PangeaUI", "SelectMale", "Select a male"),
			IsValid(SelectedFemale) ? FText::FromName(SelectedFemale->BuildParentSnapshot().SpeciesID)
									: NSLOCTEXT("PangeaUI", "SelectFemale", "Select a female")));
	}
}

FText UPangeaBreedingStableWidget::GetHint(const bool bValidPair, const FString& Reason) const
{
	if (bValidPair)
	{
		return NSLOCTEXT("PangeaUI", "HintReady", "Ready. The young one takes after both parents.");
	}

	TArray<UPangeaBreedableComponent*> Males;
	TArray<UPangeaBreedableComponent*> Females;
	CurrentStable->GetBreedablesByGender(Males, Females);
	if (Males.IsEmpty() && Females.IsEmpty())
	{
		return NSLOCTEXT("PangeaUI", "HintEmpty", "No grown creatures live here that can breed. Send one here, or hatch an egg from a wild nest.");
	}

	if (Males.IsEmpty() || Females.IsEmpty())
	{
		return Males.IsEmpty() ? NSLOCTEXT("PangeaUI", "HintNoMale", "You still need a grown male at the stable.")
							  : NSLOCTEXT("PangeaUI", "HintNoFemale", "You still need a grown female at the stable.");
	}

	return FText::FromString(Reason);
}

void UPangeaBreedingStableWidget::OnEggSpawned(APangeaEggActor* NewEgg)
{
	// Forward to Blueprint for UI updates
	AddEggEntry(NewEgg);
}

void UPangeaBreedingStableWidget::NativeDestruct()
{
	if (IsValid(CurrentStable))
	{
		CurrentStable->OnEggSpawned.RemoveAll(this);
	}

	Super::NativeDestruct();
}

bool UPangeaBreedingStableWidget::ValidateParentPair(UPangeaBreedableComponent* Male, UPangeaBreedableComponent* Female, FString& OutReason) const
{
	if (!IsValid(CurrentStable) || !IsValid(Male) || !IsValid(Female) || Male == Female)
	{
		OutReason = TEXT("Choose a male and a female.");
		return false;
	}

	if (!CurrentStable->CanBreedHere(Male) || !CurrentStable->CanBreedHere(Female))
	{
		OutReason = TEXT("Only grown creatures that live at this stable breed.");
		return false;
	}

	if (!CurrentStable->HasFreeSlot())
	{
		OutReason = TEXT("The stable has no free place for an egg. Take a creature along, or upgrade the stable.");
		return false;
	}

	if (Male->BuildParentSnapshot().SpeciesID != Female->BuildParentSnapshot().SpeciesID)
	{
		OutReason = TEXT("Mismatched species.");
		return false;
	}

	if (Male->Gender != ECreatureGender::Male || Female->Gender != ECreatureGender::Female)
	{
		OutReason = TEXT("Second parent must be female.");
		return false;
	}

	if (!IPDBreedableInterface::Execute_IsFertile(Male) || !IPDBreedableInterface::Execute_IsFertile(Female))
	{
		OutReason = TEXT("One or both parents are not fertile.");
		return false;
	}

	if (!UPangeaBreedingLibrary::ResolveEggActorClass(Female, CurrentStable->EggClass))
	{
		OutReason = TEXT("No egg class configured for this species.");
		return false;
	}

	return true;
}

void UPangeaBreedingStableWidget::TryBreedUI()
{
	if (CurrentStable == nullptr)
	{
		UE_LOG(LogTemp, Warning, TEXT("UBreedingStableWidget::TryBreed — No CurrentStable set"));
		return;
	}

	FString FailureReason;

	if (!ValidateParentPair(SelectedMale, SelectedFemale, FailureReason))
	{
		if (UANSUIPlayerSubsystem* UI = GetGameInstance()->GetSubsystem<UANSUIPlayerSubsystem>())
		{
			UI->BroadcastNotification(FText::FromString(FailureReason), 3.f);
		}

		UE_LOG(LogTemp, Warning, TEXT("UBreedingStableWidget::ValidateParentPair: %s"), *FailureReason);
		return;
	}

	APangeaEggActor* const OutEgg = CurrentStable->TryBreed(SelectedMale, SelectedFemale);
	if (OutEgg != nullptr)
	{
		if (UANSUIPlayerSubsystem* UI = GetGameInstance()->GetSubsystem<UANSUIPlayerSubsystem>())
		{
			UI->BroadcastNotification(NSLOCTEXT("PangeaUI", "EggCreated", "Breeding successful. An egg is incubating."), 3.f);
		}

		SelectedMale = nullptr;
		SelectedFemale = nullptr;
		UE_LOG(LogTemp, Log, TEXT("Breeding successful: Egg spawned"));
		ClearSelection();
	}
	else
	{
		if (UANSUIPlayerSubsystem* UI = GetGameInstance()->GetSubsystem<UANSUIPlayerSubsystem>())
		{
			UI->BroadcastNotification(
				NSLOCTEXT("PangeaUI", "BreedingFailed", "Breeding could not start. Check that both parents are inside the stable and ready."), 3.f);
		}

		UE_LOG(LogTemp, Warning, TEXT("Breeding attempt failed"));
	}
}
