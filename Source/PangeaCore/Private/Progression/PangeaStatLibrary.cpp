#include "Progression/PangeaStatLibrary.h"

#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"

#include "ACFPrimaryAttributeSet.h"
#include "Attributes/PangeaAttributeSet.h"
#include "Progression/PangeaProgressionLibrary.h"
#include "Settings/PangeaProgressionSettings.h"

namespace PangeaStats
{
	/** Ability system of Character when it has Attribute, otherwise null. */
	static const UAbilitySystemComponent* FindOwnerOf(const AActor* const Character, const FGameplayAttribute& Attribute)
	{
		const UAbilitySystemComponent* const AbilitySystem =
			UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(const_cast<AActor*>(Character));
		return AbilitySystem != nullptr && AbilitySystem->HasAttributeSetForAttribute(Attribute) ? AbilitySystem : nullptr;
	}

	/** Value of Attribute, or Fallback for a character without it. */
	static float Read(const AActor* const Character, const FGameplayAttribute& Attribute, const float Fallback)
	{
		const UAbilitySystemComponent* const AbilitySystem = FindOwnerOf(Character, Attribute);
		return AbilitySystem != nullptr ? AbilitySystem->GetNumericAttribute(Attribute) : Fallback;
	}

	/** Only players have the Pangea attributes; their formulas must not judge anybody else. */
	static bool HasPangeaAttributes(const AActor* const Character)
	{
		return FindOwnerOf(Character, GetDefault<UPangeaAttributeSet>()->PersuasionAttribute()) != nullptr;
	}
} // namespace PangeaStats

float UPangeaStatLibrary::GetStat(const AActor* Character, const EPangeaStat Stat)
{
	const UPangeaProgressionSettings* const Settings = GetDefault<UPangeaProgressionSettings>();
	const UACFPrimaryAttributeSet* const Primary = GetDefault<UACFPrimaryAttributeSet>();
	const UPangeaAttributeSet* const Pangea = GetDefault<UPangeaAttributeSet>();
	switch (Stat)
	{
		case EPangeaStat::Strength:
			return PangeaStats::Read(Character, Primary->StrengthAttribute(), 0.0f);
		case EPangeaStat::Dexterity:
			return PangeaStats::Read(Character, Primary->DexterityAttribute(), Settings->StartDexterity);
		case EPangeaStat::Intelligence:
			return PangeaStats::Read(Character, Primary->IntelligenceAttribute(), Settings->StartIntelligence);
		case EPangeaStat::Persuasion:
			return PangeaStats::Read(Character, Pangea->PersuasionAttribute(), Settings->StartPersuasion);
		case EPangeaStat::Intimidation:
			return GetStat(Character, EPangeaStat::Persuasion) * Settings->IntimidationPerPersuasion
				+ GetStat(Character, EPangeaStat::Intelligence) * Settings->IntimidationPerIntelligence
				+ PangeaStats::Read(Character, Pangea->IntimidationAttribute(), 0.0f);
		case EPangeaStat::Taming:
			return GetStat(Character, EPangeaStat::Persuasion) - Settings->StartPersuasion
				+ PangeaStats::Read(Character, Pangea->TamingAttribute(), 0.0f);
		case EPangeaStat::Stealth:
			return (GetStat(Character, EPangeaStat::Intelligence) - Settings->StartIntelligence) * Settings->StealthPerIntelligence
				+ (GetStat(Character, EPangeaStat::Dexterity) - Settings->StartDexterity) * Settings->StealthPerDexterity
				+ PangeaStats::Read(Character, Pangea->StealthAttribute(), 0.0f);
		default:
			return 0.0f;
	}
}

float UPangeaStatLibrary::GetTamingEase(const AActor* Tamer, const AActor* Creature)
{
	const UPangeaProgressionSettings* const Settings = GetDefault<UPangeaProgressionSettings>();
	const float Instinct = PangeaStats::Read(Creature, GetDefault<UACFPrimaryAttributeSet>()->IntelligenceAttribute(), 0.0f);
	const float Points = GetStat(Tamer, EPangeaStat::Taming) - Instinct * Settings->TamingInstinctWeight;
	return FMath::Clamp(1.0f + Points * Settings->TamingEasePerPoint, Settings->SmallestTamingEase, Settings->LargestTamingEase);
}

float UPangeaStatLibrary::GetLootRolls(const AActor* Looter)
{
	const UPangeaProgressionSettings* const Settings = GetDefault<UPangeaProgressionSettings>();
	const float Cleverness = FMath::Max(0.0f, GetStat(Looter, EPangeaStat::Intelligence) - Settings->StartIntelligence);
	const int32 Bonus = UPangeaProgressionLibrary::GetBonus(Looter, GetDefault<UPangeaAttributeSet>()->LootingAttribute());
	return 1.0f + Bonus + Cleverness / Settings->IntelligencePerLootRoll;
}

int32 UPangeaStatLibrary::GetTrackingLevels(const AActor* Hunter)
{
	const float Points = PangeaStats::Read(Hunter, GetDefault<UPangeaAttributeSet>()->TrackingAttribute(), 0.0f);
	return FMath::Max(0, FMath::FloorToInt32(Points / GetDefault<UPangeaProgressionSettings>()->TrackingPointsPerLevel));
}

float UPangeaStatLibrary::GetNoticeScale(const AActor* Character)
{
	if (!PangeaStats::HasPangeaAttributes(Character))
	{
		return 1.0f;
	}

	const UPangeaProgressionSettings* const Settings = GetDefault<UPangeaProgressionSettings>();
	return FMath::Max(Settings->SlowestNotice, 1.0f - GetStat(Character, EPangeaStat::Stealth) * Settings->NoticeSlowdownPerPoint);
}

float UPangeaStatLibrary::GetFearScale(const AActor* Character)
{
	if (!PangeaStats::HasPangeaAttributes(Character))
	{
		return 1.0f;
	}

	const UPangeaProgressionSettings* const Settings = GetDefault<UPangeaProgressionSettings>();
	const float NewPlayer =
		Settings->StartPersuasion * Settings->IntimidationPerPersuasion + Settings->StartIntelligence * Settings->IntimidationPerIntelligence;
	const float Points = GetStat(Character, EPangeaStat::Intimidation) - NewPlayer;
	return FMath::Clamp(1.0f + Points * Settings->FearPerPoint, 0.0f, Settings->LargestFear);
}

float UPangeaStatLibrary::GetBreedingTimeScale(const AActor* Keeper)
{
	const float Points = PangeaStats::Read(Keeper, GetDefault<UPangeaAttributeSet>()->HusbandryAttribute(), 0.0f);
	return 1.0f / (1.0f + FMath::Max(0.0f, Points) * GetDefault<UPangeaProgressionSettings>()->BreedingSpeedPerPoint);
}
