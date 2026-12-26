// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2025 LiveTrack
//
// This file is part of DirectPipe.
//
// DirectPipe is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// DirectPipe is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with DirectPipe. If not, see <https://www.gnu.org/licenses/>.

/**
 * @file PluginPreloadCache.h
 * @brief Background pre-loading to reduce external plug-in construction at slot switch
 *
 * After a slot is loaded, the worker visits other occupied slots first and
 * the active slot last, so switching back can also reuse an instance.
 * When the user switches to a cached slot,
 * the pre-loaded instances skip DLL construction. State restore and graph commit
 * still occur under VSTChain's suspension and can take plug-in-dependent time.
 */
#pragma once

#include <JuceHeader.h>
#include <array>
#include <functional>
#include <map>
#include <mutex>
#include <memory>
#include <thread>
#include <atomic>
#include <vector>

namespace directpipe {

class PluginPreloadCache {
public:
    struct CachedEntry {
        std::unique_ptr<juce::AudioPluginInstance> instance;
        juce::PluginDescription desc;
        juce::String name;
        juce::String path;
        bool bypassed = false;
        juce::MemoryBlock stateData;
        bool hasState = false;
    };

    struct CachedSlot {
        std::vector<CachedEntry> entries;
        double sampleRate = 0;
        int blockSize = 0;
    };

    PluginPreloadCache() = default;
    ~PluginPreloadCache();

    /**
     * @brief Take cached slot data (transfers ownership).
     * @return The cached slot or nullptr if absent or its SR/block size is incompatible.
     */
    std::unique_ptr<CachedSlot> take(int slotIndex, double currentSR, int currentBS);

    /**
     * @brief Check if a slot is cached and valid.
     */
    bool isCached(int slotIndex, double currentSR, int currentBS);

    /**
     * @brief Check if cached slot matches given plugin structure (names+paths in order).
     * @return false only for a rate- and block-size-compatible slot with a different structure.
     */
    bool isCachedWithStructure(int slotIndex, double currentSR, int currentBS,
                               const std::vector<std::pair<juce::String, juce::String>>& chainStructure);

    /**
     * @brief Snapshot slot files and known types on the message thread, then start a preload worker.
     * @param exceptSlot Active slot, queued after the other occupied slots.
     * @param sr Current sample rate.
     * @param bs Current block size.
     * @param formatMgr Retained for existing callers. The worker creates its own format manager.
     * @param knownPlugins Known plugin list for description lookup.
     * @param slotFileReader Function that reads a slot file and returns JSON string.
     */
    void preloadAllSlots(int exceptSlot, double sr, int bs,
                         juce::AudioPluginFormatManager& formatMgr,
                         const juce::KnownPluginList& knownPlugins,
                         std::function<juce::String(int)> slotFileReader,
                         std::function<void()> onComplete = nullptr);

    /** @brief Invalidate a specific slot's cache. */
    void invalidateSlot(int slotIndex);

    /** @brief Cancel pending work. Existing entries are checked against rate and block size on reuse. */
    void invalidateAll();

    /** @brief Cancel preloading and drop all cached plugin instances. */
    void clearAll();

    /** @brief Cancel preloading and wait up to ten seconds before leaving the join to a helper. */
    void cancelAndWait();

    /** @brief Request cancel (non-blocking). Thread will stop at next check. */
    void requestCancel() { state_->cancelPreload.store(true); }

    /** A queued load may outlive PresetManager. Never capture the cache object in its worker. */
    std::function<void()> makeJoinTask() const;

    static constexpr int kNumSlots = 6;  // A-E (0-4) + Auto (5)

private:
    struct SharedState {
        std::map<int, std::unique_ptr<CachedSlot>> cache;    // [Protected by cacheMutex]
        std::mutex cacheMutex;                               // [Protects cache]
        std::mutex threadMutex;                              // [Protects preloadThread access]
        std::unique_ptr<std::thread> preloadThread;          // [Protected by threadMutex]
        std::atomic<bool> cancelPreload{false};              // [Message write, BG read] Cancellation flag
        std::atomic<uint32_t> preloadGeneration{0};          // [Message write, BG read] Generation counter for superseding old preloads
        // [Message write (invalidateSlot/invalidateAll), BG read (preloadAllSlots)]
        // Per-slot version counter — prevents stale preload store after invalidation
        std::array<std::atomic<uint32_t>, kNumSlots> slotVersions{};
    };

    // ═══════════════════════════════════════════════════════════════════
    // Thread Ownership — 변경 시 Audio/README.md "Thread Model" 테이블도 업데이트할 것
    // ═══════════════════════════════════════════════════════════════════

    static void cancelAndWaitImpl(std::shared_ptr<SharedState> state);
    std::shared_ptr<SharedState> state_ = std::make_shared<SharedState>();
};

} // namespace directpipe
