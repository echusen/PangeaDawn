#pragma once

#include "CoreMinimal.h"
#include "AssetRegistry/AssetData.h"
#include "UObject/Object.h"

#include "ACFGASTypes.h"
#include "Game/ACFTypes.h"

#include "PangeaCreatorRequests.generated.h"

class UAnimSequence;
class UPangeaCreatureDefinition;
class USkeletalMesh;

/** How a new creature treats the player when nothing has happened yet. */
UENUM(BlueprintType)
enum class EPangeaCreatureTemper : uint8
{
	/** Lives its own life and fights back when attacked. */
	Calm,

	/** Attacks the player on sight. */
	Hostile,
};

/** What New From Template makes. */
UENUM(BlueprintType)
enum class EPangeaTemplateKind : uint8
{
	/** Something to harvest, with its own harvest rules. */
	ResourceNode,

	/** A nest with an egg to steal. */
	WildNest,

	/** Everything a creature needs to breed: its young, its egg and a nest. Pick the grown creature as template. */
	BreedingSet,

	/** An inventory item. */
	Item,

	/** A recipe for the blacksmith. */
	Recipe,

	/** The effect of a node in the skill tree. */
	SkillEffect,

	/** The bonus a tamed companion gives the player. */
	CompanionBonus,

	/** Data of a person: look, name and team. */
	Villager,

	/** A conversation with answers. */
	Dialogue,

	/** A line somebody says in passing. */
	Bark,

	/** A quest with its steps. */
	Quest,

	/** Something that is built over time, like the palisade. */
	ConstructionSite,

	/** Something to look at that may hide an item. */
	InspectSpot,

	/** A place where a mine can be opened, with its own levels and output. */
	MiningSite,

	/** Buildings that appear when the village grows. */
	Facility,
};

/** What Place In Level puts into the level. */
UENUM(BlueprintType)
enum class EPangeaPlaceKind : uint8
{
	/** One creature, standing where you look. */
	Creature,

	/** A spawner that creates a group when the level starts. ACF gives group members twice the health and stamina of a placed creature. */
	CreatureGroup,

	/** One thing to harvest. It does not come back. */
	ResourceNode,

	/** An area that fills itself with things to harvest and refills over time. */
	ResourceArea,

	/** An item to pick up. */
	ItemPickup,

	/** A nest with an egg to steal. */
	WildNest,

	/** A predator that attacks a nest when the player comes near. */
	NestRaid,

	/** A person. */
	Villager,

	/** Something to look at that may hide an item. */
	InspectSpot,

	/** Something that is built over time. */
	ConstructionSite,

	/** An area the player has to search for a quest. */
	SearchArea,

	/** Tracks that lead to a creature. */
	TrackTrail,

	/** A place where a mine can be opened. It sends its goods to the stockpile of the level. */
	MiningSite,

	/** Where the mines deliver their goods. */
	MiningStockpile,

	/** Buildings that appear when the village grows. The level needs a village. */
	Facility,

	/** A stable for tamed creatures and eggs. */
	Stable,

	/** A bench or fire to rest at. */
	RestPoint,

	/** A stone where the player returns to life. */
	RevivalStone,

	/** A box that hurts everyone who is not on a safe mount. */
	DangerZone,
};

/** Answers of the New Creature wizard. Each category is one page. */
UCLASS(Transient, BlueprintType)
class PANGEAEDITOR_API UPangeaNewCreature : public UObject
{
	GENERATED_BODY()

public:
	/** Creature to start from. The new one gets a copy of everything you do not change here. Pick one of about the same size and temper. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Start")
	TObjectPtr<UPangeaCreatureDefinition> Template;

	/** Short name for the files and the species, for example Ramphy. Letters and digits only. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Start")
	FString Name;

	/** Name the player reads. Empty: the short name. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Start")
	FText DisplayName;

	/** A folder with the short name is created in here. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Start", meta = (ContentDir, LongPackageName))
	FDirectoryPath Folder;

	/** Body of the creature. Empty: the body of the template, for a variant with other colours or stats. Picking one fills in the rest of this page and the animations. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Body")
	TObjectPtr<USkeletalMesh> Mesh;

	/** Materials, one for each slot of the body. */
	UPROPERTY(EditAnywhere, EditFixedSize, BlueprintReadWrite, Category = "Body", meta = (TitleProperty = "SlotName", EditFixedOrder))
	TArray<FMaterialOverrideData> Materials;

