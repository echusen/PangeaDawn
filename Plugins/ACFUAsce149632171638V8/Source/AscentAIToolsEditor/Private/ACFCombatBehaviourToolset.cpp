// Copyright (C) Developed by Pask, Published by Dark Tower Interactive SRL 2026. All Rights Reserved.

#include "ACFCombatBehaviourToolset.h"

#include "ACFAIToolsUtils.h"
#include "ACFActionCondition.h"
#include "ACFAITypes.h"
#include "ACFCombatBehaviorDataAsset.h"
#include "GameplayTagsManager.h"
#include "Kismet/KismetSystemLibrary.h"

namespace ACFCombatBehaviourToolsetImpl
{
	static const FName CombatStatesProperty = GET_MEMBER_NAME_CHECKED(UACFCombatBehaviorDataAsset, CombatStatesConfig);
	static const FName ActionsProperty = GET_MEMBER_NAME_CHECKED(UACFCombatBehaviorDataAsset, ActionByCombatState);

	static TSet<FName> TypedProperties()
	{
		return { CombatStatesProperty, ActionsProperty };
	}

	/** Accepts the C++ name ("EMeleeCombat"), the name without the E prefix, or the display name. */
	template <typename TEnum>
	static bool ParseEnum(const FString& Value, TEnum& OutValue, FString& OutError)
	{
		const UEnum* Enum = StaticEnum<TEnum>();
		const FString Trimmed = Value.TrimStartAndEnd();
		int64 Found = Enum->GetValueByNameString(Trimmed);
		if (Found == INDEX_NONE)
		{
			Found = Enum->GetValueByNameString(TEXT("E") + Trimmed);
		}
		if (Found == INDEX_NONE)
		{
			for (int32 Index = 0; Index < Enum->NumEnums() - 1; ++Index)
			{
				if (Enum->GetDisplayNameTextByIndex(Index).ToString().Equals(Trimmed, ESearchCase::IgnoreCase))
				{
					Found = Enum->GetValueByIndex(Index);
					break;
				}
			}
		}
		if (Found == INDEX_NONE)
		{
			TArray<FString> Names;
			for (int32 Index = 0; Index < Enum->NumEnums() - 1; ++Index)
			{
				Names.Add(Enum->GetNameStringByIndex(Index));
			}
			OutError = FString::Printf(TEXT("'%s' is not a %s value. Values: %s"), *Trimmed, *Enum->GetName(), *FString::Join(Names, TEXT(", ")));
			return false;
		}
		OutValue = static_cast<TEnum>(Found);
		return true;
	}

	template <typename TEnum>
	static FString EnumToString(TEnum Value)
	{
		return StaticEnum<TEnum>()->GetNameStringByValue(static_cast<int64>(Value));
	}

	static bool HasDistanceCondition(const TArray<UACFActionCondition*>& Conditions)
	{
		for (const UACFActionCondition* Condition : Conditions)
		{
			if (Cast<UACFDistanceActionCondition>(Condition))
			{
				return true;
			}
		}
		return false;
	}

