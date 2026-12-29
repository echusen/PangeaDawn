#include "Definitions/PangeaSensesFragment.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"

EDataValidationResult UPangeaSensesFragment::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);
	const auto Require = [&Context, &Result](const bool bValid, const FText& Problem)
	{
		if (!bValid)
		{
			Context.AddError(Problem);
			Result = EDataValidationResult::Invalid;
		}
	};
	Require(SuspectAt < DetectAt && DetectAt < TrackAt,
		NSLOCTEXT("PangeaSenses", "Thresholds", "Senses: Suspect At must be below Detect At, and Detect At below Track At."));
	Require(FocalHalfAngle <= PeripheralHalfAngle,
		NSLOCTEXT("PangeaSenses", "Angles", "Senses: Focal Half Angle must not be larger than Peripheral Half Angle."));
	Require(!bTimid || TimidDistance < FleeDistance,
		NSLOCTEXT("PangeaSenses", "Flight", "Senses: Flee Distance must be larger than Timid Distance, or the creature stops running where it still is afraid."));

	const bool bNeedsStates = bHunts || bStalks || bTimid || FleeBelowHealth > 0.0f || ScentReaction != EPangeaScentReaction::Ignore;
	Require(!bNeedsStates || AIStates != nullptr,
		NSLOCTEXT("PangeaSenses", "States", "Senses: hunting, stalking, fear and scent reactions do nothing without AI States. Use DA_Pangea_CreatureAIStates."));
	return Result;
}
#endif
