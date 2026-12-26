#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Style/Types/FUIIcon.h"
#include "TerrainEditor/TerrainPanel/Types/FTerrainPanelData.h"

// Draws the panel of MTerrainTool
class WTerrainPanelWidget final
{
public: // Functions
    /** Draws for MTerrainTool, which holds what this refers to */
    WTerrainPanelWidget(class IEditorContext& InEditor, FTerrainPanelData& InData, class MTerrainTool& InTool);

    /** Draws the panel */
    void Draw();

private: // Functions
    /** Draws the name of the chosen tool and what it does, under its button */
    static void DrawChosen(FStringView Name, FStringView Description);

    /** The lines of the icon of Kind, and what it does */
    [[nodiscard]] static FUIIcon GetIcon(ETerrainBrush Kind);

    [[nodiscard]] static FStringView GetDescription(ETerrainBrush Kind);

    /** Draws the fields and the button that make a new terrain */
    void DrawNew();

    /** Draws the fields of the brush, whose kind is one of Kinds */
    void DrawBrush(TArrayView<const ETerrainBrush> Kinds);

    /** Draws the buttons of the pieces, and the modifiers of the terrain in their order */
    void DrawPieces();

    /** Draws Entities, modifiers or volumes in the order they work: a switch for each, and buttons that move them */
    void DrawOrder(FStringView Id, const TArray<FEntity>& Entities);

    /** Moves Index of Entities by Step in the order they work, as one step to undo */
    void MoveInOrder(const TArray<FEntity>& Entities, int32 Index, int32 Step);

    /** Adds a surface to Terrain, as one step to undo */
    void AddSurface(FEntity Terrain);

    /** Draws the surfaces that Paint can use */
    void DrawSurfaces();

    /** What people read for surface Index of Layers */
    [[nodiscard]] static FString GetSurfaceName(const TArray<struct FMaterialLayer>& Layers, int32 Index);

private: // Variables
    /** The editor */
    class IEditorContext& Editor;

    /** The brush and the stroke going on */
    FTerrainPanelData& Data;

    /** The tool, which does what the panel asks */
    class MTerrainTool& Tool;
};
