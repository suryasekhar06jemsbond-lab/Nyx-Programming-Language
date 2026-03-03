// src/memory/region_allocator.cpp
// Nyx-Prime Compiler Core
// O(1) Bulk-Deallocation Region Memory Manager Implementation

#include "region_allocator.h"
#include <cstdlib>
#include <algorithm>
#include <stdexcept>
#include <iostream>

namespace nyx::memory {

    // --- LogicalRegion Implementation ---

    LogicalRegion::LogicalRegion(size_t block_size) : default_block_size(block_size) {
        allocate_new_block(default_block_size);
    }

    LogicalRegion::~LogicalRegion() {
        // Absolute O(1) bulk deallocation.
        // Bypasses individual destructors by default for pure data structs.
        for (auto& block : blocks) {
            std::free(block.ptr);
        }
    }

    void LogicalRegion::allocate_new_block(size_t minimum_size) {
        size_t size = std::max(default_block_size, minimum_size);
        uint8_t* new_ptr = static_cast<uint8_t*>(std::malloc(size));
        if (!new_ptr) {
            throw std::bad_alloc();
        }
        blocks.push_back({new_ptr, size, 0});
    }

    void* LogicalRegion::alloc(size_t bytes, size_t alignment) {
        if (blocks.empty()) {
            allocate_new_block(bytes);
        }

        ArenaBlock& current_block = blocks.back();

        // Calculate alignment padding
        size_t current_addr = reinterpret_cast<size_t>(current_block.ptr + current_block.offset);
        size_t padding = (alignment - (current_addr % alignment)) % alignment;
        size_t required_space = bytes + padding;

        if (current_block.offset + required_space > current_block.capacity) {
            // Block is full, allocate a new one
            allocate_new_block(required_space);
            ArenaBlock& new_block = blocks.back();
            new_block.offset = bytes; // Alignment is guaranteed by malloc for the first allocation
            return new_block.ptr;
        }

        // Fulfill allocation from current block
        uint8_t* aligned_ptr = current_block.ptr + current_block.offset + padding;
        current_block.offset += required_space;

        return aligned_ptr;
    }

    void LogicalRegion::reset() {
        // Drops the context instantly without giving memory back to the OS,
        // just resetting the pointers for ultra-fast reuse in the next epoch.
        for (auto& block : blocks) {
            block.offset = 0;
        }
        // std::cout << "[NYX-CORE] Logical Region bulk-reset complete. 0 Overhead.\n";
    }

    // --- RegionManager Implementation ---

    LogicalRegion* RegionManager::enter_new_region() {
        LogicalRegion* region = new LogicalRegion();
        active_regions.push_back(region);
        return region;
    }

    void RegionManager::exit_region(LogicalRegion* region) {
        auto it = std::find(active_regions.begin(), active_regions.end(), region);
        if (it != active_regions.end()) {
            active_regions.erase(it);
            delete region; // Triggers the destructor which frees the underlying blocks
        }
    }

} // namespace nyx::memory
