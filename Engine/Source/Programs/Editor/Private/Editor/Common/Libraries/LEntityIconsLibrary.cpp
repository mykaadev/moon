#include "Editor/Common/Libraries/LEntityIconsLibrary.h"

#include "Application/Objects/MApplication.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "EditorFramework/EditorContext/Interfaces/IEditorContext.h"
#include "EditorFramework/EditorRegistries/Registries/MEntityKindRegistry.h"
#include "UI/Libraries/LUILibrary.h"
#include "World/Components/CPrefabLinkComponent.h"
#include "World/Objects/MWorld.h"

/** What a placed prefab is, whatever its components are */
static const FEntityKindDesc& GetPrefabKind()
{
    static const FEntityKindDesc Prefab = []
    {
        FEntityKindDesc Desc;
        Desc.Name = "Prefab";
        Desc.Icon = EUIIcon::Layers;
        Desc.Color = &FUIColors::Code;
        return Desc;
    }();
    return Prefab;
}

/** What an entity is that no kind knows */
static const FEntityKindDesc& GetPlainKind()
{
    static const FEntityKindDesc Plain = []
    {
        FEntityKindDesc Desc;
        Desc.Name = "Entity";
        return Desc;
    }();
    return Plain;
}

/** The kinds that modules registered */
static const MEntityKindRegistry& GetKinds(IEditorContext& Editor)
{
    return Editor.GetApplication().GetRegistries().GetRegistry<MEntityKindRegistry>();
}

const FEntityKindDesc& LEntityIconsLibrary::GetKind(IEditorContext& Editor, FEntity Entity)
{
    if (IsPrefabInstance(Entity))
    {
        return GetPrefabKind();
    }
    const FEntityKindDesc* const Kind = GetKinds(Editor).FindKind(Entity);
    return Kind != nullptr ? *Kind : GetPlainKind();
}

FColor LEntityIconsLibrary::GetColor(IEditorContext& Editor, FEntity Entity)
{
    return LUILibrary::GetStyle().Colors.*GetKind(Editor, Entity).Color;
}

TArray<FStringView> LEntityIconsLibrary::GetNames(IEditorContext& Editor)
{
    TArray<FStringView> Names = {GetPrefabKind().Name};
    for (const FEntityKindDesc* const Kind : GetKinds(Editor).GetSorted())
    {
        Names.AddUnique(Kind->Name);
    }
    Names.AddUnique(GetPlainKind().Name);
    return Names;
}

bool LEntityIconsLibrary::IsPrefabInstance(FEntity Entity)
{
    const CPrefabLinkComponent* const Link = Entity.FindComponent<CPrefabLinkComponent>();
    return Link != nullptr && Link->Path.IsEmpty();
}
