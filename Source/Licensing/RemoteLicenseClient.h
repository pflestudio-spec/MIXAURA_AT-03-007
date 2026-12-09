#pragma once

#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>
#include <atomic>
#include <deque>

class RemoteLicenseClient final : private juce::Thread,
                                  public juce::ChangeBroadcaster
{
public:
    RemoteLicenseClient();
    ~RemoteLicenseClient() override;

    void activate (const juce::String& licenseKey);
    void deactivate();
    void revalidateStored();

    bool isLicensed() const noexcept { return licensed.load (std::memory_order_acquire); }
    bool isBusy() const noexcept { return busy.load (std::memory_order_acquire); }
    juce::String getStatus() const;

private:
    enum class RequestKind { startup, activate, refresh, deactivate };

    struct Request
    {
        RequestKind kind = RequestKind::startup;
        juce::String key;
    };

    struct StoredLicense
    {
        juce::String lease;
        juce::String key;
        bool valid = false;
    };

    void run() override;
    void enqueue (Request request);
    void perform (Request request);
    void performActivation (const juce::String& key);
    void performRefresh();
    void performDeactivation();
    bool postJson (const juce::String& endpoint,
                   const juce::String& requestBody,
                   juce::var& response,
                   juce::String& responseCode,
                   juce::String& responseMessage);
    void setState (bool isValid, bool isWorking, const juce::String& message);

    static juce::String getDeviceId();
    static juce::File getCredentialFile();
    static bool saveLicenseSecurely (const juce::String& lease, const juce::String& key);
    static StoredLicense loadLicenseSecurely();
    static void clearStoredLicense();

    juce::WaitableEvent wakeEvent;
    juce::CriticalSection queueLock;
    std::deque<Request> requests;
    mutable juce::CriticalSection statusLock;
    juce::String statusMessage { "Aguardando ativação da licença." };
    std::atomic<bool> licensed { false };
    std::atomic<bool> busy { false };
    juce::String deviceId;
    juce::String currentLease;
    juce::String currentKey;
    int64_t leaseIssuedAt = 0;
    uint32_t nextRefreshCheckMs = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RemoteLicenseClient)
};
