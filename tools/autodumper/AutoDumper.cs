using System;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Security.Principal;
using System.Text;

internal static class AutoDumper
{
    private static int Main(string[] args)
    {
        Console.OutputEncoding = new UTF8Encoding(false);
        bool quiet = args.Contains("--headless");
        string root = AppDomain.CurrentDomain.BaseDirectory;
        int code = 1;
        try {
            using (var identity = WindowsIdentity.GetCurrent()) {
                if (!new WindowsPrincipal(identity).IsInRole(WindowsBuiltInRole.Administrator)) {
                    Console.WriteLine("Запрашиваю права администратора для чтения RustMe.");
                    var elevated = new ProcessStartInfo(Process.GetCurrentProcess().MainModule.FileName) {
                        UseShellExecute = true, Verb = "runas", WorkingDirectory = root,
                        Arguments = string.Join(" ", args.Select(Quote)),
                        WindowStyle = quiet ? ProcessWindowStyle.Hidden : ProcessWindowStyle.Normal
                    };
                    using (var child = Process.Start(elevated)) { child.WaitForExit(); return child.ExitCode; }
                }
            }
            string python = Path.Combine(root, "runtime", "python.exe");
            string script = Path.Combine(root, "auto_dump.py");
            if (!File.Exists(python) || !File.Exists(script)) throw new FileNotFoundException("Повреждена папка автодампера. Запусти build.ps1.");
            Console.WriteLine("Weaver AutoDumper — оставь RustMe открытым в игровом мире.");
            var start = new ProcessStartInfo(python) {
                Arguments = "-u " + Quote(script) + " " + string.Join(" ", args.Where(a => a != "--headless").Select(Quote)),
                WorkingDirectory = Path.GetFullPath(Path.Combine(root, "..", "..")), UseShellExecute = false,
                CreateNoWindow = quiet, RedirectStandardOutput = true, RedirectStandardError = true,
                StandardOutputEncoding = Encoding.UTF8, StandardErrorEncoding = Encoding.UTF8
            };
            start.EnvironmentVariables["PYTHONIOENCODING"] = "utf-8";
            using (var log = new StreamWriter(Path.Combine(root, "last-run.log"), false, new UTF8Encoding(false)))
            using (var child = new Process { StartInfo = start }) {
                object sync = new object();
                DataReceivedEventHandler receive = (sender, e) => {
                    if (e.Data == null) return;
                    lock (sync) { Console.WriteLine(e.Data); log.WriteLine(e.Data); log.Flush(); }
                };
                child.OutputDataReceived += receive;
                child.ErrorDataReceived += receive;
                child.Start(); child.BeginOutputReadLine(); child.BeginErrorReadLine(); child.WaitForExit();
                code = child.ExitCode;
            }
        } catch (Exception error) {
            Console.WriteLine("Ошибка: " + error.Message);
            File.WriteAllText(Path.Combine(root, "launcher-error.txt"), error.ToString(), Encoding.UTF8);
        }
        if (!quiet && !Console.IsInputRedirected) {
            Console.WriteLine("Нажми любую клавишу для закрытия.");
            Console.ReadKey(true);
        }
        return code;
    }

    private static string Quote(string value)
    {
        var result = new StringBuilder("\"");
        int slashes = 0;
        foreach (char c in value) {
            if (c == '\\') { slashes++; continue; }
            result.Append('\\', c == '"' ? slashes * 2 + 1 : slashes);
            result.Append(c); slashes = 0;
        }
        result.Append('\\', slashes * 2); result.Append('"');
        return result.ToString();
    }
}
