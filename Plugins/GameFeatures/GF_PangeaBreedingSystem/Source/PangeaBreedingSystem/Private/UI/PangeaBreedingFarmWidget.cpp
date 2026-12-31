// Copyright (C) Developed by Pask, Published by Dark Tower Interactive SRL 2024. All Rights Reserved.

#include "UI/PangeaBreedingFarmWidget.h"

#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Components/WidgetSwitcher.h"
#include "Engine/GameInstance.h"

#include "Actors/PangeaEggActor.h"
#include "ANSNavPageWidget.h"
#include "ANSUIPlayerSubsystem.h"
#include "Components/PangeaBreedableComponent.h"
#include "Components/PangeaBreedingFarmComponent.h"
#include "Helpers/PangeaBreedingLibrary.h"

UPangeaBreedingFarmWidget::UPangeaBreedingFarmWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SetIsFocusable(true);
}

void UPangeaBreedingFarmWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (CreaturesTab != nullptr && BreedingTab != nullptr)
	{
		CreaturesTab->OnClicked.AddUniqueDynamic(this, &UPangeaBreedingFarmWidget::ShowCreatures);
		BreedingTab->OnClicked.AddUniqueDynamic(this, &UPangeaBreedingFarmWidget::ShowBreeding);
		ShowCreatures();
	}

	if (UANSNavPageWidget* Page = GetTypedOuter<UANSNavPageWidget>())
	{
		Page->OnDeactivated().RemoveAll(this);
		Page->OnDeactivated().AddWeakLambda(this,
			[this]()
		{
			if (IsValid(CurrentFarm))
			{
				CurrentFarm->OnEggSpawned.RemoveAll(this);
			}
		});
	}

	if (CurrentFarm != nullptr)
	{
		// Bind UI to farm events
		CurrentFarm->RefreshContainedBreedables();
		CurrentFarm->OnEggSpawned.AddUniqueDynamic(this, &UPangeaBreedingFarmWidget::OnEggSpawned);
	}
}

void UPangeaBreedingFarmWidget::ShowCreatures()
{
	ShowView(0);
}

void UPangeaBreedingFarmWidget::ShowBreeding()
{
	ShowView(1);
}

void UPangeaBreedingFarmWidget::ShowView(const int32 Index)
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

void UPangeaBreedingFarmWidget::WatchParents()
{
	TArray<UPangeaBreedableComponent*> Males;
	TArray<UPangeaBreedableComponent*> Females;
	CurrentFarm->GetBreedablesByGender(Males, Females);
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

void UPangeaBreedingFarmWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	UANSNavPageWidget* const Page = GetTypedOuter<UANSNavPageWidget>();
	if (Page != nullptr && !Page->IsActivated())
	{
		return;
	}

	if (!IsValid(CurrentFarm))
	{
		if (Page != nullptr)
		{
			Page->RemoveSelf();
		}

		return;
	}

	// Context is supplied by SetupWithActor after ANS has constructed the page.
	CurrentFarm->OnEggSpawned.AddUniqueDynamic(this, &UPangeaBreedingFarmWidget::OnEggSpawned);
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

FText UPangeaBreedingFarmWidget::GetHint(const bool bValidPair, const FString& Reason) const
{
	if (bValidPair)
	{
		return NSLOCTEXT("PangeaUI", "HintReady", "Ready. The young one takes after both parents.");
	}

	TArray<UPangeaBreedableComponent*> Males;
	TArray<UPangeaBreedableComponent*> Females;
	CurrentFarm->GetBreedablesByGender(Males, Females);
	if (Males.IsEmpty() && Females.IsEmpty())
	{
		return NSLOCTEXT("PangeaUI", "HintEmpty", "No grown creatures live here that can breed. Send one here, or hatch an egg from a wild nest.");
	}

	if (Males.IsEmpty() || Females.IsEmpty())
	{
		return Males.IsEmpty() ? NSLOCTEXT("PangeaUI", "HintNoMale", "You still need a grown male at the farm.")
							  : NSLOCTEXT("PangeaUI", "HintNoFemale", "You still need a grown female at the farm.");
	}

	return FText::FromString(Reason);
}

void UPangeaBreedingFarmWidget::OnEggSpawned(APangeaEggActor* NewEgg)
{
	// Forward to Blueprint for UI updates
	AddEggEntry(NewEgg);
}

void UPangeaBreedingFarmWidget::NativeDestruct()
{
	if (IsValid(CurrentFarm))
	{
		CurrentFarm->OnEggSpawned.RemoveAll(this);
	}

	Super::NativeDestruct();
}

bool UPangeaBreedingFarmWidget::ValidateParentPair(UPangeaBreedableComponent* Male, UPangeaBreedableComponent* Female, FString& OutReason) const
{
	if (!IsValid(CurrentFarm) || !IsValid(Male) || !IsValid(Female) || Male == Female)
	{
		OutReason = TEXT("Choose a male and a female.");
		return false;
	}

	if (!CurrentFarm->CanBreedHere(Male) || !CurrentFarm->CanBreedHere(Female))
	{
		OutReason = TEXT("Only grown creatures that live at this farm breed.");
		return false;
	}

	if (!CurrentFarm->HasFreeSlot())
	{
		OutReason = TEXT("The farm has no free place for an egg. Take a creature along, or upgrade the farm.");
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

	if (!UPangeaBreedingLibrary::ResolveEggActorClass(Female, CurrentFarm->EggClass))
	{
		OutReason = TEXT("No egg class configured for this species.");
		return false;
	}

	return true;
}

void UPangeaBreedingFarmWidget::TryBreedUI()
{
	if (CurrentFarm == nullptr)
	{
		UE_LOG(LogTemp, Warning, TEXT("UBreedingFarmWidget::TryBreed — No CurrentFarm set"));
		return;
	}

	FString FailureReason;

	if (!ValidateParentPair(SelectedMale, SelectedFemale, FailureReason))
	{
		if (UANSUIPlayerSubsystem* UI = GetGameInstance()->GetSubsystem<UANSUIPlayerSubsystem>())
		{
			UI->BroadcastNotification(FText::FromString(FailureReason), 3.f);
		}

		UE_LOG(LogTemp, Warning, TEXT("UBreedingFarmWidget::ValidateParentPair: %s"), *FailureReason);
		return;
	}

	APangeaEggActor* const OutEgg = CurrentFarm->TryBreed(SelectedMale, SelectedFemale);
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
				NSLOCTEXT("PangeaUI", "BreedingFailed", "Breeding could not start. Check that both parents are inside the farm and ready."), 3.f);
		}

		UE_LOG(LogTemp, Warning, TEXT("Breeding attempt failed"));
	}
}
