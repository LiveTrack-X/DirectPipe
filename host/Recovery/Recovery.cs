// SPDX-License-Identifier: GPL-3.0-or-later
// The recovery tool runs independently of JUCE and never loads a plug-in.
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Net;
using System.Runtime.Serialization;
using System.Runtime.Serialization.Json;
using System.Security.Cryptography;
using System.Text;
using System.Text.RegularExpressions;
using System.Threading.Tasks;
using System.Windows.Forms;

namespace DirectPipeRecovery
{
    [DataContract]
    internal sealed class Preset
    {
        [DataMember] public int version { get; set; }
        [DataMember] public Processor[] plugins { get; set; }
        [DataMember] public int activeSlot { get; set; }
    }

    [DataContract]
    internal sealed class Processor
    {
        [DataMember] public string name { get; set; }
        [DataMember] public string path { get; set; }
        [DataMember] public string type { get; set; }
    }

    internal sealed class Recovery
    {
        public readonly string Root, Host, Config, Settings;
        readonly bool portable;
        public Recovery(string folder)
        {
            Root = Path.GetFullPath(folder);
            Host = Path.Combine(Root, "DirectPipe.exe");
            portable = File.Exists(Path.Combine(Root, "portable.flag"));
            Config = portable ? Path.Combine(Root, "config") :
                Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ApplicationData), "DirectPipe");
            Settings = Path.Combine(Config, "settings.dppreset");
        }

        public IEnumerable<string> Copies()
        {
            return new[] { Path.Combine(Config, "settings.last-good.dppreset"),
                Path.Combine(Config, "settings.last-good.dppreset.bak"), Settings + ".bak",
                Settings + ".backup" }.Where(File.Exists);
        }

        static byte[] ReadPreset(string path, out Preset p)
        {
            using (var file = File.OpenRead(path))
            {
                if (file.Length > 128 * 1024 * 1024) throw new InvalidDataException("Preset > 128 MiB");
                var bytes = new BinaryReader(file).ReadBytes((int)file.Length);
                var offset = bytes.Take(3).SequenceEqual(new byte[] {239,187,191}) ? 3 : 0;
                using (var stream = new MemoryStream(bytes, offset, bytes.Length - offset))
                    p = (Preset)new DataContractJsonSerializer(typeof(Preset)).ReadObject(stream);
                if (p == null || p.version < 1 || p.plugins == null ||
                    p.plugins.Any(x => x == null || (String.IsNullOrWhiteSpace(x.path)
                        && x.type != "builtin_filter" && x.type != "builtin_noise_removal"
                        && x.type != "builtin_noise_removal_dsp" && x.type != "builtin_auto_gain")))
                    throw new InvalidDataException("Invalid processor list.");
                return bytes;
            }
        }

        public string Diagnose()
        {
            var info = new StringBuilder();
            info.AppendLine(File.Exists(Host) ? "DirectPipe " + FileVersionInfo.GetVersionInfo(Host).FileVersion :
                "DirectPipe.exe missing. Choose Repair DirectPipe Only.");
            info.AppendLine(portable ? "Portable" : "AppData");
            if (!File.Exists(Settings))
                info.AppendLine("Startup settings missing");
            else try
            {
                Preset p;
                ReadPreset(Settings, out p);
                info.AppendLine(String.Format("Slot {0}   ·   Processors: {1}",
                    p.activeSlot == 5 ? "Auto" : p.activeSlot >= 0 && p.activeSlot < 5 ?
                    ((char)('A' + p.activeSlot)).ToString() : "-", p.plugins.Length));
                foreach (var item in p.plugins)
                {
                    var path = item.path ?? "";
                    if (Regex.IsMatch(path, @"^[a-zA-Z]:[\\/]") && !File.Exists(path) && !Directory.Exists(path))
                        info.AppendLine("Saved path missing · " +
                            Regex.Replace(item.name ?? "VST", @"[\r\n]", " ").Substring(0, Math.Min(120, (item.name ?? "VST").Length)));
                }
            }
            catch (Exception) { info.AppendLine("Startup settings could not be read."); }
            var log = Path.Combine(Config, "directpipe.log");
            if (File.Exists(log))
            {
                try
                {
                    using (var f = new FileStream(log, FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete))
                    {
                        f.Position = Math.Max(0L, f.Length - 131072);
                        string tail = new StreamReader(f).ReadToEnd();
                        if (Regex.IsMatch(tail, @"(?i)device.*(failed|unavailable|disconnected)"))
                            info.AppendLine("Recent device error. Check audio settings.");
                        if (Regex.IsMatch(tail, @"(?i)startup restore incomplete|plugin chain import incomplete|plug-in preparation failed"))
                            info.AppendLine("Previous restore or processor load failed");
                    }
                }
                catch (IOException) { info.AppendLine("Log unavailable"); }
            }
            info.AppendLine("Available settings copies: " + Copies().Count());
            return info.ToString();
        }

        void RequireClosed()
        {
            if (portable != File.Exists(Path.Combine(Root, "portable.flag")))
                throw new IOException("Configuration location changed. Reopen Recovery.");
            foreach (var p in Process.GetProcessesByName("DirectPipe"))
            using (p)
            {
                string exe;
                try { exe = p.MainModule.FileName; }
                catch (InvalidOperationException) { if (p.HasExited) continue; throw; }
                if (String.Equals(exe, Host, StringComparison.OrdinalIgnoreCase) ||
                    (!portable && !File.Exists(Path.Combine(Path.GetDirectoryName(exe), "portable.flag"))))
                    throw new IOException("Quit DirectPipe from the tray and retry.");
            }
        }

        // Never execute or extract a path supplied by the settings file.
        public static Process Start(string exe)
        {
            return Process.Start(new ProcessStartInfo(exe) {
                UseShellExecute = false, WorkingDirectory = Path.GetDirectoryName(exe)
            });
        }

        public Process StartSafe()
        {
            if (!File.Exists(Host)) throw new FileNotFoundException("DirectPipe.exe");
            var temp = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
                "DirectPipe-Recovery", Guid.NewGuid().ToString("N"));
            var config = Directory.CreateDirectory(Path.Combine(temp, "config")).FullName;
            File.WriteAllText(Path.Combine(temp, "portable.flag"), "");
            File.WriteAllText(Path.Combine(config, "settings.dppreset"),
                "{\"version\":4,\"plugins\":[],\"activeSlot\":0,\"outputMuted\":true,\"ipcEnabled\":false," +
                "\"outputs\":{\"monitorEnabled\":false},\"startMinimizedToTray\":false}");
            var exe = Path.Combine(temp, "DirectPipe.exe");
            File.Copy(Host, exe);
            return Start(exe);
        }

        static string Unique(string file)
        {
            return file + "." + Guid.NewGuid().ToString("N");
        }

        // Keep an independent undo copy. Rotating the app's .bak here could
        // destroy the exact copy that the user selected for recovery.
        static string Commit(string stage, string target)
        {
            if (!File.Exists(target)) { File.Move(stage, target); return null; }
            var previous = Unique(target) + ".previous";
            File.Replace(stage, target, previous, false);
            return previous;
        }

        public string Restore(string source)
        {
            RequireClosed();
            if (!Copies().Contains(source)) throw new IOException("Settings copy unavailable");
            Preset preset;
            var bytes = ReadPreset(source, out preset);
            var stage = Unique(Settings);
            var parked = new Dictionary<string,string>();
            try
            {
                using (var f = new FileStream(stage, FileMode.CreateNew, FileAccess.Write))
                { f.Write(bytes, 0, bytes.Length); f.Flush(true); }
                // A pending shutdown overlay would otherwise silently change the selected snapshot.
                foreach (var suffix in new[] {"", ".bak", ".backup", ".tmp"})
                {
                    var path = Path.Combine(Config, "settings.shutdown-recovery.json" + suffix);
                    if (!File.Exists(path)) continue;
                    var previous = Unique(path) + ".previous";
                    File.Move(path, previous);
                    parked.Add(path, previous);
                }
                // Bind detachment to the exact restored bytes. A failed or stale
                // restore cannot detach a different settings file.
                var marker = Path.Combine(Config, "settings.restored.sha256");
                var markerStage = Unique(marker);
                try
                {
                    using (var sha = SHA256.Create())
                        File.WriteAllText(markerStage, BitConverter.ToString(sha.ComputeHash(bytes)).Replace("-", ""));
                    var prior = Commit(markerStage, marker);
                    string previous;
                    try { previous = Commit(stage, Settings); }
                    catch
                    {
                        // A locked settings file must not lose its earlier slot protection.
                        if (prior == null) File.Delete(marker);
                        else File.Replace(prior, marker, null);
                        throw;
                    }
                    if (prior != null)
                    {
                        try { File.Delete(prior); }
                        catch (IOException) { } // A leftover hash does not affect startup.
                        catch (UnauthorizedAccessException) { }
                    }
                    return previous;
                }
                finally { if (File.Exists(markerStage)) File.Delete(markerStage); }
            }
            catch
            {
                foreach (var pair in parked) File.Move(pair.Value, pair.Key);
                throw;
            }
            finally { if (File.Exists(stage)) File.Delete(stage); }
        }

        const string Releases = "https://github.com/LiveTrack-X/DirectPipe/releases/";
        public static async Task<string> Latest()
        {
            using (var client = new WebClient())
            {
                var list = await client.DownloadStringTaskAsync(new Uri(Releases + "latest/download/checksums.sha256"));
                var match = Regex.Matches(list, @"(?m)^[\da-fA-F]{64} +\*?DirectPipe-v([0-9]+\.[0-9]+\.[0-9]+)-Windows\.zip\r?$");
                if (match.Count != 1) throw new InvalidDataException("Windows release unavailable");
                return match[0].Groups[1].Value;
            }
        }

        public async Task<string> Repair(string version)
        {
            RequireClosed();
            if (!Regex.IsMatch(version, @"\A[0-9]+\.[0-9]+\.[0-9]+\z")) throw new InvalidDataException();
            var url = Releases + "download/v" + version + "/";
            var name = "DirectPipe-v" + version + "-Windows.zip";
            using (var client = new WebClient())
            {
                var list = await client.DownloadStringTaskAsync(new Uri(url + "checksums.sha256"));
                var hashes = Regex.Matches(list, @"(?m)^([0-9a-fA-F]{64}) +\*?" + Regex.Escape(name) + @"\r?$");
                if (hashes.Count != 1) throw new InvalidDataException("Missing or ambiguous SHA-256");
                var expected = hashes[0].Groups[1].Value;
                var bytes = await client.DownloadDataTaskAsync(new Uri(url + name));
                return await Task.Run(() => Install(bytes, expected, version));
            }
        }

        internal string Install(byte[] bytes, string expected, string version)
        {
            using (var sha = SHA256.Create())
                if (!String.Equals(BitConverter.ToString(sha.ComputeHash(bytes)).Replace("-", ""),
                                   expected, StringComparison.OrdinalIgnoreCase))
                    throw new InvalidDataException("SHA-256 mismatch");
            var stage = Unique(Host) + ".exe";
            try
            {
                using (var zip = new ZipArchive(new MemoryStream(bytes), ZipArchiveMode.Read))
                {
                    var entry = zip.Entries.Single(e => e.FullName == "DirectPipe.exe");
                    using (var input = entry.Open())
                    using (var output = new FileStream(stage, FileMode.CreateNew, FileAccess.Write))
                    { input.CopyTo(output); output.Flush(true); }
                }
                var info = FileVersionInfo.GetVersionInfo(stage);
                if (info.FileVersion != version || info.ProductVersion != version)
                    throw new InvalidDataException("Wrong DirectPipe version");
                RequireClosed();
                return Commit(stage, Host);
            }
            finally { if (File.Exists(stage)) File.Delete(stage); }
        }
    }

    internal sealed class Window : Form
    {
        static readonly Color Background = Color.FromArgb(30, 30, 46);
        static readonly Color PanelColor = Color.FromArgb(42, 42, 64);
        static readonly Color Accent = Color.FromArgb(91, 81, 216);

        static Button ActionButton(string label, bool primary)
        {
            var button = new Button { Text = label, FlatStyle = FlatStyle.Flat,
                ForeColor = Color.White, BackColor = primary ? Accent : Color.FromArgb(57, 57, 85),
                Cursor = Cursors.Hand, UseVisualStyleBackColor = false };
            button.FlatAppearance.BorderSize = 0;
            button.FlatAppearance.MouseOverBackColor = primary ? Color.SlateBlue : Color.FromArgb(75, 75, 106);
            return button;
        }

        readonly Recovery recovery = new Recovery(AppDomain.CurrentDomain.BaseDirectory);
        readonly TextBox report = new TextBox { ReadOnly = true, Multiline = true,
            ScrollBars = ScrollBars.Vertical, BackColor = PanelColor, ForeColor = Color.WhiteSmoke, BorderStyle = BorderStyle.None };
        readonly ComboBox copies = new ComboBox { DropDownStyle = ComboBoxStyle.DropDownList };
        readonly Label status = new Label { ForeColor = Color.LightSteelBlue };
        readonly List<Button> actions = new List<Button>();
        string[] paths;
        bool busy;

        void AddAction(string label, int y, Func<Task> action)
        {
            var button = ActionButton(label, actions.Count == 0);
            button.SetBounds(22, y, 476, 36);
            button.Click += async delegate {
                if (busy) return;
                busy = true;
                actions.ForEach(b => b.Enabled = false);
                copies.Enabled = false;
                status.Text = "";
                try { await action(); }
                catch (Exception ex)
                {
                    Confirm(ErrorText(ex), "");
                }
                finally
                {
                    busy = false;
                    actions.ForEach(b => b.Enabled = true);
                    copies.Enabled = true;
                    RefreshReport();
                }
            };
            Controls.Add(button);
            actions.Add(button);
        }

        void RefreshReport()
        {
            try
            {
                paths = recovery.Copies().ToArray();
                copies.Items.Clear();
                foreach (var path in paths)
                    copies.Items.Add(File.GetLastWriteTime(path).ToString("yyyy-MM-dd HH:mm") + "    " + Path.GetFileName(path));
                if (paths.Length > 0) copies.SelectedIndex = 0;
                else copies.Text = "";
                report.Text = recovery.Diagnose();
            }
            catch (Exception ex) { report.Text = ErrorText(ex); }
        }

        static string ErrorText(Exception ex)
        {
            if (ex is WebException) return "Could not reach the official release. Check your connection and retry.";
            if (ex is UnauthorizedAccessException) return "Access denied. Check the folder permissions and retry.";
            if (ex is FileNotFoundException) return "File missing. Refresh the list or repair DirectPipe.";
            if (ex is SerializationException || ex is InvalidDataException)
                return "Invalid settings or update package. Check the selected copy and retry.";
            if (ex is IOException && ex.Message.StartsWith("Quit DirectPipe", StringComparison.Ordinal))
                return ex.Message;
            return "Could not complete the operation. Check the selected file, quit DirectPipe and retry.\r\n"
                + ex.GetType().Name + " (0x" + ex.HResult.ToString("X8") + ")";
        }

        bool Confirm(string prompt, string action = "Continue")
        {
            using (var dialog = new Form { Text = Text, Font = Font, BackColor = Background, ForeColor = ForeColor,
                FormBorderStyle = FormBorderStyle.FixedDialog, MinimizeBox = false, MaximizeBox = false,
                StartPosition = FormStartPosition.CenterParent, ClientSize = new Size(480, 232) })
            {
                var text = new TextBox { Multiline = true, ReadOnly = true, Text = Regex.Replace(prompt, @"\r?\n", "\r\n"),
                    ScrollBars = ScrollBars.Vertical, BorderStyle = BorderStyle.None, BackColor = Background,
                    ForeColor = Color.WhiteSmoke, TabStop = false };
                text.SetBounds(18, 18, 444, 148);
                dialog.Controls.Add(text);
                var cancel = ActionButton(action.Length == 0 ? "Close" : "Cancel", false);
                cancel.SetBounds(344, 180, 118, 34);
                cancel.DialogResult = DialogResult.Cancel;
                dialog.Controls.Add(cancel);
                dialog.CancelButton = cancel;
                if (action.Length > 0)
                {
                    var accept = ActionButton(action, true);
                    accept.SetBounds(156, 180, 178, 34);
                    accept.DialogResult = DialogResult.OK;
                    dialog.Controls.Add(accept);
                }
                dialog.ActiveControl = cancel;
                return dialog.ShowDialog(this) == DialogResult.OK;
            }
        }

        async Task Launch(bool safe)
        {
            status.Text = "Starting...";
            using (var process = safe ? recovery.StartSafe() : Recovery.Start(recovery.Host))
            {
                for (int i = 0; i < 60; i++)
                {
                    await Task.Delay(250);
                    process.Refresh();
                    if (process.HasExited) throw new IOException("App exited. Check other instances and the log.");
                    if (process.MainWindowHandle != IntPtr.Zero)
                    {
                        status.Text = safe ? "Temporary window opened. Original settings retained."
                                           : "Window opened. Check devices and plug-ins.";
                        return;
                    }
                }
                status.Text = "Window unconfirmed. Check the tray and log.";
            }
        }

        async Task Finish(string previous)
        {
            var message = "File restored. Start DirectPipe?" +
                (previous == null ? "" : "\n\n" + "Previous file\n" + previous);
            if (Confirm(message, "Start DirectPipe")) await Launch(false);
        }

        Window()
        {
            BackColor = Background;
            ForeColor = Color.WhiteSmoke;
            copies.BackColor = PanelColor;
            copies.ForeColor = Color.WhiteSmoke;
            copies.FlatStyle = FlatStyle.Flat;
            Text = "DirectPipe Recovery";
            Font = new Font("Segoe UI", 10);
            AutoScaleMode = AutoScaleMode.Dpi;
            StartPosition = FormStartPosition.CenterScreen;
            FormBorderStyle = FormBorderStyle.FixedDialog;
            MaximizeBox = false;
            ClientSize = new Size(520, 548);
            var title = new Label { Text = "DirectPipe Recovery",
                Font = new Font(Font.FontFamily, 16, FontStyle.Bold) };
            title.SetBounds(20, 14, 480, 36);
            Controls.Add(title);
            report.SetBounds(22, 54, 476, 118);
            Controls.Add(report);
            AddAction("Start Without Plug-ins (Muted)", 182,
                () => Launch(true));
            var help = new Label { Text = "Quit DirectPipe from the tray before restoring settings or repairing." };
            help.SetBounds(22, 231, 476, 42);
            Controls.Add(help);
            report.TabStop = false;
            copies.SetBounds(22, 275, 476, 30);
            Controls.Add(copies);
            AddAction("Restore Selected Settings", 310, async delegate {
                if (copies.SelectedIndex < 0) throw new IOException("No settings copy available.");
                var path = paths[copies.SelectedIndex];
                if (Confirm("Keep the current file and restore startup settings? Slots and controls stay unchanged." +
                            "\n\n" + path + "\n→ " + recovery.Settings, "Restore Settings"))
                    await Finish(recovery.Restore(path));
            });
            AddAction("Repair DirectPipe Only", 354, async delegate {
                status.Text = "Checking GitHub...";
                var version = await Recovery.Latest();
                var old = File.Exists(recovery.Host) ? FileVersionInfo.GetVersionInfo(recovery.Host).FileVersion : "-";
                status.Text = "";
                if (!Confirm("Verify the official ZIP and replace only the app? Settings and Receivers stay unchanged." +
                             "\n\n" + old + " → " + version + "\n" + recovery.Host, "Repair DirectPipe")) return;
                status.Text = "Downloading and checking SHA-256...";
                var previous = await recovery.Repair(version);
                status.Text = "";
                await Finish(previous);
            });
            AddAction("Save Diagnostic Report", 398, delegate {
                using (var dialog = new SaveFileDialog { Title = "Save Diagnostic Report", FileName = "DirectPipe-diagnostics.txt", Filter = "Text files|*.txt" })
                    if (dialog.ShowDialog(this) == DialogResult.OK)
                        File.WriteAllText(dialog.FileName, recovery.Diagnose(), Encoding.UTF8);
                return Task.FromResult(0);
            });
            AddAction("Refresh", 442, () => Task.FromResult(0));
            status.SetBounds(22, 488, 476, 50);
            Controls.Add(status);
            FormClosing += delegate(object sender, FormClosingEventArgs e) { e.Cancel = busy; };
            RefreshReport();
        }

        [STAThread]
        static void Main()
        {
            System.Threading.Thread.CurrentThread.CurrentUICulture = System.Globalization.CultureInfo.GetCultureInfo("en-US");
            ServicePointManager.SecurityProtocol = SecurityProtocolType.Tls12;
            Application.EnableVisualStyles();
            Application.Run(new Window());
        }
    }
}
