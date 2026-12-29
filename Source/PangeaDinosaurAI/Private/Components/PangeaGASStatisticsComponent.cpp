#include "Components/PangeaGASStatisticsComponent.h"

#include "AbilitySystemComponent.h"
#include "Curves/CurveFloat.h"

#include "ACFPrimaryAttributeSet.h"
#include "Actors/ACFCharacter.h"
#include "Components/PangeaCharacterInitializerComponent.h"
#include "Data/ACFCharacterInitializerComponent.h"
#include "Interfaces/PDTameableInterface.h"

void UPangeaGASStatisticsComponent::BeginPlay()
{
	if (const AACFCharacter* Character = Cast<AACFCharacter>(GetOwner()))
	{
		const UACFCharacterInitializerComponent* Initializer = Character->GetInitializerComponent();
		const UPangeaCharacterInitializerComponent* PangeaInitializer = Cast<UPangeaCharacterInitializerComponent>(Initializer);
		if (Initializer && (Initializer->GetAutoInitDataAsset() ||
			(PangeaInitializer && PangeaInitializer->GetEffectiveCharacterProfile())))
		{
			// ACF's initializer performs this pass itself, regardless of component BeginPlay order.
			// Keep Super::BeginPlay for its difficulty hooks, ASC cache and health delegate.
			bAutoInitialize = false;
		}
	}

	if (GetExpForNextLevelCurve() == nullptr)
	{
		// ACF reads the experience for a level from a curve. Without one, the first point of experience runs to level 255.
		UCurveFloat* const Curve = NewObject<UCurveFloat>(this, NAME_None, RF_Transient);
		Curve->FloatCurve.AddKey(0.0f, 0.0f);
		Curve->FloatCurve.AddKey(255.0f, 255.0f * ExperiencePerLevel);
		SetExpForNextLevelCurve(Curve);
	}

	Super::BeginPlay();
}

void UPangeaGASStatisticsComponent::LoseExperience(const float Share)
{
	const int32 Loss = FMath::RoundToInt32(GetCurrentExp() * FMath::Clamp(Share, 0.0f, 1.0f));
	if (Loss > 0 && GetTotaleExpToNextLevel() > 0)
	{
		Super::AddExp_Implementation(-Loss);
	}
}

void UPangeaGASStatisticsComponent::AddExp_Implementation(const int32 Exp)
{
	const IPDTameableInterface* const Tameable = Cast<IPDTameableInterface>(GetOwner()->FindComponentByInterface(UPDTameableInterface::StaticClass()));
	if (Exp <= 0 || Tameable == nullptr || Tameable->GetTameState() != ETameState::Tamed)
	{
		return;
	}

	if (GetTotaleExpToNextLevel() <= 0)
	{
		// Saved before creatures had a level curve; the stored level is meaningless then.
		ForceSetLevel(1);
	}

	const int32 OldLevel = GetCurrentLevel();
	if (OldLevel >= MaxTamedLevel)
	{
		return;
	}

	// shortcut: one grant that is worth several levels can pass MaxTamedLevel; split it when such rewards exist.
	Super::AddExp_Implementation(Exp);

	UAbilitySystemComponent* const AbilitySystem = GetOwner()->FindComponentByClass<UAbilitySystemComponent>();
	const int32 LevelsGained = GetCurrentLevel() - OldLevel;
	const UACFPrimaryAttributeSet* const Primary = GetDefault<UACFPrimaryAttributeSet>();
	if (LevelsGained <= 0 || AbilitySystem == nullptr || !AbilitySystem->HasAttributeSetForAttribute(Primary->StrengthAttribute()))
	{
		return;
	}

	const FGameplayAttribute Strength = Primary->StrengthAttribute();
	const FGameplayAttribute Endurance = Primary->EnduranceAttribute();
	const FGameplayAttribute Constitution = Primary->ConstitutionAttribute();
	AbilitySystem->SetNumericAttributeBase(Strength, AbilitySystem->GetNumericAttributeBase(Strength) + StrengthPerLevel * LevelsGained);
	AbilitySystem->SetNumericAttributeBase(Endurance, AbilitySystem->GetNumericAttributeBase(Endurance) + EndurancePerLevel * LevelsGained);
	AbilitySystem->SetNumericAttributeBase(Constitution, AbilitySystem->GetNumericAttributeBase(Constitution) + ConstitutionPerLevel * LevelsGained);
}
