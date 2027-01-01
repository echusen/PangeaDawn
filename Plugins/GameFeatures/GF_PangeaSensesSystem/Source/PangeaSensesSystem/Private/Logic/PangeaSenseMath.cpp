#include "Logic/PangeaSenseMath.h"

#include "Engine/SkeletalMesh.h"
#include "ReferenceSkeleton.h"

#include "Settings/PangeaSensesSettings.h"
#include "Settings/PangeaStealthSettings.h"

namespace PangeaSenseMath
{
	float GetVisibleRange(const FPangeaSightInput& Input)
	{
		const float Posture = GetDefault<UPangeaStealthSettings>()->GetSightRangeShare(Input.bCrouched, Input.bProne);
		return Input.SightRange * Posture * (Input.Angle > Input.FocalHalfAngle ? GetDefault<UPangeaSensesSettings>()->PeripheralRange : 1.0f);
	}

	float GetSightRate(const FPangeaSightInput& Input)
	{
		const float Range = GetVisibleRange(Input);
		if (Input.Distance >= Range || Input.Angle > FMath::Max(Input.FocalHalfAngle, Input.PeripheralHalfAngle) || Input.VisibleShare <= 0.0f)
		{
			return 0.0f;
		}

		const UPangeaSensesSettings* const Settings = GetDefault<UPangeaSensesSettings>();
		const float NoticeRate =
			GetDefault<UPangeaStealthSettings>()->GetNoticeRate(1.0f - Input.Distance / Range, Input.Speed, Input.bCrouched, Input.bProne);
		const float AngleRate = Input.Angle > Input.FocalHalfAngle ? Settings->PeripheralRate : 1.0f;
		// A head above a wall is enough to be seen, only slower.
		const float ShareRate = FMath::Lerp(Settings->PartlyHiddenRate, 1.0f, Input.VisibleShare);

		const float Expectation = Input.bExpected ? Settings->ExpectedNoticeBonus : 1.0f;

		return NoticeRate * AngleRate * ShareRate * Input.Light * Settings->CreatureNoticeSpeed * Expectation;
	}

	int32 FindHeadBone(const FReferenceSkeleton& Skeleton)
	{
		// Bones are sorted from the root outwards, so a bone on the head never comes first.
		return Skeleton.GetRawRefBoneInfo().IndexOfByPredicate([](const FMeshBoneInfo& Bone) { return Bone.Name.ToString().Contains(TEXT("head")); });
	}

	TArray<int32> FindNeck(const FReferenceSkeleton& Skeleton)
	{
		TArray<int32> Neck;
		int32 Bone = FindHeadBone(Skeleton);
		while (Bone != INDEX_NONE && (Neck.IsEmpty() || Skeleton.GetBoneName(Bone).ToString().Contains(TEXT("neck"))))
		{
			Neck.Insert(Bone, 0);
			Bone = Skeleton.GetParentIndex(Bone);
		}

		return Neck;
	}

	FVector GetHeadForward(const USkeletalMesh& Mesh, const int32 HeadBone, const FQuat& BodyFromMesh)
	{
		const FVector BodyForward = BodyFromMesh.UnrotateVector(FVector::ForwardVector);
		return FTransform(Mesh.GetComposedRefPoseMatrix(HeadBone)).GetRotation().UnrotateVector(BodyForward);
	}

	bool GetLook(const FVector& ToTarget, const float Closest, FRotator& OutLook)
	{
		const double FarthestBack = 130.0;
		const FRotator Direction = ToTarget.Rotation();
		if (ToTarget.SizeSquared2D() < FMath::Square(Closest) || FMath::Abs(Direction.Yaw) > FarthestBack)
		{
			return false;
		}

		const UPangeaSensesSettings* const Settings = GetDefault<UPangeaSensesSettings>();
		OutLook.Yaw = FMath::Clamp(Direction.Yaw, -Settings->MaxHeadTurn, Settings->MaxHeadTurn);
		OutLook.Pitch = FMath::Clamp(Direction.Pitch, -Settings->MaxHeadTilt, Settings->MaxHeadTilt);
		OutLook.Roll = 0.0;
		return true;
	}

