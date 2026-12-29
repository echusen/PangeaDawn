#include "Minigame/PangeaStruggleRound.h"

#include "Settings/PangeaTamingSettings.h"

bool FPangeaStruggleRound::Advance(const float Seconds, const float NextKey)
{
	if (IsWon() || IsLost())
	{
		return false;
	}

	Clock += FMath::Max(0.0f, Seconds);
	if (bPulling)
	{
		if (Clock < GetPullSeconds())
		{
			return false;
		}

		++Misses;
		Rest();
		return true;
	}

	if (Clock >= GetDefault<UPangeaTamingSettings>()->RestSeconds)
	{
		// Skip the last key, so every pull looks and feels different from the one before.
		const int32 KeyCount = static_cast<int32>(EPangeaStruggleKey::Count);
		const int32 Choices = Key == EPangeaStruggleKey::Count ? KeyCount : KeyCount - 1;
		int32 Choice = FMath::Clamp(FMath::FloorToInt(NextKey * Choices), 0, Choices - 1);
		if (Choice >= static_cast<int32>(Key))
		{
			++Choice;
		}

		Key = static_cast<EPangeaStruggleKey>(Choice);
		bPulling = true;
		Clock = 0.0f;
	}

	return false;
}

bool FPangeaStruggleRound::Press(const EPangeaStruggleKey PressedKey)
{
	if (!bPulling || IsWon() || IsLost())
	{
		return false;
	}

	const bool bRight = PressedKey == Key;
	++(bRight ? Hits : Misses);
	Rest();
	return bRight;
}

float FPangeaStruggleRound::GetTimeLeft() const
{
	return bPulling ? FMath::Clamp(1.0f - Clock / GetPullSeconds(), 0.0f, 1.0f) : 0.0f;
}

float FPangeaStruggleRound::GetGrip() const
{
	return FMath::Clamp(1.0f - static_cast<float>(Misses) / (MissesAllowed + 1), 0.0f, 1.0f);
}

float FPangeaStruggleRound::GetPullSeconds() const
{
	return FMath::Max(0.1f, SecondsPerPull * FMath::Pow(GetDefault<UPangeaTamingSettings>()->PullTimePerHit, Hits));
}

void FPangeaStruggleRound::Rest()
{
	bPulling = false;
	Clock = 0.0f;
}
