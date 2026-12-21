// Copyright (C) Developed by Insodimension, Published by Dark Tower Interactive SRL 2026. All Rights Reserved.

#include "Toolsets/AscentGraphToolset.h"

#include "EdGraph/EdGraph.h"
#include "EdGraph/EdGraphNode.h"
#include "EdGraphSchema_K2.h"
#include "Engine/Blueprint.h"
#include "K2Node.h"
#include "K2Node_StructMemberGet.h"
#include "K2Node_StructMemberSet.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Misc/PackageName.h"
#include "Toolsets/AscentToolsetUtils.h"
#include "UObject/UnrealType.h"

namespace
{
/** Resolves a node object path and returns the member pin list it owns, if it is a struct node. */
UEdGraphNode* ResolveStructNode(const FString& NodePath, TArray<FOptionalPinFromProperty>*& OutPins,
    UScriptStruct*& OutStruct, FString& OutError)
{
    if (NodePath.IsEmpty()) {
        OutError = TEXT("NodePath is empty");
        return nullptr;
    }

    UEdGraphNode* Node = FindObject<UEdGraphNode>(nullptr, *NodePath);
    if (!Node) {
        OutError = FString::Printf(TEXT("No graph node at '%s'"), *NodePath);
        return nullptr;
    }

    if (UK2Node_StructMemberSet* SetNode = Cast<UK2Node_StructMemberSet>(Node)) {
        OutPins = &SetNode->ShowPinForProperties;
        OutStruct = SetNode->StructType;
    } else if (UK2Node_StructMemberGet* GetNode = Cast<UK2Node_StructMemberGet>(Node)) {
        OutPins = &GetNode->ShowPinForProperties;
        OutStruct = GetNode->StructType;
    } else {
        OutError = FString::Printf(
            TEXT("Node '%s' is a %s, not a Make / Break / Set-members struct node"),
            *NodePath, *Node->GetClass()->GetName());
        return nullptr;
    }

    return Node;
}

/** Loads a Blueprint from a package path ("/Game/Foo/BP") or an object path ("/Game/Foo/BP.BP"). */
UBlueprint* ResolveBlueprint(const FString& BlueprintPath, FString& OutError)
{
    const FString Trimmed = BlueprintPath.TrimStartAndEnd();
    if (Trimmed.IsEmpty()) {
        OutError = TEXT("BlueprintPath is empty");
        return nullptr;
    }

    FString ObjectPath = Trimmed;
    if (!FPackageName::GetShortName(Trimmed).Contains(TEXT("."))) {
        ObjectPath = Trimmed + TEXT(".") + FPackageName::GetShortName(Trimmed);
    }

    UBlueprint* Blueprint = LoadObject<UBlueprint>(nullptr, *ObjectPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
    if (!Blueprint) {
        OutError = FString::Printf(TEXT("No Blueprint at '%s'"), *Trimmed);
    }
    return Blueprint;
}

/** True when the variable carries the metadata key with a "true" value, the way Expose On Spawn and Private are stored. */
bool HasTrueMetaData(const FBPVariableDescription& Variable, const FName Key)
{
    return Variable.HasMetaData(Key) && Variable.GetMetaData(Key).ToBool();
}

/** The Details-panel checkboxes of a member variable, keyed the way GetVariableFlags documents them. */
TSharedRef<FJsonObject> VariableFlagsToJson(const FBPVariableDescription& Variable)
{
    const uint64 Flags = Variable.PropertyFlags;
    const TSharedRef<FJsonObject> Json = MakeShared<FJsonObject>();
    Json->SetBoolField(TEXT("save_game"), (Flags & CPF_SaveGame) != 0);
    Json->SetBoolField(TEXT("transient"), (Flags & CPF_Transient) != 0);
    Json->SetBoolField(TEXT("instance_editable"), (Flags & CPF_Edit) != 0 && (Flags & CPF_DisableEditOnInstance) == 0);
    Json->SetBoolField(TEXT("blueprint_read_only"), (Flags & CPF_BlueprintReadOnly) != 0);
    Json->SetBoolField(TEXT("expose_on_spawn"), HasTrueMetaData(Variable, FBlueprintMetadata::MD_ExposeOnSpawn));
    Json->SetBoolField(TEXT("expose_to_cinematics"), (Flags & CPF_Interp) != 0);
    Json->SetBoolField(TEXT("private"), HasTrueMetaData(Variable, FBlueprintMetadata::MD_Private));
    Json->SetBoolField(TEXT("advanced_display"), (Flags & CPF_AdvancedDisplay) != 0);
    Json->SetBoolField(TEXT("deprecated"), (Flags & CPF_Deprecated) != 0);
    return Json;
}

TSharedRef<FJsonObject> VariableToJson(const FBPVariableDescription& Variable)
{
    const TSharedRef<FJsonObject> Json = MakeShared<FJsonObject>();
    Json->SetStringField(TEXT("name"), Variable.VarName.ToString());
    Json->SetStringField(TEXT("type"), UEdGraphSchema_K2::TypeToText(Variable.VarType).ToString());
    Json->SetStringField(TEXT("category"), Variable.Category.ToString());
    Json->SetObjectField(TEXT("flags"), VariableFlagsToJson(Variable));
    return Json;
}

/** Applies one flag by key through the same FBlueprintEditorUtils calls the Details panel uses. False when the key is unknown. */
bool ApplyVariableFlag(UBlueprint* Blueprint, const FName VariableName, const FString& Key, const bool bValue)
{
    if (Key == TEXT("save_game")) {
        FBlueprintEditorUtils::SetVariableSaveGameFlag(Blueprint, VariableName, bValue);
    } else if (Key == TEXT("transient")) {
        FBlueprintEditorUtils::SetVariableTransientFlag(Blueprint, VariableName, bValue);
    } else if (Key == TEXT("instance_editable")) {
        // The engine flag is the inverse: "Blueprint only" hides the variable on instances.
        FBlueprintEditorUtils::SetBlueprintOnlyEditableFlag(Blueprint, VariableName, !bValue);
    } else if (Key == TEXT("blueprint_read_only")) {
        FBlueprintEditorUtils::SetBlueprintPropertyReadOnlyFlag(Blueprint, VariableName, bValue);
    } else if (Key == TEXT("expose_to_cinematics")) {
        FBlueprintEditorUtils::SetInterpFlag(Blueprint, VariableName, bValue);
    } else if (Key == TEXT("advanced_display")) {
        FBlueprintEditorUtils::SetVariableAdvancedDisplayFlag(Blueprint, VariableName, bValue);
    } else if (Key == TEXT("deprecated")) {
        FBlueprintEditorUtils::SetVariableDeprecatedFlag(Blueprint, VariableName, bValue);
    } else if (Key == TEXT("expose_on_spawn") || Key == TEXT("private")) {
        const FName MetaKey = Key == TEXT("expose_on_spawn") ? FBlueprintMetadata::MD_ExposeOnSpawn : FBlueprintMetadata::MD_Private;
        if (bValue) {
            FBlueprintEditorUtils::SetBlueprintVariableMetaData(Blueprint, VariableName, nullptr, MetaKey, TEXT("true"));
        } else {
            FBlueprintEditorUtils::RemoveBlueprintVariableMetaData(Blueprint, VariableName, nullptr, MetaKey);
        }
    } else {
        return false;
    }
    return true;
}
} // namespace

FString UAscentGraphToolset::ListStructMemberPins(const FString& NodePath)
{
    TArray<FOptionalPinFromProperty>* Pins = nullptr;
    UScriptStruct* Struct = nullptr;
    FString Error;
    if (!ResolveStructNode(NodePath, Pins, Struct, Error)) {
        return FAscentToolsetUtils::MakeErrorResponse(Error);
    }

    TArray<TSharedPtr<FJsonValue>> Members;
    for (const FOptionalPinFromProperty& Pin : *Pins) {
        const TSharedRef<FJsonObject> Entry = MakeShared<FJsonObject>();
        Entry->SetStringField(TEXT("name"), Pin.PropertyName.ToString());
        Entry->SetBoolField(TEXT("shown"), Pin.bShowPin != 0);
        Entry->SetBoolField(TEXT("can_toggle"), Pin.bCanToggleVisibility != 0);
        Members.Add(MakeShared<FJsonValueObject>(Entry));
    }

    const TSharedRef<FJsonObject> Data = MakeShared<FJsonObject>();
    Data->SetStringField(TEXT("struct"), Struct ? Struct->GetName() : TEXT(""));
    Data->SetArrayField(TEXT("members"), Members);
    return FAscentToolsetUtils::MakeSuccessResponse(Data);
}

FString UAscentGraphToolset::SetStructMemberPins(const FString& NodePath, const FString& MembersJson)
{
    TArray<FOptionalPinFromProperty>* Pins = nullptr;
    UScriptStruct* Struct = nullptr;
    FString Error;
    UEdGraphNode* Node = ResolveStructNode(NodePath, Pins, Struct, Error);
    if (!Node) {
        return FAscentToolsetUtils::MakeErrorResponse(Error);
    }

    const TSharedPtr<FJsonObject> Requested = FAscentToolsetUtils::ParseObject(MembersJson);
    if (!Requested.IsValid()) {
        return FAscentToolsetUtils::MakeErrorResponse(
            TEXT("MembersJson must be a JSON object of member name -> bool"));
    }

    TArray<TSharedPtr<FJsonValue>> Changed;
    TArray<TSharedPtr<FJsonValue>> Unknown;
    TArray<TSharedPtr<FJsonValue>> Locked;

    for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : Requested->Values) {
        bool bWanted = false;
        if (!Pair.Value.IsValid() || !Pair.Value->TryGetBool(bWanted)) {
            return FAscentToolsetUtils::MakeErrorResponse(
                FString::Printf(TEXT("Member '%s' must map to a bool"), *Pair.Key));
        }

        FOptionalPinFromProperty* Found = Pins->FindByPredicate(
            [&Pair](const FOptionalPinFromProperty& Pin) {
                return Pin.PropertyName.ToString().Equals(Pair.Key, ESearchCase::IgnoreCase);
            });

        if (!Found) {
            Unknown.Add(MakeShared<FJsonValueString>(Pair.Key));
            continue;
        }
        if (!Found->bCanToggleVisibility) {
            Locked.Add(MakeShared<FJsonValueString>(Pair.Key));
            continue;
        }
        if ((Found->bShowPin != 0) == bWanted) {
            continue;
        }

        Found->bShowPin = bWanted;
        Changed.Add(MakeShared<FJsonValueString>(Pair.Key));
    }

