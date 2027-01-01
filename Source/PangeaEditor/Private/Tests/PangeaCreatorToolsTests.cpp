#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "FileHelpers.h"

#include "Creator/PangeaBalanceSheet.h"
#include "Creator/PangeaContentCheck.h"
#include "Creator/PangeaCreatorHelpers.h"
#include "Creator/PangeaCreatorLibrary.h"
#include "Data/ACFCharacterFragment.h"
#include "Definitions/PangeaCreatureDefinition.h"

namespace PangeaCreatorToolsTestsHelpers
{
static const TCHAR* const TacoPath = TEXT("/Game/_Game/Characters/Dinosaurs/Taco/CD_Pangea_Taco.CD_Pangea_Taco");
static const TCHAR* const DoroPath = TEXT("/Game/_Game/Characters/Dinosaurs/Doro/CD_Pangea_Doro.CD_Pangea_Doro");
static const TCHAR* const QuestPath = TEXT("/Game/_Game/Quests/SideQuests/AQS_Pangea_WaterReeds.AQS_Pangea_WaterReeds");
static const TCHAR* const YoungPath = TEXT("/Game/_Game/Characters/Dinosaurs/Triceratops/CD_Triceratops_Child.CD_Triceratops_Child");

static bool Mentions(const TArray<FText>& Texts, const TCHAR* const Part)
{
	return Texts.ContainsByPredicate([Part](const FText& Text) { return Text.ToString().Contains(Part); });
}

static TArray<UPackage*> GetUnsaved()
{
	TArray<UPackage*> Packages;
	FEditorFileUtils::GetDirtyContentPackages(Packages);
	FEditorFileUtils::GetDirtyWorldPackages(Packages);
	return Packages;
}
} // namespace PangeaCreatorToolsTestsHelpers

