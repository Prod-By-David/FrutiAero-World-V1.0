using System.Diagnostics;

namespace FrutiLauncher;

/// <summary>
/// Console launcher for FrutiAero World HD (like the little launchers games shipped with in 2008).
/// Edits settings.json and starts the game. Run with --play to skip the menu.
/// </summary>
internal static class Program
{
    private static readonly (int W, int H)[] Resolutions = { (1280, 720), (1600, 900), (1920, 1080), (2560, 1440) };
    private static readonly string[] QualityNames = { "Low", "Medium", "High" };

    private static int Main(string[] args)
    {
        string? root = FindRoot();
        if (root is null)
        {
            Console.Error.WriteLine("Could not find the game folder (settings.json + scripts/main.lua). Run the launcher from the repository.");
            return 1;
        }

        string settingsPath = Path.Combine(root, "settings.json");
        GameSettings settings = GameSettings.Load(settingsPath);
        settings.Clamp();

        if (args.Contains("--reset"))
        {
            settings = new GameSettings();
            settings.Save(settingsPath);
            Console.WriteLine("Settings reset to defaults.");
        }

        if (args.Contains("--play"))
        {
            return Launch(root, settings, settingsPath);
        }

        while (true)
        {
            Console.Clear();
            Console.WriteLine("=== FrutiAero World HD - launcher ===\n");
            Console.WriteLine($" 1) Resolution : {settings.Width}x{settings.Height}");
            Console.WriteLine($" 2) Fullscreen : {OnOff(settings.Fullscreen)}");
            Console.WriteLine($" 3) Quality    : {QualityNames[settings.Quality]}");
            Console.WriteLine($" 4) Music      : {OnOff(settings.Music)}");
            Console.WriteLine($" 5) VSync      : {OnOff(settings.Vsync)}");
            Console.WriteLine($" 6) World seed : {(settings.Seed == 0 ? "from scripts/main.lua" : settings.Seed.ToString())}");
            Console.WriteLine();
            Console.WriteLine(" P) Save and play    S) Save and exit    Q) Quit without saving");
            Console.Write("\n> ");

            switch (Console.ReadLine()?.Trim().ToUpperInvariant())
            {
                case "1":
                    int next = Array.FindIndex(Resolutions, r => r.W == settings.Width && r.H == settings.Height) + 1;
                    (settings.Width, settings.Height) = Resolutions[next % Resolutions.Length];
                    break;
                case "2": settings.Fullscreen = !settings.Fullscreen; break;
                case "3": settings.Quality = (settings.Quality + 1) % QualityNames.Length; break;
                case "4": settings.Music = !settings.Music; break;
                case "5": settings.Vsync = !settings.Vsync; break;
                case "6":
                    Console.Write("Seed (0 = default): ");
                    if (uint.TryParse(Console.ReadLine(), out uint seed)) settings.Seed = seed;
                    break;
                case "P": return Launch(root, settings, settingsPath);
                case "S": settings.Save(settingsPath); return 0;
                case "Q": return 0;
            }
        }
    }

    private static string OnOff(bool v) => v ? "on" : "off";

    private static int Launch(string root, GameSettings settings, string settingsPath)
    {
        settings.Clamp();
        settings.Save(settingsPath);

        string? exe = FindGame(root);
        if (exe is null)
        {
            Console.Error.WriteLine("Game executable not found. Build it first:  cmake -S . -B build && cmake --build build --config Release");
            return 2;
        }

        var info = new ProcessStartInfo(exe)
        {
            WorkingDirectory = Path.GetDirectoryName(exe)!,
            UseShellExecute = false,
        };
        using Process? game = Process.Start(info);
        game?.WaitForExit();
        return game?.ExitCode ?? 3;
    }

    /// <summary>Walks up from the launcher / working directory until it finds the repository root.</summary>
    private static string? FindRoot()
    {
        foreach (string start in new[] { Directory.GetCurrentDirectory(), AppContext.BaseDirectory })
        {
            for (DirectoryInfo? dir = new(start); dir is not null; dir = dir.Parent)
            {
                if (File.Exists(Path.Combine(dir.FullName, "settings.json")) &&
                    File.Exists(Path.Combine(dir.FullName, "scripts", "main.lua")))
                {
                    return dir.FullName;
                }
            }
        }
        return null;
    }

    private static string? FindGame(string root)
    {
        string name = OperatingSystem.IsWindows() ? "frutiaero.exe" : "frutiaero";
        foreach (string dir in new[] { root, Path.Combine(root, "build") })
        {
            if (!Directory.Exists(dir)) continue;
            string? hit = Directory
                .EnumerateFiles(dir, name, dir == root ? SearchOption.TopDirectoryOnly : SearchOption.AllDirectories)
                .OrderByDescending(f => File.GetLastWriteTimeUtc(f))
                .FirstOrDefault();
            if (hit is not null) return hit;
        }
        return null;
    }
}
