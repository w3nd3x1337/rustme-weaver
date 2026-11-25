// Дампер схемы классов JVM: читает _fieldinfo_stream (JDK 21, кодировка UNSIGNED5)
// и печатает имя, сигнатуру, смещение и текущее значение каждого поля.
// Внешний, только чтение памяти; игру не изменяет. JVMTI в этом клиенте недоступен
// (JNI_GetCreatedJavaVMs возвращает count=0), поэтому схема берётся прямо из метаспейса.
using System;
using System.Collections.Generic;
using System.ComponentModel;
using System.Diagnostics;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Runtime.InteropServices;
using System.Text;
using System.Web.Script.Serialization;

namespace RustmeFieldDump
{
    public sealed class ClassTemplate { public string key; public string name; public int? statusBack; public string fieldBytes; }
    public sealed class BindingTemplate { public string sourceDump; public uint jvmTimestamp; public int jvmSize; public string constantPoolVtableRva; public ClassTemplate[] classes; public int arrayListSize; public int arrayListData; }
    public sealed class ClassCache { public int processId; public string processStartUtcTicks; public string[] names; public string[] addresses; public int poolOffset; public int nameIndexOffset; }

    internal static class Metadata { internal static ulong PoolOffset=0x168, NameIndexOffset=0x19A; internal static ulong SuperOffset { get { return PoolOffset==0x128?0xA0UL:0x50UL; } } internal static ulong FieldStatusOffset { get { return PoolOffset==0x128?0x238UL:0x140UL; } } }

    internal static class Native
    {
        [DllImport("kernel32.dll", SetLastError = true)] internal static extern IntPtr OpenProcess(uint access, bool inherit, uint pid);
        [DllImport("kernel32.dll", SetLastError = true)] internal static extern bool ReadProcessMemory(IntPtr process, IntPtr address, byte[] data, UIntPtr count, out UIntPtr read);
        [DllImport("kernel32.dll")] internal static extern bool CloseHandle(IntPtr handle);
        [DllImport("kernel32.dll", SetLastError = true)] internal static extern UIntPtr VirtualQueryEx(IntPtr process, IntPtr address, out MemoryInfo info, UIntPtr size);
        [StructLayout(LayoutKind.Sequential)] internal struct MemoryInfo { internal ulong baseAddress, allocationBase; internal uint allocationProtect, alignment; internal ulong regionSize; internal uint state, protect, type, padding; }
    }

    internal sealed class Memory : IDisposable
    {
        private IntPtr handle;
        internal int oopShift = 3, klassShift = 3;
        internal ulong klassBase;
        internal Memory(int pid)
        {
            handle = Native.OpenProcess(0x410, false, (uint)pid);
            if (handle == IntPtr.Zero) throw new Win32Exception(Marshal.GetLastWin32Error(), "OpenProcess: нет доступа к чтению процесса");
        }
        internal byte[] Read(ulong address, int size)
        {
            if (address < 0x10000 || size <= 0 || size > 4 * 1024 * 1024) throw new InvalidDataException("Недопустимый адрес или размер");
            byte[] data = new byte[size]; UIntPtr read;
            if (!Native.ReadProcessMemory(handle, new IntPtr(unchecked((long)address)), data, new UIntPtr((uint)size), out read) || read.ToUInt64() != (ulong)size)
                throw new Win32Exception(Marshal.GetLastWin32Error(), "ReadProcessMemory: чтение не выполнено");
            return data;
        }
        internal uint U32(ulong a) { return BitConverter.ToUInt32(Read(a, 4), 0); }
        internal int I32(ulong a) { return BitConverter.ToInt32(Read(a, 4), 0); }
        internal long I64(ulong a) { return BitConverter.ToInt64(Read(a, 8), 0); }
        internal float F32(ulong a) { return BitConverter.ToSingle(Read(a, 4), 0); }
        internal double F64(ulong a) { return BitConverter.ToDouble(Read(a, 8), 0); }
        internal ulong U64(ulong a) { return BitConverter.ToUInt64(Read(a, 8), 0); }
        internal ulong Oop(ulong a) { return (ulong)U32(a) << oopShift; }
        internal ulong Klass(ulong o) { if (o == 0) throw new InvalidDataException("Пустая ссылка"); return klassBase + ((ulong)U32(o + 8) << klassShift); }
        internal List<Native.MemoryInfo> Regions()
        {
            List<Native.MemoryInfo> result = new List<Native.MemoryInfo>(); ulong address = 0;
            while (address < 0x7FFFFFFFFFFF) {
                Native.MemoryInfo info;
                if (Native.VirtualQueryEx(handle, new IntPtr((long)address), out info, new UIntPtr((uint)Marshal.SizeOf(typeof(Native.MemoryInfo)))) == UIntPtr.Zero) break;
                ulong next = info.baseAddress + info.regionSize; if (next <= address) break;
                uint protection = info.protect & 0xFF;
                if (info.state == 0x1000 && info.type == 0x20000 && (info.protect & 0x100) == 0 && protection != 1 && protection != 0 && protection != 0x10) result.Add(info);
                address = next;
            }
            return result;
        }
        public void Dispose() { if (handle != IntPtr.Zero) { Native.CloseHandle(handle); handle = IntPtr.Zero; } }
    }

    internal sealed class FieldEntry { public string name, signature; public uint offset, access, flags; public bool isStatic { get { return (access & 0x0008) != 0; } } }

    internal static class Schema
    {
        // UNSIGNED5 (JDK utilities/unsigned5.hpp): каждый байт хранится как значение+1,
        // значения после вычитания 1 < 191 завершают число, остальные продолжают его со сдвигом на 6 бит.
        internal static uint ReadUint(byte[] data, ref int pos)
        {
            const uint low = 191; const int shiftStep = 6;
            if (pos >= data.Length) throw new InvalidDataException("Поток полей закончился");
            uint sum = (uint)(data[pos++] - 1);
            if (sum < low) return sum;
            int shift = shiftStep;
            for (int i = 1; i < 5; i++) {
                if (pos >= data.Length) throw new InvalidDataException("Незавершённое число в потоке полей");
                uint b = (uint)(data[pos++] - 1);
                sum += b << shift;
                if (b < low) break;
                shift += shiftStep;
            }
            return sum;
        }

