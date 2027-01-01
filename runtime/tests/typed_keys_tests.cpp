#include "typed_keys.h"

#include <cstdio>
#include <string>

using KeyboardTyping::kBack;
using KeyboardTyping::kDelete;
using KeyboardTyping::kOk;
using KeyboardTyping::Mode;
using KeyboardTyping::TypedKeys;

namespace {

int g_failures = 0;

void Check(bool ok, const std::string& what) {
    if (!ok) {
        std::printf("  FAIL: %s\n", what.c_str());
        ++g_failures;
    }
}

// A page of the game that asks for the keys in every frame, and a player at the keyboard.
struct Run {
    TypedKeys keys;
    uint64_t now = 1000;
    Mode mode = Mode::Text;

    std::u16string Ask(size_t most = 15) {
        now += 17;
        keys.Wait(mode, now);
        return keys.Take(most);
    }
    bool Press(char16_t types, bool repeat = false) {
        return keys.Press(types, types, repeat, now);
    }
    bool Type(char16_t types) {
        const bool taken = Press(types);
        keys.Release(types);
        return taken;
    }
};

void TestTypesWhileAskedFor() {
    Run run;
    Check(!run.Type(u'a'), "a key was typed without a keyboard in the game");
    Check(run.Ask().empty(), "the first call gave a key from before it");
    for (const char16_t letter : std::u16string(u"Mario \u00E9")) {
        Check(run.Type(letter), "a letter stayed a button");
    }
    Check(run.Ask() == u"Mario \u00E9", "the letters did not come, or not in their order");
    Check(run.Ask().empty(), "the letters came twice");
    run.Type(kDelete);
    run.Type(kOk);
    run.Type(kBack);
    Check(run.Ask() == std::u16string{kDelete, kOk, kBack}, "delete, OK or back is missing");
    Check(run.Type(0), "a key without a letter became a button");
    Check(run.Ask().empty(), "a key without a letter was typed");
}

void TestEndsWithThePage() {
    Run run;
    run.Ask();
    run.now += 250;
    Check(run.keys.Waiting(run.now) && run.Type(u'a'), "a slow frame ended it");
    run.now += 1;
    Check(!run.keys.Waiting(run.now) && !run.Type(u'b'), "the keys did not go back to the controllers");
    Check(run.Ask().empty(), "after a pause there was a key from before it");
}

void TestHeldKeys() {
    Run run;
    Check(!run.Press(kOk), "held before the page");
    run.Ask();
    Check(!run.Press(kOk, true), "the key that opened the page was typed in it");
    Check(run.Ask().empty(), "the key that opened the page came out");
    run.keys.Release(kOk);
    Check(run.Press(kOk), "the same key did not work once it was pressed again");
    for (int i = 0; i < 5; ++i) {
        Check(run.Press(kOk, true), "a held key became a button");
    }
    Check(run.Ask() == std::u16string{kOk}, "a held OK came more than once");
    run.keys.Release(kOk);
    Check(!run.Press(kOk, true), "pressed while another window had the keys, and held since");
    run.Press(kBack);
    run.Press(kBack, true);
    Check(run.Ask() == std::u16string{kBack}, "a held back came more than once");
    run.keys.Release(kBack);
    run.Press(kDelete);
    run.Press(kDelete, true);
    run.Press(kDelete, true);
    Check(run.Ask() == std::u16string{kDelete, kDelete, kDelete}, "holding delete did not go on");
    run.now += 1000;
    run.Ask();
    Check(!run.Press(kDelete, true) && run.Ask().empty(), "delete, still held, went on in the next page");
}

void TestDigits() {
    Run run;
    run.mode = Mode::Digits;
    run.Ask();
    for (const char16_t key : std::u16string(u"1a-2 9")) {
        Check(run.Type(key), "a letter became a button while digits are typed");
    }
    run.Type(kDelete);
    run.Type(kOk);
    run.Type(kBack);
    Check(run.Ask() == std::u16string(u"129") + kDelete + kOk + kBack, "only digits and the three keys");
    run.keys.Paste(u"1234-5678-9012");
    Check(run.Ask() == u"123456789012", "a pasted code with its lines");
}

void TestAnotherKeyboardBeginsAnew() {
    Run run;
    run.mode = Mode::Digits;
    run.Ask();
    run.Type(u'7');
    run.Press(kDelete);
    run.mode = Mode::Text;
    Check(run.Ask().empty(), "a digit for the number pad came out at the keyboard");
    Check(!run.Press(kDelete, true), "a key held from the number pad went on at the keyboard");
}

void TestLittleRoom() {
    Run run;
    run.Ask();
    for (const char16_t letter : std::u16string(u"abcde")) run.Type(letter);
    Check(run.Ask(2) == u"ab" && run.Ask(0).empty() && run.Ask(2) == u"cd" && run.Ask(2) == u"e",
          "what did not fit has to come the next time");
    for (int i = 0; i < 200; ++i) run.Type(u'x');
    Check(run.Ask(1000).size() == 64, "the keys pile up");
}

void TestPaste() {
    Run run;
    run.Ask();
    run.keys.Paste(u"Bow\tser\r\nsecond line");
    Check(run.Ask() == u"Bowser", "only the first line, without what is no letter");
    run.keys.Paste(u"");
    Check(run.Ask().empty(), "an empty clipboard");
}

void TestFocusLost() {
    Run run;
    run.Ask();
    run.Press(kDelete);
    run.Ask();
    run.keys.ReleaseAll();
    Check(!run.Press(kDelete, true) && run.Ask().empty(), "a key went on after its release was missed");
}

} // namespace

int main() {
    TestTypesWhileAskedFor();
    TestEndsWithThePage();
    TestHeldKeys();
    TestDigits();
    TestAnotherKeyboardBeginsAnew();
    TestLittleRoom();
    TestPaste();
    TestFocusLost();
    if (g_failures == 0) {
        std::printf("typed keys: all passed\n");
    }
    return g_failures == 0 ? 0 : 1;
}
