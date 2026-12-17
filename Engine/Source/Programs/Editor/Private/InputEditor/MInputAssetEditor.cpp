#include "InputEditor/MInputAssetEditor.h"

#include "Application/MApplication.h"
#include "AssetEditors/UI/SAssetFields.h"
#include "Assets/MAssetRegistry.h"
#include "InputEditor/Library/FInputEditor.h"
#include "InputEditor/UI/SInputEditor.h"
#include "MEditor.h"
#include "Properties/PropertiesTypes.h"
#include "Reflection/Library/FReflection.h"

MInputAssetEditor::MInputAssetEditor(MEditor& InEditor, FAssetId Asset)
    : Editor(InEditor)
{
    FInputEditor::Open(Data, Editor, Asset);
}

void MInputAssetEditor::Read()
{
    FInputEditor::Read(Data, Editor);
}

TResult<FString> MInputAssetEditor::Save()
{
    const FAssetEntry* const Entry = Editor.GetApplication().GetSubsystem<MAssetRegistry>().FindAsset(Data.Asset);
    const FString Name = Entry != nullptr ? MAssetRegistry::GetDisplayName(*Entry) : FString("Input");
    return FInputEditor::Save(Data, Editor, FString::Format("Change {}", Name));
}

void MInputAssetEditor::DrawView(FVector2 Size)
{
    SInputEditor(Editor, Data).Draw(Size);
}

void MInputAssetEditor::DrawFields(SAssetFields& Fields)
{
    // The options of what is chosen in the lists, each part on its own
    if (FInputContextDesc* const Chosen = FInputEditor::FindContext(Data))
    {
        Data.bChanged |= Fields.Draw("Context", FReflection::GetStruct<FInputContextDesc>(), Chosen, FPropertyGridContext());
    }
    if (FInputActionDesc* const Chosen = FInputEditor::FindAction(Data))
    {
        Data.bChanged |= Fields.Draw("Action", FReflection::GetStruct<FInputActionDesc>(), Chosen, FPropertyGridContext());
    }
    if (FInputBinding* const Chosen = FInputEditor::FindKey(Data))
    {
        FPropertyGridContext Context;
        Context.HiddenProperty = "Input";
        Data.bChanged |= Fields.Draw("Key", FReflection::GetStruct<FInputBinding>(), Chosen, MoveTemp(Context));
    }
}
