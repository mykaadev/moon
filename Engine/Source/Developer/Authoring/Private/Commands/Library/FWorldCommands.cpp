#include "Commands/Library/FWorldCommands.h"

#include "Commands/Library/FAssetCommands.h"
#include "Reflection/Library/FPropertyText.h"
#include "Components/MComponentRegistry.h"
#include "Components/Data/Components.h"
#include "Assets/MAssetLoader.h"
#include "Meshes/Library/FMeshes.h"
#include "Scenes/Library/FScene.h"
#include "Prefabs/MPrefabLibrary.h"

// The command functions, which share the context
class FWorldCommandRunner final
{
public: // Functions
    explicit FWorldCommandRunner(MCommands& InCommands, const FWorldCommandContext& InContext)
        : Commands(InCommands), Context(InContext)
    {
    }

    /** True while the world may change */
    [[nodiscard]] bool CanEdit() const { return !Context.CanEdit || Context.CanEdit(); }

    /** The world */
    [[nodiscard]] MWorld& GetWorld() const { return Commands.GetTransactions().GetWorld(); }

    /** The undo history */
    [[nodiscard]] MTransactions& GetTransactions() const { return Commands.GetTransactions(); }

    /** The entity that --entity names, or the selection without it */
    [[nodiscard]] TResult<MEntity> GetEntity(const MCommandArguments& Arguments, FStringView Input = "entity") const
    {
        if (const FString* const Reference = Arguments.Find(Input))
        {
            return FWorldCommands::FindEntity(GetWorld(), *Reference);
        }
        const MEntity Selected = Context.GetSelection ? Context.GetSelection() : MEntity();
        if (!Selected.IsValid() || Selected.GetWorld() != &GetWorld())
        {
            return MakeError("Nothing is selected; name the entity with --{}.", Input);
        }
        return Selected;
    }

    /** Tells the tool about Entity */
    void Select(MEntity Entity) const
    {
        if (Context.Select)
        {
            Context.Select(Entity);
        }
    }

    /** entity.create */
    [[nodiscard]] TResult<FCommandResult> Create(const MCommandArguments& Arguments) const
    {
        FVector Location = Context.GetNewLocation ? Context.GetNewLocation() : FVector::Zero();
        if (const FString* const Text = Arguments.Find("location"))
        {
            FPropertyInfo LocationProperty;
            LocationProperty.Name = "location";
            LocationProperty.Kind = EPropertyKind::Vector;
            if (const TResult<void> Read = FPropertyText::ReadValue(LocationProperty, &Location, *Text); Read.IsError())
            {
                return Read.GetError();
            }
        }
        MEntity Parent;
        if (Arguments.Find("parent") != nullptr)
        {
            const TResult<MEntity> Found = GetEntity(Arguments, "parent");
            if (Found.IsError())
            {
                return Found.GetError();
            }
            Parent = *Found;
        }
        const FString* const Name = Arguments.Find("name");
        const MEntity Entity = GetWorld().CreateEntity(FWorldCommands::MakeUniqueName(GetWorld(), Name != nullptr && !Name->IsEmpty() ? FStringView(*Name) : FStringView("Entity")));
        GetTransactions().Created(Entity);
        Entity.SetId(FEntityId::New());
        Entity.Add<FTransformComponent>({.Local = {Location, FQuat::Identity(), FVector::One()}});
        Entity.SetParent(Parent);
        GetWorld().RefreshTransforms();
        Select(Entity);
        return FCommandResult{.Message = FString::Format("Created '{}'.", Entity.GetName()), .Entity = Entity};
    }

    /** mesh.addparts */
    [[nodiscard]] TResult<FCommandResult> AddParts(const MCommandArguments& Arguments) const
    {
        const TResult<MEntity> Found = GetEntity(Arguments);
        if (Found.IsError())
        {
            return Found.GetError();
        }
        const MEntity Owner = *Found;
        const FStaticMeshComponent* const Body = Owner.Find<FStaticMeshComponent>();
        if (Body == nullptr || !Body->Mesh.IsValid())
        {
            return MakeError("'{}' has no mesh to take parts from.", Owner.GetName());
        }
        if (!Body->Part.IsEmpty())
        {
            return MakeError("'{}' draws the part '{}'; run it on the entity that draws the mesh's body.", Owner.GetName(), Body->Part);
        }
        if (Context.Meshes == nullptr)
        {
            return MakeError("This tool cannot read meshes.");
        }
        // A copy, since adding components may move the stored one
        const FStaticMeshComponent Template = *Body;
        const TResult<TSharedPtr<const FMeshData>> Loaded = Context.Meshes->LoadMeshData(Template.Mesh);
        if (Loaded.IsError())
        {
            return Loaded.GetError();
        }
        const FMeshData& Data = **Loaded;
        if (Data.Parts.IsEmpty())
        {
            return MakeError("The mesh of '{}' has no parts: its moving pieces need nodes named PART_ in the art.", Owner.GetName());
        }

        // Parents come first, so the entity of the part each hangs from is made before it
        const TArray<FString> Names = FMeshes::GetPartNames(Data);
        TArray<MEntity> PartEntities;
        PartEntities.SetNum(Data.Parts.Num());
        int32 Added = 0;
        for (int32 Index = 0; Index < Data.Parts.Num(); ++Index)
        {
            const int32 ParentPart = FindParentPart(Data, Index);
            const MEntity Parent = ParentPart != IndexNone ? PartEntities[ParentPart] : Owner;
            PartEntities[Index] = FindPartChild(Parent, Names[Index]);
            if (PartEntities[Index].IsValid())
            {
                continue;
            }
            const FTransform Rest = FMeshes::GetNodeTransform(Data, Data.Parts[Index]);
            const FStringView Short = Names[Index].StartsWith("PART_", ECaseSensitivity::Insensitive) ? FStringView(Names[Index]).Mid(5) : FStringView(Names[Index]);
            const MEntity Entity = GetWorld().CreateEntity(FWorldCommands::MakeUniqueName(GetWorld(), Short));
            GetTransactions().Created(Entity);
            Entity.SetId(FEntityId::New());
            Entity.Add<FTransformComponent>({.Local = ParentPart != IndexNone ? Rest.GetRelativeTo(FMeshes::GetNodeTransform(Data, Data.Parts[ParentPart])) : Rest});
            FStaticMeshComponent Piece = Template;
            Piece.Part = Names[Index];
            Entity.Add<FStaticMeshComponent>(MoveTemp(Piece));
            Entity.SetParent(Parent);
            PartEntities[Index] = Entity;
            ++Added;
        }
        GetWorld().RefreshTransforms();
        Select(Owner);
        if (Added == 0)
        {
            return FCommandResult{.Message = FString::Format("'{}' has an entity for each of its {} parts already.", Owner.GetName(), Data.Parts.Num()), .Entity = Owner};
        }
        return FCommandResult{.Message = FString::Format("Added {} part entities under '{}'.", Added, Owner.GetName()), .Entity = Owner};
    }

