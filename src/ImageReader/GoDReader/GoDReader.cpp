#include <cstring>
#include <cctype>
#include <algorithm>
#include <numeric>

#include "XGD.h"
#include "Utils/StringUtils.h"
#include "ImageReader/GoDReader/GoDReader.h"

GoDReader::GoDReader(const std::vector<std::filesystem::path>& in_god_directory) 
    : in_god_directory_(in_god_directory.front()) 
{
    populate_data_files(in_god_directory_, 5);

    std::sort(in_god_data_paths_.begin(), in_god_data_paths_.end(), [](const auto& a, const auto& b) 
    {
        return a.string() < b.string();
    });

    auto last_blocks = std::filesystem::file_size(in_god_data_paths_.back()) / GoD::BLOCK_SIZE;

    // Each data file is: 1 master hashtable block, then repeating groups of
    // (1 sub-hashtable block + up to DATA_BLOCKS_PER_SHT data blocks).
    // The sub-hashtable count is ceil((last_blocks - 1) / 205), not
    // floor((last_blocks - 1) / 205): when the final group is partial the old
    // floor-based count undercounted the hashtable blocks by one, so the data
    // block total was one too high. That inflated total_sectors_ by a full
    // block and made the last read land exactly at end-of-file, throwing
    // FILE_READ partway through a multi-part GoD conversion.
    const uint64_t sht_blocks = (last_blocks - 1 + GoD::DATA_BLOCKS_PER_SHT) / (GoD::DATA_BLOCKS_PER_SHT + 1);
    const uint64_t last_data_blocks = last_blocks - 1 - sht_blocks;

    auto total_data_blocks = ((in_god_data_paths_.size() - 1) * GoD::DATA_BLOCKS_PER_PART) + last_data_blocks;

    total_sectors_ = static_cast<uint32_t>(total_data_blocks * (GoD::BLOCK_SIZE / Xiso::SECTOR_SIZE));

    for (const auto& data_path : in_god_data_paths_) 
    {
        in_files_.push_back(std::make_unique<std::ifstream>(data_path, std::ios::binary));
        if (!in_files_.back()->is_open()) 
        {
            throw XGDException(ErrCode::FILE_OPEN, HERE(), data_path.string());
        }
    }

    XGDLog(Debug) << "已打开 GoD 数据文件：" << in_files_.size() << "\n";
}

GoDReader::~GoDReader() 
{
    for (auto& in_file : in_files_) 
    {
        if (in_file->is_open()) 
        {
            in_file->close();
        }
    }
}

void GoDReader::populate_data_files(const std::filesystem::path& in_directory, int search_depth) 
{
    if (search_depth < 0) 
    {
        return;
    }
    for (const auto& entry : std::filesystem::directory_iterator(in_directory)) 
    {
        // Match the file NAME, not the whole path. Searching entry.path() meant
        // any file under a directory whose own name contained "data" (…\Downloads\…,
        // …\Game Data\…) was collected as a GoD part, which then failed the
        // block-size maths or threw on file_size(). A real part is named exactly
        // "Data" followed by digits ("Data0000"), so require the prefix plus a
        // non-empty all-digit suffix — "database.idx" must not match.
        if (entry.is_regular_file()) 
        {
            const std::string file_name = entry.path().filename().string();
            const bool has_data_prefix = file_name.size() > 4 && 
                StringUtils::case_insensitive_search(file_name.substr(0, 4), "Data");
            const bool digits_only = has_data_prefix && 
                std::all_of(file_name.begin() + 4, file_name.end(), 
                    [](unsigned char c) { return std::isdigit(c) != 0; });

            if (digits_only) 
            {
                in_god_data_paths_.push_back(entry.path());
            }
        } 
        else if (entry.is_directory()) 
        {
            populate_data_files(entry.path(), search_depth - 1);
        }
    }

    // Sorting and .back() below assume at least one part was found. Without this
    // the constructor dereferenced an empty vector and the process died before
    // any log line was written.
    if (in_god_data_paths_.empty()) 
    {
        throw XGDException(ErrCode::FILE_OPEN, HERE(), 
            "未找到 GoD 数据文件：" + in_directory.string());
    }
}

