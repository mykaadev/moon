#include "Editor/InputEditor/Objects/MInputAssetEditor.h"

#include "Core/Reflection/Libraries/LReflectionLibrary.h"
#include "Editor/InputEditor/Libraries/LInputEditorLibrary.h"
#include "Editor/InputEditor/Widgets/WInputEditorWidget.h"
#include "Editor/Objects/MEditor.h"
#include "EditorFramework/AssetEditors/Widgets/WAssetFieldsWidget.h"
#include "EditorFramework/Properties/Types/PropertiesTypes.h"

MInputAssetEditor::MInputAssetEditor(MEditor& InEditor, FAssetId Asset)
    : Editor(InEditor)
{
    LInputEditorLibrary::Open(Data, Editor, Asset);
}

void MInputAssetEditor::Read()
{
    LInputEditorLibrary::Read(Data, Editor);
}

TResult<FString> MInputAssetEditor::Save()
{
    return LInputEditorLibrary::Save(Data, Editor, "");
}

void MInputAssetEditor::DrawView(FVector2 Size)
{
    WInputEditorWidget(Editor, Data).Draw(Size);
}

void MInputAssetEditor::DrawFields(WAssetFieldsWidget& Fields)
{
    // The options of what is chosen in the lists, each part on its own
    if (FInputContextDesc* const Chosen = LInputEditorLibrary::FindContext(Data))
    {
        Data.bChanged |= Fields.Draw("Context", LReflectionLibrary::GetStruct<FInputContextDesc>(), Chosen, FPropertyGridContext());
    }
    if (FInputActionDesc* const Chosen = LInputEditorLibrary::FindAction(Data))
    {
        Data.bChanged |= Fields.Draw("Action", LReflectionLibrary::GetStruct<FInputActionDesc>(), Chosen, FPropertyGridContext());
    }
    if (FInputBinding* const Chosen = LInputEditorLibrary::FindKey(Data))
    {
        FPropertyGridContext Context;
        Context.HiddenProperties = {"Input"};
        Data.bChanged |= Fields.Draw("Key", LReflectionLibrary::GetStruct<FInputBinding>(), Chosen, MoveTemp(Context));
    }
}
