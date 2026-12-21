// Copyright (C) Developed by Pask, Published by Dark Tower Interactive SRL 2026. All Rights Reserved.

#include "ACFLevelActorToolset.h"

#include "Editor.h"
#include "EngineUtils.h"
#include "GameFramework/Actor.h"
#include "HAL/FileManager.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/PackageName.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"

UWorld* UACFLevelActorToolset::GetEditorWorld()
{
	return GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
}

AActor* UACFLevelActorToolset::FindActor(const FString& Actor, FString& OutError)
{
	UWorld* World = GetEditorWorld();
	if (!World)
	{
		OutError = TEXT("no editor world is loaded");
		return nullptr;
	}

	const FString Wanted = Actor.TrimStartAndEnd();
	if (Wanted.IsEmpty())
	{
		OutError = TEXT("an empty actor path was requested");
		return nullptr;
	}

	TArray<AActor*> Matches;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* Candidate = *It;
		if (!Candidate)
		{
			continue;
		}
		if (Candidate->GetPathName().Equals(Wanted, ESearchCase::IgnoreCase))
		{
			return Candidate;
		}
		if (Candidate->GetName().Equals(Wanted, ESearchCase::IgnoreCase)
			|| Candidate->GetActorLabel().Equals(Wanted, ESearchCase::IgnoreCase))
		{
			Matches.Add(Candidate);
		}
	}

	if (Matches.Num() == 1)
	{
		return Matches[0];
	}

	if (Matches.IsEmpty())
	{
		OutError = FString::Printf(TEXT("actor '%s' is not loaded in the editor world"), *Wanted);
		return nullptr;
	}

	TArray<FString> Paths;
	for (AActor* Candidate : Matches)
	{
		Paths.Add(Candidate->GetPathName());
	}
	OutError = FString::Printf(TEXT("'%s' matches several actors; use one object path: %s"), *Wanted, *FString::Join(Paths, TEXT(", ")));
	return nullptr;
}

FString UACFLevelActorToolset::GetActorFolder(const AActor* Actor)
{
	if (!Actor)
	{
		return FString();
	}
	const FName Folder = Actor->GetFolderPath();
	return Folder.IsNone() ? FString() : Folder.ToString();
}

bool UACFLevelActorToolset::GetPackageFile(const UPackage* Package, FString& OutFilename, FString& OutError)
{
	if (!Package)
	{
		OutError = TEXT("the actor has no package");
		return false;
	}
	// A brand new external actor has no file on disk yet, so the filename is built from the package name
	// instead of being looked up: that lookup is what rejects an actor that was never saved.
	if (!FPackageName::TryConvertLongPackageNameToFilename(Package->GetName(), OutFilename, FPackageName::GetAssetPackageExtension()))
	{
		OutError = FString::Printf(TEXT("package '%s' has no filesystem mapping"), *Package->GetName());
		return false;
	}
	return true;
}

FACFLevelActorInfo UACFLevelActorToolset::BuildActorInfo(AActor* Actor)
{
	FACFLevelActorInfo Result;
	if (!Actor)
	{
		Result.Error = TEXT("the actor is no longer valid");
		return Result;
	}

	Result.ActorPath = Actor->GetPathName();
	Result.Label = Actor->GetActorLabel();
	Result.ClassPath = Actor->GetClass() ? Actor->GetClass()->GetPathName() : FString();
	Result.Folder = GetActorFolder(Actor);
	Result.bExternalActor = Actor->IsPackageExternal();

	if (UPackage* Package = Actor->GetPackage())
	{
		Result.PackageName = Package->GetName();
		Result.bDirty = Package->IsDirty();
		FString Filename;
		FString Error;
		if (GetPackageFile(Package, Filename, Error))
		{
			Result.PackageFile = FPaths::ConvertRelativePathToFull(Filename);
			Result.bPackageOnDisk = IFileManager::Get().FileExists(*Filename);
		}
		else
		{
			Result.Error = Error;
		}
	}
	return Result;
}

void UACFLevelActorToolset::RaiseIfInvalid(const FACFLevelActorSaveReport& Report)
{
	if (!Report.bValid && !Report.Errors.IsEmpty())
	{
		UKismetSystemLibrary::RaiseScriptError(FString::Join(Report.Errors, TEXT("\n")));
	}
}

TArray<FACFLevelActorInfo> UACFLevelActorToolset::InspectLevelActors(const TArray<FString>& Actors)
{
	TArray<FACFLevelActorInfo> Result;
	for (const FString& Entry : Actors)
	{
		FString Error;
		AActor* Found = FindActor(Entry, Error);
		if (!Found)
		{
			FACFLevelActorInfo Info;
			Info.ActorPath = Entry;
			Info.Error = Error;
			Result.Add(Info);
			continue;
		}
		Result.Add(BuildActorInfo(Found));
	}
	return Result;
}

