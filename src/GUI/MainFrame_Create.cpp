#include "GUI/MainFrame.h"

void MainFrame::create_frame()
{
    #ifdef WIN32
        wxIcon icon;
        icon.LoadFile("IDI_APP_ICON", wxBITMAP_TYPE_ICO_RESOURCE);
        SetIcon(icon);
    #endif

    // The layout is a fixed 12-row flex grid plus a bottom settings block; it
    // needs roughly 700 px of height. On a 1366x768 laptop, or once the task
    // bar is counted, the bottom row (output format / scrub / checkboxes) was
    // simply cut off with no way to reach it. A scrolled window keeps every
    // control reachable at any window size.
    wxScrolledWindow* panel = new wxScrolledWindow(this, wxID_ANY);
    panel->SetScrollRate(0, 15);
    main_panel_ = panel;

    wxBoxSizer* main_sizer = new wxBoxSizer(wxVERTICAL);

    wxFlexGridSizer* fg_sizer = new wxFlexGridSizer(12, 2, 10, 10);
    fg_sizer->AddGrowableCol(1, 1); 
    fg_sizer->AddGrowableRow(2, 1);

    fg_sizer->Add(make_label(panel, "输入路径：", "Input path:"), 0, wxALIGN_CENTER_VERTICAL | wxALIGN_RIGHT);
    fg_sizer->Add(create_input_picker_box(panel), 1, wxEXPAND);

    fg_sizer->Add(make_label(panel, "输出目录：", "Output directory:"), 1, wxALIGN_CENTER_VERTICAL | wxALIGN_RIGHT);
    fg_sizer->Add(create_output_picker_box(panel), 1, wxEXPAND);

    fg_sizer->Add(make_label(panel, "文件列表：", "Files:"), 2, wxALIGN_TOP | wxALIGN_RIGHT);

    file_list_ = new wxListCtrl(panel, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxLC_REPORT | wxLC_SINGLE_SEL);
    file_list_->InsertColumn(0, XGDT("格式", "Format"), wxLIST_FORMAT_LEFT, 60);
    file_list_->InsertColumn(1, XGDT("文件名", "File name"), wxLIST_FORMAT_LEFT, 600);

    fg_sizer->Add(file_list_, 1, wxEXPAND);

    wxBoxSizer* progress_lables_sizer = new wxBoxSizer(wxVERTICAL);
    wxStaticText* status_label = make_label(panel, "状态：", "Status:");
    wxStaticText* current_progress_label = make_label(panel, "当前进度：", "Current:");
    wxStaticText* total_progress_label = make_label(panel, "总进度：", "Total:");

    progress_lables_sizer->Add(status_label, 0, wxALIGN_RIGHT);
    progress_lables_sizer->AddSpacer(18);
    progress_lables_sizer->Add(current_progress_label, 0, wxALIGN_RIGHT);
    progress_lables_sizer->AddSpacer(18);
    progress_lables_sizer->Add(total_progress_label, 0, wxALIGN_RIGHT);
    progress_lables_sizer->AddSpacer(4);

    fg_sizer->Add(progress_lables_sizer, 0, wxALIGN_BOTTOM);

    wxBoxSizer* bottom_sizer = new wxBoxSizer(wxHORIZONTAL);
    wxBoxSizer* settings_progress_bar_sizer = new wxBoxSizer(wxVERTICAL);
    wxBoxSizer* settings_sizer = new wxBoxSizer(wxHORIZONTAL);

    settings_sizer->Add(create_out_format_radio_box(panel), 0, wxEXPAND);
    settings_sizer->AddSpacer(60);
    settings_sizer->Add(create_out_scrub_radio_box(panel), 0, wxEXPAND);
    settings_sizer->AddSpacer(60);
    settings_sizer->Add(create_out_settings_check_box(panel), 0, wxEXPAND);

    settings_progress_bar_sizer->Add(settings_sizer, 0, wxEXPAND);
    settings_progress_bar_sizer->AddSpacer(10);

    current_progress_bar_ = new wxGauge(panel, wxID_ANY, 100, wxDefaultPosition, wxSize(-1, 25));
    total_progress_bar_ = new wxGauge(panel, wxID_ANY, 100, wxDefaultPosition, wxSize(-1, 25));

    status_field_ = new wxTextCtrl(panel, wxID_ANY, "", wxDefaultPosition, wxDefaultSize, wxTE_READONLY);
    status_field_->SetBackgroundStyle(wxBG_STYLE_ERASE);
    status_field_->ChangeValue(XGDT("空闲", "Idle"));

    settings_progress_bar_sizer->Add(status_field_, 0, wxEXPAND);
    settings_progress_bar_sizer->AddSpacer(10);
    settings_progress_bar_sizer->Add(current_progress_bar_, 0, wxEXPAND);
    settings_progress_bar_sizer->AddSpacer(10);
    settings_progress_bar_sizer->Add(total_progress_bar_, 0, wxEXPAND);

    bottom_sizer->Add(settings_progress_bar_sizer, 1, wxEXPAND);
    bottom_sizer->AddSpacer(10);

    bottom_sizer->Add(create_process_buttons_box(panel), 0, wxALIGN_BOTTOM);

    fg_sizer->Add(bottom_sizer, 10, wxEXPAND);
    fg_sizer->AddSpacer(10);

    wxBoxSizer* footer_sizer = new wxBoxSizer(wxHORIZONTAL);
    footer_sizer->Add(create_info_box(panel), 1, wxALIGN_CENTER_VERTICAL | wxALIGN_LEFT);
    // Horizontal sizer: only vertical alignment is legal here, and the info box
    // above already has proportion 1, so the language box sits at the right edge
    // on its own.
    footer_sizer->Add(create_lang_box(panel), 0, wxALIGN_CENTER_VERTICAL);
    fg_sizer->Add(footer_sizer, 11, wxEXPAND);

    main_sizer->Add(fg_sizer, 1, wxALL | wxEXPAND, 10);

    panel->SetSizer(main_sizer);
    panel->FitInside();
    panel->SetScrollRate(0, 15);

    update_controls_state();
}

