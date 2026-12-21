// Copyright (C) Developed by Pask, Published by Dark Tower Interactive SRL 2026. All Rights Reserved.

#include "ACFComboGraphToolset.h"

#include "ACFActionCondition.h"
#include "AGSGraphEdge.h"
#include "AssetGraphSchema_AGSGraph.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Animation/AnimMontage.h"
#include "Blueprint/BlueprintSupport.h"
#include "EdGraph_AGSGraph.h"
#include "EdNode_AGSGraphNode.h"
#include "Editor.h"
#include "Engine/Blueprint.h"
#include "GameplayTagContainer.h"
#include "GameplayTagsManager.h"
#include "Graph/ACFBaseComboNode.h"
#include "Graph/ACFComboGraph.h"
#include "Graph/ACFComboNode.h"
#include "Graph/ACFRerouteNode.h"
#include "Graph/ACFStartComboNode.h"
#include "Graph/ACFTransition.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/OutputDevice.h"
#include "Misc/PackageName.h"
#include "Subsystems/AssetEditorSubsystem.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"
#include "UObject/UObjectIterator.h"

namespace ACFComboGraphToolsetImpl
{
    /** Node fields the spec carries explicitly; Properties covers everything else. */
    static const TCHAR* const MontageProperty = TEXT("ComboMontage");
    static const TCHAR* const TriggeringActionProperty = TEXT("triggeringAction");
    static const TCHAR* const TargetRerouteProperty = TEXT("TargetRerouteNode");
    static const TCHAR* const ConditionsProperty = TEXT("Conditions");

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
    // Asset paths
    // ------------------------------------------------------------------

    /** Accepts "/Game/Dir/Name" or "/Game/Dir/Name.Name"; returns the package name and the object path. */
    static bool SplitAssetPath(const FString& InPath, FString& OutPackage, FString& OutObjectPath, FString& OutError)
    {
        const FString Path = InPath.TrimStartAndEnd();
        OutPackage = Path;
        int32 Dot = INDEX_NONE;
        if (Path.FindChar(TEXT('.'), Dot))
        {
            OutPackage = Path.Left(Dot);
        }

        FText Reason;
        if (OutPackage.IsEmpty() || OutPackage.Contains(TEXT("//")) || OutPackage.Contains(TEXT(".."))
            || !FPackageName::IsValidLongPackageName(OutPackage, false, &Reason))
        {
            OutError = FString::Printf(TEXT("'%s' is not a valid asset path%s%s"), *InPath,
                Reason.IsEmpty() ? TEXT("") : TEXT(": "), *Reason.ToString());
            return false;
        }

        FString Filename;
        if (!FPackageName::TryConvertLongPackageNameToFilename(OutPackage, Filename, FPackageName::GetAssetPackageExtension()))
        {
            OutError = FString::Printf(TEXT("'%s' is not under a mounted content root"), *InPath);
            return false;
        }

        OutObjectPath = OutPackage + TEXT(".") + FPackageName::GetShortName(OutPackage);
        return true;
    }

