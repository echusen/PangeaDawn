#include "UI/VillageUpgradeMenuWidget.h"

#include "Components/Button.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"

#include "Actors/VillageBase.h"
#include "ANSNavPageWidget.h"
#include "Components/UpgradeSystemComponent.h"
#include "Objects/Requirements/Req_HasItems.h"
#include "Objects/Requirements/Req_MilestoneCompleted.h"
#include "Objects/UpgradeRequirement.h"
#include "Progression/PangeaProgressionLibrary.h"
#include "UI/FacilityUnlockEntryWidget.h"
#include "UI/RequirementEntryWidget.h"

void UVillageUpgradeMenuWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	UE_LOG(LogTemp, Verbose, TEXT("UpgradeMenu: NativeOnInitialized FIRED"));

	UE_LOG(LogTemp, Verbose, TEXT("UpgradeMenu: Button ptr = %s"), *GetNameSafe(UpgradeButton));
	UE_LOG(LogTemp, Verbose, TEXT("UpgradeMenu: ReqScroll ptr = %s"), *GetNameSafe(RequirementsScroll));

	if (UpgradeButton != nullptr)
	{
		UpgradeButton->OnClicked.AddDynamic(this, &UVillageUpgradeMenuWidget::OnUpgradeButtonClicked);
	}
}

void UVillageUpgradeMenuWidget::InitializeFromVillage(AVillageBase* InVillage, APawn* InInteractingPawn)
{
	UE_LOG(LogTemp, Warning, TEXT("InitializeFromVillage called"));
	UE_LOG(LogTemp, Warning, TEXT("Village = %s"), *GetNameSafe(InVillage));
	UE_LOG(LogTemp, Warning, TEXT("Pawn = %s"), *GetNameSafe(InInteractingPawn));

	VillageActor = InVillage;
	InteractingPawn = InInteractingPawn;

	if (UANSNavPageWidget* Page = GetTypedOuter<UANSNavPageWidget>())
	{
		Page->OnActivated().RemoveAll(this);
		Page->OnActivated().AddWeakLambda(this,
			[this]()
		{
			if (!IsValid(VillageActor))
			{
				if (UANSNavPageWidget* Host = GetTypedOuter<UANSNavPageWidget>())
				{
					Host->RemoveSelf();
				}

				return;
			}

			RefreshUI();
		});
	}

	RefreshUI();
}

UPangeaUpgradeSystemComponent* UVillageUpgradeMenuWidget::GetUpgradeSystem() const
{
	if (VillageActor == nullptr)
	{
		return nullptr;
	}

	// Either you have a cached pointer, or use FindComponentByClass
	return VillageActor->FindComponentByClass<UPangeaUpgradeSystemComponent>();
}

FText UVillageUpgradeMenuWidget::GetFacilityDisplayName(const FGameplayTag& FacilityTag) const
{
	if (UPangeaUpgradeSystemComponent* UpgradeSystem = GetUpgradeSystem())
	{
		return UpgradeSystem->GetFacilityDisplayName(FacilityTag);
	}

	return FText::FromString(FacilityTag.ToString());
}

void UVillageUpgradeMenuWidget::AddRequirementRow(UUpgradeRequirement* const Requirement, const bool bMet)
{
	URequirementEntryWidget* const Entry = CreateWidget<URequirementEntryWidget>(this, RequirementEntryClass);
	if (Entry == nullptr)
	{
		UE_LOG(LogTemp, Error, TEXT("FAILED to create RequirementEntryWidget!"));
		return;
	}

	Entry->InitFromRequirement(Requirement, bMet);
	RequirementsScroll->AddChild(Entry);
}

