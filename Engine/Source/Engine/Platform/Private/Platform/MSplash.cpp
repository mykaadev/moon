#include "Platform/MSplash.h"

#include "Misc/Library/FSystem.h"
#include "Platform/Library/FSplashPicture.h"
#include "Threading/MMutex.h"

#include <string>
#include <thread>

#if defined(_WIN32)
    #include <windows.h>
#endif

// What the program tells the splash, and the thread of its window
struct FSplashState final
{
    /** What the splash says, as it opened */
    FSplashDesc Desc;

    /** Guards Step and Progress */
    MMutex Mutex;

    /** What the program does now */
    FString Step = "Starting";

    /** How much of the start is done, from 0 to 1 */
    float Progress = 0.0f;

#if defined(_WIN32)
    /** Set when the splash must close */
    HANDLE Closing = nullptr;
#endif

    /** The thread that draws the window */
    std::thread Thread;
};

#if defined(_WIN32)

// The window of a splash, on its own thread: it paints the picture, then the text over it with the fonts of Windows
class MSplashWindow final
{
public: // Functions
    /** Constructor. Opens the window in the middle of the screen that has the mouse */
    explicit MSplashWindow(FSplashState& InState);

    /** Closes the window */
    ~MSplashWindow();

    MSplashWindow(const MSplashWindow&) = delete;
    MSplashWindow& operator=(const MSplashWindow&) = delete;

    /** Draws until the splash closes */
    void Run();

private: // Functions
    /** Text as Windows wants it */
    [[nodiscard]] static std::wstring ToWide(FStringView Text);

    /** A font Size points high */
    [[nodiscard]] HFONT MakeFont(const wchar_t* Name, int32 Weight, float Size) const;

    /** Writes Text at X on the line Y, in points, in Color, 0xRRGGBB; Align is TA_LEFT or TA_RIGHT. Gives its width, in points */
    float Write(HFONT Font, FStringView Text, float X, float Y, uint32 Color, UINT Align = TA_LEFT);

    /** The width of Text, in points */
    [[nodiscard]] float Measure(HFONT Font, FStringView Text);

    /** Draws the splash as it is now, and shows it */
    void Paint();

    /** Writes the name of the engine beside the moon, its letters rising one after the other */
    void WriteName(float X, float Seconds);

private: // Variables
    /** What the program tells */
    FSplashState& State;

    /** The window */
    HWND Window = nullptr;

    /** Where the picture and the text come together, before they show */
    HDC Canvas = nullptr;
    HBITMAP Bitmap = nullptr;

    /** The pixels of Canvas */
    uint32* Pixels = nullptr;

    /** The fonts of the name, the labels, the title, the words after it and the step */
    HFONT NameFont = nullptr;
    HFONT LabelFont = nullptr;
    HFONT TitleFont = nullptr;
    HFONT TextFont = nullptr;
    HFONT StepFont = nullptr;

    /** The fonts this process got from the program */
    TArray<HANDLE> FontFiles;

    /** The picture behind the text */
    FSplashPictureData Picture;

    /** When the splash opened */
    uint64 Start = 0;

    /** The progress as it shows, which glides to the true one */
    float ShownProgress = 0.0f;

    /** False when the user wants no moving pictures from Windows */
    bool bMoves = true;
};

