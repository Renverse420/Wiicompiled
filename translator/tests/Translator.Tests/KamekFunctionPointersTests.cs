using System.Buffers.Binary;
using Translator.Core.Mods;
using Translator.Core.Parsing.Kamek;

namespace Translator.Tests;

public sealed class KamekFunctionPointersTests
{
    private const uint Blr = 0x4E800020u;
    private const uint CodeEnd = 0x24u;

    // 0x00 bl 0x08 | 0x04 blr | 0x08 b 0x04, a function that is one jump | 0x0C a function that only the code takes the
    // address of | 0x10 a switch (cmplwi r3,1; addi r4,r4,table; bctr) with its places 0x1C and 0x20 | data: 0x24 a function
    // table, 0x28 the switch's table
    private static readonly uint[] Code =
    [
        0x48000001u,
        Blr,
        0x4BFFFFFCu,
        0x38600001u,
        0x28030001u,
        0x38840000u,
        0x4E800420u,
        0x38600002u,
        Blr,
        0u,
        0u,
        0u,
    ];

    private static readonly KamekCommand[] Commands =
    [
        Relative(KamekCommandId.Addr16Ha, 0x12u, 0x28u),
        Relative(KamekCommandId.Rel24, 0x00u, 0x08u),
        Relative(KamekCommandId.Addr16Lo, 0x0Eu, 0x0Cu), // an address the code builds
        Relative(KamekCommandId.Addr16Lo, 0x16u, 0x28u), // the switch's table
        Relative(KamekCommandId.Addr32, 0x24u, 0x04u), // a function table in the module's data
        Relative(KamekCommandId.Addr32, 0x28u, 0x1Cu),
        Relative(KamekCommandId.Addr32, 0x2Cu, 0x20u),
        Absolute(KamekCommandId.Addr32, 0x808BFAF0u, 0x08u), // a function written into one of the game's tables
        Absolute(KamekCommandId.Branch, 0x80512344u, 0x08u),
        Absolute(KamekCommandId.Addr32, 0x808BFAF4u, 0x80001234u), // the game's own code
    ];

    [Fact]
    public void FindsEveryFunctionBehindAPointerAndNoPlaceOfASwitch() =>
        Assert.Equal([0x04u, 0x08u, 0x0Cu], KamekFunctionPointers.Find(Chunk(Commands)));

    [Fact]
    public void ConditionalPointersCountToo()
    {
        var command = new KamekCommand(0, 0, KamekCommandId.CondWritePointer, true, 0x808BFAF0u, [0x0Cu, 0x80001234u]);
        Assert.Equal([0x0Cu], KamekFunctionPointers.Find(Chunk([command])));
    }

    [Fact]
    public void PointersToDataAreNoFunctions()
    {
        Assert.Empty(KamekFunctionPointers.Find(Chunk([Relative(KamekCommandId.Addr32, 0x24u, 0x28u)])));
        Assert.Empty(KamekFunctionPointers.Find(Chunk([Relative(KamekCommandId.Addr16Lo, 0x0Eu, CodeEnd)])));
        Assert.Empty(KamekFunctionPointers.Find(Chunk([])));
    }

    [Fact]
    public void DiscoveryTranslatesThem()
    {
        const uint moduleBase = 0x81800000u;
        var chunk = Chunk(Commands);
        var starts = ModFunctionDiscovery.DiscoverKamekFunctions(chunk, moduleBase, chunk.CodeBlob)
            .ToDictionary(start => start.Address, start => start.Reason);

        Assert.True(starts.ContainsKey(moduleBase + 0x04u));
        Assert.Equal("function pointer", starts[moduleBase + 0x0Cu]);
        Assert.False(starts.ContainsKey(moduleBase + 0x1Cu));
    }

    private static KamekCommand Relative(KamekCommandId id, uint address, uint argument) => new(0, 0, id, false, address, [argument]);

    private static KamekCommand Absolute(KamekCommandId id, uint address, uint argument) => new(0, 0, id, true, address, [argument]);

    private static KamekChunk Chunk(IReadOnlyList<KamekCommand> commands)
    {
        var code = new byte[Code.Length * 4];
        for (var i = 0; i < Code.Length; i++)
        {
            BinaryPrimitives.WriteUInt32BigEndian(code.AsSpan(i * 4), Code[i]);
        }
        return new KamekChunk(0, 0, 0, (uint)code.Length, CodeEnd, CodeEnd, (uint)(KamekChunk.HeaderSize + code.Length), code, commands);
    }
}
