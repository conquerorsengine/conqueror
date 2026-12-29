#include "Archive.h"

#include <zlib.h>

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <limits>

namespace Conqueror::Archive
{
    namespace
    {
        // ustar header (512 bytes)
        struct Header
        {
            char Name[100];
            char Mode[8];
            char Uid[8];
            char Gid[8];
            char Size[12];
            char Mtime[12];
            char Checksum[8];
            char Type;
            char Linkname[100];
            char Magic[6];
            char Version[2];
            char Uname[32];
            char Gname[32];
            char Devmajor[8];
            char Devminor[8];
            char Prefix[155];
            char Pad[12];
        };
        static_assert(sizeof(Header) == 512, "tar header must be 512 bytes");

        // width - 1 octal digits with leading zeros and a closing NUL
        void Octal(char* dst, size_t width, uint64_t value)
        {
            dst[width - 1] = '\0';
            for (size_t i = width - 1; i-- > 0; value >>= 3)
                dst[i] = (char)('0' + (value & 7));
        }

        constexpr uint64_t kMaxEntrySize = 1ull << 32;
        constexpr uint64_t kMaxLongLinkSize = 65536;
        constexpr size_t kStreamChunkSize = 65536;

        bool ParseOctal(const char* s, size_t width, uint64_t& value, bool requireDigit)
        {
            value = 0;
            size_t i = 0;
            while (i < width && s[i] == ' ')
                ++i;
            bool hasDigit = false;
            while (i < width && s[i] >= '0' && s[i] <= '7')
            {
                if (value > (std::numeric_limits<uint64_t>::max() / 8))
                    return false;
                value = value * 8 + (uint64_t)(s[i] - '0');
                hasDigit = true;
                ++i;
            }
            while (i < width)
            {
                if (s[i] != '\0' && s[i] != ' ')
                    return false;
                ++i;
            }
            return hasDigit || !requireDigit;
        }

        bool IsZeroBlock(const Header& h)
        {
            const auto* bytes = reinterpret_cast<const unsigned char*>(&h);
            for (size_t i = 0; i < sizeof(h); ++i)
                if (bytes[i] != 0)
                    return false;
            return true;
        }

        bool VerifyHeaderChecksum(const Header& h)
        {
            uint64_t expected = 0;
            if (!ParseOctal(h.Checksum, sizeof(h.Checksum), expected, true))
                return false;
            const auto* ubytes = reinterpret_cast<const unsigned char*>(&h);
            const auto* sbytes = reinterpret_cast<const signed char*>(&h);
            const size_t ckStart = offsetof(Header, Checksum);
            const size_t ckEnd = ckStart + sizeof(h.Checksum);
            uint64_t unsignedSum = 0;
            int64_t signedSum = 0;
            for (size_t i = 0; i < sizeof(h); ++i)
            {
                if (i >= ckStart && i < ckEnd)
                {
                    unsignedSum += static_cast<unsigned char>(' ');
                    signedSum += static_cast<signed char>(' ');
                }
                else
                {
                    unsignedSum += ubytes[i];
                    signedSum += sbytes[i];
                }
            }
            return expected == unsignedSum || (signedSum >= 0 && expected == static_cast<uint64_t>(signedSum));
        }

        // Long paths: ustar prefix (155) + name (100); longer ones via GNU "././@LongLink"
        bool SplitPath(const std::string& path, std::string& prefix, std::string& name)
        {
            if (path.size() <= 100)
            {
                prefix.clear();
                name = path;
                return true;
            }
            for (size_t i = path.size() - 1; i > 0; --i)
                if (path[i] == '/' && path.size() - i - 1 <= 100 && i <= 155)
                {
                    prefix = path.substr(0, i);
                    name = path.substr(i + 1);
                    return true;
                }
            return false;
        }

        void FillHeader(Header& h, const std::string& name, const std::string& prefix, uint64_t size, char type)
        {
            std::memset(&h, 0, sizeof(h));
            std::memcpy(h.Name, name.data(), std::min<size_t>(name.size(), sizeof(h.Name)));
            std::memcpy(h.Prefix, prefix.data(), std::min<size_t>(prefix.size(), sizeof(h.Prefix)));
            Octal(h.Mode, sizeof(h.Mode), 0644);
            Octal(h.Uid, sizeof(h.Uid), 0);
            Octal(h.Gid, sizeof(h.Gid), 0);
            Octal(h.Size, sizeof(h.Size), size);
            Octal(h.Mtime, sizeof(h.Mtime), (uint64_t)std::time(nullptr));
            h.Type = type;
            std::memcpy(h.Magic, "ustar", 6);
            std::memcpy(h.Version, "00", 2);
            std::memset(h.Checksum, ' ', sizeof(h.Checksum));
            unsigned sum = 0;
            const auto* bytes = reinterpret_cast<const unsigned char*>(&h);
            for (size_t i = 0; i < sizeof(h); ++i)
                sum += bytes[i];
            std::snprintf(h.Checksum, sizeof(h.Checksum), "%06o", sum);
            h.Checksum[7] = ' ';
        }

        bool WriteAll(gzFile f, const void* data, size_t size)
        {
            const auto* p = static_cast<const char*>(data);
            while (size > 0)
            {
                const unsigned chunk = (unsigned)std::min<size_t>(size, 1u << 30);
                if (gzwrite(f, p, chunk) != (int)chunk)
                    return false;
                p += chunk;
                size -= chunk;
            }
            return true;
        }

