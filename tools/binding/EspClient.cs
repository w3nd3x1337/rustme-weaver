using System;
using System.Collections.Generic;
using System.ComponentModel;
using System.Diagnostics;
using System.Drawing;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Runtime.InteropServices;
using System.Text;
using System.Web.Script.Serialization;
using System.Windows.Forms;

namespace RustmeSnapshotEsp
{
    public sealed class SessionConfig
    {
        public int processId;
        public string processStartUtcTicks;
        public string minecraftKlass;
        public string timerKlass;
        public string hitMarkerKlass,hitMarkerKindKlass,hitMarkerObject;
        public string lootWidgetKlass,lootSlotKlass,widgetBaseKlass,containerModelKlass,playerInventoryKlass;
        public string cameraKlass;
        public string klassBase;
        public int klassShift;
        public int oopShift;
        public string arrayListKlass;
        public string boundsKlass;
        public string renderManagerKlass;
        public string directFloatBufferKlass;
        public string directIntBufferKlass;
        public string entityBaseKlass;
        public string stringKlass;
        public string profileKlass;
        public string metabolismHolderKlass, metabolismStateKlass, metabolismKlass;
        public string appKlass,settingsKlass,mainSettingsKlass,keyCategoryKlass,keyNodeKlass,keyBindingKlass,fireHolderKlass,fireProfileKlass,networkInfoKlass;
        public string guiContainerKlass,chatKlass,generalSettingsKlass,floatNodeKlass,boxedFloatKlass,booleanNodeKlass,boxedBooleanKlass;
        public string itemStackKlass,nbtCompoundKlass,nbtMapKlass,nbtStringKlass,nbtIntKlass;
        public string resourceLocationKlass,spriteKlass,spriteHolderKlass,linkedEntryKlass;
        public int arrayListSize;
        public int arrayListData;
        public string sourceDump;
    }

    public sealed class ClassTemplate { public string key; public string name; public int? statusBack; public string fieldBytes; }
    public sealed class BindingTemplate { public string sourceDump; public uint jvmTimestamp; public int jvmSize; public string constantPoolVtableRva; public ClassTemplate[] classes; public int arrayListSize; public int arrayListData; }

    internal static class Native
    {
        [DllImport("kernel32.dll", SetLastError = true)] internal static extern IntPtr OpenProcess(uint access, bool inherit, uint pid);
        [DllImport("kernel32.dll", SetLastError = true)] internal static extern bool ReadProcessMemory(IntPtr process, IntPtr address, byte[] data, UIntPtr count, out UIntPtr read);
        [DllImport("kernel32.dll")] internal static extern bool CloseHandle(IntPtr handle);
        [DllImport("kernel32.dll", SetLastError = true)] internal static extern UIntPtr VirtualQueryEx(IntPtr process, IntPtr address, out MemoryInfo info, UIntPtr size);
        [DllImport("user32.dll")] internal static extern bool SetProcessDPIAware();
        [DllImport("user32.dll")] internal static extern bool GetClientRect(IntPtr window, out Rect rect);
        [DllImport("user32.dll")] internal static extern bool ClientToScreen(IntPtr window, ref Point point);
        [DllImport("user32.dll")] internal static extern IntPtr GetForegroundWindow();
        [DllImport("user32.dll")] internal static extern short GetAsyncKeyState(int key);
        [DllImport("user32.dll")] internal static extern bool IsWindowVisible(IntPtr window);
        [StructLayout(LayoutKind.Sequential)] internal struct Rect { internal int left, top, right, bottom; }
        [StructLayout(LayoutKind.Sequential)] internal struct MemoryInfo { internal ulong baseAddress, allocationBase; internal uint allocationProtect, alignment; internal ulong regionSize; internal uint state, protect, type, padding; }
    }

    internal sealed class Memory : IDisposable
    {
        private IntPtr handle;
        private readonly int oopShift;
        internal Memory(int pid, int shift)
        {
            oopShift = shift;
            handle = Native.OpenProcess(0x410, false, (uint)pid);
            if (handle == IntPtr.Zero) throw new Win32Exception(Marshal.GetLastWin32Error(), "OpenProcess: нет доступа к чтению процесса");
        }
        internal byte[] Read(ulong address, int size)
        {
            if (address < 0x10000 || size <= 0 || size > 4 * 1024 * 1024) throw new InvalidDataException("Недопустимый адрес или размер");
            byte[] data = new byte[size];
            UIntPtr read;
            if (!Native.ReadProcessMemory(handle, new IntPtr(unchecked((long)address)), data, new UIntPtr((uint)size), out read) || read.ToUInt64() != (ulong)size)
                throw new Win32Exception(Marshal.GetLastWin32Error(), "ReadProcessMemory: чтение не выполнено");
            return data;
        }
        internal uint U32(ulong a) { return BitConverter.ToUInt32(Read(a, 4), 0); }
        internal ulong U64(ulong a) { return BitConverter.ToUInt64(Read(a, 8), 0); }
        internal ulong Oop(ulong a) { return (ulong)U32(a) << oopShift; }
        internal List<Native.MemoryInfo> Regions()
        {
            List<Native.MemoryInfo> result = new List<Native.MemoryInfo>();
            ulong address = 0;
            while (address < 0x7FFFFFFFFFFF) {
                Native.MemoryInfo info;
                if (Native.VirtualQueryEx(handle, new IntPtr((long)address), out info, new UIntPtr((uint)Marshal.SizeOf(typeof(Native.MemoryInfo)))) == UIntPtr.Zero) break;
                ulong next = info.baseAddress + info.regionSize;
                if (next <= address) break;
                uint protection = info.protect & 0xFF;
                if (info.state == 0x1000 && info.type == 0x20000 && (info.protect & 0x100) == 0 && protection != 1 && protection != 0 && protection != 0x10) result.Add(info);
                address = next;
            }
            return result;
        }
        public void Dispose() { if (handle != IntPtr.Zero) { Native.CloseHandle(handle); handle = IntPtr.Zero; } }
    }

    // Иконки предметов в ресурсах игры зашифрованы, но в памяти они уже распакованы в атласы.
    // Карта "имя иконки -> страница атласа и UV" снимается один раз за запуск игры: клиент
    // держит её в LinkedHashMap, где ключ — ResourceLocation, а значение — спрайт с UV.
    internal static class Icons
    {
        private static ulong Number(string text) { return Convert.ToUInt64(text.Substring(2), 16); }

