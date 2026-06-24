#pragma once
#include <vector>
#include <stdexcept>
#include <cstddef>

template <typename T, size_t BlockSize = 100000>
class MemoryPool {
public:
    MemoryPool() {
        m_storage.resize(BlockSize);
        m_free_list.reserve(BlockSize);
        for (size_t i = 0; i < BlockSize; ++i) {
            m_free_list.push_back(&m_storage[i]);
        }
    }

    ~MemoryPool() = default;

    // Disallow copying and moving
    MemoryPool(const MemoryPool&) = delete;
    MemoryPool& operator=(const MemoryPool&) = delete;
    MemoryPool(MemoryPool&&) = delete;
    MemoryPool& operator=(MemoryPool&&) = delete;

    // Allocates a slot and placement-constructs the object
    template <typename... Args>
    T* allocate(Args&&... args) {
        if (m_free_list.empty()) {
            throw std::bad_alloc();
        }
        T* ptr = m_free_list.back();
        m_free_list.pop_back();
        
        // Placement-new construction
        return new (ptr) T(std::forward<Args>(args)...);
    }

    // Destructs the object and returns memory to the pool
    void deallocate(T* ptr) noexcept {
        if (ptr == nullptr) return;
        
        // Call destructor
        ptr->~T();
        
        // Add back to free list
        m_free_list.push_back(ptr);
    }

    [[nodiscard]] size_t capacity() const noexcept {
        return BlockSize;
    }

    [[nodiscard]] size_t available() const noexcept {
        return m_free_list.size();
    }

    [[nodiscard]] size_t allocated() const noexcept {
        return BlockSize - m_free_list.size();
    }

private:
    std::vector<T> m_storage;
    std::vector<T*> m_free_list;
};