wxBoxSizer* MainFrame::create_lang_box(wxWindow* panel)
{
    wxBoxSizer* lang_sizer = new wxBoxSizer(wxHORIZONTAL);

    lang_sizer->Add(make_label(panel, "语言：", "Language:"), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 5);

    wxArrayString choices;
    choices.Add(wxString::FromUTF8("中文"));
    choices.Add("English");

    lang_choice_ = new wxChoice(panel, wxID_ANY, wxDefaultPosition, wxSize(110, -1), choices);
    lang_choice_->SetSelection(ui_lang() == UiLang::EN ? 1 : 0);
    lang_choice_->Bind(wxEVT_CHOICE, &MainFrame::on_lang_changed, this);

    lang_sizer->Add(lang_choice_, 0, wxALIGN_CENTER_VERTICAL);

    return lang_sizer;
}

wxBoxSizer* MainFrame::create_input_picker_box(wxWindow* panel)
{
    wxBoxSizer* input_sizer = new wxBoxSizer(wxHORIZONTAL);
    input_picker_.field = new wxTextCtrl(panel, wxID_ANY, "", wxDefaultPosition, wxDefaultSize, wxTE_READONLY);
    input_picker_.field->SetBackgroundColour(wxColour(250, 250, 250));

    input_sizer->Add(input_picker_.field, 1, wxEXPAND);

    input_picker_.button = make_button(panel, "浏览…", "Browse...");
    set_tooltip(input_picker_.button, "选择要处理的输入文件或目录", "Pick the input files or folder to process");
    input_picker_.button->Bind(wxEVT_BUTTON, &MainFrame::on_pick_input_path, this);

    input_sizer->Add(input_picker_.button, 0, wxLEFT, 5);

    return input_sizer;
}

wxBoxSizer* MainFrame::create_output_picker_box(wxWindow* panel)
{
    wxBoxSizer* output_sizer = new wxBoxSizer(wxHORIZONTAL);
    output_picker_.field = new wxTextCtrl(panel, wxID_ANY, "", wxDefaultPosition, wxDefaultSize, wxTE_READONLY);
    output_picker_.field->SetBackgroundColour(wxColour(250, 250, 250));

    output_sizer->Add(output_picker_.field, 1, wxEXPAND);

    output_picker_.button = make_button(panel, "浏览…", "Browse...");
    set_tooltip(output_picker_.button, "选择保存处理结果的输出目录", "Pick the folder the results are written to");
    output_picker_.button->Bind(wxEVT_BUTTON, &MainFrame::on_pick_output_path, this);

    output_sizer->Add(output_picker_.button, 0, wxLEFT, 5);

    return output_sizer;    
}

