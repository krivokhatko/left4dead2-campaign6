using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Net;
using System.Net.NetworkInformation;
using System.Net.Sockets;
using System.Security.Cryptography;
using System.Text.RegularExpressions;
using System.Threading;
using Microsoft.Win32;

namespace Campaign6
{
    internal static class Game
    {
        internal static readonly string[] Campaigns = Pins.Campaigns;
        private static readonly string[] Maps = Pins.Maps;

        // Use a separate, versioned filename. Never replace an installed source build.
        internal static readonly string PluginName = "campaign6_play_" + Pins.Plugin.Substring(0, 12).ToLowerInvariant();
        private const string BaseArgs = "-steam -insecure -campaign6 -novid -nomaster";
        private static readonly string LoadPlugin = " +plugin_load left4dead2/addons/" + PluginName;

        private static string Hash(Stream input)
        {
            using (var sha = SHA256.Create())
                return BitConverter.ToString(sha.ComputeHash(input)).Replace("-", "");
        }

        internal static string Hash(string file)
        {
            using (var input = File.OpenRead(file)) return Hash(input);
        }

        internal static string FindSteamGame()
        {
            string steam = Registry.GetValue(@"HKEY_CURRENT_USER\Software\Valve\Steam", "SteamPath", null) as string;
            return String.IsNullOrEmpty(steam) ? null : FindGame(steam);
        }

