#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Misc/ScopeExit.h"
#include "UObject/UnrealType.h"

#include "Actors/PangeaWildNest.h"
#include "Components/ACFInventoryComponent.h"
#include "Components/PangeaBreedingStableComponent.h"
#include "Items/PangeaEggItem.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FPangeaWildNestTest, "Pangea.Breeding.WildNest.GivesOneEggAndKeepsUnusableEggs", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPangeaWildNestTest::RunTest(const FString& Parameters)
{
	UWorld* const World = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("Test world"), World))
	{
		return false;
	}

	ON_SCOPE_EXIT
	{
		World->DestroyWorld(false);
	};
	// Actors ignore BlueprintNativeEvent calls (they return false) until the world has initialized its actors.
	World->InitializeActorsForPlay(FURL());

	APawn* const Thief = World->SpawnActor<APawn>();
	APangeaWildNest* const Nest = World->SpawnActor<APangeaWildNest>();
	AActor* const Stable = World->SpawnActor<AActor>();
	if (!TestNotNull(TEXT("Thief"), Thief) || !TestNotNull(TEXT("Nest"), Nest) || !TestNotNull(TEXT("Stable"), Stable))
	{
		return false;
	}

	FClassProperty* const EggItemProperty = FindFProperty<FClassProperty>(APangeaWildNest::StaticClass(), TEXT("EggItem"));
	EggItemProperty->SetObjectPropertyValue_InContainer(Nest, UPangeaEggItem::StaticClass());

	TestFalse(TEXT("A thief without an inventory leaves the egg"), Nest->StealEgg(Thief));
	TestTrue(TEXT("The egg is still there"), Nest->HasEgg());

	UACFInventoryComponent* const Inventory = NewObject<UACFInventoryComponent>(Thief);
	Thief->AddInstanceComponent(Inventory);
	Inventory->RegisterComponent();
	Thief->DispatchBeginPlay();

	TestTrue(TEXT("The first theft succeeds"), Nest->StealEgg(Thief));
	TestFalse(TEXT("The nest is empty"), Nest->HasEgg());
	TestFalse(TEXT("An empty nest gives nothing"), Nest->StealEgg(Thief));
	TestEqual(TEXT("The thief carries one egg"), Inventory->GetTotalCountOfItemsByClass(UPangeaEggItem::StaticClass()), 1);

	IALSSavableInterface::Execute_OnLoaded(Nest);
	TestFalse(TEXT("Loading does not refill an empty nest"), Nest->HasEgg());
	TestTrue(TEXT("The nest state is written to saves"), APangeaWildNest::StaticClass()->FindPropertyByName(TEXT("bHasEgg"))->HasAnyPropertyFlags(CPF_SaveGame));

	// The native egg item has no creature definition, so it cannot incubate. The stable must not eat it.
	AddExpectedError(TEXT("has no creature definition"), EAutomationExpectedErrorFlags::Contains, 1);
	UPangeaBreedingStableComponent* const StableComponent = NewObject<UPangeaBreedingStableComponent>(Stable);
	Stable->AddInstanceComponent(StableComponent);
	TestEqual(TEXT("An unusable egg does not incubate"), StableComponent->IncubateCarriedEggs(Thief), 0);
	TestEqual(TEXT("The unusable egg stays in the inventory"), Inventory->GetTotalCountOfItemsByClass(UPangeaEggItem::StaticClass()), 1);

	return !HasAnyErrors();
}
#endif
