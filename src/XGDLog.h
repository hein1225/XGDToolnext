#ifndef _XGDLOG_H_
#define _XGDLOG_H_

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <mutex>
#include <sstream>
#include <string>

enum LogLevel {
    None = 0,
    Error,
    Normal,
    Debug
};

class XGDLog 
{
public:
    enum Manip { Endl = 176 };

    XGDLog(LogLevel level = Normal) 
        : log_level_(level) {}

    ~XGDLog() { flush(); }

    XGDLog(const XGDLog&) = delete;
    XGDLog& operator=(const XGDLog&) = delete;

    template <typename T>
    XGDLog& operator<<(const T& value) 
    {
        if (should_log()) 
        {
            oss_ << value;
        }
        return *this;
    }

    XGDLog& operator<<(Manip manip);

    static void set_log_level(LogLevel level) { current_level = level; }
    static LogLevel get_log_level() { return current_level; }

    // Cheap gate for hot paths: avoids constructing an XGDLog (and its
    // std::ostringstream) when debug output is disabled.
    static bool is_debug_enabled() { return current_level >= LogLevel::Debug; }

    bool should_log() const { return current_level >= log_level_; }

    void print_progress(uint64_t processed, uint64_t total);

    // Persistent log file. Safe to call once at startup; subsequent calls
    // reopen the file. Rotates to "<path>.1" when the existing file exceeds 4 MB.
    static bool open_log_file(const std::filesystem::path& path);
    static void close_log_file();
    static std::filesystem::path log_file_path();
    static std::filesystem::path default_log_path();

    // The GUI sets this once the main frame exists so early log lines do not
    // reach into a window that has not been constructed yet.
    static void set_status_sink_ready(bool ready) { status_sink_ready_ = ready; }

private:
    static LogLevel current_level;

    static std::mutex file_mutex_;
    static std::ofstream file_stream_;
    static std::filesystem::path file_path_;
    static bool status_sink_ready_;

    std::ostringstream oss_;
    LogLevel log_level_;
    bool emitted_{false};

    void flush();
    static std::string timestamp();
    static void write_file(LogLevel level, const std::string& text);
};

#endif // _XGDLOG_H_
