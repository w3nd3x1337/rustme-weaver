// Снятие карты "имя иконки -> страница атласа и UV" из памяти игры (из EspClient.cs).
// Запускается один раз при каждом старте, результат пишется в icons.txt.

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
                            if (BitConverter.ToUInt32(data, i + 8) != tag) continue;
                            ulong node = region.baseAddress + offset + (ulong)i;
                            try {
                                ulong key = memory.Oop(node + 0x10), holder = memory.Oop(node + 0x14);
                                if (key == 0 || holder == 0 || klass(key) != locationKlass || klass(holder) != holderKlass) continue;
                                ulong value = memory.Oop(holder + 0xC);
                                if (value == 0 || klass(value) != spriteKlass) continue;
                                string path = Text(memory, memory.Oop(key + 0xC));
                                if (path == null || !path.StartsWith(prefix, StringComparison.Ordinal) || !path.EndsWith(".png", StringComparison.Ordinal)) continue;
                                string name = path.Substring(prefix.Length, path.Length - prefix.Length - 4);
                                if (name.Length == 0 || name.Length > 64 || !name.All(c => (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_')) continue;
                                uint atlas = memory.U32(value + 0x14);
                                if (atlas == 0 || atlas > 100000) continue;
                                float[] uv = { BitConverter.ToSingle(memory.Read(value + 0xC, 4), 0), BitConverter.ToSingle(memory.Read(value + 0x10, 4), 0), BitConverter.ToSingle(memory.Read(value + 0x18, 4), 0), BitConverter.ToSingle(memory.Read(value + 0x1C, 4), 0) };
                                if (uv.Any(v => !Projection.Finite(v) || v < 0 || v > 1)) continue;
                                // Пара по оси: первый и последний float — U, средние два — V.
                                // Такой же порядок был в прошлой сборке клиента; ячейка атласа квадратная,
                                // поэтому по размаху верную разбивку не отличить, роли полей фиксированы.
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

