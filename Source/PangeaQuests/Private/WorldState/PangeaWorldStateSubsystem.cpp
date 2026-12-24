#include "WorldState/PangeaWorldStateSubsystem.h"

#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "UObject/UObjectGlobals.h"

#include "ALSLoadAndSaveSubsystem.h"

DEFINE_LOG_CATEGORY_STATIC(LogPangeaWorldState, Log, All);

void UPangeaWorldStateSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	FCoreUObjectDelegates::PreLoadMapWithContext.AddUObject(this, &UPangeaWorldStateSubsystem::HandlePreLoadMap);
}

void UPangeaWorldStateSubsystem::Deinitialize()
{
	FCoreUObjectDelegates::PreLoadMapWithContext.RemoveAll(this);

	Super::Deinitialize();
}

void UPangeaWorldStateSubsystem::HandlePreLoadMap(const FWorldContext& WorldContext, const FString& MapName)
{
	const UGameInstance* const GameInstance = GetGameInstance();
	const UALSLoadAndSaveSubsystem* const SaveSystem = GameInstance->GetSubsystem<UALSLoadAndSaveSubsystem>();
	if (WorldContext.OwningGameInstance != GameInstance || SaveSystem == nullptr)
	{
		return;
	}

	// ACF's NewGame sets both right before it opens the level. Travel and loading use another load type. Clearing before
	// the map loads matters: construction sites read the world state in their BeginPlay.
	if (SaveSystem->IsNewGame() && SaveSystem->GetLoadType() == ELoadType::EDontReload)
	{
		Values.Reset();
	}
}

UPangeaWorldStateSubsystem* UPangeaWorldStateSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* const World = GEngine != nullptr ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	const UGameInstance* const GameInstance = World != nullptr ? World->GetGameInstance() : nullptr;
	return GameInstance != nullptr ? GameInstance->GetSubsystem<UPangeaWorldStateSubsystem>() : nullptr;
}

int32 UPangeaWorldStateSubsystem::GetValue(const FGameplayTag Key) const
{
	const int32* const Value = Values.Find(Key);
	return Value != nullptr ? *Value : 0;
}

bool UPangeaWorldStateSubsystem::IsSet(const FGameplayTag Key) const
{
	return GetValue(Key) > 0;
}

void UPangeaWorldStateSubsystem::SetValue(const FGameplayTag Key, const int32 NewValue)
{
	if (!Key.IsValid())
	{
		UE_LOG(LogPangeaWorldState, Warning, TEXT("SetValue: the key is not a valid gameplay tag."));
		return;
	}

	if (GetValue(Key) == NewValue && Values.Contains(Key))
	{
		return;
	}

	Values.Add(Key, NewValue);
	UE_LOG(LogPangeaWorldState, Log, TEXT("%s = %d"), *Key.ToString(), NewValue);
	OnValueChanged.Broadcast(Key, NewValue);
}

int32 UPangeaWorldStateSubsystem::AddValue(const FGameplayTag Key, const int32 Delta)
{
	const int32 NewValue = GetValue(Key) + Delta;
	SetValue(Key, NewValue);
	return NewValue;
}

const TMap<FGameplayTag, int32>& UPangeaWorldStateSubsystem::GetAllValues() const
{
	return Values;
}

void UPangeaWorldStateSubsystem::RestoreValues(const TMap<FGameplayTag, int32>& SavedValues)
{
	TArray<FGameplayTag> ChangedKeys;
	for (const TPair<FGameplayTag, int32>& Entry : Values)
	{
		if (!SavedValues.Contains(Entry.Key) && Entry.Value != 0)
		{
			ChangedKeys.Add(Entry.Key);
		}
	}

	for (const TPair<FGameplayTag, int32>& Entry : SavedValues)
	{
		if (GetValue(Entry.Key) != Entry.Value)
		{
			ChangedKeys.Add(Entry.Key);
		}
	}

	Values = SavedValues;

	for (const FGameplayTag& Key : ChangedKeys)
	{
		OnValueChanged.Broadcast(Key, GetValue(Key));
	}
}

// Debug commands for testing branches without replaying the quests that set the flags.
namespace PangeaWorldStateSubsystemHelpers
{
static void SetFromConsole(const TArray<FString>& Args, UWorld* World)
{
	UPangeaWorldStateSubsystem* const Subsystem = UPangeaWorldStateSubsystem::Get(World);
	if (Subsystem == nullptr || Args.Num() < 2)
	{
		UE_LOG(LogPangeaWorldState, Warning, TEXT("Usage: Pangea.WorldState.Set <Tag> <Value> (needs a running game)."));
		return;
	}

	const FGameplayTag Key = FGameplayTag::RequestGameplayTag(FName(*Args[0]), false);
	if (!Key.IsValid())
	{
		UE_LOG(LogPangeaWorldState, Warning, TEXT("Pangea.WorldState.Set: %s is not a registered gameplay tag."), *Args[0]);
		return;
	}

	Subsystem->SetValue(Key, FCString::Atoi(*Args[1]));
}

static void DumpToLog(const TArray<FString>& Args, UWorld* World)
{
	const UPangeaWorldStateSubsystem* const Subsystem = UPangeaWorldStateSubsystem::Get(World);
	if (Subsystem == nullptr)
	{
		UE_LOG(LogPangeaWorldState, Warning, TEXT("Pangea.WorldState.Dump needs a running game."));
		return;
	}

	for (const TPair<FGameplayTag, int32>& Entry : Subsystem->GetAllValues())
	{
		UE_LOG(LogPangeaWorldState, Display, TEXT("%s = %d"), *Entry.Key.ToString(), Entry.Value);
	}
}

static FAutoConsoleCommandWithWorldAndArgs SetCommand(TEXT("Pangea.WorldState.Set"),
	TEXT("Sets a world-state value: Pangea.WorldState.Set <Tag> <Value>"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&SetFromConsole));

static FAutoConsoleCommandWithWorldAndArgs DumpCommand(
	TEXT("Pangea.WorldState.Dump"), TEXT("Logs every world-state value."), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&DumpToLog));
} // namespace PangeaWorldStateSubsystemHelpers
