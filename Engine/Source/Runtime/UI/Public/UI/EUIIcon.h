#pragma once

#include "CoreMinimal.h"

// The icons of the UI. Each value is the character of the icon in the icon font, which is
// merged into the text fonts, so an icon can sit inside any label
//
//     SUI::Button("Build", EUIButton::Primary, EUIIcon::Build);
enum class EUIIcon : uint16
{
    None = 0, // No icon
    Play = 0xE13C, // Start play
    Pause = 0xE12E, // Pause play
    Step = 0xE160, // Advance one frame
    Stop = 0xE167, // Stop play
    Select = 0xE1C3, // The select tool
    Move = 0xE121, // The move tool
    Rotate = 0xE149, // The rotate tool
    Scale = 0xE2EC, // The scale tool
    Entity = 0xE061, // An entity
    Prefab = 0xE529, // A prefab
    Scene = 0xE110, // A scene or level
    Folder = 0xE0D7, // A closed folder
    FolderOpen = 0xE247, // An open folder
    Sprite = 0xE0F6, // An image or sprite
    Sound = 0xE122, // A sound
    Search = 0xE151, // Search
    Reference = 0xE102, // A reference to another object
    Lock = 0xE10B, // Read-only
    Reset = 0xE148, // Reset to the default value
    Agent = 0xE1BB, // An AI agent
    Warning = 0xE193, // A warning
    Check = 0xE06C, // Done or checked
    Package = 0xE129, // A package or build output
    Settings = 0xE154, // Settings
    Plus = 0xE13D, // Add
    Close = 0xE1B2, // Close or remove
    ChevronRight = 0xE06F, // A collapsed tree node
    ChevronDown = 0xE06D, // An expanded tree node
    File = 0xE0C0, // A file
    Build = 0xE0EC, // Build
    Moon = 0xE11E, // The engine
    Documentation = 0xE05F, // Documentation
    Template = 0xE207, // A template
    NewProject = 0xE0D9, // A new project
    Delete = 0xE18E, // Delete
    Copy = 0xE09E, // Copy
    Visible = 0xE0BA, // Visible
    Hidden = 0xE0BB, // Hidden
    Info = 0xE0F9, // Information
    Error = 0xE077, // An error
    Success = 0xE226, // A success
    Filter = 0xE0DC, // Filter
    Terminal = 0xE181, // A command line
    Refresh = 0xE145, // Refresh or rebuild
    ExternalLink = 0xE0B9, // Opens outside the application
    More = 0xE0B6, // More actions
    Code = 0xE093, // Code
    Cancel = 0xE084, // Cancel
    History = 0xE1F5, // History
    Save = 0xE14D, // Save
    Undo = 0xE2A1, // Undo
    Redo = 0xE2A0, // Redo
    Grid = 0xE0E9, // A grid
    Maximize = 0xE112, // Maximize
    Minimize = 0xE11A, // Minimize
    Home = 0xE0F5, // Home
    Star = 0xE176, // Favorite
};
