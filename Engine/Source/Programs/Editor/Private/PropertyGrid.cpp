#include "PropertyGrid.h"

#include "AssetId.h"
#include "AssetRegistry.h"
#include "FileSystem/Path.h"
#include "Reflection/PropertyText.h"
#include "UI/UI.h"
#include "UI/UICanvas.h"
#include "World/EntityRef.h"

bool SPropertyGrid::Draw(FStringView Id, const FStructInfo& Struct, void* Object, const FPropertyGridContext& Context, const FPropertyEditFunction& OnBeforeEdit)
{
    if (!SUI::BeginProperties(Id))
    {
        return false;
    }
    const bool bChanged = DrawProperties(Id, "", Struct, Object, Context, 0, OnBeforeEdit);
    SUI::EndProperties();
    return bChanged;
}

bool SPropertyGrid::IsUnchanged(const FStructInfo& Struct, const FPropertyInfo& Property, const void* Object, const void* Base)
{
    return Base != nullptr ? FReflection::IsEqual(Property, Object, Base) : FReflection::IsDefault(Struct, Property, Object);
}

int32 SPropertyGrid::CountChanged(const FStructInfo& Struct, const void* Object, const void* Base)
{
    int32 Count = 0;
    for (const FPropertyInfo& Property : Struct.Properties)
    {
        if (!Property.bVisible)
        {
            continue;
        }
        if (Property.Kind == EPropertyKind::Struct)
        {
            Count += CountChanged(*Property.Struct, Property.GetAddress(const_cast<void*>(Object)), Base != nullptr ? Property.GetAddress(const_cast<void*>(Base)) : nullptr);
        }
        else
        {
            Count += IsUnchanged(Struct, Property, Object, Base) ? 0 : 1;
        }
    }
    return Count;
}

bool SPropertyGrid::HasShown(const FStructInfo& Struct, const void* Object, const FPropertyGridContext& Context)
{
    for (const FPropertyInfo& Property : Struct.Properties)
    {
        if (IsShown(Struct, Property, Object, Context))
        {
            return true;
        }
    }
    return false;
}

bool SPropertyGrid::IsShown(const FStructInfo& Struct, const FPropertyInfo& Property, const void* Object, const FPropertyGridContext& Context)
{
    if (!Property.bVisible)
    {
        return false;
    }
    if (Property.Kind == EPropertyKind::Struct)
    {
        // A struct whose name matches shows all of its properties
        FPropertyGridContext Inner = Context;
        Inner.Search = Property.DisplayName.Contains(Context.Search, ECaseSensitivity::Insensitive) ? FStringView() : Context.Search;
        Inner.Base = Context.Base != nullptr ? Property.GetAddress(const_cast<void*>(Context.Base)) : nullptr;
        return HasShown(*Property.Struct, Property.GetAddress(const_cast<void*>(Object)), Inner);
    }
    const bool bSearch = Context.Search.IsEmpty() || Property.DisplayName.Contains(Context.Search, ECaseSensitivity::Insensitive) || Property.Category.Contains(Context.Search, ECaseSensitivity::Insensitive);
    return bSearch && (!Context.bChangedOnly || !IsUnchanged(Struct, Property, Object, Context.Base));
}

