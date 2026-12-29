// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2025-2026 LiveTrack

/**
 * @file EndpointChangeWatcher.cpp
 * @brief Windows Core Audio endpoint watcher with no-op fallback elsewhere.
 */

#include "EndpointChangeWatcher.h"
#include "../Control/Log.h"

#include <array>
#include <atomic>
#include <cwchar>
#include <utility>

#if JUCE_WINDOWS
#include <windows.h>
#include <initguid.h> // Instantiate the SDK's audio property keys in this translation unit.
#include <mmdeviceapi.h>
#include <functiondiscoverykeys_devpkey.h>
#include <propidl.h>

#include <cstdint>
#endif

namespace directpipe {
namespace {

#if JUCE_WINDOWS
template <typename T>
void releaseCom(T*& ptr) noexcept
{
    if (ptr) {
        ptr->Release();
        ptr = nullptr;
    }
}

juce::String readPropertyString(IPropertyStore* store, REFPROPERTYKEY key)
{
    if (!store)
        return {};

    PROPVARIANT value;
    PropVariantInit(&value);
    juce::String result;

    if (SUCCEEDED(store->GetValue(key, &value))) {
        if (value.vt == VT_LPWSTR && value.pwszVal)
            result = juce::String(value.pwszVal);
        else if (value.vt == VT_BSTR && value.bstrVal)
            result = juce::String(value.bstrVal);
    }

    PropVariantClear(&value);
    return result;
}

juce::String getEndpointId(IMMDevice* device)
{
    if (!device)
        return {};

    LPWSTR rawId = nullptr;
    if (FAILED(device->GetId(&rawId)) || !rawId)
        return {};

    const juce::String result(rawId);
    CoTaskMemFree(rawId);
    return result;
}

bool isCaptureEndpoint(IMMDevice* device)
{
    IMMEndpoint* endpoint = nullptr;
    if (!device
        || FAILED(device->QueryInterface(__uuidof(IMMEndpoint),
                                         reinterpret_cast<void**>(&endpoint)))
        || !endpoint) {
        return false;
    }

    EDataFlow flow = eAll;
    const auto result = endpoint->GetDataFlow(&flow);
    endpoint->Release();
    return SUCCEEDED(result) && flow == eCapture;
}

juce::String getEndpointFriendlyName(IMMDevice* device)
{
    IPropertyStore* properties = nullptr;
    if (!device
        || FAILED(device->OpenPropertyStore(STGM_READ, &properties))
        || !properties) {
        return {};
    }

    const auto result = readPropertyString(properties, PKEY_Device_FriendlyName);
    properties->Release();
    return result;
}

enum class PendingEndpointEvent : std::uint32_t {
    deviceAdded = 1u << 0,
    deviceRemoved = 1u << 1,
    deviceStateChanged = 1u << 2,
    propertyChanged = 1u << 3,
    formatChanged = 1u << 4,
    effectsChanged = 1u << 5,
};

constexpr std::uint32_t eventBit(PendingEndpointEvent event) noexcept
{
    return static_cast<std::uint32_t>(event);
}

/** Publishes one fixed-size endpoint ID through a lock-free sequence counter. */
class LockFreeEndpointId {
public:
    static constexpr std::size_t maxCharacters = 512;

    bool store(const juce::String& endpointId)
    {
        const auto* rawId = endpointId.toWideCharPointer();
        const auto length = std::wcslen(rawId);
        if (length >= maxCharacters)
            return false;

        version_.fetch_add(1, std::memory_order_seq_cst); // odd: writer active
        for (std::size_t i = 0; i < length; ++i)
            value_[i].store(rawId[i], std::memory_order_seq_cst);
        value_[length].store(L'\0', std::memory_order_seq_cst);
        length_.store(length, std::memory_order_seq_cst);
        version_.fetch_add(1, std::memory_order_seq_cst); // even: published
        return true;
    }