/** Nothing here changes an asset of the project: the values are set on a copy, and removals are only reviewed. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FPangeaCreatorToolsTest, "Pangea.Editor.CreatorTools", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPangeaCreatorToolsTest::RunTest(const FString& Parameters)
{
	using namespace PangeaCreatorToolsTestsHelpers;

	const TArray<UPackage*> UnsavedBefore = GetUnsaved();

	// A renamed property leaves its column empty for every creature.
	const TArray<UPangeaCreatureDefinition*> Creatures = PangeaCreatorHelpers::GetCreatures();
	for (const FPangeaBalanceColumn& Column : PangeaBalanceSheet::GetColumns())
	{
		TestTrue(FString::Printf(TEXT("A creature has %s"), Column.Name),
			Creatures.ContainsByPredicate(
				[&Column](const UPangeaCreatureDefinition* const Creature) { return PangeaBalanceSheet::Get(*Creature, Column).IsSet(); }));
	}

	const UPangeaCreatureDefinition* const Taco = LoadObject<UPangeaCreatureDefinition>(nullptr, TacoPath);
	const UPangeaCreatureDefinition* const Doro = LoadObject<UPangeaCreatureDefinition>(nullptr, DoroPath);
	const FPangeaBalanceColumn* const CalmZone = PangeaBalanceSheet::FindColumn(TEXT("Calm zone"));
	const FPangeaBalanceColumn* const Hits = PangeaBalanceSheet::FindColumn(TEXT("Hits"));
	const FPangeaBalanceColumn* const Health = PangeaBalanceSheet::FindColumn(TEXT("Health"));
	const FPangeaBalanceColumn* const Strength = PangeaBalanceSheet::FindColumn(TEXT("Strength"));
	if (!TestNotNull(TEXT("Taco"), Taco) || !TestNotNull(TEXT("Doro"), Doro) || !TestNotNull(TEXT("Calm zone"), CalmZone) || !TestNotNull(TEXT("Hits"), Hits)
		|| !TestNotNull(TEXT("Health"), Health) || !TestNotNull(TEXT("Strength"), Strength))
	{
		return false;
	}

	UPangeaCreatureDefinition* const Copy = DuplicateObject<UPangeaCreatureDefinition>(Taco, GetTransientPackage());
	const TOptional<float> TacoZone = PangeaBalanceSheet::Get(*Taco, *CalmZone);
	FText Problem;
	TestNotNull(TEXT("A number can be set"), PangeaBalanceSheet::Set(*Copy, *CalmZone, 0.5f, Problem));
	TestEqual(TEXT("It has the new value"), PangeaBalanceSheet::Get(*Copy, *CalmZone).Get(0.0f), 0.5f);
	PangeaBalanceSheet::Set(*Copy, *CalmZone, 5.0f, Problem);
	TestEqual(TEXT("It stays inside the limit of the property"), PangeaBalanceSheet::Get(*Copy, *CalmZone).Get(0.0f), 0.8f);
	PangeaBalanceSheet::Set(*Copy, *Hits, 4.0f, Problem);
	TestEqual(TEXT("A whole number can be set"), PangeaBalanceSheet::Get(*Copy, *Hits).Get(0.0f), 4.0f);
	TestEqual(TEXT("The original keeps its value"), PangeaBalanceSheet::Get(*Taco, *CalmZone).Get(0.0f), TacoZone.Get(-1.0f));
	TestNull(TEXT("Health cannot be set itself"), PangeaBalanceSheet::Set(*Copy, *Health, 10.0f, Problem));
	TestNull(TEXT("A negative number is refused"), PangeaBalanceSheet::Set(*Copy, *Hits, -1.0f, Problem));
	TestTrue(TEXT("The two Doros share their attributes"), PangeaBalanceSheet::GetSharers(*Doro, *Strength).Contains(TEXT("CD_Pangea_DoroRaider")));

	// What is in use is refused, and shared parts are not in the list.
	TArray<FText> Parts;
	TArray<FText> Problems;
	UPangeaCreatorLibrary::ReviewRemoval(FSoftObjectPath(DoroPath), Parts, Problems);
	TestFalse(TEXT("The Doro cannot be removed"), Problems.IsEmpty());
	TestFalse(TEXT("The row of both Doros stays"), Mentions(Parts, TEXT("The row Doro")));
	TestTrue(TEXT("It says who uses the Blueprint of both Doros"), Mentions(Problems, TEXT("CD_Pangea_DoroRaider still uses BP_Pangea_Doro")));

	// Dialogues name a quest by its tag only.
	UPangeaCreatorLibrary::ReviewRemoval(FSoftObjectPath(QuestPath), Parts, Problems);
	TestTrue(TEXT("A quest that a dialogue uses cannot be removed"), Mentions(Problems, TEXT("DLG_Pangea_Daughter_N0103 still uses the gameplay tag")));

	// The young one goes with its egg and nest. The adult only loses its breeding.
	UPangeaCreatorLibrary::ReviewRemoval(FSoftObjectPath(YoungPath), Parts, Problems);
	for (const TCHAR* const Part : { TEXT("BP_Pangea_TriceratopsChild"),
			 TEXT("BP_Pangea_Item_TriceratopsEgg"),
			 TEXT("BP_Pangea_WildNest_Triceratops"),
			 TEXT("The row Triceratops_Child"),
			 TEXT("The breeding of CD_Triceratops.") })
	{
		TestTrue(FString::Printf(TEXT("A breeding set has: %s"), Part), Mentions(Parts, Part));
	}

	for (const FText& Part : Parts)
	{
		TestFalse(TEXT("The adult stays"), Part.ToString().EndsWith(TEXT("/CD_Triceratops")) || Part.ToString().EndsWith(TEXT("/BP_Pangea_Triceratops")));
		TestFalse(TEXT("The row of the adult stays"), Part.ToString().Contains(TEXT("Triceratops_Adult")));
		TestFalse(TEXT("The log tag of the species stays"), Part.ToString().Contains(TEXT("Identified")));
	}

	UPangeaCreatorLibrary::ReviewRemoval(FSoftObjectPath(TEXT("/Game/Maps/SC_Demo.SC_Demo")), Parts, Problems);
	TestTrue(TEXT("A level is not content of the menu"), Parts.IsEmpty() && !Problems.IsEmpty());

	FPangeaContentCheck Check;
	for (const FPangeaFinding& Finding : Check.Run())
	{
		if (Finding.Severity == EMessageSeverity::Error)
		{
			AddWarning(GetNameSafe(Finding.Subject.Get()) + TEXT(": ") + Finding.Text);
		}
	}

	for (const UPackage* const Package : GetUnsaved())
	{
		TestTrue(FString::Printf(TEXT("%s is not changed"), *Package->GetName()), UnsavedBefore.Contains(Package));
	}

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
