#include "RemoteLicenseClient.h"
#include "FaazeLease.h"

#include <juce_cryptography/juce_cryptography.h>
#include <cstring>

#if defined(_WIN32)
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
 #include <wincrypt.h>
#endif

namespace
{
const juce::String kActivateEndpoint = "https://faaze.com/l/"
                                     + faaze::storeSlug() + "/v1/activate";
const juce::String kRefreshEndpoint = "https://faaze.com/l/"
                                    + faaze::storeSlug() + "/v1/refresh";
const juce::String kDeactivateEndpoint = "https://faaze.com/l/"
                                       + faaze::storeSlug() + "/v1/deactivate";
constexpr int kConnectionTimeoutMs = 12000;
constexpr int64_t kRefreshAfterSeconds = 7 * 24 * 60 * 60;
constexpr uint32_t kRefreshRetryMs = 60u * 60u * 1000u;

juce::String errorMessage (const juce::String& code)
{
    if (code == "unknown_key")       return "A chave de licença não foi reconhecida.";
    if (code == "revoked")           return "Esta licença foi revogada pelo proprietário.";
    if (code == "wrong_product")     return "Esta chave não pertence ao MIXAURA AT 2001.";
    if (code == "too_many_devices")  return "O limite de computadores desta licença foi atingido.";
    if (code == "unknown_license"
        || code == "not_activated")  return "Esta ativação não é mais válida. Ative novamente.";
    if (code == "trial_over")        return "O período de avaliação desta licença terminou.";
    if (code == "bad_lease")         return "O servidor retornou uma licença cuja assinatura não é válida.";
    if (code == "server_unavailable")
        return "Não foi possível acessar a Faaze. Verifique a conexão e tente novamente.";
    return "Não foi possível concluir a operação de licença (" + code + ").";
}

bool isDefinitiveDenial (const juce::String& code)
{
    return code == "unknown_key" || code == "revoked" || code == "wrong_product"
        || code == "too_many_devices" || code == "unknown_license"
        || code == "not_activated" || code == "trial_over" || code == "bad_lease";
}

juce::var createObject (std::initializer_list<std::pair<juce::String, juce::String>> fields)
{
    auto* object = new juce::DynamicObject();
    for (const auto& field : fields)
        object->setProperty (field.first, field.second);
    return juce::var (object);
}
}

RemoteLicenseClient::RemoteLicenseClient()
    : juce::Thread ("Faaze license worker"),
      deviceId (getDeviceId())
{
    startThread();
    revalidateStored();
}

RemoteLicenseClient::~RemoteLicenseClient()
{
    signalThreadShouldExit();
    wakeEvent.signal();
    stopThread (20000);
}

void RemoteLicenseClient::activate (const juce::String& licenseKey)
{
    // Normalize case and whitespace from copied Faaze buyer keys before activation.
    auto key = licenseKey.trim().toUpperCase();
    key = key.removeCharacters (" \t\r\n");
    if (key.isEmpty())
    {
        setState (false, false, "Informe a chave individual recebida após a compra.");
        return;
    }

    setState (false, true, "Conectando à Faaze para ativar este computador...");
    enqueue ({ RequestKind::activate, key });
}

void RemoteLicenseClient::deactivate()
{
    if (! isLicensed())
    {
        setState (false, false, "Não há uma licença ativa para desativar.");
        return;
    }

    setState (true, true, "Solicitando a desativação segura deste computador...");
    enqueue ({ RequestKind::deactivate, {} });
}

void RemoteLicenseClient::revalidateStored()
{
    setState (false, true, "Verificando a licença armazenada...");
    enqueue ({ RequestKind::startup, {} });
}

juce::String RemoteLicenseClient::getStatus() const
{
    const juce::ScopedLock lock (statusLock);
    return statusMessage;
}

void RemoteLicenseClient::enqueue (Request request)
{
    {
        const juce::ScopedLock lock (queueLock);
        requests.push_back (std::move (request));
    }
    wakeEvent.signal();
}

void RemoteLicenseClient::setState (bool isValid, bool isWorking, const juce::String& message)
{
    licensed.store (isValid, std::memory_order_release);
    busy.store (isWorking, std::memory_order_release);
    {
        const juce::ScopedLock lock (statusLock);
        statusMessage = message;
    }
    sendChangeMessage();
}

