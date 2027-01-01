#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UObject/UnrealType.h"

class AACFCharacter;
class UACFCharacterFragment;
class UBlueprint;
class UPangeaCreatureDefinition;
class USkeletalMesh;
struct FACFAttributeInits;

/** Shared by the request objects and the creator library. */
namespace PangeaCreatorHelpers
{
inline const TCHAR* const TamingFragment = TEXT("/Script/PangeaTamingSystem.PangeaTamingFragment");
inline const TCHAR* const LogFragment = TEXT("/Script/GF_PangeaHuntingSystemRuntime.PangeaCreatureLogFragment");
inline const TCHAR* const BreedingFragment = TEXT("/Script/PangeaBreedingSystem.PangeaBreedingFragment");
inline const TCHAR* const GrowthFragment = TEXT("/Script/PangeaBreedingSystem.PangeaGrowthFragment");

/** Blueprint component that holds the list of species the player can identify. */
inline const TCHAR* const LogBlueprintPath = TEXT("/Game/_Game/HuntingSystem/BPC_Pangea_CreatureLog.BPC_Pangea_CreatureLog");
inline const TCHAR* const QuestTablePath = TEXT("/Game/_Game/Quests/DT_Pangea_Quests.DT_Pangea_Quests");

/** Curves that turn attributes into statistics. */
inline const TCHAR* const ScalingPath = TEXT("/Game/_Game/Core/Attributes/CT_Pangea_AttributeScaling.CT_Pangea_AttributeScaling");
inline const TCHAR* const HealthCurve = TEXT("ConstitutionToMaxHealth");

inline const TCHAR* const CalmTeam = TEXT("Teams.Dinosaurs");
inline const TCHAR* const HostileTeam = TEXT("Teams.Enemies");

/** Value of a property this module cannot name in C++: protected, or in a GameFeature plugin. Null when it does not exist. */
template <typename T>
T* FindValue(UObject* const Object, const TCHAR* const PropertyName)
{
	if (Object == nullptr)
	{
		return nullptr;
	}

	const FProperty* const Property = Object->GetClass()->FindPropertyByName(PropertyName);

	// The size check catches a property that changed its type since this was written.
	return Property != nullptr && Property->GetSize() == sizeof(T) ? Property->ContainerPtrToValuePtr<T>(Object) : nullptr;
}

template <typename T>
bool SetValue(UObject* const Object, const TCHAR* const PropertyName, const T& Value)
{
	T* const Current = FindValue<T>(Object, PropertyName);
	if (Current == nullptr)
	{
		return false;
	}

	*Current = Value;
	return true;
}

/** Defaults of the Blueprint a creature definition spawns, or null. */
AACFCharacter* GetCreatureDefaults(const UPangeaCreatureDefinition* Definition);

/** Fragment of exactly this class, or null. */
UACFCharacterFragment* FindFragment(const UPangeaCreatureDefinition* Definition, const TCHAR* ClassPath);

/** Mesh the definition gives its creature, or null. */
USkeletalMesh* GetMesh(const UPangeaCreatureDefinition* Definition);

/** Attribute row of the creature, or null. */
const FACFAttributeInits* FindAttributes(const UPangeaCreatureDefinition& Creature);

/** Every creature of the project, loaded. */
TArray<UPangeaCreatureDefinition*> GetCreatures();

/** True for assets in the two folders that belong to this project. The others belong to plugins and models. */
bool IsOwnFolder(const FString& PackageName);

/** Species in the creature log, or null when the log is missing. */
const TArray<TObjectPtr<UPangeaCreatureDefinition>>* FindLogSpecies();

/** Adds the creature to the creature log or takes it out. Returns the package to save, or null when nothing changed. */
UPackage* SetInLog(UPangeaCreatureDefinition& Creature, bool bListed);

void AddText(TArray<FText>& Texts, const FString& Text);

/** Name and folder rules shared by all new assets. Names of quests and dialogues may contain underscores. */
void ReviewNaming(const FString& Name, const FString& Folder, bool bAllowUnderscore, TArray<FText>& OutProblems);

/** True when an asset with this name exists anywhere in the project. */
bool AssetNameExists(const FString& AssetName);

/** True when the file of the package is write-protected. */
bool IsLocked(const FString& PackageName);

/** True when DefaultGameplayTags.ini is write-protected. */
bool AreTagsLocked();

/** Adds the tag to DefaultGameplayTags.ini when it is new. Returns an invalid tag when that failed. This cannot be undone, so it comes last. */
FGameplayTag AddTag(const FString& Tag, const FString& Comment);

/** Copies an asset and keeps it in the list of things to save or, on failure, to delete. */
UObject* CopyAsset(UObject& Original, const FString& AssetName, const FString& Folder, TArray<UObject*>& Created, TArray<FText>& OutMessages);

/** Compiles after its defaults changed. False when the Blueprint has errors. */
bool Compile(UBlueprint& Blueprint);
} // namespace PangeaCreatorHelpers
