using System;
using System.Diagnostics;
using System.Drawing;
using System.IO;
using System.Linq;
using System.Runtime.InteropServices;
using System.Text.RegularExpressions;
using System.Windows.Forms;
using Campaign6;

internal static class LauncherTests
{
    private static void Check(bool ok, string name)
    {
        if (!ok) throw new Exception("Failed: " + name);
    }

    private static void Reject<T>(Action run) where T : Exception
    {
        try { run(); }
        catch (T) { return; }
        throw new Exception("Expected " + typeof(T).Name);
    }

    // An invisible form with a simulated game and clipboard.
    private static Launcher Open(string root, Func<string, string, Process> start, Action<string> copy)
    {
        var ui = new Launcher(start, copy);
        ui.ShowInTaskbar = false;
        ui.Opacity = 0;
        ui.StartPosition = FormStartPosition.Manual;
        ui.Location = new Point(-10000, -10000);
        ui.Show();
        Application.DoEvents();
        ui.SetGame(root);
        return ui;
    }

    private static ComboBox Address(Launcher ui)
    {
        return ui.Controls.OfType<Panel>().SelectMany(p => p.Controls.OfType<ComboBox>())
            .Single(b => b.AccessibleName == "Host address");
    }

    private static Button Copy(Launcher ui)
    {
        return ui.Controls.OfType<Panel>().SelectMany(p => p.Controls.OfType<Button>()).Single(b => b.Text == "Copy invite");
    }

    // A successful launch locks the form until the game exits. Use a new form for each case.
    private static void CheckLaunchCopy(string root, Launcher.Mode mode, bool selected, bool busy)
    {
        string copied = null;
        using (var process = Process.GetCurrentProcess())
        using (var ui = Open(root, (folder, launch) => process, line => {
            if (busy) throw new ExternalException("Simulated busy clipboard");
            copied = line;
        }))
        {
            ui.SelectMode(mode);
            var address = Address(ui);
            address.Items.Clear();
            address.Items.Add(new Game.Adapter("192.0.2.10", "Ethernet"));
            address.SelectedIndex = selected ? 0 : -1;
            var buttons = ui.Controls.OfType<Button>().ToList();
            buttons.Single(b => b.Text == (mode == Launcher.Mode.Lan ? "Host campaign" : "Host with password")).PerformClick();
            Check(buttons.All(b => !b.Enabled), "game started: " + mode);
            Check((copied != null) == (selected && !busy), "invite at launch only with an address and a free clipboard: " + mode);
            busy = false;
            address.SelectedIndex = 0;
            Copy(ui).PerformClick();
            Check(copied != null && copied.EndsWith("connect 192.0.2.10:27015") &&
                  copied.StartsWith("setinfo c6invite ") == (mode == Launcher.Mode.Internet), "invite after launch: " + mode);
        }
    }

