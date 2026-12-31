// Fill out your copyright notice in the Description page of Project Settings.

#include "UI/RequirementEntryWidget.h"

#include "Components/Image.h"
#include "Components/TextBlock.h"

#include "Items/ACFItem.h"
#include "Objects/Requirements/Req_HasItems.h"
#include "Objects/UpgradeRequirement.h"

void URequirementEntryWidget::InitFromRequirement(UUpgradeRequirement* InRequirement, bool bMet)
{
	Requirement = InRequirement;
	bRequirementMet = bMet;

	if (RequirementText != nullptr && Requirement != nullptr)
	{
		RequirementText->SetText(Requirement->GetRequirementDescription());
	}

	if (StatusText != nullptr)
	{
		StatusText->SetText(bMet ? FText::FromString(TEXT("Met")) : FText::FromString(TEXT("Not Met")));
	}

	const UReq_HasItems* const ItemRequirement = Cast<UReq_HasItems>(InRequirement);
	if (RequirementIcon == nullptr || ItemRequirement == nullptr || ItemRequirement->RequiredItems.IsEmpty() || !ItemRequirement->RequiredItems[0].ItemClass)
	{
		return;
	}

	if (UTexture2D* const Icon = ItemRequirement->RequiredItems[0].ItemClass->GetDefaultObject<UACFItem>()->GetThumbnailImage())
	{
		RequirementIcon->SetBrushFromTexture(Icon);
		RequirementIcon->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
}

void URequirementEntryWidget::NativeConstruct()
{
	Super::NativeConstruct();

	// A themed text block takes the theme colour again when it is built, so the status colour comes after that.
	if (StatusText != nullptr)
	{
		StatusText->SetColorAndOpacity(bRequirementMet ? MetColor : UnmetColor);
	}
}
