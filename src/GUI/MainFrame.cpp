#include <chrono>

#include "GUI/MainFrame.h"

wxDEFINE_EVENT(wxEVT_UPDATE_CURRENT_PROGRESS, wxThreadEvent);
wxDEFINE_EVENT(wxEVT_UPDATE_TOTAL_PROGRESS, wxThreadEvent);
wxDEFINE_EVENT(wxEVT_THREAD_COMPLETED, wxThreadEvent);
wxDEFINE_EVENT(wxEVT_UPDATE_CURRENT_STAGE, wxThreadEvent);

wxBEGIN_EVENT_TABLE(MainFrame, wxFrame)
    EVT_BUTTON(wxID_ANY, MainFrame::on_process_all)
    EVT_BUTTON(wxID_ANY, MainFrame::on_cancel_process)
    EVT_THREAD(wxEVT_UPDATE_CURRENT_PROGRESS, MainFrame::on_update_current_progress)
    EVT_THREAD(wxEVT_UPDATE_TOTAL_PROGRESS, MainFrame::on_update_total_progress)
    EVT_THREAD(wxEVT_THREAD_COMPLETED, MainFrame::on_thread_completed)
    EVT_THREAD(wxEVT_UPDATE_CURRENT_STAGE, MainFrame::on_update_current_stage)
wxEND_EVENT_TABLE()

wxGauge* MainFrame::current_progress_bar_ = nullptr;

MainFrame::MainFrame(const wxString& title, const wxPoint& pos, const wxSize& size)
    : wxFrame(nullptr, wxID_ANY, title, pos, size) 
{
    create_frame();
    update_button_states();
    update_controls_state();

    Bind(wxEVT_UPDATE_CURRENT_PROGRESS, &MainFrame::on_update_current_progress, this);
    Bind(wxEVT_UPDATE_TOTAL_PROGRESS, &MainFrame::on_update_total_progress, this);
    Bind(wxEVT_THREAD_COMPLETED, &MainFrame::on_thread_completed, this);
    Bind(wxEVT_UPDATE_CURRENT_STAGE, &MainFrame::on_update_current_stage, this);
}

void MainFrame::stop_all_processing()
{
    if (current_status_ != Status::IDLE && input_helper_) 
    {
        input_helper_->cancel_processing();
    }

    if (processing_thread_ && processing_thread_->joinable())
    {
        processing_thread_->join();
        processing_thread_.reset();
    }
}

MainFrame::~MainFrame()
{
    stop_all_processing();
}

void MainFrame::on_pause_process(wxCommandEvent& event)
{
    current_status_ = current_status_ == Status::PAUSED ? Status::PROCESSING : Status::PAUSED;
    process_buttons_.pause->SetLabel(current_status_ == Status::PAUSED ? XGDT("继续", "Resume") : XGDT("暂停", "Pause"));

    if (current_status_ == Status::PAUSED)
    {
        stored_status_ = status_field_->GetValue().ToStdString();
        status_field_->ChangeValue(XGDT("已暂停", "Paused"));

        if (input_helper_)
        {
            input_helper_->pause_processing();
        }
    }
    else
    {
        // Compare against both languages: the field holds whichever text was
        // written when the pause happened.
        const wxString current = status_field_->GetValue();
        if (current == XGDT("已暂停", "Paused")) // status field was not updated by the processing thread
        {
            status_field_->ChangeValue(wxString::FromUTF8(stored_status_));
        }

        if (input_helper_)
        {
            input_helper_->resume_processing();
        }
    }
}

void MainFrame::on_cancel_process(wxCommandEvent& event)
{
    if (current_status_ == Status::PAUSED)
    {
        input_helper_->resume_processing();
    }
    else if (current_status_ != Status::PROCESSING)
    {
        return;
    }

    current_status_ = Status::CANCELED;
    
    if (input_helper_)
    {
        input_helper_->cancel_processing();
    }
}