MSplashWindow::MSplashWindow(FSplashState& InState)
    : State(InState)
    , Start(FSystem::GetMonotonicNanoseconds())
{
    for (const TArrayView<const uint8> File : State.Desc.Fonts)
    {
        DWORD Count = 0;
        FontFiles.Add(AddFontMemResourceEx(const_cast<uint8*>(File.GetData()), static_cast<DWORD>(File.Num()), nullptr, &Count));
    }
    BOOL bAnimates = TRUE;
    SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &bAnimates, 0);
    bMoves = bAnimates != FALSE;

    POINT Mouse;
    GetCursorPos(&Mouse);
    MONITORINFO Screen;
    Screen.cbSize = sizeof(Screen);
    GetMonitorInfoW(MonitorFromPoint(Mouse, MONITOR_DEFAULTTONEAREST), &Screen);

    WNDCLASSEXW Class;
    Class.cbSize = sizeof(Class);
    Class.lpfnWndProc = &DefWindowProcW;
    Class.hInstance = GetModuleHandleW(nullptr);
    Class.hCursor = LoadCursorW(nullptr, reinterpret_cast<LPCWSTR>(IDC_APPSTARTING));
    Class.lpszClassName = L"MoonSplash";
    RegisterClassExW(&Class);

    // It opens on its screen first, which tells the scale, then takes its size
    const std::wstring Title = ToWide(State.Desc.Title);
    Window = CreateWindowExW(WS_EX_TOOLWINDOW, Class.lpszClassName, Title.c_str(), WS_POPUP, Screen.rcWork.left, Screen.rcWork.top, 1, 1, nullptr,
        nullptr, Class.hInstance, nullptr);
    Picture = FSplashPicture::Make(static_cast<float>(GetDpiForWindow(Window)) / 96.0f);

    BITMAPINFO Info;
    Info.bmiHeader.biSize = sizeof(Info.bmiHeader);
    Info.bmiHeader.biWidth = Picture.Width;
    Info.bmiHeader.biHeight = -Picture.Height;
    Info.bmiHeader.biPlanes = 1;
    Info.bmiHeader.biBitCount = 32;
    Info.bmiHeader.biCompression = BI_RGB;
    Canvas = CreateCompatibleDC(nullptr);
    void* Bits = nullptr;
    Bitmap = CreateDIBSection(Canvas, &Info, DIB_RGB_COLORS, &Bits, nullptr, 0);
    Pixels = static_cast<uint32*>(Bits);
    SelectObject(Canvas, Bitmap);
    SetBkMode(Canvas, TRANSPARENT);
    NameFont = MakeFont(L"Inter SemiBold", FW_SEMIBOLD, 44.0f);
    LabelFont = MakeFont(L"Inter SemiBold", FW_SEMIBOLD, 10.5f);
    TitleFont = MakeFont(L"Inter SemiBold", FW_SEMIBOLD, 12.0f);
    TextFont = MakeFont(L"Inter", FW_NORMAL, 12.0f);
    StepFont = MakeFont(L"JetBrains Mono", FW_NORMAL, 11.0f);

    // The first picture is there before the window is
    Paint();
    const int32 Left = (Screen.rcWork.left + Screen.rcWork.right - Picture.Width) / 2;
    const int32 Top = (Screen.rcWork.top + Screen.rcWork.bottom - Picture.Height) / 2;
    SetWindowPos(Window, HWND_TOP, Left, Top, Picture.Width, Picture.Height, SWP_SHOWWINDOW);
}

MSplashWindow::~MSplashWindow()
{
    DestroyWindow(Window);
    DeleteDC(Canvas);
    DeleteObject(Bitmap);
    for (const HFONT Font : {NameFont, LabelFont, TitleFont, TextFont, StepFont})
    {
        DeleteObject(Font);
    }
    for (const HANDLE File : FontFiles)
    {
        RemoveFontMemResourceEx(File);
    }
}

void MSplashWindow::Run()
{
    // A picture about 60 times a second, and at once the end when the program is ready
    while (MsgWaitForMultipleObjects(1, &State.Closing, FALSE, 16, QS_ALLINPUT) != WAIT_OBJECT_0)
    {
        MSG Message;
        while (PeekMessageW(&Message, nullptr, 0, 0, PM_REMOVE))
        {
            DispatchMessageW(&Message);
        }
        Paint();
    }
}

void MSplashWindow::Paint()
{
    FString Step;
    float Progress = 0.0f;
    {
        MScopeLock Lock(State.Mutex);
        Step = State.Step;
        Progress = State.Progress;
    }
    ShownProgress = bMoves ? FMath::Lerp(ShownProgress, Progress, 0.2f) : Progress;

    // Without movement it is the finished picture from the start
    const float Seconds = bMoves ? static_cast<float>(FSystem::GetSecondsSince(Start)) : 4.0f;
    static constexpr float MoonSize = 50.0f;
    static constexpr float MoonGap = 12.0f;
    const float Left = (static_cast<float>(FSplashPictureData::DesignWidth) - MoonSize - MoonGap - Measure(NameFont, "moon")) * 0.5f;
    GdiFlush();
    FSplashPicture::Draw(Picture, TArrayView<uint32>(Pixels, Picture.Width * Picture.Height), Seconds, ShownProgress, Left + MoonSize * 0.5f);
    WriteName(Left + MoonSize + MoonGap, Seconds);
    Write(LabelFont, State.Desc.Kind, 14.0f, 20.0f, 0xA9C2F8);
    Write(LabelFont, State.Desc.Corner, 586.0f, 20.0f, 0x5C6370, TA_RIGHT);
    const float TitleWidth = Write(TitleFont, State.Desc.Title, 14.0f, 217.0f, 0xE4E7EC);
    Write(TextFont, State.Desc.Detail, 14.0f + TitleWidth + 6.0f, 217.0f, 0x858D9B);
    Write(StepFont, Step, 14.0f, 235.0f, 0xA0A7B4);
    Write(StepFont, FString::Format("{} %", static_cast<int32>(ShownProgress * 100.0f)), 586.0f, 235.0f, 0xA0A7B4, TA_RIGHT);

    const HDC Screen = GetDC(Window);
    BitBlt(Screen, 0, 0, Picture.Width, Picture.Height, Canvas, 0, 0, SRCCOPY);
    ReleaseDC(Window, Screen);
}