wxBoxSizer* MainFrame::create_process_buttons_box(wxWindow* panel)
{
    wxBoxSizer* buttons_sizer = new wxBoxSizer(wxVERTICAL);

    process_buttons_.process = make_button(panel, "开始处理", "Start", wxSize(100, 25));
    process_buttons_.pause = make_button(panel, "暂停", "Pause", wxSize(100, 25));
    process_buttons_.cancel = make_button(panel, "取消", "Cancel", wxSize(100, 25));

    open_log_button_ = make_button(panel, "打开日志", "Open log", wxSize(100, 25));
    set_tooltip(open_log_button_, "打开写入输出目录的日志文件", "Open the log file written to the output directory");
    open_log_button_->Bind(wxEVT_BUTTON, &MainFrame::on_open_log, this);

    set_tooltip(process_buttons_.process, "处理文件列表中的全部文件", "Process every file in the list");
    process_buttons_.process->Bind(wxEVT_BUTTON, &MainFrame::on_process_all, this);

    set_tooltip(process_buttons_.pause, "暂停处理", "Pause processing");
    process_buttons_.pause->Bind(wxEVT_BUTTON, &MainFrame::on_pause_process, this);

    set_tooltip(process_buttons_.cancel, "当前文件处理完成后停止", "Stop after the current file finishes");
    process_buttons_.cancel->Bind(wxEVT_BUTTON, &MainFrame::on_cancel_process, this);

    buttons_sizer->Add(process_buttons_.process, 0, wxEXPAND);
    buttons_sizer->AddSpacer(10);
    buttons_sizer->Add(process_buttons_.pause, 0, wxEXPAND);
    buttons_sizer->AddSpacer(10);
    buttons_sizer->Add(process_buttons_.cancel, 0, wxEXPAND);
    buttons_sizer->AddSpacer(10);
    buttons_sizer->Add(open_log_button_, 0, wxEXPAND);

    return buttons_sizer;
}

wxBoxSizer* MainFrame::create_out_scrub_radio_box(wxWindow* panel)
{
    wxBoxSizer* scrub_rbs_sizer = new wxBoxSizer(wxVERTICAL);
    scrub_rbs_sizer->Add(make_label(panel, "精简：", "Scrub:"), 0, wxALIGN_LEFT);
    scrub_rbs_sizer->AddSpacer(5);

    out_scrub_rbs_.none = make_radio(panel, "无", "None", wxRB_GROUP);
    out_scrub_rbs_.partial = make_radio(panel, "部分", "Partial");
    out_scrub_rbs_.full = make_radio(panel, "完全", "Full");

    set_tooltip(out_scrub_rbs_.none, "不精简，仅在存在时移除视频分区", "No scrubbing; only removes the video partition when present");
    set_tooltip(out_scrub_rbs_.partial, "精简并裁剪输出镜像，移除随机填充数据", "Scrub and trim the image, dropping random padding");
    set_tooltip(out_scrub_rbs_.full, "完全重建输出镜像，可得到最小体积", "Rebuild the image completely for the smallest size");

    scrub_rbs_sizer->Add(out_scrub_rbs_.none, 0, wxEXPAND);
    scrub_rbs_sizer->Add(out_scrub_rbs_.partial, 0, wxEXPAND);
    scrub_rbs_sizer->Add(out_scrub_rbs_.full, 0, wxEXPAND);

    return scrub_rbs_sizer;
}

