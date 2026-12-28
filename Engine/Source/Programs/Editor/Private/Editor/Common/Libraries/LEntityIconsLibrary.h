#pragma once

#include "Core/CoreMinimal.h"
#include "EditorFramework/EditorRegistries/Types/FEntityKindDesc.h"

// The type, icon and color that say what an entity is, in every list of the editor
class LEntityIconsLibrary final
{
public: // Functions
    LEntityIconsLibrary() = delete;

    /** What Entity is: a placed prefab, else what its components say in the registry of kinds */
    [[nodiscard]] static const FEntityKindDesc& GetKind(class IEditorContext& Editor, FEntity Entity);

    /** The name of what Entity is, as the Outliner's Type column and its filters show it */
    [[nodiscard]] static FStringView GetName(class IEditorContext& Editor, FEntity Entity) { return GetKind(Editor, Entity).Name; }

    /** The icon of Entity */
    [[nodiscard]] static FUIIcon GetIcon(class IEditorContext& Editor, FEntity Entity) { return GetKind(Editor, Entity).Icon; }

    /** The color of Entity; it stays the same while the entity is selected */
    [[nodiscard]] static FColor GetColor(class IEditorContext& Editor, FEntity Entity);

    /** The name of every kind once, in the order menus list them */
    [[nodiscard]] static TArray<FStringView> GetNames(class IEditorContext& Editor);

    /** Whether Entity is the root of a placed prefab instance */
    [[nodiscard]] static bool IsPrefabInstance(FEntity Entity);
};