        internal static string Symbol(Memory m, ulong pool, uint index)
        {
            if (index == 0) return "#0";
            try {
                ulong symbol = m.U64(pool + 72 + (ulong)index * 8);
                ushort size = BitConverter.ToUInt16(m.Read(symbol + 4, 2), 0);
                if (size == 0 || size > 1024) return "#" + index;
                return System.Text.Encoding.UTF8.GetString(m.Read(symbol + 6, size));
            } catch { return "#" + index; }
        }

        internal static string ClassName(Memory m, ulong klass)
        {
            try {
                ulong pool = m.U64(klass + Metadata.PoolOffset);
                ushort thisIndex = BitConverter.ToUInt16(m.Read(klass + Metadata.NameIndexOffset, 2), 0);
                uint nameIndex = (uint)((m.U64(pool + 72 + (ulong)thisIndex * 8) >> 16) & 65535);
                return Symbol(m, pool, nameIndex);
            } catch { return "<неизвестный класс>"; }
        }

        private static List<FieldEntry> Parse(Memory m, ulong pool, ulong array, bool debug, out string note)
        {
            note = null;
            int length;
            try { length = m.I32(array); } catch { note = "заголовок нечитаем"; return null; }
            if (length < 4 || length > 262144) { note = "длина " + length; return null; }
            byte[] data;
            try { data = m.Read(array + 4, length); } catch { note = "тело нечитаемо"; return null; }
            int pos = 0;
            uint javaFields, injected;
            try { javaFields = ReadUint(data, ref pos); injected = ReadUint(data, ref pos); } catch { note = "нет счётчиков"; return null; }
            if (javaFields > 8192 || injected > 256) {
                note = "счётчики " + javaFields + "/" + injected + " hex " + BitConverter.ToString(data, 0, Math.Min(24, data.Length));
                return null;
            }
            List<FieldEntry> fields = new List<FieldEntry>((int)(javaFields + injected));
            try {
                for (uint i = 0; i < javaFields + injected; i++) {
                    uint name = ReadUint(data, ref pos);
                    uint signature = ReadUint(data, ref pos);
                    uint offset = ReadUint(data, ref pos);
                    uint access = ReadUint(data, ref pos);
                    uint flags = ReadUint(data, ref pos);
                    if ((flags & 0x01) != 0) ReadUint(data, ref pos);   // is_initialized   -> initializer_index
                    if ((flags & 0x02) != 0) ReadUint(data, ref pos);   // has_generic_signature
                    if ((flags & 0x04) != 0) ReadUint(data, ref pos);   // is_contended     -> contended_group
                    if (offset > 1 << 20 || access > 0xFFFF) { note = "поле " + i + ": смещение " + offset + ", флаги " + access; return null; }
                    fields.Add(new FieldEntry { name = Symbol(m, pool, name), signature = Symbol(m, pool, signature), offset = offset, access = access, flags = flags });
                }
            } catch (Exception error) { note = error.Message; return null; }
            int left = data.Length - pos;
            if (left < 0 || left > 8) { note = "остаток " + left + " байт"; return null; }
            // Проверка, что это поток именно этого класса: имена и сигнатуры обязаны разрешиться
            // в его константном пуле, а сигнатуры — быть корректными JVM-дескрипторами.
            foreach (FieldEntry f in fields) {
                if (f.name.Length == 0 || f.name[0] == '#' || f.name.IndexOfAny(new[] { '.', ';', '[', '/', '(', ')', '<', '>' }) >= 0) { note = "некорректное имя поля"; return null; }
                string s = f.signature;
                if (s.Length == 0 || s[0] == '#') { note = "сигнатуры не разрешились"; return null; }
                int at = 0;
                while (at < s.Length && s[at] == '[') at++;
                if (at >= s.Length || "BCDFIJSZL".IndexOf(s[at]) < 0) { note = "сигнатура не дескриптор: " + s; return null; }
                if (s[at] == 'L' && (s.Length < at + 3 || s[s.Length - 1] != ';')) { note = "сигнатура не дескриптор: " + s; return null; }
                if (s[at] != 'L' && s.Length != at + 1) { note = "сигнатура не дескриптор: " + s; return null; }
                if (!f.isStatic && f.offset < 12) { note = "смещение поля " + f.offset; return null; }
            }
            if (debug) Console.WriteLine("    поток 0x" + array.ToString("X") + ": " + fields.Count + " полей, остаток " + left);
            return fields;
        }