    /** The part that part Index of Data hangs from: the nearest part above its node, or IndexNone for the body */
    [[nodiscard]] static int32 FindParentPart(const FMeshData& Data, int32 Index)
    {
        for (int32 Node = Data.Nodes[Data.Parts[Index]].Parent; Data.Nodes.IsValidIndex(Node); Node = Data.Nodes[Node].Parent)
        {
            if (const int32 Part = Data.Parts.Find(Node); Part != IndexNone)
            {
                return Part;
            }
        }
        return IndexNone;
    }

    /** The child of Parent that draws the part Name, or none */
    [[nodiscard]] static MEntity FindPartChild(MEntity Parent, FStringView Name)
    {
        for (const MEntity Child : Parent.GetChildren())
        {
            const FStaticMeshComponent* const Mesh = Child.Find<FStaticMeshComponent>();
            if (Mesh != nullptr && Mesh->Part.Equals(Name, ECaseSensitivity::Insensitive))
            {
                return Child;
            }
        }
        return MEntity();
    }

    /** entity.rename */
    [[nodiscard]] TResult<FCommandResult> Rename(const MCommandArguments& Arguments) const
    {
        const TResult<MEntity> Entity = GetEntity(Arguments);
        if (Entity.IsError())
        {
            return Entity.GetError();
        }
        const FString Old(Entity->GetName());
        GetTransactions().Modify(*Entity);
        Entity->Edit<FNameComponent>().Name = *Arguments.Find("name");
        return FCommandResult{.Message = FString::Format("Renamed '{}' to '{}'.", Old, Entity->GetName()), .Entity = *Entity};
    }

    /** entity.delete */
    [[nodiscard]] TResult<FCommandResult> Delete(const MCommandArguments& Arguments) const
    {
        const TResult<TArray<MEntity>> Found = GetEntities(Arguments);
        if (Found.IsError())
        {
            return Found.GetError();
        }
        TArray<MEntity> Entities = *Found;
        // An instance's entities come from its prefab, so they go only with the whole instance
        for (const MEntity Entity : Entities)
        {
            const FPrefabLinkComponent* const Link = Entity.Find<FPrefabLinkComponent>();
            if (Link != nullptr && !Link->Path.IsEmpty() && MPrefabLibrary::FindInstanceRoot(Entity).IsValid())
            {
                return MakeError("'{}' is part of the instance '{}': switch it off with entity.setActive, delete the whole instance, or unpack it first with prefab.unpack.", Entity.GetName(), MPrefabLibrary::FindInstanceRoot(Entity).GetName());
            }
        }
        for (const MEntity Entity : Entities)
        {
            GetTransactions().Modify(Entity);
        }
        const FString First(Entities[0].GetName());
        for (const MEntity Entity : Entities)
        {
            Entity.Destroy();
        }
        Select(MEntity());
        return FCommandResult{.Message = Entities.Num() == 1 ? FString::Format("Deleted '{}'.", First) : FString::Format("Deleted {} entities.", Entities.Num())};
    }

    /** entity.duplicate */
    [[nodiscard]] TResult<FCommandResult> Duplicate(const MCommandArguments& Arguments) const
    {
        // The named entity, or every selected one
        TArray<MEntity> Sources;
        if (Arguments.Find("entity") != nullptr)
        {
            const TResult<MEntity> Source = GetEntity(Arguments);
            if (Source.IsError())
            {
                return Source.GetError();
            }
            Sources.Add(*Source);
        }
        else
        {
            const TResult<TArray<MEntity>> Selected = GetEntities(Arguments);
            if (Selected.IsError())
            {
                return Selected.GetError();
            }
            Sources = *Selected;
        }
        TArray<MEntity> Copies;
        for (const MEntity Source : Sources)
        {
            const TResult<MEntity> Copy = DuplicateOne(Source);
            if (Copy.IsError())
            {
                return Copy.GetError();
            }
            Copies.Add(*Copy);
        }
        GetWorld().RefreshTransforms();
        if (Copies.Num() > 1 && Context.SelectMany)
        {
            Context.SelectMany(Copies);
        }
        else
        {
            Select(Copies.Last());
        }
        const FString Message = Copies.Num() == 1 ? FString::Format("Duplicated '{}' as '{}'.", Sources[0].GetName(), Copies[0].GetName()) : FString::Format("Duplicated {} entities.", Copies.Num());
        return FCommandResult{.Message = Message, .Entity = Copies.Last()};
    }