void MainFrame::on_process_all(wxCommandEvent& event)
{
    if (input_paths_.empty())
    {
        wxLogMessage(XGDT("未选择输入文件", "No input file selected"));
        return;
    }

    if (output_path_.empty())
    {
        wxLogMessage(XGDT("未选择输出目录", "No output directory selected"));
        return;
    }

    input_helper_.reset();

    // Put the log next to the output so a user reporting a problem only has to
    // look in one place, and re-open it per run so each batch gets its own file
    // instead of appending forever.
    {
        std::error_code ec;
        std::filesystem::path log_dir = output_path_;
        if (!std::filesystem::exists(log_dir, ec))
        {
            std::filesystem::create_directories(log_dir, ec);
        }
        XGDLog::open_log_file(log_dir / "XGDToolnext.log");
    }

    // The status bar only shows the latest line, so keep the full Debug trail
    // in the file. Console output is unaffected in GUI builds.
    XGDLog::set_log_level(LogLevel::Debug);

    log_output_settings(parse_ui_settings());

    try
    {
        input_helper_ = std::make_unique<InputHelper>(input_paths_, output_path_, parse_ui_settings());
    }
    catch (const std::exception& e)
    {
        XGDLog(Error) << "读取输入失败：" << e.what() << "\n";
        wxLogMessage(XGDT("读取所选输入失败：\n", "Failed to read the selected input:\n") + wxString::FromUTF8(e.what()));
        input_helper_.reset();
        return;
    }
    catch (...)
    {
        XGDLog(Error) << "读取输入失败：未知错误\n";
        wxLogMessage(XGDT("读取所选输入失败（未知错误）。", "Failed to read the selected input (unknown error)."));
        input_helper_.reset();
        return;
    }

    if (input_helper_->input_infos().empty())
    {
        wxLogMessage(XGDT("所选输入路径中未找到有效文件", "No usable file found in the selected input path"));
        input_helper_.reset();
        return;
    }

    status_field_->ChangeValue(XGDT("正在读取输入文件", "Reading input files"));

    total_progress_bar_->SetRange(input_helper_->input_infos().size());
    total_progress_bar_->SetValue(0);

    current_status_ = Status::PROCESSING;
    update_button_states();
    
    processing_thread_ = std::make_unique<std::thread>(&MainFrame::process_files, this);
}

void MainFrame::process_files()
{
    uint64_t total = input_helper_->input_infos().size();
    uint64_t progress = 0;

    for (const auto& input_info : input_helper_->input_infos())
    {
        // process_single() catches XGDException and std::exception, but an
        // escaping exception on a std::thread calls std::terminate and closes
        // the window with no trace. Keep the run alive and log it instead.
        try
        {
            input_helper_->process_single(input_info);
        }
        catch (const std::exception& e)
        {
            XGDLog(Error) << "处理过程中出现未捕获的错误：" << e.what() << "\n";
        }
        catch (...)
        {
            XGDLog(Error) << "处理过程中出现未捕获的未知错误\n";
        }
        progress++;

        wxThreadEvent* total_progress_event = new wxThreadEvent(wxEVT_UPDATE_TOTAL_PROGRESS);
        total_progress_event->SetPayload(std::make_pair(progress, total));
        wxQueueEvent(this, total_progress_event);
    }

    wxThreadEvent* thread_completed_event = new wxThreadEvent(wxEVT_THREAD_COMPLETED);
    wxQueueEvent(this, thread_completed_event);
}

void MainFrame::on_thread_completed(wxThreadEvent& event)
{
    if (processing_thread_ && processing_thread_->joinable())
    {
        processing_thread_->join();
        processing_thread_.reset();
    }

    status_field_->ChangeValue(XGDT("处理完成", "Finished"));

    if (input_helper_->failed_inputs().size() > 0)
    {
        for (const auto& failed_input : input_helper_->failed_inputs())
        {
            wxLogMessage(XGDT("处理输入失败：", "Failed to process input: ") + wxString(failed_input.string()));
        }

        if (current_status_ == Status::CANCELED)
        {
            status_field_->ChangeValue(XGDT("处理已取消", "Cancelled"));
        }
    }

    current_status_ = Status::IDLE;

    update_button_states();
    update_current_progress_bar(100, 100);

    total_progress_bar_->SetRange(1);
    total_progress_bar_->SetValue(1);

    input_helper_.reset();
}