	/** Radius of the collision capsule. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Body", meta = (ClampMin = "1.0", Units = "cm"))
	float CapsuleRadius = 30.0f;

	/** Half the height of the collision capsule. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Body", meta = (ClampMin = "1.0", Units = "cm"))
	float CapsuleHalfHeight = 36.0f;

	/** Bone in the middle of the body. The dead body is moved with it, so the physics asset needs a body for it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Body", meta = (GetOptions = "GetBoneNames"))
	FName BodyBone;

	/** Start of the bite. Hits on this bone hurt more. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Body", meta = (GetOptions = "GetBoneNames"))
	FName HeadBone;

	/** End of the bite, for example the jaw. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Body", meta = (GetOptions = "GetBoneNames"))
	FName MouthBone;

	/** Standing. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animation", meta = (GetAssetFilter = "IsForeignClip", EditCondition = "bNewRig"))
	TObjectPtr<UAnimSequence> Idle;

	/** Walking. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animation", meta = (GetAssetFilter = "IsForeignClip", EditCondition = "bNewRig"))
	TObjectPtr<UAnimSequence> Walk;

	/** Running. Empty: it uses the walk, played faster. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animation", meta = (GetAssetFilter = "IsForeignClip", EditCondition = "bNewRig"))
	TObjectPtr<UAnimSequence> Run;

	/** Bite or other attack. Empty: it cannot attack. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animation", meta = (GetAssetFilter = "IsForeignClip", EditCondition = "bNewRig"))
	TObjectPtr<UAnimSequence> Attack;

	/** Moment in the attack clip when the bite lands. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animation", meta = (ClampMin = "0.05", Units = "s", EditCondition = "bNewRig && Attack != nullptr"))
	float AttackHitTime = 0.4f;

	/** Distance between the middle of the creature and its target when the bite lands. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animation", meta = (ClampMin = "0.0", Units = "cm", EditCondition = "bNewRig && Attack != nullptr"))
	float AttackReach = 45.0f;

	/** Being hit. Empty: it does not flinch. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animation", meta = (GetAssetFilter = "IsForeignClip", EditCondition = "bNewRig"))
	TObjectPtr<UAnimSequence> Hit;

	/** Dying. Empty: it falls down as a ragdoll. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animation", meta = (GetAssetFilter = "IsForeignClip", EditCondition = "bNewRig"))
	TObjectPtr<UAnimSequence> Death;

	/** True when the body has another skeleton than the template, so it needs its own animations. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Animation")
	bool bNewRig = false;

	/** How it treats the player when nothing has happened yet. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Behaviour")
	EPangeaCreatureTemper Temper = EPangeaCreatureTemper::Calm;

	/** The player can tame it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Behaviour")
	bool bCanBeTamed = false;

	/** The player can ride it after taming. The rider needs a seat: set the mount point in the new Blueprint. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Behaviour", meta = (EditCondition = "bCanBeTamed"))
	bool bCanBeRidden = false;

	/** Attributes at level 1. Health, stamina and damage follow from them. */
	UPROPERTY(EditAnywhere, EditFixedSize, BlueprintReadWrite, Category = "Behaviour", meta = (TitleProperty = "Attribute", EditFixedOrder))
	TArray<FAttributeInit> Attributes;

	/** Damage of a bite before strength and armour count. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Behaviour", meta = (ClampMin = "0.0"))
	float BiteDamage = 4.0f;

	/** Speed when it roams or sneaks. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Behaviour", meta = (ClampMin = "1.0", Units = "cm/s"))
	float WalkSpeed = 120.0f;

	/** Speed when it searches or fights. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Behaviour", meta = (ClampMin = "1.0", Units = "cm/s"))
	float JogSpeed = 300.0f;

	/** Speed when it flees, or gallops with a rider. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Behaviour", meta = (ClampMin = "1.0", Units = "cm/s"))
	float SprintSpeed = 600.0f;

	/** Text of the creature log. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Behaviour", meta = (MultiLine = true))
	FText LogDescription;

	/** Useful facts of the creature log: what it eats, when it attacks. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Behaviour", meta = (MultiLine = true))
	FText LogFacts;

	UPangeaNewCreature();

	/** Fills in everything the template decides. Runs when you pick a template. */
	UFUNCTION(BlueprintCallable, Category = "Pangea")
	void FillFromTemplate();

	/** Fills in capsule, bones, materials and animations for the body. Runs when you pick a body. */
	UFUNCTION(BlueprintCallable, Category = "Pangea")
	void FillFromMesh();

