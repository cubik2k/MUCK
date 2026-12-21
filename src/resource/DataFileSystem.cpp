#include "DataFileSystem.h"

#include "util/GameDataPathResolver.h"
#include "reader/ReaderExceptions.h"
#include "resource/PathUtils.h"
#include "vfs/Dat2FileSystem.hpp"
#include "vfs/VfsppNativeFileSystem.h"

#include <algorithm>
#include <chrono>
#include <fstream>
#include <iterator>
#include <string_view>
#include <map>
#include <regex>
#include <utility>
#include <spdlog/spdlog.h>

namespace geck::resource {

DataFileSystem::DataFileSystem()
    : _vfs(std::make_shared<vfspp::VirtualFileSystem>()) {
}

void DataFileSystem::clear() {
    const std::scoped_lock lock(_mutex);
    _spellings.clear();
    _language = "english";
    _vfs = std::make_shared<vfspp::VirtualFileSystem>();
}

namespace {

    // ASCII only, as the game compares names; other bytes belong to names in some code page.
    std::string toLowerAscii(std::string text) {
        std::ranges::transform(text, text.begin(),
            [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; });
        return text;
    }

    // ".dat" in any case: Fallout 1 ships MASTER.DAT and CRITTER.DAT.
    bool isDatArchive(const std::filesystem::path& path) {
        std::string ext = path.extension().string();
        std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return std::tolower(c); });
        return ext == ".dat";
    }

    // Resolves a user-supplied data path to the directory or archive to mount. nullopt when it cannot
    // be used: a macOS .app without a recognised Fallout 2 layout, or an unresolvable path.
    //
    // An install mounts its loose `data` folder, not its root (util::looseDataDirectory): every lookup
    // here is data-relative ("proto/scenery/scenery.lst"), so mounting the root would hide those files
    // under "/data/..." and let the packaged DATs answer in their place.
    std::optional<std::filesystem::path> resolveMountRoot(const std::filesystem::path& path) {
        if (isDatArchive(path)) {
            return path;
        }
        if (auto resolved = util::resolveLooseDataDirectory(path)) {
            return resolved;
        }
        // Never fall through to mounting a raw .app root - NativeFileSystem would traverse Wine dosdevices
        // symlinks.
        if (path.extension() == ".app") {
            spdlog::warn("macOS bundle '{}' does not contain a recognized Fallout 2 data layout", path.string());
            return std::nullopt;
        }
        if (path.empty()) {
            spdlog::warn("Skipping unresolvable data path: {}", path.string());
            return std::nullopt;
        }
        return path;
    }

    // fallout2.cfg's [system] language, lower case, or "" when the file or the key is missing.
    std::string configLanguage(const std::filesystem::path& cfg) {
        std::error_code ec;
        if (!std::filesystem::is_regular_file(cfg, ec)) {
            return {};
        }
        std::ifstream in(cfg);
        std::string line;
        bool inSystem = false;
        while (std::getline(in, line)) {
            const auto first = line.find_first_not_of(" \t");
            if (first == std::string::npos || line[first] == ';' || line[first] == '#') {
                continue;
            }
            const std::string trimmed = toLowerAscii(line.substr(first));
            if (trimmed.front() == '[') {
                inSystem = trimmed.rfind("[system]", 0) == 0;
                continue;
            }
            if (!inSystem || trimmed.rfind("language", 0) != 0) {
                continue;
            }
            const auto equals = trimmed.find('=');
            if (equals == std::string::npos || trimmed.find_first_not_of(" \t", 8) != equals) {
                continue;
            }
            std::string value = trimmed.substr(equals + 1);
            value.erase(0, value.find_first_not_of(" \t"));
            value.erase(value.find_last_not_of(" \t\r") + 1);
            // a folder name only: never a path out of "text/"
            if (!value.empty() && value.find_first_of("/\\.") == std::string::npos) {
                return value;
            }
        }
        return {};
    }

    // The fallout2.cfg that goes with a data path: beside a .dat, in the folder, or in the install whose
    // data folder it is.
    std::string languageBeside(const std::filesystem::path& path, const std::filesystem::path& mountRoot) {
        std::error_code ec;
        const std::filesystem::path folder = std::filesystem::is_directory(path, ec) ? path : path.parent_path();
        for (const auto& dir : { folder, folder.parent_path(), mountRoot.parent_path() }) {
            if (dir.empty()) {
                continue;
            }
            if (std::string language = configLanguage(dir / "fallout2.cfg"); !language.empty()) {
                return language;
            }
        }
        return {};
    }

} // namespace