        // Указатель на _fieldinfo_stream лежит в InstanceKlass; его смещение зависит от сборки JVM,
        // поэтому ищем его по содержимому: первый указатель, который целиком разбирается как поток полей.
        internal static List<FieldEntry> Fields(Memory m, ulong klass, bool debug, out long streamSlot, out ulong streamAddress)
        {
            streamSlot = -1; streamAddress = 0;
            ulong pool;
            try { pool = m.U64(klass + Metadata.PoolOffset); } catch { return null; }
            for (ulong slot = 0x18; slot <= 0x240; slot += 8) {
                ulong candidate;
                try { candidate = m.U64(klass + slot); } catch { continue; }
                if (candidate < 0x10000) continue;
                string note;
                List<FieldEntry> fields = Parse(m, pool, candidate, debug, out note);
                if (fields != null) { streamSlot = (long)slot; streamAddress = candidate; return fields; }
                if (debug && note != null) Console.WriteLine("    klass+0x" + slot.ToString("X") + " -> 0x" + candidate.ToString("X") + ": " + note);
            }
            // Запасной путь: поток лежит в том же блоке метаспейса, что и прочие метаданные класса,
            // но расстояние до него зависит от числа полей, поэтому ищем его вокруг каждого
            // указателя из заголовка класса. Чужой поток отсекается тем, что его индексы
            // не разрешаются в константном пуле этого класса.
            List<ulong> anchors = new List<ulong>();
            foreach (ulong slot in new ulong[] { Metadata.FieldStatusOffset, Metadata.PoolOffset, 0x140, 0x170, 0x168, 0x148, 0x150, 0x158, 0x160 }) {
                try { ulong value = m.U64(klass + slot); if (value > 0x20000) anchors.Add(value); } catch { }
            }
            // Ищем в обе стороны от каждого якоря: порядок выделения в метаспейсе не гарантирован.
            foreach (ulong anchor in anchors) {
                for (ulong delta = 0; delta <= 65536; delta += 8) {
                    ulong[] candidates = delta == 0 ? new ulong[] { anchor } : new ulong[] { anchor - delta, anchor + delta };
                    foreach (ulong candidate in candidates) {
                        if (candidate < 0x10000) continue;
                        string note;
                        List<FieldEntry> fields = Parse(m, pool, candidate, debug, out note);
                        if (fields == null) {
                            if (debug && note != null && delta == 0) Console.WriteLine("    якорь 0x" + anchor.ToString("X") + ": " + note);
                            continue;
                        }
                        streamSlot = candidate <= anchor ? -(long)(anchor - candidate) - 1 : (long)(candidate - anchor) + 0x10000;
                        streamAddress = candidate;
                        return fields;
                    }
                }
            }
            return null;
        }
    }

    internal static class Program
    {
        static Memory memory;
        static BindingTemplate template;

        static Dictionary<string, ulong> ScanClasses(int pid, string directory, Process process, bool refresh)
        {
            string cacheFile = Path.Combine(directory, "fielddump-classes.json");
            JavaScriptSerializer json = new JavaScriptSerializer { MaxJsonLength = int.MaxValue };
            string start = process.StartTime.ToUniversalTime().Ticks.ToString(CultureInfo.InvariantCulture);
            if (!refresh && File.Exists(cacheFile)) {
                try {
                    ClassCache cached = json.Deserialize<ClassCache>(File.ReadAllText(cacheFile));
                    if (cached.processId == pid && cached.processStartUtcTicks == start && cached.names.Length == cached.addresses.Length && cached.names.Length > 0) {
                        Metadata.PoolOffset=cached.poolOffset!=0?(ulong)cached.poolOffset:0x168;Metadata.NameIndexOffset=cached.nameIndexOffset!=0?(ulong)cached.nameIndexOffset:0x19A;
                        Dictionary<string, ulong> restored = new Dictionary<string, ulong>();
                        for (int i = 0; i < cached.names.Length; i++) restored[cached.names[i]] = Convert.ToUInt64(cached.addresses[i].Substring(2), 16);
                        Console.Error.WriteLine("классы из кэша: " + restored.Count);
                        return restored;
                    }
                } catch { }
            }
            ProcessModule jvm = process.Modules.Cast<ProcessModule>().FirstOrDefault(mo => mo.ModuleName.Equals("jvm.dll", StringComparison.OrdinalIgnoreCase));
            if (jvm == null) throw new InvalidOperationException("JVM ещё не загружена");
            ulong moduleBase = unchecked((ulong)jvm.BaseAddress.ToInt64());
            ulong vtable = moduleBase + Convert.ToUInt64(template.constantPoolVtableRva.Substring(2), 16);
            ulong pe = moduleBase + memory.U32(moduleBase + 0x3C);
            bool discoverVtable = memory.U32(pe + 8) != template.jvmTimestamp || jvm.ModuleMemorySize != template.jvmSize;
            ulong discoveredVtable = 0;
            Dictionary<string, ulong> found = new Dictionary<string, ulong>();
            Stopwatch timer = Stopwatch.StartNew();
            foreach (Native.MemoryInfo region in memory.Regions().OrderBy(r => r.regionSize > 64 * 1024 * 1024 ? 1 : 0).ThenByDescending(r => r.baseAddress)) {
                for (ulong offset = 0; offset < region.regionSize; offset += 4 * 1024 * 1024) {
                    if (timer.Elapsed.TotalSeconds > 120) break;
                    int size = (int)Math.Min(4UL * 1024 * 1024, region.regionSize - offset);
                    byte[] data;
                    try { data = memory.Read(region.baseAddress + offset, size); } catch { continue; }
                    for (int i = 0; i + 8 <= data.Length; i += 8) {
                        ulong candidateVtable = BitConverter.ToUInt64(data, i);
                        if (discoverVtable ? (candidateVtable < moduleBase || candidateVtable >= moduleBase + (ulong)jvm.ModuleMemorySize) : candidateVtable != vtable) continue;
                        try {
                            ulong pool = region.baseAddress + offset + (ulong)i;
                            byte[] h = memory.Read(pool, 72);
                            uint length = BitConverter.ToUInt32(h, 60);
                            if (length < 2 || length > 65535) continue;
                            if (memory.U32(BitConverter.ToUInt64(h, 8)) != length) continue;
                            ulong klass = BitConverter.ToUInt64(h, 24);
                            bool layoutFound=false;
                            foreach(var pair in new ulong[][] {new ulong[]{0x168,0x19A},new ulong[]{0x128,0x1C8}}){
                                try{if(memory.U64(klass+pair[0])!=pool)continue;Metadata.PoolOffset=pair[0];Metadata.NameIndexOffset=pair[1];
                                    string candidate=Schema.ClassName(memory,klass);if(candidate.Length>0&&candidate[0]!='<'&&candidate[0]!='#'){layoutFound=true;break;}}
                                catch{}
                            }
                            if(!layoutFound)continue;
                            string name = Schema.ClassName(memory, klass);
                            if (name.Length > 0 && name[0] != '<' && !found.ContainsKey(name)) {
                                if (discoveredVtable != 0 && discoveredVtable != candidateVtable) continue;
                                discoveredVtable = candidateVtable;
                                found[name] = klass;
                            }
                        } catch { }
                    }
                }
            }
            Console.Error.WriteLine("классов найдено: " + found.Count + " за " + timer.Elapsed.TotalSeconds.ToString("F1") + " c");
            if (found.Count == 0) throw new InvalidDataException("Не найдены классы JVM; кэш не заменён");
            if (discoveredVtable != 0) Console.Error.WriteLine("ConstantPool vtable RVA: 0x" + (discoveredVtable-moduleBase).ToString("X"));
            ClassCache store = new ClassCache { poolOffset=(int)Metadata.PoolOffset,nameIndexOffset=(int)Metadata.NameIndexOffset,processId = pid, processStartUtcTicks = start, names = found.Keys.ToArray(), addresses = found.Values.Select(v => "0x" + v.ToString("X")).ToArray() };
            File.WriteAllText(cacheFile, json.Serialize(store));
            return found;
        }

