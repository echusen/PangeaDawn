#include "Editor.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Commands/Commands.h"
#include "Framework/Commands/UICommandList.h"
#include "Framework/Docking/TabManager.h"
#include "Kismet2/DebuggerCommands.h"
#include "Modules/ModuleManager.h"
#include "ISettingsModule.h"
#include "Styling/AppStyle.h"
#include "ToolMenus.h"
#include "Widgets/Docking/SDockTab.h"
#include "WorkspaceMenuStructure.h"
#include "WorkspaceMenuStructureModule.h"

#include "Creator/PangeaContentCheck.h"
#include "Creator/SPangeaBalanceTable.h"
#include "Creator/SPangeaCreatorPanels.h"
#include "DevMenu/PangeaDevCheats.h"
#include "DevMenu/SPangeaDevMenu.h"
#include "Settings/PangeaStealthSettings.h"

#define LOCTEXT_NAMESPACE "PangeaEditorModule"

/** Keyboard shortcut of the dev menu. Change it in Editor Preferences > Keyboard Shortcuts. */
class FPangeaDevMenuCommands : public TCommands<FPangeaDevMenuCommands>
{
public:
	FPangeaDevMenuCommands()
		: TCommands(TEXT("PangeaDevMenu"), LOCTEXT("Context", "Pangea Dev Menu"), NAME_None, FAppStyle::GetAppStyleSetName())
	{
	}

	virtual void RegisterCommands() override
	{
		UI_COMMAND(Open, "Open Pangea Dev Menu", "Opens the cheats and debug views for the running game.", EUserInterfaceActionType::Button, FInputChord(EKeys::F7));
	}

	TSharedPtr<FUICommandInfo> Open;
};

class FPangeaEditorModule : public IModuleInterface
{
public:
	virtual void StartupModule() override
	{
		// Game features load ACF animation Blueprints during engine init, before AscentEditor's PostEngineInit
		// phase. Without its graph nodes ACF_SimpleTemplate_ABP compiles to a frozen reference pose.
		FModuleManager::Get().LoadModule(TEXT("AscentEditor"));

		if (!FSlateApplication::IsInitialized())
		{
			// Commandlets, for example the cook, have no Editor windows.
			return;
		}

		FGlobalTabmanager::Get()
			->RegisterNomadTabSpawner(DevMenuTab, FOnSpawnTab::CreateRaw(this, &FPangeaEditorModule::SpawnDevMenu))
			.SetDisplayName(LOCTEXT("DevMenuTitle", "Pangea Dev Menu"))
			.SetTooltipText(LOCTEXT("DevMenuToolTip", "Cheats and debug views for the running game."))
			.SetGroup(WorkspaceMenu::GetMenuStructure().GetToolsCategory());

		RegisterTab<SPangeaNewCreatureWizard>(NewCreatureTab, LOCTEXT("NewCreatureTitle", "New Creature"));
		RegisterTab<SPangeaNewFromTemplatePanel>(NewFromTemplateTab, LOCTEXT("NewFromTemplateTitle", "New From Template"));
		RegisterTab<SPangeaPlacePanel>(PlaceTab, LOCTEXT("PlaceTitle", "Place In Level"));
		RegisterTab<SPangeaBalanceTable>(BalanceTab, LOCTEXT("BalanceTitle", "Creature Balance"));
		RegisterTab<SPangeaRemovePanel>(RemoveTab, LOCTEXT("RemoveTitle", "Remove Content"));
		UToolMenus::RegisterStartupCallback(FSimpleMulticastDelegate::FDelegate::CreateRaw(this, &FPangeaEditorModule::FillMenu));

		// The command list for keys pressed in the running game does not exist yet while modules load.
		FPangeaDevMenuCommands::Register();
		FEditorDelegates::PreBeginPIE.AddStatic(&FPangeaEditorModule::MapShortcut);
	}

	virtual void ShutdownModule() override
	{
		if (FSlateApplication::IsInitialized())
		{
			for (const FName Tab : {DevMenuTab, NewCreatureTab, NewFromTemplateTab, PlaceTab, BalanceTab, RemoveTab})
			{
				FGlobalTabmanager::Get()->UnregisterNomadTabSpawner(Tab);
			}

			UToolMenus::UnRegisterStartupCallback(this);
			UToolMenus::UnregisterOwner(this);
			FPangeaDevMenuCommands::Unregister();
		}

		Cheats.Reset();
	}

private:
	/** Tab that only holds one widget. The Pangea menu opens it, so the Tools menu does not list it again. */
	template <typename WidgetType>
	static void RegisterTab(const FName Tab, const FText& Title)
	{
		FGlobalTabmanager::Get()
			->RegisterNomadTabSpawner(Tab, FOnSpawnTab::CreateLambda([](const FSpawnTabArgs&) { return SNew(SDockTab).TabRole(ETabRole::NomadTab)[SNew(WidgetType)]; }))
			.SetDisplayName(Title)
			.SetMenuType(ETabSpawnerMenuType::Hidden);
	}

