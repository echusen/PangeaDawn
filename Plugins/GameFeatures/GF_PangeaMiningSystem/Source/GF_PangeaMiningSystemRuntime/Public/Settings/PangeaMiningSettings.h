#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"

#include "PangeaMiningSettings.generated.h"

/** Rules and texts for all mines: how a convoy walks, how close the player must be, and what signs and menus say. Levels, costs and crews are in the mining site definition. Edit it in the Project Settings under Pangea. */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Mining"))
class GF_PANGEAMININGSYSTEMRUNTIME_API UPangeaMiningSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override
	{
		return TEXT("Pangea");
	}

	/** Distance between the handler and the draft animal that follows while they walk. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Convoy", meta = (ClampMin = "350.0", ClampMax = "550.0", Units = "cm"))
	float DraftGap = 400.0f;

	/** Radius of the half circle in which a convoy turns round after unloading. A small one makes the cart swing sharply; a large one needs more open ground. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Convoy", meta = (ClampMin = "400.0", ClampMax = "2000.0", Units = "cm"))
	float TurnRadius = 600.0f;

	/** Largest angle between the cart and the animal that pulls it. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Convoy", meta = (ClampMin = "20.0", ClampMax = "85.0", Units = "deg"))
	float MaxCartAngle = 75.0f;

	/** Where the escorts walk, measured forwards from the middle of the cart. Negative is behind the middle. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Convoy", meta = (Units = "cm"))
	float EscortForward = 50.0f;

	/** Where the escorts walk, measured sideways from the middle of the cart or of the handler. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Convoy", meta = (ClampMin = "150.0", Units = "cm"))
	float EscortSide = 240.0f;

	/** Distance between one pair of escorts and the next pair behind it. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Convoy", meta = (ClampMin = "100.0", Units = "cm"))
	float EscortRowDistance = 200.0f;

	/** Slowest pace of a convoy member that waits for the others. 1 is the travel speed of the mine level. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Convoy", meta = (ClampMin = "0.1", ClampMax = "1.0"))
	float SlowestPace = 0.5f;

	/** Fastest pace of a draft animal that catches up. 1 is the travel speed of the mine level. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Convoy", meta = (ClampMin = "1.0", ClampMax = "2.0"))
	float DraftCatchUpPace = 1.1f;

	/** Fastest pace of an escort that catches up. 1 is the travel speed of the mine level. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Convoy", meta = (ClampMin = "1.0", ClampMax = "3.0"))
	float EscortCatchUpPace = 1.3f;

	/** The player must be this close to a mine to recruit workers or to assign a creature. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Mine", meta = (ClampMin = "100.0", Units = "cm"))
	float ManageReach = 600.0f;

	/** The player must be this close to the chest of a mine to open it. Counts for chests that appear after the change. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Mine", meta = (ClampMin = "50.0", Units = "cm"))
	float ChestReach = 140.0f;

	/** Seconds that the body of a dead worker stays at the mine. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Mine", meta = (ClampMin = "0.5", Units = "s"))
	float DeadWorkerSeconds = 10.0f;

	/** Sign above a mine. Placeholders: {Level}, {Stored}, {Capacity}. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Texts|Signs And Prompts", meta = (MultiLine = "true"))
	FText MineSignText = NSLOCTEXT("PangeaMining", "MineSign", "Mining Site L{Level}\nStored {Stored} / {Capacity}");

	/** Prompt at a mine. Placeholder: {Level}. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Texts|Signs And Prompts")
	FText MinePromptText = NSLOCTEXT("PangeaMining", "MinePrompt", "Mining Site (Level {Level})");

	/** Prompt at a mine that can be upgraded now. Placeholder: {Level}. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Texts|Signs And Prompts")
	FText UpgradePromptText = NSLOCTEXT("PangeaMining", "UpgradePrompt", "Upgrade Mining Site (Level {Level})");

	/** Sign above the chest of a mine. Placeholder: {Count}. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Texts|Signs And Prompts", meta = (MultiLine = "true"))
	FText ChestSignText = NSLOCTEXT("PangeaMining", "ChestSign", "Mining Chest\n{Count} items");

	/** Prompt at the chest of a mine. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Texts|Signs And Prompts")
	FText ChestPromptText = NSLOCTEXT("PangeaMining", "ChestPrompt", "Open Mining Chest");

	/** Sign above the settlement stockpile. Placeholder: {Count}. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Texts|Signs And Prompts", meta = (MultiLine = "true"))
	FText StockpileSignText = NSLOCTEXT("PangeaMining", "StockpileSign", "Settlement Stockpile\n{Count} items");

	/** Prompt at the settlement stockpile. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Texts|Signs And Prompts")
	FText StockpilePromptText = NSLOCTEXT("PangeaMining", "StockpilePrompt", "Open Settlement Stockpile");

	/** Title of the menu. Placeholder: {Level}. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Texts|Mine Menu")
	FText MineTitleText = NSLOCTEXT("PangeaMining", "MineTitle", "Mining Site Level {Level}");

	/** What the next level brings. Placeholders: {Level}, {Capacity}, {Production}. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Texts|Mine Menu")
	FText NextLevelText = NSLOCTEXT("PangeaMining", "NextLevel", "Next Level: {Level}  Storage: {Capacity}  Auto/Day: {Production}");

	/** Shown in place of the next level when there is none. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Texts|Mine Menu")
	FText LastLevelText = NSLOCTEXT("PangeaMining", "LastLevel", "Site is at max level.");

	/** State of the mine. Placeholders: {Stored}, {Capacity}, {Speed}, {Production}, {Workers}, {Guards}, {Couriers}, {ShipmentLoss}, {DeathChance}, {Vacancies}, {Days}. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Texts|Mine Menu", meta = (MultiLine = "true"))
	FText MineStatusText = NSLOCTEXT("PangeaMining", "MineStatus", "Stored: {Stored}/{Capacity}\nManual Speed: {Speed}x\nFull-Crew Production: {Production}/day (scales with living miners)\nLiving Workers: {Workers}  Guards: {Guards}  Couriers: {Couriers}\nShipment Loss: {ShipmentLoss}%  Day-End Death Chance: {DeathChance}% per living miner, unattended only\nVacancies: {Vacancies}  Completed Mining Days: {Days}");

	/** Cost of the next level when the player pays. Placeholder: {Cost}, one line for each item. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Texts|Mine Menu", meta = (MultiLine = "true"))
	FText UpgradeCostText = NSLOCTEXT("PangeaMining", "UpgradeCost", "Next Upgrade Cost:\n{Cost}");

	/** Cost of the next level when the settlement stockpile pays. Placeholder: {Cost}, one line for each item. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Texts|Mine Menu", meta = (MultiLine = "true"))
	FText UpgradeCostStockpileText = NSLOCTEXT("PangeaMining", "UpgradeCostStockpile", "Next Upgrade Cost, paid from the settlement stockpile:\n{Cost}");

	/** Shown in place of the cost when there is no next level. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Texts|Mine Menu")
	FText NoUpgradeText = NSLOCTEXT("PangeaMining", "NoUpgrade", "No further upgrades.");

	/** One item of a cost. Placeholders: {Item}, {Available}, {Needed}. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Texts|Mine Menu")
	FText CostItemText = NSLOCTEXT("PangeaMining", "CostItem", "{Item} {Available}/{Needed}");

	/** Upgrade button. Placeholder: {Level}. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Texts|Mine Menu")
	FText UpgradeButtonText = NSLOCTEXT("PangeaMining", "UpgradeButton", "Upgrade To Level {Level}");

	/** Upgrade button when there is no next level. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Texts|Mine Menu")
	FText UpgradeButtonLastLevelText = NSLOCTEXT("PangeaMining", "UpgradeButtonLastLevel", "Max Level Reached");

	/** Recruit button. Placeholder: {Cost}. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Texts|Mine Menu")
	FText RecruitButtonText = NSLOCTEXT("PangeaMining", "RecruitButton", "Recruit One Miner: {Cost}");

	/** Recruit button when the level has no recruitment cost, which also makes recruiting impossible. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Texts|Mine Menu")
	FText RecruitButtonNoCostText = NSLOCTEXT("PangeaMining", "RecruitButtonNoCost", "Recruitment cost not configured");

	/** No creature is near enough to be assigned. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Texts|Mine Menu|Creature")
	FText NoCreatureText = NSLOCTEXT("PangeaMining", "NoCreature", "Bring a tamed creature here to haul ore and raise production.");

	/** The mine has no production of its own yet. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Texts|Mine Menu|Creature")
	FText CreatureNeedsMinersText = NSLOCTEXT("PangeaMining", "CreatureNeedsMiners", "Once miners work here, a tamed creature can help them.");

	/** A creature can be assigned. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Texts|Mine Menu|Creature")
	FText CreatureFreeText = NSLOCTEXT("PangeaMining", "CreatureFree", "A tamed creature can haul ore here. It cannot follow or fight while it works.");

	/** Button that assigns a creature. Placeholders: {Creature}, {Level}, {Bonus}. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Texts|Mine Menu|Creature")
	FText AssignCreatureText = NSLOCTEXT("PangeaMining", "AssignCreature", "Put {Creature} (Level {Level}) To Work: +{Bonus} Ore");

	/** Button that offers the next creature. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Texts|Mine Menu|Creature")
	FText NextCreatureText = NSLOCTEXT("PangeaMining", "NextCreature", "Choose Another Creature");

	/** A creature is assigned. Placeholders: {Creature}, {Bonus}. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Texts|Mine Menu|Creature")
	FText CreatureWorksText = NSLOCTEXT("PangeaMining", "CreatureWorks", "{Creature} works here: +{Bonus} ore. It cannot follow or fight meanwhile.");

	/** Button that takes the creature off work. Placeholder: {Creature}. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Texts|Mine Menu|Creature")
	FText ReleaseCreatureText = NSLOCTEXT("PangeaMining", "ReleaseCreature", "Call {Creature} Back");

	/** Title of the menu. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Texts|Chest Menu")
	FText ChestTitleText = NSLOCTEXT("PangeaMining", "ChestTitle", "Mining Chest");

	/** Contents of the chest. Placeholder: {Items}, one line for each item. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Texts|Chest Menu", meta = (MultiLine = "true"))
	FText ChestContentsText = NSLOCTEXT("PangeaMining", "ChestContents", "Stored Items:\n{Items}");

	/** One item in the chest. Placeholders: {Item}, {Count}. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Texts|Chest Menu")
	FText ChestItemText = NSLOCTEXT("PangeaMining", "ChestItem", "{Item} x{Count}");

	/** Shown in place of the contents. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Texts|Chest Menu")
	FText ChestEmptyText = NSLOCTEXT("PangeaMining", "ChestEmpty", "Chest is empty.");

	/** Button that takes everything. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Texts|Chest Menu")
	FText WithdrawAllButtonText = NSLOCTEXT("PangeaMining", "WithdrawAllButton", "Withdraw All");

	/** Title of the menu. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Texts|Stockpile Menu")
	FText StockpileTitleText = NSLOCTEXT("PangeaMining", "StockpileTitle", "Settlement Stockpile");

	/** How much is stored. Placeholder: {Count}. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Texts|Stockpile Menu")
	FText StockpileCountText = NSLOCTEXT("PangeaMining", "StockpileCount", "Stored item count: {Count}");

	/** Heading above the items of the player. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Texts|Stockpile Menu")
	FText PlayerColumnText = NSLOCTEXT("PangeaMining", "PlayerColumn", "Player Inventory");

	/** Heading above the items in the stockpile. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Texts|Stockpile Menu")
	FText StockpileColumnText = NSLOCTEXT("PangeaMining", "StockpileColumn", "Stockpile");

	/** Shown in a column without items. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Texts|Stockpile Menu")
	FText NoItemsText = NSLOCTEXT("PangeaMining", "NoItems", "Empty");

	/** Button that puts an item in the stockpile. Placeholders: {Item}, {Count}. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Texts|Stockpile Menu")
	FText DepositButtonText = NSLOCTEXT("PangeaMining", "DepositButton", "Deposit {Item} x{Count}");

	/** Button that takes an item out of the stockpile. Placeholders: {Item}, {Count}. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Texts|Stockpile Menu")
	FText WithdrawButtonText = NSLOCTEXT("PangeaMining", "WithdrawButton", "Withdraw {Item} x{Count}");

	/** Button that closes a menu. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Texts|All Menus")
	FText CloseButtonText = NSLOCTEXT("PangeaMining", "CloseButton", "Close");
};
