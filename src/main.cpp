#include <cstdint>
#include <filesystem>

#include "XGD.h"
#include "I18n.h"
#include "InputHelper/Types.h"
#include "InputHelper/InputHelper.h" 

#ifndef ENABLE_GUI

#include <CLI/CLI.hpp>

#ifdef _WIN32
    #include <windows.h>
#endif

int main(int argc, char** argv)
{
    // The console defaults to the system code page (GBK on a Chinese Windows),
    // which turns every Chinese log line into mojibake. Switch it to UTF-8 for
    // the lifetime of this process.
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif

    CLI::App app{XGD::NAME};
    argv = app.ensure_utf8(argv);

    // Every help string is resolved from tr() at registration time, so the
    // language has to be settled before the first add_option call. That means
    // the saved choice first, then a raw scan of argv for --lang, because
    // CLI11 only parses after everything is registered - without the scan,
    // "--lang en --help" would still print Chinese.
    load_ui_lang();

    for (int i = 1; i < argc; ++i)
    {
        const std::string arg = argv[i];
        std::string value;

        if (arg == "--lang" && i + 1 < argc)
        {
            value = argv[i + 1];
        }
        else if (arg.rfind("--lang=", 0) == 0)
        {
            value = arg.substr(7);
        }

        if (value == "en")
        {
            set_ui_lang(UiLang::EN);
        }
        else if (value == "zh")
        {
            set_ui_lang(UiLang::ZH);
        }
    }

    std::string lang_code;
    app.add_option("--lang", lang_code, tr("界面语言：zh 或 en（会记住，下次沿用）",
                                            "Interface language: zh or en (remembered for next time)"));

    std::filesystem::path in_path;
    std::filesystem::path out_directory;
    OutputSettings output_settings;
    AutoFormat auto_format = AutoFormat::NONE;

    auto* output_format_group = app.add_option_group(tr("输出格式", "Output format"))->require_option(1);

    output_format_group->add_flag_function("--extract",  [&](int64_t) { output_settings.file_type = FileType::DIR; }, tr("把所有文件提取到目录（Xbox 360 游戏解压出 default.xex）",
                                            "Extract every file to a folder (an Xbox 360 game unpacks to default.xex)"));
    output_format_group->add_flag_function("--xiso",     [&](int64_t) { output_settings.file_type = FileType::ISO; }, tr("创建 XISO 镜像",
                                            "Create an XISO image"));
    output_format_group->add_flag_function("--god",      [&](int64_t) { output_settings.file_type = FileType::GoD; }, tr("创建 Games on Demand 镜像",
                                            "Create a Games on Demand image"));
    output_format_group->add_flag_function("--cci",      [&](int64_t) { output_settings.file_type = FileType::CCI; }, tr("创建 CCI 压缩包",
                                            "Create a CCI archive"));
    output_format_group->add_flag_function("--cso",      [&](int64_t) { output_settings.file_type = FileType::CSO; }, tr("创建 CSO 压缩包",
                                            "Create a CSO archive"));
    output_format_group->add_flag_function("--zar",      [&](int64_t) { output_settings.file_type = FileType::ZAR; }, tr("创建 ZAR 压缩包",
                                            "Create a ZAR archive"));
    output_format_group->add_flag_function("--xbe",      [&](int64_t) { output_settings.file_type = FileType::XBE; }, tr("生成附加 XBE 文件",
                                            "Generate an attach XBE file"));

    output_format_group->add_flag_function("--ogxbox",   [&](int64_t) { output_settings.auto_format = AutoFormat::OGXBOX;  }, tr("自动选择适用于初代 Xbox 的格式与设置",
                                            "Pick the format and settings suited to the OG Xbox"));
    output_format_group->add_flag_function("--xbox360",  [&](int64_t) { output_settings.auto_format = AutoFormat::XBOX360; }, tr("自动选择适用于 Xbox 360 的格式与设置",
                                            "Pick the format and settings suited to Xbox 360"));
    output_format_group->add_flag_function("--xemu",     [&](int64_t) { output_settings.auto_format = AutoFormat::XEMU;    }, tr("自动选择适用于 Xemu 的格式与设置",
                                            "Pick the format and settings suited to Xemu"));
    output_format_group->add_flag_function("--xenia",    [&](int64_t) { output_settings.auto_format = AutoFormat::XENIA;   }, tr("自动选择适用于 Xenia 的格式与设置",
                                            "Pick the format and settings suited to Xenia"));

    output_format_group->add_flag_function("--list",     [&](int64_t) { output_settings.file_type = FileType::LIST; }, tr("列出输入镜像中的文件",
                                            "List the files in the input image"));
    // Register both short and long form here so the description is translated:
    // CLI11's own default text for -h is English only.
    app.set_help_flag("-h,--help", tr("显示本帮助并退出",
                                      "Show this help and exit"));
    output_format_group->set_version_flag ("--version",  XGD::VERSION, tr("显示版本信息并退出",
                                            "Show version information and exit"));

    auto* settings_group = app.add_option_group(tr("设置", "Settings"));

    settings_group->add_flag_function("--partial-scrub", [&](int64_t) { output_settings.scrub_type = ScrubType::PARTIAL; }, tr("精简并裁剪输出镜像，移除随机填充数据",
                                            "Scrub and trim the image, dropping random padding"));
    settings_group->add_flag_function("--full-scrub",    [&](int64_t) { output_settings.scrub_type = ScrubType::FULL;    }, tr("完全重建输出镜像，可得到最小体积",
                                            "Rebuild the image completely for the smallest size"));
    settings_group->add_flag_function("--split",         [&](int64_t) { output_settings.split = true;                    }, tr("XISO 超出初代 Xbox 限制时进行分割",
                                            "Split the XISO when it exceeds the OG Xbox limit"));
    settings_group->add_flag_function("--rename",        [&](int64_t) { output_settings.rename_xbe = true;               }, tr("用数据库中的标题替换输出 XBE 的标题字段",
                                            "Replace the output XBE title with the database name"));
    settings_group->add_flag_function("--attach-xbe",    [&](int64_t) { output_settings.attach_xbe = true;               }, tr("随输出文件一并生成附加 XBE",
                                            "Generate an attach XBE alongside the output"));
    settings_group->add_flag_function("--am-patch",      [&](int64_t) { output_settings.allowed_media_patch = true;      }, tr("修补输出 XBE 中的允许媒体字段",
                                            "Patch the allowed media field in the output XBE"));
    settings_group->add_flag_function("--offline",       [&](int64_t) { output_settings.offline_mode = true;             }, tr("禁用联网功能，文件命名会不够准确",
                                            "Disable online features; file naming will be less accurate"));
    settings_group->add_flag_function("--debug",         [&](int64_t) { XGDLog().set_log_level(LogLevel::Debug);         }, tr("启用调试日志",
                                            "Enable debug logging"));
    settings_group->add_flag_function("--quiet",         [&](int64_t) { XGDLog().set_log_level(LogLevel::Error);         }, tr("只输出警告与错误",
                                            "Log warnings and errors only"));

    std::filesystem::path log_path;
    app.add_option("--log", log_path, tr("把日志写入该路径（默认：工作目录下的 XGDToolnext.log）",
                                         "Write the log to this path (default: XGDToolnext.log in the working directory)"));

    app.add_option("input_path", in_path, tr("输入路径", "Input path"))->required();
    app.add_option("output_directory", out_directory, tr("输出目录", "Output directory"));

    CLI11_PARSE(app, argc, argv);

    // Remember the language for the next run. The help text already used the
    // pre-scanned value above.
    if (lang_code == "en" || lang_code == "zh")
    {
        set_ui_lang(lang_code == "en" ? UiLang::EN : UiLang::ZH);
        save_ui_lang();
    }

    // Persist every message (including Debug) to a file next to the working
    // directory so a stalled run can be diagnosed after the fact.
    XGDLog::open_log_file(log_path.empty() ? XGDLog::default_log_path() : log_path);

    if (!std::filesystem::exists(in_path)) 
    {
        XGDLog(Error) << "输入路径不存在：" << in_path.string() << XGDLog::Endl;
        return 1;
    }

    InputHelper input_helper(std::filesystem::absolute(in_path), out_directory, output_settings);
    input_helper.process_all();

    for (const auto& failed_input : input_helper.failed_inputs()) 
    {
        XGDLog(Error) << "处理输入失败：" << failed_input.string() << "\n";
    }

    XGDLog() << "全部输入处理结束" << XGDLog::Endl;

    XGDLog::close_log_file();

    return 0;
}

