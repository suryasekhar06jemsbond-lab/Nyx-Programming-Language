// src/memory/region_allocator.h
// Nyx-Prime Compiler Core
// O(1) Bulk-Deallocation Region Memory Manager (Beating Rust Lifetimes)

#pragma once

#include <vector>
#include <cstdint>
#include <cstddef>

namespace nyx::memory {

    // A contiguous block of raw memory managed by the OS
    struct ArenaBlock {
        uint8_t* ptr;
        size_t capacity;
        size_t offset;
    };

    // A Logical Region that replaces granual lifetime tracking.
    // Represents a holistic operational boundary (e.g., one ML training epoch).
    class LogicalRegion {
    private:
        std::vector<ArenaBlock> blocks;
        size_t default_block_size;

        void allocate_new_block(size_t minimum_size);

    public:
        LogicalRegion(size_t block_size = 1024 * 1024 * 64); // Default 64MB blocks
        ~LogicalRegion(); // Triggers O(1) bulk deallocation

        // Allocate memory natively within this bound region. No `free()` allowed.
        void* alloc(size_t bytes, size_t alignment = alignof(std::max_align_t));

        // Templated helper for creating objects
        template<typename T, typename... Args>
        T* alloc_object(Args&&... args) {
            void* mem = alloc(sizeof(T), alignof(T));
            return new (mem) T(std::forward<Args>(args)...); // Placement new
        }

        // Instantly drops all memory in the region. 0 fragmentation.
        void reset(); 
    };

    // The Global Context Manager that Nyx-Prime uses to track active regions
    class RegionManager {
    private:
        std::vector<LogicalRegion*> active_regions;
    public:
        LogicalRegion* enter_new_region();
        void exit_region(LogicalRegion* region);
    };

} // namespace nyx::memory
