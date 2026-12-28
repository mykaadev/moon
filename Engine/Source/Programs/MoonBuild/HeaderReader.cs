using System.Text.RegularExpressions;

namespace MoonBuild;

// A property that a header marks with MPROPERTY
class HeaderMember
{
    public string Name = "";

    /** What its MPROPERTY says, each as written */
    public List<string> Specifiers = [];

    /** The comment above it, on one line, or empty */
    public string Comment = "";

    /** The #if it sits in, or null */
    public string? Condition;
}

// A class or struct that a header defines
class HeaderType
{
    /** Its own name, and the name code outside it uses, such as Outer::FInner */
    public string Name = "";
    public string Qualified = "";

    public string File = "";

    /** The names of its bases, as written, without template arguments */
    public List<string> Bases = [];

    /** What its MSTRUCT says, each as written; null without MSTRUCT */
    public List<string>? Specifiers;

    public List<HeaderMember> Members = [];

    /** True for a class template, which reflection cannot describe */
    public bool bTemplate;

    /** True for a type inside another type, not for one in a namespace */
    public bool bInner;

    /** The #if it sits in, or null */
    public string? Condition;
}

// An enum that a header defines, which code outside it can name
class HeaderEnum
{
    public string Name = "";
    public string Qualified = "";
    public string File = "";
    public List<string> Values = [];

    /** The #if each value sits in, or null */
    public List<string?> ValueConditions = [];

    /** The #if it sits in, or null */
    public string? Condition;
}

// What one header defines: its types, enums and marked members
class HeaderFacts
{
    public List<HeaderType> Types = [];
    public List<HeaderEnum> Enums = [];
}

// Reads the types, enums and MPROPERTY members of C++ headers, without a compiler
static class HeaderReader
{
    /** What each header read so far defines */
    static readonly Dictionary<string, HeaderFacts> Read = [];

    readonly record struct Token(string Text, int Line, int Start, int End);

    /** What the header File defines, read once */
    public static HeaderFacts Get(string File)
    {
        if (!Read.TryGetValue(File, out HeaderFacts? Facts))
        {
            Facts = Parse(File, System.IO.File.ReadAllText(File));
            Read[File] = Facts;
        }
        return Facts;
    }

    /** What Text, the header File, defines */
    public static HeaderFacts Parse(string File, string Text)
    {
        HeaderFacts Facts = new();
        if (!Text.Contains("MPROPERTY") && !Text.Contains("MSTRUCT") && !Text.Contains("enum") && !Text.Contains("class ") && !Text.Contains("struct "))
        {
            return Facts;
        }
        List<(int Line, string Text)> Directives = [];
        string Clean = Blank(Text, Directives);
        List<Token> Tokens = Split(Clean);
        new Parser(File, Text, Clean, Tokens, Facts, GetConditions(Directives, Clean.Count(Each => Each == '\n') + 2)).Run();
        return Facts;
    }

