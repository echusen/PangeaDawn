#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"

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

	/** Checks every creature of the project and lists the results in the Message Log. Returns how many have errors. */
	UFUNCTION(BlueprintCallable, Category = "Pangea|Creator")
	static int32 CheckAllCreatures();

	/** Places something with its feet on Ground, in a World Outliner folder. The level is not saved. */
	UFUNCTION(BlueprintCallable, Category = "Pangea|Creator")
	static AActor* Place(const UPangeaPlacement* Request, const FVector& Ground, FText& OutMessage);

	/** Ground in the middle of the level view. False when nothing is there. */
	UFUNCTION(BlueprintCallable, Category = "Pangea|Creator")
	static bool FindGroundInView(FVector& OutGround);
};
