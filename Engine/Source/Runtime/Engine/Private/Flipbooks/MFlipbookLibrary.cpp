#include "Flipbooks/MFlipbookLibrary.h"

#include "Assets/MAssetRegistry.h"
#include "Flipbooks/Library/FFlipbooks.h"

static constexpr FLogCategory LogFlipbooks{"Assets"};

MFlipbookLibrary::MFlipbookLibrary(const MAssetRegistry& InAssets)
    : Assets(InAssets)
{
}

const FFlipbook* MFlipbookLibrary::Find(FAssetId Id)
{
    if (const TOptional<FFlipbook>* const Read = Flipbooks.Find(Id))
    {
        return Read->IsSet() ? &Read->GetValue() : nullptr;
    }
    const TResult<FString> Text = Assets.LoadText(Id, EAssetType::Flipbook);
    TResult<FFlipbook> Parsed = Text.IsOk() ? FFlipbooks::Parse(Text.GetValue(), FString::Format("{}", Id)) : TResult<FFlipbook>(Text.GetError());
    if (Parsed.IsError())
    {
        FLog::Error(LogFlipbooks, "A flipbook cannot be read: {}", Parsed.GetError().Message);
        Flipbooks.Add(Id, TOptional<FFlipbook>());
        return nullptr;
    }
    const TOptional<FFlipbook>& Kept = Flipbooks.Add(Id, Parsed.StealValue());
    return &Kept.GetValue();
}

void MFlipbookLibrary::ForgetChanged()
{
    for (const FAssetId Id : Assets.GetChangedAssets())
    {
        Flipbooks.Remove(Id);
    }
}