bool SPropertyGrid::DrawProperties(FStringView Id, FStringView PathPrefix, const FStructInfo& Struct, void* Object, const FPropertyGridContext& Context, int32 Depth, const FPropertyEditFunction& OnBeforeEdit)
{
    // The properties without a category first, then each category under its header, in the order they first appear
    TArray<FString> Categories{FString()};
    for (const FPropertyInfo& Property : Struct.Properties)
    {
        Categories.AddUnique(Property.Category);
    }
    bool bChanged = false;
    for (const FString& Category : Categories)
    {
        bool bHeaderDrawn = Category.IsEmpty();
        for (const FPropertyInfo& Property : Struct.Properties)
        {
            if (Property.Category != Category || !IsShown(Struct, Property, Object, Context))
            {
                continue;
            }
            if (!bHeaderDrawn)
            {
                SUI::TableRow();
                SUI::TableColumn();
                SUI::TextInFont(FString::Format("CATEGORY \xC2\xB7 {}", Category.ToUpper()), EUIFont::Section, EUITone::Faint);
                bHeaderDrawn = true;
            }
            const FString FieldId = FString::Format("{}.{}", Id, Property.Name);
            const FString Path = FString::Format("{}{}", PathPrefix, Property.Name);
            void* const Value = Property.GetAddress(Object);

            // A struct: its name, then its properties, indented
            if (Property.Kind == EPropertyKind::Struct)
            {
                const void* const InnerBase = Context.Base != nullptr ? Property.GetAddress(const_cast<void*>(Context.Base)) : nullptr;
                SUI::Property(FString::Format("{:{}}{}", "", Depth * 3, Property.DisplayName), CountChanged(*Property.Struct, Value, InnerBase) > 0);
                if (Context.OnContextMenu && SUI::WasRightClicked())
                {
                    Context.OnContextMenu(Path);
                }
                SUI::Text(Property.Struct->DisplayName, EUITone::Faint);
                FPropertyGridContext Inner = Context;
                Inner.Search = Property.DisplayName.Contains(Context.Search, ECaseSensitivity::Insensitive) ? FStringView() : Context.Search;
                Inner.Base = InnerBase;
                bChanged = DrawProperties(FieldId, FString::Format("{}.", Path), *Property.Struct, Value, Inner, Depth + 1, OnBeforeEdit) || bChanged;
                continue;
            }

            // The label, with a dot when the value differs from its default
            const bool bDefault = IsUnchanged(Struct, Property, Object, Context.Base);
            SUI::Property(FString::Format("{:{}}{}", "", Depth * 3, Property.DisplayName), !bDefault);
            if (Context.OnContextMenu && SUI::WasRightClicked())
            {
                Context.OnContextMenu(Path);
            }
            if (!Property.Tooltip.IsEmpty())
            {
                SUI::Tooltip(Property.Tooltip);
            }
            if (!Property.bEditable)
            {
                DrawReadOnly(Property, Value, Context);
                continue;
            }

            // A value that differs between the entities edited together shows as such, until a click opens its field
            if (Context.IsMixed && Context.IsMixed(Path))
            {
                const SUIIdScope MixedScope(Path);
                SUI::SetNextWidth(SUI::GetAvailableSize().X);
                if (SUI::Button("Multiple Values", EUIButton::Ghost) && Context.OnRevealMixed)
                {
                    Context.OnRevealMixed(Path);
                }
                SUI::Tooltip("The selected entities have different values here; click to set one value for all of them");
                continue;
            }

            // The field, and an arrow back to the default when the value differs from it
            const float ResetWidth = bDefault ? 0.0f : SUI::GetFieldHeight() + SUI::GetItemSpacing().X;
            const TFunction<void()> BeforeWrite = [&OnBeforeEdit, &Path]()
            {
                if (OnBeforeEdit)
                {
                    OnBeforeEdit({.Path = Path});
                }
            };
            bChanged = DrawValue(FieldId, Property, Value, Context, SUI::GetAvailableSize().X - ResetWidth, BeforeWrite) || bChanged;
            if (ResetWidth > 0.0f)
            {
                SUI::SameLine();
                SUI::AlignRight(SUI::GetFieldHeight());
                if (SUI::IconButton(EUIIcon::Reset, Context.Base != nullptr ? "Back to the prefab's value" : "Back to the default value"))
                {
                    if (OnBeforeEdit)
                    {
                        OnBeforeEdit({.Path = Path, .bReset = true});
                    }
                    if (Context.Base != nullptr)
                    {
                        FReflection::Copy(Property, Object, Context.Base);
                    }
                    else
                    {
                        FReflection::ResetToDefault(Struct, Property, Object);
                    }
                    bChanged = true;
                }
            }
        }
    }
    return bChanged;
}