wxBoxSizer* MainFrame::create_out_settings_check_box(wxWindow* panel)
{
    wxBoxSizer* out_settings_sizer = new wxBoxSizer(wxVERTICAL);
    out_settings_sizer->Add(make_label(panel, "设置：", "Settings:"), 0, wxALIGN_LEFT);
    out_settings_sizer->AddSpacer(5);

    out_settings_cbs_.split = make_check(panel, "分割 XISO", "Split XISO");
    out_settings_cbs_.attach_xbe = make_check(panel, "生成附加 XBE", "Generate attach XBE");
    out_settings_cbs_.allowed_media_xbe = make_check(panel, "允许媒体 XBE 补丁", "Allowed media XBE patch");
    out_settings_cbs_.rename_xbe = make_check(panel, "重命名 XBE 标题", "Rename XBE title");
    out_settings_cbs_.offline_mode = make_check(panel, "离线模式", "Offline mode");

    set_tooltip(out_settings_cbs_.split, "XISO 超出初代 Xbox 限制时进行分割", "Split the XISO when it exceeds the OG Xbox limit");
    set_tooltip(out_settings_cbs_.attach_xbe, "随输出文件一并生成附加 XBE", "Generate an attach XBE alongside the output");
    set_tooltip(out_settings_cbs_.allowed_media_xbe, "修补输出 XBE 中的允许媒体字段", "Patch the allowed media field in the output XBE");
    set_tooltip(out_settings_cbs_.rename_xbe, "用数据库中的标题替换输出 XBE 的标题字段", "Replace the output XBE title with the database name");
    set_tooltip(out_settings_cbs_.offline_mode, "禁用联网功能，文件命名会不够准确", "Disable online features; file naming will be less accurate");

    out_settings_sizer->Add(out_settings_cbs_.split, 0, wxEXPAND);
    out_settings_sizer->Add(out_settings_cbs_.attach_xbe, 0, wxEXPAND);
    out_settings_sizer->Add(out_settings_cbs_.allowed_media_xbe, 0, wxEXPAND);
    out_settings_sizer->Add(out_settings_cbs_.rename_xbe, 0, wxEXPAND);
    out_settings_sizer->Add(out_settings_cbs_.offline_mode, 0, wxEXPAND);

    return out_settings_sizer;
}

wxBoxSizer* MainFrame::create_out_format_radio_box(wxWindow* panel)
{
    wxBoxSizer* out_format_sizer = new wxBoxSizer(wxVERTICAL);

    out_format_sizer->Add(make_label(panel, "输出格式：", "Output format:"), 0, wxALIGN_LEFT);
    out_format_sizer->AddSpacer(5);

    wxBoxSizer* out_format_rbox = new wxBoxSizer(wxHORIZONTAL);
    wxBoxSizer* out_format_rbox_1 = new wxBoxSizer(wxVERTICAL);
    wxBoxSizer* out_format_rbox_2 = new wxBoxSizer(wxVERTICAL);

    out_format_rbs_.iso     = new wxRadioButton(panel, wxID_ANY, "XISO", wxDefaultPosition, wxDefaultSize, wxRB_GROUP);
    out_format_rbs_.god     = new wxRadioButton(panel, wxID_ANY, "GoD");
    out_format_rbs_.cci     = new wxRadioButton(panel, wxID_ANY, "CCI");
    out_format_rbs_.cso     = new wxRadioButton(panel, wxID_ANY, "CSO");
    out_format_rbs_.zar     = new wxRadioButton(panel, wxID_ANY, "ZAR");
    out_format_rbs_.extract = make_radio(panel, "提取（解压出XEX）", "Extract (unpack to XEX)");

    auto_format_rbs_.ogxbox  = make_radio(panel, "初代 Xbox", "OG Xbox");
    auto_format_rbs_.xbox360 = new wxRadioButton(panel, wxID_ANY, "Xbox 360");
    auto_format_rbs_.xemu    = new wxRadioButton(panel, wxID_ANY, "Xemu");
    auto_format_rbs_.xenia   = new wxRadioButton(panel, wxID_ANY, "Xenia");

    set_tooltip(out_format_rbs_.iso, "创建 XISO 镜像", "Create an XISO image");
    set_tooltip(out_format_rbs_.god, "创建 Games on Demand 镜像", "Create a Games on Demand image");
    set_tooltip(out_format_rbs_.cci, "创建 CCI 压缩包", "Create a CCI archive");
    set_tooltip(out_format_rbs_.cso, "创建 CSO 压缩包", "Create a CSO archive");
    set_tooltip(out_format_rbs_.zar, "创建 ZAR 压缩包", "Create a ZAR archive");

    set_tooltip(out_format_rbs_.extract, "把所有文件提取到目录，Xbox 360 游戏即解压出 default.xex",
                "Extract every file to a folder; an Xbox 360 game unpacks to default.xex");
    set_tooltip(auto_format_rbs_.ogxbox, "自动选择适用于初代 Xbox 的格式与设置", "Pick the format and settings suited to the OG Xbox");
    set_tooltip(auto_format_rbs_.xbox360, "自动选择适用于 Xbox 360 的格式与设置", "Pick the format and settings suited to Xbox 360");
    set_tooltip(auto_format_rbs_.xemu, "自动选择适用于 Xemu 的格式与设置", "Pick the format and settings suited to Xemu");
    set_tooltip(auto_format_rbs_.xenia, "自动选择适用于 Xenia 的格式与设置", "Pick the format and settings suited to Xenia");

    out_format_rbox_1->Add(out_format_rbs_.iso, 0, wxEXPAND);
    out_format_rbox_1->Add(out_format_rbs_.god, 0, wxEXPAND);
    out_format_rbox_1->Add(out_format_rbs_.cci, 0, wxEXPAND);
    out_format_rbox_1->Add(out_format_rbs_.cso, 0, wxEXPAND);
    out_format_rbox_1->Add(out_format_rbs_.zar, 0, wxEXPAND);
    out_format_rbox_1->Add(out_format_rbs_.extract, 0, wxEXPAND);

    out_format_rbox_2->Add(auto_format_rbs_.ogxbox, 0, wxEXPAND);
    out_format_rbox_2->Add(auto_format_rbs_.xbox360, 0, wxEXPAND);
    out_format_rbox_2->Add(auto_format_rbs_.xemu, 0, wxEXPAND);
    out_format_rbox_2->Add(auto_format_rbs_.xenia, 0, wxEXPAND);
    
    out_format_rbox->Add(out_format_rbox_1, 0, wxEXPAND);
    out_format_rbox->AddSpacer(10);
    out_format_rbox->Add(out_format_rbox_2, 0, wxEXPAND);
    out_format_sizer->Add(out_format_rbox, 0, wxEXPAND);

    out_format_rbs_.extract->Bind(wxEVT_RADIOBUTTON, [this](wxCommandEvent&) { update_controls_state(); });
    out_format_rbs_.iso->Bind(wxEVT_RADIOBUTTON, [this](wxCommandEvent&) { update_controls_state(); });
    out_format_rbs_.god->Bind(wxEVT_RADIOBUTTON, [this](wxCommandEvent&) { update_controls_state(); });
    out_format_rbs_.cci->Bind(wxEVT_RADIOBUTTON, [this](wxCommandEvent&) { update_controls_state(); });
    out_format_rbs_.cso->Bind(wxEVT_RADIOBUTTON, [this](wxCommandEvent&) { update_controls_state(); });
    out_format_rbs_.zar->Bind(wxEVT_RADIOBUTTON, [this](wxCommandEvent&) { update_controls_state(); });

    auto_format_rbs_.ogxbox->Bind(wxEVT_RADIOBUTTON, [this](wxCommandEvent&) { update_controls_state(); });
    auto_format_rbs_.xbox360->Bind(wxEVT_RADIOBUTTON, [this](wxCommandEvent&) { update_controls_state(); });
    auto_format_rbs_.xemu->Bind(wxEVT_RADIOBUTTON, [this](wxCommandEvent&) { update_controls_state(); });
    auto_format_rbs_.xenia->Bind(wxEVT_RADIOBUTTON, [this](wxCommandEvent&) { update_controls_state(); });

    return out_format_sizer;
}