void UVillageUpgradeMenuWidget::RefreshUI()
{
	UE_LOG(LogTemp, Warning, TEXT("=== RefreshUI() START ==="));

	UE_LOG(LogTemp, Warning, TEXT("VillageActor = %s"), *GetNameSafe(VillageActor));
	UE_LOG(LogTemp, Warning, TEXT("InteractingPawn = %s"), *GetNameSafe(InteractingPawn));

	UPangeaUpgradeSystemComponent* const UpgradeSystem = GetUpgradeSystem();
	UE_LOG(LogTemp, Warning, TEXT("UpgradeSystem = %s"), *GetNameSafe(UpgradeSystem));

	if (UpgradeSystem == nullptr)
	{
		UE_LOG(LogTemp, Error, TEXT("RefreshUI ABORT — UpgradeSystem is NULL"));
		UE_LOG(LogTemp, Warning, TEXT("=== RefreshUI() END ==="));

		return;
	}

	// ---------------- Current / Next Level ----------------
	if (CurrentLevelText != nullptr)
	{
		UE_LOG(LogTemp, Warning, TEXT("CurrentLevelText VALID"));
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("CurrentLevelText NULL"));
	}

	if (NextLevelText != nullptr)
	{
		UE_LOG(LogTemp, Warning, TEXT("NextLevelText VALID"));
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("NextLevelText NULL"));
	}

	// Show current level
	if (CurrentLevelText != nullptr)
	{
		CurrentLevelText->SetText(FText::AsNumber(UpgradeSystem->CurrentLevel));
	}

	// Get next level
	FUpgradeLevelDefinition NextLevelDef;
	const bool bHasNextLevel = UpgradeSystem->GetNextLevelDefinition(NextLevelDef);

	UE_LOG(LogTemp, Warning, TEXT("bHasNextLevel = %s"), bHasNextLevel ? TEXT("TRUE") : TEXT("FALSE"));
	UE_LOG(LogTemp, Warning, TEXT("NextLevelDef.Level = %d"), NextLevelDef.Level);
	UE_LOG(LogTemp, Warning, TEXT("NextLevelDef.Milestones = %d"), NextLevelDef.Milestones.Num());

	if (NextLevelText != nullptr)
	{
		if (bHasNextLevel)
		{
			NextLevelText->SetText(FText::AsNumber(NextLevelDef.Level));
		}
		else
		{
			NextLevelText->SetText(FText::FromString(TEXT("MAX")));
		}
	}

	// ---------------- Requirements List ----------------
	UE_LOG(LogTemp, Warning, TEXT("=== Building Requirements List ==="));

	if (RequirementsScroll == nullptr)
	{
		UE_LOG(LogTemp, Error, TEXT("RequirementsScroll is NULL"));
	}
	else
	{
		RequirementsScroll->ClearChildren();
		UE_LOG(LogTemp, Warning, TEXT("RequirementsScroll cleared"));
	}

	if (!RequirementEntryClass)
	{
		UE_LOG(LogTemp, Error, TEXT("RequirementEntryClass is NULL (NOT SET IN BP!)"));
	}

	int32 AddedRequirementCount = 0;

	if (RequirementsScroll != nullptr && bHasNextLevel && RequirementEntryClass)
	{
		// Unmet list
		TArray<UUpgradeRequirement*> Unmet;
		UpgradeSystem->GetUnmetRequirementsForNextLevel(InteractingPawn, Unmet);
		UE_LOG(LogTemp, Warning, TEXT("Unmet requirement count: %d"), Unmet.Num());

		// Loop through milestones
		for (const FUpgradeMilestoneDefinition& Milestone : NextLevelDef.Milestones)
		{
			UE_LOG(LogTemp, Warning, TEXT("Milestone Tag: %s — Requirements: %d"), *Milestone.MilestoneTag.ToString(), Milestone.Requirements.Num());

			for (UUpgradeRequirement* Req : Milestone.Requirements)
			{
				if (Req == nullptr)
				{
					UE_LOG(LogTemp, Error, TEXT("Null requirement detected — skipping"));
					continue;
				}

				const bool bMet = !Unmet.Contains(Req);
				UE_LOG(LogTemp, Warning, TEXT("Requirement '%s' Met = %s"), *GetNameSafe(Req), bMet ? TEXT("TRUE") : TEXT("FALSE"));

				// A finished earlier milestone asks nothing of the player and has no text of its own.
				if (bMet && Req->IsA<UReq_MilestoneCompleted>())
				{
					continue;
				}

				AddRequirementRow(Req, bMet);
				AddedRequirementCount++;
			}
		}

		// The price reads like one more requirement, so it uses the same rows.
		for (const FPangeaUpgradeItemCost& Cost : NextLevelDef.ItemCosts)
		{
			UReq_HasItems* const CostRequirement = NewObject<UReq_HasItems>(this);
			FRequiredACFItem Item;
			Item.ItemClass = Cost.ItemClass;
			Item.Count = Cost.Count;
			CostRequirement->RequiredItems.Add(Item);
			AddRequirementRow(CostRequirement, CostRequirement->IsRequirementMet(InteractingPawn));
			AddedRequirementCount++;
		}
	}

	UE_LOG(LogTemp, Warning, TEXT("Total Requirements Added: %d"), AddedRequirementCount);

	// ---------------- Facilities Unlock List ----------------
	UE_LOG(LogTemp, Warning, TEXT("=== Building Facility Unlock List ==="));

	if (UnlocksScroll == nullptr)
	{
		UE_LOG(LogTemp, Error, TEXT("UnlocksScroll is NULL"));
	}
	else
	{
		UnlocksScroll->ClearChildren();
		UE_LOG(LogTemp, Warning, TEXT("UnlocksScroll cleared"));
	}

	if (!FacilityUnlockEntryClass)
	{
		UE_LOG(LogTemp, Error, TEXT("FacilityUnlockEntryClass is NULL (NOT SET IN BP!)"));
	}

	int32 AddedFacilities = 0;

	if (UnlocksScroll != nullptr && FacilityUnlockEntryClass && bHasNextLevel)
	{
		TArray<FGameplayTag> Facilities;
		UpgradeSystem->GetFacilitiesUnlockedAtLevel(NextLevelDef.Level, Facilities);

		UE_LOG(LogTemp, Warning, TEXT("Facilities unlocked at next level: %d"), Facilities.Num());

		if (!NextLevelDef.PerkSummary.IsEmpty())
		{
			UFacilityUnlockEntryWidget* const PerkEntry = CreateWidget<UFacilityUnlockEntryWidget>(this, FacilityUnlockEntryClass);
			PerkEntry->InitFromFacilityDisplayName(FGameplayTag(), NextLevelDef.PerkSummary);
			UnlocksScroll->AddChild(PerkEntry);
		}

		for (const FGameplayTag& Tag : Facilities)
		{
			UE_LOG(LogTemp, Warning, TEXT("FacilityTag = %s"), *Tag.ToString());

			if (!Tag.IsValid())
			{
				UE_LOG(LogTemp, Error, TEXT("Invalid facility tag — skipping"));
				continue;
			}

			UFacilityUnlockEntryWidget* const Entry = CreateWidget<UFacilityUnlockEntryWidget>(this, FacilityUnlockEntryClass);

			if (Entry == nullptr)
			{
				UE_LOG(LogTemp, Error, TEXT("FAILED to create FacilityUnlockEntryWidget!"));
				continue;
			}

			const FText DisplayName = GetFacilityDisplayName(Tag);
			Entry->InitFromFacilityDisplayName(Tag, DisplayName);
			UnlocksScroll->AddChild(Entry);
			AddedFacilities++;
		}
	}

	UE_LOG(LogTemp, Warning, TEXT("Total Facilities Added: %d"), AddedFacilities);

	// ---------------- Upgrade Button ----------------
	if (UpgradeButton != nullptr)
	{
		const bool bCanUpgrade = UpgradeSystem->CanUpgradeToNextLevel(InteractingPawn);
		UpgradeButton->SetIsEnabled(bCanUpgrade);

		UE_LOG(LogTemp, Warning, TEXT("UpgradeButton Enabled = %s"), bCanUpgrade ? TEXT("TRUE") : TEXT("FALSE"));
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("UpgradeButton is NULL"));
	}

	UE_LOG(LogTemp, Warning, TEXT("=== RefreshUI() END ==="));
}

void UVillageUpgradeMenuWidget::OnUpgradeButtonClicked()
{
	if (!IsValid(VillageActor) || !IsValid(InteractingPawn))
	{
		return;
	}

	const bool bSuccess = VillageActor->UpgradeBase(InteractingPawn);

	const UPangeaUpgradeSystemComponent* const UpgradeSystem = GetUpgradeSystem();
	if (UpgradeSystem != nullptr)
	{
		const FText Message = bSuccess
			? FText::Format(NSLOCTEXT("PangeaSettlement", "LevelReached", "Settlement reached level {0}"), FText::AsNumber(UpgradeSystem->CurrentLevel))
			: UpgradeSystem->LastUpgradeResult.Reason;
		UPangeaProgressionLibrary::ShowNotification(InteractingPawn, Message);
	}

	if (bSuccess)
	{
		if (UANSNavPageWidget* Page = GetTypedOuter<UANSNavPageWidget>())
		{
			Page->RemoveSelf();
		}
	}
}
