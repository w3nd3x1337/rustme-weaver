// Read-only HotSpot method inspection. Raw code is runtime bytecode, not a classfile.
// Layout references: openjdk/jdk21u, oops/constMethod.hpp and oops/method.hpp.
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Text;
using System.Web.Script.Serialization;

namespace RustmeFieldDump
{
    internal sealed class MethodRecord
    {
        public string owner, name, descriptor, constMethod, method, discovery, codeFile;
        public int codeSize, maxStack, maxLocals, parameterSlots, methodId;
        public string codeFormat = "raw-hotspot-runtime-bytecode";
        public string sha256;
    }

    internal sealed class MethodTarget
    {
        internal string Name;
        internal ulong Klass, Pool;
        internal readonly Dictionary<ulong, MethodRecord> Methods = new Dictionary<ulong, MethodRecord>();
        internal readonly List<object> Arrays = new List<object>();
        internal long PoolReferences;
        internal readonly List<object> RejectedReferences = new List<object>();
        internal readonly Dictionary<uint, string> Symbols = new Dictionary<uint, string>();
        internal readonly Dictionary<ulong, byte[]> CandidateImages = new Dictionary<ulong, byte[]>();
        internal readonly Dictionary<ulong, object> NativeMethods = new Dictionary<ulong, object>();
    }

    internal static class JvmMethods
    {
        // This runtime preserves executable Method records while its name/signature
        // indices are encoded. These records are validated independently of names.
        static void CaptureNativeMethod(Memory memory, MethodTarget target, ulong poolSlot)
        {
            if (Metadata.PoolOffset != 0x128 || poolSlot < 40) return;
            try {
                ulong cm = poolSlot - 40;
                byte[] header = memory.Read(cm, 72);
                uint words = BitConverter.ToUInt32(header, 52);
                int locals = BitConverter.ToUInt16(header, 32), parameters = BitConverter.ToUInt16(header, 34);
                if (BitConverter.ToUInt64(header, 40) != target.Pool || words < 9 || words > 131072 ||
                    parameters > locals || parameters > 255 || BitConverter.ToUInt16(header, 4) != BitConverter.ToUInt16(header, 14) ||
                    BitConverter.ToUInt32(header, 8) > 0xFFFF) return;
                ulong method = cm + (ulong)words * 8;
                byte[] body = memory.Read(method, 96);
                uint access = BitConverter.ToUInt32(body, 24);
                if (BitConverter.ToUInt64(body, 88) != cm || (access & ~0x7FFFu) != 0 ||
                    BitConverter.ToUInt64(body, 16) < 0x10000 || BitConverter.ToUInt64(body, 64) < 0x10000 ||
                    BitConverter.ToUInt64(body, 72) < 0x10000) return;
                target.NativeMethods[method] = new { method = Hex(method), constMethod = Hex(cm),
                    owner = target.Name, pool = Hex(target.Pool), headerHex = BitConverter.ToString(header).Replace("-", ""),
                    methodHex = BitConverter.ToString(body).Replace("-", ""), locals = locals, parameters = parameters,
                    access = access, fingerprint = Hex(BitConverter.ToUInt64(header, 16)),
                    i2iEntry = Hex(BitConverter.ToUInt64(body, 72)), fromCompiledEntry = Hex(BitConverter.ToUInt64(body, 64)),
                    fromInterpretedEntry = Hex(BitConverter.ToUInt64(body, 16)), code = Hex(BitConverter.ToUInt64(body, 8)),
                    status = "validated-owner-and-constmethod-backreference", namesDecoded = false };
            } catch { }
        }
        const int HeaderSize = 48;
        internal static bool Descriptor(string value)
        {
            if (string.IsNullOrEmpty(value) || value[0] != '(') return false;
            int at = 1;
            while (at < value.Length && value[at] != ')') if (!Type(value, ref at, false)) return false;
            if (at >= value.Length || value[at++] != ')') return false;
            return Type(value, ref at, true) && at == value.Length;
        }

