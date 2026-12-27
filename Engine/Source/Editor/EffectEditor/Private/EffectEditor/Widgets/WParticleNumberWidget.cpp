#include "EffectEditor/Widgets/WParticleNumberWidget.h"

#include "Core/Reflection/Types/FReflectionInfo.h"
#include "EditorFramework/Properties/Types/PropertiesTypes.h"
#include "Particles/Types/FEffect.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Objects/MUIScopes.h"
#include "UI/Types/FUIDragFloat.h"

bool WParticleNumberWidget::Draw(FStringView Id, FParticleNumber& Number, const FPropertyRowView& Row, const FPropertyGridContext& Context, float Width)
{
    const MUIIdScope Scope(Id);
    const float Gap = LUILibrary::GetItemSpacing().X;
    const float Room = Width - LUILibrary::GetFieldHeight() - Gap;
    FUIDragFloat Options;
    Options.Speed = LMathLibrary::Max(LMathLibrary::Max(LMathLibrary::Abs(Number.From), LMathLibrary::Abs(Number.To)) * 0.005f, 0.01f);
    Options.Unit = Row.Property->Units;
    bool bChanged = false;
    switch (Number.Kind)
    {
    case EParticleNumber::Fixed:
        LUILibrary::SetNextWidth(Room);
        bChanged = LUILibrary::DragFloat("Number", Number.From, Options);
        break;
    case EParticleNumber::Between:
    {
        // Two numbers have no room for their unit, so a hint says it
        const FString Hint = Options.Unit.IsEmpty() ? FString("From, and to") : FString::Format("From, and to, in {}", Options.Unit);
        Options.Unit = FStringView();
        Options.Decimals = LMathLibrary::Max(LMathLibrary::Abs(Number.From), LMathLibrary::Abs(Number.To)) >= 1000.0f ? 0 : 2;
        LUILibrary::SetNextWidth((Room - Gap) * 0.5f);
        bChanged = LUILibrary::DragFloat("From", Number.From, Options);
        LUILibrary::Tooltip(Hint);
        LUILibrary::SameLine();
        LUILibrary::SetNextWidth((Room - Gap) * 0.5f);
        bChanged = LUILibrary::DragFloat("To", Number.To, Options) || bChanged;
        LUILibrary::Tooltip(Hint);
        break;
    }
    case EParticleNumber::Curve:
        LUILibrary::BeginGroup();
        bChanged = LUILibrary::CurveField("Curve", Number.Curve, Room);
        LUILibrary::EndGroup();
        break;
    case EParticleNumber::Value:
        bChanged = DrawValue("Value", Number, Row, Context, Room);
        break;
    }
    LUILibrary::SameLine();
    return DrawKinds("Kind", Number) || bChanged;
}

bool WParticleNumberWidget::DrawKinds(FStringView Id, FParticleNumber& Number)
{
    static constexpr FStringView Names[] = {"Always the Same", "Between Two", "Along a Curve", "From a Value"};
    static constexpr FStringView Tips[] = {"One number", "Another one each time, between two", "The number from the start of the emitter to its end",
        "A value of the effect, which the game can set while it plays"};
    if (LUILibrary::IconButton(EUIIcon::ChevronDown, FString::Format("Where the number comes from: {}", Names[static_cast<int32>(Number.Kind)])))
    {
        LUILibrary::OpenPopupMenu(Id);
    }
    if (!LUILibrary::BeginPopupMenu(Id))
    {
        return false;
    }
    bool bChanged = false;
    for (int32 Kind = 0; Kind < 4; ++Kind)
    {
        const bool bNow = static_cast<int32>(Number.Kind) == Kind;
        if (LUILibrary::MenuItem(Names[Kind], "", bNow) && !bNow)
        {
            Number.Kind = static_cast<EParticleNumber>(Kind);
            if (Number.Kind == EParticleNumber::Curve && Number.Curve.Keys.IsEmpty())
            {
                Number.Curve = FCurve::MakeLine(0.0f, Number.From, 1.0f, Number.From);
            }
            bChanged = true;
        }
        LUILibrary::Tooltip(Tips[Kind]);
    }
    LUILibrary::EndPopupMenu();
    return bChanged;
}

bool WParticleNumberWidget::DrawValue(FStringView Id, FParticleNumber& Number, const FPropertyRowView& Row, const FPropertyGridContext& Context, float Width)
{
    // The effect itself, which gets the values that are made here
    FEffect* const Effect = Context.WholeStruct == &LReflectionLibrary::GetStruct<FEffect>() ? static_cast<FEffect*>(Context.Whole) : nullptr;
    const auto Has = [Effect](FStringView Name) { return Effect != nullptr && Effect->Values.ContainsByPredicate([Name](const FEffectValue& Value) { return Value.Name == Name; }); };
    LUILibrary::SetNextWidth(Width);
    if (LUILibrary::Button(Number.Name.IsEmpty() ? FStringView("Pick a value") : FStringView(Number.Name), EUIButton::Secondary, Has(Number.Name) ? EUIIcon::Link : EUIIcon::TriangleAlert))
    {
        LUILibrary::OpenPopupMenu(Id);
    }
    LUILibrary::Tooltip(Has(Number.Name) ? "The value of the effect that gives this number" : "The effect has no value of this name. Pick one, or make a new one");
    if (Effect == nullptr || !LUILibrary::BeginPopupMenu(Id))
    {
        return false;
    }
    bool bChanged = false;
    for (const FEffectValue& Value : Effect->Values)
    {
        if (LUILibrary::MenuItem(Value.Name, "", Value.Name == Number.Name))
        {
            Number.Name = Value.Name;
            bChanged = true;
        }
    }
    if (LUILibrary::MenuItem("New Value"))
    {
        // Named after what it is for, with the number that was here
        FString Name = Row.Label;
        for (int32 Next = 2; Has(Name); ++Next)
        {
            Name = FString::Format("{} {}", Row.Label, Next);
        }
        FEffectValue& Value = Effect->Values.Emplace();
        Value.Name = Name;
        Value.Number = Number.From;
        Number.Name = Name;
        bChanged = true;
    }
    LUILibrary::EndPopupMenu();
    return bChanged;
}
