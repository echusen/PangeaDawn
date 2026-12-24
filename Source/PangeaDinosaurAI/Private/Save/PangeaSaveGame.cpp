#include "Save/PangeaSaveGame.h"

#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/UObjectIterator.h"

#include "ACFMountableComponent.h"
#include "ALSFunctionLibrary.h"
#include "ALSLoadAndSaveSubsystem.h"

void UPangeaSaveGame::OnSaved_Implementation()
{
	Super::OnSaved_Implementation();

	// A save game has no world of its own. The subsystem that writes it does; with several PIE clients each has its own.
	UWorld* World = nullptr;
	for (TObjectIterator<UALSLoadAndSaveSubsystem> Iterator; Iterator; ++Iterator)
	{
		if (Iterator->GetCurrentSaveGame() == this)
		{
			World = Iterator->GetWorld();
			break;
		}
	}

	// shortcut: only the local player, like ACF's own world save. Extend it when co-op players can ride and save.
	APlayerController* const PlayerController = World != nullptr ? UGameplayStatics::GetPlayerController(World, 0) : nullptr;
	APawn* const MountPawn = PlayerController != nullptr ? PlayerController->GetPawn() : nullptr;
	const UACFMountableComponent* const Mountable = MountPawn != nullptr ? MountPawn->FindComponentByClass<UACFMountableComponent>() : nullptr;
	ACharacter* const Rider = Mountable != nullptr && Mountable->IsMounted() ? Mountable->GetRider() : nullptr;

	const FString LevelName = UGameplayStatics::GetCurrentLevelName(World, true);
	FALSLevelData LevelData;
	if (Rider == nullptr || !TryGetLevelData(LevelName, LevelData))
	{
		return;
	}

	const TArray<FALSActorData> Records = LevelData.GetActorsCopy();
	LevelData.CleanActors();

	for (const FALSActorData& Record : Records)
	{
		if (Record.GetName() != Rider->GetFName())
		{
			LevelData.AddActorRecord(Record);
		}
	}

	LevelData.AddActorRecord(UALSFunctionLibrary::SerializeActor(MountPawn));
	AddLevel(LevelName, LevelData);
	StoreLocalPlayer(FALSPlayerData(UALSFunctionLibrary::SerializeActor(PlayerController), UALSFunctionLibrary::SerializeActor(Rider)));
}