    /** A copy of Source beside it, recorded as made in the open transaction */
    [[nodiscard]] TResult<MEntity> DuplicateOne(MEntity Source) const
    {
        if (Source.Has<FGeneratedComponent>())
        {
            return MakeError("'{}' was made by a subsystem or tool, which makes it again; duplicate what made it instead.", Source.GetName());
        }
        // An instance's root makes a whole new instance with the same values; any other entity a copy of its parts
        const FString Name = FWorldCommands::MakeUniqueName(GetWorld(), Source.GetName());
        const MEntity Sources[] = {Source};
        const TResult<TArray<MEntity>> Made = FScene::CopyObjects(Sources, GetWorld(), *Context.Types, Context.Prefabs);
        if (Made.IsError())
        {
            return Made.GetError();
        }
        const MEntity Copy = (*Made)[0];
        for (const MEntity Member : Copy.Has<FPrefabLinkComponent>() ? MPrefabLibrary::GetInstanceEntities(Copy) : TArray<MEntity>{Copy})
        {
            GetTransactions().Created(Member);
        }
        Copy.Edit<FNameComponent>().Name = Name;
        Copy.SetParent(Source.GetParent());
        return Copy;
    }

    /** entity.list */
    [[nodiscard]] TResult<FCommandResult> List(const MCommandArguments&) const
    {
        // One line per entity: its name and number, its id, its components, then where it is
        TArray<FString> Lines;
        GetWorld().Each<FNameComponent>(
            [this, &Lines](MEntity Entity, const FNameComponent&)
            {
                TArray<FString> Components;
                for (const FComponentPart& Part : Context.Types->GetParts(Entity))
                {
                    if (Part.Type->Struct != &FReflection::GetStruct<FNameComponent>())
                    {
                        Components.Add(MComponentRegistry::GetDisplayName(Part));
                    }
                }
                FString Line = FString::Format("{} (#{}) \xC2\xB7 {} \xC2\xB7 {}", Entity.GetName(), Entity.GetNumber(), Entity.GetId().IsValid() ? Entity.GetId().ToString() : FString("no id"), Components.IsEmpty() ? FString("no components") : FString::Join(Components, ", "));
                if (Entity.GetParent().IsValid())
                {
                    Line = FString::Format("{} \xC2\xB7 under {}", Line, Entity.GetParent().GetName());
                }
                if (!Entity.GetFolder().IsEmpty())
                {
                    Line = FString::Format("{} \xC2\xB7 in {}", Line, Entity.GetFolder());
                }
                if (const FPrefabLinkComponent* const Link = Entity.Find<FPrefabLinkComponent>())
                {
                    Line = Link->Path.IsEmpty() ? FString::Format("{} \xC2\xB7 prefab instance", Line) : FString::Format("{} \xC2\xB7 in the instance {}", Line, MPrefabLibrary::FindInstanceRoot(Entity).GetName());
                }
                Lines.Add(Line);
            });
        Lines.Sort();
        return FCommandResult{.Message = Lines.IsEmpty() ? FString("The world has no entities.") : FString::Join(Lines, "\n")};
    }

    /** entity.show */
    [[nodiscard]] TResult<FCommandResult> Show(const MCommandArguments& Arguments) const
    {
        const TResult<MEntity> Entity = GetEntity(Arguments);
        if (Entity.IsError())
        {
            return Entity.GetError();
        }
        return FCommandResult{.Message = FScene::WriteObject(*Entity, *Context.Types, Context.Prefabs).TrimStartAndEnd(), .Entity = *Entity};
    }

    /** entity.references */
    [[nodiscard]] TResult<FCommandResult> References(const MCommandArguments& Arguments) const
    {
        const TResult<MEntity> Target = GetEntity(Arguments);
        if (Target.IsError())
        {
            return Target.GetError();
        }
        if (!Target->GetId().IsValid())
        {
            return FCommandResult{.Message = FString::Format("'{}' has no id, so nothing can point at it.", Target->GetName()), .Entity = *Target};
        }

        // Every other authored entity's components, as they would be saved; a child's parent is not a reference
        const FString IdText = Target->GetId().ToString();
        TArray<FString> Places;
        for (const MEntity Entity : GetWorld().GetAuthoredEntities())
        {
            if (Entity == *Target)
            {
                continue;
            }
            for (const FAssetCommands::FTextReference& Found : FAssetCommands::FindInText(FScene::WriteObject(Entity, *Context.Types), IdText))
            {
                if (!Found.Field.StartsWith("Object."))
                {
                    Places.Add(FString::Format("{} ({})", Entity.GetName(), Found.Field));
                }
            }
        }
        if (Places.IsEmpty())
        {
            return FCommandResult{.Message = FString::Format("Nothing points at '{}'.", Target->GetName()), .Entity = *Target};
        }
        return FCommandResult{.Message = FString::Format("'{}' is referenced by {}.", Target->GetName(), FString::Join(Places, ", ")), .Entity = *Target};
    }

    /** edit.copy */
    [[nodiscard]] TResult<FCommandResult> Copy(const MCommandArguments& Arguments)
    {
        const TResult<TArray<MEntity>> Entities = GetEntities(Arguments);
        if (Entities.IsError())
        {
            return Entities.GetError();
        }

        // Each entity and the entities under it, once each, as object text
        TArray<MEntity> Copied;
        for (const MEntity Root : *Entities)
        {
            AddWithChildren(Root, Copied);
        }
        // An instance is its root's object, which brings the rest of the instance; an entity copied without its instance's root is copied plain
        TArray<FString> Texts;
        for (const MEntity Entity : Copied)
        {
            if (!MPrefabLibrary::IsSavedAsObject(Entity) && Copied.Contains(MPrefabLibrary::FindInstanceRoot(Entity)))
            {
                continue;
            }
            if (!Entity.GetId().IsValid())
            {
                Entity.SetId(FEntityId::New());
            }
            Texts.Add(FScene::WriteObject(Entity, *Context.Types, Context.Prefabs));
        }
        const FString Text = FString::Format("{}\n{}", ClipboardHeader, FString::Join(Texts, ObjectSeparator));
        if (Context.SetClipboard)
        {
            Context.SetClipboard(Text);
        }
        Clipboard = Text;
        return FCommandResult{.Message = FString::Format("Copied {} {}.", Copied.Num(), Copied.Num() == 1 ? "entity" : "entities")};
    }

