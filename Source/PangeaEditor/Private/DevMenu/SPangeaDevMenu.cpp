#include "DevMenu/SPangeaDevMenu.h"

#include "AssetRegistry/IAssetRegistry.h"
#include "GameplayTagsManager.h"
#include "HAL/IConsoleManager.h"
#include "Misc/PackageName.h"
#include "Styling/AppStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Input/SNumericEntryBox.h"
#include "Widgets/Input/SSearchableComboBox.h"
#include "Widgets/Layout/SExpandableArea.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/Text/STextBlock.h"

#include "AQSQuestManagerComponent.h"
#include "Definitions/PangeaCreatureDefinition.h"
#include "DevMenu/PangeaDevCheats.h"
#include "WorldState/PangeaWorldStateSubsystem.h"

void SPangeaDevMenu::Construct(const FArguments& Arguments, const TSharedRef<FPangeaDevCheats>& InCheats)
{
	Cheats = InCheats;

	// Nothing here works without a running game, so the whole menu is grey until then.
	SetEnabled(TAttribute<bool>::CreateLambda([]() { return FPangeaDevCheats::GetPlayer() != nullptr; }));

	ChildSlot
	[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(8.0f)
		[
			SNew(STextBlock)
			.AutoWrapText(true)
			.Text_Lambda([this]()
				{
					if (FPangeaDevCheats::GetPlayer() == nullptr)
					{
						return FText::FromString(TEXT("Start Play In Editor to use this menu."));
					}

					return FText::FromString(Cheats->GetLastResult().IsEmpty() ? TEXT("Ready.") : Cheats->GetLastResult());
				})
		]
		+ SVerticalBox::Slot().FillHeight(1.0f)
		[
			SNew(SScrollBox)
			+ SScrollBox::Slot()[MakeSection(TEXT("Test setups"), MakeSetupSection())]
			+ SScrollBox::Slot()[MakeSection(TEXT("Player"), MakePlayerSection())]
			+ SScrollBox::Slot()[MakeSection(TEXT("Selected character"), MakeTargetSection())]
			+ SScrollBox::Slot()[MakeSection(TEXT("Creatures and breeding"), MakeCreatureSection())]
			+ SScrollBox::Slot()[MakeSection(TEXT("Items"), MakeItemSection())]
			+ SScrollBox::Slot()[MakeSection(TEXT("Quests and story"), MakeQuestSection())]
			+ SScrollBox::Slot()[MakeSection(TEXT("World, mining, village and saves"), MakeWorldSection())]
			+ SScrollBox::Slot()[MakeSection(TEXT("Debug views"), MakeDebugSection())]
		]
	];
}

// ------------------------------------------------------------
// ------------------------- SECTIONS -------------------------
// ------------------------------------------------------------

TSharedRef<SWidget> SPangeaDevMenu::MakeSetupSection()
{
	const TSharedRef<SWrapBox> Box = SNew(SWrapBox).UseAllottedSize(true);
	AddButton(Box, TEXT("Taming"), TEXT("A calm wild Korro 12 m ahead and 5 fruit in your bag. Stand in the open."),
		[](FPangeaDevCheats& Do) { Do.SetUpTaming(); });
	AddButton(Box, TEXT("Hunt"), TEXT("Midnight, a Cerato 50 m ahead, wind from it to you. Stand in the open, away from people."),
		[](FPangeaDevCheats& Do) { Do.SetUpHunt(); });
	AddButton(Box, TEXT("Riding"), TEXT("You get on a tamed Korro."), [](FPangeaDevCheats& Do) { Do.SetUpRiding(); });
	AddButton(Box, TEXT("Breeding"), TEXT("Takes you to the stable and moves a tamed Triceratops pair in."), [](FPangeaDevCheats& Do) { Do.SetUpBreeding(); });
	return Box;
}

