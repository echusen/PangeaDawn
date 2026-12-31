#pragma once

#include "CoreMinimal.h"

class UAGSGraph;
class UBlueprint;
class UPackage;
class UPangeaCreatureDefinition;
class UPangeaNewFromTemplate;
struct FPangeaTemplateRule;

/**
 * Copies one asset under a new name and gives the copy an identity of its own: tags, node ids and data that must not be
 * shared with the template. Tags and shared tables come last, because until then a failure only has to delete the copies.
 */
class FPangeaTemplateBuilder
{
public:
	FPangeaTemplateBuilder(const UPangeaNewFromTemplate& InRequest, TArray<FText>& InMessages);

	/** Null when a step failed, with the reason in the messages. */
	UObject* Build();

	/** Quests find their steps by node id among all running quests, so a copy with the old ids would finish steps of its template. */
	static void RenewNodeIds(UAGSGraph& Graph);

private:
	/** The asset is a creature: makes its young, its egg item and its nest, and tells the creature about them. Returns the nest. */
	UObject* BuildBreedingSet();
	bool MakeYoung(UPangeaCreatureDefinition& Adult, const FString& Species);
	bool MakeEggAndNest(UPangeaCreatureDefinition& Adult, const FString& Species);
	bool SetWildParentStats(UObject& EggDefaults, const UPangeaCreatureDefinition& Adult) const;
	void LinkAdult(UPangeaCreatureDefinition& Adult);

	UObject* BuildCopy();
	bool ReviewTags();
	bool CopyOwnData();
	bool SetTags();
	bool AddQuestRow();

	/** Tag of the copy for a tag of the template quest: Quest.Template.Step becomes Quest.Name.Step. */
	FString GetQuestTag(const FString& TemplateTag) const;

	bool Fail(const FString& Reason);
	bool Save();

	const UPangeaNewFromTemplate& Request;
	const FPangeaTemplateRule& Rule;
	TArray<FText>& Messages;

	/** Assets made so far. All of them are deleted when a step fails. */
	TArray<UObject*> Created;

	/** Existing assets that changed and are saved with the new ones. */
	TArray<UPackage*> Shared;

	UObject* Asset = nullptr;
	UPangeaCreatureDefinition* Young = nullptr;
	UBlueprint* Nest = nullptr;
};
