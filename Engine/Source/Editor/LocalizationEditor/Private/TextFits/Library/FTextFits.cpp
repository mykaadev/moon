#include "TextFits/Library/FTextFits.h"

#include "Strings/Library/FTextFormat.h"

TArray<FString> FTextFits::GetSamples(FStringView Words)
{
    const auto Fill = [Words](FStringView Chosen, FStringView Form)
    {
        return FTextFormat::Format(Words, "", [Chosen, Form](FStringView Name)
        {
            FTextValue Value;
            Value.Form = Name == Chosen ? FString(Form) : FString();
            return TOptional<FTextValue>(MoveTemp(Value));
        });
    };
    TArray<FString> Samples = {Fill("", "")};
    for (const FTextPiece& Piece : FTextFormat::Split(Words))
    {
        for (const FString& Option : FString(Piece.Options).Split("|", true))
        {
            const int32 Colon = Option.Find(":");
            if (Colon != IndexNone)
            {
                Samples.AddUnique(Fill(Piece.Name, Option.Left(Colon)));
            }
        }
    }
    return Samples;
}

TOptional<float> FTextFits::GetWidth(const FWidgetTree& Tree, int32 Index)
{
    const FWidgetNode& Node = Tree.Nodes[Index];
    if (Node.Anchor != EWidgetAnchor::Fill)
    {
        return Node.Size.X > 0.0f ? TOptional<float>(Node.Size.X) : TOptional<float>();
    }
    const TOptional<float> Parent = Node.ParentIndex >= 0 ? GetWidth(Tree, Node.ParentIndex) : TOptional<float>();
    return Parent.IsSet() ? TOptional<float>(FMath::Max(*Parent - Node.Offset.X * 2.0f, 0.0f)) : TOptional<float>();
}