    /** The #if conditions that hold on each line, joined with &&, or null where none does */
    static string?[] GetConditions(List<(int Line, string Text)> Directives, int LineCount)
    {
        string?[] Conditions = new string?[LineCount];
        // Each open #if: the conditions of its earlier branches, which fail, and its branch's own, if any
        List<(List<string> Failed, string? Holds)> Open = [];
        int Line = 1;
        for (int Index = 0; Index <= Directives.Count; ++Index)
        {
            List<string> Parts = [];
            foreach ((List<string> Failed, string? Holds) in Open)
            {
                Parts.AddRange(Failed.Select(Each => $"!({Each})"));
                if (Holds != null)
                {
                    Parts.Add($"({Holds})");
                }
            }
            int Until = Math.Min(Index < Directives.Count ? Directives[Index].Line : LineCount, LineCount);
            for (; Line < Until; ++Line)
            {
                Conditions[Line] = Parts.Count > 0 ? string.Join(" && ", Parts) : null;
            }
            if (Index == Directives.Count)
            {
                break;
            }
            string Directive = Directives[Index].Text;
            int Space = Directive.IndexOf(' ');
            string Kind = Space < 0 ? Directive : Directive[..Space], Rest = Space < 0 ? "" : Directive[(Space + 1)..];
            if (Kind is "if" or "ifdef" or "ifndef")
            {
                // An include guard holds everywhere, so it adds nothing
                bool bGuard = Kind == "ifndef" && Index + 1 < Directives.Count && Directives[Index + 1].Text == $"define {Rest}";
                Open.Add(([], bGuard ? null : Kind == "if" ? Rest : Kind == "ifdef" ? $"defined({Rest})" : $"!defined({Rest})"));
            }
            else if ((Kind == "elif" || Kind == "else") && Open.Count > 0)
            {
                (List<string> Failed, string? Holds) = Open[^1];
                List<string> Now = [.. Failed];
                if (Holds != null)
                {
                    Now.Add(Holds);
                }
                Open[^1] = (Now, Kind == "elif" ? Rest : null);
            }
            else if (Kind == "endif" && Open.Count > 0)
            {
                Open.RemoveAt(Open.Count - 1);
            }
        }
        return Conditions;
    }

    /** Text with comments, preprocessor lines and string contents' newlines kept as they are but blanked; each preprocessor line goes to Directives */
    static string Blank(string Text, List<(int Line, string Text)> Directives)
    {
        char[] Chars = Text.ToCharArray();
        int Counted = 0, Lines = 1;
        int Index = 0;
        bool bLineStart = true;
        while (Index < Chars.Length)
        {
            char Each = Chars[Index];
            char Next = Index + 1 < Chars.Length ? Chars[Index + 1] : '\0';
            if (Each == '/' && Next == '/')
            {
                while (Index < Chars.Length && Chars[Index] != '\n')
                {
                    Chars[Index++] = ' ';
                }
            }
            else if (Each == '/' && Next == '*')
            {
                while (Index < Chars.Length && !(Chars[Index] == '*' && Index + 1 < Chars.Length && Chars[Index + 1] == '/'))
                {
                    Chars[Index] = Chars[Index] == '\n' ? '\n' : ' ';
                    ++Index;
                }
                if (Index < Chars.Length)
                {
                    Chars[Index++] = ' ';
                    Chars[Index++] = ' ';
                }
            }
            else if (Each == '#' && bLineStart)
            {
                // A preprocessor line, with its continuations, kept without comments
                for (; Counted < Index; ++Counted)
                {
                    Lines += Chars[Counted] == '\n' ? 1 : 0;
                }
                int Start = Index;
                while (Index < Chars.Length && Chars[Index] != '\n')
                {
                    if (Chars[Index] == '\\' && Index + 1 < Chars.Length && Chars[Index + 1] == '\n')
                    {
                        Chars[Index++] = ' ';
                    }
                    else if (Chars[Index] == '\\' && Index + 2 < Chars.Length && Chars[Index + 1] == '\r' && Chars[Index + 2] == '\n')
                    {
                        Chars[Index++] = ' ';
                        Chars[Index++] = ' ';
                    }
                    Chars[Index] = Chars[Index] == '\n' ? '\n' : ' ';
                    ++Index;
                }
                string Directive = Regex.Replace(Text[(Start + 1)..Index], @"\\\r?\n|/\*.*?\*/|//.*", " ");
                Directives.Add((Lines, Regex.Replace(Directive, @"\s+", " ").Trim()));
            }
            else if (Each == '"' && Index > 0 && Chars[Index - 1] == 'R')
            {
                // A raw string: its text becomes spaces, as it may hold quotes and brackets
                int Open = Array.IndexOf(Chars, '(', Index);
                string Close = ")" + new string(Chars, Index + 1, Math.Max(0, Open - Index - 1)) + "\"";
                int End = Open < 0 ? -1 : new string(Chars).IndexOf(Close, Open, StringComparison.Ordinal);
                if (End < 0)
                {
                    ++Index;
                    continue;
                }
                for (int Inside = Index + 1; Inside < End + Close.Length - 1; ++Inside)
                {
                    Chars[Inside] = Chars[Inside] == '\n' ? '\n' : ' ';
                }
                Index = End + Close.Length;
                bLineStart = false;
                continue;
            }
            else if (Each == '\'' && Index > 0 && char.IsLetterOrDigit(Chars[Index - 1]))
            {
                // A digit separator, such as 60'000
                ++Index;
                continue;
            }
            else if (Each == '"' || Each == '\'')
            {
                // Skip a string or a character
                ++Index;
                while (Index < Chars.Length && Chars[Index] != Each && Chars[Index] != '\n')
                {
                    Index += Chars[Index] == '\\' ? 2 : 1;
                }
                ++Index;
                bLineStart = false;
                continue;
            }
            else
            {
                if (Each == '\n')
                {
                    bLineStart = true;
                }
                else if (!char.IsWhiteSpace(Each))
                {
                    bLineStart = false;
                }
                ++Index;
                continue;
            }
            bLineStart = Index > 0 && Chars[Index - 1] == '\n';
        }
        return new string(Chars);
    }