std::string DataFileSystem::language() const {
    const std::scoped_lock lock(_mutex);
    return _language;
}

void DataFileSystem::setLanguage(const std::string& language) {
    const std::scoped_lock lock(_mutex);
    _language = language.empty() ? "english" : toLowerAscii(language);
}

void DataFileSystem::addDataPath(const std::filesystem::path& path) {
    const std::scoped_lock lock(_mutex);
    const auto mountRoot = resolveMountRoot(path);
    if (!mountRoot) {
        return;
    }
    // The last data path that sits by a fallout2.cfg says the language: a mod set up as its own install
    // comes after the game.
    if (std::string language = languageBeside(path, *mountRoot); !language.empty() && language != _language) {
        spdlog::info("Game language '{}' (fallout2.cfg by '{}')", language, path.string());
        _language = std::move(language);
    }
    if (*mountRoot != path) {
        spdlog::info("Resolved data path '{}' to '{}'", path.string(), mountRoot->string());
    }

    std::error_code ec;
    vfspp::IFileSystemPtr fileSystem;
    if (std::filesystem::is_directory(*mountRoot, ec)) {
        // Mount only this directory's loose files; its master.dat/critter.dat are explicit data-path
        // entries of their own (see util::expandDataPaths) rather than silently nested-mounted here.
        fileSystem = std::make_shared<vfspp::NativeFileSystem>("/", mountRoot->string());
    } else if (isDatArchive(*mountRoot)) {
        fileSystem = std::shared_ptr<geck::GeckDat2FileSystem>(new geck::GeckDat2FileSystem("/", mountRoot->string()));
    } else {
        spdlog::error("Unsupported data location: {}", mountRoot->string());
        return;
    }

    const auto mountStart = std::chrono::steady_clock::now();
    if (!fileSystem->Initialize() || !fileSystem->IsInitialized()) {
        spdlog::error("Failed to initialize data path: {}", mountRoot->string());
        return;
    }
    // Mount duration is the dominant cold-start cost (DAT index parse / directory walk);
    // log it so slow startups are attributable per data path from the Log panel.
    spdlog::info("Mounted '{}' in {}ms", mountRoot->filename().string(),
        std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - mountStart).count());

    mount(fileSystem);
}

void DataFileSystem::mount(const vfspp::IFileSystemPtr& fileSystem) {
    Spellings spellings;
    for (const auto& file : fileSystem->GetFilesList()) {
        const std::string& path = file.VirtualPath();
        if (std::string lower = toLowerAscii(path); lower != path) {
            spellings.try_emplace(std::move(lower), path);
        }
    }
    _spellings[fileSystem.get()] = std::move(spellings);
    _vfs->AddFileSystem("/", fileSystem);
}

std::optional<DataFileSystem::MountedFile> DataFileSystem::findIn(const vfspp::IFileSystemPtr& fileSystem,
    const std::filesystem::path& path) const {
    if (!fileSystem || !fileSystem->IsInitialized()) {
        return std::nullopt;
    }
    const std::string asked = PathUtils::toVfsPath(normalizeVfsPath(path));
    const std::string lower = toLowerAscii(asked);
    if (fileSystem->IsFileExists(asked)) {
        return MountedFile{ fileSystem, asked };
    }
    if (lower != asked && fileSystem->IsFileExists(lower)) {
        return MountedFile{ fileSystem, lower };
    }
    const auto spellings = _spellings.find(fileSystem.get());
    if (spellings == _spellings.end()) {
        return std::nullopt;
    }
    if (const auto spelled = spellings->second.find(lower);
        spelled != spellings->second.end() && fileSystem->IsFileExists(spelled->second)) {
        return MountedFile{ fileSystem, spelled->second };
    }
    return std::nullopt;
}

