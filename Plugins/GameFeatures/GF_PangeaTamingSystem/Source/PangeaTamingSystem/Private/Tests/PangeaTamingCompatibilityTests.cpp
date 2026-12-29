#include "Components/ACFInventoryComponent.h"
#include "Components/PangeaTamingComponent.h"
#include "Definitions/PangeaTamingFragment.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/Pawn.h"
#include "Minigame/PangeaStruggleRound.h"
#include "Minigame/PangeaTamingRound.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FPangeaTamingSafetyTest, "Pangea.ACF.Taming.InvalidInstigatorAndRoles", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPangeaTamingSafetyTest::RunTest(const FString& Parameters)
{
	UPangeaTamingComponent* const Taming = NewObject<UPangeaTamingComponent>();
	UPangeaTamingFragment* const Rules = NewObject<UPangeaTamingFragment>(Taming);
	Taming->TamingRules = Rules;
	Rules->bCanBeMount = true;
	Rules->bCanBeCompanion = false;
	Taming->StartTameAttempt(nullptr);
	TestFalse(TEXT("A missing instigator is never cached"), Taming->CachedInstigator.IsValid());
	Taming->OnTameResolved(true, ETamedRole::Mount);
	TestEqual(TEXT("A result without a valid tamer cannot tame"), Taming->GetTameState(), ETameState::Wild);
	Taming->SetTamedRole(ETamedRole::Companion);
	TestEqual(TEXT("Unsupported companion role falls back to allowed mount"), Taming->GetTamedRole(), ETamedRole::Mount);
	Taming->SetTamedRole(ETamedRole::None);
	TestEqual(TEXT("Role can still be cleared"), Taming->GetTamedRole(), ETamedRole::None);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FPangeaTamingInventoryTest, "Pangea.ACF.Taming.ConsumesGUIDItemsOnce", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPangeaTamingInventoryTest::RunTest(const FString& Parameters)
{
	UWorld* const World = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("Temporary test world"), World))
	{
		return false;
	}

	ON_SCOPE_EXIT
	{
		World->DestroyWorld(false);
	};

	APawn* const Tamer = World->SpawnActor<APawn>();
	AActor* const Creature = World->SpawnActor<AActor>();
	if (!TestNotNull(TEXT("Tamer"), Tamer) || !TestNotNull(TEXT("Creature"), Creature))
	{
		return false;
	}

	UACFInventoryComponent* const Inventory = NewObject<UACFInventoryComponent>(Tamer);
	Tamer->AddInstanceComponent(Inventory);
	Inventory->RegisterComponent();
	Tamer->DispatchBeginPlay();
	Inventory->AddItemToInventoryByClass(UACFItem::StaticClass(), 3, false);
	if (!TestEqual(TEXT("Test inventory contains three items"), Inventory->GetTotalCountOfItemsByClass(UACFItem::StaticClass()), 3))
	{
		return false;
	}

	UPangeaTamingComponent* const Taming = NewObject<UPangeaTamingComponent>(Creature);
	Creature->AddInstanceComponent(Taming);
	UPangeaTamingFragment* const Rules = NewObject<UPangeaTamingFragment>(Taming);
	Taming->TamingRules = Rules;
	Rules->RequiredTamingItem = UACFItem::StaticClass();
	Rules->RequiredItemCount = 2;
	Rules->bCanBeCompanion = false;
	Taming->CachedInstigator = Tamer;
	Taming->OnTameResolved(true, ETamedRole::Mount);
	TestEqual(TEXT("Successful tame consumes GUID-identified inventory entries"), Inventory->GetTotalCountOfItemsByClass(UACFItem::StaticClass()), 1);
	TestEqual(TEXT("Successful tame sets state"), Taming->GetTameState(), ETameState::Tamed);
	Taming->OnTameResolved(true, ETamedRole::Mount);
	Taming->HandleLoadedActor();
	TestEqual(TEXT("Duplicate result and save restoration do not consume again"), Inventory->GetTotalCountOfItemsByClass(UACFItem::StaticClass()), 1);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FPangeaTamingFeedingTest, "Pangea.ACF.Taming.FeedingConsumesOnePortionPerMeal", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPangeaTamingFeedingTest::RunTest(const FString& Parameters)
{
	UWorld* const World = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("Temporary test world"), World))
	{
		return false;
	}

	ON_SCOPE_EXIT
	{
		World->DestroyWorld(false);
	};

	ACharacter* const Tamer = World->SpawnActor<ACharacter>();
	AActor* const Creature = World->SpawnActor<AActor>();
	if (!TestNotNull(TEXT("Tamer"), Tamer) || !TestNotNull(TEXT("Creature"), Creature))
	{
		return false;
	}

	UACFInventoryComponent* const Inventory = NewObject<UACFInventoryComponent>(Tamer);
	Tamer->AddInstanceComponent(Inventory);
	Inventory->RegisterComponent();
	Tamer->DispatchBeginPlay();
	Inventory->AddItemToInventoryByClass(UACFItem::StaticClass(), 3, false);

	UPangeaTamingComponent* const Taming = NewObject<UPangeaTamingComponent>(Creature);
	Creature->AddInstanceComponent(Taming);
	UPangeaTamingFragment* const Rules = NewObject<UPangeaTamingFragment>(Taming);
	Taming->TamingRules = Rules;
	Rules->RequiredTamingItem = UACFItem::StaticClass();
	Rules->bCanBeCompanion = false;
	Rules->FeedingsToTame = 2;
	Rules->FeedingInterval = 0.0f;

	Taming->StartTameAttempt(Tamer);
	TestEqual(TEXT("A standing tamer cannot feed"), Inventory->GetTotalCountOfItemsByClass(UACFItem::StaticClass()), 3);

	// This test world has no player to open the minigame for, so the test reports the result of each round itself.
	Tamer->bIsCrouched = true;
	Taming->StartTameAttempt(Tamer);
	TestEqual(TEXT("Starting a round eats nothing"), Inventory->GetTotalCountOfItemsByClass(UACFItem::StaticClass()), 3);
	Taming->OnTameResolved(false, ETamedRole::Mount);
	TestEqual(TEXT("A failed round eats nothing"), Inventory->GetTotalCountOfItemsByClass(UACFItem::StaticClass()), 3);
	Taming->OnTameResolved(true, ETamedRole::Mount);
	TestEqual(TEXT("The first feeding eats one portion"), Inventory->GetTotalCountOfItemsByClass(UACFItem::StaticClass()), 2);
	TestEqual(TEXT("One feeding is not enough"), Taming->GetTameState(), ETameState::Wild);

	Taming->OnTameResolved(false, ETamedRole::Mount);
	TestEqual(TEXT("A failure after a feeding does not tame"), Taming->GetTameState(), ETameState::Wild);
	Taming->OnTameResolved(true, ETamedRole::Mount);
	TestEqual(TEXT("The last feeding eats one portion"), Inventory->GetTotalCountOfItemsByClass(UACFItem::StaticClass()), 1);
	TestEqual(TEXT("The last feeding tames"), Taming->GetTameState(), ETameState::Tamed);

	Taming->StartTameAttempt(Tamer);
	TestEqual(TEXT("A tamed creature eats nothing"), Inventory->GetTotalCountOfItemsByClass(UACFItem::StaticClass()), 1);

	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FPangeaTamingRoundTest, "Pangea.ACF.Taming.MinigameRound", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPangeaTamingRoundTest::RunTest(const FString& Parameters)
{
	FPangeaTamingRound Round;
	Round.HitsNeeded = 2;
	Round.MissesAllowed = 1;
	Round.ZoneSize = 0.2f;
	Round.MarkerSpeed = 1.0f;
	Round.PlaceZone(0.5f); // 0.4 to 0.6

	TestFalse(TEXT("A press outside the zone misses"), Round.Press(0.0f));
	TestFalse(TEXT("One mistake is forgiven"), Round.IsLost());
	Round.Advance(0.5f);
	TestTrue(TEXT("A press inside the zone hits"), Round.Press(0.0f));
	TestTrue(TEXT("The zone shrinks after a hit"), Round.ZoneSize < 0.2f);
	TestEqual(TEXT("The zone moves where it is told"), Round.GetZoneStart(), 0.0f);

	Round.Advance(0.7f); // Turns around at the end: 1.2 folds back to 0.8.
	TestEqual(TEXT("The marker turns around at the end"), Round.GetMarker(), 0.8f, 0.001f);
	Round.Advance(2.7f); // One full sweep and 0.7 further back to 0.1.
	TestEqual(TEXT("A long frame folds more than one turn"), Round.GetMarker(), 0.1f, 0.001f);
	TestTrue(TEXT("The last hit counts"), Round.Press(0.0f));
	TestTrue(TEXT("Enough hits win the round"), Round.IsWon());
	TestFalse(TEXT("A finished round takes no more presses"), Round.Press(0.0f));

	FPangeaTamingRound Lost;
	Lost.MissesAllowed = 1;
	Lost.PlaceZone(1.0f);
	Lost.Press(0.0f);
	Lost.Press(0.0f);
	TestTrue(TEXT("One mistake too many loses the round"), Lost.IsLost());

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FPangeaStruggleRoundTest, "Pangea.ACF.Taming.StruggleRound", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPangeaStruggleRoundTest::RunTest(const FString& Parameters)
{
	const float Rest = 0.6f;
	FPangeaStruggleRound Round;
	Round.PullsNeeded = 3;
	Round.MissesAllowed = 1;
	Round.SecondsPerPull = 1.0f;

	TestFalse(TEXT("A key during the rest does nothing"), Round.Press(EPangeaStruggleKey::Left));
	TestEqual(TEXT("It costs nothing either"), Round.GetGrip(), 1.0f);

	Round.Advance(Rest, 0.0f);
	TestTrue(TEXT("The creature pulls after a rest"), Round.IsPulling());
	const EPangeaStruggleKey FirstKey = Round.GetKey();
	TestTrue(TEXT("The shown key holds"), Round.Press(FirstKey));

	Round.Advance(Rest, 0.0f);
	TestTrue(TEXT("The next pull asks for another key"), Round.GetKey() != FirstKey);
	TestTrue(TEXT("Waiting too long is a miss"), Round.Advance(1.1f, 0.0f));
	TestEqual(TEXT("A miss costs grip"), Round.GetGrip(), 0.5f);
	TestFalse(TEXT("One miss is forgiven"), Round.IsLost());

	FPangeaStruggleRound Lost = Round;
	Lost.Advance(Rest, 0.5f);
	const EPangeaStruggleKey WrongKey = Lost.GetKey() == EPangeaStruggleKey::Left ? EPangeaStruggleKey::Right : EPangeaStruggleKey::Left;
	TestFalse(TEXT("A wrong key does not hold"), Lost.Press(WrongKey));
	TestTrue(TEXT("One miss too many loses the grip"), Lost.IsLost());

	for (const float NextKey : { 0.99f, 1.0f })
	{
		Round.Advance(Rest, NextKey);
		TestTrue(TEXT("Every random value picks a key"), Round.GetKey() < EPangeaStruggleKey::Count);
		Round.Press(Round.GetKey());
	}
	TestTrue(TEXT("Enough answers win"), Round.IsWon());

	return true;
}
#endif
