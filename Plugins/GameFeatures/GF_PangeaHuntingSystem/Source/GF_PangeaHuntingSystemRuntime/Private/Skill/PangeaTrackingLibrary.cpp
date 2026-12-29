#include "Skill/PangeaTrackingLibrary.h"

#include "GameFramework/Actor.h"

#include "Progression/PangeaProgressionLibrary.h"
#include "Progression/PangeaStatLibrary.h"
#include "Settings/PangeaHuntingSettings.h"
#include "WorldState/PangeaWorldStateSubsystem.h"

FGameplayTag UPangeaTrackingLibrary::GetSkillKey()
{
	return FGameplayTag::RequestGameplayTag(TEXT("Pangea.WorldState.TrackingProficiency"), false);
}

int32 UPangeaTrackingLibrary::GetSkillForDeeds(const int32 Deeds)
{
	const int32 MaxSkill = GetDefault<UPangeaHuntingSettings>()->MaxSkill;
	return FMath::Clamp(FMath::FloorToInt(FMath::Sqrt(static_cast<float>(FMath::Max(0, Deeds)))), 0, MaxSkill);
}

int32 UPangeaTrackingLibrary::GetTrackingSkill(const UObject* WorldContextObject)
{
	const UPangeaWorldStateSubsystem* const WorldState = UPangeaWorldStateSubsystem::Get(WorldContextObject);
	return WorldState != nullptr ? WorldState->GetValue(GetSkillKey()) : 0;
}

int32 UPangeaTrackingLibrary::GetTrackingSkillOf(const AActor* Hunter)
{
	return GetTrackingSkill(Hunter) + UPangeaStatLibrary::GetTrackingLevels(Hunter);
}

void UPangeaTrackingLibrary::PracticeTracking(AActor* Hunter, const int32 Amount)
{
	UPangeaWorldStateSubsystem* const WorldState = UPangeaWorldStateSubsystem::Get(Hunter);
	const FGameplayTag DeedsKey = FGameplayTag::RequestGameplayTag(TEXT("Pangea.WorldState.TrackingDeeds"), false);
	if (WorldState == nullptr || !Hunter->HasAuthority() || !DeedsKey.IsValid() || Amount <= 0)
	{
		return;
	}

	// A quest or a teacher may have raised the skill directly; practice never lowers it.
	const int32 OldSkill = GetTrackingSkill(Hunter);
	const int32 NewSkill = FMath::Max(OldSkill, GetSkillForDeeds(WorldState->AddValue(DeedsKey, Amount)));
	if (NewSkill == OldSkill)
	{
		return;
	}

	WorldState->SetValue(GetSkillKey(), NewSkill);

	// The message follows what the hunter can do now, bonuses included.
	const UPangeaHuntingSettings* const Settings = GetDefault<UPangeaHuntingSettings>();
	const int32 NewLevel = GetTrackingSkillOf(Hunter);
	const int32 OldLevel = NewLevel - (NewSkill - OldSkill);
	FText News = NSLOCTEXT("PangeaTracking", "LongerTracks", "Scanned trails stay visible longer.");
	if (OldLevel < Settings->OwnScentSkill && NewLevel >= Settings->OwnScentSkill)
	{
		News = NSLOCTEXT("PangeaTracking", "OwnScent", "Your hunter senses now show your own scent in the wind. Animals it reaches can smell you.");
	}
	else if (OldLevel < Settings->OtherScentSkill && NewLevel >= Settings->OtherScentSkill)
	{
		News = NSLOCTEXT("PangeaTracking", "OtherScent", "Your hunter senses now show the scent of animals.");
	}

	UPangeaProgressionLibrary::ShowNotification(Hunter, FText::Format(NSLOCTEXT("PangeaTracking", "NewSkill", "Tracking {0}. {1}"), NewLevel, News));
}
