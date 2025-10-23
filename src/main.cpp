#include <iostream>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <stdint.h>
#include <filesystem>

#define ARR_ELEMS(x) sizeof(x) / sizeof(x[0])
typedef enum FileType {
    UNKNOWN = 0,
    JPEG_RAW,
    JPEG_JFIF,
    JPEG_EXIF,
    PNG,
    GIF,
    FTYP, 
    MP4,
    M4V
} FileType;

typedef struct SigMap {
    FileType        type;
    const uint8_t   *sig;
    int             nb_bytes;
} SigMap;

// first few bytes of file
const uint8_t JPEG_SIG[]    = {0xff, 0xd8};
const uint8_t PNG_SIG[]     = {0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a};
const uint8_t GIF_SIG[]     = {0x47, 0x49, 0x46, 0x38}; 
const uint8_t FTYP_SIG[]    = {0x66, 0x74, 0x79, 0x70};

const std::string COMMAND_SHOW_HEX[] = {"--hex", "--h"};
const std::string COMMAND_NB_BYTES[] = {"--nb-bytes", "--b"};

const SigMap sigmap[] {
    {FileType::JPEG_RAW,    JPEG_SIG,   ARR_ELEMS(JPEG_SIG)},
    {FileType::PNG,         PNG_SIG,    ARR_ELEMS(PNG_SIG)},
    {FileType::GIF,         GIF_SIG,    ARR_ELEMS(GIF_SIG)},
    {FileType::FTYP,        FTYP_SIG,   ARR_ELEMS(FTYP_SIG)}
};


bool        read_bytes_in_file(uint8_t **buffer, size_t &size, const std::string &filespath);
std::string bytes_to_hex(const uint8_t *buffer, const size_t &size);
FileType    quick_guess_type(const uint8_t *buffer);
FileType    specify_jpeg_format(const uint8_t *buffer);
FileType    specify_ftyp_file(const uint8_t *buffer);
const char* get_file_type_string(const FileType &type);
bool        is_positive_int(const std::string &nbr);
std::string normalize_string(const std::string &str);

int main(int args, char *argc[]) {
    if (args < 2) {
        std::cout << "Basic usage: prog.exe <file_path>\n"
                    "Command:\n"
                            "\t--hex, --h: show all bytes in hex\n"
                            "\t--nb-bytes, --b: read numbers of bytes in hex. If have command but not specify or invalid number,"
                            "prog will show all bytes in hex\n" 
                << std::endl;
        return EXIT_FAILURE;
    }

    std::string filepath    = "";
    bool        show_hex    = false;
    size_t      size        = SIZE_MAX;
    uint8_t     *buffer     = nullptr;
    for (int i = 1; i < args; i++) {
        if (argc[i][0] != '-' && argc[i][1] != '-') {
            if (std::filesystem::exists(argc[i]))
                filepath = argc[i];

            continue;
        }
    
        std::string command = normalize_string(argc[i]);
        if (command == COMMAND_SHOW_HEX[0] || command == COMMAND_SHOW_HEX[1])
            show_hex = true;
        else if ((command == COMMAND_NB_BYTES[0] || command == COMMAND_NB_BYTES[1]) && is_positive_int(argc[i + 1]))
            size = std::stoi(argc[i + 1]);
    }

    // std::cout << "show hex: " << show_hex << "size: " << size << std::endl;
    if (!read_bytes_in_file(&buffer, size, filepath))
        return EXIT_FAILURE;

    std::cout << get_file_type_string(quick_guess_type(buffer)) << std::endl;
    if (show_hex)
        std::cout << bytes_to_hex(buffer, size);
    
    if (buffer)
        delete [] buffer;
    return EXIT_SUCCESS;
}

bool read_bytes_in_file(uint8_t **buffer, size_t &size, const std::string &filespath) {
    std::filesystem::path path(filespath);
    path.make_preferred();
    if (!std::filesystem::exists(path) || std::filesystem::is_directory(path)) {
        std::cerr << "file is not valid to guess" << std::endl;
        return false;
    }

    std::fstream f(filespath, std::fstream::binary | std::fstream::in);
    size_t file_size = 0;
    if (!f.is_open()) {
        std::cerr << "cannot open file" << std::endl;
        return false;
    }
    
    f.seekg(0, f.end);
    size = (file_size = f.tellg()) < size ? file_size : size;
    f.seekg(0, f.beg);
    if (*buffer)
        delete [] *buffer;

    *buffer = new uint8_t[size];
    f.read(reinterpret_cast<char *>(*buffer), size);
    f.close();
    return true;
}

