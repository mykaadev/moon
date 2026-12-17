#include "InputEditor/Library/FInputEditor.h"

#include "Application/MApplication.h"
#include "Assets/MAssetRegistry.h"
#include "FileSystem/Library/FFileSystem.h"
#include "Input/FInputAssetTypes.h"
#include "Input/Library/FInputActionFile.h"
#include "MEditor.h"
#include "Platform/MWindow.h"
#include "Reflection/Library/FReflection.h"
#include "Strings/Library/FChar.h"
#include "Transactions/Library/FFileEdits.h"
#include "UI/Widgets/SUI.h"
#include "ViewportPanel/Library/FViewportNavigation.h"

// How long an action stays lit after it fired, in seconds, so a press of one frame is seen
static constexpr float GlowSeconds = 0.25f;

// How far a new stick or trigger moves before it counts
static constexpr float NewDeadZone = 0.15f;

// What a key can drive, for an action with two axes and with one
static constexpr FStringView Directions2D[] = {"Up", "Left", "Down", "Right"};
static constexpr FStringView Directions1D[] = {"+", "\xE2\x88\x92"};

// The name that a row shows until its input is pressed
static constexpr FStringView WaitingText = "Press a key\xE2\x80\xA6";

void FInputEditor::Open(FInputEditorData& Data, MEditor& Editor, FAssetId Asset)
{
    Data = FInputEditorData();
    Data.Asset = Asset;
    if (Asset.IsValid())
    {
        Read(Data, Editor);
    }
}

void FInputEditor::Read(FInputEditorData& Data, MEditor& Editor)
{
    Data.bChanged = false;
    const TResult<FString> Text =
        Editor.GetApplication().GetSubsystem<MAssetRegistry>().LoadText(Data.Asset, FInputAssetTypes::InputActions);
    const TResult<FInputActionSet> Set = Text.IsOk() ? FInputActionFile::Parse(*Text, "The file") : TResult<FInputActionSet>(Text.GetError());
    Data.Problem = Set.IsOk() ? FString() : Set.GetError().Message;
    Data.Set = Set.IsOk() ? *Set : FInputActionSet();
    Data.Comment = Text.IsOk() ? FInputActionFile::ReadComment(*Text) : FString();

    // What was chosen stays so; what is gone gives way to the first
    if (FindContext(Data) == nullptr)
    {
        Data.Context = Data.Set.Contexts.IsEmpty() ? FString() : Data.Set.Contexts[0].Name;
    }
    const FInputContextDesc* const Context = FindContext(Data);
    if (FindAction(Data) == nullptr)
    {
        Data.Action = Context == nullptr || Context->Actions.IsEmpty() ? FString() : Context->Actions[0].Name;
        Data.Key = IndexNone;
    }
    if (FindKey(Data) == nullptr)
    {
        Data.Key = IndexNone;
    }
    StartTrying(Data);
}

TResult<FString> FInputEditor::Save(FInputEditorData& Data, MEditor& Editor, FStringView Title)
{
    Data.bChanged = false;
    ShareType(Data);
    const FAssetEntry* const Entry = Editor.GetApplication().GetSubsystem<MAssetRegistry>().FindAsset(Data.Asset);
    if (Entry == nullptr)
    {
        return MakeError("The asset is gone.");
    }
    const FString Name = MAssetRegistry::GetDisplayName(*Entry);
    FFileEdit Edit;
    Edit.Path = Entry->SourcePath;
    Edit.After = FInputActionFile::Write(Data.Set, Data.Comment);
    const TResult<FString> Before = FFileSystem::ReadTextFile(Edit.Path);
    const TResult<void> CanChange = MAssetRegistry::CheckCanChange(*Entry);
    const TResult<FInputActionSet> Checked = FInputActionFile::Parse(Edit.After, Name);
    if (Before.IsError() || CanChange.IsError() || Checked.IsError())
    {
        // What the file says counts
        Read(Data, Editor);
        return Before.IsError() ? Before.GetError() : (CanChange.IsError() ? CanChange.GetError() : Checked.GetError());
    }
    Edit.Before = *Before;
    if (const TResult<void> Written = FFileSystem::WriteTextFile(Edit.Path, Edit.After); Written.IsError())
    {
        Read(Data, Editor);
        return Written.GetError();
    }
    FFileEdits::Record(Editor.GetTransactions(), Title, EChangeSource::Editor, {Edit});
    Read(Data, Editor);
    return FString::Format("Saved {}.", Name);
}

