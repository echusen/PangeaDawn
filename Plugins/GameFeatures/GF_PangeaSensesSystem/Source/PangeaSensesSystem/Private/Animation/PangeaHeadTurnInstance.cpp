#include "Animation/PangeaHeadTurnInstance.h"

#include "Animation/AnimInstanceProxy.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/Character.h"

#include "Components/PangeaSensesComponent.h"
#include "Logic/PangeaSenseMath.h"
#include "Settings/PangeaSensesSettings.h"

/** The part that runs on the animation threads. The instance fills it on the game thread, before each evaluation. */
struct FPangeaHeadTurnProxy : public FAnimInstanceProxy
{
	explicit FPangeaHeadTurnProxy(UAnimInstance* const Instance)
		: FAnimInstanceProxy(Instance)
	{
	}

	virtual bool Evaluate(FPoseContext& Output) override
	{
		EvaluateAnimationNode(Output);
		if (Weight > 0.0f)
		{
			TurnHead(Output.Pose);
		}

		return true;
	}

	/** Bones of the mesh from the body to the head. */
	TArray<int32> Neck;
	FVector HeadForward = FVector::ForwardVector;
	FQuat BodyFromMesh = FQuat::Identity;
	FRotator Look = FRotator::ZeroRotator;
	float Weight = 0.0f;

private:
	void TurnHead(FCompactPose& Pose) const
	{
		const FBoneContainer& Bones = Pose.GetBoneContainer();
		TArray<FCompactPoseBoneIndex, TInlineAllocator<8>> Chain;
		for (const int32 Bone : Neck)
		{
			// Far away the mesh may drop bones.
			const FCompactPoseBoneIndex Index = Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Bone));
			if (!Pose.IsValidIndex(Index))
			{
				return;
			}

			Chain.Add(Index);
		}

		if (Chain.IsEmpty())
		{
			return;
		}

		FQuat BodyFromParent = BodyFromMesh;
		TArray<FCompactPoseBoneIndex, TInlineAllocator<32>> Spine;
		for (FCompactPoseBoneIndex Bone = Pose.GetParentBoneIndex(Chain[0]); Bone != INDEX_NONE; Bone = Pose.GetParentBoneIndex(Bone))
		{
			Spine.Add(Bone);
		}

		for (int32 Index = Spine.Num() - 1; Index >= 0; --Index)
		{
			BodyFromParent *= Pose[Spine[Index]].GetRotation();
		}

		FQuat BodyFromHead = BodyFromParent;
		for (const FCompactPoseBoneIndex Bone : Chain)
		{
			BodyFromHead *= Pose[Bone].GetRotation();
		}

		// Every bone turns by the same step on top of the turn of its parent, so the last one, the head, ends at the look.
		const FQuat Step = PangeaSenseMath::GetNeckStep(BodyFromHead.RotateVector(HeadForward), Look, Weight, Chain.Num());
		const FQuat ParentFromBody = BodyFromParent.Inverse();
		const FQuat LocalStep = ParentFromBody * Step * BodyFromParent;
		FQuat ParentFromBone = FQuat::Identity;
		FQuat Turn = FQuat::Identity;
		FQuat TurnedParent = FQuat::Identity;
		for (const FCompactPoseBoneIndex Bone : Chain)
		{
			ParentFromBone *= Pose[Bone].GetRotation();
			Turn = LocalStep * Turn;
			const FQuat Turned = Turn * ParentFromBone;
			Pose[Bone].SetRotation((TurnedParent.Inverse() * Turned).GetNormalized());
			TurnedParent = Turned;
		}
	}
};

FAnimInstanceProxy* UPangeaHeadTurnInstance::CreateAnimInstanceProxy()
{
	return new FPangeaHeadTurnProxy(this);
}

void UPangeaHeadTurnInstance::UpdateNeck()
{
	const USkeletalMesh* const Mesh = GetSkelMeshComponent()->GetSkeletalMeshAsset();
	if (NeckMesh == Mesh)
	{
		return;
	}

	NeckMesh = Mesh;
	NeckBone = NAME_None;
	FPangeaHeadTurnProxy& Proxy = GetProxyOnGameThread<FPangeaHeadTurnProxy>();
	Proxy.Neck.Reset();

	// The Animation Blueprint editor shows the mesh without a creature.
	const ACharacter* const Creature = Cast<ACharacter>(GetOwningActor());
	Senses = Creature != nullptr ? Creature->FindComponentByClass<UPangeaSensesComponent>() : nullptr;
	if (!Senses.IsValid() || Mesh == nullptr)
	{
		return;
	}

	Proxy.Neck = PangeaSenseMath::FindNeck(Mesh->GetRefSkeleton());
	if (Proxy.Neck.IsEmpty())
	{
		return;
	}

	NeckBone = Mesh->GetRefSkeleton().GetBoneName(Proxy.Neck[0]);
	Proxy.BodyFromMesh = Creature->GetBaseRotationOffset();
	Proxy.HeadForward = PangeaSenseMath::GetHeadForward(*Mesh, Proxy.Neck.Last(), Proxy.BodyFromMesh);
}

void UPangeaHeadTurnInstance::NativeUpdateAnimation(const float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);

	UpdateNeck();

	const float ShortestTurn = 0.05f;
	const float TurnSeconds = FMath::Max(ShortestTurn, GetDefault<UPangeaSensesSettings>()->HeadTurnSeconds);
	const bool bMontage = IsMontagePlaying();
	FRotator Wanted = FRotator::ZeroRotator;
	const bool bLooks = !bMontage && FindLook(Wanted);
	if (bLooks)
	{
		// At this speed the head has made up 95 % of a jump of the target after TurnSeconds.
		const float CatchUp = 3.0f;
		Look = Weight > 0.0f ? FMath::RInterpTo(Look, Wanted, DeltaSeconds, CatchUp / TurnSeconds) : Wanted;
	}

	// The head has to be free again before a bite lands.
	const float MontageFadeSeconds = 0.15f;
	const float FadeSeconds = bMontage ? FMath::Min(MontageFadeSeconds, TurnSeconds) : TurnSeconds;
	Weight = FMath::FInterpConstantTo(Weight, bLooks ? 1.0f : 0.0f, DeltaSeconds, 1.0f / FadeSeconds);

	FPangeaHeadTurnProxy& Proxy = GetProxyOnGameThread<FPangeaHeadTurnProxy>();
	Proxy.Look = Look;
	Proxy.Weight = FMath::SmoothStep(0.0f, 1.0f, Weight);
}

bool UPangeaHeadTurnInstance::IsMontagePlaying() const
{
	const UAnimInstance* const Animation = GetSkelMeshComponent()->GetAnimInstance();
	return Animation != nullptr && Animation->IsAnyMontagePlaying();
}

bool UPangeaHeadTurnInstance::FindLook(FRotator& OutLook) const
{
	FVector Target;
	if (NeckBone.IsNone() || !Senses.IsValid() || !Senses->GetLookTarget(Target))
	{
		return false;
	}

	const ACharacter* const Creature = CastChecked<ACharacter>(GetOwningActor());
	const FVector ToTarget = Creature->GetActorTransform().InverseTransformVectorNoScale(Target - GetSkelMeshComponent()->GetSocketLocation(NeckBone));
	return PangeaSenseMath::GetLook(ToTarget, Creature->GetSimpleCollisionRadius(), OutLook);
}
