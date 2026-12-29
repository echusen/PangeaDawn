#include "Settings/PangeaStealthSettings.h"

float UPangeaStealthSettings::GetSightRangeShare(const bool bCrouched, const bool bProne) const
{
	if (bProne)
	{
		return ProneSightRange;
	}

	return bCrouched ? CrouchedSightRange : 1.0f;
}

float UPangeaStealthSettings::GetNoticeRate(const float Closeness, const float Speed, const bool bCrouched, const bool bProne) const
{
	float Rate = FMath::Lerp(SlowestNoticeRate, FastestNoticeRate, FMath::Square(Closeness));
	if (bProne)
	{
		Rate *= ProneNoticeRate;
	}
	else if (bCrouched)
	{
		Rate *= CrouchedNoticeRate;
	}

	if (Speed > RunSpeed)
	{
		Rate *= RunningNoticeRate;
	}
	else if (Speed < WalkSpeed)
	{
		Rate *= StandingStillNoticeRate;
	}

	return Rate;
}

float UPangeaStealthSettings::GetStepNoise(const float Speed, const bool bCrouched, const bool bProne) const
{
	if (Speed < WalkSpeed || bProne)
	{
		return 0.0f;
	}

	return bCrouched ? CrouchedNoise
					 : FMath::GetMappedRangeValueClamped(FVector2f(WalkSpeed, SprintSpeed), FVector2f(WalkingNoise, SprintingNoise), Speed);
}

float UPangeaStealthSettings::GetHearingRate(const float Distance, const float NoiseRange) const
{
	return NoiseRange > 0.0f ? LoudestHearingRate * FMath::Max(0.0f, 1.0f - Distance / NoiseRange) : 0.0f;
}