void RemoteLicenseClient::run()
{
    nextRefreshCheckMs = juce::Time::getMillisecondCounter() + 60000u;

    while (! threadShouldExit())
    {
        wakeEvent.wait (1000);
        if (threadShouldExit())
            break;

        for (;;)
        {
            Request request;
            bool hasRequest = false;
            {
                const juce::ScopedLock lock (queueLock);
                if (! requests.empty())
                {
                    request = std::move (requests.front());
                    requests.pop_front();
                    hasRequest = true;
                }
            }
            if (! hasRequest)
                break;
            perform (std::move (request));
        }

        const auto nowMs = juce::Time::getMillisecondCounter();
        if (static_cast<uint32_t> (nowMs - nextRefreshCheckMs) < 0x80000000u)
        {
            const auto nowSeconds = juce::Time::getCurrentTime().toMilliseconds() / 1000;
            if (isLicensed() && leaseIssuedAt > 0
                && nowSeconds - leaseIssuedAt >= kRefreshAfterSeconds)
            {
                enqueue ({ RequestKind::refresh, {} });
                nextRefreshCheckMs = nowMs + kRefreshRetryMs;
            }
            else
            {
                nextRefreshCheckMs = nowMs + 60000u;
            }
        }
    }
}

void RemoteLicenseClient::perform (Request request)
{
    switch (request.kind)
    {
        case RequestKind::startup:
        {
            auto saved = loadLicenseSecurely();
            if (! saved.valid)
            {
                currentLease.clear();
                currentKey.clear();
                leaseIssuedAt = 0;
                setState (false, false, "Insira sua chave individual Faaze para ativar este computador.");
                return;
            }

            const auto nowSeconds = juce::Time::getCurrentTime().toMilliseconds() / 1000;
            const auto checked = faaze::validateLease (saved.lease, deviceId, nowSeconds);
            if (! checked.valid)
            {
                clearStoredLicense();
                currentLease.clear();
                currentKey.clear();
                leaseIssuedAt = 0;
                setState (false, false, checked.message + " Insira sua chave para ativar novamente.");
                return;
            }

            currentLease = std::move (saved.lease);
            currentKey = std::move (saved.key);
            leaseIssuedAt = checked.lease.issuedAt;
            setState (true, false, checked.message + " Validade offline: "
                       + juce::Time (checked.lease.expiresAt * 1000).formatted ("%d/%m/%Y") + ".");

            if (nowSeconds - leaseIssuedAt >= kRefreshAfterSeconds)
            {
                setState (true, true, "Licença válida offline; tentando renovar a lease Faaze...");
                performRefresh();
            }
            return;
        }

        case RequestKind::activate:
            performActivation (request.key);
            request.key.clear();
            return;

        case RequestKind::refresh:
            performRefresh();
            return;

        case RequestKind::deactivate:
            performDeactivation();
            return;
    }
}

void RemoteLicenseClient::performActivation (const juce::String& key)
{
    if (deviceId.length() != 32 || ! deviceId.containsOnly ("0123456789abcdef"))
    {
        setState (false, false, "Não foi possível criar o identificador seguro deste computador.");
        return;
    }

    const auto body = juce::JSON::toString (createObject ({
        { "key", key }, { "product", faaze::productCode() }, { "device", deviceId }
    }));

    juce::var response;
    juce::String code, message;
    if (! postJson (kActivateEndpoint, body, response, code, message))
    {
        setState (false, false, message.isNotEmpty() ? message : errorMessage (code));
        return;
    }

    const auto lease = response.getProperty ("lease", {}).toString();
    const auto checked = faaze::validateLease (lease, deviceId,
        juce::Time::getCurrentTime().toMilliseconds() / 1000);
    if (! checked.valid)
    {
        setState (false, false, checked.message);
        return;
    }

    if (! saveLicenseSecurely (lease, key))
    {
        setState (false, false, "Ativação confirmada, mas não foi possível salvar a licença com DPAPI. Verifique seu perfil do Windows e tente novamente.");
        return;
    }

    currentLease = lease;
    currentKey = key;
    leaseIssuedAt = checked.lease.issuedAt;
    nextRefreshCheckMs = juce::Time::getMillisecondCounter() + 60000u;
    setState (true, false, checked.message + " Validade offline: "
               + juce::Time (checked.lease.expiresAt * 1000).formatted ("%d/%m/%Y") + ".");
}

