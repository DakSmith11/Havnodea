#include "storage.h"

#include <cmath>
#include <cstring>
#include <fstream>
#include <limits>
#include <set>
#include <tuple>
#include <utility>
#include <vector>
#include <new>
#include <filesystem>
#include <system_error>

#ifdef _WIN32
    #define NOMINMAX
    #include <Windows.h>
#else
    #include <unistd.h>
#endif

using namespace std;

namespace 
{

constexpr unsigned char MAGIC[8] = {'M','S','R','C','A','C','H','E'};
constexpr std::uint32_t VERSION = 1;
constexpr std::uint64_t FNV_OFFSET = 14695981039346656037ULL;
constexpr std::uint64_t FNV_PRIME = 1099511628211ULL;

struct Writer 
{
    ofstream file;
    uint64_t hash = FNV_OFFSET;
    
    explicit Writer(const filesystem::path& path) : file(path, ios::binary | ios::trunc) {}    
    
    bool bytes(const unsigned char* ptr, size_t count, bool hashBytes = true) 
    {
        for (size_t i = 0; i < count && hashBytes; ++i) 
        { hash = (hash ^ ptr[i]) * FNV_PRIME; }
        
        file.write(reinterpret_cast<const char*>(ptr), static_cast<streamsize>(count));
        return static_cast<bool>(file);
    }
    bool integer(uint64_t n, unsigned count, bool hashBytes = true) 
    {
        unsigned char b[8];

        for (unsigned i = 0; i < count; ++i)
        { b[i] = static_cast<unsigned char>((n >> (8 * i)) & 255); }
        
        return bytes(b, count, hashBytes);
    }
    bool number(double d) 
    {
        uint64_t bits = 0; 
        static_assert(sizeof bits == sizeof d, "IEEE-754 double required");
        memcpy(&bits, &d, 8); 
        return integer(bits, 8);
    }
};
struct Reader 
{
    ifstream file;
    uint64_t hash = FNV_OFFSET;
    
    explicit Reader(const filesystem::path& path) : file(path, ios::binary) {}
    
    bool bytes(unsigned char* ptr, size_t count, bool hashBytes = true) 
    {
        if (count == 0)
        { return true; }
        
        file.read(reinterpret_cast<char*>(ptr), static_cast<streamsize>(count));
        
        if (!file) 
        { return false; }
        
        for (size_t i = 0; i < count && hashBytes; ++i)
        { hash = (hash ^ ptr[i]) * FNV_PRIME; }
        
        return true;
    }
    bool integer(uint64_t& n, unsigned count, bool hashBytes = true) 
    {
        unsigned char b[8]; 
        
        if (!bytes(b, count, hashBytes))
        { return false; }
        
        n = 0; 
        
        for (unsigned i = 0; i < count; ++i)
        { n |= uint64_t(b[i]) << (8*i); }
        
        return true;
    }
    bool number(double& d) 
    {
        uint64_t bits; 
        if (!integer(bits,8))
        { return false; }
        
        memcpy(&d, &bits, 8); 
        
        return true;
    }
};


namespace fs = std::filesystem;

// Automatically remove an uncommitted temporary file.
struct Temporary_File
{
    fs::path path;

