#pragma once
#include <string>
#include <cstdint>
#include "core/Types.h"

class MmapReader {
public:
    MmapReader();
    ~MmapReader();

    // Disallow copying
    MmapReader(const MmapReader&) = delete;
    MmapReader& operator=(const MmapReader&) = delete;

    // Support moving
    MmapReader(MmapReader&& other) noexcept;
    MmapReader& operator=(MmapReader&& other) noexcept;

    bool open(const std::string& filepath);
    void close();

    [[nodiscard]] const Tick* data() const noexcept { return m_data; }
    [[nodiscard]] size_t size() const noexcept { return m_size; }
    
    [[nodiscard]] const Tick& operator[](size_t index) const { 
        return m_data[index]; 
    }

    [[nodiscard]] bool is_open() const noexcept { return m_data != nullptr; }

private:
    const Tick* m_data = nullptr;
    size_t m_size = 0; // Number of Tick objects mapped
    size_t m_file_size_bytes = 0;

#if defined(_WIN32)
    void* m_file_handle = nullptr; // Maps to HANDLE
    void* m_map_handle = nullptr;  // Maps to HANDLE
#else
    int m_fd = -1;
#endif
};