void RemoteLicenseClient::performRefresh()
{
    if (currentLease.isEmpty() || deviceId.isEmpty())
        return;

    const auto nowSeconds = juce::Time::getCurrentTime().toMilliseconds() / 1000;
    const auto checked = faaze::validateLease (currentLease, deviceId, nowSeconds);
    if (! checked.valid)
    {
        clearStoredLicense();
        currentLease.clear();
        currentKey.clear();
        leaseIssuedAt = 0;
        setState (false, false, checked.message);
        return;
    }

    const auto body = juce::JSON::toString (createObject ({
        { "lid", checked.lease.licenseId },
        { "product", faaze::productCode() },
        { "device", deviceId }
    }));

    juce::var response;
    juce::String code, message;
    if (! postJson (kRefreshEndpoint, body, response, code, message))
    {
        if (isDefinitiveDenial (code))
        {
            clearStoredLicense();
            currentLease.clear();
            currentKey.clear();
            leaseIssuedAt = 0;
            setState (false, false, errorMessage (code));
        }
        else
        {
            nextRefreshCheckMs = juce::Time::getMillisecondCounter() + kRefreshRetryMs;
            setState (true, false, "Servidor Faaze indisponível; a licença assinada continua válida offline até "
                       + juce::Time (checked.lease.expiresAt * 1000).formatted ("%d/%m/%Y") + ".");
        }
        return;
    }

    const auto refreshedLease = response.getProperty ("lease", {}).toString();
    const auto refreshed = faaze::validateLease (refreshedLease, deviceId, nowSeconds);
    if (! refreshed.valid)
    {
        nextRefreshCheckMs = juce::Time::getMillisecondCounter() + kRefreshRetryMs;
        setState (true, false, "A Faaze respondeu com uma lease inválida; a lease assinada anterior continua válida offline até "
                   + juce::Time (checked.lease.expiresAt * 1000).formatted ("%d/%m/%Y") + ".");
        return;
    }

    if (! saveLicenseSecurely (refreshedLease, currentKey))
    {
        nextRefreshCheckMs = juce::Time::getMillisecondCounter() + kRefreshRetryMs;
        setState (true, false, "Renovação recebida, mas não foi possível atualizar o armazenamento DPAPI; a lease anterior permanece ativa.");
        return;
    }

    currentLease = refreshedLease;
    leaseIssuedAt = refreshed.lease.issuedAt;
    nextRefreshCheckMs = juce::Time::getMillisecondCounter() + 60000u;
    setState (true, false, "Licença Faaze renovada. Validade offline: "
               + juce::Time (refreshed.lease.expiresAt * 1000).formatted ("%d/%m/%Y") + ".");
}

void RemoteLicenseClient::performDeactivation()
{
    auto key = currentKey;
    if (key.isEmpty())
        key = loadLicenseSecurely().key;
    if (key.isEmpty())
    {
        setState (isLicensed(), false, "Não foi possível recuperar a chave armazenada para desativar este computador.");
        return;
    }

    const auto body = juce::JSON::toString (createObject ({
        { "key", key }, { "device", deviceId }
    }));

    juce::var response;
    juce::String code, message;
    if (! postJson (kDeactivateEndpoint, body, response, code, message)
        || ! static_cast<bool> (response.getProperty ("ok", false)))
    {
        setState (isLicensed(), false,
                  message.isNotEmpty() ? message : errorMessage (code.isNotEmpty() ? code : "deactivation_failed"));
        key.clear();
        return;
    }

    clearStoredLicense();
    currentLease.clear();
    currentKey.clear();
    leaseIssuedAt = 0;
    setState (false, false, "Este computador foi desativado. A chave pode ser ativada novamente conforme o limite da licença.");
    key.clear();
}

bool RemoteLicenseClient::postJson (const juce::String& endpoint,
                                    const juce::String& requestBody,
                                    juce::var& response,
                                    juce::String& responseCode,
                                    juce::String& responseMessage)
{
    if (deviceId.isEmpty()
        || (endpoint != kActivateEndpoint && endpoint != kRefreshEndpoint
            && endpoint != kDeactivateEndpoint))
    {
        responseCode = "configuration_error";
        responseMessage = "A configuração segura do licenciamento Faaze está incompleta.";
        return false;
    }

    juce::URL url (endpoint);
    url = url.withPOSTData (requestBody);

    int httpStatus = 0;
    const auto options = juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inPostData)
        .withConnectionTimeoutMs (kConnectionTimeoutMs)
        .withNumRedirectsToFollow (0)
        .withExtraHeaders ("Content-Type: application/json\r\nAccept: application/json\r\n")
        .withStatusCode (&httpStatus);

    auto stream = url.createInputStream (options);
    if (stream == nullptr)
    {
        responseCode = "server_unavailable";
        responseMessage = errorMessage (responseCode);
        return false;
    }

    const auto responseBody = stream->readEntireStreamAsString();
    response = juce::JSON::parse (responseBody);
    if (httpStatus < 200 || httpStatus >= 300)
    {
        const auto apiError = response.getProperty ("error", {});
        if (apiError.isObject())
        {
            responseCode = apiError.getProperty ("code", {}).toString();
            responseMessage = apiError.getProperty ("message", {}).toString();
        }
        else
        {
            responseCode = apiError.toString();
            responseMessage = response.getProperty ("message", {}).toString();
        }

        if (responseCode.isEmpty())
            responseCode = "http_" + juce::String (httpStatus);
        if (responseMessage.isEmpty())
            responseMessage = errorMessage (responseCode);
        return false;
    }

    if (! response.isObject())
    {
        responseCode = "invalid_response";
        responseMessage = "A resposta da Faaze não contém um objeto JSON válido.";
        return false;
    }

    return true;
}