        private static string Text(Memory m, ulong str)
        {
            try {
                if (m.Read(str + 0x10, 1)[0] != 0) return null;
                ulong bytes = m.Oop(str + 0x14);
                uint count = m.U32(bytes + 12);
                if (count == 0 || count > 256) return null;
                return System.Text.Encoding.ASCII.GetString(m.Read(bytes + 16, (int)count));
            } catch { return null; }
        }

        internal static void Write(string dir, SessionConfig config)
        {
            string file = Path.Combine(dir, "icons.txt");
            string header = "WEAVER_ICONS 1 " + config.processId + " " + config.processStartUtcTicks;
            // Атлас пополняется по мере загрузки иконок, поэтому карта снимается заново при каждом запуске.
            ulong entryKlass = Number(config.linkedEntryKlass), locationKlass = Number(config.resourceLocationKlass), spriteKlass = Number(config.spriteKlass), holderKlass = Number(config.spriteHolderKlass);
            ulong klassBase = Number(config.klassBase);
            int klassShift = config.klassShift;
            uint tag = (uint)((entryKlass - klassBase) >> klassShift);
            bool hitClassesAvailable=Number(config.hitMarkerKlass)!=0&&Number(config.hitMarkerKindKlass)!=0;
            uint hitTag=(uint)((Number(config.hitMarkerKlass)-klassBase)>>klassShift);ulong newestHit=0;config.hitMarkerObject="0x0";
            const string prefix = "textures/gui/icons/";
            SortedDictionary<string, string> rows = new SortedDictionary<string, string>(StringComparer.Ordinal);
            using (Memory memory = new Memory(config.processId, config.oopShift)) {
                Func<ulong, ulong> klass = obj => klassBase + ((ulong)memory.U32(obj + 8) << klassShift);
                foreach (Native.MemoryInfo region in memory.Regions()) {
                    for (ulong offset = 0; offset < region.regionSize; offset += 4 * 1024 * 1024) {
                        int size = (int)Math.Min(4UL * 1024 * 1024, region.regionSize - offset);
                        byte[] data;
                        try { data = memory.Read(region.baseAddress + offset, size); } catch { continue; }
                        for (int i = 0; i + 40 <= data.Length; i += 8) {
                            if(hitClassesAvailable&&BitConverter.ToUInt32(data,i+8)==hitTag){try{ulong candidate=region.baseAddress+offset+(ulong)i;ulong kind=memory.Oop(candidate+0xB4);ulong stamp=memory.U64(candidate+0xA0),end=memory.U64(candidate+0xA8);if(kind!=0&&klass(kind)==Number(config.hitMarkerKindKlass)&&end>=stamp&&end-stamp<=2000000000UL&&stamp>=newestHit){newestHit=stamp;config.hitMarkerObject="0x"+candidate.ToString("X");}}catch{}}
                            if (BitConverter.ToUInt32(data, i + 8) != tag) continue;
                            ulong node = region.baseAddress + offset + (ulong)i;
                            try {
                                ulong key = memory.Oop(node + 0x10), holder = memory.Oop(node + 0x14);
                                if(key==0||holder==0)continue;
                                if (klass(key) != locationKlass || klass(holder) != holderKlass) continue;
                                ulong value = memory.Oop(holder + 0xC);
                                if(value==0)continue;
                                if (klass(value) != spriteKlass) continue;
                                string path = Text(memory, memory.Oop(key + 0x10));
                                if (path == null || !path.StartsWith(prefix, StringComparison.Ordinal) || !path.EndsWith(".png", StringComparison.Ordinal)) continue;
                                string name = path.Substring(prefix.Length, path.Length - prefix.Length - 4);
                                if (name.Length == 0 || name.Length > 64 || !name.All(c => (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_')) continue;
                                uint atlas = memory.U32(value + 0x10);
                                if (atlas == 0 || atlas > 100000) continue;
                                float[] uv = { BitConverter.ToSingle(memory.Read(value + 0xC, 4), 0), BitConverter.ToSingle(memory.Read(value + 0x14, 4), 0), BitConverter.ToSingle(memory.Read(value + 0x1C, 4), 0), BitConverter.ToSingle(memory.Read(value + 0x18, 4), 0) };
                                if (uv.Any(v => !Projection.Finite(v) || v < 0 || v > 1)) continue;
                                // UV текущей схемы: U на +0x14/+0x10, V на +0x18/+0x1C.
                                float u0 = Math.Min(uv[0], uv[2]), u1 = Math.Max(uv[0], uv[2]);
                                float v0 = Math.Min(uv[1], uv[3]), v1 = Math.Max(uv[1], uv[3]);
                                // Ячейка атласа квадратная: сильно разные размахи означают, что поля
                                // сдвинулись после обновления клиента, и такую строку лучше не писать.
                                if (Math.Abs((u1 - u0) - (v1 - v0)) > 0.02f || u1 - u0 > 0.5f) continue;
                                if (u1 - u0 <= 0 || v1 - v0 <= 0) continue;
                                rows[name] = atlas.ToString(CultureInfo.InvariantCulture) + " " +
                                    u0.ToString("0.#######", CultureInfo.InvariantCulture) + " " + v0.ToString("0.#######", CultureInfo.InvariantCulture) + " " +
                                    u1.ToString("0.#######", CultureInfo.InvariantCulture) + " " + v1.ToString("0.#######", CultureInfo.InvariantCulture);
                            } catch { }
                        }
                    }
                }
            }
            StringBuilder output = new StringBuilder();
            output.Append(header).Append('\n');
            foreach (var row in rows) output.Append(row.Key).Append(' ').Append(row.Value).Append('\n');
            File.WriteAllText(file, output.ToString(), new UTF8Encoding(false));
        }
    }

    internal static class Binding
    {
        private static void Log(string dir, string message) { File.AppendAllText(Path.Combine(dir, "binding-log.txt"), DateTime.UtcNow.ToString("o") + " " + message + Environment.NewLine); }
        internal static string Name(Memory m, ulong pool, out ulong klass)
        {
            byte[] h = m.Read(pool, 72);
            uint length = BitConverter.ToUInt32(h, 60);
            if (length < 2 || length > 65535) throw new InvalidDataException();
            ulong tags = BitConverter.ToUInt64(h, 8);
            if (m.U32(tags) != length) throw new InvalidDataException();
            klass = BitConverter.ToUInt64(h, 24);
            if (m.U64(klass + 0x168) != pool) throw new InvalidDataException();
            ushort thisIndex = BitConverter.ToUInt16(m.Read(klass + 0x19A, 2), 0);
            if (thisIndex == 0 || thisIndex >= length) throw new InvalidDataException();
            uint nameIndex = (uint)((m.U64(pool + 72 + (ulong)thisIndex * 8) >> 16) & 65535);
            if (nameIndex == 0 || nameIndex >= length || m.Read(tags + 4 + nameIndex, 1)[0] != 3) throw new InvalidDataException();
            ulong symbol = m.U64(pool + 72 + (ulong)nameIndex * 8);
            ushort size = BitConverter.ToUInt16(m.Read(symbol + 4, 2), 0);
            if (size == 0 || size > 256) throw new InvalidDataException();
            return System.Text.Encoding.UTF8.GetString(m.Read(symbol + 6, size));
        }
        // Таблица полей класса лежит в метаспейсе рядом с прочими его метаданными, но расстояние
        // до неё зависит от числа полей и от порядка выделения, поэтому она ищется по содержимому
        // в окне вокруг каждого указателя из заголовка класса, а не по фиксированному смещению.
        private static readonly ulong[] fieldAnchors = { 0x140, 0x170, 0x168, 0x148, 0x150, 0x158, 0x160 };

        private static bool FieldsMatch(Memory m, ulong klass, ClassTemplate target)
        {
            if (target.fieldBytes == null) return true;
            byte[] expected = Convert.FromBase64String(target.fieldBytes);
            if (expected.Length == 0) return true;
            const int window = 65536;
            foreach (ulong slot in fieldAnchors) {
                ulong anchor;
                try { anchor = m.U64(klass + slot); } catch { continue; }
                if (anchor <= 0x20000) continue;
                if (target.statusBack.HasValue && target.statusBack.Value >= 0 && anchor >= (ulong)target.statusBack.Value) {
                    try { if (m.Read(anchor - (ulong)target.statusBack.Value, expected.Length).SequenceEqual(expected)) return true; } catch { }
                }
                ulong start = anchor > window ? anchor - window : 0x10000;
                byte[] hay;
                try { hay = m.Read(start, window * 2 + expected.Length); } catch { continue; }
                for (int i = 0; i + expected.Length <= hay.Length; i++) {
                    if (hay[i] != expected[0]) continue;
                    int j = 1;
                    while (j < expected.Length && hay[i + j] == expected[j]) j++;
                    if (j == expected.Length) return true;
                }
            }
            return false;
        }

        internal static SessionConfig Ensure(string dir, JavaScriptSerializer json)
        {
            List<Process> candidates = Process.GetProcessesByName("rustme").Where(p => p.MainWindowTitle == "RustMe Client").ToList();
            if (candidates.Count != 1) throw new InvalidOperationException("Откройте один клиент RustMe и дождитесь появления окна игры");
            using (Process process = candidates[0]) {
                string start = process.StartTime.ToUniversalTime().Ticks.ToString(CultureInfo.InvariantCulture);
                string sessionFile = Path.Combine(dir, "live-session.json");
                BindingTemplate template = json.Deserialize<BindingTemplate>(File.ReadAllText(Path.Combine(dir, "binding-template.json")));
                if (File.Exists(sessionFile)) {
                    try {
                        SessionConfig cached = json.Deserialize<SessionConfig>(File.ReadAllText(sessionFile));
                        if (cached.sourceDump == template.sourceDump && cached.processId == process.Id && cached.processStartUtcTicks == start && !string.IsNullOrEmpty(cached.stringKlass) && !string.IsNullOrEmpty(cached.profileKlass) && !string.IsNullOrEmpty(cached.metabolismKlass) && !string.IsNullOrEmpty(cached.fireProfileKlass) && !string.IsNullOrEmpty(cached.guiContainerKlass)&&!string.IsNullOrEmpty(cached.chatKlass)&&!string.IsNullOrEmpty(cached.itemStackKlass)&&!string.IsNullOrEmpty(cached.nbtMapKlass)&&!string.IsNullOrEmpty(cached.hitMarkerKindKlass)&&cached.hitMarkerKindKlass!="0x0"&&!string.IsNullOrEmpty(cached.hitMarkerKlass)&&cached.hitMarkerKlass!="0x0") return cached;
                    } catch { }
                }
                ProcessModule jvm = process.Modules.Cast<ProcessModule>().FirstOrDefault(module => module.ModuleName.Equals("jvm.dll", StringComparison.OrdinalIgnoreCase));
                if (jvm == null) throw new InvalidOperationException("JVM ещё не загружена");
                Dictionary<string, ClassTemplate> wanted = template.classes.ToDictionary(c => c.name);
                Dictionary<string, ulong> found = new Dictionary<string, ulong>();
                HashSet<string> mismatched = new HashSet<string>();
                using (Memory memory = new Memory(process.Id, 3)) {
                    ulong moduleBase = unchecked((ulong)jvm.BaseAddress.ToInt64());
                    ulong pe = moduleBase + memory.U32(moduleBase + 0x3C);
                    if (memory.U32(pe) != 0x4550 || memory.U32(pe + 8) != template.jvmTimestamp || jvm.ModuleMemorySize != template.jvmSize) throw new InvalidDataException("Сборка JVM изменилась; нужен новый разбор схемы");
                    ulong vtable = moduleBase + Reader.Address(template.constantPoolVtableRva);
                    Stopwatch timer = Stopwatch.StartNew();
                    ulong scanned = 0;
                    Log(dir, "Начат поиск метаданных, PID " + process.Id);
                    foreach (Native.MemoryInfo region in memory.Regions().OrderBy(r => r.regionSize > 64 * 1024 * 1024 ? 1 : 0).ThenByDescending(r => r.baseAddress)) {
                        for (ulong offset = 0; offset < region.regionSize; offset += 4 * 1024 * 1024) {
                            if (timer.Elapsed.TotalSeconds > 60 || scanned > 64UL * 1024 * 1024 * 1024) throw new TimeoutException("Не найдены классы: " + string.Join(", ", wanted.Values.Where(c => !found.ContainsKey(c.key)).Select(c => c.name)));
                            int size = (int)Math.Min(4UL * 1024 * 1024, region.regionSize - offset);
                            byte[] data;
                            try { data = memory.Read(region.baseAddress + offset, size); } catch { continue; }
                            scanned += (ulong)size;
                            for (int i = 0; i + 8 <= data.Length; i += 8) {
                                if (BitConverter.ToUInt64(data, i) != vtable) continue;
                                try {
                                    ulong klass;
                                    string name = Name(memory, region.baseAddress + offset + (ulong)i, out klass);
                                    ClassTemplate target;
                                    if (wanted.TryGetValue(name, out target) && !found.ContainsKey(target.key)) {
                                        if (FieldsMatch(memory, klass, target)) {
                                            found[target.key] = klass;
                                            Log(dir, name + " => 0x" + klass.ToString("X"));
                                        } else if (mismatched.Add(target.key)) Log(dir, "Не совпала таблица полей: " + name);
                                    }
                                } catch { }
                            }
                            if (found.Count == wanted.Count) break;
                        }
                        if (found.Count == wanted.Count) break;
                    }
                    // HitMarker classes are loaded lazily. GUI/ESP do not depend on them.
                    foreach (ClassTemplate optional in wanted.Values.Where(c => c.key == "hitMarkerKlass" || c.key == "hitMarkerKindKlass")) {
                        if (!found.ContainsKey(optional.key)) {
                            found[optional.key] = 0;
                            Log(dir, "HitSound пока недоступен: " + optional.name + " ещё не загружен");
                        }
                    }
                    if (found.Count != wanted.Count) {
                        Log(dir, "Не найдены: " + string.Join(", ", wanted.Values.Where(c => !found.ContainsKey(c.key)).Select(c => c.name)));
                        if (mismatched.Any(key => !found.ContainsKey(key))) throw new InvalidDataException("Схема игровых классов отличается от шаблона; нужен новый разбор сборки");
                        if (!found.ContainsKey("cameraKlass")) throw new InvalidOperationException("Данные камеры ещё не найдены. Дождитесь входа на сам сервер и запустите ESP снова");
                        throw new InvalidOperationException("Искомые игровые классы ещё не загружены. Дождитесь входа на сервер и запустите ESP снова");
                    }
                    ulong classMirror = memory.U64(memory.U64(found["classKlass"] + 0x70));
                    ulong cameraMirror = memory.U64(memory.U64(found["cameraKlass"] + 0x70));
                    if (memory.U64(classMirror + 16) != found["classKlass"] || memory.U64(cameraMirror + 16) != found["cameraKlass"]) throw new InvalidDataException("Неверные зеркала классов");
                    ulong classRaw = memory.U32(classMirror + 8);
                    int matches = 0, oopShift = 0, klassShift = 0;
                    ulong klassBase = 0;
                    for (int os = 0; os <= 3; os++) for (int ks = 0; ks <= 3; ks++) {
                        ulong shifted = classRaw << ks;
                        if (shifted > found["classKlass"]) continue;
                        ulong candidateBase = found["classKlass"] - shifted;
                        // Слоты статических буферов камеры меняются при обновлении клиента,
                        // поэтому роль слота не проверяется: при верных сдвигах несколько слотов
                        // разрешаются в буферы NIO, а при неверных — ни один.
                        int hits = 0;
                        foreach (ulong offset in new ulong[] { 0x70, 0x74, 0x78, 0x7C, 0x80, 0x84, 0x88 }) {
                            try {
                                ulong raw = memory.U32(cameraMirror + offset);
                                if (raw == 0) continue;
                                ulong buffer = raw << os;
                                ulong bufferKlass = candidateBase + ((ulong)memory.U32(buffer + 8) << ks);
                                if (bufferKlass == found["directFloatBufferKlass"] || bufferKlass == found["directIntBufferKlass"]) hits++;
                            } catch { }
                        }
                        bool valid = hits >= 3;
                        if (valid) { matches++; oopShift = os; klassShift = ks; klassBase = candidateBase; }
                    }
                    if (matches != 1) throw new InvalidDataException("Не удалось однозначно определить сжатые ссылки; ненулевая база oop не поддерживается");
                    Func<string, string> address = key => "0x" + found[key].ToString("X");
                    SessionConfig config = new SessionConfig { processId = process.Id, processStartUtcTicks = start, sourceDump = template.sourceDump,
                        lootWidgetKlass = address("lootWidgetKlass"), lootSlotKlass = address("lootSlotKlass"), widgetBaseKlass = address("widgetBaseKlass"), containerModelKlass = address("containerModelKlass"), playerInventoryKlass = address("playerInventoryKlass"), hitMarkerKlass=address("hitMarkerKlass"),hitMarkerKindKlass=address("hitMarkerKindKlass"),timerKlass = address("timerKlass"), minecraftKlass = address("minecraftKlass"), cameraKlass = address("cameraKlass"), klassBase = "0x" + klassBase.ToString("X"), klassShift = klassShift, oopShift = oopShift,
                        chatKlass=address("chatKlass"),generalSettingsKlass=address("generalSettingsKlass"),floatNodeKlass=address("floatNodeKlass"),boxedFloatKlass=address("boxedFloatKlass"),booleanNodeKlass=address("booleanNodeKlass"),boxedBooleanKlass=address("boxedBooleanKlass"),guiContainerKlass = address("guiContainerKlass"), appKlass = address("appKlass"), settingsKlass = address("settingsKlass"), mainSettingsKlass = address("mainSettingsKlass"), keyCategoryKlass = address("keyCategoryKlass"), keyNodeKlass = address("keyNodeKlass"), keyBindingKlass = address("keyBindingKlass"), fireHolderKlass = address("fireHolderKlass"), fireProfileKlass = address("fireProfileKlass"), networkInfoKlass = address("networkInfoKlass"), metabolismHolderKlass = address("metabolismHolderKlass"), metabolismStateKlass = address("metabolismStateKlass"), metabolismKlass = address("metabolismKlass"), stringKlass = address("stringKlass"), profileKlass = address("profileKlass"), arrayListKlass = address("arrayListKlass"), boundsKlass = address("boundsKlass"), renderManagerKlass = address("renderManagerKlass"), directFloatBufferKlass = address("directFloatBufferKlass"), directIntBufferKlass = address("directIntBufferKlass"), entityBaseKlass = address("entityBaseKlass"), arrayListSize = template.arrayListSize, arrayListData = template.arrayListData,
                        itemStackKlass = address("itemStackKlass"), nbtCompoundKlass = address("nbtCompoundKlass"), nbtMapKlass = address("nbtMapKlass"), nbtStringKlass = address("nbtStringKlass"), nbtIntKlass = address("nbtIntKlass"),
                        resourceLocationKlass = address("resourceLocationKlass"), spriteKlass = address("spriteKlass"), spriteHolderKlass = address("spriteHolderKlass"), linkedEntryKlass = address("linkedEntryKlass") };
                    File.WriteAllText(sessionFile, json.Serialize(config));
                    Log(dir, "Привязка готова; прочитано байт " + scanned + "; секунд " + timer.Elapsed.TotalSeconds.ToString("F2", CultureInfo.InvariantCulture));
                    return config;
                }
            }
        }
    }

    internal sealed class Box
    {
        public string address;
        public bool player;
        public double[] min;
        public double[] max;
        public double distance;
        public double[] screen;
    }

    internal sealed class Frame
    {
        public string timeUtc;
        public string status;
        public int total;
        public int decoded;
        public int failed;
        public int projected;
        public bool allEntities;
        public bool alternativeOrigin;
        public double[] origin;
        public double[] modelView;
        public double[] projection;
        public int[] viewport;
        public List<Box> boxes = new List<Box>();
        public List<string> errors = new List<string>();
        public object display;
    }

    public sealed class ReplayBounds { public double[] min; public double[] max; }
    public sealed class ReplayScreen { public double left; public double top; public double right; public double bottom; }
    public sealed class ReplayEntity { public bool local; public ReplayBounds bounds; public ReplayScreen screen; }
    public sealed class ReplayCamera { public double[] combinedColumnMajor; public int[] viewport; }
    public sealed class ReplayOrigin { public double[] value; }
    public sealed class ReplayScene { public ReplayOrigin renderOrigin; public ReplayCamera camera; public ReplayEntity[] entities; }

    internal static class Projection
    {
        internal static bool Finite(double n) { return !double.IsNaN(n) && !double.IsInfinity(n); }
        internal static double[] Multiply(double[] a, double[] b)
        {
            double[] result = new double[16];
            for (int col = 0; col < 4; col++) for (int row = 0; row < 4; row++) for (int k = 0; k < 4; k++) result[col * 4 + row] += a[k * 4 + row] * b[col * 4 + k];
            return result;
        }
        private static double Plane(double[] p, int plane)
        {
            switch (plane) {
                case 0: return p[3] - 0.000001;
                case 1: return p[0] + p[3];
                case 2: return p[3] - p[0];
                case 3: return p[1] + p[3];
                case 4: return p[3] - p[1];
                case 5: return p[2] + p[3];
                default: return p[3] - p[2];
            }
        }
        internal static double[] Bounds(double[] min, double[] max, double[] origin, double[] m, int[] viewport)
        {
            double[][] corners = new double[8][];
            for (int i = 0; i < 8; i++) {
                double[] p = new double[4];
                for (int axis = 0; axis < 3; axis++) p[axis] = (((i >> axis) & 1) == 1 ? max[axis] : min[axis]) - origin[axis];
                p[3] = 1;
                corners[i] = new double[4];
                for (int row = 0; row < 4; row++) for (int k = 0; k < 4; k++) corners[i][row] += m[k * 4 + row] * p[k];
            }
            double left = double.PositiveInfinity, top = double.PositiveInfinity, right = double.NegativeInfinity, bottom = double.NegativeInfinity;
            bool found = false;
            for (int i = 0; i < 8; i++) for (int axis = 0; axis < 3; axis++) {
                int j = i ^ (1 << axis);
                if (j <= i) continue;
                double begin = 0, end = 1;
                bool visible = true;
                for (int plane = 0; plane < 7; plane++) {
                    double a = Plane(corners[i], plane), b = Plane(corners[j], plane);
                    if (a < 0 && b < 0) { visible = false; break; }
                    if (a < 0) begin = Math.Max(begin, a / (a - b));
                    else if (b < 0) end = Math.Min(end, a / (a - b));
                    if (begin > end) { visible = false; break; }
                }
                if (!visible) continue;
                foreach (double t in new double[] { begin, end }) {
                    double[] p = new double[4];
                    for (int k = 0; k < 4; k++) p[k] = corners[i][k] + (corners[j][k] - corners[i][k]) * t;
                    double x = viewport[0] + (p[0] / p[3] + 1) * viewport[2] / 2;
                    double y = viewport[1] + (1 - p[1] / p[3]) * viewport[3] / 2;
                    if (!Finite(x) || !Finite(y)) continue;
                    left = Math.Min(left, x); top = Math.Min(top, y); right = Math.Max(right, x); bottom = Math.Max(bottom, y); found = true;
                }
            }
            return found ? new double[] { left, top, right, bottom } : null;
        }
    }

    internal sealed class Reader : IDisposable
    {
        private readonly Memory memory;
        private readonly SessionConfig config;
        internal readonly Process process;
        private readonly ulong klassBase, minecraftKlass, cameraKlass, arrayListKlass, boundsKlass, renderManagerKlass, entityBaseKlass;
        private readonly Dictionary<ulong, bool> entityTypes = new Dictionary<ulong, bool>();
        internal static ulong Address(string value) { return ulong.Parse(value.StartsWith("0x") ? value.Substring(2) : value, NumberStyles.HexNumber, CultureInfo.InvariantCulture); }
        internal Reader(SessionConfig c)
        {
            config = c;
            process = Process.GetProcessById(c.processId);
            if (!process.ProcessName.Equals("rustme", StringComparison.OrdinalIgnoreCase)) throw new InvalidDataException("PID принадлежит другому процессу");
            if (process.StartTime.ToUniversalTime().Ticks != long.Parse(c.processStartUtcTicks, CultureInfo.InvariantCulture)) throw new InvalidDataException("Клиент перезапущен: нужен новый снимок и конфигурация");
            klassBase = Address(c.klassBase); minecraftKlass = Address(c.minecraftKlass); cameraKlass = Address(c.cameraKlass);
            arrayListKlass = Address(c.arrayListKlass); boundsKlass = Address(c.boundsKlass); renderManagerKlass = Address(c.renderManagerKlass); entityBaseKlass = Address(c.entityBaseKlass);
            memory = new Memory(c.processId, c.oopShift);
        }
        private ulong Klass(ulong obj) { if (obj == 0) throw new InvalidDataException("Пустая ссылка"); return klassBase + ((ulong)memory.U32(obj + 8) << config.klassShift); }
        private void Type(ulong obj, ulong expected) { if (Klass(obj) != expected) throw new InvalidDataException("Изменился тип объекта или схема сборки"); }
        private ulong Mirror(ulong k) { ulong obj = memory.U64(memory.U64(k + 0x70)); if (memory.U64(obj + 0x10) != k) throw new InvalidDataException("Неверный владелец зеркала класса"); return obj; }
        private bool Entity(ulong obj)
        {
            ulong k = Klass(obj), current = k;
            bool cached;
            if (entityTypes.TryGetValue(k, out cached)) return cached;
            HashSet<ulong> seen = new HashSet<ulong>();
            bool result = false;
            for (int depth = 0; current != 0 && depth < 32 && seen.Add(current); depth++) {
                if (current == entityBaseKlass) { result = true; break; }
                current = memory.U64(current + 0x50);
            }
            entityTypes[k] = result;
            return result;
        }
        private List<ulong> List(ulong address)
        {
            Type(address, arrayListKlass);
            uint size = memory.U32(address + (ulong)config.arrayListSize);
            if (size > 8192) throw new InvalidDataException("Слишком большой список сущностей");
            ulong array = memory.Oop(address + (ulong)config.arrayListData);
            uint capacity = memory.U32(array + 12);
            if (capacity < size || capacity > 1000000) throw new InvalidDataException("Несогласованный список");
            List<ulong> result = new List<ulong>();
            if (size != 0) {
                byte[] data = memory.Read(array + 16, checked((int)size * 4));
                for (int i = 0; i < size; i++) result.Add((ulong)BitConverter.ToUInt32(data, i * 4) << config.oopShift);
            }
            if (memory.U32(address + (ulong)config.arrayListSize) != size || memory.Oop(address + (ulong)config.arrayListData) != array) throw new InvalidDataException("Список изменился во время чтения");
            return result;
        }
        private double[] Matrix(ulong mirror, ulong offset)
        {
            ulong buffer = memory.Oop(mirror + offset);
            Type(buffer, Address(config.directFloatBufferKlass));
            if (memory.U32(buffer + 0x20) != 16) throw new InvalidDataException("Неверная ёмкость матрицы");
            byte[] bytes = memory.Read(memory.U64(buffer + 0x10), 64);
            double[] m = new double[16];
            for (int i = 0; i < 16; i++) { m[i] = BitConverter.ToSingle(bytes, i * 4); if (!Projection.Finite(m[i])) throw new InvalidDataException("Некорректная матрица"); }
            return m;
        }
        internal object ControlsSnapshot() {
            ulong mc=memory.Oop(Mirror(minecraftKlass)+0x70);Type(mc,minecraftKlass);
            Func<ulong,string> typeName=a=>{if(a==0)return "null";ulong k=Klass(a),found;return Binding.Name(memory,memory.U64(k+0x168),out found);};
            List<object> screens=new List<object>();foreach(ulong offset in new ulong[]{0x78,0xAC,0xBC,0xC8,0xDC,0xF8,0x108}){try{ulong a=memory.Oop(mc+offset),k=a==0?0:Klass(a);List<string> supers=new List<string>();for(int d=0;k!=0&&d<16;d++){ulong found;supers.Add(Binding.Name(memory,memory.U64(k+0x168),out found));k=memory.U64(k+0x50);}screens.Add(new{offset="0x"+offset.ToString("X"),address="0x"+a.ToString("X"),type=typeName(a),hierarchy=supers});}catch(Exception e){screens.Add(new{offset="0x"+offset.ToString("X"),error=e.Message});}}
            List<object> keys=new List<object>();try{ulong app=memory.Oop(mc+0x11C),settings=memory.Oop(app+120),data=memory.Oop(settings+24),category=memory.Oop(data+40);for(int i=0;i<7;i++){ulong node=memory.Oop(category+(ulong)(12+i*4)),value=memory.Oop(node+(memory.Read(node+13,1)[0]!=0?24UL:28UL));keys.Add(new{index=i,type=typeName(value),key=(int)memory.U32(value+12),pressed=memory.Read(value+24,1)[0]});}}catch(Exception e){keys.Add(new{error=e.Message});}
            object gun=null;try{ulong profile=memory.Oop(Mirror(Address(config.fireHolderKlass))+112);if(profile!=0){Type(profile,Address(config.fireProfileKlass));gun=new{type=typeName(profile),speed=BitConverter.ToSingle(memory.Read(profile+88,4),0),gravity=BitConverter.ToSingle(memory.Read(profile+92,4),0),friction=BitConverter.ToSingle(memory.Read(profile+96,4),0),revision=memory.U64(profile+16).ToString()};}}catch(Exception e){gun=new{error=e.Message};}
            object ping=null;try{ulong local=memory.Oop(mc+0xD0),info=memory.Oop(local+0x2F4);Type(info,Address(config.networkInfoKlass));ping=new{responseTime=(int)memory.U32(info+12),health1=(int)memory.U32(info+40),health2=(int)memory.U32(info+44)};}catch(Exception e){ping=new{error=e.Message};}
            return new{processId=config.processId,screens,keys,gun,ping};
        }
        internal Frame Sample(bool all, bool alternative)
        {
            Frame frame = new Frame { timeUtc = DateTime.UtcNow.ToString("o"), allEntities = all, alternativeOrigin = alternative };
            ulong mc = memory.Oop(Mirror(minecraftKlass) + 0x70); Type(mc, minecraftKlass);
            ulong world = memory.Oop(mc + 0x98), local = memory.Oop(mc + 0xD0), renderer = memory.Oop(mc + 0x148);
            if (world == 0 || local == 0) throw new InvalidDataException("Ожидание загруженного мира");
            if (!Entity(local) || memory.Oop(local + 0x128) != world) throw new InvalidDataException("Мир и локальная сущность не согласованы");
            Type(renderer, renderManagerKlass);
            byte[] render = memory.Read(renderer + 0x10, 48);
            frame.origin = alternative ? new double[] { BitConverter.ToDouble(render, 40), BitConverter.ToDouble(render, 24), BitConverter.ToDouble(render, 32) } : new double[] { BitConverter.ToDouble(render, 8), BitConverter.ToDouble(render, 16), BitConverter.ToDouble(render, 0) };
            if (frame.origin.Any(v => !Projection.Finite(v))) throw new InvalidDataException("Некорректное начало координат");
            ulong camMirror = Mirror(cameraKlass);
            ulong viewBuffer = 0;
            foreach (ulong slot in new ulong[] {0x70,0x74,0x78,0x7C,0x80,0x84,0x88}) {
                try {
                    ulong buffer = memory.Oop(camMirror + slot);
                    if (Klass(buffer) == Address(config.directIntBufferKlass)) { viewBuffer = buffer; continue; }
                    double[] values = Matrix(camMirror, slot);
                    if (Math.Abs(values[11] + 1) < .001 && Math.Abs(values[15]) < .001) frame.projection = values;
                    else if (frame.modelView == null && Math.Abs(values[15] - 1) < .001) frame.modelView = values;
                } catch { }
            }
            if (frame.projection == null || frame.modelView == null || viewBuffer == 0) throw new InvalidDataException("Не найдены матрицы камеры или viewport");
            byte[] vp = memory.Read(memory.U64(viewBuffer + 0x10), 16);
            frame.viewport = Enumerable.Range(0, 4).Select(i => BitConverter.ToInt32(vp, i * 4)).ToArray();
            if (frame.viewport[0] != 0 || frame.viewport[1] != 0 || frame.viewport[2] < 100 || frame.viewport[3] < 100 || frame.viewport[2] > 32768 || frame.viewport[3] > 32768) throw new InvalidDataException("Неподдерживаемый viewport");
            List<ulong> players = List(memory.Oop(world + 0x90));
            HashSet<ulong> playerSet = new HashSet<ulong>(players);
            List<ulong> selected = all ? List(memory.Oop(world + 0x8C)) : players;
            frame.total = selected.Count;
            double[] matrix = Projection.Multiply(frame.projection, frame.modelView);
            foreach (ulong obj in selected.Distinct()) {
                if (obj == local || obj == 0) continue;
                try {
                    if (!Entity(obj) || memory.Oop(obj + 0x128) != world) throw new InvalidDataException("Не сущность выбранного мира");
                    ulong box = memory.Oop(obj + 0x12C); Type(box, boundsKlass);
                    byte[] b = memory.Read(box + 0x10, 48);
                    double[] min = { BitConverter.ToDouble(b, 16), BitConverter.ToDouble(b, 40), BitConverter.ToDouble(b, 24) };
                    double[] max = { BitConverter.ToDouble(b, 8), BitConverter.ToDouble(b, 32), BitConverter.ToDouble(b, 0) };
                    for (int i = 0; i < 3; i++) if (!Projection.Finite(min[i]) || !Projection.Finite(max[i]) || min[i] > max[i] || max[i] - min[i] > 10000) throw new InvalidDataException("Некорректная рамка");
                    if (memory.Oop(obj + 0x12C) != box) throw new InvalidDataException("Рамка изменилась во время чтения");
                    double distanceSquared = 0;
                    for (int i = 0; i < 3; i++) distanceSquared += Math.Pow((min[i] + max[i]) / 2 - frame.origin[i], 2);
                    double[] screen = Projection.Bounds(min, max, frame.origin, matrix, frame.viewport);
                    frame.boxes.Add(new Box { address = "0x" + obj.ToString("X"), player = playerSet.Contains(obj), min = min, max = max, distance = Math.Sqrt(distanceSquared), screen = screen });
                    frame.decoded++;
                    if (screen != null) frame.projected++;
                } catch (Exception e) { frame.failed++; if (frame.errors.Count < 10) frame.errors.Add("0x" + obj.ToString("X") + ": " + e.Message); }
            }
            if (memory.Oop(mc + 0x98) != world || memory.Oop(mc + 0xD0) != local) throw new InvalidDataException("Кадр изменился во время чтения");
            frame.status = "Кадр прочитан; совмещение рамок с изображением требует визуальной проверки";
            return frame;
        }
        public void Dispose() { memory.Dispose(); process.Dispose(); }
    }

    internal sealed class Overlay : Form
    {
        private readonly Reader reader;
        private readonly string statusPath;
        private readonly Timer timer = new Timer();
        private readonly JavaScriptSerializer json = new JavaScriptSerializer { MaxJsonLength = 16 * 1024 * 1024 };
        private Frame frame;
        private string error = "Ожидание данных";
        private bool all, alternative;
        private readonly bool[] held = new bool[3];
        private int ticks;
        private int paintedFrames;
        internal Overlay(Reader r, string statusFile)
        {
            reader = r; statusPath = statusFile;
            Text = "Rustme — диагностика ESP"; FormBorderStyle = FormBorderStyle.None; ShowInTaskbar = false; TopMost = true;
            BackColor = Color.Magenta; TransparencyKey = Color.Magenta; DoubleBuffered = true;
            timer.Interval = 50; timer.Tick += TickFrame;
            Shown += delegate { timer.Start(); };
            FormClosed += delegate { timer.Stop(); timer.Dispose(); };
        }
        protected override bool ShowWithoutActivation { get { return true; } }
        protected override CreateParams CreateParams { get { CreateParams cp = base.CreateParams; cp.ExStyle |= 0x80000 | 0x20 | 0x8000000 | 0x80; return cp; } }
        private bool Pressed(int key, int slot)
        {
            bool down = (Native.GetAsyncKeyState(key) & 0x8000) != 0;
            bool pressed = down && !held[slot]; held[slot] = down; return pressed;
        }
        private void TickFrame(object sender, EventArgs args)
        {
            if (Pressed(0x79, 0)) { Close(); return; }
            if (Pressed(0x77, 1)) all = !all;
            if (Pressed(0x76, 2)) alternative = !alternative;
            try {
                reader.process.Refresh();
                if (reader.process.HasExited) { Close(); return; }
                IntPtr window = reader.process.MainWindowHandle;
                Native.Rect rect; Point origin = new Point(0, 0);
                if (window == IntPtr.Zero || Native.GetForegroundWindow() != window || !Native.GetClientRect(window, out rect) || !Native.ClientToScreen(window, ref origin) || rect.right <= 0 || rect.bottom <= 0) { Opacity = 0; return; }
                Bounds = new Rectangle(origin.X, origin.Y, rect.right, rect.bottom); Opacity = 1;
                frame = reader.Sample(all, alternative); error = null;
                frame.display = new { visible = Visible, nativeVisible = Native.IsWindowVisible(Handle), opacity = Opacity, left = Left, top = Top, width = Width, height = Height, paintedFrames = paintedFrames };
            } catch (Exception e) { frame = null; error = e.Message; }
            if (++ticks % 20 == 0) {
                try { File.WriteAllText(statusPath, json.Serialize(frame != null ? (object)frame : new { timeUtc = DateTime.UtcNow.ToString("o"), status = error })); } catch { }
            }
            Invalidate();
        }
        protected override void OnPaint(PaintEventArgs e)
        {
            base.OnPaint(e);
            paintedFrames++;
            Graphics g = e.Graphics;
            if (frame != null) {
                double sx = ClientSize.Width / (double)frame.viewport[2], sy = ClientSize.Height / (double)frame.viewport[3];
                using (Pen green = new Pen(Color.FromArgb(60, 245, 180), 1.5f)) using (Pen gray = new Pen(Color.FromArgb(125, 170, 210), 1f)) {
                    foreach (Box b in frame.boxes.Where(b => b.screen != null)) {
                        float x = (float)(b.screen[0] * sx), y = (float)(b.screen[1] * sy), w = (float)((b.screen[2] - b.screen[0]) * sx), h = (float)((b.screen[3] - b.screen[1]) * sy);
                        if (w < 1 || h < 1) continue;
                        g.DrawRectangle(b.player ? green : gray, x, y, w, h);
                        g.DrawString(b.distance.ToString("F0") + " м", Font, Brushes.White, x, Math.Max(28, y - 16));
                    }
                }
            }
            string status = frame == null ? error : string.Format("Прочитано: {0} · На экране: {1} · Ошибок: {2} · {3} · Начало координат: {4}", frame.decoded, frame.projected, frame.failed, all ? "все сущности" : "игроки", alternative ? "B" : "A");
            string keys = "F8 — игроки/все · F7 — тройка начала координат · F10 — закрыть";
            using (Brush background = new SolidBrush(Color.FromArgb(20, 24, 32))) g.FillRectangle(background, 10, 8, Math.Min(1000, ClientSize.Width - 20), 48);
            g.DrawString(status, Font, frame == null ? Brushes.Orange : Brushes.White, 18, 12);
            g.DrawString(keys, Font, Brushes.LightGray, 18, 32);
        }
    }

    internal static class Program
    {
        [STAThread]
        private static int Main(string[] args)
        {
            try {
                Console.OutputEncoding = new System.Text.UTF8Encoding(false);
                if (!Environment.Is64BitProcess) throw new InvalidOperationException("Нужна 64-битная сборка");
                string dir = AppDomain.CurrentDomain.BaseDirectory;
                JavaScriptSerializer json = new JavaScriptSerializer { MaxJsonLength = 16 * 1024 * 1024 };
                if (args.Length == 2 && args[0] == "--check-snapshot") {
                    ReplayScene replay = json.Deserialize<ReplayScene>(File.ReadAllText(args[1]));
                    int checkedBoxes = 0;
                    foreach (ReplayEntity entity in replay.entities.Where(e => !e.local)) {
                        double[] actual = Projection.Bounds(entity.bounds.min, entity.bounds.max, replay.renderOrigin.value, replay.camera.combinedColumnMajor, replay.camera.viewport);
                        if ((actual == null) != (entity.screen == null)) throw new InvalidDataException("Различается отсечение рамки");
                        if (actual != null) {
                            double[] expected = { entity.screen.left, entity.screen.top, entity.screen.right, entity.screen.bottom };
                            for (int i = 0; i < 4; i++) if (Math.Abs(actual[i] - expected[i]) > 0.00001) throw new InvalidDataException("Различается проекция рамки");
                        }
                        checkedBoxes++;
                    }
                    Console.WriteLine("PASS: " + checkedBoxes + " bounding boxes"); return 0;
                }
                if (args.Contains("--self-test")) {
                    double[] identity = { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1 };
                    double[] box = Projection.Bounds(new double[] { -.5, -.5, -.5 }, new double[] { .5, .5, .5 }, new double[] { 0, 0, 0 }, identity, new int[] { 0, 0, 1000, 500 });
                    if (box == null || !box.SequenceEqual(new double[] { 250, 125, 750, 375 })) throw new InvalidDataException("Ошибка проверки проекции");
                    Console.WriteLine("PASS"); return 0;
                }
                SessionConfig config = Binding.Ensure(dir, json);
                if (args.Contains("--bind")) { try { Icons.Write(dir, config); } catch { } Console.WriteLine(json.Serialize(config)); return 0; }
                using (Reader reader = new Reader(config)) {
                    if (args.Contains("--controls")) {File.WriteAllText(Path.Combine(dir,"controls-snapshot.json"),json.Serialize(reader.ControlsSnapshot()));return 0;}
                    if (args.Contains("--probe")) { Console.WriteLine(json.Serialize(reader.Sample(false, false))); return 0; }
                    Native.SetProcessDPIAware(); Application.EnableVisualStyles(); Application.SetCompatibleTextRenderingDefault(false);
                    using (Overlay overlay = new Overlay(reader, Path.Combine(dir, "live-status.json"))) Application.Run(overlay);
                }
                return 0;
            } catch (Exception e) {
                string text = e.GetType().Name + ": " + e.Message;
                Console.Error.WriteLine(text);
                try { File.WriteAllText(Path.Combine(AppDomain.CurrentDomain.BaseDirectory, "last-error.txt"), text); } catch { }
                if (!args.Contains("--controls") && !args.Contains("--probe") && !args.Contains("--bind") && !args.Contains("--self-test") && !args.Contains("--check-snapshot")) MessageBox.Show(e.Message, "ESP — запуск", MessageBoxButtons.OK, MessageBoxIcon.Information);
                return 1;
            }
        }
    }
}