#else // ENABLE_GUI

#include <wx/wx.h>

#include "GUI/MainFrame.h"  

class AppEntry : public wxApp
{
public:
    AppEntry() {};
    ~AppEntry() {};

    virtual bool OnInit();

private:
    MainFrame* frame_{nullptr};
};

#ifdef __WXDEBUG__
// A wx assertion opens a modal "wxWidgets Debug Alert" dialog. On a released
// build that dialog is the only thing the user sees, the run is blocked until
// it is dismissed, and dismissing it with "Stop" kills the process - which
// looks exactly like a crash. Route assertions to the log instead so a buggy
// control call can never again take the whole application down.
static void log_assert_handler(const wxString& file, int line,
                               const wxString& func, const wxString& cond,
                               const wxString& msg)
{
    XGDLog(Error) << "wx 断言：" << cond.ToStdString()
                  << " | " << msg.ToStdString()
                  << " (" << file.ToStdString() << ":" << line
                  << " in " << func.ToStdString() << ")\n";
}
#endif

bool AppEntry::OnInit()
{
    XGDLog::open_log_file(XGDLog::default_log_path());

    // The GUI has no command line of its own (WIN32 subsystem), so the saved
    // choice is the only input. Read it before the frame is built, because
    // every caption is resolved at construction time.
    load_ui_lang();

#ifdef __WXDEBUG__
    wxSetAssertHandler(log_assert_handler);
#endif

    // An exception escaping OnInit terminates the process before the window is
    // ever shown, leaving a log with nothing but the "log start" banner. Catch
    // it and report it instead of dying silently.
    try
    {
        // The layout needs more than 800x600: with 12 rows in the flex grid the
        // bottom settings block (output format / scrub / checkboxes) plus the
        // two progress bars and the status field do not fit, so the window was
        // always cut off at the bottom. Size it to fit the content and let the
        // user maximise from there.
        frame_ = new MainFrame(XGD::NAME, wxPoint(50, 50), wxSize(1000, 760));
    }
    catch (const std::exception& e)
    {
        XGDLog(Error) << "创建主窗口失败：" << e.what() << "\n";
        wxMessageBox("创建主窗口失败：\n" + wxString::FromUTF8(e.what()),
                     XGD::NAME, wxOK | wxICON_ERROR);
        return false;
    }
    catch (...)
    {
        XGDLog(Error) << "创建主窗口失败：未知错误\n";
        wxMessageBox("创建主窗口失败（未知错误）。",
                     XGD::NAME, wxOK | wxICON_ERROR);
        return false;
    }

    XGDLog::set_status_sink_ready(true);
    frame_->Show();
    return true;
}

wxIMPLEMENT_APP(AppEntry);

#endif // ENABLE_GUI
