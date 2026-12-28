#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "EditorFramework/AssetEditors/Objects/MAssetEditor.h"

// An editor whose asset is one text file. It reads the file, saves changes for undo, tells what is wrong with the file, and offers a
// copy of an asset that cannot change. A type adds what its text says and how that looks
class MFileAssetEditor : public MAssetEditor
{
public: // Functions
    /** Reads the file again, which drops a change that is not saved */
    void Read() override;

    [[nodiscard]] bool HasChange() const override;

    [[nodiscard]] TResult<FString> Save() override;

    void DrawView(FVector2 Size) final;

    void DrawFields(class WAssetFieldsWidget& Fields) final;

protected: // Functions
    /** Edits InFile, which the type keeps with its own state, for an asset of type InType. The type calls Read once it is made itself */
    MFileAssetEditor(class IEditorContext& InEditor, struct FOpenAssetFile& InFile, FAssetId InAsset, FName InType);

    /** Takes in Text, what the file says without its head; an error says what is wrong with it */
    [[nodiscard]] virtual TResult<void> ReadText(const FString& Text) = 0;

    /** The text with all changes; Before is what the file says now, such as to keep its comment */
    [[nodiscard]] virtual TResult<FString> WriteText(const FString& Before) = 0;

    /** Draws the asset, Size pixels big. Only a file that can be read gets here */
    virtual void DrawFile(FVector2 Size) = 0;

    /** Draws the fields beside it. Only a file that can be read gets here */
    virtual void DrawFileFields(WAssetFieldsWidget& Fields) = 0;

private: // Functions
    /** Draws the line over an asset that cannot change, with the button that copies it */
    void DrawReadOnlyBar();

private: // Variables
    /** The editor it is in */
    IEditorContext& Context;

    /** The file, in the state of the type */
    FOpenAssetFile& File;

    /** The asset */
    FAssetId Asset;

    /** The type that the asset must have */
    FName Type;

    /** When the message that this asset stays as it is may come again, by the editor's clock */
    double NextWarning = 0.0;
};