TResult<FString> FInputEditor::BeginFrame(FInputEditorData& Data, MEditor& Editor)
{
    if (!Data.Tried.IsValid())
    {
        Data.Tried = MakeUnique<MInput>();
        Data.Tried->ListenToAll(Editor.GetApplication().GetSubsystem<MWindow>());
        StartTrying(Data);
    }
    const float Seconds = FViewportNavigation::GetFrameSeconds(Editor);
    Data.Tried->OnFrame(Seconds);

    // An action that fired stays lit for a moment
    if (const FInputContextDesc* const Context = FindContext(Data))
    {
        Data.Glow.SetNum(Context->Actions.Num());
        for (int32 Index = 0; Index < Data.Glow.Num(); ++Index)
        {
            const FInputActionId Action = Data.Tried->FindAction(Context->Actions[Index].Name);
            const bool bFires = Action.IsValid() && Data.Tried->IsActionActive(Action);
            Data.Glow[Index] = bFires ? GlowSeconds : FMath::Max(Data.Glow[Index] - Seconds, 0.0f);
        }
    }
    const FInputActionDesc* const Action = FindAction(Data);
    if (!Data.Waiting.IsSet() || Action == nullptr)
    {
        return FString();
    }

    // The keys belong to the one that waits. A click beside it lets it go
    SUI::HoldShortcuts();
    const bool bWholeSticks = Action->Type != EInputValueType::Axis1D && Action->Type != EInputValueType::Delta1D;
    const TOptional<FInputSource> Pressed = Data.Tried->FindPressed(bWholeSticks);
    if (!Pressed.IsSet())
    {
        return FString();
    }
    const int32 Index = *Data.Waiting;
    Data.Waiting.Reset();
    if (Pressed->Device == EInputDevice::Mouse && !Pressed->IsMotion() && !Data.bOverWaiting)
    {
        return FString();
    }
    return Bind(Data, Editor, Index, *Pressed);
}

void FInputEditor::EndFrame(FInputEditorData& Data)
{
    if (Data.Tried.IsValid())
    {
        Data.Tried->BeginFrame();
    }
}

TArray<FInputRowView> FInputEditor::GetContexts(const FInputEditorData& Data)
{
    TArray<FInputRowView> Rows;
    for (const FInputContextDesc& Context : Data.Set.Contexts)
    {
        FInputRowView& Row = Rows.Emplace();
        Row.Name = Context.Name;
        Row.Detail = FString::Format("{}", Context.Priority);
        Row.bSelected = Context.Name == Data.Context;
    }
    return Rows;
}

TArray<FInputRowView> FInputEditor::GetActions(const FInputEditorData& Data)
{
    TArray<FInputRowView> Rows;
    const FInputContextDesc* const Context = FindContext(Data);
    if (Context == nullptr)
    {
        return Rows;
    }
    const FEnumInfo& Types = FReflection::GetEnum<EInputValueType>();
    for (int32 Index = 0; Index < Context->Actions.Num(); ++Index)
    {
        const FInputActionDesc& Action = Context->Actions[Index];
        FInputRowView& Row = Rows.Emplace();
        Row.Name = Action.Name;
        Row.Detail = Types.DisplayNames[Types.Find(static_cast<int64>(Action.Type))];
        Row.bSelected = Action.Name == Data.Action;
        Row.bLit = Index < Data.Glow.Num() && Data.Glow[Index] > 0.0f;
        const FInputActionId Tried = Data.Tried.IsValid() ? Data.Tried->FindAction(Action.Name) : FInputActionId();
        if (Row.bLit && Tried.IsValid() && Action.Type != EInputValueType::Bool)
        {
            const FVector2 Value = Data.Tried->GetAxis2D(Tried);
            Row.Detail = GetDirections(Action.Type).Num() == GetArrayCount(Directions2D)
                ? FString::Format("{:.1f}, {:.1f}", Value.X, Value.Y)
                : FString::Format("{:.1f}", Value.X);
        }
    }
    return Rows;
}