        static bool Type(string text, ref int at, bool allowVoid)
        {
            if (at >= text.Length) return false;
            char c = text[at++];
            if (c == 'V') return allowVoid;
            if ("BCDFIJSZ".IndexOf(c) >= 0) return true;
            if (c == '[') {
                int dimensions = 1;
                while (at < text.Length && text[at] == '[') { dimensions++; at++; }
                return dimensions <= 255 && Type(text, ref at, false);
            }
            if (c != 'L') return false;
            int start = at;
            while (at < text.Length && text[at] != ';') {
                if (".([)".IndexOf(text[at]) >= 0) return false;
                at++;
            }
            return at > start && at < text.Length && text[at++] == ';';
        }

        internal static MethodRecord ParseHeader(byte[] header, ulong address, ulong expectedPool,
                                                 Func<uint, string> symbol, string owner)
        {
            if (header == null || header.Length < HeaderSize || expectedPool < 0x10000 ||
                BitConverter.ToUInt64(header, 8) != expectedPool) return null;
            int words = BitConverter.ToInt32(header, 24);
            int codeSize = BitConverter.ToUInt16(header, 32);
            if (words < HeaderSize / 8 || words > 131072 || (long)words * 8 < HeaderSize + codeSize) return null;
            string name = symbol(BitConverter.ToUInt16(header, 34));
            string signature = symbol(BitConverter.ToUInt16(header, 36));
            if (string.IsNullOrEmpty(name) || name[0] == '#' || name.Any(c => c < 32 || ".;/[".IndexOf(c) >= 0) ||
                !Descriptor(signature)) return null;
            if (name.IndexOfAny(new[] {'<','>'}) >= 0 && name != "<init>" && name != "<clinit>") return null;
            int locals = BitConverter.ToUInt16(header, 42), parameters = BitConverter.ToUInt16(header, 44);
            if (parameters > locals) return null;
            return new MethodRecord { owner = owner, name = name, descriptor = signature,
                constMethod = Hex(address), codeSize = codeSize, methodId = BitConverter.ToUInt16(header, 38),
                maxStack = BitConverter.ToUInt16(header, 40), maxLocals = locals, parameterSlots = parameters };
        }

        static string Hex(ulong value) { return "0x" + value.ToString("X", CultureInfo.InvariantCulture); }
        static string Symbol(Memory memory, MethodTarget target, uint index)
        {
            string value;
            if (!target.Symbols.TryGetValue(index, out value)) {
                value = Schema.Symbol(memory, target.Pool, index);
                target.Symbols[index] = value;
            }
            return value;
        }

        static MethodRecord Candidate(Memory memory, MethodTarget target, ulong address)
        {
            try {
                if (address < 0x10000 || (address & 7) != 0) return null;
                return ParseHeader(memory.Read(address, HeaderSize), address, target.Pool,
                    index => Symbol(memory, target, index), target.Name);
            } catch { return null; }
        }

        static void FindTables(Memory memory, MethodTarget target)
        {
            for (ulong slot = 0x100; slot <= 0x400; slot += 8) {
                try {
                    ulong array = memory.U64(target.Klass + slot);
                    int count = memory.I32(array);
                    if (count < 1 || count > 4096) continue;
                    int accepted = 0, nullPointers = 0;
                    byte[] entries = memory.Read(array + 8, count * 8);
                    List<KeyValuePair<ulong, MethodRecord>> methods = new List<KeyValuePair<ulong, MethodRecord>>();
                    for (int i = 0; i < count; ++i) {
                        ulong method = BitConverter.ToUInt64(entries, i * 8);
                        if (method == 0) { nullPointers++; continue; }
                        try {
                            ulong cm = memory.U64(method + 8);
                            MethodRecord record = Candidate(memory, target, cm);
                            if (record == null) continue;
                            record.method = Hex(method); record.discovery = "validated-method-table";
                            methods.Add(new KeyValuePair<ulong, MethodRecord>(cm, record)); accepted++;
                        } catch { }
                    }
                    target.Arrays.Add(new { klassSlot = Hex(slot), address = Hex(array), count, accepted, nullPointers });
                    // A whole table must validate; a single coincidental pointer is insufficient.
                    if (accepted != count) continue;
                    foreach (var entry in methods) target.Methods[entry.Key] = entry.Value;
                } catch { }
            }
        }

