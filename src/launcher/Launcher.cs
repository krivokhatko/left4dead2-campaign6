using System;
using System.Diagnostics;
using System.Drawing;
using System.IO;
using System.Windows.Forms;

[assembly: System.Reflection.AssemblyTitle("Campaign6")]
[assembly: System.Reflection.AssemblyProduct("Campaign6")]
[assembly: System.Reflection.AssemblyDescription("Left 4 Dead 2 Campaign launcher")]
[assembly: System.Reflection.AssemblyVersion("1.0.0.0")]

namespace Campaign6
{
    internal sealed class Launcher : Form
    {
        private static readonly Color Ink = Color.FromArgb(11, 25, 31);
        private static readonly Color Slate = Color.FromArgb(28, 49, 58);
        private static readonly Color Lime = Color.FromArgb(193, 244, 118);
        private static readonly Color Cream = Color.FromArgb(246, 242, 219);
        private static readonly Color Muted = Color.FromArgb(175, 199, 195);
        private static readonly Color Orange = Color.FromArgb(255, 169, 100);
        internal enum Mode { Join, Lan, Internet }
        private readonly Button join, lan, internet, play, browse, copy;
        private readonly Label path, hint;
        private readonly Label status;
        private readonly Panel guest, server;
        private readonly TextBox invite;
        private readonly ComboBox campaign, team, addresses;
        private readonly Timer watcher = new Timer { Interval = 1000 };
        private Process game;
        private string root;
        private Mode mode;
        private Game.HostSession session;
        private readonly Func<string, string, Process> startGame;
        private readonly Action<string> copyText;

        [STAThread]
        private static void Main()
        {
            Application.EnableVisualStyles();
            Application.SetCompatibleTextRenderingDefault(false);
            using (var launcher = new Launcher(Game.Start, Clipboard.SetText)) Application.Run(launcher);
        }

        internal Launcher(Func<string, string, Process> startGame, Action<string> copyText)
        {
            this.startGame = startGame;
            this.copyText = copyText;
            SuspendLayout();
            Text = "Campaign6  /  Left 4 Dead 2";
            Icon = Icon.ExtractAssociatedIcon(Application.ExecutablePath);
            StartPosition = FormStartPosition.CenterScreen;
            FormBorderStyle = FormBorderStyle.FixedSingle;
            MaximizeBox = false;
            BackColor = Ink;
            ForeColor = Cream;
            Font = new Font("Segoe UI", 10);
            AutoScaleDimensions = new SizeF(96, 96);
            AutoScaleMode = AutoScaleMode.Dpi;
            ClientSize = new Size(580, 510);

            var logo = new PictureBox { Image = Icon.ToBitmap(), SizeMode = PictureBoxSizeMode.Zoom };
            Place(this, logo, 26, 24, 46, 46);
            Caption(this, "CAMPAIGN6", 80, 19, 265, 37, 18, Cream, true);
            Caption(this, "LEFT 4 DEAD 2    /    CO-OP", 83, 54, 275, 21, 9, Muted, true);
            Caption(this, "PRIVATE PLAY   /   VAC OFF", 342, 34, 209, 24, 9, Orange, true,
                ContentAlignment.MiddleRight);

            join = MakeButton(this, "Join a game", 28, 92, 156, 40);
            lan = MakeButton(this, "Host on LAN", 192, 92, 156, 40);
            internet = MakeButton(this, "Host via Internet", 356, 92, 196, 40);
            join.Click += delegate { SelectMode(Mode.Join); invite.Focus(); };
            lan.Click += delegate { SelectMode(Mode.Lan); };
            internet.Click += delegate { SelectMode(Mode.Internet); };
            guest = Place(this, new Panel(), 28, 146, 524, 134);
            Caption(guest, "Server invite", 0, 3, 500, 24, 11, Cream, true);
            var field = Place(guest, new Panel { BackColor = Slate }, 0, 36, 524, 41);
            invite = Place(field, new TextBox {
                BorderStyle = BorderStyle.None, BackColor = Slate, ForeColor = Color.White,
                Font = new Font("Consolas", 11), MaxLength = 512, AccessibleName = "Server invite"
            }, 11, 10, 502, 24);
            invite.TextChanged += delegate { if (game == null) UpdateAction(); };
            field.Click += delegate { invite.Focus(); };
            Caption(guest, "Paste the full invite or an IPv4 address and port.\nLeave blank to enter commands in the game console.",
                0, 80, 524, 50, 10, Muted, false);

            server = Place(this, new Panel(), 28, 146, 524, 134);
            Caption(server, "Campaign", 0, 3, 330, 24, 11, Cream, true);
            Caption(server, "Survivors", 366, 3, 150, 24, 11, Cream, true);
            campaign = Choices("Campaign", 0, 36, 344, Game.Campaigns);
            team = Choices("Survivors", 366, 36, 158, new[] { "6 players", "5 players", "3 players" });
            hint = Caption(server, "", 0, 68, 524, 26, 9, Muted, false);
            addresses = Choices("Host address", 0, 99, 344, new string[0]);
            copy = MakeButton(server, "Copy invite", 366, 97, 158, 31);
            addresses.TextChanged += delegate { UpdateCopy(); };
            copy.Click += delegate { CopyInvite(); };

            play = MakeButton(this, "Launch", 28, 292, 524, 48);
            play.BackColor = Lime;
            play.ForeColor = Ink;
            play.Font = new Font("Segoe UI", 12, FontStyle.Bold);
            play.Click += delegate { Launch(); };
            AcceptButton = play;
            status = Caption(this, "", 28, 344, 524, 49, 10, Muted, false);
            status.Name = "Status";
            Place(this, new Panel { BackColor = Slate }, 28, 402, 524, 1);
            Caption(this, "STEAM INSTALLATION", 28, 413, 390, 22, 9, Muted, true);
            path = Caption(this, "", 28, 436, 414, 29, 9, Cream, false);
            path.AutoEllipsis = true;
            Caption(this, "L4D2 may warn about Campaign6. For VAC servers, quit and restart from Steam.",
                28, 473, 524, 22, 9, Orange, false);
            browse = MakeButton(this, "Browse...", 450, 422, 102, 37);
            browse.Click += delegate { Browse(); };
            watcher.Tick += delegate { CheckExit(); };
            Disposed += delegate { watcher.Dispose(); };
            FormClosing += delegate(object sender, FormClosingEventArgs e) {
                CheckExit();
                if (game != null && e.CloseReason == CloseReason.UserClosing)
                {
                    e.Cancel = true;
                    WindowState = FormWindowState.Minimized;
                }
            };
            SelectMode(Mode.Join);
            Shown += delegate {
                try { SetGame(Game.FindSteamGame()); }
                catch (Exception) { SetGame(null); }
                invite.Focus();
            };
            ResumeLayout(true);
        }

