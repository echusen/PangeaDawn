// Copyright (C) Developed by Pask, Published by Dark Tower Interactive SRL 2026. All Rights Reserved.

#include "ADSDialogueGraphToolset.h"

#include "AGSAction.h"
#include "AGSCondition.h"
#include "AGSGraphEdge.h"
#include "AssetGraphSchema_AGSGraph.h"
#include "Blueprint/BlueprintSupport.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "EdGraph_AGSGraph.h"
#include "EdNode_AGSGraphEdge.h"
#include "EdNode_AGSGraphNode.h"
#include "Editor.h"
#include "Engine/Blueprint.h"
#include "GameplayTagContainer.h"
#include "GameplayTagsManager.h"
#include "Graph/ADSDialogue.h"
#include "Graph/ADSDialogueResponseNode.h"
#include "Graph/ADSGraphNode.h"
#include "Graph/ADSStartDialogueNode.h"
#include "Internationalization/TextPackageNamespaceUtil.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/OutputDevice.h"
#include "Misc/PackageName.h"
#include "ScopedTransaction.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"
#include "UObject/UObjectIterator.h"

namespace ADSDialogueGraphToolsetImpl
{
    class FCapturedErrors : public FOutputDevice
    {
    public:
        FString Text;
        virtual void Serialize(const TCHAR* Message, ELogVerbosity::Type, const FName&) override
        {
            Text += Message;
        }
    };

    // ------------------------------------------------------------------
    // Asset
    // ------------------------------------------------------------------

    static UADSDialogue* LoadDialogue(const FString& DialoguePath)
    {
        FString ObjectPath = DialoguePath.TrimStartAndEnd();
        if (ObjectPath.IsEmpty())
        {
            UKismetSystemLibrary::RaiseScriptError(TEXT("DialoguePath cannot be empty."));
            return nullptr;
        }
        if (!ObjectPath.Contains(TEXT(".")))
        {
            ObjectPath += TEXT(".") + FPackageName::GetShortName(ObjectPath);
        }

        UADSDialogue* Dialogue = LoadObject<UADSDialogue>(nullptr, *ObjectPath);
        if (!Dialogue)
        {
            UKismetSystemLibrary::RaiseScriptError(FString::Printf(TEXT("No ADS dialogue found at '%s'."), *DialoguePath));
        }
        return Dialogue;
    }

    static bool SavePackageOf(UObject* Asset, FString& OutError)
    {
        UPackage* Package = Asset->GetOutermost();
        Package->MarkPackageDirty();
        FString Filename;
        if (!FPackageName::TryConvertLongPackageNameToFilename(Package->GetName(), Filename, FPackageName::GetAssetPackageExtension()))
        {
            OutError = FString::Printf(TEXT("'%s' does not map to any mounted content root"), *Package->GetName());
            return false;
        }
        FSavePackageArgs SaveArgs;
        SaveArgs.TopLevelFlags = RF_Public | RF_Standalone;
        if (!UPackage::SavePackage(Package, Asset, *Filename, SaveArgs))
        {
            OutError = FString::Printf(TEXT("failed to save package %s"), *Package->GetName());
            return false;
        }
        return true;
    }

    // ------------------------------------------------------------------
    // Class discovery
    // ------------------------------------------------------------------

    struct FClassEntry
    {
        FString Name;
        FString ClassPath;
    };

    /** Native and Blueprint subclasses of Base, keyed by class path. Blueprints are found unloaded through the registry. */
    static TArray<FClassEntry> CollectClasses(UClass* Base)
    {
        TMap<FString, FClassEntry> ByPath;

        for (TObjectIterator<UClass> It; It; ++It)
        {
            UClass* Class = *It;
            if (!Class->IsChildOf(Base) || Class == Base) { continue; }
            if (Class->HasAnyClassFlags(CLASS_Abstract | CLASS_Deprecated | CLASS_NewerVersionExists)) { continue; }
            if (Class->GetName().StartsWith(TEXT("SKEL_")) || Class->GetName().StartsWith(TEXT("REINST_"))) { continue; }
            if (Class->ClassGeneratedBy) { continue; }

            FClassEntry Entry;
            Entry.Name = Class->GetName();
            Entry.ClassPath = Class->GetPathName();
            ByPath.Add(Entry.ClassPath, Entry);
        }

        const FAssetRegistryModule& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry"));
        TArray<FAssetData> Blueprints;
        Registry.Get().GetAssetsByClass(UBlueprint::StaticClass()->GetClassPathName(), Blueprints, true);
        for (const FAssetData& Asset : Blueprints)
        {
            const FString NativeParent = FPackageName::ExportTextPathToObjectPath(Asset.GetTagValueRef<FString>(FBlueprintTags::NativeParentClassPath));
            const UClass* NativeClass = NativeParent.IsEmpty() ? nullptr : FindObject<UClass>(nullptr, *NativeParent);
            if (!NativeClass || !NativeClass->IsChildOf(Base)) { continue; }

            FClassEntry Entry;
            Entry.Name = Asset.AssetName.ToString();
            Entry.ClassPath = FString::Printf(TEXT("%s.%s_C"), *Asset.PackageName.ToString(), *Entry.Name);
            ByPath.Add(Entry.ClassPath, Entry);
        }

        TArray<FClassEntry> Result;
        ByPath.GenerateValueArray(Result);
        Result.Sort([](const FClassEntry& A, const FClassEntry& B) { return A.Name < B.Name; });
        return Result;
    }

