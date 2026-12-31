#include "Editor/InputEditor/Objects/MInputAssetEditor.h"

#include "Core/Reflection/Libraries/LReflectionLibrary.h"
#include "Editor/InputEditor/Libraries/LInputEditorLibrary.h"
#include "Editor/InputEditor/Widgets/WInputEditorWidget.h"
#include "Editor/Objects/MEditor.h"
#include "EditorFramework/AssetEditors/Widgets/WAssetFieldsWidget.h"
#include "EditorFramework/Properties/Types/PropertiesTypes.h"
#include "Input/Types/FInputAssetTypes.h"

MInputAssetEditor::MInputAssetEditor(MEditor& InEditor, FAssetId Asset)
    : MFileAssetEditor(InEditor, Data, Asset, FInputAssetTypes::InputActions), Editor(InEditor)
{
    Read();
}

TResult<void> MInputAssetEditor::ReadText(const FString& Text)
{
    return LInputEditorLibrary::Read(Data, Text);
}

TResult<FString> MInputAssetEditor::WriteText(const FString& Before)
{
    return LInputEditorLibrary::Write(Data, Before);
}

void MInputAssetEditor::DrawFile(FVector2 Size)
{
    WInputEditorWidget(Editor, Data).Draw(Size);
}

void MInputAssetEditor::DrawFileFields(WAssetFieldsWidget& Fields)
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