    bool matches(LPCWSTR endpointId) noexcept
    {
        if (!endpointId)
            return false;

        for (unsigned attempt = 0; attempt < 3; ++attempt) {
            const auto versionBefore = version_.load(std::memory_order_seq_cst);
            if ((versionBefore & 1u) != 0)
                continue;

            const auto length = length_.load(std::memory_order_seq_cst);
            bool equal = length != 0;
            for (std::size_t i = 0; equal && i < length; ++i) {
                if (endpointId[i] == L'\0'
                    || endpointId[i] != value_[i].load(std::memory_order_seq_cst)) {
                    equal = false;
                }
            }
            if (equal)
                equal = endpointId[length] == L'\0';

            const auto versionAfter = version_.load(std::memory_order_seq_cst);
            if (versionBefore == versionAfter)
                return equal;
        }

        return false;
    }

private:
    static_assert(std::atomic<wchar_t>::is_always_lock_free,
                  "endpoint callbacks require lock-free endpoint characters");
    static_assert(std::atomic<std::size_t>::is_always_lock_free,
                  "endpoint callbacks require a lock-free endpoint length");
    static_assert(std::atomic<std::uint64_t>::is_always_lock_free,
                  "endpoint callbacks require a lock-free sequence counter");

    std::array<std::atomic<wchar_t>, maxCharacters> value_{};
    std::atomic<std::size_t> length_{0};
    std::atomic<std::uint64_t> version_{0};
};

struct EndpointCallbackState {
    bool signalProperty(LPCWSTR endpointId, const PROPERTYKEY& key) noexcept
    {
        if (!accepting.load(std::memory_order_acquire) || !selectedEndpointId.matches(endpointId))
            return false;

        const auto event = key == PKEY_AudioEngine_DeviceFormat ? PendingEndpointEvent::formatChanged
                         : key == PKEY_AudioEndpoint_Disable_SysFx ? PendingEndpointEvent::effectsChanged
                         : PendingEndpointEvent::propertyChanged;
        // Keep one representative key for the next audit entry. Never block a
        // Core Audio callback. All event bits are recorded even if the slot is busy.
        if (!keyInUse.test_and_set(std::memory_order_acquire)) {
            firstPropertyKey = key;
            keyReady.store(true, std::memory_order_release);
        }
        pendingEvents.fetch_or(eventBit(event), std::memory_order_release);
        return true;
    }

    void drainPropertyKey(bool audit)
    {
        if (!keyReady.exchange(false, std::memory_order_acquire))
            return;
        const auto key = firstPropertyKey;
        keyInUse.clear(std::memory_order_release);
        if (audit && Log::isAuditMode()) {
            wchar_t guid[40]{};
            StringFromGUID2(key.fmtid, guid, 40);
            Log::audit("AUDIO", "Capture property notification: firstKey=" + juce::String(guid)
                + " pid=" + juce::String(static_cast<juce::int64>(key.pid)));
        }
    }

    bool signal(PendingEndpointEvent event, LPCWSTR endpointId, DWORD state = 0) noexcept
    {
        if (!accepting.load(std::memory_order_acquire))
            return false;

        const bool selectedEndpoint = selectedEndpointId.matches(endpointId);
        const bool topologyEvent = event == PendingEndpointEvent::deviceAdded
            || event == PendingEndpointEvent::deviceRemoved
            || event == PendingEndpointEvent::deviceStateChanged;
        if (!selectedEndpoint && !topologyEvent)
            return false;

        if (topologyEvent)
            topologyRefreshPending.store(true, std::memory_order_release);

        if (!selectedEndpoint)
            return true;

        if (event == PendingEndpointEvent::deviceStateChanged)
            latestDeviceState.store(state, std::memory_order_relaxed);

        pendingEvents.fetch_or(eventBit(event), std::memory_order_release);
        return true;
    }