    ~Temporary_File()
    {
        if (!path.empty())
        {
            std::error_code ec;
            fs::remove(path, ec);
        }
    }
};

bool Create_Temporary_File(const fs::path& destination, fs::path& temporary)
{
    const fs::path directory = destination.parent_path();

    #ifdef _WIN32
        wchar_t name[MAX_PATH] = {};

        if (GetTempFileNameW(directory.c_str(), L"MSC",
            0, name) == 0)
        { return false; }

        temporary = fs::path(name);
        return true;
    #else
    // Portable-development fallback for POSIX systems.
    string pattern = (directory / "MSCXXXXXX").string();
    vector<char> buffer(pattern.begin(), pattern.end());

    buffer.push_back('\0');

    const int fd = mkstemp(buffer.data());

    if (fd < 0)
    { return false; }

    close(fd);
    temporary = fs::path(buffer.data());
    return true;
    #endif
}

bool Commit_Temporary_File(const fs::path& temporary, const fs::path& destination)
{
    #ifdef _WIN32
        return MoveFileExW(
            temporary.c_str(),
            destination.c_str(),
            MOVEFILE_REPLACE_EXISTING |
            MOVEFILE_WRITE_THROUGH
        ) != 0;
    #else
        std::error_code ec;
        fs::rename(temporary, destination, ec);
        return !ec;
    #endif
}

bool Checked_Add(uint64_t amount, uint64_t limit, uint64_t& used)
{
    if (used > limit || amount > limit - used)
    { return false; }

    used += amount;
    return true;
}

bool Checked_Multiply(uint64_t a, uint64_t b, uint64_t& result)
{
    if (a != 0 && b > numeric_limits<uint64_t>::max() / a)
    { return false; }

    result = a * b;
    return true;
}

bool valid(const Rendered_Song& s, const Storage_Limits& l, uint64_t& bytes)
{
    if (!isfinite(s.BPM) || s.BPM <= 0.0 || !isfinite(s.sampleRate) || s.sampleRate <= 0.0 ||
        s.totalSamples == 0 || s.channels.empty() || s.channels.size() > l.maxChannels ||
        s.measures.size() > l.maxMeasures)
    { return false; }

    const uint64_t frames = static_cast<uint64_t>(s.totalSamples);

    if (frames != s.totalSamples)
    { return false; }

    // Global header plus final checksum.
    bytes = 52;

    if (bytes > l.maxFileBytes)
    { return false; }

    uint64_t audioBytes = 0;

    if (!Checked_Multiply(frames, 8, audioBytes))
    { return false; }

    set<tuple<string, int, int>> keys;

    for (const auto& channel : s.channels)
    {
        if (channel.key.partID.empty() || channel.key.partID.size() > l.maxPartIdBytes ||
            channel.samples.size() != s.totalSamples ||
            !keys.emplace(channel.key.partID, channel.key.staff, channel.key.voice).second)
        { return false; }

        // Channel metadata: ID length, staff, voice.
        if (!Checked_Add(12, l.maxFileBytes, bytes))
        { return false; }

        if (!Checked_Add(static_cast<uint64_t>(channel.key.partID.size()), l.maxFileBytes, bytes))
        { return false; }

        if (!Checked_Add(audioBytes, l.maxFileBytes, bytes))
        { return false; }

        for (double sample : channel.samples)
        {
            if (!isfinite(sample))
            { return false; }
        }
    }

    size_t previousStart = 0;

    for (size_t i = 0; i < s.measures.size(); ++i)
    {
        const auto& cue = s.measures[i];

        if (cue.performedIndex != i || cue.startSample > s.totalSamples ||
            (i > 0 && cue.startSample < previousStart))
        { return false; }

        previousStart = cue.startSample;

        // Each serialized measure cue occupies 28 bytes.
        if (!Checked_Add(28, l.maxFileBytes, bytes))
        { return false; }
    }

    return true;
}
}

