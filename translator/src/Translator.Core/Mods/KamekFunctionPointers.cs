using Translator.Core.Disassembly;
using Translator.Core.Parsing.Kamek;

namespace Translator.Core.Mods;

/// <summary>
/// The functions of a Kamek module that something reaches through a pointer. A call through a pointer
/// to a function that was not translated ends the game, and the scans of <see cref="ModFunctionDiscovery"/>
/// only recognize a function by how its first instructions look. No guess is needed here: whatever can be
/// reached through a pointer has a relocation command that holds its address, in the module's own data
/// (function tables), in the game's, or in the code that builds the address.
/// </summary>
public static class KamekFunctionPointers
{
    /// <summary>How far before a switch's <c>bctr</c> its table's address and bounds check are looked for, in instructions.</summary>
    private const int SwitchLookBack = 24;

    /// <summary>Offsets into the module's code, in ascending order.</summary>
    public static IReadOnlyList<uint> Find(KamekChunk chunk)
    {
        ArgumentNullException.ThrowIfNull(chunk);

        // Kamek puts the instructions first; the list of static constructors begins right behind them.
        var codeEnd = chunk.CtorStart;
        var inData = new Dictionary<uint, uint>();
        var byCode = new Dictionary<uint, uint>();
        var functions = new SortedSet<uint>();
        foreach (var command in chunk.Commands)
        {
            // Everything from 0x80000000 on is an address in the game.
            if (command.Arguments.Count == 0 || command.Arguments[0] >= 0x80000000u)
            {
                continue;
            }

            var target = command.Arguments[0];
            switch (command.Id)
            {
                case KamekCommandId.Addr32 or KamekCommandId.CondWritePointer when target < codeEnd:
                    if (command.AddressIsAbsolute)
                    {
                        functions.Add(target);
                    }
                    else
                    {
                        inData[command.Address] = target;
                    }
                    break;
                case KamekCommandId.Addr16Lo when command.AddressIsRelative:
                    byCode[command.Address & ~3u] = target;
                    break;
            }
        }

        // The jump table of a switch holds places inside a function, not functions.
        var switchEntries = FindSwitchEntries(chunk.CodeBlob, codeEnd, inData, byCode);
        functions.UnionWith(inData.Where(pointer => !switchEntries.Contains(pointer.Key)).Select(pointer => pointer.Value));
        functions.UnionWith(byCode.Values.Where(target => target < codeEnd));
        return functions.Where(target => (target & 3u) == 0).ToArray();
    }

    /// <summary>
    /// Where the entries of the jump tables lie: a table's address, and its bounds check, come shortly before
    /// the <c>bctr</c>.
    /// </summary>
    private static HashSet<uint> FindSwitchEntries(
        byte[] code,
        uint codeEnd,
        IReadOnlyDictionary<uint, uint> inData,
        IReadOnlyDictionary<uint, uint> byCode)
    {
        var switchEntries = new HashSet<uint>();
        for (var jump = 0u; jump + 4 <= codeEnd; jump += 4)
        {
            if (!PpcControlFlow.IsBctr(PpcWordFields.ReadBigEndianWord(code, (int)jump)))
            {
                continue;
            }

            uint? table = null;
            uint? count = null;
            for (var i = 1u; i <= SwitchLookBack && i * 4 <= jump && (table is null || count is null); i++)
            {
                var place = jump - i * 4;
                var word = PpcWordFields.ReadBigEndianWord(code, (int)place);
                if (PpcControlFlow.IsReturn(word) || PpcControlFlow.IsBctr(word))
                {
                    break;
                }
                if (table is null && byCode.TryGetValue(place, out var target) && target >= codeEnd && inData.ContainsKey(target))
                {
                    table = target;
                }
                var fields = new PpcWordFields(word);
                if (count is null && fields.PrimaryOpcode == 10) // cmplwi: the highest case
                {
                    count = fields.UnsignedImmediate16 + 1;
                }
            }

            if (table is not { } start)
            {
                continue;
            }
            for (var i = 0u; (count is null || i < count) && inData.ContainsKey(start + i * 4); i++)
            {
                switchEntries.Add(start + i * 4);
            }
        }
        return switchEntries;
    }
}