        static void WriteTarget(Memory memory, MethodTarget target, string directory, JavaScriptSerializer json)
        {
            string path = Path.Combine(directory, target.Name.Replace('/', '_'));
            Directory.CreateDirectory(path);
            int saved = 0;
            List<object> candidateFiles = new List<object>();
            foreach (var candidate in target.CandidateImages.OrderBy(x => x.Key)) {
                string file = "candidate-" + candidate.Key.ToString("X") + ".bin";
                File.WriteAllBytes(Path.Combine(path, file), candidate.Value);
                candidateFiles.Add(new { address = Hex(candidate.Key), file, bytes = candidate.Value.Length,
                    validated = false, note = "Diagnostic snapshot only; not a confirmed method or hook." });
            }
            foreach (var entry in target.Methods.OrderBy(x => x.Key)) {
                MethodRecord method = entry.Value;
                try {
                    byte[] before = memory.Read(entry.Key, HeaderSize);
                    MethodRecord verified = ParseHeader(before, entry.Key, target.Pool,
                        index => Symbol(memory, target, index), target.Name);
                    if (verified == null || verified.name != method.name || verified.descriptor != method.descriptor ||
                        verified.codeSize != method.codeSize) throw new IOException("method changed during capture");
                    byte[] code = method.codeSize == 0 ? new byte[0] : memory.Read(entry.Key + HeaderSize, method.codeSize);
                    byte[] after = memory.Read(entry.Key, HeaderSize);
                    if (method.codeSize != 0 && !code.SequenceEqual(memory.Read(entry.Key + HeaderSize, method.codeSize)))
                        throw new IOException("runtime bytecode changed during capture");
                    if (!before.SequenceEqual(after)) throw new IOException("method header changed during capture");
                    // Preserve the full header for independent verification of this custom JVM layout.
                    string stem = method.methodId.ToString("D4") + "-" + entry.Key.ToString("X");
                    File.WriteAllBytes(Path.Combine(path, stem + ".const-header"), before);
                    File.WriteAllBytes(Path.Combine(path, stem + ".code"), code);
                    method.codeFile = stem + ".code";
                    using (var sha = System.Security.Cryptography.SHA256.Create())
                        method.sha256 = BitConverter.ToString(sha.ComputeHash(code)).Replace("-", "").ToLowerInvariant();
                    saved++;
                    Console.WriteLine("  " + method.name + method.descriptor + " bytes=" + method.codeSize + " " + method.discovery);
                } catch (Exception error) { Console.Error.WriteLine("  rejected " + method.name + ": " + error.Message); }
            }
            int poolCount = memory.I32(target.Pool + 60);
            if (poolCount < 1 || poolCount > 65535) throw new InvalidDataException("invalid constant-pool length");
            // Export raw tagged slots and resolvable UTF8 symbols, without treating quickened
            // instruction operands as classfile constant-pool indices.
            byte[] slots = memory.Read(target.Pool + 72, poolCount * 8);
            File.WriteAllBytes(Path.Combine(path, "constant-pool.slots"), slots);
            ulong tagsArray = memory.U64(target.Pool + 8);
            if (memory.I32(tagsArray) != poolCount) throw new InvalidDataException("constant-pool tag length mismatch");
            if (memory.U64(target.Klass + Metadata.PoolOffset) != target.Pool || Schema.ClassName(memory, target.Klass) != target.Name)
                throw new InvalidDataException("class identity changed during capture");
            byte[] tags = memory.Read(tagsArray + 4, poolCount);
            File.WriteAllBytes(Path.Combine(path, "constant-pool.tags"), tags);
            // Determine the UTF8 tag from this class's independently verified name.
            // The inspected JVM numbers its tags differently from upstream HotSpot.
            ushort thisIndex = BitConverter.ToUInt16(memory.Read(target.Klass + Metadata.NameIndexOffset, 2), 0);
            if (thisIndex >= poolCount) throw new InvalidDataException("class-name index outside pool");
            uint nameIndex = (uint)((BitConverter.ToUInt64(slots, thisIndex * 8) >> 16) & 65535);
            if (nameIndex == 0 || nameIndex >= poolCount || Symbol(memory, target, nameIndex) != target.Name)
                throw new InvalidDataException("cannot validate UTF8 tag against class identity");
            byte utf8Tag = tags[nameIndex];
            Dictionary<string, string> symbols = new Dictionary<string, string>();
            for (uint i = 1; i < poolCount; ++i) if (tags[i] == utf8Tag) symbols[i.ToString()] = Symbol(memory, target, i);
            File.WriteAllText(Path.Combine(path, "symbols.json"), json.Serialize(symbols), new UTF8Encoding(false));
            File.WriteAllText(Path.Combine(path, "methods.json"), json.Serialize(new {
                owner = target.Name, klass = Hex(target.Klass), constantPool = Hex(target.Pool),
                constMethodHeaderSize = HeaderSize, utf8Tag = utf8Tag, methodsSaved = saved,
                methods = target.Methods.Values.ToArray(), candidateArrays = target.Arrays.ToArray(),
                nativeMethods = target.NativeMethods.Values.ToArray(),
                poolReferences = target.PoolReferences, rejectedPoolReferences = target.RejectedReferences.ToArray(),
                candidateSnapshots = candidateFiles.ToArray(),
                status = saved == 0 ? (target.NativeMethods.Count>0 ? "native-metadata-captured" : "no-validated-methods") : "captured",
                note = "Raw HotSpot bytecodes may contain rewritten opcodes and cache indices; not a classfile."
            }), new UTF8Encoding(false));
        }

