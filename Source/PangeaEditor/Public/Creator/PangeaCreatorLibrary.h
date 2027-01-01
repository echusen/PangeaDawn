#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "UObject/SoftObjectPath.h"

#include "PangeaCreatorLibrary.generated.h"

class AActor;
class UPangeaCreatureDefinition;
class UPangeaNewCreature;
class UPangeaNewFromTemplate;
class UPangeaPlacement;

/**
 * Work behind the Pangea menu: makes creatures and other content from existing ones, checks creatures and places things in
 * the level. New assets are saved; the level is not.
 *
 * GameFeature classes are reached by name, because this module loads before them. Test: Pangea.Editor.Creator.
 */
UCLASS()
class PANGEAEDITOR_API UPangeaCreatorLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** What stops the creature from being made (OutProblems) and what to know before (OutHints). */
	UFUNCTION(BlueprintCallable, Category = "Pangea|Creator")
	static void ReviewNewCreature(const UPangeaNewCreature* Request, TArray<FText>& OutProblems, TArray<FText>& OutHints);

	/**
	 * Makes all assets of a creature, adds its attribute row, its story flag and its place in the creature log, and saves them.
	 * Returns null and leaves nothing behind when a step fails. OutMessages tells what went wrong or what is left to do.
	 */
	UFUNCTION(BlueprintCallable, Category = "Pangea|Creator")
	static UPangeaCreatureDefinition* CreateCreature(const UPangeaNewCreature* Request, TArray<FText>& OutMessages);

	/** Copies the template under a new name and saves it. Returns the new asset, or null with the reason in OutMessages. */
	UFUNCTION(BlueprintCallable, Category = "Pangea|Creator")
	static UObject* CreateFromTemplate(const UPangeaNewFromTemplate* Request, TArray<FText>& OutMessages);

	/** Looks for the known setup mistakes of a creature. True when OutErrors stays empty. */
	UFUNCTION(BlueprintCallable, Category = "Pangea|Creator")
	static bool CheckCreature(const UPangeaCreatureDefinition* Definition, TArray<FText>& OutErrors, TArray<FText>& OutWarnings);

	/**
	 * Looks for setup mistakes in all content and in the loaded actors of the open level. Changes nothing. The menu entry shows
	 * the same results in the Message Log.
	 */
	UFUNCTION(BlueprintCallable, Category = "Pangea|Creator")
	static void CheckAllContent(TArray<FText>& OutErrors, TArray<FText>& OutWarnings);

	/** What RemoveContent would take away (OutParts) and what stops it (OutProblems). */
	UFUNCTION(BlueprintCallable, Category = "Pangea|Creator")
	static void ReviewRemoval(const FSoftObjectPath& Asset, TArray<FText>& OutParts, TArray<FText>& OutProblems);

	/**
	 * Removes something the Pangea menu made, with its parts, table rows and gameplay tags. A copy is kept in
	 * Saved/Yarin/Backup/removed. Does nothing when something else still uses it. Takes a path, because a reference to the asset
	 * would count as a use.
	 */
	UFUNCTION(BlueprintCallable, Category = "Pangea|Creator")
	static bool RemoveContent(const FSoftObjectPath& Asset, TArray<FText>& OutMessages);

	/** Value of a creature in a column of the balance table, for example Health. False when it has none. */
	UFUNCTION(BlueprintCallable, Category = "Pangea|Creator")
	static bool GetBalance(const UPangeaCreatureDefinition* Creature, FName Column, float& OutValue);

	/** Changes a value of the balance table. The asset is not saved. */
	UFUNCTION(BlueprintCallable, Category = "Pangea|Creator")
	static bool SetBalance(UPangeaCreatureDefinition* Creature, FName Column, float Value, FText& OutMessage);

	/** Places something with its feet on Ground, in a World Outliner folder. The level is not saved. */
	UFUNCTION(BlueprintCallable, Category = "Pangea|Creator")
	static AActor* Place(const UPangeaPlacement* Request, const FVector& Ground, FText& OutMessage);

	/** Ground in the middle of the level view. False when nothing is there. */
	UFUNCTION(BlueprintCallable, Category = "Pangea|Creator")
	static bool FindGroundInView(FVector& OutGround);
};