std::optional<std::filesystem::path> DataFileSystem::languageVariant(const std::filesystem::path& path) const {
    static constexpr std::string_view kEnglish = "text/english/";
    if (_language == "english") {
        return std::nullopt;
    }
    std::string asked = normalizeVfsPath(path).generic_string();
    asked.erase(0, asked.find_first_not_of('/'));
    if (asked.size() <= kEnglish.size() || toLowerAscii(asked.substr(0, kEnglish.size())) != kEnglish) {
        return std::nullopt;
    }
    return std::filesystem::path("text/" + _language + "/" + asked.substr(kEnglish.size()));
}

std::optional<DataFileSystem::MountedFile> DataFileSystem::find(const std::filesystem::path& path) const {
    // The game reads its texts from its language's folder; the editor falls back to english for a file
    // that folder hasn't got, where the game would show nothing.
    if (const auto variant = languageVariant(path)) {
        if (auto found = findExact(*variant)) {
            return found;
        }
    }
    return findExact(path);
}

std::filesystem::path DataFileSystem::localizedPath(const std::filesystem::path& path) const {
    const std::scoped_lock lock(_mutex);
    if (const auto variant = languageVariant(path); variant && findExact(*variant)) {
        return *variant;
    }
    return path;
}

std::optional<DataFileSystem::MountedFile> DataFileSystem::findExact(const std::filesystem::path& path) const {
    const auto fileSystemsOpt = _vfs->GetFilesystems("/");
    if (!fileSystemsOpt) {
        return std::nullopt;
    }

    // The last data path that has the file wins, however it spells the name; the exact spelling only
    // decides between two files of one data path, which a case-sensitive disk can hold.
    const auto& fileSystems = fileSystemsOpt->get();
    for (auto it = fileSystems.rbegin(); it != fileSystems.rend(); ++it) {
        if (auto found = findIn(*it, path)) {
            return found;
        }
    }
    return std::nullopt;
}

std::optional<std::vector<uint8_t>> DataFileSystem::readMounted(const MountedFile& found) {
    vfspp::IFilePtr file = found.fileSystem->OpenFile(found.path, vfspp::IFile::FileMode::Read);
    if (!file || !file->IsOpened()) {
        return std::nullopt;
    }

    std::vector<uint8_t> data(file->Size());
    const size_t bytesRead = file->Read(data, file->Size());
    if (bytesRead != data.size()) {
        data.resize(bytesRead);
    }
    return data;
}

std::optional<std::vector<uint8_t>> DataFileSystem::readOriginalRawBytes(const std::filesystem::path& path) const {
    const std::scoped_lock lock(_mutex);
    if (!_vfs) {
        return std::nullopt;
    }
    const auto fileSystemsOpt = _vfs->GetFilesystems("/");
    if (!fileSystemsOpt) {
        return std::nullopt;
    }
    try {
        for (const auto& fileSystem : fileSystemsOpt->get()) {
            if (const auto found = findIn(fileSystem, path)) {
                return readMounted(*found);
            }
        }
    } catch (const FileReaderException& e) {
        spdlog::warn("DataFileSystem::readOriginalRawBytes: failed to read '{}': {}", path.string(), e.what());
    }
    return std::nullopt;
}

bool DataFileSystem::isFromLaterDataPath(const std::filesystem::path& path) const {
    const std::scoped_lock lock(_mutex);
    if (!_vfs) {
        return false;
    }
    const auto fileSystemsOpt = _vfs->GetFilesystems("/");
    const auto found = find(path);
    if (!fileSystemsOpt || !found) {
        return false;
    }
    for (const auto& fileSystem : fileSystemsOpt->get()) {
        if (fileSystem && fileSystem->IsInitialized()) {
            return fileSystem != found->fileSystem; // the first mount is the game
        }
    }
    return false;
}