    /** Resolve a class by name or path among Base's subclasses. Unknown names fail with the installed set. */
    static UClass* ResolveClass(UClass* Base, const FString& NameOrPath, FString& OutError)
    {
        const FString Wanted = NameOrPath.TrimStartAndEnd();
        if (Wanted.IsEmpty())
        {
            OutError = FString::Printf(TEXT("no %s class given"), *Base->GetName());
            return nullptr;
        }

        const TArray<FClassEntry> Classes = CollectClasses(Base);
        for (const FClassEntry& Entry : Classes)
        {
            const bool bHit = Entry.Name.Equals(Wanted, ESearchCase::IgnoreCase)
                || (Entry.Name + TEXT("_C")).Equals(Wanted, ESearchCase::IgnoreCase)
                || Entry.ClassPath.Equals(Wanted, ESearchCase::IgnoreCase)
                || Entry.ClassPath.StartsWith(Wanted + TEXT("."), ESearchCase::IgnoreCase);
            if (!bHit) { continue; }

            UClass* Loaded = LoadClass<UObject>(nullptr, *Entry.ClassPath);
            if (Loaded && Loaded->IsChildOf(Base))
            {
                return Loaded;
            }
            OutError = FString::Printf(TEXT("class '%s' resolved to '%s' but failed to load"), *Wanted, *Entry.ClassPath);
            return nullptr;
        }

        TArray<FString> Names;
        for (const FClassEntry& Entry : Classes) { Names.Add(Entry.Name); }
        OutError = FString::Printf(TEXT("unknown %s class '%s'. Installed: %s"), *Base->GetName(), *Wanted,
            Names.Num() ? *FString::Join(Names, TEXT(", ")) : TEXT("(none)"));
        return nullptr;
    }

    // ------------------------------------------------------------------
    // Reflection
    // ------------------------------------------------------------------

    static bool IsAuthorableProperty(const FProperty* Property)
    {
        return Property->HasAnyPropertyFlags(CPF_Edit)
            && !Property->HasAnyPropertyFlags(CPF_EditConst | CPF_Deprecated | CPF_InstancedReference | CPF_ContainsInstancedReference);
    }

    static FProperty* FindAuthorableProperty(const UClass* Class, const FString& Name)
    {
        for (TFieldIterator<FProperty> It(Class); It; ++It)
        {
            if (IsAuthorableProperty(*It)
                && (It->GetName().Equals(Name, ESearchCase::IgnoreCase) || It->GetAuthoredName().Equals(Name, ESearchCase::IgnoreCase)))
            {
                return *It;
            }
        }
        return nullptr;
    }

    static FProperty* FindPropertyAnyFlags(const UObject* Target, const TCHAR* Name)
    {
        return Target ? Target->GetClass()->FindPropertyByName(FName(Name)) : nullptr;
    }

    static bool RequestTag(const FString& TagName, FGameplayTag& OutTag, FString& OutError)
    {
        OutTag = UGameplayTagsManager::Get().RequestGameplayTag(FName(*TagName.TrimStartAndEnd()), false);
        if (!OutTag.IsValid())
        {
            OutError = FString::Printf(TEXT("GameplayTag '%s' is not registered"), *TagName);
            return false;
        }
        return true;
    }

    static TArray<FString> SplitList(const FString& Value)
    {
        TArray<FString> Items;
        Value.ParseIntoArray(Items, TEXT(","), true);
        for (FString& Item : Items) { Item.TrimStartAndEndInline(); }
        Items.RemoveAll([](const FString& Item) { return Item.IsEmpty(); });
        return Items;
    }

    static bool IsTagStruct(const FProperty* Property, const UScriptStruct* Struct)
    {
        const FStructProperty* StructProp = CastField<FStructProperty>(Property);
        return StructProp && StructProp->Struct == Struct;
    }

    /**
     * Write a property from text. GameplayTags, tag containers and tag arrays take bare tag names (comma
     * separated for lists) and are checked against the tag registry; arrays without parentheses take comma
     * separated items; everything else uses Unreal's ImportText format, as reported by DescribeClass.
     */
    static bool SetPropertyFromString(UObject* Target, FProperty* Property, const FString& Value, FString& OutError)
    {
        void* ValuePtr = Property->ContainerPtrToValuePtr<void>(Target);
        const FString Trimmed = Value.TrimStartAndEnd();

        if (FTextProperty* TextProp = CastField<FTextProperty>(Property))
        {
            const bool bLocalizedSyntax = Trimmed.StartsWith(TEXT("NSLOCTEXT(")) || Trimmed.StartsWith(TEXT("NSNOTELOCTEXT("))
                || Trimmed.StartsWith(TEXT("LOCTEXT(")) || Trimmed.StartsWith(TEXT("INVTEXT("))
                || Trimmed.StartsWith(TEXT("LOCTABLE("));
            if (!bLocalizedSyntax)
            {
                if (!TextNamespaceUtil::EditTextProperty_Direct(Target->GetPackage(), ValuePtr, TextProp,
                    TextNamespaceUtil::ETextEditAction::SourceString, Value))
                {
                    TextProp->SetPropertyValue(ValuePtr, FText::FromString(Value));
                }
                return true;
            }
        }
        if (FStrProperty* StrProp = CastField<FStrProperty>(Property))
        {
            StrProp->SetPropertyValue(ValuePtr, Value);
            return true;
        }
        if (FNameProperty* NameProp = CastField<FNameProperty>(Property))
        {
            NameProp->SetPropertyValue(ValuePtr, FName(*Trimmed));
            return true;
        }

        if (IsTagStruct(Property, FGameplayTag::StaticStruct()) && !Trimmed.StartsWith(TEXT("(")))
        {
            FGameplayTag Tag;
            if (!Trimmed.IsEmpty() && !RequestTag(Trimmed, Tag, OutError)) { return false; }
            *static_cast<FGameplayTag*>(ValuePtr) = Tag;
            return true;
        }
        if (IsTagStruct(Property, FGameplayTagContainer::StaticStruct()) && !Trimmed.StartsWith(TEXT("(")))
        {
            FGameplayTagContainer Container;
            for (const FString& Item : SplitList(Trimmed))
            {
                FGameplayTag Tag;
                if (!RequestTag(Item, Tag, OutError)) { return false; }
                Container.AddTag(Tag);
            }
            *static_cast<FGameplayTagContainer*>(ValuePtr) = Container;
            return true;
        }
        if (FArrayProperty* ArrayProp = CastField<FArrayProperty>(Property); ArrayProp && !Trimmed.StartsWith(TEXT("(")))
        {
            const TArray<FString> Items = SplitList(Trimmed);
            FScriptArrayHelper Helper(ArrayProp, ValuePtr);
            Helper.EmptyValues();
            for (const FString& Item : Items)
            {
                const int32 Index = Helper.AddValue();
                if (IsTagStruct(ArrayProp->Inner, FGameplayTag::StaticStruct()))
                {
                    FGameplayTag Tag;
                    if (!RequestTag(Item, Tag, OutError)) { return false; }
                    *reinterpret_cast<FGameplayTag*>(Helper.GetRawPtr(Index)) = Tag;
                    continue;
                }
                FCapturedErrors Errors;
                if (!ArrayProp->Inner->ImportText_Direct(*Item, Helper.GetRawPtr(Index), Target, PPF_None, &Errors))
                {
                    OutError = FString::Printf(TEXT("'%s' is not a valid %s item for '%s' %s"), *Item,
                        *ArrayProp->Inner->GetCPPType(), *Property->GetName(), *Errors.Text);
                    return false;
                }
            }
            return true;
        }

        FCapturedErrors Errors;
        if (!Property->ImportText_Direct(*Trimmed, ValuePtr, Target, PPF_None, &Errors) || !Errors.Text.IsEmpty())
        {
            OutError = FString::Printf(TEXT("'%s' is not a valid %s value for '%s' %s"), *Trimmed,
                *Property->GetCPPType(), *Property->GetName(), *Errors.Text);
            return false;
        }
        return true;
    }

