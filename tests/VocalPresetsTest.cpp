#include "../Source/VocalPresets.h"
#include <cmath>
#include <cstdio>
#include <string>

int main()
{
    int failures = 0;
    const auto check = [&] (bool ok, const char* label)
    {
        std::printf ("[%s] %s\n", ok ? "PASS" : "FAIL", label);
        if (! ok) ++failures;
    };

    check (mixaura::vocalPresets.size() >= 18, "Factory preset catalog contains the expected number of presets");
    bool allNamesPresent = true;
    bool allDescriptionsPresent = true;
    bool allValuesInRange = true;
    for (const auto& p : mixaura::vocalPresets)
    {
        allNamesPresent = allNamesPresent && p.name != nullptr && p.name[0] != '\0';
        allDescriptionsPresent = allDescriptionsPresent && p.styleDescription != nullptr && p.styleDescription[0] != '\0';
        const bool valid = p.speedMs >= 0.0f && p.speedMs <= 400.0f
            && p.transitionMs >= 0.0f && p.transitionMs <= 500.0f
            && p.toleranceCents >= 0.0f && p.toleranceCents <= 50.0f
            && p.toleranceMs >= 0.0f && p.toleranceMs <= 300.0f
            && p.amount >= 0.0f && p.amount <= 1.0f
            && p.humanize >= 0.0f && p.humanize <= 1.0f
            && p.vibratoDepth >= 0.0f && p.vibratoDepth <= 2.0f
            && p.flexTune >= 0.0f && p.flexTune <= 1.0f
            && p.mix >= 0.0f && p.mix <= 1.0f
            && p.formantShiftSemitones >= -6.0f && p.formantShiftSemitones <= 6.0f
            && (p.formantMode == 0 || p.formantMode == 1);
        allValuesInRange = allValuesInRange && valid;
    }
    check (allNamesPresent, "Every preset has a display name");
    check (allDescriptionsPresent, "Every preset documents its broad production approach");
    check (allValuesInRange, "All preset values remain inside the plugin parameter ranges");

    const auto hasName = [] (const char* fragment)
    {
        for (const auto& p : mixaura::vocalPresets)
            if (std::string (p.name).find (fragment) != std::string::npos) return true;
        return false;
    };
    check (hasName ("Matuê"), "Matuê reference preset is present");
    check (hasName ("Teto"), "Teto reference preset is present");
    check (hasName ("Will"), "Will reference preset is present");
    check (hasName ("MC PH"), "MC PH reference preset is present");
    check (hasName ("MC Livinho"), "MC Livinho reference preset is present");
    check (hasName ("Veigh") && hasName ("WIU") && hasName ("KayBlack"), "Additional trap/R&B references are present");
    check (hasName ("L7nnon") && hasName ("MC Cabelinho") && hasName ("Orochi") && hasName ("Sidoka"), "Additional rap/funk references are present");

    std::printf ("\n%d preset validation failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
