#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/World.h"
#include "UObject/UnrealType.h"

#include "ALSLoadAndSaveComponent.h"
#include "Characters/PDDinosaurBase.h"
#include "Components/PangeaCompanionCommandComponent.h"
#include "Items/ACFItem.h"
#include "Settings/PangeaCompanionSettings.h"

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

		Creature->SetAtStable(true, Place);
		TestFalse(TEXT("A wild creature does not live at the stable"), Creature->IsAtStable());
	}

	for (const TCHAR* const Name : { TEXT("CompanionOrder"), TEXT("OrderedPlace"), TEXT("bAtStable"), TEXT("StableSpot") })
	{
		const FProperty* const Property = FindFProperty<FProperty>(APDDinosaurBase::StaticClass(), Name);
		TestTrue(FString::Printf(TEXT("%s is saved"), Name), Property != nullptr && Property->HasAnyPropertyFlags(CPF_SaveGame));
	}

	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FPangeaStableLevelTest, "Pangea.Companions.StableLevels", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPangeaStableLevelTest::RunTest(const FString& Parameters)
{
	const TArray<FPangeaStableLevel>& Levels = GetDefault<UPangeaCompanionSettings>()->StableLevels;
	TestTrue(TEXT("The stable has a level to upgrade to"), Levels.Num() > 1);

	const int32 PairAndEgg = 3;
	const int32 RowsOnHud = 6;
	for (int32 Index = 0; Index < Levels.Num(); ++Index)
	{
		TestTrue(TEXT("A pair and its egg fit"), Levels[Index].StableSlots >= PairAndEgg);
		TestTrue(TEXT("The HUD shows every companion"), Levels[Index].CompanionSlots <= RowsOnHud);
		if (Index > 0)
		{
			TestTrue(TEXT("A level brings more places"), Levels[Index].StableSlots > Levels[Index - 1].StableSlots);
			TestFalse(TEXT("A level costs something"), Levels[Index].Cost.IsEmpty());
		}

		for (const TPair<TSoftClassPtr<UACFItem>, int32>& Item : Levels[Index].Cost)
		{
			TestNotNull(FString::Printf(TEXT("%s exists"), *Item.Key.ToString()), Item.Key.LoadSynchronous());
			TestTrue(TEXT("Its amount is positive"), Item.Value > 0);
		}
	}

	const FProperty* const Level = FindFProperty<FProperty>(UPangeaCompanionCommandComponent::StaticClass(), TEXT("StableLevel"));
	TestTrue(TEXT("The stable level is saved"), Level != nullptr && Level->HasAnyPropertyFlags(CPF_SaveGame));

	// ACF saves only the components in this list, and says nothing about the others.
	const UClass* const PlayerClass = LoadClass<AActor>(nullptr,
		TEXT("/Game/_Game/Characters/Player/Blueprints/BP_Pangea_UltimatePlayerControllerBase.BP_Pangea_UltimatePlayerControllerBase_C"));
	const UALSLoadAndSaveComponent* const Saver =
		PlayerClass != nullptr ? PlayerClass->GetDefaultObject<AActor>()->FindComponentByClass<UALSLoadAndSaveComponent>() : nullptr;
	const FArrayProperty* const List = FindFProperty<FArrayProperty>(UALSLoadAndSaveComponent::StaticClass(), TEXT("ComponentsToSave"));
	if (TestNotNull(TEXT("Save component of the player controller"), Saver) && TestTrue(TEXT("It has a list"), List != nullptr))
	{
		const TArray<TSubclassOf<UActorComponent>>& Saved = *List->ContainerPtrToValuePtr<TArray<TSubclassOf<UActorComponent>>>(Saver);
		TestTrue(TEXT("It saves the companion component"), Saved.Contains(UPangeaCompanionCommandComponent::StaticClass()));
	}

	return !HasAnyErrors();
}

#endif