        // Stream entry bytes in bounded chunks so a crafted header claiming a multi-GiB size cannot allocate
        // gigabytes upfront before encountering EOF or corruption.
        bool ReadStreamed(gzFile f, uint64_t expectedSize, std::vector<uint8_t>& out)
        {
            out.clear();
            if (expectedSize == 0)
                return true;
            out.reserve((size_t)std::min<uint64_t>(expectedSize, kStreamChunkSize));
            std::vector<uint8_t> buf(kStreamChunkSize);
            uint64_t remaining = expectedSize;
            while (remaining > 0)
            {
                const unsigned chunk = (unsigned)std::min<uint64_t>(remaining, kStreamChunkSize);
                const int got = gzread(f, buf.data(), chunk);
                if (got <= 0)
                    return false;
                out.insert(out.end(), buf.data(), buf.data() + got);
                remaining -= (uint64_t)got;
            }
            return true;
        }
    }

    bool WriteTarGz(const std::string& file, const std::vector<Entry>& entries, std::string* error)
    {
        gzFile f = gzopen(file.c_str(), "wb9");
        if (!f)
        {
            if (error) *error = "cannot write " + file;
            return false;
        }
        static const char zeros[512] = {};
        bool ok = true;
        for (const auto& e : entries)
        {
            std::string prefix, name;
            Header h;
            if (!SplitPath(e.Path, prefix, name))
            {
                // A GNU long name entry
                const std::string longName = e.Path + '\0';
                FillHeader(h, "././@LongLink", "", longName.size(), 'L');
                ok = ok && WriteAll(f, &h, sizeof(h)) && WriteAll(f, longName.data(), longName.size());
                if (const size_t pad = (512 - longName.size() % 512) % 512)
                    ok = ok && WriteAll(f, zeros, pad);
                name = e.Path.substr(0, 100);
                prefix.clear();
            }
            FillHeader(h, name, prefix, e.Data.size(), '0');
            ok = ok && WriteAll(f, &h, sizeof(h));
            if (!e.Data.empty())
                ok = ok && WriteAll(f, e.Data.data(), e.Data.size());
            if (const size_t pad = (512 - e.Data.size() % 512) % 512)
                ok = ok && WriteAll(f, zeros, pad);
        }
        ok = ok && WriteAll(f, zeros, 512) && WriteAll(f, zeros, 512);
        if (gzclose(f) != Z_OK)
            ok = false;
        if (!ok && error)
            *error = "write error in " + file;
        return ok;
    }

    bool ReadTarGz(const std::string& file, std::vector<Entry>& out, std::string* error)
    {
        out.clear();
        gzFile f = gzopen(file.c_str(), "rb");
        if (!f)
        {
            if (error) *error = "cannot open " + file;
            return false;
        }
        std::string longName;
        bool ok = true;
        for (;;)
        {
            Header h;
            const int hr = gzread(f, &h, sizeof(h));
            if (hr < 0)
            {
                ok = false;
                if (error) *error = "corrupt archive " + file;
                break;
            }
            if (hr == 0)
            {
                int gzerr = Z_OK;
                gzerror(f, &gzerr);
                if (gzerr != Z_OK && gzerr != Z_STREAM_END)
                {
                    ok = false;
                    if (error) *error = "corrupt archive " + file;
                }
                break;
            }
            if (hr != (int)sizeof(h))
            {
                ok = false;
                if (error) *error = "truncated archive " + file;
                break;
            }
            if (IsZeroBlock(h))
                break;   // end of archive
            if (!VerifyHeaderChecksum(h))
            {
                ok = false;
                if (error) *error = "corrupt tar header in " + file;
                break;
            }
            uint64_t size = 0;
            if (!ParseOctal(h.Size, sizeof(h.Size), size, false))
            {
                ok = false;
                if (error) *error = "invalid entry size in " + file;
                break;
            }
            if (size > kMaxEntrySize)
            {
                ok = false;
                if (error) *error = "entry too large in " + file;
                break;
            }
            if (h.Type == 'L' && size > kMaxLongLinkSize)
            {
                ok = false;
                if (error) *error = "long path entry too large in " + file;
                break;
            }
            std::vector<uint8_t> data;
            if (!ReadStreamed(f, size, data))
            {
                ok = false;
                if (error) *error = "truncated archive " + file;
                break;
            }
            if (const size_t pad = (size_t)((512 - size % 512) % 512))
            {
                char skip[512];
                if (gzread(f, skip, (unsigned)pad) != (int)pad)
                {
                    ok = false;
                    if (error) *error = "truncated archive " + file;
                    break;
                }
            }
            if (h.Type == 'L')
            {
                longName.assign(data.begin(), data.end());
                while (!longName.empty() && longName.back() == '\0')
                    longName.pop_back();
                continue;
            }
            if (h.Type != '0' && h.Type != '\0')
            {
                longName.clear();
                continue;   // folders and other types: the files carry the path anyway
            }
            Entry e;
            if (!longName.empty())
                e.Path = longName;
            else
            {
                const std::string name(h.Name, strnlen(h.Name, sizeof(h.Name)));
                const std::string prefix(h.Prefix, strnlen(h.Prefix, sizeof(h.Prefix)));
                e.Path = prefix.empty() ? name : prefix + "/" + name;
            }
            longName.clear();
            e.Data = std::move(data);
            out.push_back(std::move(e));
        }
        if (gzclose(f) != Z_OK)
        {
            ok = false;
            if (error && error->empty())
                *error = "corrupt archive " + file;
        }
        if (!ok)
            out.clear();
        return ok;
    }
}