std::optional<std::filesystem::path> DataFileSystem::diskPath(const std::filesystem::path& path) const {
    const std::scoped_lock lock(_mutex);
    if (!_vfs) {
        return std::nullopt;
    }
    const auto found = find(path);
    if (!found) {
        return std::nullopt;
    }
    const auto native = std::dynamic_pointer_cast<vfspp::NativeFileSystem>(found->fileSystem);
    if (!native) {
        return std::nullopt;
    }
    std::string relative = found->path;
    while (!relative.empty() && relative.front() == '/') {
        relative.erase(relative.begin());
    }
    return std::filesystem::path(native->BasePath()) / std::filesystem::path(relative);
}

std::optional<std::vector<uint8_t>> DataFileSystem::readRawBytes(const std::filesystem::path& path) const {
    const std::scoped_lock lock(_mutex);
    if (!_vfs) {
        return std::nullopt;
    }

    try {
        const auto found = find(path);
        if (!found) {
            return std::nullopt;
        }
        return readMounted(*found);
    } catch (const FileReaderException& e) {
        // A corrupt or truncated archive entry must not crash the app: surface it as "no data" so callers
        // degrade gracefully instead of letting the throw reach abort().
        spdlog::warn("DataFileSystem::readRawBytes: failed to read '{}': {}", path.string(), e.what());
        return std::nullopt;
    }
}

bool DataFileSystem::exists(const std::filesystem::path& path) const {
    const std::scoped_lock lock(_mutex);
    if (!_vfs) {
        return false;
    }

    return find(path).has_value();
}

std::vector<std::filesystem::path> DataFileSystem::list(const std::string& pattern) const {
    const std::scoped_lock lock(_mutex);
    if (!_vfs) {
        return {};
    }

    // A file that several data paths have under differently spelled names is one file. The game's own
    // lower-case spelling is kept where there is one, as it sorts last and replaces the others.
    std::map<std::string, std::string> byName;
    for (std::string& file : _vfs->ListAllFiles()) {
        std::string lower = toLowerAscii(file);
        byName[std::move(lower)] = std::move(file);
    }
    std::vector<std::filesystem::path> files;
    files.reserve(byName.size());
    for (const auto& [lower, file] : byName) {
        files.emplace_back(file);
    }

    if (pattern == "*" || pattern.empty()) {
        return files;
    }

    const std::regex regex(globToRegexPattern(pattern), std::regex::ECMAScript | std::regex::icase);
    std::vector<std::filesystem::path> filtered;
    std::copy_if(files.begin(), files.end(), std::back_inserter(filtered),
        [&regex](const std::filesystem::path& file) {
            return std::regex_match(file.generic_string(), regex);
        });

    return filtered;
}

void DataFileSystem::refresh() {
    const std::scoped_lock lock(_mutex);
    if (!_vfs) {
        return;
    }

    const auto fileSystemsOpt = _vfs->GetFilesystems("/");
    if (!fileSystemsOpt) {
        return;
    }

    // A NativeFileSystem builds its listing once at Initialize() and Shutdown() wipes its base path, so
    // only a fresh instance picks up files written this session. Remove and re-add every mount in the
    // same order: directories are recreated and rescanned, immutable DAT mounts reused.
    std::vector<vfspp::IFileSystemPtr> mounts(fileSystemsOpt->get().begin(), fileSystemsOpt->get().end());

    for (const auto& fileSystem : mounts) {
        _vfs->RemoveFileSystem("/", fileSystem);
    }
    _spellings.clear();
    for (const auto& fileSystem : mounts) {
        const auto native = std::dynamic_pointer_cast<vfspp::NativeFileSystem>(fileSystem);
        if (!native) {
            mount(fileSystem); // DAT/other: immutable, reuse as-is
            continue;
        }
        auto fresh = std::make_shared<vfspp::NativeFileSystem>("/", native->BasePath());
        if (fresh->Initialize()) {
            mount(fresh);
        } else {
            spdlog::warn("DataFileSystem::refresh: failed to re-scan '{}'; keeping the stale mount", native->BasePath());
            mount(fileSystem); // keep the old mount rather than dropping the path
        }
    }
}

