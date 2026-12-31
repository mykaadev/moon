#pragma once

#include "Core/CoreMinimal.h"
#include "EditorFramework/Panels/Types/FToolViewInput.h"
#include "TilesEditor/TilesPanel/Types/FTilesPanelData.h"

// Paints the tiles of layers, with the mouse in the viewport and for the commands
class LTilePaintingLibrary final
{
public: // Functions
    LTilePaintingLibrary() = delete;

    /** Works the tool with the mouse; true keeps the left button from selecting */
    static bool HandleInput(FTilesPanelData& Data, class IEditorContext& Editor, const FToolViewInput& Input);

    /** Adds the lines around the cells that the tool works on, in Accent, or in Warning where it empties them */
    static void AddShapes(const FTilesPanelData& Data, FColor Accent, FColor Warning, TArray<struct FDebugShape>& Out);

    /** True while the left button works on tiles */
    [[nodiscard]] static bool IsOn(const IEditorContext& Editor);

    /** Gives the left button to Tiles mode, or back */
    static void SetOn(IEditorContext& Editor, bool bOn);

    /** The layer that is worked on: the selected one, or the only one; invalid for neither */
    [[nodiscard]] static FEntity FindLayer(IEditorContext& Editor);

    /** The set of the layer Entity; null when it has none */
    [[nodiscard]] static const struct FTileSet* FindSet(IEditorContext& Editor, FEntity Entity);

    /** The texture of Set, once it is loaded */
    [[nodiscard]] static TSharedPtr<class ATextureAsset> FindTexture(IEditorContext& Editor, const FTileSet& Set);

    /** How many tiles a row of the picture of the layer Entity has; 0 while it is not loaded */
    [[nodiscard]] static int32 GetColumns(IEditorContext& Editor, FEntity Entity);

    /** The cell of the layer Entity under the mouse */
    [[nodiscard]] static TOptional<FTileCell> FindCell(FEntity Entity, const FToolViewInput& Input);

    /** Runs Change on the layer Entity as one step to undo that is called Title */
    static void Change(IEditorContext& Editor, FEntity Entity, FStringView Title, const TFunction<void(struct CTileLayerComponent&)>& Change);

    /** Puts Stamp along the line of cells between From and To. It is laid out from Start, so that its tiles fit together along a whole stroke */
    static void PaintLine(CTileLayerComponent& Layer, const FTileStamp& Stamp, FTileCell Start, FTileCell From, FTileCell To);

    /** Fills the box between From and To with Stamp, laid out from its bottom left */
    static void PaintBox(CTileLayerComponent& Layer, const FTileStamp& Stamp, FTileCell From, FTileCell To);

    /** Fills the cells that hang together with Start and are alike; empty ones only as far as the layer goes. How many it filled */
    static int32 Fill(CTileLayerComponent& Layer, const FTileStamp& Stamp, FTileCell Start);

    /** The tiles of Layer in the box between From and To */
    [[nodiscard]] static FTileStamp Pick(const CTileLayerComponent& Layer, FTileCell From, FTileCell To);

    /** A stamp that empties cells */
    [[nodiscard]] static FTileStamp GetEraser() { return FTileStamp(1, 1); }

private: // Functions
    /** Turns and mirrors the stamp with the keys, while the mouse is over the picture */
    static void HandleKeys(FTilesPanelData& Data);
};