	/** Builds the combat states of the spec onto the asset; errors are collected, never thrown. */
	static void ApplyCombatStates(UACFCombatBehaviorDataAsset* Behaviour, const FACFCombatBehaviourSpec& Spec, FACFToolReport& Report)
	{
		if (Spec.CombatStates.IsEmpty() && !Spec.bClearCombatStates)
		{
			return;
		}

		TArray<FAICombatStateConfig> States;
		TSet<EAICombatState> Seen;
		for (int32 Index = 0; Index < Spec.CombatStates.Num(); ++Index)
		{
			const FACFCombatStateSpec& StateSpec = Spec.CombatStates[Index];
			const FString Label = FString::Printf(TEXT("CombatStates[%d]"), Index);

			FAICombatStateConfig State;
			FString Error;
			if (!ParseEnum(StateSpec.CombatState, State.CombatState, Error))
			{
				Report.Errors.Add(FString::Printf(TEXT("%s: %s"), *Label, *Error));
				continue;
			}
			if (Seen.Contains(State.CombatState))
			{
				Report.Errors.Add(FString::Printf(TEXT("%s: combat state '%s' is configured twice; only the first entry is ever read"),
					*Label, *StateSpec.CombatState));
				continue;
			}
			Seen.Add(State.CombatState);

			if (!ParseEnum(StateSpec.LocomotionState, State.LocomotionState, Error))
			{
				Report.Errors.Add(FString::Printf(TEXT("%s: %s"), *Label, *Error));
				continue;
			}
			State.bOverrideRotationMode = StateSpec.bOverrideRotationMode;
			if (StateSpec.bOverrideRotationMode && !ParseEnum(StateSpec.RotationMode, State.RotationMode, Error))
			{
				Report.Errors.Add(FString::Printf(TEXT("%s: %s"), *Label, *Error));
				continue;
			}
			if (StateSpec.TriggerChancePercentage < 0.f || StateSpec.TriggerChancePercentage > 100.f)
			{
				Report.Errors.Add(FString::Printf(TEXT("%s: TriggerChancePercentage must be between 0 and 100"), *Label));
				continue;
			}
			State.TriggerChancePercentage = StateSpec.TriggerChancePercentage;

			TArray<UObject*> Conditions;
			if (!ACFAIToolsUtils::BuildInstancedObjects(Behaviour, UACFActionCondition::StaticClass(), StateSpec.Conditions,
					Label + TEXT(".Conditions"), Conditions, Report.AppliedProperties, Report.Errors))
			{
				continue;
			}
			for (UObject* Condition : Conditions)
			{
				State.Conditions.Add(CastChecked<UACFActionCondition>(Condition));
			}

			if (State.Conditions.IsEmpty() && StateSpec.TriggerChancePercentage >= 100.f && Index < Spec.CombatStates.Num() - 1)
			{
				Report.Warnings.Add(FString::Printf(TEXT("%s ('%s') has no condition and always triggers, so the states listed after it can never be entered"),
					*Label, *StateSpec.CombatState));
			}
			States.Add(State);
		}

		if (!Report.Errors.IsEmpty())
		{
			return;
		}
		Behaviour->CombatStatesConfig = States;
		Report.AppliedProperties.Add(CombatStatesProperty.ToString());
	}

	static void ApplyActions(UACFCombatBehaviorDataAsset* Behaviour, const FACFCombatBehaviourSpec& Spec, FACFToolReport& Report)
	{
		if (Spec.Actions.IsEmpty() && !Spec.bClearActions)
		{
			return;
		}

		TMap<EAICombatState, FActionsChances> ByState;
		for (int32 Index = 0; Index < Spec.Actions.Num(); ++Index)
		{
			const FACFCombatActionSpec& ActionSpec = Spec.Actions[Index];
			const FString Label = FString::Printf(TEXT("Actions[%d]"), Index);

			EAICombatState State = EAICombatState::EMeleeCombat;
			FString Error;
			if (!ParseEnum(ActionSpec.CombatState, State, Error))
			{
				Report.Errors.Add(FString::Printf(TEXT("%s: %s"), *Label, *Error));
				continue;
			}

			FActionChances Action;
			if (!ParseEnum(ActionSpec.AllowedFromDirection, Action.AllowedFromDirection, Error)
				|| !ParseEnum(ActionSpec.Priority, Action.Priority, Error))
			{
				Report.Errors.Add(FString::Printf(TEXT("%s: %s"), *Label, *Error));
				continue;
			}
			Action.ActionTag = UGameplayTagsManager::Get().RequestGameplayTag(FName(*ActionSpec.ActionTag.TrimStartAndEnd()), false);
			if (!Action.ActionTag.IsValid())
			{
				Report.Errors.Add(FString::Printf(TEXT("%s: ActionTag '%s' is not a registered GameplayTag"), *Label, *ActionSpec.ActionTag));
				continue;
			}
			if (ActionSpec.Weight <= 0.f)
			{
				Report.Errors.Add(FString::Printf(TEXT("%s: Weight must be above zero or the action is never picked"), *Label));
				continue;
			}
			Action.Weight = ActionSpec.Weight;
			Action.BTWaitTime = ActionSpec.BTWaitTime;
			Action.bRequiresTicket = ActionSpec.bRequiresTicket;
			Action.TicketDuration = ActionSpec.TicketDuration;

			ByState.FindOrAdd(State).PossibleActions.Add(Action);
		}

		if (!Report.Errors.IsEmpty())
		{
			return;
		}
		Behaviour->ActionByCombatState = ByState;
		Report.AppliedProperties.Add(ActionsProperty.ToString());
	}