    /** edit.paste */
    [[nodiscard]] TResult<FCommandResult> Paste(const MCommandArguments& Arguments) const
    {
        const FString Text = Context.GetClipboard ? Context.GetClipboard() : Clipboard;
        if (!Text.StartsWith(ClipboardHeader))
        {
            return MakeError("The clipboard holds no entities: copy some with edit.copy first.");
        }
        TResult<MEntity> Parent = MEntity();
        if (Arguments.Find("parent") != nullptr)
        {
            Parent = GetEntity(Arguments, "parent");
            if (Parent.IsError())
            {
                return Parent.GetError();
            }
        }

        // New ids for every object and every instance's entities, also where the objects name each other, such as a child's parent
        const TArray<FString> Texts = FString(Text.View().Mid(ClipboardHeader.Len())).Split(ObjectSeparator, true);
        TResult<TArray<MEntity>> Made = FScene::ReadObjectsAsNew(GetWorld(), *Context.Types, Texts, Context.Prefabs);
        if (Made.IsError())
        {
            return Made.GetError();
        }

        // The pasted roots go under --parent, or stay beside the originals, with names of their own
        MEntity First;
        int32 Count = 0;
        for (const MEntity Entity : *Made)
        {
            for (const MEntity Member : Entity.Has<FPrefabLinkComponent>() ? MPrefabLibrary::GetInstanceEntities(Entity) : TArray<MEntity>{Entity})
            {
                GetTransactions().Created(Member);
                ++Count;
            }
            const bool bRoot = !Entity.GetParent().IsValid() || !Made->Contains(Entity.GetParent());
            if (!bRoot)
            {
                continue;
            }
            First = First.IsValid() ? First : Entity;
            const FString Base(Entity.GetName());
            Entity.Edit<FNameComponent>().Name.Clear();
            Entity.Edit<FNameComponent>().Name = FWorldCommands::MakeUniqueName(GetWorld(), Base);
            if (Parent->IsValid())
            {
                Entity.SetParent(*Parent);
                Entity.SetFolder("");
            }
        }
        GetWorld().RefreshTransforms();
        Select(First);
        return FCommandResult{.Message = FString::Format("Pasted {} {}.", Count, Count == 1 ? "entity" : "entities"), .Entity = First};
    }

    /** Adds Entity, then the entities under it, to List, each once */
    void AddWithChildren(MEntity Entity, TArray<MEntity>& List) const
    {
        if (List.Contains(Entity))
        {
            return;
        }
        List.Add(Entity);
        for (const MEntity Child : GetWorld().GetAuthoredEntities())
        {
            if (Child.GetParent() == Entity)
            {
                AddWithChildren(Child, List);
            }
        }
    }

    /** The first line of copied entities on the clipboard, and the line between two objects */
    static constexpr FStringView ClipboardHeader = "# Moon entities";
    static constexpr FStringView ObjectSeparator = "\n# ---\n";

    /** The clipboard when the context has none */
    mutable FString Clipboard;

    /** The entities that --entities names, or every selected entity without it */
    [[nodiscard]] TResult<TArray<MEntity>> GetEntities(const MCommandArguments& Arguments) const
    {
        TArray<MEntity> Entities;
        if (const FString* const List = Arguments.Find("entities"))
        {
            for (const FString& Reference : List->Split(",", true))
            {
                const TResult<MEntity> Found = FWorldCommands::FindEntity(GetWorld(), Reference.View().TrimStartAndEnd());
                if (Found.IsError())
                {
                    return Found.GetError();
                }
                Entities.AddUnique(*Found);
            }
            return Entities;
        }

        // Without a list, every selected entity of this world
        if (Context.GetSelectedEntities)
        {
            for (const MEntity Entity : Context.GetSelectedEntities())
            {
                if (Entity.IsValid() && Entity.GetWorld() == &GetWorld())
                {
                    Entities.AddUnique(Entity);
                }
            }
            if (!Entities.IsEmpty())
            {
                return Entities;
            }
        }
        const TResult<MEntity> Selected = GetEntity(Arguments, "entities");
        if (Selected.IsError())
        {
            return Selected.GetError();
        }
        Entities.Add(*Selected);
        return Entities;
    }

    /** entity.move */
    [[nodiscard]] TResult<FCommandResult> MoveToFolder(const MCommandArguments& Arguments) const
    {
        const TResult<TArray<MEntity>> Entities = GetEntities(Arguments);
        if (Entities.IsError())
        {
            return Entities.GetError();
        }
        const FString* const Folder = Arguments.Find("folder");
        const FString Target = Folder != nullptr ? Folder->TrimStartAndEnd() : FString();
        for (const MEntity Entity : *Entities)
        {
            GetTransactions().Modify(Entity);
            Entity.SetFolder(Target);
        }
        return FCommandResult{.Message = Target.IsEmpty() ? FString::Format("Took {} {} out of their folder.", Entities->Num(), Entities->Num() == 1 ? "entity" : "entities")
                                                          : FString::Format("Moved {} {} to {}.", Entities->Num(), Entities->Num() == 1 ? "entity" : "entities", Target),
            .Entity = (*Entities)[0]};
    }

    /** entity.setActive */
    [[nodiscard]] TResult<FCommandResult> SetActive(const MCommandArguments& Arguments) const
    {
        const TResult<MEntity> Entity = GetEntity(Arguments);
        if (Entity.IsError())
        {
            return Entity.GetError();
        }
        const FString& Value = *Arguments.Find("active");
        if (Value != "true" && Value != "false")
        {
            return MakeError("--active must be true or false.");
        }
        GetTransactions().Modify(*Entity);
        Entity->SetActive(Value == "true");
        return FCommandResult{.Message = FString::Format("Switched '{}' {}.", Entity->GetName(), Value == "true" ? "on" : "off"), .Entity = *Entity};
    }