GoDReader::Remap GoDReader::remap_sector(uint64_t xiso_sector) 
{
    uint64_t block_num = (xiso_sector * Xiso::SECTOR_SIZE) / GoD::BLOCK_SIZE;
    uint32_t file_index = static_cast<uint32_t>(block_num / GoD::DATA_BLOCKS_PER_PART);
    uint64_t data_block_within_file = block_num % GoD::DATA_BLOCKS_PER_PART;
    uint32_t hash_index = static_cast<uint32_t>(data_block_within_file / GoD::DATA_BLOCKS_PER_SHT);

    uint64_t remapped_offset = GoD::BLOCK_SIZE; // master hashtable
    remapped_offset += ((hash_index + 1) * GoD::BLOCK_SIZE); // Add subhash table blocks
    remapped_offset += (data_block_within_file * GoD::BLOCK_SIZE); // Add data blocks
    remapped_offset += (xiso_sector * Xiso::SECTOR_SIZE) % GoD::BLOCK_SIZE; // Add offset within data block
    return { remapped_offset, file_index };
}

GoDReader::Remap GoDReader::remap_offset(uint64_t xiso_offset) 
{
    Remap remapped = remap_sector(xiso_offset / Xiso::SECTOR_SIZE);
    remapped.offset += (xiso_offset % Xiso::SECTOR_SIZE);
    return { remapped.offset, remapped.file_index };
}

void GoDReader::read_sector(const uint32_t sector, char* out_buffer) 
{
    Remap remap = remap_sector(static_cast<uint64_t>(sector));
    in_files_[remap.file_index]->seekg(remap.offset, std::ios::beg);
    in_files_[remap.file_index]->read(out_buffer, Xiso::SECTOR_SIZE);
    if (in_files_[remap.file_index]->fail()) 
    {
        throw XGDException(ErrCode::FILE_READ, HERE());
    }

    // This runs once per 2048-byte sector, so on a 8 GB image it is called
    // about 4.2 million times. Constructing an XGDLog here allocates a
    // std::ostringstream on every single call even when debug output is off,
    // which dominates the transfer time. Gate it on the level first.
    if (XGDLog::is_debug_enabled())
    {
        XGDLog(Debug) << "读取扇区 " << sector << "，来自文件 " << remap.file_index << "，偏移 " << remap.offset << "\n";
    }
}

void GoDReader::read_bytes(const uint64_t offset, const size_t size, char* out_buffer) 
{
    auto sectors_to_read = (size / Xiso::SECTOR_SIZE) + ((size % Xiso::SECTOR_SIZE) > 0 ? 1 : 0);
    auto start_sector = offset / Xiso::SECTOR_SIZE;
    auto start_offset = offset % Xiso::SECTOR_SIZE;

    // Reading one sector at a time meant two syscalls per 2048 bytes (seekg +
    // read) plus a fresh ostringstream per sector, which made extraction crawl.
    // Consecutive XISO sectors usually live contiguously inside a GoD data
    // file, so coalesce them into a single seek + read whenever the remap
    // stays sequential in the same file.
    const size_t needed = sectors_to_read * Xiso::SECTOR_SIZE;
    if (read_buffer_.size() < needed)
    {
        read_buffer_.resize(needed);
    }
    char* buffer = read_buffer_.data();

    size_t done = 0;
    while (done < sectors_to_read)
    {
        const uint32_t sector = static_cast<uint32_t>(start_sector + done);
        Remap first = remap_sector(static_cast<uint64_t>(sector));

        // Extend the run while the next sector is still contiguous.
        size_t run = 1;
        while (done + run < sectors_to_read)
        {
            const uint32_t next_sector = static_cast<uint32_t>(start_sector + done + run);
            Remap next = remap_sector(static_cast<uint64_t>(next_sector));

            if (next.file_index != first.file_index)
            {
                break;
            }
            if (next.offset != first.offset + (run * Xiso::SECTOR_SIZE))
            {
                break;
            }
            ++run;
        }

        std::ifstream& in_file = *in_files_[first.file_index];
        in_file.seekg(static_cast<std::streamoff>(first.offset), std::ios::beg);
        in_file.read(buffer + (done * Xiso::SECTOR_SIZE),
                     static_cast<std::streamsize>(run * Xiso::SECTOR_SIZE));
        if (in_file.fail())
        {
            throw XGDException(ErrCode::FILE_READ, HERE());
        }

        done += run;
    }

    std::memcpy(out_buffer, buffer + start_offset, size);
}