    static bool SetNamedProperty(UObject* Target, const FString& Name, const FString& Value, FString& OutError)
    {
        FProperty* Property = FindAuthorableProperty(Target->GetClass(), Name);
        if (!Property)
        {
            OutError = FString::Printf(TEXT("%s has no editable property '%s' (see AQSQuestToolset.DescribeClass)"),
                *Target->GetClass()->GetName(), *Name);
            return false;
        }
        return SetPropertyFromString(Target, Property, Value, OutError);
    }

    /** Inverse of SetPropertyFromString: bare tag names, comma separated tag lists, ExportText otherwise. */
    static FString PropertyToString(const UObject* Source, const FProperty* Property)
    {
        const void* ValuePtr = Property->ContainerPtrToValuePtr<void>(Source);
        if (IsTagStruct(Property, FGameplayTag::StaticStruct()))
        {
            const FGameplayTag& Tag = *static_cast<const FGameplayTag*>(ValuePtr);
            return Tag.IsValid() ? Tag.ToString() : FString();
        }
        if (IsTagStruct(Property, FGameplayTagContainer::StaticStruct()))
        {
            TArray<FString> Names;
            for (const FGameplayTag& Tag : *static_cast<const FGameplayTagContainer*>(ValuePtr))
            {
                if (Tag.IsValid()) { Names.Add(Tag.ToString()); }
            }
            return FString::Join(Names, TEXT(", "));
        }
        if (const FArrayProperty* ArrayProp = CastField<FArrayProperty>(Property); ArrayProp && IsTagStruct(ArrayProp->Inner, FGameplayTag::StaticStruct()))
        {
            FScriptArrayHelper Helper(ArrayProp, ValuePtr);
            TArray<FString> Names;
            for (int32 Index = 0; Index < Helper.Num(); ++Index)
            {
                const FGameplayTag& Tag = *reinterpret_cast<const FGameplayTag*>(Helper.GetRawPtr(Index));
                if (Tag.IsValid()) { Names.Add(Tag.ToString()); }
            }
            return FString::Join(Names, TEXT(", "));
        }
        FString Text;
        Property->ExportTextItem_Direct(Text, ValuePtr, nullptr, const_cast<UObject*>(Source), PPF_None);
        return Text;
    }

    /** Authorable properties of Source that differ from its class defaults. */
    static TMap<FString, FString> ExportChangedProperties(const UObject* Source)
    {
        TMap<FString, FString> Result;
        const UObject* Defaults = Source->GetClass()->GetDefaultObject();
        for (TFieldIterator<FProperty> It(Source->GetClass()); It; ++It)
        {
            if (!IsAuthorableProperty(*It)) { continue; }
            if (It->Identical_InContainer(Source, Defaults)) { continue; }
            Result.Add(It->GetAuthoredName(), PropertyToString(Source, *It));
        }
        return Result;
    }

    // ------------------------------------------------------------------
    // Instanced action and condition arrays
    // ------------------------------------------------------------------

    static FArrayProperty* FindInstancedArray(const UObject* Owner, const TCHAR* PropertyName)
    {
        FArrayProperty* ArrayProp = CastField<FArrayProperty>(FindPropertyAnyFlags(Owner, PropertyName));
        return (ArrayProp && CastField<FObjectPropertyBase>(ArrayProp->Inner)) ? ArrayProp : nullptr;
    }

    static TArray<UObject*> ReadInstancedArray(const UObject* Owner, const TCHAR* PropertyName)
    {
        TArray<UObject*> Result;
        const FArrayProperty* ArrayProp = FindInstancedArray(Owner, PropertyName);
        if (!ArrayProp) { return Result; }

        const FObjectPropertyBase* Inner = CastField<FObjectPropertyBase>(ArrayProp->Inner);
        FScriptArrayHelper Helper(ArrayProp, ArrayProp->ContainerPtrToValuePtr<void>(Owner));
        for (int32 Index = 0; Index < Helper.Num(); ++Index)
        {
            if (UObject* Instance = Inner->GetObjectPropertyValue(Helper.GetRawPtr(Index)))
            {
                Result.Add(Instance);
            }
        }
        return Result;
    }

    static TArray<FADSDialogueObjectSpec> DescribeInstancedArray(const UObject* Owner, const TCHAR* PropertyName)
    {
        TArray<FADSDialogueObjectSpec> Result;
        for (const UObject* Instance : ReadInstancedArray(Owner, PropertyName))
        {
            FADSDialogueObjectSpec Spec;
            Spec.Class = Instance->GetClass()->GetPathName();
            Spec.Properties = ExportChangedProperties(Instance);
            Result.Add(MoveTemp(Spec));
        }
        return Result;
    }