    static UObject* FindExistingAsset(const FString& Package, const FString& ObjectPath)
    {
        if (!FPackageName::DoesPackageExist(Package))
        {
            return nullptr;
        }
        return LoadObject<UObject>(nullptr, *ObjectPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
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

    /** Native and Blueprint subclasses of Base, keyed by class path. Blueprints are found unloaded through the registry. */
    static TArray<FACFComboClassInfo> CollectClasses(UClass* Base)
    {
        TMap<FString, FACFComboClassInfo> ByPath;

        for (TObjectIterator<UClass> It; It; ++It)
        {
            UClass* Class = *It;
            if (!Class->IsChildOf(Base) || Class == Base)
            {
                continue;
            }
            if (Class->HasAnyClassFlags(CLASS_Abstract | CLASS_Deprecated | CLASS_NewerVersionExists))
            {
                continue;
            }
            if (Class->GetName().StartsWith(TEXT("SKEL_")) || Class->GetName().StartsWith(TEXT("REINST_")))
            {
                continue;
            }
            if (Class->ClassGeneratedBy)
            {
                continue;
            }

            FACFComboClassInfo Info;
            Info.Name = Class->GetName();
            Info.ClassPath = Class->GetPathName();
            Info.Description = Class->GetToolTipText(true).ToString();
            ByPath.Add(Info.ClassPath, Info);
        }

        const FAssetRegistryModule& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry"));
        TArray<FAssetData> Blueprints;
        Registry.Get().GetAssetsByClass(UBlueprint::StaticClass()->GetClassPathName(), Blueprints, true);
        for (const FAssetData& Asset : Blueprints)
        {
            const FString NativeParent = FPackageName::ExportTextPathToObjectPath(Asset.GetTagValueRef<FString>(FBlueprintTags::NativeParentClassPath));
            const UClass* NativeClass = NativeParent.IsEmpty() ? nullptr : FindObject<UClass>(nullptr, *NativeParent);
            if (!NativeClass || !NativeClass->IsChildOf(Base))
            {
                continue;
            }

            FACFComboClassInfo Info;
            Info.Name = Asset.AssetName.ToString();
            Info.ClassPath = FString::Printf(TEXT("%s.%s_C"), *Asset.PackageName.ToString(), *Info.Name);
            Info.Description = Asset.GetTagValueRef<FString>(FBlueprintTags::BlueprintDescription);
            ByPath.Add(Info.ClassPath, Info);
        }

        TArray<FACFComboClassInfo> Result;
        ByPath.GenerateValueArray(Result);
        Result.Sort([](const FACFComboClassInfo& A, const FACFComboClassInfo& B) { return A.Name < B.Name; });
        return Result;
    }

    /** Resolve a class by name or path among Base's subclasses. Unknown names fail with the installed set. */
    static UClass* ResolveClass(UClass* Base, const FString& NameOrPath, FString& OutError)
    {
        const FString Wanted = NameOrPath.TrimStartAndEnd();
        const TArray<FACFComboClassInfo> Classes = CollectClasses(Base);
        for (const FACFComboClassInfo& Info : Classes)
        {
            const bool bHit = Info.Name.Equals(Wanted, ESearchCase::IgnoreCase)
                || (Info.Name + TEXT("_C")).Equals(Wanted, ESearchCase::IgnoreCase)
                || Info.ClassPath.Equals(Wanted, ESearchCase::IgnoreCase)
                || Info.ClassPath.StartsWith(Wanted + TEXT("."), ESearchCase::IgnoreCase);
            if (!bHit)
            {
                continue;
            }

            UClass* Loaded = LoadClass<UObject>(nullptr, *Info.ClassPath);
            if (Loaded && Loaded->IsChildOf(Base))
            {
                return Loaded;
            }
            OutError = FString::Printf(TEXT("class '%s' resolved to '%s' but failed to load"), *Wanted, *Info.ClassPath);
            return nullptr;
        }

        TArray<FString> Names;
        for (const FACFComboClassInfo& Info : Classes)
        {
            Names.Add(Info.Name);
        }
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
        for (FString& Item : Items)
        {
            Item.TrimStartAndEndInline();
        }
        Items.RemoveAll([](const FString& Item) { return Item.IsEmpty(); });
        return Items;
    }

    static bool IsTagStruct(const FProperty* Property, const UScriptStruct* Struct)
    {
        const FStructProperty* StructProp = CastField<FStructProperty>(Property);
        return StructProp && StructProp->Struct == Struct;
    }

    /**
     * Write a property from text. GameplayTags take bare tag names and are checked against the tag registry;
     * arrays without parentheses take comma separated items; everything else uses Unreal's ImportText format,
     * as reported by DescribeComboClass.
     */
    static bool SetPropertyFromString(UObject* Target, FProperty* Property, const FString& Value, FString& OutError)
    {
        void* ValuePtr = Property->ContainerPtrToValuePtr<void>(Target);
        const FString Trimmed = Value.TrimStartAndEnd();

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
        if (FTextProperty* TextProp = CastField<FTextProperty>(Property); TextProp && !Trimmed.StartsWith(TEXT("NSLOCTEXT(")) && !Trimmed.StartsWith(TEXT("LOCTEXT(")))
        {
            TextProp->SetPropertyValue(ValuePtr, FText::FromString(Value));
            return true;
        }

        if (IsTagStruct(Property, FGameplayTag::StaticStruct()) && !Trimmed.StartsWith(TEXT("(")))
        {
            FGameplayTag Tag;
            if (!Trimmed.IsEmpty() && !RequestTag(Trimmed, Tag, OutError))
            {
                return false;
            }
            *static_cast<FGameplayTag*>(ValuePtr) = Tag;
            return true;
        }
        if (IsTagStruct(Property, FGameplayTagContainer::StaticStruct()) && !Trimmed.StartsWith(TEXT("(")))
        {
            FGameplayTagContainer Container;
            for (const FString& Item : SplitList(Trimmed))
            {
                FGameplayTag Tag;
                if (!RequestTag(Item, Tag, OutError))
                {
                    return false;
                }
                Container.AddTag(Tag);
            }
            *static_cast<FGameplayTagContainer*>(ValuePtr) = Container;
            return true;
        }
        if (FArrayProperty* ArrayProp = CastField<FArrayProperty>(Property); ArrayProp && !Trimmed.StartsWith(TEXT("(")))
        {
            FScriptArrayHelper Helper(ArrayProp, ValuePtr);
            Helper.EmptyValues();
            for (const FString& Item : SplitList(Trimmed))
            {
                const int32 Index = Helper.AddValue();
                if (IsTagStruct(ArrayProp->Inner, FGameplayTag::StaticStruct()))
                {
                    FGameplayTag Tag;
                    if (!RequestTag(Item, Tag, OutError))
                    {
                        return false;
                    }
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
            OutError = FString::Printf(TEXT("%s has no editable property '%s' (see DescribeComboClass)"),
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
                if (Tag.IsValid())
                {
                    Names.Add(Tag.ToString());
                }
            }
            return FString::Join(Names, TEXT(", "));
        }
        FString Text;
        Property->ExportTextItem_Direct(Text, ValuePtr, nullptr, const_cast<UObject*>(Source), PPF_None);
        return Text;
    }

    static FString GetPropertyString(const UObject* Source, const TCHAR* Name)
    {
        const FProperty* Property = FindPropertyAnyFlags(Source, Name);
        return Property ? PropertyToString(Source, Property) : FString();
    }

    /** Authorable properties of Source that differ from its class defaults, skipping the given names. */
    static TMap<FString, FString> ExportChangedProperties(const UObject* Source, const TSet<FString>& Skip)
    {
        TMap<FString, FString> Result;
        const UObject* Defaults = Source->GetClass()->GetDefaultObject();
        for (TFieldIterator<FProperty> It(Source->GetClass()); It; ++It)
        {
            if (!IsAuthorableProperty(*It) || Skip.Contains(It->GetName()))
            {
                continue;
            }
            if (It->Identical_InContainer(Source, Defaults))
            {
                continue;
            }
            Result.Add(It->GetAuthoredName(), PropertyToString(Source, *It));
        }
        return Result;
    }

    // ------------------------------------------------------------------
    // Nodes and transitions
    // ------------------------------------------------------------------

    /** Accepts both "/Game/Dir/AM_Name" and the full "/Game/Dir/AM_Name.AM_Name" object path. */
    static UAnimMontage* ResolveMontage(const FString& Path)
    {
        const FString Trimmed = Path.TrimStartAndEnd();
        if (Trimmed.IsEmpty())
        {
            return nullptr;
        }
        if (UAnimMontage* Montage = LoadObject<UAnimMontage>(nullptr, *Trimmed, nullptr, LOAD_NoWarn | LOAD_Quiet))
        {
            return Montage;
        }
        if (Trimmed.Contains(TEXT(".")))
        {
            return nullptr;
        }
        const FString ObjectPath = FString::Printf(TEXT("%s.%s"), *Trimmed, *FPackageName::GetShortName(Trimmed));
        return LoadObject<UAnimMontage>(nullptr, *ObjectPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
    }

    static bool HasMontage(const UObject* Node)
    {
        const FObjectPropertyBase* Property = CastField<FObjectPropertyBase>(FindPropertyAnyFlags(Node, MontageProperty));
        return Property && Property->GetObjectPropertyValue(Property->ContainerPtrToValuePtr<void>(Node)) != nullptr;
    }

    static bool SetMontage(UObject* Node, const FString& Path, FString& OutError)
    {
        UAnimMontage* Montage = ResolveMontage(Path);
        if (!Montage)
        {
            OutError = FString::Printf(TEXT("no AnimMontage at '%s'"), *Path);
            return false;
        }
        FObjectPropertyBase* Property = CastField<FObjectPropertyBase>(FindPropertyAnyFlags(Node, MontageProperty));
        if (!Property)
        {
            OutError = FString::Printf(TEXT("%s has no montage property"), *Node->GetClass()->GetName());
            return false;
        }
        Property->SetObjectPropertyValue(Property->ContainerPtrToValuePtr<void>(Node), Montage);
        return true;
    }

    static UClass* GetNodeClass(const FString& Kind)
    {
        if (Kind.Equals(TEXT("start"), ESearchCase::IgnoreCase))
        {
            return UACFStartComboNode::StaticClass();
        }
        if (Kind.Equals(TEXT("attack"), ESearchCase::IgnoreCase) || Kind.Equals(TEXT("combo"), ESearchCase::IgnoreCase))
        {
            return UACFComboNode::StaticClass();
        }
        if (Kind.Equals(TEXT("reroute"), ESearchCase::IgnoreCase))
        {
            return UACFRerouteNode::StaticClass();
        }
        return nullptr;
    }

    static FString GetNodeKind(const UAGSGraphNode* Node)
    {
        if (Node->IsA<UACFStartComboNode>())
        {
            return TEXT("start");
        }
        if (Node->IsA<UACFRerouteNode>())
        {
            return TEXT("reroute");
        }
        if (Node->IsA<UACFComboNode>())
        {
            return TEXT("attack");
        }
        return Node->GetClass()->GetName();
    }

    /** The node class a spec entry asks for: its explicit NodeClass, otherwise the class of its Kind. */
    static UClass* ResolveNodeClass(const FACFComboNodeSpec& Spec, FString& OutError)
    {
        UClass* KindClass = GetNodeClass(Spec.Kind);
        if (!KindClass)
        {
            OutError = FString::Printf(TEXT("unknown Kind '%s'; expected start, attack or reroute"), *Spec.Kind);
            return nullptr;
        }
        if (Spec.NodeClass.IsEmpty())
        {
            return KindClass;
        }

        UClass* Resolved = ResolveClass(UACFBaseComboNode::StaticClass(), Spec.NodeClass, OutError);
        if (!Resolved)
        {
            return nullptr;
        }
        if (!Resolved->IsChildOf(KindClass))
        {
            OutError = FString::Printf(TEXT("NodeClass '%s' is not a %s, so it does not match Kind '%s'"),
                *Resolved->GetName(), *KindClass->GetName(), *Spec.Kind);
            return nullptr;
        }
        return Resolved;
    }

    static bool SetTransitionConditions(UACFTransition* Transition, const TArray<FACFComboConditionSpec>& Specs, FString& OutError)
    {
        FArrayProperty* ArrayProp = CastField<FArrayProperty>(FindPropertyAnyFlags(Transition, ConditionsProperty));
        FObjectPropertyBase* Inner = ArrayProp ? CastField<FObjectPropertyBase>(ArrayProp->Inner) : nullptr;
        if (!Inner)
        {
            OutError = TEXT("ACFTransition has no Conditions array");
            return false;
        }

        FScriptArrayHelper Helper(ArrayProp, ArrayProp->ContainerPtrToValuePtr<void>(Transition));
        Helper.EmptyValues();
        for (int32 SpecIndex = 0; SpecIndex < Specs.Num(); ++SpecIndex)
        {
            const FACFComboConditionSpec& Spec = Specs[SpecIndex];
            UClass* Class = ResolveClass(UACFActionCondition::StaticClass(), Spec.Class, OutError);
            if (!Class)
            {
                OutError = FString::Printf(TEXT("Conditions[%d]: %s"), SpecIndex, *OutError);
                return false;
            }
            UObject* Instance = NewObject<UObject>(Transition, Class, NAME_None, RF_Transactional);
            for (const TPair<FString, FString>& Pair : Spec.Properties)
            {
                if (!SetNamedProperty(Instance, Pair.Key, Pair.Value, OutError))
                {
                    OutError = FString::Printf(TEXT("Conditions[%d]: %s"), SpecIndex, *OutError);
                    return false;
                }
            }
            const int32 Index = Helper.AddValue();
            Inner->SetObjectPropertyValue(Helper.GetRawPtr(Index), Instance);
        }
        return true;
    }

    static TArray<FACFComboConditionSpec> GetTransitionConditions(const UACFTransition* Transition)
    {
        TArray<FACFComboConditionSpec> Result;
        const FArrayProperty* ArrayProp = CastField<FArrayProperty>(FindPropertyAnyFlags(Transition, ConditionsProperty));
        const FObjectPropertyBase* Inner = ArrayProp ? CastField<FObjectPropertyBase>(ArrayProp->Inner) : nullptr;
        if (!Inner)
        {
            return Result;
        }

        FScriptArrayHelper Helper(ArrayProp, ArrayProp->ContainerPtrToValuePtr<void>(Transition));
        for (int32 Index = 0; Index < Helper.Num(); ++Index)
        {
            if (const UObject* Instance = Inner->GetObjectPropertyValue(Helper.GetRawPtr(Index)))
            {
                FACFComboConditionSpec Spec;
                Spec.Class = Instance->GetClass()->GetPathName();
                Spec.Properties = ExportChangedProperties(Instance, {});
                Result.Add(Spec);
            }
        }
        return Result;
    }

    /** Creates the runtime node of a spec entry, with its montage, tag and properties applied. */
    static UACFBaseComboNode* BuildNode(UACFComboGraph* Graph, const FACFComboNodeSpec& Spec, FString& OutError)
    {
        UClass* Class = ResolveNodeClass(Spec, OutError);
        if (!Class)
        {
            return nullptr;
        }

        UACFBaseComboNode* Node = NewObject<UACFBaseComboNode>(Graph, Class, NAME_None, RF_Transactional);
        Node->Graph = Graph;
        Node->GenerateNewID();

        if (!Spec.Montage.IsEmpty() && !SetMontage(Node, Spec.Montage, OutError))
        {
            return nullptr;
        }
        if (!Spec.TriggeringAction.IsEmpty() && !SetNamedProperty(Node, TriggeringActionProperty, Spec.TriggeringAction, OutError))
        {
            return nullptr;
        }
        for (const TPair<FString, FString>& Pair : Spec.Properties)
        {
            if (!SetNamedProperty(Node, Pair.Key, Pair.Value, OutError))
            {
                return nullptr;
            }
        }
        return Node;
    }

    // ------------------------------------------------------------------
    // Validation
    // ------------------------------------------------------------------

    struct FResolvedSpec
    {
        FString PackageName;
        FString ObjectPath;
        UACFComboGraph* ExistingGraph = nullptr;
        TMap<FString, FGuid> GuidById;
    };

    /** Ids the transitions can reach from the start nodes, following proxy reroute links as well. */
    static TSet<FString> ComputeReachableIds(const FACFComboGraphSpec& Spec)
    {
        TSet<FString> Reached;
        TArray<FString> Queue;
        for (const FACFComboNodeSpec& Node : Spec.Nodes)
        {
            if (Node.Kind.Equals(TEXT("start"), ESearchCase::IgnoreCase))
            {
                Reached.Add(Node.Id);
                Queue.Add(Node.Id);
            }
        }

        for (int32 Index = 0; Index < Queue.Num(); ++Index)
        {
            const FString Current = Queue[Index];
            for (const FACFComboTransitionSpec& Transition : Spec.Transitions)
            {
                if (Transition.From == Current && !Reached.Contains(Transition.To))
                {
                    Reached.Add(Transition.To);
                    Queue.Add(Transition.To);
                }
            }
            const FACFComboNodeSpec* Node = Spec.Nodes.FindByPredicate([&Current](const FACFComboNodeSpec& Entry) { return Entry.Id == Current; });
            if (Node && !Node->TargetRerouteNode.IsEmpty() && !Reached.Contains(Node->TargetRerouteNode))
            {
                Reached.Add(Node->TargetRerouteNode);
                Queue.Add(Node->TargetRerouteNode);
            }
        }
        return Reached;
    }

    static FACFComboGraphReport Validate(const FACFComboGraphSpec& Spec, FResolvedSpec& OutResolved)
    {
        FACFComboGraphReport Report;
        TArray<FString>& Errors = Report.Errors;

        FString Error;
        if (!SplitAssetPath(Spec.AssetPath, OutResolved.PackageName, OutResolved.ObjectPath, Error))
        {
            Errors.Add(Error);
            return Report;
        }
        Report.AssetPath = OutResolved.ObjectPath;
        if (!OutResolved.PackageName.StartsWith(TEXT("/Game/"), ESearchCase::CaseSensitive))
        {
            Errors.Add(FString::Printf(TEXT("'%s' is outside /Game/; writing engine or plugin content is not supported"), *Spec.AssetPath));
            return Report;
        }

        UObject* Existing = FindExistingAsset(OutResolved.PackageName, OutResolved.ObjectPath);
        if (Existing)
        {
            OutResolved.ExistingGraph = Cast<UACFComboGraph>(Existing);
            if (!OutResolved.ExistingGraph)
            {
                Errors.Add(FString::Printf(TEXT("'%s' already exists and is a %s, not a combo graph"),
                    *OutResolved.ObjectPath, *Existing->GetClass()->GetName()));
                return Report;
            }
            if (!Spec.bOverwriteExisting)
            {
                Errors.Add(FString::Printf(TEXT("'%s' already exists; set bOverwriteExisting to update it"), *OutResolved.ObjectPath));
                return Report;
            }
        }
        Report.bCreatesAsset = Existing == nullptr;

        if (Spec.Nodes.IsEmpty())
        {
            Errors.Add(TEXT("the spec has no nodes"));
            return Report;
        }

        // Node identity, kind and class.
        TSet<FString> Ids;
        TMap<FString, FString> KindById;
        TMap<FString, bool> ProxyById;
        TMap<FString, FGameplayTag> StartTags;
        for (const FACFComboNodeSpec& Node : Spec.Nodes)
        {
            if (Node.Id.IsEmpty())
            {
                Errors.Add(TEXT("a node has an empty Id"));
                continue;
            }
            if (Ids.Contains(Node.Id))
            {
                Errors.Add(FString::Printf(TEXT("node '%s': duplicated Id"), *Node.Id));
                continue;
            }
            Ids.Add(Node.Id);

            UClass* Class = ResolveNodeClass(Node, Error);
            if (!Class)
            {
                Errors.Add(FString::Printf(TEXT("node '%s': %s"), *Node.Id, *Error));
                continue;
            }
            KindById.Add(Node.Id, GetNodeKind(Class->GetDefaultObject<UACFBaseComboNode>()));

            const bool bIsReroute = Class->IsChildOf(UACFRerouteNode::StaticClass());
            const bool bIsProxy = Node.Properties.Contains(TEXT("bIsProxyNode"))
                && Node.Properties[TEXT("bIsProxyNode")].ToBool();
            ProxyById.Add(Node.Id, bIsProxy);

            // Montage.
            if (!Node.Montage.IsEmpty())
            {
                if (bIsReroute)
                {
                    Errors.Add(FString::Printf(TEXT("node '%s': a reroute node plays no montage"), *Node.Id));
                }
                else if (!ResolveMontage(Node.Montage))
                {
                    Errors.Add(FString::Printf(TEXT("node '%s': no AnimMontage at '%s'"), *Node.Id, *Node.Montage));
                }
            }
            else if (!bIsReroute && !HasMontage(Class->GetDefaultObject()))
            {
                Report.Warnings.Add(FString::Printf(TEXT("node '%s' has no montage; this step of the combo plays nothing"), *Node.Id));
            }

            // Triggering action.
            const bool bIsStart = Class->IsChildOf(UACFStartComboNode::StaticClass());
            if (!Node.TriggeringAction.IsEmpty())
            {
                if (!bIsStart)
                {
                    Errors.Add(FString::Printf(TEXT("node '%s': only a start node carries a TriggeringAction"), *Node.Id));
                }
                else
                {
                    FGameplayTag Tag;
                    if (!RequestTag(Node.TriggeringAction, Tag, Error))
                    {
                        Errors.Add(FString::Printf(TEXT("node '%s': %s"), *Node.Id, *Error));
                    }
                    else
                    {
                        const FString* Duplicate = nullptr;
                        for (const TPair<FString, FGameplayTag>& Pair : StartTags)
                        {
                            if (Pair.Value == Tag)
                            {
                                Duplicate = &Pair.Key;
                                break;
                            }
                        }
                        if (Duplicate)
                        {
                            Errors.Add(FString::Printf(TEXT("node '%s': TriggeringAction '%s' is already used by node '%s'; StartCombo would always enter the first one"),
                                *Node.Id, *Node.TriggeringAction, **Duplicate));
                        }
                        StartTags.Add(Node.Id, Tag);
                    }
                }
            }
            else if (bIsStart)
            {
                Errors.Add(FString::Printf(TEXT("node '%s': a start node needs a TriggeringAction, or the combo can never be entered from it"), *Node.Id));
            }

            // Proxy reroute target.
            if (!Node.TargetRerouteNode.IsEmpty())
            {
                if (!bIsReroute)
                {
                    Errors.Add(FString::Printf(TEXT("node '%s': only a reroute node has a TargetRerouteNode"), *Node.Id));
                }
                else if (!bIsProxy)
                {
                    Errors.Add(FString::Printf(TEXT("node '%s': TargetRerouteNode needs \"bIsProxyNode\" -> \"true\" in Properties"), *Node.Id));
                }
            }
            else if (bIsProxy)
            {
                Errors.Add(FString::Printf(TEXT("node '%s': bIsProxyNode is set but TargetRerouteNode is empty, so the combo stops there"), *Node.Id));
            }

            // Properties that belong to a typed field.
            for (const TCHAR* Reserved : { MontageProperty, TriggeringActionProperty, TargetRerouteProperty })
            {
                if (Node.Properties.Contains(Reserved))
                {
                    Errors.Add(FString::Printf(TEXT("node '%s': set '%s' through its own spec field, not through Properties"), *Node.Id, Reserved));
                }
            }
        }

        // Proxy targets must name a reroute node of this spec.
        for (const FACFComboNodeSpec& Node : Spec.Nodes)
        {
            if (Node.TargetRerouteNode.IsEmpty())
            {
                continue;
            }
            if (!Ids.Contains(Node.TargetRerouteNode))
            {
                Errors.Add(FString::Printf(TEXT("node '%s': TargetRerouteNode '%s' is not a node of this spec"), *Node.Id, *Node.TargetRerouteNode));
            }
            else if (!KindById.FindRef(Node.TargetRerouteNode).Equals(TEXT("reroute")))
            {
                Errors.Add(FString::Printf(TEXT("node '%s': TargetRerouteNode '%s' is not a reroute node"), *Node.Id, *Node.TargetRerouteNode));
            }
            else if (Node.TargetRerouteNode == Node.Id)
            {
                Errors.Add(FString::Printf(TEXT("node '%s': TargetRerouteNode points at the node itself"), *Node.Id));
            }
        }

        // Transitions.
        TSet<FString> Pairs;
        TSet<FString> Targets;
        for (const FACFComboTransitionSpec& Transition : Spec.Transitions)
        {
            const FString Label = FString::Printf(TEXT("transition '%s' -> '%s'"), *Transition.From, *Transition.To);
            if (!Ids.Contains(Transition.From))
            {
                Errors.Add(FString::Printf(TEXT("%s: '%s' is not a node of this spec"), *Label, *Transition.From));
                continue;
            }
            if (!Ids.Contains(Transition.To))
            {
                Errors.Add(FString::Printf(TEXT("%s: '%s' is not a node of this spec"), *Label, *Transition.To));
                continue;
            }
            if (Transition.From == Transition.To)
            {
                Errors.Add(FString::Printf(TEXT("%s: a node cannot transition into itself"), *Label));
                continue;
            }

            const FString Pair = Transition.From + TEXT(">") + Transition.To;
            if (Pairs.Contains(Pair))
            {
                Errors.Add(FString::Printf(TEXT("%s: the two nodes are already connected; a node keeps one transition per target, so the second one would be lost"), *Label));
                continue;
            }
            Pairs.Add(Pair);
            Targets.Add(Transition.To);

            if (ProxyById.FindRef(Transition.From))
            {
                Errors.Add(FString::Printf(TEXT("%s: '%s' is a proxy reroute node, which forwards the flow itself and supports no outgoing transition"),
                    *Label, *Transition.From));
            }
            if (Transition.InputTag.IsEmpty())
            {
                Report.Warnings.Add(FString::Printf(TEXT("%s has no InputTag, so no input can ever take it"), *Label));
            }
            else
            {
                FGameplayTag Tag;
                if (!RequestTag(Transition.InputTag, Tag, Error))
                {
                    Errors.Add(FString::Printf(TEXT("%s: %s"), *Label, *Error));
                }
            }
            if (Transition.bUseWeightedPriorities && Transition.Weight <= 0.f)
            {
                Errors.Add(FString::Printf(TEXT("%s: a weighted transition needs a Weight above zero"), *Label));
            }

            for (int32 Index = 0; Index < Transition.Conditions.Num(); ++Index)
            {
                if (!ResolveClass(UACFActionCondition::StaticClass(), Transition.Conditions[Index].Class, Error))
                {
                    Errors.Add(FString::Printf(TEXT("%s, Conditions[%d]: %s"), *Label, Index, *Error));
                }
            }
        }

        // A start node is only entered when it is a root of the graph.
        for (const TPair<FString, FGameplayTag>& Pair : StartTags)
        {
            if (Targets.Contains(Pair.Key))
            {
                Errors.Add(FString::Printf(TEXT("node '%s' is a start node but another node transitions into it; StartCombo only enters start nodes with no incoming transition"), *Pair.Key));
            }
        }
        if (StartTags.IsEmpty() && Errors.IsEmpty())
        {
            Errors.Add(TEXT("the spec has no start node, so no action can start this combo"));
        }

        // Reachability.
        const TSet<FString> Reachable = ComputeReachableIds(Spec);
        for (const FACFComboNodeSpec& Node : Spec.Nodes)
        {
            if (!Node.Id.IsEmpty() && !Reachable.Contains(Node.Id))
            {
                Report.UnreachableNodes.Add(Node.Id);
            }
        }
        if (!Report.UnreachableNodes.IsEmpty())
        {
            Report.Warnings.Add(FString::Printf(TEXT("no start node reaches: %s"), *FString::Join(Report.UnreachableNodes, TEXT(", "))));
        }

        // Nodes kept, added and removed.
        TMap<FGuid, const UAGSGraphNode*> ExistingByGuid;
        if (OutResolved.ExistingGraph)
        {
            for (const UAGSGraphNode* Node : OutResolved.ExistingGraph->AllNodes)
            {
                if (Node)
                {
                    ExistingByGuid.Add(Node->GetNodeId(), Node);
                }
            }
        }
        TSet<FGuid> Kept;
        for (const FACFComboNodeSpec& Node : Spec.Nodes)
        {
            FGuid Guid;
            if (!Node.NodeGuid.IsEmpty() && !FGuid::Parse(Node.NodeGuid, Guid))
            {
                Errors.Add(FString::Printf(TEXT("node '%s': NodeGuid '%s' is not a GUID"), *Node.Id, *Node.NodeGuid));
                continue;
            }
            if (Node.NodeGuid.IsEmpty() || !ExistingByGuid.Contains(Guid))
            {
                ++Report.AddedNodes;
                continue;
            }
            ++Report.KeptNodes;
            Kept.Add(Guid);
            OutResolved.GuidById.Add(Node.Id, Guid);
        }
        for (const TPair<FGuid, const UAGSGraphNode*>& Pair : ExistingByGuid)
        {
            if (!Kept.Contains(Pair.Key))
            {
                Report.RemovedNodes.Add(FString::Printf(TEXT("%s (%s)"), *Pair.Value->GetName(), *GetNodeKind(Pair.Value)));
            }
        }

        Report.bValid = Errors.IsEmpty();
        return Report;
    }

    // ------------------------------------------------------------------
    // Editor graph
    // ------------------------------------------------------------------

    /** Left-to-right layering from the start nodes when the spec gives no positions. */
    static TMap<FString, FVector2D> ComputeLayout(const FACFComboGraphSpec& Spec)
    {
        TMap<FString, FVector2D> Positions;
        const bool bHasPositions = Spec.Nodes.ContainsByPredicate([](const FACFComboNodeSpec& Node) { return !Node.Position.IsNearlyZero(); });
        if (bHasPositions)
        {
            for (const FACFComboNodeSpec& Node : Spec.Nodes)
            {
                Positions.Add(Node.Id, Node.Position);
            }
            return Positions;
        }

        TMap<FString, int32> Depth;
        TArray<FString> Queue;
        for (const FACFComboNodeSpec& Node : Spec.Nodes)
        {
            if (Node.Kind.Equals(TEXT("start"), ESearchCase::IgnoreCase))
            {
                Depth.Add(Node.Id, 0);
                Queue.Add(Node.Id);
            }
        }
        for (int32 Index = 0; Index < Queue.Num(); ++Index)
        {
            const int32 Next = Depth[Queue[Index]] + 1;
            for (const FACFComboTransitionSpec& Transition : Spec.Transitions)
            {
                if (Transition.From == Queue[Index] && !Depth.Contains(Transition.To))
                {
                    Depth.Add(Transition.To, Next);
                    Queue.Add(Transition.To);
                }
            }
        }

        int32 MaxDepth = 0;
        for (const TPair<FString, int32>& Pair : Depth)
        {
            MaxDepth = FMath::Max(MaxDepth, Pair.Value);
        }
        TMap<int32, int32> RowsPerDepth;
        for (const FACFComboNodeSpec& Node : Spec.Nodes)
        {
            const int32 NodeDepth = Depth.Contains(Node.Id) ? Depth[Node.Id] : MaxDepth + 1;
            const int32 Row = RowsPerDepth.FindOrAdd(NodeDepth)++;
            Positions.Add(Node.Id, FVector2D(NodeDepth * 350.0, Row * 200.0));
        }
        return Positions;
    }

    static UEdGraph_AGSGraph* EnsureEditorGraph(UACFComboGraph* Graph)
    {
        UEdGraph_AGSGraph* EdGraph = Cast<UEdGraph_AGSGraph>(Graph->EdGraph);
        if (!EdGraph)
        {
            Graph->EdGraph = NewObject<UEdGraph_AGSGraph>(Graph, UEdGraph_AGSGraph::StaticClass(), NAME_None, RF_Transactional);
            EdGraph = Cast<UEdGraph_AGSGraph>(Graph->EdGraph);
        }
        if (EdGraph)
        {
            EdGraph->Schema = UAssetGraphSchema_AGSGraph::StaticClass();
        }
        return EdGraph;
    }

    static UEdNode_AGSGraphNode* CreateEditorNode(UEdGraph_AGSGraph* EdGraph, UAGSGraphNode* RuntimeNode, const FVector2D& Position)
    {
        UEdNode_AGSGraphNode* EdNode = NewObject<UEdNode_AGSGraphNode>(EdGraph);
        EdNode->AGSGraphNode = RuntimeNode;
        EdNode->Rename(nullptr, EdGraph);
        EdGraph->AddNode(EdNode, true, false);
        EdNode->CreateNewGuid();
        EdNode->PostPlacedNewNode();
        EdNode->AllocateDefaultPins();
        EdNode->NodePosX = Position.X;
        EdNode->NodePosY = Position.Y;
        EdNode->SetFlags(RF_Transactional);
        RuntimeNode->SetNodePosition(Position);
        return EdNode;
    }

    /** Pins[1] is Out, Pins[0] is In. The schema inserts the transition node; RebuildAGSGraph derives the runtime edges from it. */
    static bool ConnectEditorNodes(UEdNode_AGSGraphNode* From, UEdNode_AGSGraphNode* To)
    {
        if (!From || !To || From->Pins.Num() < 2 || To->Pins.Num() < 2)
        {
            return false;
        }
        const UEdGraphSchema* Schema = From->GetSchema();
        if (!Schema || !Schema->TryCreateConnection(From->Pins[1], To->Pins[0]))
        {
            return false;
        }
        From->NodeConnectionListChanged();
        To->NodeConnectionListChanged();
        return true;
    }

    /** Warns when no asset references the graph, so the combo would never be played. */
    static void ReportReferencers(const FString& PackageName, FACFComboGraphReport& Report)
    {
        const FAssetRegistryModule& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry"));
        TArray<FName> Referencers;
        Registry.Get().GetReferencers(FName(*PackageName), Referencers);
        Referencers.RemoveAll([&PackageName](const FName& Name) { return Name.ToString() == PackageName; });
        if (Referencers.IsEmpty())
        {
            Report.Warnings.Add(TEXT("no asset references this combo graph; set it as the Combo of an ACFComboAttackAction for it to ever play"));
        }
    }
}

TArray<FACFComboClassInfo> UACFComboGraphToolset::ListComboNodeClasses()
{
    return ACFComboGraphToolsetImpl::CollectClasses(UACFBaseComboNode::StaticClass());
}

TArray<FACFComboClassInfo> UACFComboGraphToolset::ListConditionClasses()
{
    return ACFComboGraphToolsetImpl::CollectClasses(UACFActionCondition::StaticClass());
}

TArray<FACFComboPropertyInfo> UACFComboGraphToolset::DescribeComboClass(const FString& Class)
{
    using namespace ACFComboGraphToolsetImpl;

    UClass* Resolved = nullptr;
    for (UClass* Base : { UACFBaseComboNode::StaticClass(), UACFActionCondition::StaticClass(), UACFTransition::StaticClass() })
    {
        FString Error;
        Resolved = ResolveClass(Base, Class, Error);
        if (Resolved)
        {
            break;
        }
    }
    if (!Resolved && Class.Equals(TEXT("ACFTransition"), ESearchCase::IgnoreCase))
    {
        Resolved = UACFTransition::StaticClass();
    }
    if (!Resolved)
    {
        UKismetSystemLibrary::RaiseScriptError(FString::Printf(TEXT("'%s' is not an installed combo node, transition or condition class."), *Class));
        return {};
    }

    TArray<FACFComboPropertyInfo> Result;
    const UObject* Defaults = Resolved->GetDefaultObject();
    for (TFieldIterator<FProperty> It(Resolved); It; ++It)
    {
        if (!IsAuthorableProperty(*It))
        {
            continue;
        }

        FACFComboPropertyInfo Info;
        Info.Name = It->GetAuthoredName();
        Info.Type = It->GetCPPType();
        Info.DefaultValue = PropertyToString(Defaults, *It);
        Info.Description = It->GetToolTipText(true).ToString();

        const UEnum* Enum = nullptr;
        if (const FEnumProperty* EnumProp = CastField<FEnumProperty>(*It))
        {
            Enum = EnumProp->GetEnum();
        }
        else if (const FByteProperty* ByteProp = CastField<FByteProperty>(*It))
        {
            Enum = ByteProp->Enum;
        }
        if (Enum)
        {
            TArray<FString> Values;
            for (int32 Index = 0; Index < Enum->NumEnums() - 1; ++Index)
            {
                Values.Add(Enum->GetNameStringByIndex(Index));
            }
            Info.Description += FString::Printf(TEXT(" Values: %s."), *FString::Join(Values, TEXT(", ")));
        }
        Result.Add(Info);
    }
    return Result;
}

FACFComboGraphSpec UACFComboGraphToolset::ExportComboGraph(const FString& GraphPath)
{
    using namespace ACFComboGraphToolsetImpl;

    FACFComboGraphSpec Spec;
    FString Package, ObjectPath, Error;
    if (!SplitAssetPath(GraphPath, Package, ObjectPath, Error))
    {
        UKismetSystemLibrary::RaiseScriptError(Error);
        return Spec;
    }
    const UACFComboGraph* Graph = Cast<UACFComboGraph>(FindExistingAsset(Package, ObjectPath));
    if (!Graph)
    {
        UKismetSystemLibrary::RaiseScriptError(FString::Printf(TEXT("'%s' is not a combo graph"), *GraphPath));
        return Spec;
    }

    Spec.AssetPath = ObjectPath;
    Spec.bOverwriteExisting = true;

    // Ids are stable within the spec only, so name them after the runtime node objects.
    TMap<const UAGSGraphNode*, FString> IdByNode;
    for (const UAGSGraphNode* Node : Graph->AllNodes)
    {
        if (Node)
        {
            IdByNode.Add(Node, Node->GetName());
        }
    }

    const TSet<FString> SkipProperties = {
        FString(MontageProperty), FString(TriggeringActionProperty), FString(TargetRerouteProperty)
    };
    for (const UAGSGraphNode* Node : Graph->AllNodes)
    {
        if (!Node)
        {
            continue;
        }
        FACFComboNodeSpec NodeSpec;
        NodeSpec.Id = IdByNode.FindRef(Node);
        NodeSpec.Kind = GetNodeKind(Node);
        NodeSpec.NodeGuid = Node->GetNodeId().ToString();
        NodeSpec.Position = Node->GetNodePosition();
        if (Node->GetClass() != GetNodeClass(NodeSpec.Kind))
        {
            NodeSpec.NodeClass = Node->GetClass()->GetPathName();
        }
        if (const UACFComboNode* ComboNode = Cast<UACFComboNode>(Node); ComboNode && ComboNode->GetMontage())
        {
            NodeSpec.Montage = ComboNode->GetMontage()->GetPathName();
        }
        NodeSpec.TriggeringAction = GetPropertyString(Node, TriggeringActionProperty);
        if (const UACFRerouteNode* Reroute = Cast<UACFRerouteNode>(Node))
        {
            NodeSpec.TargetRerouteNode = Reroute->TargetRerouteNode ? IdByNode.FindRef(Reroute->TargetRerouteNode) : FString();
        }
        NodeSpec.Properties = ExportChangedProperties(Node, SkipProperties);
        Spec.Nodes.Add(NodeSpec);
    }

    for (const UAGSGraphNode* Node : Graph->AllNodes)
    {
        if (!Node)
        {
            continue;
        }
        for (const TPair<UAGSGraphNode*, UAGSGraphEdge*>& Pair : Node->Edges)
        {
            const UACFTransition* Transition = Cast<UACFTransition>(Pair.Value);
            if (!Pair.Key || !Transition)
            {
                continue;
            }
            FACFComboTransitionSpec TransitionSpec;
            TransitionSpec.From = IdByNode.FindRef(Node);
            TransitionSpec.To = IdByNode.FindRef(Pair.Key);
            TransitionSpec.InputTag = Transition->GetTransitionInputTag().IsValid() ? Transition->GetTransitionInputTag().ToString() : FString();
            TransitionSpec.Priority = Transition->Priority;
            TransitionSpec.bUseWeightedPriorities = Transition->bUseWeightedPriorities;
            TransitionSpec.Weight = Transition->Weight;
            TransitionSpec.Conditions = GetTransitionConditions(Transition);
            Spec.Transitions.Add(TransitionSpec);
        }
    }
    return Spec;
}

FACFComboGraphReport UACFComboGraphToolset::ValidateComboGraph(const FACFComboGraphSpec& Spec)
{
    ACFComboGraphToolsetImpl::FResolvedSpec Resolved;
    return ACFComboGraphToolsetImpl::Validate(Spec, Resolved);
}

FACFComboGraphReport UACFComboGraphToolset::SaveComboGraph(const FACFComboGraphSpec& Spec)
{
    using namespace ACFComboGraphToolsetImpl;

    FResolvedSpec Resolved;
    FACFComboGraphReport Report = Validate(Spec, Resolved);
    if (!Report.bValid)
    {
        UKismetSystemLibrary::RaiseScriptError(TEXT("Combo graph spec is not valid: ") + FString::Join(Report.Errors, TEXT(" ")));
        return Report;
    }

    FString Error;
    auto Fail = [&Report](const FString& Message)
    {
        Report.bValid = false;
        Report.Errors.Add(Message);
        UKismetSystemLibrary::RaiseScriptError(Message);
        return Report;
    };

    // Stage under a graph owner in the destination package: the schema reads graph settings through the
    // runtime node's graph, so the nodes must already belong to a combo graph when they are connected.
    UPackage* Package = CreatePackage(*Resolved.PackageName);
    UACFComboGraph* StagedGraph = NewObject<UACFComboGraph>(Package, NAME_None, RF_Transient);

    TArray<UACFBaseComboNode*> NewNodes;
    for (const FACFComboNodeSpec& NodeSpec : Spec.Nodes)
    {
        UACFBaseComboNode* Node = BuildNode(StagedGraph, NodeSpec, Error);
        if (!Node)
        {
            return Fail(FString::Printf(TEXT("node '%s': %s"), *NodeSpec.Id, *Error));
        }
        if (const FGuid* Guid = Resolved.GuidById.Find(NodeSpec.Id))
        {
            Node->SetNodeId(*Guid);
        }
        NewNodes.Add(Node);
    }

    TMap<FString, UACFBaseComboNode*> RuntimeById;
    for (int32 Index = 0; Index < Spec.Nodes.Num(); ++Index)
    {
        RuntimeById.Add(Spec.Nodes[Index].Id, NewNodes[Index]);
    }
    // Proxy links are node references, so they can only be written once every node exists.
    for (int32 Index = 0; Index < Spec.Nodes.Num(); ++Index)
    {
        const FACFComboNodeSpec& NodeSpec = Spec.Nodes[Index];
        if (NodeSpec.TargetRerouteNode.IsEmpty())
        {
            continue;
        }
        UACFRerouteNode* Reroute = Cast<UACFRerouteNode>(NewNodes[Index]);
        UACFRerouteNode* Target = Cast<UACFRerouteNode>(RuntimeById.FindRef(NodeSpec.TargetRerouteNode));
        if (!Reroute || !Target)
        {
            return Fail(FString::Printf(TEXT("node '%s': TargetRerouteNode '%s' could not be resolved"), *NodeSpec.Id, *NodeSpec.TargetRerouteNode));
        }
        Reroute->TargetRerouteNode = Target;
    }

    UEdGraph_AGSGraph* EdGraph = EnsureEditorGraph(StagedGraph);
    if (!EdGraph)
    {
        return Fail(TEXT("could not create the combo graph editor graph"));
    }

    const TMap<FString, FVector2D> Layout = ComputeLayout(Spec);
    TMap<FString, UEdNode_AGSGraphNode*> EditorById;
    for (int32 Index = 0; Index < Spec.Nodes.Num(); ++Index)
    {
        const FString& Id = Spec.Nodes[Index].Id;
        EditorById.Add(Id, CreateEditorNode(EdGraph, NewNodes[Index], Layout.FindRef(Id)));
    }

    for (const FACFComboTransitionSpec& Transition : Spec.Transitions)
    {
        if (!ConnectEditorNodes(EditorById.FindRef(Transition.From), EditorById.FindRef(Transition.To)))
        {
            return Fail(FString::Printf(TEXT("the graph schema refused the connection '%s' -> '%s'"), *Transition.From, *Transition.To));
        }
    }

    // Staging is complete. Only now replace the asset, its editor graph and runtime nodes.
    UACFComboGraph* Graph = Resolved.ExistingGraph;
    if (!Graph)
    {
        Graph = NewObject<UACFComboGraph>(Package, UACFComboGraph::StaticClass(), *FPackageName::GetShortName(Resolved.PackageName),
            RF_Public | RF_Standalone | RF_Transactional);
    }
    else if (GEditor)
    {
        GEditor->GetEditorSubsystem<UAssetEditorSubsystem>()->CloseAllEditorsForAsset(Graph);
    }
    Graph->Modify();
    if (UEdGraph* OldGraph = Graph->EdGraph)
    {
        OldGraph->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors | REN_NonTransactional);
    }
    for (UAGSGraphNode* OldNode : Graph->AllNodes)
    {
        if (!OldNode)
        {
            continue;
        }
        for (const TPair<UAGSGraphNode*, UAGSGraphEdge*>& Pair : OldNode->Edges)
        {
            if (Pair.Value && Pair.Value->GetOuter() == Graph)
            {
                Pair.Value->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors | REN_NonTransactional);
            }
        }
        OldNode->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors | REN_NonTransactional);
    }
    EdGraph->Rename(nullptr, Graph, REN_DontCreateRedirectors | REN_NonTransactional);
    Graph->EdGraph = EdGraph;
    for (UACFBaseComboNode* Node : NewNodes)
    {
        Node->Rename(nullptr, Graph, REN_DontCreateRedirectors | REN_NonTransactional);
        Node->Graph = Graph;
    }
    // Same call the combo graph editor makes on save; its graph owner is now the live asset.
    EdGraph->RebuildAGSGraph();

    // The schema creates the transitions, so their own values are written on the rebuilt runtime edges.
    for (const FACFComboTransitionSpec& TransitionSpec : Spec.Transitions)
    {
        UACFBaseComboNode* From = RuntimeById.FindRef(TransitionSpec.From);
        UACFTransition* Transition = From ? Cast<UACFTransition>(From->Edges.FindRef(RuntimeById.FindRef(TransitionSpec.To))) : nullptr;
        if (!Transition)
        {
            return Fail(FString::Printf(TEXT("the transition '%s' -> '%s' was not created"), *TransitionSpec.From, *TransitionSpec.To));
        }
        Transition->Priority = TransitionSpec.Priority;
        Transition->bUseWeightedPriorities = TransitionSpec.bUseWeightedPriorities;
        Transition->Weight = TransitionSpec.Weight;
        if (!TransitionSpec.InputTag.IsEmpty())
        {
            FProperty* InputProperty = FindPropertyAnyFlags(Transition, TEXT("TransitionInputTag"));
            if (!InputProperty || !SetPropertyFromString(Transition, InputProperty, TransitionSpec.InputTag, Error))
            {
                return Fail(FString::Printf(TEXT("transition '%s' -> '%s': %s"), *TransitionSpec.From, *TransitionSpec.To, *Error));
            }
        }
        if (!SetTransitionConditions(Transition, TransitionSpec.Conditions, Error))
        {
            return Fail(FString::Printf(TEXT("transition '%s' -> '%s': %s"), *TransitionSpec.From, *TransitionSpec.To, *Error));
        }
    }
    EdGraph->NotifyGraphChanged();

    if (!SavePackageOf(Graph, Error))
    {
        return Fail(Error);
    }
    if (Report.bCreatesAsset)
    {
        FAssetRegistryModule::AssetCreated(Graph);
    }
    else
    {
        ReportReferencers(Resolved.PackageName, Report);
    }

    Report.AssetPath = Graph->GetPathName();
    return Report;
}
