#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "UObject/UnrealType.h"

#include "ALSFunctionLibrary.h"
#include "ALSSaveTypes.h"
#include "Actors/PangeaHarvestableTree.h"
#include "DataAssets/PangeaHarvestableDefinition.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FPangeaHarvestYieldTest, "Pangea.Harvesting.YieldRoll", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPangeaHarvestYieldTest::RunTest(const FString& Parameters)
{
	UPangeaHarvestableDefinition* const Definition = NewObject<UPangeaHarvestableDefinition>();
	Definition->YieldMin = 2;
	Definition->YieldMax = 4;
	for (int32 Roll = 0; Roll < 200; ++Roll)
	{
		const int32 Count = Definition->RollYieldCount();
		if (!TestTrue(TEXT("Yield stays within YieldMin..YieldMax"), Count >= 2 && Count <= 4))
		{
			break;
		}
	}

	Definition->YieldMax = 1;
	TestEqual(TEXT("YieldMax below YieldMin falls back to YieldMin"), Definition->RollYieldCount(), 2);

	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FPangeaHarvestSwingTest, "Pangea.Harvesting.SwingCount", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPangeaHarvestSwingTest::RunTest(const FString& Parameters)
{
	UWorld* const World = UWorld::CreateWorld(EWorldType::Game, false);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	// Actors ignore BlueprintNativeEvent calls (they return false) until the world has initialized its actors.
	World->InitializeActorsForPlay(FURL());

	UPangeaHarvestableDefinition* const Definition = NewObject<UPangeaHarvestableDefinition>();
	Definition->SwingsToHarvest = 3;

	APangeaHarvestableTree* const Tree = World->SpawnActor<APangeaHarvestableTree>();
	if (TestNotNull(TEXT("Tree"), Tree))
	{
		TestFalse(TEXT("Without a definition a hit is ignored"), Tree->RegisterHit(nullptr));
		TestFalse(TEXT("Without a definition the tree is not interactable"), IACFInteractableInterface::Execute_CanBeInteracted(Tree, nullptr));

		FObjectProperty* const DefinitionProperty = FindFProperty<FObjectProperty>(APangeaHarvestable::StaticClass(), TEXT("Definition"));
		DefinitionProperty->SetObjectPropertyValue_InContainer(Tree, Definition);

		TestEqual(TEXT("A fresh tree needs every swing"), Tree->GetSwingsRemaining(), 3);
		TestFalse(TEXT("Hit 1 does not fell"), Tree->RegisterHit(nullptr));
		TestFalse(TEXT("Hit 2 does not fell"), Tree->RegisterHit(nullptr));
		TestEqual(TEXT("One swing left"), Tree->GetSwingsRemaining(), 1);
		TestEqual(TEXT("The cast bar shows two thirds"), Tree->GetHarvestProgress(), 2.0f / 3.0f);
		TestTrue(TEXT("No tool required means anyone may swing"), IACFInteractableInterface::Execute_CanBeInteracted(Tree, nullptr));
		TestTrue(TEXT("Hit 3 fells"), Tree->RegisterHit(nullptr));
		TestTrue(TEXT("Tree is harvested"), Tree->IsHarvested());
		TestFalse(TEXT("A harvested tree ignores further hits"), Tree->RegisterHit(nullptr));
		TestFalse(TEXT("A harvested tree is not interactable"), IACFInteractableInterface::Execute_CanBeInteracted(Tree, nullptr));
	}

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);

	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FPangeaFelledTreeSaveTest, "Pangea.Harvesting.FelledTreeStaysDownAfterLoad", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPangeaFelledTreeSaveTest::RunTest(const FString& Parameters)
{
	UWorld* const World = UWorld::CreateWorld(EWorldType::Game, false);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	World->InitializeActorsForPlay(FURL());

	UPangeaHarvestableDefinition* const Definition = NewObject<UPangeaHarvestableDefinition>();
	Definition->SwingsToHarvest = 1;

	APangeaHarvestableTree* const Felled = World->SpawnActor<APangeaHarvestableTree>();
	APangeaHarvestableTree* const Loaded = World->SpawnActor<APangeaHarvestableTree>();
	if (TestNotNull(TEXT("Felled tree"), Felled) && TestNotNull(TEXT("Loaded tree"), Loaded))
	{
		FObjectProperty* const DefinitionProperty = FindFProperty<FObjectProperty>(APangeaHarvestable::StaticClass(), TEXT("Definition"));
		DefinitionProperty->SetObjectPropertyValue_InContainer(Felled, Definition);
		DefinitionProperty->SetObjectPropertyValue_InContainer(Loaded, Definition);

		TestTrue(TEXT("The hit fells the tree"), Felled->RegisterHit(nullptr));
		UALSFunctionLibrary::FullDeserializeActor(Loaded, UALSFunctionLibrary::SerializeActor(Felled), false);

		TestTrue(TEXT("The loaded tree is harvested"), Loaded->IsHarvested());
		TestFalse(TEXT("The loaded tree cannot be cut again"), IACFInteractableInterface::Execute_CanBeInteracted(Loaded, nullptr));
		TestFalse(TEXT("The loaded tree is hidden"), Loaded->FindComponentByClass<UStaticMeshComponent>()->IsVisible());
	}

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);

	return !HasAnyErrors();
}
#endif
