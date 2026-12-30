/**
 * convert_archives.cpp — converts the archives of the game for the systems without the installer's window
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. Built by the target convert_archives:
 *   convert_archives DISC_IMAGE_OR_FOLDER CONVERTED_FOLDER      converts, or goes on
 * The game finds them with TT_CONVERTED_PATH=CONVERTED_FOLDER. The sound banks stay on the disc; movies and shaders are not
 * converted here.
 */
#include "installer/asset_converter.hpp"
#include "installer/game_source.hpp"

#include <algorithm>
#include <cstdio>
#include <thread>

int main(int argc, char** argv) {
    if (argc != 3) {
        std::fprintf(stderr, "convert_archives DISC_IMAGE_OR_FOLDER CONVERTED_FOLDER\n");
        return 2;
    }
    try {
        const installer::GameSource source = installer::GameSource::Open(argv[1]);
        const installer::GameCheck check = installer::CheckGame(source);
        if (check.m_result != installer::CheckResult::kRight) {
            std::fprintf(stderr, "%s cannot be used (%d): %s\n", argv[1], static_cast<int>(check.m_result), check.m_detail.c_str());
            return 1;
        }
        if (installer::GetUnconfirmedSize(argv[2]) > installer::kMostUnconfirmed) {
            std::fprintf(stderr, "%s/store.bin has files that store.log does not name, so it cannot be continued. Nothing was changed.\n"
                         "Move or delete that folder to convert everything again.\n", argv[2]);
            return 1;
        }
        installer::MakeFolders(argv[2]);
        installer::AssetStore store(argv[2]);
        size_t failed = 0;
        for (const char* const pName : installer::kArchives) {
            const installer::SourcePtr archive = source.Find(pName)->m_open();
            const std::vector<installer::ArchiveFile> files = installer::ListArchive(archive, installer::ToLower(pName));
            installer::ConvertOptions options;
            options.m_threads = static_cast<int>(std::clamp(std::thread::hardware_concurrency(), 1u, 4u));
            options.m_failed = [&failed](const std::string& path, const std::string& reason) {
                ++failed;
                std::printf("FAILED %s: %s\n", path.c_str(), reason.c_str());
            };
            installer::ConvertFiles(store, files, options);
            installer::BuildParts parts;
            parts.m_find = [&store](const std::string& path) { return store.Find(path); };
            installer::BuildArchive(store, archive, pName, parts);
            std::printf("%s: %zu files\n", pName, files.size());
            std::fflush(stdout);
        }
        std::printf("%zu failed\n", failed);
        return failed == 0 ? 0 : 1;
    } catch (const std::exception& e) {
        std::fprintf(stderr, "%s\n", e.what());
        return 1;
    }
}
