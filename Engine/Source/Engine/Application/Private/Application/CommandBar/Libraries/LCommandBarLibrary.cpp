#include "Application/CommandBar/Libraries/LCommandBarLibrary.h"

#include "Application/CommandBar/Objects/MCommandBarSource.h"
#include "Application/CommandBar/Types/FCommandBarLines.h"
#include "Application/CommandBar/Types/FCommandBarSearch.h"
#include "Application/Objects/MApplication.h"
#include "Core/Commands/Registries/MCommandRegistry.h"
#include "Core/Misc/Libraries/LSystemLibrary.h"
#include "Input/Subsystems/SInputSubsystem.h"

void LCommandBarLibrary::RequestOpen(FCommandBarData& Data, FStringView Query)
{
    Data.bOpenNext = true;
    SetQuery(Data, Query);
}

void LCommandBarLibrary::Update(FCommandBarData& Data, MApplication& Application)
{
    if (!Data.bOpenNext)
    {
        return;
    }
    Data.bOpenNext = false;
    Data.bFocusSearch = true;
    if (!Data.bOpen)
    {
        // The rows need the mouse, which a game may hold
        SInputSubsystem& Input = Application.GetSubsystem<SInputSubsystem>();
        Data.bFreedMouse = !Input.IsMouseFreed();
        Input.SetMouseFreed(true);
    }
    Data.bOpen = true;
}

void LCommandBarLibrary::Close(FCommandBarData& Data, MApplication& Application)
{
    if (Data.bOpen && Data.bFreedMouse)
    {
        Application.GetSubsystem<SInputSubsystem>().SetMouseFreed(false);
    }
    Data.bOpen = false;
    Data.bOpenNext = false;
    Data.bFreedMouse = false;
}

bool LCommandBarLibrary::TakeFocus(FCommandBarData& Data)
{
    const bool bFocus = Data.bFocusSearch;
    Data.bFocusSearch = false;
    return bFocus;
}

void LCommandBarLibrary::SetQuery(FCommandBarData& Data, FStringView Text)
{
    Data.Query = FString(Text);
    Data.bStale = true;
    Data.Chosen = 0;
}

const TArray<FCommandBarItem>& LCommandBarLibrary::GetItems(FCommandBarData& Data, TArrayView<MCommandBarSource* const> Sources)
{
    if (Data.bStale)
    {
        Data.Items = FCommandBarSearch(Data).Find(Sources);
        Data.bStale = false;
    }
    Data.Chosen = LMathLibrary::Clamp(Data.Chosen, 0, LMathLibrary::Max(Data.Items.Num() - 1, 0));
    return Data.Items;
}

FString LCommandBarLibrary::GetScope(const FCommandBarData& Data, TArrayView<MCommandBarSource* const> Sources)
{
    const FStringView Sign = FCommandBarSearch::GetSign(Data.Query);
    for (const MCommandBarSource* const Source : Sources)
    {
        if (FString Scope = Source->GetScope(Sign); !Scope.IsEmpty())
        {
            return Scope;
        }
    }
    return FString();
}

bool LCommandBarLibrary::TakeMoved(FCommandBarData& Data)
{
    const bool bMoved = Data.bMoved;
    Data.bMoved = false;
    return bMoved;
}

TOptional<FString> LCommandBarLibrary::OnKey(FCommandBarData& Data, TArrayView<MCommandBarSource* const> Sources, EUIFieldKey Key)
{
    const TArray<FCommandBarItem>& Items = GetItems(Data, Sources);
    if (Key == EUIFieldKey::Up && Data.Query.IsEmpty() && Data.Chosen == 0 && !Data.Lines.IsEmpty())
    {
        return Data.Lines[0];
    }
    if (Key != EUIFieldKey::Tab)
    {
        Data.Chosen = LMathLibrary::Clamp(Data.Chosen + (Key == EUIFieldKey::Down ? 1 : -1), 0, LMathLibrary::Max(Items.Num() - 1, 0));
        Data.bMoved = true;
        return {};
    }

    // Tab writes the chosen command or text as a line
    if (Items.IsEmpty())
    {
        return {};
    }
    // The typed line itself fills nothing, so the next row that does is taken
    for (int32 Index = Data.Chosen; Index < Items.Num(); ++Index)
    {
        if (const TOptional<FString> Fill = GetFill(Items[Index]); Fill.IsSet())
        {
            return Fill;
        }
    }
    return {};
}

