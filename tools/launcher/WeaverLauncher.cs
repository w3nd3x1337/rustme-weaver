using System;
using System.Collections.Generic;
using System.ComponentModel;
using System.Diagnostics;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Runtime.InteropServices;
using System.Security.Principal;
using System.Security.Cryptography;
using System.Text;
using System.Threading;
using System.Web.Script.Serialization;

internal static class WeaverLauncher
{
    [DllImport("kernel32.dll")] private static extern bool FreeConsole();
    [DllImport("kernel32.dll")] private static extern ulong GetTickCount64();
    private static readonly JavaScriptSerializer Json = new JavaScriptSerializer { MaxJsonLength = int.MaxValue };
    private static readonly object LogLock = new object();
    private static StreamWriter log;

    private static int Main(string[] args)
    {
        Console.OutputEncoding = new UTF8Encoding(false);
        bool noPause = args.Contains("--no-pause");
        try {
            if (args.Contains("--self-test")) { SelfTest(); return 0; }
            if (args.Any(a => a != "--no-pause" && a != "--check")) throw new ArgumentException("Неизвестный аргумент запуска.");
            using (var identity = WindowsIdentity.GetCurrent()) {
                if (!new WindowsPrincipal(identity).IsInRole(WindowsBuiltInRole.Administrator)) {
                    Console.WriteLine("Запрашиваю права администратора...");
                    var info = new ProcessStartInfo(Process.GetCurrentProcess().MainModule.FileName) {
                        Arguments = string.Join(" ", args.Select(Quote)), UseShellExecute = true, Verb = "runas",
                        WorkingDirectory = AppDomain.CurrentDomain.BaseDirectory,
                        WindowStyle = noPause ? ProcessWindowStyle.Hidden : ProcessWindowStyle.Normal
                    };
                    using (var child = Process.Start(info)) { FreeConsole(); child.WaitForExit(); return child.ExitCode; }
                }
            }
            string project = FindProject(AppDomain.CurrentDomain.BaseDirectory);
            string logs = Path.Combine(project, "tools", "launcher", "logs");
            Directory.CreateDirectory(logs);
            string logfile = Path.Combine(logs, DateTime.UtcNow.ToString("yyyyMMdd-HHmmss-fffffff") + ".log");
            using (log = new StreamWriter(logfile, false, new UTF8Encoding(false))) {
                log.AutoFlush = true;
                using (var mutex = new Mutex(false, "Local\\WeaverLauncher")) {
                    bool locked;
                    try { locked = mutex.WaitOne(0); } catch (AbandonedMutexException) { locked = true; }
                    if (!locked) throw new InvalidOperationException("Другой запуск Weaver уже выполняется.");
                    try { Launch(project, args.Contains("--check")); }
                    finally { mutex.ReleaseMutex(); }
                }
            }
            return 0;
        } catch (Exception error) {
            Console.ForegroundColor = ConsoleColor.Red;
            Console.WriteLine("Ошибка: " + error.Message);
            Console.ResetColor();
            try {
                string path = Path.Combine(AppDomain.CurrentDomain.BaseDirectory, "loader-error.txt");
                File.WriteAllText(path, DateTime.Now.ToString("O") + Environment.NewLine + error, new UTF8Encoding(false));
                Console.WriteLine("Подробности: " + path);
            } catch { }
            if (!noPause && !Console.IsInputRedirected) {
                Console.WriteLine("Нажми Enter, чтобы закрыть консоль.");
                Console.ReadLine();
            }
            return 1;
        }
    }

    private static void Write(string message)
    {
        lock (LogLock) { Console.WriteLine(message); if (log != null) log.WriteLine(message); }
    }

    private static readonly string[] RuntimeCandidates = {
        @"bin\FreeCum\Release",
        @"bin\HudAim\Release",
        @"bin\Prediction\Release",
        @"bin\PressModules20261121\Release",
        @"bin\Release",
    };