	FQuat GetNeckStep(const FVector& Facing, const FRotator& Look, const float Weight, const int32 Bones)
	{
		// The nearer a head hangs to straight down, the less it says about left and right.
		const double SureLevelShare = 0.3;
		FRotator From = Facing.Rotation();
		From.Yaw *= FMath::Min(1.0, Facing.Size2D() / SureLevelShare);

		// An idle animation may already look the other way; a neck does not bend farther than this from any pose.
		const double MaxBend = UE_DOUBLE_HALF_PI;
		FQuat Total = Look.Quaternion() * From.Quaternion().Inverse();
		Total.EnforceShortestArcWith(FQuat::Identity);
		const double Share = Weight * MaxBend / FMath::Max(MaxBend, Total.GetAngle());
		return FQuat::Slerp(FQuat::Identity, Total, Share / Bones);
	}

	float GetVibrationRange(const float SpeciesRange, const float BodyRadius)
	{
		const float PersonRadius = 34.0f;
		const float HeaviestShare = 4.0f;
		return SpeciesRange * FMath::Clamp(BodyRadius / PersonRadius, 1.0f, HeaviestShare);
	}

	bool IsWorthAGlance(const float GlancedFrom, const float Distance)
	{
		return GlancedFrom <= 0.0f || Distance < 0.5f * GlancedFrom;
	}

	float GetUneaseRate(const float Distance, const float TimidDistance, const float Nerve)
	{
		if (TimidDistance <= 0.0f || Distance >= TimidDistance)
		{
			return 0.0f;
		}

		const float ShortestNerve = 0.1f;
		const float Closest = GetDefault<UPangeaSensesSettings>()->UneaseUpClose;
		return FMath::Lerp(1.0f, Closest, 1.0f - Distance / TimidDistance) / FMath::Max(ShortestNerve, Nerve);
	}

	float GetLostConfidence(const float Confidence, const FPangeaThresholds& Thresholds)
	{
		return FMath::Min(Confidence, 0.5f * (Thresholds.Suspect + Thresholds.Detect));
	}

	float GetStepNoise(const float Speed, const bool bCrouched, const bool bProne)
	{
		return GetDefault<UPangeaStealthSettings>()->GetStepNoise(Speed, bCrouched, bProne);
	}

	float GetHearingRate(const float Distance, const float NoiseRange)
	{
		return GetDefault<UPangeaStealthSettings>()->GetHearingRate(Distance, NoiseRange);
	}

	float GetPuffRadius(const float Age)
	{
		const UPangeaSensesSettings* const Settings = GetDefault<UPangeaSensesSettings>();
		return Settings->ScentStartSize + Settings->ScentGrowth * FMath::Max(0.0f, Age);
	}

	FLinearColor GetFoliageWind(const FVector& Wind, const FVector& WindPath)
	{
		const UPangeaSensesSettings* const Settings = GetDefault<UPangeaSensesSettings>();
		const double Share = FMath::Min(1.0, Wind.Size2D() / FMath::Max(1.0f, Settings->FastestWind));

		// The root lets a light breeze show too; most of the time there is nothing stronger.
		const FVector Bend = Wind.GetSafeNormal2D() * FMath::Sqrt(Share);
		const FVector Gusts = WindPath / FMath::Max(1.0f, Settings->GustSize);
		return FLinearColor(Bend.X, Bend.Y, FMath::Frac(Gusts.X), FMath::Frac(Gusts.Y));
	}

	float GetPuffStrength(const float Strength, const float Age)
	{
		return Strength * FMath::Clamp(1.0f - Age / GetDefault<UPangeaSensesSettings>()->ScentSeconds, 0.0f, 1.0f);
	}