TArray<FInputRowView> FInputEditor::GetKeys(const FInputEditorData& Data)
{
    TArray<FInputRowView> Rows;
    const FInputActionDesc* const Action = FindAction(Data);
    if (Action == nullptr)
    {
        return Rows;
    }
    const FEnumInfo& Triggers = FReflection::GetEnum<EInputTrigger>();
    for (const FInputBinding& Key : Action->Bindings)
    {
        FInputRowView& Row = Rows.Emplace();
        Row.Name = GetLabel(Key.Input);
        Row.Detail = Triggers.DisplayNames[Triggers.Find(static_cast<int64>(Key.Trigger))];
        Row.bSelected = Rows.Num() - 1 == Data.Key;
        Row.bLit = Data.Tried.IsValid() && Data.Tried->GetDevices().Read(Key.Input).Length() >= MInputActions::PressThreshold;
        Row.Direction = GetDirection(Key, Action->Type);
    }
    if (Data.Waiting.IsSet())
    {
        if (*Data.Waiting >= Rows.Num())
        {
            Rows.Emplace();
        }
        FInputRowView& Row = Rows[FMath::Min(*Data.Waiting, Rows.Num() - 1)];
        Row.Name = FString(WaitingText);
        Row.bWaiting = true;
    }
    return Rows;
}

void FInputEditor::Select(FInputEditorData& Data, EInputList List, int32 Index)
{
    Data.List = List;
    Data.Waiting.Reset();
    if (List == EInputList::Keys)
    {
        Data.Key = Index;
        return;
    }
    if (List == EInputList::Contexts)
    {
        const FInputContextDesc& Chosen = Data.Set.Contexts[Index];
        Data.Context = Chosen.Name;
        Data.Action = Chosen.Actions.IsEmpty() ? FString() : Chosen.Actions[0].Name;
        Data.Glow.Clear();
        StartTrying(Data);
    }
    else if (const FInputContextDesc* const Context = FindContext(Data))
    {
        Data.Action = Context->Actions[Index].Name;
    }
    Data.Key = IndexNone;
}

FInputContextDesc* FInputEditor::FindContext(FInputEditorData& Data)
{
    return const_cast<FInputContextDesc*>(FindContext(static_cast<const FInputEditorData&>(Data)));
}

const FInputContextDesc* FInputEditor::FindContext(const FInputEditorData& Data)
{
    return Data.Set.Contexts.FindByPredicate([&Data](const FInputContextDesc& Context)
    {
        return Context.Name == Data.Context;
    });
}

FInputActionDesc* FInputEditor::FindAction(FInputEditorData& Data)
{
    return const_cast<FInputActionDesc*>(FindAction(static_cast<const FInputEditorData&>(Data)));
}

const FInputActionDesc* FInputEditor::FindAction(const FInputEditorData& Data)
{
    const FInputContextDesc* const Context = FindContext(Data);
    return Context == nullptr ? nullptr : Context->Actions.FindByPredicate([&Data](const FInputActionDesc& Action)
    {
        return Action.Name == Data.Action;
    });
}

FInputBinding* FInputEditor::FindKey(FInputEditorData& Data)
{
    FInputActionDesc* const Action = FindAction(Data);
    return Action != nullptr && Action->Bindings.IsValidIndex(Data.Key) ? &Action->Bindings[Data.Key] : nullptr;
}

void FInputEditor::StartNaming(FInputEditorData& Data, EInputList List, bool bNew)
{
    if (List == EInputList::Keys || (List == EInputList::Actions && FindContext(Data) == nullptr)
        || (!bNew && List == EInputList::Actions && FindAction(Data) == nullptr))
    {
        return;
    }
    Data.Waiting.Reset();
    Data.Naming = List;
    Data.bNamingNew = bNew;
    Data.bNameFocus = true;
}