void MainFrame::on_pick_input_path(wxCommandEvent& event)
{
    wxString choices[] = { XGDT("选择文件", "Select files"), XGDT("选择目录", "Select a folder") };
    int choice = wxGetSingleChoiceIndex(XGDT("请选择输入类型：", "Choose the input type:"),
                                       XGDT("选择", "Choose"), 2, choices, this);

    file_list_->DeleteAllItems();
    input_picker_.field->Clear();
    input_paths_.clear();
    input_helper_.reset();

    if (choice == 0)
    {
        wxString wildcard = XGDT("Xbox 镜像文件 (*.iso;*.cci;*.cso;*.zar;)|*.iso;*.cci;*.cso;*.zar;|所有文件 (*.*)|*.*",
                                 "Xbox images (*.iso;*.cci;*.cso;*.zar;)|*.iso;*.cci;*.cso;*.zar;|All files (*.*)|*.*");
        wxFileDialog open_file_dialog(this, XGDT("选择文件", "Select files"), "", "", wildcard, wxFD_OPEN | wxFD_FILE_MUST_EXIST | wxFD_MULTIPLE);

        if (open_file_dialog.ShowModal() == wxID_OK)
        {
            wxArrayString file_paths;
            open_file_dialog.GetPaths(file_paths);

            for (const auto& file_path : file_paths)
            {
                input_picker_.field->AppendText(file_path + "\n"); 
                input_paths_.push_back(std::filesystem::path(file_path.ToStdString()));
            }
        }
    }
    else if (choice == 1)
    {
        wxDirDialog open_dir_dialog(this, XGDT("选择目录", "Select a folder"), "", wxDD_DEFAULT_STYLE | wxDD_DIR_MUST_EXIST);

        if (open_dir_dialog.ShowModal() == wxID_OK)
        {
            wxString dir_path = open_dir_dialog.GetPath();
            input_picker_.field->SetValue(dir_path);
            input_paths_.push_back(dir_path.ToStdString());
        }
    }

    if (input_paths_.empty())
    {
        return;
    }

    // Building the input list touches the filesystem, the GoD data files and the
    // XISO directory tree, and none of that is wrapped by the worker thread's
    // try/catch: an exception escaping a wx event handler terminates the process
    // with no message, which is what "pick a GoD folder and it disappears"
    // looked like. Report it as a dialog instead.
    try
    {
        input_helper_ = std::make_unique<InputHelper>(input_paths_, "", OutputSettings());
    }
    catch (const std::exception& e)
    {
        XGDLog(Error) << "读取输入失败：" << e.what() << "\n";
        wxLogMessage(XGDT("读取所选输入失败：\n", "Failed to read the selected input:\n") + wxString::FromUTF8(e.what()));
        input_paths_.clear();
        input_helper_.reset();
        return;
    }
    catch (...)
    {
        XGDLog(Error) << "读取输入失败：未知错误\n";
        wxLogMessage(XGDT("读取所选输入失败（未知错误）。", "Failed to read the selected input (unknown error)."));
        input_paths_.clear();
        input_helper_.reset();
        return;
    }

    if (input_helper_->input_infos().empty())
    {
        wxLogMessage(XGDT("所选输入路径中未找到有效文件", "No usable file found in the selected input path"));
        return;
    }

    for (const auto& input_info : input_helper_->input_infos())
    {
        long item_index = file_list_->InsertItem(file_list_->GetItemCount(), get_file_type_string(input_info.file_type));
        file_list_->SetItem(item_index, 1, input_info.paths.front().filename().string());
    }
}

void MainFrame::on_pick_output_path(wxCommandEvent& event)
{
    wxDirDialog open_dir_dialog(this, XGDT("选择 GoD／游戏／批处理目录", "Choose the GoD / game / batch folder"), "", wxDD_DEFAULT_STYLE | wxDD_DIR_MUST_EXIST);

    if (open_dir_dialog.ShowModal() == wxID_OK)
    {
        wxString dir_path = open_dir_dialog.GetPath();
        output_picker_.field->Clear();
        output_picker_.field->SetValue(dir_path);
        output_path_ = std::filesystem::path(dir_path.ToStdString());
    }
}

void MainFrame::update_progress_bar(uint64_t progress, uint64_t total)
{
    wxThreadEvent* event = new wxThreadEvent(wxEVT_UPDATE_CURRENT_PROGRESS);
    event->SetPayload(std::make_pair(progress, total));
    wxQueueEvent(wxTheApp->GetTopWindow(), event);
}