        static string Value(ulong obj, FieldEntry field)
        {
            if (obj == 0 || field.isStatic) return "";
            try {
                switch (field.signature[0]) {
                    case 'I': return memory.I32(obj + field.offset).ToString(CultureInfo.InvariantCulture);
                    case 'F': return memory.F32(obj + field.offset).ToString("0.######", CultureInfo.InvariantCulture);
                    case 'D': return memory.F64(obj + field.offset).ToString("0.######", CultureInfo.InvariantCulture);
                    case 'J': return memory.I64(obj + field.offset).ToString(CultureInfo.InvariantCulture);
                    case 'Z': return memory.Read(obj + field.offset, 1)[0] != 0 ? "true" : "false";
                    case 'B': return ((sbyte)memory.Read(obj + field.offset, 1)[0]).ToString(CultureInfo.InvariantCulture);
                    case 'S': return BitConverter.ToInt16(memory.Read(obj + field.offset, 2), 0).ToString(CultureInfo.InvariantCulture);
                    case 'C': return ((int)BitConverter.ToUInt16(memory.Read(obj + field.offset, 2), 0)).ToString(CultureInfo.InvariantCulture);
                    case '[': {
                        ulong array = memory.Oop(obj + field.offset);
                        if (array == 0) return "null";
                        uint length = memory.U32(array + 12);
                        string text = "0x" + array.ToString("X") + " длина " + length;
                        if (field.signature.Length > 1 && field.signature[1] == 'L' && length <= 4096) {
                            int shown = 0;
                            for (uint i = 0; i < length && shown < 24; i++) {
                                ulong element = memory.Oop(array + 16 + i * 4);
                                if (element == 0) continue;
                                string item = Schema.ClassName(memory, memory.Klass(element));
                                if (item == "java/lang/String") { string s = JavaString(element); if (s != null) item = "\"" + s + "\""; }
                                text += (shown == 0 ? " { " : ", ") + "[" + i + "] 0x" + element.ToString("X") + " " + item;
                                shown++;
                            }
                            if (shown > 0) text += " }";
                        }
                        return text;
                    }
                    default: {
                        ulong target = memory.Oop(obj + field.offset);
                        if (target == 0) return "null";
                        string text = "0x" + target.ToString("X") + " [" + Schema.ClassName(memory, memory.Klass(target)) + "]";
                        if (field.signature == "Ljava/lang/String;") { string s = JavaString(target); if (s != null) text += " \"" + s + "\""; }
                        return text;
                    }
                }
            } catch { return "<нечитаемо>"; }
        }

        static string JavaString(ulong str)
        {
            try {
                int coder = memory.Read(str + 0x10, 1)[0];
                if (coder > 1) return null;
                ulong bytes = memory.Oop(str + 0x14);
                uint count = memory.U32(bytes + 12);
                if (count == 0 || count > 512) return null;
                byte[] raw = memory.Read(bytes + 16, (int)count);
                return coder == 0 ? System.Text.Encoding.ASCII.GetString(raw) : System.Text.Encoding.Unicode.GetString(raw);
            } catch { return null; }
        }

        // Обход графа объектов: печатает путь до каждого числового поля, а с фильтром —
        // только те, что равны искомому значению. Так ищутся поля вроде здоровья чужого игрока.
        static string grep;