    if (Changed.Num() > 0) {
        Node->Modify();
        // Rebuilds the pin set from ShowPinForProperties; existing links on kept pins survive.
        Node->ReconstructNode();
        if (UBlueprint* Blueprint = FBlueprintEditorUtils::FindBlueprintForNode(Node)) {
            FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
        }
    }

    const TSharedRef<FJsonObject> Data = MakeShared<FJsonObject>();
    Data->SetStringField(TEXT("struct"), Struct ? Struct->GetName() : TEXT(""));
    Data->SetArrayField(TEXT("changed"), Changed);
    Data->SetArrayField(TEXT("unknown"), Unknown);
    Data->SetArrayField(TEXT("locked"), Locked);
    return FAscentToolsetUtils::MakeSuccessResponse(Data);
}

FString UAscentGraphToolset::GetVariableFlags(const FString& BlueprintPath, const FString& VariableName)
{
    FString Error;
    UBlueprint* Blueprint = ResolveBlueprint(BlueprintPath, Error);
    if (!Blueprint) {
        return FAscentToolsetUtils::MakeErrorResponse(Error);
    }

    TArray<TSharedPtr<FJsonValue>> Variables;
    const FString WantedName = VariableName.TrimStartAndEnd();
    if (WantedName.IsEmpty()) {
        for (const FBPVariableDescription& Variable : Blueprint->NewVariables) {
            Variables.Add(MakeShared<FJsonValueObject>(VariableToJson(Variable)));
        }
    } else {
        // Inherited variables live on the parent Blueprint that declares them.
        UBlueprint* DeclaringBlueprint = nullptr;
        const int32 Index = FBlueprintEditorUtils::FindNewVariableIndexAndBlueprint(Blueprint, FName(*WantedName), DeclaringBlueprint);
        if (Index == INDEX_NONE || !DeclaringBlueprint) {
            return FAscentToolsetUtils::MakeErrorResponse(FString::Printf(
                TEXT("No member variable '%s' on '%s' or its parent Blueprints; pass an empty VariableName to list them"),
                *WantedName, *Blueprint->GetPathName()));
        }
        Blueprint = DeclaringBlueprint;
        Variables.Add(MakeShared<FJsonValueObject>(VariableToJson(Blueprint->NewVariables[Index])));
    }

    const TSharedRef<FJsonObject> Data = MakeShared<FJsonObject>();
    Data->SetStringField(TEXT("blueprint"), Blueprint->GetPathName());
    Data->SetArrayField(TEXT("variables"), Variables);
    return FAscentToolsetUtils::MakeSuccessResponse(Data);
}