namespace {

    // Classify a mounted filesystem into the source description exposed to callers.
    MountedSourceInfo describeMount(const vfspp::IFileSystemPtr& fileSystem) {
        if (auto datFs = std::dynamic_pointer_cast<geck::GeckDat2FileSystem>(fileSystem)) {
            const std::filesystem::path datPath(datFs->getDatPath());
            std::string label = datPath.filename().string();
            if (label.empty()) {
                label = datPath.generic_string();
            }
            return MountedSourceInfo{ MountedSourceInfo::Kind::Dat, datPath, "DAT (" + label + ")" };
        }

        if (auto nativeFs = std::dynamic_pointer_cast<vfspp::NativeFileSystem>(fileSystem)) {
            const std::filesystem::path nativePath(nativeFs->BasePath());
            std::string label = nativePath.filename().string();
            if (label.empty()) {
                label = nativePath.generic_string();
            }
            return MountedSourceInfo{ MountedSourceInfo::Kind::Directory, nativePath, "Native (" + label + ")" };
        }

        return MountedSourceInfo{ MountedSourceInfo::Kind::Directory, std::filesystem::path(fileSystem->BasePath()), "VFS" };
    }

} // namespace

std::optional<MountedSourceInfo> DataFileSystem::sourceInfo(const std::filesystem::path& path) const {
    const std::scoped_lock lock(_mutex);
    if (!_vfs) {
        return std::nullopt;
    }

    const auto found = find(path);
    return found ? std::optional(describeMount(found->fileSystem)) : std::nullopt;
}

std::vector<MountedSourceInfo> DataFileSystem::mounts() const {
    const std::scoped_lock lock(_mutex);
    if (!_vfs) {
        return {};
    }

    const auto fileSystemsOpt = _vfs->GetFilesystems("/");
    if (!fileSystemsOpt) {
        return {};
    }

    std::vector<MountedSourceInfo> result;
    for (const auto& fileSystem : fileSystemsOpt->get()) {
        if (!fileSystem || !fileSystem->IsInitialized()) {
            continue;
        }
        result.push_back(describeMount(fileSystem));
    }
    return result;
}

std::filesystem::path DataFileSystem::normalizeVfsPath(const std::filesystem::path& path) {
    std::filesystem::path normalized = path.generic_string();
    while (normalized.has_root_path() && normalized.generic_string().rfind("//", 0) == 0) {
        normalized = normalized.generic_string().substr(1);
    }

    std::string normalizedString = normalized.generic_string();
    if (normalizedString.empty() || normalizedString.front() != '/') {
        normalizedString.insert(normalizedString.begin(), '/');
    }

    return std::filesystem::path(normalizedString);
}

std::string DataFileSystem::globToRegexPattern(const std::string& pattern) {
    std::string regexPattern;
    regexPattern.reserve(pattern.size() * 2);
    regexPattern.push_back('^');

    for (char ch : pattern) {
        switch (ch) {
            case '*':
                regexPattern.append(".*");
                break;
            case '?':
                regexPattern.push_back('.');
                break;
            case '.':
            case '(':
            case ')':
            case '[':
            case ']':
            case '{':
            case '}':
            case '^':
            case '$':
            case '+':
            case '|':
            case '\\':
                regexPattern.push_back('\\');
                regexPattern.push_back(ch);
                break;
            default:
                regexPattern.push_back(ch);
                break;
        }
    }

    regexPattern.push_back('$');
    return regexPattern;
}

} // namespace geck::resource