    private static string FindRuntime(string project)
    {
        string configured = Environment.GetEnvironmentVariable("WEAVER_RUNTIME");
        if (!string.IsNullOrWhiteSpace(configured)) {
            string path = Path.GetFullPath(configured);
            if (File.Exists(Path.Combine(path, "weaver.dll"))) return path;
        }
        foreach (string relative in RuntimeCandidates) {
            string path = Path.Combine(project, relative);
            if (File.Exists(Path.Combine(path, "weaver.dll"))) return path;
        }
        return null;
    }

    private static string FindProject(string start)
    {
        for (var directory = new DirectoryInfo(start); directory != null; directory = directory.Parent) {
            if (FindRuntime(directory.FullName) != null) return directory.FullName;
        }
        throw new FileNotFoundException(
            "Помести WeaverLoader.exe в папку weaver-rustme. Не найдена weaver.dll. " +
            "Ожидаемые папки: " + string.Join(", ", RuntimeCandidates) +
            ". Либо задай WEAVER_RUNTIME=<папка с weaver.dll и Loader.exe>.");
    }

    private static Process FindGame()
    {
        var matches = new List<Process>();
        foreach (var process in Process.GetProcessesByName("rustme")) {
            try {
                if (process.Modules.Cast<ProcessModule>().Any(m => m.ModuleName.Equals("jvm.dll", StringComparison.OrdinalIgnoreCase))) matches.Add(process);
                else process.Dispose();
            } catch (InvalidOperationException) { process.Dispose(); }
            catch (Win32Exception) { process.Dispose(); }
        }
        if (matches.Count != 1) {
            foreach (var process in matches) process.Dispose();
            throw new InvalidOperationException("Нужна одна открытая игра RustMe. Найдено игровых процессов: " + matches.Count + ".");
        }
        return matches[0];
    }

