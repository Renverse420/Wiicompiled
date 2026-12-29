using Translator.Core.Mods.Mkwii;
using Translator.Core.Parsing.Kamek;

namespace Translator.Tests;

public class RetroWfcBootstrapSuppressorTests
{
    [Fact]
    public void SuppressRemovesOnlyConfiguredLegacyBootstrapBranch()
    {
        var bootstrap = Command(KamekCommandId.Branch, 0x800ED6E8u, 0x0003437Cu);
        var other = Command(KamekCommandId.Write32, 0x800EE3A0u, 0x2C030000u);
        var chunk = Chunk([bootstrap, other]);

        var result = RetroWfcBootstrapSuppressor.Suppress(chunk, 0x800ED6E8u);

        Assert.Equal([other], result.Commands);
        Assert.Equal(2, chunk.Commands.Count);
    }

    [Fact]
    public void SuppressRejectsStaleOrIncorrectProfileAddress()
    {
        var chunk = Chunk([Command(KamekCommandId.Branch, 0x800ED6E8u, 0x0003437Cu)]);

        var error = Assert.Throws<InvalidDataException>(
            () => RetroWfcBootstrapSuppressor.Suppress(chunk, 0x800ED6ECu));

        Assert.Contains("0x800ED6EC", error.Message, StringComparison.Ordinal);
    }

    // The hook has to go without a payload, too: it downloads code, which a translated game cannot run.
    [Theory]
    [InlineData("0x80004000", true)]
    [InlineData("0x80004004", false)] // the mod does not hook this place
    [InlineData(null, false)]
    public void TranslateModLeavesTheHookOutWithoutAPayload(string? hook, bool isLeftOut)
    {
        using var workspace = StepProvenanceWorkspace.Create(prepare: false);
        var codePul = Path.Combine(workspace.Root, "Code.pul");
        var code = File.ReadAllBytes(codePul);
        Assert.Equal((byte)KamekCommandId.BranchLink, code[^12]);
        code[^12] = (byte)KamekCommandId.Branch;
        File.WriteAllBytes(codePul, code);
        if (hook is not null)
            File.AppendAllText(workspace.Project, $"\n    retro_wfc_legacy_bootstrap_hook: {hook}\n");

        workspace.RunChecked(workspace.TranslateBaseArguments());
        var run = workspace.RunChecked(workspace.StepArguments(StepProvenanceWorkspace.TranslateMod, gated: false));

        Assert.Equal(isLeftOut, run.Output.Contains("bootstrap hook at 0x80004000; no payload is built in", StringComparison.Ordinal));
        var patches = File.ReadAllText(Path.Combine(workspace.ModOutput, "cpp", "mod_data_patches.cpp"));
        Assert.Equal(!isLeftOut, patches.Contains("EncodeStaticPpcBranch(0x80004000u", StringComparison.Ordinal));
    }

    private static KamekCommand Command(KamekCommandId id, uint address, uint argument) =>
        new(0, 0, id, true, address, [argument]);

    private static KamekChunk Chunk(IReadOnlyList<KamekCommand> commands) =>
        new(0, 0, 0, 4, 0, 0, 4, [0, 0, 0, 0], commands);
}