    static bool WriteInstancedArray(UObject* Owner, const TCHAR* PropertyName, const TArray<UObject*>& Instances, FString& OutError)
    {
        FArrayProperty* ArrayProp = FindInstancedArray(Owner, PropertyName);
        if (!ArrayProp)
        {
            OutError = FString::Printf(TEXT("%s has no object array '%s'"), *Owner->GetClass()->GetName(), PropertyName);
            return false;
        }

        FObjectPropertyBase* Inner = CastField<FObjectPropertyBase>(ArrayProp->Inner);
        FScriptArrayHelper Helper(ArrayProp, ArrayProp->ContainerPtrToValuePtr<void>(Owner));
        Helper.EmptyValues();
        for (UObject* Instance : Instances)
        {
            const int32 Index = Helper.AddValue();
            Inner->SetObjectPropertyValue(Helper.GetRawPtr(Index), Instance);
        }
        return true;
    }

    /** Instantiate one spec under Owner and write its properties. Nothing is attached to Owner's arrays here. */
    static UObject* BuildInstance(UObject* Owner, UClass* Base, const FADSDialogueObjectSpec& Spec, FString& OutError)
    {
        UClass* Class = ResolveClass(Base, Spec.Class, OutError);
        if (!Class) { return nullptr; }

        UObject* Instance = NewObject<UObject>(Owner, Class, NAME_None, RF_Transactional);
        for (const TPair<FString, FString>& Pair : Spec.Properties)
        {
            if (!SetNamedProperty(Instance, Pair.Key, Pair.Value, OutError))
            {
                return nullptr;
            }
        }
        return Instance;
    }

    /**
     * The array Owner should end up with. Merge replaces an existing instance of the same class in place and
     * keeps every other one; Replace returns exactly the listed instances.
     */
    static bool ResolveInstancedArray(UObject* Owner, const TCHAR* PropertyName, UClass* Base,
        const TArray<FADSDialogueObjectSpec>& Specs, EADSDialogueEventMode Mode, TArray<UObject*>& OutInstances, FString& OutError)
    {
        if (!FindInstancedArray(Owner, PropertyName))
        {
            OutError = FString::Printf(TEXT("%s has no object array '%s'"), *Owner->GetClass()->GetName(), PropertyName);
            return false;
        }

        OutInstances = Mode == EADSDialogueEventMode::Replace ? TArray<UObject*>() : ReadInstancedArray(Owner, PropertyName);
        for (int32 SpecIndex = 0; SpecIndex < Specs.Num(); ++SpecIndex)
        {
            UObject* Instance = BuildInstance(Owner, Base, Specs[SpecIndex], OutError);
            if (!Instance)
            {
                OutError = FString::Printf(TEXT("%s[%d]: %s"), PropertyName, SpecIndex, *OutError);
                return false;
            }

            const int32 Existing = Mode == EADSDialogueEventMode::Merge
                ? OutInstances.IndexOfByPredicate([Instance](const UObject* Other) { return Other && Other->GetClass() == Instance->GetClass(); })
                : INDEX_NONE;
            if (Existing != INDEX_NONE)
            {
                OutInstances[Existing] = Instance;
            }
            else
            {
                OutInstances.Add(Instance);
            }
        }
        return true;
    }

    // ------------------------------------------------------------------
    // Editor graph
    // ------------------------------------------------------------------

    /** Pins[0] is In and Pins[1] is Out, the layout UEdNode_AGSGraphNode::AllocateDefaultPins creates. */
    static UEdGraphPin* GetInputPin(UEdNode_AGSGraphNode* EdNode)
    {
        return (EdNode && EdNode->Pins.Num() >= 2) ? EdNode->Pins[0] : nullptr;
    }

    static UEdGraphPin* GetOutputPin(UEdNode_AGSGraphNode* EdNode)
    {
        return (EdNode && EdNode->Pins.Num() >= 2) ? EdNode->Pins[1] : nullptr;
    }

    static UEdGraph_AGSGraph* GetEditorGraph(UADSDialogue* Dialogue, FString& OutError)
    {
#if WITH_EDITORONLY_DATA
        if (!Dialogue->EdGraph)
        {
            OutError = TEXT("this dialogue has no editor graph. Build its nodes first (the screenplay import creates it); this tool never creates nodes.");
            return nullptr;
        }
        UEdGraph_AGSGraph* EdGraph = Cast<UEdGraph_AGSGraph>(Dialogue->EdGraph);
        if (!EdGraph)
        {
            OutError = FString::Printf(TEXT("the dialogue's editor graph is a %s, not an AGS graph"), *Dialogue->EdGraph->GetClass()->GetName());
            return nullptr;
        }
        if (!EdGraph->Schema)
        {
            EdGraph->Schema = UAssetGraphSchema_AGSGraph::StaticClass();
        }
        return EdGraph;
#else
        OutError = TEXT("editor-only data is not available in this build");
        return nullptr;
#endif
    }

    /** Runtime node to editor node, in editor graph order. Runtime nodes without an editor node are reported. */
    static TMap<UADSGraphNode*, UEdNode_AGSGraphNode*> MapEditorNodes(UEdGraph_AGSGraph* EdGraph, TArray<UADSGraphNode*>& OutOrdered)
    {
        TMap<UADSGraphNode*, UEdNode_AGSGraphNode*> Result;
        for (UEdGraphNode* GraphNode : EdGraph->Nodes)
        {
            UEdNode_AGSGraphNode* EdNode = Cast<UEdNode_AGSGraphNode>(GraphNode);
            UADSGraphNode* Node = EdNode ? Cast<UADSGraphNode>(EdNode->AGSGraphNode) : nullptr;
            if (Node && !Result.Contains(Node))
            {
                Result.Add(Node, EdNode);
                OutOrdered.Add(Node);
            }
        }
        return Result;
    }

    /** The node an output pin link leads to, whether the schema inserted an edge node or linked the pins directly. */
    static UEdNode_AGSGraphNode* GetLinkTarget(UEdGraphPin* LinkedPin)
    {
        UEdGraphNode* Owner = LinkedPin ? LinkedPin->GetOwningNode() : nullptr;
        if (UEdNode_AGSGraphNode* Direct = Cast<UEdNode_AGSGraphNode>(Owner))
        {
            return Direct;
        }
        if (UEdNode_AGSGraphEdge* EdgeNode = Cast<UEdNode_AGSGraphEdge>(Owner))
        {
            // GetEndNode is not exported from AGSGraphEditor, so read the pin the edge ends on.
            if (EdgeNode->Pins.Num() >= 2 && EdgeNode->Pins[1]->LinkedTo.Num() > 0)
            {
                return Cast<UEdNode_AGSGraphNode>(EdgeNode->Pins[1]->LinkedTo[0]->GetOwningNode());
            }
        }
        return nullptr;
    }