	/** Adds the Pangea menu to the menu bar of the level editor. */
	void FillMenu()
	{
		FToolMenuOwnerScoped Owner(this);
		UToolMenu* const Menu = UToolMenus::Get()->ExtendMenu(TEXT("LevelEditor.MainMenu"))->AddSubMenu(
			Owner.GetOwner(), NAME_None, TEXT("Pangea"), LOCTEXT("PangeaMenu", "Pangea"), LOCTEXT("PangeaMenuToolTip", "Make and place content of Pangea Dawn."));

		const auto AddTab = [](FToolMenuSection& Section, const FName Tab, const FText& Label, const FText& ToolTip)
		{
			Section.AddMenuEntry(Tab, Label, ToolTip, FSlateIcon(), FUIAction(FExecuteAction::CreateLambda([Tab]() { FGlobalTabmanager::Get()->TryInvokeTab(Tab); })));
		};

		FToolMenuSection& Create = Menu->AddSection(TEXT("Create"), LOCTEXT("CreateSection", "Create"));
		AddTab(Create, NewCreatureTab, LOCTEXT("NewCreature", "New Creature..."), LOCTEXT("NewCreatureToolTip", "Makes a new dinosaur step by step, from a creature that works already."));
		AddTab(Create, NewFromTemplateTab, LOCTEXT("NewFromTemplate", "New From Template..."),
			LOCTEXT("NewFromTemplateToolTip", "Makes quests, dialogues, people, items, recipes, resources, nests, mines, buildings and more from ones that work already."));
		AddTab(Create, RemoveTab, LOCTEXT("Remove", "Remove Content..."),
			LOCTEXT("RemoveToolTip", "Takes back something this menu made, with its table rows and gameplay tags."));

		FToolMenuSection& Level = Menu->AddSection(TEXT("Level"), LOCTEXT("LevelSection", "Level"));
		AddTab(Level, PlaceTab, LOCTEXT("Place", "Place In Level..."), LOCTEXT("PlaceToolTip", "Places creatures, people, resources, pickups, quest spots, mines, buildings and more where you look."));

		FToolMenuSection& Check = Menu->AddSection(TEXT("Check"), LOCTEXT("CheckSection", "Check"));
		Check.AddMenuEntry(TEXT("CheckContent"), LOCTEXT("CheckContent", "Check All Content"),
			LOCTEXT("CheckContentToolTip", "Looks for setup mistakes in creatures, quests, dialogues and the open level, and lists them in the Message Log."), FSlateIcon(),
			FUIAction(FExecuteAction::CreateStatic(&FPangeaContentCheck::Show)));
		AddTab(Check, BalanceTab, LOCTEXT("Balance", "Creature Balance..."), LOCTEXT("BalanceToolTip", "All creatures side by side: health, damage, speed, senses, taming and growth."));
		AddTab(Check, DevMenuTab, LOCTEXT("DevMenu", "Dev Menu"), LOCTEXT("DevMenuEntryToolTip", "Cheats and debug views for the running game. F7 while you play."));
		Check.AddMenuEntry(TEXT("PangeaSettings"), LOCTEXT("PangeaSettings", "Pangea Settings"), LOCTEXT("PangeaSettingsToolTip", "Rules of the whole game, in the Project Settings."),
			FSlateIcon(), FUIAction(FExecuteAction::CreateStatic(&FPangeaEditorModule::OpenSettings)));
	}

	static void OpenSettings()
	{
		const UPangeaStealthSettings* const Settings = GetDefault<UPangeaStealthSettings>();
		FModuleManager::LoadModuleChecked<ISettingsModule>(TEXT("Settings")).ShowViewer(Settings->GetContainerName(), Settings->GetCategoryName(), Settings->GetSectionName());
	}

	static void MapShortcut(const bool bIsSimulating)
	{
		const TSharedPtr<FUICommandList>& Actions = FPlayWorldCommands::GlobalPlayWorldActions;
		const TSharedPtr<FUICommandInfo>& Open = FPangeaDevMenuCommands::Get().Open;
		if (Actions.IsValid() && !Actions->IsActionMapped(Open))
		{
			Actions->MapAction(Open, FExecuteAction::CreateStatic(&FPangeaEditorModule::OpenDevMenu));
		}
	}

	static void OpenDevMenu()
	{
		// The running game holds the mouse; give it back so the menu can be clicked.
		FSlateApplication::Get().ClearKeyboardFocus(EFocusCause::SetDirectly);
		FSlateApplication::Get().ResetToDefaultInputSettings();
		FGlobalTabmanager::Get()->TryInvokeTab(DevMenuTab);
	}

	TSharedRef<SDockTab> SpawnDevMenu(const FSpawnTabArgs& Arguments)
	{
		// Outlives the tab: god mode stays on after the menu is closed.
		if (!Cheats.IsValid())
		{
			Cheats = MakeShared<FPangeaDevCheats>();
		}

		return SNew(SDockTab).TabRole(ETabRole::NomadTab)[SNew(SPangeaDevMenu, Cheats.ToSharedRef())];
	}

	inline static const FName DevMenuTab = TEXT("PangeaDevMenu");
	inline static const FName NewCreatureTab = TEXT("PangeaNewCreature");
	inline static const FName NewFromTemplateTab = TEXT("PangeaNewFromTemplate");
	inline static const FName PlaceTab = TEXT("PangeaPlace");
	inline static const FName BalanceTab = TEXT("PangeaBalance");
	inline static const FName RemoveTab = TEXT("PangeaRemove");

	TSharedPtr<FPangeaDevCheats> Cheats;
};

IMPLEMENT_MODULE(FPangeaEditorModule, PangeaEditor)

#undef LOCTEXT_NAMESPACE
