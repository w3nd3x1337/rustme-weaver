using System;
using System.Diagnostics;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Reflection;
using System.Security.Cryptography;
using System.Threading;
using System.Windows.Forms;

static class Bootstrap
{
    [STAThread]
    static int Main(string[] args)
    {
        try
        {
            string root = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "weaver", "@PACKAGE_ID@");
            using (var mutex = new Mutex(false, @"Local\weaver-package-@PACKAGE_ID@"))
            {
                try { if (!mutex.WaitOne(60000)) throw new IOException("Another weaver instance is still unpacking."); }
                catch (AbandonedMutexException) { }
                try
                {
                    Directory.CreateDirectory(root);
                    using (var stream = Assembly.GetExecutingAssembly().GetManifestResourceStream("payload.zip"))
                    using (var archive = new ZipArchive(stream, ZipArchiveMode.Read))
                    {
                        foreach (var entry in archive.Entries)
                        {
                            string target = Path.GetFullPath(Path.Combine(root, entry.FullName.Replace('/', Path.DirectorySeparatorChar)));
                            if (!target.StartsWith(root + Path.DirectorySeparatorChar, StringComparison.OrdinalIgnoreCase)) throw new IOException("Invalid package path.");
                            // Verify immutable package files, preserving settings created at runtime.
                            bool identical = false;
                            if (File.Exists(target))
                            {
                                using (var sha = SHA256.Create())
                                using (var original = entry.Open())
                                using (var existing = File.OpenRead(target))
                                    identical = sha.ComputeHash(original).SequenceEqual(sha.ComputeHash(existing));
                            }
                            if (identical) continue;
                            Directory.CreateDirectory(Path.GetDirectoryName(target));
                            string temporary = target + ".unpacking";
                            using (var input = entry.Open())
                            using (var output = File.Create(temporary)) input.CopyTo(output);
                            if (File.Exists(target)) File.Delete(target);
                            File.Move(temporary, target);
                        }
                    }
                }
                finally { mutex.ReleaseMutex(); }
            }
            if (args.Contains("--verify-package"))
            {
                var check = new ProcessStartInfo(Path.Combine(root, "runtime", "python", "python.exe"), "-c \"import ctypes,json,subprocess,struct,pathlib; print('Bundled Python OK')\"");
                check.WorkingDirectory = root;
                check.UseShellExecute = false;
                check.CreateNoWindow = true;
                using (var process = Process.Start(check)) { process.WaitForExit(); if (process.ExitCode != 0) return process.ExitCode; }
                File.WriteAllText(Path.Combine(root, "package-verification.txt"), "Package extracted and bundled Python passed. Game loading was not tested.");
                return 0;
            }
            string arguments = args.Contains("--dashboard") ? "--dashboard" : "";
            using (var child = Process.Start(new ProcessStartInfo(Path.Combine(root, "Loader", "weaver.Loader.exe"), arguments) { WorkingDirectory = root, UseShellExecute = false }))
            { child.WaitForExit(); return child.ExitCode; }
        }
        catch (Exception error)
        {
            string log = Path.Combine(Path.GetTempPath(), "weaver-package-error.txt");
            File.WriteAllText(log, error.ToString());
            if (!args.Contains("--verify-package")) MessageBox.Show(error.Message + "\n\n" + log, "weaver", MessageBoxButtons.OK, MessageBoxIcon.Error);
            return 1;
        }
    }
}
