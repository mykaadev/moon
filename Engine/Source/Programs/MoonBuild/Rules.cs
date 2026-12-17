namespace MoonBuild;

// The rules of the build: what a folder of code is, and what it uses. A folder Source/<Group>/<Name> holds its rule in
// <Name>.cs. Its sources, tests, shaders and content are found by their folders
//
//     class Atmosphere : Module
//     {
//         string[] Dependencies = ["World", "Rendering"];
//     }
public abstract class Rule;

// A part of the engine or of a game
public abstract class Module : Rule;

// A part for editors and command-line tools only. A game never gets it
public abstract class EditorModule : Module;

// The gameplay module of a project
public abstract class Game : Module;

// A program of the engine, such as the Launcher
public abstract class Program : Module;

// Code of others, in Engine/ThirdParty/Libraries.cs. It may set these fields:
//
//     string   Address         the archive, or the folder on the web that Files are in
//     string   Hash            the SHA256 of the archive
//     string[] Files           "path hash" for each file, when there is no archive
//     string[] Sources         what to compile, such as "src/*.c"; "src/**/*.c" looks in all folders below too
//     string[] Without         what to leave out of them
//     string[] Code            a file to compile that the library asks its user to write: its name, then its lines
//     string[] Include         the folders of its headers
//     string[] PrivateInclude  folders only its own files see
//     string[] Defines         for its own files, and for those that use it
//     string[] PrivateDefines  for its own files
//     string[] Flags           for its own files; {Folder} is where its files are
//     string[] System          the libraries of Windows it needs
//     string[] Dependencies    other libraries its own files need
public abstract class Library : Rule;