void MainFrame::on_open_log(wxCommandEvent& event)
{
    std::filesystem::path log_path = XGDLog::log_file_path();

    if (log_path.empty())
    {
        log_path = XGDLog::default_log_path();
    }

    std::error_code ec;
    if (!std::filesystem::exists(log_path, ec))
    {
        wxLogMessage(XGDT("还没有日志文件。开始处理时会在输出目录中创建。",
                          "There is no log file yet. One is created in the output directory when processing starts."));
        return;
    }

    wxLaunchDefaultApplication(wxString(log_path.wstring()));
}

void MainFrame::on_lang_changed(wxCommandEvent& event)
{
    // Processing a 6 GB image takes minutes; rebuilding the labels mid-run is
    // safe (they are plain controls), but the choice is not persisted until the
    // user is idle, so an accidental click does not rewrite the ini during a
    // long batch.
    const UiLang selected = lang_choice_->GetSelection() == 1 ? UiLang::EN : UiLang::ZH;
    if (selected == ui_lang())
    {
        return;
    }

    set_ui_lang(selected);
    save_ui_lang();
    apply_language();
}

void MainFrame::update_current_progress_bar(uint64_t progress, uint64_t total)
{
    if (!current_progress_bar_) 
    {
        return;
    }

    double percentage = static_cast<double>(progress) / static_cast<double>(total) * 100.0;
    auto gauge_range = current_progress_bar_->GetRange();
    int gauge_value = static_cast<int>(percentage / 100.0 * gauge_range);

    if (gauge_value < 0) 
    {
        gauge_value = 0;
    } 
    else if (gauge_value > gauge_range) 
    {
        gauge_value = gauge_range;
    }

    current_progress_bar_->SetValue(gauge_value);
}

void MainFrame::on_update_current_progress(wxThreadEvent& event)
{
    auto data = event.GetPayload<std::pair<uint64_t, uint64_t>>();
    uint64_t progress = data.first;
    uint64_t total = data.second;

    update_current_progress_bar(progress, total);
}

void MainFrame::on_update_total_progress(wxThreadEvent& event)
{
    auto data = event.GetPayload<std::pair<uint64_t, uint64_t>>();
    uint64_t progress = data.first;
    uint64_t total = data.second;

    if (total_progress_bar_) 
    {
        total_progress_bar_->SetRange(total);
        total_progress_bar_->SetValue(progress);
    }
}

void MainFrame::update_status_field(const std::string status)
{
    wxThreadEvent* event = new wxThreadEvent(wxEVT_UPDATE_CURRENT_STAGE);
    event->SetPayload(status);
    wxQueueEvent(wxTheApp->GetTopWindow(), event);
}

void MainFrame::on_update_current_stage(wxThreadEvent& event)
{
    auto data = event.GetPayload<std::string>();
    status_field_->ChangeValue(wxString::FromUTF8(data));
}

std::string MainFrame::get_file_type_string(FileType type)
{
    switch (type)
    {
        case FileType::ISO:
            return "ISO";
        case FileType::GoD:
            return "GoD";
        case FileType::CCI:
            return "CCI";
        case FileType::CSO:
            return "CSO";
        case FileType::ZAR:
            return "ZAR";
        case FileType::DIR:
            return "DIR";
        case FileType::XBE:
            return "XBE";
        default:
            return "未知";
    }
}

void MainFrame::update_controls_state()
{
    bool enable_scrub_options = out_format_rbs_.iso->GetValue() || out_format_rbs_.god->GetValue() || out_format_rbs_.cci->GetValue() || out_format_rbs_.cso->GetValue();
    out_scrub_rbs_.none->Enable(enable_scrub_options);
    out_scrub_rbs_.partial->Enable(enable_scrub_options);
    out_scrub_rbs_.full->Enable(enable_scrub_options);
    if (!enable_scrub_options)
    {
        out_scrub_rbs_.none->SetValue(true);
    }

    bool enable_split_option = out_format_rbs_.iso->GetValue();
    out_settings_cbs_.split->Enable(enable_split_option);
    if (!enable_split_option)
    {
        out_settings_cbs_.split->SetValue(false);
    }

    bool enable_attach_xbe_option = out_format_rbs_.iso->GetValue() || out_format_rbs_.cci->GetValue() || out_format_rbs_.cso->GetValue();
    out_settings_cbs_.attach_xbe->Enable(enable_attach_xbe_option);
    if (!enable_attach_xbe_option)
    {
        out_settings_cbs_.attach_xbe->SetValue(false);
    }

    bool allowed_media_patch = out_format_rbs_.extract->GetValue();
    out_settings_cbs_.allowed_media_xbe->Enable(allowed_media_patch);
    if (!allowed_media_patch)
    {
        out_settings_cbs_.allowed_media_xbe->SetValue(false);
    }

    bool enable_rename_xbe_option = out_format_rbs_.extract->GetValue();
    out_settings_cbs_.rename_xbe->Enable(enable_rename_xbe_option);
    if (!enable_rename_xbe_option)
    {
        out_settings_cbs_.rename_xbe->SetValue(false);
    }
}