    /** folder.rename */
    [[nodiscard]] TResult<FCommandResult> RenameFolder(const MCommandArguments& Arguments) const
    {
        const FString& Folder = *Arguments.Find("folder");
        const FString Name = Arguments.Find("name")->TrimStartAndEnd();
        if (Name.IsEmpty())
        {
            return MakeError("A folder needs a name.");
        }
        int32 Count = 0;
        GetWorld().Each<FEntityFolderComponent>(
            [&](MEntity Entity, const FEntityFolderComponent& Component)
            {
                if (Component.Folder == Folder)
                {
                    GetTransactions().Modify(Entity);
                    ++Count;
                }
            });
        if (Count == 0)
        {
            return MakeError("No entity is in the folder '{}'.", Folder);
        }
        GetWorld().Each<FEntityFolderComponent>(
            [&](MEntity Entity, const FEntityFolderComponent& Component)
            {
                if (Component.Folder == Folder)
                {
                    Entity.Edit<FEntityFolderComponent>().Folder = Name;
                }
            });
        return FCommandResult{.Message = FString::Format("Renamed the folder {} to {}.", Folder, Name)};
    }

    /** component.add and component.remove */
    [[nodiscard]] TResult<FCommandResult> AddOrRemove(const MCommandArguments& Arguments, bool bAdd) const
    {
        const TResult<MEntity> Entity = GetEntity(Arguments);
        if (Entity.IsError())
        {
            return Entity.GetError();
        }
        // A behavior can be added again; a part is removed by its key, such as Spinner-2
        const FString& Name = *Arguments.Find("component");
        const TOptional<FComponentPart> Part = Context.Types->FindPart(*Entity, Name);
        const FComponentType* const Type = Part.IsSet() ? Part->Type : Context.Types->FindPartType(Name);
        if (Type == nullptr)
        {
            return MakeError("No registered component is named '{}'.", Name);
        }
        if (bAdd && Part.IsSet() && !Type->bBehavior)
        {
            return MakeError("'{}' has a {} component already.", Entity->GetName(), Type->Struct->DisplayName);
        }
        if (!bAdd && !Part.IsSet())
        {
            return MakeError("'{}' has no {} component.", Entity->GetName(), Name);
        }
        if (!bAdd && Type->Struct == &FReflection::GetStruct<FNameComponent>())
        {
            return MakeError("Every entity keeps its name; rename it instead.");
        }
        if (Type->bSceneSettings)
        {
            return MakeError("{} belongs to the scene: change it in World Settings.", Type->Struct->DisplayName);
        }

        // An instance keeps the components its prefab gives it, so the prefab's changes still reach them
        if (const FPrefabLinkComponent* const Link = Entity->Find<FPrefabLinkComponent>(); !bAdd && Link != nullptr && Context.Prefabs != nullptr)
        {
            const MEntity Base = Context.Prefabs->FindPath(Link->Prefab, Link->Path);
            if (Base.IsValid() && Context.Types->FindPart(Base, Part->Key).IsSet())
            {
                return MakeError("{} comes from the prefab of '{}': remove it in the prefab, or unpack the instance first with prefab.unpack.", MComponentRegistry::GetDisplayName(*Part), Entity->GetName());
            }
        }
        GetTransactions().Modify(*Entity);
        if (bAdd)
        {
            Type->Add(*Entity);
        }
        else
        {
            MComponentRegistry::RemovePart(*Entity, *Part);
        }
        GetWorld().RefreshTransforms();
        const FString Message = bAdd ? FString::Format("Added {} to '{}'.", Type->Struct->DisplayName, Entity->GetName()) : FString::Format("Removed {} from '{}'.", MComponentRegistry::GetDisplayName(*Part), Entity->GetName());
        return FCommandResult{.Message = Message, .Entity = *Entity};
    }

    /** property.set and property.reset */
    [[nodiscard]] TResult<FCommandResult> SetOrReset(const MCommandArguments& Arguments, bool bSet) const
    {
        const TResult<MEntity> Entity = GetEntity(Arguments);
        if (Entity.IsError())
        {
            return Entity.GetError();
        }
        const FString& Path = *Arguments.Find("path");
        const TResult<FPropertyTarget> Target = FWorldCommands::FindProperty(*Context.Types, *Entity, Path);
        if (Target.IsError())
        {
            return Target.GetError();
        }
        const FPropertyInfo& Property = *Target->Property;
        if (!Property.bEditable)
        {
            return MakeError("{} cannot be edited.", Path);
        }
        void* const Value = Property.GetAddress(Target->Object);
        GetTransactions().Modify(*Entity);
        Entity->MarkChanged();
        if (!bSet)
        {
            if (Target->Owner == nullptr)
            {
                return MakeError("{} is an element of a list, which has no default; set it, or reset the whole list.", Path);
            }
            FReflection::ResetToDefault(*Target->Owner, Property, Target->Object);
            MComponentRegistry::Validate(*Entity);
            GetWorld().RefreshTransforms();
            return FCommandResult{.Message = FString::Format("Reset {} of '{}'.", Path, Entity->GetName()), .Entity = *Entity};
        }

        // A value that is not of the property's form, or outside its limits, leaves it as it was
        const bool bStruct = Property.Kind == EPropertyKind::Struct;
        const FString Old = bStruct ? FString() : FPropertyText::WriteValue(Property, Value);
        // An entity reference also takes an entity's name or number, which becomes its id
        FString Text = *Arguments.Find("value");
        if (Property.Kind == EPropertyKind::EntityRef && !Text.IsEmpty() && !FEntityId::Parse(Text.Replace("\"", "")).IsSet())
        {
            const TResult<MEntity> Named = FWorldCommands::FindEntity(GetWorld(), Text.Replace("\"", ""));
            if (Named.IsError())
            {
                return Named.GetError();
            }
            if (!Named->GetId().IsValid())
            {
                return MakeError("'{}' has no id, so nothing can point at it: it was made by the game while it plays.", Named->GetName());
            }
            Text = FString::Format("\"{}\"", Named->GetId().ToString());
        }
        const TResult<void> Read = FPropertyText::ReadValue(Property, Value, Text);
        if (Read.IsError() || !FWorldCommands::IsWithinLimits(Property, Value))
        {
            if (!bStruct)
            {
                (void)FPropertyText::ReadValue(Property, Value, Old);
            }
            if (Read.IsError())
            {
                return Read.GetError();
            }
            if (Property.ClampMin.IsSet() && Property.ClampMax.IsSet())
            {
                return MakeError("{} must be within {} and {}.", Path, Property.ClampMin.GetValue(), Property.ClampMax.GetValue());
            }
            if (Property.ClampMin.IsSet() || Property.ClampMax.IsSet())
            {
                return MakeError("{} must be {} {}.", Path, Property.ClampMin.IsSet() ? "at least" : "at most", Property.ClampMin.IsSet() ? Property.ClampMin.GetValue() : Property.ClampMax.GetValue());
            }
            return MakeError("{} must be a number.", Path);
        }
        MComponentRegistry::Validate(*Entity);
        GetWorld().RefreshTransforms();
        const FString New = bStruct ? FString(*Arguments.Find("value")) : FPropertyText::WriteValue(Property, Value);
        return FCommandResult{.Message = bStruct ? FString::Format("Set {} of '{}'.", Path, Entity->GetName()) : FString::Format("Set {} of '{}': {} \xE2\x86\x92 {}.", Path, Entity->GetName(), Old, New), .Entity = *Entity};
    }

private: // Variables
    /** The registry, which holds the transactions */
    MCommands& Commands;

