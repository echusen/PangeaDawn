#pragma once

#include "CoreMinimal.h"

/** Direction key the tamer has to press to hold on. */
enum class EPangeaStruggleKey : uint8
{
	Left,
	Right,
	Forward,
	Back,
	Count
};

/**
 * Rules of a struggle, kept apart from the widget and the actor that show it. The creature pulls again and again, with a
 * short rest in between. Each pull asks for one key within a time limit; a wrong key or no key costs grip.
 */
struct PANGEATAMINGSYSTEM_API FPangeaStruggleRound
{
	/** Pulls to survive. */
	int32 PullsNeeded = 6;

	/** Pulls the tamer may get wrong. One more loses the grip. */
	int32 MissesAllowed = 2;

	/** Time to answer the first pull. Later pulls are faster. */
	float SecondsPerPull = 1.4f;

	/** Advances the clock. NextKey (0 to 1) picks the key when a new pull starts. Returns true when a pull ran out of time. */
	bool Advance(float Seconds, float NextKey);

	/** Judges one key. Ignored during a rest. Returns true when it was the right one. */
	bool Press(EPangeaStruggleKey Key);

	bool IsPulling() const
	{
		return bPulling;
	}

	/** Key that answers the current or the last pull. */
	EPangeaStruggleKey GetKey() const
	{
		return Key;
	}

	/** Time left to answer the current pull, from 1 to 0. */
	float GetTimeLeft() const;

	/** Hold on the creature, from 1 to 0. */
	float GetGrip() const;

	int32 GetHits() const
	{
		return Hits;
	}

	int32 GetMisses() const
	{
		return Misses;
	}

	bool IsWon() const
	{
		return Hits >= PullsNeeded;
	}

	bool IsLost() const
	{
		return Misses > MissesAllowed;
	}

private:
	float GetPullSeconds() const;
	void Rest();

	float Clock = 0.0f;
	int32 Hits = 0;
	int32 Misses = 0;
	EPangeaStruggleKey Key = EPangeaStruggleKey::Count;
	bool bPulling = false;
};
