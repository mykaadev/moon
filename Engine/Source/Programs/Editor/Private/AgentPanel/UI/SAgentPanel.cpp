#include "AgentPanel/UI/SAgentPanel.h"

#include "AgentPanel/Library/FAgentSession.h"

#include "Application/MApplication.h"
#include "MEditor.h"
#include "UI/Widgets/SUI.h"
#include "UI/MUIContext.h"

// The id of the panel
static constexpr FStringView AgentPanelId = "Tools.Agent";

SAgentPanel::SAgentPanel(MEditor& InEditor)
    : Editor(InEditor)
{
}

void SAgentPanel::Start()
{
    FAgentSession::Start(Data, Editor);
    Editor.GetApplication().GetUI().GetPanels().Register({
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
    Editor.GetApplication().GetUI().GetPanels().Unregister(AgentPanelId);
    FAgentSession::Stop(Editor);
}

void SAgentPanel::Draw()
{
    // Who is connected, and how
    SUI::Icon(EUIIcon::Agent, EUITone::Agent);
    SUI::SameLine(6.0f);
    SUI::TextInFont("Agent session", EUIFont::Strong);
    SUI::SameLine();
    const bool bConnected = FAgentSession::IsConnected();
    SUI::Badge(bConnected ? FStringView("connected") : FStringView("not connected"), bConnected ? EUITone::Ok : EUITone::Muted);
    SUI::TextInFont("MCP adapter \xE2\x86\x92 session mode (JSON-RPC over stdio)", EUIFont::Small, EUITone::Faint);
    SUI::Space(4.0f);
    SUI::TextWrapped("One writer at a time: while this editor is open, CLI and agent commands go through it, and land in History with the Agent tag.", EUITone::Muted);
    if (!bConnected)
    {
        SUI::Message(EUITone::Warning, "No agent can connect to this editor yet: that comes with the MCP adapter (roadmap step 8). An agent can already work on the project's files through <Project>CLI -Session -Json.");
    }

    // What it may do without asking
    SUI::Space(6.0f);
    SUI::SectionLabel("Permission");
    int32 Selected = FAgentSession::GetPolicy(Data);
    if (SUI::Segmented("Agent.Policy", FAgentSession::PolicyLabels, Selected, {}, SUI::GetAvailableSize().X))
    {
        FAgentSession::SetPolicy(Editor, Selected);
    }

    // Requests and reads
    SUI::Space(6.0f);
    SUI::TextInFont("No request waiting.", EUIFont::Small, EUITone::Faint);
    SUI::Space(4.0f);
    SUI::SectionLabel("Reads & play control \xC2\xB7 no approval needed");
    SUI::TextInFont("Nothing yet.", EUIFont::Small, EUITone::Faint);
}
