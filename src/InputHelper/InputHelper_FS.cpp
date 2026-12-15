#include <algorithm>

#include "Utils/StringUtils.h"
#include "InputHelper/InputHelper.h"

bool InputHelper::has_extension(const std::filesystem::path& path, const std::string& extension) 
{
    if (path.filename().string().size() > extension.size()) 
    {
        return StringUtils::case_insensitive_search(path.filename().string(), extension);
    }
    return false;
}

bool InputHelper::is_extracted_dir(const std::filesystem::path& path) 
{
    bool exe_found = false; 
    
    for (const auto& entry : std::filesystem::directory_iterator(path)) 
    {
        if (entry.is_regular_file()) 
        {
            if (has_extension(entry.path(), ".xbe")) 
            {
                exe_found = true;
            }
            else if (has_extension(entry.path(), ".xex")) 
            {
                exe_found = true;
            }
            else if (has_extension(entry.path(), ".iso") ||
                     has_extension(entry.path(), ".cso") ||
                     has_extension(entry.path(), ".cci"))
            {
                return false;
            }
        }
    }
    return exe_found;
}

bool InputHelper::is_god_dir_helper(const std::filesystem::path& path, int current_depth, int max_depth) 
{
    if (current_depth > max_depth) 
    {
        return false;
    }

    for (const auto& entry : std::filesystem::directory_iterator(path)) 
    {
        if (entry.is_regular_file() && entry.path().filename().string().rfind("Data", 0) == 0) 
        {
            if (entry.path().parent_path().extension() == ".data") 
            {
                return true;
            }
        } 
        else if (entry.is_directory()) 
        {
            if (is_god_dir_helper(entry.path(), current_depth + 1, max_depth)) 
            {
                return true;
            }
        }
    }
    return false;
}

bool InputHelper::is_god_dir(const std::filesystem::path& path) 
{
    return is_god_dir_helper(path, 0, 2);
}

FileType InputHelper::get_filetype(const std::filesystem::path& path) 
{
    if (std::filesystem::is_directory(path)) 
    {
        if (is_extracted_dir(path)) 
        {
            return FileType::DIR;
        } 
        else if (is_god_dir(path)) 
        {
            return FileType::GoD;
        }
    }
    else if (std::filesystem::is_regular_file(path))
    {
        if (has_extension(path, ".iso")) 
        {
            return FileType::ISO;
        } 
        else if (has_extension(path, ".zar")) 
        {
            return FileType::ZAR;
        } 
        else if (has_extension(path, ".cso")) 
        {
            return FileType::CSO;
        } 
        else if (has_extension(path, ".cci")) 
        {
            return FileType::CCI;
        } 
        else if (has_extension(path, ".xbe")) 
        {
            return FileType::XBE;
        }
    }
    return FileType::UNKNOWN;
}

bool InputHelper::is_batch_dir(const std::filesystem::path& path) 
{
    for (const auto& entry : std::filesystem::directory_iterator(path)) 
    {
        if (get_filetype(entry.path()) != FileType::UNKNOWN) 
        {
            return true;
        }
    }
    return false;
}

std::vector<std::filesystem::path> InputHelper::find_split_filepaths(const std::filesystem::path& in_filepath) 
{
    std::string extension = in_filepath.extension().string();
    std::filesystem::path stem = in_filepath.stem();
    std::string stem_str = stem.string();

    if (stem_str.size() > 2) 
    {
        std::string subextension = stem_str.substr(stem_str.size() - 2);
        if (subextension == ".1" || subextension == ".2") 
        {
            std::string base_filename = stem_str.substr(0, stem_str.size() - 2);
            std::filesystem::path base_path = in_filepath.parent_path() / base_filename;

            if (subextension == ".1") 
            {
                std::filesystem::path in_filepath1 = in_filepath;
                std::filesystem::path in_filepath2 = base_path.string() + ".2" + extension;
                if (std::filesystem::exists(in_filepath2)) 
                {
                    return { in_filepath1, in_filepath2 };
                }
            } 
            else if (subextension == ".2") 
            {
                std::filesystem::path in_filepath1 = base_path.string() + ".1" + extension;
                std::filesystem::path in_filepath2 = in_filepath;
                if (std::filesystem::exists(in_filepath1)) 
                {
                    return { in_filepath1, in_filepath2 };
                } 
                else 
                {
                    throw XGDException(ErrCode::FS_EXISTS, HERE(), "缺少分卷文件的第一部分：" + in_filepath.string());
                }
            }
        }
    }
    return { in_filepath };
}