    LockFreeEndpointId selectedEndpointId;
    std::atomic<bool> accepting{false};
    std::atomic<bool> topologyRefreshPending{false};
    std::atomic<std::uint32_t> pendingEvents{0};
    std::atomic<DWORD> latestDeviceState{0};
    std::atomic_flag keyInUse = ATOMIC_FLAG_INIT;
    std::atomic<bool> keyReady{false};
    PROPERTYKEY firstPropertyKey{};
};

static_assert(std::atomic<bool>::is_always_lock_free,
              "endpoint callbacks require lock-free state flags");
static_assert(std::atomic<std::uint32_t>::is_always_lock_free,
              "endpoint callbacks require lock-free event flags");
#endif

} // namespace

#if JUCE_WINDOWS

struct EndpointChangeWatcher::Impl : private juce::Timer {
    class NotificationClient final : public IMMNotificationClient {
    public:
        explicit NotificationClient(std::shared_ptr<EndpointCallbackState> state)
            : state_(std::move(state))
        {
        }

        ULONG STDMETHODCALLTYPE AddRef() override
        {
            return ++refCount_;
        }

        ULONG STDMETHODCALLTYPE Release() override
        {
            const auto refs = --refCount_;
            if (refs == 0)
                delete this;
            return refs;
        }

        HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void** object) override
        {
            if (!object)
                return E_POINTER;

            if (iid == __uuidof(IUnknown) || iid == __uuidof(IMMNotificationClient)) {
                *object = static_cast<IMMNotificationClient*>(this);
                AddRef();
                return S_OK;
            }

            *object = nullptr;
            return E_NOINTERFACE;
        }

        HRESULT STDMETHODCALLTYPE OnDefaultDeviceChanged(EDataFlow,
                                                         ERole,
                                                         LPCWSTR) override
        {
            // A role change does not mutate the explicitly selected endpoint.
            return S_OK;
        }

        HRESULT STDMETHODCALLTYPE OnDeviceAdded(LPCWSTR deviceId) override
        {
            state_->signal(PendingEndpointEvent::deviceAdded, deviceId);
            return S_OK;
        }

        HRESULT STDMETHODCALLTYPE OnDeviceRemoved(LPCWSTR deviceId) override
        {
            state_->signal(PendingEndpointEvent::deviceRemoved, deviceId);
            return S_OK;
        }

        HRESULT STDMETHODCALLTYPE OnDeviceStateChanged(LPCWSTR deviceId, DWORD newState) override
        {
            state_->signal(PendingEndpointEvent::deviceStateChanged, deviceId, newState);
            return S_OK;
        }

        HRESULT STDMETHODCALLTYPE OnPropertyValueChanged(LPCWSTR deviceId,
                                                         const PROPERTYKEY key) override
        {
            state_->signalProperty(deviceId, key);
            return S_OK;
        }

    private:
        std::atomic<ULONG> refCount_{1};
        const std::shared_ptr<EndpointCallbackState> state_;
    };

    ~Impl() override
    {
        stop();
    }

    void setInputDeviceName(const juce::String& deviceName)
    {
        const bool changed = inputDeviceName_ != deviceName;
        inputDeviceName_ = deviceName;
        if (started_)
            resolveAndPublishSelectedEndpoint(changed);
    }

    void setCallback(Callback callback, std::function<bool()> isStreamReady,
                     std::function<bool()> deferProperties)
    {
        callback_ = std::move(callback);
        isStreamReady_ = std::move(isStreamReady);
        deferProperties_ = std::move(deferProperties);
    }

