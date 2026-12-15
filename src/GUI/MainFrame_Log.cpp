#include "GUI/MainFrame.h"

const char* MainFrame::auto_format_to_string(AutoFormat format) 
{
    switch (format) 
    {
        case AutoFormat::NONE: return "NONE";
        case AutoFormat::OGXBOX: return "OGXBOX";
        case AutoFormat::XBOX360: return "XBOX360";
        case AutoFormat::XEMU: return "XEMU";
        case AutoFormat::XENIA: return "XENIA";
        default: return "未知";
    }
}

const char* MainFrame::file_type_to_string(FileType type) 
{
    switch (type) 
    {
        case FileType::UNKNOWN: return "UNKNOWN";
        case FileType::CCI: return "CCI";
        case FileType::CSO: return "CSO";
        case FileType::ISO: return "ISO";
        case FileType::ZAR: return "ZAR";
        case FileType::DIR: return "DIR";
        case FileType::GoD: return "GoD";
        case FileType::XBE: return "XBE";
        case FileType::LIST: return "LIST";
        default: return "未知";
    }
}

const char* MainFrame::scrub_type_to_string(ScrubType type) 
{
    switch (type) 
    {
        case ScrubType::NONE: return "NONE";
        case ScrubType::PARTIAL: return "PARTIAL";
        case ScrubType::FULL: return "FULL";
        default: return "未知";
    }
}

void MainFrame::log_output_settings(const OutputSettings& settings) 
{
    // Log to the file as well as the message box, so a stalled run can be
    // diagnosed from the file after the dialog has been dismissed.
    XGDLog() << "输出设置："
             << "\n  自动格式: " << auto_format_to_string(settings.auto_format)
             << "\n  文件类型: " << file_type_to_string(settings.file_type)
             << "\n  精简方式: " << scrub_type_to_string(settings.scrub_type)
             << "\n  分割 XISO: " << (settings.split ? "true" : "false")
             << "\n  附加 XBE: " << (settings.attach_xbe ? "true" : "false")
             << "\n  允许媒体补丁: " << (settings.allowed_media_patch ? "true" : "false")
             << "\n  离线模式: " << (settings.offline_mode ? "true" : "false")
             << "\n  重命名 XBE: " << (settings.rename_xbe ? "true" : "false")
             << "\n  XEMU 路径: " << (settings.xemu_paths ? "true" : "false")
             << XGDLog::Endl;
}
