#pragma once

#include "AnimationEditor/AnimationGraphEditor/Types/FAnimationGraphPaneData.h"
#include "Core/CoreMinimal.h"
#include "EditorFramework/Graphs/Objects/MGraphPane.h"

// The panel beside an animation graph: the character, its values, the arrows out of its state, and the sequences to drag in
class MAnimationGraphPane final : public MGraphPane
{
public: // Functions
    /** The panel of the graph Asset in InEditor */
    MAnimationGraphPane(class IEditorContext& InEditor, FAssetId Asset);

    void Read(const MGraph& Graph) override;

    void Choose(const TArray<FString>& Ids) override;

    void Update(FGraphPicture& Picture, FStringView Level) override;

    void Draw(FVector2 Size) override;

    void Render(class MRenderer& Renderer) override;

    [[nodiscard]] FStringView GetDropType() const override { return SequenceDrag; }

    [[nodiscard]] TResult<FString> Drop(const MGraph& Graph, FStringView Payload, FStringView Level) override;

    /** The type of drag that carries the name of a sequence */
    static constexpr FStringView SequenceDrag = "AnimationSequence";

private: // Variables
    /** The editor */
    IEditorContext& Editor;

    /** The state, which the library writes */
    FAnimationGraphPaneData Data;
};