        internal static bool Capture(Memory memory, Dictionary<string, ulong> classes, IEnumerable<string> names,
                                      string outputDirectory, int timeoutSeconds)
        {
            Directory.CreateDirectory(outputDirectory);
            JavaScriptSerializer json = new JavaScriptSerializer { MaxJsonLength = int.MaxValue };
            List<MethodTarget> targets = new List<MethodTarget>();
            bool missing = false;
            foreach (string name in names.Distinct()) {
                ulong klass;
                if (!classes.TryGetValue(name, out klass)) { Console.Error.WriteLine("Class not loaded: " + name); missing = true; continue; }
                var target = new MethodTarget { Name = name, Klass = klass, Pool = memory.U64(klass + Metadata.PoolOffset) };
                FindTables(memory, target); targets.Add(target);
            }
            if (targets.Count == 0) return false;
            // Search surviving ConstMethods by their verified owning constant pool when a
            // standard method-table pointer is absent. This reads memory and never patches it.
            var byPool = targets.ToDictionary(x => x.Pool);
            Stopwatch timer = Stopwatch.StartNew();
            ulong scanned = 0; int unreadable = 0; bool timedOut = false;
            foreach (var region in memory.Regions()) {
                for (ulong offset = 0; offset < region.regionSize; offset += 4 * 1024 * 1024) {
                    if (timer.Elapsed.TotalSeconds > timeoutSeconds) { timedOut = true; break; }
                    int size = (int)Math.Min(4UL * 1024 * 1024, region.regionSize - offset);
                    byte[] bytes;
                    try { bytes = memory.Read(region.baseAddress + offset, size); }
                    catch { unreadable++; continue; }
                    scanned += (ulong)size;
                    for (int i = 0; i + 8 <= bytes.Length; i += 8) {
                        ulong pool = BitConverter.ToUInt64(bytes, i);
                        MethodTarget target;
                        if (!byPool.TryGetValue(pool, out target)) continue;
                        target.PoolReferences++;
                        ulong location = region.baseAddress + offset + (ulong)i;
                        CaptureNativeMethod(memory, target, location);
                        if (location < 8) continue;
                        ulong cm = location - 8;
                        if (target.Methods.ContainsKey(cm)) continue;
                        MethodRecord record = Candidate(memory, target, cm);
                        if (record != null) { record.discovery = "validated-constmethod-pool-reference"; target.Methods[cm] = record; }
                        else if (target.RejectedReferences.Count < 32) {
                            try {
                                byte[] image = memory.Read(cm, 512);
                                target.CandidateImages[cm] = image;
                                target.RejectedReferences.Add(new { address = Hex(cm), headerHex = BitConverter.ToString(image, 0, 80).Replace("-", "") });
                            } catch { }
                        }
                    }
                }
                if (timedOut) break;
            }
            foreach (var target in targets) {
                Console.WriteLine(target.Name + ": validated candidates=" + target.Methods.Count);
                WriteTarget(memory, target, outputDirectory, json);
            }
            bool allCaptured = !missing && targets.All(x => x.Methods.Values.Any(m => m.codeFile != null) || x.NativeMethods.Count>0);
            File.WriteAllText(Path.Combine(outputDirectory, "capture.json"), json.Serialize(new {
                capturedUtc = DateTime.UtcNow.ToString("o"), scanSeconds = timer.Elapsed.TotalSeconds,
                scannedBytes = scanned, unreadableChunks = unreadable, timedOut, allRequestedClassesCaptured = allCaptured,
                targets = targets.Select(x => new { name = x.Name, candidates = x.Methods.Count,
                    methodsSaved = x.Methods.Values.Count(m => m.codeFile != null), nativeMethodsSaved=x.NativeMethods.Count }).ToArray()
            }), new UTF8Encoding(false));
            return allCaptured;
        }