void MainFrame::update_button_states()
{
    bool processing = current_status_ == Status::PROCESSING;
    bool paused = current_status_ == Status::PAUSED;

    process_buttons_.pause->SetLabel(!paused ? XGDT("暂停", "Pause") : XGDT("继续", "Resume"));

    process_buttons_.process->Enable(!processing);
    process_buttons_.pause->Enable(processing);    
    process_buttons_.cancel->Enable(processing);
    
    input_picker_.button->Enable(!processing);
    output_picker_.button->Enable(!processing);

    out_format_rbs_.iso->Enable(!processing);
    out_format_rbs_.god->Enable(!processing);
    out_format_rbs_.cci->Enable(!processing);
    out_format_rbs_.cso->Enable(!processing);
    out_format_rbs_.zar->Enable(!processing);
    out_format_rbs_.extract->Enable(!processing);

    auto_format_rbs_.ogxbox->Enable(!processing);
    auto_format_rbs_.xbox360->Enable(!processing);
    auto_format_rbs_.xemu->Enable(!processing);
    auto_format_rbs_.xenia->Enable(!processing);

    out_scrub_rbs_.none->Enable(!processing);
    out_scrub_rbs_.partial->Enable(!processing);
    out_scrub_rbs_.full->Enable(!processing);

    out_settings_cbs_.split->Enable(!processing);
    out_settings_cbs_.attach_xbe->Enable(!processing);
    out_settings_cbs_.allowed_media_xbe->Enable(!processing);
    out_settings_cbs_.rename_xbe->Enable(!processing);
    out_settings_cbs_.offline_mode->Enable(!processing);
}

OutputSettings MainFrame::parse_ui_settings()
{
    OutputSettings output_settings;

    if (out_format_rbs_.iso->GetValue())
    {
        output_settings.file_type = FileType::ISO;
    }
    else if (out_format_rbs_.god->GetValue())
    {
        output_settings.file_type = FileType::GoD;
    }
    else if (out_format_rbs_.cci->GetValue())
    {
        output_settings.file_type = FileType::CCI;
    }
    else if (out_format_rbs_.cso->GetValue())
    {
        output_settings.file_type = FileType::CSO;
    }
    else if (out_format_rbs_.zar->GetValue())
    {
        output_settings.file_type = FileType::ZAR;
    }
    else if (out_format_rbs_.extract->GetValue())
    {
        output_settings.file_type = FileType::DIR;
    }
    else if (auto_format_rbs_.ogxbox->GetValue())
    {
        output_settings.auto_format = AutoFormat::OGXBOX;
    }
    else if (auto_format_rbs_.xbox360->GetValue())
    {
        output_settings.auto_format = AutoFormat::XBOX360;
    }
    else if (auto_format_rbs_.xemu->GetValue())
    {
        output_settings.auto_format = AutoFormat::XEMU;
    }
    else if (auto_format_rbs_.xenia->GetValue())
    {
        output_settings.auto_format = AutoFormat::XENIA;
    }

    if (out_scrub_rbs_.none->GetValue())
    {
        output_settings.scrub_type = ScrubType::NONE;
    }
    else if (out_scrub_rbs_.partial->GetValue())
    {
        output_settings.scrub_type = ScrubType::PARTIAL;
    }
    else if (out_scrub_rbs_.full->GetValue())
    {
        output_settings.scrub_type = ScrubType::FULL;
    }

    output_settings.split = out_settings_cbs_.split->GetValue();
    output_settings.attach_xbe = out_settings_cbs_.attach_xbe->GetValue();
    output_settings.allowed_media_patch = out_settings_cbs_.allowed_media_xbe->GetValue();
    output_settings.rename_xbe = out_settings_cbs_.rename_xbe->GetValue();
    output_settings.offline_mode = out_settings_cbs_.offline_mode->GetValue();

    return output_settings;
}
