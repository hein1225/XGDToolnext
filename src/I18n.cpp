#include <fstream>
#include <string>

#include "I18n.h"

namespace {

UiLang g_lang = UiLang::ZH;

constexpr const char* INI_KEY = "language=";

// Same directory the log file defaults to: the working directory of the
// executable. Keeping the ini beside the exe means a portable copy carries its
// language choice with it.
std::filesystem::path exe_dir()
{
    std::error_code ec;
    auto dir = std::filesystem::current_path(ec);
    if (ec)
    {
        return std::filesystem::path(".");
    }
    return dir;
}

} // namespace

UiLang ui_lang()
{
    return g_lang;
}

void set_ui_lang(UiLang lang)
{
    g_lang = lang;
}

const char* tr(const char* zh, const char* en)
{
    return g_lang == UiLang::EN ? en : zh;
}

const char* ui_lang_code()
{
    return g_lang == UiLang::EN ? "en" : "zh";
}

std::filesystem::path ui_config_path()
{
    return exe_dir() / "XGDToolnext.ini";
}

void load_ui_lang()
{
    std::ifstream in(ui_config_path());
    if (!in.is_open())
    {
        return;
    }

    std::string line;
    while (std::getline(in, line))
    {
        if (line.rfind(INI_KEY, 0) == 0)
        {
            std::string value = line.substr(std::string(INI_KEY).size());
            if (value == "en")
            {
                g_lang = UiLang::EN;
            }
            else if (value == "zh")
            {
                g_lang = UiLang::ZH;
            }
            return;
        }
    }
}

void save_ui_lang()
{
    // Rewrite the whole file: it holds nothing but the language today, and a
    // partial rewrite of an unknown file is more risk than it is worth.
    std::ofstream out(ui_config_path(), std::ios::trunc);
    if (!out.is_open())
    {
        return;
    }
    out << INI_KEY << ui_lang_code() << "\n";
}