    /** The tokens of Text: names, numbers, strings and single marks, with :: as one */
    static List<Token> Split(string Text)
    {
        List<Token> Tokens = [];
        int Line = 1;
        int Index = 0;
        while (Index < Text.Length)
        {
            char Each = Text[Index];
            if (Each == '\n')
            {
                ++Line;
                ++Index;
            }
            else if (char.IsWhiteSpace(Each))
            {
                ++Index;
            }
            else if (char.IsLetterOrDigit(Each) || Each == '_')
            {
                int Start = Index;
                while (Index < Text.Length && (char.IsLetterOrDigit(Text[Index]) || Text[Index] == '_' || ((Text[Index] == '.' || Text[Index] == '\'') && char.IsDigit(Text[Start]))))
                {
                    ++Index;
                }
                Tokens.Add(new Token(Text[Start..Index], Line, Start, Index));
            }
            else if (Each == '"' || Each == '\'')
            {
                int Start = Index++;
                while (Index < Text.Length && Text[Index] != Each && Text[Index] != '\n')
                {
                    Index += Text[Index] == '\\' ? 2 : 1;
                }
                ++Index;
                Tokens.Add(new Token(Text[Start..Math.Min(Index, Text.Length)], Line, Start, Math.Min(Index, Text.Length)));
            }
            else if (Each == ':' && Index + 1 < Text.Length && Text[Index + 1] == ':')
            {
                Tokens.Add(new Token("::", Line, Index, Index + 2));
                Index += 2;
            }
            else
            {
                Tokens.Add(new Token(Each.ToString(), Line, Index, Index + 1));
                ++Index;
            }
        }
        return Tokens;
    }

    // Walks the tokens of one header with a stack of namespaces and classes
    sealed class Parser(string File, string Written, string Text, List<Token> Tokens, HeaderFacts Facts, string?[] Conditions)
    {
        sealed class Scope
        {
            public HeaderType? Type;
            public string Name = "";
            public bool bPublic = true;
            public bool bReachable = true;
        }

        readonly List<Scope> Scopes = [new Scope()];
        int Place;
        bool bTemplate;

        string At(int Offset = 0) => Place + Offset < Tokens.Count ? Tokens[Place + Offset].Text : "";

        /** The #if that the token at Place sits in, or null */
        string? GetCondition() => Place < Tokens.Count && Tokens[Place].Line < Conditions.Length ? Conditions[Tokens[Place].Line] : null;

        public void Run()
        {
            while (Place < Tokens.Count)
            {
                Step();
            }
        }

