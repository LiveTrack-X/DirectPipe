// SPDX-License-Identifier: GPL-3.0-or-later
// Run by test_windows_recovery.ps1. All writes are in a new portable fixture.
using System;
using System.IO;
using System.IO.Compression;
using System.Diagnostics;
using System.Linq;
using System.Security.Cryptography;
using System.Threading;
using DirectPipeRecovery;

class TestRecovery
{
    static void Check(bool condition, string label)
    {
        if (!condition) throw new Exception(label);
        Console.WriteLine("PASS " + label);
    }

    static void Reject(Action action, string label)
    {
        try { action(); }
        catch (Exception e) { Console.WriteLine("PASS " + label + " (" + e.GetType().Name + ")"); return; }
        throw new Exception("Unexpected acceptance: " + label);
    }

    static string Sha(byte[] bytes)
    {
        using (var sha = SHA256.Create()) return BitConverter.ToString(sha.ComputeHash(bytes)).Replace("-", "");
    }

    static byte[] TestZip(byte[] payload, params string[] names)
    {
        using (var buffer = new MemoryStream())
        {
            using (var zip = new ZipArchive(buffer, ZipArchiveMode.Create, true))
                foreach (var name in names)
                    using (var stream = zip.CreateEntry(name).Open())
                        stream.Write(payload, 0, payload.Length);
            return buffer.ToArray();
        }
    }

    static int Main(string[] args)
    {
        try { Run(args); return 0; }
        catch (Exception ex)
        {
            Console.Error.WriteLine("FAIL {0} (0x{1:X8}) {2}", ex.GetType().Name, ex.HResult, ex.Message);
            return 1;
        }
    }

