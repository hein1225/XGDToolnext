#ifndef _TITLE_HELPER_H_
#define _TITLE_HELPER_H_

#include <cstdint>
#include <string>
#include <vector>
#include <sstream>
#include <memory>

#include "XGD.h"
#include "ImageReader/ImageReader.h"
#include "InputHelper/Types.h"
#include "Executable/ExeTool.h"
#include "Formats/Xex.h"
#include "Formats/Xbe.h"

class TitleHelper 
{
public:
    TitleHelper(std::shared_ptr<ImageReader> image_reader, bool offline_mode);
    TitleHelper(const std::filesystem::path& in_dir_path, bool offline_mode);

    ~TitleHelper() = default;

    // Optional online title lookup. Naming is resolved locally in the
    // constructor, so this is never required for a conversion to succeed.
    // Every failure mode (no network, timeout, bad JSON, unexpected response)
    // is swallowed and reported as a log line, and false is returned while the
    // local names stay in effect. Safe to call more than once: only the first
    // call touches the network.
    bool try_online_lookup();
    // Runs the lookup again even when an earlier attempt already failed. A
    // successful earlier lookup is reused and never touches the network twice.
    bool retry_online_lookup();
    bool online_lookup_attempted() const { return online_lookup_attempted_; }
    bool online_lookup_succeeded() const { return online_lookup_succeeded_; }

    const std::string& iso_name() { return iso_name_; };
    const std::string& folder_name() { return folder_name_; };
    const std::string& god_folder_name() { return god_folder_name_; };
    const std::string& unique_name() { return unique_name_; };
    const std::vector<char16_t>& title_name() { return utf16_title_name_; };
    const std::vector<char>& title_icon();

    Platform platform() { return platform_; };
    const Xex::ExecutionInfo& xex_cert() { return xex_cert_; };
    const Xbe::Cert& xbe_cert() { return xbe_cert_; };

private:
    // The list lives under Repackinator.Core/Resources/ in the upstream repo.
    // The old path (repo root) has not existed for a long time and returned
    // HTTP 404 every single time, so OGX lookups always fell back to offline.
    const std::string REPACK_LIST_URL = "https://raw.githubusercontent.com/Team-Resurgent/Repackinator/main/Repackinator.Core/Resources/RepackList.json";
    const std::string UNITY_URL_PREFIX = "http://xboxunity.net/Resources/Lib/TitleUpdateInfo.php?titleid=";

    // Optional GitHub mirror prefix, e.g. "https://gh-proxy.org/".
    // Applied only to raw.githubusercontent.com requests.
    static std::string github_proxy_prefix();

    // Connection/transfer timeouts so a black-holed host can never freeze the
    // worker thread for minutes while the progress bar sits at 0%.
    static constexpr long CONNECT_TIMEOUT_SEC = 5;
    static constexpr long TRANSFER_TIMEOUT_SEC = 20;

    static void apply_curl_timeouts(void* curl_handle);
    static std::string proxied_url(const std::string& url);

    bool offline_mode_{false};

    std::filesystem::path in_dir_path_; 
    std::shared_ptr<ImageReader> image_reader_{nullptr};

    // Kept so the optional online lookup can run after the constructor has
    // already resolved everything locally.
    std::unique_ptr<ExeTool> exe_tool_{nullptr};

    bool online_lookup_attempted_{false};
    bool online_lookup_succeeded_{false};

    uint32_t title_id_{0};

    std::string title_name_;
    std::string iso_name_;
    std::string folder_name_;
    std::string god_folder_name_;
    std::string unique_name_;
    std::vector<char16_t> utf16_title_name_;
    std::vector<char> title_icon_data_;

    // These are here so we don't need a bunch of ExeTool instances everywhere
    Xex::ExecutionInfo xex_cert_;
    Xbe::Cert xbe_cert_;
    Platform platform_{Platform::UNKNOWN};

    void initialize();  
    void initialize_offline(ExeTool& exe_tool);
    bool run_online_lookup();
    bool set_ogx_titles_online(ExeTool& exe_tool);
    bool set_x360_titles_online(ExeTool& exe_tool);

    template <typename T>
    void write_little_endian(std::ostream& os, T value);
    
    std::string create_unique_name(const Xex::ExecutionInfo& xex_cert);
    void clean_title_name(std::string& title);

    bool internet_connected();

    // XboxUnity
    static size_t unity_write_callback(void* contents, size_t size, size_t nmemb, void* userp);
    std::string unity_query(const std::string& title_id);
    std::string unity_parse_json(const std::string& json_response);
    static size_t unity_png_write_callback(void* contents, size_t size, size_t nmemb, void* userp);
    std::string unity_get_title_name(uint32_t title_id);
    bool unity_get_title_icon(uint32_t title_id, std::vector<char>& icon_data);

    // Repackinator
    static size_t rpk_write_callback(void* contents, size_t size, size_t nmemb, std::string* s);
};

#endif // _TITLE_HELPER_H_