TArray<FACFLevelActorInfo> UACFLevelActorToolset::ListLevelActorsInFolder(const FString& FolderPath, bool bRecursive)
{
	TArray<FACFLevelActorInfo> Result;
	UWorld* World = GetEditorWorld();
	if (!World)
	{
		UKismetSystemLibrary::RaiseScriptError(TEXT("no editor world is loaded"));
		return Result;
	}

	const FString Wanted = FolderPath.TrimStartAndEnd();
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* Actor = *It;
		if (!Actor || !Actor->IsListedInSceneOutliner())
		{
			continue;
		}
		const FString Folder = GetActorFolder(Actor);
		const bool bMatches = Wanted.IsEmpty()
			? (bRecursive || Folder.IsEmpty())
			: (Folder.Equals(Wanted, ESearchCase::IgnoreCase)
				|| (bRecursive && Folder.StartsWith(Wanted + TEXT("/"), ESearchCase::IgnoreCase)));
		if (bMatches)
		{
			Result.Add(BuildActorInfo(Actor));
		}
	}
	return Result;
}

TArray<FACFLevelActorInfo> UACFLevelActorToolset::ListUnsavedLevelActors()
{
	TArray<FACFLevelActorInfo> Result;
	UWorld* World = GetEditorWorld();
	if (!World)
	{
		UKismetSystemLibrary::RaiseScriptError(TEXT("no editor world is loaded"));
		return Result;
	}

	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* Actor = *It;
		if (!Actor || !Actor->IsPackageExternal())
		{
			continue;
		}
		const FACFLevelActorInfo Info = BuildActorInfo(Actor);
		if (Info.bDirty || !Info.bPackageOnDisk)
		{
			Result.Add(Info);
		}
	}
	return Result;
}

FACFLevelActorSaveReport UACFLevelActorToolset::SaveLevelActors(const TArray<FString>& Actors)
{
	FACFLevelActorSaveReport Report;
	Report.bValid = true;

	if (Actors.IsEmpty())
	{
		Report.bValid = false;
		Report.Errors.Add(TEXT("no actor was requested"));
		RaiseIfInvalid(Report);
		return Report;
	}

	if (GEditor && GEditor->PlayWorld)
	{
		Report.bValid = false;
		Report.Errors.Add(TEXT("cannot save actors while Play In Editor is running"));
		RaiseIfInvalid(Report);
		return Report;
	}

	// Everything is resolved before the first write, so a rejected entry never leaves half of the request saved.
	TArray<AActor*> Resolved;
	for (const FString& Entry : Actors)
	{
		FString Error;
		AActor* Found = FindActor(Entry, Error);
		if (!Found)
		{
			Report.Errors.Add(Error);
			continue;
		}
		if (!Found->IsPackageExternal())
		{
			Report.Errors.Add(FString::Printf(TEXT("actor '%s' has no package of its own; it is written with the level package"), *Found->GetActorLabel()));
			continue;
		}
		Resolved.AddUnique(Found);
	}

	if (!Report.Errors.IsEmpty())
	{
		Report.bValid = false;
		RaiseIfInvalid(Report);
		return Report;
	}

	for (AActor* Actor : Resolved)
	{
		UPackage* Package = Actor->GetPackage();
		FString Filename;
		FString Error;
		if (!GetPackageFile(Package, Filename, Error))
		{
			Report.Errors.Add(FString::Printf(TEXT("actor '%s': %s"), *Actor->GetActorLabel(), *Error));
			continue;
		}

		const bool bAlreadyOnDisk = IFileManager::Get().FileExists(*Filename);
		if (bAlreadyOnDisk && !Package->IsDirty())
		{
			Report.Warnings.Add(FString::Printf(TEXT("actor '%s' has no unsaved change; %s was left untouched"), *Actor->GetActorLabel(), *Package->GetName()));
			continue;
		}

		Package->MarkAsFullyLoaded();
		FSavePackageArgs SaveArgs;
		SaveArgs.TopLevelFlags = RF_Standalone;
		if (UPackage::SavePackage(Package, nullptr, *Filename, SaveArgs))
		{
			Report.SavedPackages.Add(Package->GetName());
			if (!bAlreadyOnDisk)
			{
				Report.CreatedPackages.Add(Package->GetName());
			}
		}
		else
		{
			Report.Errors.Add(FString::Printf(TEXT("failed to save package %s of actor '%s'"), *Package->GetName(), *Actor->GetActorLabel()));
		}
	}

	for (AActor* Actor : Resolved)
	{
		Report.Actors.Add(BuildActorInfo(Actor));
	}
	Report.SavedPackages.Sort();
	Report.CreatedPackages.Sort();
	Report.bValid = Report.Errors.IsEmpty();
	RaiseIfInvalid(Report);
	return Report;
}
