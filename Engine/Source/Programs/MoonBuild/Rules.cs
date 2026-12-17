namespace MoonBuild;

// The rules of the build: what a folder of code is and what it uses
public abstract class Rule;

// A part of the engine or of a game
public abstract class Module : Rule;

// A part for editors and command-line tools only. A game never gets it
public abstract class EditorModule : Module;

// The gameplay module of a project
public abstract class Game : Module;

// A program of the engine, such as the Launcher
public abstract class Program : Module;

// Third-party code, in Engine/ThirdParty/Libraries.cs
public abstract class Library : Rule;
