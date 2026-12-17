#pragma once

#include "CoreMinimal.h"
#include "InputEditor/Data/FInputEditorData.h"
#include "Menus/Library/FMenus.h"

// The input editor's library: the contexts, actions and keys of one .input file. A key is picked by pressing it, and
// an action lights up while its key is down, so both work without running the game. Every change is saved at once, as one
// step that undo takes back; a game reads the file when it starts
//
//     FInputEditor::Open(Data, Editor, PlayInput);
//     FInputEditor::Select(Data, EInputList::Actions, 0);
//     FInputEditor::StartWaiting(Data, FInputEditor::GetKeys(Data).Num());   // the next key pressed is a new one
class FInputEditor final
{
public: // Functions
    FInputEditor() = delete;

    /** Opens the .input asset Asset and chooses its first action; an invalid id closes the one that is open */
    static void Open(FInputEditorData& Data, class MEditor& Editor, FAssetId Asset);

    /** Reads the file again, and keeps what is chosen while it is still there */
    static void Read(FInputEditorData& Data, class MEditor& Editor);

    /** Writes the change Title into the file, for undo to take back; the text to show. A change the file cannot hold is
     *  dropped, with why */
    [[nodiscard]] static TResult<FString> Save(FInputEditorData& Data, class MEditor& Editor, FStringView Title);

    /** Reads the devices for a frame, and gives the key that waits the input that was pressed; the text to show */
    [[nodiscard]] static TResult<FString> BeginFrame(FInputEditorData& Data, class MEditor& Editor);

    /** Ends what BeginFrame began, once the view is drawn */
    static void EndFrame(FInputEditorData& Data);

    /** The rows of the contexts */
    [[nodiscard]] static TArray<FInputRowView> GetContexts(const FInputEditorData& Data);

    /** The rows of the chosen context's actions */
    [[nodiscard]] static TArray<FInputRowView> GetActions(const FInputEditorData& Data);

    /** The rows of the chosen action's keys, with the new one while it waits */
    [[nodiscard]] static TArray<FInputRowView> GetKeys(const FInputEditorData& Data);

    /** Chooses the row Index of List */
    static void Select(FInputEditorData& Data, EInputList List, int32 Index);

    /** The chosen context, or null */
    [[nodiscard]] static FInputContextDesc* FindContext(FInputEditorData& Data);

    /** The chosen context, or null */
    [[nodiscard]] static const FInputContextDesc* FindContext(const FInputEditorData& Data);

    /** The chosen action, or null */
    [[nodiscard]] static FInputActionDesc* FindAction(FInputEditorData& Data);

    /** The chosen action, or null */
    [[nodiscard]] static const FInputActionDesc* FindAction(const FInputEditorData& Data);

    /** The chosen key, or null */
    [[nodiscard]] static FInputBinding* FindKey(FInputEditorData& Data);

    /** Starts naming the chosen row of List, or a new one */
    static void StartNaming(FInputEditorData& Data, EInputList List, bool bNew);

    /** True in the first frame the name's field shows, which then takes the keyboard */
    [[nodiscard]] static bool TakeNameFocus(FInputEditorData& Data);

    /** Ends the naming, and when bSubmitted gives the row the name or makes it; a new action then waits for its key. The
     *  text to show */
    [[nodiscard]] static TResult<FString> EndNaming(FInputEditorData& Data, class MEditor& Editor, bool bSubmitted);

    /** Has the key Index of the chosen action take the input that is pressed next, the number of keys for a new one */
    static void StartWaiting(FInputEditorData& Data, int32 Index);

    /** Gives the key Index of the chosen action the input Source, the number of keys for a new one; the text to show */
    [[nodiscard]] static TResult<FString> Bind(FInputEditorData& Data, class MEditor& Editor, int32 Index, FInputSource Source);

    /** Deletes the chosen row of List; the text to show */
    [[nodiscard]] static TResult<FString> Delete(FInputEditorData& Data, class MEditor& Editor, EInputList List);

    /** What the keys of an action of Type can drive, such as Right, Left, Up and Down; none when there is only one way */
    [[nodiscard]] static TArrayView<const FStringView> GetDirections(EInputValueType Type);

    /** Has Key drive the way Direction of GetDirections */
    static void SetDirection(FInputBinding& Key, int32 Direction);

    /** The menu of a row of List */
    [[nodiscard]] static TArray<FMenuItem> BuildRowMenu(EInputList List);

    /** The menu of every input there is, for those that cannot be pressed, such as the mouse's motion */
    [[nodiscard]] static TArray<FMenuItem> BuildInputMenu();

    /** Runs Item, an item of one of the menus, on the chosen row of List; the text to show */
    [[nodiscard]] static TResult<FString> RunMenuItem(
        FInputEditorData& Data, class MEditor& Editor, EInputList List, const FMenuItem& Item);

    /** The name of Source for people, such as "Left Stick" */
    [[nodiscard]] static FString GetLabel(FInputSource Source);

private:
    /** Gives every context's action of the chosen one's name its type, as a file holds one type for each name */
    static void ShareType(FInputEditorData& Data);

    /** Hands the file's actions to the devices, with only the chosen context on */
    static void StartTrying(FInputEditorData& Data);

    /** Text as a name for a context or an action: its words joined, such as OpenDoor for "open door". Fails when a name
     *  cannot hold it */
    [[nodiscard]] static TResult<FString> MakeName(FStringView Text);

    /** The way Key drives an action of Type, as a place in GetDirections; IndexNone when it has none */
    [[nodiscard]] static int32 GetDirection(const FInputBinding& Key, EInputValueType Type);

    /** The first way that no key of the last round drives, so that up, left, down and right follow each other */
    [[nodiscard]] static int32 GetNextDirection(const FInputActionDesc& Action);
};