wxBoxSizer* MainFrame::create_info_box(wxWindow* panel)
{
    wxBoxSizer* wo_sizer = new wxBoxSizer(wxHORIZONTAL);
    wxStaticText* version_label = new wxStaticText(panel, wxID_ANY, wxString("v") + XGD::VERSION);
    wxStaticText* wo_label = make_label(panel, " | 作者 WiredOpposite：", " | By WiredOpposite: ");
    wxHyperlinkCtrl* wo_link = new wxHyperlinkCtrl(panel, wxID_ANY, "wiredopposite.com", "https://wiredopposite.com");
    wxStaticText* wo_text = new wxStaticText(panel, wxID_ANY, " | GitHub: ");
    wxHyperlinkCtrl* wo_github_link = new wxHyperlinkCtrl(panel, wxID_ANY, "hein1225/XGDToolnext", "https://github.com/hein1225/XGDToolnext");
    
    wo_sizer->Add(version_label, 0, wxALIGN_CENTER_VERTICAL);
    wo_sizer->Add(wo_label, 0, wxALIGN_CENTER_VERTICAL);
    wo_sizer->Add(wo_link, 0, wxALIGN_CENTER_VERTICAL);
    wo_sizer->Add(wo_text, 0, wxALIGN_CENTER_VERTICAL);
    wo_sizer->Add(wo_github_link, 0, wxALIGN_CENTER_VERTICAL);

    return wo_sizer;
}