	float GetScentInPuff(const float PuffStrength, const float PuffRadius, const float Distance)
	{
		return PuffRadius > 0.0f ? PuffStrength * FMath::Max(0.0f, 1.0f - FMath::Square(Distance / PuffRadius)) : 0.0f;
	}

	float GetSmellRate(const float Scent, const float Nose)
	{
		const float Perceived = Scent * Nose;
		const UPangeaSensesSettings* const Settings = GetDefault<UPangeaSensesSettings>();
		return Perceived > Settings->FaintestScent ? Settings->FreshScentRate * FMath::Min(1.0f, Perceived) : 0.0f;
	}

	float GetSenseLimit(const EPangeaSense Sense)
	{
		switch (Sense)
		{
			case EPangeaSense::Hearing:
				return GetDefault<UPangeaSensesSettings>()->HearingLimit;
			case EPangeaSense::Smell:
				return GetDefault<UPangeaSensesSettings>()->SmellLimit;
			case EPangeaSense::Vibration:
				return GetDefault<UPangeaSensesSettings>()->VibrationLimit;
			default:
				return 1.0f;
		}
	}

	float GetGraceSeconds(const EPangeaSense Sense)
	{
		switch (Sense)
		{
			case EPangeaSense::Sight:
				return 1.5f;
			case EPangeaSense::Hearing:
				return 2.0f;
			case EPangeaSense::Smell:
				return 4.0f;
			case EPangeaSense::Pain:
			case EPangeaSense::Told:
				return 5.0f;
			default:
				return 1.0f;
		}
	}

	float Fuse(const FPangeaBelief& Belief)
	{
		const float BonusPerSense = GetDefault<UPangeaSensesSettings>()->AgreementBonus;
		float Strongest = 0.0f;
		int32 Agreeing = 0;
		for (int32 Index = 0; Index < FPangeaBelief::SenseCount; ++Index)
		{
			Strongest = FMath::Max(Strongest, Belief.SenseConfidence[Index]);
			Agreeing += Belief.IsActive(static_cast<EPangeaSense>(Index)) && Belief.SenseConfidence[Index] > 0.0f ? 1 : 0;
		}

		// Many vague signs together are still no certainty.
		const float NearlySure = 0.9f;
		return FMath::Max(Strongest, FMath::Min(NearlySure, Strongest + BonusPerSense * FMath::Max(0, Agreeing - 1)));
	}

	EPangeaBeliefState GetNextState(const EPangeaBeliefState State, const float Confidence, const bool bSensed, const FPangeaThresholds& Thresholds)
	{
		const bool bKnown = State == EPangeaBeliefState::Lost || State == EPangeaBeliefState::Remembered;
		if (!bSensed)
		{
			if (State == EPangeaBeliefState::Detected || State == EPangeaBeliefState::Tracked)
			{
				return EPangeaBeliefState::Lost;
			}

			if (Confidence < Thresholds.Suspect)
			{
				return bKnown ? EPangeaBeliefState::Remembered : EPangeaBeliefState::Unaware;
			}

			return State;
		}

		if (Confidence >= Thresholds.Track || (State == EPangeaBeliefState::Tracked && Confidence >= Thresholds.Detect))
		{
			return EPangeaBeliefState::Tracked;
		}

		if (Confidence >= Thresholds.Detect)
		{
			return EPangeaBeliefState::Detected;
		}

		if (Confidence >= Thresholds.Suspect)
		{
			// A faint sign does not turn a hunt back into a suspicion.
			return State == EPangeaBeliefState::Lost ? State : EPangeaBeliefState::Suspected;
		}

		return bKnown ? EPangeaBeliefState::Remembered : EPangeaBeliefState::Unaware;
	}