std::string bytes_to_hex(const uint8_t *buffer, const size_t &size) {
    std::stringstream sstr;
    int line = 0;
    int sep = -1;
    int maxline = size % 16 == 0 ? size / 16 : (size / 16) + 1;
    sstr << std::setw(6) << std::setfill('-') << "offs-" << "   ";
    for (int q = 0; q < 16; q++) {
        sstr << std::setw(2) << std::setfill('0') << q;
        if (q + 1 == 4 || q + 1 == 8 || q + 1 == 12)
            sstr << "   ";
        else
            sstr << " ";
    }

    sstr << "\n\n";
    sstr << std::setw(6) << std::setfill('-') << line << "   ";
    for (int i = 0; i < size; i++) {
        sstr << std::hex << std::setw(2) << std::setfill('0') << static_cast<int>(buffer[i]);
        if ((i + 1) % 4 == 0) {
            sep = sep + 1 > 3 ? 0 : sep + 1;
            if (sep != 3) {
                sstr << "   ";
            } else if (line + 1 == maxline) {
                sstr << "\n";
            } else {
                line++;
                sstr << "\n" << std::dec << std::setw(6) << std::setfill('-') << line << "   ";
            }
        } else {
            sstr << " ";
        }
    }
    sstr << std::dec << std::endl;

    return sstr.str();
}

FileType quick_guess_type(const uint8_t *buffer) {
    for (int i = 0; i < ARR_ELEMS(sigmap); i++) {
        bool ret = true;
        for (int j = 0; j < sigmap[i].nb_bytes; j++) {
            if (sigmap[i].type == FileType::FTYP)
                ret = sigmap[i].sig[j] == buffer[4 + j];
            else
                ret = sigmap[i].sig[j] == buffer[j];
            
            if (!ret)
                break;
        }

        if (ret){
            switch (sigmap[i].type){
            case FileType::JPEG_RAW:
                return specify_jpeg_format(buffer);
            case FileType::FTYP:
                return specify_ftyp_file(buffer);
            default:
                return sigmap[i].type;
            }
        }
    }
    return FileType::UNKNOWN;
}

FileType specify_jpeg_format(const uint8_t *buffer) {
    const uint8_t app0_jfif = 0xe0;
    const uint8_t app0_exif = 0xe1;
    const uint8_t jfif_bytes[] = {0x4a, 0x46, 0x49, 0x46};
    const uint8_t exif_bytes[] = {0x45, 0x78, 0x60, 0x66};
    FileType file_type = FileType::JPEG_RAW;
    // check bytes at offset 3 (third byte from start)
    if (buffer[3] == app0_jfif) {
        bool ret = true;
        file_type = FileType::JPEG_JFIF;
        for (int i = 0; i < ARR_ELEMS(jfif_bytes); i++) {
            ret = buffer[6 + i] == jfif_bytes[i];
            if (!ret) {
                file_type = FileType::JPEG_RAW;
                break;
            }
        }
    } else if (buffer[3] == app0_exif) {
        bool ret = true;
        file_type = FileType::JPEG_EXIF;
        for (int i = 0; i < ARR_ELEMS(jfif_bytes); i++) {
            ret = buffer[6 + i] == jfif_bytes[i];
            if (!ret) {
                file_type = FileType::JPEG_RAW;
                break;
            }
        }
    }
    return file_type;
}

FileType specify_ftyp_file(const uint8_t *buffer) {
    const uint8_t mp4_sig[] = {0x6d, 0x6d, 0x70, 0x34};
    const uint8_t m4v_sig[] = {0x4d, 0x34, 0x56, 0x20};
    const SigMap sig[] = {
        {FileType::M4V, m4v_sig, 4},
        {FileType::MP4, mp4_sig, 4}
    };
    for (int j = 0; j < 2; j++) {
        bool ret = false;
        for (int i = 0; i < 4; i++) {
            ret = sig[j].sig[i] == buffer[8 + i];
            if (!ret)
                break;
        }
        if (ret)
            return sig[j].type;
    }

    return FileType::UNKNOWN;
}

const char* get_file_type_string(const FileType &type) {
    switch (type){
    case FileType::JPEG_RAW:
        return "JPEG";
    case FileType::JPEG_JFIF:
        return "JFIF";
    case FileType::JPEG_EXIF:
        return "EXIF";
    case FileType::PNG:
        return "PNG";
    case FileType::GIF:
        return "GIF";
    case FileType::MP4:
        return "MP4";
    case FileType::M4V:
        return "M4V";
    default:
        return "UNKNOWN";
    }
}

bool is_positive_int(const std::string &nbr) {
    for (int i = 0; i < nbr.length(); i++) {
        if (!isdigit(nbr[i]))
            return false;
    }
    return true;
}

std::string normalize_string(const std::string &str) {
    std::string ret = "";
    for (int i = 0; i < str.length(); i++) {
        ret += tolower(str[i]);
    }
    return ret;
}