    static TArray<UEdNode_AGSGraphNode*> GetEditorChildren(UEdNode_AGSGraphNode* EdNode)
    {
        TArray<UEdNode_AGSGraphNode*> Result;
        if (UEdGraphPin* OutputPin = GetOutputPin(EdNode))
        {
            for (UEdGraphPin* LinkedPin : OutputPin->LinkedTo)
            {
                if (UEdNode_AGSGraphNode* Target = GetLinkTarget(LinkedPin))
                {
                    Result.AddUnique(Target);
                }
            }
        }
        return Result;
    }

    /** Break every link leaving EdNode, removing the edge nodes the schema inserted. */
    static void BreakOutgoingLinks(UEdNode_AGSGraphNode* EdNode)
    {
        UEdGraphPin* OutputPin = GetOutputPin(EdNode);
        if (!OutputPin) { return; }

        TArray<UEdNode_AGSGraphEdge*> EdgeNodes;
        TArray<UEdGraphPin*> DirectPins;
        for (UEdGraphPin* LinkedPin : OutputPin->LinkedTo)
        {
            if (UEdNode_AGSGraphEdge* EdgeNode = Cast<UEdNode_AGSGraphEdge>(LinkedPin->GetOwningNode()))
            {
                EdgeNodes.AddUnique(EdgeNode);
            }
            else
            {
                DirectPins.AddUnique(LinkedPin);
            }
        }

        for (UEdGraphPin* DirectPin : DirectPins)
        {
            OutputPin->BreakLinkTo(DirectPin);
        }
        for (UEdNode_AGSGraphEdge* EdgeNode : EdgeNodes)
        {
            // DestroyNode removes the node from the graph and breaks the links on both of its pins.
            EdgeNode->Modify();
            EdgeNode->DestroyNode();
        }
        EdNode->NodeConnectionListChanged();
    }

    /** Pins[1] is Out, Pins[0] is In. The schema inserts the edge node; RebuildAGSGraph derives the runtime edges from it. */
    static bool ConnectEditorNodes(UEdNode_AGSGraphNode* From, UEdNode_AGSGraphNode* To)
    {
        UEdGraphPin* OutputPin = GetOutputPin(From);
        UEdGraphPin* InputPin = GetInputPin(To);
        if (!OutputPin || !InputPin) { return false; }

        const UEdGraphSchema* Schema = From->GetSchema();
        if (!Schema || !Schema->TryCreateConnection(OutputPin, InputPin)) { return false; }
        From->NodeConnectionListChanged();
        To->NodeConnectionListChanged();
        return true;
    }

    // ------------------------------------------------------------------
    // Nodes
    // ------------------------------------------------------------------

    static FString GetNodeKind(const UADSGraphNode* Node)
    {
        if (Node->IsA<UADSStartDialogueNode>()) { return TEXT("start"); }
        if (Node->IsA<UADSDialogueResponseNode>()) { return TEXT("response"); }
        return TEXT("dialogue");
    }

    static FString DescribeNode(const UADSGraphNode* Node)
    {
        return Node ? FString::Printf(TEXT("%s (%s)"), *Node->GetName(), *Node->GetNodeId().ToString()) : TEXT("(none)");
    }

    /** Accepts a runtime GUID in any of Unreal's GUID formats, an object name or an object path. */
    static UADSGraphNode* FindNode(const TArray<UADSGraphNode*>& Nodes, const FString& Wanted, FString& OutError)
    {
        const FString Trimmed = Wanted.TrimStartAndEnd();
        if (Trimmed.IsEmpty())
        {
            OutError = TEXT("a node id is required");
            return nullptr;
        }

        // Ids win over names: FGuid::Parse accepts its 22 character Short format, which an object name can
        // match by length alone, so a parsed guid that belongs to no node must still fall through to the names.
        FGuid Guid;
        if (FGuid::Parse(Trimmed, Guid))
        {
            for (UADSGraphNode* Node : Nodes)
            {
                if (Node->GetNodeId() == Guid)
                {
                    return Node;
                }
            }
        }
        for (UADSGraphNode* Node : Nodes)
        {
            if (Node->GetName().Equals(Trimmed, ESearchCase::IgnoreCase) || Node->GetPathName().Equals(Trimmed, ESearchCase::IgnoreCase))
            {
                return Node;
            }
        }
        OutError = FString::Printf(TEXT("no node '%s' in this dialogue (see InspectGraph)"), *Trimmed);
        return nullptr;
    }

    static FADSDialogueNodeInfo DescribeNodeInfo(UADSGraphNode* Node, UEdNode_AGSGraphNode* EdNode)
    {
        FADSDialogueNodeInfo Info;
        Info.NodeId = Node->GetNodeId().ToString();
        Info.NodeName = Node->GetName();
        Info.NodeClass = Node->GetClass()->GetPathName();
        Info.Kind = GetNodeKind(Node);
        Info.ParticipantTag = Node->GetParticipantTag().IsValid() ? Node->GetParticipantTag().ToString() : FString();
        Info.Text = Node->GetDialogueText().ToString();
        Info.EditorPosition = Node->GetNodePosition();

        for (const UAGSGraphNode* Child : Node->ChildrenNodes)
        {
            if (Child) { Info.ChildNodeIds.Add(Child->GetNodeId().ToString()); }
        }
        for (const UAGSGraphNode* Parent : Node->ParentNodes)
        {
            if (Parent) { Info.ParentNodeIds.Add(Parent->GetNodeId().ToString()); }
        }

        if (EdNode)
        {
            Info.EditorNodeGuid = EdNode->NodeGuid.ToString();
            Info.EditorNodePath = EdNode->GetPathName();
            Info.EditorPosition = FVector2D(EdNode->NodePosX, EdNode->NodePosY);
            if (const UEdGraphPin* InputPin = GetInputPin(EdNode)) { Info.InputPinId = InputPin->PinId.ToString(); }
            if (const UEdGraphPin* OutputPin = GetOutputPin(EdNode)) { Info.OutputPinId = OutputPin->PinId.ToString(); }
            for (UEdNode_AGSGraphNode* Child : GetEditorChildren(EdNode))
            {
                if (const UADSGraphNode* ChildNode = Cast<UADSGraphNode>(Child->AGSGraphNode))
                {
                    Info.EditorChildNodeIds.Add(ChildNode->GetNodeId().ToString());
                }
            }
        }

        Info.ActivationActions = DescribeInstancedArray(Node, TEXT("ActivationActions"));
        Info.ActivationConditions = DescribeInstancedArray(Node, TEXT("ActivationConditions"));
        return Info;
    }