TOptional<FString> LCommandBarLibrary::GetFill(const FCommandBarItem& Item)
{
    if (!Item.Fill.IsEmpty())
    {
        return Item.Fill;
    }
    if (Item.Kind == FCommandBarKinds::Text)
    {
        return Item.Id;
    }
    return Item.Kind == FCommandBarKinds::Command ? TOptional<FString>(FString::Format("{} ", Item.Id)) : TOptional<FString>();
}

bool LCommandBarLibrary::GoBack(FCommandBarData& Data)
{
    if (Data.Query.IsEmpty())
    {
        return true;
    }
    SetQuery(Data, {});
    Data.bFocusSearch = true;
    return false;
}

bool LCommandBarLibrary::Run(FCommandBarData& Data, TArrayView<MCommandBarSource* const> Sources, MCommandRegistry* Commands)
{
    const TArray<FCommandBarItem>& Items = GetItems(Data, Sources);
    if (Items.IsEmpty())
    {
        Data.bFocusSearch = true;
        return false;
    }
    const FCommandBarItem Item = Items[Data.Chosen];

    // A command without its values waits for them; a line is only its id then
    const bool bCommand = Item.Kind == FCommandBarKinds::Command || Item.Kind == FCommandBarKinds::Line;
    const FCommandDesc* const Command = bCommand && Commands != nullptr ? Commands->FindCommand(Item.Id) : nullptr;
    const FString Line = Item.Kind == FCommandBarKinds::Text ? Item.Id : Command != nullptr ? FCommandBarLines::GetLineToFill(*Command) : FString();
    if (!Line.IsEmpty() && Item.Reason.IsEmpty())
    {
        SetQuery(Data, Line);
        Data.bFocusSearch = true;
        return false;
    }
    if (!Item.Reason.IsEmpty())
    {
        SetMessage(Data, MakeError("{}: {}", Item.Name, Item.Reason));
        return true;
    }
    if (Item.Kind == FCommandBarKinds::Command)
    {
        PutFirst(Data.Ran, Item.Id, 6);
    }
    if (Item.Kind == FCommandBarKinds::Line)
    {
        PutFirst(Data.Lines, Item.Id, 10);
    }
    for (MCommandBarSource* const Source : Sources)
    {
        if (const TOptional<TResult<FString>> Result = Source->Run(Item); Result.IsSet())
        {
            SetMessage(Data, Result.GetValue());
            break;
        }
    }
    return true;
}

bool LCommandBarLibrary::Browse(FCommandBarData& Data, TArrayView<MCommandBarSource* const> Sources)
{
    const TArray<FCommandBarItem>& Items = GetItems(Data, Sources);
    if (Items.IsEmpty())
    {
        return false;
    }
    for (MCommandBarSource* const Source : Sources)
    {
        if (Source->Browse(Items[Data.Chosen]))
        {
            return true;
        }
    }
    return false;
}

void LCommandBarLibrary::SetMessage(FCommandBarData& Data, const TResult<FString>& Message)
{
    Data.bMessageFailed = Message.IsError();
    Data.Message = Message.IsError() ? Message.GetError().Message : Message.GetValue();
    Data.MessageTime = LSystemLibrary::GetMonotonicNanoseconds();
}

FStringView LCommandBarLibrary::GetMessage(const FCommandBarData& Data)
{
    if (Data.Message.IsEmpty() || LSystemLibrary::GetSecondsSince(Data.MessageTime) > MessageSeconds)
    {
        return {};
    }
    return Data.Message;
}

void LCommandBarLibrary::PutFirst(TArray<FString>& List, const FString& Text, int32 Most)
{
    List.Remove(Text);
    List.Insert(Text, 0);
    if (List.Num() > Most)
    {
        List.SetNum(Most);
    }
}