        void Step()
        {
            string Each = At();
            Scope Current = Scopes[^1];
            switch (Each)
            {
            case "template":
                ++Place;
                if (At() == "<")
                {
                    SkipAngles();
                }
                bTemplate = true;
                return;
            case "namespace":
                ReadNamespace();
                return;
            case "class":
            case "struct":
            case "union":
                ReadClass();
                return;
            case "enum":
                ReadEnum(Current);
                return;
            case "friend":
            case "using":
            case "typedef":
                SkipStatement();
                return;
            case "public":
            case "protected":
            case "private":
                if (At(1) == ":")
                {
                    Current.bPublic = Each == "public";
                    Place += 2;
                    return;
                }
                break;
            case "MPROPERTY":
                ReadMember(Current);
                return;
            case "extern":
                if (At(1).StartsWith('"') && At(2) == "{")
                {
                    Place += 3;
                    Scopes.Add(new Scope { Name = "", bReachable = Current.bReachable });
                    return;
                }
                break;
            case "{":
                SkipBalanced("{", "}");
                bTemplate = false;
                return;
            case "}":
                if (Scopes.Count > 1)
                {
                    Scopes.RemoveAt(Scopes.Count - 1);
                }
                ++Place;
                bTemplate = false;
                return;
            case "(":
                SkipBalanced("(", ")");
                return;
            case "[":
                SkipBalanced("[", "]");
                return;
            case ";":
                bTemplate = false;
                break;
            }
            ++Place;
        }

        void ReadNamespace()
        {
            ++Place;
            List<string> Names = [];
            while (Place < Tokens.Count && At() != "{" && At() != ";" && At() != "=")
            {
                if (At() != "::")
                {
                    Names.Add(At());
                }
                ++Place;
            }
            if (At() != "{")
            {
                SkipStatement();
                return;
            }
            ++Place;
            Scope Outer = Scopes[^1];
            Scopes.Add(new Scope { Name = string.Join("::", Names), bReachable = Outer.bReachable && Names.Count > 0 });
        }

        void ReadClass()
        {
            bool bClass = At() == "class";
            bool bIsTemplate = bTemplate;
            bTemplate = false;
            ++Place;
            List<string>? Specifiers = null;
            string Name = "";
            while (Place < Tokens.Count)
            {
                string Each = At();
                if (Each == "MSTRUCT" && At(1) == "(")
                {
                    ++Place;
                    Specifiers = ReadArguments();
                }
                else if (Each == "alignas" && At(1) == "(")
                {
                    ++Place;
                    SkipBalanced("(", ")");
                }
                else if (Each == "[" && At(1) == "[")
                {
                    SkipBalanced("[", "]");
                }
                else if (IsName(Each) && Each != "final")
                {
                    Name = Each;
                    ++Place;
                    if (At() == "<")
                    {
                        // A specialization of a template; reflection skips it
                        SkipAngles();
                        bIsTemplate = true;
                    }
                }
                else if (Each == "final" || Each == "::")
                {
                    ++Place;
                }
                else
                {
                    break;
                }
            }
            List<string> Bases = [];
            if (At() == ":")
            {
                ++Place;
                Bases = ReadBases();
            }
            if (At() != "{" || Name == "")
            {
                // A declaration or a use of the type, not its definition
                return;
            }
            string? Condition = GetCondition();
            ++Place;
            Scope Outer = Scopes[^1];
            string Qualified = string.Join("::", Scopes.Select(Each => Each.Name).Where(Each => Each != "").Append(Name));
            HeaderType Type = new() { Name = Name, Qualified = Qualified, File = File, Bases = Bases, Specifiers = Specifiers, bTemplate = bIsTemplate || Scopes.Any(Each => Each.Type?.bTemplate == true), bInner = Scopes.Any(Each => Each.Type != null), Condition = Condition };
            bool bReachable = Outer.bReachable && Outer.bPublic;
            if (Outer.bReachable)
            {
                Facts.Types.Add(Type);
            }
            Scopes.Add(new Scope { Type = Type, Name = Name, bPublic = !bClass, bReachable = bReachable });
        }