Storage_Result Write_Rendered_Song_File(const Rendered_Song& song, const filesystem::path& filename, const Storage_Limits& limits) 
{
    try 
    {
        uint64_t expected = 0;
        
        if (!valid(song, limits, expected)) 
        { return Storage_Result::Invalid_Data; }
        
        Writer w(filename);

        if (!w.file) 
        { return Storage_Result::Io_Error; }

        if (!w.bytes(MAGIC,8) || !w.integer(VERSION,4) || !w.number(song.BPM) || !w.number(song.sampleRate) ||
            !w.integer(song.totalSamples,8) || !w.integer(song.channels.size(),4) || !w.integer(song.measures.size(),4))
        { return Storage_Result::Io_Error; }

        for (const auto& c : song.channels) 
        {
            if (!w.integer(c.key.partID.size(),4) || !w.bytes(reinterpret_cast<const unsigned char*>(c.key.partID.data()), c.key.partID.size()) ||
                !w.integer(static_cast<uint32_t>(c.key.staff),4) || !w.integer(static_cast<uint32_t>(c.key.voice),4))
            { return Storage_Result::Io_Error; }

            for (double d : c.samples) if (!w.number(d)) 
            { return Storage_Result::Io_Error; }
        }

        for (const auto& m : song.measures) 
        {
            if (!w.integer(m.performedIndex,8) || !w.integer(static_cast<uint32_t>(m.measureNumber),4) ||
                !w.integer(m.sourceIndex,8) || !w.integer(m.startSample,8))
            { return Storage_Result::Io_Error; }
        }
        
        if (!w.integer(w.hash,8,false))
        { return Storage_Result::Io_Error; }
        
        w.file.flush();

        if (!w.file)
        { return Storage_Result::Io_Error; }

        w.file.close();

        return w.file ? Storage_Result::Success : Storage_Result::Io_Error;    
    } catch (const exception&) { return Storage_Result::Io_Error; }
}
Storage_Result Save_Rendered_Song(const Rendered_Song& song, const string& filename, const Storage_Limits& limits)
{
    try
    {
        if (filename.empty())
        { return Storage_Result::Invalid_Data; }

        uint64_t expectedBytes = 0;

        if (!valid(song, limits, expectedBytes))
        { return Storage_Result::Invalid_Data; }

        const filesystem::path destination = filesystem::absolute( filesystem::u8path(filename) );

        Temporary_File temp;

        if (!Create_Temporary_File( destination, temp.path))
        { return Storage_Result::Io_Error; }

        // Serialize using the existing binary format.
        const Storage_Result result = Write_Rendered_Song_File( song, temp.path, limits);

        if (result != Storage_Result::Success)
        { return result; }

        // Check the actual file length before replacing.
        std::error_code ec;

        const auto actualBytes = filesystem::file_size(temp.path, ec);

        if (ec || actualBytes != expectedBytes)
        { return Storage_Result::Io_Error; }

        // Replace the destination only after a
        // successful write and file-size verification.
        if (!Commit_Temporary_File(temp.path, destination))
        { return Storage_Result::Io_Error; }

        // The temporary path has been moved.
        temp.path.clear();

        return Storage_Result::Success;
    }
    catch (const exception&)
    {
        return Storage_Result::Io_Error;
    }
}
Storage_Result Load_Rendered_Song(const string& filename, Rendered_Song& output, const Storage_Limits& limits) 
{
    try 
    {
        Reader r(filesystem::u8path(filename));

        if (!r.file)
        { return Storage_Result::Io_Error; }
        
        r.file.seekg(0,ios::end);
        const streamoff fileSize = r.file.tellg();
        
        if (fileSize < 0) 
        { return Storage_Result::Io_Error; }
        
        if (static_cast<uint64_t>(fileSize) > limits.maxFileBytes) 
        { return Storage_Result::Too_Large; }
        
        if (fileSize < 52) 
        { return Storage_Result::Invalid_Data; }
        
        r.file.seekg(0,ios::beg);
        
        unsigned char magic[8]; 
        uint64_t version=0, frames=0, nChannels=0, nMeasures=0;
        Rendered_Song result;
        
        if (!r.bytes(magic,8) || memcmp(magic,MAGIC,8) != 0 || !r.integer(version,4))
        { return Storage_Result::Invalid_Data; }
        
        if (version != VERSION) 
        { return Storage_Result::Unsupported_Version; }
        
        if (!r.number(result.BPM) || !r.number(result.sampleRate) || 
            !r.integer(frames,8) || !r.integer(nChannels,4) || !r.integer(nMeasures,4)) 
        { return Storage_Result::Invalid_Data; }
        
        if (!frames || frames > std::numeric_limits<std::size_t>::max() ||
            !nChannels || nChannels > limits.maxChannels || nMeasures > limits.maxMeasures ||
            !isfinite(result.BPM) || result.BPM <= 0 ||
            !isfinite(result.sampleRate) || result.sampleRate <= 0)
        { return Storage_Result::Invalid_Data; }
        
        // Verify the stated dimensions fit the file BEFORE allocation.
        if (frames > limits.maxFileBytes / 8) 
        { return Storage_Result::Invalid_Data; }
        
        uint64_t minimum = 52;
        uint64_t audioBytes = 0;
        uint64_t perChannelBytes = 0;
        uint64_t allChannelBytes = 0;
        uint64_t measureBytes = 0;

        if (!Checked_Multiply(frames, 8, audioBytes))
        { return Storage_Result::Invalid_Data; }

        perChannelBytes = audioBytes;

        if (!Checked_Add( 12, numeric_limits<uint64_t>::max(), perChannelBytes))
        { return Storage_Result::Invalid_Data; }

        if (!Checked_Multiply(nChannels, perChannelBytes, allChannelBytes) ||
            !Checked_Multiply( nMeasures, 28, measureBytes))
        { return Storage_Result::Invalid_Data; }

        if (!Checked_Add(allChannelBytes, limits.maxFileBytes, minimum) ||
            !Checked_Add(measureBytes, limits.maxFileBytes, minimum))
        { return Storage_Result::Invalid_Data; }

        if (minimum > static_cast<uint64_t>(fileSize))
        { return Storage_Result::Invalid_Data; }

        result.totalSamples = static_cast<size_t>(frames);
        result.channels.reserve(static_cast<size_t>(nChannels));
        result.measures.reserve(static_cast<size_t>(nMeasures));
        
        for (uint64_t i=0;i<nChannels;++i) 
        {
            uint64_t idlen=0,staff=0,voice=0;
            
            if (!r.integer(idlen, 4) || idlen == 0 || idlen > limits.maxPartIdBytes)
            { return Storage_Result::Invalid_Data; }
            
            string id(idlen,'\0');
            
            if (!r.bytes(reinterpret_cast<unsigned char*>(id.data()),idlen) || !r.integer(staff,4) || !r.integer(voice,4)) 
            { return Storage_Result::Invalid_Data; }

            Rendered_Channel c;
            c.key.partID=move(id);
            c.key.staff=static_cast<int32_t>(staff);
            c.key.voice=static_cast<int32_t>(voice);
            c.samples.resize(result.totalSamples);
            
            for (double& d:c.samples) 
            {
                if (!r.number(d) || !isfinite(d)) 
                { return Storage_Result::Invalid_Data; }
            }
            result.channels.push_back(move(c));
        }
 
        for (uint64_t i=0;i<nMeasures;++i) 
        {
            uint64_t index,measure,source,start;

            if (!r.integer(index,8) || !r.integer(measure,4) || !r.integer(source,8) || !r.integer(start,8) ||
                index > numeric_limits<size_t>::max() || source > numeric_limits<size_t>::max() ||
                start > numeric_limits<size_t>::max())
            { return Storage_Result::Invalid_Data; }
            
            Measure_Cue cue;
            cue.performedIndex=static_cast<size_t>(index);
            cue.measureNumber=static_cast<int32_t>(measure);
            cue.sourceIndex=static_cast<size_t>(source);
            cue.startSample=static_cast<size_t>(start);
            result.measures.push_back(cue);
        }

        uint64_t expectedHash=0;
        if (!r.integer(expectedHash,8,false) || expectedHash != r.hash || r.file.peek() != char_traits<char>::eof()) 
        { return Storage_Result::Invalid_Data; }

        uint64_t byteCount=0;
        
        if (!valid(result,limits,byteCount) || byteCount != static_cast<uint64_t>(fileSize))
        { return Storage_Result::Invalid_Data; }

        output=move(result);
        
        return Storage_Result::Success;
    } catch (const exception&) { return Storage_Result::Invalid_Data; }
}
    