    private static void CheckForm(string root, bool preview)
    {
        string copied = null, started = null;
        // The test folder has no engine files: the first launch fails as an unsupported build.
        Exception failure = null;
        try { Game.VerifyGame(root); }
        catch (InvalidOperationException error) { failure = error; }
        Check(failure != null, "unsupported test folder");
        using (var process = Process.GetCurrentProcess())
        using (var ui = Open(preview ? @"C:\Steam\steamapps\common\left 4 dead 2" : root, (folder, launch) => {
            started = launch;
            if (failure != null) throw failure;
            return process;
        }, line => copied = line))
        {
            var buttons = ui.Controls.OfType<Button>().ToList();
            var address = Address(ui);
            var copy = Copy(ui);
            var status = ui.Controls["Status"];
            foreach (Launcher.Mode mode in Enum.GetValues(typeof(Launcher.Mode)))
            {
                ui.SelectMode(mode);
                if (mode != Launcher.Mode.Join)
                {
                    address.Items.Clear();
                    address.Items.Add(new Game.Adapter("192.0.2.10", "Ethernet"));
                    address.SelectedIndex = 0;
                    Check(copy.Enabled == (mode == Launcher.Mode.Lan), "only LAN can copy before launch");
                }
                if (preview)
                {
                    // An Internet host normally types a public address.
                    if (mode == Launcher.Mode.Internet) address.Text = "203.0.113.25";
                    Application.DoEvents();
                    using (var image = new Bitmap(ui.Width, ui.Height))
                    {
                        ui.DrawToBitmap(image, new Rectangle(0, 0, image.Width, image.Height));
                        string name = mode == Launcher.Mode.Join ? "join" : mode == Launcher.Mode.Lan ? "host" : "internet";
                        image.Save(Path.Combine(AppDomain.CurrentDomain.BaseDirectory, name + ".png"));
                    }
                }
                if (mode == Launcher.Mode.Lan)
                {
                    copy.PerformClick();
                    Check(copied == "connect 192.0.2.10:27015", "LAN copy");
                }
            }
            ui.SetGame(root);
            var play = buttons.Single(b => b.Text == "Host with password");
            address.SelectAll();
            address.SelectedText = "192.0.2.10; quit";
            play.PerformClick();
            Check(started == null, "reject invalid address before launch");
            address.SelectedIndex = 0;
            Check(address.Text == address.Items[0].ToString(), "reselect an adapter after editing");
            copied = null;
            play.PerformClick();
            Check(started != null && !copy.Enabled && copied == null, "no invite after failure");
            Check(status.Text.Contains("Unsupported Steam build"), "unsupported-build message");
            string failed = started;
            failure = null;
            play.PerformClick();
            Check(copy.Enabled && started != failed && buttons.All(b => !b.Enabled), "lock mode on success");
            Check(!status.Text.Contains("Unsupported Steam build"), "new status after success");
            Check(copied != null && Game.Join(copied).EndsWith(" +connect 192.0.2.10:27015"), "copy the invite at launch");
            string original = copied;
            copied = null;
            copy.PerformClick();
            Check(copied == original, "copy again without rotating code");
            address.SelectAll();
            address.SelectedText = "192.0.2.12:27100";
            copy.PerformClick();
            Check(copied == original.Replace("192.0.2.10:27015", address.Text), "change destination without rotating code");
            Check(started.Contains(" +sv_password " + copied.Split(' ', ';')[2] + " "), "copied code matches host");
            copied = null;
            address.SelectAll();
            address.SelectedText = "192.0.2.1 +exec other";
            copy.PerformClick();
            Check(copied == null, "reject command in edited address");
            address.Text = "";
            Check(!copy.Enabled, "empty address");
        }
    }

    [STAThread]
    public static int Main(string[] args)
    {
        try { Run(args); return 0; }
        catch (Exception error)
        {
            Console.Error.WriteLine(error);
            return 1;
        }
    }