    /** What the tool gives */
    FWorldCommandContext Context;
};

void FWorldCommands::Register(MCommands& Commands, const FWorldCommandContext& Context)
{
    ENGINE_CHECKF(Context.Types != nullptr, "The world's commands need the component types.");
    const TSharedPtr<FWorldCommandRunner> Runner = MakeShared<FWorldCommandRunner>(Commands, Context);
    const TFunction<bool()> CanEdit = [Runner]()
    {
        return Runner->CanEdit();
    };
    const FCommandInput Entity{.Name = "entity", .Type = "entity", .Description = "The entity: its name, or # and its number. Without it, the selection"};
    const FCommandInput Path{.Name = "path", .Type = "FString", .bRequired = true, .Description = "The component, then the property, such as Sprite.Tint or Transform.Local.Location"};
    const FCommandInput Component{.Name = "component", .Type = "FString", .bRequired = true, .Description = "The component's name, such as Sprite, or its type, such as FSpriteComponent"};

    Commands.Register({
        .Id = "entity.create",
        .Title = "Create Entity",
        .Category = "Entity",
        .Description = "Adds an entity with a transform to the world.",
        .Shortcut = "Ctrl Shift N",
        .Inputs = {
            {.Name = "name", .Type = "FString", .Description = "Its name; a number follows when another entity has it. Without it, \"Entity\""},
            {.Name = "parent", .Type = "entity", .Description = "The entity it goes under"},
            {.Name = "location", .Type = "FVector", .Description = "Where it goes, such as [0, 120, 0]. Without it, the middle of the view"},
        },
        .bUndoable = true,
        .CanRun = CanEdit,
        .Run = [Runner](const MCommandArguments& Arguments)
        {
            return Runner->Create(Arguments);
        },
    });
    Commands.Register({
        .Id = "entity.rename",
        .Title = "Rename Entity",
        .Category = "Entity",
        .Description = "Changes the name. The entity, and every reference to it, stay the same.",
        .Inputs = {Entity, {.Name = "name", .Type = "FString", .bRequired = true}},
        .bUndoable = true,
        .CanRun = CanEdit,
        .Run = [Runner](const MCommandArguments& Arguments)
        {
            return Runner->Rename(Arguments);
        },
    });
    Commands.Register({
        .Id = "entity.delete",
        .Title = "Delete Entities",
        .Category = "Entity",
        .Description = "Removes entities and their children.",
        .Shortcut = "Del",
        .Inputs = {{.Name = "entities", .Type = "TArray<entity>", .Description = "The entities, separated by commas. Without it, the selection"}},
        .bUndoable = true,
        .bDestructive = true,
        .CanRun = CanEdit,
        .Run = [Runner](const MCommandArguments& Arguments)
        {
            return Runner->Delete(Arguments);
        },
    });
    Commands.Register({
        .Id = "entity.duplicate",
        .Title = "Duplicate Entity",
        .Category = "Entity",
        .Description = "Adds a copy of an entity and its registered components, under the same parent; without --entity, a copy of each selected entity.",
        .Shortcut = "Ctrl D",
        .Inputs = {Entity},
        .bUndoable = true,
        .CanRun = CanEdit,
        .Run = [Runner](const MCommandArguments& Arguments)
        {
            return Runner->Duplicate(Arguments);
        },
    });
    const FCommandInput Entities{.Name = "entities", .Type = "names", .Description = "Names or numbers, separated by commas; left out, the selection"};
    Commands.Register({
        .Id = "entity.list",
        .Title = "List Entities",
        .Category = "Entity",
        .Description = "Lists the world's entities: name and number, id, components, parent, folder.",
        .Run = [Runner](const MCommandArguments& Arguments)
        {
            return Runner->List(Arguments);
        },
    });
    Commands.Register({
        .Id = "entity.show",
        .Title = "Show Entity",
        .Category = "Entity",
        .Description = "Shows an entity as its object file would hold it.",
        .Inputs = {Entity},
        .Run = [Runner](const MCommandArguments& Arguments)
        {
            return Runner->Show(Arguments);
        },
    });
    Commands.Register({
        .Id = "entity.references",
        .Title = "Show References",
        .Category = "Entity",
        .Description = "Lists the entities whose components point at an entity.",
        .Shortcut = "Alt Shift R",
        .Inputs = {Entity},
        .Run = [Runner](const MCommandArguments& Arguments)
        {
            return Runner->References(Arguments);
        },
    });
    Commands.Register({
        .Id = "edit.copy",
        .Title = "Copy",
        .Category = "Edit",
        .Description = "Puts entities and their children on the clipboard, as the text of their objects.",
        .Shortcut = "Ctrl C",
        .Inputs = {Entities},
        .Run = [Runner](const MCommandArguments& Arguments)
        {
            return Runner->Copy(Arguments);
        },
    });
    Commands.Register({
        .Id = "edit.paste",
        .Title = "Paste",
        .Category = "Edit",
        .Description = "Makes the copied entities again, with new ids, beside the originals or under --parent.",
        .Shortcut = "Ctrl V",
        .Inputs = {{.Name = "parent", .Type = "entity", .Description = "The entity to paste under"}},
        .bUndoable = true,
        .CanRun = CanEdit,
        .Run = [Runner](const MCommandArguments& Arguments)
        {
            return Runner->Paste(Arguments);
        },
    });
    Commands.Register({
        .Id = "entity.move",
        .Title = "Move to Folder",
        .Category = "Entity",
        .Description = "Puts entities in an Outliner folder. Folders only organise the Outliner; they have no transform and are not part of the game.",
        .Inputs = {{.Name = "entities", .Type = "TArray<entity>", .Description = "The entities, separated by commas. Without it, the selection"},
            {.Name = "folder", .Type = "FString", .Description = "The folder, such as Enemies. Without it, the entities leave their folder"}},
        .bUndoable = true,
        .CanRun = CanEdit,
        .Run = [Runner](const MCommandArguments& Arguments)
        {
            return Runner->MoveToFolder(Arguments);
        },
    });
    Commands.Register({
        .Id = "entity.setActive",
        .Title = "Set Active",
        .Category = "Entity",
        .Description = "Switches an entity on or off. An entity that is off is not drawn, nor are its children, and their behaviors do not run.",
        .Inputs = {Entity, {.Name = "active", .Type = "bool", .bRequired = true}},
        .bUndoable = true,
        .CanRun = CanEdit,
        .Run = [Runner](const MCommandArguments& Arguments)
        {
            return Runner->SetActive(Arguments);
        },
    });
    Commands.Register({
        .Id = "folder.rename",
        .Title = "Rename Folder",
        .Category = "Entity",
        .Description = "Renames an Outliner folder, for every entity in it.",
        .Inputs = {{.Name = "folder", .Type = "FString", .bRequired = true}, {.Name = "name", .Type = "FString", .bRequired = true}},
        .bUndoable = true,
        .CanRun = CanEdit,
        .Run = [Runner](const MCommandArguments& Arguments)
        {
            return Runner->RenameFolder(Arguments);
        },
    });
    Commands.Register({
        .Id = "component.add",
        .Title = "Add Component",
        .Category = "Component",
        .Description = "Gives an entity a registered component, with its default values.",
        .Inputs = {Entity, Component},
        .bUndoable = true,
        .CanRun = CanEdit,
        .Run = [Runner](const MCommandArguments& Arguments)
        {
            return Runner->AddOrRemove(Arguments, true);
        },
    });
    Commands.Register({
        .Id = "component.remove",
        .Title = "Remove Component",
        .Category = "Component",
        .Description = "Takes a component away from an entity. Every entity keeps its name.",
        .Inputs = {Entity, Component},
        .bUndoable = true,
        .bDestructive = true,
        .CanRun = CanEdit,
        .Run = [Runner](const MCommandArguments& Arguments)
        {
            return Runner->AddOrRemove(Arguments, false);
        },
    });
    Commands.Register({
        .Id = "mesh.addparts",
        .Title = "Add Part Entities",
        .Category = "Entity",
        .Description = "Gives an entity that draws a mesh one child per part of the mesh (its PART_ pieces), each at the part's rest place and drawing only that part, so it can move on its own. Parts that have an entity already are skipped.",
        .Inputs = {Entity},
        .bUndoable = true,
        .CanRun = CanEdit,
        .Run = [Runner](const MCommandArguments& Arguments)
        {
            return Runner->AddParts(Arguments);
        },
    });
    Commands.Register({
        .Id = "property.set",
        .Title = "Set Property",
        .Category = "Property",
        .Description = "Writes one reflected property that can be edited. The value's form and the ClampMin and ClampMax limits are checked first.",
        .Inputs = {Entity, Path, {.Name = "value", .Type = "reflected value", .bRequired = true, .Description = "As saved files write it, such as 1.5, [0, 120, 0], \"#FF8000FF\" or \"Text\""}},
        .bUndoable = true,
        .CanRun = CanEdit,
        .Run = [Runner](const MCommandArguments& Arguments)
        {
            return Runner->SetOrReset(Arguments, true);
        },
    });
    Commands.Register({
        .Id = "property.reset",
        .Title = "Reset to Default",
        .Category = "Property",
        .Description = "Sets a property back to its type's default value.",
        .Inputs = {Entity, Path},
        .bUndoable = true,
        .CanRun = CanEdit,
        .Run = [Runner](const MCommandArguments& Arguments)
        {
            return Runner->SetOrReset(Arguments, false);
        },
    });
}