TSharedRef<SWidget> SPangeaDevMenu::MakePlayerSection()
{
	const TSharedRef<SWrapBox> Box = SNew(SWrapBox).UseAllottedSize(true);
	AddToggle(Box, TEXT("God mode"), TEXT("You and your mount take no damage."), EPangeaDevToggle::God);
	AddToggle(Box, TEXT("Endless stamina and mana"), TEXT("Every stat except health stays full."), EPangeaDevToggle::EndlessStats);
	AddToggle(Box, TEXT("Unnoticed"), TEXT("Creatures and enemies stop sensing. Fights that already run go on, and a hit still makes them fight."),
		EPangeaDevToggle::Unnoticed);
	AddButton(Box, TEXT("Refill stats"), TEXT("Health, stamina and mana."), [](FPangeaDevCheats& Do) { Do.RefillStats(FPangeaDevCheats::GetHero()); });
	AddButton(Box, TEXT("Level up"), TEXT("Gives the missing experience."), [](FPangeaDevCheats& Do) { Do.LevelUp(FPangeaDevCheats::GetHero()); });
	AddButton(Box, TEXT("+5 skill points"), TEXT("To spend in the skill tree."), [](FPangeaDevCheats& Do) { Do.AddSkillPoints(5); });
	AddButton(Box, TEXT("+1000 currency"), TEXT("Adds currency."), [](FPangeaDevCheats& Do) { Do.AddCurrency(1000.0f); });
	AddButton(Box, TEXT("Pangea stats +5"), TEXT("Taming, stealth, tracking, persuasion and the others."),
		[](FPangeaDevCheats& Do) { Do.RaisePangeaAttributes(5.0f); });
	AddButton(Box, TEXT("Pangea stats -5"), TEXT("Not below zero."), [](FPangeaDevCheats& Do) { Do.RaisePangeaAttributes(-5.0f); });
	AddButton(Box, TEXT("Die"), TEXT("Tests death and respawn."), [](FPangeaDevCheats& Do) { Do.Kill(FPangeaDevCheats::GetHero()); });
	AddButton(Box, TEXT("Revive"), TEXT("Revives you on the spot."), [](FPangeaDevCheats& Do) { Do.Revive(FPangeaDevCheats::GetHero()); });
	AddButton(Box, TEXT("Fly"), TEXT("Walk ends it."), [](FPangeaDevCheats& Do) { Do.RunConsoleCommand(TEXT("Fly")); });
	AddButton(Box, TEXT("Ghost"), TEXT("Fly through walls. Walk ends it."), [](FPangeaDevCheats& Do) { Do.RunConsoleCommand(TEXT("Ghost")); });
	AddButton(Box, TEXT("Walk"), TEXT("Ends Fly and Ghost."), [](FPangeaDevCheats& Do) { Do.RunConsoleCommand(TEXT("Walk")); });
	AddButton(Box, TEXT("Teleport to view"), TEXT("To the point the camera looks at."), [](FPangeaDevCheats& Do) { Do.RunConsoleCommand(TEXT("Teleport")); });
	AddButton(Box, TEXT("Free camera"), TEXT("Press again to return."), [](FPangeaDevCheats& Do) { Do.RunConsoleCommand(TEXT("ToggleDebugCamera")); });
	AddButton(Box, TEXT("Go to place"), TEXT("To the creature, person or place picked above. You arrive beside it and face it."),
		[this](FPangeaDevCheats& Do) { Do.TeleportToPlace(GetPicked(PlacePicker)); });

	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(2.0f)[MakePicker(PlaceOptions, PlacePicker, TEXT("Pick a place to go to"), &FillPlaces)]
		+ SVerticalBox::Slot().AutoHeight()[Box];
}

