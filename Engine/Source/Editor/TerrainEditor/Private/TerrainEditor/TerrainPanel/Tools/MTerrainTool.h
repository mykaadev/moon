#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Style/Types/FUIIcon.h"
#include "EditorFramework/Panels/Tools/MEditorTool.h"
#include "TerrainEditor/TerrainPanel/Types/FTerrainPanelData.h"

// The Terrain panel: makes a terrain, sculpts and paints it in the viewport, and puts pieces such as roads on it
class MTerrainTool final : public MEditorTool
{
public: // Functions
    /** The tool's id, and that of its panel */
    static constexpr FName ToolId = FName("Scene.Terrain");

    /** The mode that the panel belongs to */
    static constexpr FName ModeId = FName("Terrain");

    /** The panel of InEditor, with its commands */
    explicit MTerrainTool(class IEditorContext& InEditor);

    void Update() override;
    bool HandleViewInput(const FToolViewInput& Input) override;
    void AddViewShapes(TArray<struct FDebugShape>& Out) const override;
    bool FindBounds(FEntity Entity, FVector& OutMin, FVector& OutMax) const override;

private: // Functions
    /** Draws the panel */
    void Draw();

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

    /** The terrain whose surfaces show: the selected one, or the only one; invalid for neither */
    [[nodiscard]] FEntity FindPainted() const;

    /** What people read for surface Index of Layers */
    [[nodiscard]] static FString GetSurfaceName(const TArray<struct FMaterialLayer>& Layers, int32 Index);

    /** Registers terrain.create, terrain.add, terrain.sculpt, terrain.brush and terrain.stroke */
    void RegisterCommands();

    /** Registers terrain.create and terrain.add */
    void RegisterPieceCommands();

    /** Makes a flat terrain with a few plain surfaces, as Arguments say */
    TResult<FCommandResult> CreateTerrain(const class FCommandArguments& Arguments);

    /** Puts a piece on a terrain, or has the next click do it, as Arguments say */
    TResult<FCommandResult> AddPiece(const class FCommandArguments& Arguments);

    /** Sets the brush to what Arguments say */
    TResult<FCommandResult> SetBrush(const class FCommandArguments& Arguments);

    /** Makes one stroke with the brush, as Arguments say */
    TResult<FCommandResult> MakeStroke(const class FCommandArguments& Arguments);

private: // Variables
    /** The editor */
    class IEditorContext& Editor;

    /** The brush and the stroke going on */
    FTerrainPanelData Data;
};