    /** Runtime nodes of the dialogue, editor graph order first so ids stay stable between calls. */
    static TArray<UADSGraphNode*> CollectNodes(UADSDialogue* Dialogue, UEdGraph_AGSGraph* EdGraph,
        TMap<UADSGraphNode*, UEdNode_AGSGraphNode*>& OutEditorNodes, TArray<FString>& OutWarnings)
    {
        TArray<UADSGraphNode*> Ordered;
        OutEditorNodes = MapEditorNodes(EdGraph, Ordered);

        for (UAGSGraphNode* RuntimeNode : Dialogue->AllNodes)
        {
            UADSGraphNode* Node = Cast<UADSGraphNode>(RuntimeNode);
            if (Node && !OutEditorNodes.Contains(Node))
            {
                OutEditorNodes.Add(Node, nullptr);
                Ordered.Add(Node);
                OutWarnings.Add(FString::Printf(TEXT("node %s has no editor graph node, so connections cannot be written for it"),
                    *DescribeNode(Node)));
            }
        }
        return Ordered;
    }

    static FADSDialogueEditReport MakeReport(UADSDialogue* Dialogue)
    {
        FADSDialogueEditReport Report;
        Report.AssetPath = Dialogue->GetPathName();
        if (const FProperty* GraphIdProp = FindPropertyAnyFlags(Dialogue, TEXT("GraphId")))
        {
            Report.GraphId = PropertyToString(Dialogue, GraphIdProp);
        }
        return Report;
    }

    static FADSDialogueEditReport Fail(FADSDialogueEditReport Report, const FString& Error)
    {
        Report.bValid = false;
        Report.bApplied = false;
        Report.Errors.Add(Error);
        UKismetSystemLibrary::RaiseScriptError(Error);
        return Report;
    }
}

FADSDialogueGraphInfo UADSDialogueGraphToolset::InspectGraph(const FString& DialoguePath)
{
    using namespace ADSDialogueGraphToolsetImpl;

    FADSDialogueGraphInfo Result;
    UADSDialogue* Dialogue = LoadDialogue(DialoguePath);
    if (!Dialogue)
    {
        return Result;
    }

    Result.AssetPath = Dialogue->GetPathName();
    Result.DialogueClass = Dialogue->GetClass()->GetPathName();
    if (const FProperty* GraphIdProp = FindPropertyAnyFlags(Dialogue, TEXT("GraphId")))
    {
        Result.GraphId = PropertyToString(Dialogue, GraphIdProp);
    }
    Result.DialogueTag = Dialogue->GetDialogueTag().IsValid() ? Dialogue->GetDialogueTag().ToString() : FString();
#if WITH_EDITORONLY_DATA
    for (const FGameplayTag& Tag : Dialogue->AIParticipantTags)
    {
        Result.ParticipantTags.Add(Tag.ToString());
    }
    Result.PlayerResponseMode = StaticEnum<EADSAIPlayerResponseMode>()->GetNameStringByValue(static_cast<int64>(Dialogue->AIPlayerResponseMode));
#endif
    for (const UAGSGraphNode* Root : Dialogue->RootNodes)
    {
        if (Root) { Result.RootNodeIds.Add(Root->GetNodeId().ToString()); }
    }

    FString Error;
    UEdGraph_AGSGraph* EdGraph = GetEditorGraph(Dialogue, Error);
    Result.bHasEditorGraph = EdGraph != nullptr;
    if (!EdGraph)
    {
        Result.Warnings.Add(Error);
        for (UAGSGraphNode* RuntimeNode : Dialogue->AllNodes)
        {
            if (UADSGraphNode* Node = Cast<UADSGraphNode>(RuntimeNode))
            {
                Result.Nodes.Add(DescribeNodeInfo(Node, nullptr));
            }
        }
        return Result;
    }

    TMap<UADSGraphNode*, UEdNode_AGSGraphNode*> EditorNodes;
    const TArray<UADSGraphNode*> Nodes = CollectNodes(Dialogue, EdGraph, EditorNodes, Result.Warnings);
    for (UADSGraphNode* Node : Nodes)
    {
        FADSDialogueNodeInfo Info = DescribeNodeInfo(Node, EditorNodes.FindRef(Node));
        for (const FString& ChildId : Info.EditorChildNodeIds)
        {
            Result.EditorConnections.Add(FString::Printf(TEXT("%s -> %s"), *Info.NodeId, *ChildId));
        }

        TArray<FString> RuntimeChildren = Info.ChildNodeIds;
        TArray<FString> EditorChildren = Info.EditorChildNodeIds;
        RuntimeChildren.Sort();
        EditorChildren.Sort();
        if (RuntimeChildren != EditorChildren)
        {
            Result.Warnings.Add(FString::Printf(
                TEXT("node %s: the runtime children do not match the editor graph pins; SetConnections rebuilds the runtime graph"),
                *DescribeNode(Node)));
        }
        Result.Nodes.Add(MoveTemp(Info));
    }
    return Result;
}

