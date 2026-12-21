// Copyright (C) Developed by Pask, Published by Dark Tower Interactive SRL 2026. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "ToolsetRegistry/ToolsetDefinition.h"

#include "ACFLevelActorToolset.generated.h"

class AActor;
class UPackage;
class UWorld;

/** One actor of the loaded editor world, with the state of the package that holds it. */
USTRUCT(BlueprintType)
struct ASCENTAITOOLSEDITOR_API FACFLevelActorInfo
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FString ActorPath;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FString Label;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FString ClassPath;

	/** Outliner folder path; empty for an actor at the root of the outliner. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FString Folder;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FString PackageName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FString PackageFile;

	/** True when the actor has a package of its own, as a World Partition actor does. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	bool bExternalActor = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	bool bDirty = false;

	/** True when the package file is already on disk; false for an actor that was never written. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	bool bPackageOnDisk = false;

	/** Set when the actor could not be resolved; the other fields are then empty. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FString Error;
};

/** Result of SaveLevelActors. */
USTRUCT(BlueprintType)
struct ASCENTAITOOLSEDITOR_API FACFLevelActorSaveReport
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	bool bValid = false;

	/** One entry per requested actor, read after the save. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	TArray<FACFLevelActorInfo> Actors;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	TArray<FString> SavedPackages;

	/** Packages written for the first time, i.e. actors that had no file on disk yet. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	TArray<FString> CreatedPackages;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	TArray<FString> Errors;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	TArray<FString> Warnings;
};

UCLASS(BlueprintType, Hidden)
class ASCENTAITOOLSEDITOR_API UACFLevelActorToolset : public UToolsetDefinition
{
	GENERATED_BODY()

public:
	/** Each entry is an actor object path, name or label. */
	UFUNCTION(meta = (AICallable, ReadOnlyTool), Category = "ACF")
	static TArray<FACFLevelActorInfo> InspectLevelActors(const TArray<FString>& Actors);

	/** Actors of one outliner folder. An empty FolderPath reads the root of the outliner. */
	UFUNCTION(meta = (AICallable, ReadOnlyTool), Category = "ACF")
	static TArray<FACFLevelActorInfo> ListLevelActorsInFolder(const FString& FolderPath, bool bRecursive);

	/** Loaded actors whose own package has unsaved changes, new actors with no file on disk included. */
	UFUNCTION(meta = (AICallable, ReadOnlyTool), Category = "ACF")
	static TArray<FACFLevelActorInfo> ListUnsavedLevelActors();

	/**
	 * Writes the external package of each requested actor, a brand new one included: the package is saved
	 * directly, without the asset registry lookup that rejects a file that does not exist yet.
	 * It never saves the level package, any other actor or any dirty asset.
	 */
	UFUNCTION(meta = (AICallable, MutatingTool), Category = "ACF")
	static FACFLevelActorSaveReport SaveLevelActors(const TArray<FString>& Actors);

private:
	static UWorld* GetEditorWorld();
	static AActor* FindActor(const FString& Actor, FString& OutError);
	static FACFLevelActorInfo BuildActorInfo(AActor* Actor);
	static FString GetActorFolder(const AActor* Actor);
	static bool GetPackageFile(const UPackage* Package, FString& OutFilename, FString& OutError);
	static void RaiseIfInvalid(const FACFLevelActorSaveReport& Report);
};