TSharedRef<SWidget> SPangeaDevMenu::MakeTargetSection()
{
	const TSharedRef<SWrapBox> Box = SNew(SWrapBox).UseAllottedSize(true);
	AddToggle(Box, TEXT("Keep selected"), TEXT("This character stays selected wherever you look. Unticks when it is gone."), EPangeaDevToggle::KeepSelected);
	AddButton(Box, TEXT("Tame"), TEXT("Without food or minigame."), [](FPangeaDevCheats& Do) { Do.TameTarget(); });
	AddButton(Box, TEXT("Affection +25"), TEXT("Tamed creatures only."), [](FPangeaDevCheats& Do) { Do.ChangeTargetAffection(25.0f); });
	AddButton(Box, TEXT("Affection -25"), TEXT("Tamed creatures only."), [](FPangeaDevCheats& Do) { Do.ChangeTargetAffection(-25.0f); });
	AddButton(Box, TEXT("Provoke"), TEXT("The wild creature attacks you."), [](FPangeaDevCheats& Do) { Do.ProvokeTarget(); });
	AddButton(Box, TEXT("Suspicious"), TEXT("The wild creature suspects somebody where you are. Stay out of its sight, or it sees you at once."),
		[](FPangeaDevCheats& Do) { Do.MakeTargetSuspicious(); });
	AddButton(Box, TEXT("Scared"), TEXT("The wild creature runs from you."), [](FPangeaDevCheats& Do) { Do.FrightenTarget(); });
	AddButton(Box, TEXT("Forget me"), TEXT("The wild creature forgets you, what you did and the fight. If it sees you, it notices you again."),
		[](FPangeaDevCheats& Do) { Do.MakeTargetForget(); });
	AddButton(Box, TEXT("Refill stats"), TEXT("Health and the other stats."), [](FPangeaDevCheats& Do) { Do.RefillStats(Do.GetTarget()); });
	AddButton(Box, TEXT("Level up"), TEXT("Wild creatures gain no experience."), [](FPangeaDevCheats& Do) { Do.LevelUp(Do.GetTarget()); });
	AddButton(Box, TEXT("Bring here"), TEXT("In front of you."), [](FPangeaDevCheats& Do) { Do.BringTarget(); });
	AddButton(Box, TEXT("Kill"), TEXT("Counts as your hit, so you get the experience."), [](FPangeaDevCheats& Do) { Do.Kill(Do.GetTarget()); });
	AddButton(Box, TEXT("Revive"), TEXT("If the body is still there."), [](FPangeaDevCheats& Do) { Do.Revive(Do.GetTarget()); });
	AddButton(Box, TEXT("Remove"), TEXT("Disappears without a death."), [](FPangeaDevCheats& Do) { Do.DestroyTarget(); });

	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(2.0f)
		[
			SNew(STextBlock)
			.AutoWrapText(true)
			.Text_Lambda([this]() { return FText::FromString(Cheats->DescribeTarget()); })
		]
		+ SVerticalBox::Slot().AutoHeight()[Box];
}

TSharedRef<SWidget> SPangeaDevMenu::MakeCreatureSection()
{
	const TSharedRef<SWrapBox> Box = SNew(SWrapBox).UseAllottedSize(true);
	AddButton(Box, TEXT("Spawn wild"), TEXT("In front of you."), [this](FPangeaDevCheats& Do) { Do.SpawnCreature(GetPicked(CreaturePicker), false); });
	AddButton(Box, TEXT("Spawn tamed"), TEXT("In front of you, as your companion."),
		[this](FPangeaDevCheats& Do) { Do.SpawnCreature(GetPicked(CreaturePicker), true); });
	AddButton(Box, TEXT("Revive companions"), TEXT("Every packed companion."), [](FPangeaDevCheats& Do) { Do.ReviveCompanions(); });
	AddToggle(Box, TEXT("Freeze everyone else"), TEXT("Creatures, NPCs and enemies stand still."), EPangeaDevToggle::FreezeOthers);
	AddCalls(Box, TEXT("Breeding"));

	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(2.0f)[MakePicker(CreatureOptions, CreaturePicker, TEXT("Pick a creature"), &FillCreatures)]
		+ SVerticalBox::Slot().AutoHeight()[Box];
}

