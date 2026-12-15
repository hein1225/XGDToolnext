#include "XGDException.h"

const XGDException::ErrorMap XGDException::error_map[] = {
    { Code::NONE,         "无错误" },
    { Code::MEM_ALLOC,    "内存分配错误" },
    { Code::FILE_OPEN,    "文件打开错误" },
    { Code::FILE_READ,    "文件读取错误" },
    { Code::FILE_WRITE,   "文件写入错误" },
    { Code::FILE_SEEK,    "文件定位错误" },
    { Code::FS_CHDIR,     "目录切换错误" },
    { Code::FS_MKDIR,     "目录创建错误" },
    { Code::FS_REMOVE,    "文件删除错误" },
    { Code::FS_RENAME,    "文件重命名错误" },
    { Code::FS_EXISTS,    "目标不是文件" },
    { Code::AVL_INSERT,   "AVL 树插入错误" },
    { Code::AVL_SIZE,     "AVL 树容量错误" },
    { Code::ISO_INVALID,  "ISO 镜像无效" },
    { Code::XBE_INVALID,  "XBE 无效" },
    { Code::XEX_INVALID,  "XEX 无效" },
    { Code::STR_ENCODING, "字符串编码错误" },
    { Code::MISC,         "其他错误" },
    { Code::CANCELLED,    "操作已取消" },
    { Code::UNK,          "未知错误" }
};

void XGDException::log_error(Code code, const std::string& info, const std::string& message) 
{
    std::string error_message = "未知错误";

    for (const auto& error : error_map) 
    {
        if (error.code == code) 
        {
            error_message = error.message;
            break;
        }
    }
    error_message += " 于 " + info + (message.empty() ? "" : (": \n" + message));

    // what() returned full_message_, which nothing ever assigned, so every
    // catch block that logged e.what() printed an empty line and every dialog
    // built from it showed blank text. Build the message once here.
    full_message_ = error_message;

    std::cerr << "\n" << error_message << std::endl;
}