FADSDialogueEditReport UADSDialogueGraphToolset::SetConnections(const FString& DialoguePath,
    const TArray<FADSDialogueConnection>& Connections, EADSDialogueConnectionMode Mode, bool bDryRun)
{
    using namespace ADSDialogueGraphToolsetImpl;

    UADSDialogue* Dialogue = LoadDialogue(DialoguePath);
    if (!Dialogue)
    {
        return FADSDialogueEditReport();
    }

    FADSDialogueEditReport Report = MakeReport(Dialogue);
    FString Error;
    UEdGraph_AGSGraph* EdGraph = GetEditorGraph(Dialogue, Error);
    if (!EdGraph)
    {
        return Fail(MoveTemp(Report), Error);
    }
    if (Connections.IsEmpty() && Mode != EADSDialogueConnectionMode::ReplaceAll)
    {
        return Fail(MoveTemp(Report), TEXT("Connections is empty. Pass the links to write, or use ReplaceAll to clear the graph."));
    }

    TMap<UADSGraphNode*, UEdNode_AGSGraphNode*> EditorNodes;
    const TArray<UADSGraphNode*> Nodes = CollectNodes(Dialogue, EdGraph, EditorNodes, Report.Warnings);

    // Resolve every endpoint before anything is touched.
    struct FResolvedLink
    {
        UADSGraphNode* FromNode = nullptr;
        UADSGraphNode* ToNode = nullptr;
        UEdNode_AGSGraphNode* From = nullptr;
        UEdNode_AGSGraphNode* To = nullptr;
    };
    TArray<FResolvedLink> Links;
    Links.Reserve(Connections.Num());
    for (int32 Index = 0; Index < Connections.Num(); ++Index)
    {
        const FADSDialogueConnection& Connection = Connections[Index];
        FResolvedLink Link;
        Link.FromNode = FindNode(Nodes, Connection.FromNodeId, Error);
        if (!Link.FromNode)
        {
            return Fail(MoveTemp(Report), FString::Printf(TEXT("Connections[%d].FromNodeId: %s"), Index, *Error));
        }
        Link.ToNode = FindNode(Nodes, Connection.ToNodeId, Error);
        if (!Link.ToNode)
        {
            return Fail(MoveTemp(Report), FString::Printf(TEXT("Connections[%d].ToNodeId: %s"), Index, *Error));
        }
        if (Link.FromNode == Link.ToNode)
        {
            return Fail(MoveTemp(Report), FString::Printf(TEXT("Connections[%d]: a node cannot connect to itself (%s)"),
                Index, *DescribeNode(Link.FromNode)));
        }
        Link.From = EditorNodes.FindRef(Link.FromNode);
        Link.To = EditorNodes.FindRef(Link.ToNode);
        if (!Link.From || !Link.To)
        {
            return Fail(MoveTemp(Report), FString::Printf(TEXT("Connections[%d]: %s has no editor graph node, so no link can be written"),
                Index, *DescribeNode(Link.From ? Link.ToNode : Link.FromNode)));
        }
        if (!GetOutputPin(Link.From) || !GetInputPin(Link.To))
        {
            return Fail(MoveTemp(Report), FString::Printf(TEXT("Connections[%d]: %s or %s has no input and output pin pair"),
                Index, *DescribeNode(Link.FromNode), *DescribeNode(Link.ToNode)));
        }
        Links.Add(Link);
    }

    // Not const: a refused edit cancels the transaction so nothing is written.
    FScopedTransaction Transaction(FText::FromString(TEXT("Set Dialogue Connections")));
    Dialogue->Modify();
    EdGraph->Modify();

    // CanCreateConnection reads the owning graph through the runtime node, so repair that link first.
    for (UADSGraphNode* Node : Nodes)
    {
        if (Node->Graph != Dialogue)
        {
            Node->Modify();
            Node->Graph = Dialogue;
        }
    }

    const UEdGraphSchema* Schema = EdGraph->GetSchema();
    if (!Schema)
    {
        Transaction.Cancel();
        return Fail(MoveTemp(Report), TEXT("the dialogue's editor graph has no schema"));
    }
    for (int32 Index = 0; Index < Links.Num(); ++Index)
    {
        const FPinConnectionResponse Response = Schema->CanCreateConnection(GetOutputPin(Links[Index].From), GetInputPin(Links[Index].To));
        if (Response.Response == CONNECT_RESPONSE_DISALLOW)
        {
            Transaction.Cancel();
            return Fail(MoveTemp(Report), FString::Printf(TEXT("Connections[%d]: the graph schema refuses %s -> %s: %s"),
                Index, *DescribeNode(Links[Index].FromNode), *DescribeNode(Links[Index].ToNode), *Response.Message.ToString()));
        }
    }

    // What the edit removes, and which sources get cleared.
    TArray<UEdNode_AGSGraphNode*> SourcesToClear;
    if (Mode == EADSDialogueConnectionMode::ReplaceAll)
    {
        for (UADSGraphNode* Node : Nodes)
        {
            if (UEdNode_AGSGraphNode* EdNode = EditorNodes.FindRef(Node)) { SourcesToClear.AddUnique(EdNode); }
        }
    }
    else if (Mode == EADSDialogueConnectionMode::ReplaceFromNode)
    {
        for (const FResolvedLink& Link : Links) { SourcesToClear.AddUnique(Link.From); }
    }

    TArray<FString> PlannedRemovals;
    for (UEdNode_AGSGraphNode* Source : SourcesToClear)
    {
        const UADSGraphNode* SourceNode = Cast<UADSGraphNode>(Source->AGSGraphNode);
        for (UEdNode_AGSGraphNode* Child : GetEditorChildren(Source))
        {
            const UADSGraphNode* ChildNode = Cast<UADSGraphNode>(Child->AGSGraphNode);
            const bool bKept = Links.ContainsByPredicate([Source, Child](const FResolvedLink& Link)
                { return Link.From == Source && Link.To == Child; });
            if (!bKept && SourceNode && ChildNode)
            {
                PlannedRemovals.Add(FString::Printf(TEXT("%s -> %s"), *SourceNode->GetNodeId().ToString(), *ChildNode->GetNodeId().ToString()));
            }
        }
    }

    TArray<FString> PlannedAdditions;
    for (const FResolvedLink& Link : Links)
    {
        const bool bAlreadyLinked = !SourcesToClear.Contains(Link.From) && GetEditorChildren(Link.From).Contains(Link.To);
        if (!bAlreadyLinked)
        {
            PlannedAdditions.Add(FString::Printf(TEXT("%s -> %s"),
                *Link.FromNode->GetNodeId().ToString(), *Link.ToNode->GetNodeId().ToString()));
        }
        Report.TouchedNodes.AddUnique(DescribeNode(Link.FromNode));
    }

    Report.bValid = true;
    Report.AddedConnections = PlannedAdditions;
    Report.RemovedConnections = PlannedRemovals;

    if (bDryRun)
    {
        Transaction.Cancel();
        Report.Warnings.Add(TEXT("dry run: the asset was not changed"));
        return Report;
    }

    for (UEdNode_AGSGraphNode* Source : SourcesToClear)
    {
        Source->Modify();
        BreakOutgoingLinks(Source);
    }
    for (int32 Index = 0; Index < Links.Num(); ++Index)
    {
        if (!ConnectEditorNodes(Links[Index].From, Links[Index].To))
        {
            Transaction.Cancel();
            return Fail(MoveTemp(Report), FString::Printf(TEXT("Connections[%d]: writing %s -> %s failed, so nothing was changed"),
                Index, *DescribeNode(Links[Index].FromNode), *DescribeNode(Links[Index].ToNode)));
        }
    }

    // The same call the ADS asset editor makes on save: the runtime graph is derived from the editor graph.
    EdGraph->RebuildAGSGraph();
    EdGraph->NotifyGraphChanged();
    Report.bApplied = true;

    if (!SavePackageOf(Dialogue, Error))
    {
        Report.Warnings.Add(FString::Printf(TEXT("the graph was changed in memory but not saved: %s"), *Error));
        return Report;
    }
    Report.bSaved = true;
    return Report;
}

