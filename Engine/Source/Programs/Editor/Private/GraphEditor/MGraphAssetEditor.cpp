#include "GraphEditor/MGraphAssetEditor.h"

#include "AssetEditors/UI/SAssetFields.h"
#include "Common/Library/FEditorFields.h"
#include "GraphEditor/Library/FGraphEditor.h"
#include "GraphEditor/UI/SGraphEditor.h"
#include "MEditor.h"
#include "Properties/PropertiesTypes.h"
#include "Reflection/Library/FReflection.h"

MGraphAssetEditor::MGraphAssetEditor(MEditor& InEditor, FAssetId Asset)
    : Editor(InEditor)
{
    Data.Asset = Asset;
    FGraphEditor::Read(Data, Editor);
    FGraphEditor::MakePanes(Data, Editor);
}

void MGraphAssetEditor::Read()
{
    FGraphEditor::Read(Data, Editor);
}

TResult<FString> MGraphAssetEditor::Save()
{
    return FGraphEditor::Save(Data, Editor);
}

TResult<void> MGraphAssetEditor::Select(FStringView Name)
{
    return FGraphEditor::Select(Data, Name);
}

void MGraphAssetEditor::DrawView(FVector2 Size)
{
    SGraphEditor(Editor, Data).Draw(Size);
}

void MGraphAssetEditor::DrawFields(SAssetFields& Fields)
{
    if (!Data.Problem.IsEmpty())
    {
        return;
    }
    const MGraph Graph = FGraphEditor::GetGraph(Data);
    FPropertyGridContext Context = FEditorFields::MakeContext(Editor);
    Context.WholeStruct = Data.Kind->Struct;
    Context.Whole = Data.Values.Get();
    const TResult<FGraphPart> Part = Data.Shown.IsEmpty() ? MakeError("Nothing is chosen.") : Graph.FindPart(Data.Shown);
    const FStructInfo& Struct = Part.IsOk() ? *Part->Struct : *Data.Kind->Struct;
    const bool bFields = Struct.Properties.ContainsByPredicate([](const FPropertyInfo& Property)
    {
        return Property.bVisible;
    });
    if (bFields && (Part.IsOk() || Data.Shown.IsEmpty()))
    {
        Data.bChanged |= Fields.Draw(Part.IsOk() ? FStringView(Struct.DisplayName) : FStringView("Graph"), Struct, Part.IsOk() ? Part->Object : Data.Values.Get(), Context);
    }
    if (const int32 Node = Graph.FindNode(Data.Shown); Node != IndexNone)
    {
        Data.bChanged |= Fields.Draw("Node", FReflection::GetStruct<FGraphNode>(), &Graph.GetNode(Node), Context);
    }
    if (!Data.bChanged)
    {
        Data.Shown = Data.View.Chosen.IsEmpty() ? FString() : Data.View.Chosen.Last();
    }
}

void MGraphAssetEditor::Render(MRenderer& Renderer)
{
    for (const FGraphEditorPane& Each : Data.Panes)
    {
        Each.Pane->Render(Renderer);
    }
}