TSharedRef<SWidget> SPangeaDevMenu::MakeItemSection()
{
	const TSharedRef<SWrapBox> Box = SNew(SWrapBox).UseAllottedSize(true);
	Box->AddSlot().Padding(2.0f)
	[
		SNew(SNumericEntryBox<int32>)
		.MinValue(1)
		.MaxValue(9999)
		.MinDesiredValueWidth(60.0f)
		.Value_Lambda([this]() { return TOptional<int32>(ItemQuantity); })
		.OnValueCommitted_Lambda([this](const int32 Value, ETextCommit::Type) { ItemQuantity = Value; })
	];
	AddButton(Box, TEXT("Give"), TEXT("Into your inventory."), [this](FPangeaDevCheats& Do) { Do.GiveItem(GetPicked(ItemPicker), ItemQuantity); });

	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(2.0f)[MakePicker(ItemOptions, ItemPicker, TEXT("Pick an item"), &FillItems)]
		+ SVerticalBox::Slot().AutoHeight()[Box];
}

TSharedRef<SWidget> SPangeaDevMenu::MakeQuestSection()
{
	const TSharedRef<SWrapBox> Tracked = SNew(SWrapBox).UseAllottedSize(true);
	AddButton(Tracked, TEXT("Next objective"), TEXT("Completes the active objectives of the tracked quest."),
		[](FPangeaDevCheats& Do) { Do.ProceedTrackedQuest(); });
	AddButton(Tracked, TEXT("Complete tracked quest"), TEXT("Runs through all its objectives."), [](FPangeaDevCheats& Do) { Do.CompleteTrackedQuest(); });
	AddButton(Tracked, TEXT("Go to quest target"), TEXT("Teleports you to the tracked objective."), [](FPangeaDevCheats& Do) { Do.TeleportToQuestTarget(); });
	AddButton(Tracked, TEXT("Discover map"), TEXT("Every location, for fast travel."), [](FPangeaDevCheats& Do) { Do.DiscoverMap(); });

	const TSharedRef<SWrapBox> Picked = SNew(SWrapBox).UseAllottedSize(true);
	AddButton(Picked, TEXT("Start"), TEXT("Starts the picked quest."), [this](FPangeaDevCheats& Do) { Do.StartQuest(GetPicked(QuestPicker)); });
	AddButton(Picked, TEXT("Complete"), TEXT("Starts the picked quest if needed, then completes it."),
		[this](FPangeaDevCheats& Do) { Do.CompleteQuest(GetPicked(QuestPicker)); });

	const TSharedRef<SWrapBox> State = SNew(SWrapBox).UseAllottedSize(true);
	State->AddSlot().Padding(2.0f)
	[
		SNew(SNumericEntryBox<int32>)
		.MinDesiredValueWidth(60.0f)
		.Value_Lambda([this]() { return TOptional<int32>(WorldStateValue); })
		.OnValueCommitted_Lambda([this](const int32 Value, ETextCommit::Type) { WorldStateValue = Value; })
	];
	AddButton(State, TEXT("Set"), TEXT("Writes the value. Zero clears a flag."),
		[this](FPangeaDevCheats& Do) { Do.SetWorldState(GetPicked(WorldStatePicker), WorldStateValue); });
	State->AddSlot().Padding(6.0f, 4.0f)
	[
		SNew(STextBlock)
		.Text_Lambda([this]()
			{
				const UPangeaWorldStateSubsystem* const WorldState = FPangeaDevCheats::GetWorldState();
				const FGameplayTag Key = FGameplayTag::RequestGameplayTag(*GetPicked(WorldStatePicker), false);
				if (WorldState == nullptr || !Key.IsValid())
				{
					return FText::GetEmpty();
				}

				return FText::FromString(FString::Printf(TEXT("Now: %d"), WorldState->GetValue(Key)));
			})
	];

	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()[Tracked]
		+ SVerticalBox::Slot().AutoHeight().Padding(2.0f)[MakePicker(QuestOptions, QuestPicker, TEXT("Pick a quest"), &FillQuests)]
		+ SVerticalBox::Slot().AutoHeight()[Picked]
		+ SVerticalBox::Slot().AutoHeight().Padding(2.0f)[MakePicker(WorldStateOptions, WorldStatePicker, TEXT("Pick a story flag"), &FillWorldStates)]
		+ SVerticalBox::Slot().AutoHeight()[State];
}