FADSDialogueEditReport UADSDialogueGraphToolset::SetNodeEvents(const FString& DialoguePath, const FADSDialogueNodeEvents& Events, bool bDryRun)
{
    using namespace ADSDialogueGraphToolsetImpl;

    UADSDialogue* Dialogue = LoadDialogue(DialoguePath);
    if (!Dialogue)
    {
        return FADSDialogueEditReport();
    }

    FADSDialogueEditReport Report = MakeReport(Dialogue);
    FString Error;
    UEdGraph_AGSGraph* EdGraph = GetEditorGraph(Dialogue, Error);
    if (!EdGraph)
    {
        return Fail(MoveTemp(Report), Error);
    }

    TMap<UADSGraphNode*, UEdNode_AGSGraphNode*> EditorNodes;
    const TArray<UADSGraphNode*> Nodes = CollectNodes(Dialogue, EdGraph, EditorNodes, Report.Warnings);
    UADSGraphNode* Node = FindNode(Nodes, Events.NodeId, Error);
    if (!Node)
    {
        return Fail(MoveTemp(Report), FString::Printf(TEXT("NodeId: %s"), *Error));
    }

    const bool bChangesActions = !Events.ActivationActions.IsEmpty() || Events.ActionMode == EADSDialogueEventMode::Replace;
    const bool bChangesConditions = !Events.ActivationConditions.IsEmpty() || Events.ConditionMode == EADSDialogueEventMode::Replace;
    if (!bChangesActions && !bChangesConditions)
    {
        return Fail(MoveTemp(Report),
            TEXT("nothing to write: pass actions or conditions, or use Replace with an empty list to clear an array."));
    }

    // Not const: a refused edit cancels the transaction so nothing is written.
    FScopedTransaction Transaction(FText::FromString(TEXT("Set Dialogue Node Events")));
    Dialogue->Modify();
    Node->Modify();

    // Build and validate both arrays whole before either is written.
    TArray<UObject*> Actions;
    if (bChangesActions && !ResolveInstancedArray(Node, TEXT("ActivationActions"), UAGSAction::StaticClass(),
            Events.ActivationActions, Events.ActionMode, Actions, Error))
    {
        Transaction.Cancel();
        return Fail(MoveTemp(Report), FString::Printf(TEXT("node %s: %s"), *DescribeNode(Node), *Error));
    }
    TArray<UObject*> Conditions;
    if (bChangesConditions && !ResolveInstancedArray(Node, TEXT("ActivationConditions"), UAGSCondition::StaticClass(),
            Events.ActivationConditions, Events.ConditionMode, Conditions, Error))
    {
        Transaction.Cancel();
        return Fail(MoveTemp(Report), FString::Printf(TEXT("node %s: %s"), *DescribeNode(Node), *Error));
    }

    Report.bValid = true;
    Report.TouchedNodes.Add(DescribeNode(Node));

    if (bDryRun)
    {
        for (const UObject* Instance : Actions)
        {
            FADSDialogueObjectSpec Spec;
            Spec.Class = Instance->GetClass()->GetPathName();
            Spec.Properties = ExportChangedProperties(Instance);
            Report.ActivationActions.Add(MoveTemp(Spec));
        }
        for (const UObject* Instance : Conditions)
        {
            FADSDialogueObjectSpec Spec;
            Spec.Class = Instance->GetClass()->GetPathName();
            Spec.Properties = ExportChangedProperties(Instance);
            Report.ActivationConditions.Add(MoveTemp(Spec));
        }
        Transaction.Cancel();
        Report.Warnings.Add(TEXT("dry run: the asset was not changed"));
        return Report;
    }

    if (bChangesActions && !WriteInstancedArray(Node, TEXT("ActivationActions"), Actions, Error))
    {
        Transaction.Cancel();
        return Fail(MoveTemp(Report), FString::Printf(TEXT("node %s: %s"), *DescribeNode(Node), *Error));
    }
    if (bChangesConditions && !WriteInstancedArray(Node, TEXT("ActivationConditions"), Conditions, Error))
    {
        Transaction.Cancel();
        return Fail(MoveTemp(Report), FString::Printf(TEXT("node %s: %s"), *DescribeNode(Node), *Error));
    }
    Report.bApplied = true;
    Report.ActivationActions = DescribeInstancedArray(Node, TEXT("ActivationActions"));
    Report.ActivationConditions = DescribeInstancedArray(Node, TEXT("ActivationConditions"));

    if (!SavePackageOf(Dialogue, Error))
    {
        Report.Warnings.Add(FString::Printf(TEXT("the node was changed in memory but not saved: %s"), *Error));
        return Report;
    }
    Report.bSaved = true;
    return Report;
}