    void start()
    {
        if (started_)
            return;

        const auto hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        comInitialized_ = SUCCEEDED(hr);
        comThreadId_ = GetCurrentThreadId();
        if (FAILED(hr) && hr != RPC_E_CHANGED_MODE) {
            Log::warn("AUDIO", "Windows endpoint watcher COM init failed: 0x"
                + juce::String::toHexString(static_cast<int>(static_cast<unsigned long>(hr))));
            return;
        }

        const auto createResult = CoCreateInstance(__uuidof(MMDeviceEnumerator),
                                                   nullptr,
                                                   CLSCTX_ALL,
                                                   __uuidof(IMMDeviceEnumerator),
                                                   reinterpret_cast<void**>(&enumerator_));
        if (FAILED(createResult) || !enumerator_) {
            Log::warn("AUDIO", "Windows endpoint watcher enumerator init failed: 0x"
                + juce::String::toHexString(static_cast<int>(static_cast<unsigned long>(createResult))));
            uninitializeComIfNeeded();
            return;
        }

        callbackState_ = std::make_shared<EndpointCallbackState>();
        resolveAndPublishSelectedEndpoint();

        client_ = new NotificationClient(callbackState_);
        const auto registerResult = enumerator_->RegisterEndpointNotificationCallback(client_);
        if (FAILED(registerResult)) {
            Log::warn("AUDIO", "Windows endpoint watcher registration failed: 0x"
                + juce::String::toHexString(static_cast<int>(static_cast<unsigned long>(registerResult))));
            callbackState_->accepting.store(false, std::memory_order_release);
            client_->Release();
            client_ = nullptr;
            callbackState_.reset();
            releaseCom(enumerator_);
            uninitializeComIfNeeded();
            return;
        }

        started_ = true;
        callbackState_->accepting.store(true, std::memory_order_release);
        startTimer(25);
        Log::audit("AUDIO", "Windows endpoint watcher started");
    }

    void stop()
    {
        stopTimer();
        started_ = false;

        auto state = callbackState_;
        if (state)
            state->accepting.store(false, std::memory_order_release);

        auto* enumerator = std::exchange(enumerator_, nullptr);
        auto* client = std::exchange(client_, nullptr);

        if (enumerator && client)
            enumerator->UnregisterEndpointNotificationCallback(client);
        if (client)
            client->Release();
        releaseCom(enumerator);

        callbackState_.reset();
        resolvedEndpointId_.clear();
        format_ = {};
        effects_ = {};
        uninitializeComIfNeeded();
    }

    // Read only the two properties that can require a new stream even when
    // JUCE still reports it as playing. All COM work stays on the message thread.
    juce::MemoryBlock readProperty(PendingEndpointEvent event) const
    {
        const bool format = event == PendingEndpointEvent::formatChanged;
#if defined(DIRECTPIPE_ENABLE_TEST_ACCESS)
        if (testReader_) {
            using Event = EndpointChangeWatcherTestAccess::Event;
            return testReader_(format ? Event::formatChanged : Event::effectsChanged);
        }
#endif
        if (!enumerator_ || resolvedEndpointId_.isEmpty())
            return {};
        IMMDevice* device = nullptr;
        if (FAILED(enumerator_->GetDevice(resolvedEndpointId_.toWideCharPointer(), &device)) || !device)
            return {};
        IPropertyStore* store = nullptr;
        const auto opened = device->OpenPropertyStore(STGM_READ, &store);
        device->Release();
        if (FAILED(opened) || !store)
            return {};

        PROPVARIANT value;
        PropVariantInit(&value);
        juce::MemoryBlock result;
        const auto& key = format ? PKEY_AudioEngine_DeviceFormat : PKEY_AudioEndpoint_Disable_SysFx;
        if (SUCCEEDED(store->GetValue(key, &value))) {
            if (format && value.vt == VT_BLOB && value.blob.pBlobData && value.blob.cbSize > 0)
                result.append(value.blob.pBlobData, value.blob.cbSize);
            if (!format && (value.vt == VT_UI4 || value.vt == VT_EMPTY)) {
                const DWORD disabled = value.vt == VT_UI4 ? value.ulVal : ENDPOINT_SYSFX_ENABLED;
                result.append(&disabled, sizeof(disabled));
            }
        }
        PropVariantClear(&value);
        store->Release();
        return result;
    }

    struct PropertyState {
        juce::MemoryBlock baseline;
        int attemptsRemaining = 0;
    };

    void snapshotProperties()
    {
        format_ = { readProperty(PendingEndpointEvent::formatChanged), 0 };
        effects_ = { readProperty(PendingEndpointEvent::effectsChanged), 0 };
    }

    bool propertyChanged(PendingEndpointEvent event, PropertyState& property)
    {
        if (!property.attemptsRemaining) return false;
        --property.attemptsRemaining;
        auto next = readProperty(event);
        // Drivers can briefly reject reads while reconfiguring the endpoint.
        // Keep the last good value and retry on a later timer tick.
        if (!next.getSize()) return false;
        property.attemptsRemaining = 0;
        if (next == property.baseline) return false;
        const bool hadBaseline = property.baseline.getSize() != 0;
        property.baseline = std::move(next);
        return hadBaseline; // The first successful read alone is not a change.
    }