        static void Walk(ulong obj, string path, int depth, int maxDepth, double? wanted, double tolerance, HashSet<ulong> seen, ulong entityBase)
        {
            if (obj == 0 || depth > maxDepth || !seen.Add(obj)) return;
            ulong klass;
            try { klass = memory.Klass(obj); } catch { return; }
            List<FieldEntry> fields = new List<FieldEntry>();
            ulong current = klass;
            for (int i = 0; current != 0 && i < 24; i++) {
                long slot; ulong stream;
                List<FieldEntry> part = Schema.Fields(memory, current, false, out slot, out stream);
                if (part != null) fields.AddRange(part.Where(f => !f.isStatic));
                if (current == entityBase) break;
                try { current = memory.U64(current + Metadata.SuperOffset); } catch { break; }
            }
            foreach (FieldEntry field in fields.OrderBy(f => f.offset)) {
                char kind = field.signature[0];
                string where = path + "+0x" + field.offset.ToString("X");
                if (kind == 'L' || kind == '[') {
                    ulong child;
                    try { child = memory.Oop(obj + field.offset); } catch { continue; }
                    string childClass = null;
                    if (child != 0) { try { childClass = Schema.ClassName(memory, memory.Klass(child)); } catch { } }
                    if (grep == null || field.signature.IndexOf(grep, StringComparison.OrdinalIgnoreCase) >= 0 || field.name.IndexOf(grep, StringComparison.OrdinalIgnoreCase) >= 0 || (childClass != null && childClass.IndexOf(grep, StringComparison.OrdinalIgnoreCase) >= 0))
                        Console.WriteLine("  " + where + "  " + field.signature + " " + field.name + " = " + (child == 0 ? "null" : "0x" + child.ToString("X") + " [" + childClass + "]") + "   в [" + Schema.ClassName(memory, klass) + "]");
                    if (child == 0) continue;
                    if (kind == '[') {
                        // Массивы ссылок обходим поэлементно: иначе содержимое мап и списков не видно.
                        if (field.signature.Length < 2 || field.signature[1] != 'L' || depth >= maxDepth) continue;
                        uint length;
                        try { length = memory.U32(child + 12); } catch { continue; }
                        for (uint i = 0; i < length && i < 512; i++) {
                            ulong element;
                            try { element = memory.Oop(child + 16 + i * 4); } catch { break; }
                            if (element != 0) Walk(element, where + "[" + i + "]", depth + 1, maxDepth, wanted, tolerance, seen, entityBase);
                        }
                        continue;
                    }
                    if (depth < maxDepth) Walk(child, where, depth + 1, maxDepth, wanted, tolerance, seen, entityBase);
                    continue;
                }
                if (grep != null) {
                    if (field.signature.IndexOf(grep, StringComparison.OrdinalIgnoreCase) < 0 && field.name.IndexOf(grep, StringComparison.OrdinalIgnoreCase) < 0) continue;
                }
                double number;
                try {
                    switch (kind) {
                        case 'I': number = memory.I32(obj + field.offset); break;
                        case 'F': number = memory.F32(obj + field.offset); break;
                        case 'D': number = memory.F64(obj + field.offset); break;
                        case 'J': number = memory.I64(obj + field.offset); break;
                        case 'S': number = BitConverter.ToInt16(memory.Read(obj + field.offset, 2), 0); break;
                        case 'B': number = (sbyte)memory.Read(obj + field.offset, 1)[0]; break;
                        case 'Z': number = memory.Read(obj + field.offset, 1)[0] != 0 ? 1 : 0; break;
                        default: continue;
                    }
                } catch { continue; }
                if (!double.IsNaN(number) && !double.IsInfinity(number) && (!wanted.HasValue || Math.Abs(number - wanted.Value) <= tolerance))
                    Console.WriteLine("  " + where + "  " + field.signature + " " + field.name + " = " + number.ToString("0.######", CultureInfo.InvariantCulture) + "   [" + Schema.ClassName(memory, klass) + "]");
            }
        }

        static void Dump(ulong klass, ulong sample, bool debug, bool all)
        {
            long slot; ulong stream;
            List<FieldEntry> fields = Schema.Fields(memory, klass, debug, out slot, out stream);
            string where = slot < 0 ? (fields == null ? "не найден" : "klass+0x140 - " + (-slot - 1)) : "klass+0x" + slot.ToString("X");
            Console.WriteLine();
            Console.WriteLine("=== " + Schema.ClassName(memory, klass) + "  klass 0x" + klass.ToString("X") + "  поток " + where + (fields == null ? "" : "  полей " + fields.Count));
            if (fields == null) { Console.WriteLine("  схема полей не разобрана"); return; }
            foreach (FieldEntry field in fields.OrderBy(f => f.isStatic).ThenBy(f => f.offset)) {
                if (!all && field.isStatic) continue;
                Console.WriteLine((field.isStatic ? "  s " : "    ") + "0x" + field.offset.ToString("X").PadRight(4) + "  " + field.signature.PadRight(34) + "  " + field.name.PadRight(22) + "  " + Value(sample, field));
            }
        }

        // Поиск всех живых экземпляров класса в куче по сжатому указателю на klass в заголовке объекта.
        static void Instances(ulong klass, long fieldOffset, string fieldKind)
        {
            uint compressed = (uint)((klass - memory.klassBase) >> memory.klassShift);
            byte[] pattern = BitConverter.GetBytes(compressed);
            int count = 0;
            Stopwatch timer = Stopwatch.StartNew();
            HashSet<string> seen = new HashSet<string>();
            foreach (Native.MemoryInfo region in memory.Regions()) {
                for (ulong offset = 0; offset < region.regionSize; offset += 4 * 1024 * 1024) {
                    int size = (int)Math.Min(4UL * 1024 * 1024, region.regionSize - offset);
                    byte[] data;
                    try { data = memory.Read(region.baseAddress + offset, size); } catch { continue; }
                    for (int i = 0; i + 16 <= data.Length; i += 8) {
                        if (data[i + 8] != pattern[0] || data[i + 9] != pattern[1] || data[i + 10] != pattern[2] || data[i + 11] != pattern[3]) continue;
                        ulong obj = region.baseAddress + offset + (ulong)i;
                        try { if (memory.Klass(obj) != klass) continue; } catch { continue; }
                        count++;
                        if (fieldOffset < 0) { Console.WriteLine("  0x" + obj.ToString("X")); continue; }
                        string text;
                        if (fieldKind == "s") { ulong str = memory.Oop(obj + (ulong)fieldOffset); text = str == 0 ? "null" : JavaString(str); }
                        else if (fieldKind == "f") text = memory.F32(obj + (ulong)fieldOffset).ToString("0.######", CultureInfo.InvariantCulture);
                        else text = memory.I32(obj + (ulong)fieldOffset).ToString(CultureInfo.InvariantCulture);
                        if (text != null && seen.Add(text)) Console.WriteLine(text);
                    }
                }
            }
            Console.Error.WriteLine("экземпляров: " + count + ", различных значений: " + seen.Count + ", за " + timer.Elapsed.TotalSeconds.ToString("F1") + " c");
        }