        List<string> ReadBases()
        {
            List<string> Bases = [];
            string Last = "";
            while (Place < Tokens.Count && At() != "{" && At() != ";")
            {
                string Each = At();
                if (Each == "<")
                {
                    SkipAngles();
                    continue;
                }
                if (Each == ",")
                {
                    Bases.Add(Last);
                    Last = "";
                }
                else if (IsName(Each) && Each is not ("public" or "protected" or "private" or "virtual"))
                {
                    Last = Each;
                }
                ++Place;
            }
            if (Last != "")
            {
                Bases.Add(Last);
            }
            return Bases;
        }

        void ReadEnum(Scope Current)
        {
            ++Place;
            if (At() is "class" or "struct")
            {
                ++Place;
            }
            if (At() == "[" && At(1) == "[")
            {
                SkipBalanced("[", "]");
            }
            string Name = IsName(At()) ? At() : "";
            if (Name != "")
            {
                ++Place;
            }
            while (Place < Tokens.Count && At() != "{" && At() != ";")
            {
                ++Place;
            }
            if (At() != "{")
            {
                return;
            }
            string? Condition = GetCondition();
            ++Place;
            List<string> Values = [];
            List<string?> ValueConditions = [];
            bool bExpectName = true;
            int Depth = 0;
            while (Place < Tokens.Count && !(Depth == 0 && At() == "}"))
            {
                string Each = At();
                if (Each is "(" or "[" or "{")
                {
                    ++Depth;
                }
                else if (Each is ")" or "]" or "}")
                {
                    --Depth;
                }
                else if (Depth == 0 && Each == ",")
                {
                    bExpectName = true;
                }
                else if (Depth == 0 && bExpectName && IsName(Each))
                {
                    Values.Add(Each);
                    ValueConditions.Add(GetCondition());
                    bExpectName = false;
                }
                ++Place;
            }
            ++Place;
            bTemplate = false;
            if (Name != "" && Current.bReachable && Current.bPublic && Current.Type?.bTemplate != true)
            {
                string Qualified = string.Join("::", Scopes.Select(Each => Each.Name).Where(Each => Each != "").Append(Name));
                Facts.Enums.Add(new HeaderEnum { Name = Name, Qualified = Qualified, File = File, Values = Values, ValueConditions = ValueConditions, Condition = Condition });
            }
        }

        void ReadMember(Scope Current)
        {
            int Line = Tokens[Place].Line;
            string Comment = ReadComment(Tokens[Place].Start);
            ++Place;
            List<string> Specifiers = At() == "(" ? ReadArguments() : [];
            string Name = "";
            int NameLine = Line;
            int Depth = 0;
            bool bDone = false;
            while (Place < Tokens.Count)
            {
                string Each = At();
                if (Depth == 0 && Each == ";")
                {
                    break;
                }
                if (Depth == 0 && Each is "=" or "{" or ":" or "[")
                {
                    bDone = true;
                }
                if (Each is "(" or "[" or "{" || (Each == "<" && !bDone))
                {
                    ++Depth;
                }
                else if (Each is ")" or "]" or "}" || (Each == ">" && !bDone))
                {
                    --Depth;
                }
                else if (Depth == 0 && !bDone && IsName(Each))
                {
                    Name = Each;
                    NameLine = Tokens[Place].Line;
                }
                ++Place;
            }
            if (Current.Type == null)
            {
                throw new BuildException($"{File}({Line}): MPROPERTY must be on a member of a class or struct.");
            }
            if (Name == "")
            {
                throw new BuildException($"{File}({Line}): the build cannot find the member's name after MPROPERTY.");
            }
            Current.Type.Members.Add(new HeaderMember { Name = Name, Specifiers = Specifiers, Comment = Comment, Condition = NameLine < Conditions.Length ? Conditions[NameLine] : null });
        }

        /** The text of the doc comment that ends right before End, on one line; empty without one */
        string ReadComment(int End)
        {
            string Before = Written[..End].TrimEnd();
            int Start = Before.EndsWith("*/") ? Before.LastIndexOf("/*", StringComparison.Ordinal) : -1;
            if (Start < 0 || !Before[Start..].StartsWith("/**") || Before.Length - Start < 5)
            {
                return "";
            }
            IEnumerable<string> Lines = Before[(Start + 3)..^2].Split('\n').Select(Each => Each.Trim().TrimStart('*').Trim());
            return string.Join(' ', Lines.Where(Each => Each != ""));
        }

