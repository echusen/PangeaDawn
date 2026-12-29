#include "Minigame/PangeaTamingRound.h"

#include "Settings/PangeaTamingSettings.h"

void FPangeaTamingRound::Advance(const float Seconds)
{
	// A long frame may cross the bar more than once, so fold the travelled distance instead of clamping it.
	const float Position = (Direction > 0.0f ? Marker : 2.0f - Marker) + FMath::Max(0.0f, Seconds) * MarkerSpeed;
	const float Folded = FMath::Fmod(Position, 2.0f);
	Direction = Folded <= 1.0f ? 1.0f : -1.0f;
	Marker = Folded <= 1.0f ? Folded : 2.0f - Folded;
}

bool FPangeaTamingRound::Press(const float NextZone)
{
	if (IsWon() || IsLost())
	{
		return false;
	}

	if (Marker < ZoneStart || Marker > ZoneStart + ZoneSize)
	{
		++Misses;
		return false;
	}

	++Hits;
	ZoneSize *= GetDefault<UPangeaTamingSettings>()->ZoneShrinkPerHit;
	PlaceZone(NextZone);
	return true;
}

void FPangeaTamingRound::PlaceZone(const float Place)
{
	ZoneStart = FMath::Clamp(Place, 0.0f, 1.0f) * FMath::Max(0.0f, 1.0f - ZoneSize);
}
