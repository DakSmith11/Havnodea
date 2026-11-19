#ifndef STORAGE_H
#define STORAGE_H

#include "synth.h"
#include <cstddef>
#include <cstdint>
#include <string>

enum class Storage_Result 
{
    Success,
    Invalid_Data,
    Unsupported_Version,
    Too_Large,
    Io_Error
};

struct Storage_Limits 
{
    std::uint64_t maxFileBytes = 512ULL * 1024 * 1024;
    std::uint32_t maxChannels = 32;
    std::uint32_t maxMeasures = 100000;
    std::uint32_t maxPartIdBytes = 256;
};

Storage_Result Save_Rendered_Song(const Rendered_Song& song, const std::string& filename, const Storage_Limits& limits = {});
Storage_Result Load_Rendered_Song(const std::string& filename, Rendered_Song& output, const Storage_Limits& limits = {});

#endif
