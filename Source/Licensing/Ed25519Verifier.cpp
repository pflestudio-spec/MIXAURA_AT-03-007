#include "Ed25519Verifier.h"

#include <openssl/evp.h>

namespace faaze
{
bool verifyEd25519 (const uint8_t* message,
                   size_t messageSize,
                   const uint8_t* signature,
                   size_t signatureSize,
                   const uint8_t* publicKey,
                   size_t publicKeySize) noexcept
{
    if ((message == nullptr && messageSize != 0)
        || signature == nullptr || signatureSize != 64
        || publicKey == nullptr || publicKeySize != 32)
        return false;

    auto* key = EVP_PKEY_new_raw_public_key (EVP_PKEY_ED25519, nullptr, publicKey, publicKeySize);
    if (key == nullptr)
        return false;

    auto* context = EVP_MD_CTX_new();
    if (context == nullptr)
    {
        EVP_PKEY_free (key);
        return false;
    }

    const auto initialized = EVP_DigestVerifyInit (context, nullptr, nullptr, nullptr, key) == 1;
    const auto verified = initialized
        && EVP_DigestVerify (context, signature, signatureSize, message, messageSize) == 1;

    EVP_MD_CTX_free (context);
    EVP_PKEY_free (key);
    return verified;
}
}