juce::String RemoteLicenseClient::getDeviceId()
{
    const auto machineId = juce::SystemStats::getUniqueDeviceID().trim();
    if (machineId.isEmpty())
        return {};

    const auto input = machineId + "|" + faaze::productCode();
    const juce::SHA256 digest (input.toRawUTF8(), static_cast<size_t> (input.getNumBytesAsUTF8()));
    return digest.toHexString().substring (0, 32).toLowerCase();
}

juce::File RemoteLicenseClient::getCredentialFile()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
        .getChildFile ("Mix Aura").getChildFile ("AT 2001").getChildFile ("faaze-lease.dpapi");
}

bool RemoteLicenseClient::saveLicenseSecurely (const juce::String& lease, const juce::String& key)
{
#if defined(_WIN32)
    auto directory = getCredentialFile().getParentDirectory();
    if (! directory.createDirectory().wasOk() && ! directory.isDirectory())
        return false;

    const auto serialized = juce::JSON::toString (createObject ({
        { "lease", lease }, { "key", key }
    }));
    const auto utf8 = serialized.toRawUTF8();
    DATA_BLOB input { static_cast<DWORD> (std::strlen (utf8)),
                      reinterpret_cast<BYTE*> (const_cast<char*> (utf8)) };
    DATA_BLOB output {};
    if (! CryptProtectData (&input, L"MIXAURA AT 2001 Faaze lease", nullptr, nullptr, nullptr,
                            CRYPTPROTECT_UI_FORBIDDEN, &output))
        return false;

    const bool saved = getCredentialFile().replaceWithData (output.pbData, output.cbData);
    if (output.pbData != nullptr)
    {
        SecureZeroMemory (output.pbData, output.cbData);
        LocalFree (output.pbData);
    }
    return saved;
#else
    juce::ignoreUnused (lease, key);
    return false;
#endif
}

RemoteLicenseClient::StoredLicense RemoteLicenseClient::loadLicenseSecurely()
{
    StoredLicense result;
#if defined(_WIN32)
    juce::MemoryBlock encrypted;
    const auto file = getCredentialFile();
    if (! file.existsAsFile() || ! file.loadFileAsData (encrypted) || encrypted.getSize() == 0)
        return result;

    DATA_BLOB input { static_cast<DWORD> (encrypted.getSize()),
                      static_cast<BYTE*> (encrypted.getData()) };
    DATA_BLOB output {};
    if (! CryptUnprotectData (&input, nullptr, nullptr, nullptr, nullptr,
                              CRYPTPROTECT_UI_FORBIDDEN, &output))
        return result;

    const auto json = juce::String::fromUTF8 (reinterpret_cast<const char*> (output.pbData),
                                               static_cast<int> (output.cbData));
    if (output.pbData != nullptr)
    {
        SecureZeroMemory (output.pbData, output.cbData);
        LocalFree (output.pbData);
    }

    const auto parsed = juce::JSON::parse (json);
    if (parsed.isObject())
    {
        result.lease = parsed.getProperty ("lease", {}).toString();
        result.key = parsed.getProperty ("key", {}).toString();
        result.valid = result.lease.isNotEmpty() && result.key.isNotEmpty();
    }
#endif
    return result;
}

void RemoteLicenseClient::clearStoredLicense()
{
    const auto file = getCredentialFile();
    if (file.existsAsFile() && ! file.deleteFile())
        juce::Logger::writeToLog ("Faaze license: failed to remove invalid stored lease.");
}
