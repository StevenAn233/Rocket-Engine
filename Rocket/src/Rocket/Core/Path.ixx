module;

// required
#include <format>
#include <utility>
#include <algorithm>
#include <functional>
#include <filesystem>
#include "rke_macros.h"

export module Path;

import String;
import Types;

export namespace rke
{
    namespace fs = std::filesystem;

    class RKE_API Path final
    {
    public:
        Path() = default;
        Path(const Path& p) noexcept : fspath_(p) {}
        Path(Path&& p) noexcept : fspath_(std::move(p)) {}
        Path(fs::path p) : fspath_(std::move(p)) {}
        Path(const String& s) : fspath_(s.c_str()) {}
        Path(StringView sv) : fspath_(sv.data(), sv.data() + sv.size()) {}
        template<Size N>
        Path(const char8 (&s)[N]) : fspath_(s) {}
        explicit Path(const char8* s) : fspath_(s) {}

        constexpr Path& operator=(const Path& other) noexcept
        {
            fspath_ = other.fspath_;
            return *this;
        }

        constexpr Path& operator=(Path&& other) noexcept
        {
            fspath_ = std::move(other.fspath_);
            return *this;
        }

        inline String string() const { return String(fspath_.u8string()); }

        // for io/file reading
        inline operator const fs::path&() const { return fspath_; }
        inline const fs::path& get() const { return fspath_; }

        inline bool empty() const { return fspath_.empty(); }
        inline Path stem () const { return Path(fspath_.stem()); }
        inline Path extension  () const { return Path(fspath_.extension  ()); }
        inline Path filename   () const { return Path(fspath_.filename   ()); }
        inline Path parent_path() const { return Path(fspath_.parent_path()); }

        template<Size N>
        inline Path& replace_extension(const char8 (&s)[N])
        {
            fspath_.replace_extension(fs::path(s));
            return *this;
        }

        inline Path& replace_extension(const String& s)
        {
            fspath_.replace_extension(s.get());
            return *this;
        }

        inline void clear() noexcept { fspath_.clear(); }

        inline Path operator/(const Path& other) const
            { return Path(fspath_ / other.fspath_); }
        inline Path& operator/=(const Path& other)
            { fspath_ /= other.fspath_; return *this;  }

        inline bool operator==(const Path& other) const { return fspath_ == other.fspath_; }

    // may modify
        inline bool exists() const { return fs::exists(fspath_); }
        inline bool is_empty_dir() const { return fs::is_empty(fspath_); }
    private:
        fs::path fspath_{};
    }; 
}

namespace std
{
    export template<>
    struct hash<rke::Path> {
        size_t operator()(const rke::Path& path) const
            { return hash<filesystem::path>()(path.get()); }
    };

    export template<>
    struct formatter<rke::Path> : formatter<string_view>
    {
        auto format(const rke::Path& p, format_context& ctx) const
        {
            auto u8str{ static_cast<const filesystem::path&>(p).u8string() };
            string_view sv(reinterpret_cast<const char*>(u8str.data()), u8str.size());
            return formatter<string_view>::format(sv, ctx);
        }
    };
}
