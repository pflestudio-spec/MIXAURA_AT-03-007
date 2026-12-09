#pragma once

#include <cstddef>
#include <cstdint>

namespace faaze
{
bool verifyEd25519 (const uint8_t* message,
                   size_t messageSize,
                   const uint8_t* signature,
                   size_t signatureSize,
                   const uint8_t* publicKey,
                   size_t publicKeySize) noexcept;
}
