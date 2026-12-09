#pragma once

#include <juce_core/juce_core.h>

namespace faaze
{
struct Lease
{
    juce::String licenseId;
    juce::String product;
    juce::String tier;
    juce::String device;
    int64_t issuedAt = 0;
    int64_t expiresAt = 0;
    int64_t trialEndsAt = 0;
};

struct LeaseCheck
{
    bool valid = false;
    juce::String errorCode;
    juce::String message;
    Lease lease;
};

const juce::String& productCode();
const juce::String& storeSlug();
const juce::String& signingPublicKey();
LeaseCheck validateLease (const juce::String& token,
                          const juce::String& expectedDevice,
                          int64_t nowSeconds);
}
