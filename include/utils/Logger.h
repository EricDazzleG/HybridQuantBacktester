#pragma once
#include <string>
#include <thread>
#include <atomic>
#include <vector>
#include <fstream>
#include <iostream>
#include <cstring>
#include <chrono>

class Logger {
public:
    struct LogMessage {
        uint64_t timestamp_ns;
        char text[128];
        char level[8];
    };

    static Logger& instance() {
        static Logger instance;
        return instance;
    }

    void init(const std::string& filepath) {
        m_file.open(filepath, std::ios::out | std::ios::trunc);
        if (!m_file.is_open()) {
            std::cerr << "Failed to open log file: " << filepath << std::endl;
        }
        
        m_running = true;
        m_worker_thread = std::thread(&Logger::process_logs, this);
    }

    void shutdown() {
        if (!m_running) return;
        
        m_running = false;
        if (m_worker_thread.joinable()) {
            m_worker_thread.join();
        }
        
        if (m_file.is_open()) {
            m_file.close();
        }
    }

    void log(const char* level, const std::string& text) {
        if (!m_running) return;
        
        uint64_t head = m_head.load(std::memory_order_relaxed);
        uint64_t next_head = (head + 1) % RING_BUFFER_SIZE;
        
        if (next_head == m_tail.load(std::memory_order_acquire)) {
            // Buffer full: drop log or print to stderr to avoid blocking path
            std::cerr << "[LOGGER OVERFLOW] " << text << std::endl;
            return;
        }
        
        LogMessage& msg = m_ring_buffer[head];
        msg.timestamp_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::high_resolution_clock::now().time_since_epoch()
        ).count();
        
        std::strncpy(msg.level, level, sizeof(msg.level) - 1);
        msg.level[sizeof(msg.level) - 1] = '\0';
        
        std::strncpy(msg.text, text.c_str(), sizeof(msg.text) - 1);
        msg.text[sizeof(msg.text) - 1] = '\0';
        
        m_head.store(next_head, std::memory_order_release);
    }

    void info(const std::string& text) { log("INFO", text); }
    void warn(const std::string& text) { log("WARN", text); }
    void error(const std::string& text) { log("ERROR", text); }

private:
    Logger() : m_head(0), m_tail(0), m_running(false) {
        m_ring_buffer.resize(RING_BUFFER_SIZE);
    }

    ~Logger() {
        shutdown();
    }

    void process_logs() {
        while (m_running || has_work()) {
            uint64_t tail = m_tail.load(std::memory_order_relaxed);
            if (tail == m_head.load(std::memory_order_acquire)) {
                // No logs to process, sleep briefly to avoid high CPU usage
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
                continue;
            }
            
            const LogMessage& msg = m_ring_buffer[tail];
            std::string log_line = "[" + std::to_string(msg.timestamp_ns) + "] [" + msg.level + "] " + msg.text;
            
            // Log to console
            std::cout << log_line << std::endl;
            
            // Log to file
            if (m_file.is_open()) {
                m_file << log_line << "\n";
            }
            
            m_tail.store((tail + 1) % RING_BUFFER_SIZE, std::memory_order_release);
        }
        
        // Final flush of remaining log lines
        if (m_file.is_open()) {
            m_file.flush();
        }
    }

    bool has_work() const {
        return m_head.load(std::memory_order_relaxed) != m_tail.load(std::memory_order_relaxed);
    }

    static constexpr size_t RING_BUFFER_SIZE = 8192;
    std::vector<LogMessage> m_ring_buffer;
    std::atomic<uint64_t> m_head;
    std::atomic<uint64_t> m_tail;
    
    std::thread m_worker_thread;
    std::atomic<bool> m_running;
    std::ofstream m_file;
};