    private static Dictionary<string, object> ReadJson(string path)
    {
        using (var stream = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete))
        using (var reader = new StreamReader(stream, Encoding.UTF8, true)) return Json.Deserialize<Dictionary<string, object>>(reader.ReadToEnd());
    }

    private static string Value(Dictionary<string, object> data, string key)
    {
        object value;
        return data != null && data.TryGetValue(key, out value) ? Convert.ToString(value, CultureInfo.InvariantCulture) : "";
    }

    private static bool IsTrue(Dictionary<string, object> data, string key) { return Value(data, key).Equals("True", StringComparison.OrdinalIgnoreCase); }
    private static bool SameLibrary(string first, string second)
    {
        if (!File.Exists(first) || !File.Exists(second)) return false;
        using (var hash = SHA256.Create())
        using (var a = File.OpenRead(first))
        using (var b = File.OpenRead(second)) return hash.ComputeHash(a).SequenceEqual(hash.ComputeHash(b));
    }

    private static string LibraryHash(string path)
    {
        using (var hash = SHA256.Create())
        using (var file = File.OpenRead(path)) return BitConverter.ToString(hash.ComputeHash(file)).Replace("-", "");
    }

    private static bool SessionMatches(string path, Process game)
    {
        try {
            var data = ReadJson(path);
            return Value(data, "processId") == game.Id.ToString(CultureInfo.InvariantCulture)
                && Value(data, "processStartUtcTicks") == game.StartTime.ToUniversalTime().Ticks.ToString(CultureInfo.InvariantCulture)
                && Value(data, "liveFields").Length > 0;
        } catch (IOException) { return false; }
        catch (ArgumentException) { return false; }
        catch (InvalidOperationException) { return false; }
    }

    private static bool Fresh(Dictionary<string, object> status, int pid, ulong minimumTick)
    {
        ulong tick;
        return Value(status, "processId") == pid.ToString(CultureInfo.InvariantCulture)
            && ulong.TryParse(Value(status, "tick"), out tick) && tick >= minimumTick && tick <= GetTickCount64();
    }

    private static void RequireFile(string path)
    {
        if (!File.Exists(path)) throw new FileNotFoundException("Не найден файл: " + path);
    }

    private static void Run(string program, string workingDirectory, int timeout, params string[] args)
    {
        var info = new ProcessStartInfo(program, string.Join(" ", args.Select(Quote))) {
            WorkingDirectory = workingDirectory, UseShellExecute = false, CreateNoWindow = true,
            RedirectStandardOutput = true, RedirectStandardError = true,
            StandardOutputEncoding = Encoding.UTF8, StandardErrorEncoding = Encoding.UTF8
        };
        using (var child = new Process { StartInfo = info }) {
            var diagnostics = new Queue<string>();
            DataReceivedEventHandler receive = (sender, e) => {
                if (e.Data == null) return;
                Write(e.Data);
                lock(diagnostics){diagnostics.Enqueue(e.Data);while(diagnostics.Count>12)diagnostics.Dequeue();}
            };
            child.OutputDataReceived += receive;
            child.ErrorDataReceived += receive;
            child.Start(); child.BeginOutputReadLine(); child.BeginErrorReadLine();
            if (!child.WaitForExit(timeout)) throw new TimeoutException("Превышено время ожидания " + Path.GetFileName(program) + ". Процесс не завершён принудительно; повторный запуск пока не выполняй.");
            child.WaitForExit();
            if (child.ExitCode != 0) throw new InvalidOperationException(Path.GetFileName(program) + " завершился с кодом " + child.ExitCode + "." + Environment.NewLine + string.Join(Environment.NewLine, diagnostics.ToArray()));
        }
    }

    private static void Launch(string project, bool checkOnly)
    {
        string runtime = FindRuntime(project);
        if (runtime == null) throw new FileNotFoundException("Не найдена папка запуска с weaver.dll. Собери проект заново или задай WEAVER_RUNTIME.");
        string injector = Path.Combine(runtime, "Loader.exe");
        string library = Path.Combine(runtime, "weaver.dll");
        string session = Path.Combine(runtime, "session.json");
        string statusFile = Path.Combine(runtime, "internal-status.json");
        RequireFile(injector); RequireFile(library);
        Write("DLL: " + library + " | SHA256 " + LibraryHash(library));
        using (var game = FindGame()) {
            long startTicks = game.StartTime.ToUniversalTime().Ticks;
            Write("Weaver | RustMe PID " + game.Id);
            if (!checkOnly) {
                string dumper = Path.Combine(project, "tools", "autodumper", "AutoDumper.exe");
                RequireFile(dumper);
                Write("Проверяю прежние оффсеты. Полный дамп нужен только при несовпадении схемы...");
                Run(dumper, project, 1200000, "--headless", "--ensure", "--pid", game.Id.ToString(CultureInfo.InvariantCulture));
                if (!SessionMatches(session, game)) throw new InvalidOperationException("Дампер не подготовил привязку к текущей игре.");
            }
            if (!SessionMatches(session, game)) throw new InvalidOperationException("Не подтверждена привязка адресов к текущему процессу. Запусти лоадер без --check.");
            if (checkOnly) { Write("Проверка пройдена: игра, DLL, инжектор и сессия доступны. Инжект не выполнялся."); return; }
            game.Refresh();
            if (game.HasExited || game.StartTime.ToUniversalTime().Ticks != startTicks) throw new InvalidOperationException("Игра перезапущена во время подготовки.");
            var modules = game.Modules.Cast<ProcessModule>().Where(m => m.ModuleName.StartsWith("weaver", StringComparison.OrdinalIgnoreCase)
                && m.ModuleName.EndsWith(".dll", StringComparison.OrdinalIgnoreCase)
                && Path.GetDirectoryName(m.FileName).Equals(runtime, StringComparison.OrdinalIgnoreCase)).ToArray();
            string pointer = Path.Combine(runtime, "loaded-dll.txt");
            string loaded = File.Exists(pointer) ? File.ReadAllText(pointer).Trim() : "";
            if (modules.Length > 0) {
                try {
                    var status = ReadJson(statusFile);
                    ulong now = GetTickCount64();
                    if (Fresh(status, game.Id, now > 5000 ? now - 5000 : 0) && IsTrue(status, "running")) {
                        string activeLibrary = modules.Any(m => m.FileName.Equals(loaded, StringComparison.OrdinalIgnoreCase)) ? loaded : modules[modules.Length - 1].FileName;
                        if (SameLibrary(library, activeLibrary)) {
                            Write("Подхватываю обновлённые привязки модулей...");
                        }
                        Write("Останавливаю предыдущую версию перед обновлением клиента и привязок...");
                        ulong stopTick = GetTickCount64();
                        Run(injector, runtime, 45000, game.Id.ToString(CultureInfo.InvariantCulture), activeLibrary, "stop");
                        var stopping = Stopwatch.StartNew(); bool stopped = false;
                        while (stopping.ElapsedMilliseconds < 10000) {
                            try { var next = ReadJson(statusFile); if (Fresh(next, game.Id, stopTick) && !IsTrue(next, "running")) { stopped = true; break; } }
                            catch (IOException) { } catch (ArgumentException) { }
                            Thread.Sleep(100);
                        }
                        if (!stopped) throw new TimeoutException("Предыдущая версия не подтвердила остановку. Перезапусти игру и открой лоадер снова.");
                    }
                } catch (IOException) { }
                catch (ArgumentException) { }
            }
            string selected = modules.Where(m => SameLibrary(library, m.FileName)).Select(m => m.FileName).LastOrDefault();
            if (selected == null) {
                selected = Path.Combine(runtime, "weaver-launch-" + DateTime.UtcNow.Ticks + ".dll");
                File.Copy(library, selected, false);
            }
            File.WriteAllText(pointer, selected, new UTF8Encoding(false));
            ulong injectionTick = GetTickCount64();
            Write("Выполняю инжект...");
            Run(injector, runtime, 45000, game.Id.ToString(CultureInfo.InvariantCulture), selected);
            Write("Ожидаю готовность клиента...");
            var timer = Stopwatch.StartNew();
            string lastError = "";
            bool loadedWaitingForRender = false;
            while (timer.ElapsedMilliseconds < 60000) {
                game.Refresh();
                if (game.HasExited) throw new InvalidOperationException("Игра закрылась во время запуска.");
                try {
                    var status = ReadJson(statusFile);
                    if (Fresh(status, game.Id, injectionTick)) {
                        lastError = Value(status, "error");
                        loadedWaitingForRender = IsTrue(status, "running") && IsTrue(status, "cameraValid") && lastError.Length == 0;
                        if (IsTrue(status, "running") && IsTrue(status, "guiReady") && lastError.Length == 0) { Write("Инжект выполнен. Insert — меню, F10 — отключение."); return; }
                        if (!IsTrue(status, "running")) throw new InvalidOperationException("Клиент остановился: " + lastError);
                    }
                } catch (IOException) { }
                catch (ArgumentException) { }
                Thread.Sleep(150);
            }
            if (loadedWaitingForRender) { Write("Клиент загружен, данные игры читаются. Открой окно RustMe: интерфейс появится при возобновлении отрисовки."); return; }
            throw new TimeoutException("Клиент не подтвердил готовность." + (lastError.Length > 0 ? " Причина: " + lastError : " Проверь, что игровой мир загружен.") + " Журнал: " + Path.Combine(runtime, "internal-log.txt"));
        }
    }

    private static string Quote(string value)
    {
        var result = new StringBuilder("\""); int slashes = 0;
        foreach (char c in value) {
            if (c == '\\') { slashes++; continue; }
            result.Append('\\', c == '"' ? slashes * 2 + 1 : slashes); result.Append(c); slashes = 0;
        }
        result.Append('\\', slashes * 2); result.Append('"'); return result.ToString();
    }

    private static void SelfTest()
    {
        if (Quote("a b") != "\"a b\"" || Quote("x\\") != "\"x\\\\\"") throw new Exception("Ошибка экранирования аргументов");
        var good = Json.Deserialize<Dictionary<string, object>>("{\"processId\":7,\"tick\":0,\"running\":true,\"guiReady\":true,\"error\":\"\"}");
        if (!Fresh(good, 7, 0) || Fresh(good, 8, 0) || Fresh(good, 7, 1) || !IsTrue(good, "guiReady")) throw new Exception("Ошибка проверки статуса");
        Write("PASS: аргументы, PID, свежесть статуса и признаки готовности.");
    }
}