        /** The arguments of the brackets at Place, each as written, and moves past them */
        List<string> ReadArguments()
        {
            List<string> Arguments = [];
            int Open = Place;
            int Depth = 0;
            int Start = Tokens[Place].End;
            for (; Place < Tokens.Count; ++Place)
            {
                string Each = At();
                if (Each == "(")
                {
                    ++Depth;
                }
                else if (Each == ")")
                {
                    if (--Depth == 0)
                    {
                        break;
                    }
                }
                else if (Each == "," && Depth == 1)
                {
                    Arguments.Add(Text[Start..Tokens[Place].Start].Trim());
                    Start = Tokens[Place].End;
                }
            }
            if (Place >= Tokens.Count)
            {
                throw new BuildException($"{File}({Tokens[Open].Line}): a bracket is not closed.");
            }
            string Last = Text[Start..Tokens[Place].Start].Trim();
            if (Last != "")
            {
                Arguments.Add(Last);
            }
            ++Place;
            return [.. Arguments.Select(Squeeze)];
        }

        /** Each run of spaces and line breaks outside strings as one space */
        static string Squeeze(string Argument)
        {
            System.Text.StringBuilder Result = new();
            char Quote = '\0';
            for (int Index = 0; Index < Argument.Length; ++Index)
            {
                char Each = Argument[Index];
                if (Quote != '\0')
                {
                    Result.Append(Each);
                    if (Each == '\\' && Index + 1 < Argument.Length)
                    {
                        Result.Append(Argument[++Index]);
                    }
                    else if (Each == Quote)
                    {
                        Quote = '\0';
                    }
                }
                else if (char.IsWhiteSpace(Each))
                {
                    if (Result.Length > 0 && Result[^1] != ' ')
                    {
                        Result.Append(' ');
                    }
                }
                else
                {
                    Quote = Each is '"' or '\'' ? Each : '\0';
                    Result.Append(Each);
                }
            }
            return Result.ToString().Trim();
        }

        void SkipBalanced(string Open, string Close)
        {
            int Depth = 0;
            for (; Place < Tokens.Count; ++Place)
            {
                if (At() == Open)
                {
                    ++Depth;
                }
                else if (At() == Close && --Depth == 0)
                {
                    ++Place;
                    return;
                }
            }
        }

        /** Skips a template's angle brackets, which may hold brackets and further angles */
        void SkipAngles()
        {
            int Depth = 0;
            for (; Place < Tokens.Count; ++Place)
            {
                string Each = At();
                if (Each == "(")
                {
                    SkipBalanced("(", ")");
                    --Place;
                }
                else if (Each == "<")
                {
                    ++Depth;
                }
                else if (Each == ">" && --Depth == 0)
                {
                    ++Place;
                    return;
                }
                else if (Each is ";" or "{")
                {
                    return;
                }
            }
        }

        void SkipStatement()
        {
            int Depth = 0;
            for (; Place < Tokens.Count; ++Place)
            {
                string Each = At();
                if (Each == "{" && Depth == 0 && Place > 0 && Tokens[Place - 1].Text is ")" or "const" or "noexcept" or "override")
                {
                    // A friend function's body ends it
                    SkipBalanced("{", "}");
                    bTemplate = false;
                    return;
                }
                if (Each is "(" or "[" or "{")
                {
                    ++Depth;
                }
                else if (Each is ")" or "]" or "}")
                {
                    if (--Depth < 0)
                    {
                        return;
                    }
                }
                else if (Each == ";" && Depth == 0)
                {
                    ++Place;
                    bTemplate = false;
                    return;
                }
            }
        }

        static bool IsName(string Each) => Each.Length > 0 && (char.IsLetter(Each[0]) || Each[0] == '_');
    }
}
