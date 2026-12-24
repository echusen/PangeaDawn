#include "Components/PangeaCreatureLogComponent.h"

#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"

#include "ACFGASStatisticsComponent.h"
#include "Actors/ACFCharacter.h"
#include "Components/PangeaHunterSenseComponent.h"
#include "DataAssets/PangeaCreatureLogData.h"
#include "Progression/PangeaProgressionLibrary.h"
#include "UI/PangeaFootprintFocusWidget.h"
#include "Widgets/AUTTextBlock.h"
#include "WorldState/PangeaWorldStateSubsystem.h"

UPangeaCreatureLogComponent::UPangeaCreatureLogComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.05f;
	SetIsReplicatedByDefault(true);
}

void UPangeaCreatureLogComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (Ring != nullptr)
	{
		Ring->RemoveFromParent();
		Ring = nullptr;
	}

	if (StatsText != nullptr)
	{
		StatsText->RemoveFromParent();
		StatsText = nullptr;
	}

	Super::EndPlay(EndPlayReason);
}

void UPangeaCreatureLogComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const APawn* const Pawn = GetOwner<APawn>();
	APlayerController* const PlayerController = Pawn != nullptr ? Pawn->GetController<APlayerController>() : nullptr;
	if (LogData == nullptr || PlayerController == nullptr || !PlayerController->IsLocalController())
	{
		return;
	}

	// Without the hunting sense nothing is identified. The sense draws its own ring at the same place while it focuses a footprint.
	const UPangeaHunterSenseComponent* const HunterSense = GetOwner()->FindComponentByClass<UPangeaHunterSenseComponent>();
	const bool bCanWatch = HunterSense != nullptr && HunterSense->IsHuntingSenseActive() && !HunterSense->HasFocusedFootprintTarget();
	AActor* const Creature = bCanWatch ? FindWatchedCreature(*PlayerController, false) : nullptr;
	if (Creature != nullptr && Creature != WatchedCreature)
	{
		WatchedCreature = Creature;
		IdentifyProgress = 0.0f;
	}

	const float Step = DeltaTime / WatchSeconds;
	IdentifyProgress = FMath::Clamp(IdentifyProgress + (Creature != nullptr ? Step : -Step), 0.0f, 1.0f);
	if (IdentifyProgress >= 1.0f && Creature != nullptr)
	{
		Server_IdentifyCreature(Creature);
		WatchedCreature = nullptr;
		IdentifyProgress = 0.0f;
	}

	// A glance shows no ring; it appears once the player keeps watching.
	const float RingStartProgress = 0.05f;
	const bool bShowRing = bCanWatch && IdentifyProgress > RingStartProgress;
	UpdateRing(*PlayerController, bShowRing);
	UpdateStats(*PlayerController, bCanWatch && !bShowRing ? GetCreatureStatsText(FindWatchedCreature(*PlayerController, true)) : FText::GetEmpty());
}

AActor* UPangeaCreatureLogComponent::FindWatchedCreature(const APlayerController& PlayerController, const bool bIdentified) const
{
	int32 ViewportX = 0;
	int32 ViewportY = 0;
	PlayerController.GetViewportSize(ViewportX, ViewportY);
	const FVector2D ScreenCenter(ViewportX * 0.5, ViewportY * 0.5);
	FVector ViewLocation;
	FRotator ViewRotation;
	PlayerController.GetPlayerViewPoint(ViewLocation, ViewRotation);

	AActor* BestCreature = nullptr;
	double BestScreenDistance = ViewportY * ScreenRadius;

	for (TActorIterator<AACFCharacter> Iterator(GetWorld()); Iterator; ++Iterator)
	{
		AACFCharacter* const Creature = *Iterator;
		if (Creature == GetOwner() || FVector::DistSquared(Creature->GetActorLocation(), GetOwner()->GetActorLocation()) > FMath::Square(MaxDistance))
		{
			continue;
		}

		FVector2D ScreenPosition;
		const FPangeaCreatureLogEntry* const Entry = LogData->FindEntry(*Creature);
		if (Entry == nullptr || IsIdentified(*Entry) != bIdentified || !PlayerController.ProjectWorldLocationToScreen(Creature->GetActorLocation(), ScreenPosition, true))
		{
			continue;
		}

		const double ScreenDistance = FVector2D::Distance(ScreenPosition, ScreenCenter);
		if (ScreenDistance > BestScreenDistance)
		{
			continue;
		}

		FCollisionQueryParams Params(SCENE_QUERY_STAT(PangeaCreatureLog), false, GetOwner());
		Params.AddIgnoredActor(Creature);
		if (!GetWorld()->LineTraceTestByChannel(ViewLocation, Creature->GetActorLocation(), ECC_Visibility, Params))
		{
			BestScreenDistance = ScreenDistance;
			BestCreature = Creature;
		}
	}

	return BestCreature;
}