void SPropertyGrid::DrawReadOnly(const FPropertyInfo& Property, const void* Value, const FPropertyGridContext& Context)
{
    // A lock, then the value as text: an enum by its value's name, an entity by its name, anything else as it is saved
    FString Text;
    if (Property.Kind == EPropertyKind::Enum)
    {
        const int64 Number = Property.Enum->GetValue(Value);
        const int32 Found = Property.Enum->Find(Number);
        Text = Found != IndexNone ? Property.Enum->DisplayNames[Found] : FString::Format("{}", Number);
    }
    else if (Property.Kind == EPropertyKind::EntityRef)
    {
        const FEntity Entity = Context.World != nullptr ? static_cast<const FEntityRef*>(Value)->Resolve(*Context.World) : FEntity();
        Text = Entity.IsValid() ? FString(Entity.GetName()) : FString("None");
    }
    else
    {
        Text = FPropertyText::WriteValue(Property, Value);
    }
    SUI::Icon(EUIIcon::Lock, EUITone::Dim);
    SUI::Tooltip(Property.bTransient ? "Read-only, and never saved" : "Read-only");
    SUI::SameLine(5.0f);
    SUI::TextInFont(Text, EUIFont::MonoSmall, EUITone::Muted);
    if (Property.bTransient)
    {
        SUI::SameLine(6.0f);
        SUI::Tag("not saved", EUITone::Muted);
    }
}

bool SPropertyGrid::DrawPicker(FStringView Id, EUIIcon Icon, FStringView Label, bool bMissing, float Width)
{
    // A field-like button: the icon, the label, and an arrow at the end
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const SUICanvas Picker(Id, {Width, SUI::GetFieldHeight()});
    const FVector2 Size = Picker.GetSize();
    const float Rounding = SUI::Scaled(3.0f);
    Picker.FillRect({0.0f, 0.0f}, Size, Picker.IsHovered() ? Colors.Hover : Colors.Field, Rounding);
    Picker.StrokeRect({0.0f, 0.0f}, Size, bMissing ? Colors.Missing : Colors.ControlLine, 1.0f, Rounding);
    const float TextTop = (Size.Y - SUI::GetLineHeight(EUIFont::Text)) * 0.5f;
    const FColor TextColor = bMissing ? Colors.MissingText : Colors.Text;
    Picker.Text({SUI::Scaled(6.0f), TextTop}, SUI::IconText(Icon), bMissing ? Colors.MissingText : Colors.TextMuted);
    Picker.TextInBox({SUI::Scaled(24.0f), TextTop}, {Size.X - SUI::Scaled(20.0f), TextTop + SUI::GetLineHeight(EUIFont::Text)}, Label, TextColor);
    Picker.Text({Size.X - SUI::Scaled(16.0f), TextTop}, SUI::IconText(EUIIcon::ChevronDown), Colors.TextFaint);
    return Picker.WasClicked();
}