        private static T Place<T>(Control parent, T control, int x, int y, int w, int h) where T : Control
        {
            control.SetBounds(x, y, w, h);
            parent.Controls.Add(control);
            return control;
        }

        private static Label Caption(Control parent, string text, int x, int y, int w, int h,
            int size, Color color, bool bold, ContentAlignment align = ContentAlignment.MiddleLeft)
        {
            return Place(parent, new Label { Text = text, TextAlign = align, ForeColor = color, UseMnemonic = false,
                Font = new Font("Segoe UI", size, bold ? FontStyle.Bold : FontStyle.Regular) }, x, y, w, h);
        }

        private static Button MakeButton(Control parent, string text, int x, int y, int w, int h)
        {
            var button = new Button { Text = text, FlatStyle = FlatStyle.Flat, Cursor = Cursors.Hand,
                BackColor = Slate, ForeColor = Cream, Font = new Font("Segoe UI", 10, FontStyle.Bold) };
            button.FlatAppearance.BorderSize = 0;
            // WinForms draws disabled captions in dark system text, even on dark buttons.
            Color normal = Slate;
            button.EnabledChanged += delegate {
                if (!button.Enabled) normal = button.BackColor;
                button.BackColor = button.Enabled ? normal : Muted;
            };
            return Place(parent, button, x, y, w, h);
        }

        private ComboBox Choices(string name, int x, int y, int width, string[] options)
        {
            var control = new ComboBox { AccessibleName = name, DropDownStyle = ComboBoxStyle.DropDownList,
                BackColor = Slate, ForeColor = Cream, FlatStyle = FlatStyle.Flat };
            control.Items.AddRange(options);
            if (options.Length > 0) control.SelectedIndex = 0;
            return Place(server, control, x, y, width, 30);
        }

        private static void Highlight(Button tab, bool selected)
        {
            tab.BackColor = selected ? Cream : Slate;
            tab.ForeColor = selected ? Ink : Cream;
        }

        internal void SelectMode(Mode selection)
        {
            mode = selection;
            guest.Visible = mode == Mode.Join;
            server.Visible = mode != Mode.Join;
            Highlight(join, mode == Mode.Join);
            Highlight(lan, mode == Mode.Lan);
            Highlight(internet, mode == Mode.Internet);
            if (mode != Mode.Join)
            {
                bool online = mode == Mode.Internet;
                hint.Text = online ? "Select or type the IPv4 address that your friends can reach." :
                    "The invite for this address is copied when the game starts. No password.";
                addresses.Items.Clear();
                addresses.DropDownStyle = online ? ComboBoxStyle.DropDown : ComboBoxStyle.DropDownList;
                addresses.Text = "";
                try { foreach (var adapter in Game.Addresses()) addresses.Items.Add(adapter); }
                catch (System.Net.NetworkInformation.NetworkInformationException) { }
                // A gateway adapter is a good LAN default, not necessarily an Internet address.
                if (!online && addresses.Items.Count > 0) addresses.SelectedIndex = 0;
            }
            UpdateCopy();
            UpdateAction();
            Ready();
        }

