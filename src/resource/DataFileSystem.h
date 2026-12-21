#pragma once

#include <filesystem>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include <vfspp/VirtualFileSystem.hpp>

namespace geck::resource {

struct MountedSourceInfo {
    enum class Kind {
        Directory,
        Dat,
    };

    Kind kind;
    std::filesystem::path sourcePath;
    std::string displayLabel;
};

/**
 * @brief Thread-safe facade over the vfspp virtual file system.
 *
 * Names are matched without case, as the game does on Windows: the archives hold "scripts/scripts.lst",
 * and a mod's data folder may well hold "Scripts/scripts.lst", which has to win all the same.
 *
 * Background loaders read game data concurrently with the main thread, but
 * vfspp's VirtualFileSystem mutates internal state (opened-file tracking, the
 * mounted-filesystem list) on every OpenFile/AddFileSystem call without any
 * synchronization of its own. All access therefore goes through _mutex.
 */
class DataFileSystem final {
public:
    DataFileSystem();

    void clear();
    void addDataPath(const std::filesystem::path& path);

    /// Re-scan directory (native) mounts so files created/overwritten on disk this session become
    /// visible. vfspp's NativeFileSystem builds its file list once at mount and never rescans, so a
    /// file written through a plain stream (e.g. a saved .gam under a writable data path) is otherwise
    /// invisible to readRawBytes until the next launch. DAT mounts are immutable and left untouched.
    void refresh();

    [[nodiscard]] std::optional<std::vector<uint8_t>> readRawBytes(const std::filesystem::path& path) const;
    [[nodiscard]] bool exists(const std::filesystem::path& path) const;
    [[nodiscard]] std::vector<std::filesystem::path> list(const std::string& pattern = "*") const;
    std::optional<MountedSourceInfo> sourceInfo(const std::filesystem::path& path) const;

    /// `path` as the first data path that has it holds it, e.g. the game's own copy under a mod's.
    [[nodiscard]] std::optional<std::vector<uint8_t>> readOriginalRawBytes(const std::filesystem::path& path) const;
    /// Whether the copy in use comes from a data path other than the first one mounted, which is
    /// the game itself: a mod's or a patch's file, new or replacing the game's.
    [[nodiscard]] bool isFromLaterDataPath(const std::filesystem::path& path) const;
    /// Where the copy in use lies on disk; nullopt when it is inside a .dat, or not mounted.
    [[nodiscard]] std::optional<std::filesystem::path> diskPath(const std::filesystem::path& path) const;

    /// The game's language, fallout2.cfg's `language` of the last data path that sits by one, lower case;
    /// "english" when none does. Texts asked for under "text/english/" are read from "text/<language>/"
    /// first, and from "text/english/" when the language folder hasn't got the file.
    [[nodiscard]] std::string language() const;
    void setLanguage(const std::string& language);
    /// `path` as it is read: in the language folder when that has it, else `path` itself.
    [[nodiscard]] std::filesystem::path localizedPath(const std::filesystem::path& path) const;

    /// Every initialized mount, in the order the data paths were added. Lookups probe the
    /// mounts in the REVERSE of this order (see sourceInfo), so a later entry shadows an
    /// earlier one that provides the same path.
    [[nodiscard]] std::vector<MountedSourceInfo> mounts() const;

private:
    // A mounted file: where it is, and its path as that mount spells it.
    struct MountedFile {
        vfspp::IFileSystemPtr fileSystem;
        std::string path;
    };
    // The files of a mount whose path is not in lower case, by that path in lower case.
    using Spellings = std::unordered_map<std::string, std::string>;

    // Callers hold _mutex.
    void mount(const vfspp::IFileSystemPtr& fileSystem);
    [[nodiscard]] std::optional<MountedFile> find(const std::filesystem::path& path) const;
    [[nodiscard]] std::optional<MountedFile> findExact(const std::filesystem::path& path) const;
    [[nodiscard]] std::optional<std::filesystem::path> languageVariant(const std::filesystem::path& path) const;
    [[nodiscard]] std::optional<MountedFile> findIn(const vfspp::IFileSystemPtr& fileSystem, const std::filesystem::path& path) const;
    [[nodiscard]] static std::optional<std::vector<uint8_t>> readMounted(const MountedFile& found);

    static std::filesystem::path normalizeVfsPath(const std::filesystem::path& path);
    static std::string globToRegexPattern(const std::string& pattern);

    vfspp::VirtualFileSystemPtr _vfs;
    std::unordered_map<const vfspp::IFileSystem*, Spellings> _spellings;
    std::string _language = "english";
    mutable std::mutex _mutex;
};

} // namespace geck::resource