void MSplashWindow::WriteName(float X, float Seconds)
{
    static constexpr FStringView Letters[] = {"m", "o", "o", "n"};
    for (int32 Index = 0; Index < 4; ++Index)
    {
        const float Shown = FSplashPicture::Ease((Seconds - 0.2f - static_cast<float>(Index) * 0.08f) / 0.35f);
        if (Shown > 0.0f)
        {
            Write(NameFont, Letters[Index], X, 138.5f + (1.0f - Shown) * 10.0f, FSplashPicture::Mix(0x15181E, 0xE4E7EC, Shown));
        }
        X += Measure(NameFont, Letters[Index]);
    }
}

float MSplashWindow::Write(HFONT Font, FStringView Text, float X, float Y, uint32 Color, UINT Align)
{
    const std::wstring Wide = ToWide(Text);
    SelectObject(Canvas, Font);
    SetTextAlign(Canvas, Align | TA_BASELINE);
    SetTextColor(Canvas, RGB(Color >> 16, (Color >> 8) & 0xFF, Color & 0xFF));
    TextOutW(Canvas, FMath::RoundToInt(X * Picture.Scale), FMath::RoundToInt(Y * Picture.Scale), Wide.c_str(), static_cast<int>(Wide.size()));
    return Measure(Font, Text);
}

float MSplashWindow::Measure(HFONT Font, FStringView Text)
{
    const std::wstring Wide = ToWide(Text);
    SIZE Size;
    SelectObject(Canvas, Font);
    GetTextExtentPoint32W(Canvas, Wide.c_str(), static_cast<int>(Wide.size()), &Size);
    return static_cast<float>(Size.cx) / Picture.Scale;
}

HFONT MSplashWindow::MakeFont(const wchar_t* Name, int32 Weight, float Size) const
{
    return CreateFontW(-FMath::RoundToInt(Size * Picture.Scale), 0, 0, 0, Weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
        CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, Name);
}

std::wstring MSplashWindow::ToWide(FStringView Text)
{
    std::wstring Wide(static_cast<size_t>(Text.Len()), L'\0');
    Wide.resize(static_cast<size_t>(MultiByteToWideChar(CP_UTF8, 0, Text.GetData(), Text.Len(), Wide.data(), Text.Len())));
    return Wide;
}

#endif

TUniquePtr<MSplash> MSplash::Open([[maybe_unused]] const FSplashDesc& Desc)
{
#if defined(_WIN32)
    // Before the first window, as the windows of the program must be sharp on every screen too
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    return TUniquePtr<MSplash>(new MSplash(Desc));
#else
    return nullptr;
#endif
}

MSplash::MSplash(const FSplashDesc& Desc)
    : State(MakeUnique<FSplashState>())
{
    State->Desc = Desc;
#if defined(_WIN32)
    State->Closing = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    State->Thread = std::thread([Shared = State.Get()]()
    {
        MSplashWindow Window(*Shared);
        Window.Run();
    });
#endif
}

MSplash::~MSplash()
{
#if defined(_WIN32)
    SetEvent(State->Closing);
    State->Thread.join();
    CloseHandle(State->Closing);
#endif
}

void MSplash::SetStep(FStringView Text, float Progress)
{
    MScopeLock Lock(State->Mutex);
    State->Step = FString(Text);
    State->Progress = Progress;
}
