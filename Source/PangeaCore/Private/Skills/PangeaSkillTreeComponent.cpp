#include "Skills/PangeaSkillTreeComponent.h"

#include "GameplayEffectTypes.h"

#include "ACFCCTypes.h"
#include "ACFGASStatisticsComponent.h"
#include "ACFRPGFunctionLibrary.h"
#include "Attributes/PangeaAttributeSet.h"
#include "Components/ACFAbilitySystemComponent.h"
#include "Components/ACFCharacterMovementComponent.h"
#include "Graph/ACFBaseSkillNode.h"
#include "Graph/ACFSkillTreeGraph.h"
#include "Progression/PangeaProgressionLibrary.h"
#include "Settings/PangeaProgressionSettings.h"

DEFINE_LOG_CATEGORY_STATIC(LogPangeaSkills, Log, All);

void UPangeaSkillTreeComponent::BeginPlay()
{
	Super::BeginPlay();

	TInlineComponentArray<UACFSkillTreeComponent*> Trees(GetOwner());
	for (UACFSkillTreeComponent* const Other : Trees)
	{
		if (Other != this)
		{
			Other->DestroyComponent();
		}
	}

	if (AttributeComp == nullptr || AbilityComp == nullptr)
	{
		UE_LOG(LogPangeaSkills, Warning, TEXT("%s has no statistics or no ability system, so it cannot learn skills."), *GetNameSafe(GetOwner()));
		return;
	}

	if (GetOwner()->HasAuthority())
	{
		AttributeComp->OnCharacterLevelUp.AddUniqueDynamic(this, &UPangeaSkillTreeComponent::HandleLevelUp);
	}

	AbilityComp->GetGameplayAttributeValueChangeDelegate(GetDefault<UPangeaAttributeSet>()->RunningAttribute())
		.AddUObject(this, &UPangeaSkillTreeComponent::HandleRunningChanged);
}

bool UPangeaSkillTreeComponent::CanLearnSkill(const FGameplayTag& SkillTreeTag, const FGuid& SkillNodeId, ECanUnlockSkillResult& OutResult)
{
	if (CanUnlockSkill(SkillTreeTag, SkillNodeId, OutResult))
	{
		return true;
	}

	// ACF checks the skills below last, so everything else is fine when it reports them.
	const UACFBaseSkillNode* const Node = GetSkillByIds(SkillTreeTag, SkillNodeId);
	if (OutResult != ECanUnlockSkillResult::ParentNodesNotActive || Node == nullptr)
	{
		return false;
	}

	for (const UAGSGraphNode* const Parent : Node->ParentNodes)
	{
		if (Parent != nullptr && IsSkillActive(Parent->GetNodeId()))
		{
			OutResult = ECanUnlockSkillResult::SkillUnlocked;
			return true;
		}
	}

	return false;
}

void UPangeaSkillTreeComponent::UnlockSkillFromTree_Implementation(const FGameplayTag& SkillTreeTag, const FGuid& SkillNodeId)
{
	ECanUnlockSkillResult Result;
	if (AbilityComp == nullptr || !CanLearnSkill(SkillTreeTag, SkillNodeId, Result))
	{
		return;
	}

	FSkillLevelData* const Known = SkillLevels.FindByPredicate([&SkillNodeId](const FSkillLevelData& Data) { return Data.SkillId == SkillNodeId; });
	if (Known != nullptr)
	{
		++Known->CurrentLevel;
	}
	else
	{
		SkillLevels.Emplace(SkillNodeId, 1);
	}

	const UACFBaseSkillNode& Node = *GetSkillByIds(SkillTreeTag, SkillNodeId);
	ApplySkill(SkillTreeTag, Node);
	AddSkillPoints(-Node.GetSkillToGrant().RequiredSkillPoint);
	BroadcastActiveSkillsChanged();
}

void UPangeaSkillTreeComponent::ApplySkill(const FGameplayTag& SkillTreeTag, const UACFBaseSkillNode& Node)
{
	const FGuid NodeId = Node.GetNodeId();
	if (const FAbilityHandlers* const Old = SkillHandlers.Find(NodeId))
	{
		UACFRPGFunctionLibrary::RemovesActiveGameplayEffectFromActor(Old->GEHandle, GetOwner());
		AbilityComp->ClearAbility(Old->GAHandle);
	}

	const FSkillConfig Skill = Node.GetSkillToGrant();
	const FActiveGameplayEffectHandle Effect = Skill.GameplayEffect.Effect
		? UACFRPGFunctionLibrary::AddGameplayEffectToActor(Skill.GameplayEffect, GetOwner())
		: FActiveGameplayEffectHandle();
	SkillHandlers.Add(NodeId, FAbilityHandlers(AbilityComp->GrantAbility(Skill.AbilityToGrant), Effect));

	if (!ActiveSkills.Contains(NodeId))
	{
		ActiveSkills.AddSkill(FSkillSaveData(NodeId, SkillTreeTag));
	}
}

void UPangeaSkillTreeComponent::OnComponentLoaded()
{
	if (AbilityComp == nullptr || !GetOwner()->HasAuthority())
	{
		return;
	}

	// The save only holds the levels. Attributes are saved without effects, so nothing counts twice.
	for (const FSkillLevelData& Learned : SkillLevels)
	{
		for (const UACFSkillTreeGraph* const Tree : SkillTrees)
		{
			const UACFBaseSkillNode* const Node = Tree != nullptr ? Tree->GetSkillNodeById(Learned.SkillId) : nullptr;
			if (Node != nullptr)
			{
				ApplySkill(Tree->GetSkillTreeTag(), *Node);
			}
		}
	}

	BroadcastActiveSkillsChanged();
	BroadcastSkillPointsChanged();
}

void UPangeaSkillTreeComponent::HandleLevelUp(const int32 NewLevel)
{
	const int32 Points = GetDefault<UPangeaProgressionSettings>()->SkillPointsPerLevel;
	if (Points <= 0)
	{
		return;
	}

	AddSkillPoints(Points);
	UPangeaProgressionLibrary::ShowNotification(GetOwner(),
		FText::Format(NSLOCTEXT("PangeaSkills", "NewPoints", "Level {0}. Skill points to spend: {1}"), FText::AsNumber(NewLevel), FText::AsNumber(GetSkillPoints())));
}

void UPangeaSkillTreeComponent::HandleRunningChanged(const FOnAttributeChangeData& Change)
{
	UACFCharacterMovementComponent* const Movement = GetOwner()->FindComponentByClass<UACFCharacterMovementComponent>();
	if (Movement == nullptr)
	{
		return;
	}

	if (SprintSpeed <= 0.0f)
	{
		JogSpeed = Movement->GetCharacterMaxSpeedByState(ELocomotionState::EJog);
		SprintSpeed = Movement->GetCharacterMaxSpeedByState(ELocomotionState::ESprint);
	}

	const float Scale = 1.0f + FMath::Max(0.0f, Change.NewValue) * GetDefault<UPangeaProgressionSettings>()->RunningSpeedPerPoint;
	const ELocomotionState State = Movement->GetTargetLocomotionState();
	Movement->SetLocomotionStateSpeed(ELocomotionState::EJog, JogSpeed * Scale, Movement->GetCharacterMaxSwimSpeedByState(ELocomotionState::EJog));
	Movement->SetLocomotionStateSpeed(
		ELocomotionState::ESprint, SprintSpeed * Scale, Movement->GetCharacterMaxSwimSpeedByState(ELocomotionState::ESprint));

	// ACF takes over a new speed only when the state changes.
	Movement->SetLocomotionState(ELocomotionState::EIdle);
	Movement->SetLocomotionState(State);
}