        // Поиск строк в куче по содержимому и поиск объектов, которые на них ссылаются.
        // Нужен, когда у класса нет имени (всё обфусцировано) и зацепиться можно только за текст.
        static void FindStrings(ulong stringKlass, string text, bool xref)
        {
            uint compressed = (uint)((stringKlass - memory.klassBase) >> memory.klassShift);
            List<ulong> found = new List<ulong>();
            foreach (Native.MemoryInfo region in memory.Regions()) {
                for (ulong offset = 0; offset < region.regionSize; offset += 4 * 1024 * 1024) {
                    int size = (int)Math.Min(4UL * 1024 * 1024, region.regionSize - offset);
                    byte[] data;
                    try { data = memory.Read(region.baseAddress + offset, size); } catch { continue; }
                    for (int i = 0; i + 24 <= data.Length; i += 8) {
                        if (BitConverter.ToUInt32(data, i + 8) != compressed) continue;
                        ulong obj = region.baseAddress + offset + (ulong)i;
                        string value = JavaString(obj);
                        if (value == null || value.IndexOf(text, StringComparison.OrdinalIgnoreCase) < 0) continue;
                        Console.WriteLine("  строка 0x" + obj.ToString("X") + " \"" + value + "\"");
                        found.Add(obj);
                        if (found.Count >= 64) break;
                    }
                }
            }
            if (!xref) return;
            foreach (ulong str in found) Xrefs(str);
        }

        // Кто ссылается на объект: ищем сжатую ссылку и отступаем назад до заголовка владельца.
        static void Xrefs(ulong target)
        {
            uint reference = (uint)(target >> memory.oopShift);
            Console.WriteLine("  ссылки на 0x" + target.ToString("X") + ":");
            int printed = 0;
            foreach (Native.MemoryInfo region in memory.Regions()) {
                for (ulong offset = 0; offset < region.regionSize && printed < 24; offset += 4 * 1024 * 1024) {
                    int size = (int)Math.Min(4UL * 1024 * 1024, region.regionSize - offset);
                    byte[] data;
                    try { data = memory.Read(region.baseAddress + offset, size); } catch { continue; }
                    for (int i = 0; i + 4 <= data.Length && printed < 24; i += 4) {
                        if (BitConverter.ToUInt32(data, i) != reference) continue;
                        ulong at = region.baseAddress + offset + (ulong)i;
                        string owner = "?";
                        ulong host = 0;
                        for (ulong back = 0; back <= 1024; back += 8) {
                            if (at - back < 0x10000) break;
                            try {
                                string name = Schema.ClassName(memory, memory.Klass(at - back));
                                if (name.Length > 0 && name[0] != '<' && name.IndexOf('#') < 0) { owner = name; host = at - back; break; }
                            } catch { }
                        }
                        Console.WriteLine("    0x" + at.ToString("X") + (host != 0 ? "  = 0x" + host.ToString("X") + "+0x" + (at - host).ToString("X") + "  [" + owner + "]" : ""));
                        printed++;
                    }
                }
            }
        }


        // Полный индекс схем: имя, суперкласс, поля и сырой поток полей для каждого класса.
        // По нему классы после обновления игры опознаются структурно, без имён.
        static void SchemaIndex(Dictionary<string, ulong> classes, string file, int pid, string start)
        {
            const char q = (char)34;
            StringBuilder output = new StringBuilder();
            output.Append("{").Append(q).Append("processId").Append(q).Append(":").Append(pid)
                  .Append(",").Append(q).Append("processStartUtcTicks").Append(q).Append(":").Append(q).Append(start).Append(q)
                  .Append(",").Append(q).Append("classes").Append(q).Append(":[");
            int written = 0, skipped = 0;
            foreach (var pair in classes.OrderBy(p => p.Key, StringComparer.Ordinal)) {
                long slot; ulong stream;
                List<FieldEntry> fields = Schema.Fields(memory, pair.Value, false, out slot, out stream);
                if (fields == null) { skipped++; continue; }
                string bytes = "";
                int back = -1;
                try {
                    int length = memory.I32(stream);
                    if (length > 0 && length <= 262144) bytes = Convert.ToBase64String(memory.Read(stream, length + 4));
                    ulong anchor = memory.U64(pair.Value + Metadata.FieldStatusOffset);
                    if (anchor > stream && anchor - stream < (1 << 20)) back = (int)(anchor - stream);
                } catch { }
                ulong super = 0;
                try { super = memory.U64(pair.Value + Metadata.SuperOffset); } catch { }
                if (written++ > 0) output.Append(",");
                output.Append("{").Append(q).Append("name").Append(q).Append(":").Append(q).Append(pair.Key).Append(q)
                      .Append(",").Append(q).Append("klass").Append(q).Append(":").Append(q).Append("0x").Append(pair.Value.ToString("X")).Append(q)
                      .Append(",").Append(q).Append("superKlass").Append(q).Append(":").Append(q).Append("0x").Append(super.ToString("X")).Append(q)
                      .Append(",").Append(q).Append("statusBack").Append(q).Append(":").Append(back)
                      .Append(",").Append(q).Append("fieldBytes").Append(q).Append(":").Append(q).Append(bytes).Append(q)
                      .Append(",").Append(q).Append("fields").Append(q).Append(":[");
                for (int i = 0; i < fields.Count; i++) {
                    FieldEntry field = fields[i];
                    if (i > 0) output.Append(",");
                    string name = field.name.Replace(((char)92).ToString(), "").Replace(q.ToString(), "");
                    string type = field.signature.Replace(((char)92).ToString(), "").Replace(q.ToString(), "");
                    output.Append("{").Append(q).Append("name").Append(q).Append(":").Append(q).Append(name).Append(q)
                          .Append(",").Append(q).Append("type").Append(q).Append(":").Append(q).Append(type).Append(q)
                          .Append(",").Append(q).Append("offset").Append(q).Append(":").Append(field.offset)
                          .Append(",").Append(q).Append("access").Append(q).Append(":").Append(field.access)
                          .Append(",").Append(q).Append("flags").Append(q).Append(":").Append(field.flags).Append("}");
                }
                output.Append("]}");
            }
            output.Append("]}");
            File.WriteAllText(file, output.ToString(), new UTF8Encoding(false));
            Console.Error.WriteLine("схем записано: " + written + ", без потока полей: " + skipped);
        }

