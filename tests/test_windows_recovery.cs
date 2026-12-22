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

    static int Main(string[] args)
    {
        try { Run(args); return 0; }
        catch (Exception ex)
        {
            Console.Error.WriteLine("FAIL {0} (0x{1:X8}) {2}", ex.GetType().Name, ex.HResult, ex.Message);
            return 1;
        }
    }

    static void Run(string[] args)
    {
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
        Check(File.ReadAllText(tool.Host) == "broken", "failed repair preserves executable");
        var previous = tool.Install(bytes, digest, version);
        Check(File.ReadAllText(previous) == "broken" && File.ReadAllBytes(tool.Host).SequenceEqual(File.ReadAllBytes(args[0]))
              && File.ReadAllText(tool.Settings) == working, "program repair keeps settings and previous file");

        // Optional real desktop run, never invoked by headless CI.
        if (args.Length > 1 && args[1] == "--desktop")
        {
            using (var p = Recovery.Start(tool.Host))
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
