#pragma once

#include "Core/CoreMinimal.h"
#include "UI/Types/FUIStyle.h"

#include <cfloat>
#include <imgui.h>

// Converts engine types to and from ImGui types, inside the UI module only
class LUIImGuiLibrary final
{
public: // Functions
    LUIImGuiLibrary() = delete;

    /** Draws ImGui's text field of Text, which can have any length, and returns what ImGui does. OnEvent gets the callbacks of Flags */
    static bool TextField(const FString& Label, FStringView Hint, FString& Text, ImGuiInputTextFlags Flags = ImGuiInputTextFlags_None,
        const TFunction<void(ImGuiInputTextCallbackData&)>& OnEvent = {});

    /** Draws ImGui's field of several lines for Text, wrapped and Size pixels large; true in the frame Text changes */
    static bool TextArea(const FString& Label, FStringView Hint, FString& Text, ImVec2 Size, ImGuiInputTextFlags Flags);

    /** The lines that Text takes in the current font when it wraps at Width pixels, as a field of several lines wraps it */
    [[nodiscard]] static int32 CountLines(FStringView Text, float Width);

    /** A width that makes an item reach the right edge of its region */
    static constexpr float FillWidth = -FLT_MIN;

    /** Color as ImGui's floating-point color */
    [[nodiscard]] static ImVec4 ToVec4(FColor Color)
    {
        return ImVec4(static_cast<float>(Color.R) / 255.0f, static_cast<float>(Color.G) / 255.0f, static_cast<float>(Color.B) / 255.0f,
            static_cast<float>(Color.A) / 255.0f);
    }

    /** ImGui's floating-point color as a color, each channel rounded and clamped to 0..255 */
    [[nodiscard]] static FColor FromVec4(const ImVec4& Color)
    {
        return FColor(ToByte(Color.x), ToByte(Color.y), ToByte(Color.z), ToByte(Color.w));
    }

    /** Color as ImGui's packed color, for draw lists */
    [[nodiscard]] static ImU32 ToU32(FColor Color) { return IM_COL32(Color.R, Color.G, Color.B, Color.A); }

    /** Vector as an ImGui vector */
    [[nodiscard]] static ImVec2 ToVec2(FVector2 Vector) { return ImVec2(Vector.X, Vector.Y); }

    /** ImGui vector as an engine vector */
    [[nodiscard]] static FVector2 FromVec2(ImVec2 Vector) { return FVector2(Vector.x, Vector.y); }

    /** The first character of Text, for ImGui calls that take a range */
    [[nodiscard]] static const char* Begin(FStringView Text) { return Text.GetData(); }

    /** One past the last character of Text, for ImGui calls that take a range */
    [[nodiscard]] static const char* End(FStringView Text) { return Text.GetData() + Text.Len(); }

    /** Style as ImGui's style, with every size multiplied by Scale */
    [[nodiscard]] static ImGuiStyle ToStyle(const FUIStyle& Style, float Scale);

    /** True when a row of the current window, from Top to Bottom, has to be drawn: Clip shows it, or the keyboard or a held button needs it */
    [[nodiscard]] static bool IsRowNeeded(float Top, float Bottom, const struct ImRect& Clip);

    /** Inside a begun drop target, takes what of type Type is dragged over it */
    [[nodiscard]] static struct FUIDrop TakeDrop(FStringView Type, bool bHide);

private: // Types
    /** Draws a field of ImGui with the letters, their count with the end, the callback and its data */
    using FDrawField = TFunction<bool(char*, int32, ImGuiInputTextCallback, void*)>;

private: // Functions
    /** Runs DrawField with letters that grow as they are typed into, and puts them in Text. OnEvent gets the other callbacks */
    static bool EditText(FString& Text, const TFunction<void(ImGuiInputTextCallbackData&)>& OnEvent, const FDrawField& DrawField);

    /** A 0..1 channel as a 0..255 byte, rounded and clamped */
    [[nodiscard]] static uint8 ToByte(float Channel)
    {
        return static_cast<uint8>(Channel <= 0.0f ? 0.0f : (Channel >= 1.0f ? 255.0f : Channel * 255.0f + 0.5f));
    }

    /** Writes the paddings, spacings, roundings and borders of Metrics into Target */
    static void SetSizes(const FUIMetrics& Metrics, ImGuiStyle& Target);

    /** Writes Colors into the color slots of Target */
    static void SetColors(const FUIColors& Colors, ImGuiStyle& Target);
};
