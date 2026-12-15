#include <chrono>
#include <ctime>
#include <iomanip>

#include "XGD.h"

#ifdef ENABLE_GUI
    // Needed by flush() below, which forwards to MainFrame::update_status_field.
    // It used to be included at the bottom of the file, after flush() had
    // already referenced MainFrame, so MSVC failed with C2653/C3861.
    #include "GUI/MainFrame.h"
#endif

LogLevel XGDLog::current_level = Normal;

std::mutex XGDLog::file_mutex_;
std::ofstream XGDLog::file_stream_;
std::filesystem::path XGDLog::file_path_;
bool XGDLog::status_sink_ready_ = false;

namespace {

constexpr uintmax_t MAX_LOG_FILE_BYTES = 4ull * 1024ull * 1024ull; // 4 MB

const char* level_name(LogLevel level) 
{
    switch (level) 
    {
        case LogLevel::Error:  return "ERROR";
        case LogLevel::Debug:  return "DEBUG";
        case LogLevel::Normal: return "INFO";
        default:               return "NONE";
    }
}

} // namespace

std::string XGDLog::timestamp() 
{
    auto now = std::chrono::system_clock::now();
    std::time_t t = std::chrono::system_clock::to_time_t(now);
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()) % 1000;

    std::tm tm_buf{};
#ifdef _WIN32
    localtime_s(&tm_buf, &t);
#else
    localtime_r(&t, &tm_buf);
#endif

    std::ostringstream oss;
    oss << std::put_time(&tm_buf, "%Y-%m-%d %H:%M:%S")
        << '.' << std::setw(3) << std::setfill('0') << ms.count();
    return oss.str();
}

std::filesystem::path XGDLog::default_log_path() 
{
    std::error_code ec;
    auto exe_dir = std::filesystem::current_path(ec);
    if (ec) 
    {
        return std::filesystem::path("XGDToolnext.log");
    }
    return exe_dir / "XGDToolnext.log";
}

bool XGDLog::open_log_file(const std::filesystem::path& path) 
{
    std::lock_guard<std::mutex> lock(file_mutex_);

    if (file_stream_.is_open()) 
    {
        file_stream_.close();
    }

    std::error_code ec;
    auto parent = path.parent_path();
    if (!parent.empty() && !std::filesystem::exists(parent, ec)) 
    {
        std::filesystem::create_directories(parent, ec);
    }

    // Rotate a single generation so the log can never grow without bound.
    if (std::filesystem::exists(path, ec)) 
    {
        auto size = std::filesystem::file_size(path, ec);
        if (!ec && size > MAX_LOG_FILE_BYTES) 
        {
            std::filesystem::path rotated = path;
            rotated += ".1";
            std::filesystem::remove(rotated, ec);
            std::filesystem::rename(path, rotated, ec);
        }
    }

    file_stream_.open(path, std::ios::out | std::ios::app);
    if (!file_stream_.is_open()) 
    {
        return false;
    }

    file_path_ = path;

    // Write a UTF-8 BOM when creating a fresh file. The log now contains
    // Chinese text, and without the BOM Notepad on a Chinese Windows decodes it
    // as GBK and shows mojibake. Appending to an existing file must not add a
    // second BOM, so only do it when the file is empty.
    std::error_code size_ec;
    const auto existing_size = std::filesystem::file_size(path, size_ec);
    if (!size_ec && existing_size == 0)
    {
        file_stream_ << "\xEF\xBB\xBF";
    }

    file_stream_ << "===== " << timestamp() << " " << XGD::NAME << " " << XGD::VERSION
                 << " 日志开始 =====\n";
    file_stream_.flush();
    return true;
}

void XGDLog::close_log_file() 
{
    std::lock_guard<std::mutex> lock(file_mutex_);
    if (file_stream_.is_open()) 
    {
        file_stream_ << "===== " << timestamp() << " 日志结束 =====\n";
        file_stream_.flush();
        file_stream_.close();
    }
}

std::filesystem::path XGDLog::log_file_path() 
{
    std::lock_guard<std::mutex> lock(file_mutex_);
    return file_path_;
}

void XGDLog::write_file(LogLevel level, const std::string& text) 
{
    std::lock_guard<std::mutex> lock(file_mutex_);
    if (!file_stream_.is_open()) 
    {
        return;
    }

    // Prefix every physical line so multi-line messages stay attributable.
    std::istringstream lines(text);
    std::string line;
    while (std::getline(lines, line)) 
    {
        if (!line.empty() && line.back() == '\r') 
        {
            line.pop_back();
        }
        file_stream_ << timestamp() << " [" << level_name(level) << "] " << line << '\n';
    }
    file_stream_.flush();
}

void XGDLog::flush() 
{
    if (emitted_ || !should_log()) 
    {
        return;
    }

    std::string text = oss_.str();
    if (text.empty()) 
    {
        return;
    }

    emitted_ = true;

    write_file(log_level_, text);

#ifndef ENABLE_GUI
    std::cerr << text;
    std::cerr.flush();
#else
    // The GUI thread owns status_field_; route through the queued-event helper.
    if (status_sink_ready_) 
    {
        MainFrame::update_status_field(text);
    }
#endif
}

XGDLog& XGDLog::operator<<(Manip manip) 
{
    if (manip == Manip::Endl && should_log()) 
    {
        oss_ << '\n';
        flush();
    }
    return *this;
}

#ifndef ENABLE_GUI

void XGDLog::print_progress(uint64_t processed, uint64_t total) 
{
    static auto last_update_time = std::chrono::steady_clock::now();

    if (current_level == LogLevel::Error) 
    {
        return;
    }

    auto now = std::chrono::steady_clock::now();
    auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(now - last_update_time);

    if (elapsed.count() < 100 && processed < total) 
    {
        return;
    }

    last_update_time = now;

    const int bar_width = 50;
    float progress = (total == 0) ? 1.0f : static_cast<float>(processed) / static_cast<float>(total);

    std::cout << "\r[";
    int pos = static_cast<int>(bar_width * progress);
    for (int i = 0; i < bar_width; ++i) 
    {
        if (i < pos) std::cout << "=";
        else if (i == pos) std::cout << ">";
        else std::cout << " ";
    }

    std::cout << "] " << std::setw(6) << std::fixed << std::setprecision(2) << (progress * 100.0) << "%";
    std::cout.flush();

    if (processed >= total) 
    {
        std::cout << std::endl;
    }
}

#else // ENABLE_GUI

void XGDLog::print_progress(uint64_t processed, uint64_t total) 
{
    static auto last_update_time = std::chrono::steady_clock::now();

    auto now = std::chrono::steady_clock::now();
    auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(now - last_update_time);

    if (elapsed.count() < 100 && processed < total) 
    {
        return;
    }

    last_update_time = now;

    if (status_sink_ready_) 
    {
        MainFrame::update_progress_bar(processed, total);
    }
}

#endif // ENABLE_GUI