        private void UpdateCopy()
        {
            copy.Enabled = !String.IsNullOrWhiteSpace(addresses.Text) &&
                (mode == Mode.Lan || (mode == Mode.Internet && session != null));
        }

        private string HostAddress()
        {
            // Only trust the selected IP while the editable text still matches its label.
            var adapter = addresses.SelectedItem as Game.Adapter;
            return adapter != null && addresses.Text == adapter.ToString() ? adapter.Address : addresses.Text;
        }

        private void CopyInvite()
        {
            CheckExit();
            if (copy.Enabled) WriteInvite();
        }

        // Also runs at launch: a host with an address can send the invite while the map loads.
        private void WriteInvite()
        {
            try
            {
                string line = session == null ? Game.HostSession.Connect(HostAddress()) : session.Invite(HostAddress());
                copyText(line);
                Info(mode == Mode.Lan ? "Invite copied. Send it to friends on your LAN. They can join when the map has loaded." :
                    "Invite copied with the session password. Send it privately. Friends can join when the map has loaded.", false);
            }
            catch (FormatException error) { Info(error.Message, true); }
            catch (System.Runtime.InteropServices.ExternalException) { Info("Clipboard busy. Select Copy invite to try again.", true); }
        }

        private void UpdateAction()
        {
            play.Text = mode == Mode.Internet ? "Host with password" : mode == Mode.Lan ? "Host campaign" :
                (String.IsNullOrWhiteSpace(invite.Text) ? "Open game console" : "Join campaign");
        }

        private void Info(string message, bool warning)
        {
            status.ForeColor = warning ? Orange : Muted;
            status.Text = message;
        }

        internal void SetGame(string folder)
        {
            root = folder;
            path.Text = root ?? "Steam game not found";
            play.Enabled = root != null;
            Ready();
        }

        private void Ready()
        {
            if (root == null) Info("Select Browse and choose your Steam copy of left4dead2.exe.", true);
            else if (mode == Mode.Internet) Info("Each game gets a new password. Enter your address to get the invite when the game starts. Friends must be able to reach your PC on UDP 27015.", false);
            else if (mode == Mode.Lan && addresses.Items.Count == 0) Info("No LAN address found. Check your network and select Host on LAN again.", true);
            else Info("The launcher adds the team HUD for this session only. Play with trusted friends.", false);
        }

        private void Browse()
        {
            using (var dialog = new OpenFileDialog { Title = "Find Left 4 Dead 2", Filter = "Left 4 Dead 2|left4dead2.exe" })
            {
                if (dialog.ShowDialog(this) != DialogResult.OK) return;
                string folder = Path.GetDirectoryName(dialog.FileName);
                if (Game.IsGame(folder)) SetGame(folder);
                else Info("Choose your Steam Left 4 Dead 2 installation.", true);
            }
        }

        private void Launch()
        {
            if (root == null || game != null) return;
            try
            {
                if (mode == Mode.Internet && !String.IsNullOrWhiteSpace(addresses.Text))
                    Game.HostSession.Connect(HostAddress());
                var next = mode == Mode.Join ? null :
                    new Game.HostSession(campaign.SelectedIndex, new[] { 6, 5, 3 }[team.SelectedIndex], mode == Mode.Internet);
                game = startGame(root, next == null ? Game.Join(invite.Text) : next.Arguments);
                session = next;
                // From here the game runs. Watch it first, so that no later step can skip the cleanup.
                watcher.Start();
                invite.Clear();
                join.Enabled = lan.Enabled = internet.Enabled = browse.Enabled = play.Enabled = false;
                invite.Enabled = campaign.Enabled = team.Enabled = false;
                UpdateCopy();
                play.Text = "Game running";
                if (session == null) Info("Joining with Campaign6. Confirm the game plug-in warning if shown.", false);
                else if (copy.Enabled) WriteInvite();
                else Info("Select or type the address your friends can reach, then select Copy invite.", false);
                WindowState = FormWindowState.Minimized;
            }
            catch (Exception error) { Info(error.Message, true); }
        }

        private void CheckExit()
        {
            if (game == null || !game.HasExited) return;
            watcher.Stop();
            int exit = game.ExitCode;
            game.Dispose();
            game = null;
            session = null;
            UpdateCopy();
            try
            {
                Game.Remove(root);
                Info(exit == 0 ? "Session ended. Temporary plugin removed." :
                    "Game exited with code " + exit + ". Check Steam and try again.", exit != 0);
            }
            catch (Exception error) { Info(error.Message, true); }
            join.Enabled = lan.Enabled = internet.Enabled = browse.Enabled = play.Enabled = true;
            invite.Enabled = campaign.Enabled = team.Enabled = true;
            UpdateAction();
            WindowState = FormWindowState.Normal;
        }
    }
}
