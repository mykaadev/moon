#include "Editor/SpriteEditor/Objects/MSpriteAssetEditor.h"

#include "Core/Reflection/Libraries/LReflectionLibrary.h"
#include "Editor/Objects/MEditor.h"
#include "Editor/SpriteEditor/Libraries/LSpriteEditorLibrary.h"
#include "Editor/SpriteEditor/Widgets/WSpriteEditorWidget.h"
#include "Editor/Thumbnails/Tools/MAssetThumbnailsTool.h"
#include "EditorFramework/AssetEditors/Types/AssetEditorsTypes.h"
#include "EditorFramework/AssetEditors/Widgets/WAssetFieldsWidget.h"
#include "EditorFramework/Properties/Types/PropertiesTypes.h"
#include "Rendering/Assets/ATextureAsset.h"

MSpriteAssetEditor::MSpriteAssetEditor(MEditor& InEditor, FAssetId Asset)
    : Editor(InEditor)
{
    Data.Asset = Asset;
    LSpriteEditorLibrary::Read(Data, Editor);

    // A picture that was cut into equal pieces before starts with their size
    if (!Data.Sheet.Pieces.IsEmpty())
    {
        Data.Grid.CellSize = Data.Sheet.Pieces[0].Size;
    }
}

void MSpriteAssetEditor::Read()
{
    // A drag goes on, such as one whose press ended a field and so saved the file
    if (Data.Drag != ESpriteDrag::None)
    {
        Data.bReadWaits = true;
        return;
    }
    LSpriteEditorLibrary::Read(Data, Editor);
}

TResult<FString> MSpriteAssetEditor::Save()
{
    return LSpriteEditorLibrary::Save(Data, Editor);
}

void MSpriteAssetEditor::AddFacts(TArray<FAssetFactSectionView>& Sections) const
{
    FAssetFactSectionView& Image = Sections.Emplace("Image");
    if (const TSharedPtr<ATextureAsset> Picture = Editor.GetTool<MAssetThumbnailsTool>().FindPicture(Data.Asset); Picture.IsValid())
    {
        const FVector2 Size = Picture->GetSize();
        Image.AddFact("Size", FString::Format("{} \xC3\x97 {}", static_cast<int32>(Size.X), static_cast<int32>(Size.Y)));
    }
}

void MSpriteAssetEditor::DrawView(FVector2 Size)
{
    WSpriteEditorWidget(Editor, Data).Draw(Size);
    if (Data.bReadWaits && Data.Drag == ESpriteDrag::None && !Data.bChanged)
    {
        Read();
    }
}

void MSpriteAssetEditor::DrawFields(WAssetFieldsWidget& Fields)
{
    Data.bChanged |= Fields.Draw("Sprites", LReflectionLibrary::GetStruct<FSpriteSheet>(), &Data.Sheet, FPropertyGridContext());
    if (Data.Cut == static_cast<int32>(ESpriteCut::Grid))
    {
        Data.bFindCells |= Fields.Draw("Grid", LReflectionLibrary::GetStruct<FSpriteGrid>(), &Data.Grid, FPropertyGridContext());
    }
    if (FSpritePiece* const Chosen = LSpriteEditorLibrary::FindChosen(Data))
    {
        Data.bChanged |= Fields.Draw("Chosen Piece", LReflectionLibrary::GetStruct<FSpritePiece>(), Chosen, FPropertyGridContext());
        WSpriteEditorWidget(Editor, Data).DrawPivots();
    }
}