	/** Checks that reads the asset as a whole, after states and actions have been written. */
	static void CheckConsistency(const UACFCombatBehaviorDataAsset* Behaviour, FACFToolReport& Report)
	{
		if (Behaviour->CombatStatesConfig.IsEmpty())
		{
			Report.Warnings.Add(TEXT("CombatStatesConfig is empty; the AI always falls back to its default combat state"));
		}
		else if (!Behaviour->CombatStatesConfig.Contains(Behaviour->DefaultCombatState))
		{
			Report.Warnings.Add(FString::Printf(TEXT("the default combat state '%s' has no configuration, so it gets no locomotion and no ideal distance"),
				*EnumToString(Behaviour->DefaultCombatState)));
		}

		for (const TPair<EAICombatState, FActionsChances>& Pair : Behaviour->ActionByCombatState)
		{
			if (!Behaviour->CombatStatesConfig.Contains(Pair.Key))
			{
				Report.Warnings.Add(FString::Printf(TEXT("there are actions for '%s' but no configuration for that state, so they can never run"),
					*EnumToString(Pair.Key)));
			}
			if (Pair.Value.PossibleActions.IsEmpty())
			{
				Report.Warnings.Add(FString::Printf(TEXT("the actions of '%s' are empty"), *EnumToString(Pair.Key)));
			}
		}
		for (const FAICombatStateConfig& State : Behaviour->CombatStatesConfig)
		{
			if (!HasDistanceCondition(State.Conditions))
			{
				Report.Warnings.Add(FString::Printf(TEXT("'%s' has no ACFDistanceActionCondition, so the state has no ideal distance and the agent cannot approach or keep away in it"),
					*EnumToString(State.CombatState)));
			}
			const FActionsChances* Actions = Behaviour->ActionByCombatState.Find(State.CombatState);
			const bool bNeedsActions = State.CombatState == EAICombatState::EMeleeCombat || State.CombatState == EAICombatState::ERangedCombat;
			if (bNeedsActions && (!Actions || Actions->PossibleActions.IsEmpty()))
			{
				Report.Warnings.Add(FString::Printf(TEXT("'%s' is configured but has no action, so the AI enters it and does nothing"),
					*EnumToString(State.CombatState)));
			}
		}
	}

	static FACFToolReport Run(const FACFCombatBehaviourSpec& Spec, bool bSave)
	{
		UClass* Class = UACFCombatBehaviorDataAsset::StaticClass();
		if (!Spec.DataAssetClass.IsEmpty())
		{
			FString Error;
			Class = ACFAIToolsUtils::ResolveClass(UACFCombatBehaviorDataAsset::StaticClass(), Spec.DataAssetClass, Error);
			if (!Class)
			{
				FACFToolReport Report;
				Report.Errors.Add(Error);
				return Report;
			}
		}

		return ACFAIToolsUtils::RunDataAssetRequest(Spec.AssetPath, Class, Spec.bOverwriteExisting, bSave, [&Spec](UObject* Target, FACFToolReport& Report)
		{
			UACFCombatBehaviorDataAsset* Behaviour = CastChecked<UACFCombatBehaviorDataAsset>(Target);
			ACFAIToolsUtils::ApplyProperties(Behaviour, Spec.Properties, TypedProperties(), FString(), Report.AppliedProperties, Report.Errors);
			ApplyCombatStates(Behaviour, Spec, Report);
			ApplyActions(Behaviour, Spec, Report);
			if (Report.Errors.IsEmpty())
			{
				CheckConsistency(Behaviour, Report);
			}
		});
	}
}

TArray<FACFToolPropertyInfo> UACFCombatBehaviourToolset::DescribeCombatBehaviour()
{
	return ACFAIToolsUtils::DescribeProperties(UACFCombatBehaviorDataAsset::StaticClass(), ACFCombatBehaviourToolsetImpl::TypedProperties());
}

TArray<FACFToolClassInfo> UACFCombatBehaviourToolset::ListConditionClasses()
{
	return ACFAIToolsUtils::CollectClasses(UACFActionCondition::StaticClass());
}