FString UAscentGraphToolset::SetVariableFlags(const FString& BlueprintPath, const FString& VariableName, const FString& FlagsJson)
{
    FString Error;
    UBlueprint* Blueprint = ResolveBlueprint(BlueprintPath, Error);
    if (!Blueprint) {
        return FAscentToolsetUtils::MakeErrorResponse(Error);
    }

    const FName VarName(*VariableName.TrimStartAndEnd());
    const int32 Index = FBlueprintEditorUtils::FindNewVariableIndex(Blueprint, VarName);
    if (Index == INDEX_NONE) {
        return FAscentToolsetUtils::MakeErrorResponse(FString::Printf(
            TEXT("No member variable '%s' declared on '%s'; flags of an inherited variable change on the Blueprint that declares it"),
            *VarName.ToString(), *Blueprint->GetPathName()));
    }

    const TSharedPtr<FJsonObject> Requested = FAscentToolsetUtils::ParseObject(FlagsJson);
    if (!Requested.IsValid()) {
        return FAscentToolsetUtils::MakeErrorResponse(TEXT("FlagsJson must be a JSON object of flag key -> bool"));
    }

    const TSharedRef<FJsonObject> Before = VariableFlagsToJson(Blueprint->NewVariables[Index]);
    TArray<TSharedPtr<FJsonValue>> Changed;
    TArray<TSharedPtr<FJsonValue>> Unknown;

    for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : Requested->Values) {
        bool bWanted = false;
        if (!Pair.Value.IsValid() || !Pair.Value->TryGetBool(bWanted)) {
            return FAscentToolsetUtils::MakeErrorResponse(FString::Printf(TEXT("Flag '%s' must map to a bool"), *Pair.Key));
        }

        const FString Key = Pair.Key.ToLower();
        bool bCurrent = false;
        if (!Before->TryGetBoolField(Key, bCurrent)) {
            Unknown.Add(MakeShared<FJsonValueString>(Pair.Key));
            continue;
        }
        if (bCurrent == bWanted) {
            continue;
        }

        if (Changed.Num() == 0) {
            Blueprint->Modify();
        }
        // The engine setters mark the Blueprint structurally modified themselves.
        ApplyVariableFlag(Blueprint, VarName, Key, bWanted);
        Changed.Add(MakeShared<FJsonValueString>(Key));
    }

    const TSharedRef<FJsonObject> Data = MakeShared<FJsonObject>();
    Data->SetStringField(TEXT("blueprint"), Blueprint->GetPathName());
    Data->SetStringField(TEXT("variable"), VarName.ToString());
    Data->SetArrayField(TEXT("changed"), Changed);
    Data->SetArrayField(TEXT("unknown"), Unknown);
    Data->SetObjectField(TEXT("flags"), VariableFlagsToJson(Blueprint->NewVariables[Index]));
    return FAscentToolsetUtils::MakeSuccessResponse(Data);
}