bool InputHelper::is_part_2_file(const std::filesystem::path& path) 
{
    std::string stem_str = path.stem().string();

    if (stem_str.size() > 2 && stem_str.substr(stem_str.size() - 2) == ".2") 
    {
        return true;
    }
    return false;
}

std::filesystem::path InputHelper::get_output_path(const std::filesystem::path& out_directory, TitleHelper& title_helper)
{
    std::filesystem::path out_path = out_directory;

    switch (output_settings_.file_type)
    {
        case FileType::DIR:
            out_path /= title_helper.folder_name();
            break;
        case FileType::ISO:
            if (!output_settings_.xemu_paths) 
            {
                out_path /= title_helper.folder_name();
            } 
            out_path /= title_helper.iso_name() + ".iso";
            break;
        case FileType::CCI:
            out_path /= title_helper.folder_name();
            out_path /= title_helper.iso_name() + ".cci";
            break;
        case FileType::CSO:
            out_path /= title_helper.folder_name();
            out_path /= title_helper.iso_name() + ".cso";
            break;
        case FileType::ZAR:
            out_path /= title_helper.iso_name() + ".zar";
            break;
        case FileType::XBE:
            out_path /= "default.xbe";
            break;
        case FileType::GoD:
            out_path /= title_helper.god_folder_name();
            break;
        default:
            throw XGDException(ErrCode::MISC, HERE(), "输出文件类型无效");
    }
    return out_path;
}

void InputHelper::apply_online_name_after_conversion(TitleHelper& title_helper,
                                                     const std::filesystem::path& out_directory,
                                                     const std::filesystem::path& out_path,
                                                     std::vector<std::filesystem::path>& out_paths)
{
    // Nothing to do when the first lookup already produced the final name, or
    // when it is still failing: the local name stays in place either way.
    if (title_helper.online_lookup_succeeded())
    {
        return;
    }

    // Offline mode is a user decision, not a failure: retrying would only print
    // the same "skipped" line a second time.
    if (output_settings_.offline_mode)
    {
        return;
    }

    if (!title_helper.retry_online_lookup())
    {
        return;
    }

    // A GoD live header and a patched XBE certificate both store the title name
    // inside the file itself, so renaming those outputs afterwards would leave
    // the name on disk and the name inside the container disagreeing. Only
    // rename outputs whose name lives purely in the filesystem.
    const FileType out_type = output_settings_.file_type;
    if (out_type != FileType::ISO && out_type != FileType::CCI &&
        out_type != FileType::CSO && out_type != FileType::ZAR)
    {
        XGDLog(Debug) << "在线标题已获取，但该输出格式的标题写在文件内部，跳过重命名" << XGDLog::Endl;
        return;
    }

    if (out_paths.empty() || !std::filesystem::exists(out_path))
    {
        return;
    }

    std::filesystem::path new_path = get_output_path(out_directory, title_helper);
    if (new_path == out_path)
    {
        return;
    }

    // ISO/CCI/CSO are written into a per-title folder, so the folder itself is
    // what has to move; ZAR (and a flat ISO with XEMU paths) is a single file.
    // Renaming only the innermost file would leave an empty folder behind under
    // the old local name.
    auto produced_root = [&](const std::filesystem::path& path)
    {
        std::filesystem::path parent = path.parent_path();
        if (!parent.empty() && parent != out_directory)
        {
            return parent;
        }
        return path;
    };

    const std::filesystem::path old_root = produced_root(out_path);
    const std::filesystem::path new_root = produced_root(new_path);
    if (old_root == new_root || !std::filesystem::exists(old_root))
    {
        return;
    }

    try
    {
        std::error_code ec;
        std::filesystem::rename(old_root, new_root, ec);
        if (ec)
        {
            XGDLog(Error) << "按在线标题重命名输出失败：" << ec.message() << XGDLog::Endl;
            return;
        }
        XGDLog() << "已按在线标题重命名输出为：" << new_root.string() << XGDLog::Endl;

        // Re-point every returned path at the renamed tree so the caller logs
        // and reports the real on-disk location.
        for (auto& p : out_paths)
        {
            std::error_code rel_ec;
            std::filesystem::path relative = std::filesystem::relative(p, old_root, rel_ec);
            if (!rel_ec && !relative.empty())
            {
                p = (relative == ".") ? new_root : (new_root / relative);
            }
        }
    }
    catch (const std::exception& e)
    {
        XGDLog(Error) << "按在线标题重命名输出失败：" << e.what() << XGDLog::Endl;
    }
}