    int drainPendingEvents()
    {
        const auto state = callbackState_;
        if (!state || !state->accepting.load(std::memory_order_acquire))
            return 0;

        const auto pending = state->pendingEvents.exchange(0, std::memory_order_acq_rel);
        const auto refreshTopology =
            state->topologyRefreshPending.exchange(false, std::memory_order_acq_rel);
        if (pending == 0 && !refreshTopology && !format_.attemptsRemaining && !effects_.attemptsRemaining)
            return 0;
        state->drainPropertyKey(true);

        const auto previousEndpointId = resolvedEndpointId_;
        if (refreshTopology)
            resolveAndPublishSelectedEndpoint(false);

        const auto callback = callback_;
        const auto deviceName = inputDeviceName_;
        if (!callback || deviceName.isEmpty())
            return 0;

        int dispatched = 0;
        const auto notify = [&](const juce::String& reason) {
            Log::audit("AUDIO", "Windows endpoint notification: target='" + deviceName
                + "' reason='" + reason + "'");
            callback(deviceName, reason);
            ++dispatched;
        };

        const auto dispatch = [&](std::uint32_t bit, const juce::String& reason) {
            if ((pending & bit) != 0) notify(reason);
        };

        dispatch(eventBit(PendingEndpointEvent::deviceAdded), "capture endpoint added");
        dispatch(eventBit(PendingEndpointEvent::deviceRemoved), "capture endpoint removed");
        dispatch(eventBit(PendingEndpointEvent::deviceStateChanged),
                 "capture endpoint state changed (state=0x"
                     + juce::String::toHexString(static_cast<int>(
                         state->latestDeviceState.load(std::memory_order_relaxed)))
                     + ")");
        if (refreshTopology
            && resolvedEndpointId_ != previousEndpointId
            && dispatched == 0) {
            Log::audit("AUDIO", "Windows endpoint notification: target='" + deviceName
                + "' reason='capture endpoint target changed' old-id='"
                + previousEndpointId + "' new-id='" + resolvedEndpointId_ + "'");
            callback(deviceName, "capture endpoint target changed");
            ++dispatched;
        }

        if (previousEndpointId != resolvedEndpointId_) return dispatched;
        constexpr auto formatBit = eventBit(PendingEndpointEvent::formatChanged);
        constexpr auto effectsBit = eventBit(PendingEndpointEvent::effectsChanged);
        constexpr auto properties = eventBit(PendingEndpointEvent::propertyChanged) | formatBit | effectsBit;
        // An initial attempt and up to three retries per property. The 25 ms
        // timer continues draining even if Windows never sends a second event.
        if (pending & formatBit) format_.attemptsRemaining = 4;
        if (pending & effectsBit) effects_.attemptsRemaining = 4;
        if (deferProperties_ && deferProperties_()) return dispatched;
        const bool format = propertyChanged(PendingEndpointEvent::formatChanged, format_);
        const bool effects = propertyChanged(PendingEndpointEvent::effectsChanged, effects_);
        if (dispatched == 0) {
            if (format || effects)
                notify(format ? "capture endpoint format changed" : "capture endpoint system effects changed");
            else if ((pending & properties) != 0 && isStreamReady_ && !isStreamReady_())
                notify("capture endpoint property changed (stream not ready)");
            else if ((pending & properties) != 0)
                Log::audit("AUDIO", "Capture property notification: no stream restart required");
        }
        return dispatched;
    }