	float GetThreat(const FPangeaBelief& Belief, const float Damage, const float Approach)
	{
		if (Belief.Relation == EPangeaRelation::Friend || Belief.Relation == EPangeaRelation::Evidence)
		{
			return 0.0f;
		}

		int32 ActiveSenses = 0;
		for (int32 Index = 0; Index < FPangeaBelief::SenseCount; ++Index)
		{
			ActiveSenses += Belief.IsActive(static_cast<EPangeaSense>(Index)) ? 1 : 0;
		}

		const float RelationWeight = Belief.Relation == EPangeaRelation::Enemy ? 1.0f : 0.3f;
		const float FastApproach = 500.0f;
		return FMath::Clamp(0.35f * Belief.Confidence + 0.3f * FMath::Min(1.0f, Damage) + 0.05f * FMath::Min(3, ActiveSenses) + 0.1f * RelationWeight
				+ 0.1f * FMath::Clamp(Approach / FastApproach, 0.0f, 1.0f),
			0.0f,
			1.0f);
	}
} // namespace PangeaSenseMath

bool FPangeaBelief::IsActive(const EPangeaSense Sense) const
{
	return SecondsSinceSense[static_cast<int32>(Sense)] <= PangeaSenseMath::GetGraceSeconds(Sense);
}

bool FPangeaBelief::IsSensed() const
{
	for (int32 Index = 0; Index < SenseCount; ++Index)
	{
		if (IsActive(static_cast<EPangeaSense>(Index)))
		{
			return true;
		}
	}

	return false;
}

bool FPangeaBelief::HasContact() const
{
	if (State != EPangeaBeliefState::Tracked && State != EPangeaBeliefState::Lost)
	{
		return IsSensed();
	}

	for (int32 Index = 0; Index < SenseCount; ++Index)
	{
		const EPangeaSense Sense = static_cast<EPangeaSense>(Index);
		if (Sense != EPangeaSense::Smell && IsActive(Sense))
		{
			return true;
		}
	}

	return false;
}

bool FPangeaBelief::IsExpected(const float SuspectAt) const
{
	if (State == EPangeaBeliefState::Lost)
	{
		return true;
	}

	for (int32 Index = 0; Index < SenseCount; ++Index)
	{
		if (static_cast<EPangeaSense>(Index) != EPangeaSense::Sight && SenseConfidence[Index] >= SuspectAt)
		{
			return true;
		}
	}

	return false;
}

bool FPangeaBelief::IsOnlySmelled() const
{
	// Detected as well: a faint sound on top of the scent does not tell the creature who is there.
	const bool bUnsure = State == EPangeaBeliefState::Suspected || State == EPangeaBeliefState::Detected;
	return bUnsure && StrongestSense == EPangeaSense::Smell && !IsActive(EPangeaSense::Sight) && Target.IsValid();
}

float FPangeaBelief::GetHeardUnseen() const
{
	if (IsActive(EPangeaSense::Sight))
	{
		return 0.0f;
	}

	float Heard = 0.0f;
	for (const EPangeaSense Sense : { EPangeaSense::Hearing, EPangeaSense::Vibration })
	{
		Heard = FMath::Max(Heard, IsActive(Sense) ? SenseConfidence[static_cast<int32>(Sense)] : 0.0f);
	}

	return Heard;
}

bool FPangeaBelief::IsEmpty() const
{
	for (const float Sense : SenseConfidence)
	{
		if (Sense > 0.0f)
		{
			return false;
		}
	}

	return SecondsInView <= 0.0f;
}

EPangeaMood FPangeaEmotions::GetMood(const int32 Enemies) const
{
	const float Noticeable = 0.2f;
	const float PanicFear = GetDefault<UPangeaSensesSettings>()->PanicFear;
	const float Strongest = FMath::Max(FMath::Max(Fear, Aggression), FMath::Max(Curiosity, Alertness));
	if (Fear >= PanicFear && Enemies > 1)
	{
		return EPangeaMood::Panicked;
	}

	if (Strongest < Noticeable)
	{
		return EPangeaMood::Calm;
	}

	if (Strongest == Fear)
	{
		return EPangeaMood::Afraid;
	}

	if (Strongest == Aggression)
	{
		return EPangeaMood::Aggressive;
	}

	return Strongest == Curiosity ? EPangeaMood::Curious : EPangeaMood::Alert;
}