    private static void Run(string[] args)
    {
        Application.EnableVisualStyles();
        string dll = args[0];
        Check(Game.Hash(dll) == Pins.Plugin && Pins.Steam.Count == 5, "build pins");
        Check(Game.Join("").Contains(" -console "), "console mode");
        Check(Game.Join("192.0.2.1").EndsWith(" +connect 192.0.2.1:27015"), "default port");
        Check(Game.Join("connect 127.0.0.2:27179").Contains("-ip 127.0.0.3 -port 27015"), "local SRCDS");
        foreach (int length in new[] { 16, 20 })
        {
            string key = new string('b', length);
            string launch = Game.Join("setinfo c6invite " + key + "; connect 192.0.2.10:27015");
            Check(Game.Join("password " + key + "; connect 192.0.2.10:27015") == launch, "legacy invite syntax");
            Check(launch.EndsWith(" +setinfo c6invite " + key + " +connect 192.0.2.10:27015"), "invite");
            Check(launch.Contains("-insecure") && launch.Contains("-c6hudonly") && !launch.Contains("-c6players"), "guest");
            Check(!launch.Contains("+sv_") && !launch.Contains("+motd_enabled") &&
                  !launch.Contains("+net_"), "no host settings on guest launches");
        }
        foreach (string input in new[] { "connect", "10.0.0.1; quit", "connect 10.0.0.1:0",
            "connect 10.0.0.1:65536", "10.0.0.1 +exec other", "999.0.0.1", "192.0.2.1\nquit",
            "setinfo other 1234567890abcdef; connect 10.0.0.1", "setinfo c6invite 1234567890abcdef; quit",
            "password bad; connect 10.0.0.1", "password 0000000000000000; exec x", "01.2.3.4" })
            Reject<FormatException>(() => Game.Join(input));
        Check(Game.Campaigns.Length == 14 && Pins.Maps.Length == 14 &&
              Pins.Maps[0] == "c1m1_hotel" && Pins.Maps[13] == "c14m1_junkyard", "L4D2 campaigns");
        foreach (int count in new[] { 3, 5, 6 })
            for (int i = 0; i < Game.Campaigns.Length; i++)
            {
                var lan = new Game.HostSession(i, count, false);
                string launch = lan.Arguments;
                Check(launch.Contains("-c6players " + count) && launch.Contains("+sv_lan 1") && !launch.Contains("password") &&
                      launch.EndsWith("+map " + Pins.Maps[i] + " coop") && !launch.Contains("-c6hudonly"), "LAN");
                Check(launch.Contains("+sv_gametypes coop") && launch.Contains("+sv_allow_lobby_connect_only 0") &&
                      launch.Contains("+net_splitpacket_maxrate 30000") && !launch.Contains("+sv_voiceenable"),
                      "private host profile without archived voice overrides");
                var online = new Game.HostSession(i, count, true);
                string line = online.Invite("192.0.2.10");
                var key = Regex.Match(line, @"\Asetinfo c6invite ([0-9a-f]{16}); connect 192\.0\.2\.10:27015\z");
                Check(key.Success && online.Arguments == launch.Replace("+sv_lan 1", "-c6private +sv_lan 0 +sv_password " + key.Groups[1].Value),
                    "same campaign and profile, password before map");
                Check(Game.Join(line).EndsWith(" +setinfo c6invite " + key.Groups[1].Value + " +connect 192.0.2.10:27015"),
                    "private invite round trip");
                Check(line != new Game.HostSession(i, count, true).Invite("192.0.2.10"), "new code per launch");
            }
        Reject<ArgumentException>(() => new Game.HostSession(0, 7, false));
        Reject<ArgumentException>(() => new Game.HostSession(-1, 6, true));
        foreach (string input in new[] { "", "host", "::1", "127.0.0.2", "0.0.0.0", "255.255.255.255",
            "192.0.2.1:0", "01.2.3.4", "connect 192.0.2.1", "10.0.0.1:65536", "10.0.0.1\nquit" })
            Reject<FormatException>(() => Game.HostSession.Connect(input));

        string temp = Path.Combine(Path.GetTempPath(), "Campaign6-" + Guid.NewGuid().ToString("N"));
        try
        {
            string steam = Path.Combine(temp, "steam");
            string library = Path.Combine(temp, "Library with spaces");
            string root = Path.Combine(library, @"steamapps\common\left 4 dead 2");
            Directory.CreateDirectory(Path.Combine(steam, "steamapps"));
            Directory.CreateDirectory(Path.Combine(root, "left4dead2"));
            File.WriteAllText(Path.Combine(steam, @"steamapps\libraryfolders.vdf"),
                "\t\"path\"\t\"" + library.Replace(@"\", @"\\") + "\"");
            File.WriteAllText(Path.Combine(library, @"steamapps\appmanifest_550.acf"), "\"installdir\" \"left 4 dead 2\"");
            File.WriteAllText(Path.Combine(root, "left4dead2.exe"), "");
            File.WriteAllText(Path.Combine(root, @"left4dead2\steam.inf"), "appID=550\n");
            Check(Game.FindGame(steam) == root, "Steam library detection");
            CheckForm(root, args.Contains("--preview"));
            CheckLaunchCopy(root, Launcher.Mode.Lan, true, false);
            CheckLaunchCopy(root, Launcher.Mode.Lan, true, true);
            CheckLaunchCopy(root, Launcher.Mode.Internet, false, false);
            Reject<InvalidOperationException>(() => Game.VerifyGame(root));
            string cfg = Path.Combine(root, @"left4dead2\cfg");
            Directory.CreateDirectory(cfg);
            const string invite = "setinfo c6invite 1234567890abcdef0123; connect 192.0.2.10:27015";
            Game.AcquireSession();
            Reject<InvalidOperationException>(Game.AcquireSession);
            var launch = Game.PrepareJoin(root, Game.Join(invite));
            string file = Directory.GetFiles(cfg, "c6join_*.cfg").Single();
            byte[] script = File.ReadAllBytes(file);
            Check(launch.EndsWith("+exec " + Path.GetFileName(file)) && !launch.Contains("1234567890abcdef") &&
                  File.ReadAllLines(file).First() == invite, "private launch console arguments");
            Game.Remove(root);
            Check(!File.Exists(file), "temporary invite removed");

            // Simulate a crash by putting back the exact script, plus an
            // unrelated copy and a user config with a similar name.
            File.WriteAllBytes(file, script);
            string copy = Path.Combine(cfg, "c6join_" + Guid.NewGuid().ToString("N") + ".cfg");
            string other = Path.Combine(cfg, "c6join_" + Guid.NewGuid().ToString("N") + ".cfg");
            File.WriteAllBytes(copy, script);
            File.WriteAllText(other, invite + "\n");
            Game.AcquireSession();
            Check(Game.PrepareJoin(root, Game.Join("")) == Game.Join("") && !File.Exists(file),
                  "recover an interrupted join even when opening the console");
            Check(File.ReadAllBytes(copy).SequenceEqual(script) && File.Exists(other), "never remove unrelated configs");
            launch = Game.PrepareJoin(root, Game.Join(invite));
            string edited = Path.Combine(cfg, launch.Split(' ').Last());
            File.AppendAllText(edited, "// edited\n");
            Game.Install(root, dll);
            Reject<IOException>(() => Game.Remove(root));
            Check(!File.Exists(Game.Target(root)), "changed config does not block plugin cleanup");
            Game.AcquireSession();
            Game.PrepareJoin(root, Game.Join(invite));
            Game.Remove(root);
            Check(File.ReadAllText(edited).EndsWith("// edited\n") && Directory.GetFiles(cfg).Length == 3,
                  "retry after changed config without removing it");
            Reject<InvalidOperationException>(() => Game.Start(root, Game.Join("")));
            Game.AcquireSession(); // the failed launch must also release the lock
            Game.Remove(root);
            string target = Game.Target(root);
            string stock = Path.Combine(root, @"left4dead2\addons\campaign6.dll");
            Game.Install(root, dll);
            File.WriteAllText(stock, "other build");
            Game.Install(root, dll);
            Game.Remove(root);
            Check(!File.Exists(target) && File.ReadAllText(stock) == "other build", "isolated cleanup");
            Reject<InvalidOperationException>(() => Game.Install(root, stock));
            File.WriteAllText(target, "unknown");
            Reject<IOException>(() => Game.Install(root, dll));
            Reject<IOException>(() => Game.Remove(root));
            Check(File.ReadAllText(target) == "unknown", "unknown file protected");
        }
        finally { if (Directory.Exists(temp)) Directory.Delete(temp, true); }

        if (args.Contains("--steam-check"))
        {
            Game.VerifyGame(Game.FindSteamGame());
            Console.WriteLine("Installed L4D2 verified.");
        }
        Console.WriteLine("Launcher tests passed.");
    }
}
