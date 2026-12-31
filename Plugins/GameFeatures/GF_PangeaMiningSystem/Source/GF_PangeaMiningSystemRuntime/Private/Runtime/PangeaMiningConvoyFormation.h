#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"

#include "Components/PangeaMiningTransportComponent.h"
#include "Settings/PangeaMiningSettings.h"

/**
 * How a physical convoy is laid out: the handler leads, the draft animal follows the handler, the cart trails the animal and
 * each escort keeps a place beside the cart. Shared by the convoy broker and the duty of each member. The numbers a designer
 * needs are in UPangeaMiningSettings; the constants here only keep the movement steady.
 */
namespace PangeaMiningConvoyFormation
{
/** Distance at which the draft animal walks at its slowest behind the handler, and at which it starts to walk again. */
constexpr double DraftStopGap = 200.;
constexpr double DraftRestartDistance = 300.;

/** The handler starts to wait when the animal is this much farther behind than the normal gap, and is slowest at the second value. */
constexpr double HandlerWaitSlack = 50.;
constexpr double HandlerSlowestSlack = 400.;

/**
 * Members that follow a marker walk this far behind it, so the marker is placed that much ahead. Paths to a moving goal are
 * only renewed after 100 cm: a shorter distance lets them reach the end of an old path and stop.
 */
constexpr double EscortLag = 250.;
constexpr double TurnLag = 200.;

/** An escort that stands still starts to walk again when its marker is farther away than this. */
constexpr double EscortRestartDistance = 280.;

/** How much farther from the road than usual an escort waits when the cart swings over its place. More than EscortRestartDistance, or it would not move. */
constexpr double TurnClearance = 350.;

/** An escort is behind the cart from the first distance on. It walks to the second one, which is farther because it stops a little before its goal. */
constexpr double BehindCart = 80.;
constexpr double PastCart = 200.;

/** The cart has turned round when the cosine of the angle between it and the way back is larger than this. */
constexpr double CartTurnedDot = .9;

/** Tag of every goal marker, so that they can be found again when the convoy is cleared. */
inline const FName MarkerTag(TEXT("Pangea.Mining.Convoy.Marker"));

/** Tag of the marker that the handler follows while the convoy turns round. */
inline const FName TurnMarkerTag(TEXT("Pangea.Mining.Convoy.TurnMarker"));

/** Tag of the marker beside the cart that belongs to an escort slot. */
inline FName GetEscortMarkerTag(const int32 EscortSlot)
{
	return FName(TEXT("Pangea.Mining.Convoy.EscortMarker"), EscortSlot + 1);
}

/** Side of the cart an escort walks on: right (1) for odd slots, left (-1) for even ones. */
inline double GetEscortSide(const int32 EscortSlot)
{
	return EscortSlot % 2 != 0 ? 1. : -1.;
}

/** Place of an escort relative to the cart, or to the handler when there is no cart. */
inline FVector GetEscortPlace(const int32 EscortSlot, const bool bHasCart)
{
	const UPangeaMiningSettings* const Settings = GetDefault<UPangeaMiningSettings>();
	const double Row = EscortSlot / 2;

	// Without a cart the escorts walk behind the handler.
	return FVector((bHasCart ? Settings->EscortForward : -180.) - Row * Settings->EscortRowDistance, GetEscortSide(EscortSlot) * Settings->EscortSide, 0.);
}

/** Side on which the convoy turns round after unloading, where the stockpile is not: right (1), left (-1), or 0 when it has no draft animal to lead round. */
inline double GetTurnSide(const FPangeaMiningShipment& Trip)
{
	if (Trip.DraftAnimalClass.IsNull() || Trip.DestinationActor == nullptr)
	{
		return 0.;
	}

	return FVector::CrossProduct(Trip.Destination - Trip.Origin, Trip.Destination - Trip.DestinationActor->GetActorLocation()).Z < 0. ? -1. : 1.;
}

/** Place of the turn marker relative to the feet of the animal: ahead on the half circle, on its right (1) or left (-1). */
inline FVector GetTurnPlace(const double Side)
{
	const UPangeaMiningSettings* const Settings = GetDefault<UPangeaMiningSettings>();
	const double Radius = Settings->TurnRadius;
	const double Lead = 2. * FMath::Asin(FMath::Min(1., (Settings->DraftGap + TurnLag) / (2. * Radius)));

	return FVector(Radius * FMath::Sin(Lead), Side * Radius * (1. - FMath::Cos(Lead)), 0.);
}

/** Where an escort beside or behind the cart walks to get past the back of it, on the side where it is now. */
inline FVector GetPastCartGoal(const FVector& Position, const double CartBack)
{
	const double Side = GetDefault<UPangeaMiningSettings>()->EscortSide;

	return FVector(CartBack - PastCart, Position.Y < 0. ? -Side : Side, 0.);
}

/**
 * Where an escort goes while the cart swings round, relative to the cart. The cart comes back over the inner side of the road,
 * so all escorts wait on the other side, a few steps away from the road because the back of the cart sweeps over its edge. The
 * ones on the inner side walk round the back of the cart, which still stands there while the handler unloads.
 * shortcut: the waiting line does not keep rows apart, give each row its own distance when convoys get more than two escorts.
 */
inline FVector GetEscortTurnGoal(const FVector& Position, const FTransform& Cart, const FPangeaMiningShipment& Trip, const double CartBack)
{
	// Always one side for all of them, or two escorts would have to change sides behind the cart and meet there.
	const double WaitSide = GetTurnSide(Trip) > 0. ? -1. : 1.;
	const double Side = GetDefault<UPangeaMiningSettings>()->EscortSide;
	const FVector Road = (Trip.Destination - Trip.Origin).GetSafeNormal2D();
	const FVector Right(-Road.Y, Road.X, 0.);
	const FVector World = Cart.TransformPositionNoScale(Position);
	const double Current = FVector::DotProduct(World - Trip.Destination, Right);

	if (Current * WaitSide < Side - 60. && Position.X >= CartBack - BehindCart)
	{
		return GetPastCartGoal(Position, CartBack);
	}

	return Cart.InverseTransformPositionNoScale(World + Right * (WaitSide * (Side + TurnClearance) - Current));
}

/**
 * Where an escort at Position has to walk to get to Place, both relative to the cart. Straight there when it is on its own side,
 * otherwise first past the back on the side where it is and then across, because the cart can swing between the two. In front of
 * the cart it lets the cart come to it, and only steps out of its way to the nearest side.
 */
inline FVector GetEscortGoal(const FVector& Position, const FVector& Place, const double CartBack, const double CartFront)
{
	const double Side = FMath::Abs(Place.Y);
	const bool bClear = FMath::Abs(Position.Y) >= Side - 60.;
	if (Position.X > CartFront)
	{
		return FVector(Position.X, bClear ? Position.Y : (Position.Y < 0. ? -1. : 1.) * (Side + EscortLag), 0.);
	}

	if (bClear && Position.Y * Place.Y > 0.)
	{
		return Place + FVector(EscortLag, 0., 0.);
	}

	return Position.X < CartBack - BehindCart ? FVector(CartBack - PastCart, Place.Y, 0.) : GetPastCartGoal(Position, CartBack);
}

/** The end of the leg that the shipment is on. */
inline FVector GetLegGoal(const FPangeaMiningShipment& Trip)
{
	return Trip.Phase == EPangeaMiningShipmentPhase::Returning ? Trip.Origin : Trip.Destination;
}

/** Level rotation that faces from the shipment to the end of its leg. */
inline FRotator GetTravelRotation(const FPangeaMiningShipment& Trip)
{
	return FRotator(0., (GetLegGoal(Trip) - Trip.Position).Rotation().Yaw, 0.);
}

/** The marker with this tag that is attached to Parent, or null. */
inline AActor* FindMarker(const AActor* Parent, const FName Tag)
{
	AActor* Result = nullptr;
	if (IsValid(Parent))
	{
		Parent->ForEachAttachedActors(
			[&Result, Tag](AActor* Attached)
		{
			Result = IsValid(Attached) && Attached->ActorHasTag(Tag) ? Attached : nullptr;
			return Result == nullptr;
		});
	}

	return Result;
}
} // namespace PangeaMiningConvoyFormation