    static void CheckMutedSession(Recovery tool, string slot)
    {
        var settingsBefore = File.ReadAllBytes(tool.Settings);
        var slotBefore = File.ReadAllBytes(slot);
        var baseDir = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
                                   "DirectPipe-Recovery");
        var existing = Directory.Exists(baseDir) ? Directory.GetDirectories(baseDir) : new string[0];
        var oldReceipt = Path.Combine(tool.Root, "_updated.flag");
        File.WriteAllText(oldReceipt, "untouched by temporary sessions");
        string session = null;
        using (var p = tool.StartSafe())
        {
            try
            {
                var log = "";
                for (int i = 0; i < 150 && !p.HasExited; ++i)
                {
                    Thread.Sleep(200);
                    p.Refresh();
                    if (!Directory.Exists(baseDir)) continue;
                    session = Directory.GetDirectories(baseDir, p.Id + "-*").Except(existing).SingleOrDefault();
                    if (session == null) continue;
                    var path = Path.Combine(session, "config", "directpipe.log");
                    if (!File.Exists(path)) continue;
                    using (var stream = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete))
                    using (var reader = new StreamReader(stream)) log = reader.ReadToEnd();
                    if (p.MainWindowHandle != IntPtr.Zero && log.Contains("startup ready (window)")
                        && log.Contains("Saved: settings.dppreset")) break;
                }
                Check(!p.HasExited && p.MainModule.FileName == tool.Host && p.MainWindowHandle != IntPtr.Zero &&
                      p.Responding && p.MainWindowTitle.Contains("Recovery"), "muted session uses original program and a labeled window");
                Check(session != null && log.Contains("startup ready (window)") && log.Contains("Chain: (empty)") &&
                      log.Contains("external controls disabled") && log.Contains("Saved: settings.dppreset"),
                      "isolated profile starts without processors or external controls");
                var text = File.ReadAllText(Path.Combine(session, "config", "settings.dppreset"));
                Check(System.Text.RegularExpressions.Regex.IsMatch(text, "\"outputMuted\"\\s*:\\s*true") &&
                      System.Text.RegularExpressions.Regex.IsMatch(text, "\"ipcEnabled\"\\s*:\\s*false"),
                      "output muted and IPC disabled after first save");
                Check(Directory.GetFiles(session, "*.exe", SearchOption.AllDirectories).Length == 0,
                      "no program copied into the profile");
                Check(File.ReadAllBytes(tool.Settings).SequenceEqual(settingsBefore) &&
                      File.ReadAllBytes(slot).SequenceEqual(slotBefore) &&
                      File.ReadAllText(oldReceipt) == "untouched by temporary sessions",
                      "normal settings, slot and update receipt remain unchanged");
                Check(p.CloseMainWindow() && p.WaitForExit(12000) && p.ExitCode == 0,
                      "closing a recovery window exits instead of holding the program in the tray");
            }
            finally
            {
                if (!p.HasExited && p.MainModule.FileName == tool.Host) { p.Kill(); p.WaitForExit(); }
            }
        }
        File.Delete(oldReceipt);
        if (session != null && Directory.GetParent(session).FullName == baseDir && !existing.Contains(session))
            Directory.Delete(session, true);
    }

    static void Run(string[] args)
    {
        const string site = "https://github.com/LiveTrack-X/DirectPipe/releases/";
        const string asset = "download/v4.5.5/DirectPipe-v4.5.5-Windows.zip";
        Check(Recovery.IsReleaseUrl(new Uri(site + asset)) &&
              Recovery.IsReleaseUrl(new Uri(site + "latest/download/checksums.sha256")) &&
              Recovery.IsReleaseUrl(new Uri("https://release-assets.githubusercontent.com/github-production-release-asset/1165581822/abc-def?key=test")),
              "official package, manifest and asset store");
        foreach (var url in new[] {
            "http://github.com/LiveTrack-X/DirectPipe/releases/" + asset,
            "https://github.com.example.invalid/LiveTrack-X/DirectPipe/releases/" + asset,
            "https://github.com/other/DirectPipe/releases/" + asset,
            site + "download/v4.5.5/DirectPipe-v4.5.4-Windows.zip",
            site + "download/v4.5.5/DirectPipe-Recovery.exe",
            site + "latest/download/checksums.sha256?source=other",
            "https://release-assets.githubusercontent.com/github-production-release-asset/999/abc-def",
            "https://name@github.com/LiveTrack-X/DirectPipe/releases/" + asset,
            "https://github.com:8081/LiveTrack-X/DirectPipe/releases/" + asset
        }) Check(!Recovery.IsReleaseUrl(new Uri(url)), "reject unrelated download " + url);
        var line = new string('a', 64) + "  DirectPipe-v4.5.5-Windows.zip\n";
        var release = Recovery.ReleasePackage.Parse(line + new string('b', 64) + "  DirectPipe-Recovery.exe\n");
        Check(release.Version == "4.5.5" && release.Sha256 == new string('A', 64), "release preview pins ZIP checksum");
        foreach (var text in new[] {line + line, line + "invalid *DirectPipe-v4.5.5-Windows.zip",
                                   line.Replace("4.5.5", "04.5.5"), line.Replace("4.5.5", "4.5"),
                                   line.Replace("4.5.5", "4.5.5.1"), line.Replace("Windows", "Linux")})
            Reject(() => Recovery.ReleasePackage.Parse(text), "ambiguous or malformed checksum list");
        foreach (var advertised in new[] { -1, 1, 4, 64 })
            Reject(() => Recovery.CopyLimited(new MemoryStream(new byte[3]), Stream.Null, advertised, 2),
                   "oversized or mismatched response");
        Reject(() => Recovery.CopyLimited(new MemoryStream(new byte[1]), Stream.Null, 3, 3),
               "truncated response");
        Recovery.CopyLimited(new MemoryStream(new byte[3]), Stream.Null, 3, 3);
        var root = Directory.CreateDirectory(Path.Combine(Path.GetTempPath(), "DP 복구 " + Guid.NewGuid().ToString("N"))).FullName;
        Console.WriteLine(root);
        File.WriteAllText(Path.Combine(root, "portable.flag"), "");
        var tool = new Recovery(root);
        Check(tool.Config == Path.Combine(root, "config"), "portable scope");
        Directory.CreateDirectory(Path.Combine(tool.Config, "Slots"));
        var slot = Path.Combine(tool.Config, "Slots", "slot_A.dppreset");
        var copy = Path.Combine(tool.Config, "settings.last-good.dppreset");
        var overlay = Path.Combine(tool.Config, "settings.shutdown-recovery.json");
        const string failed = "{\"version\":4,\"activeSlot\":0,\"plugins\":[{\"name\":\"Missing A\",\"path\":\"C:/DirectPipe-Test-Missing/a.vst3\"}]}";
        const string working = "{\"version\":4,\"activeSlot\":0,\"plugins\":[{\"name\":\"Filter\",\"type\":\"builtin_filter\"}],\"outputMuted\":true,\"ipcEnabled\":false}";
        const string originalSlot = "{\"version\":4,\"plugins\":[{\"name\":\"Auto Gain\",\"type\":\"builtin_auto_gain\"}]}";
        File.WriteAllText(slot, originalSlot);
        File.WriteAllText(tool.Settings, failed);
        File.WriteAllText(overlay, "{\"version\":4,\"outputMuted\":false}");
        File.WriteAllText(copy, "{broken");
        Check(tool.Diagnose().Contains("Missing A"), "missing path identified");
        File.WriteAllText(copy, working);
        Reject(() => tool.Restore(copy), "missing host blocks settings restore");
        File.WriteAllText(tool.Host, "broken");
        Reject(() => tool.Restore(copy), "damaged host blocks settings restore");
        foreach (var older in args.Skip(1).Where(a => a != "--desktop"))
        {
            File.Copy(older, tool.Host, true);
            Check(tool.Diagnose().Contains("Repair DirectPipe before"), "incompatible program identified");
            Reject(() => tool.Restore(copy), "unsupported host cannot overwrite restored slot");
            Check(File.ReadAllText(tool.Settings) == failed && File.ReadAllText(slot) == originalSlot &&
                  File.Exists(overlay) && !File.Exists(Path.Combine(tool.Config, "settings.restored.sha256")),
                  "unsupported host leaves profile unchanged");
        }
        File.Copy(args[0], tool.Host, true);
        File.WriteAllText(copy, "{broken");
        Reject(() => tool.Restore(copy), "invalid snapshot");
        Check(File.ReadAllText(tool.Settings) == failed && File.Exists(overlay), "failed restore leaves inputs intact");
        File.WriteAllText(copy, working);
        var marker = Path.Combine(tool.Config, "settings.restored.sha256");
        var priorHash = Sha(File.ReadAllBytes(tool.Settings));
        File.WriteAllText(marker, priorHash);
        using (var locked = File.Open(tool.Settings, FileMode.Open, FileAccess.Read, FileShare.Read))
            Reject(() => tool.Restore(copy), "locked settings block restore");
        Check(File.ReadAllText(marker) == priorHash && File.ReadAllText(tool.Settings) == failed &&
              File.Exists(overlay), "failed replacement rolls back slot protection and overlay");
        var saved = tool.Restore(copy);
        Check(File.ReadAllText(saved) == failed && File.ReadAllText(tool.Settings) == working &&
              File.ReadAllText(slot) == originalSlot && !File.Exists(overlay), "restore preserves original and slots");
        Check(File.ReadAllText(Path.Combine(tool.Config, "settings.restored.sha256")) == Sha(File.ReadAllBytes(copy)),
              "slot protection bound to snapshot");

        var version = FileVersionInfo.GetVersionInfo(args[0]).FileVersion;
        var zip = Path.Combine(root, "app.zip");
        using (var archive = ZipFile.Open(zip, ZipArchiveMode.Create))
            archive.CreateEntryFromFile(args[0], "DirectPipe.exe");
        var bytes = File.ReadAllBytes(zip);
        var digest = Sha(bytes);
        File.WriteAllText(tool.Host, "broken");
        Reject(() => tool.Install(bytes, "BAD", version), "wrong checksum");
        Reject(() => tool.Install(bytes, digest, "0.0.0"), "wrong version");
        var binary = File.ReadAllBytes(args[0]);
        var duplicate = TestZip(binary, "DirectPipe.exe", "DIRECTPIPE.EXE");
        Reject(() => tool.Install(duplicate, Sha(duplicate), version), "ambiguous host entry");
        var wrongMachine = (byte[])binary.Clone();
        var pe = BitConverter.ToInt32(wrongMachine, 60);
        wrongMachine[pe + 4] = 0x4c;
        wrongMachine[pe + 5] = 0x01;
        var wrongArchitecture = TestZip(wrongMachine, "DirectPipe.exe");
        Reject(() => tool.Install(wrongArchitecture, Sha(wrongArchitecture), version), "non-x64 package");
        var renamed = File.ReadAllBytes(Path.Combine(Path.GetDirectoryName(args[0]), "DirectPipe Recovery.exe"));
        var wrongProduct = TestZip(renamed, "DirectPipe.exe");
        Reject(() => tool.Install(wrongProduct, Sha(wrongProduct), version), "Recovery cannot replace the host");
        Check(!Directory.GetFiles(root).Any(p => Path.GetFileName(p).StartsWith("DirectPipe.exe.", StringComparison.OrdinalIgnoreCase)),
              "no orphaned program or backup after rejection");
        Check(File.ReadAllText(tool.Host) == "broken", "failed repair preserves executable");
        Reject(() => tool.StartSafe(), "invalid host cannot enter a recovery session");
        var previous = tool.Install(bytes, digest, version);
        Check(File.ReadAllText(previous) == "broken" && File.ReadAllBytes(tool.Host).SequenceEqual(File.ReadAllBytes(args[0]))
              && File.ReadAllText(tool.Settings) == working, "program repair keeps settings and previous file");
        using (var f = File.Open(tool.Host, FileMode.Append, FileAccess.Write)) f.WriteByte(0);
        Reject(() => tool.Start(), "changed application cannot restart after repair");
        File.WriteAllBytes(tool.Host, binary);

        // Optional real desktop run, never invoked by headless CI.
        if (args.Length > 1 && args[1] == "--desktop")
        {
            CheckMutedSession(tool, slot);
            var scanLog = Path.Combine(tool.Config, "scanner-log.txt");
            File.WriteAllText(scanLog, "original scanner log");
            var plugins = Directory.CreateDirectory(Path.Combine(root, "empty plugins")).FullName;
            var scanArgs = "--scan-recovery " + String.Join(" ", new[] {
                plugins, Path.Combine(root, "result.xml"), Path.Combine(root, "marker.txt"),
                Path.Combine(root, "blacklist.txt"), "directory"
            }.Select(a => "\"" + a + "\""));
            using (var scan = Process.Start(new ProcessStartInfo(tool.Host, scanArgs) {
                UseShellExecute = false, WorkingDirectory = root
            }))
            {
                try
                {
                    Check(scan.WaitForExit(15000) && scan.ExitCode == 0 && File.Exists(Path.Combine(root, "result.xml")) &&
                          File.ReadAllText(scanLog) == "original scanner log", "isolated scan leaves normal scanner log intact");
                }
                finally { if (!scan.HasExited && scan.MainModule.FileName == tool.Host) { scan.Kill(); scan.WaitForExit(); } }
            }
            using (var p = tool.Start())
            {
                try
                {
                    // The host keeps its log open for writing. Wait for this fresh
                    // portable session to reach both startup and the first autosave.
                    var logPath = Path.Combine(tool.Config, "directpipe.log");
                    var log = "";
                    for (int i = 0; i < 150 && !p.HasExited; ++i)
                    {
                        Thread.Sleep(200);
                        p.Refresh();
                        if (!File.Exists(logPath)) continue;
                        using (var stream = new FileStream(logPath, FileMode.Open, FileAccess.Read,
                                                          FileShare.ReadWrite | FileShare.Delete))
                        using (var reader = new StreamReader(stream)) log = reader.ReadToEnd();
                        if (p.MainWindowHandle != IntPtr.Zero && log.Contains("startup ready (window)")
                            && log.Contains("Saved: settings.dppreset")) break;
                    }
                    Check(!p.HasExited && p.MainWindowHandle != IntPtr.Zero && p.Responding &&
                          log.Contains("startup ready (window)"), "repaired app opens a responsive window");
                    Check(log.Contains("Chain: Filter") && log.Contains("Active slot: none"),
                          "recovered Filter starts detached");
                    Check(log.Contains("Saved: settings.dppreset"), "startup autosave completed");
                    Check(File.ReadAllText(slot) == originalSlot, "different slot survives startup autosave");
                    Reject(() => tool.Restore(copy), "running host blocks restore");
                    Reject(() => tool.Install(bytes, digest, version), "running host blocks replacement");
                }
                finally
                {
                    if (!p.HasExited && p.MainModule.FileName == tool.Host) { p.Kill(); p.WaitForExit(); }
                }
            }
        }
        Directory.Delete(root, true);
    }
}