bool SPropertyGrid::DrawValue(FStringView Id, const FPropertyInfo& Property, void* Value, const FPropertyGridContext& Context, float Width, const TFunction<void()>& BeforeWrite)
{
    // Each field edits a copy, which goes into the value after BeforeWrite, so the value from before can be kept
    const float Min = Property.ClampMin.Get(-3.0e38f);
    const float Max = Property.ClampMax.Get(3.0e38f);
    SUI::SetNextWidth(Width);
    switch (Property.Kind)
    {
    case EPropertyKind::Bool:
    {
        bool bEdited = *static_cast<bool*>(Value);
        return SUI::Checkbox(FString::Format("##{}", Id), bEdited) && Write(Value, bEdited, BeforeWrite);
    }
    case EPropertyKind::Int32:
    {
        int32 Edited = *static_cast<int32*>(Value);
        return SUI::DragInt(Id, Edited, Property.ClampMin.IsSet() ? static_cast<int32>(Min) : INT32_MIN, Property.ClampMax.IsSet() ? static_cast<int32>(Max) : INT32_MAX) && Write(Value, Edited, BeforeWrite);
    }
    case EPropertyKind::Float:
    {
        // Limited on both sides: a slider, with the number beside it
        float Edited = *static_cast<float*>(Value);
        if (Property.ClampMin.IsSet() && Property.ClampMax.IsSet())
        {
            const float NumberWidth = FMath::Min(SUI::Scaled(64.0f), Width * 0.35f);
            SUI::SetNextWidth(Width - NumberWidth - SUI::GetItemSpacing().X);
            bool bEdited = SUI::SliderFloat(FString::Format("{}.Slider", Id), Edited, Min, Max, 2);
            SUI::SameLine();
            SUI::SetNextWidth(NumberWidth);
            bEdited = SUI::DragFloat(Id, Edited, {.Min = Min, .Max = Max, .Speed = 0.01f, .Decimals = 2}) || bEdited;
            return bEdited && Write(Value, Edited, BeforeWrite);
        }
        return SUI::DragFloat(Id, Edited, {.Min = Min, .Max = Max, .Speed = 0.1f, .Decimals = 2}) && Write(Value, Edited, BeforeWrite);
    }
    case EPropertyKind::String:
    {
        FString Edited = *static_cast<FString*>(Value);
        return SUI::TextField(Id, Edited) && Write(Value, MoveTemp(Edited), BeforeWrite);
    }
    case EPropertyKind::Vector2:
    {
        FVector2 Edited = *static_cast<FVector2*>(Value);
        return DrawNumbers(Id, &Edited.X, 2, 1.0f, "", Property, Width) && Write(Value, Edited, BeforeWrite);
    }
    case EPropertyKind::Vector:
    {
        FVector Edited = *static_cast<FVector*>(Value);
        return DrawNumbers(Id, &Edited.X, 3, 1.0f, "", Property, Width) && Write(Value, Edited, BeforeWrite);
    }
    case EPropertyKind::Rotation:
    {
        // Roll, pitch and yaw in degrees; adding zero turns a negative zero into a plain one
        const FRotator Rotator = static_cast<const FQuat*>(Value)->ToRotator();
        float Angles[3] = {Rotator.Roll + 0.0f, Rotator.Pitch + 0.0f, Rotator.Yaw + 0.0f};
        return DrawNumbers(Id, Angles, 3, 0.5f, "\xC2\xB0", Property, Width) && Write(Value, FRotator{.Pitch = Angles[1], .Yaw = Angles[2], .Roll = Angles[0]}.ToQuat(), BeforeWrite);
    }
    case EPropertyKind::Color:
    {
        FColor Edited = *static_cast<FColor*>(Value);
        return SUI::ColorHexField(Id, Edited) && Write(Value, Edited, BeforeWrite);
    }
    case EPropertyKind::Enum:
    {
        // The value's name, and a menu of the enum's values
        const FEnumInfo& Enum = *Property.Enum;
        const int32 Found = Enum.Find(Enum.GetValue(Value));
        const FString MenuId = FString::Format("{}.Values", Id);
        if (DrawPicker(FString::Format("{}.Picker", Id), EUIIcon::More, Found != IndexNone ? FStringView(Enum.DisplayNames[Found]) : FStringView("?"), false, Width))
        {
            SUI::OpenPopupMenu(MenuId);
        }
        bool bPicked = false;
        if (SUI::BeginPopupMenu(MenuId))
        {
            for (int32 Index = 0; Index < Enum.Values.Num(); ++Index)
            {
                if (SUI::MenuItem(Enum.DisplayNames[Index], "", Index == Found) && Index != Found)
                {
                    BeforeWrite();
                    Enum.SetValue(Value, Enum.Values[Index]);
                    bPicked = true;
                }
            }
            SUI::EndPopupMenu();
        }
        return bPicked;
    }
    case EPropertyKind::AssetId:
    {
        // The asset's file name, and a menu of the project's assets; an id that no asset has shows in pink
        const FAssetId& Asset = *static_cast<const FAssetId*>(Value);
        const FAssetEntry* const Entry = Context.Assets != nullptr && Asset.IsValid() ? Context.Assets->Find(Asset) : nullptr;
        const bool bMissing = Asset.IsValid() && Entry == nullptr;
        const FString Label = !Asset.IsValid() ? FString("None") : (Entry != nullptr ? FPath::GetFileName(Entry->SourcePath) : FString::Format("Missing \xC2\xB7 {}", Asset.ToString().Left(8)));
        const FString MenuId = FString::Format("{}.Assets", Id);
        if (DrawPicker(FString::Format("{}.Picker", Id), EUIIcon::Sprite, Label, bMissing, Width))
        {
            SUI::OpenPopupMenu(MenuId);
        }
        SUI::Tooltip(bMissing ? "No asset has this id: it was deleted, or its .meta file is gone" : "An asset, kept by its id, so it survives renames and moves");
        FAssetId Picked = Asset;
        bool bPicked = false;
        if (SUI::BeginPopupMenu(MenuId))
        {
            if (SUI::MenuItem("None", "", !Asset.IsValid()))
            {
                Picked = FAssetId();
                bPicked = true;
            }
            if (Context.Assets != nullptr)
            {
                for (const FAssetEntry& Candidate : Context.Assets->GetEntries())
                {
                    if (SUI::MenuItem(FPath::GetFileName(Candidate.SourcePath), "", Candidate.Id == Asset))
                    {
                        Picked = Candidate.Id;
                        bPicked = true;
                    }
                }
            }
            SUI::EndPopupMenu();
        }
        return bPicked && Write(Value, Picked, BeforeWrite);
    }
    case EPropertyKind::EntityRef:
    {
        // The entity's name, and a menu of the world's authored entities
        const FEntityRef& Reference = *static_cast<const FEntityRef*>(Value);
        const FEntity Entity = Context.World != nullptr ? Reference.Resolve(*Context.World) : FEntity();
        const bool bMissing = Reference.IsSet() && !Entity.IsValid();
        const FString Label = !Reference.IsSet() ? FString("None") : (Entity.IsValid() ? FString(Entity.GetName()) : FString("Missing entity"));
        const FString MenuId = FString::Format("{}.Entities", Id);
        if (DrawPicker(FString::Format("{}.Picker", Id), EUIIcon::Entity, Label, bMissing, Width))
        {
            SUI::OpenPopupMenu(MenuId);
        }
        SUI::Tooltip(bMissing ? "No entity of this world has this id" : "An entity, kept by its id, so it survives renames, saving and Play");
        FEntityRef Picked = Reference;
        bool bPicked = false;
        if (SUI::BeginPopupMenu(MenuId))
        {
            if (SUI::MenuItem("None", "", !Reference.IsSet()))
            {
                Picked = FEntityRef();
                bPicked = true;
            }
            if (Context.World != nullptr)
            {
                for (const FEntity Candidate : Context.World->GetAuthoredEntities())
                {
                    if (SUI::MenuItem(FString::Format("{}##{}", Candidate.GetName(), Candidate.GetNumber()), "", Candidate == Entity))
                    {
                        Picked = FEntityRef::To(Candidate);
                        bPicked = true;
                    }
                }
            }
            SUI::EndPopupMenu();
        }
        return bPicked && Write(Value, Picked, BeforeWrite);
    }
    case EPropertyKind::Struct:
        return false;
    }
    return false;
}

bool SPropertyGrid::DrawNumbers(FStringView Id, float* Values, int32 Count, float Speed, FStringView Unit, const FPropertyInfo& Property, float Width)
{
    // Each number has its axis's color on its left edge: X red, Y green, Z blue
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const FColor Edges[] = {Colors.AxisX, Colors.AxisY, Colors.AxisZ};
    const float Spacing = SUI::GetItemSpacing().X;
    const float FieldWidth = (Width - Spacing * static_cast<float>(Count - 1)) / static_cast<float>(Count);
    bool bChanged = false;
    for (int32 Index = 0; Index < Count; ++Index)
    {
        if (Index > 0)
        {
            SUI::SameLine();
        }
        SUI::SetNextWidth(FieldWidth);
        const FUIDragFloat Options{.Min = Property.ClampMin.Get(-3.0e38f), .Max = Property.ClampMax.Get(3.0e38f), .Speed = Speed, .Unit = Unit, .Decimals = 2, .Edge = Edges[FMath::Min(Index, 2)]};
        bChanged = SUI::DragFloat(FString::Format("{}.{}", Id, Index), Values[Index], Options) || bChanged;
    }
    return bChanged;
}