OutputSettings InputHelper::get_auto_output_settings(const AutoFormat auto_format) 
{
    OutputSettings output_settings;

    switch (auto_format) 
    {
        case AutoFormat::OGXBOX:
            output_settings.file_type = FileType::DIR;
            output_settings.allowed_media_patch = true;
            output_settings.rename_xbe = true;
            break;
        case AutoFormat::XBOX360:
            output_settings.file_type = FileType::GoD;
            output_settings.scrub_type = ScrubType::FULL;
            break;
        case AutoFormat::XENIA:
        case AutoFormat::XEMU:
            output_settings.file_type = FileType::ISO;
            output_settings.scrub_type = ScrubType::FULL;
            output_settings.attach_xbe = false;
            output_settings.allowed_media_patch = false;
            output_settings.split = false;
            output_settings.xemu_paths = true;
            break;
        default:
            break;
    }

    return output_settings;
}

OutputSettings InputHelper::apply_auto_format(const OutputSettings& requested) 
{
    if (requested.auto_format == AutoFormat::NONE) 
    {
        return requested;
    }

    // get_auto_output_settings() builds a fresh OutputSettings and only fills in
    // the fields the preset cares about, so every other field silently reverts
    // to its default. That discarded user choices such as offline_mode,
    // attach_xbe and rename_xbe whenever an auto format was selected.
    OutputSettings preset = get_auto_output_settings(requested.auto_format);

    // Carry the user's explicit settings over the preset's defaults.
    preset.offline_mode        = requested.offline_mode;
    preset.attach_xbe          = requested.attach_xbe;
    preset.rename_xbe          = requested.rename_xbe;
    preset.allowed_media_patch = requested.allowed_media_patch;
    preset.split               = requested.split;
    preset.xemu_paths          = requested.xemu_paths;
    preset.auto_format         = requested.auto_format;

    return preset;
}

void InputHelper::remove_duplicate_infos(std::vector<InputInfo>& input_infos)
{
    std::sort(input_infos.begin(), input_infos.end(), [](const InputInfo& a, const InputInfo& b) 
    {
        return a.paths.front() < b.paths.front();
    });

    // An empty (or single-element) vector makes end() - 1 an iterator before
    // begin(); dereferencing it in the loop condition crashed the process while
    // the input list was still empty, before any "Processing:" line could be
    // written. That is exactly the "select a GoD folder and it closes instantly"
    // symptom. Bail out before forming an invalid iterator.
    if (input_infos.size() < 2) 
    {
        return;
    }

    auto it = input_infos.begin();

    while (it != input_infos.end() - 1) 
    {
        if (it->paths.front() == (it + 1)->paths.front()) 
        {
            it = input_infos.erase(it);
        } 
        else 
        {
            ++it;
        }
    }
}