FString FInputEditor::GetNameToChange(const FInputEditorData& Data)
{
    return Data.bNamingNew ? FString() : (Data.Naming.Get(EInputList::Contexts) == EInputList::Contexts ? Data.Context : Data.Action);
}

TResult<void> FInputEditor::CheckName(const FInputEditorData& Data, FStringView Text)
{
    const TResult<FString> Name = MakeName(Text);
    ENGINE_RETURN_IF_ERROR(Name);

    // Names that only differ by their case are the same to a game
    const FString Old = GetNameToChange(Data);
    const auto IsTaken = [&Name, &Old](const auto& Row)
    {
        return Row.Name.Equals(*Name, ECaseSensitivity::Insensitive) && Row.Name != Old;
    };
    const FInputContextDesc* const Context = FindContext(Data);
    const bool bTaken = Data.Naming.Get(EInputList::Contexts) == EInputList::Contexts
        ? Data.Set.Contexts.ContainsByPredicate(IsTaken)
        : Context != nullptr && Context->Actions.ContainsByPredicate(IsTaken);
    return bTaken ? MakeError("There is already one named {}.", *Name) : TResult<void>();
}

bool FInputEditor::TakeNameFocus(FInputEditorData& Data)
{
    const bool bFocus = Data.bNameFocus;
    Data.bNameFocus = false;
    return bFocus;
}

TResult<FString> FInputEditor::EndNaming(FInputEditorData& Data, MEditor& Editor, FStringView Typed)
{
    const bool bSame = Typed == GetNameToChange(Data);
    const TResult<void> Checked = bSame ? TResult<void>() : CheckName(Data, Typed);
    const EInputList List = Data.Naming.Get(EInputList::Contexts);
    Data.Naming.Reset();
    ENGINE_RETURN_IF_ERROR(Checked);
    if (bSame)
    {
        return FString();
    }
    const TResult<FString> Name = MakeName(Typed);
    ENGINE_RETURN_IF_ERROR(Name);
    FString& Chosen = List == EInputList::Contexts ? Data.Context : Data.Action;
    FInputContextDesc* const Context = FindContext(Data);
    if (List == EInputList::Contexts)
    {
        (Data.bNamingNew ? Data.Set.Contexts.Emplace() : *Context).Name = *Name;
    }
    else
    {
        // Another context may have an action of that name, which is then the same one, with one type
        FInputActionDesc& Action = Data.bNamingNew ? Context->Actions.Emplace() : *FindAction(Data);
        for (const FInputContextDesc& Other : Data.Set.Contexts)
        {
            for (const FInputActionDesc& Same : Other.Actions)
            {
                Action.Type = Same.Name == *Name ? Same.Type : Action.Type;
            }
        }
        Action.Name = *Name;
    }
    const FString Title = Data.bNamingNew ? FString::Format("Add {}", *Name) : FString::Format("Rename {}", Chosen);
    Chosen = *Name;
    Data.List = List;
    Data.Key = IndexNone;
    const TResult<FString> Saved = Save(Data, Editor, Title);
    if (Saved.IsOk() && Data.bNamingNew && List == EInputList::Actions)
    {
        StartWaiting(Data, 0);
    }
    return Saved;
}

void FInputEditor::StartWaiting(FInputEditorData& Data, int32 Index)
{
    if (FindAction(Data) != nullptr)
    {
        Data.List = EInputList::Keys;
        Data.Waiting = Index;
        Data.bOverWaiting = false;
    }
}