        internal static string FindGame(string steam)
        {
            var libraries = new List<string> { steam };
            string vdf = Path.Combine(steam, @"steamapps\libraryfolders.vdf");
            if (File.Exists(vdf))
                foreach (string line in File.ReadLines(vdf))
                {
                    var match = Regex.Match(line, "^\\s*\"path\"\\s+\"([^\"]+)\"");
                    if (match.Success) libraries.Add(match.Groups[1].Value.Replace(@"\\", @"\"));
                }
            foreach (string library in libraries)
            {
                string manifest = Path.Combine(library, @"steamapps\appmanifest_550.acf");
                if (!File.Exists(manifest)) continue;
                var folder = Regex.Match(File.ReadAllText(manifest), "\"installdir\"\\s+\"([^\"\\\\/:]+)\"");
                if (!folder.Success || folder.Groups[1].Value.StartsWith(".")) continue;
                string root = Path.Combine(library, @"steamapps\common", folder.Groups[1].Value);
                if (IsGame(root)) return Path.GetFullPath(root);
            }
            return null;
        }

        internal static bool IsGame(string root)
        {
            if (String.IsNullOrEmpty(root) || !File.Exists(Path.Combine(root, "left4dead2.exe"))) return false;
            string info = Path.Combine(root, @"left4dead2\steam.inf");
            return File.Exists(info) && File.ReadLines(info).Any(s => s.Trim() == "appID=550");
        }

        internal static void VerifyGame(string root)
        {
            if (!IsGame(root)) throw new InvalidOperationException("Choose left4dead2.exe from the Steam installation of Left 4 Dead 2.");
            foreach (var file in Pins.Steam)
            {
                string path = Path.Combine(root, file.Key);
                if (!File.Exists(path) || Hash(path) != file.Value)
                    throw new InvalidOperationException("Unsupported Steam build (" + file.Key +
                        "). Verify game files in Steam or use a matching L4D2 Campaign6 build.");
            }
        }

        internal static string Target(string root)
        {
            return Path.Combine(root, @"left4dead2\addons", PluginName + ".dll");
        }

        internal static void Install(string root, string plugin)
        {
            if (!File.Exists(plugin) || Hash(plugin) != Pins.Plugin)
                throw new InvalidOperationException("Plugin missing or changed. Extract the entire Windows ZIP into a new folder.");
            string path = Target(root);
            string dir = Path.GetDirectoryName(path);
            Directory.CreateDirectory(dir);
            if ((File.GetAttributes(dir) & FileAttributes.ReparsePoint) != 0)
                throw new IOException("Cannot install into a linked addons folder.");
            if (!File.Exists(path)) File.Copy(plugin, path, false);
            if ((File.GetAttributes(path) & FileAttributes.ReparsePoint) != 0 || Hash(path) != Pins.Plugin)
                throw new IOException("A different file already exists at " + path + ". Nothing was overwritten.");
        }

        // Source groups the two arguments of +setinfo into one on startup.
        // Run the validated commands as console lines instead. Never execute
        // an arbitrary invite, or overwrite a player's existing config.
        private static string joinFile;

        // Bind the cleanup marker to both the random filename and the exact
        // command. This also works after a crash, without a second copy of
        // the invite. A changed file won't block a retry of the same invite.
        private static byte[] JoinBytes(string name, string command)
        {
            var ascii = System.Text.Encoding.ASCII;
            using (var stream = new MemoryStream(ascii.GetBytes(name + "\n" + command)))
                return ascii.GetBytes(command + "\n// Campaign6 temporary " + Hash(stream) + "\n");
        }

        private static bool IsJoinFile(FileInfo file)
        {
            if (!Regex.IsMatch(file.Name, @"\Ac6join_[0-9a-f]{32}\.cfg\z") ||
                (file.Attributes & FileAttributes.ReparsePoint) != 0 || file.Length > 192) return false;
            byte[] bytes = File.ReadAllBytes(file.FullName);
            string command = System.Text.Encoding.ASCII.GetString(bytes).Split('\n')[0];
            return Regex.IsMatch(command, @"\Asetinfo c6invite (?:[a-f0-9]{16}|[a-f0-9]{20}); connect " + Endpoint + @"\z")
                && bytes.SequenceEqual(JoinBytes(file.Name, command));
        }

        internal static string PrepareJoin(string root, string args)
        {
            var commands = Regex.Match(args,
                @"\+setinfo c6invite (?<code>[a-f0-9]{16}|[a-f0-9]{20}) \+connect (?<host>[0-9.]+:[0-9]+)(?= |$)");
            if (joinFile != null) throw new InvalidOperationException("A join is already pending.");
            var dir = new DirectoryInfo(Path.Combine(root, @"left4dead2\cfg"));
            if (!dir.Exists || (dir.Attributes & FileAttributes.ReparsePoint) != 0)
            {
                if (!commands.Success) return args;
                throw new IOException("Cannot use a missing or linked cfg folder.");
            }
            foreach (var stale in dir.EnumerateFiles("c6join_*.cfg"))
                if (IsJoinFile(stale)) stale.Delete();
            if (!commands.Success) return args;
            string name = "c6join_" + Guid.NewGuid().ToString("N") + ".cfg";
            byte[] bytes = JoinBytes(name, "setinfo c6invite " + commands.Groups["code"].Value +
                                      "; connect " + commands.Groups["host"].Value);
            string file = Path.Combine(dir.FullName, name);
            using (var output = new FileStream(file, FileMode.CreateNew, FileAccess.Write, FileShare.None))
                output.Write(bytes, 0, bytes.Length);
            joinFile = file;
            return args.Replace(commands.Value, "+exec " + name);
        }

        private static void RemoveJoin()
        {
            if (joinFile == null) return;
            var file = new FileInfo(joinFile);
            joinFile = null;
            if (!file.Exists) return;
            if ((file.Directory.Attributes & FileAttributes.ReparsePoint) != 0 || !IsJoinFile(file))
                throw new IOException("Join file changed. Not removing " + file.FullName);
            file.Delete();
        }

        internal static void Remove(string root)
        {
            try { RemoveJoin(); }
            finally
            {
                try { RemovePlugin(root); }
                finally { ReleaseSession(); }
            }
        }

        private static void RemovePlugin(string root)
        {
            string path = Target(root);
            if (!File.Exists(path)) return;
            if ((File.GetAttributes(Path.GetDirectoryName(path)) & FileAttributes.ReparsePoint) != 0 ||
                (File.GetAttributes(path) & FileAttributes.ReparsePoint) != 0 || Hash(path) != Pins.Plugin)
                throw new IOException("Unrecognized plugin. Not removing " + path);
            File.Delete(path);
        }

        private const string Endpoint = @"(?<ip>(?:[0-9]{1,3}\.){3}[0-9]{1,3})(?::(?<port>[0-9]{1,5}))?";

        private static bool ReadEndpoint(Match match, out IPAddress ip, out int port)
        {
            port = match.Groups["port"].Success ? Int32.Parse(match.Groups["port"].Value) : 27015;
            return IPAddress.TryParse(match.Groups["ip"].Value, out ip) &&
                ip.ToString() == match.Groups["ip"].Value && port >= 1 && port <= 65535;
        }

        // Parse only the two invite formats emitted by the host launchers.
        // Never pass arbitrary console commands or a raw invite to the game.
        internal static string Join(string invite)
        {
            string args = BaseArgs + " -c6hudonly";
            if (String.IsNullOrWhiteSpace(invite)) return args + " -console" + LoadPlugin;
            if (invite.Length > 160) throw BadInvite();
            var match = Regex.Match(invite,
                @"\A *(?:(?:setinfo +c6invite|password) +(?<code>[a-f0-9]{16}|[a-f0-9]{20}) *; *connect +|(?:connect +)?)" +
                Endpoint + @" *\z",
                RegexOptions.CultureInvariant | RegexOptions.IgnoreCase);
            IPAddress ip;
            int port;
            if (!match.Success || !ReadEndpoint(match, out ip, out port)) throw BadInvite();
            if (ip.ToString() == "127.0.0.2")
                args += " -ip 127.0.0.3 -port " + (port == 27015 ? "27016" : "27015");
            args += LoadPlugin;
            if (match.Groups["code"].Success) args += " +setinfo c6invite " + match.Groups["code"].Value.ToLowerInvariant();
            return args + " +connect " + ip + ":" + port;
        }

        private static Exception BadInvite()
        {
            return new FormatException("Paste a Campaign6 invite or IPv4:port. Leave the box empty to use the game console.");
        }

        internal sealed class HostSession
        {
            internal readonly string Arguments;
            private readonly string code;

            internal HostSession(int index, int players, bool internet)
            {
                if (index < 0 || index >= Maps.Length || (players != 3 && players != 5 && players != 6))
                    throw new ArgumentException("Choose a campaign and 3, 5 or 6 survivors.");
                if (internet)
                {
                    byte[] bytes = new byte[8];
                    using (var random = RandomNumberGenerator.Create()) random.GetBytes(bytes);
                    code = BitConverter.ToString(bytes).Replace("-", "").ToLowerInvariant();
                }
                Arguments = BaseArgs + " -c6players " + players +
                    " -port 27015" + LoadPlugin + " " + Pins.HostFlags +
                    (internet ? " -c6private +sv_lan 0 +sv_password " + code : " +sv_lan 1") +
                    " +map " + Maps[index] + " coop";
            }

            // A forwarded address belongs only in the invite, never in host arguments.
            internal string Invite(string address)
            {
                return (code == null ? "" : "setinfo c6invite " + code + "; ") + Connect(address);
            }

            internal static string Connect(string address)
            {
                var match = Regex.Match(address, @"\A *" + Endpoint + @" *\z");
                IPAddress ip;
                int port;
                if (!match.Success || !ReadEndpoint(match, out ip, out port) ||
                    IPAddress.IsLoopback(ip) || ip.GetAddressBytes()[0] == 0 || ip.GetAddressBytes()[0] >= 224)
                    throw new FormatException("Choose a network address or enter a reachable IPv4 address, optionally with a port.");
                return "connect " + ip + ":" + port;
            }
        }

        internal sealed class Adapter
        {
            internal readonly string Address;
            private readonly string name;

            internal Adapter(string address, string name)
            {
                Address = address;
                this.name = name;
            }

            public override string ToString() { return Address + "   (" + name + ")"; }
        }

        internal static IEnumerable<Adapter> Addresses()
        {
            // LAN preselects the first address. Put adapters with a default gateway
            // first: most virtual adapters have none.
            return NetworkInterface.GetAllNetworkInterfaces()
                .Where(n => n.OperationalStatus == OperationalStatus.Up && n.NetworkInterfaceType != NetworkInterfaceType.Loopback)
                .OrderByDescending(n => n.GetIPProperties().GatewayAddresses.Any(g =>
                    g.Address.AddressFamily == AddressFamily.InterNetwork && !g.Address.Equals(IPAddress.Any)))
                .SelectMany(n => n.GetIPProperties().UnicastAddresses
                    .Where(a => a.Address.AddressFamily == AddressFamily.InterNetwork && !a.Address.ToString().StartsWith("169.254."))
                    .Select(a => new Adapter(a.Address.ToString(), n.Name)))
                .GroupBy(a => a.Address).Select(group => group.First());
        }

        // Keep a named object alive from before the process check until both
        // files are cleaned up. Two launcher windows must not race each other
        // to install, run or recover the same files. The OS closes it on exit.
        private static Mutex session;
        internal static void AcquireSession()
        {
            bool created;
            var handle = new Mutex(false, @"Local\Campaign6.L4D2.Session", out created);
            if (!created)
            {
                handle.Dispose();
                throw new InvalidOperationException("Another Campaign6 session is in progress.");
            }
            session = handle;
        }

        private static void ReleaseSession()
        {
            if (session != null) session.Dispose();
            session = null;
        }

        internal static Process Start(string root, string args)
        {
            AcquireSession();
            bool installed = false;
            try
            {
                if (Process.GetProcessesByName("left4dead2").Length != 0)
                    throw new InvalidOperationException("Close Left 4 Dead 2 before launching a new session.");
                if (Process.GetProcessesByName("steam").Length == 0)
                    throw new InvalidOperationException("Start Steam and sign in first.");
                VerifyGame(root);
                string plugin = Path.Combine(Path.GetDirectoryName(typeof(Game).Assembly.Location), @"plugin\campaign6.dll");
                Install(root, plugin);
                installed = true;
                args = PrepareJoin(root, args);
                return Process.Start(new ProcessStartInfo(Path.Combine(root, "left4dead2.exe"), args)
                    { WorkingDirectory = root, UseShellExecute = false });
            }
            catch
            {
                if (installed) Remove(root);
                else ReleaseSession();
                throw;
            }
        }
    }
}
