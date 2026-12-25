#include "AnimationGraphEditor/Library/FAnimationGraphPane.h"
#include "AnimationGraphEditor/MAnimationGraphPane.h"
#include "Application/MApplication.h"
#include "Components/Library/FEntityProperties.h"
#include "EditorContext/MEditorContext.h"
#include "EditorRegistries/MAssetEditors.h"
#include "EditorRegistries/MEditorTools.h"
#include "EditorRegistries/MGraphPanes.h"
#include "EditorRegistries/MPropertyOptions.h"
#include "Library/FAnimationAssets.h"
#include "MAnimationTool.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"
#include "SetEditor/Library/FSetEditor.h"
#include "SetEditor/MAnimationSetEditor.h"

// The windows of animation assets, and Animators in the viewport
class MAnimationEditorModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        FAssetEditorDesc Set;
        Set.Type = "AnimationSet";
        Set.Create = [](MEditorContext& Editor, FAssetId Asset) -> TUniquePtr<MAssetEditor>
        {
            return MakeUnique<MAnimationSetEditor>(Editor, Asset);
        };
        Set.GetPlaced = &FAnimationAssets::GetPlaced;
        Set.Describe = &FAnimationAssets::Describe;
        Registries.GetRegistry<MAssetEditors>().Register(MoveTemp(Set));

        // Its window is the one of all graphs, with a panel for the character
        FAssetEditorDesc Graph;
        Graph.Type = "AnimationGraph";
        Graph.GetPlaced = &FAnimationAssets::GetPlacedGraph;
        Graph.Describe = &FAnimationAssets::DescribeGraph;
        Registries.GetRegistry<MAssetEditors>().Register(MoveTemp(Graph));
        FGraphPaneDesc Pane;
        Pane.Id = "AnimationGraph.Preview";
        Pane.Kind = "AnimationGraph";
        Pane.Title = "Preview";
        Pane.Create = [](MEditorContext& Editor, FAssetId Asset) -> TUniquePtr<MGraphPane>
        {
            return MakeUnique<MAnimationGraphPane>(Editor, Asset);
        };
        Pane.Check = &FAnimationGraphPane::Check;
        Registries.GetRegistry<MGraphPanes>().Register(MoveTemp(Pane));

        FEditorToolDesc Tool;
        Tool.Id = MAnimationTool::ToolId;
        Tool.Create = [](MEditorContext& Editor) -> TUniquePtr<MEditorTool>
        {
            return MakeUnique<MAnimationTool>(Editor);
        };
        Registries.GetRegistry<MEditorTools>().Register(MoveTemp(Tool));

        MPropertyOptions& Options = Registries.GetRegistry<MPropertyOptions>();
        const auto AddOptions = [&Options](FName Name, auto GetChoices)
        {
            FPropertyOptionsDesc Desc;
            Desc.Name = Name;
            Desc.GetChoices = MoveTemp(GetChoices);
            Options.Register(MoveTemp(Desc));
        };
        AddOptions("AnimatorSequences", &FAnimationAssets::GetSequences);
        AddOptions("AnimationLayers", &FAnimationAssets::GetLayers);
        AddOptions("AnimationSetClips", &FSetEditor::GetClips);
        AddOptions("AnimationGraphSequences", &FAnimationGraphPane::GetSequences);
        AddOptions("AnimationGraphLayers", &FAnimationGraphPane::GetLayers);
        AddOptions("AnimationGraphFollows", [](MEditorContext& Editor, const FPropertyRowView&) -> TOptional<TArray<FString>>
        {
            return FEntityProperties::GetPaths(Editor.GetApplication().GetComponentTypes(), true);
        });
        AddOptions("AnimationGraphResults", [](MEditorContext&, const FPropertyRowView& Row) { return FAnimationGraphPane::GetResults(Row); });
        AddOptions("AnimationGraphBones", &FAnimationGraphPane::GetBones);
        const auto AddValues = [&AddOptions](FName Name, const TArray<EValueKind>& Kinds)
        {
            AddOptions(Name, [Kinds](MEditorContext&, const FPropertyRowView& Row) { return FAnimationGraphPane::GetValues(Row, Kinds); });
        };
        AddValues("AnimationGraphNumbers", {EValueKind::Number});
        AddValues("AnimationGraphDirections", {EValueKind::Direction});
        AddValues("AnimationGraphPlaces", {EValueKind::Place});
        AddValues("AnimationGraphShares", {EValueKind::Flag, EValueKind::Number});
        AddValues("AnimationGraphSpaces", {EValueKind::Number, EValueKind::Direction});
    }
};

IMPLEMENT_MODULE(MAnimationEditorModule)
