#include "io/MmapReader.h"
#include <iostream>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#endif

MmapReader::MmapReader() = default;

MmapReader::~MmapReader() {
    close();
}

// Move constructor
MmapReader::MmapReader(MmapReader&& other) noexcept 
    : m_data(other.m_data)
    , m_size(other.m_size)
    , m_file_size_bytes(other.m_file_size_bytes)
{
    other.m_data = nullptr;
    other.m_size = 0;
    other.m_file_size_bytes = 0;
#if defined(_WIN32)
    m_file_handle = other.m_file_handle;
    m_map_handle = other.m_map_handle;
    other.m_file_handle = nullptr;
    other.m_map_handle = nullptr;
#else
    m_fd = other.m_fd;
    other.m_fd = -1;
#endif
}

// Move assignment
MmapReader& MmapReader::operator=(MmapReader&& other) noexcept {
    if (this != &other) {
        close();
        m_data = other.m_data;
        m_size = other.m_size;
        m_file_size_bytes = other.m_file_size_bytes;
        other.m_data = nullptr;
        other.m_size = 0;
        other.m_file_size_bytes = 0;
#if defined(_WIN32)
        m_file_handle = other.m_file_handle;
        m_map_handle = other.m_map_handle;
        other.m_file_handle = nullptr;
        other.m_map_handle = nullptr;
#else
        m_fd = other.m_fd;
        other.m_fd = -1;
#endif
    }
    return *this;
}

bool MmapReader::open(const std::string& filepath) {
    close();

#if defined(_WIN32)
    HANDLE hFile = CreateFileA(
        filepath.c_str(), 
        GENERIC_READ, 
        FILE_SHARE_READ, 
        nullptr, 
        OPEN_EXISTING, 
        FILE_ATTRIBUTE_NORMAL, 
        nullptr
    );
    
    if (hFile == INVALID_HANDLE_VALUE) {
        return false;
    }

    LARGE_INTEGER size;
    if (!GetFileSizeEx(hFile, &size)) {
        CloseHandle(hFile);
        return false;
    }
    
    m_file_size_bytes = static_cast<size_t>(size.QuadPart);
    if (m_file_size_bytes < sizeof(Tick)) {
        CloseHandle(hFile);
        return false;
    }

    HANDLE hMap = CreateFileMappingA(
        hFile, 
        nullptr, 
        PAGE_READONLY, 
        0, 
        0, 
        nullptr
    );
    
    if (hMap == nullptr) {
        CloseHandle(hFile);
        return false;
    }

    void* pData = MapViewOfFile(hMap, FILE_MAP_READ, 0, 0, 0);
    if (pData == nullptr) {
        CloseHandle(hMap);
        CloseHandle(hFile);
        return false;
    }

    m_data = static_cast<const Tick*>(pData);
    m_size = m_file_size_bytes / sizeof(Tick);
    m_file_handle = static_cast<void*>(hFile);
    m_map_handle = static_cast<void*>(hMap);
    return true;

#else
    int fd = ::open(filepath.c_str(), O_RDONLY);
    if (fd < 0) {
        return false;
    }

    struct stat sb;
    if (fstat(fd, &sb) == -1) {
        ::close(fd);
        return false;
    }

    m_file_size_bytes = static_cast<size_t>(sb.st_size);
    if (m_file_size_bytes < sizeof(Tick)) {
        ::close(fd);
        return false;
    }

    void* pData = ::mmap(nullptr, m_file_size_bytes, PROT_READ, MAP_PRIVATE, fd, 0);
    if (pData == MAP_FAILED) {
        ::close(fd);
        return false;
    }

    m_data = static_cast<const Tick*>(pData);
    m_size = m_file_size_bytes / sizeof(Tick);
    m_fd = fd;
    return true;
#endif
}

void MmapReader::close() {
#if defined(_WIN32)
    if (m_data != nullptr) {
        UnmapViewOfFile(static_cast<LPCVOID>(m_data));
        m_data = nullptr;
    }
    if (m_map_handle != nullptr) {
        CloseHandle(static_cast<HANDLE>(m_map_handle));
        m_map_handle = nullptr;
    }
    if (m_file_handle != nullptr) {
        CloseHandle(static_cast<HANDLE>(m_file_handle));
        m_file_handle = nullptr;
    }
#else
    if (m_data != nullptr) {
        ::munmap(const_cast<Tick*>(m_data), m_file_size_bytes);
        m_data = nullptr;
    }
    if (m_fd >= 0) {
        ::close(m_fd);
        m_fd = -1;
    }
#endif
    m_size = 0;
    m_file_size_bytes = 0;
}