void FWorldCommands::Unregister(MCommands& Commands)
{
    for (const FStringView Id : {"entity.create", "entity.rename", "entity.delete", "entity.duplicate", "entity.move", "entity.setActive", "entity.list", "entity.show", "entity.references", "edit.copy", "edit.paste", "folder.rename", "component.add", "component.remove", "property.set", "property.reset", "mesh.addparts"})
    {
        Commands.Unregister(Id);
    }
}

TResult<MEntity> FWorldCommands::FindEntity(MWorld& World, FStringView Reference)
{
    if (Reference.StartsWith("#"))
    {
        const TOptional<int64> Number = FString(Reference.Mid(1)).ToInt64();
        const MEntity Entity = Number.IsSet() && Number.GetValue() >= 0 && Number.GetValue() <= UINT32_MAX ? World.GetEntity(static_cast<uint32>(Number.GetValue())) : MEntity();
        if (!Entity.IsValid())
        {
            return MakeError("No entity has the number {}.", Reference);
        }
        return Entity;
    }
    const MEntity Entity = World.Find(Reference);
    if (!Entity.IsValid())
    {
        return MakeError("No entity is named '{}'.", Reference);
    }
    return Entity;
}

FString FWorldCommands::GetReference(MEntity Entity)
{
    if (!Entity.IsValid())
    {
        return FString();
    }
    return Entity.GetWorld()->Find(Entity.GetName()) == Entity ? FString(Entity.GetName()) : FString::Format("#{}", Entity.GetNumber());
}