    juce::String resolveSelectedEndpointId() const
    {
        if (!enumerator_ || inputDeviceName_.isEmpty())
            return {};

        juce::String defaultCaptureId;
        IMMDevice* defaultCapture = nullptr;
        if (SUCCEEDED(enumerator_->GetDefaultAudioEndpoint(eCapture,
                                                          eMultimedia,
                                                          &defaultCapture))
            && defaultCapture) {
            defaultCaptureId = getEndpointId(defaultCapture);
        }
        releaseCom(defaultCapture);

        IMMDeviceCollection* collection = nullptr;
        if (FAILED(enumerator_->EnumAudioEndpoints(eAll,
                                                  DEVICE_STATE_ACTIVE,
                                                  &collection))
            || !collection) {
            return {};
        }

        UINT count = 0;
        if (FAILED(collection->GetCount(&count))) {
            releaseCom(collection);
            return {};
        }

        juce::StringArray endpointNames;
        juce::StringArray endpointIds;
        for (UINT index = 0; index < count; ++index) {
            IMMDevice* device = nullptr;
            if (FAILED(collection->Item(index, &device)) || !device)
                continue;

            DWORD state = 0;
            const auto active = SUCCEEDED(device->GetState(&state))
                && state == DEVICE_STATE_ACTIVE;
            if (!active || !isCaptureEndpoint(device)) {
                releaseCom(device);
                continue;
            }

            const auto endpointId = getEndpointId(device);
            const auto friendlyName = getEndpointFriendlyName(device);
            releaseCom(device);

            const auto insertionIndex = endpointId == defaultCaptureId ? 0 : -1;
            endpointIds.insert(insertionIndex, endpointId);
            endpointNames.insert(insertionIndex, friendlyName);
        }
        releaseCom(collection);

        // Mirror JUCE's WASAPI scan, including its duplicate-name suffixes.
        endpointNames.appendNumbersToDuplicates(false, false);
        const auto match = endpointNames.indexOf(inputDeviceName_, false);
        return match >= 0 ? endpointIds[match] : juce::String{};
    }

    bool publishResolvedEndpointId()
    {
        if (!callbackState_)
            return false;

        if (resolvedEndpointId_.length()
            >= static_cast<int>(LockFreeEndpointId::maxCharacters)) {
            Log::warn("AUDIO", "Windows endpoint ID is too long to monitor safely");
            resolvedEndpointId_.clear();
        }

        return callbackState_->selectedEndpointId.store(resolvedEndpointId_);
    }

    void resolveAndPublishSelectedEndpoint(bool clearPendingEvents = true)
    {
        const auto state = callbackState_;
        const auto resumeNotifications = state
            && state->accepting.exchange(false, std::memory_order_acq_rel);
        if (state && clearPendingEvents) {
            state->pendingEvents.store(0, std::memory_order_release);
            state->topologyRefreshPending.store(false, std::memory_order_release);
        }

        const auto previousEndpoint = resolvedEndpointId_;
        resolvedEndpointId_ = resolveSelectedEndpointId();
        const auto published = publishResolvedEndpointId();
        if (previousEndpoint != resolvedEndpointId_)
            snapshotProperties();

        if (state && (clearPendingEvents || previousEndpoint != resolvedEndpointId_)) {
            state->pendingEvents.store(0, std::memory_order_release);
            state->topologyRefreshPending.store(false, std::memory_order_release);
            state->drainPropertyKey(false);
        }
        if (state) {
            state->accepting.store(resumeNotifications && published,
                                   std::memory_order_release);
        }

        Log::audit("AUDIO", resolvedEndpointId_.isNotEmpty()
            ? "Windows endpoint watcher selected ID '" + resolvedEndpointId_ + "'"
            : "Windows endpoint watcher found no exact capture endpoint for '"
                + inputDeviceName_ + "'");
    }

    void timerCallback() override
    {
        drainPendingEvents();
    }

    void uninitializeComIfNeeded() noexcept
    {
        if (comInitialized_ && GetCurrentThreadId() == comThreadId_)
            CoUninitialize();
        comInitialized_ = false;
        comThreadId_ = 0;
    }

