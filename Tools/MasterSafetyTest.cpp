// am_master_tests: checks that Alpha Monster Master never stays silent after a NaN / Inf.
// Without the self-healing guard one bad sample froze the EQ / glue / width / limiter
// states and the plug-in had to be removed from the track and inserted again.
#include "MasterProcessor.h"
#include "AlphaSafetyTest.h"
#include <iostream>

static int failures = 0;
#define CHECK(cond, msg) do { if (! (cond)) { ++failures; std::cout << "  FAIL: " << msg << "\n"; } \
                              else std::cout << "  ok:   " << msg << "\n"; } while (0)

int main()
{
    juce::ScopedJuceInitialiser_GUI juceInit;

    std::cout << "== Recovery from NaN / Inf (the plug-in must not stay silent)\n";
    for (int block : { 64, 512 })
    {
        am::MasterProcessor ref, p;
        const auto clean = alpha_safety_test::runCleanReference (ref, 48000, block, 2);
        const auto r = alpha_safety_test::runPoisonTest (p, 48000, block, 2);
        CHECK (r.finite, "output stays finite after a NaN/Inf input block (block " << block << ")");
        CHECK (alpha_safety_test::backToNormal (r, clean), "level back to normal after a NaN/Inf input block (block "
               << block << ", after " << r.peakAfter << ", clean run " << clean.peakAfter << ")");
    }
    {
        am::MasterProcessor ref, p;
        const auto clean = alpha_safety_test::runCleanReference (ref, 48000, 256, 2);
        const auto r = alpha_safety_test::runPoisonTest (p, 48000, 256, 2, nullptr, [&p] { p.debugPoisonDspState(); });
        CHECK (r.finite, "output stays finite with a NaN inside the compressor state");
        CHECK (alpha_safety_test::backToNormal (r, clean), "level back to normal after a NaN inside the compressor state (after "
               << r.peakAfter << ", clean run " << clean.peakAfter << ")");
    }

    std::cout << (failures == 0 ? "\nALL TESTS PASSED\n" : "\nSOME TESTS FAILED\n");
    return failures == 0 ? 0 : 1;
}
