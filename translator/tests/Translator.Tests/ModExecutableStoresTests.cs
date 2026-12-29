using System.Buffers.Binary;
using Translator.Core.Mods;
using Translator.Core.Parsing.Kamek;

namespace Translator.Tests;

public sealed class ModExecutableStoresTests
{
    private const uint Blr = 0x4E800020u;
    private static readonly (uint, uint)[] GameText = [(0x800072C0u, 0x80244DE0u)];

    [Fact]
    public void FindsStoresToFixedAddressesInTheGamesInstructions()
    {
        uint[] code =
        [
            0x3C608017u, // lis r3,0x8017
            0x8003FBA0u, // lwz r0,-0x460(r3)
            0x7C00F840u, // cmplw r0,r31
            0x41820008u, // beq +8
            0x93E3FBA0u, // stw r31,-0x460(r3): 8016FBA0
            0x3C80801Au, // lis r4,0x801A
            0x388486F4u, // addi r4,r4,-0x790C
            0x94A4FFBCu, // stwu r5,-0x44(r4): 801986B0
            0x3CC08000u, // lis r6,0x8000
            0x90065EFCu, // stw r0,0x5EFC(r6): not in the game's instructions
            Blr,
        ];
        Assert.Equal([0x8016FBA0u, 0x801986B0u], ModExecutableStores.Find(Chunk(code), GameText));
        Assert.Empty(ModExecutableStores.Find(Chunk(code), [(0x80300000u, 0x80400000u)]));
    }

    [Fact]
    public void ReportsTheWordOfASmallerStore()
    {
        uint[] code =
        [
            0x3C608017u, // lis r3,0x8017
            0x9803FBA3u, // stb r0,-0x45D(r3): 8016FBA3
            Blr,
        ];
        Assert.Equal([0x8016FBA0u], ModExecutableStores.Find(Chunk(code), GameText));
    }

    [Theory]
    [InlineData(0x48000001u)] // bl: r3 may be anything behind it
    [InlineData(0x80630000u)] // lwz r3,0(r3)
    [InlineData(0x7C632214u)] // add r3,r3,r4
    [InlineData(Blr)]
    public void StopsWhereTheAddressMayBeAnotherOne(uint between) =>
        Assert.Empty(ModExecutableStores.Find(Chunk([0x3C608017u, between, 0x93E3FBA0u, Blr]), GameText));

    [Fact]
    public void StopsWhereAnotherWayLeadsIntoTheCode() =>
        Assert.Empty(ModExecutableStores.Find(Chunk(
        [
            0x3C608017u, // lis r3,0x8017
            0x93E3FBA0u, // stw r31,-0x460(r3): also reached from below, with another r3
            0x4182FFFCu, // beq -4
            Blr,
        ]), GameText));

    [Fact]
    public void ACallKeepsTheSavedRegisters() =>
        Assert.Equal([0x8016FBA0u], ModExecutableStores.Find(Chunk(
        [
            0x3FC08017u, // lis r30,0x8017
            0x48000001u, // bl
            0x907EFBA0u, // stw r3,-0x460(r30)
            Blr,
        ]), GameText));

    [Fact]
    public void ACopyOfTheAddressIsNoNewAddress() =>
        Assert.Equal([0x8016FBA0u, 0x8016FBA4u], ModExecutableStores.Find(Chunk(
        [
            0x3FC08017u, // lis r30,0x8017
            0x7FC3F378u, // mr r3,r30
            0x93FEFBA0u, // stw r31,-0x460(r30)
            0x93E3FBA4u, // stw r31,-0x45C(r3)
            0x7C7E1B78u, // mr r30,r3: from here on r30 is what r3 is
            Blr,
        ]), GameText));

    [Theory]
    [InlineData(0x7C832378u)] // mr r3,r4
    [InlineData(0x7C632378u)] // or r3,r3,r4
    [InlineData(0x5463003Eu)] // rlwinm r3,r3,0,0,31
    public void ARegisterThatGetsAnotherValueIsNotFollowed(uint between) =>
        Assert.Empty(ModExecutableStores.Find(Chunk([0x3C608017u, between, 0x93E3FBA0u, Blr]), GameText));

    private static KamekChunk Chunk(uint[] words)
    {
        var code = new byte[words.Length * 4];
        for (var i = 0; i < words.Length; i++)
        {
            BinaryPrimitives.WriteUInt32BigEndian(code.AsSpan(i * 4), words[i]);
        }
        return new KamekChunk(0, 0, 0, (uint)code.Length, (uint)code.Length, (uint)code.Length,
            (uint)(KamekChunk.HeaderSize + code.Length), code, []);
    }
}
