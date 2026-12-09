#include "../Source/Licensing/Ed25519Verifier.h"

#include <array>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <vector>

namespace
{
std::vector<uint8_t> fromHex (const char* text)
{
    std::vector<uint8_t> bytes;
    for (auto i = 0; text[i] != '\0'; i += 2)
    {
        char pair[] { text[i], text[i + 1], '\0' };
        bytes.push_back (static_cast<uint8_t> (std::strtoul (pair, nullptr, 16)));
    }
    return bytes;
}
}

int main()
{
    const auto publicKey = fromHex ("d75a980182b10ab7d54bfed3c964073a0ee172f3daa62325af021a68f707511a");
    const auto signature = fromHex (
        "e5564300c360ac729086e2cc806e828a"
        "84877f1eb8e5d974d873e06522490155"
        "5fb8821590a33bacc61e39701cf9b46b"
        "d25bf5f0595bbe24655141438e7a100b");

    if (! faaze::verifyEd25519 (nullptr, 0, signature.data(), signature.size(),
                               publicKey.data(), publicKey.size()))
    {
        std::cerr << "RFC 8032 Ed25519 test vector failed.\n";
        return 1;
    }

    const std::array<uint8_t, 1> alteredMessage { 0x01 };
    if (faaze::verifyEd25519 (alteredMessage.data(), alteredMessage.size(),
                             signature.data(), signature.size(),
                             publicKey.data(), publicKey.size()))
    {
        std::cerr << "Ed25519 accepted a signature for a different message.\n";
        return 1;
    }

    if (faaze::verifyEd25519 (nullptr, 0, signature.data(), signature.size() - 1,
                             publicKey.data(), publicKey.size()))
    {
        std::cerr << "Ed25519 accepted a truncated signature.\n";
        return 1;
    }

    std::cout << "Ed25519 verification tests passed.\n";
    return 0;
}
