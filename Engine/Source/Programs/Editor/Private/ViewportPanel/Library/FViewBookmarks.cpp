#include "ViewportPanel/Library/FViewBookmarks.h"

// The steps the bookmark functions share
class FViewBookmarksSteps final
{
public: // Functions
    FViewBookmarksSteps() = delete;

    /** The entries of Text, empty ones left out */
    [[nodiscard]] static TArray<FString> GetEntries(FStringView Text)
    {
        TArray<FString> Entries;
        for (const FString& Entry : FString(Text).Split(";", true))
        {
            if (!Entry.IsEmpty())
            {
                Entries.Add(Entry);
            }
        }
        return Entries;
    }

    /** True when Entry is the bookmark Slot of Scene */
    [[nodiscard]] static bool IsEntryOf(const FString& Entry, FStringView Scene, int32 Slot)
    {
        return Entry.StartsWith(FString::Format("{}|{}|", Scene, Slot));
    }
};

FString FViewBookmarks::Set(FStringView Text, FStringView Scene, int32 Slot, const MEditorViewCamera& View)
{
    TArray<FString> Kept;
    for (const FString& Entry : FViewBookmarksSteps::GetEntries(Text))
    {
        if (!FViewBookmarksSteps::IsEntryOf(Entry, Scene, Slot))
        {
            Kept.Add(Entry);
        }
    }
    Kept.Add(FString::Format("{}|{}|{}", Scene, Slot, WriteView(View)));
    return FString::Join(Kept, ";");
}

TOptional<MEditorViewCamera> FViewBookmarks::Find(FStringView Text, FStringView Scene, int32 Slot)
{
    for (const FString& Entry : FViewBookmarksSteps::GetEntries(Text))
    {
        if (!FViewBookmarksSteps::IsEntryOf(Entry, Scene, Slot))
        {
            continue;
        }

        // The view after the scene and the slot
        return ReadView(FStringView(Entry).Mid(FString::Format("{}|{}|", Scene, Slot).Len()));
    }
    return {};
}

FString FViewBookmarks::WriteView(const MEditorViewCamera& View)
{
    return FString::Format("{}|{}|{}|{}|{}|{}|{}|{}", static_cast<int32>(View.View), View.Target.X, View.Target.Y, View.Target.Z, View.PixelsPerCentimeter, View.Yaw, View.Pitch, View.Distance);
}

TOptional<MEditorViewCamera> FViewBookmarks::ReadView(FStringView Text)
{
    // Eight numbers
    const TArray<FString> Fields = FString(Text).Split("|", false);
    if (Fields.Num() != 8)
    {
        return {};
    }
    double Numbers[8] = {};
    for (int32 Index = 0; Index < 8; ++Index)
    {
        const TOptional<double> Number = Fields[Index].ToDouble();
        if (!Number.IsSet())
        {
            return {};
        }
        Numbers[Index] = Number.GetValue();
    }
    const int32 ViewNumber = static_cast<int32>(Numbers[0]);
    if (ViewNumber < 0 || ViewNumber > static_cast<int32>(EEditorView::Left) || Numbers[4] <= 0.0)
    {
        return {};
    }
    MEditorViewCamera View;
    View.View = static_cast<EEditorView>(ViewNumber);
    View.Target = {static_cast<float>(Numbers[1]), static_cast<float>(Numbers[2]), static_cast<float>(Numbers[3])};
    View.PixelsPerCentimeter = static_cast<float>(Numbers[4]);
    View.Yaw = static_cast<float>(Numbers[5]);
    View.Pitch = static_cast<float>(Numbers[6]);
    View.Distance = static_cast<float>(Numbers[7]);
    return View;
}

TArray<int32> FViewBookmarks::GetSlots(FStringView Text, FStringView Scene)
{
    TArray<int32> Slots;
    for (int32 Slot = 1; Slot <= SlotCount; ++Slot)
    {
        if (Find(Text, Scene, Slot).IsSet())
        {
            Slots.Add(Slot);
        }
    }
    return Slots;
}
