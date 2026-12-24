#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/World.h"
#include "UObject/UnrealType.h"

#include "Characters/PDDinosaurBase.h"
#include "Components/PangeaCompanionCommandComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FPangeaCommandWheelTest, "Pangea.Companions.WheelDirections", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPangeaCommandWheelTest::RunTest(const FString& Parameters)
{
	const auto OrderAt = [](const double X, const double Y)
	{
		EPangeaCompanionOrder Order = EPangeaCompanionOrder::Follow;
		return UPangeaCompanionCommandComponent::GetOrderAt(FVector2D(X, Y), Order) ? static_cast<int32>(Order) : INDEX_NONE;
	};

	TestEqual(TEXT("The middle gives no order"), OrderAt(0.1, 0.1), INDEX_NONE);
	TestEqual(TEXT("Up follows"), OrderAt(0.0, 1.0), static_cast<int32>(EPangeaCompanionOrder::Follow));
	TestEqual(TEXT("Right goes there"), OrderAt(1.0, 0.1), static_cast<int32>(EPangeaCompanionOrder::GoThere));
	TestEqual(TEXT("Down stays"), OrderAt(0.0, -1.0), static_cast<int32>(EPangeaCompanionOrder::Stay));
	TestEqual(TEXT("Just left of down still stays"), OrderAt(-0.1, -0.9), static_cast<int32>(EPangeaCompanionOrder::Stay));
	TestEqual(TEXT("Left attacks"), OrderAt(-1.0, -0.1), static_cast<int32>(EPangeaCompanionOrder::Attack));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FPangeaCompanionOrderTest, "Pangea.Companions.OrderState", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPangeaCompanionOrderTest::RunTest(const FString& Parameters)
{
	UWorld* const World = UWorld::CreateWorld(EWorldType::EditorPreview, false);
	APDDinosaurBase* const Creature = World->SpawnActor<APDDinosaurBase>();
	if (TestNotNull(TEXT("Creature"), Creature))
	{
		const FVector Place(100.0, 200.0, 300.0);
		const int32 FirstRevision = Creature->GetOrderRevision();
		TestEqual(TEXT("A new companion follows"), Creature->GetCompanionOrder(), EPangeaCompanionOrder::Follow);

		Creature->SetCompanionOrder(EPangeaCompanionOrder::GoThere, Place);
		TestEqual(TEXT("The order is kept"), Creature->GetCompanionOrder(), EPangeaCompanionOrder::GoThere);
		TestEqual(TEXT("So is the place"), Creature->GetOrderDestination(), Place);
		TestNotEqual(TEXT("A change is announced"), Creature->GetOrderRevision(), FirstRevision);

		Creature->SetCompanionOrder(EPangeaCompanionOrder::Attack);
		TestEqual(TEXT("An attack does not replace the standing order"), Creature->GetCompanionOrder(), EPangeaCompanionOrder::GoThere);

		Creature->SetWorkplace(Creature, Place);
		TestFalse(TEXT("A wild creature cannot be put to work"), Creature->IsAtWork());
	}

	for (const TCHAR* const Name : { TEXT("CompanionOrder"), TEXT("OrderedPlace") })
	{
		const FProperty* const Property = FindFProperty<FProperty>(APDDinosaurBase::StaticClass(), Name);
		TestTrue(FString::Printf(TEXT("%s is saved"), Name), Property != nullptr && Property->HasAnyPropertyFlags(CPF_SaveGame));
	}

	World->DestroyWorld(false);
	return true;
}

#endif
