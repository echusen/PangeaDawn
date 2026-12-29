#include "Logic/PangeaSenseMath.h"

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

		return NoticeRate * AngleRate * ShareRate * Input.Light;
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

bool FPangeaBelief::IsOnlySmelled() const
{
	// Detected as well: a faint sound on top of the scent does not tell the creature who is there.
	const bool bUnsure = State == EPangeaBeliefState::Suspected || State == EPangeaBeliefState::Detected;
	return bUnsure && StrongestSense == EPangeaSense::Smell && Target.IsValid();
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