TResult<FPropertyTarget> FWorldCommands::FindProperty(const MComponentRegistry& Types, MEntity Entity, FStringView Path)
{
    const TArray<FString> Names = FString(Path).Split(".");
    if (Names.Num() < 2)
    {
        return MakeError("'{}' must name a component and a property, such as Sprite.Tint.", Path);
    }
    const TOptional<FComponentPart> Part = Types.FindPart(Entity, Names[0]);
    if (!Part.IsSet())
    {
        return Types.FindPartType(Names[0]) == nullptr ? MakeError("No registered component is named '{}'.", Names[0]) : MakeError("'{}' has no {} component.", Entity.GetName(), Names[0]);
    }

    // Each name after the component is a property, with an element's index in brackets for a list; all but the last hold structs
    FPropertyTarget Target{.Component = Part->Type, .Owner = Part->Type->Struct, .Object = Part->Object};
    for (int32 Index = 1; Index < Names.Num(); ++Index)
    {
        FStringView Name = Names[Index].View();
        TOptional<int32> Element;
        if (const int32 Bracket = Name.FindChar('['); Bracket != IndexNone && Name.EndsWith("]"))
        {
            const TOptional<int64> Number = Name.Mid(Bracket + 1, Name.Len() - Bracket - 2).ToInt64();
            if (!Number.IsSet() || Number.GetValue() < 0)
            {
                return MakeError("'{}' must give an element's number in brackets, such as Meshes[0].", Name);
            }
            Element = static_cast<int32>(Number.GetValue());
            Name = Name.Left(Bracket);
        }
        Target.Property = nullptr;
        for (const FPropertyInfo& Property : Target.Owner->Properties)
        {
            Target.Property = Property.Name == Name ? &Property : Target.Property;
        }
        if (Target.Property == nullptr)
        {
            return MakeError("{} has no property named '{}'.", Target.Owner->DisplayName, Name);
        }
        if (Element.IsSet())
        {
            const FListInfo* const List = Target.Property->List;
            void* const Value = Target.Property->GetAddress(Target.Object);
            if (List == nullptr)
            {
                return MakeError("{} is not a list, so it has no elements.", Name);
            }
            if (Element.GetValue() >= List->GetNum(Value))
            {
                return MakeError("{} has {} elements, so it has no element {}.", Name, List->GetNum(Value), Element.GetValue());
            }
            Target.Property = &List->Element;
            Target.Object = List->GetElement(Value, Element.GetValue());
            Target.Owner = nullptr;
        }
        if (Index + 1 < Names.Num())
        {
            if (Target.Property->Kind != EPropertyKind::Struct)
            {
                return MakeError("{} holds no properties of its own.", Name);
            }
            Target.Object = Target.Property->GetAddress(Target.Object);
            Target.Owner = Target.Property->Struct;
        }
    }
    return Target;
}

FString FWorldCommands::MakeUniqueName(MWorld& World, FStringView Base)
{
    if (!World.Find(Base).IsValid())
    {
        return FString(Base);
    }

    // A number at the end of the name counts on from there
    int32 Digits = 0;
    while (Digits < Base.Len() && FChar::IsDigit(Base[Base.Len() - 1 - Digits]))
    {
        ++Digits;
    }
    FStringView Stem = Base;
    int32 Number = 2;
    if (Digits > 0 && Digits < Base.Len() && Base[Base.Len() - 1 - Digits] == ' ')
    {
        Number = static_cast<int32>(Base.Right(Digits).ToInt64().Get(1)) + 1;
        Stem = Base.Left(Base.Len() - Digits - 1);
    }
    for (;; ++Number)
    {
        const FString Name = FString::Format("{} {}", Stem, Number);
        if (!World.Find(Name).IsValid())
        {
            return Name;
        }
    }
}

bool FWorldCommands::IsWithinLimits(const FPropertyInfo& Property, const void* Value)
{
    const float Min = Property.ClampMin.Get(-3.0e38f);
    const float Max = Property.ClampMax.Get(3.0e38f);
    const auto IsWithin = [Min, Max](const float* Values, int32 Count)
    {
        for (int32 Index = 0; Index < Count; ++Index)
        {
            if (!(Values[Index] >= Min && Values[Index] <= Max))
            {
                return false;
            }
        }
        return true;
    };
    switch (Property.Kind)
    {
    case EPropertyKind::Int32:
    {
        const float Number = static_cast<float>(*static_cast<const int32*>(Value));
        return IsWithin(&Number, 1);
    }
    case EPropertyKind::Float:
        return IsWithin(static_cast<const float*>(Value), 1);
    case EPropertyKind::Vector2:
        return IsWithin(&static_cast<const FVector2*>(Value)->X, 2);
    case EPropertyKind::Vector:
        return IsWithin(&static_cast<const FVector*>(Value)->X, 3);
    default:
        return true;
    }
}
