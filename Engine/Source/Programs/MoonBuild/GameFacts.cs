using System.Text.RegularExpressions;

namespace MoonBuild;

// What the .project file says about the game that players get
class GameFacts
{
    public readonly string Title, Version, Icon, Text;
    public readonly HashSet<string> Scenes;

    /** Whether its content goes into packed files */
    public readonly bool bPacked;

    /** Reads the .project file File, whose format the engine checks */
    public GameFacts(string File)
    {
        Text = System.IO.File.ReadAllText(File);
        string Own = Get("Title");
        Title = Own != "" ? Own : Get("Name");
        Version = Get("Version");
        Icon = Get("Icon").ToLowerInvariant();
        bPacked = !Regex.IsMatch(Text, @"^Packed\s*=\s*false", RegexOptions.Multiline);
        string List = Regex.Match(Text, @"^Scenes\s*=\s*\[(.*?)\]", RegexOptions.Multiline | RegexOptions.Singleline).Groups[1].Value;
        Scenes = [.. Regex.Matches(List, "\"([^\"]+)\"").Select(Each => Each.Groups[1].Value.ToLowerInvariant())];
        if (Scenes.Count > 0)
        {
            Scenes.Add(Get("StartupScene").ToLowerInvariant());
        }
    }

    /** The title as a file name, without the letters that Windows does not take */
    public string FileTitle
    {
        get
        {
            string Name = string.Concat(Title.Select(Each => Path.GetInvalidFileNameChars().Contains(Each) ? ' ' : Each)).Trim(' ', '.');
            return Name != "" ? Regex.Replace(Name, " +", " ") : "Game";
        }
    }

    string Get(string Key) => Regex.Match(Text, $"^{Key}\\s*=\\s*\"((?:[^\"\\\\]|\\\\.)*)\"", RegexOptions.Multiline).Groups[1].Value.Replace("\\\"", "\"").Replace("\\\\", "\\");
}
