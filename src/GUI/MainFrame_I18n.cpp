#include "GUI/MainFrame.h"

// Helpers for the bilingual UI. They exist so a control's caption is written
// once, in both languages, at the place it is created - and so the caption can
// be re-applied later when the user flips the language, without rebuilding the
// frame.

void MainFrame::remember(wxWindow* window, const char* zh, const char* en, bool tooltip)
{
    if (!window)
    {
        return;
    }

    Translatable entry;
    entry.window = window;
    entry.zh = wxString::FromUTF8(zh);
    entry.en = wxString::FromUTF8(en);
    entry.tooltip = tooltip;
    translatables_.push_back(entry);
}

wxStaticText* MainFrame::make_label(wxWindow* parent, const char* zh, const char* en)
{
    wxStaticText* label = new wxStaticText(parent, wxID_ANY, XGDT(zh, en),
                                           wxDefaultPosition, wxDefaultSize, wxALIGN_LEFT);
    remember(label, zh, en, false);
    return label;
}

wxRadioButton* MainFrame::make_radio(wxWindow* parent, const char* zh, const char* en, long style)
{
    wxRadioButton* button = new wxRadioButton(parent, wxID_ANY, XGDT(zh, en),
                                              wxDefaultPosition, wxDefaultSize, style);
    remember(button, zh, en, false);
    return button;
}

wxCheckBox* MainFrame::make_check(wxWindow* parent, const char* zh, const char* en)
{
    wxCheckBox* box = new wxCheckBox(parent, wxID_ANY, XGDT(zh, en));
    remember(box, zh, en, false);
    return box;
}

wxButton* MainFrame::make_button(wxWindow* parent, const char* zh, const char* en,
                                 const wxSize& size)
{
    wxButton* button = new wxButton(parent, wxID_ANY, XGDT(zh, en), wxDefaultPosition, size);
    remember(button, zh, en, false);
    return button;
}

void MainFrame::set_tooltip(wxWindow* window, const char* zh, const char* en)
{
    if (!window)
    {
        return;
    }
    window->SetToolTip(XGDT(zh, en));
    remember(window, zh, en, true);
}

void MainFrame::apply_language()
{
    for (const auto& entry : translatables_)
    {
        if (!entry.window)
        {
            continue;
        }

        const wxString& text = ui_lang() == UiLang::EN ? entry.en : entry.zh;
        if (entry.tooltip)
        {
            entry.window->SetToolTip(text);
        }
        else
        {
            // Everything registered here is a wxStaticText, wxRadioButton,
            // wxCheckBox or wxButton - all of which take SetLabel. A wxTextCtrl
            // is deliberately never registered: SetLabel on one asserts in a
            // debug build and opens a modal that blocks the process.
            entry.window->SetLabel(text);
        }
    }

    // The list columns are not windows and are not covered by the loop above.
    if (file_list_)
    {
        wxListItem column;
        column.SetMask(wxLIST_MASK_TEXT);

        column.SetId(0);
        column.SetText(XGDT("格式", "Format"));
        file_list_->SetColumn(0, column);

        column.SetId(1);
        column.SetText(XGDT("文件名", "File name"));
        file_list_->SetColumn(1, column);
        file_list_->SetColumnWidth(0, 60);
        file_list_->SetColumnWidth(1, 600);
    }

    // The pause button's caption depends on the run state, so only that one
    // label needs the state machine's help.
    if (process_buttons_.pause)
    {
        const bool paused = current_status_ == Status::PAUSED;
        process_buttons_.pause->SetLabel(paused ? XGDT("继续", "Resume") : XGDT("暂停", "Pause"));
    }

    // The status field holds either a transient state word or the latest log
    // line from the worker. Only translate the words; leave log lines alone.
    // The comparison must name both spellings literally: the language has
    // already been switched by the time this runs, so XGDT() would return the
    // new text and never match the old one.
    if (status_field_)
    {
        struct StateText { const char* zh; const char* en; };
        static const StateText states[] = {
            { "空闲", "Idle" },
            { "已暂停", "Paused" },
            { "处理完成", "Finished" },
            { "处理已取消", "Cancelled" },
            { "正在读取输入文件", "Reading input files" },
        };

        const wxString current = status_field_->GetValue();
        for (const auto& state : states)
        {
            if (current == wxString::FromUTF8(state.zh) || current == state.en)
            {
                status_field_->ChangeValue(XGDT(state.zh, state.en));
                break;
            }
        }
    }

    // Deliberately no update_controls_state() / update_button_states() here:
    // those also reset checkbox values and enablement as a side effect of
    // enforcing the per-format rules, which would silently discard whatever the
    // user had already picked. Changing the language must only change words.
    // Changing the language can change the natural width of every caption
    // ("Output directory:" is wider than "输出目录："), so the scroll range has to
    // be recomputed. FitInside() only exists on wxScrolledWindow.
    Layout();
    if (main_panel_)
    {
        main_panel_->Layout();
        main_panel_->FitInside();
    }
}