        internal static int SelfTest()
        {
            Action<bool, string> require = (ok, message) => { if (!ok) throw new InvalidDataException(message); };
            require(Descriptor("(JFDLjava/lang/String;[[I)V"), "valid descriptor rejected");
            foreach (string bad in new[] { "", "I", "(V)V", "()[V", "(Ljava/lang/String)V", "()Vx", "([)V" })
                require(!Descriptor(bad), "invalid descriptor accepted: " + bad);
            byte[] h = new byte[HeaderSize];
            Array.Copy(BitConverter.GetBytes(0x12340000UL), 0, h, 8, 8);
            Array.Copy(BitConverter.GetBytes(7), 0, h, 24, 4);
            Array.Copy(BitConverter.GetBytes((ushort)3), 0, h, 32, 2);
            h[34] = 1; h[36] = 2; h[40] = 2; h[42] = 3; h[44] = 1;
            Func<uint, string> symbols = i => i == 1 ? "serialize" : i == 2 ? "(I)V" : "#bad";
            require(ParseHeader(h, 0x20000, 0x12340000, symbols, "test/Owner") != null, "valid header rejected");
            require(ParseHeader(h, 0x20000, 0x12340008, symbols, "test/Owner") == null, "foreign pool accepted");
            h[44] = 4;
            require(ParseHeader(h, 0x20000, 0x12340000, symbols, "test/Owner") == null, "invalid parameter count accepted");
            h[44] = 1; h[24] = 6;
            require(ParseHeader(h, 0x20000, 0x12340000, symbols, "test/Owner") == null, "undersized method accepted");
            Console.WriteLine("PASS: method descriptors, ConstMethod validation, owning pool, size and parameter guards");
            return 0;
        }
    }
}