TSharedRef<SWidget> SPangeaDevMenu::MakeWorldSection()
{
	const TSharedRef<SWrapBox> Box = SNew(SWrapBox).UseAllottedSize(true);
	for (const float Speed : {0.1f, 0.5f, 1.0f, 3.0f, 10.0f})
	{
		AddButton(Box, FString::Printf(TEXT("Speed x%g"), Speed), TEXT("Game speed."), [Speed](FPangeaDevCheats& Do) { Do.SetGameSpeed(Speed); });
	}

	const TPair<const TCHAR*, float> Times[] = {{TEXT("Morning"), 8.0f}, {TEXT("Noon"), 12.0f}, {TEXT("Evening"), 18.0f}, {TEXT("Night"), 0.0f}};
	for (const TPair<const TCHAR*, float>& Time : Times)
	{
		const float Hours = Time.Value;
		AddButton(Box, Time.Key, TEXT("Moves the day and night clock. In the dark, creatures notice you more slowly."),
			[Hours](FPangeaDevCheats& Do) { Do.SetTimeOfDay(Hours); });
	}
	AddVariables(Box, TEXT("Time of day"));

	const TPair<const TCHAR*, FVector> Winds[] = {{TEXT("north"), FVector::ForwardVector}, {TEXT("east"), FVector::RightVector}, {TEXT("south"), FVector::BackwardVector}, {TEXT("west"), FVector::LeftVector}};
	for (const TPair<const TCHAR*, FVector>& Direction : Winds)
	{
		const double WindSpeed = 500.0;
		const FVector Wind = Direction.Value * WindSpeed;
		AddButton(Box, FString::Printf(TEXT("Wind %s"), Direction.Key), FString::Printf(TEXT("Fixes a wind of 5 m/s that blows to the %s. Scent, plants and leaves follow it."), Direction.Key),
			[Wind](FPangeaDevCheats& Do) { Do.SetWind(Wind); });
	}
	AddButton(Box, TEXT("No wind"), TEXT("Scent stays around its source."), [](FPangeaDevCheats& Do) { Do.SetWind(FVector::ZeroVector); });
	AddButton(Box, TEXT("Level wind"), TEXT("Back to the wind of the level."), [](FPangeaDevCheats& Do) { Do.ClearWind(); });
	AddCalls(Box, TEXT("Mining"));
	AddButton(Box, TEXT("Dev save"), TEXT("Saves to its own slot, PangeaDevMenu. The game treats that slot as the current one afterwards."),
		[](FPangeaDevCheats& Do) { Do.Save(); });
	AddButton(Box, TEXT("Dev load"), TEXT("Loads the slot PangeaDevMenu."), [](FPangeaDevCheats& Do) { Do.Load(); });

	return Box;
}

TSharedRef<SWidget> SPangeaDevMenu::MakeDebugSection()
{
	const TSharedRef<SWrapBox> Box = SNew(SWrapBox).UseAllottedSize(true);
	AddVariables(Box, TEXT("Debug views"));
	AddToggle(Box, TEXT("Weapon and bite traces"), TEXT("Draws the hit traces while an attack swings."), EPangeaDevToggle::WeaponTraces);

	const TPair<const TCHAR*, const TCHAR*> Commands[] = {
		{TEXT("AI debugger"), TEXT("EnableGDT")},
		{TEXT("Navigation mesh"), TEXT("show Navigation")},
		{TEXT("Collision"), TEXT("show Collision")},
		{TEXT("Abilities and attributes"), TEXT("showdebug abilitysystem")},
		{TEXT("Animation"), TEXT("showdebug animation")},
		{TEXT("World Partition cells"), TEXT("wp.Runtime.ToggleDrawRuntimeHash2D")},
		{TEXT("Frame rate"), TEXT("stat fps")},
		{TEXT("Frame times"), TEXT("stat unit")},
		{TEXT("Game thread"), TEXT("stat game")},
	};
	for (const TPair<const TCHAR*, const TCHAR*>& Command : Commands)
	{
		const FString Line = Command.Value;
		AddButton(Box, Command.Key, Line + TEXT("\nPress again to hide it."), [Line](FPangeaDevCheats& Do) { Do.RunConsoleCommand(Line); });
	}

	return Box;
}