	/** The picked body, or the one of the template. */
	UFUNCTION(BlueprintPure, Category = "Pangea")
	USkeletalMesh* GetBody() const;

	/** Bones of the body, for the lists on the body page. */
	UFUNCTION()
	TArray<FName> GetBoneNames() const;

	/** Hides animations of other skeletons in the asset pickers. */
	UFUNCTION()
	bool IsForeignClip(const FAssetData& Asset) const;

	virtual void PostEditChangeProperty(FPropertyChangedEvent& Event) override;
};

/** Answers of the New From Template page. */
UCLASS(Transient, BlueprintType)
class PANGEAEDITOR_API UPangeaNewFromTemplate : public UObject
{
	GENERATED_BODY()

public:
	/** What to make. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Settings")
	EPangeaTemplateKind Kind = EPangeaTemplateKind::ResourceNode;

	/** Asset to copy. The list only shows what fits. The template itself does not change; only a creature that learns to breed gets a new fragment. */
	UPROPERTY(EditAnywhere,
		BlueprintReadWrite,
		Category = "Settings",
		meta = (AllowedClasses = "/Script/Engine.Blueprint,/Script/Engine.DataAsset,/Script/AGSGraphRuntime.AGSGraph", GetAssetFilter = "IsUnfit"))
	TObjectPtr<UObject> Template;

	/** Short name for the files, for example Copper. Letters, digits and underscores. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Settings", meta = (EditCondition = "Kind != EPangeaTemplateKind::BreedingSet", EditConditionHides))
	FString Name;

	/** Folder for the new assets. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Settings", meta = (ContentDir, LongPackageName))
	FDirectoryPath Folder;

	UPangeaNewFromTemplate();

	/** Hides assets that do not fit the kind in the asset picker. */
	UFUNCTION()
	bool IsUnfit(const FAssetData& Asset) const;

	virtual void PostEditChangeProperty(FPropertyChangedEvent& Event) override;
};

/** Answers of the Place In Level page. */
UCLASS(Transient, BlueprintType)
class PANGEAEDITOR_API UPangeaPlacement : public UObject
{
	GENERATED_BODY()

public:
	/** What to place. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Settings")
	EPangeaPlaceKind Kind = EPangeaPlaceKind::Creature;

	/** Which one. The list only shows what fits. Empty: the only one there is. */
	UPROPERTY(EditAnywhere,
		BlueprintReadWrite,
		Category = "Settings",
		meta = (AllowedClasses = "/Script/Engine.Blueprint,/Script/Engine.DataAsset",
			GetAssetFilter = "IsUnfit",
			EditCondition = "Kind != EPangeaPlaceKind::SearchArea",
			EditConditionHides))
	TObjectPtr<UObject> Asset;

	/** Size of the group, or number of things. */
	UPROPERTY(EditAnywhere,
		BlueprintReadWrite,
		Category = "Settings",
		meta = (ClampMin = "1",
			ClampMax = "20",
			EditCondition = "Kind == EPangeaPlaceKind::CreatureGroup || Kind == EPangeaPlaceKind::ResourceArea || Kind == EPangeaPlaceKind::ItemPickup",
			EditConditionHides))
	int32 Count = 3;

	/** Level of each creature in the group. */
	UPROPERTY(EditAnywhere,
		BlueprintReadWrite,
		Category = "Settings",
		meta = (ClampMin = "1", ClampMax = "100", EditCondition = "Kind == EPangeaPlaceKind::CreatureGroup", EditConditionHides))
	int32 Level = 1;

	/** Hides assets that do not fit the kind in the asset picker. */
	UFUNCTION()
	bool IsUnfit(const FAssetData& Candidate) const;

	virtual void PostEditChangeProperty(FPropertyChangedEvent& Event) override;
};

/** Answer of the Remove Content page. */
UCLASS(Transient, BlueprintType)
class PANGEAEDITOR_API UPangeaRemoval : public UObject
{
	GENERATED_BODY()

public:
	/** What to remove. For a breeding set pick the young one: the adult stays. */
	UPROPERTY(EditAnywhere,
		BlueprintReadWrite,
		Category = "Settings",
		meta = (AllowedClasses = "/Script/Engine.Blueprint,/Script/Engine.DataAsset,/Script/AGSGraphRuntime.AGSGraph", GetAssetFilter = "IsUnfit"))
	TObjectPtr<UObject> Asset;

	/** Hides assets that the menu cannot make. */
	UFUNCTION()
	bool IsUnfit(const FAssetData& Candidate) const;
};
