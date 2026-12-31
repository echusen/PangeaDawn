#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Actors/ACFCharacter.h"
#include "Runtime/PangeaMiningConvoyFormation.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FPangeaMiningConvoyFormationTest, "Pangea.ACF.Mining.Transport.ConvoyFormation", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPangeaMiningConvoyFormationTest::RunTest(const FString& Parameters)
{
	using namespace PangeaMiningConvoyFormation;
	const UPangeaMiningSettings* const Settings = GetDefault<UPangeaMiningSettings>();
	const FVector Left = GetEscortPlace(0, true);
	const FVector Right = GetEscortPlace(1, true);
	constexpr double CartBack = -290.;
	constexpr double CartFront = 290.;

	TestTrue(TEXT("A pair walks on both sides of the cart"), Left.Y < 0. && FMath::IsNearlyEqual(Left.Y, -Right.Y));
	TestTrue(TEXT("The next pair walks behind"), GetEscortPlace(2, true).X < Left.X);

	const FVector Turn = GetTurnPlace(1.);
	TestTrue(TEXT("Turn marker lies on the half circle"), FMath::IsNearlyEqual(FVector::Dist2D(Turn, FVector(0., Settings->TurnRadius, 0.)), Settings->TurnRadius, .1));
	TestTrue(TEXT("The animal has to follow the turn marker"), Turn.Size2D() > DraftRestartDistance);
	TestTrue(TEXT("The other side is mirrored"), GetTurnPlace(-1.).Equals(FVector(Turn.X, -Turn.Y, 0.), .1));

	TestTrue(TEXT("Escort at its side walks straight"), GetEscortGoal(Right, Right, CartBack, CartFront).Equals(Right + FVector(EscortLag, 0., 0.)));

	const FVector PastBack = GetEscortGoal(Left, Right, CartBack, CartFront);
	TestTrue(TEXT("Escort at the wrong side first passes the back on that side"), PastBack.X < CartBack && FMath::IsNearlyEqual(PastBack.Y, Left.Y));

	const FVector Across = GetEscortGoal(PastBack, Right, CartBack, CartFront);
	TestTrue(TEXT("Then it crosses behind the cart"), Across.X < CartBack && FMath::IsNearlyEqual(Across.Y, Right.Y));

	const FVector Waiting(600., Right.Y, 0.);
	const FVector InTheWay(600., 0., 0.);
	TestTrue(TEXT("Escort in front of the cart waits for it"), GetEscortGoal(Waiting, Right, CartBack, CartFront).Equals(Waiting));
	TestTrue(TEXT("It waits on the other side as well"), GetEscortGoal(FVector(600., Left.Y, 0.), Right, CartBack, CartFront).Equals(FVector(600., Left.Y, 0.)));
	TestTrue(TEXT("It steps aside when the cart would hit it"), GetEscortGoal(InTheWay, Right, CartBack, CartFront).Y - InTheWay.Y > EscortRestartDistance);

	FPangeaMiningShipment Trip;
	Trip.Origin = FVector(0., 1000., 0.);
	Trip.Destination = FVector(3000., 1000., 0.);
	const FTransform Cart(FVector(2400., 1000., 0.));

	// A stockpile at the world origin is on the left of this road, so the convoy turns round on the right and all escorts wait on the left.
	Trip.DestinationActor = GetMutableDefault<AActor>();
	Trip.DraftAnimalClass = AACFCharacter::StaticClass();
	TestTrue(TEXT("The convoy turns away from the stockpile"), GetTurnSide(Trip) == 1.);

	const FVector SteppedOut = GetEscortTurnGoal(Left, Cart, Trip, CartBack);
	TestTrue(TEXT("While the cart swings an escort steps straight away from the road"),
		FMath::IsNearlyEqual(SteppedOut.X, Left.X) && Left.Y - SteppedOut.Y > EscortRestartDistance);
	TestTrue(TEXT("And then stands still"), GetEscortTurnGoal(SteppedOut, Cart, Trip, CartBack).Equals(SteppedOut));

	const FVector BehindTheCart = GetEscortTurnGoal(Right, Cart, Trip, CartBack);
	TestTrue(TEXT("The escort inside the half circle first passes the back of the cart"), BehindTheCart.X < CartBack - BehindCart && FMath::IsNearlyEqual(BehindTheCart.Y, Right.Y));
	TestTrue(TEXT("Then it crosses to the side where the cart does not come back"), GetEscortTurnGoal(BehindTheCart, Cart, Trip, CartBack).Y < Left.Y);

	// Without an animal the handler turns on the spot, and the escorts still share one side.
	Trip.DraftAnimalClass.Reset();
	TestTrue(TEXT("Escorts wait together without a half circle"),
		GetEscortTurnGoal(Right, Cart, Trip, CartBack).Y > Right.Y && GetEscortTurnGoal(Left, Cart, Trip, CartBack).X < CartBack - BehindCart);

	return true;
}
#endif