    juce::String inputDeviceName_;
    juce::String resolvedEndpointId_;
    Callback callback_;
    std::function<bool()> isStreamReady_;
    std::function<bool()> deferProperties_;
    PropertyState format_, effects_;
#if defined(DIRECTPIPE_ENABLE_TEST_ACCESS)
    std::function<juce::MemoryBlock(EndpointChangeWatcherTestAccess::Event)> testReader_;
#endif
    std::shared_ptr<EndpointCallbackState> callbackState_;
    IMMDeviceEnumerator* enumerator_ = nullptr;
    NotificationClient* client_ = nullptr;
    bool started_ = false;
    bool comInitialized_ = false;
    DWORD comThreadId_ = 0;
};

#else

struct EndpointChangeWatcher::Impl {
    void setInputDeviceName(const juce::String&) {}
    void setCallback(Callback, std::function<bool()>, std::function<bool()>) {}
    void start() {}
    void stop() {}
};

#endif

EndpointChangeWatcher::EndpointChangeWatcher()
    : impl_(std::make_unique<Impl>())
{
}

EndpointChangeWatcher::~EndpointChangeWatcher() = default;

void EndpointChangeWatcher::setInputDeviceName(const juce::String& deviceName)
{
    impl_->setInputDeviceName(deviceName);
}

void EndpointChangeWatcher::setCallback(Callback callback, std::function<bool()> isStreamReady,
                                        std::function<bool()> deferProperties)
{
    impl_->setCallback(std::move(callback), std::move(isStreamReady), std::move(deferProperties));
}

void EndpointChangeWatcher::start()
{
    impl_->start();
}

void EndpointChangeWatcher::stop()
{
    impl_->stop();
}

#if defined(DIRECTPIPE_ENABLE_TEST_ACCESS)
void EndpointChangeWatcherTestAccess::setResolvedEndpointId(
    EndpointChangeWatcher& watcher,
    const juce::String& endpointId,
    std::function<juce::MemoryBlock(Event)> readProperty)
{
#if JUCE_WINDOWS
    auto state = std::make_shared<EndpointCallbackState>();
    state->selectedEndpointId.store(endpointId);
    state->accepting.store(true, std::memory_order_release);
    watcher.impl_->callbackState_ = std::move(state);
    watcher.impl_->resolvedEndpointId_ = endpointId;
    watcher.impl_->testReader_ = std::move(readProperty);
    watcher.impl_->snapshotProperties();
#else
    juce::ignoreUnused(watcher, endpointId, readProperty);
#endif
}

bool EndpointChangeWatcherTestAccess::signalEndpointEvent(
    EndpointChangeWatcher& watcher,
    const juce::String& endpointId,
    Event event,
    unsigned long state)
{
#if JUCE_WINDOWS
    if (!watcher.impl_->callbackState_)
        return false;

    PendingEndpointEvent pendingEvent;
    switch (event) {
        case Event::deviceAdded:
            pendingEvent = PendingEndpointEvent::deviceAdded;
            break;
        case Event::deviceRemoved:
            pendingEvent = PendingEndpointEvent::deviceRemoved;
            break;
        case Event::deviceStateChanged:
            pendingEvent = PendingEndpointEvent::deviceStateChanged;
            break;
        case Event::propertyChanged:
        case Event::formatChanged:
        case Event::effectsChanged:
            return watcher.impl_->callbackState_->signalProperty(endpointId.toWideCharPointer(),
                event == Event::formatChanged ? PKEY_AudioEngine_DeviceFormat
                : event == Event::effectsChanged ? PKEY_AudioEndpoint_Disable_SysFx
                                                 : PKEY_Device_FriendlyName);
        case Event::defaultDeviceChanged:
            return false;
    }

    const auto* wideId = endpointId.toWideCharPointer();
    return watcher.impl_->callbackState_->signal(pendingEvent,
                                                 wideId,
                                                 static_cast<DWORD>(state));
#else
    juce::ignoreUnused(watcher, endpointId, event, state);
    return false;
#endif
}

int EndpointChangeWatcherTestAccess::drainPendingEvents(EndpointChangeWatcher& watcher)
{
#if JUCE_WINDOWS
    return watcher.impl_->drainPendingEvents();
#else
    juce::ignoreUnused(watcher);
    return 0;
#endif
}
#endif

} // namespace directpipe
