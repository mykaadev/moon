#include "AgentPanel.h"

#include "Application/Application.h"
#include "Editor.h"
#include "UI/UI.h"
#include "UI/UIContext.h"

// The id of the panel
static constexpr FStringView AgentPanelId = "Tools.Agent";

SAgentPanel::SAgentPanel(MEditor& InEditor)
    : Editor(InEditor)
{
}

void SAgentPanel::Start()
{
    MApplication& Application = Editor.GetApplication();
    Policy = Application.GetSettings().Register<FString>(
        {
            .Name = "editor.AgentPolicy",
            .Description = "What an AI agent may do in the editor without asking: ask, destructive or all",
            .Options = {"ask", "destructive", "all"},
        },
        FString("destructive"));
    Application.GetUI().GetPanels().Register({
        .Id = FString(AgentPanelId),
        .Title = "Agent Session",
        .Group = "Tools",
        .Icon = EUIIcon::Agent,
        .DefaultDock = EUIDock::RightBottom,
        .Draw = [this]()
        {
            Draw();
        },
    });
}

void SAgentPanel::Stop()
{
    MApplication& Application = Editor.GetApplication();
    Application.GetUI().GetPanels().Unregister(AgentPanelId);
    Application.GetSettings().Unregister("editor.AgentPolicy");
}

void SAgentPanel::Draw()
{
    // Who is connected, and how
    SUI::Icon(EUIIcon::Agent, EUITone::Agent);
    SUI::SameLine(6.0f);
    SUI::TextInFont("Agent session", EUIFont::Strong);
    SUI::SameLine();
    SUI::Badge(IsConnected() ? FStringView("connected") : FStringView("not connected"), IsConnected() ? EUITone::Ok : EUITone::Muted);
    SUI::TextInFont("MCP adapter \xE2\x86\x92 session mode (JSON-RPC over stdio)", EUIFont::Small, EUITone::Faint);
    SUI::Space(4.0f);
    SUI::TextWrapped("One writer at a time: while this editor is open, CLI and agent commands go through it, and land in History with the Agent tag.", EUITone::Muted);
    if (!IsConnected())
    {
        SUI::Message(EUITone::Warning, "No agent can connect to this editor yet: that comes with the MCP adapter (roadmap step 8). An agent can already work on the project's files through <Project>CLI -Session -Json.");
    }

    // What it may do without asking
    SUI::Space(6.0f);
    SUI::SectionLabel("Permission");
    static constexpr FStringView Ids[] = {"ask", "destructive", "all"};
    static constexpr FStringView Labels[] = {"Ask Every Time", "Ask for Deletes", "Allow All"};
    int32 Selected = 1;
    for (int32 Index = 0; Index < 3; ++Index)
    {
        Selected = Policy.Get() == Ids[Index] ? Index : Selected;
    }
    if (SUI::Segmented("Agent.Policy", Labels, Selected, {}, SUI::GetAvailableSize().X))
    {
        Editor.GetApplication().SetUserSetting("editor.AgentPolicy", Ids[Selected]);
    }

    // Requests and reads
    SUI::Space(6.0f);
    SUI::TextInFont("No request waiting.", EUIFont::Small, EUITone::Faint);
    SUI::Space(4.0f);
    SUI::SectionLabel("Reads & play control \xC2\xB7 no approval needed");
    SUI::TextInFont("Nothing yet.", EUIFont::Small, EUITone::Faint);
}
