#include "FaazeLease.h"
#include "Ed25519Verifier.h"

#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <vector>

namespace
{
constexpr char kProductCode[] = "mixauraat";
constexpr char kStoreSlug[] = "jonatan-saldanha-de-lacerda-cardoso";
constexpr char kSigningPublicKey[] = "xU1Act7l6J/b8FzAOPUyMzvPRyFZgI7tdV7MwZJx8YE=";
constexpr int64_t kMaxLeaseLifetimeSeconds = 31 * 24 * 60 * 60;
constexpr int64_t kAllowedClockSkewSeconds = 5 * 60;

bool decodeBase64Url (const juce::String& encoded, juce::MemoryBlock& decoded)
{
    if (encoded.isEmpty() || encoded.length() > 8192 || encoded.length() % 4 == 1)
        return false;

    const auto paddingStart = encoded.indexOfChar ('=');
    auto unpadded = encoded;
    if (paddingStart >= 0)
    {
        const auto padding = encoded.substring (paddingStart);
        const auto paddingLength = encoded.length() - paddingStart;
        if (paddingLength > 2 || encoded.length() % 4 != 0
            || ! padding.containsOnly ("="))
            return false;
        unpadded = encoded.substring (0, paddingStart);
        if ((4 - (unpadded.length() % 4)) % 4 != paddingLength)
            return false;
    }

    if (unpadded.length() % 4 == 1
        || ! unpadded.containsOnly ("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_"))
        return false;

    auto standard = unpadded.replaceCharacter ('-', '+').replaceCharacter ('_', '/');
    while (standard.length() % 4 != 0)
        standard += "=";

    juce::MemoryOutputStream output;
    if (! juce::Base64::convertFromBase64 (output, standard))
        return false;

    decoded = output.getMemoryBlock();
    return decoded.getSize() != 0;
}

bool decodeBase64 (const juce::String& encoded, juce::MemoryBlock& decoded)
{
    if (encoded.isEmpty() || ! encoded.containsOnly ("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/="))
        return false;

    juce::MemoryOutputStream output;
    if (! juce::Base64::convertFromBase64 (output, encoded))
        return false;

    decoded = output.getMemoryBlock();
    return decoded.getSize() == 32;
}

bool getIntegerProperty (const juce::var& object,
                         const juce::Identifier& property,
                         int64_t& result)
{
    const auto value = object.getProperty (property, {});
    if (! (value.isInt() || value.isInt64() || value.isDouble()))
        return false;

    const auto number = value.toString().getDoubleValue();
    if (! std::isfinite (number) || number < 0.0
        || number >= static_cast<double> (std::numeric_limits<int64_t>::max())
        || number - std::floor (number) > 0.0)
        return false;

    result = static_cast<int64_t> (number);
    return true;
}

faaze::LeaseCheck failure (const juce::String& code, const juce::String& message)
{
    faaze::LeaseCheck result;
    result.errorCode = code;
    result.message = message;
    return result;
}
}

namespace faaze
{
const juce::String& productCode()
{
    static const juce::String value (kProductCode);
    return value;
}

const juce::String& storeSlug()
{
    static const juce::String value (kStoreSlug);
    return value;
}

const juce::String& signingPublicKey()
{
    static const juce::String value (kSigningPublicKey);
    return value;
}

LeaseCheck validateLease (const juce::String& token,
                          const juce::String& expectedDevice,
                          int64_t nowSeconds)
{
    if (token.length() > 8192)
        return failure ("bad_lease", "A licença recebida excedeu o tamanho permitido.");

    const auto firstDot = token.indexOfChar ('.');
    const auto secondDot = token.indexOfChar ('.', firstDot + 1);
    if (firstDot != 3 || secondDot <= firstDot + 1
        || secondDot == token.length() - 1
        || token.indexOfChar ('.', secondDot + 1) >= 0
        || token.substring (0, firstDot) != "zl1")
        return failure ("bad_lease", "O formato da licença Faaze é inválido.");

    const auto encodedPayload = token.substring (firstDot + 1, secondDot);
    const auto encodedSignature = token.substring (secondDot + 1);
    juce::MemoryBlock payloadBytes, signatureBytes, publicKeyBytes;
    if (! decodeBase64Url (encodedPayload, payloadBytes)
        || ! decodeBase64Url (encodedSignature, signatureBytes)
        || ! decodeBase64 (signingPublicKey(), publicKeyBytes)
        || payloadBytes.getSize() > 4096
        || signatureBytes.getSize() != 64)
        return failure ("bad_lease", "A licença Faaze contém dados codificados inválidos.");

    const auto* payload = static_cast<const uint8_t*> (payloadBytes.getData());
    const auto* signature = static_cast<const uint8_t*> (signatureBytes.getData());
    const auto* publicKey = static_cast<const uint8_t*> (publicKeyBytes.getData());
    if (! verifyEd25519 (payload, payloadBytes.getSize(),
                         signature, signatureBytes.getSize(),
                         publicKey, publicKeyBytes.getSize()))
        return failure ("bad_lease", "A assinatura digital da licença não pôde ser verificada.");

    const auto json = juce::String::fromUTF8 (reinterpret_cast<const char*> (payload),
                                               static_cast<int> (payloadBytes.getSize()));
    const auto data = juce::JSON::parse (json);
    if (! data.isObject())
        return failure ("bad_lease", "O conteúdo assinado da licença é inválido.");

    LeaseCheck result;
    result.lease.licenseId = data.getProperty ("lid", {}).toString();
    result.lease.product = data.getProperty ("product", {}).toString();
    result.lease.tier = data.getProperty ("tier", {}).toString();
    result.lease.device = data.getProperty ("device", {}).toString();

    const auto features = data.getProperty ("features", {});
    if (result.lease.licenseId.isEmpty() || ! features.isArray()
        || ! getIntegerProperty (data, "iat", result.lease.issuedAt)
        || ! getIntegerProperty (data, "exp", result.lease.expiresAt))
        return failure ("bad_lease", "A licença assinada não contém os campos obrigatórios.");

    if (result.lease.product != productCode())
        return failure ("wrong_product", "Esta licença pertence a outro produto.");
    if (result.lease.device != expectedDevice)
        return failure ("wrong_device", "Esta licença foi ativada em outro computador.");
    if (result.lease.tier != "paid" && result.lease.tier != "trial")
        return failure ("bad_lease", "A licença contém um tipo de ativação não reconhecido.");
    if (result.lease.issuedAt > nowSeconds + kAllowedClockSkewSeconds
        || result.lease.expiresAt <= result.lease.issuedAt
        || result.lease.expiresAt - result.lease.issuedAt > kMaxLeaseLifetimeSeconds)
        return failure ("bad_lease", "As datas da licença assinada são inválidas.");
    if (result.lease.expiresAt <= nowSeconds)
        return failure ("expired", "A licença expirou. Conecte-se à internet para renovar ou reative sua chave.");

    if (result.lease.tier == "trial")
    {
        if (! getIntegerProperty (data, "trial_end", result.lease.trialEndsAt))
            return failure ("bad_lease", "O período de avaliação não está definido corretamente.");
        if (result.lease.trialEndsAt <= nowSeconds)
            return failure ("expired", "O período de avaliação desta licença terminou.");
    }

    result.valid = true;
    result.message = result.lease.tier == "trial"
        ? "Período de avaliação ativo."
        : "Licença Faaze ativa neste computador.";
    return result;
}
}
