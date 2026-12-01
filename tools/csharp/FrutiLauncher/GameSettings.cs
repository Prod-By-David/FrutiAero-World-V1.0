using System.Text.Json;

namespace FrutiLauncher;

/// <summary>Mirror of settings.json, which the C++ game reads at start-up.</summary>
public sealed class GameSettings
{
    public int Width { get; set; } = 1280;
    public int Height { get; set; } = 720;
    public bool Fullscreen { get; set; } = false;
    public bool Vsync { get; set; } = true;
    public bool Music { get; set; } = true;
    public int Quality { get; set; } = 1;          // 0 = low, 1 = medium, 2 = high
    public uint Seed { get; set; } = 0;            // 0 = use the seed from scripts/main.lua
    public double Volume { get; set; } = 0.7;
    public double MouseSensitivity { get; set; } = 1.0;

    private static readonly JsonSerializerOptions Options = new()
    {
        PropertyNamingPolicy = JsonNamingPolicy.CamelCase,   // Width -> "width", MouseSensitivity -> "mouseSensitivity"
        PropertyNameCaseInsensitive = true,
        WriteIndented = true,
    };

    public static GameSettings Load(string path)
    {
        try
        {
            return JsonSerializer.Deserialize<GameSettings>(File.ReadAllText(path), Options) ?? new GameSettings();
        }
        catch (Exception e) when (e is IOException or JsonException)
        {
            return new GameSettings();
        }
    }

    public void Save(string path) => File.WriteAllText(path, JsonSerializer.Serialize(this, Options) + Environment.NewLine);

    public void Clamp()
    {
        Width = Math.Clamp(Width, 320, 7680);
        Height = Math.Clamp(Height, 240, 4320);
        Quality = Math.Clamp(Quality, 0, 2);
        Volume = Math.Clamp(Volume, 0.0, 1.0);
        MouseSensitivity = Math.Clamp(MouseSensitivity, 0.1, 5.0);
    }
}
