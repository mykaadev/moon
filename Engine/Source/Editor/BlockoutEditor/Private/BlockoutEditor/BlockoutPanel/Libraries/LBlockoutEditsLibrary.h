#pragma once

#include "BlockoutEditor/BlockoutPanel/Types/FBlockoutPanelData.h"
#include "Core/CoreMinimal.h"
#include "EditorFramework/Panels/Types/FToolViewInput.h"

// Makes blockout meshes and changes their parts, each as one step to undo
class LBlockoutEditsLibrary final
{
public: // Functions
    LBlockoutEditsLibrary() = delete;

    /** Selects, drags and slices parts with the mouse. True when the mouse belongs to them */
    [[nodiscard]] static bool HandleInput(FBlockoutPanelData& Data, class IEditorContext& Editor, const FToolViewInput& Input, bool bPressed);

    /** Forgets selected parts that are no more, such as after an undo, and those of another mesh than the selected one */
    static void UpdateSelection(FBlockoutPanelData& Data, const class IEditorContext& Editor);

    /** Makes the drawn shape what Data.Result says */
    static void Finish(const FBlockoutPanelData& Data, class IEditorContext& Editor);

    /** Makes an entity called Name with Solid at Place, of Material, and selects it */
    static TResult<FEntity> Add(class IEditorContext& Editor, FStringView Name, const FBlockoutSolid& Solid, const FTransform& Place, FAssetId Material);

    /** Works Solid, which is in the world, into the blockout mesh Entity as How says. False when that changes nothing. An
     * entity of which nothing is left is deleted */
    static bool Combine(class IEditorContext& Editor, FEntity Entity, const FBlockoutSolid& Solid, FAssetId Material, EBlockoutCombine How);

    /** Every active blockout mesh whose box touches that of Solid, which is in the world */
    [[nodiscard]] static TArray<FEntity> GatherTouched(class IEditorContext& Editor, const FBlockoutSolid& Solid);

    /** Runs Change on the blockout mesh of Entity as one step to undo with the name Title */
    static void Change(class IEditorContext& Editor, FEntity Entity, FStringView Title,
        const TFunction<void(struct CBlockoutMeshComponent&)>& Change);

    /** Entity or the nearest above it that has a blockout mesh; invalid for none */
    [[nodiscard]] static FEntity FindMesh(FEntity Entity);

    /** The selected entity, when it has a blockout mesh */
    [[nodiscard]] static FEntity FindSelected(const class IEditorContext& Editor);

    /** The face of Entity's blockout mesh under the mouse, its place in the space of the entity */
    [[nodiscard]] static TOptional<FBlockoutHit> FindFace(FEntity Entity, const FToolViewInput& Input);

    /** Adds what Blockout mode shows in the viewport */
    static void AddShapes(const FBlockoutPanelData& Data, FColor Color, FColor CutColor, TArray<struct FDebugShape>& Out);

private: // Functions
    /** The parts under the mouse of the kind that is worked on */
    [[nodiscard]] static FBlockoutParts FindParts(const FBlockoutPanelData& Data, const FToolViewInput& Input);

    /** Finds where Slice would cut */
    static void FindSlice(FBlockoutPanelData& Data, const FToolViewInput& Input);

    /** Takes hold of the selected parts */
    static void BeginDrag(FBlockoutPanelData& Data, const FToolViewInput& Input);

    /** Moves the held parts to the mouse */
    static void UpdateDrag(FBlockoutPanelData& Data, class IEditorContext& Editor, const FToolViewInput& Input);

    /** Lets go of the parts; bCancel puts them back */
    static void EndDrag(FBlockoutPanelData& Data, class IEditorContext& Editor, bool bCancel);

    /** The points of Parts, once each */
    [[nodiscard]] static TArray<int32> GetPoints(const FBlockoutSolid& Solid, const FBlockoutParts& Parts);

    /** Adds Parts to Selected, or takes them out when they are all in it */
    static void Toggle(FBlockoutParts& Selected, const FBlockoutParts& Parts);
};
