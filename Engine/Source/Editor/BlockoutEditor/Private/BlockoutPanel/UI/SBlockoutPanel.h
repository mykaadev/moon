#pragma once

#include "BlockoutPanel/Data/FBlockoutPanelData.h"
#include "CoreMinimal.h"
#include "Panels/MEditorTool.h"

// The Blockout panel: draws shapes in the viewport, and changes the parts of blockout meshes
class SBlockoutPanel final : public MEditorTool
{
public: // Functions
    /** The tool's id, and that of its panel */
    static constexpr FName ToolId = FName("Scene.Blockout");

    /** The mode that the panel belongs to */
    static constexpr FName ModeId = FName("Blockout");

    /** The panel of InEditor, with its commands */
    explicit SBlockoutPanel(class MEditorContext& InEditor);

    void Update() override;
    bool HandleViewInput(const FToolViewInput& Input) override;
    void AddViewShapes(TArray<struct FDebugShape>& Out) const override;

private: // Functions
    /** Draws the panel */
    void Draw();

    /** Draws the forms, what becomes of them, and their values */
    void DrawForms();

    /** Draws what works on the selected mesh and its parts */
    void DrawParts();

    /** What the mouse does now, for people */
    [[nodiscard]] FStringView GetHint() const;

    /** Has the left button do Action from now on, and forgets the shape being drawn */
    void SetAction(EBlockoutAction Action);

    /** Draws the form that Struct describes from now on */
    void SetForm(const struct FKindType& Type);

    /** The faces that a button works on: the selected ones, or all of the selected mesh */
    [[nodiscard]] TArray<int32> GetFaces(MEntity Entity) const;

    /** Registers the commands blockout.* */
    void RegisterCommands();

    /** Registers those that work on the faces of a mesh */
    void RegisterFaceCommands();

    /** Registers a command that changes faces of a blockout mesh; Change gets its solid, the faces and the arguments */
    void RegisterFaceCommand(FStringView Id, FStringView Title, FStringView Description, TOptional<FCommandInput> Input,
        TFunction<TResult<void>(struct FBlockoutMeshComponent& Mesh, const TArray<int32>& Faces, const class MCommandArguments& Arguments)> Change);

    /** Has the left button draw what Arguments name */
    TResult<FCommandResult> StartDrawing(const class MCommandArguments& Arguments);

    /** Adds a shape as Arguments say */
    TResult<FCommandResult> AddShape(const class MCommandArguments& Arguments);

    /** Joins the selected meshes, or cuts the others out of the first, as Arguments say */
    TResult<FCommandResult> CombineMeshes(const class MCommandArguments& Arguments);

private: // Variables
    /** The editor */
    class MEditorContext& Editor;

    /** What is drawn and selected */
    FBlockoutPanelData Data;
};
