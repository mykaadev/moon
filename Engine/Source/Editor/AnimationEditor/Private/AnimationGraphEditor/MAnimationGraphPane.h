#pragma once

#include "AnimationGraphEditor/Data/FAnimationGraphPaneData.h"
#include "CoreMinimal.h"
#include "Graphs/MGraphPane.h"

// The panel beside an animation graph: the character, its values, the arrows out of its state, and the sequences to drag in
class MAnimationGraphPane final : public MGraphPane
{
public: // Functions
    /** The panel of the graph Asset in InEditor */
    MAnimationGraphPane(class MEditorContext& InEditor, FAssetId Asset);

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
    MEditorContext& Editor;

    /** The state, which the library writes */
    FAnimationGraphPaneData Data;
};