// ------------------------------------------------------------
// ------------------------- PARTS ----------------------------
// ------------------------------------------------------------

TSharedRef<SWidget> SPangeaDevMenu::MakeSection(const FString& Title, const TSharedRef<SWidget>& Content)
{
	return SNew(SExpandableArea)
		.AreaTitle(FText::FromString(Title))
		.Padding(6.0f)
		.BodyContent()[Content];
}

void SPangeaDevMenu::AddButton(const TSharedRef<SWrapBox>& Box, const FString& Label, const FString& ToolTip, TFunction<void(FPangeaDevCheats&)> Action)
{
	Box->AddSlot().Padding(2.0f)
	[
		SNew(SButton)
		.Text(FText::FromString(Label))
		.ToolTipText(FText::FromString(ToolTip))
		.OnClicked_Lambda([this, Action = MoveTemp(Action)]()
			{
				Action(*Cheats);
				return FReply::Handled();
			})
	];
}

void SPangeaDevMenu::AddToggle(const TSharedRef<SWrapBox>& Box, const FString& Label, const FString& ToolTip, const EPangeaDevToggle Toggle)
{
	Box->AddSlot().Padding(4.0f)
	[
		SNew(SCheckBox)
		.ToolTipText(FText::FromString(ToolTip))
		.IsChecked_Lambda([this, Toggle]() { return Cheats->IsOn(Toggle) ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
		.OnCheckStateChanged_Lambda([this, Toggle](const ECheckBoxState State) { Cheats->SetOn(Toggle, State == ECheckBoxState::Checked); })
		[
			SNew(STextBlock).Text(FText::FromString(Label))
		]
	];
}

void SPangeaDevMenu::AddCalls(const TSharedRef<SWrapBox>& Box, const FStringView Section)
{
	for (const FPangeaDevCall& DevCall : FPangeaDevCheats::GetCalls())
	{
		if (Section == DevCall.Section)
		{
			AddButton(Box, DevCall.Label, DevCall.ToolTip, [&DevCall](FPangeaDevCheats& Do) { Do.Call(DevCall); });
		}
	}
}

void SPangeaDevMenu::AddVariables(const TSharedRef<SWrapBox>& Box, const FStringView Section)
{
	for (const FPangeaDevVariable& Variable : FPangeaDevCheats::GetVariables())
	{
		if (Section != Variable.Section)
		{
			continue;
		}

		Box->AddSlot().Padding(4.0f)
		[
			SNew(SCheckBox)
			.ToolTipText(FText::FromString(Variable.ToolTip))
			.IsChecked_Lambda([&Variable]()
				{
					const IConsoleVariable* const Found = IConsoleManager::Get().FindConsoleVariable(Variable.Name);
					return Found != nullptr && Found->GetInt() != 0 ? ECheckBoxState::Checked : ECheckBoxState::Unchecked;
				})
			.OnCheckStateChanged_Lambda([&Variable](const ECheckBoxState State)
				{
					if (IConsoleVariable* const Found = IConsoleManager::Get().FindConsoleVariable(Variable.Name))
					{
						Found->Set(State == ECheckBoxState::Checked ? Variable.ValueWhenOn : 0, ECVF_SetByConsole);
					}
				})
			[
				SNew(STextBlock).Text(FText::FromString(Variable.Label))
			]
		];
	}
}

TSharedRef<SWidget> SPangeaDevMenu::MakePicker(FOptions& Options, TSharedPtr<SSearchableComboBox>& OutPicker, const FString& Hint, void (*Fill)(FOptions&))
{
	return SAssignNew(OutPicker, SSearchableComboBox)
		.OptionsSource(&Options)
		.OnGenerateWidget_Lambda([](const TSharedPtr<FString> Option)
			{ return SNew(STextBlock).Text(FText::FromString(FPackageName::ObjectPathToObjectName(*Option))).ToolTipText(FText::FromString(*Option)); })
		.OnComboBoxOpening_Lambda([&Options, &OutPicker, Fill]()
			{
				Options.Reset();
				Fill(Options);
				Options.Sort([](const TSharedPtr<FString>& Left, const TSharedPtr<FString>& Right)
					{ return FPackageName::ObjectPathToObjectName(*Left) < FPackageName::ObjectPathToObjectName(*Right); });
				OutPicker->RefreshOptions();
			})
		[
			SNew(STextBlock)
			.Text_Lambda([&OutPicker, Hint]()
				{
					const FString Picked = GetPicked(OutPicker);
					return FText::FromString(Picked.IsEmpty() ? Hint : FPackageName::ObjectPathToObjectName(Picked));
				})
		];
}

FString SPangeaDevMenu::GetPicked(const TSharedPtr<SSearchableComboBox>& Picker)
{
	const TSharedPtr<FString> Picked = Picker.IsValid() ? Picker->GetSelectedItem() : nullptr;
	return Picked.IsValid() ? *Picked : FString();
}

void SPangeaDevMenu::FillCreatures(FOptions& Options)
{
	TArray<FAssetData> Definitions;
	IAssetRegistry::GetChecked().GetAssetsByClass(UPangeaCreatureDefinition::StaticClass()->GetClassPathName(), Definitions, true);
	for (const FAssetData& Definition : Definitions)
	{
		Options.Add(MakeShared<FString>(Definition.GetObjectPathString()));
	}
}

void SPangeaDevMenu::FillPlaces(FOptions& Options)
{
	for (const TPair<FString, FVector>& Place : FPangeaDevCheats::GetPlaces())
	{
		Options.Add(MakeShared<FString>(Place.Key));
	}
}

void SPangeaDevMenu::FillItems(FOptions& Options)
{
	TSet<FTopLevelAssetPath> Classes;
	IAssetRegistry::GetChecked().GetDerivedClassNames({FTopLevelAssetPath(TEXT("/Script/InventorySystem"), TEXT("ACFItem"))}, {}, Classes);
	for (const FTopLevelAssetPath& Class : Classes)
	{
		const FString Path = Class.ToString();
		const FString Name = Class.GetAssetName().ToString();
		if (!Path.StartsWith(TEXT("/Script/")) && !Name.StartsWith(TEXT("SKEL_")) && !Name.StartsWith(TEXT("REINST_")))
		{
			Options.Add(MakeShared<FString>(Path));
		}
	}
}

void SPangeaDevMenu::FillQuests(FOptions& Options)
{
	UAQSQuestManagerComponent* const Quests = FPangeaDevCheats::GetQuests();
	if (Quests == nullptr)
	{
		return;
	}

	// The tags of objectives are children of Quest too, so ask the quest database which ones are quests.
	const FGameplayTag Root = FGameplayTag::RequestGameplayTag(TEXT("Quest"), false);
	for (const FGameplayTag& Tag : UGameplayTagsManager::Get().RequestGameplayTagChildren(Root))
	{
		if (Quests->GetQuestFromDB(Tag) != nullptr)
		{
			Options.Add(MakeShared<FString>(Tag.ToString()));
		}
	}
}

void SPangeaDevMenu::FillWorldStates(FOptions& Options)
{
	const FGameplayTag Root = FGameplayTag::RequestGameplayTag(TEXT("Pangea.WorldState"), false);
	for (const FGameplayTag& Tag : UGameplayTagsManager::Get().RequestGameplayTagChildren(Root))
	{
		Options.Add(MakeShared<FString>(Tag.ToString()));
	}
}
