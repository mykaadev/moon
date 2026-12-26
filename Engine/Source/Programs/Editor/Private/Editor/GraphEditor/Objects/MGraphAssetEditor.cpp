#include "Editor/GraphEditor/Objects/MGraphAssetEditor.h"

#include "Core/Reflection/Libraries/LReflectionLibrary.h"
#include "Editor/Common/Libraries/LEditorFieldsLibrary.h"
#include "Editor/GraphEditor/Libraries/LGraphEditorLibrary.h"
#include "Editor/GraphEditor/Widgets/WGraphEditorWidget.h"
#include "Editor/Objects/MEditor.h"
#include "EditorFramework/AssetEditors/Widgets/WAssetFieldsWidget.h"
#include "EditorFramework/Properties/Types/PropertiesTypes.h"

MGraphAssetEditor::MGraphAssetEditor(MEditor& InEditor, FAssetId Asset)
    : Editor(InEditor)
{
    Data.Asset = Asset;
    LGraphEditorLibrary::Read(Data, Editor);
    LGraphEditorLibrary::MakePanes(Data, Editor);
}

void MGraphAssetEditor::Read()
{
    LGraphEditorLibrary::Read(Data, Editor);
}

TResult<FString> MGraphAssetEditor::Save()
{
    return LGraphEditorLibrary::Save(Data, Editor);
}

TResult<void> MGraphAssetEditor::Select(FStringView Name)
{
    return LGraphEditorLibrary::Select(Data, Name);
}

void MGraphAssetEditor::DrawView(FVector2 Size)
{
    WGraphEditorWidget(Editor, Data).Draw(Size);
}

void MGraphAssetEditor::DrawFields(WAssetFieldsWidget& Fields)
{
    if (!Data.Problem.IsEmpty())
    {
        return;
    }
    const MGraph Graph = LGraphEditorLibrary::GetGraph(Data);
    FPropertyGridContext Context = LEditorFieldsLibrary::MakeContext(Editor);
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
        Data.bChanged |= Fields.Draw("Node", LReflectionLibrary::GetStruct<FGraphNode>(), &Graph.GetNode(Node), Context);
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