TResult<FString> FInputEditor::Bind(FInputEditorData& Data, MEditor& Editor, int32 Index, FInputSource Source)
{
    FInputActionDesc* const Action = FindAction(Data);
    if (Action == nullptr)
    {
        return MakeError("Choose an action first.");
    }
    const bool bNew = !Action->Bindings.IsValidIndex(Index);
    if (bNew)
    {
        // A new key fires as the one before it does, and drives the next way
        FInputBinding Key;
        if (!Action->Bindings.IsEmpty())
        {
            Key.Trigger = Action->Bindings.Last().Trigger;
            Key.HoldSeconds = Action->Bindings.Last().HoldSeconds;
        }
        if (!GetDirections(Action->Type).IsEmpty() && !Source.Is2D() && !Source.IsAnalog())
        {
            SetDirection(Key, GetNextDirection(*Action));
        }
        Action->Bindings.Add(Key);
        Index = Action->Bindings.Num() - 1;
    }
    FInputBinding& Key = Action->Bindings[Index];
    const bool bWasAnalog = Key.Input.IsValid() && Key.Input.IsAnalog();
    Key.Input = Source;
    if (Source.IsMotion())
    {
        Key.Trigger = EInputTrigger::Held;
        Key.HoldSeconds = 0.0f;
    }
    if (Source.IsAnalog() != bWasAnalog || Source.IsMotion())
    {
        Key.DeadZone = Source.IsAnalog() && !Source.IsMotion() ? NewDeadZone : 0.0f;
    }
    Data.Key = Index;
    Data.List = EInputList::Keys;
    Data.Waiting.Reset();
    return Save(Data, Editor, FString::Format("{} for {}", GetLabel(Source), Action->Name));
}

TResult<FString> FInputEditor::Delete(FInputEditorData& Data, MEditor& Editor, EInputList List)
{
    FInputContextDesc* const Context = FindContext(Data);
    FInputActionDesc* const Action = FindAction(Data);
    Data.Waiting.Reset();
    if (List == EInputList::Contexts && Context != nullptr)
    {
        const FString Title = FString::Format("Delete {}", Context->Name);
        Data.Set.Contexts.RemoveAt(static_cast<int32>(Context - Data.Set.Contexts.GetData()));
        return Save(Data, Editor, Title);
    }
    if (List == EInputList::Actions && Action != nullptr)
    {
        const FString Title = FString::Format("Delete {}", Action->Name);
        Context->Actions.RemoveAt(static_cast<int32>(Action - Context->Actions.GetData()));
        return Save(Data, Editor, Title);
    }
    if (List == EInputList::Keys && FindKey(Data) != nullptr)
    {
        const FString Title = FString::Format("Delete {} of {}", GetLabel(Action->Bindings[Data.Key].Input), Action->Name);
        Action->Bindings.RemoveAt(Data.Key);
        Data.Key = FMath::Min(Data.Key, Action->Bindings.Num() - 1);
        return Save(Data, Editor, Title);
    }
    return FString();
}

TArrayView<const FStringView> FInputEditor::GetDirections(EInputValueType Type)
{
    switch (Type)
    {
    case EInputValueType::Axis2D:
    case EInputValueType::Delta2D:
        return Directions2D;
    case EInputValueType::Axis1D:
    case EInputValueType::Delta1D:
        return Directions1D;
    default:
        return {};
    }
}

void FInputEditor::SetDirection(FInputBinding& Key, int32 Direction)
{
    // Up, Left, Down, Right, or plus and minus, which a key with one axis has too
    Key.bNegate = Direction == 1 || Direction == 2;
    Key.Axis = Direction == 0 || Direction == 2 ? EInputAxis::Y : EInputAxis::X;
}

int32 FInputEditor::GetDirection(const FInputBinding& Key, EInputValueType Type)
{
    const int32 Count = GetDirections(Type).Num();
    if (Count == 0 || Key.Input.Is2D())
    {
        return IndexNone;
    }
    if (Count == GetArrayCount(Directions1D))
    {
        return Key.bNegate ? 1 : 0;
    }
    return Key.Axis == EInputAxis::Y ? (Key.bNegate ? 2 : 0) : (Key.bNegate ? 1 : 3);
}

int32 FInputEditor::GetNextDirection(const FInputActionDesc& Action)
{
    const int32 Count = GetDirections(Action.Type).Num();
    for (int32 Round = 0; Round <= Action.Bindings.Num(); ++Round)
    {
        for (int32 Direction = 0; Direction < Count; ++Direction)
        {
            int32 Keys = 0;
            for (const FInputBinding& Key : Action.Bindings)
            {
                Keys += !Key.Input.IsAnalog() && GetDirection(Key, Action.Type) == Direction ? 1 : 0;
            }
            if (Keys <= Round)
            {
                return Direction;
            }
        }
    }
    return 0;
}

