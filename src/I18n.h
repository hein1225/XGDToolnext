#ifndef _I18N_H_
#define _I18N_H_

#include <filesystem>
#include <string>

// Two-language interface. Every user-visible string is written inline as
// tr("<中文>", "<English>") rather than going through a key table: the call
// site stays readable, and a missing translation is a compile error instead of
// a blank label.
//
// Scope: the GUI controls, its dialogs, and the CLI help. Log lines produced by
// the conversion core stay Chinese - they live in hundreds of call sites across
// the format readers and are not part of the interface.
enum class UiLang
{
    ZH,
    EN
};

UiLang ui_lang();
void set_ui_lang(UiLang lang);

// Picks the string for the current language. Both pointers must be static
// storage (string literals), which is what the call sites pass.
const char* tr(const char* zh, const char* en);

// "zh" / "en", for comparing without pulling in the enum.
const char* ui_lang_code();

// The choice is remembered in XGDToolnext.ini next to the executable so it only has
// to be made once.
std::filesystem::path ui_config_path();
void load_ui_lang();
void save_ui_lang();

#endif // _I18N_H_