        static int Main(string[] args)
        {
            try {
                if (args.Contains("--self-test-methods")) return JvmMethods.SelfTest();
                if (args.Length < 1) {
                    Console.Error.WriteLine("использование: FieldDump.exe <класс|0xОбъект|local|target|camera|mc> [ещё...] [--pid N] [--all] [--debug] [--chain]");
                    Console.Error.WriteLine("  класс      имя вида rustme/693552700591 или ru/rustme/settings/Settings");
                    Console.Error.WriteLine("  0xОбъект   адрес объекта: печатает схему его класса со значениями");
                    Console.Error.WriteLine("  local      локальный игрок, target — первый чужой игрок в мире");
                    Console.Error.WriteLine("  --chain    пройти всю цепочку суперклассов, --all — ещё и static-поля");
                    Console.Error.WriteLine("  --methods --out <папка>   метаданные методов, сырой runtime-байткод и пул констант");
                    Console.Error.WriteLine("  --refresh --scan-seconds <1..300>   обновить кэш, ограничить сканирование методов");
                    Console.Error.WriteLine("  --self-test-methods   проверить парсер без доступа к игре");
                    return 2;
                }
                bool debug = args.Contains("--debug"), all = args.Contains("--all"), chain = args.Contains("--chain");
                int pid = 0, deep = 0;
                double? wanted = null; double tolerance = 0.01;
                int pidIndex = Array.IndexOf(args, "--pid");
                if (pidIndex >= 0 && pidIndex + 1 < args.Length) pid = int.Parse(args[pidIndex + 1], CultureInfo.InvariantCulture);
                int deepIndex = Array.IndexOf(args, "--deep");
                if (deepIndex >= 0 && deepIndex + 1 < args.Length) deep = int.Parse(args[deepIndex + 1], CultureInfo.InvariantCulture);
                int findIndex = Array.IndexOf(args, "--find");
                if (findIndex >= 0 && findIndex + 1 < args.Length) { wanted = double.Parse(args[findIndex + 1], CultureInfo.InvariantCulture); if (deep == 0) deep = 2; }
                long instanceField = -1; string instanceKind = "i";
                int fieldIndex = Array.IndexOf(args, "--field");
                if (fieldIndex >= 0 && fieldIndex + 1 < args.Length) {
                    string text = args[fieldIndex + 1];
                    if (text.EndsWith("s") || text.EndsWith("f") || text.EndsWith("i")) { instanceKind = text.Substring(text.Length - 1); text = text.Substring(0, text.Length - 1); }
                    instanceField = (long)Convert.ToUInt64(text.StartsWith("0x") ? text.Substring(2) : text, 16);
                }
                bool instances = args.Contains("--instances");
                int indexIndex = Array.IndexOf(args, "--schema-index");
                string indexFile = indexIndex >= 0 && indexIndex + 1 < args.Length ? args[indexIndex + 1] : null;
                int rawIndex = Array.IndexOf(args, "--raw");
                ulong rawAddress = 0;
                if (rawIndex >= 0 && rawIndex + 1 < args.Length) rawAddress = Convert.ToUInt64(args[rawIndex + 1].Substring(2), 16);
                string findString = null; bool xref = args.Contains("--xref");
                int stringIndex = Array.IndexOf(args, "--string");
                if (stringIndex >= 0 && stringIndex + 1 < args.Length) findString = args[stringIndex + 1];
                int grepIndex = Array.IndexOf(args, "--grep");
                if (grepIndex >= 0 && grepIndex + 1 < args.Length) { grep = args[grepIndex + 1]; if (deep == 0) deep = 3; }
                int tolIndex = Array.IndexOf(args, "--tolerance");
                if (tolIndex >= 0 && tolIndex + 1 < args.Length) tolerance = double.Parse(args[tolIndex + 1], CultureInfo.InvariantCulture);
                int outIndex = Array.IndexOf(args, "--out");
                int scanIndex = Array.IndexOf(args, "--scan-seconds");
                int scanSeconds = scanIndex >= 0 && scanIndex + 1 < args.Length ? int.Parse(args[scanIndex+1], CultureInfo.InvariantCulture) : 60;
                if (scanSeconds < 1 || scanSeconds > 300) throw new ArgumentOutOfRangeException("--scan-seconds", "Допустимо 1..300 секунд");
                if ((outIndex >= 0 && outIndex+1 >= args.Length) || (scanIndex >= 0 && scanIndex+1 >= args.Length)) throw new ArgumentException("Нет значения --out/--scan-seconds");
                HashSet<string> consumed = new HashSet<string>();
                foreach (int index in new[] { pidIndex, deepIndex, findIndex, tolIndex, grepIndex, fieldIndex, stringIndex, outIndex, scanIndex, rawIndex, indexIndex }) if (index >= 0 && index + 1 < args.Length) consumed.Add(args[index + 1]);
                string directory = Path.GetDirectoryName(typeof(Program).Assembly.Location);
                JavaScriptSerializer json = new JavaScriptSerializer { MaxJsonLength = int.MaxValue };
                template = json.Deserialize<BindingTemplate>(File.ReadAllText(Path.Combine(directory, "binding-template.json")));
                Process process;
                if (pid != 0) process = Process.GetProcessById(pid);
                else {
                    List<Process> clients = Process.GetProcessesByName("rustme").Where(p => p.MainWindowTitle == "RustMe Client").ToList();
                    if (clients.Count != 1) throw new InvalidOperationException("Откройте один клиент RustMe или укажите --pid");
                    process = clients[0];
                }
                pid = process.Id;
                using (memory = new Memory(pid)) {
                    Dictionary<string, ulong> classes = ScanClasses(pid, directory, process, args.Contains("--refresh"));
                    if (args.Contains("--methods")) {
                        string[] names = args.Where(a => !a.StartsWith("--") && !consumed.Contains(a)).ToArray();
                        if (names.Length == 0) throw new ArgumentException("Укажите имена классов для --methods");
                        string output = outIndex >= 0 ? args[outIndex+1] : Path.Combine(directory, "method-captures", DateTime.UtcNow.ToString("yyyyMMdd-HHmmss") + "-" + pid);
                        Console.WriteLine("Method capture: PID=" + pid + " output=" + Path.GetFullPath(output));
                        return JvmMethods.Capture(memory, classes, names, output, scanSeconds) ? 0 : 3;
                    }
                    // Named class inspection must work even when a new client changes obfuscated root names.
                    Func<string, ulong> rootClass = key => {
                        ClassTemplate entry = template.classes.FirstOrDefault(c => c.key == key);
                        ulong address;
                        return entry != null && classes.TryGetValue(entry.name, out address) ? address : 0;
                    };
                    ulong minecraftKlass = rootClass("minecraftKlass");
                    ulong arrayList = rootClass("arrayListKlass");
                    ulong entityBase = rootClass("entityBaseKlass");
                    ulong mc = 0, world = 0, local = 0, target = 0;
                    try {
                        mc = memory.Oop(memory.U64(memory.U64(minecraftKlass + 0x70)) + 0x78);
                        world = memory.Oop(mc + 0xC8); local = memory.Oop(mc + 0x7C);
                        if (world != 0) {
                            ulong list = memory.Oop(world + 0x6C);
                            if (memory.Klass(list) == arrayList) {
                                uint count = memory.U32(list + (ulong)template.arrayListSize);
                                ulong array = memory.Oop(list + (ulong)template.arrayListData);
                                for (uint i = 0; i < count && i < 4096; i++) {
                                    ulong candidate = (ulong)memory.U32(array + 16 + i * 4) << memory.oopShift;
                                    if (candidate != 0 && candidate != local) { target = candidate; break; }
                                }
                            }
                        }
                    } catch { }
                    if (indexFile != null) {
                        SchemaIndex(classes, indexFile, pid, process.StartTime.ToUniversalTime().Ticks.ToString(CultureInfo.InvariantCulture));
                        return 0;
                    }
                    if (rawAddress != 0) {
                        // Сырые 64-битные слова: нужны для указателей, которые не являются сжатыми
                        // ссылками, например указателя на klass внутри зеркала класса.
                        for (ulong offset = 0; offset < 0x40; offset += 8) {
                            ulong value = memory.U64(rawAddress + offset);
                            string found = null;
                            foreach (var pair in classes) if (pair.Value == value) { found = pair.Key; break; }
                            Console.WriteLine("  +0x" + offset.ToString("X") + " = 0x" + value.ToString("X") + (found != null ? "  [" + found + "]" : ""));
                        }
                        return 0;
                    }
                    if (findString != null) {
                        Console.WriteLine("поиск строк: \"" + findString + "\"");
                        FindStrings(classes["java/lang/String"], findString, xref);
                        return 0;
                    }
                    Console.Error.WriteLine("mc 0x" + mc.ToString("X") + " world 0x" + world.ToString("X") + " local 0x" + local.ToString("X") + " target 0x" + target.ToString("X"));
                    foreach (string argument in args) {
                        if (argument.StartsWith("--") || consumed.Contains(argument)) continue;
                        ulong sample = 0, klass = 0;
                        string[] steps = argument.Split('+');
                        bool isPath = steps[0] == "local" || steps[0] == "target" || steps[0] == "mc" || steps[0].StartsWith("0x");
                        if (isPath) {
                            if (steps[0] == "local") sample = local;
                            else if (steps[0] == "target") sample = target;
                            else if (steps[0] == "mc") sample = mc;
                            else sample = Convert.ToUInt64(steps[0].Substring(2), 16);
                            // Путь вида local+0x2CC+0x20: каждый шаг — разыменование ссылочного поля.
                            for (int step = 1; step < steps.Length && sample != 0; step++) {
                                ulong field = Convert.ToUInt64(steps[step].StartsWith("0x") ? steps[step].Substring(2) : steps[step], 16);
                                try { sample = memory.Oop(sample + field); } catch { sample = 0; }
                            }
                        }
                        else if (classes.ContainsKey(argument)) klass = classes[argument];
                        else { Console.WriteLine("не найден класс " + argument); continue; }
                        if (isPath) {
                            if (sample == 0) { Console.WriteLine(argument + ": объект недоступен (нет мира или игрока)"); continue; }
                            klass = memory.Klass(sample);
                        }
                        Console.WriteLine();
                        Console.WriteLine("########## " + argument + (sample != 0 ? " объект 0x" + sample.ToString("X") : "") + " ##########");
                        if (instances) { Instances(sample != 0 ? memory.Klass(sample) : klass, instanceField, instanceKind); continue; }
                        if (xref && sample != 0) { Xrefs(sample); continue; }
                        if (deep > 0 && sample != 0) {
                            Console.WriteLine(wanted.HasValue ? "поиск значения " + wanted.Value.ToString(CultureInfo.InvariantCulture) + " до глубины " + deep : "обход графа до глубины " + deep);
                            Walk(sample, argument, 0, deep, wanted, tolerance, new HashSet<ulong>(), entityBase);
                            continue;
                        }
                        ulong current = klass;
                        for (int depth = 0; current != 0 && depth < 24; depth++) {
                            Dump(current, sample, debug, all);
                            if (!chain || current == entityBase) break;
                            current = memory.U64(current + Metadata.SuperOffset);
                        }
                    }
                }
                return 0;
            } catch (Exception error) {
                Console.Error.WriteLine(error.GetType().Name + ": " + error.Message);
                return 1;
            }
        }
    }
}