TArray<FMenuItem> FInputEditor::BuildRowMenu(EInputList List)
{
    TArray<FMenuItem> Items;
    if (List != EInputList::Keys)
    {
        Items.Add(FMenus::Action("Rename", EInputEditorAction::Rename, false, true, {}, "Code finds it by its name"));
        Items.Last().Shortcut = "F2";
    }
    Items.Add(FMenus::Action("Delete", EInputEditorAction::Delete));
    Items.Last().Shortcut = "Del";
    return Items;
}

TArray<FMenuItem> FInputEditor::BuildInputMenu()
{
    TArray<FMenuItem> Items;
    const FEnumInfo& Devices = FReflection::GetEnum<EInputDevice>();
    for (int32 Device = 0; Device < static_cast<int32>(EInputDevice::Count); ++Device)
    {
        Items.Add(FMenus::SubmenuBegin(Devices.DisplayNames[Device]));
        for (int32 Code = 0; Code < 255; ++Code)
        {
            const FInputSource Source = FInputSource(static_cast<EInputDevice>(Device), static_cast<uint8>(Code));
            if (!Source.IsValid())
            {
                break;
            }
            Items.Add(FMenus::Action(GetLabel(Source), EInputEditorAction::Bind, false, true, Source.GetName()));
        }
        Items.Add(FMenus::SubmenuEnd());
    }
    return Items;
}

TResult<FString> FInputEditor::RunMenuItem(FInputEditorData& Data, MEditor& Editor, EInputList List, const FMenuItem& Item)
{
    switch (static_cast<EInputEditorAction>(Item.Action))
    {
    case EInputEditorAction::Rename:
        StartNaming(Data, List, false);
        break;
    case EInputEditorAction::Delete:
        return Delete(Data, Editor, List);
    case EInputEditorAction::Bind:
        if (const TOptional<FInputSource> Source = FInputSource::FromName(Item.Value))
        {
            return Bind(Data, Editor, Data.Key, *Source);
        }
        break;
    }
    return FString();
}

FString FInputEditor::GetLabel(FInputSource Source)
{
    // A mouse button by its place alone would read as an arrow key
    const FString Name = FReflection::MakePropertyDisplayName(Source.GetInputName(), false);
    return Source.Device == EInputDevice::Mouse ? FString::Format("Mouse {}", Name) : Name;
}

void FInputEditor::ShareType(FInputEditorData& Data)
{
    const FInputActionDesc* const Chosen = FindAction(Data);
    if (Chosen == nullptr)
    {
        return;
    }
    const EInputValueType Type = Chosen->Type;
    for (FInputContextDesc& Context : Data.Set.Contexts)
    {
        for (FInputActionDesc& Action : Context.Actions)
        {
            Action.Type = Action.Name == Data.Action ? Type : Action.Type;
        }
    }
}

void FInputEditor::StartTrying(FInputEditorData& Data)
{
    if (Data.Tried.IsValid())
    {
        Data.Tried->ClearActions();
        (void)Data.Tried->AddActions(Data.Set);
        (void)Data.Tried->ActivateContext(Data.Context);
    }
}

TResult<FString> FInputEditor::MakeName(FStringView Text)
{
    FString Name;
    bool bStartsWord = true;
    for (int32 Index = 0; Index < Text.Len(); ++Index)
    {
        const char Character = Text[Index];
        if (Character == ' ')
        {
            bStartsWord = true;
            continue;
        }
        if (!FChar::IsAlpha(Character) && !FChar::IsDigit(Character) && Character != '_')
        {
            return MakeError("A name has only letters, digits and underscores, such as OpenDoor.");
        }
        Name += bStartsWord ? FChar::ToUpper(Character) : Character;
        bStartsWord = false;
    }
    if (Name.IsEmpty())
    {
        return MakeError("A name needs a letter, such as Jump.");
    }
    return Name;
}
