using Translator.Core.Disassembly;
using Translator.Core.Parsing.Kamek;

namespace Translator.Core.Mods;

/// <summary>
/// The stores of a mod's own code that change the game's instructions while it runs. A translated game
/// cannot follow such a change, and the runtime ends it at any write it was not told about. These few are
/// known beforehand, so it is told: the value goes to memory, as on a console, and has no other effect.
/// </summary>
public static class ModExecutableStores
{
    /// <summary>How many instructions before a store the one that sets its address is looked for.</summary>
    private const int LookBack = 32;

    /// <summary>
    /// The words of the given ranges (end exclusive) that the module's code stores to, in ascending order.
    /// Only stores to a fixed address are found: its register is set by a <c>lis</c> (and <c>addi</c>, <c>mr</c>)
    /// before it, with no other way into the code between them and nothing that could change the register.
    /// </summary>
    public static IReadOnlyList<uint> Find(KamekChunk chunk, IReadOnlyCollection<(uint Start, uint End)> executableRanges)
    {
        ArgumentNullException.ThrowIfNull(chunk);
        ArgumentNullException.ThrowIfNull(executableRanges);

        // Kamek puts the instructions first; the list of static constructors begins right behind them.
        var codeEnd = chunk.CtorStart;
        var joins = BranchTargets(chunk.CodeBlob, codeEnd);
        var found = new SortedSet<uint>();
        for (var place = 0u; place + 4 <= codeEnd; place += 4)
        {
            if (TryGetStoreAddress(chunk.CodeBlob, place, joins, out var address) &&
                executableRanges.Any(range => address >= range.Start && address < range.End))
            {
                found.Add(address & ~3u);
            }
        }
        return found.ToArray();
    }

    /// <summary>The places that a branch inside the module's code leads to (calls aside).</summary>
    private static HashSet<uint> BranchTargets(byte[] code, uint codeEnd)
    {
        var targets = new HashSet<uint>();
        for (var place = 0u; place + 4 <= codeEnd; place += 4)
        {
            var word = PpcWordFields.ReadBigEndianWord(code, (int)place);
            if (PpcControlFlow.TryDecodeRelativeBranchTarget(place, word, out var target) ||
                (word & 1u) == 0 && PpcControlFlow.TryDecodeConditionalRelativeBranchTarget(place, word, out target))
            {
                targets.Add(target);
            }
        }
        return targets;
    }

    private static bool TryGetStoreAddress(byte[] code, uint place, HashSet<uint> joins, out uint address)
    {
        address = 0;
        var store = new PpcWordFields(PpcWordFields.ReadBigEndianWord(code, (int)place));
        if (store.PrimaryOpcode is not (36 or 37 or 38 or 39 or 44 or 45)) // stw, stb, sth and their updating forms
        {
            return false;
        }
        var register = store.GprField1;
        if (register == 0)
        {
            return false;
        }

        var offset = unchecked((uint)store.SignedImmediate16);
        for (var i = 1u; i <= LookBack && i * 4 <= place && !joins.Contains(place - (i - 1) * 4); i++)
        {
            var word = PpcWordFields.ReadBigEndianWord(code, (int)(place - i * 4));
            var fields = new PpcWordFields(word);
            if (fields.PrimaryOpcode is 14 or 15 && fields.GprField0 == register)
            {
                offset += fields.PrimaryOpcode == 14
                    ? unchecked((uint)fields.SignedImmediate16)
                    : fields.UnsignedImmediate16 << 16;
                if (fields.GprField1 == 0) // li, lis
                {
                    address = offset;
                    return true;
                }
                register = fields.GprField1;
            }
            else if (IsCopy(word) && fields.GprField1 == register) // mr
            {
                register = fields.GprField0;
            }
            else if (MayLoseRegister(word, register))
            {
                return false;
            }
        }
        return false;
    }

    /// <summary>Whether the register may be another one behind this word, or the next word does not follow it.</summary>
    private static bool MayLoseRegister(uint word, int register)
    {
        var fields = new PpcWordFields(word);
        return fields.PrimaryOpcode switch
        {
            // A branch, or a call, which may use the volatile registers for something else.
            16 => (word & 1u) != 0 && register is 0 or (>= 3 and <= 12),
            18 => (word & 1u) == 0 || register is 0 or (>= 3 and <= 12),
            // Through LR or CTR, a system call or trap, or no instruction that is known to leave registers alone.
            < 7 or 9 or 17 or 19 or 22 or 30 or 58 or 62 => true,
            31 when WritesOnlyRa(word) => fields.GprField1 == register,
            _ => PpcRegisterEffects.MayWriteGpr(word, register),
        };
    }

    private static uint ExtendedOpcode(uint word) => word >> 1 & 0x3FFu;

    /// <summary><c>mr</c>: an <c>or</c> of a register with itself.</summary>
    private static bool IsCopy(uint word) =>
        word >> 26 == 31 && ExtendedOpcode(word) == 444 && (word >> 21 & 31u) == (word >> 11 & 31u);

    /// <summary>
    /// The logical, shift and extend instructions with the primary opcode 31, which <c>mr</c> is one of: they
    /// write RA and read the register that others write. Without telling them apart, a copy of the address
    /// (<c>mr r3,r26</c>, for a call) would look like a new value in r26.
    /// </summary>
    private static bool WritesOnlyRa(uint word) => ExtendedOpcode(word) is
        24 or 26 or 28 or 60 or 124 or 284 or 316 or 412 or 444 or 476 or 536 or 792 or 824 or 922 or 954;
}