TArray<FACFToolPropertyInfo> UACFCombatBehaviourToolset::DescribeConditionClass(const FString& Class)
{
	FString Error;
	UClass* Resolved = ACFAIToolsUtils::ResolveClass(UACFActionCondition::StaticClass(), Class, Error);
	if (!Resolved)
	{
		UKismetSystemLibrary::RaiseScriptError(Error);
		return {};
	}
	return ACFAIToolsUtils::DescribeProperties(Resolved, {});
}

FACFCombatBehaviourSpec UACFCombatBehaviourToolset::ExportCombatBehaviour(const FString& BehaviourPath)
{
	using namespace ACFCombatBehaviourToolsetImpl;

	FACFCombatBehaviourSpec Spec;
	FString Package, Error;
	if (!ACFAIToolsUtils::SplitAssetPath(BehaviourPath, Package, Spec.AssetPath, Error))
	{
		UKismetSystemLibrary::RaiseScriptError(Error);
		return Spec;
	}
	const UACFCombatBehaviorDataAsset* Behaviour = Cast<UACFCombatBehaviorDataAsset>(ACFAIToolsUtils::FindExistingAsset(Package, Spec.AssetPath));
	if (!Behaviour)
	{
		UKismetSystemLibrary::RaiseScriptError(FString::Printf(TEXT("'%s' is not a combat behaviour Data Asset"), *BehaviourPath));
		return Spec;
	}

	if (Behaviour->GetClass() != UACFCombatBehaviorDataAsset::StaticClass())
	{
		Spec.DataAssetClass = Behaviour->GetClass()->GetPathName();
	}
	Spec.bOverwriteExisting = true;
	Spec.Properties = ACFAIToolsUtils::ExportChangedProperties(Behaviour, Behaviour->GetClass()->GetDefaultObject(), TypedProperties());

	for (const FAICombatStateConfig& State : Behaviour->CombatStatesConfig)
	{
		FACFCombatStateSpec StateSpec;
		StateSpec.CombatState = EnumToString(State.CombatState);
		StateSpec.TriggerChancePercentage = State.TriggerChancePercentage;
		StateSpec.LocomotionState = EnumToString(State.LocomotionState);
		StateSpec.bOverrideRotationMode = State.bOverrideRotationMode;
		StateSpec.RotationMode = EnumToString(State.RotationMode);
		for (const UACFActionCondition* Condition : State.Conditions)
		{
			if (Condition)
			{
				StateSpec.Conditions.Add(ACFAIToolsUtils::ExportInstancedObject(Condition));
			}
		}
		Spec.CombatStates.Add(StateSpec);
	}

	for (const TPair<EAICombatState, FActionsChances>& Pair : Behaviour->ActionByCombatState)
	{
		for (const FActionChances& Action : Pair.Value.PossibleActions)
		{
			FACFCombatActionSpec ActionSpec;
			ActionSpec.CombatState = EnumToString(Pair.Key);
			ActionSpec.ActionTag = Action.ActionTag.IsValid() ? Action.ActionTag.ToString() : FString();
			ActionSpec.Weight = Action.Weight;
			ActionSpec.BTWaitTime = Action.BTWaitTime;
			ActionSpec.AllowedFromDirection = EnumToString(Action.AllowedFromDirection);
			ActionSpec.Priority = EnumToString(Action.Priority);
			ActionSpec.bRequiresTicket = Action.bRequiresTicket;
			ActionSpec.TicketDuration = Action.TicketDuration;
			Spec.Actions.Add(ActionSpec);
		}
	}
	return Spec;
}

FACFToolReport UACFCombatBehaviourToolset::ValidateCombatBehaviour(const FACFCombatBehaviourSpec& Spec)
{
	return ACFAIToolsUtils::Finish(ACFCombatBehaviourToolsetImpl::Run(Spec, false), false);
}

FACFToolReport UACFCombatBehaviourToolset::SaveCombatBehaviour(const FACFCombatBehaviourSpec& Spec)
{
	return ACFAIToolsUtils::SaveChecked([&Spec](bool bSave) { return ACFCombatBehaviourToolsetImpl::Run(Spec, bSave); });
}
