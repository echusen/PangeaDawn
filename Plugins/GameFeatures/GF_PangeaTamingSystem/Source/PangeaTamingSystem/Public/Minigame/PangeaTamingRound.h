#pragma once

#include "CoreMinimal.h"

/**
 * Rules of one taming round, kept apart from the widget that draws it. A marker sweeps over a bar from 0 to 1 and back.
 * Pressing while it is inside the calm zone soothes the creature; pressing outside startles it.
 */
struct PANGEATAMINGSYSTEM_API FPangeaTamingRound
{
	/** Good presses that win the round. */
	int32 HitsNeeded = 3;

	/** Bad presses the creature forgives. One more loses the round. */
	int32 MissesAllowed = 2;

	/** Width of the calm zone as a share of the bar. It shrinks with every hit. */
	float ZoneSize = 0.28f;

	/** Bars the marker crosses per second. */
	float MarkerSpeed = 0.8f;

	/** Moves the marker, turning around at both ends. */
	void Advance(float Seconds);

	/** Judges one press and returns true for a hit. NextZone (0 to 1) picks where the zone moves after a hit. */
	bool Press(float NextZone);

	/** Moves the calm zone; Place runs from 0 (left end) to 1 (right end). */
	void PlaceZone(float Place);

	bool IsWon() const
	{
		return Hits >= HitsNeeded;
	}

	bool IsLost() const
	{
		return Misses > MissesAllowed;
	}

	float GetMarker() const
	{
		return Marker;
	}

	float GetZoneStart() const
	{
		return ZoneStart;
	}

	int32 GetHits() const
	{
		return Hits;
	}

	int32 GetMisses() const
	{
		return Misses;
	}

private:
	float Marker = 0.0f;
	float Direction = 1.0f;
	float ZoneStart = 0.4f;
	int32 Hits = 0;
	int32 Misses = 0;
};