void UPangeaCreatureLogComponent::UpdateRing(APlayerController& PlayerController, const bool bVisible)
{
	if (Ring == nullptr && bVisible)
	{
		// Null until the HUD exists; the next tick tries again.
		Ring = UPangeaFootprintFocusWidget::CreateOnHUD(PlayerController, UPangeaFootprintFocusWidget::StaticClass(), RingSize);
	}

	if (Ring != nullptr)
	{
		Ring->SetFocusState(bVisible, IdentifyProgress);
	}
}

void UPangeaCreatureLogComponent::UpdateStats(APlayerController& PlayerController, const FText& Stats)
{
	if (StatsText == nullptr && !Stats.IsEmpty())
	{
		// Null until the HUD exists; the next tick tries again.
		if (UCanvasPanel* const Layer = UPangeaFootprintFocusWidget::FindHUDOverlay(PlayerController))
		{
			StatsText = NewObject<UAUTTextBlock>(Layer->GetOuter());
			StatsText->SetStyle(FGameplayTag::RequestGameplayTag(TEXT("UIStyle.Text.Default")));
			StatsText->SetJustification(ETextJustify::Center);
			UCanvasPanelSlot* const TextSlot = Layer->AddChildToCanvas(StatsText);
			TextSlot->SetAnchors(FAnchors(0.5f, 0.5f));
			TextSlot->SetAlignment(FVector2D(0.5f, 0.0f));
			TextSlot->SetPosition(FVector2D(0.0, RingSize.Y));
			TextSlot->SetAutoSize(true);
		}
	}

	if (StatsText != nullptr)
	{
		StatsText->SetText(Stats);
		StatsText->SetVisibility(Stats.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}
}

FText UPangeaCreatureLogComponent::GetCreatureStatsText(const AActor* Creature) const
{
	const FPangeaCreatureLogEntry* const Entry = LogData != nullptr && IsValid(Creature) ? LogData->FindEntry(*Creature) : nullptr;
	const UACFGASStatisticsComponent* const Statistics =
		Entry != nullptr && IsIdentified(*Entry) ? Creature->FindComponentByClass<UACFGASStatisticsComponent>() : nullptr;
	if (Statistics == nullptr)
	{
		return FText::GetEmpty();
	}

	const FGameplayTag HealthTag = FGameplayTag::RequestGameplayTag(TEXT("RPG.Statistics.Health"));
	const FGameplayTag StrengthTag = FGameplayTag::RequestGameplayTag(TEXT("RPG.PrimaryAttributes.Strength"));
	const FGameplayTag EnduranceTag = FGameplayTag::RequestGameplayTag(TEXT("RPG.PrimaryAttributes.Endurance"));

	return FText::Format(NSLOCTEXT("PangeaCreatureLog", "Stats", "{0}\nLevel {5}\nHealth {1} / {2}\nStrength {3}\nEndurance {4}"),
		Entry->Name,
		FMath::RoundToInt(Statistics->GetCurrentValueForStatitstic(HealthTag)),
		FMath::RoundToInt(Statistics->GetMaxValueForStatitstic(HealthTag)),
		FMath::RoundToInt(Statistics->GetCurrentPrimaryAttributeValue(StrengthTag)),
		FMath::RoundToInt(Statistics->GetCurrentPrimaryAttributeValue(EnduranceTag)),
		Statistics->GetCurrentLevel());
}

bool UPangeaCreatureLogComponent::IdentifyCreature(const AActor* Creature)
{
	const FPangeaCreatureLogEntry* const Entry = LogData != nullptr && IsValid(Creature) ? LogData->FindEntry(*Creature) : nullptr;
	UPangeaWorldStateSubsystem* const WorldState = UPangeaWorldStateSubsystem::Get(this);
	if (!GetOwner()->HasAuthority() || WorldState == nullptr || Entry == nullptr || !Entry->IdentifiedFlag.IsValid() || IsIdentified(*Entry))
	{
		return false;
	}

	WorldState->SetValue(Entry->IdentifiedFlag, 1);
	UPangeaProgressionLibrary::AwardExperience(
		GetOwner(), Entry->Experience, FText::Format(NSLOCTEXT("PangeaCreatureLog", "Identified", "{0} identified"), Entry->Name));
	OnCreatureIdentified.Broadcast(Entry->Name);

	return true;
}

bool UPangeaCreatureLogComponent::IsIdentified(const FPangeaCreatureLogEntry& Entry) const
{
	const UPangeaWorldStateSubsystem* const WorldState = UPangeaWorldStateSubsystem::Get(this);
	return WorldState != nullptr && WorldState->IsSet(Entry.IdentifiedFlag);
}

void UPangeaCreatureLogComponent::Server_IdentifyCreature_Implementation(AActor* Creature)
{
	// The client only reports the result, so check the distance. The margin covers movement since then.
	if (IsValid(Creature) && FVector::Dist(Creature->GetActorLocation(), GetOwner()->GetActorLocation()) <= MaxDistance * 1.25f)
	{
		IdentifyCreature(Creature);
	}
}
